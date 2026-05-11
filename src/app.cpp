#include "app.h"

#include "bmp_image.h"
#include "image_ops.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

namespace {

struct Config {
    fs::path inputDir = "image";
    fs::path outputDir = "output";
};

Config parseArguments(int argc, char* argv[]) {
    Config config;
    if (argc >= 2) {
        config.inputDir = argv[1];
    }
    if (argc >= 3) {
        config.outputDir = argv[2];
    }
    return config;
}

bool writeTextFile(const fs::path& path, const std::string& content, std::string* error) {
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        if (error) {
            *error = "failed to create report file";
        }
        return false;
    }

    output << content;
    if (!output) {
        if (error) {
            *error = "failed to write report file";
        }
        return false;
    }
    return true;
}

std::string buildDenoiseReportText(const fs::path& sourcePath, const fs::path& outputPath, const DenoiseReport& report) {
    std::string text;
    text += "Image Enhancement and Denoising Report\n";
    text += "Task: Complex noisy image denoising\n";
    text += "Source: " + sourcePath.string() + "\n";
    text += "Output: " + outputPath.string() + "\n\n";
    text += "Method: adaptive median filter, max window = 7\n\n";
    text += formatGrayStats(report.inputStats, "Input statistics");
    text += '\n';
    text += formatGrayStats(report.outputStats, "Output statistics");
    return text;
}

std::string buildEnhancementReportText(const fs::path& sourcePath, const fs::path& outputPath, const EnhancementReport& report) {
    std::string text;
    text += "Image Enhancement and Denoising Report\n";
    text += "Task: Low-light image enhancement\n";
    text += "Source: " + sourcePath.string() + "\n";
    text += "Output: " + outputPath.string() + "\n\n";
    text += "Method: percentile contrast stretch + gamma correction with luminance preservation\n";
    text += "Input mean luminance: " + std::to_string(report.inputMeanLuminance) + "\n";
    text += "Output mean luminance: " + std::to_string(report.outputMeanLuminance) + "\n";
    text += "Low percentile: " + std::to_string(report.lowPercentile) + "\n";
    text += "High percentile: " + std::to_string(report.highPercentile) + "\n";
    text += "Gamma: " + std::to_string(report.gamma) + "\n";
    return text;
}

bool processDenoise(const fs::path& inputDir, const fs::path& outputDir) {
    const fs::path inputPath = inputDir / "Lena_noisy.bmp";
    const fs::path outputPath = outputDir / "Lena_denoised.bmp";
    const fs::path reportPath = outputDir / "Lena_denoised_report.txt";

    BmpImage source;
    std::string error;
    if (!source.load(inputPath, &error)) {
        std::cerr << "Failed to load " << inputPath << ": " << error << '\n';
        return false;
    }

    DenoiseReport report;
    BmpImage result = denoiseGrayscaleImage(source, &report);
    if (!result.save(outputPath, &error)) {
        std::cerr << "Failed to save " << outputPath << ": " << error << '\n';
        return false;
    }

    if (!writeTextFile(reportPath, buildDenoiseReportText(inputPath, outputPath, report), &error)) {
        std::cerr << "Failed to save " << reportPath << ": " << error << '\n';
        return false;
    }

    std::cout << "Denoising completed: " << outputPath.string() << '\n';
    return true;
}

bool processEnhancement(const fs::path& inputDir, const fs::path& outputDir) {
    const fs::path inputPath = inputDir / "HustSportsField_dark.bmp";
    const fs::path outputPath = outputDir / "HustSportsField_enhanced.bmp";
    const fs::path reportPath = outputDir / "HustSportsField_enhanced_report.txt";

    BmpImage source;
    std::string error;
    if (!source.load(inputPath, &error)) {
        std::cerr << "Failed to load " << inputPath << ": " << error << '\n';
        return false;
    }

    EnhancementReport report;
    BmpImage result = enhanceLowLightColorImage(source, &report);
    if (!result.save(outputPath, &error)) {
        std::cerr << "Failed to save " << outputPath << ": " << error << '\n';
        return false;
    }

    if (!writeTextFile(reportPath, buildEnhancementReportText(inputPath, outputPath, report), &error)) {
        std::cerr << "Failed to save " << reportPath << ": " << error << '\n';
        return false;
    }

    std::cout << "Enhancement completed: " << outputPath.string() << '\n';
    return true;
}

int runApp(bool denoiseFirst, int argc, char* argv[]) {
    const Config config = parseArguments(argc, argv);

    std::error_code ec;
    fs::create_directories(config.outputDir, ec);
    if (ec) {
        std::cerr << "Failed to create output directory: " << ec.message() << '\n';
        return 1;
    }

    bool ok = true;
    if (denoiseFirst) {
        ok = processDenoise(config.inputDir, config.outputDir) && ok;
    } else {
        ok = processEnhancement(config.inputDir, config.outputDir) && ok;
    }

    return ok ? 0 : 1;
}

} // namespace

int runDenoiseApp(int argc, char* argv[]) {
    return runApp(true, argc, argv);
}

int runEnhanceApp(int argc, char* argv[]) {
    return runApp(false, argc, argv);
}