#include "app/PropertiesPanel.h"

#include "editor/EditorScene.h"

#include "app/ColorRow.h"
#include "app/Settings.h"
#include "editor/ReplaceItem.h"
#include "ui/ColorPopup.h"
#include "ui/Theme.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFontComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QToolButton>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QDropEvent>
#include <QKeyEvent>
#include <QListView>
#include <QListWidget>

#include <algorithm>
#include <functional>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

namespace {

// The object list: entries can be dragged to change the order. The list
// does not move the entry itself; it reports the move and is rebuilt from
// the scene afterwards, so undo and the list never disagree.
class ObjectList : public QListWidget
{
public:
    std::function<void(int from, int to)> onMove;

    explicit ObjectList(QWidget *parent)
        : QListWidget(parent)
    {
        setDragDropMode(QAbstractItemView::InternalMove);
        setDefaultDropAction(Qt::MoveAction);
        setDropIndicatorShown(true);
        setSelectionMode(QAbstractItemView::SingleSelection);
    }

protected:
    void dropEvent(QDropEvent *event) override
    {
        const int from = currentRow();
        const QModelIndex target = indexAt(event->position().toPoint());
        int to = count() - 1;
        if (target.isValid()) {
            to = target.row();
            if (dropIndicatorPosition() == QAbstractItemView::BelowItem)
                ++to;
            if (dropIndicatorPosition() != QAbstractItemView::OnItem && from < to)
                --to; // the entry leaves its old place first
        }
        event->setDropAction(Qt::IgnoreAction);
        event->accept();
        if (from >= 0 && from != to && onMove)
            onMove(from, std::clamp(to, 0, count() - 1));
    }
};

// A number field that keeps Enter for itself: Enter takes the typed value
// and does not reach the window (where it would confirm the crop).
class EnterSpinBox : public QSpinBox
{
public:
    using QSpinBox::QSpinBox;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        QSpinBox::keyPressEvent(event);
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            event->accept(); // QSpinBox ignores it, so it would go on
    }
};

QPushButton *textButtonFor(const QString &text, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setProperty("role", QStringLiteral("secondary"));
    return button;
}

QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("role", QStringLiteral("section"));
    return label;
}

QFrame *separator(QWidget *parent)
{
    auto *line = new QFrame(parent);
    line->setProperty("role", QStringLiteral("separator"));
    return line;
}

// A slider with its label and current value above it.
QSlider *labelledSlider(QVBoxLayout *layout, const QString &label, int min, int max, int value,
                        const QString &unit, QWidget *parent)
{
    auto *row = new QHBoxLayout;
    row->addWidget(sectionLabel(label, parent));
    row->addStretch(1);
    auto *valueLabel = sectionLabel(QStringLiteral("%1 %2").arg(value).arg(unit), parent);
    row->addWidget(valueLabel);
    layout->addLayout(row);

    auto *slider = new QSlider(Qt::Horizontal, parent);
    slider->setRange(min, max);
    slider->setValue(value);
    slider->setAccessibleName(label);
    const auto showValue = [valueLabel, unit](int v) { valueLabel->setText(QStringLiteral("%1 %2").arg(v).arg(unit)); };
    QObject::connect(slider, &QSlider::valueChanged, valueLabel, showValue);
    QObject::connect(slider, &QSlider::sliderMoved, valueLabel, showValue); // also without tracking
    layout->addWidget(slider);
    return slider;
}

} // namespace

