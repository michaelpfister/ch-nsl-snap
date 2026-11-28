#pragma once

#include "imaging/Resample.h"

#include <QRect>
#include <QSize>

// Image size (F-13, D-050): the result is the crop (F-12) scaled by a
// factor per axis. Like the crop it is a setting of the document, not a
// change of the pixels (D-012): annotations keep their image coordinates
// and stay editable, undo is cheap, and the export scales at the end.
struct ImageResize
{
    double scaleX = 1.0;
    double scaleY = 1.0;
    Resample::Method method = Resample::Method::Bicubic;

    bool isScaled() const { return scaleX != 1.0 || scaleY != 1.0; }
    // The size of the result for a crop of `crop` image pixels.
    QSize resultSize(const QSize &crop) const;

    bool operator==(const ImageResize &) const = default;
};

namespace ImageSize {

// The largest result side; larger images take too much memory to scale.
constexpr int kMaxSide = 12000;

// What the dialog's fields do (F-13): "Skalieren" computes the pixels anew
// for the target size; "Zuschneiden" keeps the scale and cuts the image to
// the target size. In both, the anchor decides which part stays when
// something is cut off.
enum class Mode { Scale, Cut };

// Where the image is held when it is cut: column and row, 0 to 2
// (0, 0 = top left; 1, 1 = middle).
struct Anchor
{
    int column = 1;
    int row = 1;
};

struct Plan
{
    QRect crop;          // the new crop in image pixels
    ImageResize resize;  // the new scale
    QSize result;        // the size of the result
    bool cuts = false;   // part of the current result is cut off
};

// The crop and scale that turn the current result (`crop` of `image`,
// scaled by `current`) into `target` pixels.
// Scale: the result fills the target; if the aspect ratio differs, the
//   rest is cut off at the anchor (no stretching, no margin, D-004).
// Cut: the scale stays; the crop gets the target size (at most the whole
//   image), placed in the current crop at the anchor.
Plan plan(const QRect &image, const QRect &crop, const ImageResize &current, const QSize &target,
          Mode mode, Anchor anchor, Resample::Method method);

} // namespace ImageSize
