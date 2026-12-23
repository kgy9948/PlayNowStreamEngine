// PlayNow Stream: JSON lines over stdin / stdout, used by PlayNowStream.exe (see PNS.md)
#pragma once
#include <QObject>

class NvComputer;

namespace PnsBridge
{
// Starts reading requests; quits the app when stdin closes.
void start(QObject* parent);
// One JSON object per line on stdout.
void emitLine(const QJsonObject& o);
}
