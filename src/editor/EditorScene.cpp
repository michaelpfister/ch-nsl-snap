#include "editor/EditorScene.h"

#include "editor/DimItem.h"
#include "editor/FrameItem.h"
#include "editor/RectItem.h"
#include "imaging/Blur.h"
#include "imaging/Resample.h"

#include <QGraphicsPixmapItem>
#include <QPainter>

#include <algorithm>
#include <cmath>

EditorScene::EditorScene(QUndoStack *undoStack, QObject *parent)
    : QGraphicsScene(parent)
    , m_undoStack(undoStack)
{
    m_frameStyle.badge = BadgePosition::TopRight;
    // Numbers depend on the other frames: repaint all when one comes or goes.
    connect(this, &EditorScene::annotationsChanged, this, [this] { update(); });
}

void EditorScene::setBaseImage(const QImage &image, double scale)
{
    clearAll();
    m_baseImage = image;
    m_crop = image.rect();
    m_scale = scale;
    m_base = addPixmap(QPixmap::fromImage(image));
    m_base->setZValue(-1); // always below the annotations
    m_base->setTransformationMode(m_smoothBase ? Qt::SmoothTransformation : Qt::FastTransformation);
    setSceneRect(m_base->boundingRect());
    m_dimItem = new DimItem(this);
    addItem(m_dimItem);
}

void EditorScene::setCropRect(const QRect &rect)
{
    const QRect crop = rect.intersected(m_baseImage.rect());
    if (crop.isEmpty() || crop == m_crop)
        return;
    m_crop = crop;
    setSceneRect(crop);
    // Hide what lies completely outside; a later crop or undo shows it again.
    for (QGraphicsItem *item : items()) {
        if (auto *annotation = dynamic_cast<RectItem *>(item))
            annotation->setVisible(annotation->mapRectToScene(annotation->rect()).intersects(crop));
    }
    emit cropChanged();
    emit annotationsChanged(); // the list and the numbers change with it
}

void EditorScene::setImageResize(const ImageResize &resize)
{
    if (resize == m_resize)
        return;
    m_resize = resize;
    emit imageResizeChanged();
}

void EditorScene::setDimSettings(const DimSettings &settings)
{
    if (settings == m_dim)
        return;
    m_dim = settings;
    update();
    emit dimSettingsChanged();
}

QPixmap EditorScene::dimLayer() const
{
    if (!m_dimLayer.isNull() && m_dimLayerSettings == m_dim)
        return m_dimLayer;

    const int radius = int(std::lround(m_dim.blur * m_scale));
    if (!m_blurred.contains(radius))
        m_blurred.insert(radius, Blur::boxBlur(m_baseImage, radius)
                                     .convertToFormat(QImage::Format_ARGB32_Premultiplied));
    QImage layer = m_blurred.value(radius);

    // The veil from the mockup; SourceAtop keeps transparent corners clear.
    QPainter painter(&layer);
    painter.setCompositionMode(QPainter::CompositionMode_SourceAtop);
    painter.fillRect(layer.rect(), dimVeil());
    painter.end();

    m_dimLayer = QPixmap::fromImage(layer);
    m_dimLayerSettings = m_dim;
    return m_dimLayer;
}

void EditorScene::clearAll()
{
    clear(); // deletes all items, including m_base and m_dimItem
    m_base = nullptr;
    m_dimItem = nullptr;
    m_baseImage = QImage();
    m_crop = QRect();
    // A new image starts unscaled; the last method stays for the dialog.
    if (m_resize.isScaled()) {
        m_resize.scaleX = m_resize.scaleY = 1.0;
        emit imageResizeChanged();
    }
    m_scale = 1.0;
    m_blurred.clear();
    m_dimLayer = QPixmap();
    // A new image starts without the dim effect, and numbered from 1.
    m_dim.enabled = false;
    emit dimSettingsChanged();
    if (m_firstNumber != 1) {
        m_firstNumber = 1;
        emit firstNumberChanged(1);
    }
    setSceneRect(QRectF());
    emit cropChanged();
    emit annotationsChanged();
}

void EditorScene::setSmoothBase(bool smooth)
{
    if (smooth == m_smoothBase)
        return;
    m_smoothBase = smooth;
    if (m_base)
        m_base->setTransformationMode(smooth ? Qt::SmoothTransformation : Qt::FastTransformation);
    update();
}

