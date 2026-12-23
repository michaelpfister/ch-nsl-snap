# Architecture

## Purpose

A screenshot tool for daily work on Windows, macOS and Linux with GNOME or Hyprland (Wayland). The reference is WinSnap, whose strongest feature is capturing **one window** cleanly: nothing from neighbouring windows or the desktop, clean edges and transparent rounded corners. No shadow is added: the instruction pages add it via CSS (D-004). Captures can be annotated, copied to the clipboard and saved with a naming scheme.

The development machine is Zorin OS with GNOME Shell 46 on Wayland.

## Guiding principle: capture is platform-specific, everything else is shared

Capturing is the only part that differs fundamentally between platforms. Wayland in particular does not let normal applications see other windows (see [03-platform-capabilities.md](03-platform-capabilities.md)). The app is therefore split into a **capture backend** per platform and a **shared core** that never knows where an image came from.

| Concern | Windows | macOS | GNOME (Wayland) | Hyprland and other wlroots (D-031) | Fallback (any Wayland desktop, D-032) |
|---|---|---|---|---|---|
| Window capture | Windows API (DWM/Graphics Capture) | ScreenCaptureKit | Snapslash Shell extension (D-Bus) | hyprland-toplevel-export (Hyprland), ext-image-copy-capture (Umbriel, Sway; D-053) | not available |
| Full screen / area | Windows API | ScreenCaptureKit | Shell extension, or Screenshot portal | wlr-screencopy | Screenshot portal |
| Window list / geometry | Windows API | ScreenCaptureKit (`SCShareableContent`) | Shell extension | the compositor's control socket (Hyprland, Umbriel, Sway) | not available |
| Overlay | the app's own | the app's own | the extension's | the app's own, as a layer surface | the app's own |

On Linux the backend is chosen at start (`createCaptureBackend`): GNOME keeps the extension; otherwise `WaylandBackend` if the compositor offers wlr-screencopy, else `PortalBackend`.

The app is C++20 with Qt 6.12 Widgets (D-013).

## Components

```
                ┌──────────────────────── Snapslash app (shared core) ──────────────────────┐
 user ─button─▶ │ Capture service ──▶ Crop & clean (D-009, D-010) ──────────▶ Editor ──▶ Export│
                │       │                                                    (annotate)  (file, clipboard)
                │       ▼                                                                    │
                │  CaptureBackend interface                                                   │
                └───────┬───────────────────────────────┬──────────────────────┬─────────────┘
                        │                               │                      │
                 Windows backend               GNOME backend            Wayland backend           Portal backend
               (Win32 / DWM APIs)        D-Bus ─▶ Shell extension    wlr-screencopy,           xdg-desktop-portal
                                              (runs inside           hyprland-toplevel-export, (Screenshot)
                                               gnome-shell)           Hyprland socket
```

### Capture backends

Each backend delivers a **capture result**: a PNG/RGBA image with alpha, plus metadata (window title, application id, geometry in logical pixels, scale factor). Shadows are never part of the image, neither from the system nor from the app (D-004).

### GNOME Shell extension

- A small extension (`gnome-extension/nsl-snap@netslash.ch/`) runs inside GNOME Shell. Only code there can enumerate windows and read their contents on Wayland.
- It owns the D-Bus name `ch.netslash.Snap.Shell` and exports `ch.netslash.Snap1` at `/ch/netslash/Snap`.
- Every capture method is **interactive**: the user must select a window or a region in the overlay. No caller can silently grab screen contents (D-003).
- The capture uses the same path as GNOME's own screenshot UI: `MetaWindowActor.paint_to_content()` renders the window offscreen into a texture with alpha. Overlapping windows therefore do not matter. The extension can crop the texture to the window's frame rectangle (D-005), but the app requests the whole buffer and crops to the window's opaque core itself (D-010).
- Freeze first (D-011, since 2026-10-25): `Capture` (API version 2; 3 adds `region-select`, D-023; 4 the screen mode, D-024; 5 `delay` with a countdown, D-025; 6 `hints`, the overlay's texts in the app's language, D-038; 7 `countdown-position` and `countdown-click`, D-040) takes a picture of the whole stage (`Shell.Screenshot.screenshot_stage_to_content()`) and renders every pickable window offscreen at the same moment (`overlay.js`, `freeze()`). The overlay then shows the frozen picture; the user picks a window (W) or drags a region (R) on it (D-021). Window captures come from the frozen window render, region captures are cut from the frozen stage picture. `PickWindow` (version 1) remains as `Capture` in window mode for the PoC client.
- Planned (D-011): the global hotkeys (F-42), which the extension will own and hand to the app. A D-Bus caller can only open the overlay.
- The extension stays as thin as possible: pick, capture, return PNG bytes. All logic belongs in the app, because extension code has to be adapted to new GNOME versions.

### Windows backend

