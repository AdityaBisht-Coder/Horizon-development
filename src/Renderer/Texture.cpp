#include "horizon/Renderer/Texture.hpp"

#include <glad/gl.h>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_HDR
#include "stb_image.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>

namespace horizon
{
    namespace
    {
        std::string lowerExt(const std::string& path)
        {
            std::string ext = std::filesystem::path(path).extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            return ext;
        }

        std::uint16_t rdU16(const std::uint8_t* p)
        {
            return static_cast<std::uint16_t>(p[0]) |
                   static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8);
        }

        std::uint32_t rdU32(const std::uint8_t* p)
        {
            return static_cast<std::uint32_t>(p[0]) |
                   (static_cast<std::uint32_t>(p[1]) << 8) |
                   (static_cast<std::uint32_t>(p[2]) << 16) |
                   (static_cast<std::uint32_t>(p[3]) << 24);
        }

        std::int32_t rdI32(const std::uint8_t* p)
        {
            return static_cast<std::int32_t>(rdU32(p));
        }

        constexpr int kMaxTextureDim = 8192;
        constexpr std::uint64_t kMaxDecodedBytes = 128ull * 1024ull * 1024ull;

        bool validateDimensions(int w, int h, std::string* err)
        {
            if (w <= 0 || h <= 0 || w > kMaxTextureDim || h > kMaxTextureDim)
            {
                if (err) *err = "Invalid texture dimensions (must be 1.." + std::to_string(kMaxTextureDim) + ").";
                return false;
            }
            const std::uint64_t decoded =
                static_cast<std::uint64_t>(w) * static_cast<std::uint64_t>(h) * 4ull;
            if (decoded > kMaxDecodedBytes)
            {
                if (err) *err = "Texture exceeds maximum decoded memory limit (128 MB).";
                return false;
            }
            return true;
        }

        std::shared_ptr<TextureData> decodeBmp(
            const std::vector<std::uint8_t>& buf,
            const std::string& name,
            std::string* err
        )
        {
            if (buf.size() < 54 || buf[0] != 'B' || buf[1] != 'M')
            {
                if (err) *err = "Invalid BMP header.";
                return nullptr;
            }
            const std::uint32_t pixelOffset = rdU32(buf.data() + 10);
            const std::uint32_t dibSize = rdU32(buf.data() + 14);
            const std::int32_t w = rdI32(buf.data() + 18);
            const std::int32_t hRaw = rdI32(buf.data() + 22);
            const std::uint16_t bpp = rdU16(buf.data() + 28);
            const std::uint32_t comp = rdU32(buf.data() + 30);

            if (dibSize < 40 || pixelOffset < 54 || pixelOffset >= buf.size())
            {
                if (err) *err = "Malformed BMP header offset or DIB size.";
                return nullptr;
            }
            if (hRaw == 0 || hRaw == std::numeric_limits<std::int32_t>::min())
            {
                if (err) *err = "Invalid BMP height.";
                return nullptr;
            }
            const int h = std::abs(hRaw);
            if (!validateDimensions(w, h, err))
            {
                return nullptr;
            }
            if ((bpp != 24 && bpp != 32) || (comp != 0 && comp != 3))
            {
                if (err) *err = "Unsupported BMP format (requires uncompressed or BI_BITFIELDS 24/32-bit).";
                return nullptr;
            }
            if (comp == 3 && (bpp != 32 || dibSize < 52 || buf.size() < 66))
            {
                if (err) *err = "Malformed BMP BI_BITFIELDS header.";
                return nullptr;
            }

            const bool topDown = (hRaw < 0);
            const std::uint64_t bytesPerPx = static_cast<std::uint64_t>(bpp / 8);
            const std::uint64_t rowStride = ((static_cast<std::uint64_t>(w) * bytesPerPx) + 3ull) & ~3ull;
            const std::uint64_t totalSrcBytes = rowStride * static_cast<std::uint64_t>(h);
            if (totalSrcBytes > static_cast<std::uint64_t>(buf.size()) - pixelOffset)
            {
                if (err) *err = "Truncated BMP pixel data.";
                return nullptr;
            }

            auto tex = std::make_shared<TextureData>();
            tex->name = name;
            tex->width = w;
            tex->height = h;
            tex->pixels.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u);

