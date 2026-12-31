#include "horizon/WorldGen/WorldRegions.hpp"
#include "horizon/WorldGen/RoadNetwork.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace horizon::worldgen
{
    namespace
    {
        float lerpF(float a, float b, float t) noexcept { return a + (b - a) * t; }
        float smoothstep(float e0, float e1, float x) noexcept
        {
            const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }
    }
}

namespace horizon::worldgen
{
    namespace
    {
        using regions::Network;
        using regions::Sample;

        struct Near { float dist = 1e9f, y = 0, hw = 0, side = 0, tx = 1, tz = 0, px = 0, pz = 0, weighted = 0; regions::RoadClass cls{}; bool bridge = false; };

        // Nearest road plus an inverse-distance blend of every deck height in reach. The blend keeps
        // the ground between two hairpin legs continuous instead of stepping where "nearest" changes.
        Near nearest(const Network& net, float wx, float wz) noexcept
        {
            Near out;
            const auto* cell = net.cell(wx, wz);
            if (!cell) return out;
            float sum = 0, wsum = 0;
            constexpr float kR2 = Network::kReach * Network::kReach;
            for (int i : *cell)
            {
                const Sample &a = net.samples[static_cast<std::size_t>(i)], &b = net.samples[static_cast<std::size_t>(i + 1)];
                const float abx = b.x - a.x, abz = b.z - a.z, l2 = abx * abx + abz * abz;
                if (l2 < 1e-4f) continue;
                const float t = std::clamp(((wx - a.x) * abx + (wz - a.z) * abz) / l2, 0.0f, 1.0f);
                const float px = a.x + abx * t, pz = a.z + abz * t;
                const float d2 = (wx - px) * (wx - px) + (wz - pz) * (wz - pz);
                if (d2 >= kR2) continue;
                const float y = a.y + (b.y - a.y) * t;
                const float w = (1.0f / (d2 + 4.0f) - 1.0f / (kR2 + 4.0f)) * std::sqrt(l2);
                sum += w * y; wsum += w;
                if (d2 < out.dist * out.dist)
                {
                    const float d = std::sqrt(d2), l = std::sqrt(l2);
                    out.dist = d; out.y = y; out.hw = a.hw; out.cls = a.cls;
                    out.tx = abx / l; out.tz = abz / l; out.px = px; out.pz = pz;
                    out.side = (wx - px) * -out.tz + (wz - pz) * out.tx;
                    out.y -= (a.bank + (b.bank - a.bank) * t) * std::clamp(out.side, -a.hw - 1.5f, a.hw + 1.5f);
                    out.bridge = a.bridge && b.bridge;
                }
            }
            out.weighted = wsum > 0 ? sum / wsum : out.y;
            return out;
        }

        RoadType roadTypeFor(regions::RoadClass c) noexcept
        {
            switch (c)
            {
            case regions::RoadClass::Mountain: return RoadType::Mountain;
            case regions::RoadClass::Rural: return RoadType::Forest;
            case regions::RoadClass::Street: return RoadType::Valley;
            default: return RoadType::Highway;
            }
        }

        void appendTri(std::vector<Vertex>& verts, std::vector<Vec3>& colTris,
                       const Vec3& a, const Vec3& b, const Vec3& c,
                       const Vec3& n, float ua, float va, float ub, float vb, float uc, float vc)
        {
            verts.push_back(Vertex{ a.x, a.y, a.z, n.x, n.y, n.z, ua, va });
            verts.push_back(Vertex{ b.x, b.y, b.z, n.x, n.y, n.z, ub, vb });
            verts.push_back(Vertex{ c.x, c.y, c.z, n.x, n.y, n.z, uc, vc });
            colTris.push_back(a); colTris.push_back(b); colTris.push_back(c);
        }
    }

    RoadNetwork::RoadNetwork(const WorldGenConfig& cfg, const NoiseField& noiseField)
        : config(cfg), noise(noiseField)
    {
        buildLoopTable();
    }

    void RoadNetwork::buildLoopTable()
    {
        regions::network(noise, config.seed);       // build the shared network on the calling thread
        loopTable.clear();
        loopCellIndex.clear();
    }