PropertiesPanel::PropertiesPanel(QWidget *parent)
    : QWidget(parent)
    , m_colorPopup(new ColorPopup(this))
{
    setObjectName(QStringLiteral("PropertiesPanel"));
    setAttribute(Qt::WA_StyledBackground);
    setFixedWidth(288);

    // One colour popup for all colours; it applies to whatever opened it.
    connect(m_colorPopup, &ColorPopup::colorChanged, this, [this](const QColor &color) {
        if (m_popupApply)
            m_popupApply(color);
        m_popupApplied = color;
    });
    // When the popup closes, an own colour it applied joins the recent
    // colours (F-22); while dragging in the wheel only the last one counts.
    connect(m_colorPopup, &ColorPopup::closed, this, [this] {
        if (m_popupApplied.isValid() && !ColorRow::isStandard(m_popupApplied))
            Settings::addRecentColor(m_popupApplied);
        m_popupApplied = QColor();
    });
    connect(m_colorPopup, &ColorPopup::eyedropperRequested, this, &PropertiesPanel::eyedropperRequested);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(8);

    // Title and hint.
    auto *header = new QHBoxLayout;
    m_title = new QLabel(this);
    m_title->setProperty("role", QStringLiteral("panelTitle"));
    m_hint = new QLabel(this);
    m_hint->setProperty("role", QStringLiteral("hint"));
    header->addWidget(m_title);
    header->addStretch(1);
    header->addWidget(m_hint);
    layout->addLayout(header);
    layout->addSpacing(12);

    // Colour (F-22).
    // Frame properties (F-22–F-24).
    m_frameSection = new QWidget(this);
    auto *frameLayout = new QVBoxLayout(m_frameSection);
    frameLayout->setContentsMargins(0, 0, 0, 0);
    frameLayout->setSpacing(8);
    frameLayout->addWidget(sectionLabel(tr("Farbe"), this));
    m_frameColors = new ColorRow(ColorRow::Palette::Standard, this);
    connect(m_frameColors, &ColorRow::colorChosen, this, [this] { emit frameStyleChanged(frameStyle()); });
    connect(m_frameColors, &ColorRow::customRequested, this, [this] {
        openColorPopup(m_frameColors->customButton(), m_frameColors->color(), [this](const QColor &color) {
            m_frameColors->setColor(color);
            emit frameStyleChanged(frameStyle());
        });
    });
    frameLayout->addWidget(m_frameColors);
    frameLayout->addSpacing(12);

    // Corners (F-23): segmented control.
    frameLayout->addWidget(sectionLabel(tr("Ecken"), this));
    auto *segment = new QFrame(this);
    segment->setProperty("role", QStringLiteral("segment"));
    auto *segmentLayout = new QHBoxLayout(segment);
    segmentLayout->setContentsMargins(3, 3, 3, 3);
    segmentLayout->setSpacing(2);
    m_square = new QPushButton(tr("Eckig"), segment);
    m_rounded = new QPushButton(tr("Abgerundet"), segment);
    auto *corners = new QButtonGroup(this);
    for (QPushButton *button : {m_square, m_rounded}) {
        button->setCheckable(true);
        corners->addButton(button);
        segmentLayout->addWidget(button);
    }
    m_rounded->setChecked(true);
    connect(corners, &QButtonGroup::buttonClicked, this, [this] { emit frameStyleChanged(frameStyle()); });
    frameLayout->addWidget(segment);
    frameLayout->addSpacing(12);

    // Line width (F-23).
    m_width = labelledSlider(frameLayout, tr("Linienstärke"), 1, 8, 3, QStringLiteral("px"), this);
    connect(m_width, &QSlider::valueChanged, this, [this] {
        if (!m_updating)
            emit frameStyleChanged(frameStyle());
    });
    frameLayout->addSpacing(12);

    // Number badge position (F-24).
    frameLayout->addWidget(sectionLabel(tr("Nummer"), this));
    m_badge = new QComboBox(this);
    m_badge->addItem(tr("Oben rechts"), int(BadgePosition::TopRight));
    m_badge->addItem(tr("Oben links"), int(BadgePosition::TopLeft));
    m_badge->addItem(tr("Unten rechts"), int(BadgePosition::BottomRight));
    m_badge->addItem(tr("Unten links"), int(BadgePosition::BottomLeft));
    m_badge->addItem(tr("Ohne Nummer"), int(BadgePosition::None));
    m_badge->setAccessibleName(tr("Nummer"));
    m_badge->setFocusPolicy(Qt::NoFocus);
    connect(m_badge, &QComboBox::activated, this, [this] {
        updateFirstNumberRow();
        emit frameStyleChanged(frameStyle());
    });
    frameLayout->addWidget(m_badge);

    // The number the numbering starts from (F-24), for instructions whose
    // numbers continue from one screenshot to the next. It belongs to the
    // image, not to the frame style.
    m_firstNumberRow = new QWidget(this);
    auto *firstNumberColumn = new QVBoxLayout(m_firstNumberRow);
    firstNumberColumn->setContentsMargins(0, 4, 0, 0);
    firstNumberColumn->setSpacing(6);
    auto *firstNumberLayout = new QHBoxLayout;
    firstNumberColumn->addLayout(firstNumberLayout);
    auto *firstNumberLabel = new QLabel(tr("Beginnt bei"), m_firstNumberRow);
    firstNumberLabel->setProperty("role", QStringLiteral("muted"));
    m_firstNumber = new QSpinBox(m_firstNumberRow);
    m_firstNumber->setRange(1, EditorScene::kMaxFirstNumber);
    m_firstNumber->setAccessibleName(tr("Erste Nummer"));
    m_firstNumber->setToolTip(tr("Die Nummerierung in diesem Bild beginnt mit dieser Zahl, zum Beispiel "
                                 "4, wenn das vorherige Bild der Anleitung bis 3 ging."));
    firstNumberLayout->addWidget(firstNumberLabel);
    firstNumberLayout->addStretch(1);
    firstNumberLayout->addWidget(m_firstNumber);
    // Off: every new image starts at 1. On: it goes on where this one ends.
    m_continueNumbering = new QCheckBox(tr("Beim nächsten Bild weiterzählen"), m_firstNumberRow);
    m_continueNumbering->setToolTip(tr("Das nächste aufgenommene oder geöffnete Bild beginnt mit der Nummer "
                                       "nach der höchsten in diesem Bild."));
    m_continueNumbering->setFocusPolicy(Qt::NoFocus);
    firstNumberColumn->addWidget(m_continueNumbering);
    frameLayout->addWidget(m_firstNumberRow);
    connect(m_firstNumber, &QSpinBox::valueChanged, this, [this](int number) {
        if (!m_updating)
            emit firstNumberChanged(number);
    });
    connect(m_continueNumbering, &QCheckBox::toggled, this, [this](bool enabled) {
        if (!m_updating)
            emit continueNumberingChanged(enabled);
    });
    layout->addWidget(m_frameSection);

    // Pixelate / blur properties (F-26).
    m_redactSection = new QWidget(this);
    auto *redactLayout = new QVBoxLayout(m_redactSection);
    redactLayout->setContentsMargins(0, 0, 0, 0);
    redactLayout->setSpacing(8);
    const auto segmentedRow = [this](QVBoxLayout *target, const QString &label, const QStringList &texts,
                                     QButtonGroup *group) {
        target->addWidget(sectionLabel(label, this));
        auto *frame = new QFrame(this);
        frame->setProperty("role", QStringLiteral("segment"));
        auto *row = new QHBoxLayout(frame);
        row->setContentsMargins(3, 3, 3, 3);
        row->setSpacing(2);
        for (int i = 0; i < texts.size(); ++i) {
            auto *button = new QPushButton(texts[i], frame);
            button->setCheckable(true);
            group->addButton(button, i);
            row->addWidget(button);
        }
        target->addWidget(frame);
    };
    m_redactMode = new QButtonGroup(this);
    m_redactLevel = new QButtonGroup(this);
    segmentedRow(redactLayout, tr("Art"), {tr("Verpixeln"), tr("Weichzeichnen")}, m_redactMode);
    redactLayout->addSpacing(12);
    segmentedRow(redactLayout, tr("Stärke"), {tr("Leicht"), tr("Mittel"), tr("Stark")}, m_redactLevel);
    auto *redactHint = new QLabel(tr("Für Namen und Codes «Mittel» oder «Stark» wählen: "
                                     "leicht verpixelter Text kann lesbar bleiben."), this);
    redactHint->setProperty("role", QStringLiteral("hint"));
    redactHint->setWordWrap(true);
    redactLayout->addWidget(redactHint);
    connect(m_redactMode, &QButtonGroup::idClicked, this, [this] { emit redactStyleChanged(redactStyle()); });
    connect(m_redactLevel, &QButtonGroup::idClicked, this, [this] { emit redactStyleChanged(redactStyle()); });
    setRedactStyle(RedactStyle());
    m_redactSection->hide();
    layout->addWidget(m_redactSection);

    // Free text (F-25).
    m_textSection = new QWidget(this);
    auto *textLayout = new QVBoxLayout(m_textSection);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(8);
    textLayout->addWidget(sectionLabel(tr("Farbe"), this));
    m_textColors = new ColorRow(ColorRow::Palette::Standard, this);
    connect(m_textColors, &ColorRow::colorChosen, this, [this] { emit textStyleChanged(textStyle()); });
    connect(m_textColors, &ColorRow::customRequested, this, [this] {
        openColorPopup(m_textColors->customButton(), m_textColors->color(), [this](const QColor &color) {
            m_textColors->setColor(color);
            emit textStyleChanged(textStyle());
        });
    });
    textLayout->addWidget(m_textColors);
    textLayout->addSpacing(12);

    textLayout->addWidget(sectionLabel(tr("Schrift"), this));
    auto *textSizeRow = new QHBoxLayout;
    m_textSize = new QSpinBox(this);
    m_textSize->setRange(8, 96);
    m_textSize->setSuffix(QStringLiteral(" px"));
    m_textSize->setAccessibleName(tr("Schriftgrösse"));
    m_textBold = new QCheckBox(tr("Fett"), this);
    textSizeRow->addWidget(m_textSize, 1);
    textSizeRow->addWidget(m_textBold);
    textLayout->addLayout(textSizeRow);
    textLayout->addSpacing(12);

    m_textBox = new QButtonGroup(this);
    segmentedRow(textLayout, tr("Hintergrund"), {tr("Ohne"), tr("Weiss"), tr("Farbig")}, m_textBox);
    auto *textHint = new QLabel(tr("Doppelklick auf einen Text, um ihn zu ändern. "
                                   "Escape oder ein Klick daneben beendet die Eingabe."), this);
    textHint->setProperty("role", QStringLiteral("hint"));
    textHint->setWordWrap(true);
    textLayout->addWidget(textHint);
    m_textSection->hide();
    layout->addWidget(m_textSection);

    const auto emitText = [this] {
        if (!m_updating)
            emit textStyleChanged(textStyle());
    };
    connect(m_textSize, &QSpinBox::valueChanged, this, emitText);
    connect(m_textBold, &QCheckBox::toggled, this, emitText);
    connect(m_textBox, &QButtonGroup::idClicked, this, emitText);
    setTextStyle(TextStyle());

    // Arrows (F-44).
    m_arrowSection = new QWidget(this);
    auto *arrowLayout = new QVBoxLayout(m_arrowSection);
    arrowLayout->setContentsMargins(0, 0, 0, 0);
    arrowLayout->setSpacing(8);
    arrowLayout->addWidget(sectionLabel(tr("Farbe"), this));
    m_arrowColors = new ColorRow(ColorRow::Palette::Standard, this);
    connect(m_arrowColors, &ColorRow::colorChosen, this, [this] { emit arrowStyleChanged(arrowStyle()); });
    connect(m_arrowColors, &ColorRow::customRequested, this, [this] {
        openColorPopup(m_arrowColors->customButton(), m_arrowColors->color(), [this](const QColor &color) {
            m_arrowColors->setColor(color);
            emit arrowStyleChanged(arrowStyle());
        });
    });
    arrowLayout->addWidget(m_arrowColors);
    arrowLayout->addSpacing(12);
    m_arrowWidth = labelledSlider(arrowLayout, tr("Linienstärke"), 2, 12, ArrowStyle().width, QStringLiteral("px"), this);
    connect(m_arrowWidth, &QSlider::valueChanged, this, [this] {
        if (!m_updating)
            emit arrowStyleChanged(arrowStyle());
    });
    m_arrowSection->hide();
    layout->addWidget(m_arrowSection);

    // Text marker (F-28).
    m_markerSection = new QWidget(this);
    auto *markerLayout = new QVBoxLayout(m_markerSection);
    markerLayout->setContentsMargins(0, 0, 0, 0);
    markerLayout->setSpacing(8);
    markerLayout->addWidget(sectionLabel(tr("Farbe"), this));
    m_markerColors = new ColorRow(ColorRow::Palette::Marker, this);
    connect(m_markerColors, &ColorRow::colorChosen, this, [this] { emit markerStyleChanged(markerStyle()); });
    connect(m_markerColors, &ColorRow::customRequested, this, [this] {
        openColorPopup(m_markerColors->customButton(), m_markerColors->color(), [this](const QColor &color) {
            m_markerColors->setColor(color);
            emit markerStyleChanged(markerStyle());
        });
    });
    markerLayout->addWidget(m_markerColors);
    auto *markerHint = new QLabel(tr("Die Farbe wird mit dem Bild multipliziert: Text bleibt schwarz. "
                                     "Auf dunklem Hintergrund ist der Marker kaum sichtbar."), this);
    markerHint->setProperty("role", QStringLiteral("hint"));
    markerHint->setWordWrap(true);
    markerLayout->addWidget(markerHint);
    m_markerSection->hide();
    layout->addWidget(m_markerSection);

    // Replaced text (F-29).
    m_replaceSection = new QWidget(this);
    auto *replaceLayout = new QVBoxLayout(m_replaceSection);
    replaceLayout->setContentsMargins(0, 0, 0, 0);
    replaceLayout->setSpacing(8);
    replaceLayout->addWidget(sectionLabel(tr("Neuer Text"), this));
    m_replaceText = new QLineEdit(this);
    m_replaceText->setPlaceholderText(tr("z. B. Firstname Lastname"));
    m_replaceText->setAccessibleName(tr("Neuer Text"));
    replaceLayout->addWidget(m_replaceText);
    replaceLayout->addSpacing(8);

    replaceLayout->addWidget(sectionLabel(tr("Schrift"), this));
    m_replaceFont = new QFontComboBox(this);
    m_replaceFont->setAccessibleName(tr("Schrift"));
    replaceLayout->addWidget(m_replaceFont);
    auto *sizeRow = new QHBoxLayout;
    m_replaceSize = new QSpinBox(this);
    m_replaceSize->setRange(6, 96);
    m_replaceSize->setSuffix(QStringLiteral(" px"));
    m_replaceSize->setAccessibleName(tr("Schriftgrösse"));
    m_replaceBold = new QCheckBox(tr("Fett"), this);
    sizeRow->addWidget(m_replaceSize, 1);
    sizeRow->addWidget(m_replaceBold);
    replaceLayout->addLayout(sizeRow);
    replaceLayout->addSpacing(8);

    // Colours: a swatch button each, opening the colour dialog.
    const auto colorButton = [this](const QString &name) {
        auto *button = new QToolButton(this);
        button->setText(name);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setIconSize(QSize(18, 18));
        button->setAccessibleName(name);
        button->setProperty("role", QStringLiteral("icon"));
        return button;
    };
    auto *colorRow = new QHBoxLayout;
    m_replaceColor = colorButton(tr("Text"));
    m_replaceBackground = colorButton(tr("Hintergrund"));
    colorRow->addWidget(m_replaceColor);
    colorRow->addWidget(m_replaceBackground);
    colorRow->addStretch(1);
    replaceLayout->addWidget(sectionLabel(tr("Farben"), this));
    replaceLayout->addLayout(colorRow);

    auto *rematch = textButtonFor(tr("Original neu erkennen"), this);
    rematch->setToolTip(tr("Hintergrund, Textfarbe, Grösse und Position wieder aus dem Bild übernehmen"));
    replaceLayout->addWidget(rematch);
    auto *replaceHint = new QLabel(tr("Die Fläche wird mit der Hintergrundfarbe gefüllt; "
                                      "das Original ist danach nicht mehr im Bild."), this);
    replaceHint->setProperty("role", QStringLiteral("hint"));
    replaceHint->setWordWrap(true);
    replaceLayout->addWidget(replaceHint);
    m_replaceSection->hide();
    layout->addWidget(m_replaceSection);

    const auto emitReplace = [this] {
        if (!m_updating)
            emit replaceStyleChanged(replaceStyle());
    };
    connect(m_replaceText, &QLineEdit::textEdited, this, emitReplace);
    connect(m_replaceFont, &QFontComboBox::currentFontChanged, this, emitReplace);
    connect(m_replaceSize, &QSpinBox::valueChanged, this, emitReplace);
    connect(m_replaceBold, &QCheckBox::toggled, this, emitReplace);
    // Both colours open the colour popup; the recognised colours are
    // rarely standard colours, so there are no swatches here.
    const auto pickColor = [this, emitReplace](QToolButton *button, QColor *target) {
        openColorPopup(button, *target, [this, emitReplace, target](const QColor &color) {
            *target = color;
            updateColorButtons();
            emitReplace();
        });
    };
    connect(m_replaceColor, &QToolButton::clicked, this, [this, pickColor] { pickColor(m_replaceColor, &m_replaceTextColor); });
    connect(m_replaceBackground, &QToolButton::clicked, this,
            [this, pickColor] { pickColor(m_replaceBackground, &m_replaceBackgroundColor); });
    connect(rematch, &QPushButton::clicked, this, &PropertiesPanel::rematchRequested);

    // Crop (F-12).
    m_cropSection = new QWidget(this);
    auto *cropLayout = new QVBoxLayout(m_cropSection);
    cropLayout->setContentsMargins(0, 0, 0, 0);
    cropLayout->setSpacing(8);
    // Width and height can be typed (F-12): in pixels, the frame gets that
    // size, keeps its top left corner and is then moved on the canvas; as
    // a ratio, the frame keeps that aspect ratio while it is drawn, resized
    // and moved.
    m_cropUnit = new QButtonGroup(this);
    segmentedRow(cropLayout, tr("Grösse"), {tr("Pixel"), tr("Verhältnis")}, m_cropUnit);
    m_cropUnit->button(0)->setObjectName(QStringLiteral("CropPixels"));
    m_cropUnit->button(0)->setToolTip(tr("Der Rahmen bekommt genau diese Grösse"));
    m_cropUnit->button(1)->setObjectName(QStringLiteral("CropRatio"));
    m_cropUnit->button(1)->setToolTip(tr("Der Rahmen behält dieses Seitenverhältnis, die Grösse ist frei"));
    m_cropUnit->button(0)->setChecked(true);
    const auto cropField = [this](const QString &name) {
        auto *field = new EnterSpinBox(this);
        field->setRange(1, 1);
        field->setAccessibleName(name);
        field->setKeyboardTracking(false); // a value per Enter or focus change, not per digit
        return field;
    };
    m_cropWidth = cropField(tr("Breite"));
    m_cropWidth->setObjectName(QStringLiteral("CropWidth"));
    m_cropHeight = cropField(tr("Höhe"));
    m_cropHeight->setObjectName(QStringLiteral("CropHeight"));
    auto *cropSizeRow = new QHBoxLayout;
    cropSizeRow->setSpacing(6);
    cropSizeRow->addWidget(m_cropWidth, 1);
    m_cropTimes = new QLabel(QStringLiteral("×"), this);
    m_cropTimes->setProperty("role", QStringLiteral("muted"));
    cropSizeRow->addWidget(m_cropTimes);
    cropSizeRow->addWidget(m_cropHeight, 1);
    cropLayout->addLayout(cropSizeRow);
    m_cropResult = new QLabel(this);
    m_cropResult->setObjectName(QStringLiteral("CropResult"));
    m_cropResult->setProperty("role", QStringLiteral("hint"));
    cropLayout->addWidget(m_cropResult);
    const auto emitCropSize = [this] {
        if (m_updating)
            return;
        const QSize size(m_cropWidth->value(), m_cropHeight->value());
        if (isCropRatio())
            emit cropAspectChanged(size);
        else
            emit cropSizeEdited(size);
    };
    connect(m_cropWidth, &QSpinBox::valueChanged, this, emitCropSize);
    connect(m_cropHeight, &QSpinBox::valueChanged, this, emitCropSize);
    connect(m_cropUnit, &QButtonGroup::idClicked, this, [this] {
        // To ratio: the fields' numbers (the frame's size) become the ratio;
        // to pixels: they show the frame's size again.
        updateCropFields();
        emit cropAspectChanged(isCropRatio() ? QSize(m_cropWidth->value(), m_cropHeight->value()) : QSize());
    });
    updateCropFields();
    cropLayout->addSpacing(8);
    auto *cropButtons = new QHBoxLayout;
    auto *applyCrop = new QPushButton(tr("Zuschneiden"), this);
    applyCrop->setProperty("role", QStringLiteral("primary"));
    applyCrop->setToolTip(tr("Zuschneiden bestätigen (Enter)"));
    auto *resetCrop = textButtonFor(tr("Ganzes Bild"), this);
    resetCrop->setToolTip(tr("Auswahl auf das ganze Bild setzen"));
    cropButtons->addWidget(applyCrop);
    cropButtons->addWidget(resetCrop);
    cropLayout->addLayout(cropButtons);
    auto *cropHint = new QLabel(tr("Objekte ausserhalb werden ausgeblendet, nicht gelöscht. "
                                   "Rückgängig oder ein grösserer Ausschnitt zeigt sie wieder."), this);
    cropHint->setProperty("role", QStringLiteral("hint"));
    cropHint->setWordWrap(true);
    cropLayout->addWidget(cropHint);
    connect(applyCrop, &QPushButton::clicked, this, &PropertiesPanel::cropApplyRequested);
    connect(resetCrop, &QPushButton::clicked, this, &PropertiesPanel::cropResetRequested);
    m_cropSection->hide();
    layout->addWidget(m_cropSection);

    layout->addSpacing(16);
    layout->addWidget(separator(this));
    layout->addSpacing(16);

    // Dim background (F-27): fine-tuning only in the advanced mode; the
    // normal way is the switch and the blur buttons in the tool rail.
    m_dimSection = new QWidget(this);
    auto *dimLayout = new QVBoxLayout(m_dimSection);
    dimLayout->setContentsMargins(0, 0, 0, 0);
    dimLayout->setSpacing(8);
    // Label left, checkbox right, as in the design.
    auto *dimRow = new QHBoxLayout;
    auto *dimLabel = new QLabel(tr("Hintergrund abdunkeln"), m_dimSection);
    QFont bold = dimLabel->font();
    bold.setWeight(QFont::DemiBold);
    dimLabel->setFont(bold);
    m_dim = new QCheckBox(m_dimSection);
    m_dim->setAccessibleName(dimLabel->text());
    dimLabel->setBuddy(m_dim);
    dimRow->addWidget(dimLabel);
    dimRow->addStretch(1);
    dimRow->addWidget(m_dim);
    dimLayout->addLayout(dimRow);
    const DimSettings defaults;
    m_dimStrength = labelledSlider(dimLayout, tr("Stärke"), 0, 80, defaults.strength, QStringLiteral("%"), m_dimSection);
    m_dimBlur = labelledSlider(dimLayout, tr("Unschärfe"), 0, 10, defaults.blur, QStringLiteral("px"), m_dimSection);
    // Apply on release, not on every slider step: a new blur radius takes
    // a moment to compute.
    m_dimStrength->setTracking(false);
    m_dimBlur->setTracking(false);
    const auto emitDim = [this] {
        if (!m_updating)
            emit dimSettingsChanged(dimSettings());
    };
    connect(m_dim, &QCheckBox::toggled, this, emitDim);
    connect(m_dimStrength, &QSlider::valueChanged, this, emitDim);
    connect(m_dimBlur, &QSlider::valueChanged, this, emitDim);
    dimLayout->addSpacing(16);
    dimLayout->addWidget(separator(m_dimSection));
    dimLayout->addSpacing(8);
    m_dimSection->hide();
    layout->addWidget(m_dimSection);

    // Objects (D-012).
    layout->addWidget(sectionLabel(tr("Objekte"), this));
    auto *objects = new ObjectList(this);
    objects->onMove = [this](int from, int to) { emit objectMoved(from, to); };
    m_objects = objects;
    m_objects->setAccessibleName(tr("Objekte"));
    m_objects->setToolTip(tr("Ziehen, um die Reihenfolge der Nummern zu ändern"));
    m_objects->setFocusPolicy(Qt::NoFocus);
    connect(m_objects, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (item->flags() != Qt::NoItemFlags)
            emit objectClicked(m_objects->row(item));
    });
    layout->addWidget(m_objects, 1);
    setObjects({}, {});

    showTool(ToolId::Select);
}

