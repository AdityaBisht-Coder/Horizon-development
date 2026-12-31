#include "horizon/Animation/VehicleAnimation.hpp"
#include "horizon/Scene/World.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using namespace horizon;

namespace
{
    int gFailures = 0;

    void check(bool cond, const char* msg)
    {
        if (!cond)
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++gFailures;
        }
    }

    bool near(float a, float b, float eps = 1e-2f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool nearVec3(const Vec3& a, const Vec3& b, float eps = 1e-2f)
    {
        return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
    }

    // Builds a synthetic generic vehicle hierarchy inside World (no external GLB required).
    struct SyntheticVehicle
    {
        std::uint64_t root = 0;
        std::uint64_t steerWheel = 0;
        std::uint64_t steerFL = 0, steerFR = 0;
        std::uint64_t spinFL = 0, spinFR = 0, spinRL = 0, spinRR = 0;
        std::uint64_t suspFL = 0, suspFR = 0, suspRL = 0, suspRR = 0;
        std::uint64_t doorL = 0, doorR = 0, bonnet = 0, boot = 0;
        std::uint64_t accelPedal = 0, brakePedal = 0, gearLever = 0;
        std::uint64_t needleSpeed = 0, needleTach = 0;
        std::uint64_t headlights = 0, brakeLights = 0, reverseLights = 0, indL = 0, indR = 0;
    };

    SyntheticVehicle spawnSyntheticVehicle(World& world, const std::string& rootName, const Vec3& worldPos)
    {
        SyntheticVehicle v;
        auto makeChild = [&](const std::string& name, std::uint64_t parentId, const Vec3& pos = Vec3()) {
            GameObject& o = world.createObject(name);
            o.getTransform().position = pos;
            world.reparentObject(o.getId(), parentId);
            return o.getId();
        };

        GameObject& rootObj = world.createObject(rootName);
        rootObj.getTransform().position = worldPos;
        v.root = rootObj.getId();

        v.steerWheel = makeChild("SteeringWheel", v.root, Vec3(-0.35f, 0.72f, -0.35f));

        v.suspFL = makeChild("SuspFL", v.root, Vec3(-0.77f, 0.32f, -1.30f));
        v.steerFL = makeChild("SteerFL", v.suspFL);
        v.spinFL = makeChild("SpinFL", v.steerFL);

        v.suspFR = makeChild("SuspFR", v.root, Vec3(0.77f, 0.32f, -1.30f));
        v.steerFR = makeChild("SteerFR", v.suspFR);
        v.spinFR = makeChild("SpinFR", v.steerFR);

        v.suspRL = makeChild("SuspRL", v.root, Vec3(-0.77f, 0.32f, 1.30f));
        v.spinRL = makeChild("SpinRL", v.suspRL);

        v.suspRR = makeChild("SuspRR", v.root, Vec3(0.77f, 0.32f, 1.30f));
        v.spinRR = makeChild("SpinRR", v.suspRR);

        v.doorL = makeChild("DoorLeft", v.root, Vec3(-0.85f, 0.50f, -0.68f));
        v.doorR = makeChild("DoorRight", v.root, Vec3(0.85f, 0.50f, -0.68f));
        v.bonnet = makeChild("Bonnet", v.root, Vec3(0.0f, 0.80f, -0.72f));
        v.boot = makeChild("Boot", v.root, Vec3(0.0f, 0.85f, 1.24f));

        v.accelPedal = makeChild("AcceleratorPedal", v.root, Vec3(-0.24f, 0.35f, -0.62f));
        v.brakePedal = makeChild("BrakePedal", v.root, Vec3(-0.35f, 0.35f, -0.62f));
        v.gearLever = makeChild("GearLever", v.root, Vec3(0.0f, 0.48f, -0.13f));
        v.needleSpeed = makeChild("SpeedometerNeedle", v.root, Vec3(-0.22f, 0.82f, -0.41f));
        v.needleTach = makeChild("TachometerNeedle", v.root, Vec3(-0.48f, 0.82f, -0.41f));

        v.headlights = makeChild("Headlights", v.root);
        v.brakeLights = makeChild("BrakeLights", v.root);
        v.reverseLights = makeChild("ReverseLights", v.root);
        v.indL = makeChild("IndicatorsLeft", v.root);
        v.indR = makeChild("IndicatorsRight", v.root);
        return v;
    }

    VehicleAnimationConfig makeSyntheticConfig()
    {
        VehicleAnimationConfig cfg = VehicleAnimationConfig::defaultGenericConfig();
        cfg.wheelSteering[0].nodeName = "SteerFL";
        cfg.wheelSteering[1].nodeName = "SteerFR";
        cfg.wheelSpin[0].nodeName = "SpinFL";
        cfg.wheelSpin[1].nodeName = "SpinFR";
        cfg.wheelSpin[2].nodeName = "SpinRL";
        cfg.wheelSpin[3].nodeName = "SpinRR";
        cfg.suspension[0] = { "SuspFL", VehicleMotionMode::Translate, Vec3(0, 1, 0), Vec3(), -0.14f, 0.16f, 0.0f, 16.0f, 1.0f, true, false };
        cfg.suspension[1] = { "SuspFR", VehicleMotionMode::Translate, Vec3(0, 1, 0), Vec3(), -0.14f, 0.16f, 0.0f, 16.0f, 1.0f, true, false };
        cfg.suspension[2] = { "SuspRL", VehicleMotionMode::Translate, Vec3(0, 1, 0), Vec3(), -0.14f, 0.16f, 0.0f, 16.0f, 1.0f, true, false };
        cfg.suspension[3] = { "SuspRR", VehicleMotionMode::Translate, Vec3(0, 1, 0), Vec3(), -0.14f, 0.16f, 0.0f, 16.0f, 1.0f, true, false };
        return cfg;
    }

    void testNodeLookupAndMissingNodes()
    {
        World world;
        auto v = spawnSyntheticVehicle(world, "CarA", Vec3(0, 0, 0));
        VehicleAnimationConfig cfg = makeSyntheticConfig();
        cfg.fuelNeedle.nodeName = "NonExistentFuelGauge";
        cfg.tempNeedle.nodeName = "NonExistentTempGauge";

        VehicleAnimationController ctrl;
        check(ctrl.bind(world, v.root, cfg), "1. bind() succeeds with valid root");
        const auto& rep = ctrl.getBindingReport();
        check(rep.boundPartCount >= 18, "1. bound all present vehicle parts");
        check(rep.boundLightCount == 5, "1. bound all 5 light groups");
        check(rep.missingOptionalCount == 2, "2. missing optional nodes accurately counted");
        check(rep.missingNodeNames.size() == 2, "2. missing node names captured");
        check(!ctrl.bind(world, 999999, cfg), "2. bind() rejects invalid root ID safely");
    }

    void testPivotOffsetRotation()
    {
        World world;
        GameObject& root = world.createObject("PivotCar");
        GameObject& door = world.createObject("DoorLeft");
        door.getTransform().position = Vec3(0.5f, 0.5f, 0.0f);
        world.reparentObject(door.getId(), root.getId());

        VehicleAnimationConfig cfg;
        // Hinge located +0.5 m along local +X from door origin
        cfg.leftDoor = { "DoorLeft", VehicleMotionMode::Rotate, Vec3(0, 1, 0), Vec3(0.5f, 0.0f, 0.0f), 0.0f, 90.0f, 0.0f, 1000.0f, 1.0f, false, false };

        VehicleAnimationController ctrl;
        check(ctrl.bind(world, root.getId(), cfg), "3. pivot test bind");
        ctrl.setLeftDoorOpen(true);
        ctrl.update(world, 0.25f);

        // Verify the hinge point in parent space stayed at (1.0, 0.5, 0.0)!
        const Vec3 hingeLocal(0.5f, 0.0f, 0.0f);
        const Mat4 m = door.getTransform().toMatrix();
        const Vec3 hingeAfter = m.transformPoint(hingeLocal);
        check(nearVec3(hingeAfter, Vec3(1.0f, 0.5f, 0.0f), 1e-2f), "3. hinge point stays stationary under 90deg pivot rotation");
    }

    void testTranslationAndSuspensionAndPedal()
    {
        World world;
        auto v = spawnSyntheticVehicle(world, "CarT", Vec3());
        VehicleAnimationConfig cfg = makeSyntheticConfig();
        cfg.acceleratorPedal.mode = VehicleMotionMode::Translate;
        cfg.acceleratorPedal.localAxis = Vec3(0, -1, 0);
        cfg.acceleratorPedal.minValue = 0.0f;
        cfg.acceleratorPedal.maxValue = 0.06f;

        VehicleAnimationController ctrl;
        ctrl.bind(world, v.root, cfg);
        ctrl.getState().suspensionCompression = { 0.10f, -0.05f, 0.04f, 0.25f }; // 0.25 clamped to max 0.16!
        ctrl.getState().throttleInput = 1.0f;

        for (int i = 0; i < 60; ++i) ctrl.update(world, 1.0f / 60.0f);

        check(near(world.findObjectById(v.suspFL)->getTransform().position.y, 0.32f + 0.10f, 5e-3f), "10. SuspFL compresses +0.10m");
        check(near(world.findObjectById(v.suspFR)->getTransform().position.y, 0.32f - 0.05f, 5e-3f), "10. SuspFR droops -0.05m");
        check(near(world.findObjectById(v.suspRL)->getTransform().position.y, 0.32f + 0.04f, 5e-3f), "10. SuspRL compresses +0.04m");
        check(near(world.findObjectById(v.suspRR)->getTransform().position.y, 0.32f + 0.16f, 5e-3f), "10. SuspRR clamped to max +0.16m");
        check(near(world.findObjectById(v.accelPedal)->getTransform().position.y, 0.35f - 0.06f, 5e-3f), "4. translating pedal moves cleanly along local axis");
    }

    void testDoorsBonnetBootSteeringWheels()
    {
        World world;
        auto v = spawnSyntheticVehicle(world, "CarAnim", Vec3());
        VehicleAnimationConfig cfg = makeSyntheticConfig();
        VehicleAnimationController ctrl;
        ctrl.bind(world, v.root, cfg);

        ctrl.setLeftDoorOpen(true);
        ctrl.setRightDoorOpen(true);
        ctrl.setBonnetOpen(true);
        ctrl.setBootOpen(true);
        ctrl.getState().steeringInput = 0.5f;
        ctrl.getState().wheelAngularVelocity = { 10.0f, 12.0f, 8.0f, 6.0f };
        for (int i = 0; i < 120; ++i) ctrl.update(world, 1.0f / 60.0f);

        check(near(world.findObjectById(v.doorL)->getTransform().rotation.y, -70.0f, 0.2f), "5. left door opens to -70 deg");
        check(near(world.findObjectById(v.doorR)->getTransform().rotation.y, 70.0f, 0.2f), "5. right door opens to +70 deg");
        check(near(world.findObjectById(v.bonnet)->getTransform().rotation.x, 60.0f, 0.2f), "6. bonnet opens to +60 deg");
        check(near(world.findObjectById(v.boot)->getTransform().rotation.x, -58.0f, 0.2f), "7. boot opens to -58 deg");
        check(near(std::fabs(world.findObjectById(v.steerWheel)->getTransform().rotation.z), 180.0f, 1.0f), "8. steering wheel reaches ~180 deg at 0.5 input");
        check(near(world.findObjectById(v.steerFL)->getTransform().rotation.y, 15.0f, 0.5f), "8. front-left wheel steers +15 deg");

        // Verify all 4 wheels spun independently!
        const float rFL = world.findObjectById(v.spinFL)->getTransform().rotation.x;
        const float rFR = world.findObjectById(v.spinFR)->getTransform().rotation.x;
        const float rRL = world.findObjectById(v.spinRL)->getTransform().rotation.x;
        const float rRR = world.findObjectById(v.spinRR)->getTransform().rotation.x;
        check(std::fabs(rFL - rFR) > 1.0f && std::fabs(rRL - rRR) > 1.0f, "9. all 4 wheels spin independently");

        // Reverse close all hinged panels back to exact rest pose!
        ctrl.setLeftDoorOpen(false);
        ctrl.setRightDoorOpen(false);
        ctrl.setBonnetOpen(false);
        ctrl.setBootOpen(false);
        for (int i = 0; i < 120; ++i) ctrl.update(world, 1.0f / 60.0f);

        check(near(world.findObjectById(v.doorL)->getTransform().rotation.y, 0.0f, 0.05f), "5. left door closes cleanly with zero drift");
        check(near(world.findObjectById(v.bonnet)->getTransform().rotation.x, 0.0f, 0.05f), "6. bonnet closes cleanly with zero drift");
        check(near(world.findObjectById(v.boot)->getTransform().rotation.x, 0.0f, 0.05f), "7. boot closes cleanly with zero drift");
    }

    void testMultipleInstancesAndLights()
    {
        World world;
        auto a = spawnSyntheticVehicle(world, "CarA", Vec3(-5, 0, 0));
        auto b = spawnSyntheticVehicle(world, "CarB", Vec3(5, 0, 0));
        VehicleAnimationConfig cfg = makeSyntheticConfig();

        VehicleAnimationController ctrlA, ctrlB;
        check(ctrlA.bind(world, a.root, cfg), "11. CarA bound");
        check(ctrlB.bind(world, b.root, cfg), "11. CarB bound");

        ctrlA.setBonnetOpen(true);
        ctrlA.setHeadlights(true);
        ctrlA.getState().brakeInput = 0.8f;
        ctrlA.getState().gear = 0; // Reverse!
        ctrlA.setIndicators(VehicleIndicatorState::Left);

        ctrlB.setBonnetOpen(false);
        ctrlB.setHeadlights(false);

        for (int i = 0; i < 60; ++i)
        {
            ctrlA.update(world, 1.0f / 60.0f);
            ctrlB.update(world, 1.0f / 60.0f);
        }

        check(world.findObjectById(a.bonnet)->getTransform().rotation.x > 40.0f, "11. CarA bonnet opened");
        check(near(world.findObjectById(b.bonnet)->getTransform().rotation.x, 0.0f, 0.05f), "11. CarB bonnet completely unaffected!");
        check(world.findObjectById(a.headlights)->getMaterial().emissionEnabled, "lights. CarA headlights ON");
        check(!world.findObjectById(b.headlights)->getMaterial().emissionEnabled, "lights. CarB headlights OFF");
        check(world.findObjectById(a.brakeLights)->getMaterial().emissiveIntensity > 2.0f, "lights. CarA brake lights ON");
        check(world.findObjectById(a.reverseLights)->getMaterial().emissiveIntensity > 1.5f, "lights. CarA reverse lights ON in gear 0");
    }

    void testSerializationAndInvalidConfig()
    {
        const std::filesystem::path tmp = std::filesystem::temp_directory_path() / "horizon_vanim_roundtrip.hvanim";
        const VehicleAnimationConfig src = VehicleAnimationConfig::valiantGtV05Preset();
        std::string err;
        check(src.saveToFile(tmp.string(), &err), "12. saveToFile succeeds");

        VehicleAnimationConfig dst;
        std::vector<std::string> warnings;
        check(dst.loadFromFile(tmp.string(), &err, &warnings), "12. loadFromFile succeeds");
        check(dst.profileName == src.profileName, "12. profileName round-trip");
        check(near(dst.wheelRadius, src.wheelRadius, 1e-4f), "12. wheelRadius round-trip");
        check(dst.bonnet.nodeName == "Bonnet_Pivot" && near(dst.bonnet.maxValue, 60.0f, 1e-3f), "12. bonnet binding round-trip");
        check(dst.headlights.size() == 2 && dst.leftIndicators.size() == 2, "12. light groups round-trip");
        check(dst.gearAnglesDeg.size() == src.gearAnglesDeg.size(), "12. gearAngles round-trip");
        std::filesystem::remove(tmp);

        // Invalid config sanitization
        VehicleAnimationConfig bad;
        bad.wheelRadius = -5.0f;
        bad.bonnet = { "BadBonnet", VehicleMotionMode::Rotate, Vec3(0, 0, 0), Vec3(std::numeric_limits<float>::quiet_NaN(), 0, 0), 80.0f, 10.0f, 0.0f, -5.0f, 1.0f, true, false };
        std::vector<std::string> badWarns;
        check(!bad.sanitize(&badWarns), "13. sanitize detects invalid config");
        check(bad.wheelRadius > 0.0f, "13. wheelRadius repaired");
        check(near(bad.bonnet.localAxis.length(), 1.0f, 1e-4f), "13. zero axis repaired to unit vector");
        check(bad.bonnet.minValue <= bad.bonnet.maxValue, "13. swapped min/max repaired");
        check(bad.bonnet.speed >= 0.0f, "13. negative speed repaired");
        check(!badWarns.empty(), "13. warnings reported");

        // Missing header rejection
        const std::filesystem::path badFile = std::filesystem::temp_directory_path() / "horizon_vanim_bad.hvanim";
        {
            std::ofstream os(badFile);
            os << "garbage=123\n";
        }
        check(!dst.loadFromFile(badFile.string(), &err), "13. missing header rejected safely");
        std::filesystem::remove(badFile);
    }

    void testFrameRateIndependence()
    {
        auto runAtHz = [](int hz) {
            World world;
            auto v = spawnSyntheticVehicle(world, "CarHz", Vec3());
            VehicleAnimationConfig cfg = makeSyntheticConfig();
            VehicleAnimationController ctrl;
            ctrl.bind(world, v.root, cfg);
            ctrl.getState().steeringInput = 1.0f;
            const float dt = 1.0f / static_cast<float>(hz);
            const int steps = hz / 2; // exact 0.5 s simulated
            for (int i = 0; i < steps; ++i) ctrl.update(world, dt);
            return world.findObjectById(v.steerFL)->getTransform().rotation.y;
        };
        const float a30 = runAtHz(30);
        const float a60 = runAtHz(60);
        const float a120 = runAtHz(120);
        check(near(a30, a60, 0.05f) && near(a60, a120, 0.05f), "14. exponential steering identical across 30/60/120 Hz");
    }

    void benchmarkPerformance()
    {
        World world;
        constexpr int kCount = 50;
        std::vector<VehicleAnimationController> ctrls(kCount);
        const VehicleAnimationConfig cfg = makeSyntheticConfig();
        for (int i = 0; i < kCount; ++i)
        {
            auto v = spawnSyntheticVehicle(world, "BenchCar_" + std::to_string(i), Vec3(static_cast<float>(i) * 4.0f, 0.0f, 0.0f));
            ctrls[i].bind(world, v.root, cfg);
            ctrls[i].getState().steeringInput = 0.3f;
            ctrls[i].getState().throttleInput = 0.7f;
            ctrls[i].getState().wheelAngularVelocity = { 45.0f, 45.0f, 45.0f, 45.0f };
        }
        constexpr int kFrames = 200;
        const auto t0 = std::chrono::steady_clock::now();
        for (int f = 0; f < kFrames; ++f)
        {
            for (auto& c : ctrls) c.update(world, 1.0f / 60.0f);
        }
        const double totalUs = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        const double perVehicleUs = totalUs / static_cast<double>(kFrames * kCount);
        std::cout << "[BENCH] " << kCount << " concurrent vehicles x " << kFrames << " frames: "
                  << perVehicleUs << " us/vehicle/frame (" << (perVehicleUs * kCount) << " us total/frame)\n";
    }
}

int main()
{
    testNodeLookupAndMissingNodes();
    testPivotOffsetRotation();
    testTranslationAndSuspensionAndPedal();
    testDoorsBonnetBootSteeringWheels();
    testMultipleInstancesAndLights();
    testSerializationAndInvalidConfig();
    testFrameRateIndependence();
    benchmarkPerformance();

    if (gFailures > 0)
    {
        std::cerr << "[FAIL] VehicleAnimationTest finished with " << gFailures << " failure(s).\n";
        return 1;
    }
    std::cout << "[PASS] All VehicleAnimationTest checks passed (0 failures).\n";
    return 0;
}