- `src/capture/windows/` (D-022). `WgcCapture` (C++/WinRT, no Qt) lists the pickable windows and freezes them: one Windows.Graphics.Capture frame per window, in parallel, kept on the GPU. `src/capture/CaptureOverlay` is the overlay the app draws itself (one window per monitor, frozen picture, window highlight or region with magnifier, D-023; shared with macOS, D-047), driven by `RegionSelector`. `WindowsBackend` ties both together and crops the picked window to its DWM frame.
- The app is per-monitor DPI aware (Qt's default), so Win32 reports physical pixels; `PickGeometry` converts between them and the overlay's logical pixels.

### macOS backend

- `src/capture/macos/` (D-047). `MacCapture` (Objective-C++, `.mm`, behind a plain C++ header) freezes every monitor and every normal window of other apps with ScreenCaptureKit (`SCScreenshotManager`), all requests at once; each window alone, without shadow and with transparent corners. The order of the windows (topmost first) and their frames come from Core Graphics' window list. It also lifts the overlay windows above the menu bar and the Dock.
- `MacBackend` ties the freeze to `CaptureOverlay`, as on Windows. Qt's screens are in points, so `PickGeometry::nativeLayout` builds pixel coordinates as on Wayland.
- Needs the "Screen Recording" permission; without it the backend asks macOS once and says where to switch it on.
- Videos (D-049): `MacCapture::Stream` (an `SCStream` per window or monitor), driven by `src/recording/macos/MacRecordingBackend`; the pick is `MacBackend::pickForVideo`.

### Wayland backend (Hyprland, Sway & co.) and portal backend

- `src/capture/wayland/` (D-031). `WaylandConnection` uses Qt's Wayland connection with an event queue of its own, so the app can bind the compositor's protocols and wait for their answers without Qt's event loop. `WaylandFreeze` copies every monitor (wlr-screencopy) and every visible window (hyprland-toplevel-export or ext-image-copy-capture, D-053) into shared memory at the same moment. `WindowList` asks the compositor's control socket which windows are visible, and where: `HyprlandIpc`, `UmbrielIpc` or `SwayIpc`. `WaylandBackend` ties them together with the shared `CaptureOverlay`, like the Windows backend; `LayerShell` makes the overlay and the countdown layer surfaces when the app is built with LayerShellQt.
- The protocol files are in `protocols/`; CMake runs `wayland-scanner` on them.
- `src/capture/portal/PortalBackend` (D-032): the Screenshot portal's picture as the freeze, region and screen in the same overlay.
- Wayland has only logical coordinates; `PickGeometry::nativeLayout` builds physical "native" ones for the overlay.

### Video recording (D-039, in progress)

- `src/recording/`: `RecordingBackend` (interface and choice per platform), `RecordingController`, `VideoEncoder`, `RecordingIndicator`, `VideoFrames` (sizes, fitting a resized window), `TrimWindow` with `TrimTimeline` and `VideoTrimmer` (F-51, done); `wayland/WaylandRecordingBackend` and `wayland/WaylandStream` for Hyprland and wlroots (step 1, done); `windows/WindowsRecordingBackend` with `WgcCapture::Stream` for Windows (done); `gnome/GnomeRecordingBackend` and `pipewire/PipeWireStream` for GNOME (done; PipeWireStream serves the portal later too). The pick reuses the capture overlay; after it, a `RecordingBackend` per platform delivers a stream of `QVideoFrame`s with timestamps instead of one image: frame by frame with wlr-screencopy and hyprland-toplevel-export on Wayland, a continuous Windows.Graphics.Capture frame pool on Windows, a PipeWire stream on GNOME (opened by the extension) and from the ScreenCast portal.
- Shared: `RecordingController` (countdown, limit of 10 minutes, stop from the indicator, tray, hotkey or command line), `VideoEncoder` (Qt Multimedia, `QMediaRecorder` with `QVideoFrameInput`, MP4/H.264, 30 fps), the recording indicator, the trim window (F-51) and saving with the naming pattern.
- Videos never go through the image editor.

### Shared core

Skeleton since 2026-10-25, with the approved design (D-014): top bar with capture modes, timer, undo/redo, copy and save; tool rail; properties panel; status bar; the shortcuts of F-46 that already have a function; editor view with drag & drop and paste; GNOME backend, window crop and corner cleanup in C++ (`src/imaging/WindowImage`, same result as the PoC client, pixel for pixel). Since then: crop (F-12), frames, numbered frames, dim background, pixelate/blur, replace text, free text (F-25), text marker (F-28) and arrows (F-44), and the colour popup with colour wheel, hex code and eyedropper (D-027, `src/ui/ColorWheel`, `src/ui/ColorPopup`, `src/app/ColorRow`). Region capture and window capture on a frozen screen (F-02, F-03, D-011) on GNOME. Window and region capture on Windows (D-022), region by two clicks with a magnifier (D-023), screen capture on GNOME and Windows (D-024), delayed capture with a countdown (D-025). Window, region and screen capture on Hyprland, region and screen on other Wayland desktops (D-031, D-032). Window, region and screen capture on macOS (D-047). Still to come: global hotkeys on macOS, more settings, tray icon. Feature scope in [04-features.md](04-features.md).

The editor is object-based (D-012): the captured image stays unchanged, annotations are objects with properties, every change is an undoable command, pixels are only computed on render and export.

- `EditorScene` (a `QGraphicsScene`) is the document: base image, annotation items, the undo stack, and `renderImage()` for export.
- `EditorView` turns mouse input into commands: drawing with the active tool, moving (one `MoveItemsCommand` per drag). It also owns the zoom (D-017): fit mode that follows resizes, steps, Ctrl + wheel and pinch around the pointer, crisp pixels at high zoom, panning with Space + drag or the middle button.
- Annotation items derive from `RectItem` (rectangle, eight handles, moving, staying inside the image, creation order, label for the object list): `FrameItem` (frames, numbered frames), `RedactItem` (pixelate/blur, D-018) `ReplaceItem` (replaced text, D-019, with `imaging/TextSample` for recognising the original) `MarkerItem` (text marker, D-028), `ArrowItem` (arrow with two end handles, D-028) and `TextItem` (free text, D-026, edited on the canvas through a child `QGraphicsTextItem`; the view turns each edit into one undo step). They paint themselves and push their own resize commands. A numbered frame is a `FrameItem` with a badge position; its number is computed by the scene from the creation order (`FrameItem::order`), so it renumbers itself and survives undo.
- The dimmed background (F-27) is a document setting, not an object: `DimItem` sits between the base image and the annotations and paints a blurred copy of the image (`imaging/Blur`, cached per radius) plus a dark veil, clipped to everything outside the frames. The scene caches the blurred image per radius and the finished layer per setting (D-016). It paints with `SourceAtop`, so transparent window corners stay transparent.
- The crop is a document setting too (D-020): the scene's crop rect, applied when exporting. The image size (D-050) replaces the base image by a resampled one (`imaging/Resample`) and moves and scales every annotation with it (`RectItem::Geometry`), as one undo step.
- `Commands.h` holds all undo commands; commands that take items out of the scene own them.
- The properties panel shows the style of the selected frames, or the style for new ones, and pushes `SetFrameStyleCommand`s (slider drags merge into one step).

## Repository layout

| Path | Contents |
|---|---|
| `docs/` | This documentation |
| `CMakeLists.txt`, `src/` | The app (C++20, Qt 6.12, D-013) |
| `src/app/` | Main window, top bar, tool rail, properties panel, shortcuts, global hotkeys on Windows (`GlobalHotkeys`, D-035), settings (`Settings`, stored with QSettings; `SettingsDialog`, an overlay in the window, D-044), the GTK theme check at start (`PlatformTheme`, D-033), the command line (`CommandLine`, F-48), the hand-over to a running app (`SingleInstance`, D-034), and the AppImage's self-setup (`LinuxIntegration`: menu entry, icon, `~/.local/bin/snapslash`, the GNOME extension; `GnomeExtensionSetup`: its dialog, D-041) |
| `src/capture/` | `CaptureBackend` interface, `PickGeometry`, and the platform backends (`gnome/`, `windows/`, `wayland/`, `portal/`, `macos/`) |
| `protocols/` | Wayland protocol files for the Wayland backend |
| `flake.nix`, `nix/` | Nix package and development shell (NixOS) |
| `scripts/build-appimage.sh` (D-041) | The Linux AppImage of a release: the app, Qt with Qt Multimedia, LayerShellQt and the GNOME extension in one file (PipeWire and VA-API from the system) |
| `.github/workflows/` | CI (`ci.yml`), the release on a version tag (`release.yml`, D-037) and the AppImage build both call (`appimage.yml`, D-041) |
| `src/editor/` | Editor view (`QGraphicsView`), later the annotation items (D-012) |
| `src/ui/` | Theme (colour tokens, style sheet, light/dark), SVG icons (D-014), the app's own dialog (`AppDialog`, D-042), the moving mark (`LogoMark`, D-043), the system's animation setting (`Motion`) and light or dark (`ColorScheme`, D-045) |
| `translations/` | The English translation of the interface (`snapslash_en.ts`, D-038); `scripts/update-translations.sh` refreshes it |
| `resources/icons/` | Line icons, drawn with `currentColor`, and the logo (D-036) |
| `resources/ch.netslash.Snapslash.desktop` | Desktop entry for Linux, installed with the logo as icon (D-036) |
| `src/update/` | Updates and downgrades (D-037): `Version`, the GitHub releases (`Releases`), the check (`UpdateChecker`) and the self-replacement of the portable Windows version (`UpdateInstaller`, with `resources/update/swap-folder.ps1`); the dialog is `src/app/UpdateDialog` |
| `src/imaging/` | Image processing without UI: crop to the opaque core (D-010), corner cleanup (D-009), blur (D-016), resampling for the image size (D-050) |
| `tests/` | Qt Test unit tests, run with `ctest` |
| `gnome-extension/nsl-snap@netslash.ch/` | GNOME Shell extension (capture backend for GNOME) |
| `tools/nsl-snap-pick` | PoC command-line client for the extension |
| `scripts/` | Development helpers (install the extension, nested test shell) |
