#include "horizon/Core/Version.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

using namespace horizon;
namespace fs = std::filesystem;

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

    bool nearf(float a, float b, float eps = 1e-2f)
    {
        return std::fabs(a - b) <= eps;
    }

    class FlatPlaneSurface final : public IVehicleSurfaceQuery
    {
    public:
        explicit FlatPlaneSurface(float y = 0.0f, float slope = 0.0f, float friction = 1.0f)
            : baseY(y), slopeZ(slope), mu(friction)
        {
        }

        bool raycast(const Vec3& origin, const Vec3& direction, float maxDistance,
                     std::uint64_t, SurfaceHit& outHit) const override
        {
            // Plane: y = baseY + slopeZ * (-z) -> normal = normalize(0, 1, slopeZ)
            if (std::fabs(direction.y) < 1e-5f) return false;
            // Solve origin.y + t*direction.y = baseY - slopeZ*(origin.z + t*direction.z)
            const float denom = direction.y + slopeZ * direction.z;
            if (std::fabs(denom) < 1e-5f) return false;
            const float t = (baseY - slopeZ * origin.z - origin.y) / denom;
            if (t < 0.0f || t > maxDistance) return false;
            outHit.hit = true;
            outHit.distance = t;
            outHit.point = origin + direction * t;
            outHit.normal = Vec3(0.0f, 1.0f, slopeZ).normalized();
            outHit.entityId = 9999;
            outHit.frictionMultiplier = mu;
            return true;
        }

        float baseY;
        float slopeZ;
        float mu;
    };

    class BumpySurface final : public IVehicleSurfaceQuery
    {
    public:
        bool raycast(const Vec3& origin, const Vec3& direction, float maxDistance,
                     std::uint64_t, SurfaceHit& outHit) const override
        {
            if (direction.y >= -1e-4f) return false;
            // Height bump under x > 0 (left/right differential bump!)
            const float h = (origin.x > 0.0f) ? 0.10f : 0.0f;
            const float t = (h - origin.y) / direction.y;
            if (t < 0.0f || t > maxDistance) return false;
            outHit.hit = true;
            outHit.distance = t;
            outHit.point = origin + direction * t;
            outHit.normal = Vec3(0.0f, 1.0f, 0.0f);
            outHit.entityId = 9998;
            outHit.frictionMultiplier = 1.0f;
            return true;
        }
    };
}

