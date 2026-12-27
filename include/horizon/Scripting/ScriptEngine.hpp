#pragma once

#include "horizon/Audio/AudioEngine.hpp"
#include "horizon/Input.hpp"
#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Scene/ScriptComponent.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Scripting/DotNetHost.hpp"
#include "horizon/Scripting/ScriptInterop.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    struct ScriptInputSnapshot
    {
        bool keyStates[512]{};
        bool prevKeyStates[512]{};

        void setKey(int keyCode, bool pressed) noexcept
        {
            if (keyCode >= 0 && keyCode < 512)
            {
                keyStates[keyCode] = pressed;
            }
        }

        void beginFrame() noexcept
        {
            for (int i = 0; i < 512; ++i) prevKeyStates[i] = keyStates[i];
        }

        bool getKey(int keyCode) const noexcept
        {
            return (keyCode >= 0 && keyCode < 512) ? keyStates[keyCode] : false;
        }

        bool getKeyDown(int keyCode) const noexcept
        {
            return (keyCode >= 0 && keyCode < 512) ? (keyStates[keyCode] && !prevKeyStates[keyCode]) : false;
        }

        bool getKeyUp(int keyCode) const noexcept
        {
            return (keyCode >= 0 && keyCode < 512) ? (!keyStates[keyCode] && prevKeyStates[keyCode]) : false;
        }
    };

    class ScriptEngine
    {
    public:
        ScriptEngine() = default;
        ~ScriptEngine();

        ScriptEngine(const ScriptEngine&) = delete;
        ScriptEngine& operator=(const ScriptEngine&) = delete;

        bool initialize(
            const std::filesystem::path& runtimeConfigPath,
            const std::filesystem::path& runtimeAssemblyPath,
            std::string* errorMessage = nullptr
        );

        void shutdown();

        bool isInitialized() const noexcept;
        std::string getRuntimeVersion() const;

        // Loads (or safely reloads) a managed script assembly into a collectible ALC.
        bool loadAssembly(
            const std::filesystem::path& dllPath,
            std::string* errorMessage = nullptr
        );
        void unloadAssembly();
        bool isAssemblyLoaded() const noexcept;
        const std::filesystem::path& getLoadedAssemblyPath() const noexcept;

        // Reloads the assembly on disk while preserving all serialized fields on World entities.
        bool reloadAssembly(World& world, std::string* errorMessage = nullptr);

        // Lists all discovered GameBehaviour subclasses in the loaded assembly.
        std::vector<std::string> getAvailableScriptTypes() const;

        // Binds active engine context for native-managed interop calls.
        void bindContext(
            World* world,
            AudioEngine* audio = nullptr,
            const ScriptInputSnapshot* input = nullptr
        ) noexcept;

        // Instantiates scripts attached to objects in World, restores serialized fields, and fires Awake/Start.
        void startScripts(World& world);

        // Destroys all live managed instances (firing OnDestroy).
        void stopScripts(World& world);

        void updateScripts(World& world, float deltaTime);
        void fixedUpdateScripts(World& world, float fixedDt);
        void dispatchPhysicsEvents(World& world, const std::vector<CollisionEvent>& events);

        // Syncs serialized field metadata & live values between managed instance and ScriptComponent.
        void reflectFieldsIntoComponent(ScriptComponent& component);
        void applyComponentFieldsToManaged(const ScriptComponent& component);

        std::string getLastError() const;
        int getExceptionCount() const;
        void clearLastError();

        static std::filesystem::path findManagedFile(const std::string& relativeName);

        float getDeltaTime() const noexcept { return currentDeltaTime; }
        float getFixedDeltaTime() const noexcept { return currentFixedDeltaTime; }
        float getElapsedTime() const noexcept { return elapsedTime; }
        int getFrameCount() const noexcept { return frameCount; }

    private:
        bool instantiateForObject(GameObject& obj, ScriptComponent& comp);

        DotNetHost host;
        std::filesystem::path loadedAssemblyPath;
        bool initialized = false;
        bool assemblyLoaded = false;

        float currentDeltaTime = 0.0f;
        float currentFixedDeltaTime = 1.0f / 60.0f;
        float elapsedTime = 0.0f;
        int frameCount = 0;

        struct ScriptCallbackContext
        {
            ScriptEngine* engine = nullptr;
            World* world = nullptr;
            AudioEngine* audio = nullptr;
            const ScriptInputSnapshot* input = nullptr;
        };

        static ScriptCallbackContext callbackCtx;

        static HorizonNativeApi buildNativeApi();
    };
}
