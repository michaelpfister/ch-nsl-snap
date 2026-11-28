#include "app/ResizeDialog.h"

#include "ui/Icons.h"
#include "ui/Placement.h"
#include "ui/Theme.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <functional>

// The anchor (F-13): a 3 × 3 grid like in image editors. The chosen cell is
// a filled square, the others small dots; a click or the arrow keys choose.
// No Q_OBJECT (it lives in this file), so it reports with a callback.
class AnchorPicker : public QWidget
{
public:
    std::function<void()> onChanged;

    explicit AnchorPicker(QWidget *parent)
        : QWidget(parent)
    {
        setFocusPolicy(Qt::StrongFocus);
        setObjectName(QStringLiteral("ResizeAnchor"));
        setAccessibleName(QCoreApplication::translate("ResizeDialog", "Anker"));
        setToolTip(QCoreApplication::translate("ResizeDialog", "Dieser Teil des Bildes bleibt, wenn etwas abgeschnitten wird"));
        setFixedSize(sizeHint());
    }

    ImageSize::Anchor anchor() const { return m_anchor; }
    void setAnchor(ImageSize::Anchor anchor)
    {
        anchor.column = std::clamp(anchor.column, 0, 2);
        anchor.row = std::clamp(anchor.row, 0, 2);
        if (anchor.column == m_anchor.column && anchor.row == m_anchor.row)
            return;
        m_anchor = anchor;
        update();
        if (onChanged)
            onChanged();
    }

    QSize sizeHint() const override { return QSize(3 * kCell + 2 * kPad, 3 * kCell + 2 * kPad); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        // Colours from the palette, which Theme::apply fills with the tokens.
        const QPalette pal = palette();
        const bool enabled = isEnabled();
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(pal.color(QPalette::AlternateBase));
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

        const QColor accent = enabled ? pal.color(QPalette::Highlight) : pal.color(QPalette::PlaceholderText);
        const QColor muted = pal.color(QPalette::PlaceholderText);
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 3; ++column) {
                const QPointF centre = cellCentre(column, row);
                if (column == m_anchor.column && row == m_anchor.row) {
                    painter.setBrush(accent);
                    painter.drawRoundedRect(QRectF(centre - QPointF(8, 8), QSizeF(16, 16)), 3, 3);
                } else {
                    painter.setBrush(muted);
                    painter.drawRoundedRect(QRectF(centre - QPointF(4, 4), QSizeF(8, 8)), 2, 2);
                }
            }
        }
        if (hasFocus() && enabled) {
            painter.setPen(QPen(accent, 1.5));
            painter.setBrush(Qt::NoBrush);
            const QPointF centre = cellCentre(m_anchor.column, m_anchor.row);
            painter.drawRoundedRect(QRectF(centre - QPointF(12, 12), QSizeF(24, 24)), 5, 5);
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) {
            QWidget::mousePressEvent(event);
            return;
        }
        const QPointF p = event->position() - QPointF(kPad, kPad);
        setAnchor({int(p.x()) / kCell, int(p.y()) / kCell});
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        ImageSize::Anchor anchor = m_anchor;
        switch (event->key()) {
        case Qt::Key_Left: --anchor.column; break;
        case Qt::Key_Right: ++anchor.column; break;
        case Qt::Key_Up: --anchor.row; break;
        case Qt::Key_Down: ++anchor.row; break;
        default: QWidget::keyPressEvent(event); return;
        }
        setAnchor(anchor);
    }

private:
    static constexpr int kCell = 28;
    static constexpr int kPad = 6;

    QPointF cellCentre(int column, int row) const
    {
        return QPointF(kPad + (column + 0.5) * kCell, kPad + (row + 0.5) * kCell);
    }

    ImageSize::Anchor m_anchor;
};

namespace {

QLabel *fieldLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("role", QStringLiteral("muted"));
    return label;
}

