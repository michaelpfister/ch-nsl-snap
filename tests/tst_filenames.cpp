// Tests for the file names of saved images (F-41) and the platform theme
// check that keeps the file dialogs from aborting the app (D-033).

#include "app/PlatformTheme.h"
#include "app/FileNames.h"
#include "app/ImageFile.h"

#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

class TestFileNames : public QObject
{
    Q_OBJECT

private slots:
    void defaultPatternLikeBefore()
    {
        const QDateTime time(QDate(2026, 10, 26), QTime(14, 5, 9));
        QCOMPARE(FileNames::fromPattern(FileNames::defaultPattern(), QStringLiteral("Home"), time),
                 QStringLiteral("2026-10-26_14-05-09_Home.png"));
    }

    void placeholdersAndText()
    {
        const QDateTime time(QDate(2026, 1, 2), QTime(3, 4, 5));
        QCOMPARE(FileNames::fromPattern(QStringLiteral("Anleitung {Titel} {datum}"), QStringLiteral("Einstellungen"), time),
                 QStringLiteral("Anleitung_Einstellungen_2026-01-02.png"));
    }

    void unsafeCharactersAreReplaced()
    {
        const QDateTime time(QDate(2026, 1, 2), QTime(3, 4, 5));
        // Slashes, colons and the like would make folders or fail on Windows.
        QCOMPARE(FileNames::fromPattern(QStringLiteral("{Titel}"), QStringLiteral("a/b: c*d?"), time),
                 QStringLiteral("a_b_c_d.png"));
        QCOMPARE(FileNames::fromPattern(QStringLiteral("../{Titel}"), QStringLiteral("x"), time),
                 QStringLiteral("x.png"));
    }

    void lettersOfEveryLanguageStay()
    {
        const QDateTime time(QDate(2026, 1, 2), QTime(3, 4, 5));
        const QString pattern = QStringLiteral("{Titel}");
        QCOMPARE(FileNames::fromPattern(pattern, QStringLiteral("Über Grösse prüfen – Zürich"), time),
                 QStringLiteral("Über_Grösse_prüfen_Zürich.png"));
        // The same "ü" written as "u" and separate dots (macOS).
        QCOMPARE(FileNames::fromPattern(pattern, QStringLiteral("Zu\u0308rich"), time), QStringLiteral("Zürich.png"));
        // File systems count bytes: at most 255 with extension and number.
        const QString longName = FileNames::fromPattern(QString(100, QChar(0x6F22)) + pattern,
                                                        QString(100, QChar(0x5B57)), time);
        QVERIFY(longName.toUtf8().size() <= 210);
        QVERIFY(longName.endsWith(QStringLiteral(".png")));
    }

    void existingFilesAreNotOverwritten()
    {
        QTemporaryDir dir;
        const auto create = [&dir](const QString &name) {
            QFile file(dir.filePath(name));
            return file.open(QIODevice::WriteOnly);
        };
        const QString name = QStringLiteral("Home.1.png");
        QCOMPARE(FileNames::freePath(dir.path(), name), dir.filePath(name));
        QVERIFY(create(name));
        QCOMPARE(FileNames::freePath(dir.path(), name), dir.filePath(QStringLiteral("Home.1_2.png")));
        QVERIFY(create(QStringLiteral("Home.1_2.png")));
        QCOMPARE(FileNames::freePath(dir.path(), name), dir.filePath(QStringLiteral("Home.1_3.png")));
    }

