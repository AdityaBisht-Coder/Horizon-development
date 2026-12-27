
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scene/Mesh.hpp"

#include <iostream>
#include <fstream>
#include <string>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <limits>
#include <system_error>

namespace
{
    int failures = 0;

    void check(bool condition, const std::string& description)
    {
        if (condition)
        {
            std::cout << "[PASS] " << description << "\n";
        }
        else
        {
            std::cerr << "[FAIL] " << description << "\n";
            ++failures;
        }
    }

    bool approxEqual(float a, float b)
    {
        return (a - b) < 0.0001f &&
               (b - a) < 0.0001f;
    }

    std::string readFileContents(const std::string& filepath)
    {
        std::ifstream file(filepath, std::ios::binary);

        return std::string(
            std::istreambuf_iterator<char>(file),
            std::istreambuf_iterator<char>()
        );
    }

    bool hasTemporaryFileFor(const std::string& filepath)
    {
        const std::filesystem::path target(filepath);

        const std::filesystem::path directory =
            target.has_parent_path()
                ? target.parent_path()
                : std::filesystem::path(".");

        const std::string prefix =
            target.filename().string() + ".tmp-";

        std::error_code error;

        std::filesystem::directory_iterator iterator(
            directory,
            error
        );

        const std::filesystem::directory_iterator end;

        if (error)
        {
            return false;
        }

        while (iterator != end)
        {
            const std::string filename =
                iterator->path().filename().string();

            if (filename.rfind(prefix, 0) == 0)
            {
                return true;
            }

            iterator.increment(error);

            if (error)
            {
                return false;
            }
        }

        return false;
    }
}

