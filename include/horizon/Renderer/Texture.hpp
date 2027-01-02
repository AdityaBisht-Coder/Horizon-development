/**
 * @file Texture.hpp
 * @brief Texture decoding (PNG, JPEG, HDR, BMP, TGA, PPM), bounds guards, and GPU upload handles.
 */
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public struct TextureData declared in Texture.hpp.
    struct TextureData
    {
        std::string name;
        std::string sourcePath; // Optional on-disk path backing CPU-pixel release & safe reload
        int width = 0;
        int height = 0;
        int channels = 4;
        std::uint64_t generation = 1;
        bool cpuPixelsReleased = false;
        bool clampToEdge = false; // Phase 9: true for per-chunk terrain splat textures
        std::vector<std::uint8_t> pixels; // Tightly packed RGBA8

        bool isValid() const noexcept
        {
            if (width <= 0 || height <= 0 || width > 8192 || height > 8192)
            {
                return false;
            }
            const std::uint64_t expected =
                static_cast<std::uint64_t>(width) *
                static_cast<std::uint64_t>(height) * 4ull;
            return pixels.size() == expected;
        }

        std::size_t cpuBytes() const noexcept
        {
            return pixels.size();
        }

        // Safely frees heap pixel buffer after GPU upload, retaining metadata for cache tracking.
        void releaseCpuPixels() noexcept
        {
            std::vector<std::uint8_t>().swap(pixels);
            cpuPixelsReleased = true;
        }
    };

    /// @brief Public class TextureLoader declared in Texture.hpp.
    class TextureLoader
    {
    public:
        // Image decoding supporting BMP (24/32-bit), TGA (24/32-bit uncompressed & RLE),
        // PPM (P6 binary), PNG, and JPEG (via stb_image).
        static std::shared_ptr<TextureData> loadFromFile(
            const std::string& filepath,
            std::string* errorMessage = nullptr
        );

        // Decodes an image already in memory (e.g. embedded GLB bufferView or data: URI).
        // formatHint may be a MIME type ("image/png", "image/jpeg"), extension (".png"), or empty (magic-byte sniff).
        static std::shared_ptr<TextureData> loadFromMemory(
            const std::uint8_t* data,
            std::size_t size,
            const std::string& name,
            const std::string& formatHint = {},
            std::string* errorMessage = nullptr
        );

        static std::shared_ptr<TextureData> createSolid(
            const std::string& name,
            std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255
        );

        static std::shared_ptr<TextureData> createChecker(
            const std::string& name = "checker",
            int size = 128,
            int cells = 8
        );

        static std::shared_ptr<TextureData> createGrid(
            const std::string& name = "grid",
            int size = 128
        );

        static std::shared_ptr<TextureData> createMetalBrushed(
            const std::string& name = "metal_brushed",
            int size = 128
        );

        static std::shared_ptr<TextureData> createStone(
            const std::string& name = "stone",
            int size = 128
        );

        static std::shared_ptr<TextureData> createFlatNormal(
            const std::string& name = "flat_normal"
        );
    };

    /// @brief Public class GpuTexture declared in Texture.hpp.
    class GpuTexture
    {
    public:
        GpuTexture() = default;
        ~GpuTexture();

        GpuTexture(const GpuTexture&) = delete;
        GpuTexture& operator=(const GpuTexture&) = delete;

        bool upload(const TextureData& data, bool generateMipmaps = true);
        void bind(unsigned int unit = 0) const;
        void destroy();

        unsigned int id() const noexcept { return textureId; }
        std::uint64_t getUploadedGeneration() const noexcept { return uploadedGeneration; }
        int getWidth() const noexcept { return uploadedWidth; }
        int getHeight() const noexcept { return uploadedHeight; }
        bool isValid() const noexcept { return textureId != 0; }

    private:
        unsigned int textureId = 0;
        std::uint64_t uploadedGeneration = 0;
        int uploadedWidth = 0;
        int uploadedHeight = 0;
    };
}
