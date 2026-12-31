#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Camera/VehicleCameraController.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Vehicle/VehicleAssetConfig.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>

namespace
{
    int gPassed = 0;
    int gFailed = 0;

    void check(bool cond, const std::string& label)
    {
        if (cond) { ++gPassed; std::cout << "[PASS] " << label << '\n'; }
        else { ++gFailed; std::cerr << "[FAIL] " << label << '\n'; }
    }

    bool near(float a, float b, float eps = 1e-3f)
    {
        return std::fabs(a - b) <= eps;
    }

    horizon::Quat fromEulerDegLocal(const horizon::Vec3& deg)
    {
        const float hx = horizon::toRadians(deg.x) * 0.5f;
        const float hy = horizon::toRadians(deg.y) * 0.5f;
        const float hz = horizon::toRadians(deg.z) * 0.5f;
        const float cx = std::cos(hx), sx = std::sin(hx);
        const float cy = std::cos(hy), sy = std::sin(hy);
        const float cz = std::cos(hz), sz = std::sin(hz);
        return horizon::Quat{
            sy * cx * sz + cy * sx * cz,
            sy * cx * cz - cy * sx * sz,
            cy * cx * sz - sy * sx * cz,
            cy * cx * cz + sy * sx * sz
        };
    }

    horizon::VehicleTelemetry makeCarTelemetry(const horizon::Vec3& pos, const horizon::Vec3& eulerDeg, float speedMs = 0.0f)
    {
        horizon::VehicleTelemetry t{};
        t.position = pos;
        t.orientation = fromEulerDegLocal(eulerDeg);
        t.speedMs = speedMs;
        t.speedKmh = speedMs * 3.6f;
        for (int i = 0; i < 4; ++i)
        {
            t.wheels[static_cast<std::size_t>(i)].grounded = true;
            t.wheels[static_cast<std::size_t>(i)].suspensionLength = 0.22f;
        }
        return t;
    }
}