DimSettings PropertiesPanel::dimSettings() const
{
    DimSettings settings;
    settings.enabled = m_dim->isChecked();
    settings.strength = m_dimStrength->value();
    settings.blur = m_dimBlur->value();
    return settings;
}

void PropertiesPanel::setAdvancedMode(bool enabled)
{
    m_dimSection->setVisible(enabled);
}

void PropertiesPanel::setDimSettings(const DimSettings &settings)
{
    m_updating = true;
    m_dim->setChecked(settings.enabled);
    m_dimStrength->setValue(settings.strength);
    m_dimBlur->setValue(settings.blur);
    m_updating = false;
}

FrameStyle PropertiesPanel::frameStyle() const
{
    FrameStyle style;
    style.color = m_frameColors->color();
    style.width = m_width->value();
    style.rounded = m_rounded->isChecked();
    style.badge = BadgePosition(m_badge->currentData().toInt());
    return style;
}

void PropertiesPanel::setFrameStyle(const FrameStyle &style)
{
    m_updating = true;
    m_frameColors->setColor(style.color);
    m_width->setValue(style.width);
    (style.rounded ? m_rounded : m_square)->setChecked(true);
    m_badge->setCurrentIndex(m_badge->findData(int(style.badge)));
    m_updating = false;
    updateFirstNumberRow();
}

