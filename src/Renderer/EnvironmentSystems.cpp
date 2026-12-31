#include "horizon/Renderer/EnvironmentSystems.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace horizon
{
    // =========================================================================
    // Plane & Frustum
    // =========================================================================

    void Plane::normalize() noexcept
    {
        const float len = normal.length();
        if (len > 1e-6f)
        {
            const float inv = 1.0f / len;
            normal.x *= inv;
            normal.y *= inv;
            normal.z *= inv;
            d *= inv;
        }
    }

    float Plane::signedDistance(const Vec3& p) const noexcept
    {
        return normal.x * p.x + normal.y * p.y + normal.z * p.z + d;
    }

    void Frustum::extractFromViewProjection(const Mat4& vp) noexcept
    {
        // Column-major matrix rows:
        //   row k = (vp[k], vp[4+k], vp[8+k], vp[12+k])
        const auto row = [&vp](int k, int c) noexcept -> float { return vp.m[c * 4 + k]; };

        // Left:   row3 + row0
        planes[Left].normal = Vec3(row(3, 0) + row(0, 0), row(3, 1) + row(0, 1), row(3, 2) + row(0, 2));
        planes[Left].d = row(3, 3) + row(0, 3);
        // Right:  row3 - row0
        planes[Right].normal = Vec3(row(3, 0) - row(0, 0), row(3, 1) - row(0, 1), row(3, 2) - row(0, 2));
        planes[Right].d = row(3, 3) - row(0, 3);
        // Bottom: row3 + row1
        planes[Bottom].normal = Vec3(row(3, 0) + row(1, 0), row(3, 1) + row(1, 1), row(3, 2) + row(1, 2));
        planes[Bottom].d = row(3, 3) + row(1, 3);
        // Top:    row3 - row1
        planes[Top].normal = Vec3(row(3, 0) - row(1, 0), row(3, 1) - row(1, 1), row(3, 2) - row(1, 2));
        planes[Top].d = row(3, 3) - row(1, 3);
        // Near:   row3 + row2
        planes[Near].normal = Vec3(row(3, 0) + row(2, 0), row(3, 1) + row(2, 1), row(3, 2) + row(2, 2));
        planes[Near].d = row(3, 3) + row(2, 3);
        // Far:    row3 - row2
        planes[Far].normal = Vec3(row(3, 0) - row(2, 0), row(3, 1) - row(2, 1), row(3, 2) - row(2, 2));
        planes[Far].d = row(3, 3) - row(2, 3);

        for (Plane& p : planes) p.normalize();
    }

    bool Frustum::intersectsSphere(const Vec3& center, float radius) const noexcept
    {
        const float r = std::max(0.0f, radius);
        for (const Plane& p : planes)
        {
            if (p.signedDistance(center) < -r) return false;
        }
        return true;
    }

    bool Frustum::intersectsAABB(const AABB& worldBox) const noexcept
    {
        if (!worldBox.isValid()) return true; // Never falsely cull uninitialized bounds
        for (const Plane& p : planes)
        {
            // Positive vertex (farthest corner along plane normal).
            const Vec3 pv(
                p.normal.x >= 0.0f ? worldBox.max.x : worldBox.min.x,
                p.normal.y >= 0.0f ? worldBox.max.y : worldBox.min.y,
                p.normal.z >= 0.0f ? worldBox.max.z : worldBox.min.z
            );
            if (p.signedDistance(pv) < 0.0f) return false;
        }
        return true;
    }

    AABB Frustum::transformAABB(const AABB& local, const Mat4& model) noexcept
    {
        if (!local.isValid()) return local;
        const Vec3 lc = local.center();
        const Vec3 lh = local.halfExtents();
        const Vec3 wc = model.transformPoint(lc);
        const float ex = std::fabs(model.m[0]) * lh.x + std::fabs(model.m[4]) * lh.y + std::fabs(model.m[8]) * lh.z;
        const float ey = std::fabs(model.m[1]) * lh.x + std::fabs(model.m[5]) * lh.y + std::fabs(model.m[9]) * lh.z;
        const float ez = std::fabs(model.m[2]) * lh.x + std::fabs(model.m[6]) * lh.y + std::fabs(model.m[10]) * lh.z;
        return AABB::fromCenterHalfExtents(wc, Vec3(ex, ey, ez));
    }

    // =========================================================================
    // FogSettings
    // =========================================================================

    void FogSettings::sanitize() noexcept
    {
        for (int i = 0; i < 3; ++i)
        {
            if (!std::isfinite(color[i])) color[i] = 0.5f;
            color[i] = std::clamp(color[i], 0.0f, 1.0f);
        }
        if (!std::isfinite(density)) density = 0.0f;
        density = std::clamp(density, 0.0f, 0.5f);
        if (!std::isfinite(start)) start = 20.0f;
        start = std::max(0.0f, start);
        if (!std::isfinite(end) || end <= start + 0.1f) end = start + 10.0f;
        if (!std::isfinite(heightBase)) heightBase = 0.0f;
        if (!std::isfinite(heightFalloff)) heightFalloff = 0.0f;
        heightFalloff = std::clamp(heightFalloff, 0.0f, 0.5f);
        if (!std::isfinite(skyHorizonBlend)) skyHorizonBlend = 0.65f;
        skyHorizonBlend = std::clamp(skyHorizonBlend, 0.0f, 1.0f);
    }

    float FogSettings::evaluateFactor(float distance, float worldY) const noexcept
    {
        if (mode == FogMode::None || distance <= 0.0f) return 0.0f;
        float hAtten = 1.0f;
        if (heightFalloff > 1e-5f)
        {
            hAtten = std::exp(-std::max(0.0f, worldY - heightBase) * heightFalloff);
        }

        float f = 0.0f;
        switch (mode)
        {
        case FogMode::Linear:
        {
            const float span = std::max(end - start, 0.001f);
            f = std::clamp((distance - start) / span, 0.0f, 1.0f) * hAtten;
            break;
        }
        case FogMode::Exp:
            f = 1.0f - std::exp(-(distance * density * hAtten));
            break;
        case FogMode::Exp2:
        {
            const float d = distance * density * hAtten;
            f = 1.0f - std::exp(-(d * d));
            break;
        }
        case FogMode::None:
            f = 0.0f;
            break;
        }
        return std::clamp(f, 0.0f, 1.0f);
    }

    // =========================================================================
    // LODGroup
    // =========================================================================

    void LODGroup::sortLevels() noexcept
    {
        std::sort(levels.begin(), levels.end(),
            [](const LODLevel& a, const LODLevel& b) { return a.maxDistance < b.maxDistance; });
    }

    bool LODGroup::isValid() const noexcept
    {
        for (const auto& lvl : levels)
        {
            if (lvl.mesh && lvl.mesh->getVertexCount() > 0) return true;
        }
        return false;
    }

    int LODGroup::selectLevel(float distance, int previousLevel, float bias) const noexcept
    {
        if (levels.empty()) return -1;
        const float safeBias = std::max(0.1f, bias);
        const float maxDist = maxRenderDistance * safeBias;
        const float hyst = std::max(0.0f, hysteresis);

        // Apply hysteresis when exiting visibility.
        if (previousLevel >= 0)
        {
            if (distance > maxDist + hyst) return -1;
        }
        else if (distance > maxDist)
        {
            return -1;
        }

        const int count = static_cast<int>(std::min<std::size_t>(levels.size(), kMaxLodLevels));
        if (previousLevel >= 0 && previousLevel < count)
        {
            // Stay in previousLevel while inside its hysteresis-expanded range.
            const float lowEdge = (previousLevel > 0)
                ? (levels[previousLevel - 1].maxDistance * safeBias - hyst)
                : -1.0f;
            const float highEdge = (previousLevel < count - 1)
                ? (levels[previousLevel].maxDistance * safeBias + hyst)
                : (maxDist + hyst);
            if (distance >= lowEdge && distance <= highEdge && levels[previousLevel].mesh)
            {
                return previousLevel;
            }
        }

        for (int i = 0; i < count; ++i)
        {
            if (!levels[i].mesh) continue;
            if (distance <= levels[i].maxDistance * safeBias || i == count - 1)
            {
                return i;
            }
        }
        return -1;
    }

    // =========================================================================
    // InstancedGroup
    // =========================================================================

    namespace
    {
        float computeMatMaxScale(const Mat4& m) noexcept
        {
            const float sx = std::sqrt(m.m[0] * m.m[0] + m.m[1] * m.m[1] + m.m[2] * m.m[2]);
            const float sy = std::sqrt(m.m[4] * m.m[4] + m.m[5] * m.m[5] + m.m[6] * m.m[6]);
            const float sz = std::sqrt(m.m[8] * m.m[8] + m.m[9] * m.m[9] + m.m[10] * m.m[10]);
            return std::max({ 0.001f, sx, sy, sz });
        }
    }

    InstancedGroup::InstancedGroup(std::string groupName, std::uint64_t groupId)
        : id(groupId), name(std::move(groupName))
    {
    }

    void InstancedGroup::refreshLocalBounds() noexcept
    {
        AABB combined;
        bool hasAny = false;
        for (const auto& lvl : lodGroup.levels)
        {
            if (!lvl.mesh) continue;
            const AABB& b = lvl.mesh->getLocalBounds();
            if (!b.isValid()) continue;
            if (!hasAny) { combined = b; hasAny = true; }
            else { combined.expand(b.min); combined.expand(b.max); }
        }
        if (hasAny)
        {
            baseLocalCenter = combined.center();
            baseLocalRadius = std::max(0.05f, combined.halfExtents().length());
        }
        else
        {
            baseLocalCenter = Vec3(0.0f, 0.0f, 0.0f);
            baseLocalRadius = 1.0f;
        }
    }

    void InstancedGroup::setMesh(std::shared_ptr<Mesh> mesh, float maxDistance)
    {
        lodGroup.levels.clear();
        if (mesh)
        {
            lodGroup.levels.push_back(LODLevel{ std::move(mesh), maxDistance });
        }
        lodGroup.maxRenderDistance = maxDistance;
        refreshLocalBounds();
        markDirty();
    }

    void InstancedGroup::setLODGroup(const LODGroup& group)
    {
        lodGroup = group;
        lodGroup.sortLevels();
        refreshLocalBounds();
        lastLodCache.assign(instances.size(), -1);
        markDirty();
    }

    void InstancedGroup::setInstanceCountHint(std::size_t count)
    {
        instances.reserve(count);
        instanceMaxScales.reserve(count);
        lastLodCache.reserve(count);
    }

    std::size_t InstancedGroup::addInstance(const Mat4& model, const Vec3& tint, bool isVisible)
    {
        const std::size_t idx = instances.size();
        instances.push_back(InstanceData{ model, tint, isVisible });
        instanceMaxScales.push_back(computeMatMaxScale(model));
        lastLodCache.push_back(-1);
        markDirty();
        return idx;
    }

    bool InstancedGroup::updateInstanceTransform(std::size_t index, const Mat4& model)
    {
        if (index >= instances.size()) return false;
        instances[index].model = model;
        if (index < instanceMaxScales.size()) instanceMaxScales[index] = computeMatMaxScale(model);
        markDirty();
        return true;
    }

    bool InstancedGroup::updateInstanceTint(std::size_t index, const Vec3& tint)
    {
        if (index >= instances.size()) return false;
        instances[index].colorTint = tint;
        markDirty();
        return true;
    }

    bool InstancedGroup::setInstanceVisible(std::size_t index, bool isVisible)
    {
        if (index >= instances.size()) return false;
        if (instances[index].visible != isVisible)
        {
            instances[index].visible = isVisible;
            markDirty();
        }
        return true;
    }

    void InstancedGroup::clearInstances()
    {
        instances.clear();
        instanceMaxScales.clear();
        lastLodCache.clear();
        markDirty();
    }

    float InstancedGroup::getInstanceMaxScale(std::size_t index) const noexcept
    {
        if (index < instanceMaxScales.size()) return instanceMaxScales[index];
        if (index < instances.size()) return computeMatMaxScale(instances[index].model);
        return 1.0f;
    }

    float InstancedGroup::stableDensityHash(std::size_t index, std::uint64_t seed) noexcept
    {
        std::uint64_t x = static_cast<std::uint64_t>(index) + 0x9e3779b97f4a7c15ull + seed;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
        x = x ^ (x >> 31);
        return static_cast<float>(x & 0xFFFFFFu) / static_cast<float>(0x1000000u);
    }

    // =========================================================================
    // Real Procedural LOD & Vegetation Mesh Builders
    // =========================================================================

    namespace EnvironmentMeshes
    {
        namespace
        {
            struct UV2 { float x, y; };

            void pushTri(std::vector<Vertex>& out, const Vec3& a, const Vec3& b, const Vec3& c,
                         const UV2& ua, const UV2& ub, const UV2& uc, const Vec3& n)
            {
                out.push_back(Vertex{ a.x, a.y, a.z, n.x, n.y, n.z, ua.x, ua.y });
                out.push_back(Vertex{ b.x, b.y, b.z, n.x, n.y, n.z, ub.x, ub.y });
                out.push_back(Vertex{ c.x, c.y, c.z, n.x, n.y, n.z, uc.x, uc.y });
            }
        }

        std::shared_ptr<Mesh> createGrassTuft(float width, float height, int blades)
        {
            const int nBlades = std::clamp(blades, 3, 7);
            const float hw = width * 0.24f;
            std::vector<Vertex> verts;
            verts.reserve(static_cast<std::size_t>(nBlades) * 9);
            for (int i = 0; i < nBlades; ++i)
            {
                const float fi = static_cast<float>(i);
                const float ang = (fi / static_cast<float>(nBlades)) * 2.0f * kPi + 0.31f * fi;
                const float cs = std::cos(ang);
                const float sn = std::sin(ang);
                const float offR = width * 0.18f;
                const Vec3 baseCenter(cs * offR, 0.0f, sn * offR);
                const Vec3 side(-sn, 0.0f, cs);
                const Vec3 leanDir(cs, 0.0f, sn);
                const float hVar = height * (0.72f + 0.44f * std::fabs(std::sin(fi * 2.17f + 0.4f)));
                const float lean = width * (0.14f + 0.12f * std::fabs(std::cos(fi * 1.63f)));

                const Vec3 b0 = baseCenter - side * hw;
                const Vec3 b1 = baseCenter + side * hw;
                const Vec3 m0 = baseCenter - side * (hw * 0.56f) + leanDir * (lean * 0.40f) + Vec3(0.0f, hVar * 0.54f, 0.0f);
                const Vec3 m1 = baseCenter + side * (hw * 0.56f) + leanDir * (lean * 0.40f) + Vec3(0.0f, hVar * 0.54f, 0.0f);
                const Vec3 tip = baseCenter + leanDir * lean + Vec3(0.0f, hVar, 0.0f);

                const Vec3 nLow = (Vec3(0.0f, 0.88f, 0.0f) + leanDir * 0.30f).normalized();
                const Vec3 nTop = (Vec3(0.0f, 0.94f, 0.0f) + leanDir * 0.18f).normalized();
                pushTri(verts, b0, b1, m1, UV2{ 0.0f, 0.0f }, UV2{ 1.0f, 0.0f }, UV2{ 0.8f, 0.55f }, nLow);
                pushTri(verts, b0, m1, m0, UV2{ 0.0f, 0.0f }, UV2{ 0.8f, 0.55f }, UV2{ 0.2f, 0.55f }, nLow);
                pushTri(verts, m0, m1, tip, UV2{ 0.2f, 0.55f }, UV2{ 0.8f, 0.55f }, UV2{ 0.5f, 1.0f }, nTop);
            }
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:grass_tuft");
        }

        std::shared_ptr<Mesh> createSimplifiedPineLOD(float trunkHeight, float height, float radius, int radialSegments)
        {
            const int segs = std::clamp(radialSegments, 4, 16);
            std::vector<Vertex> verts;
            const float baseOffsetY = -0.45f;

            // Simple tapered trunk prism.
            const float tr = radius * 0.14f;
            for (int i = 0; i < 4; ++i)
            {
                const float a0 = (static_cast<float>(i) / 4.0f) * 2.0f * kPi;
                const float a1 = (static_cast<float>(i + 1) / 4.0f) * 2.0f * kPi;
                const Vec3 b0(std::cos(a0) * tr, baseOffsetY, std::sin(a0) * tr);
                const Vec3 b1(std::cos(a1) * tr, baseOffsetY, std::sin(a1) * tr);
                const Vec3 t0(std::cos(a0) * tr * 0.65f, baseOffsetY + trunkHeight, std::sin(a0) * tr * 0.65f);
                const Vec3 t1(std::cos(a1) * tr * 0.65f, baseOffsetY + trunkHeight, std::sin(a1) * tr * 0.65f);
                const Vec3 n = ((b0 + b1) * 0.5f - Vec3(0, baseOffsetY, 0)).normalized();
                pushTri(verts, b0, b1, t1, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 1, 1 }, n);
                pushTri(verts, b0, t1, t0, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 0, 1 }, n);
            }

            // 3 layered conical foliage tiers (genuine simplified 3D conifer silhouette).
            const float tierY[3] = { baseOffsetY + trunkHeight * 0.62f, baseOffsetY + height * 0.42f, baseOffsetY + height * 0.66f };
            const float tierH[3] = { height * 0.46f, height * 0.40f, height * 0.36f };
            const float tierR[3] = { radius, radius * 0.78f, radius * 0.50f };
            for (int t = 0; t < 3; ++t)
            {
                const Vec3 apex(0.0f, tierY[t] + tierH[t], 0.0f);
                for (int i = 0; i < segs; ++i)
                {
                    const float a0 = (static_cast<float>(i) / static_cast<float>(segs)) * 2.0f * kPi;
                    const float a1 = (static_cast<float>(i + 1) / static_cast<float>(segs)) * 2.0f * kPi;
                    const Vec3 p0(std::cos(a0) * tierR[t], tierY[t], std::sin(a0) * tierR[t]);
                    const Vec3 p1(std::cos(a1) * tierR[t], tierY[t], std::sin(a1) * tierR[t]);
                    Vec3 n = (p1 - p0).cross(apex - p0).normalized();
                    n = (n + Vec3(0.0f, 0.35f, 0.0f)).normalized();
                    pushTri(verts, p0, p1, apex, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 0.5f, 1.0f }, n);
                }
            }
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:pine_lod");
        }

        std::shared_ptr<Mesh> createCrossBillboardLOD(float width, float height, float baseOffsetY)
        {
            const float hw = width * 0.5f;
            std::vector<Vertex> verts;
            verts.reserve(18);
            // Crossed tapered conifer silhouette (2 perpendicular 3-tier triangles) — reads naturally with or without impostor textures.
            const auto addConiferCard = [&](bool zAligned) {
                const auto p = [&](float u, float y) -> Vec3 {
                    return zAligned ? Vec3(0.0f, y, u) : Vec3(u, y, 0.0f);
                };
                const Vec3 n = zAligned ? Vec3(0.92f, 0.38f, 0.0f).normalized() : Vec3(0.0f, 0.38f, 0.92f).normalized();
                // Lower wide canopy triangle
                pushTri(verts, p(-hw, baseOffsetY + height * 0.14f), p(hw, baseOffsetY + height * 0.14f), p(0.0f, baseOffsetY + height * 0.62f),
                        UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 0.5f, 0.62f }, n);
                // Mid canopy triangle
                pushTri(verts, p(-hw * 0.76f, baseOffsetY + height * 0.38f), p(hw * 0.76f, baseOffsetY + height * 0.38f), p(0.0f, baseOffsetY + height * 0.84f),
                        UV2{ 0.12f, 0.38f }, UV2{ 0.88f, 0.38f }, UV2{ 0.5f, 0.84f }, n);
                // Upper spire triangle
                pushTri(verts, p(-hw * 0.48f, baseOffsetY + height * 0.64f), p(hw * 0.48f, baseOffsetY + height * 0.64f), p(0.0f, baseOffsetY + height),
                        UV2{ 0.26f, 0.64f }, UV2{ 0.74f, 0.64f }, UV2{ 0.5f, 1.0f }, n);
            };
            addConiferCard(false);
            addConiferCard(true);
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:billboard_lod");
        }

        namespace
        {
            void pushBox(std::vector<Vertex>& out, const Vec3& mn, const Vec3& mx)
            {
                const Vec3 c000(mn.x, mn.y, mn.z), c100(mx.x, mn.y, mn.z);
                const Vec3 c010(mn.x, mx.y, mn.z), c110(mx.x, mx.y, mn.z);
                const Vec3 c001(mn.x, mn.y, mx.z), c101(mx.x, mn.y, mx.z);
                const Vec3 c011(mn.x, mx.y, mx.z), c111(mx.x, mx.y, mx.z);
                auto quad = [&](const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& n) {
                    pushTri(out, a, b, c, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 1, 1 }, n);
                    pushTri(out, a, c, d, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 0, 1 }, n);
                };
                quad(c001, c101, c111, c011, Vec3(0, 0, 1));
                quad(c100, c000, c010, c110, Vec3(0, 0, -1));
                quad(c000, c001, c011, c010, Vec3(-1, 0, 0));
                quad(c101, c100, c110, c111, Vec3(1, 0, 0));
                quad(c011, c111, c110, c010, Vec3(0, 1, 0));
                quad(c000, c100, c101, c001, Vec3(0, -1, 0));
            }

            void pushCylinder(std::vector<Vertex>& out, const Vec3& base, float rBot, float rTop, float height, int segs)
            {
                for (int i = 0; i < segs; ++i)
                {
                    const float a0 = (static_cast<float>(i) / static_cast<float>(segs)) * 2.0f * kPi;
                    const float a1 = (static_cast<float>(i + 1) / static_cast<float>(segs)) * 2.0f * kPi;
                    const Vec3 b0(base.x + std::cos(a0) * rBot, base.y, base.z + std::sin(a0) * rBot);
                    const Vec3 b1(base.x + std::cos(a1) * rBot, base.y, base.z + std::sin(a1) * rBot);
                    const Vec3 t0(base.x + std::cos(a0) * rTop, base.y + height, base.z + std::sin(a0) * rTop);
                    const Vec3 t1(base.x + std::cos(a1) * rTop, base.y + height, base.z + std::sin(a1) * rTop);
                    const Vec3 n = Vec3(std::cos(0.5f * (a0 + a1)), 0.08f, std::sin(0.5f * (a0 + a1))).normalized();
                    pushTri(out, b0, b1, t1, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 1, 1 }, n);
                    pushTri(out, b0, t1, t0, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 0, 1 }, n);
                }
            }

            void pushIcoBlob(std::vector<Vertex>& out, const Vec3& center, float rx, float ry, float rz, int rings, int sectors)
            {
                for (int r = 0; r < rings; ++r)
                {
                    const float t0 = (static_cast<float>(r) / static_cast<float>(rings)) * kPi;
                    const float t1 = (static_cast<float>(r + 1) / static_cast<float>(rings)) * kPi;
                    for (int s = 0; s < sectors; ++s)
                    {
                        const float p0 = (static_cast<float>(s) / static_cast<float>(sectors)) * 2.0f * kPi;
                        const float p1 = (static_cast<float>(s + 1) / static_cast<float>(sectors)) * 2.0f * kPi;
                        auto pt = [&](float th, float ph) -> Vec3 {
                            return Vec3(
                                center.x + std::sin(th) * std::cos(ph) * rx,
                                center.y + std::cos(th) * ry,
                                center.z + std::sin(th) * std::sin(ph) * rz);
                        };
                        const Vec3 a = pt(t0, p0), b = pt(t1, p0), c = pt(t1, p1), d = pt(t0, p1);
                        const Vec3 n = ((a + b + c + d) * 0.25f - center).normalized();
                        if (r > 0) pushTri(out, a, b, c, UV2{ 0, 0 }, UV2{ 0, 1 }, UV2{ 1, 1 }, n);
                        if (r < rings - 1) pushTri(out, a, c, d, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 1, 0 }, n);
                    }
                }
            }
        }

        std::shared_ptr<Mesh> createBroadleafTreeLOD0(float height)
        {
            std::vector<Vertex> verts;
            verts.reserve(320);
            const float trunkH = height * 0.44f;
            pushCylinder(verts, Vec3(0, 0, 0), height * 0.065f, height * 0.040f, trunkH, 6);
            // Multi-lobe organic deciduous canopy (5 overlapping low-poly foliage clusters)
            pushIcoBlob(verts, Vec3(0.0f, height * 0.66f, 0.0f), height * 0.34f, height * 0.28f, height * 0.34f, 4, 6);
            pushIcoBlob(verts, Vec3(height * 0.20f, height * 0.56f, height * 0.12f), height * 0.24f, height * 0.20f, height * 0.24f, 3, 5);
            pushIcoBlob(verts, Vec3(-height * 0.21f, height * 0.58f, -height * 0.10f), height * 0.25f, height * 0.21f, height * 0.23f, 3, 5);
            pushIcoBlob(verts, Vec3(height * 0.06f, height * 0.78f, -height * 0.14f), height * 0.22f, height * 0.19f, height * 0.22f, 3, 5);
            pushIcoBlob(verts, Vec3(-height * 0.08f, height * 0.54f, height * 0.20f), height * 0.21f, height * 0.18f, height * 0.21f, 3, 5);
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:broadleaf_lod0");
        }

        std::shared_ptr<Mesh> createBroadleafTreeLOD1(float height)
        {
            std::vector<Vertex> verts;
            verts.reserve(110);
            pushCylinder(verts, Vec3(0, 0, 0), height * 0.06f, height * 0.04f, height * 0.42f, 4);
            pushIcoBlob(verts, Vec3(0.0f, height * 0.66f, 0.0f), height * 0.38f, height * 0.32f, height * 0.38f, 3, 5);
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:broadleaf_lod1");
        }

        std::shared_ptr<Mesh> createDeadTreeMesh(float height)
        {
            std::vector<Vertex> verts;
            verts.reserve(120);
            pushCylinder(verts, Vec3(0, 0, 0), height * 0.055f, height * 0.022f, height, 5);
            // Asymmetric weathered snag limbs
            pushBox(verts, Vec3(0.0f, height * 0.48f, -0.02f), Vec3(height * 0.28f, height * 0.53f, 0.03f));
            pushBox(verts, Vec3(-height * 0.24f, height * 0.64f, -0.02f), Vec3(0.0f, height * 0.69f, 0.03f));
            pushBox(verts, Vec3(-0.02f, height * 0.76f, 0.0f), Vec3(0.03f, height * 0.80f, height * 0.22f));
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:dead_tree");
        }

        std::shared_ptr<Mesh> createFallenLogMesh(float length, float radius)
        {
            std::vector<Vertex> verts;
            const int segs = 6;
            const float hl = length * 0.5f;
            for (int i = 0; i < segs; ++i)
            {
                const float a0 = (static_cast<float>(i) / static_cast<float>(segs)) * 2.0f * kPi;
                const float a1 = (static_cast<float>(i + 1) / static_cast<float>(segs)) * 2.0f * kPi;
                const Vec3 p0(-hl, radius + std::cos(a0) * radius, std::sin(a0) * radius);
                const Vec3 p1(-hl, radius + std::cos(a1) * radius, std::sin(a1) * radius);
                const Vec3 q0( hl, radius * 0.82f + std::cos(a0) * radius * 0.82f, std::sin(a0) * radius * 0.82f);
                const Vec3 q1( hl, radius * 0.82f + std::cos(a1) * radius * 0.82f, std::sin(a1) * radius * 0.82f);
                const Vec3 n = Vec3(0.0f, std::cos(0.5f * (a0 + a1)), std::sin(0.5f * (a0 + a1))).normalized();
                pushTri(verts, p0, q0, q1, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 1, 1 }, n);
                pushTri(verts, p0, q1, p1, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 0, 1 }, n);
            }
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:fallen_log");
        }

        std::shared_ptr<Mesh> createWildflowerPatchMesh(float width, float height)
        {
            std::vector<Vertex> verts;
            verts.reserve(72);
            for (int i = 0; i < 4; ++i)
            {
                const float ang = (static_cast<float>(i) / 4.0f) * 2.0f * kPi + 0.4f;
                const float cx = std::cos(ang) * width * 0.24f;
                const float cz = std::sin(ang) * width * 0.24f;
                const float h = height * (0.75f + 0.25f * static_cast<float>(i % 2));
                const float r = width * 0.14f;
                // Stem + blossom head
                pushBox(verts, Vec3(cx - 0.018f, 0.0f, cz - 0.018f), Vec3(cx + 0.018f, h * 0.85f, cz + 0.018f));
                pushTri(verts, Vec3(cx - r, h * 0.88f, cz - r), Vec3(cx + r, h * 0.88f, cz - r), Vec3(cx, h, cz + r),
                        UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 0.5f, 1 }, Vec3(0, 1, 0));
                pushTri(verts, Vec3(cx - r, h * 0.88f, cz + r), Vec3(cx + r, h * 0.88f, cz + r), Vec3(cx, h, cz - r),
                        UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 0.5f, 1 }, Vec3(0, 1, 0));
            }
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:wildflower_patch");
        }

        std::shared_ptr<Mesh> createGuardrailSegment(float length, float height)
        {
            std::vector<Vertex> verts;
            const float hl = length * 0.5f;
            // Galvanized W-beam rail along Z
            pushBox(verts, Vec3(-0.07f, height * 0.52f, -hl), Vec3(0.07f, height * 0.88f, hl));
            // 4 support posts
            for (int i = 0; i < 4; ++i)
            {
                const float z = -hl + (static_cast<float>(i) + 0.5f) * (length / 4.0f);
                pushBox(verts, Vec3(-0.055f, -0.20f, z - 0.055f), Vec3(0.055f, height, z + 0.055f));
            }
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:guardrail_seg");
        }

        std::shared_ptr<Mesh> createWoodenFenceSegment(float length, float height)
        {
            std::vector<Vertex> verts;
            const float hl = length * 0.5f;
            // 2 horizontal timber rails
            pushBox(verts, Vec3(-0.045f, height * 0.36f, -hl), Vec3(0.045f, height * 0.46f, hl));
            pushBox(verts, Vec3(-0.045f, height * 0.74f, -hl), Vec3(0.045f, height * 0.84f, hl));
            // 3 vertical fence posts
            for (int i = 0; i < 3; ++i)
            {
                const float z = -hl + static_cast<float>(i) * (length * 0.5f);
                pushBox(verts, Vec3(-0.07f, -0.15f, z - 0.07f), Vec3(0.07f, height, z + 0.07f));
            }
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:wooden_fence");
        }

        std::shared_ptr<Mesh> createRoadSignPost(float height)
        {
            std::vector<Vertex> verts;
            // Steel post + diamond/rectangular warning/direction board
            pushBox(verts, Vec3(-0.04f, -0.15f, -0.04f), Vec3(0.04f, height, 0.04f));
            pushBox(verts, Vec3(-0.48f, height - 0.72f, 0.04f), Vec3(0.48f, height + 0.10f, 0.10f));
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:road_sign");
        }

        std::shared_ptr<Mesh> createUtilityPole(float height)
        {
            std::vector<Vertex> verts;
            pushCylinder(verts, Vec3(0, -0.3f, 0), 0.16f, 0.11f, height + 0.3f, 6);
            // Cross-arm & insulators near top
            pushBox(verts, Vec3(-1.35f, height - 0.65f, -0.08f), Vec3(1.35f, height - 0.48f, 0.08f));
            pushBox(verts, Vec3(-1.20f, height - 0.48f, -0.05f), Vec3(-1.10f, height - 0.28f, 0.05f));
            pushBox(verts, Vec3( 1.10f, height - 0.48f, -0.05f), Vec3( 1.20f, height - 0.28f, 0.05f));
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:utility_pole");
        }

        std::shared_ptr<Mesh> createBridgeRailingSegment(float length, float height)
        {
            std::vector<Vertex> verts;
            const float hl = length * 0.5f;
            // Stone/concrete curb + top rail + bridge balusters
            pushBox(verts, Vec3(-0.22f, -0.25f, -hl), Vec3(0.22f, 0.32f, hl));
            pushBox(verts, Vec3(-0.14f, height - 0.16f, -hl), Vec3(0.14f, height, hl));
            for (int i = 0; i < 5; ++i)
            {
                const float z = -hl + (static_cast<float>(i) + 0.5f) * (length / 5.0f);
                pushBox(verts, Vec3(-0.10f, 0.32f, z - 0.10f), Vec3(0.10f, height - 0.16f, z + 0.10f));
            }
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:bridge_railing");
        }

        std::shared_ptr<Mesh> createMountainCabinMesh()
        {
            std::vector<Vertex> verts;
            // Stone foundation + timber walls + pitched A-frame roof + stone chimney
            pushBox(verts, Vec3(-3.3f, -0.4f, -2.7f), Vec3(3.3f, 0.35f, 2.7f));
            pushBox(verts, Vec3(-3.1f, 0.35f, -2.5f), Vec3(3.1f, 3.1f, 2.5f));
            // Pitched gable roof (2 angled slabs)
            const Vec3 rL0(-3.6f, 2.95f, -2.85f), rL1(-3.6f, 2.95f, 2.85f);
            const Vec3 rR0( 3.6f, 2.95f, -2.85f), rR1( 3.6f, 2.95f, 2.85f);
            const Vec3 rT0( 0.0f, 5.25f, -2.85f), rT1( 0.0f, 5.25f, 2.85f);
            const Vec3 nL = Vec3(-2.3f, 3.6f, 0.0f).normalized();
            const Vec3 nR = Vec3( 2.3f, 3.6f, 0.0f).normalized();
            pushTri(verts, rL0, rL1, rT1, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 1, 1 }, nL);
            pushTri(verts, rL0, rT1, rT0, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 0, 1 }, nL);
            pushTri(verts, rR1, rR0, rT0, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 1, 1 }, nR);
            pushTri(verts, rR1, rT0, rT1, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 0, 1 }, nR);
            // Gable end triangles
            pushTri(verts, Vec3(-3.1f, 3.1f, -2.5f), Vec3(3.1f, 3.1f, -2.5f), Vec3(0.0f, 5.15f, -2.5f), UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 0.5f, 1 }, Vec3(0, 0, -1));
            pushTri(verts, Vec3(3.1f, 3.1f, 2.5f), Vec3(-3.1f, 3.1f, 2.5f), Vec3(0.0f, 5.15f, 2.5f), UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 0.5f, 1 }, Vec3(0, 0, 1));
            // Stone chimney
            pushBox(verts, Vec3(1.5f, 3.2f, -0.5f), Vec3(2.3f, 5.8f, 0.3f));
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:mountain_cabin");
        }

        std::shared_ptr<Mesh> createRoadsideHouseMesh()
        {
            std::vector<Vertex> verts;
            // Base + main body + porch overhang + pitched roof
            pushBox(verts, Vec3(-4.2f, -0.4f, -3.4f), Vec3(4.2f, 0.30f, 3.4f));
            pushBox(verts, Vec3(-4.0f, 0.30f, -3.2f), Vec3(4.0f, 3.6f, 3.2f));
            pushBox(verts, Vec3(-2.4f, 2.6f, 3.2f), Vec3(2.4f, 2.85f, 4.4f));
            pushBox(verts, Vec3(-2.2f, 0.30f, 4.15f), Vec3(-2.0f, 2.6f, 4.35f));
            pushBox(verts, Vec3( 2.0f, 0.30f, 4.15f), Vec3( 2.2f, 2.6f, 4.35f));
            const Vec3 rL0(-4.5f, 3.45f, -3.6f), rL1(-4.5f, 3.45f, 3.6f);
            const Vec3 rR0( 4.5f, 3.45f, -3.6f), rR1( 4.5f, 3.45f, 3.6f);
            const Vec3 rT0( 0.0f, 5.85f, -3.6f), rT1( 0.0f, 5.85f, 3.6f);
            const Vec3 nL = Vec3(-2.4f, 4.5f, 0.0f).normalized();
            const Vec3 nR = Vec3( 2.4f, 4.5f, 0.0f).normalized();
            pushTri(verts, rL0, rL1, rT1, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 1, 1 }, nL);
            pushTri(verts, rL0, rT1, rT0, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 0, 1 }, nL);
            pushTri(verts, rR1, rR0, rT0, UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 1, 1 }, nR);
            pushTri(verts, rR1, rT0, rT1, UV2{ 0, 0 }, UV2{ 1, 1 }, UV2{ 0, 1 }, nR);
            pushTri(verts, Vec3(-4.0f, 3.6f, -3.2f), Vec3(4.0f, 3.6f, -3.2f), Vec3(0.0f, 5.75f, -3.2f), UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 0.5f, 1 }, Vec3(0, 0, -1));
            pushTri(verts, Vec3(4.0f, 3.6f, 3.2f), Vec3(-4.0f, 3.6f, 3.2f), Vec3(0.0f, 5.75f, 3.2f), UV2{ 0, 0 }, UV2{ 1, 0 }, UV2{ 0.5f, 1 }, Vec3(0, 0, 1));
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:roadside_house");
        }

        std::shared_ptr<Mesh> createScenicViewpointMesh()
        {
            std::vector<Vertex> verts;
            // Timber overlook deck + safety railing + info board
            pushBox(verts, Vec3(-3.5f, -0.35f, -1.8f), Vec3(3.5f, 0.20f, 1.8f));
            pushBox(verts, Vec3(-3.5f, 0.95f, 1.65f), Vec3(3.5f, 1.08f, 1.80f));
            for (int i = -3; i <= 3; i += 2)
            {
                const float x = static_cast<float>(i) * 1.1f;
                pushBox(verts, Vec3(x - 0.07f, 0.20f, 1.65f), Vec3(x + 0.07f, 1.05f, 1.80f));
            }
            // Scenic information kiosk board
            pushBox(verts, Vec3(-1.2f, 0.20f, -1.4f), Vec3(-1.08f, 2.15f, -1.28f));
            pushBox(verts, Vec3( 1.08f, 0.20f, -1.4f), Vec3( 1.2f, 2.15f, -1.28f));
            pushBox(verts, Vec3(-1.25f, 1.25f, -1.42f), Vec3(1.25f, 2.10f, -1.26f));
            return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "builtin:scenic_viewpoint");
        }

    }
}
