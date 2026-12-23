// PlayNow Stream bridge. One request per line: {"id":1,"cmd":"info|pair|apps|art|quit","address":"..","port":47989,"cert":"PEM", ...}
// One reply per line: {"id":1,"ok":true, ...} or {"id":1,"ok":false,"code":401,"error":".."}
// Stateless: the caller keeps the list of PCs and their certificates; only this client's own identity is stored here.
#include "pnsbridge.h"
#include "backend/nvhttp.h"
#include "backend/nvcomputer.h"
#include "backend/nvpairingmanager.h"
#include "backend/identitymanager.h"

#include <QCoreApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QThread>
#include <QThreadPool>
#include <iostream>
#include <memory>
#include <string>

namespace PnsBridge
{
static QMutex s_OutLock;

void emitLine(const QJsonObject& o)
{
    QByteArray line = QJsonDocument(o).toJson(QJsonDocument::Compact) + "\n";
    QMutexLocker locker(&s_OutLock);
    fwrite(line.constData(), 1, line.size(), stdout);
    fflush(stdout);
}

static QJsonObject describe(const QString& serverInfo, const NvComputer& c)
{
    QJsonObject r;
    r["name"] = c.name;
    r["uuid"] = c.uuid;
    r["mac"] = NvHTTP::getXmlString(serverInfo, "mac");
    r["paired"] = c.pairState == NvComputer::PS_PAIRED;
    r["game"] = c.currentGameId;
    r["httpsPort"] = (int) c.activeHttpsPort;
    r["gpu"] = c.gpuModel;
    r["codecs"] = c.serverCodecModeSupport;
    r["appVersion"] = c.appVersion;
    r["host"] = NvHTTP::getXmlString(serverInfo, "PlayNowHost") == "1" ? "playnow" :
                c.isNvidiaServerSoftware ? "nvidia" : "sunshine";
    r["virtualDisplay"] = NvHTTP::getXmlString(serverInfo, "VirtualDisplayCapable") == "true";
    r["virtualDisplayReady"] = NvHTTP::getXmlString(serverInfo, "VirtualDisplayDriverReady") == "true";
    r["localIp"] = NvHTTP::getXmlString(serverInfo, "LocalIP");
    return r;
}

static void handle(const QJsonObject& q)
{
    QJsonObject r;
    const QString cmd = q["cmd"].toString();
    try {
        QSslCertificate cert(q["cert"].toString().toUtf8());
        uint16_t port = (uint16_t) q["port"].toInt(DEFAULT_HTTP_PORT);
        NvHTTP http(NvAddress(q["address"].toString(), port), (uint16_t) q["httpsPort"].toInt(0), cert, true);

        if (cmd == "ping") {
            r["version"] = VERSION_STR;
        }
        else if (cmd == "info") {
            QString si = http.getServerInfo(NvHTTP::NVLL_NONE, true);
            r = describe(si, NvComputer(http, si));
        }
        else if (cmd == "pair") {
            QString si = http.getServerInfo(NvHTTP::NVLL_ERROR);
            NvComputer c(http, si);
            QSslCertificate got;
            NvPairingManager pm(&c);
            switch (pm.pair(c.appVersion, q["pin"].toString(), got)) {
            case NvPairingManager::PAIRED:
                http.setServerCert(got);
                http.setHttpsPort(c.activeHttpsPort);
                si = http.getServerInfo(NvHTTP::NVLL_ERROR);
                r = describe(si, NvComputer(http, si));
                r["cert"] = QString::fromUtf8(got.toPem());
                break;
            case NvPairingManager::PIN_WRONG:
                throw GfeHttpResponseException(1001, "wrong pin");
            case NvPairingManager::ALREADY_IN_PROGRESS:
                throw GfeHttpResponseException(1002, "another pairing is in progress");
            default:
                throw GfeHttpResponseException(1003, "pairing failed");
            }
        }
        else if (cmd == "apps") {
            QJsonArray a;
            for (const NvApp& app : http.getAppList()) {
                a.append(QJsonObject {{"id", app.id}, {"name", app.name}, {"hdr", app.hdrSupported}});
            }
            r["apps"] = a;
        }
        else if (cmd == "art") {
            QImage img = http.getBoxArt(q["app"].toInt());
            if (img.isNull()) {
                throw GfeHttpResponseException(404, "no artwork");
            }
            if (img.height() > 480) {
                img = img.scaledToHeight(480, Qt::SmoothTransformation);
            }
            if (!img.save(q["path"].toString(), "PNG")) {
                throw GfeHttpResponseException(500, "could not save the artwork");
            }
        }
        else if (cmd == "quit") {
            http.quitApp();
        }
        else if (cmd == "get") {   // PlayNow Host extras (/playnow/…): answered as text
            QString path = q["path"].toString();
            if (!path.startsWith("playnow/")) {
                throw GfeHttpResponseException(400, "not allowed");
            }
            r["text"] = http.openConnectionToString(http.m_BaseUrlHttps, path, q["args"].toString(), 8000, NvHTTP::NVLL_ERROR);
        }
        else {
            throw GfeHttpResponseException(400, "unknown command");
        }
        r["ok"] = true;
    } catch (const GfeHttpResponseException& e) {
        r = QJsonObject {{"ok", false}, {"code", e.getStatusCode()}, {"error", e.getStatusMessage()}};
    } catch (const QtNetworkReplyException& e) {
        r = QJsonObject {{"ok", false}, {"code", -((int) e.getError())}, {"error", e.getErrorText()}};
    } catch (const std::exception& e) {
        r = QJsonObject {{"ok", false}, {"code", 500}, {"error", QString(e.what())}};
    }
    r["id"] = q["id"];
    emitLine(r);
}

void start(QObject* parent)
{
    // Requests block for up to a few seconds (pairing: until the PIN is typed), so give each its own thread
    QThreadPool::globalInstance()->setMaxThreadCount(24);
    IdentityManager::get()->getSslConfig();

    QThread* reader = QThread::create([] {
        std::string line;
        while (std::getline(std::cin, line)) {
            QJsonObject q = QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
            if (q.isEmpty()) {
                continue;
            }
            QThreadPool::globalInstance()->start([q] { handle(q); });
        }
        // The PlayNow Stream window is gone. Pending pairing requests would keep us alive, so leave right away.
        // (short ones may still answer)
        QThreadPool::globalInstance()->waitForDone(2500);
        fflush(stdout);
        _Exit(0);
    });
    reader->setParent(parent);
    reader->start();
}
}
