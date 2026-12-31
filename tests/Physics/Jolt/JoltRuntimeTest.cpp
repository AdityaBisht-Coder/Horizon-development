#include "horizon/Core/Version.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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

    std::shared_ptr<Mesh> makeFlatRoadMesh(float halfX, float halfZ, float y)
    {
        // Two counter-clockwise upward-facing triangles
        std::vector<Vertex> verts = {
            { -halfX, y,  halfZ, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f },
            {  halfX, y,  halfZ, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f },
            {  halfX, y, -halfZ, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f },
            { -halfX, y,  halfZ, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f },
            {  halfX, y, -halfZ, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f },
            { -halfX, y, -halfZ, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f }
        };
        return std::make_shared<Mesh>(std::move(verts), MeshType::CustomObj, "test_road");
    }
}

int main()
{
    std::cout << "=== JoltRuntimeTest (Horizon v" << kVersionString << ") ===\n";

    check(kVersionMajor == 0 && kVersionMinor == 39 && kVersionPatch == 2, "Version is 0.39.2");
    check(kScriptingAbiVersion == 4, "C-ABI v4 preserved");
    check(kSceneFormatVersion == 2, "Scene format v2 preserved");
    check(isJoltBackendCompiled(), "HORIZON_ENABLE_JOLT compiled in");

    World world;
    auto& road = world.createObject("MountainRoad");
    road.setMesh(makeFlatRoadMesh(40.0f, 500.0f, 0.0f));
    auto& carObj = world.createObject("PlayerCar");
    carObj.getTransform().position = Vec3(0.0f, 0.25f, 0.0f);

    PhysicsWorld physics;
    ScriptEngine scripts;
    scripts.bindContext(&world, nullptr, nullptr, nullptr, &physics);

    // 1. Default backend is strictly Horizon Physics.
    check(scripts.getPhysicsBackend() == PhysicsBackendType::Horizon, "1) Default backend is Horizon");

    // 2. Horizon backend creates a real VehiclePhysics instance & steps cleanly.
    const VehicleConfig cfg = VehicleConfig::defaultRoadCarConfig();
    std::string err;
    check(scripts.createVehicleForBackend(carObj.getId(), cfg, &err), "2) Horizon vehicle created: " + err);
    check(scripts.getVehicle(carObj.getId()) != nullptr, "2) Horizon getVehicle returns live VehiclePhysics*");
    check(scripts.getActiveVehicleCount() == 1, "2) Active vehicle count is 1 on Horizon");
    scripts.resetVehicle(carObj.getId(), Vec3(0.0f, 0.14f, 0.0f), Quat{});
    for (int i = 0; i < 60; ++i) scripts.stepAllVehicles(world, physics, 1.0f / 120.0f);
    VehicleTelemetry hTel{};
    check(scripts.getVehicleTelemetry(carObj.getId(), hTel), "2) Horizon telemetry query succeeds");

    // 3. Switching to Jolt clears Horizon vehicles (prevents double simulation / stale handles).
    check(scripts.setPhysicsBackend(PhysicsBackendType::Jolt, &err), "3) Switch to Jolt succeeds: " + err);
    check(scripts.getPhysicsBackend() == PhysicsBackendType::Jolt, "3) Active backend is Jolt");
    check(scripts.getActiveVehicleCount() == 0, "3) Old Horizon vehicle cleared on backend switch");
    check(scripts.getVehicles().empty(), "3) Horizon vehicle map empty on Jolt backend");

    // 4. Jolt backend creates a genuine JoltVehicle (NO fake VehiclePhysics wrapper, NO duplicates).
    check(scripts.createVehicleForBackend(carObj.getId(), cfg, &err), "4) Jolt vehicle created: " + err);
    check(scripts.getVehicle(carObj.getId()) == nullptr, "4) No fake Horizon VehiclePhysics wrapper on Jolt");
    check(scripts.hasVehicle(carObj.getId()), "4) hasVehicle reports true for Jolt vehicle");
    check(scripts.getActiveVehicleCount() == 1, "4) Active vehicle count is 1 on Jolt");
    // Re-creating on same entity ID must replace cleanly (no duplicate simulation).
    check(scripts.createVehicleForBackend(carObj.getId(), cfg, &err), "4) Re-creating same entity ID succeeds");
    check(scripts.getActiveVehicleCount() == 1, "4) Duplicate vehicle creation prevented (count stays 1)");

    // 5. Static road MeshShape + guardrails auto-populated on first step, real Jolt physics executes.
    scripts.setSharedGuardrails({ VehicleWallSegment{ Vec3(12.0f, 0.0f, 50.0f), Vec3(12.0f, 0.0f, -500.0f), 1.5f } });
    scripts.resetVehicle(carObj.getId(), Vec3(0.0f, 0.25f, 0.0f), Quat{});
    for (int i = 0; i < 240; ++i) scripts.stepAllVehicles(world, physics, 1.0f / 120.0f);
    check(scripts.isJoltWorldPopulated(), "5) Jolt static world auto-populated with road MeshShape + guardrails");
    VehicleTelemetry jSettle{};
    bool autoTrans = false;
    check(scripts.getVehicleTelemetry(carObj.getId(), jSettle, &autoTrans), "5) Jolt telemetry query succeeds");
    std::cout << "  [JOLT RUNTIME SETTLE] y=" << std::fixed << std::setprecision(4) << jSettle.position.y
              << " m | grounded=" << jSettle.groundedWheelCount << "/4 | auto=" << autoTrans << "\n";
    check(jSettle.groundedWheelCount == 4, "5) All 4 wheels grounded on Jolt road MeshShape");

    // 6. Throttle -> real acceleration, gear shift, steering, telemetry sync, debug lines.
    scripts.setVehicleInputs(carObj.getId(), VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
    float maxSlip = 0.0f;
    for (int i = 0; i < 480; ++i)
    {
        scripts.stepAllVehicles(world, physics, 1.0f / 120.0f);
        VehicleTelemetry st{};
        if (scripts.getVehicleTelemetry(carObj.getId(), st))
        {
            for (int w = 0; w < 4; ++w) maxSlip = std::max(maxSlip, std::fabs(st.wheels[w].slipRatio));
        }
    }
    scripts.syncAllVehiclesToTransforms(world);
    VehicleTelemetry jAccel{};
    scripts.getVehicleTelemetry(carObj.getId(), jAccel);
    std::cout << "  [JOLT RUNTIME ACCEL ] speed=" << std::setprecision(1) << jAccel.speedKmh
              << " km/h | z=" << std::setprecision(2) << jAccel.position.z
              << " m | gear=" << jAccel.currentGear << " | rpm=" << std::setprecision(0) << jAccel.engineRpm
              << " | maxSlip=" << std::setprecision(2) << maxSlip << "\n";
    check(jAccel.speedKmh > 55.0f && jAccel.position.z < -20.0f, "6) Jolt accelerates vehicle forward (-Z) on road MeshShape");
    check(jAccel.currentGear >= 2, "6) Jolt auto-transmission shifts up under throttle");
    check(maxSlip <= 2.01f, "6) Telemetry longitudinal slip stays regularized (<= 2.0)");
    check(std::fabs(carObj.getTransform().position.z - jAccel.position.z) < 0.05f, "6) Transform synced from Jolt physics");

    std::vector<VehicleDebugLine> dbg;
    scripts.collectAllVehicleDebugLines(dbg);
    check(dbg.size() >= 12, "6) Jolt emits vehicle debug wireframe lines (" + std::to_string(dbg.size()) + ")");

    // 7. Reset + manual gear + brake check.
    check(scripts.setVehicleAutoTransmission(carObj.getId(), false), "7) Disable auto transmission succeeds");
    check(scripts.setVehicleGearIndex(carObj.getId(), 3), "7) Manual gear change (gearIdx=3 -> 2nd) succeeds");
    scripts.setVehicleInputs(carObj.getId(), VehicleInputs{ 0.0f, 1.0f, 0.0f, false });
    for (int i = 0; i < 360; ++i) scripts.stepAllVehicles(world, physics, 1.0f / 120.0f);
    VehicleTelemetry jBrake{};
    scripts.getVehicleTelemetry(carObj.getId(), jBrake);
    check(jBrake.speedKmh < jAccel.speedKmh * 0.4f, "7) Braking decelerates Jolt vehicle significantly");

    scripts.resetVehicle(carObj.getId(), Vec3(0.0f, 0.25f, 0.0f), Quat{});
    scripts.syncAllVehiclesToTransforms(world);
    VehicleTelemetry jReset{};
    scripts.getVehicleTelemetry(carObj.getId(), jReset);
    check(jReset.speedKmh < 0.5f && std::fabs(jReset.position.z) < 0.2f, "7) Reset restores stationary Jolt state");

    // 8. Switching back to Horizon clears Jolt vehicles cleanly.
    check(scripts.setPhysicsBackend(PhysicsBackendType::Horizon, &err), "8) Switch back to Horizon succeeds");
    check(scripts.getPhysicsBackend() == PhysicsBackendType::Horizon, "8) Active backend restored to Horizon");
    check(scripts.getActiveVehicleCount() == 0, "8) Jolt vehicles cleared on switch back to Horizon");

    if (gFailures == 0)
    {
        std::cout << "[PASS] All JoltRuntimeTest checks passed!\n";
        return 0;
    }
    std::cerr << "[FAIL] JoltRuntimeTest failed with " << gFailures << " error(s).\n";
    return 1;
}
