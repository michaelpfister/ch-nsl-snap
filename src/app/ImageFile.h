#pragma once

#include <QImage>
#include <QSize>
#include <QString>

// Reads image files for the editor (F-06): PNG, JPEG and WebP, nothing else.
// Qt can read many more formats, but every reader is code that an image from
// elsewhere can attack, and SVG files are not pictures of pixels at all. The
// content decides, not the extension.
namespace ImageFile {

// Null on failure, with the reason in `error` (may be null). With `bounds`
// the image is read at the size that fits into it (for thumbnails).
QImage read(const QString &path, QString *error = nullptr, const QSize &bounds = QSize());

} // namespace ImageFile
