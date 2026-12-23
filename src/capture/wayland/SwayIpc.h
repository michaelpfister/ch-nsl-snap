#pragma once

#include "capture/wayland/WindowList.h"

#include <QByteArray>

// Sway's control socket (the one `swaymsg` uses, the i3 protocol; D-053).
// Described in the manual page sway-ipc(7).
namespace SwayIpc {

// Message type: the tree of monitors, workspaces and windows.
constexpr uint32_t kGetTree = 4;

// True when the app runs inside Sway (SWAYSOCK).
bool isRunning();

// Sends a message without payload and returns the JSON answer; empty if the
// socket does not answer in time.
QByteArray request(uint32_t type);

// The windows the user can see, from the answer to kGetTree, topmost
// first: Sway lists floating windows from the bottom to the top, tiled ones
// never overlap. Needs Sway 1.12; older versions do not say which window is
// which in ext-foreign-toplevel-list.
QList<WindowList::Window> visibleWindows(const QByteArray &tree);

} // namespace SwayIpc
