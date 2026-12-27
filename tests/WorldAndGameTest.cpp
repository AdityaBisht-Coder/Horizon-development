#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Editor/EditorHistory.hpp"
#include "horizon/Game/PlayableGame.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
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

    // Hierarchy, duplication, and undo/redo.
    World world;
    EditorHistory history(16);

    GameObject& parent = world.createObject("Parent");
    const std::uint64_t parentId = parent.getId();
    parent.getTransform().position = Vec3(5.0f, 0.0f, 0.0f);

    GameObject& child = world.createObject("Child");
    const std::uint64_t childId = child.getId();
    child.setParentId(parentId);
    child.getTransform().position = Vec3(2.0f, 3.0f, 0.0f);

    const Vec3 childWorld = world.getWorldPosition(child);
    check(nearlyEqual(childWorld.x, 7.0f) && nearlyEqual(childWorld.y, 3.0f),
          "World position resolves parent hierarchy");

    history.pushSnapshot(world);
    GameObject* dup = world.duplicateObject(childId);
    check(dup != nullptr && world.getObjectCount() == 3, "Duplicate object creates distinct copy");

    check(history.undo(world) && world.getObjectCount() == 2, "Undo restores previous world snapshot");
    check(history.redo(world) && world.getObjectCount() == 3, "Redo reapplies world snapshot");

    // Removing parent unparents children safely (use stable ID, not pre-undo reference).
    check(world.removeObject(parentId), "Remove parent object");
    const GameObject* survivingChild = world.findObjectByName("Child");
    check(survivingChild != nullptr && survivingChild->getParentId() == 0,
          "Children are safely unparented when parent is deleted");

    // Playable demo session lifecycle & snapshot restore.
    AssetManager assets;
    Camera camera;
    PhysicsWorld physics;
    AudioEngine audio;
    audio.initialize(true);

    World editorWorld;
    editorWorld.createObject("EditorCube");

    PlayableGame game;
    game.startSession(editorWorld, assets, camera, audio, true);
    check(game.isActive() && game.getState() == GameState::Playing, "Playable demo enters Playing state");
    check(game.getTotalCoins() == 8 && game.getLives() == 3, "Demo spawns 8 coins and 3 lives");

    // Simulate player landing & collecting coin.
    PlayerInputState input{};
    for (int i = 0; i < 90; ++i)
    {
        game.update(editorWorld, physics, camera, audio, input, 1.0f / 60.0f);
    }
    check(game.getElapsedTime() > 1.0f, "Game session timer advances");

    GameObject* player = editorWorld.findObjectByName("Player");
    GameObject* coin1 = editorWorld.findObjectByName("Coin_1");
    if (player && coin1)
    {
        player->getTransform().position = coin1->getTransform().position;
        game.update(editorWorld, physics, camera, audio, input, 1.0f / 60.0f);
    }
    check(game.getScore() >= 100 && game.getCoinsRemaining() == 7,
          "Collecting a coin increments score and decrements remaining coins");

    game.togglePause();
    check(game.getState() == GameState::Paused, "Pause toggle pauses gameplay");
    game.togglePause();
    check(game.getState() == GameState::Playing, "Pause toggle resumes gameplay");

    game.stopSession(editorWorld, camera);
    check(!game.isActive() && editorWorld.getObjectCount() == 1 &&
          editorWorld.findObjectByName("EditorCube") != nullptr,
          "Stopping Play Mode restores original editor World snapshot");

    std::cout << "\nWorldAndGameTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
