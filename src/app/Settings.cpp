#include "app/Settings.h"

#include "app/FileNames.h"

#include <QCoreApplication>
#include <QSettings>

#include <algorithm>

namespace Settings {

namespace {
const char *const kAdvancedMode = "editor/advancedMode";
const char *const kRegionByDragging = "capture/regionByDragging";
const char *const kCaptureDelay = "capture/delay";
}

void migrateFromFormerName()
{
    // QSettings() uses the organisation and application name set in main().
    QSettings current;
    if (!current.allKeys().isEmpty())
        return;
    const QSettings former(QCoreApplication::organizationName(), QStringLiteral("NSL Snap"));
    const QStringList keys = former.allKeys();
    for (const QString &key : keys)
        current.setValue(key, former.value(key));
}

bool advancedMode()
{
    return QSettings().value(kAdvancedMode, false).toBool();
}

void setAdvancedMode(bool enabled)
{
    QSettings().setValue(kAdvancedMode, enabled);
}

int captureDelay()
{
    return QSettings().value(kCaptureDelay, 0).toInt();
}

void setCaptureDelay(int seconds)
{
    QSettings().setValue(kCaptureDelay, seconds);
}

bool regionByDragging()
{
    return QSettings().value(kRegionByDragging, false).toBool();
}

void setRegionByDragging(bool enabled)
{
    QSettings().setValue(kRegionByDragging, enabled);
}

CountdownOptions countdownOptions()
{
    const QSettings settings;
    CountdownOptions options;
    options.position = CountdownOptions::positionFromKey(settings.value("capture/countdownPosition").toString());
    options.clickCancels = settings.value("capture/countdownClick", true).toBool();
    return options;
}

void setCountdownPosition(CountdownPosition position)
{
    QSettings().setValue("capture/countdownPosition", CountdownOptions::positionKey(position));
}

void setCountdownClickCancels(bool enabled)
{
    QSettings().setValue("capture/countdownClick", enabled);
}

QString saveFolder()
{
    const QString folder = QSettings().value("save/folder").toString();
    return folder.isEmpty() ? FileNames::defaultFolder() : folder;
}

void setSaveFolder(const QString &folder)
{
    QSettings().setValue("save/folder", folder);
}

QString fileNamePattern()
{
    const QString pattern = QSettings().value("save/pattern").toString();
    return pattern.trimmed().isEmpty() ? FileNames::defaultPattern() : pattern;
}

void setFileNamePattern(const QString &pattern)
{
    QSettings().setValue("save/pattern", pattern);
}

bool autoSaveCaptures()
{
    return QSettings().value("save/autoSave", false).toBool();
}

void setAutoSaveCaptures(bool enabled)
{
    QSettings().setValue("save/autoSave", enabled);
}

QStringList recentCaptures()
{
    QStringList paths = QSettings().value("recent/captures").toStringList();
    paths.removeAll(QString());
    paths.removeDuplicates();
    if (paths.size() > kMaxRecentCaptures)
        paths.resize(kMaxRecentCaptures);
    return paths;
}

void setRecentCaptures(const QStringList &paths)
{
    QStringList kept = paths;
    if (kept.size() > kMaxRecentCaptures)
        kept.resize(kMaxRecentCaptures);
    QSettings().setValue("recent/captures", kept);
}

void addRecentCapture(const QString &path)
{
    if (path.isEmpty())
        return;
    QStringList paths = recentCaptures();
    paths.removeAll(path);
    paths.prepend(path);
    setRecentCaptures(paths);
}

bool recentCapturesPinned()
{
    return QSettings().value("recent/pinned", false).toBool();
}

void setRecentCapturesPinned(bool pinned)
{
    QSettings().setValue("recent/pinned", pinned);
}

bool closeToTray()
{
    return QSettings().value("tray/closeToTray", true).toBool();
}

void setCloseToTray(bool enabled)
{
    QSettings().setValue("tray/closeToTray", enabled);
}

bool confirmQuitUnsaved()
{
    return QSettings().value("general/confirmQuitUnsaved", true).toBool();
}

void setConfirmQuitUnsaved(bool enabled)
{
    QSettings().setValue("general/confirmQuitUnsaved", enabled);
}

bool trayHintShown()
{
    return QSettings().value("tray/hintShown", false).toBool();
}

void setTrayHintShown(bool shown)
{
    QSettings().setValue("tray/hintShown", shown);
}

bool continueNumbering()
{
    return QSettings().value("editor/continueNumbering", false).toBool();
}

void setContinueNumbering(bool enabled)
{
    QSettings().setValue("editor/continueNumbering", enabled);
}

QString language()
{
    return QSettings().value("ui/language").toString();
}

void setLanguage(const QString &language)
{
    QSettings().setValue("ui/language", language);
}

QString appearance()
{
    return QSettings().value("general/appearance", QStringLiteral("system")).toString();
}

void setAppearance(const QString &appearance)
{
    QSettings().setValue("general/appearance", appearance);
}

bool checkForUpdates()
{
    return QSettings().value("updates/check", true).toBool();
}

void setCheckForUpdates(bool enabled)
{
    QSettings().setValue("updates/check", enabled);
}

bool offerPrereleases()
{
    return QSettings().value("updates/prereleases", false).toBool();
}

void setOfferPrereleases(bool enabled)
{
    QSettings().setValue("updates/prereleases", enabled);
}

QDateTime lastUpdateCheck()
{
    return QSettings().value("updates/lastCheck").toDateTime();
}

void setLastUpdateCheck(const QDateTime &time)
{
    QSettings().setValue("updates/lastCheck", time);
}

QString availableUpdate()
{
    return QSettings().value("updates/available").toString();
}

void setAvailableUpdate(const QString &version)
{
    QSettings().setValue("updates/available", version);
}

QString dismissedUpdate()
{
    return QSettings().value("updates/dismissed").toString();
}

void setDismissedUpdate(const QString &version)
{
    QSettings().setValue("updates/dismissed", version);
}

QString announcedUpdate()
{
    return QSettings().value("updates/announced").toString();
}

void setAnnouncedUpdate(const QString &version)
{
    QSettings().setValue("updates/announced", version);
}

namespace {

QString hotkeySettingsKey(GlobalHotkeys::Action action)
{
    switch (action) {
    case GlobalHotkeys::Action::LastMode: return QStringLiteral("hotkeys/lastMode");
    case GlobalHotkeys::Action::Screen: return QStringLiteral("hotkeys/screen");
    case GlobalHotkeys::Action::ActiveWindow: return QStringLiteral("hotkeys/activeWindow");
    case GlobalHotkeys::Action::Region: return QStringLiteral("hotkeys/region");
    }
    return {};
}

} // namespace

QKeySequence globalHotkey(GlobalHotkeys::Action action)
{
    // Stored as Qt's portable text ("Shift+Print"); "" means switched off.
    const QVariant value = QSettings().value(hotkeySettingsKey(action));
    if (!value.isValid())
        return GlobalHotkeys::defaultKey(action);
    return QKeySequence::fromString(value.toString(), QKeySequence::PortableText);
}

void setGlobalHotkey(GlobalHotkeys::Action action, const QKeySequence &key)
{
    QSettings().setValue(hotkeySettingsKey(action), key.toString(QKeySequence::PortableText));
}

bool printKeyHintShown()
{
    return QSettings().value("hotkeys/printKeyHintShown", false).toBool();
}

void setPrintKeyHintShown(bool shown)
{
    QSettings().setValue("hotkeys/printKeyHintShown", shown);
}

QString gnomeExtensionDeclinedFor()
{
    return QSettings().value("linux/gnomeExtensionDeclinedFor").toString();
}

void setGnomeExtensionDeclinedFor(const QString &version)
{
    QSettings().setValue("linux/gnomeExtensionDeclinedFor", version);
}

namespace {

// Colours are stored as "#rrggbb"; an invalid stored value gives `fallback`.
QColor colorValue(const QSettings &settings, const char *key, const QColor &fallback)
{
    const QColor color = QColor::fromString(settings.value(key).toString());
    return color.isValid() ? color : fallback;
}

} // namespace

FrameStyle frameStyle()
{
    const QSettings settings;
    FrameStyle style;
    style.color = colorValue(settings, "styles/frame/color", style.color);
    style.width = std::clamp(settings.value("styles/frame/width", style.width).toInt(), 1, 8);
    style.rounded = settings.value("styles/frame/rounded", style.rounded).toBool();
    // The corner where the number tool puts its numbers.
    const int badge = settings.value("styles/frame/badge", int(BadgePosition::TopRight)).toInt();
    style.badge = badge >= int(BadgePosition::TopRight) && badge <= int(BadgePosition::BottomLeft)
                      ? BadgePosition(badge) : BadgePosition::TopRight;
    return style;
}

void setFrameStyle(const FrameStyle &style)
{
    QSettings settings;
    settings.setValue("styles/frame/color", style.color.name());
    settings.setValue("styles/frame/width", style.width);
    settings.setValue("styles/frame/rounded", style.rounded);
    if (style.badge != BadgePosition::None)
        settings.setValue("styles/frame/badge", int(style.badge));
}

TextStyle textStyle()
{
    const QSettings settings;
    TextStyle style;
    style.color = colorValue(settings, "styles/text/color", style.color);
    style.fontSize = std::clamp(settings.value("styles/text/size", style.fontSize).toInt(), 8, 96);
    style.bold = settings.value("styles/text/bold", style.bold).toBool();
    const int box = settings.value("styles/text/box", int(style.box)).toInt();
    style.box = box >= int(TextBox::None) && box <= int(TextBox::Filled) ? TextBox(box) : TextBox::None;
    return style;
}

void setTextStyle(const TextStyle &style)
{
    QSettings settings;
    settings.setValue("styles/text/color", style.color.name());
    settings.setValue("styles/text/size", style.fontSize);
    settings.setValue("styles/text/bold", style.bold);
    settings.setValue("styles/text/box", int(style.box));
}

ArrowStyle arrowStyle()
{
    const QSettings settings;
    ArrowStyle style;
    style.color = colorValue(settings, "styles/arrow/color", style.color);
    style.width = std::clamp(settings.value("styles/arrow/width", style.width).toInt(), 2, 12);
    return style;
}

void setArrowStyle(const ArrowStyle &style)
{
    QSettings settings;
    settings.setValue("styles/arrow/color", style.color.name());
    settings.setValue("styles/arrow/width", style.width);
}

MarkerStyle markerStyle()
{
    const QSettings settings;
    MarkerStyle style;
    style.color = colorValue(settings, "styles/marker/color", style.color);
    return style;
}

void setMarkerStyle(const MarkerStyle &style)
{
    QSettings().setValue("styles/marker/color", style.color.name());
}

Resample::Method resampleMethod()
{
    const int method = QSettings().value("styles/resize/method", int(Resample::Method::Bicubic)).toInt();
    if (method >= int(Resample::Method::Nearest) && method <= int(Resample::Method::Lanczos3))
        return Resample::Method(method);
    return Resample::Method::Bicubic;
}

void setResampleMethod(Resample::Method method)
{
    QSettings().setValue("styles/resize/method", int(method));
}

RedactStyle redactStyle()
{
    const QSettings settings;
    RedactStyle style;
    const int mode = settings.value("styles/redact/mode", int(style.mode)).toInt();
    const int level = settings.value("styles/redact/level", int(style.level)).toInt();
    if (mode >= int(RedactMode::Pixelate) && mode <= int(RedactMode::Blur))
        style.mode = RedactMode(mode);
    if (level >= int(RedactLevel::Light) && level <= int(RedactLevel::Strong))
        style.level = RedactLevel(level);
    return style;
}

void setRedactStyle(const RedactStyle &style)
{
    QSettings settings;
    settings.setValue("styles/redact/mode", int(style.mode));
    settings.setValue("styles/redact/level", int(style.level));
}

QString replaceText()
{
    return QSettings().value("styles/replace/text", QStringLiteral("Firstname Lastname")).toString();
}

void setReplaceText(const QString &text)
{
    QSettings().setValue("styles/replace/text", text);
}

void resetStyles()
{
    QSettings settings;
    settings.remove("styles");
    settings.remove("colors");
}

QList<QColor> recentColors()
{
    QList<QColor> colors;
    for (const QString &name : QSettings().value("colors/recent").toStringList()) {
        const QColor color = QColor::fromString(name);
        if (color.isValid() && !colors.contains(color) && colors.size() < kMaxRecentColors)
            colors << color;
    }
    return colors;
}

void addRecentColor(const QColor &color)
{
    if (!color.isValid())
        return;
    QList<QColor> colors = recentColors();
    colors.removeAll(color);
    colors.prepend(color);
    QStringList names;
    for (const QColor &c : std::as_const(colors).first(std::min<qsizetype>(colors.size(), kMaxRecentColors)))
        names << c.name();
    QSettings().setValue("colors/recent", names);
}

} // namespace Settings
