#include "bmp.hpp"

#include <cstdint>
#include <fstream>
#include <vector>

namespace panel {
namespace {

void putU16(std::vector<std::uint8_t>& out, std::size_t offset, std::uint16_t value) {
    out[offset] = static_cast<std::uint8_t>(value & 0xFFU);
    out[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
}

void putU32(std::vector<std::uint8_t>& out, std::size_t offset, std::uint32_t value) {
    out[offset] = static_cast<std::uint8_t>(value & 0xFFU);
    out[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    out[offset + 2U] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    out[offset + 3U] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
}

}  // namespace

bool writeBmp(const Canvas& canvas, const std::string& path, std::string& error) {
    constexpr std::uint32_t headerSize = 14U + 40U;
    const int width = canvas.width();
    const int height = canvas.height();
    const std::uint32_t rowStride =
        (static_cast<std::uint32_t>(width) * 3U + 3U) & ~3U;
    const std::uint32_t imageSize = rowStride * static_cast<std::uint32_t>(height);
    const std::uint32_t fileSize = headerSize + imageSize;

    std::vector<std::uint8_t> bytes(fileSize, 0U);

    bytes[0] = 'B';
    bytes[1] = 'M';
    putU32(bytes, 2U, fileSize);
    putU32(bytes, 10U, headerSize);

    putU32(bytes, 14U, 40U);
    putU32(bytes, 18U, static_cast<std::uint32_t>(width));
    putU32(bytes, 22U, static_cast<std::uint32_t>(height));
    putU16(bytes, 26U, 1U);
    putU16(bytes, 28U, 24U);
    putU32(bytes, 34U, imageSize);
    putU32(bytes, 38U, 2835U);
    putU32(bytes, 42U, 2835U);

    const auto pixels = canvas.pixels();
    for (int y = 0; y < height; ++y) {
        const std::size_t sourceRow =
            static_cast<std::size_t>(height - 1 - y) * static_cast<std::size_t>(width) * 3U;
        const std::size_t targetRow = headerSize + static_cast<std::size_t>(y) * rowStride;
        for (int x = 0; x < width; ++x) {
            const std::size_t src = sourceRow + static_cast<std::size_t>(x) * 3U;
            const std::size_t dst = targetRow + static_cast<std::size_t>(x) * 3U;
            bytes[dst] = pixels[src + 2U];
            bytes[dst + 1U] = pixels[src + 1U];
            bytes[dst + 2U] = pixels[src];
        }
    }

    std::ofstream stream(path, std::ios::binary);
    if (!stream) {
        error = "could not open output file: " + path;
        return false;
    }
    stream.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
    if (!stream) {
        error = "could not write output file: " + path;
        return false;
    }
    return true;
}

}  // namespace panel