    // The Phase 8 infinite grid is replaced by the authored network; these stay for the header.
    void RoadNetwork::queryArterialEW(float, float, RoadQuery&) const noexcept {}
    void RoadNetwork::queryArterialNS(float, float, RoadQuery&) const noexcept {}

    RoadType RoadNetwork::classifyRoadType(float wx, float wz, float) const noexcept
    {
        return roadTypeFor(nearest(regions::network(noise, config.seed), wx, wz).cls);
    }

    RoadQuery RoadNetwork::queryNearestRoad(float wx, float wz) const noexcept
    {
        RoadQuery q{};
        q.distance = 1e9f;
        if (!config.enableRoads || config.roadDensity <= 0.01f) return q;
        const Near n = nearest(regions::network(noise, config.seed), wx, wz);
        if (n.dist > Network::kReach) return q;
        q.distance = n.dist;
        q.signedSide = n.side;
        q.roadY = n.y;
        q.type = roadTypeFor(n.cls);
        q.halfWidth = n.hw;
        q.shoulderWidth = 1.9f;
        q.blendWidth = 15.0f;
        q.closestPoint = Vec3(n.px, n.y, n.pz);
        q.tangent = Vec3(n.tx, 0.0f, n.tz);
        q.nearRoad = q.distance <= q.halfWidth + q.shoulderWidth + q.blendWidth;
        return q;
    }

    float RoadNetwork::sampleFinalHeight(float wx, float wz) const noexcept
    {
        float h = noise.sampleNaturalHeight(wx, wz);
        if (!config.enableRoads || config.roadDensity <= 0.01f) return h;
        const Network& net = regions::network(noise, config.seed);
        for (const regions::Pad& p : net.pads)
        {
            if (std::fabs(wx - p.cx) > p.halfLong + 24.0f || std::fabs(wz - p.cz) > p.halfLong + 24.0f) continue;
            const float d = regions::padDistance(p, wx, wz);
            if (d < 16.0f) h = lerpF(h, regions::padHeight(p, wx, wz) - 0.30f, 1.0f - smoothstep(3.5f, 16.0f, d));
        }
        const Near n = nearest(net, wx, wz);
        if (n.dist > Network::kReach) return h;
        const float core = n.hw + 1.9f;
        // Under and beside the deck follow that road exactly; further out, the blend of all roads.
        const float target0 = regions::mix(n.y, n.weighted, smoothstep(core + 0.5f, core + 9.0f, n.dist));
        const float relief = std::fabs(h - target0);
        const float flatEnd = core + ((h > target0) ? std::min(2.5f, relief * 0.2f) : 0.0f);
        const float blendEnd = std::min(Network::kReach - 1.0f, flatEnd + 15.0f + std::min(36.0f, relief * 1.1f));
        if (n.dist >= blendEnd) return h;
        float t = 1.0f - smoothstep(flatEnd, blendEnd, n.dist);
        const float target = target0 - ((n.dist < n.hw + 0.65f) ? 0.28f : 0.08f);
        if (target > h)
        {
            // Bridges and viaducts keep their span open, and nothing is ever filled into water.
            if (n.bridge) return h;
            t *= smoothstep(config.waterLevel - 1.2f, config.waterLevel + 0.8f, h);
        }
        return lerpF(h, target, t);
    }

    Vec3 RoadNetwork::sampleFinalNormal(float wx, float wz, float eps) const noexcept
    {
        const float hL = sampleFinalHeight(wx - eps, wz), hR = sampleFinalHeight(wx + eps, wz);
        const float hD = sampleFinalHeight(wx, wz - eps), hU = sampleFinalHeight(wx, wz + eps);
        return Vec3(hL - hR, 2.0f * eps, hD - hU).normalized();
    }

    void RoadNetwork::getSpawnTransform(Vec3& outPos, float& outYawDeg, float& outPitchDeg) const noexcept
    {
        // On the city's main avenue, facing east towards the countryside.
        outPos = Vec3(-36.0f, regions::kCityY + 0.3f, 33.4f);
        outYawDeg = -90.0f;
        outPitchDeg = 0.0f;
    }

