#pragma once

#include "editor/ImageResize.h"

#include <QDialog>

class QButtonGroup;
class QComboBox;
class QLabel;
class QSpinBox;
class QToolButton;
class AnchorPicker;

// "Bildgrösse" (F-13, D-050): the size of the result in pixels. Width and
// height are linked by default, so the aspect ratio stays; unlinked, both
// can be set and the anchor decides which part is cut off. "Skalieren"
// computes the pixels anew, "Zuschneiden" only cuts (like Affinity's
// "Rescale" and "Anchor to Page").
//
// The dialog only computes the plan; the caller applies it as one undo
// step (SetCropCommand and SetImageResizeCommand in a macro).
class ResizeDialog : public QDialog
{
    Q_OBJECT

public:
    // `image` is the whole image, `crop` the current crop and `current` its
    // scale; `method` is preselected.
    ResizeDialog(const QRect &image, const QRect &crop, const ImageResize &current, Resample::Method method,
                 QWidget *parent = nullptr);

    ImageSize::Plan plan() const;
    Resample::Method method() const;

    // The name of a method for the user, e.g. "Bikubisch".
    static QString methodName(Resample::Method method);

private:
    ImageSize::Mode mode() const;
    QSize target() const;
    void setLinked(bool linked);
    // Keeps the other field in the aspect ratio when linked.
    void onWidthChanged(int width);
    void onHeightChanged(int height);
    void onModeChanged();
    void resetToOriginal();
    // Anchor, method and the summary follow the fields.
    void updateState();

    QRect m_image;
    QRect m_crop;
    ImageResize m_current;
    // The current result with fractions, for the linked aspect ratio.
    QSizeF m_ratioBase;
    bool m_linked = true;
    bool m_updating = false;

    QButtonGroup *m_mode = nullptr;
    QSpinBox *m_width = nullptr;
    QSpinBox *m_height = nullptr;
    QToolButton *m_link = nullptr;
    QComboBox *m_method = nullptr;
    QLabel *m_methodLabel = nullptr;
    AnchorPicker *m_anchor = nullptr;
    QLabel *m_anchorLabel = nullptr;
    QLabel *m_summary = nullptr;
};
