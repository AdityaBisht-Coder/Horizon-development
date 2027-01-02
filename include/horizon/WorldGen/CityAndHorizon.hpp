/**
 * @file CityAndHorizon.hpp
 * @brief Regional city tile layout helpers.
 */
#pragma once
// Phase 10: the preserved city (loaded from a runtime copy built by tools/convert_city.py) and a
// coarse horizon mesh so the ranges stay visible beyond the streamed chunks.
// City model: "low poly city" by Igor Tretyakov (sketchfab.com/vdv77), CC-BY 4.0.
#include "horizon/WorldGen/ChunkGenerator.hpp"
#include "horizon/WorldGen/WorldRegions.hpp"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

namespace horizon::worldgen::landmass
{
    struct Tile { Vec3 centre; std::array<std::vector<Vertex>, 3> lods; };
    struct City { std::vector<Tile> tiles; std::vector<Vec3> collision; std::shared_ptr<TextureData> palette; };

    inline std::shared_ptr<TextureData> swatchTexture(const char* name, const std::vector<std::array<std::uint8_t, 3>>& colours)
    {
        auto tex = std::make_shared<TextureData>();
        tex->name = name;
        tex->width = 8; tex->height = 8; tex->channels = 4;
        tex->pixels.assign(8u * 8u * 4u, 255);
        for (std::size_t i = 0; i < colours.size() && i < 64; ++i)
            for (int c = 0; c < 3; ++c) tex->pixels[i * 4 + c] = colours[i][c];
        return tex;
    }
    inline void swatchUv(int s, float& u, float& v) noexcept { u = (s % 8 + 0.5f) / 8.0f; v = (s / 8 + 0.5f) / 8.0f; }

    inline void addBox(std::vector<Vec3>& tris, float x0, float y0, float z0, float x1, float y1, float z1)
    {
        const Vec3 p[8] = { {x0,y0,z0},{x1,y0,z0},{x1,y0,z1},{x0,y0,z1},{x0,y1,z0},{x1,y1,z0},{x1,y1,z1},{x0,y1,z1} };
        static const int f[10][3] = { {4,7,6},{4,6,5},{0,4,5},{0,5,1},{1,5,6},{1,6,2},{2,6,7},{2,7,3},{3,7,4},{3,4,0} };
        for (const auto& t : f) for (int i : t) tris.push_back(p[i]);
    }

