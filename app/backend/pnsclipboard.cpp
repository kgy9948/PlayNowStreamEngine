#include "pnsclipboard.h"
#include "nvcomputer.h"
#include "nvhttp.h"

#include <QMutex>
#include <QThreadPool>
#include <QtDebug>

#ifdef Q_OS_WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif

namespace PnsClipboard
{
static constexpr int MaxChars = 512 * 1024;
static NvComputer* s_Computer;
static QMutex s_Lock;       // one transfer at a time
static QString s_Last;      // last text both sides have

static bool read(QString& out)
{
#ifdef Q_OS_WIN32
    // Password managers mark what they copy; never send that
    static UINT excluded = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    bool ok = false;
    for (int i = 0; i < 5 && !(ok = OpenClipboard(nullptr)); i++) {
        Sleep(20);
    }
    if (!ok) {
        return false;
    }
    ok = false;
    if (!IsClipboardFormatAvailable(excluded)) {
        if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
            if (const wchar_t* p = (const wchar_t*) GlobalLock(h)) {
                out = QString::fromWCharArray(p, (int) wcsnlen(p, GlobalSize(h) / sizeof(wchar_t)));
                ok = true;
                GlobalUnlock(h);
            }
        }
    }
    CloseClipboard();
    return ok;
#else
    return false;
#endif
}

static void write(const QString& text)
{
#ifdef Q_OS_WIN32
    std::wstring w = text.toStdWString();
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
    if (!h) {
        return;
    }
    memcpy(GlobalLock(h), w.c_str(), (w.size() + 1) * sizeof(wchar_t));
    GlobalUnlock(h);
    bool ok = false;
    for (int i = 0; i < 5 && !(ok = OpenClipboard(nullptr)); i++) {
        Sleep(20);
    }
    if (ok) {
        EmptyClipboard();
        ok = SetClipboardData(CF_UNICODETEXT, h) != nullptr;
        CloseClipboard();
    }
    if (!ok) {
        GlobalFree(h);
    }
#endif
}

void enable(NvComputer* computer)
{
    s_Computer = computer;
}

void push()
{
    if (!s_Computer) {
        return;
    }
    QThreadPool::globalInstance()->start([] {
        QMutexLocker locker(&s_Lock);
        QString text;
        if (!read(text) || text.isEmpty() || text.size() > MaxChars || text == s_Last) {
            return;
        }
        try {
            NvHTTP http(s_Computer);
            http.postText("actions/clipboard", "type=text", text.toUtf8());
            s_Last = text;
        } catch (...) {
            qInfo() << "The host did not take the clipboard (no permission or not supported)";
        }
    });
}

void pull()
{
    if (!s_Computer) {
        return;
    }
    QThreadPool::globalInstance()->start([] {
        QMutexLocker locker(&s_Lock);
        try {
            NvHTTP http(s_Computer);
            QString text = http.openConnectionToString(http.m_BaseUrlHttps, "actions/clipboard", "type=text", 3000, NvHTTP::NVLL_NONE);
            if (text.isEmpty() || text.size() > MaxChars || text == s_Last) {
                return;
            }
            s_Last = text;
            write(text);
        } catch (...) {
            qInfo() << "The host did not give its clipboard (no permission or not supported)";
        }
    });
}
}
