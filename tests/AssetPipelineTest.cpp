#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/AssetRegistry.hpp"
#include "horizon/Assets/GltfLoader.hpp"
#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scene/World.hpp"

#include <chrono>
#include <cstdint>
#include <cstring>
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

    void appendU32Le(std::vector<unsigned char>& dst, std::uint32_t v)
    {
        dst.push_back(static_cast<unsigned char>(v & 0xFFu));
        dst.push_back(static_cast<unsigned char>((v >> 8) & 0xFFu));
        dst.push_back(static_cast<unsigned char>((v >> 16) & 0xFFu));
        dst.push_back(static_cast<unsigned char>((v >> 24) & 0xFFu));
    }

    void appendFloatLe(std::vector<unsigned char>& dst, float f)
    {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &f, sizeof(bits));
        appendU32Le(dst, bits);
    }

    std::vector<unsigned char> makeTriangleBin()
    {
        // 3 positions (36B) + 3 normals (36B) + 3 UVs (24B) + 3 u16 indices (6B + 2B pad = 8B) = 104B
        std::vector<unsigned char> bin;
        const float pos[9] = { 0,0,0, 1,0,0, 0,1,0 };
        const float nrm[9] = { 0,0,1, 0,0,1, 0,0,1 };
        const float uv[6]  = { 0,0, 1,0, 0,1 };
        for (float f : pos) appendFloatLe(bin, f);
        for (float f : nrm) appendFloatLe(bin, f);
        for (float f : uv)  appendFloatLe(bin, f);
        bin.push_back(0); bin.push_back(0);
        bin.push_back(1); bin.push_back(0);
        bin.push_back(2); bin.push_back(0);
        bin.push_back(0); bin.push_back(0); // 4-byte align
        return bin;
    }

    std::string makeTriangleGltfJson(bool externalBin, const std::string& binName, std::size_t binSize)
    {
        std::string bufJson = externalBin
            ? ("\"uri\":\"" + binName + "\",\"byteLength\":" + std::to_string(binSize))
            : ("\"byteLength\":" + std::to_string(binSize));
        return std::string("{") +
            "\"asset\":{\"version\":\"2.0\"}," +
            "\"buffers\":[{" + bufJson + "}]," +
            "\"bufferViews\":[" +
              "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36,\"target\":34962}," +
              "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":36,\"target\":34962}," +
              "{\"buffer\":0,\"byteOffset\":72,\"byteLength\":24,\"target\":34962}," +
              "{\"buffer\":0,\"byteOffset\":96,\"byteLength\":6,\"target\":34963}" +
            "]," +
            "\"accessors\":[" +
              "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}," +
              "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}," +
              "{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"}," +
              "{\"bufferView\":3,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}" +
            "]," +
            "\"materials\":[{\"name\":\"BrassMat\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.77,0.61,0.31,1.0],\"metallicFactor\":0.85,\"roughnessFactor\":0.25}}]," +
            "\"meshes\":[{\"name\":\"TriMesh\",\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2},\"indices\":3,\"material\":0}]}]," +
            "\"nodes\":[{\"name\":\"TriNode\",\"mesh\":0,\"translation\":[1,2,3]}]," +
            "\"scenes\":[{\"nodes\":[0]}],\"scene\":0}";
    }

    void writeMinimalGlb(const std::filesystem::path& p)
    {
        const auto bin = makeTriangleBin();
        std::string json = makeTriangleGltfJson(false, "", bin.size());
        while ((json.size() % 4) != 0) json.push_back(' ');

        const std::uint32_t totalLen = 12u + 8u + static_cast<std::uint32_t>(json.size()) + 8u + static_cast<std::uint32_t>(bin.size());
        std::vector<unsigned char> glb;
        glb.reserve(totalLen);
        glb.push_back('g'); glb.push_back('l'); glb.push_back('T'); glb.push_back('F');
        appendU32Le(glb, 2u);
        appendU32Le(glb, totalLen);
        appendU32Le(glb, static_cast<std::uint32_t>(json.size()));
        glb.push_back('J'); glb.push_back('S'); glb.push_back('O'); glb.push_back('N');
        glb.insert(glb.end(), json.begin(), json.end());
        appendU32Le(glb, static_cast<std::uint32_t>(bin.size()));
        glb.push_back('B'); glb.push_back('I'); glb.push_back('N'); glb.push_back(0);
        glb.insert(glb.end(), bin.begin(), bin.end());
        writeBinary(p, glb);
    }

    void writeExternalGltf(const std::filesystem::path& gltfPath, bool writeBin)
    {
        const auto bin = makeTriangleBin();
        const std::string binName = gltfPath.stem().string() + ".bin";
        if (writeBin) writeBinary(gltfPath.parent_path() / binName, bin);
        const std::string json = makeTriangleGltfJson(true, binName, bin.size());
        std::filesystem::create_directories(gltfPath.parent_path());
        std::ofstream f(gltfPath, std::ios::trunc);
        f << json;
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

    // 7. v0.34.0: PNG & JPEG decoding via stb_image + corrupt rejection.
    {
        static const unsigned char kValidPng[126] = {
            137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,2,8,6,0,0,0,114,182,13,36,
            0,0,0,1,115,82,71,66,0,174,206,28,233,0,0,0,4,103,65,77,65,0,0,177,143,11,252,97,5,0,0,
            0,9,112,72,89,115,0,0,14,195,0,0,14,195,1,199,111,168,100,0,0,0,19,73,68,65,84,24,87,
            99,248,207,192,240,31,12,25,24,254,131,1,0,73,200,9,247,150,222,77,46,0,0,0,0,73,69,
            78,68,174,66,96,130
        };
        static const unsigned char kValidJpg[690] = {
            255,216,255,224,0,16,74,70,73,70,0,1,1,1,0,96,0,96,0,0,255,219,0,67,0,3,2,2,3,2,2,3,3,
            3,3,4,3,3,4,5,8,5,5,4,4,5,10,7,7,6,8,12,10,12,12,11,10,11,11,13,14,18,16,13,14,17,14,
            11,11,16,22,16,17,19,20,21,21,21,12,15,23,24,22,20,24,18,20,21,20,255,219,0,67,1,3,4,
            4,5,4,5,9,5,5,9,20,13,11,13,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,
            20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,
            20,20,20,255,192,0,17,8,0,2,0,2,3,1,34,0,2,17,1,3,17,1,255,196,0,31,0,0,1,5,1,1,1,1,
            1,1,0,0,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11,255,196,0,181,16,0,2,1,3,3,2,4,3,5,5,4,4,
            0,0,1,125,1,2,3,0,4,17,5,18,33,49,65,6,19,81,97,7,34,113,20,50,129,145,161,8,35,66,
            177,193,21,82,209,240,36,51,98,114,130,9,10,22,23,24,25,26,37,38,39,40,41,42,52,53,
            54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,90,99,100,101,102,103,104,
            105,106,115,116,117,118,119,120,121,122,131,132,133,134,135,136,137,138,146,147,148,
            149,150,151,152,153,154,162,163,164,165,166,167,168,169,170,178,179,180,181,182,183,
            184,185,186,194,195,196,197,198,199,200,201,202,210,211,212,213,214,215,216,217,218,
            225,226,227,228,229,230,231,232,233,234,241,242,243,244,245,246,247,248,249,250,255,
            196,0,31,1,0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11,255,196,0,181,17,
            0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,119,0,1,2,3,17,4,5,33,49,6,18,65,81,7,97,113,19,34,50,
            129,8,20,66,145,161,177,193,9,35,51,82,240,21,98,114,209,10,22,36,52,225,37,241,23,24,
            25,26,38,39,40,41,42,53,54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,
            90,99,100,101,102,103,104,105,106,115,116,117,118,119,120,121,122,130,131,132,133,134,
            135,136,137,138,146,147,148,149,150,151,152,153,154,162,163,164,165,166,167,168,169,
            170,178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,210,211,
            212,213,214,215,216,217,218,226,227,228,229,230,231,232,233,234,242,243,244,245,246,
            247,248,249,250,255,218,0,12,3,1,0,2,17,3,17,0,63,0,251,175,246,111,240,31,134,181,47,
            217,227,225,117,221,223,135,116,155,171,187,143,11,105,114,205,60,246,49,60,146,59,90,
            68,89,153,138,228,146,73,36,158,185,162,138,43,241,220,127,251,221,111,241,75,243,103,
            224,89,159,251,245,127,241,203,243,103,255,217
        };

        const auto pngPath = projRoot / "assets" / "textures" / "sample.png";
        const auto jpgPath = projRoot / "assets" / "textures" / "sample.jpg";
        writeBinary(pngPath, std::vector<unsigned char>(kValidPng, kValidPng + sizeof(kValidPng)));
        writeBinary(jpgPath, std::vector<unsigned char>(kValidJpg, kValidJpg + sizeof(kValidJpg)));

        auto png = TextureLoader::loadFromFile(pngPath.string(), &err);
        check(png != nullptr && png->width == 2 && png->height == 2 &&
              png->pixels[0] == 255 && png->pixels[1] == 0 && png->pixels[2] == 0 &&
              png->pixels[4] == 0 && png->pixels[5] == 255 &&
              png->pixels[10] == 255 && png->pixels[12] == 255,
              "PNG decoder (stb_image) loads valid 2x2 RGBA accurately");

        auto jpg = TextureLoader::loadFromFile(jpgPath.string(), &err);
        check(jpg != nullptr && jpg->width == 2 && jpg->height == 2 && jpg->isValid(),
              "JPEG decoder (stb_image) loads valid 2x2 image cleanly");

        const auto badPng = projRoot / "assets" / "textures" / "bad.png";
        writeBinary(badPng, std::vector<unsigned char>{ 137,80,78,71,13,10,26,10,0,0,0,99 });
        check(TextureLoader::loadFromFile(badPng.string(), &err) == nullptr,
              "PNG decoder rejects corrupted/truncated file safely");

        const auto badJpg = projRoot / "assets" / "textures" / "bad.jpg";
        writeBinary(badJpg, std::vector<unsigned char>{ 255,216,255,224,0,2,1,2,3 });
        check(TextureLoader::loadFromFile(badJpg.string(), &err) == nullptr,
              "JPEG decoder rejects corrupted/truncated file safely");
    }

    // 8. v0.34.0: glTF 2.0 & GLB loading, dependencies, malformed rejection.
    {
        const auto gltfPath = projRoot / "assets" / "models" / "tri.gltf";
        const auto glbPath = projRoot / "assets" / "models" / "tri.glb";
        const auto missingBinGltf = projRoot / "assets" / "models" / "broken.gltf";
        writeExternalGltf(gltfPath, true);
        writeMinimalGlb(glbPath);
        writeExternalGltf(missingBinGltf, false);

        GltfImportData gData;
        check(GltfLoader::loadScene(gltfPath.string(), gData, &err) &&
              gData.totalVertices == 3 && gData.totalTriangles == 1 &&
              gData.nodes.size() == 1 && gData.dependencies.size() == 1 &&
              gData.nodes[0].material.metallic > 0.8f,
              "glTF 2.0 loader parses geometry, normals, UVs, PBR material & .bin dependency");

        GltfImportData glbData;
        check(GltfLoader::loadScene(glbPath.string(), glbData, &err) &&
              glbData.totalVertices == 3 && glbData.totalTriangles == 1 &&
              glbData.combinedMesh != nullptr,
              "GLB binary loader parses embedded JSON+BIN chunks accurately");

        GltfImportData badData;
        check(!GltfLoader::loadScene(missingBinGltf.string(), badData, &err),
              "glTF loader reports failure cleanly when external .bin dependency is missing");

        const auto hierGltf = projRoot / "assets" / "models" / "hier.gltf";
        const auto bin = makeTriangleBin();
        writeBinary(projRoot / "assets" / "models" / "hier.bin", bin);
        const std::string hierJson = std::string("{") +
            "\"asset\":{\"version\":\"2.0\"}," +
            "\"buffers\":[{\"uri\":\"hier.bin\",\"byteLength\":" + std::to_string(bin.size()) + "}]," +
            "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36,\"target\":34962},{\"buffer\":0,\"byteOffset\":96,\"byteLength\":6,\"target\":34963}]," +
            "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]},{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]," +
            "\"meshes\":[{\"name\":\"Part\",\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}]," +
            "\"nodes\":[{\"name\":\"ChildFirst\",\"mesh\":0,\"translation\":[0,1,0]},{\"name\":\"ParentSecond\",\"mesh\":0,\"children\":[0]}]," +
            "\"scenes\":[{\"nodes\":[1]}],\"scene\":0}";
        {
            std::ofstream f(hierGltf, std::ios::trunc);
            f << hierJson;
        }
        GltfImportData hData;
        check(GltfLoader::loadScene(hierGltf.string(), hData, &err) &&
              hData.nodes.size() == 2 && hData.nodes[0].parentNodeIndex == 1 && hData.nodes[1].parentNodeIndex == -1,
              "glTF loader resolves parent-child hierarchy even when child appears before parent");
    }

    // 9. v0.34.0: Registry v2 (deps/settings), v1 compat, rename/move GUID stability, duplicate hash detection.
    {
        AssetManager mgr;
        mgr.setProjectRoot(projRoot);
        mgr.importProjectAssets("assets");

        const auto* gltfRec = mgr.getRegistry().findByRelativePath("assets/models/tri.gltf");
        check(gltfRec != nullptr && !gltfRec->dependencies.empty(),
              "AssetManager records glTF external .bin dependency in registry");
        mgr.getRegistry().setImportSettings("assets/models/tri.gltf", "scale=1.0;bake=0");

        const auto pngSrc = projRoot / "assets" / "textures" / "sample.png";
        const auto pngDup = projRoot / "assets" / "buildings" / "sample_copy.png";
        std::filesystem::copy_file(pngSrc, pngDup, std::filesystem::copy_options::overwrite_existing);
        mgr.getRegistry().registerOrUpdate(projRoot, pngDup);
        const auto dups = mgr.getRegistry().findDuplicatesByHash();
        check(!dups.empty(), "AssetRegistry detects duplicate file content by hash across folders");

        const auto* beforeMove = mgr.getRegistry().findByRelativePath("assets/models/tri.glb");
        const std::string origGuid = beforeMove ? beforeMove->guid : "";
        check(!origGuid.empty() && mgr.renameOrMoveAsset("assets/models/tri.glb", "assets/models/moved/hero_tri.glb", &err),
              "AssetManager moves asset into subfolder cleanly");
        const auto* afterMove = mgr.getRegistry().findByRelativePath("assets/models/moved/hero_tri.glb");
        check(afterMove != nullptr && afterMove->guid == origGuid &&
              mgr.getRegistry().findByRelativePath("assets/models/tri.glb") == nullptr,
              "AssetManager rename/move preserves exact stable GUID");

        const auto v2Path = projRoot / "asset_registry_v2.hreg";
        check(mgr.getRegistry().save(v2Path, &err), "AssetRegistry v2 saves atomically");
        AssetRegistry v2Loaded;
        check(v2Loaded.load(v2Path, &err), "AssetRegistry v2 loads cleanly");
        const auto* v2Gltf = v2Loaded.findByRelativePath("assets/models/tri.gltf");
        check(v2Gltf != nullptr && v2Gltf->importSettings == "scale=1.0;bake=0" && !v2Gltf->dependencies.empty(),
              "AssetRegistry v2 preserves importSettings and dependencies");

        const auto v1Path = projRoot / "asset_registry_v1.hreg";
        {
            std::ofstream f(v1Path, std::ios::trunc);
            f << "HORIZON_ASSET_REGISTRY 1\nCOUNT 1\n";
            f << "ASSET \"abc123\" \"assets/textures/sample.png\" texture 126 1 99 1\n";
            f << "END_REGISTRY\n";
        }
        AssetRegistry v1Loaded;
        check(v1Loaded.load(v1Path, &err) && v1Loaded.findByGuid("abc123") != nullptr,
              "AssetRegistry v2 loader remains backwards compatible with v1 format");
    }

    // 10. v0.34.0: Full Project Relocation Portability Test!
    {
        const auto srcProj = projRoot / "portable_src";
        const auto dstProj = std::filesystem::temp_directory_path() / ("HorizonPortableDst_" + std::to_string(stamp));
        std::filesystem::create_directories(srcProj / "assets" / "models");
        std::filesystem::create_directories(srcProj / "assets" / "textures");
        std::filesystem::create_directories(srcProj / "scenes");

        writeMinimalGlb(srcProj / "assets" / "models" / "hero.glb");
        std::filesystem::copy_file(projRoot / "assets" / "textures" / "sample.png",
            srcProj / "assets" / "textures" / "albedo.png",
            std::filesystem::copy_options::overwrite_existing);

        std::string savedGuid;
        {
            AssetManager srcAssets;
            srcAssets.setProjectRoot(srcProj);
            srcAssets.importProjectAssets("assets");
            const auto* rec = srcAssets.getRegistry().findByRelativePath("assets/models/hero.glb");
            savedGuid = rec ? rec->guid : "";
            srcAssets.getRegistry().save(srcProj / "asset_registry.hreg", &err);

            World world;
            auto& obj = world.createObject("HeroModel");
            obj.setMesh(srcAssets.loadModel("assets/models/hero.glb", &err));
            obj.getMaterial().albedoMap = "assets/textures/albedo.png";
            check(SceneSerializer::save(world, (srcProj / "scenes" / "main.hscene").string(), &err, srcProj),
                  "Portability: saved scene with relative GLB & PNG references");
        }

        std::error_code cEc;
        std::filesystem::copy(srcProj, dstProj, std::filesystem::copy_options::recursive, cEc);
        std::filesystem::remove_all(srcProj, cEc);

        AssetManager dstAssets;
        dstAssets.setProjectRoot(dstProj);
        check(dstAssets.getRegistry().load(dstProj / "asset_registry.hreg", &err),
              "Portability: registry loads from relocated project root");
        const auto rep = dstAssets.importProjectAssets("assets");
        World reloadedWorld;
        check(SceneSerializer::load((dstProj / "scenes" / "main.hscene").string(), reloadedWorld, &err, dstProj, &dstAssets),
              "Portability: scene loads from relocated project root");
        const auto* heroRec = dstAssets.getRegistry().findByRelativePath("assets/models/hero.glb");
        const GameObject* heroObj = reloadedWorld.findObjectByName("HeroModel");
        check(rep.missing == 0 && heroRec != nullptr && heroRec->guid == savedGuid &&
              heroObj != nullptr && heroObj->getMesh() != nullptr &&
              heroObj->getMesh()->getTriangleCount() == 1 &&
              dstAssets.getTexture(heroObj->getMaterial().albedoMap) != nullptr,
              "Portability: relocated project resolves GLB mesh, PNG texture, and stable GUID with 0 missing assets");

        std::filesystem::remove_all(dstProj, cEc);
    }

    // 11. v0.34.2: Two independent GLBs with embedded PNG & JPEG textures, multi-material,
    //              empty-MIME sniffing, corrupt warning, and save -> close -> reopen!
    {
        static const unsigned char kEmbPng[126] = {
            137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,2,8,6,0,0,0,114,182,13,36,
            0,0,0,1,115,82,71,66,0,174,206,28,233,0,0,0,4,103,65,77,65,0,0,177,143,11,252,97,5,0,0,
            0,9,112,72,89,115,0,0,14,195,0,0,14,195,1,199,111,168,100,0,0,0,19,73,68,65,84,24,87,
            99,248,207,192,240,31,12,25,24,254,131,1,0,73,200,9,247,150,222,77,46,0,0,0,0,73,69,
            78,68,174,66,96,130
        };
        static const unsigned char kEmbJpg[690] = {
            255,216,255,224,0,16,74,70,73,70,0,1,1,1,0,96,0,96,0,0,255,219,0,67,0,3,2,2,3,2,2,3,3,
            3,3,4,3,3,4,5,8,5,5,4,4,5,10,7,7,6,8,12,10,12,12,11,10,11,11,13,14,18,16,13,14,17,14,
            11,11,16,22,16,17,19,20,21,21,21,12,15,23,24,22,20,24,18,20,21,20,255,219,0,67,1,3,4,
            4,5,4,5,9,5,5,9,20,13,11,13,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,
            20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,20,
            20,20,20,255,192,0,17,8,0,2,0,2,3,1,34,0,2,17,1,3,17,1,255,196,0,31,0,0,1,5,1,1,1,1,
            1,1,0,0,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11,255,196,0,181,16,0,2,1,3,3,2,4,3,5,5,4,4,
            0,0,1,125,1,2,3,0,4,17,5,18,33,49,65,6,19,81,97,7,34,113,20,50,129,145,161,8,35,66,
            177,193,21,82,209,240,36,51,98,114,130,9,10,22,23,24,25,26,37,38,39,40,41,42,52,53,
            54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,90,99,100,101,102,103,104,
            105,106,115,116,117,118,119,120,121,122,131,132,133,134,135,136,137,138,146,147,148,
            149,150,151,152,153,154,162,163,164,165,166,167,168,169,170,178,179,180,181,182,183,
            184,185,186,194,195,196,197,198,199,200,201,202,210,211,212,213,214,215,216,217,218,
            225,226,227,228,229,230,231,232,233,234,241,242,243,244,245,246,247,248,249,250,255,
            196,0,31,1,0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11,255,196,0,181,17,
            0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,119,0,1,2,3,17,4,5,33,49,6,18,65,81,7,97,113,19,34,50,
            129,8,20,66,145,161,177,193,9,35,51,82,240,21,98,114,209,10,22,36,52,225,37,241,23,24,
            25,26,38,39,40,41,42,53,54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,
            90,99,100,101,102,103,104,105,106,115,116,117,118,119,120,121,122,130,131,132,133,134,
            135,136,137,138,146,147,148,149,150,151,152,153,154,162,163,164,165,166,167,168,169,
            170,178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,210,211,
            212,213,214,215,216,217,218,226,227,228,229,230,231,232,233,234,242,243,244,245,246,
            247,248,249,250,255,218,0,12,3,1,0,2,17,3,17,0,63,0,251,175,246,111,240,31,134,181,47,
            217,227,225,117,221,223,135,116,155,171,187,143,11,105,114,205,60,246,49,60,146,59,90,
            68,89,153,138,228,146,73,36,158,185,162,138,43,241,220,127,251,221,111,241,75,243,103,
            224,89,159,251,245,127,241,203,243,103,255,217
        };

        auto packGlb = [&](const std::filesystem::path& outPath, std::string json, const std::vector<unsigned char>& binIn)
        {
            std::vector<unsigned char> bin = binIn;
            while ((bin.size() % 4) != 0) bin.push_back(0);
            while ((json.size() % 4) != 0) json.push_back(' ');
            const std::uint32_t totalLen = 12u + 8u + static_cast<std::uint32_t>(json.size()) + 8u + static_cast<std::uint32_t>(bin.size());
            std::vector<unsigned char> glb;
            glb.reserve(totalLen);
            glb.push_back('g'); glb.push_back('l'); glb.push_back('T'); glb.push_back('F');
            appendU32Le(glb, 2u);
            appendU32Le(glb, totalLen);
            appendU32Le(glb, static_cast<std::uint32_t>(json.size()));
            glb.push_back('J'); glb.push_back('S'); glb.push_back('O'); glb.push_back('N');
            glb.insert(glb.end(), json.begin(), json.end());
            appendU32Le(glb, static_cast<std::uint32_t>(bin.size()));
            glb.push_back('B'); glb.push_back('I'); glb.push_back('N'); glb.push_back(0);
            glb.insert(glb.end(), bin.begin(), bin.end());
            writeBinary(outPath, glb);
        };

        const auto glbProj = projRoot / "glb_tex_proj";
        std::filesystem::create_directories(glbProj / "assets" / "models");
        std::filesystem::create_directories(glbProj / "scenes");

        // GLB #1: Single mesh with embedded PNG (NO mimeType — tests magic-byte sniffing!)
        {
            std::vector<unsigned char> bin = makeTriangleBin();
            const std::size_t imgOff = bin.size();
            bin.insert(bin.end(), kEmbPng, kEmbPng + sizeof(kEmbPng));
            const std::string json = std::string("{") +
                "\"asset\":{\"version\":\"2.0\"}," +
                "\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]," +
                "\"bufferViews\":[" +
                  "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36,\"target\":34962}," +
                  "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":36,\"target\":34962}," +
                  "{\"buffer\":0,\"byteOffset\":72,\"byteLength\":24,\"target\":34962}," +
                  "{\"buffer\":0,\"byteOffset\":96,\"byteLength\":6,\"target\":34963}," +
                  "{\"buffer\":0,\"byteOffset\":" + std::to_string(imgOff) + ",\"byteLength\":" + std::to_string(sizeof(kEmbPng)) + "}" +
                "]," +
                "\"accessors\":[" +
                  "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}," +
                  "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}," +
                  "{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"}," +
                  "{\"bufferView\":3,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}" +
                "]," +
                "\"images\":[{\"name\":\"SniffPng\",\"bufferView\":4}]," +
                "\"textures\":[{\"source\":0}]," +
                "\"materials\":[{\"name\":\"PngMat\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.9,0.8,0.7,1.0],\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0.2,\"roughnessFactor\":0.6}}]," +
                "\"meshes\":[{\"name\":\"PngTri\",\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2},\"indices\":3,\"material\":0}]}]," +
                "\"nodes\":[{\"name\":\"PngNode\",\"mesh\":0}]," +
                "\"scenes\":[{\"nodes\":[0]}],\"scene\":0}";
            packGlb(glbProj / "assets" / "models" / "png_model.glb", json, bin);
        }

        // GLB #2: Multi-mesh, multi-material (Child 0 = embedded PNG, Child 1 = embedded JPEG)
        {
            std::vector<unsigned char> bin = makeTriangleBin();
            const std::size_t pngOff = bin.size();
            bin.insert(bin.end(), kEmbPng, kEmbPng + sizeof(kEmbPng));
            while ((bin.size() % 4) != 0) bin.push_back(0);
            const std::size_t jpgOff = bin.size();
            bin.insert(bin.end(), kEmbJpg, kEmbJpg + sizeof(kEmbJpg));
            const std::string json = std::string("{") +
                "\"asset\":{\"version\":\"2.0\"}," +
                "\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]," +
                "\"bufferViews\":[" +
                  "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36,\"target\":34962}," +
                  "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":36,\"target\":34962}," +
                  "{\"buffer\":0,\"byteOffset\":72,\"byteLength\":24,\"target\":34962}," +
                  "{\"buffer\":0,\"byteOffset\":96,\"byteLength\":6,\"target\":34963}," +
                  "{\"buffer\":0,\"byteOffset\":" + std::to_string(pngOff) + ",\"byteLength\":" + std::to_string(sizeof(kEmbPng)) + "}," +
                  "{\"buffer\":0,\"byteOffset\":" + std::to_string(jpgOff) + ",\"byteLength\":" + std::to_string(sizeof(kEmbJpg)) + "}" +
                "]," +
                "\"accessors\":[" +
                  "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}," +
                  "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}," +
                  "{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC2\"}," +
                  "{\"bufferView\":3,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}" +
                "]," +
                "\"images\":[" +
                  "{\"name\":\"BodyPng\",\"mimeType\":\"image/png\",\"bufferView\":4}," +
                  "{\"name\":\"TrimJpg\",\"mimeType\":\"image/jpeg\",\"bufferView\":5}" +
                "]," +
                "\"textures\":[{\"source\":0},{\"source\":1}]," +
                "\"materials\":[" +
                  "{\"name\":\"BodyMat\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.85,0.2,0.2,1.0],\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0.5,\"roughnessFactor\":0.4}}," +
                  "{\"name\":\"TrimMat\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.2,0.85,0.4,1.0],\"baseColorTexture\":{\"index\":1},\"metallicFactor\":0.1,\"roughnessFactor\":0.8}}" +
                "]," +
                "\"meshes\":[" +
                  "{\"name\":\"Body\",\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2},\"indices\":3,\"material\":0}]}," +
                  "{\"name\":\"Trim\",\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2},\"indices\":3,\"material\":1}]}" +
                "]," +
                "\"nodes\":[{\"name\":\"BodyNode\",\"mesh\":0},{\"name\":\"TrimNode\",\"mesh\":1,\"translation\":[2,0,0]}]," +
                "\"scenes\":[{\"nodes\":[0,1]}],\"scene\":0}";
            packGlb(glbProj / "assets" / "models" / "multi_tex.glb", json, bin);
        }

        // GLB #3: Unsupported MIME type records explicit warning instead of silently dropping!
        {
            std::vector<unsigned char> bin = makeTriangleBin();
            const std::size_t badOff = bin.size();
            const unsigned char fakeWebp[8] = { 'R','I','F','F',0,0,0,0 };
            bin.insert(bin.end(), fakeWebp, fakeWebp + 8);
            const std::string json = std::string("{") +
                "\"asset\":{\"version\":\"2.0\"}," +
                "\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]," +
                "\"bufferViews\":[" +
                  "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36,\"target\":34962}," +
                  "{\"buffer\":0,\"byteOffset\":96,\"byteLength\":6,\"target\":34963}," +
                  "{\"buffer\":0,\"byteOffset\":" + std::to_string(badOff) + ",\"byteLength\":8}" +
                "]," +
                "\"accessors\":[" +
                  "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}," +
                  "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}" +
                "]," +
                "\"images\":[{\"name\":\"BadWebp\",\"mimeType\":\"image/webp\",\"bufferView\":2}]," +
                "\"textures\":[{\"source\":0}]," +
                "\"materials\":[{\"name\":\"BadMat\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}]," +
                "\"meshes\":[{\"name\":\"BadMesh\",\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0}]}]," +
                "\"nodes\":[{\"name\":\"BadNode\",\"mesh\":0}]," +
                "\"scenes\":[{\"nodes\":[0]}],\"scene\":0}";
            packGlb(glbProj / "assets" / "models" / "bad_mime.glb", json, bin);
        }

        AssetManager gm;
        gm.setProjectRoot(glbProj);

        // Verify GLB #1 (magic-byte PNG sniffing!)
        GltfImportData d1;
        check(gm.loadGltfScene("assets/models/png_model.glb", d1, &err) &&
              d1.images.size() == 1 && d1.images[0].decoded != nullptr &&
              d1.images[0].decoded->pixels[0] == 255 && d1.images[0].decoded->pixels[1] == 0 &&
              !d1.nodes[0].material.resolvedAlbedoKey.empty() &&
              gm.getTexture(d1.nodes[0].material.resolvedAlbedoKey) != nullptr,
              "v0.34.2 GLB #1: embedded PNG extracted (omitted MIME sniffed) and registered");

        // Verify GLB #2 (multi-material PNG + JPEG!)
        GltfImportData d2;
        check(gm.loadGltfScene("assets/models/multi_tex.glb", d2, &err) &&
              d2.nodes.size() == 2 && d2.images.size() == 2 &&
              d2.images[0].decoded != nullptr && d2.images[1].decoded != nullptr &&
              d2.nodes[0].material.resolvedAlbedoKey != d2.nodes[1].material.resolvedAlbedoKey &&
              d2.nodes[0].mesh->getAssetPath().find("#node:0") != std::string::npos &&
              d2.nodes[1].mesh->getAssetPath().find("#node:1") != std::string::npos,
              "v0.34.2 GLB #2: multi-material PNG+JPEG assigned distinctly with #node:i sub-mesh keys");

        // Verify save -> close -> reopen preserves BOTH sub-meshes AND BOTH extracted textures!
        {
            World w;
            auto& b0 = w.createObject("BodyNode");
            b0.setMesh(d2.nodes[0].mesh);
            b0.getMaterial().color = d2.nodes[0].material.baseColor;
            b0.getMaterial().albedoMap = d2.nodes[0].material.resolvedAlbedoKey;
            auto& b1 = w.createObject("TrimNode");
            b1.setMesh(d2.nodes[1].mesh);
            b1.getMaterial().color = d2.nodes[1].material.baseColor;
            b1.getMaterial().albedoMap = d2.nodes[1].material.resolvedAlbedoKey;
            check(SceneSerializer::save(w, (glbProj / "scenes" / "multi.hscene").string(), &err, glbProj),
                  "v0.34.2 GLB #2: saved multi-textured scene");
            gm.getRegistry().save(glbProj / "asset_registry.hreg", &err);
        }
        {
            // Fresh AssetManager + World simulates full close & reopen!
            AssetManager gm2;
            gm2.setProjectRoot(glbProj);
            gm2.getRegistry().load(glbProj / "asset_registry.hreg", &err);
            gm2.importProjectAssets("assets");
            World w2;
            check(SceneSerializer::load((glbProj / "scenes" / "multi.hscene").string(), w2, &err, glbProj, &gm2),
                  "v0.34.2 GLB #2: reopened multi-textured scene cleanly");
            const GameObject* r0 = w2.findObjectByName("BodyNode");
            const GameObject* r1 = w2.findObjectByName("TrimNode");
            check(r0 != nullptr && r1 != nullptr &&
                  r0->getMesh() != nullptr && r1->getMesh() != nullptr &&
                  r0->getMesh()->getTriangleCount() == 1 && r1->getMesh()->getTriangleCount() == 1 &&
                  !r0->getMaterial().albedoMap.empty() && !r1->getMaterial().albedoMap.empty() &&
                  gm2.getTexture(r0->getMaterial().albedoMap) != nullptr &&
                  gm2.getTexture(r1->getMaterial().albedoMap) != nullptr &&
                  r0->getMaterial().albedoMap != r1->getMaterial().albedoMap,
                  "v0.34.2 GLB #2: save->close->reopen preserves exact sub-mesh count & distinct PNG+JPEG textures");
        }

        // Verify GLB #3 (unsupported MIME reports explicit warning & empty resolvedAlbedoKey!)
        GltfImportData d3;
        check(gm.loadGltfScene("assets/models/bad_mime.glb", d3, &err) &&
              !d3.warnings.empty() &&
              d3.nodes[0].material.resolvedAlbedoKey.empty(),
              "v0.34.2 GLB #3: unsupported image/webp MIME reports explicit warning cleanly");
    }

    std::error_code ec;
    std::filesystem::remove_all(projRoot, ec);

    std::cout << "\nAssetPipelineTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