void PropertiesPanel::setFirstNumber(int number)
{
    m_updating = true;
    m_firstNumber->setValue(number);
    m_updating = false;
}

void PropertiesPanel::setContinueNumbering(bool enabled)
{
    m_updating = true;
    m_continueNumbering->setChecked(enabled);
    m_updating = false;
}

void PropertiesPanel::updateFirstNumberRow()
{
    // Only where numbers are drawn.
    m_firstNumberRow->setVisible(BadgePosition(m_badge->currentData().toInt()) != BadgePosition::None);
}

RedactStyle PropertiesPanel::redactStyle() const
{
    RedactStyle style;
    style.mode = RedactMode(std::max(0, m_redactMode->checkedId()));
    style.level = RedactLevel(std::max(0, m_redactLevel->checkedId()));
    return style;
}

void PropertiesPanel::setRedactStyle(const RedactStyle &style)
{
    m_redactMode->button(int(style.mode))->setChecked(true);
    m_redactLevel->button(int(style.level))->setChecked(true);
}

void PropertiesPanel::showSections(const QList<PanelSection> &sections)
{
    m_frameSection->setVisible(sections.contains(PanelSection::Frame));
    m_redactSection->setVisible(sections.contains(PanelSection::Redact));
    m_replaceSection->setVisible(sections.contains(PanelSection::Replace));
    m_cropSection->setVisible(sections.contains(PanelSection::Crop));
    m_textSection->setVisible(sections.contains(PanelSection::Text));
    m_arrowSection->setVisible(sections.contains(PanelSection::Arrow));
    m_markerSection->setVisible(sections.contains(PanelSection::Marker));
}

