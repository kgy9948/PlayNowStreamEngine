// PlayNow Stream: starts a session from a spec file (address, certificate, app) without searching for the PC first
#pragma once
#include <QJsonObject>
#include <QObject>
#include <atomic>

class NvComputer;
class Session;
class StreamingPreferences;

class PnsStream : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString pcName READ pcName CONSTANT)
    Q_PROPERTY(bool light READ light CONSTANT)

public:
    explicit PnsStream(QString specFile, StreamingPreferences* prefs, QObject* parent = nullptr);

    QString pcName() const { return m_Spec["name"].toString(); }
    bool light() const { return m_Spec["theme"].toString() == "light"; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void quitRunningApp();
    Q_INVOKABLE QString brand(QString text) const;
    Q_INVOKABLE void event(QString name, QString detail = QString());

signals:
    void sessionCreated(QString appName, Session* session);
    void failed(QString text);
    void appQuitRequired(QString appName);
    void ready(bool otherAppRunning);

private:
    void connectToHost(bool quitFirst);
    void createSession();

    QJsonObject m_Spec;
    StreamingPreferences* m_Prefs;
    NvComputer* m_Computer = nullptr;
    std::atomic<bool> m_Connected {false};
};
