#include "horizon/Renderer/Texture.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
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
            const std::int32_t w = rdI32(buf.data() + 18);
            const std::int32_t hRaw = rdI32(buf.data() + 22);
            const std::uint16_t bpp = rdU16(buf.data() + 28);
            const std::uint32_t comp = rdU32(buf.data() + 30);

            if (w <= 0 || hRaw == 0 || (bpp != 24 && bpp != 32) || (comp != 0 && comp != 3))
            {
                if (err) *err = "Unsupported BMP format (requires uncompressed 24/32-bit).";
                return nullptr;
            }
            const bool topDown = (hRaw < 0);
            const int h = std::abs(hRaw);
            const int bytesPerPx = bpp / 8;
            const std::size_t rowStride = ((static_cast<std::size_t>(w) * bytesPerPx) + 3u) & ~3u;
            if (pixelOffset + rowStride * static_cast<std::size_t>(h) > buf.size())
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
                const std::uint8_t* srcRow = buf.data() + pixelOffset + static_cast<std::size_t>(srcY) * rowStride;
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
            const bool topOrigin = (desc & 0x20) != 0;

            if (w <= 0 || h <= 0 || (bpp != 24 && bpp != 32) || (imageType != 2 && imageType != 10))
            {
                if (err) *err = "Unsupported TGA format (requires 24/32-bit uncompressed or RLE).";
                return nullptr;
            }

            const int bytesPerPx = bpp / 8;
            const std::size_t pixelCount = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
            std::vector<std::uint8_t> raw(pixelCount * 4u, 255);
            std::size_t pos = 18u + idLen;

            if (imageType == 2)
            {
                if (pos + pixelCount * bytesPerPx > buf.size())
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
                while (written < pixelCount && pos < buf.size())
                {
                    const std::uint8_t header = buf[pos++];
                    const std::size_t count = (header & 0x7Fu) + 1u;
                    if (header & 0x80u)
                    {
                        if (pos + bytesPerPx > buf.size()) break;
                        const std::uint8_t b = buf[pos], g = buf[pos + 1], r = buf[pos + 2];
                        const std::uint8_t a = (bpp == 32) ? buf[pos + 3] : 255;
                        pos += bytesPerPx;
                        for (std::size_t k = 0; k < count && written < pixelCount; ++k, ++written)
                        {
                            raw[written * 4 + 0] = r;
                            raw[written * 4 + 1] = g;
                            raw[written * 4 + 2] = b;
                            raw[written * 4 + 3] = a;
                        }
                    }
                    else
                    {
                        for (std::size_t k = 0; k < count && written < pixelCount; ++k, ++written)
                        {
                            if (pos + bytesPerPx > buf.size()) break;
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
                std::memcpy(
                    tex->pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(w) * 4u,
                    raw.data() + static_cast<std::size_t>(srcY) * static_cast<std::size_t>(w) * 4u,
                    static_cast<std::size_t>(w) * 4u
                );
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
            if (w <= 0 || h <= 0 || maxVal != 255 || pos >= buf.size())
            {
                if (err) *err = "Invalid PPM header.";
                return nullptr;
            }
            ++pos; // single whitespace separator
            const std::size_t count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
            if (pos + count * 3u > buf.size())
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
        else
        {
            if (errorMessage) *errorMessage = "Unsupported texture format '" + ext + "'. Supported: .bmp, .tga, .ppm";
            return nullptr;
        }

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
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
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
    }
}