            for (int y = 0; y < h; ++y)
            {
                const int srcY = topDown ? y : (h - 1 - y);
                const std::uint8_t* srcRow = buf.data() + pixelOffset + static_cast<std::size_t>(srcY) * static_cast<std::size_t>(rowStride);
                std::uint8_t* dstRow = tex->pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(w) * 4u;
                for (int x = 0; x < w; ++x)
                {
                    dstRow[x * 4 + 0] = srcRow[x * bytesPerPx + 2];
                    dstRow[x * 4 + 1] = srcRow[x * bytesPerPx + 1];
                    dstRow[x * 4 + 2] = srcRow[x * bytesPerPx + 0];
                    dstRow[x * 4 + 3] = (bpp == 32) ? srcRow[x * bytesPerPx + 3] : 255;
                }
            }
            return tex;
        }

        std::shared_ptr<TextureData> decodeTga(
            const std::vector<std::uint8_t>& buf,
            const std::string& name,
            std::string* err
        )
        {
            if (buf.size() < 18)
            {
                if (err) *err = "Invalid TGA header.";
                return nullptr;
            }
            const std::uint8_t idLen = buf[0];
            const std::uint8_t imageType = buf[2];
            const int w = rdU16(buf.data() + 12);
            const int h = rdU16(buf.data() + 14);
            const int bpp = buf[16];
            const std::uint8_t desc = buf[17];
            const bool rightOrigin = (desc & 0x10) != 0;
            const bool topOrigin = (desc & 0x20) != 0;

            if (!validateDimensions(w, h, err))
            {
                return nullptr;
            }
            if ((bpp != 24 && bpp != 32) || (imageType != 2 && imageType != 10))
            {
                if (err) *err = "Unsupported TGA format (requires 24/32-bit uncompressed or RLE).";
                return nullptr;
            }

            const std::size_t bytesPerPx = static_cast<std::size_t>(bpp / 8);
            const std::size_t pixelCount = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
            std::size_t pos = 18u + idLen;
            if (pos >= buf.size())
            {
                if (err) *err = "Truncated TGA image header.";
                return nullptr;
            }

            std::vector<std::uint8_t> raw(pixelCount * 4u, 255);
            if (imageType == 2)
            {
                const std::uint64_t need = static_cast<std::uint64_t>(pixelCount) * bytesPerPx;
                if (need > static_cast<std::uint64_t>(buf.size() - pos))
                {
                    if (err) *err = "Truncated TGA pixel data.";
                    return nullptr;
                }
                for (std::size_t i = 0; i < pixelCount; ++i)
                {
                    raw[i * 4 + 0] = buf[pos + 2];
                    raw[i * 4 + 1] = buf[pos + 1];
                    raw[i * 4 + 2] = buf[pos + 0];
                    raw[i * 4 + 3] = (bpp == 32) ? buf[pos + 3] : 255;
                    pos += bytesPerPx;
                }
            }
            else
            {
                std::size_t written = 0;
                while (written < pixelCount)
                {
                    if (pos >= buf.size())
                    {
                        if (err) *err = "Incomplete TGA RLE stream.";
                        return nullptr;
                    }
                    const std::uint8_t header = buf[pos++];
                    const std::size_t count = (header & 0x7Fu) + 1u;
                    if (written + count > pixelCount)
                    {
                        if (err) *err = "Malformed TGA RLE packet exceeds image bounds.";
                        return nullptr;
                    }
                    if (header & 0x80u)
                    {
                        if (bytesPerPx > buf.size() - pos)
                        {
                            if (err) *err = "Truncated TGA RLE packet.";
                            return nullptr;
                        }
                        const std::uint8_t b = buf[pos], g = buf[pos + 1], r = buf[pos + 2];
                        const std::uint8_t a = (bpp == 32) ? buf[pos + 3] : 255;
                        pos += bytesPerPx;
                        for (std::size_t k = 0; k < count; ++k, ++written)
                        {
                            raw[written * 4 + 0] = r;
                            raw[written * 4 + 1] = g;
                            raw[written * 4 + 2] = b;
                            raw[written * 4 + 3] = a;
                        }
                    }
                    else
                    {
                        if (count * bytesPerPx > buf.size() - pos)
                        {
                            if (err) *err = "Truncated TGA raw RLE packet.";
                            return nullptr;
                        }
                        for (std::size_t k = 0; k < count; ++k, ++written)
                        {
                            raw[written * 4 + 0] = buf[pos + 2];
                            raw[written * 4 + 1] = buf[pos + 1];
                            raw[written * 4 + 2] = buf[pos + 0];
                            raw[written * 4 + 3] = (bpp == 32) ? buf[pos + 3] : 255;
                            pos += bytesPerPx;
                        }
                    }
                }
            }

            auto tex = std::make_shared<TextureData>();
            tex->name = name;
            tex->width = w;
            tex->height = h;
            tex->pixels.resize(pixelCount * 4u);
            for (int y = 0; y < h; ++y)
            {
                const int srcY = topOrigin ? y : (h - 1 - y);
                for (int x = 0; x < w; ++x)
                {
                    const int srcX = rightOrigin ? (w - 1 - x) : x;
                    const std::size_t sIdx = (static_cast<std::size_t>(srcY) * static_cast<std::size_t>(w) + static_cast<std::size_t>(srcX)) * 4u;
                    const std::size_t dIdx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)) * 4u;
                    tex->pixels[dIdx + 0] = raw[sIdx + 0];
                    tex->pixels[dIdx + 1] = raw[sIdx + 1];
                    tex->pixels[dIdx + 2] = raw[sIdx + 2];
                    tex->pixels[dIdx + 3] = raw[sIdx + 3];
                }
            }
            return tex;
        }

        std::shared_ptr<TextureData> decodePpm(
            const std::vector<std::uint8_t>& buf,
            const std::string& name,
            std::string* err
        )
        {
            if (buf.size() < 11 || buf[0] != 'P' || buf[1] != '6')
            {
                if (err) *err = "Unsupported PPM format (requires binary P6).";
                return nullptr;
            }
            std::size_t pos = 2;
            auto nextToken = [&]() -> std::string {
                while (pos < buf.size())
                {
                    if (std::isspace(buf[pos])) { ++pos; continue; }
                    if (buf[pos] == '#') { while (pos < buf.size() && buf[pos] != '\n') ++pos; continue; }
                    break;
                }
                std::string tok;
                while (pos < buf.size() && !std::isspace(buf[pos])) tok += static_cast<char>(buf[pos++]);
                return tok;
            };
            const int w = std::atoi(nextToken().c_str());
            const int h = std::atoi(nextToken().c_str());
            const int maxVal = std::atoi(nextToken().c_str());
            if (!validateDimensions(w, h, err) || maxVal != 255 || pos >= buf.size())
            {
                if (err && err->empty()) *err = "Invalid PPM header.";
                return nullptr;
            }
            ++pos; // single whitespace separator
            const std::size_t count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
            const std::uint64_t need = static_cast<std::uint64_t>(count) * 3ull;
            if (need > static_cast<std::uint64_t>(buf.size() - pos))
            {
                if (err) *err = "Truncated PPM data.";
                return nullptr;
            }
            auto tex = std::make_shared<TextureData>();
            tex->name = name;
            tex->width = w;
            tex->height = h;
            tex->pixels.resize(count * 4u);
            for (std::size_t i = 0; i < count; ++i)
            {
                tex->pixels[i * 4 + 0] = buf[pos + i * 3 + 0];
                tex->pixels[i * 4 + 1] = buf[pos + i * 3 + 1];
                tex->pixels[i * 4 + 2] = buf[pos + i * 3 + 2];
                tex->pixels[i * 4 + 3] = 255;
            }
            return tex;
        }

        std::shared_ptr<TextureData> decodeHdrImage(
            const std::vector<std::uint8_t>& buf,
            const std::string& name,
            std::string* err
        )
        {
            if (buf.empty() || buf.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            {
                if (err) *err = "HDR file is empty or exceeds maximum supported buffer size.";
                return nullptr;
            }
            int w = 0, h = 0, comp = 0;
            if (!stbi_info_from_memory(buf.data(), static_cast<int>(buf.size()), &w, &h, &comp))
            {
                const char* reason = stbi_failure_reason();
                if (err) *err = "Invalid or corrupted .hdr image" + (reason ? (std::string(": ") + reason) : ".");
                return nullptr;
            }
            if (!validateDimensions(w, h, err)) return nullptr;

            int dw = 0, dh = 0, dcomp = 0;
            float* hdr = stbi_loadf_from_memory(buf.data(), static_cast<int>(buf.size()), &dw, &dh, &dcomp, 3);
            if (!hdr)
            {
                const char* reason = stbi_failure_reason();
                if (err) *err = "Failed decoding .hdr image" + (reason ? (std::string(": ") + reason) : ".");
                return nullptr;
            }
            if (!validateDimensions(dw, dh, err)) { stbi_image_free(hdr); return nullptr; }

            auto aces = [](float x) noexcept -> float {
                x = std::max(0.0f, x);
                return std::clamp((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f), 0.0f, 1.0f);
            };
            const std::size_t count = static_cast<std::size_t>(dw) * static_cast<std::size_t>(dh);
            auto tex = std::make_shared<TextureData>();
            tex->name = name;
            tex->width = dw;
            tex->height = dh;
            tex->channels = 3;
            tex->pixels.resize(count * 4u);
            for (std::size_t i = 0; i < count; ++i)
            {
                const float r = std::pow(aces(hdr[i * 3 + 0]), 1.0f / 2.2f);
                const float g = std::pow(aces(hdr[i * 3 + 1]), 1.0f / 2.2f);
                const float b = std::pow(aces(hdr[i * 3 + 2]), 1.0f / 2.2f);
                tex->pixels[i * 4 + 0] = static_cast<std::uint8_t>(std::clamp(r * 255.0f + 0.5f, 0.0f, 255.0f));
                tex->pixels[i * 4 + 1] = static_cast<std::uint8_t>(std::clamp(g * 255.0f + 0.5f, 0.0f, 255.0f));
                tex->pixels[i * 4 + 2] = static_cast<std::uint8_t>(std::clamp(b * 255.0f + 0.5f, 0.0f, 255.0f));
                tex->pixels[i * 4 + 3] = 255;
            }
            stbi_image_free(hdr);
            return tex;
        }

        std::shared_ptr<TextureData> decodeStbImage(
            const std::vector<std::uint8_t>& buf,
            const std::string& name,
            const std::string& ext,
            std::string* err
        )
        {
            if (buf.empty() || buf.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            {
                if (err) *err = "Image file is empty or exceeds maximum supported buffer size.";
                return nullptr;
            }

            // Pre-check image dimensions before allocating decoded RGBA buffer.
            int w = 0, h = 0, comp = 0;
            if (!stbi_info_from_memory(buf.data(), static_cast<int>(buf.size()), &w, &h, &comp))
            {
                const char* reason = stbi_failure_reason();
                if (err) *err = "Invalid or corrupted " + ext + " image" + (reason ? (std::string(": ") + reason) : ".");
                return nullptr;
            }
            if (!validateDimensions(w, h, err))
            {
                return nullptr;
            }

            int decodedW = 0, decodedH = 0, decodedComp = 0;
            stbi_uc* pixels = stbi_load_from_memory(
                buf.data(), static_cast<int>(buf.size()), &decodedW, &decodedH, &decodedComp, 4
            );
            if (!pixels)
            {
                const char* reason = stbi_failure_reason();
                if (err) *err = "Failed decoding " + ext + " image" + (reason ? (std::string(": ") + reason) : ".");
                return nullptr;
            }

            if (!validateDimensions(decodedW, decodedH, err))
            {
                stbi_image_free(pixels);
                return nullptr;
            }

            const std::size_t byteCount = static_cast<std::size_t>(decodedW) * static_cast<std::size_t>(decodedH) * 4u;
            auto tex = std::make_shared<TextureData>();
            tex->name = name;
            tex->width = decodedW;
            tex->height = decodedH;
            tex->channels = std::clamp(decodedComp, 1, 4);
            tex->pixels.assign(pixels, pixels + byteCount);
            stbi_image_free(pixels);
            return tex;
        }
    }

    std::shared_ptr<TextureData> TextureLoader::loadFromFile(
        const std::string& filepath,
        std::string* errorMessage
    )
    {
        if (filepath.empty())
        {
            if (errorMessage) *errorMessage = "Texture filepath is empty.";
            return nullptr;
        }

        std::ifstream file(filepath, std::ios::binary | std::ios::ate);
        if (!file.is_open())
        {
            if (errorMessage) *errorMessage = "Could not open texture file: " + filepath;
            return nullptr;
        }

        const auto size = file.tellg();
        if (size <= 0)
        {
            if (errorMessage) *errorMessage = "Texture file is empty.";
            return nullptr;
        }

        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        file.seekg(0, std::ios::beg);
        file.read(reinterpret_cast<char*>(bytes.data()), size);

        const std::string ext = lowerExt(filepath);
        const std::string name = std::filesystem::path(filepath).stem().string();
        std::shared_ptr<TextureData> out;
        if (ext == ".bmp") out = decodeBmp(bytes, name, errorMessage);
        else if (ext == ".tga") out = decodeTga(bytes, name, errorMessage);
        else if (ext == ".ppm") out = decodePpm(bytes, name, errorMessage);
        else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") out = decodeStbImage(bytes, name, ext, errorMessage);
        else if (ext == ".hdr") out = decodeHdrImage(bytes, name, errorMessage);
        else
        {
            if (errorMessage) *errorMessage = "Unsupported texture format '" + ext + "'. Supported: .bmp, .tga, .ppm, .png, .jpg, .jpeg, .hdr";
            return nullptr;
        }

        if (out && errorMessage) errorMessage->clear();
        return out;
    }

    std::shared_ptr<TextureData> TextureLoader::loadFromMemory(
        const std::uint8_t* data,
        std::size_t size,
        const std::string& name,
        const std::string& formatHint,
        std::string* errorMessage
    )
    {
        if (!data || size == 0)
        {
            if (errorMessage) *errorMessage = "Embedded image buffer is empty.";
            return nullptr;
        }
        if (size > static_cast<std::size_t>(kMaxDecodedBytes))
        {
            if (errorMessage) *errorMessage = "Embedded image buffer exceeds maximum supported size (128 MB).";
            return nullptr;
        }

        std::string hint = formatHint;
        std::transform(hint.begin(), hint.end(), hint.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

        std::string ext;
        if (hint == "image/png" || hint == ".png" || hint == "png") ext = ".png";
        else if (hint == "image/jpeg" || hint == "image/jpg" || hint == ".jpg" || hint == ".jpeg" || hint == "jpg" || hint == "jpeg") ext = ".jpg";
        else if (hint == "image/bmp" || hint == "image/x-bmp" || hint == "image/x-ms-bmp" || hint == ".bmp" || hint == "bmp") ext = ".bmp";
        else if (hint == "image/tga" || hint == "image/x-tga" || hint == ".tga" || hint == "tga") ext = ".tga";
        else if (hint == ".ppm" || hint == "ppm") ext = ".ppm";
        else if (hint.empty())
        {
            // Magic-byte sniffing when glTF MIME type is omitted.
            if (size >= 8 && data[0] == 0x89 && data[1] == 'P' && data[2] == 'N' && data[3] == 'G') ext = ".png";
            else if (size >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) ext = ".jpg";
            else if (size >= 2 && data[0] == 'B' && data[1] == 'M') ext = ".bmp";
            else if (size >= 2 && data[0] == 'P' && data[1] == '6') ext = ".ppm";
        }
        else
        {
            if (errorMessage) *errorMessage = "Unsupported embedded image MIME type / format: '" + formatHint + "' (supported: PNG, JPEG, BMP, TGA, PPM).";
            return nullptr;
        }

        if (ext.empty())
        {
            if (errorMessage) *errorMessage = "Could not determine embedded image format from MIME type or magic bytes.";
            return nullptr;
        }

        std::vector<std::uint8_t> bytes(data, data + size);
        std::shared_ptr<TextureData> out;
        if (ext == ".bmp") out = decodeBmp(bytes, name, errorMessage);
        else if (ext == ".tga") out = decodeTga(bytes, name, errorMessage);
        else if (ext == ".ppm") out = decodePpm(bytes, name, errorMessage);
        else out = decodeStbImage(bytes, name, ext, errorMessage);

        if (out && errorMessage) errorMessage->clear();
        return out;
    }

    std::shared_ptr<TextureData> TextureLoader::createSolid(
        const std::string& name,
        std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a
    )
    {
        auto t = std::make_shared<TextureData>();
        t->name = name;
        t->width = 4;
        t->height = 4;
        t->pixels.resize(64);
        for (std::size_t i = 0; i < 16; ++i)
        {
            t->pixels[i * 4 + 0] = r;
            t->pixels[i * 4 + 1] = g;
            t->pixels[i * 4 + 2] = b;
            t->pixels[i * 4 + 3] = a;
        }
        return t;
    }

    std::shared_ptr<TextureData> TextureLoader::createChecker(
        const std::string& name,
        int size,
        int cells
    )
    {
        auto t = std::make_shared<TextureData>();
        t->name = name;
        t->width = size;
        t->height = size;
        t->pixels.resize(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4u);
        const int cellSize = std::max(1, size / std::max(1, cells));
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const bool light = (((x / cellSize) + (y / cellSize)) % 2) == 0;
                const std::uint8_t v = light ? 215 : 155;
                const std::size_t idx = (static_cast<std::size_t>(y) * size + x) * 4u;
                t->pixels[idx + 0] = v;
                t->pixels[idx + 1] = v;
                t->pixels[idx + 2] = static_cast<std::uint8_t>(std::min(255, v + 4));
                t->pixels[idx + 3] = 255;
            }
        }
        return t;
    }

    std::shared_ptr<TextureData> TextureLoader::createGrid(const std::string& name, int size)
    {
        auto t = std::make_shared<TextureData>();
        t->name = name;
        t->width = size;
        t->height = size;
        t->pixels.resize(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4u);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const bool major = (x % 32 == 0 || y % 32 == 0 || x % 32 == 1 || y % 32 == 1);
                const bool edge = (x == 0 || y == 0 || x == size - 1 || y == size - 1);
                const std::size_t idx = (static_cast<std::size_t>(y) * size + x) * 4u;
                if (edge)
                {
                    t->pixels[idx + 0] = 205; t->pixels[idx + 1] = 175; t->pixels[idx + 2] = 115;
                }
                else if (major)
                {
                    t->pixels[idx + 0] = 148; t->pixels[idx + 1] = 148; t->pixels[idx + 2] = 152;
                }
                else
                {
                    t->pixels[idx + 0] = 198; t->pixels[idx + 1] = 198; t->pixels[idx + 2] = 202;
                }
                t->pixels[idx + 3] = 255;
            }
        }
        return t;
    }

    std::shared_ptr<TextureData> TextureLoader::createMetalBrushed(const std::string& name, int size)
    {
        auto t = std::make_shared<TextureData>();
        t->name = name;
        t->width = size;
        t->height = size;
        t->pixels.resize(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4u);
        for (int y = 0; y < size; ++y)
        {
            const float rowNoise = std::sin(y * 1.7f) * 0.5f + std::sin(y * 5.3f) * 0.5f;
            for (int x = 0; x < size; ++x)
            {
                const float fine = std::sin(x * 0.15f + y * 0.9f) * 0.25f;
                const int val = std::clamp(static_cast<int>(195.0f + (rowNoise * 16.0f + fine * 10.0f)), 135, 240);
                const std::size_t idx = (static_cast<std::size_t>(y) * size + x) * 4u;
                t->pixels[idx + 0] = static_cast<std::uint8_t>(val);
                t->pixels[idx + 1] = static_cast<std::uint8_t>(val - 2);
                t->pixels[idx + 2] = static_cast<std::uint8_t>(val - 6);
                t->pixels[idx + 3] = 255;
            }
        }
        return t;
    }

    std::shared_ptr<TextureData> TextureLoader::createStone(const std::string& name, int size)
    {
        auto t = std::make_shared<TextureData>();
        t->name = name;
        t->width = size;
        t->height = size;
        t->pixels.resize(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4u);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const float n = std::sin(x * 0.23f) * std::cos(y * 0.19f) +
                                std::sin((x + y) * 0.41f) * 0.5f +
                                std::cos((x - y * 2) * 0.13f) * 0.35f;
                const int v = std::clamp(static_cast<int>(175.0f + n * 28.0f), 110, 235);
                const std::size_t idx = (static_cast<std::size_t>(y) * size + x) * 4u;
                t->pixels[idx + 0] = static_cast<std::uint8_t>(v);
                t->pixels[idx + 1] = static_cast<std::uint8_t>(v - 2);
                t->pixels[idx + 2] = static_cast<std::uint8_t>(v - 5);
                t->pixels[idx + 3] = 255;
            }
        }
        return t;
    }

    std::shared_ptr<TextureData> TextureLoader::createFlatNormal(const std::string& name)
    {
        return createSolid(name, 128, 128, 255, 255);
    }

    GpuTexture::~GpuTexture()
    {
        destroy();
    }

    bool GpuTexture::upload(const TextureData& data, bool generateMipmaps)
    {
        if (!data.isValid()) return false;
        destroy();

        glGenTextures(1, &textureId);
        glBindTexture(GL_TEXTURE_2D, textureId);
        glTexImage2D(
            GL_TEXTURE_2D, 0, GL_RGBA8,
            data.width, data.height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
            data.pixels.data()
        );
        const GLint wrapMode = data.clampToEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
        if (generateMipmaps)
        {
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        }
        else
        {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        }
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);
        uploadedGeneration = data.generation;
        uploadedWidth = data.width;
        uploadedHeight = data.height;
        return true;
    }

    void GpuTexture::bind(unsigned int unit) const
    {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, textureId);
    }

    void GpuTexture::destroy()
    {
        if (textureId != 0)
        {
            glDeleteTextures(1, &textureId);
            textureId = 0;
        }
        uploadedGeneration = 0;
        uploadedWidth = 0;
        uploadedHeight = 0;
    }
}
