#include "bmp_image.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>

namespace {

constexpr std::uint16_t kBmpMagic = 0x4D42;
constexpr std::uint32_t kInfoHeaderSize = 40;
constexpr std::uint32_t kCompressionRgb = 0;

template <typename T>
bool readLittle(std::istream& stream, T& value) {
    stream.read(reinterpret_cast<char*>(&value), sizeof(T));
    return static_cast<bool>(stream);
}

template <typename T>
bool writeLittle(std::ostream& stream, const T& value) {
    stream.write(reinterpret_cast<const char*>(&value), sizeof(T));
    return static_cast<bool>(stream);
}

std::size_t paddedRowBytes(std::size_t rawBytes) {
    return (rawBytes + 3u) & ~std::size_t(3u);
}

std::uint8_t clampToByte(int value) {
    return static_cast<std::uint8_t>(std::clamp(value, 0, 255));
}

} // namespace

bool BmpImage::load(const std::filesystem::path& path, std::string* error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        if (error) {
            *error = "failed to open input file";
        }
        return false;
    }

    std::uint16_t fileType = 0;
    std::uint32_t fileSize = 0;
    std::uint16_t reserved1 = 0;
    std::uint16_t reserved2 = 0;
    std::uint32_t pixelOffset = 0;
    std::uint32_t infoHeaderSize = 0;
    std::int32_t rawWidth = 0;
    std::int32_t rawHeight = 0;
    std::uint16_t planes = 0;
    std::uint16_t bitsPerPixel = 0;
    std::uint32_t compression = 0;
    std::uint32_t imageSize = 0;
    std::int32_t xPixelsPerMeter = 0;
    std::int32_t yPixelsPerMeter = 0;
    std::uint32_t colorsUsed = 0;
    std::uint32_t colorsImportant = 0;

    if (!readLittle(input, fileType) || !readLittle(input, fileSize) || !readLittle(input, reserved1) ||
        !readLittle(input, reserved2) || !readLittle(input, pixelOffset) || !readLittle(input, infoHeaderSize) ||
        !readLittle(input, rawWidth) || !readLittle(input, rawHeight) || !readLittle(input, planes) ||
        !readLittle(input, bitsPerPixel) || !readLittle(input, compression) || !readLittle(input, imageSize) ||
        !readLittle(input, xPixelsPerMeter) || !readLittle(input, yPixelsPerMeter) || !readLittle(input, colorsUsed) ||
        !readLittle(input, colorsImportant)) {
        if (error) {
            *error = "failed to read BMP header";
        }
        return false;
    }

    if (fileType != kBmpMagic || infoHeaderSize != kInfoHeaderSize || planes != 1u || compression != kCompressionRgb) {
        if (error) {
            *error = "unsupported BMP format";
        }
        return false;
    }

    if (bitsPerPixel != 8u && bitsPerPixel != 24u) {
        if (error) {
            *error = "only 8-bit and 24-bit BMP images are supported";
        }
        return false;
    }

    const bool topDown = rawHeight < 0;
    const std::uint32_t widthValue = static_cast<std::uint32_t>(std::abs(rawWidth));
    const std::uint32_t heightValue = static_cast<std::uint32_t>(std::abs(rawHeight));
    if (widthValue == 0u || heightValue == 0u) {
        if (error) {
            *error = "BMP dimensions are invalid";
        }
        return false;
    }

    width = static_cast<int>(widthValue);
    height = static_cast<int>(heightValue);
    bitCount = static_cast<int>(bitsPerPixel);
    pixels.clear();
    palette.clear();

    const std::uint32_t paletteEntries = bitsPerPixel == 8u ? (colorsUsed == 0u ? 256u : colorsUsed) : 0u;
    if (paletteEntries > 0u) {
        palette.resize(static_cast<std::size_t>(paletteEntries) * 4u);
        input.read(reinterpret_cast<char*>(palette.data()), static_cast<std::streamsize>(palette.size()));
        if (!input) {
            if (error) {
                *error = "failed to read BMP palette";
            }
            return false;
        }
    }

    input.seekg(static_cast<std::streamoff>(pixelOffset), std::ios::beg);
    if (!input) {
        if (error) {
            *error = "failed to seek to BMP pixel data";
        }
        return false;
    }

    const std::size_t bytesPerPixel = static_cast<std::size_t>(bitsPerPixel / 8u);
    const std::size_t rawRowBytes = static_cast<std::size_t>(width) * bytesPerPixel;
    const std::size_t fileRowBytes = paddedRowBytes(rawRowBytes);
    pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * bytesPerPixel);

    std::vector<std::uint8_t> row(fileRowBytes);
    for (int y = 0; y < height; ++y) {
        input.read(reinterpret_cast<char*>(row.data()), static_cast<std::streamsize>(fileRowBytes));
        if (!input) {
            if (error) {
                *error = "failed to read BMP pixel data";
            }
            return false;
        }

        const int targetY = topDown ? y : (height - 1 - y);
        std::uint8_t* destination = pixels.data() + static_cast<std::size_t>(targetY) * rawRowBytes;
        std::copy(row.begin(), row.begin() + static_cast<std::ptrdiff_t>(rawRowBytes), destination);
    }

    return true;
}