ArrowStyle PropertiesPanel::arrowStyle() const
{
    ArrowStyle style;
    style.color = m_arrowColors->color();
    style.width = m_arrowWidth->value();
    return style;
}

void PropertiesPanel::setArrowStyle(const ArrowStyle &style)
{
    m_updating = true;
    m_arrowColors->setColor(style.color);
    m_arrowWidth->setValue(style.width);
    m_updating = false;
}

MarkerStyle PropertiesPanel::markerStyle() const
{
    MarkerStyle style;
    style.color = m_markerColors->color();
    return style;
}

void PropertiesPanel::setMarkerStyle(const MarkerStyle &style)
{
    m_markerColors->setColor(style.color);
}

bool PropertiesPanel::isCropRatio() const
{
    return m_cropUnit->checkedId() == 1;
}

void PropertiesPanel::setCrop(const QSize &size, const QSize &maximum)
{
    m_cropSize = size;
    m_cropMaximum = maximum;
    updateCropFields();
}

void PropertiesPanel::updateCropFields()
{
    const bool ratio = isCropRatio();
    const bool hasCrop = !m_cropSize.isEmpty();
    m_updating = true;
    for (QSpinBox *field : {m_cropWidth, m_cropHeight}) {
        field->setEnabled(hasCrop);
        field->setSuffix(ratio ? QString() : QStringLiteral(" px"));
    }
    m_cropTimes->setText(ratio ? QStringLiteral(":") : QStringLiteral("×"));
    if (!hasCrop) {
        m_cropWidth->clear();
        m_cropHeight->clear();
    } else if (ratio) {
        // The ratio stays as typed while the frame changes; any numbers,
        // e.g. 16 : 10 or 1280 : 800.
        m_cropWidth->setRange(1, 99999);
        m_cropHeight->setRange(1, 99999);
    } else {
        m_cropWidth->setRange(1, std::max(1, m_cropMaximum.width()));
        m_cropHeight->setRange(1, std::max(1, m_cropMaximum.height()));
        m_cropWidth->setValue(m_cropSize.width());
        m_cropHeight->setValue(m_cropSize.height());
    }
    m_updating = false;
    m_cropResult->setText(hasCrop && ratio ? tr("Ausschnitt: %1 × %2 px").arg(m_cropSize.width()).arg(m_cropSize.height())
                                           : QString());
    m_cropResult->setVisible(hasCrop && ratio);
}

