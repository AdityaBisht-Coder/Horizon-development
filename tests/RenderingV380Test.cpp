#include "horizon/Core/Math.hpp"
#include "horizon/Core/Version.hpp"
#include "horizon/Renderer/EnvironmentSystems.hpp"
#include "horizon/Renderer/GraphicsSettings.hpp"
#include "horizon/Scene/World.hpp"

#include <cmath>
#include <iostream>
#include <memory>
#include <string>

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

    bool nearf(float a, float b, float eps = 1e-3f) noexcept
    {
        return std::fabs(a - b) <= eps;
    }
}

int main()
{
    check(kVersionMajor > 0 || (kVersionMajor == 0 && kVersionMinor >= 38), "Version is >= 0.38.0");
    check(kScriptingAbiVersion >= 3, "Scripting ABI >= v3 preserved");
    check(kSceneFormatVersion == 2, "Scene format v2 preserved");

    // 1. Frustum extraction & intersection / rejection
    {
        const Mat4 view = Mat4::lookAt(Vec3(0, 2, 10), Vec3(0, 2, 0), Vec3(0, 1, 0));
        const Mat4 proj = Mat4::perspective(toRadians(60.0f), 16.0f / 9.0f, 0.5f, 100.0f);
        const Mat4 vp = Mat4::multiply(proj, view);
        Frustum f;
        f.extractFromViewProjection(vp);

        check(f.intersectsSphere(Vec3(0, 2, 0), 1.0f), "Frustum includes centered sphere");
        check(!f.intersectsSphere(Vec3(0, 2, 25), 1.0f), "Frustum rejects sphere behind camera");
        check(!f.intersectsSphere(Vec3(0, 2, -120), 1.0f), "Frustum rejects sphere beyond far plane");
        check(!f.intersectsSphere(Vec3(90, 2, 0), 1.0f), "Frustum rejects sphere far outside right plane");

        // Partially intersecting sphere / AABB must NEVER be culled!
        check(f.intersectsSphere(Vec3(0, 2, -90.5f), 2.0f), "Frustum keeps sphere crossing far plane");
        const AABB straddleNear(Vec3(-1, 1, 9.0f), Vec3(1, 3, 12.0f));
        check(f.intersectsAABB(straddleNear), "Frustum keeps AABB intersecting camera near plane");
        const AABB outsideLeft(Vec3(-200, 0, -5), Vec3(-190, 5, 5));
        check(!f.intersectsAABB(outsideLeft), "Frustum rejects AABB far left");

        // Rotated & scaled transformAABB stays conservative
        const Mat4 rotScale = Mat4::fromTRS(Vec3(0, 0, 0), Vec3(0, 45.0f, 0), Vec3(2.0f, 1.0f, 2.0f));
        const AABB localBox(Vec3(-1, -1, -1), Vec3(1, 1, 1));
        const AABB worldBox = Frustum::transformAABB(localBox, rotScale);
        check(worldBox.max.x > 2.7f && worldBox.max.z > 2.7f, "transformAABB expands conservatively under 45-deg yaw");
        check(nearf(worldBox.max.y, 1.0f), "transformAABB preserves vertical extent");
    }

    // 2. LOD selection & hysteresis anti-flicker
    {
        auto m0 = EnvironmentMeshes::createSimplifiedPineLOD(0.55f, 2.0f, 0.58f, 12);
        auto m1 = EnvironmentMeshes::createSimplifiedPineLOD(0.55f, 2.0f, 0.58f, 5);
        auto m2 = EnvironmentMeshes::createCrossBillboardLOD(1.15f, 2.0f, -0.45f);
        auto grass = EnvironmentMeshes::createGrassTuft(0.6f, 0.45f, 3);

        check(m0->getTriangleCount() > m1->getTriangleCount(), "LOD0 mesh has strictly more triangles than LOD1");
        check(m1->getTriangleCount() > m2->getTriangleCount(), "LOD1 mesh has strictly more triangles than LOD2 billboard");
        check(m2->getTriangleCount() == 6, "Cross conifer billboard LOD2 has 6 triangles (2 perpendicular 3-tier silhouettes)");
        check(grass->getTriangleCount() == 9, "3-blade pointed curved grass tuft has 9 triangles");
        Material ov;
        ov.color = Vec3(0.16f, 0.24f, 0.14f);
        LODLevel ovLvl{ m2, 200.0f, true, ov };
        check(ovLvl.hasMaterialOverride && nearf(ovLvl.material.color.y, 0.24f), "LODLevel stores optional material override cleanly");

        LODGroup group;
        group.hysteresis = 5.0f;
        group.maxRenderDistance = 200.0f;
        group.levels = { { m2, 200.0f }, { m0, 40.0f }, { m1, 100.0f } }; // intentionally unsorted
        group.sortLevels();

        check(group.selectLevel(10.0f) == 0, "10m selects LOD0");
        check(group.selectLevel(60.0f) == 1, "60m selects LOD1");
        check(group.selectLevel(150.0f) == 2, "150m selects LOD2");
        check(group.selectLevel(210.0f) == -1, "210m beyond maxRenderDistance culls to -1");

        // Hysteresis holds previous LOD inside [threshold-hyst, threshold+hyst]!
        check(group.selectLevel(43.0f, 0, 1.0f) == 0, "Hysteresis keeps LOD0 at 43m (threshold 40+5)");
        check(group.selectLevel(47.0f, 0, 1.0f) == 1, "Moves from LOD0 -> LOD1 past 45m");
        check(group.selectLevel(37.0f, 1, 1.0f) == 1, "Hysteresis keeps LOD1 at 37m (threshold 40-5)");
        check(group.selectLevel(33.0f, 1, 1.0f) == 0, "Moves from LOD1 -> LOD0 below 35m");
        check(group.selectLevel(50.0f, -1, 0.5f) == 1, "LOD bias 0.5 selects LOD1 at scaled boundary 50m");
        check(group.selectLevel(51.0f, -1, 0.5f) == 2, "LOD bias 0.5 selects LOD2 past scaled 50m threshold");
        check(group.selectLevel(101.0f, -1, 0.5f) == -1, "LOD bias 0.5 culls past scaled 100m maxRenderDistance");
    }

    // 3. InstancedGroup transforms, tints, visibility, dirty tracking & World integration
    {
        World world;
        auto mesh = Mesh::createCube();
        InstancedGroup& grp = world.createInstancedGroup("TestTrees");
        grp.setCategory("trees");
        grp.setMesh(mesh, 300.0f);
        const std::uint64_t v0 = grp.getVersion();

        const std::size_t i0 = grp.addInstance(Mat4::translation(Vec3(0, 0, 0)), Vec3(1.0f, 0.9f, 0.8f), true);
        const std::size_t i1 = grp.addInstance(Mat4::fromTRS(Vec3(10, 0, 0), Vec3(0, 45, 0), Vec3(3, 2, 1)), Vec3(0.8f, 1.0f, 0.8f), true);
        check(grp.getInstanceCount() == 2, "InstancedGroup added 2 instances");
        check(grp.getVersion() > v0, "addInstance bumps dirty version");
        check(nearf(grp.getInstanceMaxScale(i1), 3.0f), "getInstanceMaxScale tracks max axis scale");

        check(grp.updateInstanceTint(i0, Vec3(0.5f, 0.6f, 0.7f)), "updateInstanceTint succeeds");
        check(grp.setInstanceVisible(i1, false) && !grp.getInstances()[i1].visible, "setInstanceVisible hides instance");
        check(!grp.setInstanceVisible(99, false), "Out-of-bounds setInstanceVisible returns false");

        // Deterministic density hash in [0, 1)
        const float hA = InstancedGroup::stableDensityHash(42, grp.getId());
        const float hB = InstancedGroup::stableDensityHash(42, grp.getId());
        check(hA >= 0.0f && hA < 1.0f && hA == hB, "stableDensityHash is deterministic in [0,1)");

        check(world.findInstancedGroupByName("TestTrees") == &grp, "World lookup finds InstancedGroup");
        check(world.removeInstancedGroup("TestTrees") && world.getInstancedGroupCount() == 0, "World removes InstancedGroup cleanly");
    }

    // 4. Fog evaluation (Linear, Exp, Exp2, Height falloff, sanitization)
    {
        FogSettings fog;
        fog.mode = FogMode::None;
        check(nearf(fog.evaluateFactor(100.0f), 0.0f), "Fog None always returns 0");

        fog.mode = FogMode::Linear;
        fog.start = 20.0f; fog.end = 120.0f;
        check(nearf(fog.evaluateFactor(10.0f), 0.0f), "Linear fog 0 before start");
        check(nearf(fog.evaluateFactor(70.0f), 0.5f), "Linear fog 0.5 at midpoint");
        check(nearf(fog.evaluateFactor(200.0f), 1.0f), "Linear fog clamps at 1 beyond end");

        fog.mode = FogMode::Exp;
        fog.density = 0.01f;
        check(nearf(fog.evaluateFactor(100.0f), 1.0f - std::exp(-1.0f), 1e-3f), "Exp fog formula exact");

        fog.mode = FogMode::Exp2;
        fog.density = 0.01f;
        check(nearf(fog.evaluateFactor(100.0f), 1.0f - std::exp(-1.0f), 1e-3f), "Exp2 fog formula exact");
        check(fog.evaluateFactor(50.0f) < fog.evaluateFactor(100.0f), "Exp2 fog increases with distance");

        // Height falloff reduces fog above heightBase
        fog.heightBase = 0.0f;
        fog.heightFalloff = 0.05f;
        check(fog.evaluateFactor(100.0f, 30.0f) < fog.evaluateFactor(100.0f, 0.0f), "Height falloff thins fog at higher altitude");

        // Sanitization clamps invalid values
        fog.color[0] = 9.0f; fog.density = -1.0f; fog.end = 5.0f; fog.start = 50.0f;
        fog.sanitize();
        check(fog.color[0] <= 1.0f && fog.density >= 0.0f && fog.end > fog.start, "Fog sanitize protects invalid values");
    }

    // 5. GraphicsSettings presets
    {
        GraphicsSettings gs;
        gs.applyPreset(QualityPreset::VeryLow);
        check(gs.vegetationDensity < 0.5f && gs.shadowMapSize == 0, "VeryLow preset trims vegetation & shadows");
        gs.applyPreset(QualityPreset::High);
        check(gs.enableInstancing && gs.enableFrustumCulling && gs.enableLOD && gs.shadowMapSize == 2048, "High preset enables v0.38 stack");
    }

    if (gFailures == 0)
    {
        std::cout << "[PASS] All RenderingV380Test checks passed!\n";
        return 0;
    }
    std::cerr << "[FAIL] RenderingV380Test failed with " << gFailures << " error(s).\n";
    return 1;
}
