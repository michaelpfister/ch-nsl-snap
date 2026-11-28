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

// Adds up the weighted pixels and stores the result, clamped. Colours of
// premultiplied pixels must not exceed their alpha (the sharp kernels
// overshoot at hard edges).
inline QRgb combine(const QRgb *const *pixels, const std::vector<int> &weights)
{
    long long a = 0, r = 0, g = 0, b = 0;
    for (size_t k = 0; k < weights.size(); ++k) {
        const QRgb p = *pixels[k];
        const int w = weights[k];
        a += qAlpha(p) * w;
        r += qRed(p) * w;
        g += qGreen(p) * w;
        b += qBlue(p) * w;
    }
    const auto channel = [](long long value, int max) {
        return int(std::clamp<long long>((value + kOne / 2) >> kShift, 0, max));
    };
    const int alpha = channel(a, 255);
    return qRgba(channel(r, alpha), channel(g, alpha), channel(b, alpha), alpha);
}

QImage resizeHorizontally(const QImage &source, int width, const Kernel &kernel)
{
    QImage target(width, source.height(), QImage::Format_ARGB32_Premultiplied);
    const std::vector<Contribution> plan = contributions(source.width(), width, kernel);
    std::vector<const QRgb *> pixels;
    for (int y = 0; y < source.height(); ++y) {
        const auto *in = reinterpret_cast<const QRgb *>(source.constScanLine(y));
        auto *out = reinterpret_cast<QRgb *>(target.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const Contribution &c = plan[x];
            pixels.resize(c.weights.size());
            for (size_t k = 0; k < c.weights.size(); ++k)
                pixels[k] = in + c.first + k;
            out[x] = combine(pixels.data(), c.weights);
        }
    }
    return target;
}

QImage resizeVertically(const QImage &source, int height, const Kernel &kernel)
{
    QImage target(source.width(), height, QImage::Format_ARGB32_Premultiplied);
    const std::vector<Contribution> plan = contributions(source.height(), height, kernel);
    std::vector<const QRgb *> pixels;
    for (int y = 0; y < height; ++y) {
        const Contribution &c = plan[y];
        auto *out = reinterpret_cast<QRgb *>(target.scanLine(y));
        pixels.resize(c.weights.size());
        for (int x = 0; x < source.width(); ++x) {
            for (size_t k = 0; k < c.weights.size(); ++k)
                pixels[k] = reinterpret_cast<const QRgb *>(source.constScanLine(c.first + int(k))) + x;
            out[x] = combine(pixels.data(), c.weights);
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
