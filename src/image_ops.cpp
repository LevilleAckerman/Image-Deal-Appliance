#include "image_ops.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <numeric>
#include <sstream>

namespace {

constexpr double kLumaRed = 0.299;
constexpr double kLumaGreen = 0.587;
constexpr double kLumaBlue = 0.114;
constexpr double kEpsilon = 1e-6;

std::uint8_t clampToByte(double value) {
    return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(value)), 0, 255));
}

int sampleClamped(const std::vector<std::uint8_t>& gray, int width, int height, int x, int y) {
    x = std::clamp(x, 0, width - 1);
    y = std::clamp(y, 0, height - 1);
    return gray[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
}

double luminanceFromRgb(std::uint8_t blue, std::uint8_t green, std::uint8_t red) {
    return (kLumaRed * static_cast<double>(red) + kLumaGreen * static_cast<double>(green) +
            kLumaBlue * static_cast<double>(blue)) / 255.0;
}

double percentileFromHistogram(const std::array<int, 256>& histogram, double percentile, int total) {
    const int target = static_cast<int>(std::ceil(percentile * static_cast<double>(total)));
    int accumulated = 0;
    for (int value = 0; value < 256; ++value) {
        accumulated += histogram[static_cast<std::size_t>(value)];
        if (accumulated >= target) {
            return static_cast<double>(value) / 255.0;
        }
    }
    return 1.0;
}

} // namespace

GrayStats analyzeGrayBuffer(const std::vector<std::uint8_t>& gray) {
    GrayStats stats;
    if (gray.empty()) {
        return stats;
    }

    const auto [minIt, maxIt] = std::minmax_element(gray.begin(), gray.end());
    stats.minimum = *minIt;
    stats.maximum = *maxIt;

    double sum = 0.0;
    double sumSquares = 0.0;
    std::size_t zeroCount = 0;
    std::size_t fullCount = 0;

    for (std::uint8_t value : gray) {
        sum += static_cast<double>(value);
        sumSquares += static_cast<double>(value) * static_cast<double>(value);
        if (value == 0u) {
            ++zeroCount;
        }
        if (value == 255u) {
            ++fullCount;
        }
    }

    const double total = static_cast<double>(gray.size());
    stats.mean = sum / total;
    stats.variance = (sumSquares / total) - stats.mean * stats.mean;
    stats.zeroRatio = static_cast<double>(zeroCount) / total;
    stats.fullRatio = static_cast<double>(fullCount) / total;
    return stats;
}

std::vector<std::uint8_t> adaptiveMedianFilter(const std::vector<std::uint8_t>& gray, int width, int height, int maxWindow) {
    std::vector<std::uint8_t> output(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0u);
    std::vector<std::uint8_t> windowValues;
    windowValues.reserve(static_cast<std::size_t>(maxWindow) * static_cast<std::size_t>(maxWindow));

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            std::uint8_t filteredValue = static_cast<std::uint8_t>(sampleClamped(gray, width, height, x, y));
            bool assigned = false;

            for (int windowSize = 3; windowSize <= maxWindow; windowSize += 2) {
                const int radius = windowSize / 2;
                windowValues.clear();
                for (int dy = -radius; dy <= radius; ++dy) {
                    for (int dx = -radius; dx <= radius; ++dx) {
                        windowValues.push_back(static_cast<std::uint8_t>(sampleClamped(gray, width, height, x + dx, y + dy)));
                    }
                }

                const auto minMax = std::minmax_element(windowValues.begin(), windowValues.end());
                const std::uint8_t minimum = *minMax.first;
                const std::uint8_t maximum = *minMax.second;
                const std::size_t medianIndex = windowValues.size() / 2u;
                std::nth_element(windowValues.begin(), windowValues.begin() + static_cast<std::ptrdiff_t>(medianIndex), windowValues.end());
                const std::uint8_t median = windowValues[medianIndex];

                if (median > minimum && median < maximum) {
                    const std::uint8_t center = gray[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
                    if (center > minimum && center < maximum) {
                        filteredValue = center;
                    } else {
                        filteredValue = median;
                    }
                    assigned = true;
                    break;
                }
            }

            if (!assigned) {
                const int radius = maxWindow / 2;
                windowValues.clear();
                for (int dy = -radius; dy <= radius; ++dy) {
                    for (int dx = -radius; dx <= radius; ++dx) {
                        windowValues.push_back(static_cast<std::uint8_t>(sampleClamped(gray, width, height, x + dx, y + dy)));
                    }
                }
                const std::size_t medianIndex = windowValues.size() / 2u;
                std::nth_element(windowValues.begin(), windowValues.begin() + static_cast<std::ptrdiff_t>(medianIndex), windowValues.end());
                filteredValue = windowValues[medianIndex];
            }

            output[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] = filteredValue;
        }
    }

    return output;
}

