// Tests for resampling a resized image (F-13).

#include "imaging/Resample.h"

#include <QElapsedTimer>
#include <QTest>

namespace {

const Resample::Method kAll[] = {Resample::Method::Nearest, Resample::Method::Bilinear,
                                 Resample::Method::Bicubic, Resample::Method::Lanczos3};
const Resample::Method kFilters[] = {Resample::Method::Bilinear, Resample::Method::Bicubic,
                                     Resample::Method::Lanczos3};

} // namespace

class TestResample : public QObject
{
    Q_OBJECT

private slots:
    void exactSizeAndUniformColour()
    {
        QImage image(101, 67, QImage::Format_ARGB32);
        image.fill(QColor(40, 80, 120));
        for (Resample::Method method : kAll) {
            for (const QSize size : {QSize(50, 33), QSize(37, 61), QSize(250, 140), QSize(1, 1)}) {
                const QImage out = Resample::scaled(image, size, method).convertToFormat(QImage::Format_ARGB32);
                QCOMPARE(out.size(), size);
                QCOMPARE(out.pixelColor(0, 0), QColor(40, 80, 120));
                QCOMPARE(out.pixelColor(size.width() / 2, size.height() / 2), QColor(40, 80, 120));
                QCOMPARE(out.pixelColor(size.width() - 1, size.height() - 1), QColor(40, 80, 120));
            }
        }
    }

    void sameSizeIsUnchanged()
    {
        QImage image(20, 10, QImage::Format_ARGB32);
        image.fill(Qt::red);
        image.setPixelColor(3, 4, Qt::blue);
        const QImage out = Resample::scaled(image, image.size(), Resample::Method::Lanczos3);
        QCOMPARE(out.convertToFormat(QImage::Format_ARGB32), image);
    }

    void shrinkingAveragesFineDetail()
    {
        // One-pixel stripes shrunk to half: a filter blends them to grey,
        // where plain sampling would keep only one of the colours.
        QImage image(64, 64, QImage::Format_ARGB32);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                image.setPixelColor(x, y, x % 2 ? Qt::white : Qt::black);
        for (Resample::Method method : kFilters) {
            const QImage out = Resample::scaled(image, QSize(32, 32), method).convertToFormat(QImage::Format_ARGB32);
            const int grey = out.pixelColor(16, 16).red();
            QVERIFY2(grey > 100 && grey < 155, qPrintable(QString::number(grey)));
        }
    }

    void nearestDuplicatesPixels()
    {
        QImage image(2, 1, QImage::Format_ARGB32);
        image.setPixelColor(0, 0, Qt::black);
        image.setPixelColor(1, 0, Qt::white);
        const QImage out = Resample::scaled(image, QSize(4, 2), Resample::Method::Nearest)
                               .convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(out.pixelColor(0, 1), QColor(Qt::black));
        QCOMPARE(out.pixelColor(1, 0), QColor(Qt::black));
        QCOMPARE(out.pixelColor(2, 0), QColor(Qt::white));
        QCOMPARE(out.pixelColor(3, 1), QColor(Qt::white));
    }

    void transparencyStaysCleanAtHardEdges()
    {
        // An opaque white window with a transparent margin (rounded corners
        // are like that): far from the edge it stays transparent, and no
        // pixel gets a colour brighter than its alpha allows (overshoot of
        // the sharp kernels).
        QImage image(80, 80, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        for (int y = 20; y < 60; ++y)
            for (int x = 20; x < 60; ++x)
                image.setPixelColor(x, y, Qt::white);
        for (Resample::Method method : kFilters) {
            const QImage out = Resample::scaled(image, QSize(30, 30), method);
            QCOMPARE(out.format(), QImage::Format_ARGB32_Premultiplied);
            QCOMPARE(qAlpha(out.pixel(0, 0)), 0);
            QCOMPARE(QColor::fromRgba(out.pixel(15, 15)).alpha(), 255);
            for (int y = 0; y < out.height(); ++y) {
                // The stored (premultiplied) values; pixel() would undo that.
                const auto *line = reinterpret_cast<const QRgb *>(out.constScanLine(y));
                for (int x = 0; x < out.width(); ++x) {
                    const QRgb p = line[x];
                    QVERIFY(qRed(p) <= qAlpha(p) && qGreen(p) <= qAlpha(p) && qBlue(p) <= qAlpha(p));
                }
            }
        }
    }

    void largeShrinkIsQuick()
    {
        // A 4K capture to half, as in the dialog. Optimised it takes a
        // fraction of a second; unoptimised debug builds (MSVC on the ARM64
        // runner) take a few. The limit catches a real slip, e.g. a filter
        // that is no longer separable (several times slower), not jitter.
        QImage image(3840, 2160, QImage::Format_ARGB32);
        image.fill(Qt::gray);
        QElapsedTimer timer;
        timer.start();
        const QImage out = Resample::scaled(image, QSize(1920, 1080), Resample::Method::Lanczos3);
        QCOMPARE(out.size(), QSize(1920, 1080));
        QVERIFY2(timer.elapsed() < 10000, qPrintable(QString::number(timer.elapsed())));
    }
};

QTEST_GUILESS_MAIN(TestResample)
#include "tst_resample.moc"