bool BmpImage::save(const std::filesystem::path& path, std::string* error) const {
    if (!valid()) {
        if (error) {
            *error = "image data is invalid";
        }
        return false;
    }

    const std::size_t bytesPerPixel = static_cast<std::size_t>(bitCount / 8);
    const std::size_t rawRowBytes = static_cast<std::size_t>(width) * bytesPerPixel;
    const std::size_t fileRowBytes = paddedRowBytes(rawRowBytes);
    const std::uint32_t paletteEntries = bitCount == 8 ? 256u : 0u;
    const std::uint32_t paletteBytes = paletteEntries * 4u;
    const std::uint32_t pixelOffset = 14u + kInfoHeaderSize + paletteBytes;
    const std::uint32_t pixelBytes = static_cast<std::uint32_t>(fileRowBytes * static_cast<std::size_t>(height));
    const std::uint32_t fileSize = pixelOffset + pixelBytes;

    std::ofstream output(path, std::ios::binary);
    if (!output) {
        if (error) {
            *error = "failed to create output file";
        }
        return false;
    }

    const std::uint16_t fileType = kBmpMagic;
    const std::uint16_t reserved1 = 0;
    const std::uint16_t reserved2 = 0;
    const std::uint32_t infoHeaderSize = kInfoHeaderSize;
    const std::int32_t headerWidth = width;
    const std::int32_t headerHeight = height;
    const std::uint16_t planes = 1u;
    const std::uint16_t bitsPerPixel = static_cast<std::uint16_t>(bitCount);
    const std::uint32_t compression = kCompressionRgb;
    const std::uint32_t imageSize = pixelBytes;
    const std::int32_t xPixelsPerMeter = 0;
    const std::int32_t yPixelsPerMeter = 0;
    const std::uint32_t colorsUsed = paletteEntries;
    const std::uint32_t colorsImportant = paletteEntries;

    if (!writeLittle(output, fileType) || !writeLittle(output, fileSize) || !writeLittle(output, reserved1) ||
        !writeLittle(output, reserved2) || !writeLittle(output, pixelOffset) || !writeLittle(output, infoHeaderSize) ||
        !writeLittle(output, headerWidth) || !writeLittle(output, headerHeight) || !writeLittle(output, planes) ||
        !writeLittle(output, bitsPerPixel) || !writeLittle(output, compression) || !writeLittle(output, imageSize) ||
        !writeLittle(output, xPixelsPerMeter) || !writeLittle(output, yPixelsPerMeter) || !writeLittle(output, colorsUsed) ||
        !writeLittle(output, colorsImportant)) {
        if (error) {
            *error = "failed to write BMP header";
        }
        return false;
    }

    if (bitCount == 8) {
        std::vector<std::uint8_t> generatedPalette;
        if (palette.empty()) {
            generatedPalette.resize(256u * 4u);
            for (std::size_t i = 0; i < 256u; ++i) {
                generatedPalette[i * 4u + 0u] = static_cast<std::uint8_t>(i);
                generatedPalette[i * 4u + 1u] = static_cast<std::uint8_t>(i);
                generatedPalette[i * 4u + 2u] = static_cast<std::uint8_t>(i);
                generatedPalette[i * 4u + 3u] = 0u;
            }
            output.write(reinterpret_cast<const char*>(generatedPalette.data()),
                         static_cast<std::streamsize>(generatedPalette.size()));
        } else {
            output.write(reinterpret_cast<const char*>(palette.data()),
                         static_cast<std::streamsize>(palette.size()));
        }
    }

    std::vector<std::uint8_t> padding(fileRowBytes - rawRowBytes, 0u);
    for (int y = height - 1; y >= 0; --y) {
        const std::uint8_t* source = pixels.data() + static_cast<std::size_t>(y) * rawRowBytes;
        output.write(reinterpret_cast<const char*>(source), static_cast<std::streamsize>(rawRowBytes));
        if (!padding.empty()) {
            output.write(reinterpret_cast<const char*>(padding.data()), static_cast<std::streamsize>(padding.size()));
        }
        if (!output) {
            if (error) {
                *error = "failed to write BMP pixel data";
            }
            return false;
        }
    }

    return true;
}

std::vector<std::uint8_t> BmpImage::grayBuffer() const {
    if (bitCount == 8) {
        return pixels;
    }

    std::vector<std::uint8_t> gray(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::size_t index = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 3u;
            const std::uint8_t blue = pixels[index + 0u];
            const std::uint8_t green = pixels[index + 1u];
            const std::uint8_t red = pixels[index + 2u];
            const int luminance = static_cast<int>(0.114 * blue + 0.587 * green + 0.299 * red + 0.5);
            gray[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] = clampToByte(luminance);
        }
    }

    return gray;
}