#pragma once

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Camera.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Core/Profiler.hpp"
#include "horizon/Renderer/Framebuffer.hpp"
#include "horizon/Renderer/GpuTimer.hpp"
#include "horizon/Renderer/GraphicsSettings.hpp"
#include "horizon/Renderer/Texture.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"
#include "horizon/Shader.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace horizon
{
    enum class GizmoMode
    {
        None,
        Move,
        Rotate,
        Scale
    };

    enum class GizmoSpace
    {
        Global,
        Local
    };

    enum class GizmoAxis
    {
        None = -1,
        X = 0,
        Y = 1,
        Z = 2,
        Uniform = 3
    };

    struct GizmoRenderState
    {
        std::uint64_t selectedObjectId = 0;
        std::vector<std::uint64_t> selectedObjectIds;
        GizmoMode mode = GizmoMode::Move;
        GizmoSpace space = GizmoSpace::Global;
        GizmoAxis hoveredAxis = GizmoAxis::None;
        GizmoAxis activeAxis = GizmoAxis::None;
        float gizmoScale = 1.0f;
        bool drawGizmo = false;
    };

    struct DebugLine
    {
        Vec3 start;
        Vec3 end;
        Vec3 color;
    };

    class Renderer
    {
    public:
        Renderer();
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        bool create();

        void render(
            const Camera& camera,
            const World& world,
            int width,
            int height,
            const AssetManager* assets = nullptr,
            const GizmoRenderState* gizmo = nullptr
        );

        void renderToFramebuffer(
            const Camera& camera,
            const World& world,
            Framebuffer& target,
            const AssetManager* assets = nullptr,
            const GizmoRenderState* gizmo = nullptr
        );

        void destroy();
        void setDebugLines(const std::vector<DebugLine>& lines);
        void clearDebugLines();
        void invalidateTexture(const std::string& name);
        void clearTextureCache();
        unsigned int getPreviewTextureId(const std::string& name, const AssetManager* assets);

        // Renders a single material onto a primitive inside an isolated FBO using the
        // actual Horizon PBR shader, texture cache, and hemisphere environment lighting.
        void renderMaterialPreview(
            const Material& material,
            MeshType shape,
            float yawDegrees,
            float pitchDegrees,
            Framebuffer& target,
            const AssetManager* assets = nullptr
        );

        GraphicsSettings& getGraphicsSettings() noexcept;
        const GraphicsSettings& getGraphicsSettings() const noexcept;
        const RenderStats& getLastRenderStats() const noexcept;
        unsigned int getShadowMapTexture() const noexcept;
        bool isGpuTimerSupported() const noexcept;
        const std::string& getGpuRendererName() const noexcept;

    private:
        struct MeshGPU
        {
            unsigned int VAO = 0;
            unsigned int VBO = 0;
            int vertexCount = 0;
            std::uint64_t estimatedBytes = 0;
        };

        bool createGridResources();
        bool createSkyboxResources();
        bool createGizmoResources();
        void destroyAuxResources();

        MeshGPU& getOrUploadMesh(const std::shared_ptr<Mesh>& mesh);
        unsigned int resolveTextureId(const std::string& name, const AssetManager* assets, bool isNormalMap);

        void renderShadowPass(const Camera& camera, const World& world, const Light& dirLight, Mat4& outLightSpaceMatrix, const AssetManager* assets = nullptr);
        void renderSkybox(const Mat4& view, const Mat4& projection, const Vec3& dirLightDir, bool hasDirLight, const AssetManager* assets = nullptr);
        void renderGizmoOverlay(const World& world, const Mat4& viewProjection, const GizmoRenderState& gizmo);
        void uploadFogAndEnvUniforms(Shader& shader, const World& world, const Light& dirLight, bool hasDirLight, const AssetManager* assets, bool hasEquirectEnv);

        bool initialized;

        std::unique_ptr<Shader> pbrShader;
        std::unique_ptr<Shader> pbrInstancedShader;
        std::unique_ptr<Shader> shadowShader;
        std::unique_ptr<Shader> shadowInstancedShader;
        std::unique_ptr<Shader> skyboxShader;
        std::unique_ptr<Shader> lineShader;

        struct InstanceBufferGPU
        {
            unsigned int VBO = 0;
            std::size_t capacity = 0;
            std::uint64_t uploadedVersion = 0;
            std::size_t uploadedCount = 0;
        };

        // Per-(groupId, lodIndex) instance VBO + scratch packet buffer.
        std::unordered_map<std::uint64_t, InstanceBufferGPU> instanceBuffers;
        std::vector<InstanceGpuPacket> instanceScratch[kMaxLodLevels];
        Mat4 lastLightSpaceMatrix = Mat4::identity();

        void bindInstanceAttributes(unsigned int meshVao, unsigned int instanceVbo);
        void ensureInstanceBuffer(InstanceBufferGPU& buf, const std::vector<InstanceGpuPacket>& packets);
        void destroyInstanceBuffers();

        Framebuffer shadowFbo;
        std::unique_ptr<GpuTexture> defaultWhiteTex;
        std::unique_ptr<GpuTexture> defaultNormalTex;
        std::unordered_map<std::string, std::unique_ptr<GpuTexture>> textureCache;
        std::unordered_set<std::string> warnedMissingTextures;
        std::uint64_t lastTextureCacheVersion = 0;
        bool warnedPointLightCap = false;
        std::unordered_map<int, std::shared_ptr<Mesh>> previewMeshes;

        unsigned int gridVAO = 0, gridVBO = 0;
        int gridVertexCount = 0;
        unsigned int axesVAO = 0, axesVBO = 0;
        int axesVertexCount = 0;
        unsigned int skyVAO = 0, skyVBO = 0;
        unsigned int dynLineVAO = 0, dynLineVBO = 0;
        std::size_t dynLineCapacity = 0;

        GraphicsSettings settings;
        RenderStats lastStats;
        GpuTimerRing gpuTimers;
        std::string gpuRendererName;
        bool shadowPassActiveThisFrame = false;

        std::vector<DebugLine> debugLines;
        std::map<
            std::weak_ptr<Mesh>,
            MeshGPU,
            std::owner_less<std::weak_ptr<Mesh>>
        > meshCache;
    };
}