TextStyle PropertiesPanel::textStyle() const
{
    TextStyle style;
    style.color = m_textColors->color();
    style.fontSize = m_textSize->value();
    style.bold = m_textBold->isChecked();
    style.box = TextBox(std::max(0, m_textBox->checkedId()));
    return style;
}

void PropertiesPanel::setTextStyle(const TextStyle &style)
{
    m_updating = true;
    m_textColors->setColor(style.color);
    m_textSize->setValue(style.fontSize);
    m_textBold->setChecked(style.bold);
    m_textBox->button(int(style.box))->setChecked(true);
    m_updating = false;
}

ReplaceStyle PropertiesPanel::replaceStyle() const
{
    ReplaceStyle style = m_replaceBase;
    style.text = m_replaceText->text();
    style.fontFamily = m_replaceFont->currentFont().family();
    style.fontSize = m_replaceSize->value();
    style.bold = m_replaceBold->isChecked();
    style.color = m_replaceTextColor;
    style.background = m_replaceBackgroundColor;
    return style;
}

void PropertiesPanel::setReplaceStyle(const ReplaceStyle &style)
{
    m_updating = true;
    m_replaceBase = style; // keeps the position fields the panel does not show
    // Only when it differs, so typing keeps its cursor position.
    if (m_replaceText->text() != style.text)
        m_replaceText->setText(style.text);
    m_replaceFont->setCurrentFont(QFont(style.fontFamily.isEmpty() ? ReplaceItem::defaultFontFamily() : style.fontFamily));
    m_replaceSize->setValue(style.fontSize);
    m_replaceBold->setChecked(style.bold);
    m_replaceTextColor = style.color;
    m_replaceBackgroundColor = style.background;
    updateColorButtons();
    m_updating = false;
}

