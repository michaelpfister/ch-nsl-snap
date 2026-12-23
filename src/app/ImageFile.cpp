#include "app/ImageFile.h"

#include <QCoreApplication>
#include <QFile>
#include <QImageReader>

namespace ImageFile {

namespace {

// Qt's name of the format, from the first bytes; empty for anything else.
QByteArray formatOf(const QByteArray &start)
{
    if (start.startsWith("\x89PNG\r\n\x1a\n"))
        return "png";
    if (start.startsWith("\xff\xd8\xff"))
        return "jpeg";
    if (start.startsWith("RIFF") && start.mid(8, 4) == "WEBP")
        return "webp";
    return QByteArray();
}

} // namespace

QImage read(const QString &path, QString *error, const QSize &bounds)
{
    QString reason;
    QImage image;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        reason = file.errorString();
    } else if (const QByteArray format = formatOf(file.peek(12)); format.isEmpty()) {
        reason = QCoreApplication::translate("ImageFile", "Nur PNG, JPEG und WebP werden unterstützt.");
    } else {
        QImageReader reader(&file, format);
        // Only this format's reader, no guessing among the others.
        reader.setAutoDetectImageFormat(false);
        const QSize full = reader.size();
        if (bounds.isValid() && full.isValid())
            reader.setScaledSize(full.scaled(bounds, Qt::KeepAspectRatio));
        image = reader.read();
        if (image.isNull())
            reason = reader.errorString();
    }
    if (error)
        *error = reason;
    return image;
}

} // namespace ImageFile
