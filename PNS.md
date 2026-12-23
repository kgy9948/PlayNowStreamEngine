# PlayNow Stream viewer (PlayNowStreamEngine)

A modified [Moonlight Qt](https://github.com/moonlight-stream/moonlight-qt) 6.2.0 used by
[PlayNow Stream](https://github.com/kgy9948/PlayNowStream) as its viewer. All changes are on the `playnow-stream` branch.
GPL-3.0, like Moonlight. It is not made or endorsed by the Moonlight project; please report problems with it to
[PlayNow Stream](https://github.com/kgy9948/PlayNowStream/issues).

## What was changed
- `PlayNowStreamView.exe bridge`: pairing, app list, artwork and quitting as JSON lines over stdin / stdout, without a window
  (`app/cli/pnsbridge.cpp`).
- `PlayNowStreamView.exe stream <pc> <app> --spec <file> [options]`: starts a session straight from an address, certificate and app id,
  shows a small connecting window (dark / light), reports events on stdout, and ends the session on `close` from stdin
  (`app/cli/pnsstream.cpp`, `app/gui/pns.qml`).
- Launch options understood by PlayNow Host and Apollo: virtual display and its scale.
- Text clipboard shared with PlayNow Host and Apollo (`app/backend/pnsclipboard.cpp`).
- A wrong PIN no longer blocks the next attempt, and hosts without `/unpair` report the real reason.
- No contact with Moonlight's servers (update check, gamepad list download, connection test) and no Discord status.
- Settings, identity and logs go to the folder in `PNS_DATA`; `PNS_LANG` sets the language, `PNS_DEVICE` the name shown on the host.

## Build (Windows)
Visual Studio 2022 Build Tools (C++), Qt 6.11 `msvc2022_64`, optionally jom:
```
git clone --recursive -b playnow-stream https://github.com/kgy9948/PlayNowStreamEngine.git
set QTDIR=C:\Qt\6.11.2\msvc2022_64
scripts\build-pns.bat
```
The result is `build\viewer`.
