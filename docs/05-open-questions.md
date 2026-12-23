# Open questions

| # | Question | Current assumption | Blocks |
|---|---|---|---|
| Q-05 | Which GNOME versions does the extension support? | 46 to 51 in `metadata.json` (2026-12-21, for Bluefin). Tested on 46 only; 47 to 51 checked against the porting guides on gjs.guide and against the GNOME Shell and Mutter 51 sources, since the guides miss changes: `vertical` on `St.BoxLayout` removed in 51 (now `orientation`), `global.display.set_cursor()` removed in 50 (now `set_cursor_type()` on the overlay), `Clutter.get_default_backend()` removed in 51. The first try on Bluefin (GNOME 51) left the overlay on screen without keyboard; the overlay now always closes and releases its grab, even when a call fails. Each new version is added after reading its porting guide | metadata.json |
| Q-07 | Should menus and tooltips of the picked window be included? | not in the PoC | window capture |
| Q-12 | OCR for text replacement (F-29): in v1 or later? Tesseract or Windows OCR? | later; v1 is manual | F-29 |
| Q-13 | Save editable projects (image + annotations) to continue later? | not in v1, but the model allows it (D-012) | file format |
| Q-14 | GNOME binds Print, Shift + Print and Alt + Print to its own screenshot UI. How does the extension take them over? | the extension empties GNOME's three bindings (`org.gnome.shell.keybindings`) while it is enabled and restores them on disable; a setting can turn this off | F-42 on GNOME |
| Q-19 | Replaced text on a photo or gradient: fill with the main colour (now) or blur the area under the new text? | fill; blur as an option later | F-29 |
| Q-17 | Bundle the Inter font (SIL Open Font License) with the app, so Windows and macOS look like the design? | yes, before the first Windows/macOS build | packaging |
| Q-20 | A capture started while the activities overview is open shows the overview in the frozen picture, but window mode highlights the windows at their real places. Close the overview before freezing? | rare: the app hides itself first and the overview is usually closed; not handled yet | F-02 on GNOME |
| Q-23 | Rotated monitors (Wayland output transform) on Hyprland and Sway: is the frozen picture already upright? | not handled; untested | D-031 |
| Q-24 | Hyprland rounds window corners only when composing (decoration:rounding); round the capture like on Windows 11 (D-022)? | no: square, as the window buffer is | D-031 |
| Q-25 | Sign releases (minisign signature checked by the app, Windows code signing against SmartScreen)? | not yet: SHA-256 from the same release (D-037) | trust in updates |
| Q-28 | Does Qt Multimedia's FFmpeg build encode H.264 on every Linux machine (software encoder, or VA-API only)? | no software encoder in Qt 6.8.3 from aqt (2026-11-11): only `h264_vaapi` and `h264_nvenc`, so it needs the graphics card. Still to check on Zorin (VA-API) and NixOS (nixpkgs' FFmpeg, perhaps with x264); without an encoder the app says so. The AppImage changes nothing here: it uses the system's libva and driver (D-041); without a GPU, as in a build container, it has no H.264 encoder either (2026-11-12). On Windows Qt 6.8.3 offers H.264 (seen on the x64 and ARM64 CI runners, 2026-11-11). If too many Linux machines lack one: bundle OpenH264 or encode with a system FFmpeg | F-50 on Linux |
| Q-30 | A window resized during the recording: scale it into the start size (black bars), or crop? | scale, keeping the aspect ratio | F-50 |
| Q-31 | Monitor recordings on Wayland: no protocol keeps the indicator out of the video. Show it only in the tray and on other monitors, or accept it in the video? | a small layer surface in the top right corner, on a monitor that is not recorded if there is one, else shown in the video; stop also via tray or command. Without LayerShellQt (Ubuntu builds) the compositor places it, Sway in the middle. On GNOME the app's indicator is a normal window wherever Mutter places it, and GNOME's own sharing indicator is in the top bar; both show in monitor recordings | F-50 on Hyprland, Sway, GNOME, portal |
| Q-32 | Series of captures (F-52) started from the top bar: should the window stay hidden between captures, so the next one can follow with a hotkey without the window in the way? | no: the window comes back as before a capture; from the tray or a hotkey it stays hidden | D-040 |
| Q-33 | Does the static AppImage runtime start on Ubuntu 24.04, Zorin 18 and Fedora without extra packages (no libfuse2), and does Ubuntu's AppArmor rule on user namespaces get in the way? | yes: it starts with `/dev/fuse` and without libfuse2, and unpacks itself where FUSE is missing (`--appimage-extract-and-run`; build container, 2026-11-12); still to check on the real systems | D-041, step 4 |
| Q-36 | Sign and notarise the macOS app with an Apple Developer ID (about 99 USD per year)? Needed for the screen recording permission to survive updates (D-002) and to open a download without the detour through the privacy settings | not yet: ad-hoc signature until the capture backend works (D-046) | macOS releases |
| Q-37 | Image size (F-13) with a different aspect ratio: also offer stretching to the size, besides filling and cutting at the anchor? | no: stretching distorts text and UI; ask again if a project needs it | D-050 |
| Q-38 | Qt 6.12 is the last version for Windows 10. Drop Windows 10 with the next Qt version, or stay on 6.12 without further open-source fixes? | drop it; decide when the next Qt version is out | Windows, D-052 |
| Q-39 | Videos of single windows through ext-image-copy-capture, so they work on Umbriel and Sway too? | not yet: `WaylandStream` only knows hyprland-toplevel-export | F-50, D-053 |
| Q-40 | Window capture on compositors that offer ext-image-copy-capture but no window positions (labwc, COSMIC): pick from thumbnails instead of on the frozen screen? | no, until someone needs it | D-053 |
| Q-41 | Does window capture work on a real Umbriel desktop (graphics card, several monitors)? | expected; tested headless only. The reporter of issue #50 will try a build | D-053 |
| Q-35 | Linux on ARM64 (AppImage for aarch64)? | later, when someone needs it; Qt 6.12 offers linux_gcc_arm64 | D-041 |

