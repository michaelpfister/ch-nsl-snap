#include "app/FileNames.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

namespace FileNames {

namespace {

// Linux and macOS allow 255 bytes per file name; this leaves room for the
// extension and a number (freePath).
constexpr int kMaxNameBytes = 200;

// Keeps letters, digits, ".", "-" and "_"; runs of anything else become one "_".
QString slug(const QString &text)
{
    // One form for "ü": macOS may deliver it as "u" plus separate dots.
    QString result = text.normalized(QString::NormalizationForm_C);
    // Without the Unicode option \w means a-z only and umlauts would go.
    static const QRegularExpression others(QStringLiteral(R"([^\w.-]+)"),
                                           QRegularExpression::UseUnicodePropertiesOption);
    result.replace(others, QStringLiteral("_"));
    while (result.startsWith(u'_') || result.startsWith(u'.'))
        result.remove(0, 1);
    while (result.endsWith(u'_') || result.endsWith(u'.'))
        result.chop(1);
    return result;
}

// At most `length` characters and kMaxNameBytes bytes in UTF-8, where letters
// beyond a-z take two bytes or more.
QString shorten(const QString &text, int length)
{
    QString result = text.left(length);
    while (result.toUtf8().size() > kMaxNameBytes)
        result.chop(1);
    // Rare characters are a pair of QChars: do not leave half of one.
    if (!result.isEmpty() && result.back().isHighSurrogate())
        result.chop(1);
    return result;
}

} // namespace

QString defaultPattern()
{
    // The placeholders in the UI's language; both sets work (fromPattern).
    return QCoreApplication::translate("FileNames", "{Datum}_{Zeit}_{Titel}");
}

QString fromPattern(const QString &pattern, const QString &title, const QDateTime &time, const QString &extension)
{
    QString name = pattern.trimmed().isEmpty() ? defaultPattern() : pattern;
    name.replace(QStringLiteral("{Datum}"), time.toString(QStringLiteral("yyyy-MM-dd")), Qt::CaseInsensitive);
    name.replace(QStringLiteral("{Zeit}"), time.toString(QStringLiteral("HH-mm-ss")), Qt::CaseInsensitive);
    name.replace(QStringLiteral("{Titel}"), shorten(slug(title), 60), Qt::CaseInsensitive);
    // The English placeholders (D-038), so a pattern works in either language.
    name.replace(QStringLiteral("{Date}"), time.toString(QStringLiteral("yyyy-MM-dd")), Qt::CaseInsensitive);
    name.replace(QStringLiteral("{Time}"), time.toString(QStringLiteral("HH-mm-ss")), Qt::CaseInsensitive);
    name.replace(QStringLiteral("{Title}"), shorten(slug(title), 60), Qt::CaseInsensitive);
    name = slug(name);
    const QString suffix = QLatin1Char('.') + extension;
    if (name.endsWith(suffix, Qt::CaseInsensitive))
        name.chop(suffix.size());
    if (name.isEmpty())
        name = QStringLiteral("screenshot");
    return shorten(name, 120) + suffix;
}

QString freePath(const QString &folder, const QString &name)
{
    const QDir dir(folder);
    const QFileInfo parts(name);
    QString path = dir.filePath(name);
    for (int number = 2; QFileInfo::exists(path); ++number) {
        path = dir.filePath(QStringLiteral("%1_%2.%3")
                                .arg(parts.completeBaseName(), QString::number(number), parts.suffix()));
    }
    return path;
}

QString defaultFolder()
{
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return QDir(pictures.isEmpty() ? QDir::homePath() : pictures).filePath(QStringLiteral("Snapslash"));
}

} // namespace FileNames
