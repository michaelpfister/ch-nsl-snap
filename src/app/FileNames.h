#pragma once

#include <QDateTime>
#include <QString>

// File names for saved images (F-41). The pattern is a text with
// placeholders, set in the settings:
//   {Datum} 2026-10-26   {Zeit} 14-05-09   {Titel} the window title, "Bereich", …
namespace FileNames {

QString defaultPattern(); // "{Datum}_{Zeit}_{Titel}"

// The file name for `pattern`, with ".png" (or `extension`, "mp4" for
// videos, F-50). Letters and digits of every language stay, so do ".", "-"
// and "_"; anything else becomes "_" (some of it is not allowed in file names
// on Windows, macOS or Linux). An empty result becomes "screenshot".
QString fromPattern(const QString &pattern, const QString &title, const QDateTime &time,
                    const QString &extension = QStringLiteral("png"));

// The path for `name` in `folder`; if a file has that name already, the name
// gets a number ("Home.png", "Home_2.png", ...), so nothing is overwritten.
QString freePath(const QString &folder, const QString &name);

// ~/Pictures/Snapslash (or the home folder if there is no pictures folder).
QString defaultFolder();

} // namespace FileNames
