// Tests for zooming in the editor view (D-017).

#include "app/PropertiesPanel.h"
#include "app/ResizeDialog.h"
#include "editor/EditorScene.h"
#include "editor/EditorView.h"
#include "editor/ArrowItem.h"
#include "editor/FrameItem.h"
#include "editor/MarkerItem.h"
#include "editor/TextItem.h"

#include <QApplication>
#include <QMouseEvent>
#include <QSignalSpy>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QTest>
#include <QUndoStack>

namespace {

TextItem *onlyText(EditorScene *scene)
{
    TextItem *found = nullptr;
    for (RectItem *item : scene->annotations()) {
        if (item->type() == TextItem::Type) {
            if (found)
                return nullptr;
            found = static_cast<TextItem *>(item);
        }
    }
    return found;
}

void drag(QWidget *w, QPoint from, QPoint to)
{
    QTest::mousePress(w, Qt::LeftButton, {}, from);
    for (int i = 1; i <= 6; ++i)
        QTest::mouseMove(w, from + (to - from) * i / 6);
    QTest::mouseRelease(w, Qt::LeftButton, {}, to);
}

} // namespace

class TestView : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_stack = new QUndoStack(this);
        m_view = new EditorView(m_stack);
        m_view->setFrameShape(QFrame::NoFrame);
        m_view->resize(800, 600);
        m_view->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_view));
        // A scale-2 capture: 1600 × 1200 image pixels = 800 × 600 logical.
        QImage image(1600, 1200, QImage::Format_ARGB32);
        image.fill(Qt::white);
        m_view->setImage(image, 2.0);
    }

    void cleanup()
    {
        delete m_stack;
        delete m_view;
    }

    void newImageFitsTheWindow()
    {
        QVERIFY(m_view->isFitMode());
        // 800 × 600 logical into 800 × 600 minus margins: a bit below 100 %.
        QVERIFY(m_view->zoom() > 0.85 && m_view->zoom() < 1.0);
    }

    void fitGrowsWithTheWindow()
    {
        m_view->resize(1700, 1300);
        QTest::qWait(20);
        QVERIFY(m_view->isFitMode());
        QVERIFY(m_view->zoom() > 2.0); // larger than 100 %: details get readable
        m_view->resize(400, 300);
        QTest::qWait(20);
        QVERIFY(m_view->zoom() < 0.5);
    }

    void manualZoomLeavesFitMode()
    {
        m_view->zoomIn();
        QVERIFY(!m_view->isFitMode());
        QCOMPARE(m_view->zoom(), 1.0); // next step above ~0.92
        m_view->zoomIn();
        QCOMPARE(m_view->zoom(), 1.25);
        m_view->resize(1200, 900);
        QTest::qWait(20);
        QCOMPARE(m_view->zoom(), 1.25); // not following the window any more
        m_view->fitToWindow();
        QVERIFY(m_view->isFitMode());
        QVERIFY(m_view->zoom() > 1.25);
    }

    void zoomIsClamped()
    {
        m_view->setZoom(100.0);
        QCOMPARE(m_view->zoom(), EditorView::kMaxZoom);
        m_view->setZoom(0.0001);
        QCOMPARE(m_view->zoom(), EditorView::kMinZoom);
    }

    void highZoomShowsCrispPixels()
    {
        m_view->setZoom(4.0);
        QVERIFY(!m_view->editorScene()->smoothBase());
        m_view->setZoom(0.5);
        QVERIFY(m_view->editorScene()->smoothBase());
    }

    void framesStayInsideTheImage()
    {
        m_view->setZoom(0.5); // image is 400 × 300 on screen, centred with space around
        m_view->setTool(ToolId::Frame);
        QWidget *vp = m_view->viewport();
        const QPoint topLeft = m_view->mapFromScene(QPointF(0, 0));
        const QPoint inside = m_view->mapFromScene(QPointF(800, 600));

        // A press outside the image draws nothing.
        drag(vp, topLeft - QPoint(30, 30), inside);
        QCOMPARE(m_view->editorScene()->frames().size(), 0);

        // A drag that ends outside is cut at the image edge.
        drag(vp, inside, topLeft - QPoint(60, 60));
        QCOMPARE(m_view->editorScene()->frames().size(), 1);
        FrameItem *frame = m_view->editorScene()->frames().first();
        const QRectF bounds = m_view->editorScene()->sceneRect();
        QVERIFY(bounds.contains(frame->mapRectToScene(frame->rect())));

        // Moving it beyond the edge stops at the edge.
        frame->setPos(-5000, -5000);
        QVERIFY(bounds.contains(frame->mapRectToScene(frame->rect())));
        frame->setPos(5000, 5000);
        QVERIFY(bounds.contains(frame->mapRectToScene(frame->rect())));
    }

    void numberMovesToAVisibleCorner()
    {
        FrameStyle style;
        style.badge = BadgePosition::TopRight;
        // Image is 1600 × 1200; badge diameter 26 × scale 2 = 52.
        auto *frame = new FrameItem(QRectF(400, 400, 300, 200), style, 2.0);
        m_view->editorScene()->addItem(frame);
        QCOMPARE(frame->effectiveBadge(), BadgePosition::TopRight);
        QCOMPARE(frame->fittingBadgePositions().size(), 4);

        // At the top edge: the number moves down to the bottom-right corner.
        frame->setRect(QRectF(400, 0, 300, 200));
        QCOMPARE(frame->effectiveBadge(), BadgePosition::BottomRight);
        QCOMPARE(frame->fittingBadgePositions(),
                 (QList<BadgePosition>{BadgePosition::BottomRight, BadgePosition::BottomLeft}));

        // In the top-right corner of the image: only bottom-left is left.
        frame->setRect(QRectF(1300, 0, 300, 200));
        QCOMPARE(frame->effectiveBadge(), BadgePosition::BottomLeft);
        QCOMPARE(frame->fittingBadgePositions(), QList<BadgePosition>{BadgePosition::BottomLeft});

        // Back in the middle, the chosen corner returns.
        frame->setRect(QRectF(400, 400, 300, 200));
        QCOMPARE(frame->effectiveBadge(), BadgePosition::TopRight);

        // As large as the image: no corner fits; the circle stays on the image.
        frame->setRect(QRectF(0, 0, 1600, 1200));
        QVERIFY(frame->fittingBadgePositions().isEmpty());
        const QRectF badge = frame->mapRectToScene(frame->shape().boundingRect());
        QVERIFY(badge.isValid());
        delete frame;
    }

    void cropToolDrawsAndEnterConfirms()
    {
        m_view->setZoom(0.5); // 1600 × 1200 image px = 400 × 300 on screen
        m_view->setTool(ToolId::Crop);
        QWidget *vp = m_view->viewport();
        QCOMPARE(m_view->cropDraft(), QRect(0, 0, 1600, 1200));

        // A drag from outside the image is cut at the image edge.
        drag(vp, m_view->mapFromScene(QPointF(0, 0)) - QPoint(40, 40), m_view->mapFromScene(QPointF(800, 600)));
        QCOMPARE(m_view->cropDraft(), QRect(0, 0, 800, 600));
        QVERIFY(!m_view->editorScene()->isCropped()); // only a draft so far
        QCOMPARE(m_stack->count(), 0);

        QTest::keyClick(m_view, Qt::Key_Return);
        QCOMPARE(m_view->editorScene()->cropRect(), QRect(0, 0, 800, 600));
        QCOMPARE(m_stack->count(), 1);
        m_stack->undo();
        QCOMPARE(m_view->cropDraft(), QRect(0, 0, 1600, 1200)); // the draft follows undo
    }

    void cropDraftMovesAndResizes()
    {
        m_view->setZoom(0.5);
        m_view->setTool(ToolId::Crop);
        m_view->setCropDraft(QRect(200, 200, 400, 400));
        QWidget *vp = m_view->viewport();

        // Inside: moves; it cannot leave the image.
        drag(vp, m_view->mapFromScene(QPointF(400, 400)), m_view->mapFromScene(QPointF(-1000, 400)));
        QCOMPARE(m_view->cropDraft(), QRect(0, 200, 400, 400));

        // The bottom-right handle resizes, to whole pixels.
        drag(vp, m_view->mapFromScene(QPointF(400, 600)), m_view->mapFromScene(QPointF(1000, 900)));
        QCOMPARE(m_view->cropDraft(), QRect(0, 200, 1000, 700));

        // A click outside keeps the draft.
        const QPoint outside = m_view->mapFromScene(QPointF(1400, 100));
        drag(vp, outside, outside + QPoint(1, 1));
        QCOMPARE(m_view->cropDraft(), QRect(0, 200, 1000, 700));
    }

    void cropSizeCanBeTyped()
    {
        // F-12: the panel's fields set the size; the corner stays, and the
        // draft moves back onto the image instead of sticking out.
        m_view->setTool(ToolId::Crop);
        m_view->setCropDraft(QRect(100, 100, 300, 200));
        QSignalSpy changed(m_view, &EditorView::cropDraftChanged);
        m_view->setCropDraftSize(QSize(800, 450));
        QCOMPARE(m_view->cropDraft(), QRect(100, 100, 800, 450));
        QCOMPARE(changed.count(), 1);
        m_view->setCropDraftSize(QSize(1600, 450));
        QCOMPARE(m_view->cropDraft(), QRect(0, 100, 1600, 450));
        m_view->setCropDraftSize(QSize(5000, 5000)); // at most the image
        QCOMPARE(m_view->cropDraft(), QRect(0, 0, 1600, 1200));

        // Then it is moved by dragging, keeping the typed size.
        m_view->setCropDraftSize(QSize(400, 300));
        m_view->setZoom(0.5);
        drag(m_view->viewport(), m_view->mapFromScene(QPointF(200, 150)), m_view->mapFromScene(QPointF(700, 650)));
        QCOMPARE(m_view->cropDraft(), QRect(500, 500, 400, 300));
    }

    void cropKeepsAnAspectRatio()
    {
        // F-12, "Verhältnis": 1280 × 800 as a ratio (16:10) on the 4:3 image.
        m_view->setZoom(0.5);
        m_view->setTool(ToolId::Crop);
        m_view->setCropAspect(QSize(1280, 800));
        QCOMPARE(m_view->cropDraft(), QRect(0, 100, 1600, 1000)); // the largest, centred
        QWidget *vp = m_view->viewport();

        // A corner keeps the ratio, against the opposite corner.
        drag(vp, m_view->mapFromScene(QPointF(1600, 1100)), m_view->mapFromScene(QPointF(800, 600)));
        QCOMPARE(m_view->cropDraft(), QRect(0, 100, 800, 500));
        // An edge too, centred across it, and only as far as the image allows.
        drag(vp, m_view->mapFromScene(QPointF(800, 350)), m_view->mapFromScene(QPointF(1200, 350)));
        QCOMPARE(m_view->cropDraft(), QRect(0, 0, 1120, 700));
        // A new draft too.
        drag(vp, m_view->mapFromScene(QPointF(1500, 1150)), m_view->mapFromScene(QPointF(1000, 1100)));
        const QRect drawn = m_view->cropDraft();
        // (The press lands on whole screen pixels, so its place varies by one.)
        QCOMPARE(drawn.size(), QSize(500, 312));
        QCOMPARE(drawn.left(), 1000);
        // Moving keeps the size.
        const QSize size = drawn.size();
        drag(vp, m_view->mapFromScene(drawn.center()), m_view->mapFromScene(QPointF(100, 100)));
        QCOMPARE(m_view->cropDraft().size(), size);

        // Free again: the handles change one side.
        m_view->setCropAspect(QSize());
        m_view->setCropDraft(QRect(100, 100, 400, 400));
        drag(vp, m_view->mapFromScene(QPointF(500, 300)), m_view->mapFromScene(QPointF(700, 300)));
        QCOMPARE(m_view->cropDraft(), QRect(100, 100, 600, 400));
    }

    void cropPanelSwitchesBetweenPixelsAndRatio()
    {
        PropertiesPanel panel;
        panel.setCrop(QSize(1280, 800), QSize(1600, 1200));
        auto *width = panel.findChild<QSpinBox *>(QStringLiteral("CropWidth"));
        auto *height = panel.findChild<QSpinBox *>(QStringLiteral("CropHeight"));
        auto *ratio = panel.findChild<QPushButton *>(QStringLiteral("CropRatio"));
        auto *pixels = panel.findChild<QPushButton *>(QStringLiteral("CropPixels"));
        QVERIFY(width && height && ratio && pixels);
        QSignalSpy sized(&panel, &PropertiesPanel::cropSizeEdited);
        QSignalSpy aspect(&panel, &PropertiesPanel::cropAspectChanged);

        width->setValue(1000); // pixels: a size
        QCOMPARE(sized.count(), 1);
        QCOMPARE(sized.last().first().toSize(), QSize(1000, 800));
        panel.setCrop(QSize(1280, 800), QSize(1600, 1200));

        ratio->click(); // the numbers become the ratio
        QVERIFY(panel.isCropRatio());
        QCOMPARE(aspect.last().first().toSize(), QSize(1280, 800));
        width->setValue(16);
        height->setValue(10);
        QCOMPARE(aspect.last().first().toSize(), QSize(16, 10));
        // The frame's size changes the hint, not the ratio.
        panel.setCrop(QSize(800, 500), QSize(1600, 1200));
        QCOMPARE(width->value(), 16);
        QCOMPARE(sized.count(), 1);

        pixels->click(); // free again, the fields show the size
        QVERIFY(aspect.last().first().toSize().isEmpty());
        QCOMPARE(width->value(), 800);
        QCOMPARE(height->value(), 500);
    }

    void resizeDialogLinksAndAnchors()
    {
        // F-13: linked fields keep the ratio; unlinked, a different ratio
        // cuts at the anchor.
        ResizeDialog dialog(QRect(0, 0, 1600, 1200), QRect(0, 0, 1600, 1200), Resample::Method::Bicubic);
        auto *width = dialog.findChild<QSpinBox *>(QStringLiteral("ResizeWidth"));
        auto *height = dialog.findChild<QSpinBox *>(QStringLiteral("ResizeHeight"));
        auto *link = dialog.findChild<QToolButton *>(QStringLiteral("ResizeLink"));
        auto *anchor = dialog.findChild<QWidget *>(QStringLiteral("ResizeAnchor"));
        QVERIFY(width && height && link && anchor);
        QCOMPARE(width->value(), 1600);
        QVERIFY(link->isChecked());
        QVERIFY(!anchor->isEnabled());

        width->setValue(800);
        QCOMPARE(height->value(), 600);
        QCOMPARE(dialog.plan().result, QSize(800, 600));
        QVERIFY(!dialog.plan().cuts);

        link->click();
        QVERIFY(!link->isChecked());
        height->setValue(800);
        QCOMPARE(width->value(), 800); // no longer follows
        QVERIFY(dialog.plan().cuts);
        QVERIFY(anchor->isEnabled());
        QCOMPARE(dialog.plan().keep, QRect(200, 0, 1200, 1200));
        // The anchor's left column keeps the left part.
        QTest::mouseClick(anchor, Qt::LeftButton, {}, QPoint(10, anchor->height() / 2));
        QCOMPARE(dialog.plan().keep, QRect(0, 0, 1200, 1200));

        // Linking again brings the height back to the ratio.
        link->click();
        QCOMPARE(height->value(), 600);
    }

    void cancelAndLeavingTheCropTool()
    {
        m_view->setTool(ToolId::Crop);
        m_view->setCropDraft(QRect(100, 100, 300, 200));
        m_view->cancelCrop();
        QCOMPARE(m_view->cropDraft(), QRect(0, 0, 1600, 1200));

        // Leaving the tool does not crop: the draft is dropped (D-020).
        m_view->setCropDraft(QRect(100, 100, 400, 300));
        m_view->setTool(ToolId::Select);
        QVERIFY(!m_view->editorScene()->isCropped());
        QCOMPARE(m_stack->count(), 0);
        QCOMPARE(m_view->sceneRect(), QRectF(0, 0, 1600, 1200));
        m_view->setTool(ToolId::Crop);
        QCOMPARE(m_view->cropDraft(), QRect(0, 0, 1600, 1200));

        // Applied, the fit follows the crop when the tool is left.
        m_view->setCropDraft(QRect(100, 100, 400, 300));
        m_view->applyCrop();
        m_view->setTool(ToolId::Select);
        QCOMPARE(m_view->editorScene()->cropRect(), QRect(100, 100, 400, 300));
        QCOMPARE(m_view->sceneRect(), QRectF(100, 100, 400, 300));
        QVERIFY(m_view->isFitMode());
        QVERIFY(m_view->zoom() > 3.0); // 200 × 150 logical px fill 800 × 600

        // Back in the tool, the whole image is shown again.
        m_view->setTool(ToolId::Crop);
        QCOMPARE(m_view->sceneRect(), QRectF(0, 0, 1600, 1200));
        QCOMPARE(m_view->cropDraft(), QRect(100, 100, 400, 300));
    }

    // --- Free text (F-25) ---

    void textToolTypesOnTheCanvas()
    {
        m_view->setZoom(0.5);
        m_view->setTool(ToolId::Text);
        QWidget *vp = m_view->viewport();
        QTest::mouseClick(vp, Qt::LeftButton, {}, m_view->mapFromScene(QPointF(200, 200)));
        QVERIFY(m_view->isEditingText());
        QTest::keyClicks(m_view, QStringLiteral("Hallo"));
        QCOMPARE(m_stack->count(), 0); // one step when the edit ends
        QTest::keyClick(m_view, Qt::Key_Escape);
        QCoreApplication::processEvents(); // the focus change is queued
        QVERIFY(!m_view->isEditingText());
        QCOMPARE(m_stack->count(), 1);
        TextItem *text = onlyText(m_view->editorScene());
        QVERIFY(text);
        QCOMPARE(text->style().text, QStringLiteral("Hallo"));
        // It starts at the click.
        const QRectF r = text->mapRectToScene(text->rect());
        QVERIFY(r.left() < 200 && r.left() > 180);
        QVERIFY(r.top() < 200 && r.bottom() > 200);

        m_stack->undo();
        QVERIFY(!onlyText(m_view->editorScene()));
        m_stack->redo();
        QCOMPARE(onlyText(m_view->editorScene())->style().text, QStringLiteral("Hallo"));
    }

    void clickWithoutTypingAddsNothing()
    {
        m_view->setTool(ToolId::Text);
        QWidget *vp = m_view->viewport();
        QTest::mouseClick(vp, Qt::LeftButton, {}, m_view->mapFromScene(QPointF(200, 200)));
        QTest::mouseClick(vp, Qt::LeftButton, {}, m_view->mapFromScene(QPointF(800, 800)));
        QVERIFY(m_view->isEditingText()); // the second click starts a new one
        m_view->finishTextEditing();
        QCOMPARE(m_stack->count(), 0);
        QVERIFY(m_view->editorScene()->annotations().isEmpty());
    }

    void doubleClickEditsAText()
    {
        m_view->setZoom(0.5);
        m_view->setTool(ToolId::Text);
        QWidget *vp = m_view->viewport();
        QTest::mouseClick(vp, Qt::LeftButton, {}, m_view->mapFromScene(QPointF(200, 200)));
        QTest::keyClicks(m_view, QStringLiteral("Hallo"));
        m_view->finishTextEditing();

        m_view->setTool(ToolId::Select);
        TextItem *text = onlyText(m_view->editorScene());
        const QPoint inside = m_view->mapFromScene(text->mapRectToScene(text->rect()).center());
        QTest::mouseDClick(vp, Qt::LeftButton, {}, inside);
        QVERIFY(m_view->isEditingText());
        QTest::keyClick(m_view, Qt::Key_End);
        QTest::keyClicks(m_view, QStringLiteral(" Welt"));
        // A click elsewhere ends the edit.
        QTest::mouseClick(vp, Qt::LeftButton, {}, m_view->mapFromScene(QPointF(1200, 1000)));
        QCoreApplication::processEvents();
        QVERIFY(!m_view->isEditingText());
        QCOMPARE(text->style().text, QStringLiteral("Hallo Welt"));
        QCOMPARE(m_stack->count(), 2);
        m_stack->undo();
        QCOMPARE(text->style().text, QStringLiteral("Hallo"));
    }

    void emptyingATextDeletesIt()
    {
        m_view->setTool(ToolId::Text);
        QWidget *vp = m_view->viewport();
        const QPoint at = m_view->mapFromScene(QPointF(200, 200));
        QTest::mouseClick(vp, Qt::LeftButton, {}, at);
        QTest::keyClicks(m_view, QStringLiteral("Ab"));
        m_view->finishTextEditing();
        // The text tool edits a text it is clicked on.
        TextItem *text = onlyText(m_view->editorScene());
        QTest::mouseClick(vp, Qt::LeftButton, {}, m_view->mapFromScene(text->mapRectToScene(text->rect()).center()));
        QVERIFY(m_view->isEditingText());
        QTest::keyClick(m_view, Qt::Key_End);
        QTest::keyClick(m_view, Qt::Key_Backspace);
        QTest::keyClick(m_view, Qt::Key_Backspace);
        m_view->finishTextEditing();
        QVERIFY(m_view->editorScene()->annotations().isEmpty());
        QCOMPARE(m_stack->count(), 2);
        m_stack->undo();
        QCOMPARE(onlyText(m_view->editorScene())->style().text, QStringLiteral("Ab"));
    }

    void textStaysInsideTheImage()
    {
        m_view->setTool(ToolId::Text);
        QWidget *vp = m_view->viewport();
        QTest::mouseClick(vp, Qt::LeftButton, {}, m_view->mapFromScene(QPointF(1550, 1190)));
        QTest::keyClicks(m_view, QStringLiteral("Ein ziemlich langer Text am Rand"));
        m_view->finishTextEditing();
        TextItem *text = onlyText(m_view->editorScene());
        const QRectF r = text->mapRectToScene(text->rect());
        QVERIFY2(m_view->editorScene()->sceneRect().contains(r), qPrintable(QStringLiteral("%1 %2 %3 %4")
                     .arg(r.left()).arg(r.top()).arg(r.right()).arg(r.bottom())));
        // Undo and redo bring back the moved position.
        m_stack->undo();
        m_stack->redo();
        QCOMPARE(text->mapRectToScene(text->rect()), r);
    }

    void exportEndsTheEdit()
    {
        m_view->setTool(ToolId::Text);
        QTest::mouseClick(m_view->viewport(), Qt::LeftButton, {}, m_view->mapFromScene(QPointF(200, 200)));
        QTest::keyClicks(m_view, QStringLiteral("X"));
        const QImage image = m_view->renderedImage();
        QVERIFY(!m_view->isEditingText());
        QCOMPARE(m_stack->count(), 1);
        // Red letters on the white image.
        bool red = false;
        for (int y = 150; y < 260 && !red; ++y)
            for (int x = 190; x < 260 && !red; ++x)
                red = qRed(image.pixel(x, y)) > 200 && qGreen(image.pixel(x, y)) < 120;
        QVERIFY(red);
    }

    // --- Eyedropper ---

    void eyedropperPicksFromTheImage()
    {
        QImage image(1600, 1200, QImage::Format_ARGB32);
        image.fill(Qt::white);
        image.setPixelColor(400, 300, QColor(0x293049));
        m_view->setImage(image, 2.0);
        m_view->setZoom(1.0);
        m_view->centerOn(400, 300);
        QSignalSpy picked(m_view, &EditorView::colorPicked);
        m_view->startColorPick();
        QVERIFY(m_view->isPickingColor());
        const QPoint pixel = m_view->mapFromScene(QPointF(400.5, 300.5));
        QTest::mouseMove(m_view->viewport(), pixel);
        m_view->viewport()->grab(); // draws the loupe
        QTest::mouseClick(m_view->viewport(), Qt::LeftButton, {}, pixel);
        QCOMPARE(picked.count(), 1);
        QCOMPARE(picked.first().first().value<QColor>(), QColor(0x293049));
        QVERIFY(!m_view->isPickingColor());
        QCOMPARE(m_stack->count(), 0); // the click drew nothing
    }

    void eyedropperCancelsWithEscape()
    {
        QSignalSpy picked(m_view, &EditorView::colorPicked);
        m_view->startColorPick();
        QTest::keyClick(m_view, Qt::Key_Escape);
        QCOMPARE(picked.count(), 1);
        QVERIFY(!picked.first().first().value<QColor>().isValid());
    }

    // --- Arrows (F-44) and markers (F-28) ---

    void arrowKeepsItsDirection()
    {
        m_view->setZoom(0.5);
        m_view->setTool(ToolId::Arrow);
        QWidget *vp = m_view->viewport();
        // Drawn from bottom right to top left: the tip is top left.
        drag(vp, m_view->mapFromScene(QPointF(800, 600)), m_view->mapFromScene(QPointF(400, 300)));
        QCOMPARE(m_stack->count(), 1);
        const QList<RectItem *> items = m_view->editorScene()->annotations();
        QCOMPARE(items.size(), 1);
        QCOMPARE(items.first()->type(), int(ArrowItem::Type));
        auto *arrow = static_cast<ArrowItem *>(items.first());
        QCOMPARE(arrow->mapToScene(arrow->line().p2()), QPointF(400, 300));
        QCOMPARE(arrow->label(), QStringLiteral("Pfeil"));

        // A horizontal arrow is not taken for a click.
        drag(vp, m_view->mapFromScene(QPointF(200, 1000)), m_view->mapFromScene(QPointF(600, 1000)));
        QCOMPARE(m_stack->count(), 2);
    }

    void shiftSnapsArrowsTo45Degrees()
    {
        m_view->setZoom(0.5);
        m_view->setTool(ToolId::Arrow);
        QWidget *vp = m_view->viewport();
        const QPoint from = m_view->mapFromScene(QPointF(400, 400));
        const QPoint to = m_view->mapFromScene(QPointF(800, 430)); // almost horizontal
        QTest::mousePress(vp, Qt::LeftButton, {}, from);
        QTest::mouseMove(vp, to);
        QMouseEvent move(QEvent::MouseMove, QPointF(to), vp->mapToGlobal(QPointF(to)), Qt::NoButton,
                         Qt::LeftButton, Qt::ShiftModifier);
        QApplication::sendEvent(vp, &move);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::ShiftModifier, to);
        auto *arrow = static_cast<ArrowItem *>(m_view->editorScene()->annotations().first());
        QVERIFY(qFuzzyCompare(arrow->line().p1().y(), arrow->line().p2().y()));
    }

    void arrowEndsAreDraggable()
    {
        m_view->setZoom(0.5);
        m_view->setTool(ToolId::Arrow);
        QWidget *vp = m_view->viewport();
        drag(vp, m_view->mapFromScene(QPointF(400, 400)), m_view->mapFromScene(QPointF(800, 400)));
        auto *arrow = static_cast<ArrowItem *>(m_view->editorScene()->annotations().first());
        QVERIFY(arrow->isSelected());
        // Drag the tip down; outside the image it stops at the edge.
        drag(vp, m_view->mapFromScene(QPointF(800, 400)), m_view->mapFromScene(QPointF(800, 1500)));
        QCOMPARE(arrow->mapToScene(arrow->line().p2()), QPointF(800, 1200));
        QCOMPARE(arrow->mapToScene(arrow->line().p1()), QPointF(400, 400));
        QCOMPARE(m_stack->count(), 2);
        m_stack->undo();
        QCOMPARE(arrow->mapToScene(arrow->line().p2()), QPointF(800, 400));
    }

    void markerMultipliesWithTheImage()
    {
        QImage image(1600, 1200, QImage::Format_ARGB32);
        image.fill(Qt::white);
        for (int x = 400; x < 420; ++x)
            image.setPixelColor(x, 310, Qt::black); // a "letter"
        m_view->setImage(image, 2.0);
        m_view->setZoom(0.5);
        m_view->setTool(ToolId::Marker);
        drag(m_view->viewport(), m_view->mapFromScene(QPointF(380, 290)), m_view->mapFromScene(QPointF(500, 330)));
        QCOMPARE(m_stack->count(), 1);
        const QImage out = m_view->renderedImage();
        QCOMPARE(out.pixelColor(450, 300), MarkerStyle().color); // white becomes the marker colour
        QCOMPARE(out.pixelColor(410, 310), QColor(Qt::black));   // the text stays black
        QCOMPARE(out.pixelColor(600, 300), QColor(Qt::white));   // outside unchanged
    }

private:
    QUndoStack *m_stack = nullptr;
    EditorView *m_view = nullptr;
};

QTEST_MAIN(TestView)
#include "tst_view.moc"