QSpinBox *sizeField(const QString &name, const QString &objectName, QWidget *parent)
{
    auto *field = new QSpinBox(parent);
    field->setObjectName(objectName);
    field->setRange(1, ImageSize::kMaxSide);
    field->setSuffix(QStringLiteral(" px"));
    field->setAccessibleName(name);
    field->setMinimumWidth(110);
    return field;
}

const Resample::Method kMethods[] = {Resample::Method::Nearest, Resample::Method::Bilinear,
                                     Resample::Method::Bicubic, Resample::Method::Lanczos3};

} // namespace

QString ResizeDialog::methodName(Resample::Method method)
{
    switch (method) {
    case Resample::Method::Nearest: return tr("Nächster Nachbar");
    case Resample::Method::Bilinear: return tr("Bilinear");
    case Resample::Method::Lanczos3: return tr("Lanczos 3");
    case Resample::Method::Bicubic: break;
    }
    return tr("Bikubisch");
}

ResizeDialog::ResizeDialog(const QRect &image, const QRect &crop, const ImageResize &current,
                           Resample::Method method, QWidget *parent)
    : QDialog(parent)
    , m_image(image)
    , m_crop(crop)
    , m_current(current)
    , m_ratioBase(crop.width() * current.scaleX, crop.height() * current.scaleY)
{
    setWindowTitle(tr("Bildgrösse"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 20, 20, 16);
    layout->setSpacing(12);

    auto *title = new QLabel(tr("Bildgrösse"), this);
    title->setProperty("role", QStringLiteral("panelTitle"));
    layout->addWidget(title);

    // Scale or cut, as a segmented switch.
    auto *modeFrame = new QFrame(this);
    modeFrame->setProperty("role", QStringLiteral("segment"));
    auto *modeRow = new QHBoxLayout(modeFrame);
    modeRow->setContentsMargins(3, 3, 3, 3);
    modeRow->setSpacing(2);
    m_mode = new QButtonGroup(this);
    auto *scale = new QPushButton(tr("Skalieren"), modeFrame);
    scale->setToolTip(tr("Das Bild wird auf die Grösse neu berechnet"));
    auto *cut = new QPushButton(tr("Zuschneiden"), modeFrame);
    cut->setToolTip(tr("Das Bild wird nur zugeschnitten, nicht neu berechnet"));
    for (QPushButton *button : {scale, cut}) {
        button->setCheckable(true);
        button->setAutoDefault(false);
        modeRow->addWidget(button);
    }
    scale->setObjectName(QStringLiteral("ResizeScale"));
    cut->setObjectName(QStringLiteral("ResizeCut"));
    m_mode->addButton(scale, int(ImageSize::Mode::Scale));
    m_mode->addButton(cut, int(ImageSize::Mode::Cut));
    scale->setChecked(true);
    layout->addWidget(modeFrame);

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(2, 1);

    // Width and height with the chain between them.
    const QSize result = current.resultSize(crop.size());
    m_width = sizeField(tr("Breite"), QStringLiteral("ResizeWidth"), this);
    m_height = sizeField(tr("Höhe"), QStringLiteral("ResizeHeight"), this);
    m_width->setValue(result.width());
    m_height->setValue(result.height());
    m_link = new QToolButton(this);
    m_link->setObjectName(QStringLiteral("ResizeLink"));
    m_link->setProperty("role", QStringLiteral("icon"));
    m_link->setCheckable(true);
    m_link->setIconSize(QSize(18, 18));
    auto *sizeRow = new QHBoxLayout;
    sizeRow->setSpacing(6);
    sizeRow->addWidget(m_width);
    sizeRow->addWidget(m_link);
    sizeRow->addWidget(m_height);
    sizeRow->addStretch(1);
    grid->addWidget(fieldLabel(tr("Grösse"), this), 0, 0);
    grid->addLayout(sizeRow, 0, 1, 1, 2);

    m_methodLabel = fieldLabel(tr("Neu berechnen"), this);
    m_method = new QComboBox(this);
    m_method->setObjectName(QStringLiteral("ResizeMethod"));
    m_method->setAccessibleName(tr("Neu berechnen"));
    for (Resample::Method candidate : kMethods)
        m_method->addItem(methodName(candidate), int(candidate));
    m_method->setItemData(0, tr("Kopiert Pixel: scharf und kantig, für ganze Faktoren wie 50 % oder 200 %"), Qt::ToolTipRole);
    m_method->setItemData(1, tr("Weich"), Qt::ToolTipRole);
    m_method->setItemData(2, tr("Schärfer als bilinear, für Bildschirmfotos meist die beste Wahl"), Qt::ToolTipRole);
    m_method->setItemData(3, tr("Am schärfsten, an harten Kanten mit leichten Säumen"), Qt::ToolTipRole);
    m_method->setCurrentIndex(std::max(0, m_method->findData(int(method))));
    grid->addWidget(m_methodLabel, 1, 0);
    grid->addWidget(m_method, 1, 1);

    m_anchorLabel = fieldLabel(tr("Anker"), this);
    m_anchorLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_anchor = new AnchorPicker(this);
    grid->addWidget(m_anchorLabel, 2, 0, Qt::AlignTop);
    grid->addWidget(m_anchor, 2, 1, Qt::AlignLeft);
    layout->addLayout(grid);

    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("ResizeSummary"));
    m_summary->setProperty("role", QStringLiteral("hint"));
    m_summary->setWordWrap(true);
    m_summary->setMinimumHeight(m_summary->fontMetrics().lineSpacing() * 2);
    layout->addWidget(m_summary);
    layout->addStretch(1);

    auto *buttons = new QHBoxLayout;
    auto *original = new QPushButton(tr("Originalgrösse"), this);
    original->setProperty("role", QStringLiteral("secondary"));
    original->setToolTip(tr("Grösse des zugeschnittenen Bildes ohne Skalierung"));
    original->setAutoDefault(false);
    buttons->addWidget(original);
    buttons->addStretch(1);
    auto *cancel = new QPushButton(tr("Abbrechen"), this);
    cancel->setProperty("role", QStringLiteral("secondary"));
    cancel->setAutoDefault(false);
    auto *apply = new QPushButton(tr("Anwenden"), this);
    apply->setObjectName(QStringLiteral("ResizeApply"));
    apply->setProperty("role", QStringLiteral("primary"));
    apply->setDefault(true); // Enter in a field applies
    buttons->addWidget(cancel);
    buttons->addWidget(apply);
    layout->addLayout(buttons);

    connect(m_width, &QSpinBox::valueChanged, this, &ResizeDialog::onWidthChanged);
    connect(m_height, &QSpinBox::valueChanged, this, &ResizeDialog::onHeightChanged);
    connect(m_link, &QToolButton::toggled, this, &ResizeDialog::setLinked);
    connect(m_mode, &QButtonGroup::idClicked, this, &ResizeDialog::onModeChanged);
    connect(m_method, &QComboBox::currentIndexChanged, this, &ResizeDialog::updateState);
    m_anchor->onChanged = [this] { updateState(); };
    connect(original, &QPushButton::clicked, this, &ResizeDialog::resetToOriginal);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(apply, &QPushButton::clicked, this, &QDialog::accept);

    m_link->setChecked(true);
    setLinked(true);
    updateState();
    m_width->setFocus();
    m_width->selectAll();
    fitIntoScreen(this);
}

