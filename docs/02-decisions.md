# Decisions

Each entry: context, decision, rationale, consequences. Entries marked **(assumption)** were taken provisionally and are listed again in [05-open-questions.md](05-open-questions.md).

---

## D-001 Build our own tool instead of using an existing one

**Context:** On Linux there are capable tools (Flameshot, Ksnip, GNOME's built-in screenshot UI, Spectacle on KDE), but none captures a single window as cleanly and with as many options as WinSnap does on Windows.
**Decision:** Build a new tool, but first prove with a PoC that clean window capture works on GNOME/Wayland (D-002).
**Rejected:**
- GNOME's built-in screenshot UI: has a window mode, but includes the client-side shadow, offers no effects, no annotation, no naming scheme.
- Flameshot/Ksnip: no real window capture on GNOME/Wayland (they only get the full screen through the portal).
**Consequences:** If the feature list later turns out to be close to Flameshot or Ksnip, a fork remains an option for the editor part.

## D-002 Target platforms: Windows, macOS, GNOME and Hyprland on Wayland

**Decision:** Windows 10/11, macOS 14.4 or later (14.0 until D-052), GNOME (46 and later) on Wayland and, since 2026-10-27, **Hyprland** on Wayland (D-031) are first-class. Other wlroots-based Wayland desktops (Sway, river, Wayfire, ...) get region and screen capture through wlr-screencopy (D-031), Umbriel and Sway 1.12 also window capture (D-053), all others the portal (D-032). X11 is not a goal.
**Rationale:** Windows and GNOME are in daily use. macOS was added on 2026-10-25 so that screenshots look the same on all platforms the team uses. Hyprland was added on 2026-10-27 because a team member uses it on NixOS (issue #11); it offers window capture to normal apps, so it gets the full feature set without an extension. KDE would allow more (KWin ScreenShot2), but nobody uses it here.
**Consequences (macOS):**
- Capture via ScreenCaptureKit: windows can be listed and captured individually, also when covered, without system shadow and with transparent corners. No extension needed. macOS 14 is required for `SCScreenshotManager`.
- The user grants the "Screen Recording" permission once; macOS 15 asks again periodically.
- The app must be signed and notarised (Apple Developer account, about 99 USD per year). The permission is tied to the signature, so unsigned builds lose it on every update.
- A Mac for building and testing is available in the office.

## D-003 Window capture on GNOME via our own Shell extension

**Context:** On Wayland, normal applications cannot see other windows. GNOME's own D-Bus screenshot interface (`org.gnome.Shell.Screenshot`) has been restricted to an allowlist since GNOME 41. The ScreenCast portal can stream a single window, but asks the user to pick it in a system dialog every time.
**Decision:** A small GNOME Shell extension does the picking and capturing and offers it over D-Bus.
**Rationale:**
- Only code inside GNOME Shell has access to window geometry and window contents.
- It allows the WinSnap workflow: hover, window is highlighted, click, done.
**Security:** Any process in the user session can call a D-Bus method. Therefore every capture method requires an **interactive pick** by the user, and there is no method that captures a window or lists windows without user interaction. This keeps the protection GNOME introduced in version 41.
**Rejected:**
- `org.gnome.Shell.Screenshot` in "unsafe mode": a debugging hack, resets on restart.
- ScreenCast portal as the main path: works without an extension, but the extra dialog for each capture is too clumsy. It remains the fallback.
**Consequences:**
- The extension must be installed once, and adapted when GNOME changes its JavaScript API (roughly once a year).
- It only works on GNOME.

## D-004 No shadows or backgrounds in the image

**Context:** The screenshots are used on instruction pages (e.g. knowit.unibe.ch), which add a shadow via CSS. A shadow baked into the image would double it.
**Decision:** A window capture is the bare window with an alpha channel: no system shadow, and the app adds no shadow, background or margin either. Transparent rounded corners are kept so the CSS shadow follows the window shape.
**Rationale:** System shadows differ per platform, toolkit and theme, and on Wayland they are part of the client's buffer (GTK). The page decides how the image is presented.
**Rejected:** An app-drawn shadow/background effect (former F-43): not needed, and harmful for the pages' own styling (2026-10-25).

## D-005 Crop to the frame rectangle

**Context:** A window's buffer can be larger than the visible window: GTK and libadwaita draw their shadow into transparent margins around the window (client-side decorations). GNOME's own window screenshot keeps those margins.
**Decision:** The extension crops the captured texture to the window's **frame rectangle** (`MetaWindow.get_frame_rect()`). For comparison, the PoC can also return the uncropped buffer (`crop: "buffer"`).
**Rationale:** The frame rectangle is exactly the visible window. Rounded corners inside it stay transparent because the client draws them with alpha.
**Consequences:** Windows that draw square corners (some Qt or Electron apps) and maximised windows come out square. That is correct, not a bug.

## D-006 The extension returns PNG bytes, it does not write files

**Decision:** `Capture` (formerly `PickWindow`, D-021) returns the PNG as a byte array over D-Bus. Saving, naming and copying to the clipboard is the app's job.
**Rationale:** Keeps the extension small and free of settings. Even a 4K window as PNG stays far below D-Bus message limits.

## D-007 Identifiers

**Decision:** App id `ch.netslash.Snapslash` (desktop entry, icon name, `QGuiApplication::desktopFileName`) and command `snapslash` (D-036). The internal identifiers keep the working title: extension UUID `nsl-snap@netslash.ch`, its settings schema `org.gnome.shell.extensions.nsl-snap`, D-Bus name `ch.netslash.Snap.Shell`, interface `ch.netslash.Snap1`, object path `/ch/netslash/Snap`, and the app's local socket `ch.netslash.Snap.sock` (D-034).
**Rationale:** Users never see the internal ones. A new extension UUID means installing the extension again, logging out and in, and losing its settings.
**Consequences:** Renaming them stays possible until the extension is published (Q-06); the app and the extension then change together.

## D-008 PoC client in Python

**Decision:** The PoC command-line client `tools/nsl-snap-pick` is written in Python with PyGObject, which is already present on GNOME systems.
**Rationale:** It only exists to test the extension. The technology of the real app is still open (Q-01) and does not have to be decided for the PoC.

## D-009 Clean the corners in the app

**Context:** The client-side shadow lies under the window. Inside the frame rectangle it shows through the transparent corner cut-outs with alpha up to about 25 % (PoC finding 1). Cropping cannot remove it.
**Decision:** After capture, the app clears shadow residue in each corner: starting at the corner pixel, a flood fill makes every connected pixel with alpha below 80 fully transparent, limited to a square of 24 logical px. Pixels at or above the threshold (the anti-aliased window edge) are kept. On by default; the PoC client has `--no-clean-corners` to compare.
**Rationale:** Simple, needs no knowledge of the corner radius, and leaves square corners untouched (an opaque corner pixel stops the fill at once). It is image processing and therefore belongs in the app, not in the extension (D-003, D-006).
**Rejected:** A geometric mask with a fixed radius: radii differ between toolkits and versions, and a wrong radius cuts into the window.
**Consequences:**
- The edge pixels kept still contain a little shadow. Not visible in practice.
- Windows with their own transparency near the corners (e.g. a translucent terminal) could lose low-alpha pixels in the corner squares. Accepted for now.

## D-010 Crop to the opaque core (hard edges)

**Context:** Toolkits draw a soft outline of about 1 logical px around the window. With Files it straddles the frame rectangle on three sides but lies completely outside it on the right, so a frame crop has three soft edges and one hard edge (PoC finding 2).
**Decision:** The app crops to the window's **opaque core**: for each side it takes the outermost line within 4 logical px of the frame edge whose middle half is fully opaque. All four edges are then hard; the rounded corners keep their anti-aliasing and are cleaned by D-009. If no opaque core is found (translucent windows), it falls back to the frame rectangle.
**Rationale:** Symmetric, clean edges regardless of how a toolkit aligns its outline. The soft outline is part of the system look, like the shadow, which the instruction pages add via CSS (D-004).
**Consequences:**
- The app requests the uncropped buffer from the extension (`crop: "buffer"`) and does all cropping itself. The extension's `frame` crop (D-005) stays available but the app does not use it.
- The image loses up to 1 logical px per side compared with the frame rectangle.
- The PoC client offers `--crop core` (default), `frame` and `buffer`.

## D-011 Freeze first, then select, in one capture overlay

**Context:** Screen and region capture (F-01, F-03), delayed capture (F-04) and global hotkeys (F-42, re-added on 2026-10-25 after first being dropped) also need the extension on GNOME. The user wants the screen to be frozen **at the moment of the capture** in every mode, so nothing changes while selecting (2026-10-25).
**Decision:**
- Every capture starts with a **freeze**: the extension takes a picture of the whole screen and, at the same moment, renders every window offscreen (`paint_to_content`, as GNOME's own screenshot UI does). Without delay this happens immediately; with a delay, the extension shows a countdown, hides it, and freezes when it reaches zero.
- Then the extension shows one overlay over the frozen picture, with three modes: **window** (hover and click; the image comes from the frozen window render, so it shows the window as it was at the freeze), **region** (drag a rectangle) and **screen** (click a monitor, or Enter for all monitors). Esc cancels at any time.
- Captures are started from the app or by a **global hotkey** (F-42). The app hides its own window before the freeze, so it does not appear in screen and region captures.
- The **global hotkeys** are registered by the extension itself (`Main.wm.addKeybinding`), never by a D-Bus caller. A key press is genuine user interaction, so a hotkey may capture without the overlay: Shift + Print captures the screen and Alt + Print the active window directly (after the countdown, if a timer is set). A D-Bus caller can still only open the overlay.
- After a hotkey capture the extension hands the image to the app over D-Bus and starts it if it is not running (D-Bus activation).
**Rationale:**
- Freezing first means open menus, hover states and tooltips are kept for region and screen captures, and a window looks exactly as at the moment of the capture.
- A D-Bus caller can only open the overlay; the image is returned only after the user's selection. D-003 holds.
**Consequences:**
- The extension grows from a picker to a small capture UI, but still contains no editing logic.
- A screen capture started from the app needs one click (or Enter); started by Shift + Print it needs none.
- Window captures still contain no popup menus or tooltips: they are separate surfaces (Q-07). With region capture they are included.
- The pointer is never composited into images (F-05). Videos show it (D-039).

## D-012 Object-based editor with a command stack

**Context:** Highlights must stay movable, resizable and restylable (F-21–F-24), callouts renumber themselves (F-24), the dim effect follows the highlights (F-27), and undo/redo must cover many steps (F-11).
**Decision:** The editor keeps the captured image unchanged as the base layer. Every annotation (frame, callout, text, marker, pixelate/blur area, replaced text, dim effect, crop) is an object with properties. Every change is a command on an undo stack. Pixels are only computed when rendering and exporting.
**Rationale:** Editing a pixel image directly would make later moves and restyling impossible and undo memory-hungry.
**Consequences:**
- Exported PNGs contain only the rendered result. Pixelated or blurred areas cannot be recovered from the export.
- The toolkit must offer a good 2D scene graph with hit testing, handles and blur effects. This argues for Qt (QGraphicsScene) in Q-01.
- An editable project format becomes possible later (Q-13).

## D-013 Qt 6 with C++ for the app

**Context:** Three platforms (D-002) with native capture APIs (Win32/WinRT, ScreenCaptureKit, D-Bus) and an object-based editor (D-012). The team knows web technology (TypeScript, React), not C++.
**Decision:** The app is written in **C++20 with Qt 6 Widgets**, built with CMake. The editor uses `QGraphicsScene`/`QGraphicsView`. Platform backends: C++/WinRT and DWM on Windows, Objective-C++ (`.mm`) with ScreenCaptureKit on macOS, QtDBus to the extension on GNOME. All platforms use the same Qt LTS version (6.12 since D-052, before that 6.8).
**Rationale:**
- One renderer on all platforms, so exported images are identical everywhere.
- `QGraphicsScene` provides selectable, movable, resizable items, hit testing and effects out of the box, which D-012 needs.
- C++ reaches all three native capture APIs directly, without bridges.
- The development is handed over to Claude; the team accepts learning C++ for its own changes later (2026-10-25).
**Rejected:**
- Tauri 2 with a TypeScript/React editor: familiar to the team, but three different web views (WebKitGTK on Linux is the weakest) and a Rust layer in between.
- Qt with QML: a JavaScript-like UI language, but still a new world for the team, and the editor's needs fit Widgets/`QGraphicsScene` better.
- PySide6 (Python): packaging and notarising Python bundles on three platforms is cumbersome, and the native capture APIs are only reachable via bridges.
- Transpiling TypeScript to C++: no usable tool exists.
**Consequences:**
- Qt 6.4 from the Ubuntu/Zorin packages is too old; Qt 6.12 LTS is installed separately (Qt online installer or `aqtinstall`) on every platform.
- Qt is used under the LGPL v3, linked dynamically.
- Code must stay readable for C++ newcomers: modern C++, Qt idioms, no template tricks, comments where Qt or platform APIs are not obvious.

## D-014 Own look: Fusion, a token-based style sheet and line icons

**Context:** The skeleton used Qt's default look. The team approved a design mockup (2026-10-25: top bar with capture modes, tool rail on the left, properties panel on the right, light and dark).
**Decision:**
- Qt's **Fusion** style on all platforms, overridden by one style sheet generated from colour tokens (`src/ui/Theme`). Light and dark follow the system setting and switch live.
- **Line icons** as SVG files in `resources/icons/`, drawn with `currentColor`; `src/ui/Icons` recolours them per theme and state.
- **Inter** as UI font where installed, otherwise the system font.
- Widgets are selected in the style sheet by object name (`#TopBar`, `#ToolRail`, `#PropertiesPanel`) or by a `role` property (`primary`, `secondary`, `segment`, `icon`, `section`, …), never by class alone, so new widgets do not change look by accident.
**Rationale:** The same look on Windows, macOS and GNOME, and a single place to change colours. The mockup can be followed closely without custom painting.
**Rejected:** Native styles per platform (three different looks, and GTK/libadwaita cannot be matched from Qt anyway); QML (D-013).
**Consequences:**
- The design mockup is the reference for later UI work: https://claude.ai/artifact/8EMjZ49MFf7EebwCPkaywZ (private, shared by the owner as needed).
- Inter is not bundled yet (Q-17).

## D-015 Annotation sizes in logical pixels; scale stored in the PNG

**Context:** HiDPI captures have 2 image pixels per logical pixel. A 3 px frame drawn in image pixels would look half as thick on such a capture as on a normal one.
**Decision:**
- Line widths, radii and later font sizes are set in **logical pixels** and multiplied by the image scale when drawn.
- The app writes the scale into the PNG's resolution (96 dpi × scale, e.g. 192 dpi for scale 2) and reads it back when opening a file. Files without it, or with odd values, count as scale 1.
**Rationale:** Frames look the same on every capture, and a saved HiDPI capture opens with the right scale again. Browsers ignore the PNG resolution, so the instruction pages are not affected.
**Consequences:** Images from other tools open as scale 1; their frames are then thinner relative to the content. Acceptable.

## D-016 Dim background: one switch and three blur levels; sliders in the advanced mode

**Context:** The first version of F-27 had a switch plus sliders for strength and blur. Blurring a HiDPI capture took about half a second in the debug build, on every slider step, so dimming felt slow (user feedback, 2026-10-25).
**Decision:**
- The switch in the tool rail always dims with **45 %** and **no blur**.
- While dimmed, three small buttons **above** the switch choose **no blur, light (1 px) or strong (3 px)**. The switch keeps its place, so dimming can be toggled without moving the mouse.
- The sliders for strength and blur are only shown in the **advanced mode**, a setting in the new settings dialog (F2, gear button in the top bar). Their changes apply when the slider is released.
- Performance: the blur reads memory in order (columns via a transposed copy) and is compiled with `-O2` even in debug builds; the blurred image is cached per radius and the finished dimmed layer per setting.
**Rationale:** Three fixed levels cover the instruction pages and keep them consistent; fine-tuning is rarely needed.
**Consequences:** Measured on a 2292 × 1318 capture: dimming 17 ms, the first use of a blur level about 100 ms (with a wait cursor), every later switch under 10 ms.
- The hole in the dim follows the **middle of each frame's line**, rounded like it, so the dim reaches under the line. Cut along the line's outer edge, both edges were antialiased at the same place and left a light seam around the frame, best seen on white backgrounds (issue #46, 2026-11-13; Windows and macOS alike; gone in 1.1.0-beta.1 on both).

## D-017 Zoom: fit mode that follows the window, steps, crisp pixels

**Context:** New images were shown at most at 100 % and never grew with the window, so details of a capture were hard to read on a laptop screen (user feedback, 2026-10-25).
**Decision:**
- **Fit mode** ("Einpassen", Ctrl+0, and a button next to the zoom controls that stays pressed while active): the image fills the editor area, also beyond 100 %, and follows every window resize. New images start in fit mode.
- Any manual zoom leaves fit mode: zoom buttons and steps (10 % … 800 %), Ctrl+Plus / Ctrl+Minus, Ctrl+wheel and touchpad pinch (proportional, around the pointer), the zoom menu (50/100/200/400 %, Ctrl+Alt+0 = 100 %).
- From two screen pixels per image pixel on, the image is drawn with **crisp pixels** (nearest neighbour) instead of a blurry upscale.
- Panning: scroll (Shift for sideways), middle button, or **Space + drag** for touchpads.
**Rationale:** Reading details needs large, sharp pixels; a window that is enlarged should show the image larger without an extra click.
**Rejected:** Capping fit mode at 100 %: that was the cause of the complaint.
**Consequences:** Small captures (e.g. a little dialog) appear magnified in fit mode; Ctrl+Alt+0 shows them at their real size. 100 % means logical size (D-015): a scale-2 capture at 100 % looks as on the screen it was taken from.

## D-018 Pixelate and blur replace the image pixels

**Context:** F-26 hides personal data (names, e-mail addresses, codes). The result must not be reversible from the exported image.
**Decision:**
- A pixelated or blurred area (`RedactItem`) is an object like a frame (movable, resizable, undoable), but it **replaces** the image pixels under it when drawn (composition mode "Source"), so nothing of the original shows through or remains in the PNG.
- Its rectangle and position are kept on **whole image pixels**, so no half-covered original pixel shows at the edges.
- Kinds: pixelate (block average) or blur (box blur, with some surrounding image so the edge is as soft as the middle). Three levels: light / medium / strong = 6 / 10 / 16 px blocks or 4 / 8 / 14 px blur radius (logical px, D-015). Default: pixelate, medium. Tool P; Alt while drawing gives blur.
- It lies above the dimmed background and darkens itself outside the frames, so the dim layer (computed from the original image) never paints over it.
**Rationale:** Covering the pixels is the only safe way; lightly pixelated text can stay readable, hence medium as default and a hint in the panel.
**Consequences:** The dim layer's blur can spread a few pixels of heavily blurred original just outside a pixelated area. Not readable; accepted.

## D-019 Replace text: fill with the background, draw the new text on the original's baseline

**Context:** F-29 version 1, without OCR (Q-12): replace names, e-mail addresses or codes in forms and dialogs.
**Decision:**
- Tool E: the user marks the text. The area (`ReplaceItem`) is filled with the **background colour** and so replaces the original pixels, like a pixelated area (D-018), whole pixels, above the dim layer.
- `imaging/TextSample` recognises from the marked area: background = most common colour along its edge; text colour = most common colour of the strongest text pixels; left edge of the text; **baseline** = the row where the number of text pixels drops most in the lower half (below it only descenders); top of the capitals with a low threshold; **font size** = (baseline − cap top) / 0.70.
- The new text is drawn with the **system UI font** by default (screenshots mostly show applications of the same system), left-aligned at the original's left edge, on its baseline. Font, size, bold, text and background colour can be changed in the panel; "Original neu erkennen" repeats the recognition.
- Right after drawing, the cursor is in the text field with the last text used (initially "Firstname Lastname"); typing merges into one undo step.
- If the area cuts the original text, the status bar says so, because the cut parts stay visible.
- The recognition is only trusted on a **plain background** (at least 60 % of the edge pixels share one colour) with text that stands out (under 45 % of the text box). Otherwise (photo, gradient) the area is filled with its main colour, the text is centred in a contrasting colour at the current size, and the status bar says so.
- The new text always stays **inside the filled area**: its baseline and left edge are clamped to the area, so letters never stand on the unchanged image (found when testing on a photo background, 2026-10-25).
**Rationale:** Flat backgrounds (forms, lists, dialogs) are the common case; there the result is indistinguishable from the original. Matching the baseline matters more for the look than the exact font.
**Consequences:** On gradients or images the fill is visible; blurring instead of filling would be an option there (Q-19). The exact font of the screenshot is not detected; the system font is a good default on the same system.

## D-020 Crop: a view on the unchanged image, confirmed with Enter

**Context:** F-12: crop the image, but keep the annotations outside so that undoing the crop restores them (D-012).
**Decision:**
- The crop is a **rectangle in image pixels** stored in the scene (`EditorScene::cropRect`), changed only through `SetCropCommand`. The base image is never cut: annotations keep their image coordinates, and pixelated areas or replaced texts still sample the original pixels around them.
- The crop is the **scene rect**. So the export contains exactly the cropped part, annotations stay inside it like at the image edge, and number badges move to a corner that is visible in the crop.
- Annotations **completely outside** the crop are hidden (not deleted): they disappear from the object list and from the numbering, and come back with undo or a larger crop. Partly covered ones stay and are cut at the edge.
- Tool C: the **whole image** is shown with the part to be cut away darkened. A drag outside the draft draws a new one, inside it moves it, the eight handles resize it; always whole pixels and inside the image. The panel shows the size and has "Zuschneiden" and "Ganzes Bild". Since 2026-11-28 (user feedback) width and height can also be **typed** in the panel, with a switch "Pixel | Verhältnis". **Pixel:** the draft gets that size, keeps its top left corner (moved back onto the image if it would stick out, at most the whole image) and is then moved on the canvas. **Verhältnis:** the numbers are an aspect ratio (1280 : 800 or 16 : 10); the draft is fitted to it at once (same centre and width where the image allows) and keeps it while drawn and resized: a corner handle against the opposite corner, an edge handle against the opposite edge, centred across it, always inside the image; the panel shows the resulting size. Enter in a field only takes the value, so it does not confirm the crop before the frame is in place.
- **Enter**, a double click in the draft or "Zuschneiden" confirm it as one undo step and return to the select tool; **Escape** discards the draft. Switching to another tool (or opening "Bildgrösse", D-050) also discards it: only an explicit confirmation crops (user feedback, 2026-11-28; it used to apply the draft).
- Outside the crop the editor shows the canvas colour, so the view matches the export. The fit mode (D-017) fits the crop.
**Rationale:** A crop is just another object in the object-based model (D-012); cutting pixels would make undo expensive and lose the annotations outside.
**Consequences:** While the crop tool is active, annotations cannot be selected, and hidden ones are not shown. Selection handles of an annotation at the crop edge are partly covered by the canvas.

## D-021 Region capture: drag, then confirm; one overlay for window and region

**Context:** F-03 on GNOME, the first part of the capture overlay of D-011 besides window capture (F-02).
**Decision:**
- The extension's new D-Bus method **`Capture(a{sv} options)`** (API version 2) freezes the screen and opens the overlay in the mode the app asks for (`mode`: `window` or `region`). The user can switch with **W** and **R**; the reply says which mode was used (`info.mode`), and the app takes that as the last used mode for Ctrl+N. `PickWindow` stays as `Capture` in window mode for the PoC client.
- **Region:** dragging draws the region on the frozen picture, the rest is darkened. A **click into the region, Enter or Space** captures it; dragging again starts a new one, **Backspace/Delete** discards it (F-47). A drag under 4 logical px counts as a click. A hint bar at the top of the primary monitor names the keys; F1 hides it. *(Replaced on 2026-10-26 by D-023: two clicks or a drag, captured without a confirmation step.)*
- **Escape or a right click** cancels in both modes.
- The region is cut from the frozen stage picture in physical pixels (logical × scale) and returned as PNG with the scale; the app opens it as it is, without the window cleanup of D-009/D-010.
- If the extension that is running is still version 1 (updated but not logged out yet), window capture uses `PickWindow` and region capture says that a new login is needed.
**Rationale:** Confirming separately (instead of capturing on release) lets the user check the region on the frozen picture first, as WinSnap does with Enter. One method with a mode keeps D-003 simple: every call ends in the overlay.
**Consequences:**
- Tested in a headless GNOME Shell 46 with injected input (2026-10-25): window and region, the freeze (a window moved during the overlay is captured where it was), Escape, right click, mode switch, Backspace, `PickWindow`, and the whole chain from the app (Ctrl+5 → region in the editor).
- The handles of the region cannot be dragged; a new drag replaces it. Arrow keys for pixel-exact positioning (F-47) are still open.

## D-022 Window capture on Windows: freeze every window with Windows.Graphics.Capture, pick in the app's own overlay

**Context:** F-02 on Windows. On Windows the app may enumerate and capture windows itself; there is no shell extension. The result must match GNOME: only the window, clean edges, transparent corners, as it was at the freeze (D-011), even if other windows cover it.
**Decision:**
- **Freeze:** when the capture starts (the app has hidden itself), `src/capture/windows/WgcCapture` lists the pickable top-level windows like Alt+Tab does (visible, not minimised, not cloaked, i.e. not on another virtual desktop, with a title, no tool windows, no desktop or taskbar), topmost first, and takes **one Windows.Graphics.Capture frame of each, all in parallel**. The frames stay on the GPU; only the picked one is read back. No pointer (F-05), no yellow capture border where Windows allows switching it off (Windows 11). The monitors are grabbed as pictures (GDI `BitBlt`) for the overlay's background.
- **Pick:** the app shows its own overlay (`WindowPicker`), one frameless top-most window per monitor with the frozen picture, at the monitor's physical pixels. The window under the pointer gets the same blue highlight as on GNOME; click, Enter or Space picks it, Escape or a right click cancels, F1 hides the hint.
- **Result:** the picked window's frozen frame, cut to its **DWM extended frame bounds** (the visible frame without the invisible resize borders and without the shadow, `PickGeometry::frameInCapture`), scale = the window's DPI / 96, then the shared cleanup of D-009/D-010.
- **Corners:** the capture is square, because DWM rounds the corners of Windows 11 windows only when composing the screen (on the Windows 11 runner the corner pixel had alpha 108 from the 1 px window border). The app therefore rounds them itself after the core crop, anti-aliased, with DWM's radius: 8 px, 4 px for "round small", none for maximised windows, windows that ask for square corners, and before Windows 11 (`CaptureResult::cornerRadius`, `WindowImage::roundCorners`). Snapped windows, which Windows 11 shows square, still get round corners (accepted for now).
- The WinRT code is C++/WinRT in its own file without Qt (Qt's keyword macros and C++/WinRT do not mix); geometry that can be tested anywhere lives in `src/capture/PickGeometry`.
- Region capture (F-03) on Windows uses the same overlay and the frozen monitors (D-023).
**Rationale:** Windows.Graphics.Capture renders each window on its own, with alpha, also when it is covered, which is what the GNOME extension's offscreen render does. Capturing all windows at the freeze keeps hover states that disappear once the overlay takes the pointer.
**Rejected:** Cutting the window out of a screenshot of the desktop (wrong when covered, background in the corners); `PrintWindow` (many apps, e.g. browsers, draw black or nothing); capturing only after the pick (the window may have changed, hover states are gone).
**Consequences:**
- Needs Windows 10 version 1903 or later (`GraphicsCaptureSession::IsSupported`); before Windows 11 a yellow border may flash around the windows during the freeze.
- The freeze takes one frame time plus the readback; tested on the GitHub runners (Windows Server 2022 x64, Windows 11 ARM64) with real windows: frame size, colours, a covered window, stacking order (`tests/tst_wincapture.cpp`). The overlay itself (multi-monitor, keyboard focus) is tested by hand.
- Test programs are console programs on Windows, so their output reaches ctest.

## D-023 Region: two clicks or a drag (setting), with a magnifier, to the physical pixel

**Context:** The user wants regions without dragging: the first click sets one corner, the second the opposite one, with a magnifier for pixel-exact selection like WinSnap (2026-10-26). Dragging stays available as a setting. On Windows, GNOME and later macOS alike.
**Decision:**
- **Setting** "Bereich auswählen" (F2): **with two clicks** (default) or **by dragging**. The app passes it with every capture: as `region-select` (`clicks`, `drag`) to the GNOME extension (API version 3), as `RegionSelector::Mode` to its own overlay.
- **Two clicks:** the first click sets a corner, the region then follows the pointer, the second click closes it and captures right away. A drag works too. A second click less than 2 px away from the first is ignored (double click).
- **Drag:** press, drag, release captures. A plain click starts nothing.
- **Both corner pixels belong to the region.** Points are **physical pixels** of the frozen picture, so the selection is exact on HiDPI screens too.
- **Crosshair lines** across the whole screen through the selection point (a light and a dark line, visible on any background) and a **magnifier** below right of the pointer (flipped at the monitor edge): 15 × 15 pixels as 11 px squares, the middle row and column marked, the selection pixel framed; underneath the coordinates and, after the first corner, the size.
- **Keyboard (F-47):** arrow keys move the selection point by one physical pixel, Ctrl + arrow by 10, and move the real pointer along; Enter or Space acts as a click (in both modes); Backspace or Delete discards the first corner; W and R switch between window and region; Escape or a right click cancels.
- The same behaviour in two places: `RegionSelector` and `CaptureOverlay` in the app (Windows, later macOS; tested on every platform, `tests/tst_overlay.cpp` on a simulated HiDPI monitor) and the extension's overlay (`overlay.js`, which mirrors `RegionSelector`).
**Rationale:** Two clicks are easier on a touchpad than holding a button down, and the magnifier makes the click land on the intended pixel. Capturing on the second click needs no extra confirmation.
**Consequences:**
- Replaces the confirmation step of D-021 (click into the region or Enter): the second click captures.
- Tested in the headless GNOME Shell 46 with injected input, also at scale 2 (`scale-monitor-framebuffer`): two clicks (200 × 150 px exactly), arrow keys across a colour boundary (3 red and 3 blue pixels), drag mode (a click starts nothing), Backspace, and 4 × 2 physical pixels at scale 2 that the mouse alone cannot reach.
- On Windows the region may span several monitors; it is put together from the frozen monitors in physical pixels, with the scale of the monitor that holds its middle.

## D-024 Screen capture: click a monitor, Enter for all

**Context:** F-01, the third mode of the capture overlay of D-011, on GNOME and Windows.
**Decision:**
- **Screen mode** in the same overlay as window and region (start with "Bildschirm" or Ctrl+1; S switches to it, W and R away). The monitor under the pointer gets a square blue frame; **a click** captures that monitor, **Enter or Space all monitors** together. With a single monitor both do the same, and the hint says so.
- All monitors: the rectangle around them; **gaps** between monitors of different sizes **stay transparent**. The scale is that of the monitor holding the middle (else the primary one's).
- GNOME: `mode: "screen"` in the extension's `Capture` (API version 4); the result is cut from the frozen stage picture in physical pixels like a region. The app (Windows, later macOS): `CaptureOverlay::Mode::Screen`; `CaptureOverlay::compose` puts the frozen monitors together, also for regions across monitors.
- Ctrl+N repeats the last mode, also screen.
**Rationale:** One overlay for all three modes keeps the keys and the look the same; capturing all monitors with Enter needs no extra button.
**Consequences:** Tested in the headless GNOME Shell 46 with two monitors (1280 × 800 and 800 × 600) at scale 2: one monitor (800 × 600 px), all (2080 × 800 px, transparent gap), switching from window mode with S; on every platform with `tst_overlay` (click, Enter, composing two monitors with a gap).

## D-025 Delayed capture: a countdown that leaves the desktop usable, Escape through a temporary global key

**Context:** F-04: with a timer the user wants to open a menu or hover something before the freeze, so the countdown must not take the input; Escape must still cancel it.
**Decision:**
- The **timer** in the top bar (Aus, 3 s, 5 s, 10 s) is remembered and passed with every capture. The app hides itself, then the **countdown** runs: a small dark box with the seconds in the middle of the primary monitor ("Esc oder Klick: Abbrechen"). Only the box takes clicks (a click cancels); everything else stays usable, and it never takes the focus.
- At zero the box disappears, and after 150 ms (a frame without it) the screen is frozen and the overlay opens in the chosen mode (D-011).
- **Escape** goes to the window that has the focus, not to the shell or the app. So while the countdown runs, Escape is a global key: on GNOME a keybinding of the extension (`cancel-countdown` in its new settings schema, `Main.wm.addKeybinding`), on Windows `RegisterHotKey`. Both are removed as soon as the countdown ends. Meanwhile Escape does not reach applications (e.g. to close a menu); accepted.
- GNOME: option `delay` (seconds) of `Capture`, extension API version 5 (`countdown.js`). The app (Windows, later macOS): `Countdown` widget.
- Since 2026-11-11 the place (middle or a corner) and whether a click cancels are settings (D-040).
- Since 2026-11-12 the countdown is a dark pill with a ring and the app's mark that runs down like an egg timer, the title "Gleich wird aufgenommen" and the hint (D-043); the extension gets the title as hint `countdown-title`.
**Rationale:** A grab of all input would make the timer useless; the temporary global key is the least intrusive way to keep Escape.
**Consequences:**
- The extension now has a settings schema, compiled by `scripts/dev-install.sh` (the compiled file is not in the repository); CI checks that it compiles. The global hotkeys (F-42) will use the same schema.
- Tested in the headless GNOME Shell 46: the countdown is shown while a window keeps the focus, Escape sent to that window cancels, after running out the overlay opens and the countdown is not in the frozen picture; the app's backend with a 2 s delay and screen mode. `Countdown` tested offscreen on every platform (running out, click, Escape); the global Escape on Windows by hand.

## D-026 Free text: typed on the canvas, one undo step per edit

**Context:** F-25: labels and short explanations in instruction pages ("Hier klicken"), editable afterwards.
**Decision:**
- Tool T: a click on the image starts a **new text at the click** (its first line centred on it) and the user types right there; a click on an existing text, or a **double click with any tool**, edits it. Enter starts a new line; **Escape or a click elsewhere** ends the edit. A click that leaves nothing typed adds nothing; emptying a text deletes it.
- Each edit is **one undo step** ("Text schreiben", "Text ändern"), pushed when the edit ends; inside the edit Ctrl+Z undoes the typing. Saving, copying, undo/redo and changing the tool end the edit first, so the export never shows a cursor.
- `TextItem` is a `RectItem` without handles: a child `QGraphicsTextItem` lays out, draws and edits the text, the item draws the box and the outline, and its rectangle follows the text. A text that grows beyond the image is moved back into it when the edit ends.
- Look in the panel: the frame colours plus black, size in logical px (default 16), bold (default on), background **Ohne / Weiss / Farbig** (white box with coloured text, or a box in the colour with white text, dark on light colours). The **system UI font**, like D-019. Changes apply to all selected texts and become the default for new ones.
- Texts lie above the frames and, like them, are not dimmed (F-27).
**Rationale:** Typing on the canvas is what users know from WinSnap and other editors, and shows the result while typing. One step per edit keeps undo meaningful.
**Consequences:** No font choice and no resizing by handles in version 1 (size comes from the panel). With Inter bundled (Q-17) the font will be the same on all platforms.

## D-027 Colours: standard colours plus a colour wheel, hex code and eyedropper

**Context:** Frames and texts need colours beyond the presets (house colours, a colour taken from the screenshot), and texts need white (feedback 2026-10-26).
**Decision:**
- Every colour row (`ColorRow`: frames, numbered frames, texts) shows the same **eight standard colours** (red, orange, yellow, green, blue, violet, black, white) and, last, a **custom button** (rainbow ring). A colour that is not a standard one is shown inside that ring.
- The custom button opens the **colour popup** (`ColorPopup`): a **ring with a triangle** (`ColorWheel`, HSV; the ring picks the hue, the triangle turns towards it and picks saturation and brightness, its corners being the hue, white and black), the **hex code** and an **eyedropper**. The colours of replaced texts (D-019) open the same popup directly.
- Every change applies right away, also while dragging; style commands of the same objects merge, so a drag is one undo step. A click outside closes the popup.
- The **eyedropper** works on the image in the editor, not on the whole screen: the popup closes, a click on the image takes the colour of that pixel of the captured image (without annotations and dimming), and the popup opens again with it. A loupe next to the cursor shows 11 × 11 pixels and the hex code; Escape or the right button cancel.
**Rationale:** The ring and triangle follow the model the user knows (Affinity, GTK); the hex code is how web teams exchange colours. Picking on the whole desktop is not possible on Wayland without a portal round trip, and the colours that matter are in the screenshot anyway.
**Consequences:** Recent colours and remembering across restarts followed in D-029.

## D-028 Text marker and arrows

**Context:** F-28 and F-44, the last annotation tools of the editor.
**Decision:**
- **Marker** (tool M): a rectangle dragged over a text, filled with the marker colour in **multiply** mode, so black text stays black and white turns into the colour. Its own light palette (yellow, orange, green, cyan, pink, violet) plus a custom colour (D-027). It lies on the image, under the dim layer: dimmed with the background like ink on paper. On dark backgrounds it shows little, like a real highlighter; the panel says so.
- **Arrow** (tool A): dragged from the start to the tip, Shift snaps to steps of 45°. `ArrowItem` keeps the line with its direction; its `RectItem` rectangle is the box around the line, so moving keeps it inside the image. Instead of eight handles it has one at each end, which can be dragged (one undo step each). Only the line and the head grab, not the empty box. Colour (standard palette) and line width (2–12 px, default 4) in the panel; the filled head grows with the width but takes at most 60 % of a short arrow. Arrows lie above the frames, below the texts.
- The panel now shows its groups through `PanelSection`, one selection title for every kind.
**Rationale:** A rectangle marker covers the common case (lines of text in dialogs) and stays exact; multiply is how a real highlighter looks. Arrows with two end handles are what users know from other editors.
**Consequences:** No freehand marker strokes and no curved or double-headed arrows in version 1.

## D-029 Styles for new objects and recent own colours are remembered

**Context:** F-22: "the last used colour is remembered". Users of one team work with the same few colours and sizes every day.
**Decision:**
- The styles for new objects are stored in the settings whenever the panel changes them and loaded at start: frames (colour, width, corners, the number tool's corner), texts (colour, size, bold, box), arrows (colour, width), markers (colour), pixelating (kind, strength) and the text for replaced texts. Not the dim settings: dimming is a property of one image.
- Invalid stored values (edited by hand, older versions) fall back to the defaults, sizes are clamped to the panel's ranges.
- The colour popup shows the **last 8 own colours**, newest first, shared by all objects. A colour joins the list when the popup closes after applying it; while dragging in the wheel only the last colour counts, and standard colours are not added.
**Rationale:** Remembering the panel is what users expect after "last used"; a shared list of own colours makes a house colour one click away everywhere.
- **Reset:** "Auf Standard zurücksetzen" in the settings (F2), after a question, forgets the stored styles and the recent colours; the editor and the panel take the defaults at once. Objects already drawn keep their look, and the other settings stay.
**Consequences:** Each new setting for objects needs its pair in `Settings` and a line in `MainWindow::loadDefaultStyles()`.

## D-030 Saving with a dialog, feedback on the buttons, clearing, tray icon

**Context:** Testing showed that "Kopieren" and "Speichern" worked but gave no noticeable feedback, and that saving without asking surprised users; a visible way to clear the editor was missing (2026-10-26).
**Decision:**
- **Feedback:** buttons get darker while pressed; after copying or saving, the button shows a check mark and "Kopiert" / "Gespeichert" in green for 1.6 s, with the same width, plus the message in the status bar.
- **Saving:** the "Speichern" button (and Ctrl+Shift+S) opens the save dialog with the folder and a name from the pattern filled in; it starts in the folder of the last save of the session, else in the folder from the settings. **Ctrl+S** keeps saving directly into the folder from the settings, like WinSnap (F-46).
- **Settings** (now in tabs: Allgemein, Speichern, Farben und Stile): save folder (default `~/Pictures/Snapslash`) and file name pattern with `{Datum}`, `{Zeit}` and `{Titel}` (default `{Datum}_{Zeit}_{Titel}`, as before) with a live example. Characters that are not allowed in file names on any platform become `_` (`FileNames`).
- **Clearing:** a bin button in the top bar next to undo/redo (Ctrl+Delete as before). It asks only if the image was neither saved nor copied since the last change (undo stack clean state); opened files count as saved. Quitting asks the same way.
- **Tray icon** (F-45): menu with the three capture modes, "Editor öffnen", "Einstellungen" and "Beenden"; a click opens the editor. Closing the window or Escape (with nothing left to cancel) hides it to the tray, once with a notice; a setting turns this off. A capture started from the tray and cancelled leaves the window hidden. Without a tray (GNOME without the AppIndicator extension) the app behaves as before.
**Rationale:** Visible confirmation is what makes the two most used buttons trustworthy; the dialog is the expected behaviour of a "Speichern" button, while the shortcut stays fast for experienced users.
**Consequences:** On GNOME the tray needs the AppIndicator extension; the settings say so when there is no tray.

## D-031 Wayland without GNOME: freeze with wlr-screencopy, windows from Hyprland, pick in the app's own overlay

*Extended by D-053 (2026-12-23): window capture on Umbriel and Sway through ext-image-copy-capture.*

**Context:** A team member uses Hyprland on NixOS without GNOME (issue #11). The GNOME extension (D-003) does not exist there, and neither does the portal fallback D-002 promised. "Wayland does not allow capturing" is not quite right: Wayland itself forbids nothing; each compositor decides what it offers to apps. GNOME offers nothing, hence the extension. wlroots-based compositors offer **wlr-screencopy** (pictures of whole monitors) to every app; Hyprland additionally offers **hyprland-toplevel-export** (the contents of one window, also when covered) and its control socket (the `hyprctl` one), which lists every window with its position, size, monitor and workspace in logical pixels.
**Decision:**
- **Backend choice at start** (`createCaptureBackend`): GNOME (by `XDG_CURRENT_DESKTOP` or a running extension) keeps the extension. Otherwise, if the compositor offers wlr-screencopy, `WaylandBackend`; else the portal (D-032).
- **Freeze** (`src/capture/wayland/WaylandFreeze`): one wlr-screencopy frame per monitor and, on Hyprland, one toplevel-export frame per visible window, all requested together, copied into shared memory (wl_shm, no dmabuf), without the pointer. The app talks Wayland itself through Qt's connection but on its own event queue (`WaylandConnection`), with the protocol files in `protocols/` and C code from `wayland-scanner`. Waits up to 20 s, because Hyprland may first ask the user (below).
- **Windows** (`HyprlandIpc`): `j/clients` and `j/monitors` from the control socket, right before the freeze. Visible are the mapped, not hidden windows on each monitor's active workspace, its open special workspace, and pinned ones. Hyprland reports no stacking order; it is approximated: special workspace, pinned, full screen, floating, tiled, each group by how recently it had the focus. The handle for the export is the lower 32 bits of the window's address. Hyprland's border and rounding are drawn by the compositor and are not in the picture (D-004); a client's own shadow margins are cut off at the bounding box of the fully opaque pixels.
- **Pick:** the same overlay as on Windows (`CaptureOverlay`, D-022, D-023, D-024), one window per monitor. Wayland lets no app position its windows or keep them on top, and a tiling compositor would tile the overlay: with KDE's **LayerShellQt** (optional at build time, in the Nix package) the overlay is a wlr-layer-shell surface on the overlay layer with the keyboard; without it, it is shown full screen. The countdown (F-04) is a centred layer surface, or a fixed-size window, which tiling compositors float.
- **Coordinates:** Wayland has only logical coordinates. The app makes its own "native" ones (`PickGeometry::nativeLayout`): each monitor as large as its picture, placed per axis so that monitors never overlap and monitors side by side touch, also with mixed scales.
- Every capture stays interactive (D-003): the user picks on the frozen picture in the app's overlay.
**Rationale:** The same workflow and result as on GNOME and Windows, without an extension and without a system dialog per capture.
**Rejected:**
- An external tool (`grim`, `slurp`, `hyprshot`) with its output piped into the editor: no freeze before the selection (D-011), no window list, and one more dependency. It was the fallback considered first.
- ext-image-copy-capture (the newer, compositor-neutral protocol): not yet offered by every Hyprland version in use; worth a look later (Q-22). Done for Umbriel and Sway in D-053.
- Window capture on other wlroots desktops: they offer no window list to apps. Umbriel and Sway do through their sockets (D-053).
**Consequences:**
- Hyprland with `ecosystem:enforce_permissions = true` asks once whether Snapslash may capture (`screencopy`), or needs a `permission` rule for its binary; a refused permission gives a black picture with "permission denied".
- Tested in a headless Sway (2026-10-27): freeze of two monitors with scales 1 and 2, region and screen capture through the overlay with keyboard input, the countdown, Escape. Hyprland's window list and window export have unit tests with recorded `hyprctl` output; on a real Hyprland (NixOS, Nix package from the flake) a user reported that everything works, saving included (2026-10-27, issue #11, Q-21).
- Rotated monitors (output transform) are not handled yet (Q-23).

## D-032 Other Wayland desktops: the Screenshot portal as the freeze

**Context:** Wayland desktops that offer neither the GNOME extension nor wlr-screencopy, e.g. KDE Plasma. D-002 promised a portal fallback.
**Decision:** `PortalBackend` calls `org.freedesktop.portal.Screenshot.Screenshot` with `interactive = false`: the portal returns one picture of the whole desktop without a dialog of its own (some desktops ask once for permission). The app cuts it into the monitors (`splitDesktop`) and lets the user select a region or a monitor in its own overlay, so the freeze comes first (D-011). A picture the portal left in a temporary folder is deleted; one it saved elsewhere stays. There is no window capture: the portal lists no windows, and the ScreenCast portal's window picker asks every time (D-003).
**Consequences:** Tested in a headless Sway with xdg-desktop-portal-wlr (2026-10-27). The frontend only offers the Screenshot portal when an Access portal (e.g. xdg-desktop-portal-gtk) is installed.

## D-033 No GTK platform theme where GTK would abort the app

**Context:** Issue #11: on NixOS the app aborted when saving: `GLib-GIO-ERROR: No GSettings schemas are installed on the system`. Qt uses its GTK platform theme when `QT_QPA_PLATFORMTHEME=gtk3` (common on NixOS) or by default on GTK-based desktops. GTK reads its settings through GSettings; a binary that is not wrapped with the schema paths finds none, and GLib aborts instead of reporting an error. Reproduced in the headless Sway: Qt's own dialog (`DontUseNativeDialog`) aborts too, because the GTK theme also reads settings for icons.
**Decision:** Before the `QApplication` is created, `PlatformTheme::avoidBrokenGtk()` checks whether Qt would load the GTK theme and none of GLib's schema folders holds GTK's file chooser schema. Then it sets `QT_QPA_PLATFORMTHEME=xdgdesktopportal`: file dialogs come from the desktop portal if one offers them, otherwise from Qt itself. The Nix package wraps the binary with the GTK schema paths (`wrapGAppsHook3`), so there the GTK theme works as configured.
**Rationale:** A missing schema is a packaging fault outside the app, but it must not cost the user their screenshot.
**Consequences:** A user who asked for the GTK theme gets the portal's theme in this case; a note on stderr says so.

## D-034 Command line for captures; one app per user

**Context:** Issue #13: on Hyprland the global keys (F-42) belong to the compositor; the user wants `bind` lines in hyprland.conf that start a capture, and to choose between "just save" and "open in the editor".
**Decision:**
- **Options** (`CommandLine`, F-48): `--capture-window`, `--capture-region`, `--capture-screen` (at most one), `--open`, `--delay <seconds>` (0-60, default 0: the timer in the top bar is not used, the command line says what it wants), `--help`, `--version`. Help and errors work without a display. Exit code 0 saved or opened, 1 cancelled, 2 failed; the saved path goes to stdout, errors to stderr.
- **Without `--open`:** the capture goes straight into the save folder with the naming pattern (F-41), as Ctrl+S would save it, with the window crop and corner cleanup (D-009, D-010) and the scale in the PNG (D-015). The editor's image stays untouched and a hidden window stays hidden; the tray shows a message where there is one. Errors still show a message box, since a key binding has no terminal.
- **With `--open`:** the capture appears in the editor, as from the capture buttons.
- **One app per user** (`SingleInstance`): the first start listens on a local socket (`$XDG_RUNTIME_DIR/ch.netslash.Snap.sock`, a named pipe on Windows), which only the same user may open. A later start sends its arguments there and waits for the answer, so a key binding never opens a second editor or tray icon, and the app's tray setting and window state stay as they are. Started for one capture without `--open`, the app quits after it; with `--open` it stays as the editor. A second capture while one runs is refused (exit 2). A socket left by a crashed app is replaced.
- Every capture stays interactive (D-003, D-011): the command line only starts the overlay; the user picks on the frozen screen.
**Rationale:** The desktop's key bindings are the only global keys there are on Hyprland and Sway, and the usual way users wire up screenshot tools (grim, hyprshot) there. Handing requests to the running app keeps its settings, tray icon and the editor's unsaved work in one place.
**Rejected:** D-Bus activation and a D-Bus interface for the app: not on Windows and macOS, and a socket gives the same with less code. A second process per capture: two tray icons, two editors.
**Consequences:**
- Qt's own GUI options (`-platform` and the like) are not accepted on the command line; use the environment variables (`QT_QPA_PLATFORM`).
- On Windows `snapslash.exe` is a GUI program, so no console window opens next to the app. Started from a terminal it attaches to that terminal for its output; `cmd` and PowerShell do not wait for a GUI program, so the output arrives after the prompt, and scripts that need the exit code use `start /wait` or `Start-Process -Wait`.
- Tested in a headless Sway (2026-10-27): save without a running app (path printed, exit 0, process ends), hand-over to a running app with an image in the editor (image untouched), `--open` into the running editor and as first start, Escape (exit 1), a second capture while one runs (exit 2).

## D-035 Global hotkeys on Windows: RegisterHotKey, a note about the Print key, taken keys shown in the settings

**Context:** F-42 on Windows. Windows 11 opens the Snipping Tool on Print by default (setting "Use the Print screen key to open screen capture", registry `HKCU\Control Panel\Keyboard\PrintScreenKeyForSnippingEnabled`; without the value it is on since Windows 11 22H2), so Print never reaches other programs. Other programs (OneDrive, WinSnap, Greenshot) may hold the other keys. Resolves Q-15 (2026-10-27).
**Decision:**
- The app registers the hotkeys itself with `RegisterHotKey` (`GlobalHotkeys`, no window: `WM_HOTKEY` comes through a native event filter), with `MOD_NOREPEAT`. **No low-level keyboard hook.**
- Keys after WinSnap: Print (last mode), Shift + Print (screen), Alt + Print (active window), Ctrl + Alt + Print (region). Each can be changed or switched off in the new settings tab "Tastenkürzel"; "Standard" restores it.
- **Print key:** if a key is plain Print and the Windows setting is on, the app says so **once** at start, with a button that opens the Windows settings page (`ms-settings:easeofaccess-keyboard`). The app never changes the system setting itself. The settings tab shows the same note as long as the setting is on.
- **Taken keys:** if `RegisterHotKey` fails, the key stays assigned and the settings tab shows "Belegt durch ein anderes Programm oder durch Windows" under it. Keys that cannot be global (e.g. two keys in a row) are marked too.
- While a key field in the settings has the focus, all hotkeys are unregistered, so the new key reaches the field; leaving it registers again and shows whether the key is free.
- **Alt + Print** captures the window that has the focus at the freeze (after the countdown, if set), without the overlay (D-011: a key press is user interaction). If it is not a capturable window (desktop, taskbar), the user picks as usual. `CaptureBackend::captureActiveWindow`; other backends fall back to picking.
- Hotkeys are ignored while a capture runs or a dialog of the app is open.
**Rationale:** `RegisterHotKey` is the documented way and needs no rights; a keyboard hook would see every key press in the system, is removed silently by Windows after one slow answer (`LowLevelHooksTimeout`) and makes virus scanners suspicious. Changing the user's system setting without asking is not acceptable.
**Rejected:** a low-level keyboard hook (`WH_KEYBOARD_LL`) to take Print from the Snipping Tool; writing the registry value ourselves.
**Consequences:**
- With the Windows setting on, plain Print does not work until the user switches it off; `RegisterHotKey` for Print still succeeds, so the app can only tell from the setting, not from the registration.
- On the development machine (2026-10-27) Alt + Print was already taken by another process (OneDrive or the Snipping Tool were running); the settings show it.
- Hotkeys work only while the app runs (tray, F-45); starting with Windows is a separate step (packaging).
- Tested: key conversion, registration, a taken key, suspending (`tests/tst_hotkeys.cpp`). The key presses themselves, the note and Alt + Print by hand.

## D-036 Name Snapslash, logo and desktop entry

**Context:** "NSL Snap" was a working title (Q-03). Issue #16: the Nix package has neither a desktop entry nor an icon, so the app is missing from the application launcher.
**Decision:**
- Name **Snapslash**: the snap of the capture and the slash of netslash. Command `snapslash`, Nix package `snapslash`, app id `ch.netslash.Snapslash` (D-007). The repository keeps its name.
- **Logo:** two frame corners joined by a slash, white on coral (`#F2614E`) in a rounded square (`resources/icons/logo.svg`). It is the tray icon, the window icon, the desktop icon and, on Windows, the icon of `snapslash.exe` (`resources/windows/snapslash.ico`, the logo at 16 to 256 pixels, through `snapslash.rc`). The top bar shows neither logo nor name, since the window's title bar or the desktop's header already does (feedback on 0.2.0-beta.1, 2026-11-04).
- **Desktop entry** `resources/ch.netslash.Snapslash.desktop`, with actions for window, region and screen capture (each with `--open`, so the capture appears in the editor). On Linux `cmake --install` puts it into `share/applications` and the logo into `share/icons/hicolor/scalable/apps/ch.netslash.Snapslash.svg`, so every package built with CMake has both, the Nix package included.
- QSettings stores the settings under the app name; settings stored under "NSL Snap" are copied once at the first start with the new name (`Settings::migrateFromFormerName`).
**Rationale:** Checked on 2026-11-03: no trademark "Snapslash" in Swissreg, EUIPO or the WIPO Global Brand Database; on GitHub only two small, inactive projects of that name; snapslash.ch, .app and .io were free, snapslash.com is taken.
**Rejected:** "Slashframe" (an active open-source project uses the name; its logo is the one adopted here), "Slashot" (hard to pronounce), "Netshot" (an existing network tool), "Slashcut", "Slashpane".
**Consequences:**
- The default save folder becomes `~/Pictures/Snapslash`; a folder chosen in the settings stays.
- Hyprland configurations change `nsl-snap` to `snapslash` in their `bind` and `permission` lines (docs/07-development-setup.md).
- "Snap" is also a mark of Snap Inc. (Snapchat); this matters only for a trademark application of our own.

## D-037 Updates and downgrades from the GitHub releases

**Context:** The repository is public. Users should learn about new versions, and be able to go back to an earlier one when a new version breaks something. Until now there were no releases and no packages.
**Decision:**
- **Releases:** pushing a tag `v1.2.3` (or `v1.2.3-beta.1`, a pre-release) runs `.github/workflows/release.yml`: it checks the tag against `project(... VERSION)` and `nix/package.nix`, builds a portable ZIP per Windows architecture (`snapslash-<version>-windows-<x64|arm64>.zip`: a folder `Snapslash` with `snapslash.exe`, the Qt files from windeployqt, the C++ runtime DLLs and the marker `snapslash-portable.txt`), writes `SHA256SUMS.txt` and creates the GitHub release with generated notes. The pre-release part reaches the app through `NSL_VERSION_SUFFIX`.
- **Check** (`src/update/UpdateChecker`): one unauthenticated request to `api.github.com/repos/michaelpfister/ch-nsl-snap/releases`, five seconds after start, at most once a day; while the app keeps running (in the tray on Windows) it looks every hour whether the daily check is due; setting "Beim Start automatisch suchen" (on by default). Versions compare after Semantic Versioning (`Version`); drafts and tags that are no version are ignored. Pre-releases only with the setting "Auch Vorabversionen anbieten" (off by default). A newer version shows a tinted bar at the bottom of the window ("Snapslash x.y.z ist verfügbar", "Anzeigen und installieren"; until 2026-11-12 a button "Update x.y.z" in the top bar), and once a message in the tray while the window is hidden. Its × hides the bar for that version; the next version shows it again, and the settings tab "Updates" keeps offering it. A failed automatic check stays silent.
- **What an update does depends on the installation** (`Releases::installation`):
  - *Portable Windows* (the marker file next to the program): the app downloads the ZIP for the CPU it was built for, checks its SHA-256 (GitHub's asset digest, else `SHA256SUMS.txt`; without a checksum nothing is installed), unpacks it with Windows' `tar.exe` next to its folder, asks about unsaved work and quits. A hidden PowerShell script (`resources/update/swap-folder.ps1`) waits for the app to end, moves the folder to `Snapslash.old`, moves the new one in, starts it and deletes the old one; if a step fails it puts the old folder back and starts it. A log goes to `%TEMP%\snapslash-update.log`.
  - *Nix* (`/nix/store`): the dialog shows the commands that pin the flake to the release's tag; Nix itself replaces the package.
  - *Built from source, or a copy without the marker*: the dialog shows the steps (`git checkout <tag>` and build; on GNOME install the extension again and log in anew), or the download on Windows.
- **Downgrade:** the settings tab "Updates" lists every offered release, newest first, with the version below the installed one preselected. Installing an older version is the same path as an update. Settings stay: an older version ignores keys it does not know, and they apply again after the next update.
**Rationale:** GitHub's releases are where the code already is, need no server of our own, and answer without an account. A portable folder can replace itself without administrator rights; an installer would need them for `Program Files` and a second program to maintain. Swapping whole folders keeps no files of the old version behind (Qt plugins of another version would break the app). Nix and source builds have their own update mechanism, which the app must not get in the way of.
**Rejected:** an installer (Inno Setup, MSIX) for now; replacing files one by one inside the running folder; checking on every start; telling the user about pre-releases by default; a self-update for Linux (AppImage), as long as the Linux users install through Nix or from source. Revised on 2026-11-12: Linux gets an AppImage that updates itself in the same way (D-041).
**Consequences:**
- The checksum comes from the same release as the ZIP: it protects against broken downloads, not against a compromised GitHub account. A signature of our own (minisign) or code signing would close that (Q-25).
- Without code signing, Windows SmartScreen warns when the downloaded ZIP's program is started the first time.
- The portable folder must be writable by the user (not `Program Files`); otherwise the update says so and the ZIP from the release page is the way.
- The GNOME extension is not part of any release yet; a downgrade of the app on GNOME may need the extension of the same version (the app checks the extension's API version, D-021).
- Tested: versions, the release list, checksums, the installation kinds, a rejected checksum (`tests/tst_update.cpp`); on Windows CI the whole path from ZIP to swapped folder with the real `tar.exe` and PowerShell. The download from GitHub and the restart by hand after the first release.

## D-038 German and English, chosen in the settings

**Context:** Snapslash is public; Q-02 assumed a German interface only. Users asked for English (2026-11-04).
**Decision:**
- **The texts in the code stay German** (`tr()`, or `QCoreApplication::translate()` with a named context outside a QObject). English is a Qt Linguist translation, `translations/snapslash_en.ts`; CMake builds it into the resources (`qt_add_lrelease`, `:/i18n/snapslash_en.qm`).
- **Setting** "Sprache" in the tab "Allgemein": "Wie das System (…)" (default), "Deutsch", "English". The system's preferred languages decide by default (the first of German and English in the list; neither: English). A change applies at the next start, because the widgets take their texts when they are built.
- `Language::install()` loads the translation at start, before any window, and sets the default `QLocale` to de_CH or en_GB, so dates and sizes follow the interface. For German it also loads Qt's own German texts (message box buttons, context menus): windeployqt puts them next to the program (`--translations de`), on Linux they come from Qt's folder.
- **The GNOME extension holds no texts any more:** the app sends the overlay's hints and the countdown's text with each capture (`hints`, API version 6, `src/capture/CaptureHints`); the app's own overlay draws the same texts. An extension older than version 6 ignores them and stays German; one without them from the app (the PoC client) falls back to German.
- **File name placeholders** work in both languages: `{Datum}`, `{Zeit}`, `{Titel}` and `{Date}`, `{Time}`, `{Title}`. The default pattern is the one of the interface's language.
- The desktop entry has English names (`[en]`), which follow the desktop's language, not the setting.
- `scripts/update-translations.sh` runs lupdate over all of `src/`, the Windows-only files included. CI runs it and fails if the file changes; `tst_language` fails if a text is untranslated or a translation lost a placeholder.
**Rationale:** Writing the texts in English and translating to German would have meant rewriting 330 texts that were reviewed in German. Qt Linguist is Qt's own way, needs no runtime library, and keeps the translation next to the code. A restart for a language change is common in desktop apps and avoids rebuilding every window.
**Rejected:** switching language without a restart (every widget would need a `retranslateUi`); a language list beyond German and English for now (more `.ts` files can be added later); translations inside the extension.
**Consequences:**
- Every new or changed text needs its English translation in the same pull request.
- The Nix package needs `qttools` for lrelease; Qt's own German texts (a few buttons) may stay English there.
- Command-line help (`--help`) stays English, as before (D-034).

## D-039 Video recording: window or screen as MP4/H.264, picked on the frozen screen, with trimming

**Context:** Issue #17 asks for short tutorial videos. The requester wants a picked window or a whole screen, with the mouse pointer visible, without audio (2026-11-04). Video was "not planned" until now (04-features.md). Decided on 2026-11-11: H.264 only, 30 fps, at most 10 minutes, trimming in the first version, Hyprland first, then Windows.
**Decision:**
- **Scope** (F-50, F-51): window or monitor (or all monitors), no free region, no audio, pointer visible. MP4 with H.264, 30 fps, at most 10 minutes. No GIF or WebM.
- **Flow:** freeze and pick in the existing overlay as for images (D-011), then a countdown of at least 3 s, then the live recording. A recording indicator with time and stop button is visible the whole time and is kept out of the video. After stopping, the trim window opens (F-51), then the video is saved with the naming pattern (F-41).
- **Finding the stop button** (2026-12-23, issue #50: a user with two monitors saw neither countdown nor button): the countdown of a monitor recording appears on the recorded monitor instead of always on the primary one; it is gone before the first frame. If the stop button goes to a monitor that is not recorded, the countdown says so: "Stoppen: oben rechts auf dem anderen Monitor". Not on GNOME, with the portal or without LayerShellQt, where the app does not know the monitor or the compositor places both.
- **Shared core:** a `RecordingBackend` per platform delivers frames with timestamps (`QVideoFrame`); everything else is shared: `VideoEncoder` (Qt Multimedia 6.8, `QMediaRecorder` fed through `QVideoFrameInput`), `RecordingController` (flow, limit, stop), the indicator, the trim window and saving. Frames of a resized window are scaled into the start size.
- **Backends, in this order:**
  1. **Hyprland and other wlroots desktops:** the same protocols as the freeze (D-031), but as a stream: wlr-screencopy for a monitor, hyprland-toplevel-export for a window, each with the pointer (`overlay_cursor`), one copy per frame into shared memory. Window recording on Hyprland only.
  2. **Windows:** Windows.Graphics.Capture (D-022) as a continuous frame pool, `IsCursorCaptureEnabled = true`, `IsBorderRequired = false` where Windows allows it. The indicator is excluded with `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)`.
  3. **GNOME:** the extension freezes and picks as for an image and answers with what was picked: the window's id, or the screen's rectangle (no image). The app then opens Mutter's screen cast itself (`org.gnome.Mutter.ScreenCast`, `RecordWindow` or `RecordArea`, pointer embedded) and reads the stream with libpipewire. The extension writes no files and encodes nothing (D-006). Revised on 2026-11-11 after the spike (Q-27): Mutter's screen cast is open to every client of the session, so the extension need not open it; it stays thinner this way.
  4. **Other Wayland desktops:** the ScreenCast portal with its own dialog, read with the same PipeWire code. For a video, which is rarer than a screenshot, the dialog is acceptable.
  5. **macOS:** `SCStream` with `showsCursor`, together with the macOS backend (D-002).
- **Command line** (F-48): `--record-window`, `--record-screen`; the same command while a recording runs stops it (via the socket of D-034). Without `--open` the trim window is skipped and the whole video is saved.
- **Security:** recording starts only after the user picked in the overlay (D-003), and the indicator is visible as long as it runs. The extension gets no method that records without a pick.
**Rationale:**
- H.264 in MP4 plays in every browser, so the instruction pages can embed it without conversion.
- One encoder for all platforms through Qt Multimedia instead of Media Foundation, GStreamer and AVFoundation separately; Qt 6.8 accepts frames from the app (`QVideoFrameInput`).
- Hyprland first, because the requester works there; the backends there reuse the freeze code of D-031.
**Rejected:**
- `wf-recorder`, `wl-screenrec`, OBS or `ffmpeg` as external programs: no pick on the frozen screen, one more dependency, and no window recording.
- GNOME's own screen recorder service (`org.gnome.Shell.Screencast`): records only screens and areas, writes WebM files itself.
- Frames over D-Bus from the extension: far too much data per second (D-006).
- GIF: large files and poor colours for screen content.
**Consequences:**
- The app depends on Qt Multimedia (and on Linux on libpipewire for GNOME and the portal). Qt Multimedia must be installed with aqt next to Qt 6.8.3.
- Whether Qt's FFmpeg build has an H.264 encoder on every Linux machine (software or VA-API) is open (Q-28).
- F-05 now applies to images only.
- Hyprland window recording can only be tested on a real Hyprland (the requester); a headless Sway covers screen recording.

**Implementation, step 1 (2026-11-11):** the shared core and the backend for Hyprland and other wlroots desktops (`src/recording/`).
- The controller hands the encoder one frame per 1/30 s, always the newest it has; a source that is slower repeats frames instead of slowing the video down. A frame of another size is scaled into the start size (Q-30).
- `QVideoFrameInput` is created without a frame format: with a fixed format Qt 6.8.3 accepted no frame in a test; without one it takes the format from the first frame.
- Qt 6.8.3 from aqt has no software H.264 encoder on Linux: its FFmpeg build offers only `h264_vaapi` and `h264_nvenc` (Q-28). Where neither works, the app says so when "Video" is chosen. The tests encode MPEG-4 Part 2 (software) into the same container; `NSL_TEST_H264=1` tries H.264.
- Tested in a headless Sway (one and two monitors, 30 fps, MP4 written). Without LayerShellQt the compositor places the indicator: Sway centres it, so it is in the middle of a monitor recording (Q-31).

**Implementation, step 2 (2026-11-11):** the trim window (F-51, `TrimWindow`, `TrimTimeline`, `VideoTrimmer`).
- The part is encoded anew, exact to the frame (Q-29). Qt 6.8 has no decoder that hands out single frames; a `QMediaPlayer` playing into a `QVideoSink` does, with time stamps. Tried with Qt 6.8.3: every frame arrived at 4, 8 and 16 times the speed, and after a seek playing starts at the frame that holds the position. The trimmer plays the part at 4 times the speed and pauses the player while more than 24 frames wait at the encoder, so none is lost and memory stays bounded.
- "Ganz speichern", or "Speichern" with the handles at both ends, keeps the recording as it is, without encoding it again.
- Closing the window without a choice asks before the recording is discarded; the recording stays in the temporary folder while the window is open and is deleted with it.
- From the command line without `--open` the trim window is skipped (as decided above); with `--open` it opens, and the command ends when it is closed.

**Implementation, step 3 (2026-11-11):** Windows (`WgcCapture::Stream`, `WindowsRecordingBackend`).
- The pick is the image backend's freeze and overlay in video mode. The stream is a Windows.Graphics.Capture frame pool of two buffers for the window or each picked monitor, with the pointer and without the border where Windows allows it.
- Windows sends a frame only when the content changes; the backend reads back the newest one at each of the controller's ticks, and the controller repeats the last frame in between.
- A window's buffers are as large as the whole desktop, so it can grow during the recording: Windows sends the next frame only when the window changes again, and buffers made for the new size after the fact would leave a cut-off frame in the video until then. Each frame is copied on the GPU as it arrives and cut to the window's visible frame as for a window screenshot, with the window's rectangles of that moment.
- A closed window (the capture item's `Closed` event, or the handle gone) ends the recording, which is kept.
- The indicator is left out of every capture with `WDA_EXCLUDEFROMCAPTURE`, so it never shows in a video.
- Tested on the Windows CI runners with real windows (`tst_wincapture`): the stream of a window and of a monitor, a resize, closing, and a whole recording with MPEG-4. Which H.264 encoder Qt finds on Windows (Media Foundation, or the graphics card's) shows in the log of `tst_recording` (Q-28).

**Implementation, step 4 (2026-11-11):** GNOME (`GnomeRecordingBackend`, `PipeWireStream`, extension API version 8).
- Spike (Q-27) in a headless GNOME Shell 46 (`gnome-shell --headless --virtual-monitor`, with PipeWire and WirePlumber): a normal session client may call `org.gnome.Mutter.ScreenCast`; `RecordWindow` needs the window's id (`MetaWindow.get_id()`), without one Mutter answers "Window not found". GNOME shows its own screen-sharing indicator in the top bar while a screen cast runs.
- The extension's `Capture` takes `purpose: "video"`: the same freeze and overlay without region mode, an empty image, and `window-id` (t) or `rect` (logical px) in the info. An id is only handed out after the user's pick; there is still no method that lists windows (D-003).
- Mutter's window streams are as large as the monitor, the window in the top left corner; the real part comes as crop metadata (`SPA_META_VideoCrop`), which `PipeWireStream` applies. It asks for shared memory only (BGRx, BGRA, RGBx, RGBA, no DMA-BUF), so Mutter does not hand out GPU buffers; the unused byte of BGRx and RGBx is set to 0xff for Qt.
- A closed window ends Mutter's session (`Closed`), which ends the recording; the video so far is kept.
- libpipewire is optional at build time (`NSL_HAVE_PIPEWIRE`); without it the app says that it was built without PipeWire.
- Tested end to end in the headless Shell: the extension's pick (keys through Mutter's RemoteDesktop), window and screen recordings through `RecordingController`, the crop, and closing the window.

## D-040 Series of captures with a list of recent ones; the countdown's place and click

**Context:** Feature requests by e-mail and from testing (2026-11-11): a user wants to take several captures in a row, each saved automatically, and to open them later from a list at the bottom of the window. Another had to click something in the middle of the screen during the countdown, which cancelled the capture because the countdown sat right there (D-025).
**Decision:**
- **Series of captures** (F-52): setting "Serienaufnahme" in the tab "Speichern", off by default. When on, every capture goes straight into the save folder with the naming pattern, like a command-line capture without `--open` (D-034): the editor's image stays as it is, the window comes back only if it was open before, and the status bar (or the tray, if hidden) names the file. `--open` on the command line still opens in the editor.
- **"Letzte Aufnahmen"** (F-52): a strip between the editor and the status bar with thumbnails of the captures saved automatically (series and command line), newest first, at most 30, remembered across starts; files that are gone are left out. The header opens and closes it; the pin keeps it open (remembered). A click on a thumbnail opens the file in the editor, asking first if the editor's image is neither saved nor copied; unpinned, the strip closes again. The context menu opens the folder or removes the entry; the bin empties the list, never the files. Hidden while the list is empty. A series capture opens the strip. Thumbnails are read only while the strip is open, one per turn of the event loop. The label is the capture's time, the path is in the tooltip.
- **The countdown's place** (F-04): setting in the tab "Allgemein", a drawn monitor with five dots: top left, top right, middle (default, as before), bottom left, bottom right. Corners are 24 px inside the work area (without panels and docks), on the primary monitor. App: `CountdownOptions::place`; Wayland: layer surface anchors and margins; GNOME: option `countdown-position` (API version 7).
- **Click to cancel** (F-04): a second setting switches it off. Then the countdown takes no input at all, clicks go through to the window below it (`Qt::WindowTransparentForInput`; GNOME: the actor is not reactive), and only Escape cancels; its hint says "Esc: Abbrechen". GNOME: option `countdown-click`. Where apps have no global Escape (Wayland without GNOME, D-025, D-031) the click always cancels, else nothing could; the setting is disabled there with a note (`CaptureBackend::countdownHasEscape`).
**Rationale:** Reusing the command line's "save without opening" keeps one way of saving captures. A strip of thumbnails is faster to scan than file names that differ only in the time. A movable countdown solves the clash for everyone; click-through additionally helps when the place to click is not known beforehand.
**Rejected:** a history kept in memory with the unsaved images (lost at quit, grows without limit); opening every series capture in the editor too (the window would jump to the front between captures); a countdown that can be dragged during the run (it never takes the focus and is gone after a few seconds).
**Consequences:**
- An extension older than version 7 ignores the two countdown options: middle, a click cancels, until the user logs out and in.
- Manual saves (Ctrl+S, "Speichern") do not go into the list; only captures that were saved without the editor.
- Open: whether the window should stay hidden between series captures started from the top bar (Q-32).

## D-041 Linux package: one AppImage that sets itself up and updates itself

**Context:** On Linux without Nix, Snapslash is so far built from source with Qt from aqtinstall, `cmake --install` and `scripts/dev-install.sh` (docs/07-development-setup.md): a dozen shell commands, and every update the same again. The goal (2026-11-12): distributed without any store, with the full function on GNOME and Hyprland, installed and updated without typing commands into a shell. "Full function" means: the GNOME extension installed and enabled, Mutter's screen cast and PipeWire for videos (D-039), Hyprland's control socket and the wlroots protocols (D-031), and the system's VA-API driver for H.264 (Q-28).
**Decision:**
- **Format:** one AppImage per release and architecture, `snapslash-<version>-linux-x86_64.AppImage` (ARM64 later, Q-35), next to the Windows ZIPs in the GitHub release (D-037). It carries Qt 6.12.1 (D-052) with Qt Multimedia, Qt's FFmpeg, LayerShellQt built against that Qt (Q-34), and the GNOME extension of the same version. libpipewire and libva come from the system: libpipewire loads its modules from a path compiled into it, which differs between distributions (`/usr/lib64` on Fedora), and Qt's FFmpeg loads libva at run time anyway, with the graphics driver that belongs to it; every GNOME 46 desktop has libpipewire. It uses the static AppImage runtime, which needs no `libfuse2` (Ubuntu 24.04 ships none, Q-33). Built on Ubuntu 22.04, the oldest Ubuntu LTS that Qt 6.12 still supports, so it runs on systems with glibc 2.35 or newer.
- **First start, without a shell:** the user downloads the file, ticks "Als Programm ausführen" once in the file's properties and starts it. The app then sets itself up for the user, nothing system-wide and no administrator rights:
  - a desktop entry in `~/.local/share/applications` with its icon (D-036), pointing at the AppImage's path (`$APPIMAGE`), updated when the file was moved;
  - a link `~/.local/bin/snapslash` to the AppImage, so desktop key bindings and the command line (F-48, D-034) keep working by name;
  - on GNOME, after the user agrees in a dialog ("GNOME-Erweiterung einrichten"): the bundled extension copied to `~/.local/share/gnome-shell/extensions/nsl-snap@netslash.ch` with its compiled settings schema, and added to `org.gnome.shell enabled-extensions`; the app then says that one logout and login is needed (GNOME Shell loads new extensions only at login). The same dialog is in the settings, for later.
- **Updates and downgrades:** the path of the portable Windows ZIP (D-037) for a third installation kind, *AppImage* (`$APPIMAGE` is set and writable): the app downloads the release's AppImage, checks its SHA-256, writes it next to the running file, makes it executable, renames it over the old one (atomic in the same folder; the running program keeps its open copy) and restarts. When the bundled extension differs from the installed one, it is replaced in the same step, so app and extension always match (Q-26); the app then asks for a logout once more. The settings tab "Updates" lists every release, as on Windows.
- **Other ways stay:** NixOS keeps the flake (an AppImage does not run there without `appimage-run`); building from source stays documented for developers.
- **Security:** the app changes only files of the user who runs it, and installs the extension only after the user agreed. The extension keeps its rule that nothing is captured without a pick (D-003). The checksum protects against broken downloads, not against a compromised GitHub account (Q-25), as on Windows.
**Rationale:**
- No sandbox: Mutter's screen cast, the extension's D-Bus service, Hyprland's socket and PipeWire work as in a build from source, with no permission requests and no store review.
- One file for every distribution, and one build in the release workflow; the update is the code that already updates the Windows folder.
- The extension comes with the app, in the same version: no separate download, no mismatch after an update or downgrade.
**Rejected:**
- **Flatpak** (own repository, no Flathub): Ubuntu ships no Flatpak (installing it needs the shell); full function needs sandbox exceptions for Mutter's screen cast, the extension's service, Hyprland's socket and the extensions folder, which defeat the sandbox; VA-API drivers come from runtime extensions. Possible later as an extra, with the portal as the video path.
- **.deb and .rpm:** two formats, a build per distribution release, Qt 6.8 shipped under `/opt` anyway, and updates only through our own signed apt and dnf repositories that the package must register.
- **Snap:** bound to the Snap Store.
- **An installer script** (`curl … | sh`): a shell command, and no update path.
**Consequences:**
- The first start needs the one click "Als Programm ausführen"; the system does not update the AppImage, the app does (the daily check of D-037).
- A missing VA-API driver is outside the package (Q-28): the app says so when "Video" is chosen.
- Q-06 and Q-26 are answered: the extension comes with the app, inside the AppImage.
- The update check on Linux no longer only shows steps (F-49) for AppImage installations.
**Implementation plan** (F-53), each step its own pull request:
1. **AppImage build** (done 2026-11-12): `scripts/build-appimage.sh` builds LayerShellQt and the app, puts them with Qt's libraries and plugins (Multimedia with Qt's FFmpeg, Wayland and X11 platforms, xdg-shell, decorations), the extension under `share/snapslash/gnome-extension`, desktop entry and icon into an AppDir (linuxdeploy) and packs it with the static runtime (appimagetool); every tool and source has a fixed version and SHA-256 sum. The workflow `appimage.yml` runs it on Ubuntu 22.04 for every pull request (the AppImage is the run's artifact) and for every release (`release.yml` adds it and its checksum). The script checks that the packed app starts and reports its version. Tried in a headless Sway (overlay as layer surface, screen capture saved) and a headless GNOME Shell 46 (capture through the extension).
2. **Self-setup** (done 2026-11-12): `Releases::installation` knows the kind *AppImage* (`$APPIMAGE` names an existing file). `LinuxIntegration` writes the desktop entry (every `Exec` pointing at the AppImage, quoted as the specification asks, plus `TryExec`, so the entry goes away with the file) and the icon on every start, but only when something differs, and links `~/.local/bin/snapslash` to the AppImage. If another app left an `icon-theme.cache` in the user's `hicolor` folder that is older than our icon (GTK and GNOME Shell trust it while the folder is not newer, and the dock then shows a gear), it rebuilds the cache with `gtk-update-icon-cache`, or makes the folder newer so the cache is ignored (found on Zorin 18.1, 2026-11-12; not specific to it). A `snapslash` there that is no link (a build installed from source) stays. On GNOME, `GnomeExtensionSetup` asks when the extension is missing or differs from the bundled one ("Später" holds until the next app version). It then copies the extension (a link from `scripts/dev-install.sh` is replaced, its checkout kept) and turns it on with the system's `gsettings`: `enabled-extensions`, off the disabled list, and user extensions switched on. The same dialog opens from the settings ("Allgemein › GNOME-Erweiterung", with its state) and when a capture finds no extension. Tested with a temporary home folder (`tst_linuxintegration`), in a headless Sway (entry, icon and link from the AppImage, with a space in its path), and in two headless GNOME Shell 46 sessions (the second loads the installed extension).
3. **Self-update:** the AppImage path in `UpdateInstaller` (download, checksum, rename over `$APPIMAGE`, extension, restart), with a test that swaps a real file. Then README and docs/07-development-setup.md: the Linux installation is "download, tick, start".
4. **By hand on the target systems:** Zorin 18 (GNOME), Ubuntu 24.04, Fedora, Hyprland on a non-Nix distribution; the first update from one AppImage release to the next.

## D-042 The app's own dialogs: a card in the window

**Context:** Qt's message boxes look foreign next to the app (2026-11-12): on GNOME's Wayland Qt draws their title bar itself, with minimize and maximize; the buttons carry Qt's old stock icons and read "Yes" / "Cancel"; the icon is the system's. A first step (W1) restyled QMessageBox through the style sheet; the user then chose an own dialog in the design mockup ("Dialoge", approved 2026-11-12).
**Decision:**
- Questions and messages are **`AppDialog`** (`src/ui/AppDialog`): a card (420 px, panel colour, 14 px corners, shadow) centered over the **dimmed window** it belongs to, with no title bar of its own. Icon left (`resources/icons/dialog-*.svg`: question, information, warning, error), a bold title (the question, or what happened), a muted explanation, an optional checkbox, buttons at the right.
- **Buttons name the action** ("Beenden", "Verwerfen", "Einrichten"), never "Ja". Roles: primary (blue, the suggested action), destructive (red, throws something away), secondary, cancel. With a red button, "Abbrechen" has the focus: **Enter never throws work away**. Escape is "Abbrechen" (or closes a message); a click beside the card does nothing.
- While the card is open, the window behind it takes **no clicks, keys or shortcuts**, and the global hotkeys wait; Tab stays in the card.
- When the window is **not on the screen** (tray, a capture from the command line), the same card comes in a small frameless window.
- Qt's own dialogs that remain (file dialog, its overwrite question) keep the W1 style: the app's icons and buttons, only a close button in the title bar.
- **Quitting with unsaved work** asks with the checkbox "Beenden und in Zukunft nicht mehr nachfragen"; ticked, it turns the question off. Settings › Allgemein › Beenden turns it on again.
**Rationale:** The same look on GNOME, Hyprland and Windows, as in the mockup; no window-manager title bar that cannot be styled; the question stays with the window it is about. The safe default protects unsaved images.
**Rejected:** Restyling QMessageBox only (W1; its layout and title bar cannot follow the mockup); a separate frameless window always (loses the link to its window, cannot be placed on Wayland).
**Consequences:**
- New questions use `AppDialog`, not QMessageBox.
- A card is no separate window for screen readers; it carries its title and text as accessible name and description (still to check with Orca and Narrator).

## D-043 The mark moves: start, update and countdown

**Context:** The user wished the app a little playfulness, decent and never in the way (2026-11-12): the logo as a kind of small avatar. Drafted in the design mockup ("Logo-Animationen") and approved after two rounds: without the coloured tile, only the logo's three strokes, so the mark takes the colour of its place and is no foreign body in the countdown.
**Decision:**
- **The mark** is the logo's three strokes (top-left frame corner, bottom-right corner, slash), drawn by the app (`src/ui/LogoMark`: `LogoPose`, `LogoMark::paint`, `LogoAnimator`) and by the extension (`countdown.js`, Cairo), in the colour of the place where it stands.
- **Start:** in the empty editor, once per start of the app (about 1.2 s): the frames move out from the middle, the slash springs up in the centre, then a soft brightening and the frames twitch inwards like a shutter, as if the slash were photographed. The brightening is gentle on purpose (light-sensitive people, WCAG 2.3): the whole view brightens with at most 45 % white (25 % on dark), rising in 180 ms and fading in 500 ms, once. First drafted as an 80 % flash, then tried as a glow around the mark only (lost its effect), settled after testing (2026-11-12). The app can be used at once.
- **Update:** the first time the update bar shows a version (`Settings::announcedUpdate`): the bar grows by 16 px, the mark turns 45° counterclockwise so the right corner becomes an arrowhead ">", the slash lies flat and joins it as the shaft while the left corner fades, the arrow nudges twice to the right (towards the button), then everything turns back and the bar shrinks (about 2.7 s).
- **Countdown** (app and extension alike): an egg timer, and **the animation leads, the seconds only orient** (revised 2026-11-12 after testing: the turns cut short by the second ticks did not look good). The display appears empty and is wound up first: the ring fills while the mark turns back once, with a spring (0.65 s). Then each second the mark turns a share of a full turn counterclockwise while the ring empties in step, blue turning red over the last half. The last turn always runs to its end (ring gone), then the corners snap like a shutter, then the display goes away and the screen freezes (D-011). The countdown is never in the picture (D-004); the capture comes about 1.3 s after the set delay. The title has no seconds ("Gleich wird aufgenommen"), so nothing invites counting.
- **Rules:** each animation at most once per occasion, short, no sound, never delaying work, never in a capture. The system's "fewer animations" counts (`ui/Motion`: GNOME `enable-animations`, Windows client-area animations; in the extension `St.Settings.enable_animations`): then the end states appear without movement. `NSL_REDUCED_MOTION=1` or `0` overrides it for tests.
**Rationale:** The mark gives the app a face without decoration; drawing it from strokes lets it change shape (arrow, timer) instead of swapping pictures, and keeps it sharp at every size and in light and dark.
**Rejected:** A splash screen at start (delays work); the coloured tile in the countdown and the bar (looked like a foreign body); a continuous hand in the countdown instead of the turning mark (first draft).
**Consequences:**
- The countdown's look changed on all platforms (D-025); its title is translated by the app.
- The GNOME countdown's look is not yet seen on a real desktop (headless shell: no screenshots).

## D-044 Settings as an overlay in the window

**Context:** On GNOME the settings window took the screen's whole height (its "Allgemein" tab had grown long); moved, it reached past the screen, and Qt's own title bar on Wayland could not be held on screen (2026-11-12). The tabs along the top also crowded on small windows. Drafted in the design mockup ("Einstellungen") and approved.
**Decision:**
- "Einstellungen" (F2) is no window of its own but an **overlay over the main window** (`SettingsDialog`, now a widget): a card over the dimmed window, like the dialogs (D-042), at most 880 × 640 px and never larger than the window minus 24 px. Each page scrolls inside the card, so nothing can reach past the screen.
- **Navigation on the left** (Allgemein, Aufnahme, Speichern, Farben und Stile, Tastenkürzel on Windows, Updates), the page's name and ✕ above the page. When the card is narrower than 720 px, the navigation becomes a row on top that scrolls sideways, and the card fills the window minus 16 px.
- **New page "Aufnahme":** how regions are picked, the countdown's place and click, the GNOME extension. "Allgemein" keeps language, advanced mode, tray and quitting.
- Escape, ✕ or a click beside the card close it; every change applies at once, nothing is lost. While it is open, the window behind takes no input, its shortcuts rest, Tab stays in the overlay, and the global hotkeys wait. Opened from the tray, the main window comes up first.
**Rationale:** It always fits, whatever the screen, scale or window size, and looks the same on every desktop; the window manager's title bar no longer matters.
**Rejected:** A smaller window sized to the screen (the GNOME title bar problem stays); a side sheet sliding in from the right (too narrow for the countdown picture and the hotkey table).
**Consequences:**
- `SettingsDialog::exec()` waits in its own event loop, like QDialog did; questions from inside it (AppDialog) open on top of it.
- D-030's "tabs" are now pages in the navigation.

## D-045 Light or dark: a setting, and the system's choice from the desktop portal

**Context:** The AppImage stayed light on a dark GNOME (2026-11-12). Qt learns the colour scheme from its platform theme; on GNOME it prefers its GTK theme plugin, which the build from source has (Qt from aqtinstall) but the AppImage does not carry (it would pull GTK in). Without it Qt reports "unknown", which the app took as light. The settings also had no way to choose.
**Decision:**
- **Setting** "Erscheinungsbild" in Einstellungen › Allgemein: "Wie das System" (default), "Hell", "Dunkel"; applies at once (`Settings::appearance`).
- **The system's choice** comes from `ui/ColorScheme`: on Linux the app asks the desktop portal itself (`org.freedesktop.portal.Settings`, `org.freedesktop.appearance` `color-scheme`: 1 dark, 2 light, 0 no preference = light) and follows its `SettingChanged` signal, whatever platform theme Qt found. Without a portal (and on Windows and macOS) Qt's answer counts, as before.
- `Theme::current()` asks `ColorScheme`; the whole app switches live (main window, dialogs, settings overlay, trim window).
**Rationale:** The portal is how GNOME, KDE and the wlroots portals publish light and dark today, also to sandboxed apps; asking it directly needs no GTK in the AppImage.
**Rejected:** Bundling Qt's GTK theme plugin (pulls GTK 3 and its dependencies into the AppImage, the classic source of AppImage breakage); reading GNOME's gsettings key (GNOME-only).
**Consequences:** On a desktop without a portal and without Qt's GTK theme, "Wie das System" stays light; the setting still offers dark. Switching repolishes every widget; anything that reacts to each widget's palette change must stay cheap (the settings overlay redrew its icons for each one and froze the app for 20–40 s, fixed 2026-11-13; `tst_themeswitch` checks that switching with the settings open takes at most ten times as long as without; about 2–3 times now).

## D-046 First macOS build: an app bundle in a disk image, built in CI, signed ad hoc

**Context:** macOS is a target since D-002, but nothing was built for it yet (2026-11-13). Before the ScreenCaptureKit backend is written, the editor and the shared core should build and run on a Mac, so that problems with Apple's Clang, the bundle layout and Qt's deployment show up early. Nobody on the team builds on a Mac day to day.
**Decision:**
- **Bundle:** on macOS the program is `Snapslash.app` (`MACOSX_BUNDLE`, bundle id `ch.netslash.Snapslash`, the app id of D-036), with `resources/macos/Info.plist.in` and the icon `resources/macos/Snapslash.icns` (the logo on Apple's icon grid: 824 of 1024 px). Minimum macOS 14.4 (D-052), set as `CMAKE_OSX_DEPLOYMENT_TARGET`.
- **Package:** `scripts/build-macos-app.sh` builds one **universal** program (arm64 and x86_64; Qt for macOS is universal), puts Qt into the bundle with `macdeployqt`, adds Qt's German texts under `Contents/Resources/translations`, signs the bundle **ad hoc** (`codesign --sign -`), checks that it reports its version and packs it with a link to `/Applications` into `snapslash-<version>-macos.dmg`.
- **CI:** the CI workflow builds and tests on `macos-15` (arm64, Debug, `-Wall -Wextra`, warnings as errors), and `macos.yml` builds the disk image for every pull request as a workflow artifact, like the AppImage (D-041).
- **Not yet:** no capture backend ("Fenster", "Bereich" and "Bildschirm" say that capturing is not supported, as on Windows before D-022; since D-047 there is one), no global hotkeys, no update path (installation kind *Other*), no macOS file in the releases.
**Rationale:** The build is cheap to keep green in CI and gives a Mac user something to open: paste, drag & drop and the editor work. A universal program means one file for Apple silicon and Intel Macs.
**Rejected:** Developer ID signing and notarisation now (needs the paid Apple account, Q-36; the screen recording permission only matters once the backend exists). Two separate programs per architecture (twice the files for no gain).
**Consequences:**
- Without a Developer ID macOS refuses to open the downloaded app at first; the user allows it once (macOS 15: Systemeinstellungen › Datenschutz & Sicherheit › "Dennoch öffnen"). The app is signed ad hoc, so it runs on Apple silicon.
- Tried on a Mac on 2026-11-13: the disk image from CI opens, the editor works.
- Next: the ScreenCaptureKit backend (D-047), then signing (Q-36), then the disk image in the releases.

## D-047 macOS capture: ScreenCaptureKit freezes everything, the app's own overlay picks

**Context:** The first macOS build (D-046) runs the editor; capture was missing (2026-11-13). D-002 chose ScreenCaptureKit; D-011 asks for a frozen screen before the user selects, D-004 for windows without shadow.
**Decision:**
- **Freeze:** right after the countdown, `MacCapture::Freeze` asks ScreenCaptureKit for the displays and the windows on screen and requests, all at once, one `SCScreenshotManager` picture per monitor and one per window (`SCContentFilter` with a single window, `ignoreShadowsSingleWindow`, not opaque): each window alone, also where it is covered, without shadow and with its rounded corners transparent. Pickable are the normal windows (layer 0) of other apps, at least 20 × 20 points; the order (topmost first) and the frames come from Core Graphics' window list, which ScreenCaptureKit does not give. The window pictures stay as Core Graphics images until one is picked.
- **Pick:** the app's own `CaptureOverlay`, as on Windows (D-022, D-023, D-024): window highlight, region with magnifier, screen. Its windows are lifted above the menu bar and the Dock (`NSScreenSaverWindowLevel`, on every Space). Qt's screens are in points; the overlay works in pixels, laid out with `PickGeometry::nativeLayout` as on Wayland (D-031).
- **Result:** the window picture is the window itself, no margin to crop (`cornerRadius` 0: the corners are already in the picture); the shared core trims and cleans as on every platform (D-009, D-010). Colours are converted to sRGB. Alt + Print's "active window" is the topmost window of another app, as the app itself is hidden.
- **Permission:** without "Screen Recording" macOS shows only the desktop picture. The backend then asks macOS once (`CGRequestScreenCaptureAccess`, which also puts Snapslash into the list) and says where to switch it on; macOS applies it after a restart of the app.
- Videos (F-50) and global hotkeys (F-42, Q-16) on macOS are not part of this step (hotkeys: D-048, videos: D-049).
**Rationale:** One way for all three modes, and the same overlay and behaviour as on Windows. ScreenCaptureKit's single-window filter gives exactly what D-004 asks for, without a shadow to cut off.
**Rejected:** `CGWindowListCreateImage` (deprecated, removed in macOS 15). The system's own picker (`SCContentSharingPicker`): another look, no region mode, no frozen screen. Capturing only the picked window after the pick: the window could have changed since the freeze (D-011).
**Consequences:**
- With the ad-hoc signature (D-046) macOS ties the permission to the exact build: after installing another build it must be switched off and on again, or reset with `tccutil reset ScreenCapture ch.netslash.Snapslash` (Q-36).
- Freezing many windows at Retina resolution takes memory for a moment; the pictures are dropped right after the pick.

## D-048 macOS: global hotkeys with Carbon, Cmd + Shift + 6 to 9; updates by disk image

**Context:** The macOS app captures (D-047), but the hotkeys of F-42 and a way to update were missing (2026-11-13). Macs have no Print key, and Cmd + Shift + 3, 4 and 5 are the system's own screenshot keys (Q-16). The update dialog showed the steps for a build from source, with GNOME, also on a Mac.
**Decision:**
- **Hotkeys:** Carbon's `RegisterEventHotKey`, exclusive, so a key another app holds shows as taken, as on Windows (D-035). Defaults: **Cmd + Shift + 6** (last mode), **7** (screen), **8** (active window), **9** (region); changeable in the same settings tab. Letters and digits are looked up on the current keyboard layout (a Swiss keyboard has Y and Z swapped, a French one the digits on Shift); function, arrow and similar keys have fixed codes.
- **Updates:** a new installation kind *macOS app* (the program runs from `….app/Contents/MacOS`). The update dialog explains the disk image of the chosen version: download, open, drag into Programme, switch the screen recording permission off and on again. The release workflow publishes `snapslash-<version>-macos.dmg` with the other files.
**Rationale:** `RegisterEventHotKey` needs no permission; the alternatives do. The keys right after the system's own are easy to remember and free in common apps. A self-replacing update makes little sense while every new ad-hoc-signed build needs the permission again (Q-36).
**Rejected:** An event tap (`CGEventTapCreate`) or `NSEvent` global monitors: they need the accessibility or input monitoring permission, a third prompt. Replacing the bundle from the app: later, with a Developer ID.
**Consequences:** Carbon is old but still the documented way for global hotkeys; if Apple removes it, the hotkeys go with it. The Escape key during the countdown is not global on macOS yet; a click cancels it (D-025).

## D-049 macOS videos: the image overlay picks, a ScreenCaptureKit stream records

**Context:** The last missing piece of F-50 on macOS (2026-11-13). D-039 shares everything but the pick and the frames; Windows picks in the app's own overlay and streams with Windows.Graphics.Capture.
**Decision:**
- **Pick:** `MacBackend::pickForVideo`, the freeze and overlay of D-047 in video mode (window or screen, no region), as on Windows.
- **Frames:** one `SCStream` per window or monitor (`MacCapture::Stream`), 30 fps at most, with the pointer, BGRA in sRGB; the newest frame is kept until the controller asks for it, so a still window costs nothing. A window is recorded alone (`desktopIndependentWindow`, without shadow), also while covered; several monitors are put side by side as on Windows.
- **Indicator:** monitor recordings leave out the app's own windows (`excludingApplications`), so the indicator is not in the video, on every monitor. Countdown and indicator stay visible over other apps (`NSStatusWindowLevel`, not hidden when the app is inactive).
- A stream that macOS ends (window closed, permission withdrawn) ends the recording with a message.
**Rationale:** The same flow as on Windows; ScreenCaptureKit is the only supported way to stream single windows on macOS 14 and later.
**Rejected:** `AVCaptureScreenInput` (deprecated, screens only). `SCRecordingOutput` (macOS 15, writes the file itself): the shared encoder, trimming and the 10-minute limit (D-039) would be bypassed.
**Consequences:** H.264 comes from Qt's FFmpeg with VideoToolbox, which every Mac has. Audio stays out (F-50). Tried on a Mac with 1.1.0-beta.1 (2026-11-13): recording and trimming work.

## D-050 Image size: the kept part is resampled into a new image, annotations scale with it

**Context:** User feedback (2026-11-28): screenshots for a project must have a given size in pixels. Wanted, after Affinity's "Resize Document" and "Document Setup": width and height linked by default, unlinkable, a choice of resampling, and an anchor that decides where the image is cut. A first version kept the size as a factor applied at export, like the crop (D-020); in use that was illogical: after crop and resize, the crop tool showed the original image in its original pixels again, so the resized image could not be cropped further. Cropping is a step that follows the resize.
**Decision:**
- **Model:** "Skalieren" is a real step in the document's history (`ResizeImageCommand`): the kept part of the image is resampled once and **becomes the new base image**; the crop is then the whole new image. Every annotation, hidden ones included, is moved and scaled with it, line widths, fonts and badges through its image scale (`RectItem::setImageScale`), so it stays editable. The image scale (D-015) is multiplied by the factor: a scale-2 capture at half the size is a scale-1 image. Undo restores the old image, crop, scale and every annotation's geometry exactly (`RectItem::Geometry`). A later crop works on the new image in its pixels, as one would expect; growing a crop back beyond a resize needs undo. Annotations outside the kept part stay hidden (D-020) and return with undo.
- **Dialog "Bildgrösse"** (button in the top bar, Ctrl+Alt+I): width and height of the result with a chain between them (linked by default), "Neu berechnen" (method), a 3 × 3 anchor, a line with the result. Two modes, like Affinity's "Rescale" and "Anchor to Page": **Skalieren** computes the pixels anew; with a different aspect ratio the image is **filled and the rest cut off at the anchor** (no stretching, no margin). **Zuschneiden** only cuts to the size at the anchor (at most the whole image, D-004); it is an ordinary `SetCropCommand`. Each is one undo step.
- A target within one result pixel of the crop's aspect ratio does not cut: that is what linked fields give after rounding; each axis then gets its own factor for the pixels, the annotations' line widths the mean.
- **Resampling** (`imaging/Resample`): nearest neighbour (Qt), and separable bilinear, bicubic (Catmull-Rom) and Lanczos 3 filters of our own on premultiplied colours, with the filter widened when shrinking so every source pixel counts. Default bicubic; the last used method is remembered (reset with the styles). Overshoot is clamped to the alpha, so transparent window corners stay clean. Largest result side 12000 px.
**Rationale:** Annotations are vectors with an image scale, so they can follow the image without losing anything; only the base image's pixels are computed anew. That keeps D-012's promise (everything editable until export) and makes crop and resize steps in the order the user takes them.
**Rejected:** A scale factor applied at export (the first version, see context). Flattening the annotations into the image (they would no longer be editable). Stretching to a different aspect ratio (distorts text and UI; Q-37).
**Consequences:** Pixelated areas recompute from the resampled image. Enlarging is allowed but adds no detail; the dialog says so. The undo stack holds the image before each resize (shared, not copied, until changed).

## D-051 Files: never overwrite without a question, open only PNG, JPEG and WebP

**Context:** Code review (2026-12-22). A naming pattern without `{Zeit}`, e.g. `{Titel}`, gave every capture of a window the same name, so a series (F-52), a command-line capture, Ctrl+S or a video replaced the previous file silently. Opening, dropping or pasting an image replaced an unsaved one without the question the recent captures ask. The file dialog's "Alle Dateien" and drag & drop accepted every format Qt can read, SVG and ICNS among them, whose readers have known vulnerabilities in Qt 6.8.3.
**Decision:**
- Files saved without a dialog get a number if the name is taken: `Home.png`, `Home_2.png`, … (`FileNames::freePath`). Only the save dialog overwrites, after its own question.
- An image that comes in from a file or the clipboard asks first when the current one has unsaved changes. A new capture still replaces it, as before.
- `ImageFile::read` recognises PNG, JPEG and WebP by their first bytes and uses only that format's reader. All other formats are refused with a message.
- File names keep the letters of every language ("Über", "Zürich"); before, only a-z survived. Names are shortened to 200 bytes in UTF-8.
**Rejected:** Asking before overwriting on Ctrl+S: it is meant to save without a question. Overwriting the file of the same image on a second Ctrl+S: with the default pattern, which has the time in it, every save already is a new file.
**Consequences:** BMP, GIF, TIFF and the like, which happened to open before, no longer do; F-06 never promised them.

## D-052 Qt 6.12 LTS, and a new Qt version about every six months

**Context:** Code review (2026-12-22). Qt 6.8.3 was the last open-source release of 6.8; later patch releases are commercial only, so its known vulnerabilities (Markdown, JSON, HTTP, SVG and others) stay open. Qt 6.12 is the current LTS release.
**Decision:**
- **Qt 6.12.1** on all platforms, for development, CI and packages; CMake asks for 6.12 or later, so no older Qt is used by accident.
- **macOS 14.4** is the new minimum (Qt 6.12's own), instead of 14.0. Windows 10 (1903 and later) and glibc 2.35 for the AppImage stay.
- The AppImage builds LayerShellQt 6.8.4 with ECM 6.33 (needs CMake 3.30); LayerShellQt uses Qt's private API and has to fit the Qt version. Qt's Wayland platform plugins are one file now, `libqwayland.so`.
- Since 6.12 Qt Multimedia itself links libva, where 6.8 left it to its FFmpeg, which loads it only when needed. In the AppImage the script points Qt Multimedia at Qt's own stand-in for libva, so the app still starts without libva and uses the system's, never a packed one (D-041).
- Open-source patch releases of a Qt version end when the next one is out, for LTS versions too. The project therefore moves to the next open-source Qt release when it appears, about every six months.
**Rejected:** Staying on 6.8.3 (no more fixes). A commercial licence for the 6.8 patches. Another UI toolkit or Rust with a web view (Tauri): a rewrite of most of the app, with a web engine to keep up to date instead of Qt; the reasons of D-013 still hold.
**Consequences:** Qt 6.12 is the last version that runs on Windows 10. The next Qt upgrade has to decide whether Windows 10 is dropped (Q-38). H.264 on Linux still needs the graphics card (Q-28).

## D-053 Windows on Umbriel and Sway: ext-image-copy-capture, positions from the compositor's socket

**Context:** Window capture fails on Umbriel, the wlroots-based compositor of Noctalia (issue #50): D-031 knows windows only on Hyprland. The issue asks for a way that works on every compositor. For the window's **contents** there is one now: ext-image-copy-capture with ext-foreign-toplevel-list, offered by Umbriel, Sway (1.12 or later), labwc, Hyprland, COSMIC and others (not by niri, KWin and Wayfire). For its **position**, which the pick on the frozen screen needs, there is none: no Wayland protocol tells an app where windows are.
**Decision:**
- **Contents** (`WaylandFreeze`): one session per visible window, which tells the buffer's size and format, then one frame per window together with the monitors' wlr-screencopy frames. A window that changes its size meanwhile is tried again; after 5 s a window without an answer is left out.
- **Positions** (`WindowList`): a small reader per compositor. `UmbrielIpc` asks Umbriel's socket (`{"cmd":"windows"}`), `SwayIpc` Sway's (`get_tree`). Both give each window's identifier in ext-foreign-toplevel-list, which connects position and contents.
- **Stacking order:** Sway's tree has it for floating windows. Umbriel does not report it but lists windows by how recently they had the focus; approximated as on Hyprland: scratchpad, pinned, full screen and floating, tiled.
- **Hyprland keeps** its own protocol (D-031): it works there, also on older versions, and videos use it.
- The pick stays interactive (D-003), and the picture is the window alone, without the compositor's border, title bar, shadow and rounding (D-004).
**Rejected:** A list or thumbnails of all windows to choose from, which would need no positions and so work on labwc and COSMIC too: a second way to pick, different from all other platforms. Possible later (Q-40).
**Consequences:**
- Another compositor needs only a reader for its window list, if it offers ext-image-copy-capture and gives the windows' identifiers.
- Videos of single windows still work only on Hyprland (Q-39).
- Sway (wlroots 0.20) draws window pictures at scale 1, also on a monitor with a higher scale: they are less sharp there than the monitor's picture. Umbriel uses the monitor's scale.
- Tested on 2026-12-23 with Sway 1.12 and Umbriel 1.1.0, both headless with software rendering, Umbriel in a virtual machine: windows side by side, covered and scrolled half out of view, scales 1, 1.5 and 2, the pick with the pointer up to the saved file. The reporter of issue #50 confirmed it the same day on a real Umbriel desktop with two monitors.