    inline bool loadCity(City& city)
    {
        std::vector<std::string> paths;
#ifdef _WIN32
        char* envBuf = nullptr;
        std::size_t envLen = 0;
        if (_dupenv_s(&envBuf, &envLen, "HORIZON_CITY_ASSET") == 0 && envBuf)
        {
            paths.emplace_back(envBuf);
            std::free(envBuf);
        }
#else
        if (const char* env = std::getenv("HORIZON_CITY_ASSET")) paths.emplace_back(env);
#endif
        paths.emplace_back("assets/world/city_horizon.hzc");
        paths.emplace_back("video/HorizonDriveShowcase60/HorizonDriveShowcase_Project/assets/world/city_horizon.hzc");
        std::ifstream in;
        std::string used;
        for (const auto& p : paths) { in.open(p, std::ios::binary); if (in) { used = p; break; } in.clear(); }
        if (!in) { std::cerr << "[CITY] city_horizon.hzc not found; the city will be missing.\n"; return false; }

        auto read = [&](void* d, std::size_t n) { in.read(static_cast<char*>(d), static_cast<std::streamsize>(n)); return static_cast<bool>(in); };
        auto u32 = [&]() { std::uint32_t v = 0; read(&v, 4); return v; };
        char magic[4];
        if (!read(magic, 4) || std::memcmp(magic, "HZC1", 4) != 0) { std::cerr << "[CITY] bad file " << used << "\n"; return false; }
        const std::uint32_t colours = u32();
        if (colours > 64) return false;
        std::vector<std::array<std::uint8_t, 3>> palette(colours);
        for (auto& c : palette) read(c.data(), 3);
        city.palette = swatchTexture("horizon_city_palette", palette);
        float bounds[4]; read(bounds, 16);
        const std::uint32_t tiles = u32();
        if (tiles > 256) return false;
        city.tiles.resize(tiles);
        constexpr std::size_t kRecord = 22;                   // 9 int16, 3 int8 normal, 1 swatch
        std::vector<unsigned char> raw;
        for (Tile& tile : city.tiles)
        {
            bool centred = false;
            for (auto& lod : tile.lods)
            {
                const std::uint32_t n = u32();
                if (!in || n > 2000000u) return false;
                raw.resize(n * kRecord);
                if (n && !read(raw.data(), raw.size())) return false;
                if (!centred && n)
                {
                    Vec3 mn(1e9f, 0, 1e9f), mx(-1e9f, 0, -1e9f);
                    for (std::uint32_t t = 0; t < n; ++t)
                    {
                        std::int16_t q[9]; std::memcpy(q, raw.data() + t * kRecord, 18);
                        for (int k = 0; k < 3; ++k)
                        {
                            mn.x = std::min(mn.x, q[k * 3] * 0.01f); mx.x = std::max(mx.x, q[k * 3] * 0.01f);
                            mn.z = std::min(mn.z, q[k * 3 + 2] * 0.01f); mx.z = std::max(mx.z, q[k * 3 + 2] * 0.01f);
                        }
                    }
                    tile.centre = Vec3((mn.x + mx.x) * 0.5f, 0.0f, (mn.z + mx.z) * 0.5f);
                    centred = true;
                }
                lod.reserve(n * 3);
                for (std::uint32_t t = 0; t < n; ++t)
                {
                    const unsigned char* r = raw.data() + t * kRecord;
                    std::int16_t q[9]; std::memcpy(q, r, 18);
                    std::int8_t nq[3]; std::memcpy(nq, r + 18, 3);
                    float u, v; swatchUv(r[21], u, v);
                    for (int k = 0; k < 3; ++k)
                        lod.push_back(Vertex{ q[k * 3] * 0.01f - tile.centre.x, q[k * 3 + 1] * 0.01f, q[k * 3 + 2] * 0.01f - tile.centre.z,
                                              nq[0] / 127.0f, nq[1] / 127.0f, nq[2] / 127.0f, u, v });
                }
            }
            tile.centre.y = regions::kCityY;
        }

        // Ground: a 1 m height grid that follows the streets and the raised southern road.
        std::int32_t x0 = 0, z0 = 0; read(&x0, 4); read(&z0, 4);
        const std::uint32_t gw = u32(), gh = u32();
        if (!in || gw < 2 || gh < 2 || gw > 2048 || gh > 2048) return false;
        std::vector<float> ground(static_cast<std::size_t>(gw) * gh);
        if (!read(ground.data(), ground.size() * 4)) return false;
        auto at = [&](std::uint32_t i, std::uint32_t j) {
            const float x = std::clamp(static_cast<float>(x0 + static_cast<int>(i)), -regions::kCityHalfX, regions::kCityHalfX);
            const float z = std::clamp(static_cast<float>(z0 + static_cast<int>(j)), -regions::kCityHalfZ, regions::kCityHalfZ);
            return Vec3(x, regions::kCityY + ground[j * gw + i], z);
        };
        for (std::uint32_t j = 0; j + 1 < gh; ++j)
            for (std::uint32_t i = 0; i + 1 < gw; ++i)
                for (const Vec3& p : { at(i, j), at(i, j + 1), at(i + 1, j + 1), at(i, j), at(i + 1, j + 1), at(i + 1, j) })
                    city.collision.push_back(p);

        // Walls, cars, trunks and other solid things, as boxes.
        const std::uint32_t boxes = u32();
        if (!in || boxes > 100000u) return false;
        for (std::uint32_t b = 0; b < boxes; ++b)
        {
            float v[5]; if (!read(v, 20)) return false;
            addBox(city.collision, v[0], regions::kCityY - 0.2f, v[1], v[2], regions::kCityY + std::max(0.6f, v[4]), v[3]);
        }
        std::cout << "[CITY] loaded " << used << " (" << city.collision.size() / 3 << " collision triangles)\n";
        return true;
    }

