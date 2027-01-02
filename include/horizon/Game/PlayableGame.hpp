/**
 * @file PlayableGame.hpp
 * @brief Built-in playable starter game loop, state enum, and hazard helpers.
 */
#pragma once

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Scene/World.hpp"

#include <cstdint>
#include <vector>

namespace horizon
{
    /// @brief Public enumeration GameState declared in PlayableGame.hpp.
    enum class GameState
    {
        Editor,
        Playing,
        Paused,
        Won,
        GameOver
    };

    /// @brief Public struct PlayerInputState declared in PlayableGame.hpp.
    struct PlayerInputState
    {
        bool moveForward = false;
        bool moveBackward = false;
        bool moveLeft = false;
        bool moveRight = false;
        bool jumpPressed = false;
    };

    /// @brief Public class PlayableGame declared in PlayableGame.hpp.
    class PlayableGame
    {
    public:
        PlayableGame() = default;

        // Builds the flagship Horizon v0.20.0 "Sky Collector" demo scene.
        static void buildDemoScene(World& world, AssetManager& assets);

        void startSession(
            World& world,
            AssetManager& assets,
            Camera& camera,
            AudioEngine& audio,
            bool buildDemoIfNeeded = true
        );

        void restartSession(
            World& world,
            AssetManager& assets,
            Camera& camera,
            AudioEngine& audio
        );

        void stopSession(World& world, Camera& camera);

        void togglePause() noexcept;

        void update(
            World& world,
            PhysicsWorld& physics,
            Camera& camera,
            AudioEngine& audio,
            const PlayerInputState& input,
            float deltaTime
        );

        GameState getState() const noexcept;
        bool isActive() const noexcept;

        int getScore() const noexcept;
        int getCoinsRemaining() const noexcept;
        int getTotalCoins() const noexcept;
        int getLives() const noexcept;
        float getElapsedTime() const noexcept;
        float getBestTime() const noexcept;

    private:
        void respawnPlayer(World& world);
        void countCoins(const World& world);

        struct MovingHazard
        {
            std::uint64_t objectId = 0;
            Vec3 origin;
            float amplitude = 3.0f;
            float speed = 1.6f;
            float phase = 0.0f;
        };

        GameState state = GameState::Editor;
        World editorSnapshot;
        Vec3 savedCamPos;
        float savedCamYaw = -90.0f;
        float savedCamPitch = -14.0f;
        float savedCamZoom = 45.0f;

        std::uint64_t playerId = 0;
        std::vector<MovingHazard> hazards;

        int score = 0;
        int totalCoins = 0;
        int coinsRemaining = 0;
        int lives = 3;
        float elapsedTime = 0.0f;
        float bestTime = 0.0f;
        float hitCooldown = 0.0f;
        bool previousJump = false;
        bool hasSavedSnapshot = false;
    };
}