void PropertiesPanel::focusReplaceText()
{
    m_replaceText->setFocus();
    m_replaceText->selectAll();
}

void PropertiesPanel::openColorPopup(QWidget *anchor, const QColor &color,
                                     std::function<void(const QColor &)> apply)
{
    m_popupAnchor = anchor;
    m_popupApply = std::move(apply);
    m_colorPopup->setRecentColors(Settings::recentColors());
    m_colorPopup->showAt(anchor, color);
}

void PropertiesPanel::finishEyedropper(const QColor &color)
{
    if (!m_popupAnchor)
        return;
    if (color.isValid() && m_popupApply) {
        m_popupApply(color);
        m_popupApplied = color;
    }
    // Back to the popup, to fine-tune the picked colour.
    m_colorPopup->setRecentColors(Settings::recentColors());
    m_colorPopup->showAt(m_popupAnchor, color.isValid() ? color : m_colorPopup->color());
}

void PropertiesPanel::updateColorButtons()
{
    const auto swatch = [](const QColor &color) {
        QPixmap pixmap(18, 18);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QColor(0, 0, 0, 60));
        p.setBrush(color);
        p.drawRoundedRect(QRectF(0.5, 0.5, 17, 17), 4, 4);
        return QIcon(pixmap);
    };
    m_replaceColor->setIcon(swatch(m_replaceTextColor));
    m_replaceBackground->setIcon(swatch(m_replaceBackgroundColor));
}

