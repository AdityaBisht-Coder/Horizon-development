/**
 * @file WorldRegions.hpp
 * @brief Regional lake, tarn, road class, and graph node definitions.
 */
#pragma once
// Phase 10: the designed geography around the city. Everything here is a pure function of world
// coordinates and the seed, so chunks can be generated in any order on any thread.
// Axes: +X east, +Z south. The city sits at the origin.
#include "horizon/WorldGen/NoiseAndBiomes.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace horizon::worldgen::regions
{
    inline constexpr float kCityHalfX = 62.3f, kCityHalfZ = 112.0f;
    inline constexpr float kCityY = 12.0f;                 // world height of the city's road surface
    inline constexpr float kDeckCrown = 0.18f;             // road meshes sit this far above their profile
    inline constexpr float kSnowLine = 156.0f;

    inline float sstep(float a, float b, float x) noexcept
    {
        const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }
    inline float mix(float a, float b, float t) noexcept { return a + (b - a) * t; }
    // Distance outside the city footprint (0 inside).
    inline float cityDistance(float x, float z) noexcept
    {
        return std::hypot(std::max(0.0f, std::fabs(x) - kCityHalfX), std::max(0.0f, std::fabs(z) - kCityHalfZ));
    }
    inline bool insideCity(float x, float z, float margin = 0.0f) noexcept
    {
        return std::fabs(x) < kCityHalfX + margin && std::fabs(z) < kCityHalfZ + margin;
    }

    // ---- water layout -------------------------------------------------------------------------
    inline float eastRiverX(float z) noexcept { return 1010.0f + 90.0f * std::sin(z / 260.0f) + 38.0f * std::sin(z / 97.0f); }
    inline float westStreamX(float z) noexcept { return -1180.0f + 70.0f * std::sin(z / 210.0f + 1.3f) + 24.0f * std::sin(z / 71.0f); }
    struct Lake { float x, z, r; };
    inline constexpr Lake kLakes[2] = { { 900.0f, 1130.0f, 210.0f }, { -360.0f, 1140.0f, 75.0f } };
    /// @brief Public struct Tarn declared in WorldRegions.hpp.
    struct Tarn { float x, z, r, level; };                  // mountain water above sea level
    inline constexpr Tarn kTarns[2] = { { -110.0f, -1745.0f, 34.0f, 122.0f }, { 640.0f, -1735.0f, 28.0f, 138.0f } };

    // Weights of the two special climates, used by terrain, biomes and placement.
    inline float mountainWeight(float x, float z) noexcept
    {
        const float north = sstep(-760.0f, -1350.0f, z);
        const float rim = sstep(2100.0f, 2900.0f, std::max(std::fabs(x), std::max(z, -z - 500.0f)));
        return std::max(north, rim);
    }
    inline float rockyWeight(float x, float z) noexcept
    {
        return 1.0f - sstep(380.0f, 720.0f, std::hypot((x + 1150.0f) * 0.85f, z - 1280.0f));
    }
    inline float forestWeight(float x, float z) noexcept
    {
        const float west = sstep(-620.0f, -920.0f, x) * (1.0f - rockyWeight(x, z));
        const float eastWoods = 1.0f - sstep(200.0f, 460.0f, std::hypot(x - 1500.0f, z + 350.0f));
        const float southWoods = 1.0f - sstep(150.0f, 340.0f, std::hypot(x + 400.0f, z - 700.0f));
        return std::max(west, std::max(eastWoods, southWoods));
    }

    inline float naturalHeight(const NoiseField& noise, float x, float z) noexcept
    {
        // Lowland: gentle rolling fields.
        float h = 12.5f + noise.fbm(x * 0.0035f, z * 0.0035f, 3, 2.0f, 0.5f, 0xA001ULL) * 11.0f
                        + noise.fbm(x * 0.016f, z * 0.016f, 2, 2.0f, 0.45f, 0xA002ULL) * 0.9f;
        const float forest = forestWeight(x, z);
        if (forest > 0.0f) h += forest * (3.0f + noise.fbm(x * 0.006f, z * 0.006f, 3, 2.0f, 0.5f, 0xA003ULL) * 13.0f);
        // Valley sides east of the river.
        const float east = sstep(1280.0f, 1750.0f, x);
        if (east > 0.0f) h += east * (26.0f + noise.fbm(x * 0.004f, z * 0.004f, 3, 2.0f, 0.5f, 0xA004ULL) * 30.0f);

        const float rocky = rockyWeight(x, z);
        if (rocky > 0.0f)
        {
            const float n = noise.fbm(x * 0.0075f, z * 0.0075f, 3, 2.0f, 0.5f, 0xA005ULL) * 2.0f;
            const float shelf = 9.0f * sstep(0.10f, 0.22f, n) + 8.0f * sstep(0.42f, 0.52f, n);
            h += rocky * (2.0f + shelf + std::fabs(noise.fbm(x * 0.03f, z * 0.03f, 2, 2.0f, 0.5f, 0xA006ULL)) * 2.5f);
        }

        // Foothills, then the main range.
        const float foot = sstep(-600.0f, -980.0f, z);
        h += foot * (9.0f + noise.fbm(x * 0.005f, z * 0.005f, 3, 2.0f, 0.5f, 0xA007ULL) * 16.0f);
        const float mtn = mountainWeight(x, z);
        if (mtn > 0.0f)
        {
            const float ridge = noise.ridgedFbm(x * 0.0026f, z * 0.0030f, 4, 2.0f, 0.5f, 0xA008ULL);
            const float crag = noise.ridgedFbm(x * 0.011f, z * 0.011f, 3, 2.0f, 0.5f, 0xA009ULL) - 0.6f;
            // Calmer inside the road corridor, wild beyond it so the skyline has real peaks.
            const float wild = std::max(sstep(-2000.0f, -2450.0f, z), sstep(1350.0f, 2000.0f, std::fabs(x)));
            const float rise = 128.0f * sstep(-850.0f, -1800.0f, z) + 70.0f * wild;
            const float massif = std::max(rise, 95.0f * sstep(2100.0f, 2900.0f, std::max(std::fabs(x), z)));
            h += mtn * (massif + ridge * (46.0f + 95.0f * wild) + crag * (16.0f + 10.0f * wild) - 18.0f);
        }
        // Rock cutting cliffs above the valley's north end.
        h += 14.0f * sstep(0.02f, 0.10f, noise.fbm(x * 0.006f, z * 0.006f, 2, 2.0f, 0.5f, 0xA00AULL))
                   * (1.0f - sstep(120.0f, 320.0f, std::hypot(x - 1000.0f, z + 1150.0f)));

        // Southern shore: the land falls into the sea far to the south.
        const float sea = sstep(1900.0f, 2350.0f, z + noise.fbm(x * 0.003f, 0.0f, 2, 2.0f, 0.5f, 0xA00BULL) * 260.0f);
        h = mix(h, -4.0f, sea);

        // Rivers: a soft valley, a flood plain and the channel itself.
        auto river = [&](float cx, float fromZ, float toZ, float halfWidth, float plain) {
            const float along = sstep(fromZ, fromZ + 160.0f, z) * (1.0f - sstep(toZ - 60.0f, toZ, z));
            if (along <= 0.0f) return;
            const float d = std::fabs(x - cx);
            if (d > plain * 2.6f) return;
            const float bank = noise.fbm(x * 0.02f, z * 0.02f, 2, 2.0f, 0.5f, 0xA00CULL);
            h = mix(h, std::min(h, 2.2f + bank * 1.6f + d * 0.035f), (1.0f - sstep(plain, plain * 2.6f, d)) * along);
            h = mix(h, -2.6f, (1.0f - sstep(halfWidth * 0.6f, halfWidth * 1.7f, d + bank * 3.0f)) * along);
        };
        river(eastRiverX(z), -900.0f, 2400.0f, 13.0f, 48.0f);
        river(westStreamX(z), -620.0f, 2400.0f, 6.0f, 24.0f);

        for (const Lake& l : kLakes)
        {
            float d = std::hypot(x - l.x, z - l.z);
            if (d > l.r * 1.9f) continue;
            d *= 1.0f + 0.35f * noise.fbm(x * 0.012f, z * 0.012f, 2, 2.0f, 0.5f, 0xA00DULL);
            h = mix(h, std::min(h, 1.6f + std::max(0.0f, d - l.r) * 0.05f), 1.0f - sstep(l.r * 1.15f, l.r * 1.75f, d));
            h = mix(h, -3.0f, 1.0f - sstep(l.r * 0.72f, l.r * 1.08f, d));
        }
        for (const Tarn& t : kTarns)
        {
            const float d = std::hypot(x - t.x, z - t.z);
            if (d > t.r * 2.4f) continue;
            h = mix(h, t.level + 1.2f, 1.0f - sstep(t.r * 1.2f, t.r * 2.4f, d));
            h = mix(h, t.level - 3.0f, 1.0f - sstep(t.r * 0.55f, t.r * 1.15f, d));
        }

        // The city plateau, easing into the suburbs.
        const float cd = cityDistance(x, z);
        if (cd < 260.0f) h = mix(kCityY - 0.12f, h, sstep(14.0f, 260.0f, cd));
        if (insideCity(x, z, -3.0f)) h = kCityY - 0.8f;     // hidden beneath the city's own ground
        return h;
    }

    // ---- road network ------------------------------------------------------------------------
    enum class RoadClass : std::uint8_t { Street, Highway, Rural, Mountain };
    inline constexpr float kHalfWidth[4] = { 3.6f, 5.4f, 4.4f, 4.6f };
    inline constexpr float kMaxGrade[4] = { 0.08f, 0.075f, 0.09f, 0.11f };

    struct Sample { float x, y, z, tx, tz, hw, bank; RoadClass cls; bool bridge; };
    /// @brief Public struct Edge declared in WorldRegions.hpp.
    struct Edge { int a, b, first, count; float length; };  // samples[first .. first+count)
    struct Node { float x, z, y; bool fixed; int degree; };

    enum class Site : std::uint8_t { Village, Farm, Viewpoint, Parking, Shelter, Ruins, SkidPad };
    // A landmark after snapping: a point on a road, its direction, and which side the site is on.
    struct Placed { Site type; int sample; float x, y, z, tx, tz, side, halfWidth; const char* name; };
    // Level paved ground beside a road (car parks, viewpoints, the proving ground).
    /// @brief Public struct Pad declared in WorldRegions.hpp.
    struct Pad { float cx, cz, y, slope, tx, tz, halfLong, halfWide; };   // y rises by slope per metre along t

    /// @brief Public struct Network declared in WorldRegions.hpp.
    struct Network
    {
        std::vector<Node> nodes;
        std::vector<Edge> edges;
        std::vector<Sample> samples;
        static constexpr float kCell = 64.0f, kReach = 62.0f;
        int gx0 = 0, gz0 = 0, gw = 0, gh = 0;
        std::vector<std::vector<int>> cells;                 // segment start indices
        std::vector<int> tour;                               // closed highway ring: sample indices
        std::vector<int> edgeOfSample;
        std::vector<Placed> sites;
        std::vector<Pad> pads;

        const std::vector<int>* cell(float x, float z) const noexcept
        {
            const int i = static_cast<int>(std::floor(x / kCell)) - gx0, j = static_cast<int>(std::floor(z / kCell)) - gz0;
            if (i < 0 || j < 0 || i >= gw || j >= gh) return nullptr;
            return &cells[static_cast<std::size_t>(j * gw + i)];
        }
    };

    struct Landmark { Site type; float x, z; const char* name; };
    // (x, z) is only a hint: each site snaps to the nearest road and sits beside it.
    inline constexpr Landmark kLandmarks[] = {
        { Site::Village, 150, -770, "Northfield" }, { Site::Village, -450, 835, "Southmere" },
        { Site::Village, 1320, 420, "Riverside" }, { Site::Village, -1620, -380, "Pinehollow" },
        { Site::Village, 120, 1575, "Lakehead" }, { Site::Village, -1000, 1340, "Redstone" },
        { Site::Farm, 420, -705, "North farm" }, { Site::Farm, 700, 420, "East farm" },
        { Site::Farm, -530, 760, "South farm" }, { Site::Farm, -760, -420, "West farm" },
        { Site::Viewpoint, -280, -1800, "Horizon Pass" }, { Site::Viewpoint, 720, -1860, "Summit" },
        { Site::Viewpoint, -500, -1165, "Third hairpin" }, { Site::Viewpoint, 750, -1140, "Cliff road" },
        { Site::Viewpoint, 610, 1110, "Lake view" }, { Site::Viewpoint, -860, -1860, "North descent" },
        { Site::Parking, 250, -60, "City outskirts" }, { Site::Parking, 660, -1950, "Summit car park" },
        { Site::Shelter, -180, -1850, "Pass shelter" }, { Site::Shelter, -1050, -1660, "North shelter" },
        { Site::Ruins, -1700, 750, "Old keep" }, { Site::Ruins, 1330, -990, "Valley ruins" },
        { Site::SkidPad, 500, -10, "Proving ground" },
    };

    struct Spec { const char* from; const char* to; RoadClass cls; std::vector<float> via; bool tour = false; };

    inline Network buildNetwork(const NoiseField& noise)
    {
        struct N { const char* name; float x, z, y; };       // y < 0: follow the land
        const float cy = kCityY - kDeckCrown;
        const N nodeList[] = {
            { "cN1", -16.8f, -112, cy }, { "cN2", 4.6f, -112, cy }, { "cN3", 42.3f, -112, cy },
            { "cE", 62.3f, 31.3f, cy }, { "cW", -62.3f, 31.3f, cy },
            { "mN", -16.8f, -178, -1 }, { "n1", -16.8f, -250, -1 }, { "n3", 60, -250, -1 },
            { "nw", -240, -250, -1 }, { "ne", 250, -250, -1 }, { "e", 250, 31.3f, -1 }, { "w", -240, 31.3f, -1 },
            { "se", 250, 270, -1 }, { "s", 0, 270, -1 }, { "sw", -240, 270, -1 },
            { "JN", -150, -720, -1 }, { "JNE", 640, -620, -1 }, { "JE", 720, 40, -1 }, { "JSE", 620, 700, -1 },
            { "JS", -60, 790, -1 }, { "JSW", -720, 650, -1 }, { "JW", -760, 30, -1 }, { "JNW", -660, -620, -1 },
            { "pass", -250, -1810, 135 }, { "summit", 720, -1850, 150 }, { "cliff", 960, -1420, -1 },
            { "F1", -1450, -900, -1 }, { "F2", -1500, 150, -1 }, { "R1", -1450, 900, -1 },
            { "L1", -300, 1450, -1 }, { "L2", 520, 1480, -1 }, { "V1", 1250, -100, -1 },
        };
        const std::vector<Spec> specs = {
            { "cN1", "mN", RoadClass::Street, {} }, { "cN2", "mN", RoadClass::Street, { 4.6f, -140 } },
            { "mN", "n1", RoadClass::Street, {} }, { "cN3", "n3", RoadClass::Street, { 42.3f, -170, 56, -215 } },
            { "cE", "e", RoadClass::Street, {} }, { "cW", "w", RoadClass::Street, {} },
            { "nw", "n1", RoadClass::Street, {} }, { "n1", "n3", RoadClass::Street, {} }, { "n3", "ne", RoadClass::Street, {} },
            { "ne", "e", RoadClass::Street, {} }, { "e", "se", RoadClass::Street, {} }, { "se", "s", RoadClass::Street, {} },
            { "s", "sw", RoadClass::Street, {} }, { "sw", "w", RoadClass::Street, {} }, { "w", "nw", RoadClass::Street, {} },
            // Spokes into the countryside.
            { "n1", "JN", RoadClass::Highway, { -20, -350, -75, -460, -65, -590 } },
            { "e", "JE", RoadClass::Highway, { 370, 40, 500, -30, 620, -12 } },
            { "w", "JW", RoadClass::Highway, { -360, 30, -500, 92, -640, 80 } },
            { "s", "JS", RoadClass::Highway, { 10, 390, -62, 530, -22, 670 } },
            // The orbital highway.
            { "JN", "JNE", RoadClass::Highway, { 140, -780, 420, -700 }, true },
            { "JNE", "JE", RoadClass::Highway, { 760, -430, 690, -200 }, true },
            { "JE", "JSE", RoadClass::Highway, { 770, 250, 690, 480 }, true },
            { "JSE", "JS", RoadClass::Highway, { 420, 810, 180, 735 }, true },
            { "JS", "JSW", RoadClass::Highway, { -300, 845, -520, 760 }, true },
            { "JSW", "JW", RoadClass::Highway, { -830, 450, -705, 220 }, true },
            { "JW", "JNW", RoadClass::Highway, { -850, -180, -760, -420 }, true },
            { "JNW", "JN", RoadClass::Highway, { -520, -720, -330, -670 }, true },
            // Hairpin pass, ridge road, cliff descent, north-west descent.
            { "JN", "pass", RoadClass::Mountain, {
                -165, -860, -110, -965, -135, -1055, -290, -1085, -440, -1110, -500, -1165, -445, -1215, -280, -1215,
                -120, -1245, -62, -1300, -122, -1352, -290, -1352, -430, -1385, -490, -1442, -435, -1492, -290, -1495,
                -175, -1525, -122, -1590, -185, -1645, -320, -1655, -385, -1720, -340, -1790 } },
            { "pass", "summit", RoadClass::Mountain, { -110, -1850, 90, -1935, 300, -1880, 470, -1965, 620, -1945 } },
            { "summit", "cliff", RoadClass::Mountain, { 850, -1790, 900, -1690, 790, -1590, 830, -1500 } },
            { "cliff", "JNE", RoadClass::Mountain, { 1010, -1330, 930, -1220, 770, -1190, 745, -1090, 850, -990, 800, -870, 690, -780 } },
            { "pass", "F1", RoadClass::Mountain, {
                -430, -1895, -640, -1965, -860, -1860, -1055, -1660, -980, -1500, -1040, -1360, -1230, -1290,
                -1300, -1150, -1250, -1020, -1340, -920 } },
            // Forest, rocky country, lakes and the eastern valley.
            { "F1", "JNW", RoadClass::Rural, { -1270, -730, -1090, -700, -980, -790, -820, -700 } },
            { "F1", "F2", RoadClass::Rural, { -1640, -720, -1545, -470, -1710, -240, -1560, -40 } },
            { "F2", "JW", RoadClass::Rural, { -1330, 250, -1160, 180, -1050, 50, -900, 95 } },
            { "F2", "R1", RoadClass::Rural, { -1660, 340, -1555, 560, -1700, 750 } },
            { "R1", "JSW", RoadClass::Rural, { -1230, 975, -1040, 830, -860, 775 } },
            { "R1", "L1", RoadClass::Rural, { -1360, 1150, -1110, 1370, -890, 1270, -630, 1455 } },
            { "L1", "L2", RoadClass::Rural, { -60, 1560, 230, 1590 } },
            { "L1", "JS", RoadClass::Rural, { -240, 1270, -150, 1030, -190, 900 } },
            { "L2", "JSE", RoadClass::Rural, { 600, 1280, 610, 960 } },
            { "JE", "V1", RoadClass::Rural, { 880, 90, 1040, 45, 1160, -55 } },
            { "V1", "cliff", RoadClass::Rural, { 1330, -400, 1220, -690, 1330, -990, 1190, -1230, 1120, -1400 } },
            { "V1", "L2", RoadClass::Rural, { 1310, 210, 1360, 600, 1270, 960, 1230, 1300, 1000, 1470, 760, 1530 } },
        };

        Network net;
        std::map<std::string, int> byName;
        for (const N& n : nodeList)
        {
            const float y = n.y >= 0.0f ? n.y : std::max(4.6f, naturalHeight(noise, n.x, n.z));
            byName[n.name] = static_cast<int>(net.nodes.size());
            net.nodes.push_back({ n.x, n.z, y, n.y >= 0.0f, 0 });
        }
        for (const Spec& s : specs) { ++net.nodes[byName.at(s.from)].degree; ++net.nodes[byName.at(s.to)].degree; }

        // Geometry: centripetal Catmull-Rom through the control points, resampled every 4 m.
        struct P { float x, z; };
        std::vector<std::vector<P>> paths;
        for (const Spec& s : specs)
        {
            const Node& a = net.nodes[byName.at(s.from)];
            const Node& b = net.nodes[byName.at(s.to)];
            std::vector<P> c{ { a.x, a.z } };
            for (std::size_t i = 0; i + 1 < s.via.size(); i += 2) c.push_back({ s.via[i], s.via[i + 1] });
            c.push_back({ b.x, b.z });
            std::vector<P> dense;
            for (std::size_t i = 0; i + 1 < c.size(); ++i)
            {
                const P p1 = c[i], p2 = c[i + 1];
                const P p0 = i > 0 ? c[i - 1] : P{ 2 * p1.x - p2.x, 2 * p1.z - p2.z };
                const P p3 = i + 2 < c.size() ? c[i + 2] : P{ 2 * p2.x - p1.x, 2 * p2.z - p1.z };
                auto knot = [](P u, P v, float t) { return t + std::max(0.01f, std::sqrt(std::hypot(v.x - u.x, v.z - u.z))); };
                const float t0 = 0, t1 = knot(p0, p1, t0), t2 = knot(p1, p2, t1), t3 = knot(p2, p3, t2);
                const int steps = std::max(8, static_cast<int>(std::hypot(p2.x - p1.x, p2.z - p1.z)));
                for (int k = 0; k < steps; ++k)
                {
                    const float t = t1 + (t2 - t1) * static_cast<float>(k) / steps;
                    auto lp = [](P u, P v, float ta, float tb, float tt) {
                        const float w = (tt - ta) / (tb - ta);
                        return P{ u.x + (v.x - u.x) * w, u.z + (v.z - u.z) * w };
                    };
                    const P a1 = lp(p0, p1, t0, t1, t), a2 = lp(p1, p2, t1, t2, t), a3 = lp(p2, p3, t2, t3, t);
                    dense.push_back(lp(lp(a1, a2, t0, t2, t), lp(a2, a3, t1, t3, t), t1, t2, t));
                }
            }
            dense.push_back(c.back());
            float total = 0;
            std::vector<float> acc(dense.size(), 0.0f);
            for (std::size_t i = 1; i < dense.size(); ++i)
                acc[i] = total += std::hypot(dense[i].x - dense[i - 1].x, dense[i].z - dense[i - 1].z);
            const int n = std::max(3, static_cast<int>(std::ceil(total / 4.0f)) + 1);
            std::vector<P> even;
            std::size_t j = 1;
            for (int i = 0; i < n; ++i)
            {
                const float d = total * i / (n - 1);
                while (j + 1 < dense.size() && acc[j] < d) ++j;
                const float w = (d - acc[j - 1]) / std::max(1e-5f, acc[j] - acc[j - 1]);
                even.push_back({ mix(dense[j - 1].x, dense[j].x, w), mix(dense[j - 1].z, dense[j].z, w) });
            }
            paths.push_back(std::move(even));
        }

        // Junction heights must be reachable within each road's gradient limit.
        std::vector<float> lengths;
        for (const auto& p : paths)
        {
            float t = 0;
            for (std::size_t i = 1; i < p.size(); ++i) t += std::hypot(p[i].x - p[i - 1].x, p[i].z - p[i - 1].z);
            lengths.push_back(t);
        }
        for (int it = 0; it < 200; ++it)
            for (std::size_t e = 0; e < specs.size(); ++e)
            {
                Node& a = net.nodes[byName.at(specs[e].from)];
                Node& b = net.nodes[byName.at(specs[e].to)];
                const float limit = 0.9f * kMaxGrade[static_cast<int>(specs[e].cls)] * std::max(4.0f, lengths[e] - 28.0f);
                const float excess = std::fabs(b.y - a.y) - limit;
                if (excess <= 0.0f) continue;
                const float s = b.y > a.y ? 1.0f : -1.0f;
                if (a.fixed && !b.fixed) b.y -= s * excess;
                else if (b.fixed && !a.fixed) a.y += s * excess;
                else if (!a.fixed) { a.y += s * excess * 0.5f; b.y -= s * excess * 0.5f; }
            }

        for (std::size_t e = 0; e < specs.size(); ++e)
        {
            const auto& p = paths[e];
            const int n = static_cast<int>(p.size());
            const Spec& spec = specs[e];
            const int ia = byName.at(spec.from), ib = byName.at(spec.to);
            const float y0 = net.nodes[ia].y, y1 = net.nodes[ib].y;
            const float g = kMaxGrade[static_cast<int>(spec.cls)];
            std::vector<float> s(n, 0.0f), raw(n), y(n);
            for (int i = 1; i < n; ++i) s[i] = s[i - 1] + std::hypot(p[i].x - p[i - 1].x, p[i].z - p[i - 1].z);
            const float L = s[n - 1];
            // Level for 12 m at each junction: gradient is measured on the remaining length.
            std::vector<float> u(n);
            for (int i = 0; i < n; ++i) u[i] = std::clamp(s[i] - 12.0f, 0.0f, std::max(0.0f, L - 24.0f));
            const float U = std::max(1.0f, L - 24.0f);
            for (int i = 0; i < n; ++i) raw[i] = std::max(4.6f, naturalHeight(noise, p[i].x, p[i].z));
            for (int pass = 0; pass < 3; ++pass)
            {
                std::vector<float> tmp = raw;
                for (int i = 0; i < n; ++i)
                {
                    float sum = 0, w = 0;
                    for (int k = -8; k <= 8; ++k)
                    {
                        const float ww = 9.0f - std::abs(k);
                        sum += tmp[std::clamp(i + k, 0, n - 1)] * ww; w += ww;
                    }
                    raw[i] = sum / w;
                }
            }
            for (int i = 0; i < n; ++i)
            {
                float lo = -1e9f, hi = 1e9f;
                for (int k = 0; k < n; ++k)
                {
                    const float d = g * std::fabs(u[i] - u[k]);
                    hi = std::min(hi, raw[k] + d);
                    lo = std::max(lo, raw[k] - d);
                }
                const float v = 0.5f * (lo + hi);
                const float cLo = std::max(y0 - g * u[i], y1 - g * (U - u[i]));
                const float cHi = std::min(y0 + g * u[i], y1 + g * (U - u[i]));
                y[i] = cLo <= cHi ? std::clamp(v, cLo, cHi) : mix(y0, y1, u[i] / U);
            }
            for (int pass = 0; pass < 6; ++pass)
                for (int i = 1; i + 1 < n; ++i)
                    if (u[i] > 0.0f && u[i] < U) y[i] = 0.25f * y[i - 1] + 0.5f * y[i] + 0.25f * y[i + 1];
            y[0] = y0; y[n - 1] = y1;

            Edge edge{ ia, ib, static_cast<int>(net.samples.size()), n, L };
            std::vector<float> bank(n, 0.0f);
            const float hw = kHalfWidth[static_cast<int>(spec.cls)];
            for (int i = 0; i < n; ++i)
            {
                const P a = p[std::max(0, i - 1)], b = p[std::min(n - 1, i + 1)];
                const float l = std::max(1e-4f, std::hypot(b.x - a.x, b.z - a.z));
                Sample smp{ p[i].x, y[i], p[i].z, (b.x - a.x) / l, (b.z - a.z) / l, hw, 0.0f, spec.cls, false };
                net.samples.push_back(smp);
                net.edgeOfSample.push_back(static_cast<int>(e));
            }
            // Superelevation from curvature, smoothed, and flat near junctions.
            for (int i = 1; i + 1 < n; ++i)
            {
                const Sample& a = net.samples[edge.first + i - 1];
                const Sample& b = net.samples[edge.first + i + 1];
                const float turn = a.tx * b.tz - a.tz * b.tx;          // >0 turns towards +right
                const float ds = std::max(1.0f, s[i + 1] - s[i - 1]);
                if (spec.cls != RoadClass::Street) bank[i] = std::clamp(turn / ds * 2.2f, -0.055f, 0.055f);
            }
            for (int i = 0; i < n; ++i)
            {
                float sum = 0; int c = 0;
                for (int k = -4; k <= 4; ++k) { sum += bank[std::clamp(i + k, 0, n - 1)]; ++c; }
                Sample& q = net.samples[edge.first + i];
                const float taper = sstep(10.0f, 36.0f, std::min(s[i], L - s[i]));
                q.bank = sum / c * taper;              // right edge offset = -bank * halfWidth
                const float nat = naturalHeight(noise, q.x, q.z);
                q.bridge = nat < 0.8f || q.y - nat > 9.0f;
            }
            net.edges.push_back(edge);
        }

        // Grand tour: the orbital highway, in order.
        for (std::size_t e = 0; e < specs.size(); ++e)
            if (specs[e].tour)
                for (int i = 0; i + 1 < net.edges[e].count; ++i) net.tour.push_back(net.edges[e].first + i);

        float mnx = 1e9f, mnz = 1e9f, mxx = -1e9f, mxz = -1e9f;
        for (const Sample& q : net.samples)
        {
            mnx = std::min(mnx, q.x); mxx = std::max(mxx, q.x);
            mnz = std::min(mnz, q.z); mxz = std::max(mxz, q.z);
        }
        net.gx0 = static_cast<int>(std::floor((mnx - Network::kReach) / Network::kCell));
        net.gz0 = static_cast<int>(std::floor((mnz - Network::kReach) / Network::kCell));
        net.gw = static_cast<int>(std::floor((mxx + Network::kReach) / Network::kCell)) - net.gx0 + 1;
        net.gh = static_cast<int>(std::floor((mxz + Network::kReach) / Network::kCell)) - net.gz0 + 1;
        net.cells.resize(static_cast<std::size_t>(net.gw) * net.gh);
        for (const Edge& e : net.edges)
            for (int i = e.first; i + 1 < e.first + e.count; ++i)
            {
                const Sample &a = net.samples[i], &b = net.samples[i + 1];
                const int i0 = static_cast<int>(std::floor((std::min(a.x, b.x) - Network::kReach) / Network::kCell)) - net.gx0;
                const int i1 = static_cast<int>(std::floor((std::max(a.x, b.x) + Network::kReach) / Network::kCell)) - net.gx0;
                const int j0 = static_cast<int>(std::floor((std::min(a.z, b.z) - Network::kReach) / Network::kCell)) - net.gz0;
                const int j1 = static_cast<int>(std::floor((std::max(a.z, b.z) + Network::kReach) / Network::kCell)) - net.gz0;
                for (int j = std::max(0, j0); j <= std::min(net.gh - 1, j1); ++j)
                    for (int k = std::max(0, i0); k <= std::min(net.gw - 1, i1); ++k)
                        net.cells[static_cast<std::size_t>(j * net.gw + k)].push_back(i);
            }
        for (const Landmark& l : kLandmarks)
        {
            float longH = 0, wideH = 0;
            if (l.type == Site::Viewpoint) { longH = 13.0f; wideH = 6.0f; }
            if (l.type == Site::Parking) { longH = 20.0f; wideH = 11.0f; }
            if (l.type == Site::SkidPad) { longH = 46.0f; wideH = 28.0f; }

            // Snap to the road. Paved sites also need a straight, evenly graded stretch whose pad
            // touches no other piece of road, so search around the hint for the best one.
            int best = -1; float bestScore = 1e18f, bestSide = 1.0f, bestSlope = 0.0f;
            for (std::size_t i = 0; i < net.samples.size(); ++i)
            {
                const Sample& q = net.samples[i];
                const float d = std::hypot(q.x - l.x, q.z - l.z);
                if (q.bridge || d > (longH > 0.0f ? 320.0f : 400.0f) || d >= bestScore) continue;
                float side = ((l.x - q.x) * -q.tz + (l.z - q.z) * q.tx) >= 0.0f ? 1.0f : -1.0f;
                if (longH <= 0.0f) { best = static_cast<int>(i); bestScore = d; bestSide = side; continue; }

                const Edge& E = net.edges[static_cast<std::size_t>(net.edgeOfSample[i])];
                const int n = static_cast<int>(longH / 4.0f) + 1, at = static_cast<int>(i);
                if (at - n < E.first + 3 || at + n >= E.first + E.count - 3) continue;
                const float slope = (net.samples[at + n].y - net.samples[at - n].y) / (8.0f * n);
                float bend = 0.0f, hump = 0.0f;
                for (int k = -n; k <= n; ++k)
                {
                    const Sample& r = net.samples[at + k];
                    const float along = (r.x - q.x) * q.tx + (r.z - q.z) * q.tz;
                    bend = std::max(bend, std::fabs((r.x - q.x) * -q.tz + (r.z - q.z) * q.tx));
                    hump = std::max(hump, std::fabs(r.y - (q.y + slope * along)));
                }
                if (bend > 0.55f || hump > 0.06f) continue;
                const float score = d + std::fabs(slope) * 300.0f;
                if (score >= bestScore) continue;
                for (int attempt = 0; attempt < 2; ++attempt, side = -side)
                {
                    const float off = side * (q.hw - 0.6f + wideH);
                    const float cx = q.x - q.tz * off, cz = q.z + q.tx * off;
                    bool free = cityDistance(cx, cz) > longH + 10.0f;
                    for (std::size_t j = 0; free && j < net.samples.size(); ++j)
                    {
                        const Sample& r = net.samples[j];
                        if (std::abs(static_cast<int>(j) - at) <= n + 8 && net.edgeOfSample[j] == net.edgeOfSample[i]) continue;
                        const float dx = r.x - cx, dz = r.z - cz;
                        const float gap = std::hypot(std::max(0.0f, std::fabs(dx * q.tx + dz * q.tz) - longH),
                                                     std::max(0.0f, std::fabs(dz * q.tx - dx * q.tz) - wideH));
                        if (gap < r.hw + 3.0f) free = false;
                    }
                    if (free) { best = at; bestScore = score; bestSide = side; bestSlope = slope; break; }
                }
            }
            if (best < 0) continue;                        // no suitable stretch near this hint
            const Sample& q = net.samples[best];
            net.sites.push_back({ l.type, best, q.x, q.y, q.z, q.tx, q.tz, bestSide, q.hw, l.name });
            if (longH > 0.0f)
            {
                const float off = bestSide * (q.hw - 0.6f + wideH);   // overlaps the road edge, so no ditch
                net.pads.push_back({ q.x - q.tz * off, q.z + q.tx * off, q.y, bestSlope, q.tx, q.tz, longH, wideH });
            }
        }
        return net;
    }

    // Distance outside a pad's rectangle (0 inside).
    inline float padDistance(const Pad& p, float x, float z) noexcept
    {
        const float dx = x - p.cx, dz = z - p.cz;
        return std::hypot(std::max(0.0f, std::fabs(dx * p.tx + dz * p.tz) - p.halfLong),
                          std::max(0.0f, std::fabs(dz * p.tx - dx * p.tz) - p.halfWide));
    }

    inline float padHeight(const Pad& p, float x, float z) noexcept
    {
        return p.y + p.slope * std::clamp((x - p.cx) * p.tx + (z - p.cz) * p.tz, -p.halfLong, p.halfLong);
    }

    // One immutable network per seed, built on first use.
    inline const Network& network(const NoiseField& noise, std::uint64_t seed)
    {
        thread_local std::uint64_t lastSeed = 0;
        thread_local const Network* last = nullptr;
        if (last && lastSeed == seed) return *last;
        static std::mutex mutex;
        static std::map<std::uint64_t, std::unique_ptr<Network>> built;
        std::lock_guard<std::mutex> lock(mutex);
        auto& slot = built[seed];
        if (!slot) slot = std::make_unique<Network>(buildNetwork(noise));
        lastSeed = seed;
        last = slot.get();
        return *last;
    }

}