int main()
{
    std::cout << "=== VehiclePhysicsV390Test (Horizon v" << kVersionString << ", ABI v" << kScriptingAbiVersion << ") ===\n";

    // 0. Version & ABI checks
    check(kVersionMajor > 0 || (kVersionMajor == 0 && (kVersionMinor > 39 || (kVersionMinor == 39 && kVersionPatch >= 0))),
          std::string("Version is >= 0.39.0 (got ") + kVersionString + ")");
    check(kScriptingAbiVersion == 4, "Scripting ABI version is 4");

    // 1. Rigid-body gravity, force integration, torque & quaternion orientation
    {
        VehicleConfig cfg = VehicleConfig::defaultRoadCarConfig();
        cfg.linearDamping = 0.0f;
        cfg.angularDamping = 0.0f;
        VehicleBody body;
        body.configure(cfg);
        body.reset(Vec3(0.0f, 10.0f, 0.0f), Quat{});

        // Pure gravity free-fall for 1.0 s at 120 Hz -> v_y ≈ -9.81, y ≈ 10 - 0.5*9.81 = 5.095
        const float dt = 1.0f / 120.0f;
        for (int i = 0; i < 120; ++i)
        {
            body.clearAccumulators();
            body.integrate(dt);
        }
        check(nearf(body.getLinearVelocity().y, -cfg.gravity, 0.05f), "Rigid body gravity velocity exact");
        check(nearf(body.getPosition().y, 10.0f - 0.5f * cfg.gravity, 0.12f), "Rigid body gravity displacement exact");

        // Force & torque integration
        body.reset(Vec3(0, 0, 0), Quat{});
        body.clearAccumulators();
        body.addForceAtPoint(Vec3(0, 0, -1000.0f), body.getCenterOfMassWorld() + Vec3(1.0f, 0.0f, 0.0f));
        body.integrate(0.1f);
        check(body.getLinearVelocity().z < -0.05f, "Force accelerates chassis forward (-Z)");
        check(body.getAngularVelocity().y > 0.01f, "Off-center force generates yaw torque (r x F)");
        check(std::fabs(body.getOrientation().x * body.getOrientation().x +
                        body.getOrientation().y * body.getOrientation().y +
                        body.getOrientation().z * body.getOrientation().z +
                        body.getOrientation().w * body.getOrientation().w - 1.0f) < 1e-4f,
              "Quaternion stays normalized after torque integration");
    }

    // 2. Suspension static equilibrium, damping & uneven ground response
    {
        VehicleConfig cfg = VehicleConfig::defaultRoadCarConfig();
        VehiclePhysics vp(cfg);
        FlatPlaneSurface flat(0.0f);
        vp.reset(Vec3(0.0f, 0.05f, 0.0f), Quat{});

        // Settle 3 seconds at 120 Hz
        for (int i = 0; i < 360; ++i) vp.stepFixed(1.0f / 120.0f, flat);
        const auto tel = vp.getTelemetry();
        const float expectedTotalN = cfg.mass * cfg.gravity;
        const float actualTotalN = tel.wheels[0].normalLoad + tel.wheels[1].normalLoad +
                                   tel.wheels[2].normalLoad + tel.wheels[3].normalLoad;
        check(tel.groundedWheelCount == 4, "All 4 wheels grounded in static equilibrium");
        check(std::fabs(actualTotalN - expectedTotalN) < expectedTotalN * 0.08f, "Total suspension normal load matches m*g");
        check(std::fabs(tel.linearVelocity.y) < 0.05f, "Damping settles vertical bounce cleanly");
        check(tel.wheels[0].compression > 0.05f && tel.wheels[0].compression < 0.16f, "Static sag is physically reasonable (~0.10m)");

        // Uneven left/right bump test: check both immediate compression delta & settled body roll!
        BumpySurface bumpy;
        vp.reset(Vec3(0.0f, 0.08f, 0.0f), Quat{});
        float peakCompDiff = 0.0f;
        for (int i = 0; i < 240; ++i)
        {
            vp.stepFixed(1.0f / 120.0f, bumpy);
            const auto bt = vp.getTelemetry();
            peakCompDiff = std::max(peakCompDiff, bt.wheels[1].compression - bt.wheels[0].compression);
        }
        const float settledRollDeg = vp.getTelemetry().orientation.toEulerDeg().z;
        check(peakCompDiff > 0.03f, "Right wheels compress more on impact with +X 10cm bump");
        check(settledRollDeg > 1.0f, "Chassis rolls left physically over +X 10cm bump");
    }

    // 3. Tire physics: traction, lateral grip, slip, load sensitivity & friction ellipse
    {
        TireConfig tc;
        WheelMountConfig wc = VehicleConfig::defaultRoadCarConfig().wheels[0];
        VehicleWheelState ws;
        ws.reset(wc);
        ws.grounded = true;
        ws.normalLoad = 3500.0f;

        // Longitudinal traction when wheel spins faster than ground
        ws.angularVelocity = 40.0f;
        const TireForceResult trac = VehicleTire::computeForces(
            tc, wc, ws, Vec3(0, 0, -1), Vec3(1, 0, 0), Vec3(0, 0, -8.0f), false, 1.0f);
        check(trac.slipRatio > 0.1f && trac.longForce > 500.0f, "Positive slip ratio creates forward traction");

        // Lateral grip opposes sideways velocity
        ws.angularVelocity = 8.0f / wc.radius;
        const TireForceResult lat = VehicleTire::computeForces(
            tc, wc, ws, Vec3(0, 0, -1), Vec3(1, 0, 0), Vec3(4.0f, 0, -10.0f), false, 1.0f);
        check(lat.slipAngleRad > 0.1f && lat.latForce < -500.0f, "Lateral tire force opposes slip angle");

        // Friction ellipse constraint prevents impossible simultaneous peak Fx + Fy
        ws.angularVelocity = 60.0f;
        const TireForceResult comb = VehicleTire::computeForces(
            tc, wc, ws, Vec3(0, 0, -1), Vec3(1, 0, 0), Vec3(12.0f, 0, -5.0f), false, 1.0f);
        const float fxMax = ws.normalLoad * tc.peakGripLong * 1.05f;
        const float fyMax = ws.normalLoad * tc.peakGripLat * 1.05f;
        const float ellipse = (comb.longForce / fxMax) * (comb.longForce / fxMax) +
                              (comb.latForce / fyMax) * (comb.latForce / fyMax);
        check(ellipse <= 1.05f, "Friction ellipse bounds combined longitudinal + lateral forces");
    }

    // 4. Acceleration, gear shifting, braking (no instant stop!), steering (Ackermann) & weight transfer
    {
        VehiclePhysics vp(VehicleConfig::defaultRoadCarConfig());
        FlatPlaneSurface flat(0.0f);
        vp.reset(Vec3(0.0f, 0.0f, 0.0f), Quat{});
        for (int i = 0; i < 60; ++i) vp.stepFixed(1.0f / 120.0f, flat);

        // Full throttle for 4.5 s
        vp.setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
        bool sawFrontRearWeightTransfer = false;
        int maxGear = 1;
        for (int i = 0; i < 540; ++i)
        {
            vp.stepFixed(1.0f / 120.0f, flat);
            const auto t = vp.getTelemetry();
            if (t.currentGear > maxGear) maxGear = t.currentGear;
            const float rearN = t.wheels[2].normalLoad + t.wheels[3].normalLoad;
            const float frontN = t.wheels[0].normalLoad + t.wheels[1].normalLoad;
            if (rearN > frontN + 200.0f) sawFrontRearWeightTransfer = true;
        }
        const auto acc = vp.getTelemetry();
        check(acc.speedMs > 18.0f, "Vehicle accelerates strongly under full throttle (AWD)");
        check(maxGear >= 2, "Automatic transmission shifts up past 1st gear");
        check(sawFrontRearWeightTransfer, "Acceleration shifts normal load onto rear tires");
        check(acc.wheels[0].angularVelocity > 25.0f, "Driven wheels spin up physically");

        // Braking transfer & gradual stop (MUST NOT stop instantaneously!)
        const float speedBeforeBrake = acc.speedMs;
        vp.setInputs(VehicleInputs{ 0.0f, 1.0f, 0.0f, false });
        vp.stepFixed(1.0f / 120.0f, flat);
        const auto brk1 = vp.getTelemetry();
        check(brk1.speedMs > speedBeforeBrake * 0.90f, "Braking does NOT instantly stop vehicle in one tick");
        bool sawDiveTransfer = false;
        float minSpeedDuringBrake = speedBeforeBrake;
        for (int i = 0; i < 360; ++i)
        {
            vp.stepFixed(1.0f / 120.0f, flat);
            const auto bt = vp.getTelemetry();
            minSpeedDuringBrake = std::min(minSpeedDuringBrake, bt.speedMs);
            const float frontN = bt.wheels[0].normalLoad + bt.wheels[1].normalLoad;
            const float rearN = bt.wheels[2].normalLoad + bt.wheels[3].normalLoad;
            if (frontN > rearN + 300.0f) sawDiveTransfer = true;
        }
        check(sawDiveTransfer, "Braking transfers weight forward onto front tires");
        check(minSpeedDuringBrake < 1.5f, "Service brakes decelerate vehicle smoothly to rest");

        // Ackermann steering & lateral weight transfer & real yaw rotation
        vp.reset(Vec3(0.0f, 0.0f, 0.0f), Quat{});
        for (int i = 0; i < 40; ++i) vp.stepFixed(1.0f / 120.0f, flat);
        vp.setInputs(VehicleInputs{ 0.75f, 0.0f, 0.85f, false }); // Right turn
        bool sawLatTransfer = false;
        for (int i = 0; i < 300; ++i)
        {
            vp.stepFixed(1.0f / 120.0f, flat);
            const auto ct = vp.getTelemetry();
            const float leftN = ct.wheels[0].normalLoad + ct.wheels[2].normalLoad;
            const float rightN = ct.wheels[1].normalLoad + ct.wheels[3].normalLoad;
            if (leftN > rightN + 250.0f) sawLatTransfer = true;
        }
        const auto turnTel = vp.getTelemetry();
        check(std::fabs(turnTel.wheels[1].steerAngleRad) > std::fabs(turnTel.wheels[0].steerAngleRad),
              "Ackermann: inner right wheel turns sharper than outer left wheel on right turn");
        check(turnTel.orientation.toEulerDeg().y < -10.0f, "Tire forces rotate chassis yaw right naturally");
        check(sawLatTransfer, "Right cornering transfers normal load onto outer left tires");
    }

    // 5. Fixed-timestep FPS independence (30 FPS vs 60 FPS vs 144 FPS match closely!)
    {
        auto runAtFps = [&](int fps) {
            VehiclePhysics vp(VehicleConfig::defaultRoadCarConfig());
            FlatPlaneSurface flat(0.0f);
            vp.reset(Vec3(0, 0, 0), Quat{});
            vp.setInputs(VehicleInputs{ 0.8f, 0.0f, 0.25f, false });
            const float fdt = 1.0f / static_cast<float>(fps);
            const int frames = fps * 2;
            for (int f = 0; f < frames; ++f) vp.update(fdt, flat);
            return vp.getTelemetry();
        };
        const auto t30 = runAtFps(30);
        const auto t60 = runAtFps(60);
        const auto t144 = runAtFps(144);
        check(std::fabs(t30.speedMs - t60.speedMs) < 0.6f, "30 FPS vs 60 FPS speed matches via 120 Hz accumulator");
        check(std::fabs(t60.speedMs - t144.speedMs) < 0.6f, "60 FPS vs 144 FPS speed matches via 120 Hz accumulator");
    }

    // 6. Guardrail & static obstacle collision response + Vehicle-to-Vehicle collision
    {
        VehiclePhysics vp(VehicleConfig::defaultRoadCarConfig());
        FlatPlaneSurface flat(0.0f);
        vp.setGuardrailSegments({ VehicleWallSegment{ Vec3(2.2f, 0.0f, -50.0f), Vec3(2.2f, 0.0f, 50.0f), 1.5f, 0.25f, 0.4f } });
        vp.reset(Vec3(0.0f, 0.0f, 0.0f), Quat{});
        vp.setInputs(VehicleInputs{ 0.7f, 0.0f, 0.65f, false });
        bool hitWall = false;
        for (int i = 0; i < 480; ++i)
        {
            vp.stepFixed(1.0f / 120.0f, flat);
            if (vp.getTelemetry().collisionOccurred) hitWall = true;
        }
        check(hitWall, "Vehicle detects and responds to guardrail segment collision");
        check(vp.getBody().getPosition().x < 2.2f, "Guardrail prevents vehicle from tunneling through barrier");

        VehiclePhysics vA(VehicleConfig::defaultRoadCarConfig());
        VehiclePhysics vB(VehicleConfig::defaultRoadCarConfig());
        vA.reset(Vec3(0, 0, 0), Quat{});
        vB.reset(Vec3(0, 0, -1.8f), Quat{});
        vA.getBody().setLinearVelocity(Vec3(0, 0, -10.0f));
        const bool pairHit = VehiclePhysics::resolveVehiclePairCollision(vA, vB);
        check(pairHit && vB.getBody().getLinearVelocity().z < -1.0f, "Vehicle-to-vehicle impulse transfers momentum");
    }

    // 7. VehicleConfig .hveh save/load round-trip & sanitization
    {
        VehicleConfig src = VehicleConfig::defaultRoadCarConfig();
        src.name = "RallyTestCar";
        src.mass = 1280.0f;
        src.drivetrain.layout = DrivetrainLayout::RWD;
        const fs::path tmp = fs::temp_directory_path() / "horizon_v390_test.hveh";
        std::string err;
        check(src.saveToFile(tmp.string(), &err), "VehicleConfig saves .hveh: " + err);
        VehicleConfig dst;
        check(dst.loadFromFile(tmp.string(), &err), "VehicleConfig loads .hveh: " + err);
        check(dst.name == "RallyTestCar" && nearf(dst.mass, 1280.0f) && dst.drivetrain.layout == DrivetrainLayout::RWD,
              "VehicleConfig round-trip preserves key properties");
        std::error_code ec;
        fs::remove(tmp, ec);
    }

    // 8. PhysicsWorld triangle-mesh raycast regression (used by real suspension queries!)
    {
        World world;
        GameObject& ground = world.createObject("TestRoad");
        ground.setMesh(Mesh::createPlane());
        ground.getTransform().scale = Vec3(50.0f, 1.0f, 50.0f);
        GameObject& car = world.createObject("CarRoot");
        GameObject& childWheel = world.createObject("WheelMesh");
        childWheel.setMesh(Mesh::createCube());
        childWheel.setParentId(car.getId());
        childWheel.getTransform().position = Vec3(0.0f, 0.34f, 0.0f);

        PhysicsWorld phys;
        RaycastHit hit{};
        const bool ok = phys.raycastMeshes(world, Ray(Vec3(0.0f, 2.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f)), hit, car.getId(), 10.0f);
        check(ok && hit.objectId == ground.getId() && nearf(hit.point.y, 0.0f, 0.05f),
              "raycastMeshes hits road plane and ignores vehicle & child wheel meshes");
    }

    // 9. Solver micro-benchmark (honest wall timing of 120 Hz fixed steps)
    {
        VehiclePhysics vp(VehicleConfig::defaultRoadCarConfig());
        FlatPlaneSurface flat(0.0f);
        vp.reset(Vec3(0, 0, 0), Quat{});
        vp.setInputs(VehicleInputs{ 0.9f, 0.0f, 0.25f, false });
        constexpr int kSteps = 12000; // 100 simulated seconds at 120 Hz!
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < kSteps; ++i) vp.stepFixed(1.0f / 120.0f, flat);
        const double totalMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::cout << "[BENCH] 12,000 fixed 120 Hz vehicle steps (100 s sim): "
                  << totalMs << " ms total (" << (totalMs * 1000.0 / kSteps) << " us/step)\n";
    }

    if (gFailures == 0)
    {
        std::cout << "[PASS] All VehiclePhysicsV390Test checks passed!\n";
        return 0;
    }
    std::cerr << "[FAIL] VehiclePhysicsV390Test failed with " << gFailures << " error(s).\n";
    return 1;
}
