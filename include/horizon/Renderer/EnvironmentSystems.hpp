/**
 * @file EnvironmentSystems.hpp
 * @brief Gribb-Hartmann frustum culling, atmospheric fog settings, and multi-level LOD groups.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Scene/Material.hpp"
#include "horizon/Scene/Mesh.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    inline constexpr int kMaxLodLevels = 4;

    // -------------------------------------------------------------------------
    // Camera Frustum (Gribb-Hartmann extraction, 6 inward-facing unit planes)
    // -------------------------------------------------------------------------
    /// @brief Public struct Plane declared in EnvironmentSystems.hpp.
    struct Plane
    {
        Vec3 normal = Vec3(0.0f, 1.0f, 0.0f);
        float d = 0.0f; // plane equation: dot(normal, p) + d >= 0 means inside

        void normalize() noexcept;
        [[nodiscard]] float signedDistance(const Vec3& p) const noexcept;
    };

    /// @brief Public class Frustum declared in EnvironmentSystems.hpp.
    class Frustum
    {
    public:
        enum Side
        {
            Left = 0,
            Right = 1,
            Bottom = 2,
            Top = 3,
            Near = 4,
            Far = 5
        };

        void extractFromViewProjection(const Mat4& vp) noexcept;

        [[nodiscard]] bool intersectsSphere(const Vec3& center, float radius) const noexcept;
        [[nodiscard]] bool intersectsAABB(const AABB& worldBox) const noexcept;
        [[nodiscard]] const Plane& getPlane(Side side) const noexcept { return planes[static_cast<std::size_t>(side)]; }

        // Conservative world-space AABB for an oriented/scaled local AABB (Arvo method).
        [[nodiscard]] static AABB transformAABB(const AABB& local, const Mat4& model) noexcept;

    private:
        std::array<Plane, 6> planes{};
    };

    // -------------------------------------------------------------------------
    // Atmospheric Fog Settings (Linear / Exp / Exp2 + optional height falloff)
    // -------------------------------------------------------------------------
    /// @brief Public enumeration FogMode declared in EnvironmentSystems.hpp.
    enum class FogMode
    {
        None = 0,
        Linear = 1,
        Exp = 2,
        Exp2 = 3
    };

    inline const char* fogModeToString(FogMode mode) noexcept
    {
        switch (mode)
        {
        case FogMode::None: return "None";
        case FogMode::Linear: return "Linear";
        case FogMode::Exp: return "Exponential";
        case FogMode::Exp2: return "Exp2";
        }
        return "None";
    }

    /// @brief Public struct FogSettings declared in EnvironmentSystems.hpp.
    struct FogSettings
    {
        FogMode mode = FogMode::None;
        float color[3] = { 0.52f, 0.54f, 0.62f };
        float density = 0.0045f;
        float start = 40.0f;
        float end = 420.0f;
        float heightBase = 0.0f;
        float heightFalloff = 0.0f; // 0 = uniform fog; >0 concentrates fog in low valleys
        float skyHorizonBlend = 0.65f; // 0..1 blend lower sky horizon into fog color

        void sanitize() noexcept;
        [[nodiscard]] float evaluateFactor(float distance, float worldY = 0.0f) const noexcept;
    };

    // -------------------------------------------------------------------------
    // Level of Detail (LOD) — Real Mesh-Backed Levels with Hysteresis
    // -------------------------------------------------------------------------
    /// @brief Public struct LODLevel declared in EnvironmentSystems.hpp.
    struct LODLevel
    {
        std::shared_ptr<Mesh> mesh;
        float maxDistance = 100.0f; // Active while distance <= maxDistance
        bool hasMaterialOverride = false;
        Material material{};        // Optional simplified/impostor material for distant LODs
    };

    /// @brief Public struct LODGroup declared in EnvironmentSystems.hpp.
    struct LODGroup
    {
        std::vector<LODLevel> levels;
        float hysteresis = 4.0f;       // Dead-band in meters preventing rapid switching
        float maxRenderDistance = 500.0f;

        void sortLevels() noexcept;
        [[nodiscard]] bool isValid() const noexcept;
        // Returns active LOD index [0..levels.size()-1], or -1 if beyond maxRenderDistance.
        [[nodiscard]] int selectLevel(
            float distance,
            int previousLevel = -1,
            float bias = 1.0f
        ) const noexcept;
    };

    // -------------------------------------------------------------------------
    // GPU Instanced Rendering Batch (static & dynamic repeated environment props)
    // -------------------------------------------------------------------------
    /// @brief Public struct InstanceData declared in EnvironmentSystems.hpp.
    struct InstanceData
    {
        Mat4 model = Mat4::identity();
        Vec3 colorTint = Vec3(1.0f, 1.0f, 1.0f);
        bool visible = true;
    };

    // Tightly packed GPU layout uploaded per visible instance (80 bytes/instance).
    struct alignas(16) InstanceGpuPacket
    {
        float model[16]{};
        float tintAndPad[4]{ 1.0f, 1.0f, 1.0f, 1.0f };
    };

    /// @brief Public class InstancedGroup declared in EnvironmentSystems.hpp.
    class InstancedGroup
    {
    public:
        explicit InstancedGroup(std::string groupName = "InstancedGroup", std::uint64_t groupId = 0);

        [[nodiscard]] std::uint64_t getId() const noexcept { return id; }
        [[nodiscard]] const std::string& getName() const noexcept { return name; }
        void setName(const std::string& newName) { name = newName; }

        [[nodiscard]] const std::string& getCategory() const noexcept { return category; }
        void setCategory(const std::string& cat) { category = cat; } // e.g. "trees", "grass", "rocks", "props", "buildings"

        void setMesh(std::shared_ptr<Mesh> mesh, float maxDistance = 500.0f);
        void setLODGroup(const LODGroup& group);
        [[nodiscard]] const LODGroup& getLODGroup() const noexcept { return lodGroup; }
        [[nodiscard]] LODGroup& getLODGroup() noexcept { return lodGroup; }

        [[nodiscard]] Material& getMaterial() noexcept { return material; }
        [[nodiscard]] const Material& getMaterial() const noexcept { return material; }

        void setCastShadows(bool enabled) noexcept { castShadows = enabled; }
        [[nodiscard]] bool getCastShadows() const noexcept { return castShadows; }

        void setFrustumCullingEnabled(bool enabled) noexcept { frustumCulling = enabled; }
        [[nodiscard]] bool isFrustumCullingEnabled() const noexcept { return frustumCulling; }

        void setVisible(bool isVisible) noexcept { visible = isVisible; }
        [[nodiscard]] bool isVisible() const noexcept { return visible; }

        void setInstanceCountHint(std::size_t count);
        std::size_t addInstance(const Mat4& model, const Vec3& tint = Vec3(1.0f, 1.0f, 1.0f), bool isVisible = true);
        bool updateInstanceTransform(std::size_t index, const Mat4& model);
        bool updateInstanceTint(std::size_t index, const Vec3& tint);
        bool setInstanceVisible(std::size_t index, bool isVisible);
        void clearInstances();

        [[nodiscard]] const std::vector<InstanceData>& getInstances() const noexcept { return instances; }
        [[nodiscard]] std::vector<InstanceData>& getInstancesMutable() noexcept { markDirty(); return instances; }
        [[nodiscard]] std::size_t getInstanceCount() const noexcept { return instances.size(); }
        [[nodiscard]] float getBaseLocalRadius() const noexcept { return baseLocalRadius; }
        [[nodiscard]] const Vec3& getBaseLocalCenter() const noexcept { return baseLocalCenter; }
        [[nodiscard]] float getInstanceMaxScale(std::size_t index) const noexcept;

        // Tracks buffer mutation version so GPU VBOs are rebuilt only when changed.
        void markDirty() noexcept { ++version; }
        [[nodiscard]] std::uint64_t getVersion() const noexcept { return version; }

        // Deterministic per-instance hash in [0,1) used for stable distance/density thinning.
        [[nodiscard]] static float stableDensityHash(std::size_t index, std::uint64_t seed) noexcept;

        // Optional per-instance last selected LOD (kept persistent for hysteresis anti-flicker).
        mutable std::vector<std::int8_t> lastLodCache;

    private:
        void refreshLocalBounds() noexcept;

        std::uint64_t id = 0;
        std::string name;
        std::string category = "props";
        LODGroup lodGroup;
        Material material;
        std::vector<InstanceData> instances;
        std::vector<float> instanceMaxScales;
        Vec3 baseLocalCenter = Vec3(0.0f, 0.0f, 0.0f);
        float baseLocalRadius = 1.0f;
        bool castShadows = true;
        bool frustumCulling = true;
        bool visible = true;
        std::uint64_t version = 1;
    };

    // -------------------------------------------------------------------------
    // Real Procedural LOD & Vegetation Mesh Builders (distinct actual geometry)
    // -------------------------------------------------------------------------
    namespace EnvironmentMeshes
    {
        // Multi-plane crossed grass clump mesh (low-poly double-sided card cluster).
        std::shared_ptr<Mesh> createGrassTuft(float width = 0.55f, float height = 0.42f, int blades = 3);

        // Simplified stylized pine canopy mesh (real reduced-polygon LOD1/LOD2 representation).
        std::shared_ptr<Mesh> createSimplifiedPineLOD(float trunkHeight = 0.55f, float height = 2.0f, float radius = 0.58f, int radialSegments = 6);

        // Crossed billboard/impostor representation for distant foliage (LOD3).
        std::shared_ptr<Mesh> createCrossBillboardLOD(float width = 1.15f, float height = 2.0f, float baseOffsetY = -0.45f);

        // Phase 9: Living-world procedural vegetation, roadside & landmark meshes.
        std::shared_ptr<Mesh> createBroadleafTreeLOD0(float height = 2.0f);
        std::shared_ptr<Mesh> createBroadleafTreeLOD1(float height = 2.0f);
        std::shared_ptr<Mesh> createDeadTreeMesh(float height = 1.9f);
        std::shared_ptr<Mesh> createFallenLogMesh(float length = 2.6f, float radius = 0.24f);
        std::shared_ptr<Mesh> createWildflowerPatchMesh(float width = 0.75f, float height = 0.44f);
        std::shared_ptr<Mesh> createGuardrailSegment(float length = 12.8f, float height = 0.85f);
        std::shared_ptr<Mesh> createWoodenFenceSegment(float length = 12.0f, float height = 1.15f);
        std::shared_ptr<Mesh> createRoadSignPost(float height = 2.8f);
        std::shared_ptr<Mesh> createUtilityPole(float height = 9.2f);
        std::shared_ptr<Mesh> createBridgeRailingSegment(float length = 12.8f, float height = 1.15f);
        std::shared_ptr<Mesh> createMountainCabinMesh();
        std::shared_ptr<Mesh> createRoadsideHouseMesh();
        std::shared_ptr<Mesh> createScenicViewpointMesh();
    }
}
