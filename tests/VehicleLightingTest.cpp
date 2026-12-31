#include "horizon/Animation/VehicleLighting.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Renderer.hpp"
#include "horizon/Renderer/Framebuffer.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Window.hpp"

#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

using namespace horizon;

namespace
{
    int gPassed = 0;
    int gFailed = 0;

    void check(bool cond, const std::string& label, const std::string& detail = "")
    {
        if (cond)
        {
            ++gPassed;
            std::cout << "[PASS] " << label << (detail.empty() ? "" : " — " + detail) << "\n";
        }
        else
        {
            ++gFailed;
            std::cerr << "[FAIL] " << label << (detail.empty() ? "" : " — " + detail) << "\n";
        }
    }

    void step(VehicleLightingController& ctrl, World& w, const VehicleLightingInputs& in, float sec = 0.6f)
    {
        constexpr float dt = 1.0f / 60.0f;
        const int n = static_cast<int>(std::ceil(sec / dt));
        for (int i = 0; i < n; ++i)
        {
            VehicleLightingInputs cur = in;
            if (i > 0)
            {
                cur.toggleHeadlights = false;
                cur.toggleHighBeam = false;
                cur.toggleLeftIndicator = false;
                cur.toggleRightIndicator = false;
                cur.toggleHazards = false;
            }
            ctrl.update(w, cur, dt);
        }
    }

    double measureRoadMeanLuminance(Renderer& renderer, Camera& cam, World& world, Framebuffer& fbo, int w, int h)
    {
        renderer.renderToFramebuffer(cam, world, fbo, nullptr, nullptr);
        glFinish();
        std::vector<std::uint8_t> rgb(static_cast<std::size_t>(w) * h * 3u);
        fbo.bind();
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
        fbo.unbind();
        double sum = 0.0;
        // Measure lower 55% of frame (actual road surface ahead of the vehicle, excluding sky)
        const int maxRow = static_cast<int>(h * 0.55);
        std::size_t px = 0;
        for (int y = 0; y < maxRow; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const std::size_t idx = (static_cast<std::size_t>(y) * w + x) * 3u;
                sum += 0.2126 * rgb[idx] + 0.7152 * rgb[idx + 1] + 0.0722 * rgb[idx + 2];
                ++px;
            }
        }
        return sum / static_cast<double>(std::max<std::size_t>(1, px));
    }
}

