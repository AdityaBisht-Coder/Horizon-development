#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Renderer/Texture.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    void writeBinary(const std::filesystem::path& p, const std::vector<unsigned char>& bytes)
    {
        std::filesystem::create_directories(p.parent_path());
        std::ofstream out(p, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

    // Minimal uncompressed 24-bit BMP writer (width x height, solid RGB).
    void writeSolidBmp(const std::filesystem::path& p, unsigned char r, unsigned char g, unsigned char b)
    {
        std::vector<unsigned char> bmp(54 + 4 * 2, 0); // 2x2 pixels, row stride = 8 bytes (padded) -> wait 2*3=6 -> 8
        bmp.resize(54 + 16, 0);
        const std::uint32_t fileSize = static_cast<std::uint32_t>(bmp.size());
        bmp[0] = 'B'; bmp[1] = 'M';
        bmp[2] = fileSize & 0xFF; bmp[3] = (fileSize >> 8) & 0xFF;
        bmp[10] = 54; // pixel offset
        bmp[14] = 40; // BITMAPINFOHEADER
        bmp[18] = 2;  // width = 2
        bmp[22] = 2;  // height = 2
        bmp[26] = 1;  // planes = 1
        bmp[28] = 24; // bpp = 24
        for (int row = 0; row < 2; ++row)
        {
            for (int col = 0; col < 2; ++col)
            {
                const std::size_t idx = 54 + static_cast<std::size_t>(row) * 8 + static_cast<std::size_t>(col) * 3;
                bmp[idx + 0] = b;
                bmp[idx + 1] = g;
                bmp[idx + 2] = r;
            }
        }
        writeBinary(p, bmp);
    }

    // Minimal uncompressed 24-bit TGA writer (2x1: left=red, right=blue) with origin flag.
    void writeTwoPixelTga(const std::filesystem::path& p, unsigned char descriptorFlags)
    {
        std::vector<unsigned char> tga(18 + 6, 0);
        tga[2] = 2; // uncompressed true-color
        tga[12] = 2; // width = 2
        tga[14] = 1; // height = 1
        tga[16] = 24; // bpp = 24
        tga[17] = descriptorFlags;
        // Pixel 0 in file: Red (BGR: 0, 0, 255)
        tga[18] = 0; tga[19] = 0; tga[20] = 255;
        // Pixel 1 in file: Blue (BGR: 255, 0, 0)
        tga[21] = 255; tga[22] = 0; tga[23] = 0;
        writeBinary(p, tga);
    }
}

int main()
{
    using namespace horizon;

    int passed = 0;
    int failed = 0;
    auto check = [&](bool cond, const std::string& label)
    {
        if (cond) { ++passed; std::cout << "[PASS] " << label << '\n'; }
        else { ++failed; std::cerr << "[FAIL] " << label << '\n'; }
    };

    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path projRoot =
        std::filesystem::temp_directory_path() / ("HorizonAssetPipeTest_" + std::to_string(stamp));
    std::filesystem::create_directories(projRoot / "assets" / "terrain");
    std::filesystem::create_directories(projRoot / "assets" / "buildings");

    // 1. PathResolver: normalization, traversal rejection, legacy absolute migration.
    {
        std::filesystem::path resolved;
        std::string migrated;
        std::string err;

        check(PathResolver::resolveInProject(projRoot, "assets\\terrain\\stone.bmp", resolved, &migrated, &err),
              "PathResolver handles Windows backslashes in relative path");
        check(!PathResolver::resolveInProject(projRoot, "../../etc/passwd", resolved, nullptr, &err),
              "PathResolver rejects directory traversal outside project root");

        const auto absInside = projRoot / "assets" / "terrain" / "stone.bmp";
        migrated.clear();
        check(PathResolver::resolveInProject(projRoot, absInside.string(), resolved, &migrated, &err) &&
              migrated == "assets/terrain/stone.bmp",
              "PathResolver safely migrates legacy absolute path inside project to relative");

        const auto absOutside = projRoot.parent_path() / "outside_secret.bmp";
        check(!PathResolver::resolveInProject(projRoot, absOutside.string(), resolved, nullptr, &err),
              "PathResolver rejects absolute path outside project root");
    }

    // 2. Duplicate filenames in different folders must stay distinct!
    const auto stoneBmp = projRoot / "assets" / "terrain" / "stone.bmp";
    const auto stoneTga = projRoot / "assets" / "buildings" / "stone.tga";
    writeSolidBmp(stoneBmp, 255, 0, 0);        // red
    writeTwoPixelTga(stoneTga, 0x20);          // top-left origin: left=red, right=blue

    AssetManager assets;
    assets.setProjectRoot(projRoot);
    const AssetScanReport scan = assets.importProjectAssets("assets");
    check(scan.discovered == 2 && scan.added == 2, "AssetManager scans and discovers both nested assets");

    const auto* recA = assets.getRegistry().findByRelativePath("assets/terrain/stone.bmp");
    const auto* recB = assets.getRegistry().findByRelativePath("assets/buildings/stone.tga");
    check(recA != nullptr && recB != nullptr && recA->guid != recB->guid,
          "Duplicate filename stems in different folders get distinct stable GUIDs");

    auto texA = assets.getTexture(recA ? recA->guid : "");
    auto texB = assets.getTexture(recB ? recB->guid : "");
    check(texA != nullptr && texB != nullptr && texA != texB,
          "Duplicate filenames load as distinct textures via GUID lookup");
    check(texA != nullptr && texA->pixels[0] == 255 && texA->pixels[2] == 0,
          "Terrain stone.bmp loaded red pixel accurately");
    check(texB != nullptr && texB->pixels[0] == 255 && texB->pixels[6] == 255,
          "Buildings stone.tga (top-left origin) loaded left=red right=blue");

    // 3. AssetRegistry persistence round-trip preserves GUIDs.
    const auto regPath = projRoot / "asset_registry.hreg";
    std::string err;
    check(assets.getRegistry().save(regPath, &err), "AssetRegistry saves atomically");
    AssetRegistry reloaded;
    check(reloaded.load(regPath, &err) && reloaded.size() == 2, "AssetRegistry reloads cleanly");
    const auto* relA = reloaded.findByRelativePath("assets/terrain/stone.bmp");
    check(relA != nullptr && recA != nullptr && relA->guid == recA->guid,
          "AssetRegistry reload preserves identical GUID");

    // 4. Reimport bumps generation & textureCacheVersion and updates GPU-facing pixel data!
    const std::uint64_t prevGen = texA ? texA->generation : 0;
    const std::uint64_t prevCacheVer = assets.getTextureCacheVersion();
    writeSolidBmp(stoneBmp, 0, 255, 0); // overwrite with green!
    check(assets.reimportAsset(recA->guid, &err), "AssetManager reimports modified asset by GUID");
    auto texA2 = assets.getTexture(recA->guid);
    check(texA2 != nullptr && texA2->generation > prevGen &&
          assets.getTextureCacheVersion() > prevCacheVer &&
          texA2->pixels[1] == 255 && texA2->pixels[0] == 0,
          "Reimport bumps texture generation, cache version, and updates pixel data to green");

    // 5. Missing asset diagnostics & removal.
    const auto missingTex = assets.loadTexture("assets/missing_file.bmp", "", &err);
    check(missingTex == nullptr && !assets.getDiagnostics().empty(),
          "Missing asset fails safely and records diagnostic");
    check(assets.removeTexture(recB->guid) && assets.getTexture(recB->guid) == nullptr,
          "removeTexture clears texture from cache cleanly");

    // 6. Hardened texture decoders reject malformed / malicious files safely.
    {
        // Horizontal-flip TGA flag (desc & 0x10): file has [Red, Blue], right-to-left => final [Blue, Red].
        const auto tgaFlip = projRoot / "assets" / "flip.tga";
        writeTwoPixelTga(tgaFlip, 0x30); // top-to-bottom (0x20) + right-to-left (0x10)
        auto flipped = TextureLoader::loadFromFile(tgaFlip.string(), &err);
        check(flipped != nullptr && flipped->pixels.size() == 8 &&
              flipped->pixels[0] == 0 && flipped->pixels[2] == 255 &&  // left pixel is Blue
              flipped->pixels[4] == 255 && flipped->pixels[6] == 0,    // right pixel is Red
              "TGA decoder honors horizontal origin flag (desc & 0x10)");

        // Truncated RLE TGA (claims 4x4 = 16 pixels, only 1 packet of 2 pixels).
        const auto badRle = projRoot / "assets" / "bad_rle.tga";
        std::vector<unsigned char> rleBytes(18, 0);
        rleBytes[2] = 10; // RLE true-color
        rleBytes[12] = 4; rleBytes[14] = 4; rleBytes[16] = 24;
        rleBytes.push_back(0x81); // RLE run of 2
        rleBytes.push_back(0); rleBytes.push_back(0); rleBytes.push_back(255);
        writeBinary(badRle, rleBytes);
        check(TextureLoader::loadFromFile(badRle.string(), &err) == nullptr,
              "TGA RLE decoder rejects truncated incomplete image safely");

        // Oversized BMP dimensions (> 8192).
        const auto hugeBmp = projRoot / "assets" / "huge.bmp";
        std::vector<unsigned char> hb(54, 0);
        hb[0] = 'B'; hb[1] = 'M';
        hb[10] = 54; hb[14] = 40;
        hb[18] = 0x00; hb[19] = 0x40; // width = 16384
        hb[22] = 2; hb[26] = 1; hb[28] = 24;
        writeBinary(hugeBmp, hb);
        check(TextureLoader::loadFromFile(hugeBmp.string(), &err) == nullptr,
              "BMP decoder rejects oversized dimensions safely");

        // Unsupported BMP BI_BITFIELDS compression.
        const auto bfBmp = projRoot / "assets" / "bitfields.bmp";
        std::vector<unsigned char> bf(70, 0);
        bf[0] = 'B'; bf[1] = 'M';
        bf[10] = 54; bf[14] = 40;
        bf[18] = 2; bf[22] = 2; bf[26] = 1; bf[28] = 32;
        bf[30] = 3; // BI_BITFIELDS
        writeBinary(bfBmp, bf);
        check(TextureLoader::loadFromFile(bfBmp.string(), &err) == nullptr,
              "BMP decoder rejects unsupported BI_BITFIELDS cleanly");

        // Malformed BMP pixelOffset beyond file size.
        const auto badOff = projRoot / "assets" / "badoff.bmp";
        std::vector<unsigned char> bo(60, 0);
        bo[0] = 'B'; bo[1] = 'M';
        bo[10] = 250; bo[14] = 40; bo[18] = 2; bo[22] = 2; bo[26] = 1; bo[28] = 24;
        writeBinary(badOff, bo);
        check(TextureLoader::loadFromFile(badOff.string(), &err) == nullptr,
              "BMP decoder rejects out-of-bounds pixelOffset safely");

        // Truncated PPM P6.
        const auto badPpm = projRoot / "assets" / "bad.ppm";
        {
            std::ofstream f(badPpm, std::ios::binary);
            f << "P6\n4 4\n255\nABC";
        }
        check(TextureLoader::loadFromFile(badPpm.string(), &err) == nullptr,
              "PPM decoder rejects truncated pixel payload safely");
    }

    std::error_code ec;
    std::filesystem::remove_all(projRoot, ec);

    std::cout << "\nAssetPipelineTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
