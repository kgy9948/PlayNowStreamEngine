#include "pnsstream.h"
#include "pnsbridge.h"
#include "backend/nvcomputer.h"
#include "backend/nvhttp.h"
#include "backend/pnsclipboard.h"
#include "settings/streamingpreferences.h"
#include "streaming/session.h"

#include <QFile>
#include <QJsonDocument>
#include <QThread>
#include <QCoreApplication>
#include <QThreadPool>
#include <iostream>
#include <string>
#include "SDL_compat.h"

PnsStream::PnsStream(QString specFile, StreamingPreferences* prefs, QObject* parent)
    : QObject(parent), m_Prefs(prefs)
{
    QFile f(specFile);
    if (f.open(QIODevice::ReadOnly)) {
        m_Spec = QJsonDocument::fromJson(f.readAll()).object();
    }

    // Artemis / Apollo launch options understood by PlayNow Host and Apollo; other hosts ignore them
    QString extra;
    if (m_Spec["virtualDisplay"].toBool()) {
        extra += "&virtualDisplay=1";
    }
    int scale = m_Spec["scale"].toInt(100);
    if (scale != 100 && scale >= 20 && scale <= 200) {
        extra += "&scaleFactor=" + QString::number(scale);
    }
    NvHTTP::s_ExtraLaunchParams = extra;

    // "close" on stdin: end the session the same way the user would (PlayNow Stream's Disconnect button)
    QThread* control = QThread::create([this] {
        std::string line;
        while (std::getline(std::cin, line)) {
            if (line.rfind("close", 0) != 0) {
                continue;
            }
            if (m_Connected) {
                SDL_Event e = {};
                e.type = SDL_QUIT;
                SDL_PushEvent(&e);
            }
            else {
                QMetaObject::invokeMethod(QCoreApplication::instance(), &QCoreApplication::quit, Qt::QueuedConnection);
            }
        }
    });
    control->start();

    connect(this, &PnsStream::ready, this, [this](bool other) {
        if (other) {
            emit appQuitRequired(m_Spec["runningName"].toString());
        }
        else {
            createSession();
        }
    });
}

void PnsStream::start()
{
    if (m_Spec["address"].toString().isEmpty()) {
        emit failed("Missing or invalid session file");
        return;
    }
    connectToHost(m_Spec["forceQuit"].toBool());
}

void PnsStream::quitRunningApp()
{
    connectToHost(true);
}

void PnsStream::connectToHost(bool quitFirst)
{
    QThreadPool::globalInstance()->start([this, quitFirst] {
        QString error;
        int appId = m_Spec["appId"].toInt();
        // A PC that was just woken up or a fresh tunnel can need a moment: try for about 8 seconds
        for (int attempt = 0; attempt < 4; attempt++) {
            try {
                NvHTTP http(NvAddress(m_Spec["address"].toString(), (uint16_t) m_Spec["port"].toInt(DEFAULT_HTTP_PORT)),
                            (uint16_t) m_Spec["httpsPort"].toInt(0),
                            QSslCertificate(m_Spec["cert"].toString().toUtf8()), true);
                QString si = http.getServerInfo(NvHTTP::NVLL_ERROR);
                NvComputer* c = new NvComputer(http, si);
                if (c->pairState != NvComputer::PS_PAIRED) {
                    delete c;
                    emit failed(QObject::tr("Computer %1 has not been paired. Please open Moonlight to pair before streaming.").arg(pcName()));
                    return;
                }
                if (c->currentGameId != 0 && c->currentGameId != appId) {
                    if (!quitFirst) {
                        m_Computer = c;
                        emit ready(true);
                        return;
                    }
                    http.quitApp();
                    c->currentGameId = 0;
                }
                m_Computer = c;
                emit ready(false);
                return;
            } catch (const GfeHttpResponseException& e) {
                error = e.toQString();
                break;
            } catch (const QtNetworkReplyException& e) {
                error = e.toQString();
            } catch (const std::exception& e) {
                error = QString::fromUtf8(e.what());
            }
            QThread::msleep(700);
        }
        emit failed(QObject::tr("Failed to connect to %1").arg(pcName()) + "\n" + error);
    });
}

void PnsStream::createSession()
{
    if (!m_Spec["name"].toString().isEmpty()) {
        m_Computer->name = m_Spec["name"].toString();
    }
    NvApp app;
    app.id = m_Spec["appId"].toInt();
    app.name = m_Spec["appName"].toString();
    app.hdrSupported = m_Spec["hdr"].toBool(true);

    if (m_Spec["clipboard"].toBool()) {
        PnsClipboard::enable(m_Computer);
    }

    Session* session = new Session(m_Computer, app, m_Prefs);
    connect(session, &Session::stageStarting, this, [this](QString s) { event("stage", s); }, Qt::DirectConnection);
    connect(session, &Session::connectionStarted, this, [this] { m_Connected = true; event("connected"); PnsClipboard::push(); }, Qt::DirectConnection);
    connect(session, &Session::displayLaunchError, this, [this](QString s) { event("error", s); }, Qt::DirectConnection);
    connect(session, &Session::stageFailed, this, [this](QString s, int code, QString ports) {
        event("error", s + " (" + QString::number(code) + ") " + ports);
    }, Qt::DirectConnection);
    connect(session, &Session::sessionFinished, this, [this](int) { m_Connected = false; event("finished"); }, Qt::DirectConnection);
    emit sessionCreated(app.name, session);
}

QString PnsStream::brand(QString text) const
{
    if (text.contains("403") && !m_Spec["denied"].toString().isEmpty()) {
        return m_Spec["denied"].toString();
    }
    return text.replace("Moonlight", "CouchOn Stream");
}

void PnsStream::event(QString name, QString detail)
{
    PnsBridge::emitLine(QJsonObject {{"event", name}, {"detail", brand(detail)}});
}
