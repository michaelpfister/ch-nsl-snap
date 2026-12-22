#pragma once

#include "app/CommandLine.h"
#include "app/SingleInstance.h"
#include "capture/CaptureResult.h"
#include "editor/Tool.h"
#include "recording/RecordingController.h"
#include "update/Releases.h"

#include <QColor>
#include <QMainWindow>

#include <memory>
#include <optional>

class CaptureBackend;
class GlobalHotkeys;
class EditorView;
class PropertiesPanel;
class QComboBox;
class QLabel;
class QPushButton;
class UpdateBar;
class QSystemTrayIcon;
class QTimer;
class QToolButton;
class QUndoStack;
class RecentCaptures;
class RecordingBackend;
class ToolRail;
class UpdateChecker;
struct FrameStyle;
struct RedactStyle;
struct ReplaceStyle;
struct TextStyle;
struct ArrowStyle;
struct MarkerStyle;
class ArrowItem;
class MarkerItem;
class TextItem;
class ReplaceItem;
class RedactItem;
struct Theme;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Re-colours icons after a light/dark switch; the style sheet itself is
    // set on the application (Theme::apply).
    void applyTheme(const Theme &theme);

    // A request from the command line (F-48), from this start or handed
    // over by a later one (SingleInstance). Without a capture it shows the
    // editor; with one it captures, then saves to the save folder or, with
    // `open`, shows the capture in the editor. `reply` is called once with
    // the outcome and the saved path or the error.
    void runRequest(const CommandLine::Request &request, const SingleInstance::Reply &reply);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    QWidget *createTopBar();
    void createShortcuts();
    // Tray icon (F-45), if the desktop has a tray.
    void createTrayIcon();
    void showEditor();
    // Hides the window if the tray icon is there and the setting allows it.
    bool hideToTray();
    // "Beenden": asks first if the image is neither saved nor copied.
    void quit();

    void captureWindow();
    void captureRegion();
    void captureScreen();
    // Ctrl+N: the mode of the last capture (F-46).
    void captureLastMode();
    // `delay` in seconds; -1: the timer in the top bar (F-04).
    // `activeWindow`: the window with the focus, without picking (F-42).
    void startCapture(CaptureResult::Kind kind, int delay = -1, bool activeWindow = false);
    // Global hotkeys (F-42): registers the keys from the settings.
    void createGlobalHotkeys();
    // Once on Windows: Print opens the Snipping Tool (D-035).
    void showPrintKeyHint();
    void setUpAppImage();
    QToolButton *modeButton(CaptureResult::Kind kind) const;
    void onCaptured(const CaptureResult &result);
    void onCaptureEnded(bool showWindow = true);
    // A capture from the command line without --open: straight into the
    // save folder, the editor's image stays as it is. Returns the path, or
    // an empty string and the error in `error`.
    QString saveCapture(const CaptureResult &result, QString *error);
    // Videos (F-50, D-039). `delay`: -1 for the timer in the top bar.
    void startRecording(RecordingBackend::Source source, int delay = -1);
    void stopRecording();
    void onRecordingFinished(const RecordingController::Result &result);
    void onRecordingEnded(bool showWindow);
    // The video to keep (the whole recording or a trimmed part, F-51):
    // into the save folder, with a note in the status bar or the tray.
    // `note` goes before it, e.g. that the limit was reached.
    void keepVideo(const QString &path, const QString &title, const QString &note);
    // Moves a finished video from its temporary file into the save folder
    // (F-41); returns the path, or an empty string and the error.
    QString saveVideo(const QString &temporary, const QString &title, QString *error);
    // Ends the command-line request, if one is running.
    void finishRequest(CommandLine::Outcome outcome, const QString &detail = QString());

    void openImage();
    void pasteImage();
    // Asks first if the current image has unsaved changes. Returns whether
    // the file is now in the editor.
    bool loadImageFile(const QString &path);
    // A click in "Letzte Aufnahmen" (F-52): into the editor, asking first
    // if the image there is neither saved nor copied.
    void openRecentCapture(const QString &path);
    void saveImage();
    void saveImageAs();
    bool writeImage(const QString &path);
    // The file name from the pattern in the settings (F-41).
    QString suggestedFileName() const;
    // After saving or copying: no question when clearing (F-10).
    void markHandedOff();
    bool hasUnsavedChanges() const;
    // "… weder gespeichert noch kopiert. <question>" with Yes / Cancel.
    // Asks before throwing away an image that is neither saved nor copied;
    // `offerDontAsk` adds the checkbox that turns the question off (quit).
    bool confirmDiscard(const QString &question, const QString &action, bool offerDontAsk = false);
    bool confirmQuit();
    // Feedback on Kopieren / Speichern: check mark and text for a moment.
    void showDone(QPushButton *button, const QString &text);
    void restoreButton(QPushButton *button);
    void showSavedFile();
    void copyImage();
    void copyFilePath();
    void clearEditor();
    // "Bildgrösse" (F-13): the dialog, then crop and scale as one undo step.
    void resizeImage();
    void showSettings();

    // Updates (F-49, D-037): the check at start, the button in the top bar
    // and the dialog for one release (newer or older).
    void checkForUpdatesIfDue();
    void onReleasesLoaded(const QList<Releases::Release> &releases);
    void showUpdateBar(const QString &version);
    void openAvailableUpdate();
    void showUpdate(const Releases::Release &release, QWidget *parent);

    void setImage(const QImage &image, double scale, const QString &name, const QString &source);
    // Before the image goes: where its numbering ended (F-24).
    void rememberNextNumber();
    void onToolChanged(ToolId id);
    void onSelectionChanged();
    void onFrameStyleChanged(const FrameStyle &style);
    void onRedactStyleChanged(const RedactStyle &style);
    void onReplaceStyleChanged(const ReplaceStyle &style);
    void onTextStyleChanged(const TextStyle &style);
    // Takes the styles for new objects from the settings (F-22).
    void loadDefaultStyles();
    QList<TextItem *> selectedTexts() const;
    void onArrowStyleChanged(const ArrowStyle &style);
    void onMarkerStyleChanged(const MarkerStyle &style);
    QList<ArrowItem *> selectedArrows() const;
    QList<MarkerItem *> selectedMarkers() const;
    ReplaceItem *selectedReplace() const;
    QList<RedactItem *> selectedRedactions() const;
    void updateObjectList();
    void selectObject(int index);
    void updateActions();
    void updateZoomLabel();
    void updateImageInfo();
    // Applies or cancels the crop draft and goes back to the select tool.
    void finishCrop(bool apply);

    // Declared before m_view, which needs it at construction.
    QUndoStack *m_undoStack = nullptr;
    EditorView *m_view = nullptr;
    ToolRail *m_toolRail = nullptr;
    PropertiesPanel *m_properties = nullptr;
    RecentCaptures *m_recent = nullptr;
    std::unique_ptr<CaptureBackend> m_capture;
    std::unique_ptr<RecordingBackend> m_recordingBackend;
    RecordingController *m_recording = nullptr;
    GlobalHotkeys *m_hotkeys = nullptr;
    bool m_capturing = false; // from the start until captured/cancelled/failed
    // The mode of the last capture; the overlay can switch it (W, R).
    CaptureResult::Kind m_lastMode = CaptureResult::Kind::Window;

    QString m_imageName;  // for the suggested file name (F-41)
    QString m_imageSource; // status bar: where the image came from
    QString m_savedPath;  // last saved file, for Ctrl+E and Ctrl+Alt+C
    QString m_lastSaveFolder; // the save dialog starts here
    bool m_handedOff = false; // saved or copied since the image came in
    int m_nextFirstNumber = 1; // where the next image's numbers start, if they go on
    QSystemTrayIcon *m_tray = nullptr;
    bool m_quitting = false;
    bool m_hiddenBeforeCapture = false;
    // The command-line request whose capture is running (F-48).
    struct PendingRequest
    {
        CommandLine::Request request;
        SingleInstance::Reply reply;
    };
    std::optional<PendingRequest> m_request;

    UpdateChecker *m_updates = nullptr;
    std::optional<Releases::Release> m_availableUpdate;
    bool m_openUpdateWhenLoaded = false; // the button was clicked before the check

    // Top bar.
    QToolButton *m_windowButton = nullptr;
    QToolButton *m_regionButton = nullptr;
    QToolButton *m_screenButton = nullptr;
    QToolButton *m_videoButton = nullptr;
    QAction *m_videoWindowAction = nullptr;
    QAction *m_trayStopVideo = nullptr;
    QLabel *m_timerIcon = nullptr;
    QComboBox *m_timer = nullptr;
    QToolButton *m_undoButton = nullptr;
    QToolButton *m_redoButton = nullptr;
    // Zoom (D-017): minus, percentage with a menu, plus.
    QToolButton *m_zoomOutButton = nullptr;
    QToolButton *m_zoomButton = nullptr;
    QToolButton *m_zoomInButton = nullptr;
    QToolButton *m_fitButton = nullptr;
    QAction *m_fitAction = nullptr;
    QToolButton *m_settingsButton = nullptr;
    UpdateBar *m_updateBar = nullptr; // hidden until an update is known
    QPushButton *m_copyButton = nullptr;
    QPushButton *m_saveButton = nullptr;
    QToolButton *m_clearButton = nullptr;
    QToolButton *m_resizeButton = nullptr;
    QTimer *m_copyFeedback = nullptr;
    QTimer *m_saveFeedback = nullptr;
    QColor m_successColor; // theme colour of the check mark

    // Status bar.
    QLabel *m_imageInfo = nullptr;
    QLabel *m_toolHint = nullptr;
};
