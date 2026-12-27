#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Input/InputMap.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Project/BuildPipeline.hpp"
#include "horizon/Project/Project.hpp"
#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/Prefab.hpp"
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scripting/ScriptCompiler.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

int main()
{
    using namespace horizon;

    int passed = 0;
    int failed = 0;
    auto check = [&](bool cond, const std::string& label)
    {
        if (cond) { ++passed; std::cout << "[PASS] " << label << '\n'; }
        else { ++failed; std::cerr << "[FAIL] " << label << '\n'; }
    };

    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path tempRoot =
        std::filesystem::temp_directory_path() / ("HorizonV30Test_" + std::to_string(stamp));
    std::filesystem::create_directories(tempRoot);

    // 1. Built-in textures & PPM P6 decoder test.
    AssetManager assets;
    check(assets.getTexture("checker") != nullptr && assets.getTexture("metal_brushed") != nullptr &&
          assets.getTexture("stone") != nullptr && assets.getTexture("grid") != nullptr,
          "Built-in procedural PBR textures registered");

    const std::filesystem::path ppmPath = tempRoot / "test.ppm";
    {
        std::ofstream ppm(ppmPath, std::ios::binary);
        ppm << "P6\n2 2\n255\n";
        const unsigned char rgb[12] = { 255,0,0, 0,255,0, 0,0,255, 255,255,255 };
        ppm.write(reinterpret_cast<const char*>(rgb), 12);
    }
    std::string err;
    auto loadedPpm = assets.loadTexture(ppmPath.string(), "ppm_test", &err);
    check(loadedPpm != nullptr && loadedPpm->width == 2 && loadedPpm->height == 2,
          "TextureLoader decodes binary PPM P6 texture");

    // 2. Camera Orthographic & Perspective support.
    Camera cam;
    cam.setProjectionMode(ProjectionMode::Orthographic);
    cam.setOrthoSize(16.0f);
    check(cam.getProjectionMode() == ProjectionMode::Orthographic && nearlyEqual(cam.getOrthoSize(), 16.0f),
          "Camera supports Orthographic projection mode");

    // 3. Input Action Mapping.
    InputMap inputMap;
    bool keys[512]{};
    keys[68] = true; // D
    keys[32] = true; // Space
    check(inputMap.isActionDown("MoveRight", keys), "InputMap detects MoveRight action");
    check(inputMap.isActionDown("Jump", keys), "InputMap detects Jump action");
    check(nearlyEqual(inputMap.getAxis("MoveLeft", "MoveRight", keys), 1.0f), "InputMap computes horizontal axis");

    // 4. Audio channels.
    AudioEngine audio;
    audio.initialize(true);
    audio.setChannelVolume(AudioChannel::Music, 0.4f);
    audio.setChannelMuted(AudioChannel::UI, true);
    check(nearlyEqual(audio.getChannelVolume(AudioChannel::Music), 0.4f) &&
          audio.isChannelMuted(AudioChannel::UI),
          "AudioEngine supports independent channel volume and mute");
    check(audio.playClip("coin", 0.8f, AudioChannel::SFX), "AudioEngine plays clip on SFX channel");

    // 5. Sphere, Capsule, Layers & overlapSphere.
    World physWorld;
    PhysicsWorld physics;
    GameObject& ground = physWorld.createObject("Ground");
    ground.getTransform().position = Vec3(0.0f, -0.5f, 0.0f);
    ground.getTransform().scale = Vec3(10.0f, 1.0f, 10.0f);
    ground.setMesh(Mesh::createCube());
    ground.getPhysics().enabled = true;
    ground.getPhysics().type = BodyType::Static;
    ground.getPhysics().layer = 1u;

    GameObject& ball = physWorld.createObject("Ball");
    ball.getTransform().position = Vec3(0.0f, 2.5f, 0.0f);
    ball.setMesh(Mesh::createSphere());
    ball.getPhysics().enabled = true;
    ball.getPhysics().type = BodyType::Dynamic;
    ball.getPhysics().shape = ColliderShape::Sphere;
    ball.getPhysics().radius = 0.5f;
    ball.getPhysics().restitution = 0.0f;
    ball.getPhysics().layer = 2u;

    GameObject& ghost = physWorld.createObject("Ghost");
    ghost.getTransform().position = Vec3(0.0f, 2.5f, 0.0f);
    ghost.getPhysics().enabled = true;
    ghost.getPhysics().type = BodyType::Static;
    ghost.getPhysics().isTrigger = true;
    ghost.getPhysics().layer = 4u;
    ghost.getPhysics().mask = 4u; // ignores layer 2!

    for (int i = 0; i < 120; ++i) physics.fixedUpdate(physWorld, 1.0f / 60.0f);
    check(ball.getPhysics().isGrounded && ball.getTransform().position.y >= 0.4f && ball.getTransform().position.y <= 0.6f,
          "Sphere rigid-body lands accurately on Box floor");
    check(!physics.hadTriggerOverlap(ball.getId(), ghost.getId()),
          "Collision layer mask prevents unwanted overlap");

    GameObject& capsule = physWorld.createObject("PlayerCapsule");
    capsule.getTransform().position = Vec3(2.0f, 3.0f, 0.0f);
    capsule.getPhysics().enabled = true;
    capsule.getPhysics().type = BodyType::Dynamic;
    capsule.getPhysics().shape = ColliderShape::Capsule;
    capsule.getPhysics().radius = 0.4f;
    capsule.getPhysics().height = 1.6f;
    for (int i = 0; i < 120; ++i) physics.fixedUpdate(physWorld, 1.0f / 60.0f);
    check(capsule.getPhysics().isGrounded, "Capsule collider lands cleanly on Box floor");

    const auto overlaps = physics.overlapSphere(physWorld, ball.getTransform().position, 1.0f, 2u);
    check(overlaps.size() == 1 && overlaps[0] == ball.getId(), "overlapSphere respects layer mask");

    // 6. Prefab save & spawn + PBR & Collider serialization round-trip.
    ball.getMaterial().metallic = 0.9f;
    ball.getMaterial().roughness = 0.22f;
    ball.getMaterial().albedoMap = "metal_brushed";
    const std::filesystem::path prefabFile = tempRoot / "ball.hprefab";
    check(Prefab::saveObjectToFile(physWorld, ball.getId(), prefabFile, &err), "Prefab saves to .hprefab");
    GameObject* spawned = Prefab::spawnFromFile(physWorld, prefabFile, Vec3(4.0f, 1.0f, 0.0f), &err);
    check(spawned != nullptr && nearlyEqual(spawned->getMaterial().metallic, 0.9f) &&
          spawned->getMaterial().albedoMap == "metal_brushed" &&
          spawned->getPhysics().shape == ColliderShape::Sphere,
          "Prefab spawns with full PBR material, textures, and Sphere collider");

    // 7. Project creation, load, .csproj generation, and standalone export!
    ProjectConfig proj;
    check(ProjectManager::createProject(tempRoot, "DemoProj", ProjectTemplate::SkyCollectorCS, proj, &err),
          "ProjectManager creates new project from SkyCollectorCS template");
    ProjectConfig loadedProj;
    check(ProjectManager::load(proj.projectFile, loadedProj, &err) && loadedProj.name == "DemoProj",
          "ProjectManager loads saved .hproj config");

    const auto sdkStatus = ScriptCompiler::detectDotNetEnvironment();
    check(sdkStatus.hasRuntime, "ScriptCompiler detects .NET runtime environment");
    check(ScriptCompiler::generateCsProj(tempRoot / "DemoProj.csproj", "DemoProj", "Horizon.Core.dll", &err),
          "ScriptCompiler generates valid .csproj for external IDE integration");

    const std::filesystem::path buildDir = HORIZON_BUILD_DIR;
    const std::filesystem::path exportDir = tempRoot / "exported";
    const ExportReport rep = BuildPipeline::exportStandaloneGame(loadedProj, buildDir, exportDir, ExportProfile::Release);
    check(rep.success && std::filesystem::exists(exportDir / "DemoProj.exe") &&
          std::filesystem::exists(exportDir / "RunGame.bat") &&
          std::filesystem::exists(exportDir / "managed" / "Horizon.Runtime.dll"),
          "BuildPipeline exports verified standalone game package");

    // Cleanup temp dir.
    std::error_code ec;
    std::filesystem::remove_all(tempRoot, ec);

    std::cout << "\nProjectAndSystemsTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
