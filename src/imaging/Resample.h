#pragma once

#include <QImage>
#include <QSize>

namespace Resample {

// How the pixels of a resized image are computed (F-13), as in image
// editors. The filters work on premultiplied colours, so transparent window
// corners get no dark or light fringe.
enum class Method {
    Nearest,  // copies pixels: crisp, blocky; for whole-number factors
    Bilinear, // soft
    Bicubic,  // sharper than bilinear; the default
    Lanczos3, // sharpest, may show faint halos at hard edges
};

// `image` resized to exactly `size` (the aspect ratio is not kept). When
// shrinking, every source pixel counts (the filter widens), so thin lines
// and text do not flicker or vanish. Returns ARGB32_Premultiplied.
QImage scaled(const QImage &image, const QSize &size, Method method);

} // namespace Resample