void PropertiesPanel::setBadgeOptions(const QList<BadgePosition> &positions)
{
    auto *list = static_cast<QListView *>(m_badge->view());
    for (int row = 0; row < m_badge->count(); ++row) {
        const auto position = BadgePosition(m_badge->itemData(row).toInt());
        list->setRowHidden(row, position != BadgePosition::None && !positions.contains(position));
    }
}

void PropertiesPanel::setObjects(const QStringList &labels, const QList<bool> &selected)
{
    m_objects->clear();
    if (labels.isEmpty()) {
        auto *empty = new QListWidgetItem(tr("Noch keine Objekte"), m_objects);
        empty->setFlags(Qt::NoItemFlags);
        empty->setForeground(m_mutedText);
        return;
    }
    for (qsizetype i = 0; i < labels.size(); ++i) {
        auto *item = new QListWidgetItem(labels[i], m_objects);
        // Selection is shown with the font, the list itself does not select.
        QFont font = item->font();
        font.setWeight(selected.value(i) ? QFont::DemiBold : QFont::Normal);
        item->setFont(font);
    }
}

void PropertiesPanel::applyTheme(const Theme &theme)
{
    m_colorPopup->setIconColor(theme.text);
    m_mutedText = theme.muted;
    if (QListWidgetItem *item = m_objects->item(0); item && item->flags() == Qt::NoItemFlags)
        item->setForeground(theme.muted);
}

void PropertiesPanel::showTool(ToolId id)
{
    const ToolInfo &tool = toolInfo(id);
    m_title->setText(tool.name);
    if (id == ToolId::Crop)
        m_hint->clear(); // the crop is not an object
    else
        m_hint->setText(id == ToolId::Select ? tr("nichts ausgewählt") : tr("für neue Objekte"));
}

void PropertiesPanel::showSelection(const QString &title, int count)
{
    m_title->setText(title);
    m_hint->setText(count == 1 ? tr("1 ausgewählt") : tr("%1 ausgewählt").arg(count));
}