int main()
{
    using namespace horizon;

    const std::string scenePath =
        "HorizonSerializerTest.scene";

    const std::string corruptPath =
        "HorizonSerializerCorrupt.scene";

    std::cout << "====================================\n";
    std::cout << " HORIZON SCENE SERIALIZER TEST\n";
    std::cout << "====================================\n\n";

    // ---------------------------------------------------------
    // CREATE ORIGINAL WORLD
    // ---------------------------------------------------------

    World original;

    GameObject& cube =
        original.createObject("Test Cube", 7);

    cube.getTransform().position =
        Vec3(1.25f, -2.5f, 3.75f);

    cube.getTransform().rotation =
        Vec3(10.0f, 20.0f, 30.0f);

    cube.getTransform().scale =
        Vec3(2.0f, 3.0f, 4.0f);

    cube.getMaterial().color =
        Vec3(0.2f, 0.4f, 0.8f);

    cube.setMesh(Mesh::createCube());

    GameObject& emptyObject =
        original.createObject("Empty Object", 12);

    emptyObject.getTransform().position =
        Vec3(-5.0f, 6.0f, 7.0f);

    emptyObject.setMesh(nullptr);

    check(
        original.getObjectCount() == 2,
        "Original World contains two objects"
    );

    // ---------------------------------------------------------
    // SAVE
    // ---------------------------------------------------------

    std::string error;

    const bool saveResult =
        SceneSerializer::save(
            original,
            scenePath,
            &error
        );

    check(saveResult, "Scene saves successfully");

    if (!saveResult)
    {
        std::cerr << "Save error: " << error << "\n";
    }

    check(
        !hasTemporaryFileFor(scenePath),
        "Temporary file is removed after successful save"
    );

    // ---------------------------------------------------------
    // LOAD INTO A DIFFERENT WORLD
    // ---------------------------------------------------------

    World loaded;

    loaded.createObject("Old Object");

    const bool loadResult =
        SceneSerializer::load(
            scenePath,
            loaded,
            &error
        );

    check(loadResult, "Scene loads successfully");

    if (!loadResult)
    {
        std::cerr << "Load error: " << error << "\n";
    }

    check(
        loaded.getObjectCount() == 2,
        "Loaded World contains correct object count"
    );

    // ---------------------------------------------------------
    // VERIFY FIRST OBJECT
    // ---------------------------------------------------------

    if (loaded.getObjectCount() >= 1)
    {
        const GameObject& loadedCube =
            *loaded.getObjects()[0];

        check(
            loadedCube.getId() == 7,
            "Cube ID is preserved"
        );

        check(
            loadedCube.getName() == "Test Cube",
            "Cube name is preserved"
        );

        const Transform& transform =
            loadedCube.getTransform();

        check(
            approxEqual(transform.position.x, 1.25f) &&
            approxEqual(transform.position.y, -2.5f) &&
            approxEqual(transform.position.z, 3.75f),
            "Cube position is preserved"
        );

        check(
            approxEqual(transform.rotation.x, 10.0f) &&
            approxEqual(transform.rotation.y, 20.0f) &&
            approxEqual(transform.rotation.z, 30.0f),
            "Cube rotation is preserved"
        );

        check(
            approxEqual(transform.scale.x, 2.0f) &&
            approxEqual(transform.scale.y, 3.0f) &&
            approxEqual(transform.scale.z, 4.0f),
            "Cube scale is preserved"
        );

        const Vec3& color =
            loadedCube.getMaterial().color;

        check(
            approxEqual(color.x, 0.2f) &&
            approxEqual(color.y, 0.4f) &&
            approxEqual(color.z, 0.8f),
            "Cube material color is preserved"
        );

        check(
            loadedCube.getMesh() != nullptr,
            "Cube mesh is restored"
        );

        if (loadedCube.getMesh())
        {
            check(
                loadedCube.getMesh()->getVertexCount() == 36,
                "Restored cube has 36 vertices"
            );
        }
    }

    // ---------------------------------------------------------
    // VERIFY SECOND OBJECT
    // ---------------------------------------------------------

    if (loaded.getObjectCount() >= 2)
    {
        const GameObject& loadedEmpty =
            *loaded.getObjects()[1];

        check(
            loadedEmpty.getId() == 12,
            "Second object ID is preserved"
        );

        check(
            loadedEmpty.getName() == "Empty Object",
            "Second object name is preserved"
        );

        check(
            loadedEmpty.getMesh() == nullptr,
            "Object without mesh remains meshless"
        );
    }

    // ---------------------------------------------------------
    // VERIFY NEXT AUTOMATIC ID
    // ---------------------------------------------------------

    GameObject& nextObject =
        loaded.createObject("Next Object");

    check(
        nextObject.getId() == 13,
        "Automatic ID continues after loaded IDs"
    );

    // ---------------------------------------------------------
    // ATOMIC SAVE TESTS
    // ---------------------------------------------------------

    World replacementWorld;

    replacementWorld.createObject("Replacement Object", 99);

    const bool replacementSave =
        SceneSerializer::save(
            replacementWorld,
            scenePath,
            &error
        );

    check(
        replacementSave,
        "Saving over an existing scene succeeds"
    );

    if (!replacementSave)
    {
        std::cerr << "Replacement error: " << error << "\n";
    }

    World replacementLoaded;

    const bool replacementLoad =
        SceneSerializer::load(
            scenePath,
            replacementLoaded,
            &error
        );

    check(
        replacementLoad,
        "Replaced scene loads successfully"
    );

    check(
        replacementLoaded.getObjectCount() == 1,
        "Replaced scene contains the new object count"
    );

    if (replacementLoaded.getObjectCount() == 1)
    {
        check(
            replacementLoaded.getObjects()[0]->getName()
                == "Replacement Object",
            "Replaced scene contains the new object"
        );
    }

    check(
        !hasTemporaryFileFor(scenePath),
        "Temporary file is removed after replacement"
    );

    // ---------------------------------------------------------
    // FAILED SAVE MUST PRESERVE ORIGINAL FILE
    // ---------------------------------------------------------

    const std::string originalContents =
        readFileContents(scenePath);

    World invalidWorld;

    GameObject& invalidObject =
        invalidWorld.createObject("Invalid Object");

    invalidObject.getTransform().position.x =
        std::numeric_limits<float>::quiet_NaN();

    const bool invalidSave =
        SceneSerializer::save(
            invalidWorld,
            scenePath,
            &error
        );

    check(
        !invalidSave,
        "Saving invalid scene data is rejected"
    );

    check(
        !error.empty(),
        "Failed save provides an error message"
    );

    check(
        readFileContents(scenePath) == originalContents,
        "Failed save preserves the original scene file"
    );

    check(
        !hasTemporaryFileFor(scenePath),
        "Temporary file is cleaned up after failed save"
    );

    // ---------------------------------------------------------
    // CORRUPT FILE TEST
    // ---------------------------------------------------------

    {
        std::ofstream corruptFile(corruptPath);

        corruptFile
            << "HORIZON_SCENE 1\n"
            << "OBJECT_COUNT 2\n\n"

            << "OBJECT 5 \"First\"\n"
            << "POSITION 0 0 0\n"
            << "ROTATION 0 0 0\n"
            << "SCALE 1 1 1\n"
            << "COLOR 1 1 1\n"
            << "MESH none\n"
            << "END_OBJECT\n\n"

            << "OBJECT 5 \"Duplicate\"\n"
            << "POSITION 0 0 0\n"
            << "ROTATION 0 0 0\n"
            << "SCALE 1 1 1\n"
            << "COLOR 1 1 1\n"
            << "MESH none\n"
            << "END_OBJECT\n\n"

            << "END_SCENE\n";
    }

    // Create a World that must survive failed loading.
    World protectedWorld;

    GameObject& protectedObject =
        protectedWorld.createObject("Protected Object", 50);

    protectedObject.getTransform().position =
        Vec3(100.0f, 200.0f, 300.0f);

    const bool corruptLoad =
        SceneSerializer::load(
            corruptPath,
            protectedWorld,
            &error
        );

    check(
        !corruptLoad,
        "Corrupted scene is rejected"
    );

    check(
        protectedWorld.getObjectCount() == 1,
        "Failed loading does not destroy existing World"
    );

    if (protectedWorld.getObjectCount() == 1)
    {
        check(
            protectedWorld.getObjects()[0]->getId() == 50,
            "Existing object's ID remains unchanged"
        );

        check(
            protectedWorld.getObjects()[0]->getName()
                == "Protected Object",
            "Existing object's name remains unchanged"
        );
    }

    check(
        !error.empty(),
        "Loading failure provides an error message"
    );

    // ---------------------------------------------------------
    // MISSING FILE TEST
    // ---------------------------------------------------------

    World missingFileWorld;

    missingFileWorld.createObject("Keep Me");

    const bool missingFileResult =
        SceneSerializer::load(
            "ThisSceneDoesNotExist.scene",
            missingFileWorld,
            &error
        );

    check(
        !missingFileResult,
        "Missing scene file is rejected"
    );

    check(
        missingFileWorld.getObjectCount() == 1,
        "Missing file leaves existing World untouched"
    );

    // ---------------------------------------------------------
    // V2 COMPONENTS & PRIMITIVES ROUND-TRIP
    // ---------------------------------------------------------

    const std::string v2Path = "HorizonSerializerV2Test.hscene";
    {
        World v2World;
        v2World.getLightingSettings().ambientColor = Vec3(0.2f, 0.3f, 0.4f);
        v2World.getLightingSettings().ambientIntensity = 0.5f;

        GameObject& sphere = v2World.createObject("Beacon", 2);
        sphere.setTag("coin");
        sphere.setVisible(false);
        sphere.setMesh(Mesh::createSphere(12, 8));
        sphere.getMaterial().specularStrength = 0.8f;
        sphere.getMaterial().shininess = 64.0f;
        sphere.getMaterial().unlit = true;
        sphere.getLight().enabled = true;
        sphere.getLight().type = LightType::Point;
        sphere.getLight().intensity = 2.5f;
        sphere.getLight().range = 16.0f;
        sphere.getPhysics().enabled = true;
        sphere.getPhysics().type = BodyType::Dynamic;
        sphere.getPhysics().mass = 2.5f;
        sphere.getPhysics().isTrigger = true;
        sphere.getAudioSource().enabled = true;
        sphere.getAudioSource().clipName = "coin";
        sphere.getAudioSource().volume = 0.6f;

        ScriptComponent& sc = sphere.addScript("SkyCollectorCS.CoinSpinner");
        SerializedScriptField sf;
        sf.name = "SpinSpeed";
        sf.type = ScriptFieldType::Float;
        sf.floatValue = 135.0f;
        sc.fields.push_back(sf);
        SerializedScriptField si;
        si.name = "ScoreValue";
        si.type = ScriptFieldType::Int;
        si.intValue = 250;
        sc.fields.push_back(si);

        GameObject& child = v2World.createObject("ChildPyramid", 5);
        child.setParentId(2);
        child.setMesh(Mesh::createPyramid());

        check(SceneSerializer::save(v2World, v2Path, &error), "V2 scene saves with all components");

        World v2Loaded;
        check(SceneSerializer::load(v2Path, v2Loaded, &error), "V2 scene loads with all components");
        check(approxEqual(v2Loaded.getLightingSettings().ambientIntensity, 0.5f), "V2 ambient intensity preserved");

        const GameObject* loadedSphere = v2Loaded.findObjectById(2);
        check(loadedSphere != nullptr, "V2 sphere found by ID");
        if (loadedSphere != nullptr)
        {
            check(loadedSphere->getTag() == "coin", "V2 tag preserved");
            check(!loadedSphere->isVisible(), "V2 visibility preserved");
            check(loadedSphere->getMesh() && loadedSphere->getMesh()->getType() == MeshType::Sphere, "V2 sphere mesh preserved");
            check(loadedSphere->getMaterial().unlit, "V2 material unlit flag preserved");
            check(loadedSphere->getLight().enabled && approxEqual(loadedSphere->getLight().intensity, 2.5f), "V2 light preserved");
            check(loadedSphere->getPhysics().enabled && loadedSphere->getPhysics().isTrigger, "V2 physics preserved");
            check(loadedSphere->getAudioSource().enabled && loadedSphere->getAudioSource().clipName == "coin", "V2 audio source preserved");
            check(loadedSphere->getScripts().size() == 1 && loadedSphere->getScripts()[0].typeName == "SkyCollectorCS.CoinSpinner", "V2 C# script attachment preserved");
            check(loadedSphere->getScripts().size() == 1 && loadedSphere->getScripts()[0].findField("ScoreValue") && loadedSphere->getScripts()[0].findField("ScoreValue")->intValue == 250, "V2 C# script serialized field preserved");
        }

        const GameObject* loadedChild = v2Loaded.findObjectById(5);
        check(loadedChild != nullptr && loadedChild->getParentId() == 2, "V2 parent ID preserved");
        check(loadedChild != nullptr && loadedChild->getMesh() && loadedChild->getMesh()->getType() == MeshType::Pyramid, "V2 pyramid mesh preserved");
    }

    // ---------------------------------------------------------
    // LEGACY V1 BACKWARDS COMPATIBILITY
    // ---------------------------------------------------------

    const std::string legacyPath = "HorizonSerializerLegacyV1.hscene";
    {
        std::ofstream legacyFile(legacyPath);
        legacyFile
            << "HORIZON_SCENE 1\n"
            << "OBJECT_COUNT 1\n\n"
            << "OBJECT 4 \"LegacyCube\"\n"
            << "POSITION 1 2 3\n"
            << "ROTATION 0 45 0\n"
            << "SCALE 1 1 1\n"
            << "COLOR 0.5 0.6 0.7\n"
            << "MESH cube\n"
            << "END_OBJECT\n\n"
            << "END_SCENE\n";
    }
    {
        World legacyWorld;
        check(SceneSerializer::load(legacyPath, legacyWorld, &error), "Legacy v1 scene still loads");
        check(legacyWorld.getObjectCount() == 1, "Legacy v1 object count matches");
        const GameObject* legacyObj = legacyWorld.findObjectById(4);
        check(legacyObj != nullptr && legacyObj->getName() == "LegacyCube", "Legacy v1 object name preserved");
        check(legacyObj != nullptr && legacyObj->getMesh() && legacyObj->getMesh()->getType() == MeshType::Cube, "Legacy v1 cube mesh restored");
    }

    // ---------------------------------------------------------
    // CLEANUP
    // ---------------------------------------------------------

    std::remove(scenePath.c_str());
    std::remove(corruptPath.c_str());
    std::remove(v2Path.c_str());
    std::remove(legacyPath.c_str());

    // ---------------------------------------------------------
    // RESULTS
    // ---------------------------------------------------------

    std::cout << "\n====================================\n";

    if (failures == 0)
    {
        std::cout << " ALL TESTS PASSED!\n";
    }
    else
    {
        std::cout
            << " TESTS FAILED: "
            << failures
            << "\n";
    }

    std::cout << "====================================\n";

    return failures == 0 ? 0 : 1;
}
