#include "editor/ImageResize.h"

#include <algorithm>
#include <cmath>

namespace ImageSize {

namespace {

// Where a part of `part` pixels starts in `whole` pixels, held at the
// anchor's `position` (0 = start, 1 = middle, 2 = end).
int placed(int start, int whole, int part, int position)
{
    return start + int(std::lround((whole - part) * std::clamp(position, 0, 2) / 2.0));
}

} // namespace

Plan plan(const QRect &image, const QRect &crop, const QSize &target, Mode mode, Anchor anchor)
{
    Plan result;
    if (image.isEmpty() || crop.isEmpty() || target.isEmpty())
        return result;
    const QSize size(std::min(target.width(), kMaxSide), std::min(target.height(), kMaxSide));

    if (mode == Mode::Scale) {
        // The largest part of the crop with the target's aspect ratio.
        // A target within a pixel of the crop's own ratio keeps the whole
        // crop: that is what linked fields give after rounding, and cutting
        // a pixel there would be a surprise.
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
        result.keep = QRect(placed(crop.left(), crop.width(), width, anchor.column),
                            placed(crop.top(), crop.height(), height, anchor.row), width, height);
        result.result = size;
    } else {
        const int width = std::min(size.width(), image.width());
        const int height = std::min(size.height(), image.height());
        // Placed in the current crop; when it is larger, it grows from
        // there and stays on the image.
        int left = placed(crop.left(), crop.width(), width, anchor.column);
        int top = placed(crop.top(), crop.height(), height, anchor.row);
        left = std::clamp(left, image.left(), image.right() + 1 - width);
        top = std::clamp(top, image.top(), image.bottom() + 1 - height);
        result.keep = QRect(left, top, width, height);
        result.result = result.keep.size();
    }
    result.cuts = !result.keep.contains(crop);
    return result;
}

} // namespace ImageSize
