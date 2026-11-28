#include "imaging/Resample.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace {

// --- Filter kernels ------------------------------------------------------

double triangle(double x)
{
    x = std::abs(x);
    return x < 1.0 ? 1.0 - x : 0.0;
}

// Catmull-Rom (a = -0.5): sharp without much overshoot.
double cubic(double x)
{
    constexpr double a = -0.5;
    x = std::abs(x);
    if (x < 1.0)
        return ((a + 2.0) * x - (a + 3.0)) * x * x + 1.0;
    if (x < 2.0)
        return (((x - 5.0) * x + 8.0) * x - 4.0) * a;
    return 0.0;
}

double sinc(double x)
{
    if (x == 0.0)
        return 1.0;
    x *= std::numbers::pi;
    return std::sin(x) / x;
}

double lanczos3(double x)
{
    return std::abs(x) < 3.0 ? sinc(x) * sinc(x / 3.0) : 0.0;
}

struct Kernel
{
    double (*function)(double);
    double support; // the kernel is 0 outside [-support, support]
};

Kernel kernelFor(Resample::Method method)
{
    switch (method) {
    case Resample::Method::Bilinear: return {triangle, 1.0};
    case Resample::Method::Lanczos3: return {lanczos3, 3.0};
    default: return {cubic, 2.0};
    }
}

// The source pixels that make up one destination pixel, with their
// weights. Weights are fixed point (14 bits), so the inner loops stay in
// integers; they add up to exactly 1 << 14.
constexpr int kShift = 14;
constexpr int kOne = 1 << kShift;

struct Contribution
{
    int first = 0; // first source index
    std::vector<int> weights;
};

std::vector<Contribution> contributions(int sourceSize, int targetSize, const Kernel &kernel)
{
    const double scale = double(targetSize) / sourceSize;
    // When shrinking, the kernel is stretched over several source pixels,
    // so each of them counts (otherwise this is plain sampling and aliases).
    const double filterScale = std::max(1.0, 1.0 / scale);
    const double support = kernel.support * filterScale;

    std::vector<Contribution> result(targetSize);
    std::vector<double> weights;
    for (int i = 0; i < targetSize; ++i) {
        // Centre of the target pixel in source coordinates.
        const double centre = (i + 0.5) / scale;
        const int first = std::max(0, int(std::floor(centre - support)));
        const int last = std::min(sourceSize - 1, int(std::ceil(centre + support)));
        weights.clear();
        double sum = 0.0;
        for (int s = first; s <= last; ++s) {
            const double w = kernel.function((s + 0.5 - centre) / filterScale);
            weights.push_back(w);
            sum += w;
        }
        Contribution &c = result[i];
        c.first = first;
        c.weights.resize(weights.size());
        // Normalise; the rounding error goes to the largest weight.
        int total = 0;
        size_t largest = 0;
        for (size_t k = 0; k < weights.size(); ++k) {
            c.weights[k] = sum != 0.0 ? int(std::lround(weights[k] / sum * kOne)) : 0;
            total += c.weights[k];
            if (c.weights[k] > c.weights[largest])
                largest = k;
        }
        if (!c.weights.empty())
            c.weights[largest] += kOne - total;
    }
    return result;
}

// A sum of weighted channels back to 0..max, rounded. Colours of
// premultiplied pixels must not exceed their alpha (the sharp kernels
// overshoot at hard edges), so colours are clamped to the alpha.
inline int toChannel(qint64 value, int max)
{
    return int(std::clamp<qint64>((value + kOne / 2) >> kShift, 0, max));
}

inline QRgb toPixel(qint64 a, qint64 r, qint64 g, qint64 b)
{
    const int alpha = toChannel(a, 255);
    return qRgba(toChannel(r, alpha), toChannel(g, alpha), toChannel(b, alpha), alpha);
}

// The loops below use raw pointers instead of indexing the vectors: in
// debug builds (MSVC checks every index) that is several times faster.

QImage resizeHorizontally(const QImage &source, int width, const Kernel &kernel)
{
    QImage target(width, source.height(), QImage::Format_ARGB32_Premultiplied);
    const std::vector<Contribution> plan = contributions(source.width(), width, kernel);
    const Contribution *contributions = plan.data();
    for (int y = 0; y < source.height(); ++y) {
        const auto *in = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        auto *out = reinterpret_cast<QRgb *>(target.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const Contribution &c = contributions[x];
            const QRgb *pixel = in + c.first;
            const int *weight = c.weights.data();
            const int count = int(c.weights.size());
            qint64 a = 0, r = 0, g = 0, b = 0;
            for (int k = 0; k < count; ++k) {
                const QRgb p = pixel[k];
                const int w = weight[k];
                a += qAlpha(p) * w;
                r += qRed(p) * w;
                g += qGreen(p) * w;
                b += qBlue(p) * w;
            }
            out[x] = toPixel(a, r, g, b);
        }
    }
    return target;
}

QImage resizeVertically(const QImage &source, int height, const Kernel &kernel)
{
    // Row by row: each source row of an output row is added to running
    // sums for the whole width, so the memory is read in order.
    const int width = source.width();
    QImage target(width, height, QImage::Format_ARGB32_Premultiplied);
    const std::vector<Contribution> plan = contributions(source.height(), height, kernel);
    std::vector<qint64> sums(size_t(width) * 4);
    qint64 *sum = sums.data();
    for (int y = 0; y < height; ++y) {
        const Contribution &c = plan[size_t(y)];
        std::fill(sums.begin(), sums.end(), 0);
        for (size_t k = 0; k < c.weights.size(); ++k) {
            const int w = c.weights[k];
            const auto *in = reinterpret_cast<const QRgb *>(source.constScanLine(c.first + int(k)));
            for (int x = 0; x < width; ++x) {
                const QRgb p = in[x];
                qint64 *s = sum + 4 * x;
                s[0] += qAlpha(p) * w;
                s[1] += qRed(p) * w;
                s[2] += qGreen(p) * w;
                s[3] += qBlue(p) * w;
            }
        }
        auto *out = reinterpret_cast<QRgb *>(target.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const qint64 *s = sum + 4 * x;
            out[x] = toPixel(s[0], s[1], s[2], s[3]);
        }
    }
    return target;
}

} // namespace

namespace Resample {

QImage scaled(const QImage &image, const QSize &size, Method method)
{
    if (image.isNull() || size.isEmpty())
        return {};
    QImage source = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (size == source.size())
        return source;
    if (method == Method::Nearest)
        return source.scaled(size, Qt::IgnoreAspectRatio, Qt::FastTransformation);

    // Separable: first the width, then the height, each in one pass. The
    // smaller intermediate comes first, which saves time when shrinking.
    const Kernel kernel = kernelFor(method);
    if (size.width() <= source.width()) {
        source = resizeHorizontally(source, size.width(), kernel);
        return resizeVertically(source, size.height(), kernel);
    }
    source = resizeVertically(source, size.height(), kernel);
    return resizeHorizontally(source, size.width(), kernel);
}

} // namespace Resample