    // Coarse mountains and fields out to 3.5 km. Every vertex is the lowest real ground within one
    // cell, less a margin, so the horizon mesh always stays underneath the streamed chunks.
    inline std::vector<Tile> buildHorizon(const RoadNetwork& roads)
    {
        constexpr int kCells = 112, kFine = 4, kPerTile = 14;
        constexpr float kCell = 64.0f, kMin = -kCells * kCell * 0.5f, kStep = kCell / kFine;
        constexpr int kN = kCells * kFine + 1;
        std::vector<float> fine(static_cast<std::size_t>(kN) * kN);
        for (int j = 0; j < kN; ++j)
            for (int i = 0; i < kN; ++i)
                fine[static_cast<std::size_t>(j) * kN + i] = roads.sampleFinalHeight(kMin + i * kStep, kMin + j * kStep);
        constexpr int kV = kCells + 1;
        std::vector<float> low(kV * kV), real(kV * kV);
        for (int j = 0; j < kV; ++j)
            for (int i = 0; i < kV; ++i)
            {
                float m = 1e9f;
                for (int b = std::max(0, j * kFine - kFine); b <= std::min(kN - 1, j * kFine + kFine); ++b)
                    for (int a = std::max(0, i * kFine - kFine); a <= std::min(kN - 1, i * kFine + kFine); ++a)
                        m = std::min(m, fine[static_cast<std::size_t>(b) * kN + a]);
                low[j * kV + i] = m - 4.0f;
                real[j * kV + i] = fine[static_cast<std::size_t>(j * kFine) * kN + i * kFine];
            }
        std::vector<Tile> tiles;
        for (int tz = 0; tz < kCells / kPerTile; ++tz)
            for (int tx = 0; tx < kCells / kPerTile; ++tx)
            {
                Tile tile;
                tile.centre = Vec3(kMin + (tx + 0.5f) * kPerTile * kCell, 0.0f, kMin + (tz + 0.5f) * kPerTile * kCell);
                auto& out = tile.lods[0];
                for (int j = tz * kPerTile; j < (tz + 1) * kPerTile; ++j)
                    for (int i = tx * kPerTile; i < (tx + 1) * kPerTile; ++i)
                    {
                        auto p = [&](int a, int b) { return Vec3(kMin + a * kCell - tile.centre.x, low[b * kV + a], kMin + b * kCell - tile.centre.z); };
                        const Vec3 q[6] = { p(i, j), p(i, j + 1), p(i + 1, j + 1), p(i, j), p(i + 1, j + 1), p(i + 1, j) };
                        const float h = (real[j * kV + i] + real[j * kV + i + 1] + real[(j + 1) * kV + i] + real[(j + 1) * kV + i + 1]) * 0.25f;
                        const float wx = kMin + (i + 0.5f) * kCell, wz = kMin + (j + 0.5f) * kCell;
                        const float slope = std::max(std::fabs(real[j * kV + i + 1] - real[j * kV + i]),
                                                     std::fabs(real[(j + 1) * kV + i] - real[j * kV + i])) / kCell;
                        int swatch = 0;                                            // fields
                        if (h < 0.3f) swatch = 4;                                  // water
                        else if (h > regions::kSnowLine) swatch = 3;               // snow
                        else if (slope > 0.55f || h > 105.0f) swatch = 2;          // bare rock
                        else if (regions::rockyWeight(wx, wz) > 0.5f) swatch = 5;  // ochre country
                        else if (regions::forestWeight(wx, wz) > 0.5f || h > 45.0f) swatch = 1;
                        float u, v; swatchUv(swatch, u, v);
                        for (int t = 0; t < 2; ++t)
                        {
                            const Vec3 &a = q[t * 3], &b = q[t * 3 + 1], &c = q[t * 3 + 2];
                            Vec3 n = (b - a).cross(c - a);
                            if (n.y < 0.0f) n = n * -1.0f;
                            n = n.normalized();
                            for (const Vec3* s : { &a, &b, &c }) out.push_back(Vertex{ s->x, s->y, s->z, n.x, n.y, n.z, u, v });
                        }
                    }
                tiles.push_back(std::move(tile));
            }
        return tiles;
    }

    inline std::shared_ptr<TextureData> horizonPalette()
    {
        return swatchTexture("horizon_far_palette", { { 92, 108, 58 }, { 46, 70, 44 }, { 108, 104, 100 }, { 226, 230, 238 }, { 40, 78, 108 }, { 150, 112, 74 } });
    }
}
