#include "horizon/VFX/VehicleVfxRenderer.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <cstddef>
#include <string>

namespace horizon
{
    VehicleVfxRenderer::~VehicleVfxRenderer()
    {
        destroy();
    }

    bool VehicleVfxRenderer::create(std::size_t maxParticles, std::size_t maxSkidSegments)
    {
        destroy();
        particleCapacity = std::clamp<std::size_t>(maxParticles, 64, 8192);
        skidVertexCapacity = std::clamp<std::size_t>(maxSkidSegments, 64, 16384) * 6u;

        // Skid mark ribbon shader (procedural feathered tyre-tread grooves + fog matching).
        const std::string skidVert = R"(
            #version 330 core
            layout (location = 0) in vec3 aPos;
            layout (location = 1) in vec4 aColor;
            layout (location = 2) in float aEdgeU;

            uniform mat4 uViewProjection;

            out vec3 vWorldPos;
            out vec4 vColor;
            out float vEdgeU;

            void main()
            {
                vWorldPos = aPos;
                vColor = aColor;
                vEdgeU = aEdgeU;
                gl_Position = uViewProjection * vec4(aPos, 1.0);
            }
        )";

        const std::string skidFrag = R"(
            #version 330 core
            in vec3 vWorldPos;
            in vec4 vColor;
            in float vEdgeU;

            uniform vec3 uViewPos;
            uniform int uFogMode;
            uniform vec3 uFogColor;
            uniform float uFogDensity;
            uniform float uFogStart;
            uniform float uFogEnd;
            uniform float uFogHeightBase;
            uniform float uFogHeightFalloff;

            out vec4 FragColor;

