#pragma once

#include "bmp_image.h"

#include <cstdint>
#include <string>

struct GrayStats {
    double mean = 0.0;
    double variance = 0.0;
    std::uint8_t minimum = 0;
    std::uint8_t maximum = 0;
    double zeroRatio = 0.0;
    double fullRatio = 0.0;
};

struct DenoiseReport {
    GrayStats inputStats;
    GrayStats outputStats;
    int maxWindow = 7;
    int medianMaxWindow = 7;
    int bilateralRadius = 3;
    double bilateralSigmaSpatial = 3.0;
    double bilateralSigmaRange = 25.0; // in intensity units [0-255]
};

struct EnhancementReport {
    double inputMeanLuminance = 0.0;
    double outputMeanLuminance = 0.0;
    double lowPercentile = 0.0;
    double highPercentile = 0.0;
    double gamma = 1.0;
};

GrayStats analyzeGrayBuffer(const std::vector<std::uint8_t>& gray);
std::vector<std::uint8_t> adaptiveMedianFilter(const std::vector<std::uint8_t>& gray, int width, int height, int maxWindow);
std::vector<std::uint8_t> bilateralFilterGray(const std::vector<std::uint8_t>& gray, int width, int height, int radius, double sigmaSpatial, double sigmaRange);
BmpImage makeGrayImage(int width, int height, const std::vector<std::uint8_t>& gray);
BmpImage denoiseGrayscaleImage(const BmpImage& source, DenoiseReport* report = nullptr);
BmpImage enhanceLowLightColorImage(const BmpImage& source, EnhancementReport* report = nullptr);
std::string formatGrayStats(const GrayStats& stats, const std::string& title);