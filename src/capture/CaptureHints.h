#pragma once

#include <QString>
#include <QVariantMap>

// The hints along the top of the capture overlay and under the countdown,
// in the app's language (D-038). The app's own overlay draws them; the GNOME
// extension gets them with every capture, so it holds no texts of its own.
namespace CaptureHints {

QString window();
QString screens(); // with more than one monitor
QString screen();  // with one monitor
QString regionFirstCorner();
QString regionSecondCorner();
QString regionDrag();
// `clickCancels`: "Esc oder Klick", else only "Esc" (F-04).
QString countdown(bool clickCancels = true);
// The countdown's title. Without the seconds: the egg timer shows the time,
// and its animation runs to its end (D-043).
QString countdownTitle();
// Under the countdown of a video whose stop button appears on a monitor that
// is not recorded; `several`: more than one other monitor (D-039).
QString stopOnOtherScreen(bool several);
// Picking for a video (F-50): no region.
QString videoWindow();
QString videoScreens();
QString videoScreen();

// All of them for the extension's Capture option "hints" (a{sv} of strings), keyed as
// overlay.js and countdown.js expect.
QVariantMap forExtension(bool countdownClickCancels = true);

} // namespace CaptureHints