std::vector<std::uint8_t> bilateralFilterGray(const std::vector<std::uint8_t>& gray, int width, int height, int radius, double sigmaSpatial, double sigmaRange) {
    const int diameter = radius * 2 + 1;
    const int w = width;
    const int h = height;
    std::vector<std::uint8_t> output(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));

    // Precompute spatial gaussian
    std::vector<double> spatial(diameter * diameter);
    const double twoSigmaSpatial2 = 2.0 * sigmaSpatial * sigmaSpatial;
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const int idx = (dy + radius) * diameter + (dx + radius);
            spatial[idx] = std::exp(-(dx * dx + dy * dy) / twoSigmaSpatial2);
        }
    }

    const double twoSigmaRange2 = 2.0 * sigmaRange * sigmaRange;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double norm = 0.0;
            double acc = 0.0;
            const int centerVal = gray[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)];

            for (int dy = -radius; dy <= radius; ++dy) {
                int sy = std::clamp(y + dy, 0, h - 1);
                for (int dx = -radius; dx <= radius; ++dx) {
                    int sx = std::clamp(x + dx, 0, w - 1);
                    const int sample = gray[static_cast<std::size_t>(sy) * static_cast<std::size_t>(w) + static_cast<std::size_t>(sx)];
                    const int idx = (dy + radius) * diameter + (dx + radius);
                    const double gs = spatial[idx];
                    const double gr = std::exp(-((sample - centerVal) * (sample - centerVal)) / twoSigmaRange2);
                    const double weight = gs * gr;
                    acc += weight * static_cast<double>(sample);
                    norm += weight;
                }
            }

            const double value = (norm > 0.0) ? (acc / norm) : static_cast<double>(centerVal);
            output[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)] = clampToByte(value);
        }
    }

    return output;
}

BmpImage makeGrayImage(int width, int height, const std::vector<std::uint8_t>& gray) {
    BmpImage image;
    image.width = width;
    image.height = height;
    image.bitCount = 8;
    image.pixels = gray;
    image.palette.resize(256u * 4u);
    for (std::size_t value = 0; value < 256u; ++value) {
        image.palette[value * 4u + 0u] = static_cast<std::uint8_t>(value);
        image.palette[value * 4u + 1u] = static_cast<std::uint8_t>(value);
        image.palette[value * 4u + 2u] = static_cast<std::uint8_t>(value);
        image.palette[value * 4u + 3u] = 0u;
    }
    return image;
}

BmpImage denoiseGrayscaleImage(const BmpImage& source, DenoiseReport* report) {
    const std::vector<std::uint8_t> inputGray = source.grayBuffer();

    // Stage 1: adaptive median filter
    const int medianMax = report ? report->medianMaxWindow : 7;
    const std::vector<std::uint8_t> medianFiltered = adaptiveMedianFilter(inputGray, source.width, source.height, medianMax);

    // Stage 2: bilateral filter to smooth residual noise while preserving edges
    const int bilateralRadius = report ? report->bilateralRadius : 3;
    const double sigmaSpatial = report ? report->bilateralSigmaSpatial : 3.0;
    const double sigmaRange = report ? report->bilateralSigmaRange : 25.0;
    const std::vector<std::uint8_t> bilateralFiltered = bilateralFilterGray(medianFiltered, source.width, source.height, bilateralRadius, sigmaSpatial, sigmaRange);

    if (report) {
        report->inputStats = analyzeGrayBuffer(inputGray);
        report->outputStats = analyzeGrayBuffer(bilateralFiltered);
        report->maxWindow = medianMax;
    }

    return makeGrayImage(source.width, source.height, bilateralFiltered);
}

