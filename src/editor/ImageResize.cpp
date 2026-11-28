#include "editor/ImageResize.h"

#include <algorithm>
#include <cmath>

QSize ImageResize::resultSize(const QSize &crop) const
{
    if (crop.isEmpty())
        return {};
    return QSize(std::max(1, int(std::lround(crop.width() * scaleX))),
                 std::max(1, int(std::lround(crop.height() * scaleY))));
}

namespace ImageSize {

namespace {

// Where a part of `part` pixels starts in `whole` pixels, held at the
// anchor's `position` (0 = start, 1 = middle, 2 = end).
int placed(int start, int whole, int part, int position)
{
    return start + int(std::lround((whole - part) * std::clamp(position, 0, 2) / 2.0));
}

} // namespace

Plan plan(const QRect &image, const QRect &crop, const ImageResize &current, const QSize &target,
          Mode mode, Anchor anchor, Resample::Method method)
{
    Plan result;
    if (image.isEmpty() || crop.isEmpty() || target.isEmpty())
        return result;
    const QSize size(std::min(target.width(), kMaxSide), std::min(target.height(), kMaxSide));

    if (mode == Mode::Scale) {
        // The largest part of the crop with the target's aspect ratio.
        // A target within a pixel of the crop's own ratio keeps the whole
        // crop: that is what linked fields give after rounding, and cutting
        // a pixel there would be a surprise. Each axis gets its own factor.
        int width = crop.width();
        int height = crop.height();
        const auto near = [](double value, int wanted) { return std::abs(value - wanted) <= 1.0; };
        const bool keepsRatio = near(double(crop.height()) * size.width() / crop.width(), size.height())
                                || near(double(crop.width()) * size.height() / crop.height(), size.width());
        if (!keepsRatio) {
            if (qint64(crop.width()) * size.height() > qint64(crop.height()) * size.width())
                width = std::clamp(int(std::lround(double(crop.height()) * size.width() / size.height())), 1, crop.width());
            else
                height = std::clamp(int(std::lround(double(crop.width()) * size.height() / size.width())), 1, crop.height());
        }
        result.crop = QRect(placed(crop.left(), crop.width(), width, anchor.column),
                            placed(crop.top(), crop.height(), height, anchor.row), width, height);
        result.resize.scaleX = double(size.width()) / width;
        result.resize.scaleY = double(size.height()) / height;
        result.resize.method = method;
    } else {
        // The target in image pixels, at the current scale.
        result.resize = current;
        const int width = std::clamp(int(std::lround(size.width() / current.scaleX)), 1, image.width());
        const int height = std::clamp(int(std::lround(size.height() / current.scaleY)), 1, image.height());
        // Placed in the current crop; when it is larger, it grows from
        // there and stays on the image.
        int left = placed(crop.left(), crop.width(), width, anchor.column);
        int top = placed(crop.top(), crop.height(), height, anchor.row);
        left = std::clamp(left, image.left(), image.right() + 1 - width);
        top = std::clamp(top, image.top(), image.bottom() + 1 - height);
        result.crop = QRect(left, top, width, height);
    }
    // Snap factors of practically 1 to exactly 1, so "Originalgrösse"
    // gives the unscaled image.
    if (std::abs(result.resize.scaleX - 1.0) < 1e-9)
        result.resize.scaleX = 1.0;
    if (std::abs(result.resize.scaleY - 1.0) < 1e-9)
        result.resize.scaleY = 1.0;
    result.result = result.resize.resultSize(result.crop.size());
    result.cuts = !result.crop.contains(crop);
    return result;
}

} // namespace ImageSize
