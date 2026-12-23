#pragma once

#include "capture/wayland/WindowList.h"

#include <QByteArray>

// Umbriel's control socket (the one the `umbriel` command uses, D-053):
// one JSON object per line in both directions.
// https://docs.noctalia.dev/umbriel/ipc/
namespace UmbrielIpc {

// True when the app runs inside Umbriel (its socket is there).
bool isRunning();

// Sends a query without arguments such as "windows" and returns the line
// with the answer; empty if the socket does not answer in time.
QByteArray request(const QByteArray &command);

// The windows the user can see, from the answer to "windows", topmost
// first. Umbriel lists the windows by how recently they had the focus, but
// reports no stacking order; it is approximated: an open scratchpad, then
// pinned windows, then full-screen and floating ones, then tiled ones.
QList<WindowList::Window> visibleWindows(const QByteArray &answer);

} // namespace UmbrielIpc
