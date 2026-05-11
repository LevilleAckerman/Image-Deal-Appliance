#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

class BmpImage {
public:
    int width = 0;
    int height = 0;
    int bitCount = 0;
    std::vector<std::uint8_t> pixels;
    std::vector<std::uint8_t> palette;

    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;

    bool isGray8() const { return bitCount == 8; }
    bool isColor24() const { return bitCount == 24; }
    int bytesPerPixel() const { return bitCount == 24 ? 3 : 1; }
    std::size_t rowBytes() const { return static_cast<std::size_t>(width) * bytesPerPixel(); }
    bool valid() const { return width > 0 && height > 0 && (bitCount == 8 || bitCount == 24) && !pixels.empty(); }

    std::vector<std::uint8_t> grayBuffer() const;
};