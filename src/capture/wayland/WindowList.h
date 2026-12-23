#pragma once

#include <QList>
#include <QRect>
#include <QString>

#include <cstdint>

// The windows on screen, for the pick in the overlay (D-031, D-053). No
// Wayland protocol tells an app where windows are, so the list comes from
// the compositor's own control socket: Hyprland, Umbriel or Sway.
namespace WindowList {

struct Window
{
    // How to ask the compositor for the window's contents: `identifier` for
    // the compositor-neutral ext-image-copy-capture (the window's name in
    // ext-foreign-toplevel-list), `handle` for hyprland-toplevel-export (the
    // lower 32 bits of the window's address). Only one of them is set.
    QString identifier;
    uint32_t handle = 0;

    QRect rect;       // logical pixels, desktop coordinates, without the compositor's border
    QString monitor;  // the monitor's name, e.g. "DP-1"
    QString title;
    QString appClass; // e.g. "org.gnome.Nautilus"
    // Never shown on a neighbouring monitor, also where `rect` reaches over
    // the edge (a column scrolled half out of view).
    bool staysOnMonitor = false;
};

// Whether windows can be captured here: the compositor has a socket we know
// and offers the protocol for the contents.
bool isAvailable();

// The windows the user can see right now, topmost first.
QList<Window> visibleWindows();

} // namespace WindowList