ImageSize::Mode ResizeDialog::mode() const
{
    return ImageSize::Mode(std::max(0, m_mode->checkedId()));
}

QSize ResizeDialog::target() const
{
    return QSize(m_width->value(), m_height->value());
}

Resample::Method ResizeDialog::method() const
{
    return Resample::Method(m_method->currentData().toInt());
}

ImageSize::Plan ResizeDialog::plan() const
{
    return ImageSize::plan(m_image, m_crop, m_current, target(), mode(), m_anchor->anchor(), method());
}

void ResizeDialog::setLinked(bool linked)
{
    m_linked = linked;
    const Theme theme = Theme::current();
    m_link->setIcon(Icons::icon(linked ? QStringLiteral("link") : QStringLiteral("unlink"),
                                linked ? theme.accent : theme.muted));
    const QString tip = linked ? tr("Seitenverhältnis beibehalten: Klicken, um Breite und Höhe einzeln zu wählen")
                               : tr("Breite und Höhe einzeln: Klicken, um das Seitenverhältnis beizubehalten");
    m_link->setToolTip(tip);
    m_link->setAccessibleName(tr("Seitenverhältnis beibehalten"));
    if (m_link->isChecked() != linked)
        m_link->setChecked(linked);
    // Linking again brings the height back to the ratio.
    if (linked)
        onWidthChanged(m_width->value());
    updateState();
}

