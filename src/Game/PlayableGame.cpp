#include "horizon/Game/PlayableGame.hpp"

#include "horizon/Core/Logger.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    void PlayableGame::buildDemoScene(World& world, AssetManager& assets)
    {
        world.clear();

        auto cube = assets.getOrCreatePrimitive(MeshType::Cube);
        auto sphere = assets.getOrCreatePrimitive(MeshType::Sphere);
        auto cylinder = assets.getOrCreatePrimitive(MeshType::Cylinder);
        auto pyramid = assets.getOrCreatePrimitive(MeshType::Pyramid);

        auto& lighting = world.getLightingSettings();
        lighting.ambientColor = Vec3(0.45f, 0.58f, 0.80f);
        lighting.ambientIntensity = 0.35f;

        // Directional Sun Light
        GameObject& sun = world.createObject("SunLight");
        sun.getTransform().position = Vec3(0.0f, 12.0f, 0.0f);
        sun.getLight().enabled = true;
        sun.getLight().type = LightType::Directional;
        sun.getLight().color = Vec3(1.0f, 0.96f, 0.88f);
        sun.getLight().intensity = 1.25f;
        sun.getLight().direction = Vec3(-0.45f, -1.0f, -0.35f);

        // Main Arena Floor
        GameObject& floor = world.createObject("ArenaFloor");
        floor.setTag("ground");
        floor.getTransform().position = Vec3(0.0f, -0.5f, 0.0f);
        floor.getTransform().scale = Vec3(18.0f, 1.0f, 18.0f);
        floor.getMaterial().color = Vec3(0.30f, 0.31f, 0.34f);
        floor.getMaterial().albedoMap = "grid";
        floor.getMaterial().roughness = 0.72f;
        floor.getMaterial().metallic = 0.12f;
        floor.setMesh(cube);
        floor.getPhysics().enabled = true;
        floor.getPhysics().type = BodyType::Static;
        floor.getPhysics().friction = 0.65f;

        // Elevated Platforms
        struct PlatformSpec { const char* name; Vec3 pos; Vec3 scale; Vec3 color; const char* tex; };
        const PlatformSpec platforms[] = {
            { "Platform_West",  Vec3(-5.0f, 0.9f, -2.5f), Vec3(4.0f, 0.6f, 4.0f), Vec3(0.42f, 0.43f, 0.46f), "stone" },
            { "Platform_East",  Vec3( 5.0f, 0.9f, -2.5f), Vec3(4.0f, 0.6f, 4.0f), Vec3(0.45f, 0.42f, 0.38f), "stone" },
            { "Platform_North", Vec3( 0.0f, 2.0f, -6.0f), Vec3(5.0f, 0.6f, 3.6f), Vec3(0.55f, 0.49f, 0.39f), "metal_brushed" }
        };

        for (const auto& p : platforms)
        {
            GameObject& plat = world.createObject(p.name);
            plat.setTag("ground");
            plat.getTransform().position = p.pos;
            plat.getTransform().scale = p.scale;
            plat.getMaterial().color = p.color;
            plat.getMaterial().albedoMap = p.tex;
            plat.getMaterial().roughness = 0.55f;
            plat.getMaterial().metallic = 0.25f;
            plat.setMesh(cube);
            plat.getPhysics().enabled = true;
            plat.getPhysics().type = BodyType::Static;
            plat.getPhysics().friction = 0.7f;
        }

        // Accent Corner Pillars with Point Lights
        const Vec3 pillarCoords[] = {
            Vec3(-8.2f, 1.5f, -8.2f),
            Vec3( 8.2f, 1.5f, -8.2f)
        };
        const Vec3 pillarColors[] = {
            Vec3(0.92f, 0.74f, 0.40f),
            Vec3(0.84f, 0.82f, 0.76f)
        };
        for (int i = 0; i < 2; ++i)
        {
            GameObject& pillar = world.createObject("BeaconPillar_" + std::to_string(i + 1));
            pillar.getTransform().position = pillarCoords[i];
            pillar.getTransform().scale = Vec3(0.9f, 3.0f, 0.9f);
            pillar.getMaterial().color = Vec3(0.28f, 0.29f, 0.32f);
            pillar.getMaterial().albedoMap = "metal_brushed";
            pillar.getMaterial().metallic = 0.72f;
            pillar.getMaterial().roughness = 0.34f;
            pillar.setMesh(cylinder);
            pillar.getPhysics().enabled = true;
            pillar.getPhysics().type = BodyType::Static;
            pillar.getPhysics().shape = ColliderShape::Capsule;
            pillar.getPhysics().radius = 0.45f;
            pillar.getPhysics().height = 1.0f;

            GameObject& lamp = world.createObject("BeaconLight_" + std::to_string(i + 1));
            lamp.getTransform().position = pillarCoords[i] + Vec3(0.0f, 1.9f, 0.0f);
            lamp.getTransform().scale = Vec3(0.55f, 0.55f, 0.55f);
            lamp.getMaterial().color = pillarColors[i];
            lamp.getMaterial().unlit = true;
            lamp.getMaterial().emissiveColor = pillarColors[i];
            lamp.getMaterial().emissiveIntensity = 1.6f;
            lamp.setMesh(sphere);
            lamp.getLight().enabled = true;
            lamp.getLight().type = LightType::Point;
            lamp.getLight().color = pillarColors[i];
            lamp.getLight().intensity = 2.6f;
            lamp.getLight().range = 18.0f;
        }

        // Player Character
        GameObject& player = world.createObject("Player");
        player.setTag("player");
        player.getTransform().position = Vec3(0.0f, 1.0f, 5.5f);
        player.getTransform().scale = Vec3(0.9f, 0.9f, 0.9f);
        player.getMaterial().color = Vec3(0.78f, 0.62f, 0.31f);
        player.getMaterial().albedoMap = "metal_brushed";
        player.getMaterial().metallic = 0.85f;
        player.getMaterial().roughness = 0.28f;
        player.setMesh(cube);
        player.getPhysics().enabled = true;
        player.getPhysics().type = BodyType::Dynamic;
        player.getPhysics().isCharacterController = true;
        player.getPhysics().mass = 1.0f;
        player.getPhysics().restitution = 0.05f;
        player.getPhysics().friction = 0.7f;

        // Collectible Golden Pyramids
        const Vec3 coinCoords[] = {
            Vec3( 0.0f, 0.9f,  1.5f),
            Vec3(-3.5f, 0.9f,  2.5f),
            Vec3( 3.5f, 0.9f,  2.5f),
            Vec3(-5.0f, 2.1f, -2.5f),
            Vec3( 5.0f, 2.1f, -2.5f),
            Vec3( 0.0f, 3.2f, -6.0f),
            Vec3(-1.8f, 3.2f, -6.0f),
            Vec3( 1.8f, 3.2f, -6.0f)
        };
        for (int i = 0; i < 8; ++i)
        {
            GameObject& coin = world.createObject("Coin_" + std::to_string(i + 1));
            coin.setTag("coin");
            coin.getTransform().position = coinCoords[i];
            coin.getTransform().scale = Vec3(0.65f, 0.65f, 0.65f);
            coin.getMaterial().color = Vec3(1.0f, 0.82f, 0.14f);
            coin.getMaterial().specularStrength = 0.9f;
            coin.getMaterial().shininess = 64.0f;
            coin.setMesh(pyramid);
            coin.getPhysics().enabled = true;
            coin.getPhysics().type = BodyType::Static;
            coin.getPhysics().isTrigger = true;
            coin.getAudioSource().enabled = true;
            coin.getAudioSource().clipName = "coin";
        }

        // Patrolling Red Hazard Blocks
        const Vec3 hazardCoords[] = {
            Vec3(0.0f, 0.55f, -0.5f),
            Vec3(0.0f, 0.55f, -3.5f)
        };
        for (int i = 0; i < 2; ++i)
        {
            GameObject& hazard = world.createObject("Hazard_" + std::to_string(i + 1));
            hazard.setTag("hazard");
            hazard.getTransform().position = hazardCoords[i];
            hazard.getTransform().scale = Vec3(1.1f, 1.1f, 1.1f);
            hazard.getMaterial().color = Vec3(0.95f, 0.22f, 0.22f);
            hazard.getMaterial().specularStrength = 0.5f;
            hazard.setMesh(cube);
            hazard.getPhysics().enabled = true;
            hazard.getPhysics().type = BodyType::Kinematic;
            hazard.getPhysics().isTrigger = true;
        }
    }

    void PlayableGame::countCoins(const World& world)
    {
        totalCoins = 0;
        coinsRemaining = 0;
        for (const auto& obj : world.getObjects())
        {
            if (obj && obj->getTag() == "coin")
            {
                ++totalCoins;
                if (obj->isVisible())
                {
                    ++coinsRemaining;
                }
            }
        }
    }

    void PlayableGame::respawnPlayer(World& world)
    {
        GameObject* player = world.findObjectById(playerId);
        if (player == nullptr)
        {
            return;
        }
        player->getTransform().position = Vec3(0.0f, 1.4f, 5.5f);
        player->getPhysics().velocity = Vec3(0.0f, 0.0f, 0.0f);
        player->getPhysics().isGrounded = false;
    }

    void PlayableGame::startSession(
        World& world,
        AssetManager& assets,
        Camera& camera,
        AudioEngine& audio,
        bool buildDemoIfNeeded
    )
    {
        if (state == GameState::Editor)
        {
            world.cloneInto(editorSnapshot);
            hasSavedSnapshot = true;

            const float* cp = camera.getPosition();
            savedCamPos = Vec3(cp[0], cp[1], cp[2]);
            savedCamYaw = camera.getYaw();
            savedCamPitch = camera.getPitch();
            savedCamZoom = camera.getZoom();
        }

        const bool hasPlayer = (world.findObjectByName("Player") != nullptr);
        if (!hasPlayer && buildDemoIfNeeded)
        {
            buildDemoScene(world, assets);
        }

        GameObject* player = world.findObjectByName("Player");
        playerId = player ? player->getId() : 0;

        hazards.clear();
        float phaseIndex = 0.0f;
        for (const auto& obj : world.getObjects())
        {
            if (obj && obj->getTag() == "hazard")
            {
                hazards.push_back(MovingHazard{
                    obj->getId(),
                    obj->getTransform().position,
                    4.2f,
                    1.6f + phaseIndex * 0.5f,
                    phaseIndex * kPi
                });
                phaseIndex += 1.0f;
            }
            if (obj && obj->getTag() == "coin")
            {
                obj->setVisible(true);
            }
        }

        score = 0;
        lives = 3;
        elapsedTime = 0.0f;
        hitCooldown = 0.0f;
        previousJump = false;
        countCoins(world);
        respawnPlayer(world);

        state = GameState::Playing;
        audio.playClip("click", 0.6f);
        Logger::instance().info("Play Mode started: Horizon Sky Collector!");
    }

    void PlayableGame::restartSession(
        World& world,
        AssetManager& assets,
        Camera& camera,
        AudioEngine& audio
    )
    {
        if (world.findObjectByName("Player") == nullptr)
        {
            buildDemoScene(world, assets);
        }

        GameObject* player = world.findObjectByName("Player");
        playerId = player ? player->getId() : 0;

        for (const auto& obj : world.getObjects())
        {
            if (obj && obj->getTag() == "coin")
            {
                obj->setVisible(true);
            }
        }

        for (const auto& h : hazards)
        {
            if (GameObject* hz = world.findObjectById(h.objectId))
            {
                hz->getTransform().position = h.origin;
            }
        }

        score = 0;
        lives = 3;
        elapsedTime = 0.0f;
        hitCooldown = 0.0f;
        previousJump = false;
        countCoins(world);
        respawnPlayer(world);

        camera.setZoom(50.0f);
        state = GameState::Playing;
        audio.playClip("click", 0.6f);
    }

    void PlayableGame::stopSession(World& world, Camera& camera)
    {
        if (hasSavedSnapshot)
        {
            editorSnapshot.cloneInto(world);
            hasSavedSnapshot = false;
        }
        camera.setPosition(savedCamPos.x, savedCamPos.y, savedCamPos.z);
        camera.setYawPitch(savedCamYaw, savedCamPitch);
        camera.setZoom(savedCamZoom);

        hazards.clear();
        playerId = 0;
        state = GameState::Editor;
        Logger::instance().info("Returned to Editor Mode.");
    }

    void PlayableGame::togglePause() noexcept
    {
        if (state == GameState::Playing)
        {
            state = GameState::Paused;
        }
        else if (state == GameState::Paused)
        {
            state = GameState::Playing;
        }
    }

    void PlayableGame::update(
        World& world,
        PhysicsWorld& physics,
        Camera& camera,
        AudioEngine& audio,
        const PlayerInputState& input,
        float deltaTime
    )
    {
        if (state != GameState::Playing)
        {
            return;
        }

        const float dt = std::clamp(deltaTime, 0.0f, 0.05f);
        elapsedTime += dt;
        if (hitCooldown > 0.0f)
        {
            hitCooldown = std::max(0.0f, hitCooldown - dt);
        }

        // Rotate coins for visual readability.
        for (const auto& obj : world.getObjects())
        {
            if (obj && obj->getTag() == "coin" && obj->isVisible())
            {
                obj->getTransform().rotation.y += 110.0f * dt;
            }
        }

        // Patrol hazards smoothly.
        for (const auto& h : hazards)
        {
            if (GameObject* hz = world.findObjectById(h.objectId))
            {
                hz->getTransform().position.x =
                    h.origin.x + std::sin(elapsedTime * h.speed + h.phase) * h.amplitude;
            }
        }

        GameObject* player = world.findObjectById(playerId);
        if (player == nullptr)
        {
            return;
        }

        // Player movement controls.
        constexpr float moveSpeed = 7.2f;
        Vec3 moveDir(0.0f, 0.0f, 0.0f);
        if (input.moveForward) moveDir.z -= 1.0f;
        if (input.moveBackward) moveDir.z += 1.0f;
        if (input.moveLeft) moveDir.x -= 1.0f;
        if (input.moveRight) moveDir.x += 1.0f;

        if (moveDir.lengthSquared() > 0.0f)
        {
            moveDir = moveDir.normalized();
            player->getPhysics().velocity.x = moveDir.x * moveSpeed;
            player->getPhysics().velocity.z = moveDir.z * moveSpeed;
        }
        else
        {
            player->getPhysics().velocity.x *= std::max(0.0f, 1.0f - dt * 10.0f);
            player->getPhysics().velocity.z *= std::max(0.0f, 1.0f - dt * 10.0f);
        }

        const bool jumpTriggered = input.jumpPressed && !previousJump;
        previousJump = input.jumpPressed;
        if (jumpTriggered && player->getPhysics().isGrounded)
        {
            player->getPhysics().velocity.y = 8.4f;
            player->getPhysics().isGrounded = false;
            audio.playClip("jump", 0.6f);
        }

        // Step physics simulation.
        physics.step(world, dt);

        // Check coin & hazard trigger overlaps.
        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible() || obj->getId() == playerId)
            {
                continue;
            }

            if (obj->getTag() == "coin" && physics.hadTriggerOverlap(playerId, obj->getId()))
            {
                obj->setVisible(false);
                score += 100;
                --coinsRemaining;
                audio.playClip("coin", 0.7f);

                if (coinsRemaining <= 0)
                {
                    state = GameState::Won;
                    if (bestTime <= 0.0f || elapsedTime < bestTime)
                    {
                        bestTime = elapsedTime;
                    }
                    audio.playClip("win", 0.8f);
                    Logger::instance().info("Victory! All coins collected!");
                    return;
                }
            }
            else if (obj->getTag() == "hazard" &&
                     hitCooldown <= 0.0f &&
                     physics.hadTriggerOverlap(playerId, obj->getId()))
            {
                --lives;
                hitCooldown = 1.0f;
                audio.playClip("hit", 0.8f);
                if (lives <= 0)
                {
                    state = GameState::GameOver;
                    audio.playClip("lose", 0.8f);
                    Logger::instance().warn("Game Over!");
                    return;
                }
                respawnPlayer(world);
            }
        }

        // Fall off arena check.
        if (player->getTransform().position.y < -6.0f)
        {
            --lives;
            audio.playClip("hit", 0.8f);
            if (lives <= 0)
            {
                state = GameState::GameOver;
                audio.playClip("lose", 0.8f);
                return;
            }
            respawnPlayer(world);
        }

        // Smooth third-person follow camera.
        const Vec3 target = player->getTransform().position;
        const Vec3 desiredPos = target + Vec3(0.0f, 5.8f, 9.2f);
        const float* cp = camera.getPosition();
        const Vec3 currentPos(cp[0], cp[1], cp[2]);
        const Vec3 nextPos = Vec3::lerp(currentPos, desiredPos, std::min(1.0f, dt * 6.0f));
        camera.setPosition(nextPos.x, nextPos.y, nextPos.z);
        camera.lookAt(target.x, target.y + 0.4f, target.z);
    }

    GameState PlayableGame::getState() const noexcept
    {
        return state;
    }

    bool PlayableGame::isActive() const noexcept
    {
        return state != GameState::Editor;
    }

    int PlayableGame::getScore() const noexcept { return score; }
    int PlayableGame::getCoinsRemaining() const noexcept { return coinsRemaining; }
    int PlayableGame::getTotalCoins() const noexcept { return totalCoins; }
    int PlayableGame::getLives() const noexcept { return lives; }
    float PlayableGame::getElapsedTime() const noexcept { return elapsedTime; }
    float PlayableGame::getBestTime() const noexcept { return bestTime; }
}