int main()
{
    std::cout << "=== VehicleLightingTest (Phase 3 Complete Vehicle Lighting System) ===\n";

    World world;
    GameObject& car = world.createObject("TestCar");
    GameObject& hlL = world.createObject("Headlight_L"); world.reparentObject(hlL.getId(), car.getId());
    GameObject& hlR = world.createObject("Headlight_R"); world.reparentObject(hlR.getId(), car.getId());
    GameObject& bkL = world.createObject("Brake_L");     world.reparentObject(bkL.getId(), car.getId());
    GameObject& bkR = world.createObject("Brake_R");     world.reparentObject(bkR.getId(), car.getId());
    GameObject& rvL = world.createObject("Reverse_L");   world.reparentObject(rvL.getId(), car.getId());
    GameObject& rvR = world.createObject("Reverse_R");   world.reparentObject(rvR.getId(), car.getId());
    GameObject& inL = world.createObject("Ind_L");       world.reparentObject(inL.getId(), car.getId());
    GameObject& inR = world.createObject("Ind_R");       world.reparentObject(inR.getId(), car.getId());
    hlL.setMesh(Mesh::createCube()); hlR.setMesh(Mesh::createCube());
    bkL.setMesh(Mesh::createCube()); bkR.setMesh(Mesh::createCube());
    rvL.setMesh(Mesh::createCube()); rvR.setMesh(Mesh::createCube());
    inL.setMesh(Mesh::createCube()); inR.setMesh(Mesh::createCube());

    VehicleLightingConfig cfg;
    cfg.profileName = "TestCoupeLights";
    cfg.headlightLeftNodes = { "Headlight_L" };
    cfg.headlightRightNodes = { "Headlight_R" };
    cfg.brakeLeftNodes = { "Brake_L" };
    cfg.brakeRightNodes = { "Brake_R" };
    cfg.reverseLeftNodes = { "Reverse_L" };
    cfg.reverseRightNodes = { "Reverse_R" };
    cfg.indicatorLeftNodes = { "Ind_L" };
    cfg.indicatorRightNodes = { "Ind_R" };

    VehicleLightingController ctrl;
    check(ctrl.bind(world, car.getId(), cfg), "Bind VehicleLightingController + persistent Spot emitters");

    // 1. Headlight activation
    {
        VehicleLightingInputs in{}; in.toggleHeadlights = true;
        step(ctrl, world, in);
        const auto& s = ctrl.getState();
        const auto* em = world.findObjectById(ctrl.getLeftEmitterId());
        check(s.headlightsEnabled && s.activeBeam == VehicleBeamMode::Low && em && em->getLight().enabled &&
              hlL.getMaterial().emissiveIntensity > 1.5f, "1. Headlight activation (Low Beam + emitter + emissive)");
    }

    // 3. Low / High beam switching
    {
        VehicleLightingInputs in{}; in.toggleHighBeam = true;
        step(ctrl, world, in);
        const auto& s = ctrl.getState();
        check(s.activeBeam == VehicleBeamMode::High && s.emitterRange > cfg.lowBeamRange + 20.0f &&
              s.emitterIntensity > cfg.lowBeamIntensity + 1.0f, "3. High beam increases intensity and range");
    }

    // 2. Headlight deactivation (also clears high beam!)
    {
        VehicleLightingInputs in{}; in.toggleHeadlights = true;
        step(ctrl, world, in);
        const auto& s = ctrl.getState();
        const auto* em = world.findObjectById(ctrl.getLeftEmitterId());
        check(!s.headlightsEnabled && !s.highBeamSelected && s.activeBeam == VehicleBeamMode::Off &&
              em && !em->getLight().enabled, "2. Headlight deactivation cleanly disables beam & emitter");
    }

    // 4. Left indicator
    {
        VehicleLightingInputs in{}; in.toggleLeftIndicator = true;
        ctrl.update(world, in, 0.05f);
        const auto& s = ctrl.getState();
        check(s.leftIndicatorSelected && !s.rightIndicatorSelected && s.leftIndicatorLit && !s.rightIndicatorLit,
              "4. Left indicator activates and blinks");
    }

    // 5 & 7. Right indicator cancels Left (mutual exclusion)
    {
        VehicleLightingInputs in{}; in.toggleRightIndicator = true;
        ctrl.update(world, in, 0.05f);
        const auto& s = ctrl.getState();
        check(s.rightIndicatorSelected && !s.leftIndicatorSelected && s.rightIndicatorLit && !s.leftIndicatorLit,
              "5 & 7. Right indicator cancels Left (mutual exclusion)");
    }

    // 6. Hazard overrides indicators with synchronized blinking
    {
        VehicleLightingInputs in{}; in.toggleHazards = true;
        ctrl.update(world, in, 0.05f);
        const auto& s1 = ctrl.getState();
        const bool bothOn = s1.hazardsEnabled && s1.leftIndicatorLit && s1.rightIndicatorLit;
        // Advance past half period (1.8 Hz -> T=0.555s, half=0.278s)
        ctrl.update(world, {}, 0.28f);
        const bool bothOff = !ctrl.getState().leftIndicatorLit && !ctrl.getState().rightIndicatorLit;
        // Turn hazards off & cancel right indicator
        VehicleLightingInputs offH{}; offH.toggleHazards = true;
        ctrl.update(world, offH, 0.01f);
        VehicleLightingInputs offR{}; offR.toggleRightIndicator = true;
        ctrl.update(world, offR, 0.01f);
        check(bothOn && bothOff, "6. Hazard lights synchronize both indicators ON/OFF");
    }

    // 8. Brake light activation while moving
    {
        VehicleLightingInputs in{}; in.brakeInput = 0.8f; in.speedMs = 20.0f;
        step(ctrl, world, in);
        check(ctrl.getState().brakeLightsLit && bkL.getMaterial().emissiveIntensity > 2.5f &&
              bkR.getMaterial().emissiveIntensity > 2.5f, "8. Brake lights activate automatically while moving");
    }

    // 9. Brake light activation while stationary
    {
        VehicleLightingInputs in{}; in.brakeInput = 1.0f; in.speedMs = 0.0f;
        step(ctrl, world, in);
        check(ctrl.getState().brakeLightsLit && bkL.getMaterial().emissiveIntensity > 2.5f,
              "9. Brake lights stay active when braking while stationary");
    }

    // 10. Reverse light activation (Jolt gear = -1)
    {
        VehicleLightingInputs in{}; in.currentGear = -1;
        step(ctrl, world, in);
        check(ctrl.getState().reverseLightsLit && rvL.getMaterial().emissiveIntensity > 1.8f &&
              rvR.getMaterial().emissiveIntensity > 1.8f, "10. Reverse lights activate in reverse gear (-1)");
    }

    // 11. Automatic light-state restoration (brakes released + forward gear -> off smoothly!)
    {
        VehicleLightingInputs in{}; in.brakeInput = 0.0f; in.currentGear = 1;
        step(ctrl, world, in, 0.8f);
        check(!ctrl.getState().brakeLightsLit && !ctrl.getState().reverseLightsLit &&
              bkL.getMaterial().emissiveIntensity < 0.05f && rvL.getMaterial().emissiveIntensity < 0.05f,
              "11. Automatic light-state restoration after brake/reverse");
    }

    // 11b. Handbrake activation + Forward->Reverse->Forward transition + Hazard restores prior indicator + multi-cycle flash
    {
        VehicleLightingInputs hb{}; hb.handbrakeActive = true; hb.speedMs = 0.0f;
        step(ctrl, world, hb, 0.5f);
        const bool hbLit = ctrl.getState().brakeLightsLit && bkL.getMaterial().emissiveIntensity > 2.5f;

        VehicleLightingInputs fwd{}; fwd.currentGear = 1;
        step(ctrl, world, fwd, 0.5f);
        const bool revOff1 = !ctrl.getState().reverseLightsLit;
        VehicleLightingInputs rev{}; rev.currentGear = -1;
        step(ctrl, world, rev, 0.5f);
        const bool revOn = ctrl.getState().reverseLightsLit && rvL.getMaterial().emissiveIntensity > 1.8f;
        step(ctrl, world, fwd, 0.5f);
        const bool revOff2 = !ctrl.getState().reverseLightsLit && rvL.getMaterial().emissiveIntensity < 0.05f;
        check(hbLit && revOff1 && revOn && revOff2,
              "11b. Handbrake + Forward->Reverse->Forward transitions");

        // Multi-cycle Left indicator flashing (3 full cycles @ 1.8 Hz -> T=0.5556s)
        ctrl.resetState();
        VehicleLightingInputs selL{}; selL.toggleLeftIndicator = true;
        ctrl.update(world, selL, 0.01f);
        int transitions = 0;
        bool lastLit = ctrl.getState().leftIndicatorLit;
        for (int i = 0; i < 120; ++i) // 2.0s > 3.5 cycles
        {
            ctrl.update(world, {}, 1.0f / 60.0f);
            if (ctrl.getState().leftIndicatorLit != lastLit)
            {
                ++transitions;
                lastLit = ctrl.getState().leftIndicatorLit;
            }
        }
        // Enable Hazard while Left is selected, then disable Hazard -> Left must resume!
        VehicleLightingInputs hzOn{}; hzOn.toggleHazards = true;
        ctrl.update(world, hzOn, 0.01f);
        const bool hzBoth = ctrl.getState().hazardsEnabled && ctrl.getState().leftIndicatorLit && ctrl.getState().rightIndicatorLit;
        VehicleLightingInputs hzOff{}; hzOff.toggleHazards = true;
        ctrl.update(world, hzOff, 0.01f);
        const bool restoredLeft = !ctrl.getState().hazardsEnabled && ctrl.getState().leftIndicatorSelected && !ctrl.getState().rightIndicatorSelected;
        ctrl.resetState();
        check(transitions >= 6 && hzBoth && restoredLeft,
              "11c. Multi-cycle indicator flashing + hazard restores prior indicator",
              "transitions=" + std::to_string(transitions));
    }

    // 11d. Missing lamp bindings & invalid .hvlight handling
    {
        VehicleLightingConfig badCfg;
        badCfg.brakeLeftNodes = { "NonExistent_Lamp_XYZ" };
        VehicleLightingController badCtrl;
        badCtrl.bind(world, car.getId(), badCfg);
        const bool caughtMissing = (badCtrl.getState().missingBindingCount == 1 && badCtrl.getState().boundBrakeLeft == 0);
        badCtrl.unbind(&world);

        std::string loadErr;
        VehicleLightingConfig invalidLoaded;
        const bool rejectedMissingFile = !invalidLoaded.loadFromFile("does_not_exist_invalid.hvlight", &loadErr);
        check(caughtMissing && rejectedMissingFile && !loadErr.empty(),
              "11d. Missing lamp bindings counted & invalid .hvlight rejected");
    }

    // 12. Config save & load round-trip
    {
        const auto tmpPath = (std::filesystem::temp_directory_path() / "horizon_test_vehicle_lights.hvlight").string();
        std::string err;
        const bool saved = cfg.saveToFile(tmpPath, &err);
        VehicleLightingConfig loaded;
        const bool okLoad = loaded.loadFromFile(tmpPath, &err);
        std::filesystem::remove(tmpPath);
        check(saved && okLoad && loaded.profileName == cfg.profileName &&
              std::fabs(loaded.highBeamRange - cfg.highBeamRange) < 1e-3f &&
              loaded.headlightLeftNodes.size() == 1 && loaded.brakeRightNodes.size() == 1,
              "12. .hvlight config save/load round-trip");
    }

    // 13. Real OpenGL Renderer illumination check: Road ahead luminance OFF < LOW BEAM < HIGH BEAM!
    {
        const int kW = 320, kH = 180;
        Window win;
        if (win.create(kW, kH, "LightingVerify"))
        {
            if (gladLoadGL(reinterpret_cast<GLADloadfunc>(glfwGetProcAddress)))
            {
                Renderer renderer;
                if (renderer.create())
                {
                    auto& gs = renderer.getGraphicsSettings();
                    gs.enableBloom = false;
                    gs.showGrid = false;
                    gs.showAxes = false;
                    gs.enableSunDisc = false;
                    gs.fog.mode = FogMode::None;

                    World scene;
                    GameObject& road = scene.createObject("TestRoad");
                    road.setMesh(Mesh::createPlane());
                    road.getTransform().position = Vec3(0.0f, 0.0f, -20.0f);
                    road.getTransform().scale = Vec3(18.0f, 1.0f, 52.0f);
                    road.getMaterial().usePBR = true;
                    road.getMaterial().color = Vec3(0.32f, 0.32f, 0.34f);
                    road.getMaterial().metallic = 0.0f;
                    road.getMaterial().roughness = 0.85f;

                    scene.getLightingSettings().ambientColor = Vec3(0.08f, 0.09f, 0.12f);
                    scene.getLightingSettings().ambientIntensity = 0.06f;

                    GameObject& carObj = scene.createObject("Car");
                    carObj.getTransform().position = Vec3(0.0f, 0.0f, 0.0f);

                    VehicleLightingController lc;
                    lc.bind(scene, carObj.getId(), cfg);

                    Camera cam;
                    cam.setZoom(52.0f);
                    cam.setPosition(0.0f, 3.8f, 4.5f);
                    cam.lookAt(0.0f, 0.1f, -22.0f);

                    Framebuffer fbo;
                    if (fbo.createColorDepth(kW, kH))
                    {
                        const double lumOff = measureRoadMeanLuminance(renderer, cam, scene, fbo, kW, kH);

                        VehicleLightingInputs lowIn{}; lowIn.toggleHeadlights = true;
                        step(lc, scene, lowIn, 0.8f);
                        const double lumLow = measureRoadMeanLuminance(renderer, cam, scene, fbo, kW, kH);

                        VehicleLightingInputs highIn{}; highIn.toggleHighBeam = true;
                        step(lc, scene, highIn, 0.8f);
                        const double lumHigh = measureRoadMeanLuminance(renderer, cam, scene, fbo, kW, kH);

                        // Performance comparison: dynamic lights ON vs OFF (50 frames)
                        const auto tOn0 = std::chrono::steady_clock::now();
                        for (int i = 0; i < 50; ++i) { renderer.renderToFramebuffer(cam, scene, fbo, nullptr, nullptr); glFinish(); }
                        const double msOn = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tOn0).count() / 50.0;

                        lc.setDynamicLightsEnabled(false);
                        step(lc, scene, {}, 0.8f);
                        const auto tOff0 = std::chrono::steady_clock::now();
                        for (int i = 0; i < 50; ++i) { renderer.renderToFramebuffer(cam, scene, fbo, nullptr, nullptr); glFinish(); }
                        const double msOff = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tOff0).count() / 50.0;

                        std::ostringstream oss;
                        oss << std::fixed << std::setprecision(2)
                            << "roadLum OFF=" << lumOff << " LOW=" << lumLow << " HIGH=" << lumHigh
                            << " | ms/frame ON=" << msOn << " OFF=" << msOff;
                        check(lumLow > lumOff + 8.0 && lumHigh > lumLow + 8.0,
                              "13. Real OpenGL Spot headlight illumination (OFF < LOW < HIGH)", oss.str());
                    }
                    renderer.destroy();
                }
            }
        }
    }

    ctrl.unbind(&world);
    std::cout << "=== VehicleLightingTest Result: " << gPassed << "/" << (gPassed + gFailed) << " PASSED ===\n";
    return gFailed == 0 ? 0 : 1;
}
