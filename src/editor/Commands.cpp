#include "editor/Commands.h"

#include "editor/ArrowItem.h"
#include "editor/EditorScene.h"
#include "editor/FrameItem.h"
#include "editor/MarkerItem.h"
#include "editor/RectItem.h"
#include "editor/RedactItem.h"
#include "editor/ReplaceItem.h"
#include "editor/TextItem.h"

#include <QCoreApplication>

// Not in a QObject: translated in the context "Commands". The full call (not a
// helper) lets lupdate find the texts for translations/snapslash_en.ts.

// --- Add ---------------------------------------------------------------

AddItemsCommand::AddItemsCommand(EditorScene *scene, const QList<QGraphicsItem *> &items, const QString &text)
    : QUndoCommand(text)
    , m_scene(scene)
    , m_items(items)
{
}

AddItemsCommand::~AddItemsCommand()
{
    // Items that are not in the scene (undone) belong to this command.
    for (QGraphicsItem *item : std::as_const(m_items)) {
        if (!item->scene())
            delete item;
    }
}

void AddItemsCommand::redo()
{
    m_scene->clearSelection();
    for (QGraphicsItem *item : std::as_const(m_items)) {
        if (!item->scene())
            m_scene->addItem(item);
        item->setSelected(true);
    }
    emit m_scene->annotationsChanged();
}

void AddItemsCommand::undo()
{
    for (QGraphicsItem *item : std::as_const(m_items))
        m_scene->removeItem(item);
    emit m_scene->annotationsChanged();
}

// --- Remove ------------------------------------------------------------

RemoveItemsCommand::RemoveItemsCommand(EditorScene *scene, const QList<QGraphicsItem *> &items)
    : QUndoCommand(items.size() == 1 ? QCoreApplication::translate("Commands", "Objekt löschen") : QCoreApplication::translate("Commands", "Objekte löschen"))
    , m_scene(scene)
    , m_items(items)
{
}

RemoveItemsCommand::~RemoveItemsCommand()
{
    for (QGraphicsItem *item : std::as_const(m_items)) {
        if (!item->scene())
            delete item;
    }
}

void RemoveItemsCommand::redo()
{
    for (QGraphicsItem *item : std::as_const(m_items))
        m_scene->removeItem(item);
    emit m_scene->annotationsChanged();
}

void RemoveItemsCommand::undo()
{
    m_scene->clearSelection();
    for (QGraphicsItem *item : std::as_const(m_items)) {
        m_scene->addItem(item);
        item->setSelected(true);
    }
    emit m_scene->annotationsChanged();
}

// --- Move --------------------------------------------------------------

MoveItemsCommand::MoveItemsCommand(const QList<Move> &moves)
    : QUndoCommand(QCoreApplication::translate("Commands", "Verschieben"))
    , m_moves(moves)
{
}

void MoveItemsCommand::redo()
{
    for (const Move &move : std::as_const(m_moves))
        move.item->setPos(move.to);
}

void MoveItemsCommand::undo()
{
    for (const Move &move : std::as_const(m_moves))
        move.item->setPos(move.from);
}

// --- Frame rectangle ---------------------------------------------------

SetRectCommand::SetRectCommand(RectItem *item, const QRectF &from, const QRectF &to)
    : QUndoCommand(QCoreApplication::translate("Commands", "Grösse ändern"))
    , m_item(item)
    , m_from(from)
    , m_to(to)
{
}

void SetRectCommand::redo()
{
    m_item->setRect(m_to);
}

void SetRectCommand::undo()
{
    m_item->setRect(m_from);
}

// --- Frame style -------------------------------------------------------

SetFrameStyleCommand::SetFrameStyleCommand(const QList<FrameItem *> &frames, const FrameStyle &style)
    : QUndoCommand(QCoreApplication::translate("Commands", "Darstellung ändern"))
    , m_frames(frames)
    , m_after(style)
{
    for (const FrameItem *frame : frames)
        m_before << frame->style();
}

void SetFrameStyleCommand::redo()
{
    for (FrameItem *frame : std::as_const(m_frames))
        frame->setStyle(m_after);
}