## Resolved

| # | Question | Resolution | Recorded in |
|---|---|---|---|
| Q-16 | Default global hotkeys on macOS (no Print key; Cmd + Shift + 3/4/5 belong to the system)? | Cmd + Shift + 6 (last mode), 7 (screen), 8 (active window), 9 (region), changeable in the settings (2026-11-13) | D-048 |
| Q-34 | Can LayerShellQt be built against Qt 6.8.3 and shipped in the AppImage, so overlay and indicator are layer surfaces on Hyprland and Sway? | yes: `scripts/build-appimage.sh` builds LayerShellQt 6.3.5 with ECM 6.10; in a headless Sway the AppImage's overlay is a layer surface, not a window (2026-11-12). Since D-052 LayerShellQt 6.8.4 with ECM 6.33 against Qt 6.12.1 | D-041 |
| Q-27 | GNOME video: may the extension open a Mutter screen cast (`org.gnome.Mutter.ScreenCast`, `RecordWindow` / `RecordMonitor`) and hand the PipeWire stream to the app? Can the top bar indicator be kept out of monitor recordings? | Mutter's screen cast is open to every session client: the extension picks and hands out the window's id, the app records it itself (spike in a headless GNOME Shell 46, 2026-11-11). GNOME's own sharing indicator stays in monitor recordings | D-039 |
| Q-06 | Distribute the extension via extensions.gnome.org, or only together with the app? | together with the app: the AppImage carries it and installs it after the user agreed (2026-11-12) | D-041 |
| Q-26 | Ship the GNOME extension with the releases, so a downgrade on GNOME takes the matching extension along? | yes: inside the AppImage; an update or downgrade replaces it with the app's version (2026-11-12) | D-041 |
| Q-29 | Trimming (F-51): re-encode the chosen range (frame-exact, slower) or cut at key frames without re-encoding (fast, about 1 s exact)? | re-encode, exact to the frame: the part is played at 4 times the speed into the encoder (2026-11-11) | D-039 |
| Q-02 | Language of the user interface? | German (Switzerland), no "ß", and English since 2026-11-04; chosen in the settings, by default the system's language | D-038 |
| Q-03 | Name of the product? | "Snapslash", with the logo of two frame corners and a slash (2026-11-03, issue #16) | D-036, D-007 |
| Q-15 | Windows 11 opens the Snipping Tool on Print. Ask users to switch that off, or use a low-level keyboard hook? | `RegisterHotKey`, no hook; a note once at start and in the settings, with a button to the Windows setting (2026-10-27) | D-035 |
| Q-22 | Use ext-image-copy-capture (compositor-neutral, also windows) instead of wlr-screencopy and hyprland-toplevel-export? | Yes for windows on Umbriel and Sway (2026-12-23); monitors and Hyprland keep their protocols | D-053 |
| Q-21 | Do window capture and the layer-shell overlay work on a real Hyprland? | Yes: a user on NixOS with Hyprland reported "everything works now, even screen capture", saving included (2026-10-27, issue #11) | D-031 |
| Q-18 | How does the user change the order of numbered frames? | Drag entries in the object list (2026-10-25) | 04-features.md F-24 |
| Q-01 | Technology of the app? | Qt 6 LTS (6.12 since D-052) with C++20 and Widgets; macOS added as third platform | D-013, D-002 |
| Q-04 | Feature scope? | Defined 2026-10-25: F-01–F-29 | 04-features.md |
| Q-11 | Which basics beyond the original list? | Clipboard, save with naming scheme, arrows, tray icon (F-40, F-41, F-44, F-45), shortcuts after WinSnap (F-42, F-46, F-47); no shadows | 04-features.md, D-004 |
| Q-08 | Does a hotkey for "capture without picking" count as user interaction? | Yes, if the extension owns the hotkey; D-Bus callers always get the overlay (hotkeys re-added 2026-10-25) | D-011 |
| Q-10 | How do we handle the soft, asymmetric window outline (PoC finding 2)? | Crop to the opaque core, hard edges everywhere; shadows come from the pages' CSS | D-010 |
| Q-09 | How do we remove the shadow residue in the rounded corners (PoC finding 1)? | Flood fill from each corner through low-alpha pixels, in the app | D-009 |
| — | Which Linux desktop? | GNOME on Wayland (Zorin OS, GNOME 46) | D-002 |