void ResizeDialog::onWidthChanged(int width)
{
    if (m_updating)
        return;
    if (m_linked && m_ratioBase.width() > 0) {
        m_updating = true;
        m_height->setValue(std::max(1, int(std::lround(width * m_ratioBase.height() / m_ratioBase.width()))));
        m_updating = false;
    }
    updateState();
}

void ResizeDialog::onHeightChanged(int height)
{
    if (m_updating)
        return;
    if (m_linked && m_ratioBase.height() > 0) {
        m_updating = true;
        m_width->setValue(std::max(1, int(std::lround(height * m_ratioBase.width() / m_ratioBase.height()))));
        m_updating = false;
    }
    updateState();
}

void ResizeDialog::onModeChanged()
{
    // Cutting cannot go beyond the image (no margins, D-004).
    m_updating = true;
    if (mode() == ImageSize::Mode::Cut) {
        m_width->setMaximum(std::max(1, int(std::lround(m_image.width() * m_current.scaleX))));
        m_height->setMaximum(std::max(1, int(std::lround(m_image.height() * m_current.scaleY))));
    } else {
        m_width->setMaximum(ImageSize::kMaxSide);
        m_height->setMaximum(ImageSize::kMaxSide);
    }
    m_updating = false;
    if (m_linked)
        onWidthChanged(m_width->value());
    updateState();
}

void ResizeDialog::resetToOriginal()
{
    m_mode->button(int(ImageSize::Mode::Scale))->setChecked(true);
    onModeChanged();
    m_ratioBase = QSizeF(m_crop.size());
    m_updating = true;
    m_width->setValue(m_crop.width());
    m_height->setValue(m_crop.height());
    m_updating = false;
    setLinked(true);
}

void ResizeDialog::updateState()
{
    const ImageSize::Plan p = plan();
    const QSize now = m_current.resultSize(m_crop.size());
    const bool scaling = mode() == ImageSize::Mode::Scale;
    m_method->setEnabled(scaling);
    m_methodLabel->setEnabled(scaling);
    // The anchor matters only when something is cut off, or, when cutting,
    // when the image grows back.
    const bool anchorMatters = p.cuts || (!scaling && p.result != now);
    m_anchor->setEnabled(anchorMatters);
    m_anchorLabel->setEnabled(anchorMatters);

    QString text = tr("Ergebnis: %1 × %2 px").arg(p.result.width()).arg(p.result.height());
    if (scaling && p.resize.isScaled()) {
        // Relative to the captured pixels.
        const double percent = p.resize.scaleX * 100.0;
        text += tr(" (%1 %)").arg(QLocale().toString(percent, 'f', percent == std::round(percent) ? 0 : 1));
    }
    if (p.cuts)
        text += QLatin1Char('\n') + tr("Ein Teil des Bildes wird abgeschnitten; der Anker bestimmt, welcher bleibt.");
    else if (scaling && p.result.width() > now.width() && p.result.height() > now.height())
        text += QLatin1Char('\n') + tr("Vergrössern macht das Bild nicht schärfer.");
    m_summary->setText(text);
}
