#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Core/Version.hpp"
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
    const std::filesystem::path exportDir = tempRoot / "exported game with spaces";
    // Stage the real compiled script assembly into the template project before exporting
    // (missing required script DLLs are a hard error in v0.31!).
    if (!loadedProj.scriptAssembly.empty())
    {
        const auto realDll = buildDir / "scripts" / "SkyCollectorCS.Scripts.dll";
        const auto dstDll = ProjectManager::resolvePath(loadedProj, loadedProj.scriptAssembly);
        std::filesystem::create_directories(dstDll.parent_path());
        if (std::filesystem::exists(realDll))
        {
            std::filesystem::copy_file(realDll, dstDll, std::filesystem::copy_options::overwrite_existing);
        }
        else
        {
            // Managed build unavailable on this machine: clear script requirement for native-only export check.
            loadedProj.scriptAssembly.clear();
        }
    }
    // Add nested asset file to verify recursive asset copy & registry inclusion.
    const std::filesystem::path nestedAsset = loadedProj.projectRoot / "assets" / "textures" / "nested" / "tile.ppm";
    std::filesystem::create_directories(nestedAsset.parent_path());
    {
        std::ofstream np(nestedAsset, std::ios::binary);
        np << "P6\n1 1\n255\n\xFF\x80\x00";
    }
    const ExportReport rep = BuildPipeline::exportStandaloneGame(loadedProj, buildDir, exportDir, ExportProfile::Release);
    check(rep.success && std::filesystem::exists(exportDir / "DemoProj.exe") &&
          std::filesystem::exists(exportDir / "RunGame.bat") &&
          std::filesystem::exists(exportDir / "export_manifest.txt") &&
          std::filesystem::exists(exportDir / "assets" / "textures" / "nested" / "tile.ppm") &&
          std::filesystem::exists(exportDir / "managed" / "Horizon.Runtime.dll"),
          "BuildPipeline exports verified standalone package (spaces in path + nested assets)");
    check(rep.includedAssetCount >= 1, "ExportReport records includedAssetCount accurately");
    {
        std::ifstream mf(exportDir / "export_manifest.txt");
        std::string mfText((std::istreambuf_iterator<char>(mf)), std::istreambuf_iterator<char>());
        const std::string expectedVerLine = std::string("EngineVersion: ") + kVersionString;
        check(mfText.find(expectedVerLine) != std::string::npos &&
              mfText.find("Profile: Release") != std::string::npos &&
              mfText.find("Status: SUCCESS") != std::string::npos &&
              mfText.find("SourceExecutable:") != std::string::npos,
              "Export manifest records current version, profile, source binary, and SUCCESS status");
    }

    // 8. Missing required script assembly MUST fail export validation cleanly!
    {
        ProjectConfig badProj = loadedProj;
        badProj.scriptAssembly = "scripts/DoesNotExist.Scripts.dll";
        const std::filesystem::path badOut = tempRoot / "should_not_exist";
        const ExportReport badRep = BuildPipeline::exportStandaloneGame(badProj, buildDir, badOut, ExportProfile::Release);
        check(!badRep.success && !badRep.errors.empty() && !std::filesystem::exists(badOut),
              "Missing required script assembly fails export cleanly without creating output dir");
    }

    // 9. Development vs Release profile binary dir resolution!
    {
        const std::filesystem::path fakeBuildRoot = tempRoot / "fake_build";
        std::filesystem::create_directories(fakeBuildRoot / "development");
        std::filesystem::create_directories(fakeBuildRoot / "release");
        const auto devDir = BuildPipeline::resolveBinaryDirForProfile(fakeBuildRoot, ExportProfile::Development);
        const auto relDir = BuildPipeline::resolveBinaryDirForProfile(fakeBuildRoot, ExportProfile::Release);
        check(devDir.filename() == "development" && relDir.filename() == "release",
              "resolveBinaryDirForProfile selects development/ and release/ accurately");
        const auto switchToDev = BuildPipeline::resolveBinaryDirForProfile(relDir, ExportProfile::Development);
        check(switchToDev.filename() == "development",
              "resolveBinaryDirForProfile switches release/ sibling to development/");
    }

    // 10. End-to-end persistence round-trip: save -> destroy world -> reopen project -> restore assets & scene!
    {
        ProjectConfig pSave;
        check(ProjectManager::createProject(tempRoot, "PersistProj", ProjectTemplate::Empty3D, pSave, &err),
              "Create PersistProj for round-trip persistence test");
        const std::filesystem::path texFile = pSave.projectRoot / "assets" / "brick.ppm";
        std::filesystem::create_directories(texFile.parent_path());
        {
            std::ofstream f(texFile, std::ios::binary);
            f << "P6\n1 1\n255\n\xAA\x33\x22";
        }

        const std::filesystem::path sceneFile = ProjectManager::resolvePath(pSave, pSave.startupScene);
        {
            World w;
            AssetManager am;
            am.setProjectRoot(pSave.projectRoot);
            am.importProjectAssets(pSave.assetsDir);
            am.getRegistry().save(ProjectManager::getAssetRegistryPath(pSave));

            GameObject& wall = w.createObject("BrickWall");
            wall.setTag("wall");
            wall.getTransform().position = Vec3(3.0f, 1.5f, -2.0f);
            wall.setMesh(am.getOrCreatePrimitive(MeshType::Cube));
            wall.getMaterial().albedoMap = "assets/brick.ppm";
            wall.getMaterial().metallic = 0.35f;
            wall.getMaterial().roughness = 0.65f;
            wall.getPhysics().enabled = true;
            wall.getPhysics().type = BodyType::Static;
            wall.getAudioSource().enabled = true;
            wall.getAudioSource().clipName = "coin";
            wall.addScript("MyGame.WallScript");
            check(SceneSerializer::save(w, sceneFile.string(), &err, pSave.projectRoot),
                  "PersistProj saves scene with projectRoot");
        }

        // Original World & AssetManager destroyed — reopen fresh!
        ProjectConfig pReload;
        check(ProjectManager::load(pSave.projectFile, pReload, &err), "Reopen PersistProj .hproj");
        AssetManager am2;
        am2.setProjectRoot(pReload.projectRoot);
        am2.getRegistry().load(ProjectManager::getAssetRegistryPath(pReload));
        am2.importProjectAssets(pReload.assetsDir);
        check(am2.getTexture("assets/brick.ppm") != nullptr,
              "Reopened project automatically restores project asset texture");

        World w2;
        check(SceneSerializer::load(ProjectManager::resolvePath(pReload, pReload.startupScene).string(), w2, &err, pReload.projectRoot, &am2),
              "Reopened project loads saved scene cleanly");
        const GameObject* wall2 = w2.findObjectByName("BrickWall");
        check(wall2 != nullptr &&
              wall2->getTag() == "wall" &&
              nearlyEqual(wall2->getTransform().position.x, 3.0f) &&
              wall2->getMaterial().albedoMap == "assets/brick.ppm" &&
              nearlyEqual(wall2->getMaterial().metallic, 0.35f) &&
              wall2->getPhysics().enabled &&
              wall2->getAudioSource().clipName == "coin" &&
              wall2->getScripts().size() == 1 &&
              wall2->getScripts()[0].typeName == "MyGame.WallScript",
              "End-to-end save/destroy/reopen restores transform, PBR, texture, physics, audio, and script");
    }

    // Cleanup temp dir.
    std::error_code ec;
    std::filesystem::remove_all(tempRoot, ec);

    std::cout << "\nProjectAndSystemsTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