void SetFrameStyleCommand::undo()
{
    for (qsizetype i = 0; i < m_frames.size(); ++i)
        m_frames[i]->setStyle(m_before[i]);
}

bool SetFrameStyleCommand::mergeWith(const QUndoCommand *other)
{
    const auto *next = static_cast<const SetFrameStyleCommand *>(other);
    if (next->m_frames != m_frames)
        return false;
    m_after = next->m_after;
    return true;
}

// --- Dim background ----------------------------------------------------

SetDimCommand::SetDimCommand(EditorScene *scene, const DimSettings &settings)
    : QUndoCommand(QCoreApplication::translate("Commands", "Hintergrund abdunkeln"))
    , m_scene(scene)
    , m_before(scene->dimSettings())
    , m_after(settings)
{
}

void SetDimCommand::redo()
{
    m_scene->setDimSettings(m_after);
}

void SetDimCommand::undo()
{
    m_scene->setDimSettings(m_before);
}

bool SetDimCommand::mergeWith(const QUndoCommand *other)
{
    const auto *next = static_cast<const SetDimCommand *>(other);
    // Switching on or off stays its own step; slider moves merge.
    if (next->m_after.enabled != m_after.enabled || m_before.enabled != m_after.enabled)
        return false;
    m_after = next->m_after;
    return true;
}

// --- First number ---------------------------------------------------------

SetFirstNumberCommand::SetFirstNumberCommand(EditorScene *scene, int number)
    : QUndoCommand(QCoreApplication::translate("Commands", "Erste Nummer ändern"))
    , m_scene(scene)
    , m_before(scene->firstNumber())
    , m_after(number)
{
}

void SetFirstNumberCommand::redo()
{
    m_scene->setFirstNumber(m_after);
}

void SetFirstNumberCommand::undo()
{
    m_scene->setFirstNumber(m_before);
}

bool SetFirstNumberCommand::mergeWith(const QUndoCommand *other)
{
    m_after = static_cast<const SetFirstNumberCommand *>(other)->m_after;
    return true;
}

// --- Reorder ------------------------------------------------------------

ReorderItemsCommand::ReorderItemsCommand(EditorScene *scene, int from, int to)
    : QUndoCommand(QCoreApplication::translate("Commands", "Reihenfolge ändern"))
    , m_scene(scene)
    , m_items(scene->annotations())
{
    for (const RectItem *item : std::as_const(m_items))
        m_before << item->order();
    // The items keep the same set of order values, handed out anew.
    QList<RectItem *> moved = m_items;
    moved.move(from, to);
    m_after.resize(m_items.size());
    for (qsizetype i = 0; i < moved.size(); ++i)
        m_after[m_items.indexOf(moved[i])] = m_before[i];
}

void ReorderItemsCommand::apply(const QList<qint64> &orders)
{
    for (qsizetype i = 0; i < m_items.size(); ++i)
        m_items[i]->setOrder(orders[i]);
    emit m_scene->annotationsChanged(); // repaints the numbers, updates the list
}

void ReorderItemsCommand::redo()
{
    apply(m_after);
}

void ReorderItemsCommand::undo()
{
    apply(m_before);
}

// --- Pixelate style ----------------------------------------------------

SetRedactStyleCommand::SetRedactStyleCommand(const QList<RedactItem *> &items, const RedactStyle &style)
    : QUndoCommand(QCoreApplication::translate("Commands", "Verpixeln ändern"))
    , m_items(items)
    , m_after(style)
{
    for (const RedactItem *item : items)
        m_before << item->style();
}

void SetRedactStyleCommand::redo()
{
    for (RedactItem *item : std::as_const(m_items))
        item->setStyle(m_after);
}

void SetRedactStyleCommand::undo()
{
    for (qsizetype i = 0; i < m_items.size(); ++i)
        m_items[i]->setStyle(m_before[i]);
}

// --- Replaced text -----------------------------------------------------

