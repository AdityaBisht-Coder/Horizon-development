/**
 * @file VehicleVfxRenderer.hpp
 * @brief OpenGL 3.3 renderer for VehicleVFX particles and skid ribbons.
 */
#pragma once

#include "horizon/Camera.hpp"
#include "horizon/Renderer/EnvironmentSystems.hpp"
#include "horizon/Shader.hpp"
#include "horizon/VFX/VehicleVFX.hpp"

#include <cstddef>
#include <memory>

namespace horizon
{
    // Lightweight OpenGL 3.3 Core renderer for VehicleVFXSystem.
    // Renders ALL skid marks in 1 batched draw call and ALL particles in 1 instanced draw call.
    // Zero external textures required (uses procedural feathered rubber-tread & soft fBM puff shaders).
    /// @brief Public class VehicleVfxRenderer declared in VehicleVfxRenderer.hpp.
    class VehicleVfxRenderer
    {
    public:
        VehicleVfxRenderer() = default;
        ~VehicleVfxRenderer();

        VehicleVfxRenderer(const VehicleVfxRenderer&) = delete;
        VehicleVfxRenderer& operator=(const VehicleVfxRenderer&) = delete;

        bool create(std::size_t maxParticles = 1024, std::size_t maxSkidSegments = 2048);
        void destroy();

        [[nodiscard]] bool isInitialized() const noexcept { return initialized; }

        // Composites skid marks and soft billboard particles onto the currently bound framebuffer.
        // Uses existing scene depth buffer for proper occlusion (depth test ON, depth write OFF).
        void render(
            const Camera& camera,
            VehicleVFXSystem& vfx,
            const FogSettings& fog,
            int viewportWidth,
            int viewportHeight,
            float nearPlane = 0.15f,
            float farPlane = 1200.0f
        );

    private:
        bool initialized = false;
        std::size_t particleCapacity = 0;
        std::size_t skidVertexCapacity = 0;

        std::unique_ptr<Shader> skidShader;
        std::unique_ptr<Shader> particleShader;

        unsigned int skidVAO = 0;
        unsigned int skidVBO = 0;

        unsigned int particleVAO = 0;
        unsigned int particleQuadVBO = 0;
        unsigned int particleInstanceVBO = 0;
    };
}