    void RoadNetwork::evaluateLoop(float t01, Vec3& outPos, Vec3& outTangent, RoadType& outType) const noexcept
    {
        const Network& net = regions::network(noise, config.seed);
        const float wrapped = t01 - std::floor(t01);
        const float f = wrapped * static_cast<float>(net.tour.size());
        const std::size_t k = static_cast<std::size_t>(f) % net.tour.size();
        const float t = f - std::floor(f);
        const Sample &a = net.samples[static_cast<std::size_t>(net.tour[k])], &b = net.samples[static_cast<std::size_t>(net.tour[k] + 1)];
        outPos = Vec3(lerpF(a.x, b.x, t), lerpF(a.y, b.y, t), lerpF(a.z, b.z, t));
        outTangent = Vec3(lerpF(a.tx, b.tx, t), 0.0f, lerpF(a.tz, b.tz, t)).normalized();
        outType = roadTypeFor(a.cls);
    }

    void RoadNetwork::buildChunkRoadGeometry(ChunkCoord coord, std::vector<Vertex>& outAsphaltVerts,
                                             std::vector<Vec3>& outAsphaltColTris) const
    {
        outAsphaltVerts.clear();
        outAsphaltColTris.clear();
        if (!config.enableRoads || config.roadDensity <= 0.01f) return;
        const Network& net = regions::network(noise, config.seed);
        const float cs = config.chunkSize;
        const float minX = static_cast<float>(coord.x) * cs, minZ = static_cast<float>(coord.z) * cs;
        const float maxX = minX + cs, maxZ = minZ + cs;

        for (std::size_t e = 0; e < net.edges.size(); ++e)
        {
            const auto& edge = net.edges[e];
            // Roads overlap only at junctions; a few millimetres per edge stops z-fighting there.
            const float lift = static_cast<float>(e % 7) * 0.004f;
            float v = 0.0f;
            for (int i = edge.first; i + 1 < edge.first + edge.count; ++i)
            {
                const Sample &a = net.samples[static_cast<std::size_t>(i)], &b = net.samples[static_cast<std::size_t>(i + 1)];
                const float v0 = v;
                v += std::hypot(b.x - a.x, b.z - a.z) * 0.06f;
                const float mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f;
                // One owner per strip: the chunk holding its midpoint.
                if (mx < minX || mx >= maxX || mz < minZ || mz >= maxZ) continue;

                const float hw = a.hw, crown = regions::kDeckCrown + lift;
                auto frame = [&](const Sample& s, Vec3& l, Vec3& c, Vec3& r, Vec3& ls, Vec3& rs) {
                    const float rx = -s.tz, rz = s.tx;          // right of travel
                    auto at = [&](float off, float dy) { return Vec3(s.x + rx * off, s.y + dy - s.bank * off, s.z + rz * off); };
                    l = at(-hw, crown); c = at(0.0f, crown + 0.025f); r = at(hw, crown);
                    // Shoulder skirts reach below the graded ground; bridges keep a thin deck edge.
                    const float drop = (a.bridge && b.bridge) ? -0.35f : -0.78f;
                    ls = at(-hw - 1.5f, drop); rs = at(hw + 1.5f, drop);
                };
                Vec3 l0, c0, r0, ls0, rs0, l1, c1, r1, ls1, rs1;
                frame(a, l0, c0, r0, ls0, rs0);
                frame(b, l1, c1, r1, ls1, rs1);
                Vec3 nrm = (c1 - c0).cross(r0 - c0);
                if (nrm.y < 0.0f) nrm = nrm * -1.0f;
                nrm = nrm.normalized();
                const float v1 = v;
                appendTri(outAsphaltVerts, outAsphaltColTris, l0, c0, c1, nrm, 0.0f, v0, 0.5f, v0, 0.5f, v1);
                appendTri(outAsphaltVerts, outAsphaltColTris, l0, c1, l1, nrm, 0.0f, v0, 0.5f, v1, 0.0f, v1);
                appendTri(outAsphaltVerts, outAsphaltColTris, c0, r0, r1, nrm, 0.5f, v0, 1.0f, v0, 1.0f, v1);
                appendTri(outAsphaltVerts, outAsphaltColTris, c0, r1, c1, nrm, 0.5f, v0, 1.0f, v1, 0.5f, v1);
                // Shoulders are drivable too, so they are collided as well as drawn.
                appendTri(outAsphaltVerts, outAsphaltColTris, ls0, l0, l1, nrm, 0.0f, v0, 0.04f, v0, 0.04f, v1);
                appendTri(outAsphaltVerts, outAsphaltColTris, ls0, l1, ls1, nrm, 0.0f, v0, 0.04f, v1, 0.0f, v1);
                appendTri(outAsphaltVerts, outAsphaltColTris, r0, rs0, rs1, nrm, 0.96f, v0, 1.0f, v0, 1.0f, v1);
                appendTri(outAsphaltVerts, outAsphaltColTris, r0, rs1, r1, nrm, 0.96f, v0, 1.0f, v1, 0.96f, v1);
            }
        }
        // Paved pads belong to the chunk holding their centre.
        for (const regions::Pad& p : net.pads)
        {
            if (p.cx < minX || p.cx >= maxX || p.cz < minZ || p.cz >= maxZ) continue;
            const int nx = static_cast<int>(std::ceil(p.halfLong / 4.0f)), nz = static_cast<int>(std::ceil(p.halfWide / 4.0f));
            auto at = [&](int i, int j) {
                const float a = -p.halfLong + 2.0f * p.halfLong * i / nx, b = -p.halfWide + 2.0f * p.halfWide * j / nz;
                return Vec3(p.cx + p.tx * a - p.tz * b, p.y + p.slope * a + regions::kDeckCrown - 0.015f, p.cz + p.tz * a + p.tx * b);
            };
            const Vec3 up(0.0f, 1.0f, 0.0f);
            for (int i = 0; i < nx; ++i)
                for (int j = 0; j < nz; ++j)
                {
                    // UVs sample plain asphalt, clear of the lane markings.
                    appendTri(outAsphaltVerts, outAsphaltColTris, at(i, j), at(i + 1, j), at(i + 1, j + 1), up, 0.2f, 0.1f, 0.3f, 0.1f, 0.3f, 0.2f);
                    appendTri(outAsphaltVerts, outAsphaltColTris, at(i, j), at(i + 1, j + 1), at(i, j + 1), up, 0.2f, 0.1f, 0.3f, 0.2f, 0.2f, 0.2f);
                }
        }
        // Paved pads belong to the chunk holding their centre.
        for (const regions::Pad& p : net.pads)
        {
            if (p.cx < minX || p.cx >= maxX || p.cz < minZ || p.cz >= maxZ) continue;
            const int nx = static_cast<int>(std::ceil(p.halfLong / 4.0f)), nz = static_cast<int>(std::ceil(p.halfWide / 4.0f));
            auto at = [&](int i, int j) {
                const float a = -p.halfLong + 2.0f * p.halfLong * i / nx, b = -p.halfWide + 2.0f * p.halfWide * j / nz;
                return Vec3(p.cx + p.tx * a - p.tz * b, p.y + p.slope * a + regions::kDeckCrown - 0.015f, p.cz + p.tz * a + p.tx * b);
            };
            const Vec3 up(0.0f, 1.0f, 0.0f);
            for (int i = 0; i < nx; ++i)
                for (int j = 0; j < nz; ++j)
                {
                    // UVs sample plain asphalt, clear of the lane markings.
                    appendTri(outAsphaltVerts, outAsphaltColTris, at(i, j), at(i + 1, j), at(i + 1, j + 1), up, 0.2f, 0.1f, 0.3f, 0.1f, 0.3f, 0.2f);
                    appendTri(outAsphaltVerts, outAsphaltColTris, at(i, j), at(i + 1, j + 1), at(i, j + 1), up, 0.2f, 0.1f, 0.3f, 0.2f, 0.2f, 0.2f);
                }
        }
    }
}
