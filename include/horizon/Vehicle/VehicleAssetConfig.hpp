/**
 * @file VehicleAssetConfig.hpp
 * @brief Vehicle-independent GLB visual rig asset configuration and loader.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"
#include "horizon/Physics/VehiclePhysics/VehiclePhysics.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace horizon
{
    class AssetManager;
    class World;
    class GameObject;

    // Central, data-driven visual vehicle definition (.hvasset).
    // Keeps physics, camera, audio, VFX, and lighting decoupled from any specific GLB model
    // so Valiant GT V0.5 can be replaced by V0.6 without rewriting engine or gameplay code.
    /// @brief Public struct VehicleAssetConfig declared in VehicleAssetConfig.hpp.
    struct VehicleAssetConfig
    {
        int formatVersion = 1;
        std::string assetName = "ValiantGT_1982_v05";
        std::string modelPath;
        std::string animationConfigPath;

        // Visual alignment relative to Jolt physics chassis origin.
        Vec3 visualOffsetLocal{ 0.0f, 0.0f, 0.0f };
        Vec3 visualRotationDeg{ 0.0f, 0.0f, 0.0f };
        Vec3 visualScale{ 1.0f, 1.0f, 1.0f };
        float visualWheelRadius = 0.315f;
        float spinAxisSign = -1.0f;  // Horizon forward (-Z) rolls around -X
        float steerAxisSign = 1.0f;  // Horizon left yaw (+Y CCW)

        // Vehicle-relative camera anchors.
        Vec3 interiorEyeLocal{ -0.350f, 1.015f, 0.140f };
        Vec3 interiorLookLocal{ -0.350f, 0.895f, -4.000f };
        float interiorFovDeg = 62.0f;

        Vec3 chaseOffsetLocal{ 0.0f, 2.15f, 6.60f };
        Vec3 chaseLookLocal{ 0.0f, 1.10f, -6.00f };
        float chaseFovDeg = 50.0f;

        // VFX exhaust outlets (local to vehicle chassis origin).
        std::vector<Vec3> exhaustOutletsLocal;
        Vec3 exhaustDirLocal{ 0.0f, 0.09f, 1.0f };

        // Wheel & steering rig node names (FL, FR, RL, RR).
        std::array<std::string, 4> suspPivotNodes;
        std::array<std::string, 2> steerPivotNodes;
        std::array<std::string, 4> spinPivotNodes;
        std::array<std::string, 4> brakeDiscNodes;
        std::string steeringWheelPivotNode;
        float steeringWheelRatio = 9.0f;

        // Embedded vehicle lighting node names.
        std::vector<std::string> headlightLeftNodes;
        std::vector<std::string> headlightRightNodes;
        std::vector<std::string> brakeLeftNodes;
        std::vector<std::string> brakeRightNodes;
        std::vector<std::string> reverseLeftNodes;
        std::vector<std::string> reverseRightNodes;
        std::vector<std::string> indicatorLeftNodes;
        std::vector<std::string> indicatorRightNodes;

        // Embedded interior instrument cluster node names & behavior (optional; empty skips binding).
        std::string dialSpeedometerNode;
        std::string dialTachometerNode;
        std::string needleSpeedometerNode;
        std::string needleTachometerNode;
        std::string needleFuelNode;
        std::string needleTemperatureNode;
        bool preserveNativeDials = false;    // True keeps embedded GLB dial artwork & backlights its own albedoMap
        bool flipInteriorDialU = true;       // V0.5 Dial_* meshes have u=1 left; V0.6 has standard u=0 left
        float needleZeroRotZDeg = 135.0f;    // V0.5 needles baked pointing +Y (135 deg); V0.6 baked at 0 tick (0 deg)

        void sanitize() noexcept;
        [[nodiscard]] bool loadFromFile(const std::string& path, std::string* outError = nullptr);
        [[nodiscard]] bool saveToFile(const std::string& path, std::string* outError = nullptr) const;
        [[nodiscard]] static VehicleAssetConfig valiantGTV05Default();
    };

    // Cached runtime binding to an instantiated vehicle visual hierarchy (zero per-frame string lookups).
    /// @brief Public struct VehicleVisualInstance declared in VehicleAssetConfig.hpp.
    struct VehicleVisualInstance
    {
        std::uint64_t physicsRootId = 0;
        std::uint64_t visualRootId = 0;
        std::array<std::uint64_t, 4> suspPivotIds{};
        std::array<Vec3, 4> suspRestLocalPos{};
        std::array<std::uint64_t, 2> steerPivotIds{};
        std::array<Vec3, 2> steerRestLocalRot{};
        std::array<std::uint64_t, 4> spinPivotIds{};
        std::array<Vec3, 4> spinRestLocalRot{};
        std::array<std::uint64_t, 4> brakeDiscIds{};
        std::uint64_t steeringWheelPivotId = 0;
        Vec3 steeringWheelRestLocalRot{};

        // Optional interior instrument cluster node IDs & rest rotations.
        std::uint64_t dialSpeedometerId = 0;
        std::uint64_t dialTachometerId = 0;
        std::uint64_t needleSpeedometerId = 0;
        Vec3 needleSpeedometerRestRot{};
        std::uint64_t needleTachometerId = 0;
        Vec3 needleTachometerRestRot{};
        std::uint64_t needleFuelId = 0;
        std::uint64_t needleTemperatureId = 0;

        std::size_t importedNodeCount = 0;
        std::size_t importedMeshCount = 0;
        std::size_t importedTriangleCount = 0;
        std::size_t importedTextureCount = 0;
        std::size_t missingRigNodeCount = 0;
        bool valid = false;
    };

    /// @brief Public class VehicleAssetLoader declared in VehicleAssetConfig.hpp.
    class VehicleAssetLoader
    {
    public:
        // Instantiates the visual vehicle GLB under physicsRootId preserving full hierarchy,
        // PBR materials, alpha blend modes, double-sided flags, and embedded textures.
        [[nodiscard]] static bool instantiateIntoWorld(
            AssetManager& assets,
            World& world,
            std::uint64_t physicsRootId,
            const VehicleAssetConfig& config,
            VehicleVisualInstance& outInstance,
            std::string* outError = nullptr
        );

        // Synchronizes vehicle chassis, suspension height, front steering, wheel spin, and steering wheel
        // strictly from Jolt/Horizon VehicleTelemetry (zero allocations, zero physics mutation).
        static void syncFromTelemetry(
            World& world,
            const VehicleVisualInstance& instance,
            const VehicleAssetConfig& assetCfg,
            const VehicleConfig& physicsCfg,
            const VehicleTelemetry& telemetry
        ) noexcept;

        // Drives subtle emissive glow on real brake rotor nodes from Phase 5 visual heat proxy.
        static void syncBrakeDiscGlow(
            World& world,
            const VehicleVisualInstance& instance,
            const std::array<float, 4>& brakeGlowIntensity
        ) noexcept;
    };
}