    void onlyPixelFormatsAreRead()
    {
        QTemporaryDir dir;
        QImage image(40, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        for (const char *format : {"png", "jpg", "webp"}) {
            // The content counts, not the extension.
            const QString path = dir.filePath(QStringLiteral("image-%1.dat").arg(QLatin1String(format)));
            QVERIFY(image.save(path, format));
            QCOMPARE(ImageFile::read(path).size(), QSize(40, 20));
            QCOMPARE(ImageFile::read(path, nullptr, QSize(10, 10)).size(), QSize(10, 5));
        }
        QString error;
        const QString bmp = dir.filePath(QStringLiteral("bitmap.png"));
        QVERIFY(image.save(bmp, "BMP"));
        QVERIFY(ImageFile::read(bmp, &error).isNull());
        QVERIFY(error.contains(QStringLiteral("WebP")));
        // An SVG file that calls itself PNG.
        QFile svg(dir.filePath(QStringLiteral("drawing.png")));
        QVERIFY(svg.open(QIODevice::WriteOnly));
        svg.write("<svg xmlns='http://www.w3.org/2000/svg' width='30' height='20'><rect width='30' height='20'/></svg>");
        svg.close();
        QVERIFY(ImageFile::read(svg.fileName()).isNull());
        QVERIFY(ImageFile::read(dir.filePath(QStringLiteral("missing.png")), &error).isNull());
        QVERIFY(!error.isEmpty());
    }

    void emptyGivesAName()
    {
        const QDateTime time(QDate(2026, 1, 2), QTime(3, 4, 5));
        QCOMPARE(FileNames::fromPattern(QStringLiteral("{Titel}"), QString(), time), QStringLiteral("screenshot.png"));
        QCOMPARE(FileNames::fromPattern(QString(), QStringLiteral("Home"), time),
                 QStringLiteral("2026-01-02_03-04-05_Home.png")); // empty pattern: the default
        QCOMPARE(FileNames::fromPattern(QStringLiteral("Bild.png"), QString(), time), QStringLiteral("Bild.png"));
        // Videos (F-50): the same pattern, another extension.
        QCOMPARE(FileNames::fromPattern(QStringLiteral("{Titel}"), QStringLiteral("Home"), time, QStringLiteral("mp4")),
                 QStringLiteral("Home.mp4"));
        QCOMPARE(FileNames::fromPattern(QStringLiteral("Film.mp4"), QString(), time, QStringLiteral("mp4")),
                 QStringLiteral("Film.mp4"));
    }

    void gtkThemeNeedsItsSchema()
    {
        QTemporaryDir empty;
        QTemporaryDir withSchema;
        QVERIFY(empty.isValid() && withSchema.isValid());
        QFile compiled(withSchema.filePath(QStringLiteral("gschemas.compiled")));
        QVERIFY(compiled.open(QIODevice::WriteOnly));
        compiled.write(QByteArrayLiteral("GVariant\0\0org.gtk.Settings.FileChooser\0\0"));
        compiled.close();
        const QString none;

        // GTK asked for, no schema anywhere (NixOS without a wrapped binary).
        QVERIFY(PlatformTheme::gtkWithoutSchemas(QStringLiteral("gtk3"), QStringLiteral("Hyprland"),
                                                 {empty.path(), QStringLiteral("/nonexistent")}));
        // Qt picks GTK by itself on GTK-based desktops.
        QVERIFY(PlatformTheme::gtkWithoutSchemas(none, QStringLiteral("ubuntu:GNOME"), {empty.path()}));
        // The schema in any of the folders: GTK is fine.
        QVERIFY(!PlatformTheme::gtkWithoutSchemas(QStringLiteral("gtk3"), none, {empty.path(), withSchema.path()}));
        // No GTK at all: nothing to check.
        QVERIFY(!PlatformTheme::gtkWithoutSchemas(none, QStringLiteral("Hyprland"), {empty.path()}));
        QVERIFY(!PlatformTheme::gtkWithoutSchemas(QStringLiteral("xdgdesktopportal"), QStringLiteral("GNOME"),
                                                  {empty.path()}));
        QVERIFY(!PlatformTheme::gtkWithoutSchemas(QStringLiteral("kde:gtk3"), none, {empty.path()}));
    }
};

QTEST_MAIN(TestFileNames)
#include "tst_filenames.moc"
