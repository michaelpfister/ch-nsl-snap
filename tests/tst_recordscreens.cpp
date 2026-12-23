// Where the countdown of a video appears with two monitors, and its note
// about the stop button (F-50, D-039). Offscreen with two simulated monitors.

#include "capture/CaptureHints.h"
#include "capture/Countdown.h"
#include "recording/RecordingController.h"
#include "recording/RecordingIndicator.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QScreen>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

// Picks at once; the test says which monitors are recorded.
class ScreensBackend : public RecordingBackend
{
public:
    bool isAvailable() const override { return true; }
    QString unavailableReason() const override { return {}; }
    bool supportsWindow() const override { return true; }
    void pick(Source source) override
    {
        QMetaObject::invokeMethod(this, [this, source] { emit picked(source, QStringLiteral("Test"), QSize(160, 120)); },
                                  Qt::QueuedConnection);
    }
    void startStream() override {}
    void requestFrame() override {}
    void stopStream() override {}
    QScreen *indicatorScreen() const override { return indicator; }
    QList<QScreen *> recordedScreens() const override { return recorded; }

    QScreen *indicator = nullptr;
    QList<QScreen *> recorded;
};

} // namespace

class TestRecordScreens : public QObject
{
    Q_OBJECT

private slots:
    void countdownPlaceAndNote_data()
    {
        QTest::addColumn<QList<int>>("recorded");
        QTest::addColumn<int>("indicator"); // -1: the backend does not say
        QTest::addColumn<int>("countdown");
        QTest::addColumn<bool>("note");
        QTest::newRow("window") << QList<int>{} << -1 << 0 << false;
        QTest::newRow("first, button on second") << QList<int>{0} << 1 << 0 << true;
        QTest::newRow("second, button on first") << QList<int>{1} << 0 << 1 << true;
        // Windows and macOS: the button is always on the primary monitor.
        QTest::newRow("primary, button there") << QList<int>{0} << -1 << 0 << false;
        QTest::newRow("second, button on primary") << QList<int>{1} << -1 << 1 << true;
        QTest::newRow("both") << QList<int>{0, 1} << 0 << 0 << false;
    }

    void countdownPlaceAndNote()
    {
        QFETCH(QList<int>, recorded);
        QFETCH(int, indicator);
        QFETCH(int, countdown);
        QFETCH(bool, note);
        const QList<QScreen *> screens = QGuiApplication::screens();
        QCOMPARE(screens.size(), 2);
        QCOMPARE(QGuiApplication::primaryScreen(), screens.first());

        ScreensBackend backend;
        for (int index : std::as_const(recorded))
            backend.recorded << screens.at(index);
        backend.indicator = indicator < 0 ? nullptr : screens.at(indicator);
        RecordingController controller(&backend);
        controller.setVideoCodec(QMediaFormat::VideoCodec::MPEG4);
        controller.setCountdownTickInterval(5000);
        controller.start(RecordingBackend::Source::Screen);
        QTRY_COMPARE(controller.state(), RecordingController::State::CountingDown);

        const Countdown *shown = nullptr;
        for (QWidget *widget : QApplication::topLevelWidgets()) {
            if (auto *found = qobject_cast<Countdown *>(widget); found && found->isVisible())
                shown = found;
        }
        QVERIFY(shown);
        QVERIFY(screens.at(countdown)->geometry().contains(shown->geometry()));
        QCOMPARE(shown->note(), note ? CaptureHints::stopOnOtherScreen(false) : QString());
        controller.stop();
    }

    void noteMakesRoom()
    {
        Countdown countdown;
        const QSize plain = countdown.size();
        countdown.setNote(CaptureHints::stopOnOtherScreen(true));
        QVERIFY(countdown.height() > plain.height());
        QVERIFY(countdown.width() >= plain.width());
        countdown.setNote({});
        QCOMPARE(countdown.size(), plain);
    }
};

// Two monitors side by side. The file is given relative to the working
// directory, because a Windows path has a colon, which Qt would split at.
int main(int argc, char **argv)
{
    QTemporaryDir folder;
    QFile config(folder.filePath(QStringLiteral("screens.json")));
    if (!config.open(QIODevice::WriteOnly))
        return 1;
    config.write(R"({"screens": [
        {"name": "A", "x": 0, "y": 0, "width": 1280, "height": 720, "logicalDpi": 96, "logicalBaseDpi": 96, "dpr": 1},
        {"name": "B", "x": 1280, "y": 0, "width": 1280, "height": 720, "logicalDpi": 96, "logicalBaseDpi": 96, "dpr": 1}
    ]})");
    config.close();
    const QString before = QDir::currentPath();
    QDir::setCurrent(folder.path());
    qputenv("QT_QPA_PLATFORM", "offscreen:configfile=screens.json");
    int result = 1;
    {
        QApplication app(argc, argv);
        QDir::setCurrent(before); // else Windows cannot delete the folder
        TestRecordScreens test;
        result = QTest::qExec(&test, argc, argv);
    }
    return result;
}

#include "tst_recordscreens.moc"
