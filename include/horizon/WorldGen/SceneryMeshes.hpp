/**
 * @file SceneryMeshes.hpp
 * @brief Procedural scenery mesh builder and material swatch helpers.
 */
#pragma once
// Phase 9 procedural scenery meshes: buildings, road furniture and extra vegetation.
// No asset files are needed. Every part takes its colour from one 8x8 palette texture, so a
// chunk's static scenery can be merged into a single mesh and drawn with one material.
//
// Model space: +Y up, +Z forward (buildings face the road along +Z), +X right, metres.

#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/WorldGen/SceneryKinds.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace horizon::worldgen::scenery
{
    /// @brief Public enum Swatch declared in SceneryMeshes.hpp.
    enum Swatch : int
    {
        Bark, DarkWood, PaleWood, LeafDark, LeafMid, LeafLight, Stone, Concrete,
        White, Cream, Ochre, Terracotta, Slate, RoofRed, Glass, WarmGlass,
        Metal, Galvanised, Yellow, Black, SignGreen, Sandstone, CactusGreen, Moss,
        BarnRed, Rust, Wire, LampWarm, Reflector, PlasterBlue, SwatchCount
    };

    inline std::shared_ptr<TextureData> createPaletteTexture()
    {
        static const std::uint8_t kColours[SwatchCount][3] = {
            {  84,  62,  44 }, {  92,  64,  40 }, { 158, 122,  82 }, {  48,  84,  34 },
            {  74, 112,  42 }, { 112, 140,  52 }, { 128, 124, 116 }, { 176, 172, 164 },
            { 224, 222, 214 }, { 214, 198, 164 }, { 190, 142,  82 }, { 164,  82,  54 },
            {  76,  82,  92 }, { 140,  48,  40 }, {  40,  52,  66 }, { 236, 196, 110 },
            {  98, 102, 108 }, { 164, 170, 176 }, { 232, 188,  36 }, {  28,  28,  30 },
            {  34,  96,  70 }, { 184, 138,  92 }, {  78, 122,  70 }, {  86, 104,  52 },
            { 146,  58,  42 }, { 142,  86,  54 }, {  46,  46,  50 }, { 255, 226, 160 },
            { 214,  46,  34 }, { 128, 152, 168 }
        };
        auto tex = std::make_shared<TextureData>();
        tex->name = "horizon_scenery_palette";
        tex->width = 8;
        tex->height = 8;
        tex->channels = 4;
        tex->pixels.assign(8u * 8u * 4u, 255);
        for (int i = 0; i < SwatchCount; ++i)
            for (int c = 0; c < 3; ++c)
                tex->pixels[static_cast<std::size_t>(i * 4 + c)] = kColours[i][c];
        return tex;
    }

    /// @brief Public struct Builder declared in SceneryMeshes.hpp.
    struct Builder
    {
        std::vector<Vertex> verts;

        // Triangle wound so that its front face points towards `outward`.
        void tri(const Vec3& a, Vec3 b, Vec3 c, const Vec3& outward, int swatch)
        {
            Vec3 n = (b - a).cross(c - a);
            if (n.dot(outward) < 0.0f) { const Vec3 t = b; b = c; c = t; n = n * -1.0f; }
            n = n.normalized();
            const float u = (static_cast<float>(swatch % 8) + 0.5f) / 8.0f;
            const float v = (static_cast<float>(swatch / 8) + 0.5f) / 8.0f;
            for (const Vec3* p : { &a, static_cast<const Vec3*>(&b), static_cast<const Vec3*>(&c) })
                verts.push_back(Vertex{ p->x, p->y, p->z, n.x, n.y, n.z, u, v });
        }

        void quad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& outward, int swatch)
        {
            tri(a, b, c, outward, swatch);
            tri(a, c, d, outward, swatch);
        }

        // Box from half-extent axes, so it can be tilted.
        void box(const Vec3& c, const Vec3& x, const Vec3& y, const Vec3& z, int swatch, bool bottom = false)
        {
            const Vec3 p000 = c - x - y - z, p100 = c + x - y - z, p010 = c - x + y - z, p110 = c + x + y - z;
            const Vec3 p001 = c - x - y + z, p101 = c + x - y + z, p011 = c - x + y + z, p111 = c + x + y + z;
            quad(p100, p110, p111, p101, x, swatch);
            quad(p000, p001, p011, p010, x * -1.0f, swatch);
            quad(p010, p011, p111, p110, y, swatch);
            if (bottom) quad(p000, p100, p101, p001, y * -1.0f, swatch);
            quad(p001, p101, p111, p011, z, swatch);
            quad(p000, p010, p110, p100, z * -1.0f, swatch);
        }

        void box(float cx, float cy, float cz, float hx, float hy, float hz, int swatch)
        {
            box(Vec3(cx, cy, cz), Vec3(hx, 0, 0), Vec3(0, hy, 0), Vec3(0, 0, hz), swatch);
        }

        // Tapered tube between two points.
        void tube(const Vec3& from, const Vec3& to, float r0, float r1, int sides, int swatch, int capSwatch = -1)
        {
            const Vec3 axis = (to - from).normalized();
            const Vec3 helper = (std::fabs(axis.y) < 0.9f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
            const Vec3 s = axis.cross(helper).normalized();
            const Vec3 t = axis.cross(s).normalized();
            for (int i = 0; i < sides; ++i)
            {
                const float a0 = 6.2831853f * static_cast<float>(i) / static_cast<float>(sides);
                const float a1 = 6.2831853f * static_cast<float>(i + 1) / static_cast<float>(sides);
                const Vec3 d0 = s * std::cos(a0) + t * std::sin(a0);
                const Vec3 d1 = s * std::cos(a1) + t * std::sin(a1);
                quad(from + d0 * r0, from + d1 * r0, to + d1 * r1, to + d0 * r1, d0 + d1, swatch);
                const int cap = (capSwatch >= 0) ? capSwatch : swatch;
                if (r1 > 0.01f) tri(to, to + d0 * r1, to + d1 * r1, axis, cap);
                if (capSwatch >= 0 && r0 > 0.01f) tri(from, from + d0 * r0, from + d1 * r0, axis * -1.0f, cap);
            }
        }

        // Lumpy leaf mass: an octahedron subdivided `detail` times, pushed about per vertex.
        void blob(const Vec3& c, float rx, float ry, float rz, int detail, int swatch, float roughness)
        {
            const Vec3 o[6] = { Vec3(1,0,0), Vec3(-1,0,0), Vec3(0,1,0), Vec3(0,-1,0), Vec3(0,0,1), Vec3(0,0,-1) };
            const int faces[8][3] = { {0,2,4}, {4,2,1}, {1,2,5}, {5,2,0}, {0,4,3}, {4,1,3}, {1,5,3}, {5,0,3} };
            auto at = [&](const Vec3& d) {
                const float k = std::sin(d.x * 12.9f + d.y * 78.2f + d.z * 37.7f + c.x * 5.1f + c.y * 3.3f) * 43758.5f;
                const float j = 1.0f + (k - std::floor(k) - 0.5f) * roughness;
                return c + Vec3(d.x * rx * j, d.y * ry * j, d.z * rz * j);
            };
            struct Split
            {
                static void run(const Vec3& a, const Vec3& b, const Vec3& cc, int depth, std::vector<Vec3>& out)
                {
                    if (depth == 0) { out.push_back(a); out.push_back(b); out.push_back(cc); return; }
                    const Vec3 ab = (a + b).normalized(), bc = (b + cc).normalized(), ca = (cc + a).normalized();
                    run(a, ab, ca, depth - 1, out); run(ab, b, bc, depth - 1, out);
                    run(ca, bc, cc, depth - 1, out); run(ab, bc, ca, depth - 1, out);
                }
            };
            std::vector<Vec3> dirs;
            for (const auto& f : faces) Split::run(o[f[0]], o[f[1]], o[f[2]], detail, dirs);
            for (std::size_t i = 0; i + 2 < dirs.size(); i += 3)
                tri(at(dirs[i]), at(dirs[i + 1]), at(dirs[i + 2]), dirs[i] + dirs[i + 1] + dirs[i + 2], swatch);
        }

        // Pitched roof with its ridge along X, plus the two gable ends.
        void gable(float halfW, float halfD, float eaveY, float ridgeY, float overhang, int roof, int wall)
        {
            const float w = halfW + overhang, d = halfD + overhang;
            const float low = eaveY - 0.12f;
            quad(Vec3(-w, low, d), Vec3(w, low, d), Vec3(w, ridgeY, 0), Vec3(-w, ridgeY, 0), Vec3(0, 1, 1), roof);
            quad(Vec3(-w, low, -d), Vec3(-w, ridgeY, 0), Vec3(w, ridgeY, 0), Vec3(w, low, -d), Vec3(0, 1, -1), roof);
            quad(Vec3(-w, low, d), Vec3(-w, ridgeY, 0), Vec3(w, ridgeY, 0), Vec3(w, low, d), Vec3(0, -1, -1), Swatch::DarkWood);
            quad(Vec3(-w, low, -d), Vec3(w, low, -d), Vec3(w, ridgeY, 0), Vec3(-w, ridgeY, 0), Vec3(0, -1, 1), Swatch::DarkWood);
            for (float s : { -1.0f, 1.0f })
                tri(Vec3(s * halfW, eaveY, halfD), Vec3(s * halfW, eaveY, -halfD), Vec3(s * halfW, ridgeY - 0.1f, 0), Vec3(s, 0, 0), wall);
        }
    };

    // `variant` (0..3) picks wall and roof colours for buildings.
    inline std::vector<Vertex> buildModel(Kind kind, int variant)
    {
        Builder b;
        const int v = variant & 3;
        switch (kind)
        {
        case Kind::House:
        case Kind::Barn:
        case Kind::Cabin:
        {
            const bool barn = kind == Kind::Barn, cabin = kind == Kind::Cabin;
            const float hw = barn ? 4.5f : 3.3f, hd = barn ? 3.4f : 2.6f, eave = barn ? 3.6f : 2.8f;
            const int walls[4] = { Cream, Ochre, White, PlasterBlue };
            const int roofs[4] = { Terracotta, Slate, RoofRed, Rust };
            const int wall = barn ? BarnRed : (cabin ? (v < 2 ? DarkWood : PaleWood) : walls[v]);
            const int roof = barn ? Rust : (cabin ? Slate : roofs[(v + 1) & 3]);
            b.box(0, -1.7f, 0, hw + 0.12f, 1.82f, hd + 0.12f, Stone);                 // plinth
            b.box(0, eave * 0.5f, 0, hw, eave * 0.5f, hd, wall);
            b.gable(hw, hd, eave, eave + (cabin ? 2.3f : 1.8f), 0.45f, roof, wall);
            b.box(barn ? 0.0f : -1.1f, barn ? 1.35f : 1.05f, hd + 0.02f, barn ? 1.3f : 0.55f, barn ? 1.3f : 1.0f, 0.05f, DarkWood);
            if (!barn)
            {
                for (float x : { 0.7f, 2.1f })
                {
                    b.box(x, 1.6f, hd + 0.02f, 0.52f, 0.55f, 0.04f, White);
                    b.box(x, 1.6f, hd + 0.05f, 0.42f, 0.45f, 0.03f, (v & 1) ? WarmGlass : Glass);
                }
                for (float x : { -hw - 0.02f, hw + 0.02f }) b.box(x, 1.6f, 0.0f, 0.04f, 0.5f, 0.6f, Glass);
                b.box(hw * 0.6f, eave + 1.5f, -0.5f, 0.28f, 0.8f, 0.28f, Stone);      // chimney
            }
            if (cabin)
                for (float y = 0.35f; y < eave; y += 0.55f)
                    b.box(0, y, 0, hw + 0.06f, 0.06f, hd + 0.06f, DarkWood);          // log courses
            break;
        }
        case Kind::Shelter:
            b.box(0, -1.3f, 0, 2.5f, 1.38f, 1.7f, Stone);
            for (float x : { -2.2f, 2.2f }) for (float z : { -1.4f, 1.4f }) b.box(x, 1.25f, z, 0.11f, 1.25f, 0.11f, DarkWood);
            b.box(0, 1.2f, -1.45f, 2.2f, 1.0f, 0.07f, PaleWood);
            b.gable(2.3f, 1.55f, 2.5f, 3.35f, 0.3f, Slate, DarkWood);
            b.box(0, 0.5f, -1.0f, 1.8f, 0.07f, 0.3f, PaleWood);
            break;
        case Kind::Ruin:
        {
            b.box(0, -1.4f, 0, 3.4f, 1.45f, 2.8f, Sandstone);
            const float heights[4][4] = { { 2.6f, 1.1f, 1.9f, 0.6f }, { 0.7f, 2.2f, 2.8f, 1.3f },
                                          { 1.8f, 0.5f, 1.0f, 2.4f }, { 2.9f, 1.7f, 0.4f, 1.2f } };
            for (int i = 0; i < 4; ++i)
            {
                const float x = -2.4f + 1.6f * static_cast<float>(i);
                b.box(x, heights[v][i] * 0.5f, -2.3f, 0.82f, heights[v][i] * 0.5f, 0.3f, Sandstone);
                b.box(x, heights[(v + 2) & 3][i] * 0.3f, 2.3f, (i == 1) ? 0.0f : 0.82f, heights[(v + 2) & 3][i] * 0.3f, 0.3f, Sandstone);
            }
            b.box(-3.0f, 1.0f, -0.4f, 0.3f, 1.0f, 1.6f, Sandstone);
            b.box(3.0f, 0.55f, 0.6f, 0.3f, 0.55f, 1.4f, Sandstone);
            b.blob(Vec3(1.2f, 0.2f, 0.5f), 0.9f, 0.45f, 0.8f, 0, Sandstone, 0.6f);
            break;
        }
        case Kind::Fence:
            for (float z : { -2.0f, 0.0f, 2.0f }) b.box(0, 0.45f, z, 0.07f, 0.65f, 0.07f, DarkWood);
            for (float y : { 0.5f, 0.88f }) b.box(0, y, 0, 0.03f, 0.065f, 2.0f, PaleWood);
            break;
        case Kind::Pole:
            b.tube(Vec3(0, -0.6f, 0), Vec3(0, 7.3f, 0), 0.17f, 0.11f, 6, DarkWood);
            b.box(0, 6.92f, 0, 0.75f, 0.06f, 0.07f, DarkWood);
            for (float x : { -0.62f, 0.62f }) b.box(x, 7.06f, 0, 0.05f, 0.09f, 0.05f, Glass);
            break;
        case Kind::Wire:
        {
            // Unit length along +Z; the instance scales Z to the span. Sags towards the middle.
            const float z[4] = { 0.0f, 0.28f, 0.72f, 1.0f }, y[4] = { 0.0f, -0.42f, -0.42f, 0.0f };
            for (float x : { -0.62f, 0.62f })
                for (int i = 0; i < 3; ++i)
                {
                    const Vec3 a(x, y[i], z[i]), c(x, y[i + 1], z[i + 1]);
                    b.box((a + c) * 0.5f, Vec3(0.018f, 0, 0), Vec3(0, 0.018f, 0), (c - a) * 0.5f, Wire, true);
                }
            break;
        }
        case Kind::Delineator:
            b.box(0, 0.45f, 0, 0.06f, 0.55f, 0.06f, White);
            b.box(0, 0.82f, 0, 0.067f, 0.09f, 0.067f, Reflector);
            break;
        case Kind::Guardrail:
            for (float z : { -1.5f, 0.5f }) b.box(0, 0.3f, z, 0.05f, 0.5f, 0.07f, Metal);
            b.box(0, 0.68f, 0, 0.045f, 0.15f, 2.02f, Galvanised);
            b.box(0, 0.68f, 0, 0.06f, 0.03f, 2.02f, Metal);
            break;
        case Kind::WarningSign:
            b.box(0, 0.8f, 0, 0.05f, 0.95f, 0.05f, Metal);
            b.box(Vec3(0, 2.05f, 0.06f), Vec3(0.42f, 0.42f, 0), Vec3(-0.42f, 0.42f, 0), Vec3(0, 0, 0.025f), Black, true);
            b.box(Vec3(0, 2.05f, 0.06f), Vec3(0.36f, 0.36f, 0), Vec3(-0.36f, 0.36f, 0), Vec3(0, 0, 0.03f), Yellow, true);
            b.box(0, 2.07f, 0.06f, 0.05f, 0.22f, 0.04f, Black);
            b.box(0, 1.73f, 0.06f, 0.05f, 0.05f, 0.04f, Black);
            break;
        case Kind::DirectionBoard:
            for (float x : { -1.2f, 1.2f }) b.box(x, 1.3f, 0, 0.07f, 1.5f, 0.07f, Metal);
            b.box(0, 2.6f, 0.09f, 1.6f, 0.75f, 0.04f, White);
            b.box(0, 2.6f, 0.09f, 1.52f, 0.67f, 0.05f, SignGreen);
            for (float y : { 2.9f, 2.55f, 2.2f }) b.box(-0.25f, y, 0.09f, 0.85f, 0.07f, 0.06f, White);
            b.box(1.05f, 2.55f, 0.09f, 0.16f, 0.4f, 0.06f, White);
            break;
        case Kind::Milestone:
            b.box(0, 0.22f, 0, 0.19f, 0.34f, 0.11f, White);
            b.box(0, 0.62f, 0, 0.19f, 0.09f, 0.11f, Yellow);
            break;
        case Kind::Bench:
            for (float x : { -0.8f, 0.8f }) b.box(x, 0.22f, 0, 0.06f, 0.24f, 0.25f, Metal);
            b.box(0, 0.48f, 0, 1.0f, 0.04f, 0.27f, PaleWood);
            b.box(0, 0.86f, -0.27f, 1.0f, 0.14f, 0.035f, PaleWood);
            break;
        case Kind::ViewRail:
            for (float z : { -2.0f, 0.0f, 2.0f }) b.box(0, 0.55f, z, 0.06f, 0.55f, 0.06f, Metal);
            for (float y : { 0.62f, 1.06f }) b.box(0, y, 0, 0.045f, 0.045f, 2.0f, PaleWood);
            break;
        case Kind::Lamp:
            b.tube(Vec3(0, -0.4f, 0), Vec3(0, 4.6f, 0), 0.11f, 0.07f, 6, Metal);
            b.box(0, 4.55f, 0.45f, 0.04f, 0.04f, 0.5f, Metal);
            b.box(0, 4.42f, 0.95f, 0.16f, 0.09f, 0.22f, Metal);
            b.box(0, 4.31f, 0.95f, 0.11f, 0.025f, 0.16f, LampWarm);
            break;
        case Kind::Culvert:
            b.box(0, 0.05f, 0, 0.9f, 0.55f, 0.18f, Concrete);
            b.tube(Vec3(0, 0.0f, 0.12f), Vec3(0, 0.0f, 0.24f), 0.34f, 0.34f, 8, Stone, Black);
            for (float x : { -0.95f, 0.95f }) b.box(x, -0.1f, 0.35f, 0.1f, 0.35f, 0.45f, Concrete);
            break;
        case Kind::DeadTree:
            b.tube(Vec3(0, -0.3f, 0), Vec3(0.15f, 3.6f, 0.05f), 0.24f, 0.09f, 5, Bark);
            b.tube(Vec3(0.1f, 2.2f, 0), Vec3(1.2f, 3.5f, 0.3f), 0.09f, 0.02f, 4, Bark);
            b.tube(Vec3(0.08f, 1.7f, 0), Vec3(-1.0f, 2.8f, -0.4f), 0.10f, 0.02f, 4, Bark);
            b.tube(Vec3(0.13f, 3.0f, 0.04f), Vec3(-0.4f, 4.4f, 0.6f), 0.07f, 0.015f, 4, Bark);
            break;
        case Kind::Log:
            b.tube(Vec3(0, 0.27f, -1.8f), Vec3(0.1f, 0.30f, 1.8f), 0.33f, 0.27f, 7, Bark, PaleWood);
            b.tube(Vec3(0.05f, 0.4f, 0.3f), Vec3(0.7f, 0.95f, 0.8f), 0.10f, 0.05f, 4, Bark, PaleWood);
            b.blob(Vec3(-0.1f, 0.56f, -0.7f), 0.3f, 0.1f, 0.55f, 0, Moss, 0.5f);
            break;
        case Kind::Cactus:
            b.tube(Vec3(0, -0.2f, 0), Vec3(0, 2.6f, 0), 0.27f, 0.22f, 7, CactusGreen);
            b.blob(Vec3(0, 2.6f, 0), 0.22f, 0.2f, 0.22f, 0, CactusGreen, 0.1f);
            b.tube(Vec3(0.2f, 1.1f, 0), Vec3(0.75f, 1.3f, 0), 0.14f, 0.14f, 6, CactusGreen);
            b.tube(Vec3(0.75f, 1.25f, 0), Vec3(0.75f, 2.2f, 0), 0.14f, 0.11f, 6, CactusGreen);
            b.tube(Vec3(-0.2f, 1.5f, 0), Vec3(-0.6f, 1.65f, 0), 0.11f, 0.11f, 5, CactusGreen);
            b.tube(Vec3(-0.6f, 1.6f, 0), Vec3(-0.6f, 2.15f, 0), 0.11f, 0.09f, 5, CactusGreen);
            break;
        default:
            break;
        }
        return std::move(b.verts);
    }

    // Broadleaf tree about 6.5 m tall at scale 1. level 0 = near, 1 = far.
    inline std::vector<Vertex> buildBroadleaf(int level)
    {
        Builder b;
        if (level == 0)
        {
            b.tube(Vec3(0, -0.4f, 0), Vec3(0.05f, 2.7f, 0), 0.30f, 0.17f, 6, Bark);
            b.tube(Vec3(0.02f, 1.9f, 0), Vec3(1.0f, 3.5f, 0.3f), 0.12f, 0.05f, 4, Bark);
            b.tube(Vec3(0.02f, 2.1f, 0), Vec3(-0.9f, 3.6f, -0.4f), 0.11f, 0.05f, 4, Bark);
            b.blob(Vec3(0.0f, 4.6f, 0.0f), 1.9f, 1.7f, 1.9f, 1, LeafMid, 0.45f);
            b.blob(Vec3(1.25f, 3.8f, 0.5f), 1.3f, 1.05f, 1.3f, 1, LeafDark, 0.5f);
            b.blob(Vec3(-1.2f, 3.9f, -0.5f), 1.4f, 1.1f, 1.35f, 1, LeafDark, 0.5f);
            b.blob(Vec3(0.35f, 5.6f, -0.35f), 1.2f, 0.95f, 1.2f, 1, LeafLight, 0.45f);
            b.blob(Vec3(-0.5f, 3.9f, 1.15f), 1.05f, 0.9f, 1.0f, 1, LeafMid, 0.5f);
        }
        else
        {
            b.tube(Vec3(0, -0.4f, 0), Vec3(0, 3.0f, 0), 0.26f, 0.18f, 3, Bark);
            b.blob(Vec3(0.0f, 4.5f, 0.0f), 2.2f, 1.9f, 2.2f, 0, LeafMid, 0.3f);
            b.blob(Vec3(0.2f, 3.8f, 0.2f), 2.1f, 1.0f, 2.1f, 0, LeafDark, 0.3f);
        }
        return std::move(b.verts);
    }
}
