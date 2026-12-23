# Platform capabilities

What each platform lets an application do, and the way we use. "Extension" means our GNOME Shell extension (D-003).

## Capture

macOS (ScreenCaptureKit, macOS 14.4+) supports everything in the Windows column except scrolling capture, after the user has granted the "Screen Recording" permission (D-002). Window, region and screen capture are built (D-047): ScreenCaptureKit freezes every monitor and every window alone, the app's own overlay picks above the menu bar.

| Capability | Windows | GNOME / Wayland | Hyprland (D-031) | Other wlroots (Umbriel, Sway, ...) | Other Wayland (KDE, ...) |
|---|---|---|---|---|---|
| Full screen, one monitor | Windows API | Extension or Screenshot portal | wlr-screencopy | wlr-screencopy | Screenshot portal (D-032) |
| Free area | Freeze full screen, select in overlay | Same, via extension or portal image | Same, app's own overlay | Same, app's own overlay | Same, from the portal picture |
| Single window, clean edges | DWM extended frame bounds + Windows.Graphics.Capture (D-022) | **Extension** (offscreen render of the window actor) | **hyprland-toplevel-export** + window list from the control socket | Umbriel, Sway 1.12: **ext-image-copy-capture** + window list from the control socket (D-053); others not possible (no window positions for apps) | not possible (KWin ScreenShot2 only for KDE's own tools) |
| Single window, fallback | — | ScreenCast portal, window source (extra dialog every time) | — | ScreenCast portal (dialog every time, not used) | Same |
| Window under mouse (hover highlight) | yes | **Extension only** | yes, from the window list | Umbriel, Sway: yes | no |
| Transparent rounded corners | Windows 11: yes (DWM) | yes, the client draws them with alpha | client-drawn corners yes; Hyprland's own rounding is expected not to be in the buffer (Q-21, Q-24) | client-drawn only | — |
| Hidden or overlapped window | yes (capture API) | yes, offscreen render ignores overlaps | yes, the export renders the window alone | Umbriel, Sway: yes | — |
| Menus / tooltips of a window | yes | not in the PoC (they are separate surfaces) | no (separate surfaces) | — | — |
| Scrolling capture | possible (input injection) | practically impossible (no input injection) | practically impossible | practically impossible | practically impossible |
| Mouse cursor in the image | yes | yes (extension can composite it) | yes (protocol option, not used) | yes | portal option |
| Overlay above all windows | top-most window | extension draws it | wlr-layer-shell via LayerShellQt, else full screen | same | full screen |
| Video of a monitor (F-50, D-039) | Windows.Graphics.Capture, continuous | Mutter screen cast (`RecordArea`) after the extension's pick, PipeWire | wlr-screencopy, frame by frame | wlr-screencopy, frame by frame | ScreenCast portal (dialog), PipeWire |
| Video of one window | Windows.Graphics.Capture, continuous | Mutter screen cast (`RecordWindow`) of the window the extension's pick names, PipeWire | hyprland-toplevel-export, frame by frame | not possible | ScreenCast portal, window source (dialog) |
| Pointer in videos | `IsCursorCaptureEnabled` | embedded by Mutter (`cursor-mode`) | `overlay_cursor` | `overlay_cursor` | portal `cursor_mode` |
| Keep the recording indicator out of the video | `WDA_EXCLUDEFROMCAPTURE` | window recordings: yes; monitor recordings show it and GNOME's own sharing indicator (Q-31) | window recordings: yes; monitor recordings: no protocol for it, the indicator sits on another monitor or is a small layer surface (Q-31) | same | no |

## System integration

| Capability | Windows | GNOME / Wayland | Hyprland |
|---|---|---|---|
| Global hotkey (e.g. Print), F-42 | `RegisterHotKey`; Windows 11 binds Print to the Snipping Tool by default; the user switches that off (D-035) | Extension keybinding; GNOME binds Print to its own screenshot UI (Q-14) | `bind` in hyprland.conf running the command line (F-48, D-034), e.g. `snapslash --capture-region` |
| Tray icon | yes | Only with the AppIndicator extension (installed on Zorin by default) | with a bar that has a tray (Waybar) |
| Clipboard with PNG | yes | yes (Wayland clipboard, also from the extension via `St.Clipboard`) | yes (Wayland clipboard) |
| Start with session | Autostart / registry | XDG autostart `.desktop` file | `exec-once` in hyprland.conf |

## Known limits on Hyprland and other wlroots desktops

- Wayland itself forbids nothing; each compositor decides what it offers apps. Hyprland offers more than GNOME (window contents and a window list), and so do Umbriel and Sway 1.12 (D-053); others only monitor pictures.
- Sway draws window pictures at scale 1, also on monitors with a higher scale (wlroots 0.20); Umbriel at the monitor's scale.
- Hyprland's permission system (`ecosystem:enforce_permissions`, off by default) asks before the first capture or needs a `permission = <binary>, screencopy, allow` rule; on NixOS the binary path is in the Nix store.
- No stacking order in Hyprland's and Umbriel's window lists; the app approximates it (D-031, D-053).
- Without LayerShellQt the overlay is a full-screen window; compositors may animate it.
- Global keys: apps get none; captures are bound to keys in hyprland.conf through the command line (D-034). The countdown is cancelled by clicking it, not with Escape; so the click cannot be switched off there (D-040), but the countdown can be moved to a corner.

## Known limits on GNOME / Wayland

- Everything window-related depends on the extension. Without it, only the portal paths remain.
- The JavaScript API of GNOME Shell changes between major versions. The extension declares the versions it supports in `metadata.json` (46 to 51, Q-05); GNOME refuses to load it on any other version.
- Fractional scaling: the window texture has the window's resource scale. Crop coordinates are converted from logical to texture pixels (see the PoC).
