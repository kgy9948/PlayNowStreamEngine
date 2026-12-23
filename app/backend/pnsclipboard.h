// PlayNow Stream: text clipboard shared with PlayNow Host / Apollo (/actions/clipboard).
// Sent when the stream gets the focus, fetched when it loses it.
#pragma once

class NvComputer;

namespace PnsClipboard
{
void enable(NvComputer* computer);
void push();   // this PC -> host
void pull();   // host -> this PC
}
