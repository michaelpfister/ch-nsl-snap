#pragma once

#include <QRect>
#include <QSize>

// Image size (F-13, D-050): what the dialog's fields turn into. The result
// is always the current crop; "Skalieren" then computes the pixels anew
// (ResizeImageCommand), "Zuschneiden" only crops (SetCropCommand).
namespace ImageSize {

// The largest result side; larger images take too much memory to scale.
constexpr int kMaxSide = 12000;

// "Skalieren" computes the pixels anew for the target size; "Zuschneiden"
// cuts the image to the target size. In both, the anchor decides which
// part stays when something is cut off.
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
    QRect keep;        // the part of the image that is kept, in image pixels
    QSize result;      // the size of the result
    bool cuts = false; // part of the current result is cut off
    // Scale: `keep` is resampled to `result`. Cut: `keep` is the new crop.
    bool scales() const { return keep.size() != result; }
};

// What turns the current result (`crop` of `image`) into `target` pixels.
// Scale: the result fills the target; if the aspect ratio differs, the
//   rest is cut off at the anchor (no stretching, no margin, D-004).
// Cut: the target size (at most the whole image), placed in the current
//   crop at the anchor; it can also grow back into the image.
Plan plan(const QRect &image, const QRect &crop, const QSize &target, Mode mode, Anchor anchor);

} // namespace ImageSize