int main()
{
    using namespace horizon;
    namespace fs = std::filesystem;

    // 1. VehicleAssetConfig load & round-trip validation
    {
        VehicleAssetConfig ac;
        std::string err;
        fs::path cfgPath = "config/vehicles/valiant_gt_v05.hvasset";
        if (!fs::exists(cfgPath)) cfgPath = "../../config/vehicles/valiant_gt_v05.hvasset";
        check(ac.loadFromFile(cfgPath.string(), &err), "Loaded config/vehicles/valiant_gt_v05.hvasset: " + err);
        check(ac.assetName == "ValiantGT_1982_v05", "Asset name matches ValiantGT_1982_v05");
        check(ac.exhaustOutletsLocal.size() == 2, "Exact dual exhaust outlets parsed from .hvasset");
        check(ac.interiorEyeLocal.y > 0.90f && ac.interiorEyeLocal.y < 1.13f,
              "Interior eye anchor Y sits between steering rim top and headliner ceiling");
        check(!ac.modelPath.empty() && !ac.steeringWheelPivotNode.empty(), "Required V0.5 rig config fields populated");

        // Missing asset failure test
        AssetManager badAssets;
        World badWorld;
        GameObject& badRoot = badWorld.createObject("Car");
        VehicleAssetConfig missing = ac;
        missing.modelPath = "does/not/exist_valiant_v99.glb";
        VehicleVisualInstance badInst;
        std::string mErr;
        check(!VehicleAssetLoader::instantiateIntoWorld(badAssets, badWorld, badRoot.getId(), missing, badInst, &mErr) && !mErr.empty(),
              "Missing GLB fails cleanly with explicit error");
    }

    // 2. Real V0.5 GLB loading, hierarchy, materials, textures, and wheel/steering telemetry sync
    {
        fs::path cfgPath = "config/vehicles/valiant_gt_v05.hvasset";
        if (!fs::exists(cfgPath)) cfgPath = "../../config/vehicles/valiant_gt_v05.hvasset";
        VehicleAssetConfig ac;
        if (!ac.loadFromFile(cfgPath.string(), nullptr))
        {
            check(false, "Failed reloading valiant_gt_v05.hvasset for GLB test");
            return 1;
        }
        if (!fs::exists(ac.modelPath)) ac.modelPath = (fs::path("../..") / ac.modelPath).string();

        AssetManager assets;
        World world;
        GameObject& carRoot = world.createObject("ValiantGT_Car");
        VehicleVisualInstance vis;
        std::string err;
        check(VehicleAssetLoader::instantiateIntoWorld(assets, world, carRoot.getId(), ac, vis, &err),
              "ValiantGT_1982_v05.glb instantiated cleanly into World: " + err);
        check(vis.valid && vis.importedNodeCount == 171 && vis.importedMeshCount == 136,
              "All 171 nodes and 136 meshes preserved from V0.5 GLB");
        check(vis.importedTextureCount == 9 && vis.missingRigNodeCount == 0,
              "All 9 embedded textures extracted and ZERO missing rig nodes");

        // Check windshield material stays translucent (not opaque blocking interior view!)
        GameObject* ws = world.findObjectByName("Glass_Windshield");
        check(ws != nullptr && ws->getMaterial().alphaMode == AlphaMode::Blend && ws->getMaterial().alpha < 0.5f,
              "V0.5 Glass_Windshield preserved as translucent Blend material");

        // Verify wheel & steering sync from telemetry without altering physics
        const VehicleConfig pcfg = VehicleConfig::defaultRoadCarConfig();
        VehicleTelemetry t = makeCarTelemetry(Vec3(10.0f, 5.0f, -20.0f), Vec3(0.0f, 30.0f, 0.0f), 15.0f);
        t.wheels[0].steerAngleRad = 0.25f;
        t.wheels[1].steerAngleRad = 0.25f;
        t.wheels[0].suspensionLength = 0.18f;
        t.wheels[0].spinAngleRad = 1.5f;
        VehicleAssetLoader::syncFromTelemetry(world, vis, ac, pcfg, t);

        GameObject* sfl = world.findObjectById(vis.suspPivotIds[0]);
        GameObject* stfl = world.findObjectById(vis.steerPivotIds[0]);
        GameObject* spfl = world.findObjectById(vis.spinPivotIds[0]);
        GameObject* sw = world.findObjectById(vis.steeringWheelPivotId);
        const float expectedHubY = (pcfg.wheels[0].attachmentLocal.y - 0.18f) - (pcfg.wheels[0].radius - ac.visualWheelRadius) - ac.visualOffsetLocal.y;
        check(sfl != nullptr && near(sfl->getTransform().position.y, expectedHubY, 1e-3f),
              "Visual FL suspension pivot aligned to Jolt hub & tire contact height");
        check(stfl != nullptr && near(stfl->getTransform().rotation.y, toDegrees(0.25f), 0.1f),
              "Visual FL steering pivot tracks Jolt steer angle");
        check(spfl != nullptr && std::fabs(spfl->getTransform().rotation.x) > 10.0f,
              "Visual FL wheel spin tracks Jolt spin angle");
        check(sw != nullptr && std::fabs(sw->getTransform().rotation.z) > 10.0f,
              "SteeringWheel_Pivot rotates proportionally with front steering telemetry");
    }

    // 3. Camera modes, Free Camera delta-time independence, mouse yaw/pitch clamps & focus guard
    {
        VehicleAssetConfig ac = VehicleAssetConfig::valiantGTV05Default();
        VehicleCameraController camCtrl;
        camCtrl.configure(ac);
        camCtrl.setTransitionDuration(0.4f);

        VehicleTelemetry t = makeCarTelemetry(Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 0.0f, 0.0f), 0.0f);
        camCtrl.snapToMode(VehicleCameraMode::Chase, t);
        check(camCtrl.getMode() == VehicleCameraMode::Chase && !camCtrl.consumesVehicleInput(),
              "Chase mode active and does NOT consume vehicle input");

        // Switch to Free Camera and verify smooth transition + vehicle input isolation
        camCtrl.setFreeTransform(Vec3(4.0f, 3.0f, 8.0f), -90.0f, -10.0f);
        camCtrl.setMode(VehicleCameraMode::Free);
        check(camCtrl.consumesVehicleInput() && camCtrl.isInTransition(),
              "Free mode consumes vehicle input and starts smooth transition");
        for (int i = 0; i < 40; ++i) camCtrl.update(t, {}, 0.02f);
        check(!camCtrl.isInTransition() && (camCtrl.getPosition() - Vec3(4.0f, 3.0f, 8.0f)).length() < 0.05f,
              "Transition Chase -> Free completes smoothly at exact Free position");

        // Delta-time independence: 60x(1/60s) == 20x(1/20s)
        VehicleCameraController cA, cB;
        cA.configure(ac); cB.configure(ac);
        cA.setFreeSpeed(10.0f); cB.setFreeSpeed(10.0f);
        cA.setFreeTransform(Vec3(0.0f, 2.0f, 0.0f), -90.0f, 0.0f);
        cB.setFreeTransform(Vec3(0.0f, 2.0f, 0.0f), -90.0f, 0.0f);
        cA.snapToMode(VehicleCameraMode::Free, t);
        cB.snapToMode(VehicleCameraMode::Free, t);
        VehicleCameraInput moveIn{}; moveIn.moveForward = 1.0f; moveIn.moveUp = 0.5f;
        for (int i = 0; i < 60; ++i) cA.update(t, moveIn, 1.0f / 60.0f);
        for (int i = 0; i < 20; ++i) cB.update(t, moveIn, 1.0f / 20.0f);
        check((cA.getPosition() - cB.getPosition()).length() < 1e-3f,
              "Free Camera movement is strictly delta-time independent");

        // Pitch clamp & window focus guard
        VehicleCameraInput bigMouse{}; bigMouse.mouseDeltaY = 5000.0f; bigMouse.mouseDeltaX = 120.0f;
        cA.update(t, bigMouse, 0.016f);
        check(cA.getDiagnostics().pitchDeg <= 89.05f && cA.getDiagnostics().pitchDeg >= -89.05f,
              "Free Camera pitch strictly clamped to [-89, +89] deg (no gimbal flip)");

        const Vec3 beforeUnfocused = cA.getPosition();
        VehicleCameraInput unfocused{}; unfocused.moveForward = 1.0f; unfocused.windowFocused = false;
        cA.update(t, unfocused, 0.1f);
        check((cA.getPosition() - beforeUnfocused).length() < 1e-5f,
              "Free Camera ignores movement when window is unfocused");

        // Orthonormal basis check for FMOD audio listener compatibility
        const float dotFU = std::fabs(cA.getForward().dot(cA.getUp()));
        check(dotFU < 1e-4f && near(cA.getForward().length(), 1.0f) && near(cA.getUp().length(), 1.0f),
              "Camera outputs strictly orthonormal basis for FMOD listener");
    }

    // 4. Interior camera vehicle-relative transform (pitch, yaw, roll) + quaternion slerp + invalid transform safety
    {
        VehicleAssetConfig ac = VehicleAssetConfig::valiantGTV05Default();
        VehicleCameraController camCtrl;
        camCtrl.configure(ac);
        const Vec3 carPos(12.0f, 3.0f, -45.0f);
        VehicleTelemetry tRolled = makeCarTelemetry(carPos, Vec3(8.0f, 45.0f, 12.0f), 22.0f);
        camCtrl.snapToMode(VehicleCameraMode::Interior, tRolled);
        check(std::fabs(camCtrl.getDiagnostics().rollDeg) > 5.0f,
              "Interior Camera preserves real vehicle roll angle");
        check((camCtrl.getPosition() - camCtrl.getDiagnostics().interiorAnchorWorld).length() < 1e-3f,
              "Interior Camera locks strictly to vehicle-relative eye anchor");

        // Apply to Horizon Camera and verify roll/basis preserved
        Camera renderCam;
        camCtrl.applyToCamera(renderCam);
        const Vec3 camUp(renderCam.getUp()[0], renderCam.getUp()[1], renderCam.getUp()[2]);
        check(std::fabs(camUp.dot(camCtrl.getUp()) - 1.0f) < 1e-3f,
              "Camera::setBasis preserves full Interior roll/up vector");

        // All-pairs transition stability: Interior -> Chase -> Free -> Interior
        camCtrl.setTransitionDuration(0.25f);
        camCtrl.setMode(VehicleCameraMode::Chase);
        for (int i = 0; i < 20; ++i) camCtrl.update(tRolled, {}, 0.02f);
        check(camCtrl.getMode() == VehicleCameraMode::Chase && !camCtrl.isInTransition(), "Interior -> Chase smooth transition OK");
        camCtrl.setMode(VehicleCameraMode::Free);
        for (int i = 0; i < 20; ++i) camCtrl.update(tRolled, {}, 0.02f);
        check(camCtrl.getMode() == VehicleCameraMode::Free && !camCtrl.isInTransition(), "Chase -> Free smooth transition OK");
        camCtrl.setMode(VehicleCameraMode::Interior);
        for (int i = 0; i < 20; ++i) camCtrl.update(tRolled, {}, 0.02f);
        check(camCtrl.getMode() == VehicleCameraMode::Interior && !camCtrl.isInTransition(), "Free -> Interior smooth transition OK");

        // Quaternion shortest-path slerp (antipodal sign flip) + NaN telemetry guard
        const Quat qA{ 0.0f, 0.0f, 0.0f, 1.0f };
        const Quat qB{ 0.0f, 0.0f, 0.0f, -1.0f };
        const Quat qMid = VehicleCameraController::slerpShortest(qA, qB, 0.5f);
        check(std::isfinite(qMid.w) && std::fabs(qMid.w) > 0.99f,
              "slerpShortest handles antipodal quaternions cleanly without spin");

        const float nan = std::numeric_limits<float>::quiet_NaN();
        VehicleTelemetry badT = tRolled;
        badT.position = Vec3(nan, 0.0f, 0.0f);
        badT.orientation = Quat{ nan, 0.0f, 0.0f, 0.0f };
        camCtrl.update(badT, {}, 0.016f);
        check(std::isfinite(camCtrl.getPosition().x) && std::isfinite(camCtrl.getForward().x),
              "NaN vehicle telemetry handled safely without corrupting camera transform");
    }

    std::cout << "\nPhase6CameraAndV05Test Passed: " << gPassed << " Failed: " << gFailed << '\n';
    return gFailed == 0 ? 0 : 1;
}
