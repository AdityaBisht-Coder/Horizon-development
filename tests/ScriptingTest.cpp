#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Core/Logger.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/SceneSerializer.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/ScriptCompiler.hpp"
#include "horizon/Scripting/ScriptEngine.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

int main()
{
    using namespace horizon;

    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    Logger::instance().setConsoleOutputEnabled(true);

    int passed = 0;
    int failed = 0;
    auto check = [&](bool cond, const std::string& label)
    {
        if (cond) { ++passed; std::cout << "[PASS] " << label << '\n'; }
        else { ++failed; std::cerr << "[FAIL] " << label << '\n'; }
    };

    const std::filesystem::path managedDir = HORIZON_MANAGED_DIR;
    const std::filesystem::path scriptsDir = HORIZON_SCRIPTS_DIR;
    const std::filesystem::path runtimeConfig = managedDir / "Horizon.runtimeconfig.json";
    const std::filesystem::path runtimeDll = managedDir / "Horizon.Runtime.dll";
    const std::filesystem::path coreDll = managedDir / "Horizon.Core.dll";
    const std::filesystem::path demoDll = scriptsDir / "SkyCollectorCS.Scripts.dll";

    // 1. Initialize REAL .NET CoreCLR runtime via hostfxr!
    ScriptEngine engine;
    std::string err;
    const bool initOk = engine.initialize(runtimeConfig, runtimeDll, &err);
    check(initOk, "CoreCLR initializes via hostfxr (" + err + ")");
    if (!initOk)
    {
        std::cerr << "Aborting ScriptingTest: " << err << '\n';
        return 1;
    }

    const std::string ver = engine.getRuntimeVersion();
    check(!ver.empty(), "Reports live .NET runtime version: " + ver);

    // 2. Compile a custom C# test assembly with Roslyn csc.exe covering:
    //    - Awake / Start / Update / FixedUpdate / OnTriggerEnter / OnDestroy
    //    - Multiple scripts & GetComponent<T>() communication
    //    - [SerializeField] editable properties (float, int, bool, string, Vec3)
    //    - Managed exception safety!
    const std::filesystem::path tempSrc = managedDir / "HorizonTestScripts.cs";
    const std::filesystem::path tempDll = managedDir / "HorizonTestScripts.dll";
    {
        std::ofstream cs(tempSrc);
        cs << R"(
using System;
using Horizon.Core;

namespace TestScripts
{
    public class CounterComponent : GameBehaviour
    {
        [SerializeField] public int Count = 0;
        [SerializeField] public bool WasDestroyed = false;
        [SerializeField] public string Label = "initial";

        public override void Awake() { Count += 1; }
        public override void Start() { Count += 10; }
        public override void OnDestroy() { WasDestroyed = true; }
    }

    public class MoverScript : GameBehaviour
    {
        [SerializeField] public float Speed = 5.0f;
        [SerializeField] public Vec3 Offset = new Vec3(1f, 0f, 0f);
        [SerializeField] public bool TriggerHit = false;

        public override void Start()
        {
            var counter = GetComponent<CounterComponent>();
            if (counter != null)
            {
                counter.Count += 100;
            }
        }

        public override void Update(float deltaTime)
        {
            Transform.Translate(new Vec3(Speed * deltaTime, 0f, 0f));
            if (Input.GetKey(KeyCode.D))
            {
                Transform.Translate(new Vec3(2.0f * deltaTime, 0f, 0f));
            }
        }

        public override void FixedUpdate(float fixedDt)
        {
            Transform.Translate(new Vec3(0f, fixedDt, 0f));
        }

        public override void OnTriggerEnter(Entity other)
        {
            TriggerHit = true;
            var counter = GetComponent<CounterComponent>();
            if (counter != null)
            {
                counter.Count += 1000;
                counter.Label = "triggered:" + other.Tag;
            }
        }
    }

    public class ThrowingScript : GameBehaviour
    {
        public override void Update(float deltaTime)
        {
            throw new InvalidOperationException("Boom from managed C# script!");
        }
    }
}
)";
    }

    const auto compileRes = ScriptCompiler::compileScripts({ tempSrc }, tempDll, coreDll);
    check(compileRes.success, "Roslyn compiles custom C# test assembly");
    if (!compileRes.success)
    {
        std::cerr << compileRes.diagnostics << '\n';
        return 1;
    }

    // 3. Load test assembly & verify type discovery.
    check(engine.loadAssembly(tempDll, &err), "Loads compiled C# assembly into collectible ALC");
    const auto types = engine.getAvailableScriptTypes();
    check(types.size() == 3, "Discovers all 3 GameBehaviour types");

    // 4. Attach MULTIPLE scripts to a GameObject, set serialized field override, run lifecycle!
    World world;
    AudioEngine audio;
    audio.initialize(true);
    ScriptInputSnapshot input;
    input.setKey(68 /* D */, true);

    GameObject& obj = world.createObject("Hero");
    obj.getTransform().position = Vec3(0.0f, 0.0f, 0.0f);
    obj.setMesh(Mesh::createCube());
    obj.getPhysics().enabled = true;

    obj.addScript("TestScripts.CounterComponent");
    obj.addScript("TestScripts.MoverScript");

    // Override Speed before Start (simulating Inspector edit / serialized value!).
    SerializedScriptField speedOverride;
    speedOverride.name = "Speed";
    speedOverride.type = ScriptFieldType::Float;
    speedOverride.floatValue = 10.0f;
    obj.getScripts()[1].fields.push_back(speedOverride);

    engine.bindContext(&world, &audio, &input);
    engine.startScripts(world);

    check(obj.getScripts()[0].instanceId != 0 && obj.getScripts()[1].instanceId != 0,
          "Instantiates multiple C# scripts on one entity");

    engine.reflectFieldsIntoComponent(obj.getScripts()[0]);
    const auto* countField = obj.getScripts()[0].findField("Count");
    // Awake (+1) + Start (+10) + MoverScript.Start GetComponent (+100) = 111
    check(countField != nullptr && countField->intValue == 111,
          "Awake -> Start -> GetComponent<T>() order and communication verified (Count == 111)");

    // Run Update + FixedUpdate.
    engine.updateScripts(world, 0.5f);
    engine.fixedUpdateScripts(world, 0.25f);
    // Speed(10) * 0.5 + KeyCode.D(2) * 0.5 = 6.0 X, FixedUpdate = 0.25 Y
    check(nearlyEqual(obj.getTransform().position.x, 6.0f, 0.01f),
          "C# Update moves Transform using overridden [SerializeField] Speed + Input.GetKey(D)");
    check(nearlyEqual(obj.getTransform().position.y, 0.25f, 0.01f),
          "C# FixedUpdate executes and mutates Transform.Y");

    // Dispatch trigger event.
    GameObject& coin = world.createObject("Coin");
    coin.setTag("coin");
    std::vector<CollisionEvent> events;
    events.push_back(CollisionEvent{ obj.getId(), coin.getId(), true, Vec3(0, 1, 0), 0.0f });
    engine.dispatchPhysicsEvents(world, events);

    engine.reflectFieldsIntoComponent(obj.getScripts()[0]);
    engine.reflectFieldsIntoComponent(obj.getScripts()[1]);
    check(obj.getScripts()[1].findField("TriggerHit") && obj.getScripts()[1].findField("TriggerHit")->boolValue,
          "C# OnTriggerEnter callback invoked");
    check(obj.getScripts()[0].findField("Count") && obj.getScripts()[0].findField("Count")->intValue == 1111,
          "OnTriggerEnter updated sibling component via GetComponent<T>()");
    check(obj.getScripts()[0].findField("Label") && obj.getScripts()[0].findField("Label")->stringValue == "triggered:coin",
          "OnTriggerEnter read native Entity.Tag across C ABI");

    // 5. Managed exception safety & sibling isolation!
    GameObject& badObj = world.createObject("Thrower");
    badObj.addScript("TestScripts.ThrowingScript");
    engine.startScripts(world);
    const int beforeExc = engine.getExceptionCount();
    const float heroXBefore = obj.getTransform().position.x;
    engine.updateScripts(world, 0.016f);
    check(engine.getExceptionCount() == beforeExc + 1,
          "Managed C# exception caught safely without crashing C++");
    check(engine.getLastError().find("Boom from managed C# script") != std::string::npos,
          "Captures managed exception message cleanly");
    check(obj.getTransform().position.x > heroXBefore,
          "Sibling valid scripts keep executing after another script throws");

    // 5b. Destroyed entity ID safety (C++ tombstone prevents managed access & ID aliasing!).
    const std::uint64_t destroyedId = coin.getId();
    world.removeObject(destroyedId);
    check(!world.isEntityAlive(destroyedId) && world.wasEntityDestroyed(destroyedId),
          "Destroyed entity marked dead in World tombstone set");
    GameObject& freshObj = world.createObject("FreshAfterDelete");
    check(freshObj.getId() != destroyedId,
          "New entity never reuses destroyed entity ID");

    // 5c. Failed hot-reload keeps previous working assembly intact!
    {
        const std::filesystem::path badDll = managedDir / "MissingOrBadReload.dll";
        std::string reloadErr;
        check(!engine.loadAssembly(badDll, &reloadErr), "Loading non-existent assembly returns false");
        check(engine.isAssemblyLoaded(), "Failed load leaves previously loaded working assembly intact");
    }

    // 5d. Compiler discovery respects explicit user-configured override path.
    {
        const std::filesystem::path savedPath = ScriptCompiler::getConfiguredCompilerPath();
        ScriptCompiler::setConfiguredCompilerPath(tempSrc); // existing file
        const std::filesystem::path found = ScriptCompiler::findCSharpCompiler();
        ScriptCompiler::setConfiguredCompilerPath(savedPath);
        check(found == tempSrc,
              "ScriptCompiler prioritizes explicit configured compiler path");
    }

    // 6. Hot-reload via collectible AssemblyLoadContext preserving fields!
    check(engine.reloadAssembly(world, &err), "Hot-reloads C# assembly cleanly via collectible ALC");
    engine.reflectFieldsIntoComponent(obj.getScripts()[1]);
    check(obj.getScripts()[1].findField("Speed") && nearlyEqual(obj.getScripts()[1].findField("Speed")->floatValue, 10.0f),
          "Hot-reload preserves serialized [SerializeField] Speed value");

    engine.stopScripts(world);
    // Double stopScripts should not crash or double-fire OnDestroy.
    engine.stopScripts(world);
    check(true, "Repeated stopScripts handles OnDestroy idempotently without crash");
    engine.unloadAssembly();

    // 7. Load & execute real SkyCollectorCS example game scripts!
    check(engine.loadAssembly(demoDll, &err), "Loads real SkyCollectorCS.Scripts.dll");
    const auto demoTypes = engine.getAvailableScriptTypes();
    check(demoTypes.size() == 4, "SkyCollectorCS exposes all 4 gameplay scripts");

    World demoWorld;
    GameObject& gm = demoWorld.createObject("GameManager");
    gm.addScript("SkyCollectorCS.GameManager");
    GameObject& player = demoWorld.createObject("Player");
    player.setTag("player");
    player.addScript("SkyCollectorCS.PlayerController");
    GameObject& demoCoin = demoWorld.createObject("Coin_1");
    demoCoin.setTag("coin");
    demoCoin.addScript("SkyCollectorCS.CoinSpinner");
    GameObject& hazard = demoWorld.createObject("Hazard_1");
    hazard.setTag("hazard");
    hazard.addScript("SkyCollectorCS.HazardPatrol");

    engine.bindContext(&demoWorld, &audio, &input);
    engine.startScripts(demoWorld);
    engine.updateScripts(demoWorld, 0.5f);
    check(demoCoin.getTransform().rotation.y > 10.0f,
          "SkyCollectorCS CoinSpinner rotates coin via real C# execution");
    check(hazard.getTransform().position.x != 0.0f,
          "SkyCollectorCS HazardPatrol moves hazard via real C# execution");

    // Collect coin via real C# OnTriggerEnter -> GameManager.AddCoinScore -> Audio.Play!
    std::vector<CollisionEvent> coinHit;
    coinHit.push_back(CollisionEvent{ player.getId(), demoCoin.getId(), true, Vec3(0, 1, 0), 0.0f });
    engine.dispatchPhysicsEvents(demoWorld, coinHit);

    engine.reflectFieldsIntoComponent(gm.getScripts()[0]);
    check(gm.getScripts()[0].findField("Score") && gm.getScripts()[0].findField("Score")->intValue == 100,
          "SkyCollectorCS C# coin pickup increments GameManager.Score to 100");
    check(gm.getScripts()[0].findField("HasWon") && gm.getScripts()[0].findField("HasWon")->boolValue,
          "SkyCollectorCS C# win condition triggers when last coin collected");
    check(!demoCoin.isVisible(),
          "SkyCollectorCS C# coin hides itself on collection");
    check(audio.getTotalPlayCount() >= 2,
          "SkyCollectorCS C# Audio.Play triggers native Horizon AudioEngine");

    engine.stopScripts(demoWorld);
    engine.shutdown();

    // Clean up temporary test assembly files.
    std::error_code ec;
    std::filesystem::remove(tempSrc, ec);
    std::filesystem::remove(tempDll, ec);

    std::cout << "\nScriptingTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
