#include "horizon/Core/Math.hpp"
#include "horizon/Editor/EditorHistory.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"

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

    World world;
    EditorHistory history(16);
    auto cube = Mesh::createCube();

    GameObject& hero = world.createObject("Hero");
    const std::uint64_t heroId = hero.getId();
    hero.getTransform().position = Vec3(1.0f, 2.0f, 3.0f);
    hero.getTransform().rotation = Vec3(0.0f, 15.0f, 0.0f);
    hero.getTransform().scale = Vec3(1.0f, 1.0f, 1.0f);
    hero.setTag("player");
    hero.setMesh(cube);
    hero.getMaterial().metallic = 0.25f;
    hero.getMaterial().roughness = 0.75f;
    hero.getLight().enabled = true;
    hero.getLight().intensity = 2.0f;
    hero.getPhysics().enabled = true;
    hero.getPhysics().mass = 5.0f;
    hero.getAudioSource().enabled = true;
    hero.getAudioSource().volume = 0.6f;
    hero.addScript("Game.HeroController");
    {
        SerializedScriptField sf;
        sf.name = "Speed";
        sf.type = ScriptFieldType::Float;
        sf.floatValue = 4.5f;
        hero.getScripts()[0].fields.push_back(sf);
    }

    // 1. Transform drag transaction: multiple frames -> ONE undo snapshot -> restores TRUE pre-edit state!
    history.beginTransaction(world, "Move");
    check(history.isTransactionActive() && history.getTransactionLabel() == "Move",
          "beginTransaction starts labeled transaction");

    // Simulate 30 frames of dragging Position.
    for (int f = 1; f <= 30; ++f)
    {
        GameObject* o = world.findObjectById(heroId);
        o->getTransform().position = Vec3(1.0f + static_cast<float>(f) * 0.2f, 2.0f, 3.0f);
    }
    check(history.commitTransaction(true), "commitTransaction commits modified drag");
    check(!history.isTransactionActive(), "Transaction inactive after commit");
    check(history.getUndoCount() == 1, "30-frame drag produces exactly ONE undo entry");
    check(history.getLastUndoLabel() == "Move", "Undo entry retains transaction label");

    check(history.undo(world), "Undo succeeds after transform drag");
    {
        const GameObject* o = world.findObjectById(heroId);
        check(o != nullptr &&
              nearlyEqual(o->getTransform().position.x, 1.0f) &&
              nearlyEqual(o->getTransform().position.y, 2.0f) &&
              nearlyEqual(o->getTransform().position.z, 3.0f),
              "Undo restores TRUE pre-edit transform position (1, 2, 3)");
    }

    check(history.redo(world), "Redo succeeds after transform undo");
    {
        const GameObject* o = world.findObjectById(heroId);
        check(o != nullptr && nearlyEqual(o->getTransform().position.x, 7.0f),
              "Redo restores post-drag transform position (7, 2, 3)");
    }

    // 2. No-op cancelled transaction leaves undo stack untouched.
    const std::size_t beforeCancel = history.getUndoCount();
    history.beginTransaction(world, "UnusedDrag");
    check(!history.commitTransaction(false), "Unchanged transaction is discarded");
    history.beginTransaction(world, "Cancelled");
    history.cancelTransaction();
    check(history.getUndoCount() == beforeCancel && !history.isTransactionActive(),
          "Cancelled/unchanged transactions do not pollute undo stack");

    // 3. Component/metadata undo coverage (Rename, Tag, Material, Light, Physics, Audio, Script field).
    history.pushSnapshot(world, "Edit Properties");
    {
        GameObject* o = world.findObjectById(heroId);
        o->setName("HeroRenamed");
        o->setTag("boss");
        o->getMaterial().metallic = 0.95f;
        o->getLight().intensity = 9.0f;
        o->getPhysics().mass = 42.0f;
        o->getAudioSource().volume = 0.1f;
        o->getScripts()[0].fields[0].floatValue = 19.0f;
        world.markModified();
    }
    check(history.undo(world), "Undo restores multi-component edits");
    {
        const GameObject* o = world.findObjectById(heroId);
        check(o != nullptr && o->getName() == "Hero" && o->getTag() == "player" &&
              nearlyEqual(o->getMaterial().metallic, 0.25f) &&
              nearlyEqual(o->getLight().intensity, 2.0f) &&
              nearlyEqual(o->getPhysics().mass, 5.0f) &&
              nearlyEqual(o->getAudioSource().volume, 0.6f) &&
              !o->getScripts().empty() && nearlyEqual(o->getScripts()[0].fields[0].floatValue, 4.5f),
              "Name, Tag, Material, Light, Physics, Audio, and Script field all restored accurately");
    }

    // 4. Create & Delete undo/redo + revision tracking.
    const std::uint64_t revBefore = world.getRevision();
    history.pushSnapshot(world, "Create Object");
    GameObject& extra = world.createObject("TempCrate");
    const std::uint64_t extraId = extra.getId();
    world.markModified();
    check(world.getRevision() > revBefore, "World revision increments on modification");
    check(history.undo(world) && world.findObjectById(extraId) == nullptr, "Undo removes created object");
    check(history.redo(world) && world.findObjectById(extraId) != nullptr, "Redo restores created object");

    // 5. Destroyed entity ID lifetime safety (tombstones prevent ID aliasing!).
    check(world.isEntityAlive(extraId), "Entity reports alive before deletion");
    world.removeObject(extraId);
    check(!world.isEntityAlive(extraId) && world.wasEntityDestroyed(extraId),
          "Destroyed entity reports dead and tombstoned");
    GameObject& replacement = world.createObject("Replacement");
    check(replacement.getId() != extraId, "Newly created entity does NOT reuse destroyed entity ID");

    // 6. Snapshot limit enforcement.
    EditorHistory bounded(4);
    for (int i = 0; i < 10; ++i) bounded.pushSnapshot(world, "Step" + std::to_string(i));
    check(bounded.getUndoCount() == 4, "EditorHistory enforces maxSnapshots bound");

    // 7. Undo across delete preserves object and clears tombstone.
    World w2;
    EditorHistory h2;
    GameObject& item = w2.createObject("Key");
    const std::uint64_t keyId = item.getId();
    h2.pushSnapshot(w2, "Delete Key");
    w2.removeObject(keyId);
    check(!w2.isEntityAlive(keyId), "Key destroyed before undo");
    check(h2.undo(w2) && w2.isEntityAlive(keyId) && w2.findObjectById(keyId)->getName() == "Key",
          "Undo after deletion revives original entity cleanly");

    std::cout << "\nEditorStabilityTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