SetReplaceStyleCommand::SetReplaceStyleCommand(ReplaceItem *item, const ReplaceStyle &style)
    : QUndoCommand(QCoreApplication::translate("Commands", "Text ändern"))
    , m_item(item)
    , m_before(item->style())
    , m_after(style)
{
}

void SetReplaceStyleCommand::redo()
{
    m_item->setStyle(m_after);
}

void SetReplaceStyleCommand::undo()
{
    m_item->setStyle(m_before);
}

bool SetReplaceStyleCommand::mergeWith(const QUndoCommand *other)
{
    const auto *next = static_cast<const SetReplaceStyleCommand *>(other);
    if (next->m_item != m_item)
        return false;
    m_after = next->m_after;
    return true;
}

// --- Free text ---------------------------------------------------------

SetTextStyleCommand::SetTextStyleCommand(const QList<TextItem *> &items, const TextStyle &look)
    : QUndoCommand(QCoreApplication::translate("Commands", "Text formatieren"))
    , m_items(items)
    , m_look(look)
{
    for (const TextItem *item : items)
        m_before << item->style();
}

void SetTextStyleCommand::redo()
{
    for (qsizetype i = 0; i < m_items.size(); ++i) {
        TextStyle style = m_look;
        style.text = m_before[i].text;
        m_items[i]->setStyle(style);
    }
}

void SetTextStyleCommand::undo()
{
    for (qsizetype i = 0; i < m_items.size(); ++i)
        m_items[i]->setStyle(m_before[i]);
}

bool SetTextStyleCommand::mergeWith(const QUndoCommand *other)
{
    const auto *next = static_cast<const SetTextStyleCommand *>(other);
    if (next->m_items != m_items)
        return false;
    m_look = next->m_look;
    return true;
}

EditTextCommand::EditTextCommand(TextItem *item, const QString &fromText, const QPointF &fromPos)
    : QUndoCommand(QCoreApplication::translate("Commands", "Text ändern"))
    , m_item(item)
    , m_fromText(fromText)
    , m_toText(item->style().text)
    , m_fromPos(fromPos)
    , m_toPos(item->pos())
{
}

void EditTextCommand::redo()
{
    TextStyle style = m_item->style();
    style.text = m_toText;
    m_item->setStyle(style);
    m_item->setPos(m_toPos);
}

void EditTextCommand::undo()
{
    TextStyle style = m_item->style();
    style.text = m_fromText;
    m_item->setStyle(style);
    m_item->setPos(m_fromPos);
}

// --- Arrow and marker --------------------------------------------------

SetArrowLineCommand::SetArrowLineCommand(ArrowItem *item, const QLineF &from, const QLineF &to)
    : QUndoCommand(QCoreApplication::translate("Commands", "Pfeil ändern"))
    , m_item(item)
    , m_from(from)
    , m_to(to)
{
}

void SetArrowLineCommand::redo()
{
    m_item->setLine(m_to);
}

void SetArrowLineCommand::undo()
{
    m_item->setLine(m_from);
}

SetArrowStyleCommand::SetArrowStyleCommand(const QList<ArrowItem *> &items, const ArrowStyle &style)
    : QUndoCommand(QCoreApplication::translate("Commands", "Pfeil formatieren"))
    , m_items(items)
    , m_after(style)
{
    for (const ArrowItem *item : items)
        m_before << item->style();
}

void SetArrowStyleCommand::redo()
{
    for (ArrowItem *item : std::as_const(m_items))
        item->setStyle(m_after);
}

void SetArrowStyleCommand::undo()
{
    for (qsizetype i = 0; i < m_items.size(); ++i)
        m_items[i]->setStyle(m_before[i]);
}

bool SetArrowStyleCommand::mergeWith(const QUndoCommand *other)
{
    const auto *next = static_cast<const SetArrowStyleCommand *>(other);
    if (next->m_items != m_items)
        return false;
    m_after = next->m_after;
    return true;
}

SetMarkerStyleCommand::SetMarkerStyleCommand(const QList<MarkerItem *> &items, const MarkerStyle &style)
    : QUndoCommand(QCoreApplication::translate("Commands", "Marker formatieren"))
    , m_items(items)
    , m_after(style)
{
    for (const MarkerItem *item : items)
        m_before << item->style();
}

