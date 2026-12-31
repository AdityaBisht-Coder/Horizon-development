#include "horizon/Core/Version.hpp"
#include "horizon/Physics/Jolt/JoltPhysicsBackend.hpp"
#include "horizon/Physics/PhysicsBackend.hpp"
#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"

#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace horizon;
using namespace horizon::jolt;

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

    bool nearf(float a, float b, float eps = 0.05f)
    {
        return std::fabs(a - b) <= eps;
    }

    class FlatSurface final : public IVehicleSurfaceQuery
    {
    public:
        explicit FlatSurface(float y = 0.0f) : baseY(y) {}
        bool raycast(const Vec3& origin, const Vec3& direction, float maxDistance,
                     std::uint64_t, SurfaceHit& outHit) const override
        {
            if (direction.y >= -1e-4f) return false;
            const float t = (baseY - origin.y) / direction.y;
            if (t < 0.0f || t > maxDistance) return false;
            outHit.hit = true;
            outHit.distance = t;
            outHit.point = origin + direction * t;
            outHit.normal = Vec3(0.0f, 1.0f, 0.0f);
            outHit.entityId = 1;
            outHit.frictionMultiplier = 1.0f;
            return true;
        }
        float baseY;
    };
}

int main()
{
    std::cout << "=== JoltPhysicsTest (Horizon v" << kVersionString
              << ", Jolt v" << JoltPhysicsBackend::getPinnedVersion()
              << " [" << JoltPhysicsBackend::getPinnedCommit() << "]) ===\n";

    // 1. Version & backend init / shutdown lifecycle
    check(kVersionMajor == 0 && kVersionMinor == 39 && kVersionPatch >= 1, "1) Version is 0.39.x (>= 0.39.1)");
    check(kScriptingAbiVersion == 4, "1) C-ABI v4 preserved");
    check(isJoltBackendCompiled(), "1) HORIZON_ENABLE_JOLT compiled in");
    {
        JoltPhysicsBackend backend;
        std::string err;
        check(backend.initialize({}, &err), "1) Backend initializes cleanly: " + err);
        check(backend.isInitialized(), "1) Backend reports initialized");
        backend.shutdown();
        check(!backend.isInitialized(), "2) Backend shuts down cleanly");
    }

    // Main isolated test backend & world
    JoltPhysicsBackend backend;
    std::string err;
    check(backend.initialize({}, &err), "Backend re-init succeeds: " + err);
    JoltPhysicsWorld jworld(backend);
    check(jworld.initialize(&err), "JoltPhysicsWorld initializes cleanly: " + err);

    // 3-6. Rigid-body creation, gravity, ground contact, collision detection, raycast
    {
        auto floor = jworld.addStaticBox(Vec3(0.0f, -1.0f, 0.0f), Vec3(200.0f, 1.0f, 200.0f), Quat{}, SurfaceMaterialType::DryAsphalt, 100);
        auto box = jworld.addDynamicBox(Vec3(0.0f, 5.0f, 0.0f), Vec3(0.5f, 0.5f, 0.5f), 10.0f, Quat{}, 0.6f, 0.1f, 101);
        check(floor.isValid() && box.isValid(), "3) Rigid bodies created");

        for (int i = 0; i < 60; ++i) jworld.stepFixed(1.0f / 120.0f); // 0.5 s free-fall
        const Vec3 fallPos = jworld.getBodyPosition(box);
        check(fallPos.y < 4.0f && fallPos.y > 3.5f, "5) Gravity accelerates box accurately (~3.77 m at 0.5 s)");

        for (int i = 0; i < 300; ++i) jworld.stepFixed(1.0f / 120.0f); // settle on floor
        const Vec3 restPos = jworld.getBodyPosition(box);
        check(nearf(restPos.y, 0.5f, 0.04f), "4,6) Ground contact stops box cleanly at y=0.5m");

        JoltRaycastResult rc{};
        check(jworld.raycast(Vec3(0.0f, 5.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f), 10.0f, rc) && rc.hit && nearf(rc.point.y, 1.0f, 0.05f),
              "Raycast hits resting box top at y=1.0m");

        jworld.removeBody(box);
        jworld.removeBody(floor);
    }

    // 7-15. Full Jolt WheeledVehicleController tests (dry asphalt)
    {
        auto floor = jworld.addStaticBox(Vec3(0.0f, -1.0f, 0.0f), Vec3(1000.0f, 1.0f, 1000.0f), Quat{}, SurfaceMaterialType::DryAsphalt, 200);
        jworld.optimizeBroadPhase();

        VehicleConfig cfg = VehicleConfig::defaultRoadCarConfig();
        JoltVehicleExtraConfig extra;
        extra.testerType = WheelTesterType::CastCylinder;
        extra.useRwdSportsCar = true; // RWD sports car prototype

        JoltVehicle* car = jworld.createVehicle(cfg, extra, 300, &err);
        check(car != nullptr && car->isValid(), "7) JoltVehicle created cleanly: " + err);
        if (car)
        {
            car->reset(Vec3(0.0f, 0.12f, 0.0f), Quat{});

            // 8) Stationary suspension stability (no endless bounce!)
            float minY = 999.0f, maxY = -999.0f;
            for (int i = 0; i < 360; ++i) jworld.stepFixed(1.0f / 120.0f); // settle 3.0 s
            for (int i = 0; i < 240; ++i)
            {
                jworld.stepFixed(1.0f / 120.0f);
                const float y = car->getTelemetry().position.y;
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
            const auto settled = car->getTelemetry();
            std::cout << "  [JOLT SETTLE] y=" << std::fixed << std::setprecision(4) << settled.position.y
                      << " m | oscAmp=" << (maxY - minY) << " m | grounded=" << settled.groundedWheelCount << "/4\n";
            check(settled.groundedWheelCount == 4, "8,12) All 4 wheels grounded at rest");
            check((maxY - minY) < 0.008f, "8) Stationary suspension oscillation < 8 mm (no bouncing!)");

            // 9) Straight-line acceleration (0 -> 30, 60, 100 km/h)
            car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
            float t30 = -1.0f, t60 = -1.0f, t100 = -1.0f;
            float maxSlip = 0.0f;
            for (int i = 0; i < 960; ++i) // up to 8.0 s
            {
                jworld.stepFixed(1.0f / 120.0f);
                const auto t = car->getTelemetry();
                if (t30 < 0.0f && t.speedKmh >= 30.0f) t30 = static_cast<float>(i + 1) / 120.0f;
                if (t60 < 0.0f && t.speedKmh >= 60.0f) t60 = static_cast<float>(i + 1) / 120.0f;
                if (t100 < 0.0f && t.speedKmh >= 100.0f) t100 = static_cast<float>(i + 1) / 120.0f;
                maxSlip = std::max(maxSlip, std::fabs(t.wheels[2].longitudinalSlip));
            }
            const auto accTel = car->getTelemetry();
            std::cout << "  [JOLT ACCEL ] 0-30=" << std::setprecision(2) << t30 << "s | 0-60=" << t60
                      << "s | 0-100=" << t100 << "s | end=" << std::setprecision(1) << accTel.speedKmh
                      << " km/h | G=" << accTel.currentGear << " | RPM=" << std::setprecision(0) << accTel.engineRpm
                      << " | peakRearSlip=" << std::setprecision(2) << maxSlip << "\n";
            check(accTel.speedKmh > 60.0f, "9) Vehicle accelerates past 60 km/h cleanly");
            check(t30 > 0.0f && t60 > 0.0f, "9) Reached 30 and 60 km/h via real drivetrain torque");
            check(maxSlip <= 2.01f, "9) Low-speed longitudinal slip is regularized (<= 2.0, no spike)");

            // 10) Service braking distance & deceleration
            const Vec3 brkStartPos = accTel.position;
            const float brkStartKmh = accTel.speedKmh;
            car->setInputs(VehicleInputs{ 0.0f, 1.0f, 0.0f, false });
            for (int i = 0; i < 480; ++i) jworld.stepFixed(1.0f / 120.0f);
            const auto brkEnd = car->getTelemetry();
            const float brkDist = (brkEnd.position - brkStartPos).length();
            std::cout << "  [JOLT BRAKE ] " << std::setprecision(1) << brkStartKmh << " -> " << brkEnd.speedKmh
                      << " km/h (fwd=" << (brkEnd.forwardSpeedMs * 3.6f) << " km/h) in "
                      << std::setprecision(2) << brkDist << " m\n";
            check(brkEnd.speedKmh < 5.0f, "10) Service brakes stop vehicle smoothly");

            // 11) Steering response left vs right & believable cornering body roll
            car->reset(Vec3(0.0f, 0.14f, 0.0f), Quat{});
            for (int i = 0; i < 60; ++i) jworld.stepFixed(1.0f / 120.0f);
            car->setInputs(VehicleInputs{ 0.7f, 0.0f, 0.65f, false }); // right turn from rest
            float peakRollDeg = 0.0f;
            float peakUpRollDeg = 0.0f;
            float maxCompDiff = 0.0f;
            for (int i = 0; i < 240; ++i)
            {
                jworld.stepFixed(1.0f / 120.0f);
                const auto ct = car->getTelemetry();
                peakRollDeg = std::max(peakRollDeg, std::fabs(ct.orientation.toEulerDeg().z));
                const Vec3 bodyUp = ct.orientation.toMatrix().transformDirection(Vec3(0, 1, 0));
                const Vec3 bodyRight = ct.orientation.toMatrix().transformDirection(Vec3(1, 0, 0));
                const Vec3 flatRight = Vec3(bodyRight.x, 0.0f, bodyRight.z).normalized();
                peakUpRollDeg = std::max(peakUpRollDeg, std::fabs(toDegrees(std::asin(std::clamp(bodyUp.dot(flatRight), -1.0f, 1.0f)))));
                maxCompDiff = std::max(maxCompDiff, std::fabs(ct.wheels[0].compression - ct.wheels[1].compression));
            }
            const auto turnR = car->getTelemetry();
            std::cout << "  [JOLT CORNER ] spd=" << std::setprecision(1) << turnR.speedKmh << " km/h"
                      << " | x=" << std::setprecision(2) << turnR.position.x
                      << " m | yaw=" << std::setprecision(1) << turnR.orientation.toEulerDeg().y
                      << " deg | eulerRoll=" << std::setprecision(2) << peakRollDeg
                      << " deg | trueRoll=" << peakUpRollDeg
                      << " deg | dComp=" << std::setprecision(4) << maxCompDiff << " m\n";
            // Also test steady cornering at ~70 km/h!
            car->reset(Vec3(0.0f, 0.14f, 0.0f), Quat{});
            for (int i = 0; i < 60; ++i) jworld.stepFixed(1.0f / 120.0f);
            car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
            for (int i = 0; i < 360; ++i) jworld.stepFixed(1.0f / 120.0f); // accelerate 3s
            car->setInputs(VehicleInputs{ 0.5f, 0.0f, 0.65f, false });
            float hsRoll = 0.0f, hsDComp = 0.0f, hsLatF = 0.0f, hsSpeed = 0.0f;
            JoltVehicleTelemetry snap{};
            for (int i = 0; i < 180; ++i)
            {
                jworld.stepFixed(1.0f / 120.0f);
                const auto ct = car->getTelemetry();
                const Vec3 bodyUp = ct.orientation.toMatrix().transformDirection(Vec3(0, 1, 0));
                const Vec3 bodyRight = ct.orientation.toMatrix().transformDirection(Vec3(1, 0, 0));
                const Vec3 flatRight = Vec3(bodyRight.x, 0.0f, bodyRight.z).normalized();
                const float rr = std::fabs(toDegrees(std::asin(std::clamp(bodyUp.dot(flatRight), -1.0f, 1.0f))));
                if (rr > hsRoll) { hsRoll = rr; hsSpeed = ct.speedKmh; snap = ct; }
                hsDComp = std::max(hsDComp, std::fabs(ct.wheels[0].compression - ct.wheels[1].compression));
                hsLatF = std::max(hsLatF, std::fabs(ct.wheels[0].lateralImpulse + ct.wheels[1].lateralImpulse) * 120.0f);
            }
            std::cout << "  [JOLT HS TURN] spd=" << std::setprecision(1) << hsSpeed << " km/h"
                      << " | trueRoll=" << std::setprecision(2) << hsRoll
                      << " deg | dComp=" << std::setprecision(4) << hsDComp
                      << " m | frontLatF=" << std::setprecision(0) << hsLatF << " N\n"
                      << "    carY=" << std::setprecision(3) << snap.position.y
                      << " | w0.cpY=" << snap.wheels[0].contactPoint.y
                      << " | suspLen=[" << snap.wheels[0].suspensionLength << "," << snap.wheels[1].suspensionLength
                      << "," << snap.wheels[2].suspensionLength << "," << snap.wheels[3].suspensionLength << "]"
                      << " | Fn=[" << std::setprecision(0)
                      << snap.wheels[0].suspensionImpulse * 120.0f << ","
                      << snap.wheels[1].suspensionImpulse * 120.0f << ","
                      << snap.wheels[2].suspensionImpulse * 120.0f << ","
                      << snap.wheels[3].suspensionImpulse * 120.0f << "] N"
                      << " | Fy=["
                      << snap.wheels[0].lateralImpulse * 120.0f << ","
                      << snap.wheels[1].lateralImpulse * 120.0f << ","
                      << snap.wheels[2].lateralImpulse * 120.0f << ","
                      << snap.wheels[3].lateralImpulse * 120.0f << "] N"
                      << " | angVel=(" << std::setprecision(2) << snap.angularVelocity.x << ","
                      << snap.angularVelocity.y << "," << snap.angularVelocity.z << ")\n";
            check(turnR.position.x > 1.0f && turnR.orientation.toEulerDeg().y < -10.0f,
                  "11) Right steering input rotates yaw right & curves +X");
            check(hsRoll > 0.8f && hsRoll < 15.0f,
                  "11) High-speed cornering produces believable body roll (0.8..15 deg)");

            // 13) Surface friction comparison (DryAsphalt vs Grass)
            car->reset(Vec3(0.0f, 0.12f, 0.0f), Quat{});
            car->setSurfaceFrictionOverride(surfaceMaterialFriction(SurfaceMaterialType::Grass));
            for (int i = 0; i < 60; ++i) jworld.stepFixed(1.0f / 120.0f);
            car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
            for (int i = 0; i < 360; ++i) jworld.stepFixed(1.0f / 120.0f);
            const float grassSpd = car->getTelemetry().speedKmh;
            car->setSurfaceFrictionOverride(surfaceMaterialFriction(SurfaceMaterialType::DryAsphalt));
            car->reset(Vec3(0.0f, 0.12f, 0.0f), Quat{});
            for (int i = 0; i < 60; ++i) jworld.stepFixed(1.0f / 120.0f);
            car->setInputs(VehicleInputs{ 1.0f, 0.0f, 0.0f, false });
            for (int i = 0; i < 360; ++i) jworld.stepFixed(1.0f / 120.0f);
            const float asphaltSpd = car->getTelemetry().speedKmh;
            std::cout << "  [JOLT FRIC  ] 3s accel: DryAsphalt=" << std::setprecision(1) << asphaltSpd
                      << " km/h vs Grass=" << grassSpd << " km/h\n";
            check(asphaltSpd > grassSpd, "13) Dry asphalt yields stronger acceleration traction than grass");

            // 14, 15, 16) Reset, transform sync, debug renderer & Horizon telemetry conversion
            car->reset(Vec3(10.0f, 0.2f, -5.0f), Quat{});
            jworld.stepFixed(1.0f / 120.0f);
            const auto hTel = car->getTelemetry().toHorizonTelemetry();
            check(nearf(hTel.position.x, 10.0f, 0.1f) && nearf(hTel.position.z, -5.0f, 0.1f),
                  "14,15) Reset & transform sync accurate");
            std::vector<VehicleDebugLine> dbg;
            jworld.collectDebugLines(dbg, true, true);
            check(dbg.size() > 12, "16) JoltDebugRenderer emits wireframe lines (" + std::to_string(dbg.size()) + ")");

            // Side-by-side 120 Hz CPU benchmark: Jolt vs Horizon v0.39.0 on identical flat asphalt!
            car->reset(Vec3(0.0f, 0.12f, 0.0f), Quat{});
            car->setInputs(VehicleInputs{ 0.9f, 0.0f, 0.25f, false });
            constexpr int kSteps = 6000; // 50 s sim
            const auto tj0 = std::chrono::steady_clock::now();
            for (int i = 0; i < kSteps; ++i) jworld.stepFixed(1.0f / 120.0f);
            const double joltMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tj0).count();

            VehiclePhysics hvp(cfg);
            FlatSurface flat(0.0f);
            hvp.reset(Vec3(0.0f, 0.12f, 0.0f), Quat{});
            hvp.setInputs(VehicleInputs{ 0.9f, 0.0f, 0.25f, false });
            const auto th0 = std::chrono::steady_clock::now();
            for (int i = 0; i < kSteps; ++i) hvp.stepFixed(1.0f / 120.0f, flat);
            const double horzMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - th0).count();
            std::cout << "  [BENCH 50s  ] Horizon v0.39.0: " << std::setprecision(2) << horzMs << " ms (" << (horzMs * 1000.0 / kSteps)
                      << " us/step) | Jolt v5.7.0: " << joltMs << " ms (" << (joltMs * 1000.0 / kSteps) << " us/step)\n";

            jworld.destroyVehicle(car);
        }
        jworld.removeBody(floor);
    }

    jworld.shutdown();
    backend.shutdown();

    if (gFailures == 0)
    {
        std::cout << "[PASS] All JoltPhysicsTest checks passed!\n";
        return 0;
    }
    std::cerr << "[FAIL] JoltPhysicsTest failed with " << gFailures << " error(s).\n";
    return 1;
}