BmpImage enhanceLowLightColorImage(const BmpImage& source, EnhancementReport* report) {
    if (!source.isColor24()) {
        return source;
    }

    const std::size_t pixelCount = static_cast<std::size_t>(source.width) * static_cast<std::size_t>(source.height);
    std::array<int, 256> histogram{};

    double sumLuminance = 0.0;
    for (std::size_t index = 0; index < pixelCount; ++index) {
        const std::size_t base = index * 3u;
        const std::uint8_t blue = source.pixels[base + 0u];
        const std::uint8_t green = source.pixels[base + 1u];
        const std::uint8_t red = source.pixels[base + 2u];
        const double luminance = luminanceFromRgb(blue, green, red);
        const std::uint8_t value = clampToByte(luminance * 255.0);
        histogram[value] += 1;
        sumLuminance += luminance;
    }

    const double meanLuminance = sumLuminance / static_cast<double>(pixelCount);
    const double lowPercentile = percentileFromHistogram(histogram, 0.01, static_cast<int>(pixelCount));
    const double highPercentile = percentileFromHistogram(histogram, 0.99, static_cast<int>(pixelCount));
    const double gamma = std::clamp(std::log(0.5) / std::log(std::max(meanLuminance, kEpsilon)), 0.45, 0.90);

    BmpImage output;
    output.width = source.width;
    output.height = source.height;
    output.bitCount = 24;
    output.pixels.resize(source.pixels.size());

    const double denominator = std::max(highPercentile - lowPercentile, 1.0 / 255.0);
    double outputSumLuminance = 0.0;

    for (std::size_t index = 0; index < pixelCount; ++index) {
        const std::size_t base = index * 3u;
        const double blue = static_cast<double>(source.pixels[base + 0u]) / 255.0;
        const double green = static_cast<double>(source.pixels[base + 1u]) / 255.0;
        const double red = static_cast<double>(source.pixels[base + 2u]) / 255.0;
        const double originalLuminance = luminanceFromRgb(source.pixels[base + 0u], source.pixels[base + 1u], source.pixels[base + 2u]);

        double normalized = (originalLuminance - lowPercentile) / denominator;
        normalized = std::clamp(normalized, 0.0, 1.0);
        double enhancedLuminance = std::pow(normalized, gamma);
        enhancedLuminance = std::clamp(enhancedLuminance, 0.0, 1.0);

        const double scale = originalLuminance > kEpsilon ? enhancedLuminance / originalLuminance : 0.0;
        const double newBlue = std::clamp(blue * scale, 0.0, 1.0);
        const double newGreen = std::clamp(green * scale, 0.0, 1.0);
        const double newRed = std::clamp(red * scale, 0.0, 1.0);

        output.pixels[base + 0u] = clampToByte(newBlue * 255.0);
        output.pixels[base + 1u] = clampToByte(newGreen * 255.0);
        output.pixels[base + 2u] = clampToByte(newRed * 255.0);
        outputSumLuminance += luminanceFromRgb(output.pixels[base + 0u], output.pixels[base + 1u], output.pixels[base + 2u]);
    }

    if (report) {
        report->inputMeanLuminance = meanLuminance;
        report->outputMeanLuminance = outputSumLuminance / static_cast<double>(pixelCount);
        report->lowPercentile = lowPercentile;
        report->highPercentile = highPercentile;
        report->gamma = gamma;
    }

    return output;
}

std::string formatGrayStats(const GrayStats& stats, const std::string& title) {
    std::ostringstream stream;
    stream << title << '\n';
    stream << "  mean: " << stats.mean << '\n';
    stream << "  variance: " << stats.variance << '\n';
    stream << "  min: " << static_cast<int>(stats.minimum) << '\n';
    stream << "  max: " << static_cast<int>(stats.maximum) << '\n';
    stream << "  zero ratio: " << stats.zeroRatio << '\n';
    stream << "  full ratio: " << stats.fullRatio << '\n';
    return stream.str();
}