            void main()
            {
                float ab = abs(vEdgeU);
                // Soft outer edge feather + subtle dual tyre shoulder tread profile.
                float edgeFade = 1.0 - smoothstep(0.62, 1.0, ab);
                float tread = 0.72 + 0.28 * smoothstep(0.08, 0.35, ab) * (1.0 - smoothstep(0.75, 0.95, ab));
                float groove = 1.0 - 0.30 * exp(-pow((ab - 0.36) * 16.0, 2.0));
                float alpha = vColor.a * edgeFade * tread * groove;
                if (alpha <= 0.004) discard;

                vec3 col = vColor.rgb;
                if (uFogMode != 0)
                {
                    float dist = length(uViewPos - vWorldPos);
                    float hAtten = (uFogHeightFalloff > 1e-5)
                        ? exp(-max(0.0, vWorldPos.y - uFogHeightBase) * uFogHeightFalloff)
                        : 1.0;
                    float ff = 0.0;
                    if (uFogMode == 1) ff = clamp((dist - uFogStart) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0) * hAtten;
                    else if (uFogMode == 2) ff = 1.0 - exp(-(dist * uFogDensity * hAtten));
                    else { float d = dist * uFogDensity * hAtten; ff = 1.0 - exp(-(d * d)); }
                    col = mix(col, uFogColor, clamp(ff, 0.0, 1.0));
                }
                FragColor = vec4(col, alpha);
            }
        )";

        // Instanced soft billboard particle shader (organic procedural fBM smoke — zero square sprites!).
        const std::string partVert = R"(
            #version 330 core
            layout (location = 0) in vec2 aCorner;      // -0.5..+0.5
            layout (location = 1) in vec3 aInstPos;
            layout (location = 2) in float aInstSize;
            layout (location = 3) in vec4 aInstColor;
            layout (location = 4) in float aInstRot;
            layout (location = 5) in float aInstKind;

            uniform mat4 uViewProjection;
            uniform vec3 uCamRight;
            uniform vec3 uCamUp;

            out vec2 vUV;
            out vec3 vWorldPos;
            out vec4 vColor;
            out float vKind;

            void main()
            {
                float c = cos(aInstRot);
                float s = sin(aInstRot);
                vec2 rot = vec2(aCorner.x * c - aCorner.y * s, aCorner.x * s + aCorner.y * c);
                vec3 wp = aInstPos + (uCamRight * rot.x + uCamUp * rot.y) * aInstSize;
                vUV = aCorner * 2.0; // -1..+1
                vWorldPos = wp;
                vColor = aInstColor;
                vKind = aInstKind;
                gl_Position = uViewProjection * vec4(wp, 1.0);
            }
        )";

        const std::string partFrag = R"(
            #version 330 core
            in vec2 vUV;
            in vec3 vWorldPos;
            in vec4 vColor;
            in float vKind;

            uniform vec3 uViewPos;
            uniform int uFogMode;
            uniform vec3 uFogColor;
            uniform float uFogDensity;
            uniform float uFogStart;
            uniform float uFogEnd;
            uniform float uFogHeightBase;
            uniform float uFogHeightFalloff;

            out vec4 FragColor;

            float hash21(vec2 p)
            {
                p = fract(p * vec2(123.34, 456.21));
                p += dot(p, p + 45.32);
                return fract(p.x * p.y);
            }

            float vnoise(vec2 p)
            {
                vec2 i = floor(p);
                vec2 f = fract(p);
                f = f * f * (3.0 - 2.0 * f);
                float a = hash21(i);
                float b = hash21(i + vec2(1.0, 0.0));
                float c = hash21(i + vec2(0.0, 1.0));
                float d = hash21(i + vec2(1.0, 1.0));
                return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
            }

            void main()
            {
                float r2 = dot(vUV, vUV);
                if (r2 > 1.0) discard;
                float r = sqrt(r2);

                int k = int(vKind + 0.5);
                float alpha = 0.0;
                vec3 col = vColor.rgb;

                if (k == 2 || k == 4)
                {
                    // GravelChip (2) / GrassDebris (4): crisp angular pebble or blade silhouette.
                    float ang = atan(vUV.y, vUV.x);
                    float edge = (k == 4) ? (0.45 + 0.40 * abs(cos(ang * 2.0))) : (0.72 + 0.16 * sin(ang * 3.0));
                    alpha = vColor.a * (1.0 - smoothstep(edge - 0.15, edge, r));
                }
                else
                {
                    // Soft organic multi-lobe smoke / dust / spray / exhaust puff (never a hard disc or square!).
                    float n1 = vnoise(vUV * 2.15 + vec2(3.7, 1.9));
                    float n2 = vnoise(vUV * 4.40 - vec2(1.2, 5.1));
                    float fbm = n1 * 0.65 + n2 * 0.35;
                    float radial = pow(max(0.0, 1.0 - r), 1.65);
                    float wispy = smoothstep(0.06, 0.72, radial * (0.62 + 0.68 * fbm));
                    alpha = vColor.a * wispy;
                    // Subtle self-shading from bottom to top for billowy depth.
                    col *= (0.86 + 0.18 * (vUV.y * 0.5 + 0.5) + 0.08 * fbm);
                }

                if (alpha <= 0.004) discard;

                if (uFogMode != 0)
                {
                    float dist = length(uViewPos - vWorldPos);
                    float hAtten = (uFogHeightFalloff > 1e-5)
                        ? exp(-max(0.0, vWorldPos.y - uFogHeightBase) * uFogHeightFalloff)
                        : 1.0;
                    float ff = 0.0;
                    if (uFogMode == 1) ff = clamp((dist - uFogStart) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0) * hAtten;
                    else if (uFogMode == 2) ff = 1.0 - exp(-(dist * uFogDensity * hAtten));
                    else { float d = dist * uFogDensity * hAtten; ff = 1.0 - exp(-(d * d)); }
                    col = mix(col, uFogColor, clamp(ff, 0.0, 1.0));
                }
                FragColor = vec4(clamp(col, 0.0, 1.0), alpha);
            }
        )";

        skidShader = std::make_unique<Shader>();
        particleShader = std::make_unique<Shader>();
        if (!skidShader->create(skidVert, skidFrag) || !particleShader->create(partVert, partFrag))
        {
            destroy();
            return false;
        }

        // Pre-allocate dynamic skid ribbon VBO.
        glGenVertexArrays(1, &skidVAO);
        glGenBuffers(1, &skidVBO);
        glBindVertexArray(skidVAO);
        glBindBuffer(GL_ARRAY_BUFFER, skidVBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(skidVertexCapacity * sizeof(SkidGpuVertex)), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(SkidGpuVertex), reinterpret_cast<void*>(offsetof(SkidGpuVertex, posX)));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(SkidGpuVertex), reinterpret_cast<void*>(offsetof(SkidGpuVertex, r)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(SkidGpuVertex), reinterpret_cast<void*>(offsetof(SkidGpuVertex, edgeU)));
        glEnableVertexAttribArray(2);

        // Pre-allocate unit quad + dynamic instanced particle buffer.
        static constexpr float kQuad[12] = {
            -0.5f, -0.5f,  0.5f, -0.5f,  0.5f,  0.5f,
            -0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f
        };
        glGenVertexArrays(1, &particleVAO);
        glGenBuffers(1, &particleQuadVBO);
        glGenBuffers(1, &particleInstanceVBO);

        glBindVertexArray(particleVAO);
        glBindBuffer(GL_ARRAY_BUFFER, particleQuadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);

        glBindBuffer(GL_ARRAY_BUFFER, particleInstanceVBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(particleCapacity * sizeof(ParticleGpuInstance)), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleGpuInstance), reinterpret_cast<void*>(offsetof(ParticleGpuInstance, posX)));
        glEnableVertexAttribArray(1);
        glVertexAttribDivisor(1, 1);
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleGpuInstance), reinterpret_cast<void*>(offsetof(ParticleGpuInstance, size)));
        glEnableVertexAttribArray(2);
        glVertexAttribDivisor(2, 1);
        glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleGpuInstance), reinterpret_cast<void*>(offsetof(ParticleGpuInstance, r)));
        glEnableVertexAttribArray(3);
        glVertexAttribDivisor(3, 1);
        glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleGpuInstance), reinterpret_cast<void*>(offsetof(ParticleGpuInstance, rotation)));
        glEnableVertexAttribArray(4);
        glVertexAttribDivisor(4, 1);
        glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleGpuInstance), reinterpret_cast<void*>(offsetof(ParticleGpuInstance, kind)));
        glEnableVertexAttribArray(5);
        glVertexAttribDivisor(5, 1);

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        initialized = true;
        return true;
    }

    void VehicleVfxRenderer::destroy()
    {
        if (particleInstanceVBO) { glDeleteBuffers(1, &particleInstanceVBO); particleInstanceVBO = 0; }
        if (particleQuadVBO) { glDeleteBuffers(1, &particleQuadVBO); particleQuadVBO = 0; }
        if (particleVAO) { glDeleteVertexArrays(1, &particleVAO); particleVAO = 0; }
        if (skidVBO) { glDeleteBuffers(1, &skidVBO); skidVBO = 0; }
        if (skidVAO) { glDeleteVertexArrays(1, &skidVAO); skidVAO = 0; }
        skidShader.reset();
        particleShader.reset();
        initialized = false;
    }

    void VehicleVfxRenderer::render(
        const Camera& camera,
        VehicleVFXSystem& vfx,
        const FogSettings& fog,
        int viewportWidth,
        int viewportHeight,
        float nearPlane,
        float farPlane
    )
    {
        auto& diag = vfx.getDiagnosticsMutable();
        diag.drawCalls = 0;
        diag.particleDrawCalls = 0;
        diag.skidDrawCalls = 0;
        if (!initialized || viewportWidth <= 0 || viewportHeight <= 0) return;

        Mat4 view{};
        const float* vpPtr = camera.getViewMatrix();
        for (std::size_t i = 0; i < 16; ++i) view[i] = vpPtr[i];
        const float aspect = static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight);
        const Mat4 proj = Mat4::perspective(toRadians(camera.getZoom()), aspect, nearPlane, farPlane);
        const Mat4 viewProj = Mat4::multiply(proj, view);

        const float* cp = camera.getPosition();
        const Vec3 camPos(cp[0], cp[1], cp[2]);
        // Extract camera right & up basis vectors directly from column-major view matrix.
        const Vec3 camRight(view[0], view[4], view[8]);
        const Vec3 camUp(view[1], view[5], view[9]);

        Frustum frustum;
        frustum.extractFromViewProjection(viewProj);
        vfx.buildGpuBuffers(camPos, &frustum);

        const auto& skidVerts = vfx.getSkidVertices();
        const auto& partInsts = vfx.getParticleInstances();
        if (skidVerts.empty() && partInsts.empty()) return;

        auto uploadFog = [&](Shader& sh) {
            sh.setVec3("uViewPos", camPos.x, camPos.y, camPos.z);
            sh.setInt("uFogMode", static_cast<int>(fog.mode));
            sh.setVec3("uFogColor", fog.color[0], fog.color[1], fog.color[2]);
            sh.setFloat("uFogDensity", fog.density);
            sh.setFloat("uFogStart", fog.start);
            sh.setFloat("uFogEnd", fog.end);
            sh.setFloat("uFogHeightBase", fog.heightBase);
            sh.setFloat("uFogHeightFalloff", fog.heightFalloff);
        };

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        // Pass 1: ALL skid marks in ONE batched draw call (with polygon offset to prevent Z-fighting).
        if (!skidVerts.empty() && skidShader && skidVAO && skidVBO)
        {
            const std::size_t drawVerts = std::min(skidVerts.size(), skidVertexCapacity);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-2.0f, -2.0f);
            skidShader->use();
            skidShader->setMat4("uViewProjection", viewProj.data());
            uploadFog(*skidShader);
            glBindVertexArray(skidVAO);
            glBindBuffer(GL_ARRAY_BUFFER, skidVBO);
            glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(drawVerts * sizeof(SkidGpuVertex)), skidVerts.data());
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(drawVerts));
            glDisable(GL_POLYGON_OFFSET_FILL);
            diag.skidDrawCalls = 1;
            ++diag.drawCalls;
        }

        // Pass 2: ALL soft billboard particles in ONE instanced draw call.
        if (!partInsts.empty() && particleShader && particleVAO && particleInstanceVBO)
        {
            const std::size_t drawCount = std::min(partInsts.size(), particleCapacity);
            particleShader->use();
            particleShader->setMat4("uViewProjection", viewProj.data());
            particleShader->setVec3("uCamRight", camRight.x, camRight.y, camRight.z);
            particleShader->setVec3("uCamUp", camUp.x, camUp.y, camUp.z);
            uploadFog(*particleShader);
            glBindVertexArray(particleVAO);
            glBindBuffer(GL_ARRAY_BUFFER, particleInstanceVBO);
            glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(drawCount * sizeof(ParticleGpuInstance)), partInsts.data());
            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(drawCount));
            diag.particleDrawCalls = 1;
            ++diag.drawCalls;
        }

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
}
