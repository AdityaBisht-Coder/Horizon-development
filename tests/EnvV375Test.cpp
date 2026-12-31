#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Renderer/GraphicsSettings.hpp"
#include "horizon/Renderer/Texture.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace horizon;

namespace
{
    int gFailures = 0;

    void check(bool cond, const std::string& msg)
    {
        if (!cond)
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++gFailures;
        }
    }

    // Writes a valid uncompressed 4x2 Radiance RGBE .hdr file.
    void writeTestHdr(const fs::path& p)
    {
        std::ofstream f(p, std::ios::binary | std::ios::trunc);
        f << "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 4\n";
        // RGBE pixels (warm sky top row, dark ground bottom row).
        // exp 128 -> scale 1.0; [180, 140, 100, 128] ≈ warm horizon; [30, 35, 45, 128] ≈ dusk ground.
        const unsigned char top[4] = { 180, 140, 100, 128 };
        const unsigned char bot[4] = { 30, 35, 45, 128 };
        for (int x = 0; x < 4; ++x) f.write(reinterpret_cast<const char*>(top), 4);
        for (int x = 0; x < 4; ++x) f.write(reinterpret_cast<const char*>(bot), 4);
    }
}

int main()
{
    check(kVersionMajor > 0 || (kVersionMajor == 0 && (kVersionMinor > 37 || (kVersionMinor == 37 && kVersionPatch >= 5))),
          std::string("Version is >= 0.37.5 (got ") + kVersionString + ")");

    // 1) AssetRegistry classification for .hdr vs .exr / .mp3 / .wav.
    check(assetTypeFromExtension("sky.hdr") == AssetType::Texture, "1) .hdr classified as Texture");
    check(assetTypeFromExtension("sky.exr") == AssetType::Unknown, "1) .exr honestly classified as Unknown (no native EXR decoder)");
    check(assetTypeFromExtension("engine.mp3") == AssetType::Audio, "1) .mp3 classified as Audio");
    check(assetTypeFromExtension("ambience.wav") == AssetType::Audio, "1) .wav classified as Audio");

    // 2) Real Radiance .hdr decode via TextureLoader.
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path tmp = fs::temp_directory_path() / ("horizon_v375_hdr_" + std::to_string(stamp) + ".hdr");
    writeTestHdr(tmp);

    std::string err;
    auto hdrTex = TextureLoader::loadFromFile(tmp.string(), &err);
    check(hdrTex != nullptr && hdrTex->isValid(), "2) Radiance .hdr decodes cleanly: " + err);
    if (hdrTex)
    {
        check(hdrTex->width == 4 && hdrTex->height == 2, "2) .hdr dimensions match 4x2");
        // Top row should be brighter than bottom row after ACES tonemapping.
        check(hdrTex->pixels[0] > hdrTex->pixels[4 * 4], "2) .hdr top sky row brighter than bottom ground row");
    }

    // 3) GraphicsSettings equirectangular skybox field.
    GraphicsSettings gs;
    gs.skyboxTexture = "assets/env/test_sky.hdr";
    gs.skyboxIntensity = 1.25f;
    check(gs.skyboxTexture == "assets/env/test_sky.hdr" && gs.skyboxIntensity == 1.25f, "3) GraphicsSettings stores skybox texture & intensity");

    // 4) Clear diagnostic for unsupported .exr.
    fs::path ga = fs::current_path() / "Game assets" / "toposcope_sunset_2k.exr";
    if (!fs::exists(ga)) ga = fs::current_path() / ".." / ".." / "Game assets" / "toposcope_sunset_2k.exr";
    if (fs::exists(ga))
    {
        std::string exrErr;
        auto exrTex = TextureLoader::loadFromFile(ga.string(), &exrErr);
        check(exrTex == nullptr && exrErr.find(".exr") != std::string::npos && exrErr.find(".hdr") != std::string::npos,
              "4) .exr cleanly fails with message listing .hdr support");
    }

    std::error_code ec;
    fs::remove(tmp, ec);

    if (gFailures == 0)
    {
        std::cout << "EnvV375Test PASSED (all checks OK)\n";
        return 0;
    }
    std::cerr << "EnvV375Test FAILED (" << gFailures << " error(s))\n";
    return 1;
}