void SetMarkerStyleCommand::redo()
{
    for (MarkerItem *item : std::as_const(m_items))
        item->setStyle(m_after);
}

void SetMarkerStyleCommand::undo()
{
    for (qsizetype i = 0; i < m_items.size(); ++i)
        m_items[i]->setStyle(m_before[i]);
}

bool SetMarkerStyleCommand::mergeWith(const QUndoCommand *other)
{
    const auto *next = static_cast<const SetMarkerStyleCommand *>(other);
    if (next->m_items != m_items)
        return false;
    m_after = next->m_after;
    return true;
}

// --- Crop --------------------------------------------------------------

SetCropCommand::SetCropCommand(EditorScene *scene, const QRect &crop)
    : QUndoCommand(QCoreApplication::translate("Commands", "Zuschneiden"))
    , m_scene(scene)
    , m_before(scene->cropRect())
    , m_after(crop)
{
}

void SetCropCommand::redo()
{
    m_scene->setCropRect(m_after);
}

void SetCropCommand::undo()
{
    m_scene->setCropRect(m_before);
}

// --- Image size ---------------------------------------------------------

ResizeImageCommand::ResizeImageCommand(EditorScene *scene, const QRect &keep, const QSize &size,
                                       Resample::Method method)
    : QUndoCommand(QCoreApplication::translate("Commands", "Bildgrösse ändern"))
    , m_scene(scene)
{
    // All annotations, also the ones hidden by the crop.
    for (QGraphicsItem *item : scene->items()) {
        if (auto *annotation = dynamic_cast<RectItem *>(item))
            m_items << annotation;
    }
    m_before.image = scene->baseImage();
    m_before.scale = scene->imageScale();
    m_before.crop = scene->cropRect();

    // The new image: the kept part, resampled once here (redo is then
    // instant). Kept as ARGB32 like captured images.
    const QRect part = keep.intersected(m_before.image.rect());
    m_after.image = Resample::scaled(m_before.image.copy(part), size, method).convertToFormat(QImage::Format_ARGB32);
    m_after.crop = m_after.image.rect();
    const double sx = double(size.width()) / part.width();
    const double sy = double(size.height()) / part.height();
    // Line widths and fonts get one factor; the aspect ratio barely
    // changes (ImageSize::plan cuts instead of stretching).
    const double factor = (sx + sy) / 2.0;
    m_after.scale = m_before.scale * factor;

    // Image pixel p becomes (p - part.topLeft()) * (sx, sy). An item's scene
    // point is its position plus a point of its rectangle, so the position
    // moves and scales, the rectangle (and an arrow's line) only scales.
    const QPointF offset = part.topLeft();
    const auto scaled = [sx, sy](const QPointF &p) { return QPointF(p.x() * sx, p.y() * sy); };
    for (RectItem *item : std::as_const(m_items)) {
        const RectItem::Geometry g = item->geometry();
        m_before.geometries << g;
        RectItem::Geometry after;
        after.pos = scaled(g.pos - offset);
        after.rect = QRectF(scaled(g.rect.topLeft()), scaled(g.rect.bottomRight()));
        after.line = QLineF(scaled(g.line.p1()), scaled(g.line.p2()));
        after.scale = g.scale * factor;
        m_after.geometries << after;
    }
}

void ResizeImageCommand::apply(const State &state)
{
    // The image first, so the items are checked against the new crop; the
    // scene lets them take their computed places meanwhile.
    m_scene->clearSelection();
    m_scene->setReplacingImage(true);
    for (int i = 0; i < m_items.size(); ++i)
        m_items[i]->setGeometry(state.geometries[i]);
    m_scene->setReplacingImage(false);
    m_scene->replaceImage(state.image, state.scale, state.crop);
}

void ResizeImageCommand::redo()
{
    apply(m_after);
}

void ResizeImageCommand::undo()
{
    apply(m_before);
}