QImage EditorScene::renderImage()
{
    if (!hasImage())
        return {};
    // Only the cropped part (F-12): the scene rect is the crop.
    QImage out(m_crop.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);

    m_exporting = true; // FrameItem hides its handles
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing);
    render(&painter, QRectF(out.rect()), sceneRect());
    painter.end();
    m_exporting = false;

    // Image size (F-13): scaled at the very end, so annotations are drawn
    // at full resolution and shrink with the image.
    const QSize size = resultSize();
    if (size != out.size())
        out = Resample::scaled(out, size, m_resize.method);

    QImage result = out.convertToFormat(QImage::Format_ARGB32);
    // A HiDPI capture shrunk to half is a capture at scale 1 (D-015).
    setScaleMetadata(result, m_scale * m_resize.scaleX);
    return result;
}

namespace {
constexpr double kDotsPerMeterAt96Dpi = 96.0 / 0.0254;
}

void EditorScene::setScaleMetadata(QImage &image, double scale)
{
    const int dpm = int(std::lround(kDotsPerMeterAt96Dpi * scale));
    image.setDotsPerMeterX(dpm);
    image.setDotsPerMeterY(dpm);
}

double EditorScene::scaleFromMetadata(const QImage &image)
{
    // Round to quarter steps (1.25, 1.5, 2 …); anything odd counts as 1.
    const double scale = std::round(image.dotsPerMeterX() / kDotsPerMeterAt96Dpi * 4.0) / 4.0;
    return (scale >= 1.0 && scale <= 4.0) ? scale : 1.0;
}

QPainterPath EditorScene::dimmedArea() const
{
    QPainterPath area;
    area.addRect(sceneRect());

    // Each frame cuts out the area inside the middle of its line. Cutting
    // along the outer edge left a light seam there (both edges are
    // antialiased at the same place) and, with rounded frames, light corners
    // outside the line (issue #46); the dim now reaches under the line.
    QPainterPath cutouts;
    for (const FrameItem *frame : frames())
        cutouts = cutouts.united(frame->mapToScene(frame->lineCentre()));
    return area.subtracted(cutouts);
}

QColor EditorScene::dimVeil() const
{
    return QColor(12, 14, 18, qRound(m_dim.strength * 2.55));
}

QList<RectItem *> EditorScene::annotations() const
{
    QList<RectItem *> result;
    for (QGraphicsItem *item : items()) {
        auto *annotation = dynamic_cast<RectItem *>(item);
        if (annotation && annotation->isVisible())
            result << annotation;
    }
    std::sort(result.begin(), result.end(),
              [](const RectItem *a, const RectItem *b) { return a->order() < b->order(); });
    return result;
}

QList<RectItem *> EditorScene::selectedAnnotations() const
{
    QList<RectItem *> result = annotations();
    result.removeIf([](const RectItem *item) { return !item->isSelected(); });
    return result;
}

QList<FrameItem *> EditorScene::frames() const
{
    QList<FrameItem *> result;
    for (RectItem *item : annotations()) {
        if (item->type() == FrameItem::Type)
            result << static_cast<FrameItem *>(item);
    }
    return result;
}

void EditorScene::setFirstNumber(int number)
{
    number = std::clamp(number, 1, kMaxFirstNumber);
    if (number == m_firstNumber)
        return;
    m_firstNumber = number;
    for (FrameItem *frame : frames())
        frame->update(); // repaint the badges
    emit firstNumberChanged(number);
    emit annotationsChanged(); // the object list shows the numbers
}

int EditorScene::nextFirstNumber() const
{
    int numbered = 0;
    for (const FrameItem *frame : frames()) {
        if (frame->isNumbered())
            ++numbered;
    }
    return std::min(m_firstNumber + numbered, kMaxFirstNumber);
}

int EditorScene::numberOf(const FrameItem *frame) const
{
    if (!frame->isNumbered())
        return 0;
    int number = m_firstNumber - 1;
    for (const FrameItem *other : frames()) {
        if (other->isNumbered())
            ++number;
        if (other == frame)
            return number;
    }
    return 0;
}

QList<FrameItem *> EditorScene::selectedFrames() const
{
    QList<FrameItem *> result = frames();
    result.removeIf([](const FrameItem *frame) { return !frame->isSelected(); });
    return result;
}
