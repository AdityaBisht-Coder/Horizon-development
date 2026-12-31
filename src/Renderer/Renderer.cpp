#include "horizon/Renderer.hpp"
#include "horizon/Core/Version.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <string>
#include <tuple>
#include <unordered_set>
#include <vector>

namespace horizon
{
    namespace
    {
        constexpr int kMaxPointLights = 8;

        struct PointLightGPU
        {
            Vec3 position;
            Vec3 color;
            float intensity = 0.0f;
            float range = 1.0f;
            Vec3 direction = Vec3(0.0f, 0.0f, -1.0f);
            float innerCos = -2.0f; // < -1.0 disables spot cone attenuation
            float outerCos = -2.0f;
        };

        struct LineVertex
        {
            float x, y, z;
            float r, g, b;
        };

        Mat4 invertMat4(const Mat4& src) noexcept
        {
            const float* m = src.m.data();
            float inv[16];
            inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
            inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
            inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
            inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
            inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
            inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
            inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
            inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
            inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
            inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
            inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
            inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
            inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
            inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
            inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
            inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];

            const float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
            if (std::fabs(det) < 1e-10f) return Mat4::identity();
            const float invDet = 1.0f / det;
            Mat4 out{};
            for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * invDet;
            return out;
        }

        void appendBoxLines(std::vector<LineVertex>& out, const AABB& b, float r, float g, float bl)
        {
            const Vec3 c[8] = {
                { b.min.x, b.min.y, b.min.z }, { b.max.x, b.min.y, b.min.z },
                { b.max.x, b.max.y, b.min.z }, { b.min.x, b.max.y, b.min.z },
                { b.min.x, b.min.y, b.max.z }, { b.max.x, b.min.y, b.max.z },
                { b.max.x, b.max.y, b.max.z }, { b.min.x, b.max.y, b.max.z }
            };
            const int edges[12][2] = {
                {0,1},{1,2},{2,3},{3,0},
                {4,5},{5,6},{6,7},{7,4},
                {0,4},{1,5},{2,6},{3,7}
            };
            for (const auto& e : edges)
            {
                out.push_back(LineVertex{ c[e[0]].x, c[e[0]].y, c[e[0]].z, r, g, bl });
                out.push_back(LineVertex{ c[e[1]].x, c[e[1]].y, c[e[1]].z, r, g, bl });
            }
        }
    }

    Renderer::Renderer()
        : initialized(false)
    {
    }

    Renderer::~Renderer()
    {
        destroy();
    }

    bool Renderer::createGridResources()
    {
        std::vector<LineVertex> gridVerts;
        constexpr int halfExtent = 20;
        for (int i = -halfExtent; i <= halfExtent; ++i)
        {
            const float f = static_cast<float>(i);
            const bool major = (i % 4 == 0);
            const float r = major ? 0.28f : 0.16f;
            const float g = major ? 0.28f : 0.16f;
            const float b = major ? 0.31f : 0.18f;
            gridVerts.push_back(LineVertex{ f, 0.0f, -static_cast<float>(halfExtent), r, g, b });
            gridVerts.push_back(LineVertex{ f, 0.0f,  static_cast<float>(halfExtent), r, g, b });
            gridVerts.push_back(LineVertex{ -static_cast<float>(halfExtent), 0.0f, f, r, g, b });
            gridVerts.push_back(LineVertex{  static_cast<float>(halfExtent), 0.0f, f, r, g, b });
        }

        glGenVertexArrays(1, &gridVAO);
        glGenBuffers(1, &gridVBO);
        glBindVertexArray(gridVAO);
        glBindBuffer(GL_ARRAY_BUFFER, gridVBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(gridVerts.size() * sizeof(LineVertex)), gridVerts.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void*>(0));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        gridVertexCount = static_cast<int>(gridVerts.size());

        const LineVertex axesVerts[] = {
            { 0.0f, 0.02f, 0.0f, 0.88f, 0.30f, 0.26f }, { 3.5f, 0.02f, 0.0f, 0.88f, 0.30f, 0.26f },
            { 0.0f, 0.02f, 0.0f, 0.36f, 0.78f, 0.38f }, { 0.0f, 3.52f, 0.0f, 0.36f, 0.78f, 0.38f },
            { 0.0f, 0.02f, 0.0f, 0.32f, 0.58f, 0.90f }, { 0.0f, 0.02f, 3.5f, 0.32f, 0.58f, 0.90f }
        };
        glGenVertexArrays(1, &axesVAO);
        glGenBuffers(1, &axesVBO);
        glBindVertexArray(axesVAO);
        glBindBuffer(GL_ARRAY_BUFFER, axesVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(axesVerts), axesVerts, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void*>(0));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        axesVertexCount = 6;

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        return true;
    }

    bool Renderer::createSkyboxResources()
    {
        const float quad[] = {
            -1.0f, -1.0f,  1.0f, -1.0f,  1.0f,  1.0f,
             1.0f,  1.0f, -1.0f,  1.0f, -1.0f, -1.0f
        };
        glGenVertexArrays(1, &skyVAO);
        glGenBuffers(1, &skyVBO);
        glBindVertexArray(skyVAO);
        glBindBuffer(GL_ARRAY_BUFFER, skyVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
        return true;
    }

    bool Renderer::createGizmoResources()
    {
        dynLineCapacity = 4096;
        glGenVertexArrays(1, &dynLineVAO);
        glGenBuffers(1, &dynLineVBO);
        glBindVertexArray(dynLineVAO);
        glBindBuffer(GL_ARRAY_BUFFER, dynLineVBO);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(dynLineCapacity * sizeof(LineVertex)), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void*>(0));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void*>(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
        return true;
    }

    void Renderer::destroyAuxResources()
    {
        if (gridVBO) { glDeleteBuffers(1, &gridVBO); gridVBO = 0; }
        if (gridVAO) { glDeleteVertexArrays(1, &gridVAO); gridVAO = 0; }
        if (axesVBO) { glDeleteBuffers(1, &axesVBO); axesVBO = 0; }
        if (axesVAO) { glDeleteVertexArrays(1, &axesVAO); axesVAO = 0; }
        if (skyVBO) { glDeleteBuffers(1, &skyVBO); skyVBO = 0; }
        if (skyVAO) { glDeleteVertexArrays(1, &skyVAO); skyVAO = 0; }
        if (dynLineVBO) { glDeleteBuffers(1, &dynLineVBO); dynLineVBO = 0; }
        if (dynLineVAO) { glDeleteVertexArrays(1, &dynLineVAO); dynLineVAO = 0; }
    }

    bool Renderer::create()
    {
        if (initialized) return true;

        const std::string pbrVert = R"(
            #version 330 core
            layout (location = 0) in vec3 aPosition;
            layout (location = 1) in vec3 aNormal;
            layout (location = 2) in vec2 aTexCoord;

            uniform mat4 uModel;
            uniform mat4 uViewProjection;
            uniform mat3 uNormalMatrix;
            uniform mat4 uLightSpaceMatrix;
            uniform float uShadowNormalBias;
            uniform vec2 uUVScale;
            uniform vec2 uUVOffset;

            out vec3 vWorldPos;
            out vec3 vNormal;
            out vec2 vUV;
            out vec4 vLightSpacePos;
            out vec3 vInstTint;

            void main()
            {
                vec4 worldPos = uModel * vec4(aPosition, 1.0);
                vec3 n = normalize(uNormalMatrix * aNormal);
                vWorldPos = worldPos.xyz;
                vNormal = n;
                vUV = aTexCoord * uUVScale + uUVOffset;
                vLightSpacePos = uLightSpaceMatrix * vec4(worldPos.xyz + n * uShadowNormalBias, 1.0);
                vInstTint = vec3(1.0);
                gl_Position = uViewProjection * worldPos;
            }
        )";

        const std::string pbrInstancedVert = R"(
            #version 330 core
            layout (location = 0) in vec3 aPosition;
            layout (location = 1) in vec3 aNormal;
            layout (location = 2) in vec2 aTexCoord;
            layout (location = 3) in vec4 aInstCol0;
            layout (location = 4) in vec4 aInstCol1;
            layout (location = 5) in vec4 aInstCol2;
            layout (location = 6) in vec4 aInstCol3;
            layout (location = 7) in vec3 aInstTint;

            uniform mat4 uViewProjection;
            uniform mat4 uLightSpaceMatrix;
            uniform float uShadowNormalBias;
            uniform vec2 uUVScale;
            uniform vec2 uUVOffset;

            out vec3 vWorldPos;
            out vec3 vNormal;
            out vec2 vUV;
            out vec4 vLightSpacePos;
            out vec3 vInstTint;

            void main()
            {
                mat4 model = mat4(aInstCol0, aInstCol1, aInstCol2, aInstCol3);
                vec4 worldPos = model * vec4(aPosition, 1.0);
                mat3 normalMat = transpose(inverse(mat3(model)));
                vec3 n = normalize(normalMat * aNormal);
                vWorldPos = worldPos.xyz;
                vNormal = n;
                vUV = aTexCoord * uUVScale + uUVOffset;
                vLightSpacePos = uLightSpaceMatrix * vec4(worldPos.xyz + n * uShadowNormalBias, 1.0);
                vInstTint = aInstTint;
                gl_Position = uViewProjection * worldPos;
            }
        )";

        const std::string pbrFrag = R"(
            #version 330 core
            #define MAX_POINT_LIGHTS 8
            const float PI = 3.14159265359;

            struct PointLight {
                vec3 position;
                vec3 color;
                float intensity;
                float range;
                vec3 direction;
                float innerCos;
                float outerCos;
            };

            in vec3 vWorldPos;
            in vec3 vNormal;
            in vec2 vUV;
            in vec4 vLightSpacePos;
            in vec3 vInstTint;

            uniform vec3 uViewPos;
            uniform vec3 uBaseColor;
            uniform float uMetallic;
            uniform float uRoughness;
            uniform float uAO;
            uniform vec3 uEmissiveColor;
            uniform float uEmissiveIntensity;
            uniform float uAlpha;
            uniform int uAlphaMode; // 0=Opaque, 1=Mask, 2=Blend
            uniform float uAlphaCutoff;
            uniform float uOcclusionStrength;

            uniform int uUnlit;
            uniform int uEnableLighting;
            uniform int uEnablePBR;
            uniform int uEnableShadows;
            uniform int uEnableBloom;
            uniform float uBloomStrength;
            uniform float uExposure;

            uniform sampler2D uAlbedoMap;
            uniform sampler2D uNormalMap;
            uniform sampler2D uMetallicMap;
            uniform sampler2D uRoughnessMap;
            uniform sampler2D uShadowMap;
            uniform sampler2D uEmissiveMap;
            uniform sampler2D uOcclusionMap;
            uniform sampler2D uEquirectMap;
            uniform int uHasNormalMap;
            uniform int uHasEmissiveMap;
            uniform int uHasOcclusionMap;
            uniform int uHasEquirectSky;
            uniform float uSkyboxIntensity;
            uniform float uShadowBiasScale;

            uniform int uFogMode; // 0=None, 1=Linear, 2=Exp, 3=Exp2
            uniform float uWaterTime;
            uniform int uIsWater;
            uniform vec3 uFogColor;
            uniform float uFogDensity;
            uniform float uFogStart;
            uniform float uFogEnd;
            uniform float uFogHeightBase;
            uniform float uFogHeightFalloff;

            uniform vec3 uSceneAmbientColor;
            uniform float uSceneAmbientIntensity;
            uniform vec3 uSkyZenith;
            uniform vec3 uSkyGround;

            uniform int uHasDirLight;
            uniform vec3 uDirLightDirection;
            uniform vec3 uDirLightColor;
            uniform float uDirLightIntensity;

            uniform int uPointLightCount;
            uniform PointLight uPointLights[MAX_POINT_LIGHTS];

            out vec4 FragColor;

            vec3 perturbNormal(vec3 N, vec3 worldPos, vec2 uv)
            {
                vec3 mapN = texture(uNormalMap, uv).xyz * 2.0 - 1.0;
                vec3 Q1 = dFdx(worldPos);
                vec3 Q2 = dFdy(worldPos);
                vec2 st1 = dFdx(uv);
                vec2 st2 = dFdy(uv);
                vec3 rawT = Q1 * st2.t - Q2 * st1.t;
                float tLen2 = dot(rawT, rawT);
                if (tLen2 < 1e-10 || isnan(tLen2)) return N;
                vec3 T = rawT * inversesqrt(tLen2);
                vec3 rawB = cross(N, T);
                float bLen2 = dot(rawB, rawB);
                if (bLen2 < 1e-10 || isnan(bLen2)) return N;
                vec3 B = -rawB * inversesqrt(bLen2);
                return normalize(mat3(T, B, N) * mapN);
            }

            float distributionGGX(vec3 N, vec3 H, float roughness)
            {
                float a = roughness * roughness;
                float a2 = a * a;
                float NdotH = max(dot(N, H), 0.0);
                float denom = (NdotH * NdotH * (a2 - 1.0) + 1.0);
                return a2 / max(PI * denom * denom, 0.0001);
            }

            float geometrySchlickGGX(float NdotV, float roughness)
            {
                float r = roughness + 1.0;
                float k = (r * r) / 8.0;
                return NdotV / max(NdotV * (1.0 - k) + k, 0.0001);
            }

            float geometrySmith(vec3 N, vec3 V, vec3 L, float roughness)
            {
                return geometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
                       geometrySchlickGGX(max(dot(N, L), 0.0), roughness);
            }

            vec3 fresnelSchlick(float cosTheta, vec3 F0)
            {
                return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
            }

            float computeShadow(vec3 N, vec3 L)
            {
                if (uEnableShadows == 0) return 0.0;
                vec3 proj = vLightSpacePos.xyz / max(vLightSpacePos.w, 0.0001);
                proj = proj * 0.5 + 0.5;
                if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0)
                    return 0.0;

                float bias = max(0.0032 * (1.0 - dot(N, L)), 0.0006) * max(uShadowBiasScale, 0.05);
                float shadow = 0.0;
                vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));
                for (int x = -1; x <= 1; ++x)
                {
                    for (int y = -1; y <= 1; ++y)
                    {
                        float pcfDepth = texture(uShadowMap, proj.xy + vec2(x, y) * texelSize).r;
                        shadow += (proj.z - bias > pcfDepth) ? 1.0 : 0.0;
                    }
                }
                return shadow / 9.0;
            }

            vec3 evalPBR(vec3 L, vec3 V, vec3 N, vec3 albedo, float metallic, float roughness, vec3 F0, vec3 radiance)
            {
                vec3 H = normalize(V + L);
                float NDF = distributionGGX(N, H, roughness);
                float G = geometrySmith(N, V, L, roughness);
                vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

                vec3 numerator = NDF * G * F;
                float denom = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;
                vec3 specular = numerator / denom;

                vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
                float NdotL = max(dot(N, L), 0.0);
                return (kD * albedo / PI + specular) * radiance * NdotL;
            }

            vec3 acesTonemap(vec3 x)
            {
                const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
                return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
            }

            void main()
            {
                vec4 albedoSample = texture(uAlbedoMap, vUV);
                float effectiveAlpha = uAlpha * albedoSample.a;
                if (uAlphaMode == 1 && effectiveAlpha < uAlphaCutoff)
                {
                    discard;
                }
                vec3 albedo = uBaseColor * vInstTint * albedoSample.rgb;
                vec3 emissiveTex = (uHasEmissiveMap != 0) ? texture(uEmissiveMap, vUV).rgb : vec3(1.0);
                float outAlpha = (uAlphaMode == 2 || uAlpha < 0.99) ? effectiveAlpha : 1.0;

                if (uEnableLighting == 0 || uUnlit != 0)
                {
                    vec3 unlitCol = albedo + uEmissiveColor * emissiveTex * uEmissiveIntensity;
                    FragColor = vec4(clamp(unlitCol, 0.0, 1.0), outAlpha);
                    return;
                }

                vec3 N = normalize(vNormal);
                if (uIsWater != 0)
                {
                    float w1 = sin(vWorldPos.x * 0.24 + uWaterTime * 1.35 + vWorldPos.z * 0.14);
                    float w2 = cos(vWorldPos.x * 0.17 - uWaterTime * 1.05 - vWorldPos.z * 0.29);
                    N = normalize(vec3((w1 + w2) * 0.045, 1.0, (w1 - w2) * 0.045));
                }
                if (!gl_FrontFacing) N = -N;
                if (uHasNormalMap != 0)
                {
                    N = perturbNormal(N, vWorldPos, vUV);
                }
                vec3 V = normalize(uViewPos - vWorldPos);

                float metallic = clamp(uMetallic * texture(uMetallicMap, vUV).r, 0.0, 1.0);
                float roughness = clamp(uRoughness * texture(uRoughnessMap, vUV).r, 0.05, 1.0);
                float aoFactor = uAO;
                if (uHasOcclusionMap != 0)
                {
                    aoFactor *= mix(1.0, texture(uOcclusionMap, vUV).r, clamp(uOcclusionStrength, 0.0, 1.0));
                }
                vec3 albedoLinear = pow(max(albedo, vec3(0.0)), vec3(2.2));
                vec3 F0 = mix(vec3(0.04), albedoLinear, metallic);

                // Environment hemisphere irradiance + optional equirectangular sky reflection.
                float hemi = N.y * 0.5 + 0.5;
                vec3 envColor = mix(uSkyGround, uSkyZenith, hemi);
                vec3 ambient = (envColor * 0.45 + uSceneAmbientColor * uSceneAmbientIntensity) * albedoLinear * aoFactor;
                if (uHasEquirectSky != 0)
                {
                    vec3 R = reflect(-V, N);
                    vec2 envUV = vec2(atan(R.z, R.x) / (2.0 * PI) + 0.5, 1.0 - acos(clamp(R.y, -1.0, 1.0)) / PI);
                    vec3 envSample = pow(max(texture(uEquirectMap, envUV).rgb, vec3(0.0)), vec3(2.2)) * uSkyboxIntensity;
                    float smoothFactor = pow(max(1.0 - roughness, 0.0), 3.0);
                    float fresnel = mix(0.04, 1.0, pow(clamp(1.0 - max(dot(N, V), 0.0), 0.0, 1.0), 5.0));
                    float reflWeight = smoothFactor * mix(fresnel * 0.45, 0.45, metallic);
                    ambient += envSample * reflWeight * mix(vec3(1.0), albedoLinear, metallic) * aoFactor;
                }
                vec3 Lo = vec3(0.0);

                if (uHasDirLight != 0)
                {
                    vec3 L = normalize(-uDirLightDirection);
                    float shadow = computeShadow(N, L);
                    vec3 radiance = uDirLightColor * uDirLightIntensity * 2.2;
                    if (uEnablePBR != 0)
                        Lo += (1.0 - shadow * 0.78) * evalPBR(L, V, N, albedoLinear, metallic, roughness, F0, radiance);
                    else
                    {
                        float diff = max(dot(N, L), 0.0);
                        Lo += (1.0 - shadow * 0.78) * diff * albedoLinear * uDirLightColor * uDirLightIntensity;
                    }
                }

                for (int i = 0; i < MAX_POINT_LIGHTS; ++i)
                {
                    if (i >= uPointLightCount) break;
                    vec3 toLight = uPointLights[i].position - vWorldPos;
                    float dist = length(toLight);
                    float range = max(uPointLights[i].range, 0.001);
                    if (dist >= range) continue;

                    vec3 L = toLight / max(dist, 0.0001);
                    float att = clamp(1.0 - dist / range, 0.0, 1.0);
                    att *= att;
                    if (uPointLights[i].outerCos > -1.5)
                    {
                        float theta = dot(-L, normalize(uPointLights[i].direction));
                        float eps = max(uPointLights[i].innerCos - uPointLights[i].outerCos, 0.0001);
                        att *= clamp((theta - uPointLights[i].outerCos) / eps, 0.0, 1.0);
                    }
                    if (att <= 0.0001) continue;
                    vec3 radiance = uPointLights[i].color * uPointLights[i].intensity * att * 2.4;
                    if (uEnablePBR != 0)
                        Lo += evalPBR(L, V, N, albedoLinear, metallic, roughness, F0, radiance);
                    else
                    {
                        float diff = max(dot(N, L), 0.0);
                        Lo += diff * albedoLinear * radiance * 0.45;
                    }
                }

                vec3 emissive = uEmissiveColor * emissiveTex * uEmissiveIntensity;
                if (uIsWater != 0)
                {
                    float fres = pow(1.0 - max(dot(N, V), 0.0), 4.0);
                    vec3 skyRefl = mix(vec3(0.18, 0.42, 0.56), uFogColor * 1.15, clamp(fres, 0.12, 0.88));
                    Lo = mix(Lo, skyRefl, fres * 0.62);
                    outAlpha = clamp(outAlpha + fres * 0.20, 0.45, 0.96);
                }
                vec3 hdr = (ambient + Lo) * uExposure + emissive;
                if (uEnableBloom != 0)
                {
                    float lum = dot(hdr, vec3(0.2126, 0.7152, 0.0722));
                    float bloomAmt = max(0.0, lum - 0.85) * uBloomStrength;
                    hdr += hdr * bloomAmt;
                }

                vec3 mapped = acesTonemap(hdr);
                mapped = pow(mapped, vec3(1.0 / 2.2));
                if (uFogMode != 0)
                {
                    float dist = length(uViewPos - vWorldPos);
                    float hAtten = (uFogHeightFalloff > 1e-5)
                        ? exp(-max(0.0, vWorldPos.y - uFogHeightBase) * uFogHeightFalloff)
                        : 1.0;
                    float fogFactor = 0.0;
                    if (uFogMode == 1)
                        fogFactor = clamp((dist - uFogStart) / max(uFogEnd - uFogStart, 0.001), 0.0, 1.0) * hAtten;
                    else if (uFogMode == 2)
                        fogFactor = 1.0 - exp(-(dist * uFogDensity * hAtten));
                    else
                    {
                        float fd = dist * uFogDensity * hAtten;
                        fogFactor = 1.0 - exp(-(fd * fd));
                    }
                    mapped = mix(mapped, uFogColor, clamp(fogFactor, 0.0, 1.0));
                }
                FragColor = vec4(mapped, outAlpha);
            }
        )";

        const std::string shadowVert = R"(
            #version 330 core
            layout (location = 0) in vec3 aPosition;
            layout (location = 2) in vec2 aTexCoord;
            uniform mat4 uLightSpaceMatrix;
            uniform mat4 uModel;
            uniform vec2 uUVScale;
            uniform vec2 uUVOffset;
            out vec2 vUV;
            void main()
            {
                vUV = aTexCoord * uUVScale + uUVOffset;
                gl_Position = uLightSpaceMatrix * uModel * vec4(aPosition, 1.0);
            }
        )";
        const std::string shadowInstancedVert = R"(
            #version 330 core
            layout (location = 0) in vec3 aPosition;
            layout (location = 2) in vec2 aTexCoord;
            layout (location = 3) in vec4 aInstCol0;
            layout (location = 4) in vec4 aInstCol1;
            layout (location = 5) in vec4 aInstCol2;
            layout (location = 6) in vec4 aInstCol3;
            uniform mat4 uLightSpaceMatrix;
            uniform vec2 uUVScale;
            uniform vec2 uUVOffset;
            out vec2 vUV;
            void main()
            {
                mat4 model = mat4(aInstCol0, aInstCol1, aInstCol2, aInstCol3);
                vUV = aTexCoord * uUVScale + uUVOffset;
                gl_Position = uLightSpaceMatrix * model * vec4(aPosition, 1.0);
            }
        )";
        const std::string shadowFrag = R"(
            #version 330 core
            in vec2 vUV;
            uniform sampler2D uAlbedoMap;
            uniform float uAlpha;
            uniform int uAlphaMode;
            uniform float uAlphaCutoff;
            void main()
            {
                if (uAlphaMode == 1 && (uAlpha * texture(uAlbedoMap, vUV).a) < uAlphaCutoff)
                    discard;
            }
        )";

        const std::string skyVert = R"(
            #version 330 core
            layout (location = 0) in vec2 aPos;
            out vec2 vNdc;
            void main()
            {
                vNdc = aPos;
                gl_Position = vec4(aPos, 0.9999, 1.0);
            }
        )";
        const std::string skyFrag = R"(
            #version 330 core
            const float PI = 3.14159265359;
            in vec2 vNdc;
            uniform vec3 uSkyZenith;
            uniform vec3 uSkyHorizon;
            uniform vec3 uSkyGround;
            uniform vec3 uSunDir;
            uniform int uHasSun;
            uniform int uHasEquirectSky;
            uniform float uSkyboxIntensity;
            uniform mat4 uInvViewRotProj;
            uniform sampler2D uEquirectMap;
            uniform int uEnableSunDisc;
            uniform int uFogMode;
            uniform vec3 uFogColor;
            uniform float uFogSkyBlend;
            uniform float uHorizonHazeHeight;
            out vec4 FragColor;
            void main()
            {
                vec4 worldDir = uInvViewRotProj * vec4(vNdc, 1.0, 1.0);
                vec3 dir = normalize(worldDir.xyz / max(abs(worldDir.w), 1e-5));
                vec3 col;
                if (uHasEquirectSky != 0)
                {
                    vec2 uv = vec2(atan(dir.z, dir.x) / (2.0 * PI) + 0.5, 1.0 - acos(clamp(dir.y, -1.0, 1.0)) / PI);
                    col = texture(uEquirectMap, uv).rgb * uSkyboxIntensity;
                }
                else
                {
                    float y = clamp(dir.y * 0.5 + 0.5, 0.0, 1.0);
                    col = y > 0.5
                        ? mix(uSkyHorizon, uSkyZenith, smoothstep(0.5, 1.0, y))
                        : mix(uSkyGround, uSkyHorizon, smoothstep(0.0, 0.5, y));
                    if (uHasSun != 0 && uEnableSunDisc != 0)
                    {
                        float sunCos = max(dot(dir, normalize(-uSunDir)), 0.0);
                        col += vec3(0.95, 0.78, 0.48) * (pow(sunCos, 16.0) * 0.35 + smoothstep(0.999, 0.9996, sunCos) * 1.4);
                    }
                }
                if (dir.y > 0.04)
                {
                    vec2 cuv = dir.xz / (dir.y + 0.22) * 0.45;
                    float c1 = sin(cuv.x * 2.1 + cuv.y * 1.4) * cos(cuv.x * 1.3 - cuv.y * 2.3);
                    float c2 = sin(cuv.x * 4.7 - cuv.y * 3.1) * 0.5;
                    float cloud = smoothstep(0.28, 0.82, 0.5 + 0.42 * (c1 + c2)) * smoothstep(0.04, 0.24, dir.y) * (1.0 - smoothstep(0.58, 0.96, dir.y));
                    col = mix(col, mix(uFogColor, vec3(1.0, 0.98, 0.95), 0.55), cloud * 0.28);
                }
                if (uFogMode != 0 && uFogSkyBlend > 0.001)
                {
                    float hazeBand = smoothstep(max(uHorizonHazeHeight, 0.01), -0.06, dir.y);
                    col = mix(col, uFogColor, hazeBand * clamp(uFogSkyBlend, 0.0, 1.0));
                }
                FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
            }
        )";

        const std::string lineVert = R"(
            #version 330 core
            layout (location = 0) in vec3 aPosition;
            layout (location = 1) in vec3 aColor;
            uniform mat4 uViewProjection;
            out vec3 vColor;
            void main()
            {
                vColor = aColor;
                gl_Position = uViewProjection * vec4(aPosition, 1.0);
            }
        )";
        const std::string lineFrag = R"(
            #version 330 core
            in vec3 vColor;
            out vec4 FragColor;
            void main()
            {
                FragColor = vec4(vColor, 1.0);
            }
        )";

        pbrShader = std::make_unique<Shader>();
        pbrInstancedShader = std::make_unique<Shader>();
        shadowShader = std::make_unique<Shader>();
        shadowInstancedShader = std::make_unique<Shader>();
        skyboxShader = std::make_unique<Shader>();
        lineShader = std::make_unique<Shader>();

        if (!pbrShader->create(pbrVert, pbrFrag) ||
            !pbrInstancedShader->create(pbrInstancedVert, pbrFrag) ||
            !shadowShader->create(shadowVert, shadowFrag) ||
            !shadowInstancedShader->create(shadowInstancedVert, shadowFrag) ||
            !skyboxShader->create(skyVert, skyFrag) ||
            !lineShader->create(lineVert, lineFrag))
        {
            destroy();
            return false;
        }

        defaultWhiteTex = std::make_unique<GpuTexture>();
        defaultWhiteTex->upload(*TextureLoader::createSolid("white", 255, 255, 255, 255), false);
        defaultNormalTex = std::make_unique<GpuTexture>();
        defaultNormalTex->upload(*TextureLoader::createFlatNormal("flat_normal"), false);

        if (settings.shadowMapSize > 0)
        {
            shadowFbo.createDepthOnly(settings.shadowMapSize, settings.shadowMapSize);
        }

        createGridResources();
        createSkyboxResources();
        createGizmoResources();

        if (const unsigned char* glr = glGetString(GL_RENDERER))
            gpuRendererName = reinterpret_cast<const char*>(glr);
        gpuTimers.create();

        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        initialized = true;
        std::cout << "Horizon PBR Renderer v" << kVersionString << " initialized!\n";
        return true;
    }

    Renderer::MeshGPU& Renderer::getOrUploadMesh(const std::shared_ptr<Mesh>& mesh)
    {
        std::weak_ptr<Mesh> key(mesh);
        auto it = meshCache.find(key);
        if (it != meshCache.end()) return it->second;

        MeshGPU gpuMesh;
        glGenVertexArrays(1, &gpuMesh.VAO);
        glGenBuffers(1, &gpuMesh.VBO);
        glBindVertexArray(gpuMesh.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, gpuMesh.VBO);

        const auto& verts = mesh->getVertexData();
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(Vertex)), verts.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, px)));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, nx)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, u)));
        glEnableVertexAttribArray(2);
        glBindVertexArray(0);

        gpuMesh.vertexCount = static_cast<int>(verts.size());
        gpuMesh.estimatedBytes = static_cast<std::uint64_t>(verts.size() * sizeof(Vertex));
        return meshCache.emplace(key, gpuMesh).first->second;
    }

    unsigned int Renderer::resolveTextureId(const std::string& name, const AssetManager* assets, bool isNormalMap)
    {
        const unsigned int fallback = isNormalMap ? defaultNormalTex->id() : defaultWhiteTex->id();
        if (name.empty() || !assets) return fallback;

        // Release GPU handles for textures deleted from AssetManager.
        if (assets->getTextureCacheVersion() != lastTextureCacheVersion)
        {
            for (auto it = textureCache.begin(); it != textureCache.end();)
            {
                const auto data = assets->getTexture(it->first);
                if (!data || (!data->isValid() && !data->cpuPixelsReleased))
                {
                    it = textureCache.erase(it);
                }
                else
                {
                    ++it;
                }
            }
            lastTextureCacheVersion = assets->getTextureCacheVersion();
        }

        const auto data = assets->getTexture(name);
        if (!data || (!data->isValid() && !data->cpuPixelsReleased))
        {
            if (warnedMissingTextures.insert(name).second)
            {
                std::cerr << "[Horizon Renderer] Warning: Missing or invalid texture '" << name
                          << "' (using fallback).\n";
            }
            return fallback;
        }
        warnedMissingTextures.erase(name);

        auto cached = textureCache.find(name);
        if (cached != textureCache.end() && cached->second)
        {
            // Re-upload immediately if the texture was reimported (generation bumped).
            if (cached->second->getUploadedGeneration() == data->generation || !data->isValid())
            {
                return cached->second->id();
            }
            GLint prevTex2D = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex2D);
            cached->second->upload(*data, true);
            glBindTexture(GL_TEXTURE_2D, static_cast<unsigned int>(prevTex2D));
            if (!data->sourcePath.empty())
            {
                data->releaseCpuPixels();
            }
            return cached->second->id();
        }

        if (!data->isValid()) return fallback;
        // Preserve currently bound texture on the active unit (cold upload must never clobber uShadowMap / GL_TEXTURE4!).
        GLint prevTex2D = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex2D);
        auto gpuTex = std::make_unique<GpuTexture>();
        const bool ok = gpuTex->upload(*data, true);
        glBindTexture(GL_TEXTURE_2D, static_cast<unsigned int>(prevTex2D));
        if (!ok) return fallback;
        // Free redundant CPU RGBA buffer for disk-backed textures once safely uploaded to VRAM.
        if (!data->sourcePath.empty())
        {
            data->releaseCpuPixels();
        }
        const unsigned int id = gpuTex->id();
        textureCache[name] = std::move(gpuTex);
        return id;
    }

    void Renderer::invalidateTexture(const std::string& name)
    {
        textureCache.erase(name);
    }

    void Renderer::clearTextureCache()
    {
        textureCache.clear();
        warnedMissingTextures.clear();
    }

    unsigned int Renderer::getPreviewTextureId(const std::string& name, const AssetManager* assets)
    {
        if (name.empty() || !assets) return 0;
        const auto data = assets->getTexture(name);
        if (!data || !data->isValid()) return 0;
        return resolveTextureId(name, assets, false);
    }

    void Renderer::renderMaterialPreview(
        const Material& material,
        MeshType shape,
        float yawDegrees,
        float pitchDegrees,
        Framebuffer& target,
        const AssetManager* assets
    )
    {
        if (!initialized || !pbrShader || !target.isValid()) return;

        // Ensure valid primitive mesh for preview (Sphere, Cube, or Plane).
        if (shape != MeshType::Sphere && shape != MeshType::Cube && shape != MeshType::Plane)
            shape = MeshType::Sphere;
        const int key = static_cast<int>(shape);
        auto meshIt = previewMeshes.find(key);
        if (meshIt == previewMeshes.end() || !meshIt->second)
        {
            auto created = Mesh::createPrimitive(shape);
            if (!created) return;
            meshIt = previewMeshes.emplace(key, std::move(created)).first;
        }
        const MeshGPU& gpu = getOrUploadMesh(meshIt->second);

        const int w = target.getWidth();
        const int h = target.getHeight();
        if (w <= 0 || h <= 0) return;

        target.bind();
        glViewport(0, 0, w, h);
        // Subtle dark graphite studio backdrop matching Horizon visual identity.
        glClearColor(0.095f, 0.10f, 0.115f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        const float yawRad = toRadians(yawDegrees);
        const float pitchRad = toRadians(std::clamp(pitchDegrees, -75.0f, 75.0f));
        const float dist = (shape == MeshType::Plane) ? 2.45f : 2.35f;
        const Vec3 camPos(
            std::cos(pitchRad) * std::sin(yawRad) * dist,
            std::sin(pitchRad) * dist,
            std::cos(pitchRad) * std::cos(yawRad) * dist
        );
        const Mat4 view = Mat4::lookAt(camPos, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
        const float aspect = static_cast<float>(w) / static_cast<float>(h);
        const Mat4 proj = Mat4::perspective(toRadians(42.0f), aspect, 0.1f, 50.0f);
        const Mat4 vp = Mat4::multiply(proj, view);
        const Mat4 model = (shape == MeshType::Plane)
            ? Mat4::rotationX(toRadians(90.0f))
            : Mat4::identity();
        const Mat4 lightSpace = Mat4::identity();
        const auto normalMat = model.normalMatrix3x3();

        pbrShader->use();
        pbrShader->setMat4("uViewProjection", vp.data());
        pbrShader->setMat4("uLightSpaceMatrix", lightSpace.data());
        pbrShader->setMat4("uModel", model.data());
        pbrShader->setMat3("uNormalMatrix", normalMat.data());
        pbrShader->setVec3("uViewPos", camPos.x, camPos.y, camPos.z);
        pbrShader->setVec2("uUVScale", material.uvScaleX, material.uvScaleY);
        pbrShader->setVec2("uUVOffset", material.uvOffsetX, material.uvOffsetY);

        pbrShader->setBool("uEnableLighting", true);
        pbrShader->setBool("uEnablePBR", true);
        pbrShader->setBool("uEnableShadows", false);
        pbrShader->setBool("uEnableBloom", settings.enableBloom);
        pbrShader->setFloat("uBloomStrength", settings.bloomStrength);
        pbrShader->setFloat("uExposure", settings.exposure);
        pbrShader->setFloat("uShadowBiasScale", 1.0f);
        pbrShader->setFloat("uShadowNormalBias", 0.0f);
        pbrShader->setInt("uFogMode", 0);
        pbrShader->setBool("uHasEquirectSky", false);

        // Warm neutral studio environment lighting (no harsh blue cast).
        pbrShader->setVec3("uSceneAmbientColor", 0.24f, 0.23f, 0.21f);
        pbrShader->setFloat("uSceneAmbientIntensity", 0.65f);
        pbrShader->setVec3("uSkyZenith", 0.42f, 0.41f, 0.39f);
        pbrShader->setVec3("uSkyGround", 0.14f, 0.13f, 0.12f);

        pbrShader->setBool("uHasDirLight", true);
        pbrShader->setVec3("uDirLightDirection", -0.55f, -0.72f, -0.45f);
        pbrShader->setVec3("uDirLightColor", 1.0f, 0.96f, 0.88f);
        pbrShader->setFloat("uDirLightIntensity", 1.65f);

        pbrShader->setInt("uPointLightCount", 1);
        pbrShader->setVec3("uPointLights[0].position", -2.2f, -0.8f, 2.0f);
        pbrShader->setVec3("uPointLights[0].color", 0.82f, 0.84f, 0.88f);
        pbrShader->setFloat("uPointLights[0].intensity", 1.35f);
        pbrShader->setFloat("uPointLights[0].range", 12.0f);
        pbrShader->setVec3("uPointLights[0].direction", 0.0f, 0.0f, -1.0f);
        pbrShader->setFloat("uPointLights[0].innerCos", -2.0f);
        pbrShader->setFloat("uPointLights[0].outerCos", -2.0f);

        pbrShader->setVec3("uBaseColor", material.color.x, material.color.y, material.color.z);
        pbrShader->setFloat("uMetallic", material.metallic);
        pbrShader->setFloat("uRoughness", material.roughness);
        pbrShader->setFloat("uAO", material.ao);
        pbrShader->setVec3("uEmissiveColor", material.emissiveColor.x, material.emissiveColor.y, material.emissiveColor.z);
        pbrShader->setFloat("uEmissiveIntensity", material.emissionEnabled ? material.emissiveIntensity : 0.0f);
        pbrShader->setFloat("uAlpha", material.alpha);
        pbrShader->setInt("uAlphaMode", static_cast<int>(material.alphaMode));
        pbrShader->setFloat("uAlphaCutoff", material.alphaCutoff);
        pbrShader->setFloat("uOcclusionStrength", material.occlusionStrength);
        pbrShader->setBool("uUnlit", material.unlit);
        pbrShader->setBool("uHasNormalMap", !material.normalMap.empty());
        pbrShader->setBool("uHasEmissiveMap", !material.emissiveMap.empty());
        pbrShader->setBool("uHasOcclusionMap", !material.occlusionMap.empty());

        pbrShader->setInt("uAlbedoMap", 0);
        pbrShader->setInt("uNormalMap", 1);
        pbrShader->setInt("uMetallicMap", 2);
        pbrShader->setInt("uRoughnessMap", 3);
        pbrShader->setInt("uShadowMap", 4);
        pbrShader->setInt("uEmissiveMap", 5);
        pbrShader->setInt("uOcclusionMap", 6);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.albedoMap, assets, false));
        pbrShader->setInt("uIsWater", 0);
        pbrShader->setFloat("uWaterTime", 0.0f);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.normalMap, assets, true));
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.metallicMap, assets, false));
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.roughnessMap, assets, false));
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, defaultWhiteTex->id());
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.emissiveMap, assets, false));
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.occlusionMap, assets, false));

        const bool useBlend = (material.alphaMode == AlphaMode::Blend) || material.transparent || material.alpha < 0.99f;
        if (useBlend)
        {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        if (shape == MeshType::Plane) glDisable(GL_CULL_FACE);
        else glEnable(GL_CULL_FACE);

        glBindVertexArray(gpu.VAO);
        glDrawArrays(GL_TRIANGLES, 0, gpu.vertexCount);
        glBindVertexArray(0);

        if (shape == MeshType::Plane) glEnable(GL_CULL_FACE);
        if (useBlend) glDisable(GL_BLEND);
        target.unbind();
    }

    void Renderer::bindInstanceAttributes(unsigned int meshVao, unsigned int instanceVbo)
    {
        glBindVertexArray(meshVao);
        glBindBuffer(GL_ARRAY_BUFFER, instanceVbo);
        const GLsizei stride = static_cast<GLsizei>(sizeof(InstanceGpuPacket));
        for (int c = 0; c < 4; ++c)
        {
            const GLuint loc = static_cast<GLuint>(3 + c);
            glEnableVertexAttribArray(loc);
            glVertexAttribPointer(loc, 4, GL_FLOAT, GL_FALSE, stride,
                                  reinterpret_cast<void*>(static_cast<std::size_t>(c) * 4u * sizeof(float)));
            glVertexAttribDivisor(loc, 1);
        }
        glEnableVertexAttribArray(7);
        glVertexAttribPointer(7, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<void*>(offsetof(InstanceGpuPacket, tintAndPad)));
        glVertexAttribDivisor(7, 1);
    }

    void Renderer::ensureInstanceBuffer(InstanceBufferGPU& buf, const std::vector<InstanceGpuPacket>& packets)
    {
        if (packets.empty()) return;
        if (buf.VBO == 0)
        {
            glGenBuffers(1, &buf.VBO);
        }
        glBindBuffer(GL_ARRAY_BUFFER, buf.VBO);
        if (packets.size() > buf.capacity)
        {
            buf.capacity = std::max(packets.size() * 2u, std::size_t(64));
            glBufferData(GL_ARRAY_BUFFER,
                         static_cast<GLsizeiptr>(buf.capacity * sizeof(InstanceGpuPacket)),
                         nullptr, GL_DYNAMIC_DRAW);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        static_cast<GLsizeiptr>(packets.size() * sizeof(InstanceGpuPacket)),
                        packets.data());
        buf.uploadedCount = packets.size();
    }

    void Renderer::destroyInstanceBuffers()
    {
        for (auto& kv : instanceBuffers)
        {
            if (kv.second.VBO) glDeleteBuffers(1, &kv.second.VBO);
        }
        instanceBuffers.clear();
    }

    void Renderer::uploadFogAndEnvUniforms(
        Shader& shader,
        const World& world,
        const Light& dirLight,
        bool hasDirLight,
        const AssetManager* assets,
        bool hasEquirectEnv
    )
    {
        const auto& sl = world.getLightingSettings();
        shader.setVec3("uSceneAmbientColor", sl.ambientColor.x, sl.ambientColor.y, sl.ambientColor.z);
        shader.setFloat("uSceneAmbientIntensity", sl.ambientIntensity);
        shader.setVec3("uSkyZenith", settings.skyZenith[0], settings.skyZenith[1], settings.skyZenith[2]);
        shader.setVec3("uSkyGround", settings.skyGround[0], settings.skyGround[1], settings.skyGround[2]);
        shader.setBool("uHasEquirectSky", hasEquirectEnv);
        shader.setFloat("uSkyboxIntensity", settings.skyboxIntensity);
        shader.setFloat("uShadowBiasScale", settings.shadowBiasScale);
        shader.setFloat("uShadowNormalBias", settings.shadowNormalBias);

        FogSettings fog = settings.fog;
        fog.sanitize();
        shader.setInt("uFogMode", static_cast<int>(fog.mode));
        shader.setVec3("uFogColor", fog.color[0], fog.color[1], fog.color[2]);
        shader.setFloat("uFogDensity", fog.density);
        shader.setFloat("uFogStart", fog.start);
        shader.setFloat("uFogEnd", fog.end);
        shader.setFloat("uFogHeightBase", fog.heightBase);
        shader.setFloat("uFogHeightFalloff", fog.heightFalloff);

        shader.setBool("uHasDirLight", hasDirLight);
        if (hasDirLight)
        {
            shader.setVec3("uDirLightDirection", dirLight.direction.x, dirLight.direction.y, dirLight.direction.z);
            shader.setVec3("uDirLightColor", dirLight.color.x, dirLight.color.y, dirLight.color.z);
            shader.setFloat("uDirLightIntensity", dirLight.intensity);
        }
        (void)assets;
    }

    void Renderer::renderShadowPass(const Camera& camera, const World& world, const Light& dirLight, Mat4& outLightSpaceMatrix, const AssetManager* assets)
    {
        // Fit shadow frustum around the camera's forward focus point and snap to texel increments
        // to handle scenes away from origin and eliminate shadow shimmering during camera motion.
        const float* cp = camera.getPosition();
        const float* cf = camera.getFront();
        const float shadowRadius = std::clamp(settings.shadowDistance, 6.0f, 120.0f);
        const float focusLead = shadowRadius * 0.55f;
        Vec3 focus(cp[0] + cf[0] * focusLead, cp[1] + cf[1] * focusLead, cp[2] + cf[2] * focusLead);
        const Vec3 dir = dirLight.direction.normalized();
        if (settings.shadowMapSize > 0)
        {
            const float worldUnitsPerTexel = (shadowRadius * 2.0f) / static_cast<float>(settings.shadowMapSize);
            focus.x = std::floor(focus.x / worldUnitsPerTexel) * worldUnitsPerTexel;
            focus.y = std::floor(focus.y / worldUnitsPerTexel) * worldUnitsPerTexel;
            focus.z = std::floor(focus.z / worldUnitsPerTexel) * worldUnitsPerTexel;
        }
        const float lightDist = std::max(28.0f, shadowRadius * 1.4f);
        const Vec3 lightPos = focus - dir * lightDist;
        const Vec3 upRef = (std::fabs(dir.y) > 0.96f) ? Vec3(0.0f, 0.0f, 1.0f) : Vec3(0.0f, 1.0f, 0.0f);
        const Mat4 lightView = Mat4::lookAt(lightPos, focus, upRef);
        const Mat4 lightProj = Mat4::orthographic(-shadowRadius, shadowRadius, -shadowRadius, shadowRadius, 1.0f, lightDist * 2.8f + shadowRadius);
        outLightSpaceMatrix = Mat4::multiply(lightProj, lightView);
        lastLightSpaceMatrix = outLightSpaceMatrix;

        if (!settings.enableShadows || settings.shadowMapSize <= 0 || !shadowShader) return;

        if (!shadowFbo.isValid() || shadowFbo.getWidth() != settings.shadowMapSize)
        {
            shadowFbo.createDepthOnly(settings.shadowMapSize, settings.shadowMapSize);
        }
        if (!shadowFbo.isValid()) return;

        Frustum shadowFrustum;
        shadowFrustum.extractFromViewProjection(outLightSpaceMatrix);

        shadowFbo.bind();
        glClear(GL_DEPTH_BUFFER_BIT);
        glCullFace(GL_FRONT);

        gpuTimers.beginPass(GpuPass::Shadow);
        shadowShader->use();
        shadowShader->setMat4("uLightSpaceMatrix", outLightSpaceMatrix.data());
        shadowShader->setInt("uAlbedoMap", 0);
        glActiveTexture(GL_TEXTURE0);

        unsigned int lastShadowVao = 0;
        unsigned int lastShadowTex = 0;
        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible()) continue;
            const Material& sm = obj->getMaterial();
            if (sm.alphaMode == AlphaMode::Blend || sm.transparent) continue;
            auto mesh = obj->getMesh();
            if (!mesh || mesh->getVertexCount() == 0) continue;
            const Mat4 model = world.getWorldModelMatrix(*obj);
            if (settings.enableFrustumCulling &&
                !shadowFrustum.intersectsAABB(Frustum::transformAABB(mesh->getLocalBounds(), model)))
            {
                continue;
            }
            const MeshGPU& gpu = getOrUploadMesh(mesh);
            shadowShader->setMat4("uModel", model.data());
            shadowShader->setVec2("uUVScale", sm.uvScaleX, sm.uvScaleY);
            shadowShader->setVec2("uUVOffset", sm.uvOffsetX, sm.uvOffsetY);
            shadowShader->setFloat("uAlpha", sm.alpha);
            shadowShader->setInt("uAlphaMode", static_cast<int>(sm.alphaMode));
            shadowShader->setFloat("uAlphaCutoff", sm.alphaCutoff);
            const unsigned int stex = (sm.alphaMode == AlphaMode::Mask) ? resolveTextureId(sm.albedoMap, assets, false) : defaultWhiteTex->id();
            if (stex != lastShadowTex)
            {
                glBindTexture(GL_TEXTURE_2D, stex);
                lastShadowTex = stex;
            }
            if (sm.doubleSided) glDisable(GL_CULL_FACE);
            if (gpu.VAO != lastShadowVao)
            {
                glBindVertexArray(gpu.VAO);
                lastShadowVao = gpu.VAO;
            }
            glDrawArrays(GL_TRIANGLES, 0, gpu.vertexCount);
            if (sm.doubleSided) glEnable(GL_CULL_FACE);
        }

        // Instanced shadow pass (vegetation/rocks/props casting real cutout shadows via 1 draw call per LOD!).
        if (settings.enableInstancing && shadowInstancedShader && !world.getInstancedGroups().empty())
        {
            shadowInstancedShader->use();
            shadowInstancedShader->setMat4("uLightSpaceMatrix", outLightSpaceMatrix.data());
            shadowInstancedShader->setInt("uAlbedoMap", 0);
            const Vec3 camPos(cp[0], cp[1], cp[2]);
            const float vegDensity = std::clamp(settings.vegetationDensity, 0.0f, 1.0f);
            const float vegMaxDist = std::max(10.0f, settings.vegetationRenderDistance);

            for (const auto& grpPtr : world.getInstancedGroups())
            {
                if (!grpPtr || !grpPtr->isVisible() || !grpPtr->getCastShadows()) continue;
                const InstancedGroup& grp = *grpPtr;
                const Material& sm = grp.getMaterial();
                if (sm.alphaMode == AlphaMode::Blend || sm.transparent) continue;
                const LODGroup& lods = grp.getLODGroup();
                if (!lods.isValid()) continue;

                const bool isVeg = (grp.getCategory() == "trees" || grp.getCategory() == "grass" || grp.getCategory() == "vegetation");
                for (int l = 0; l < kMaxLodLevels; ++l) instanceScratch[l].clear();

                const auto& insts = grp.getInstances();
                for (std::size_t idx = 0; idx < insts.size(); ++idx)
                {
                    const auto& inst = insts[idx];
                    if (!inst.visible) continue;
                    if (isVeg && InstancedGroup::stableDensityHash(idx, grp.getId()) > vegDensity) continue;
                    const Vec3 wc = inst.model.transformPoint(grp.getBaseLocalCenter());
                    const float dist = (wc - camPos).length();
                    if (isVeg && dist > vegMaxDist) continue;
                    if (dist > shadowRadius * 2.2f) continue;
                    const float wr = grp.getBaseLocalRadius() * grp.getInstanceMaxScale(idx);
                    if (settings.enableFrustumCulling && grp.isFrustumCullingEnabled() &&
                        !shadowFrustum.intersectsSphere(wc, wr))
                    {
                        continue;
                    }
                    int lodIdx = settings.enableLOD
                        ? lods.selectLevel(dist, -1, settings.lodBias)
                        : 0;
                    if (lodIdx < 0 || lodIdx >= kMaxLodLevels || static_cast<std::size_t>(lodIdx) >= lods.levels.size()) continue;
                    InstanceGpuPacket pkt;
                    std::memcpy(pkt.model, inst.model.data(), sizeof(pkt.model));
                    pkt.tintAndPad[0] = inst.colorTint.x;
                    pkt.tintAndPad[1] = inst.colorTint.y;
                    pkt.tintAndPad[2] = inst.colorTint.z;
                    pkt.tintAndPad[3] = 1.0f;
                    instanceScratch[lodIdx].push_back(pkt);
                }

                for (int l = 0; l < kMaxLodLevels; ++l)
                {
                    if (instanceScratch[l].empty()) continue;
                    const LODLevel& lvl = lods.levels[static_cast<std::size_t>(l)];
                    const auto mesh = lvl.mesh;
                    if (!mesh || mesh->getVertexCount() == 0) continue;
                    const Material& lm = lvl.hasMaterialOverride ? lvl.material : sm;
                    if (lm.alphaMode == AlphaMode::Blend || lm.transparent) continue;
                    const unsigned int stex = (lm.alphaMode == AlphaMode::Mask) ? resolveTextureId(lm.albedoMap, assets, false) : defaultWhiteTex->id();
                    glBindTexture(GL_TEXTURE_2D, stex);
                    shadowInstancedShader->setVec2("uUVScale", lm.uvScaleX, lm.uvScaleY);
                    shadowInstancedShader->setVec2("uUVOffset", lm.uvOffsetX, lm.uvOffsetY);
                    shadowInstancedShader->setFloat("uAlpha", lm.alpha);
                    shadowInstancedShader->setInt("uAlphaMode", static_cast<int>(lm.alphaMode));
                    shadowInstancedShader->setFloat("uAlphaCutoff", lm.alphaCutoff);
                    if (lm.doubleSided) glDisable(GL_CULL_FACE); else glEnable(GL_CULL_FACE);
                    const MeshGPU& gpu = getOrUploadMesh(mesh);
                    const std::uint64_t key = (grp.getId() << 4) | static_cast<std::uint64_t>(l) | (1ull << 3); // shadow slot
                    InstanceBufferGPU& ibuf = instanceBuffers[key];
                    ensureInstanceBuffer(ibuf, instanceScratch[l]);
                    bindInstanceAttributes(gpu.VAO, ibuf.VBO);
                    glDrawArraysInstanced(GL_TRIANGLES, 0, gpu.vertexCount, static_cast<GLsizei>(instanceScratch[l].size()));
                }
                glEnable(GL_CULL_FACE);
            }
        }

        gpuTimers.endPass(GpuPass::Shadow);

        glCullFace(GL_BACK);
        shadowFbo.unbind();
    }

    void Renderer::renderSkybox(const Mat4& view, const Mat4& projection, const Vec3& dirLightDir, bool hasDirLight, const AssetManager* assets)
    {
        if (!settings.enableSkybox || !skyboxShader || !skyVAO) return;
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        skyboxShader->use();
        skyboxShader->setVec3("uSkyZenith", settings.skyZenith[0], settings.skyZenith[1], settings.skyZenith[2]);
        skyboxShader->setVec3("uSkyHorizon", settings.skyHorizon[0], settings.skyHorizon[1], settings.skyHorizon[2]);
        skyboxShader->setVec3("uSkyGround", settings.skyGround[0], settings.skyGround[1], settings.skyGround[2]);
        skyboxShader->setVec3("uSunDir", dirLightDir.x, dirLightDir.y, dirLightDir.z);
        skyboxShader->setBool("uHasSun", hasDirLight);

        const bool hasEquirect = !settings.skyboxTexture.empty() && assets != nullptr &&
                                 assets->getTexture(settings.skyboxTexture) != nullptr;
        skyboxShader->setBool("uHasEquirectSky", hasEquirect);
        skyboxShader->setFloat("uSkyboxIntensity", settings.skyboxIntensity);
        skyboxShader->setBool("uEnableSunDisc", settings.enableSunDisc);

        FogSettings fog = settings.fog;
        fog.sanitize();
        skyboxShader->setInt("uFogMode", settings.enableAtmosphericBlend ? static_cast<int>(fog.mode) : 0);
        skyboxShader->setVec3("uFogColor", fog.color[0], fog.color[1], fog.color[2]);
        skyboxShader->setFloat("uFogSkyBlend", fog.skyHorizonBlend);
        skyboxShader->setFloat("uHorizonHazeHeight", settings.horizonHazeHeight);

        // Always provide inverse view-rotation projection so both HDR and procedural sky rays match camera orientation!
        Mat4 viewRot = view;
        viewRot.m[12] = 0.0f; viewRot.m[13] = 0.0f; viewRot.m[14] = 0.0f;
        const Mat4 vpRot = Mat4::multiply(projection, viewRot);
        const Mat4 invVpRot = invertMat4(vpRot);
        skyboxShader->setMat4("uInvViewRotProj", invVpRot.data());
        if (hasEquirect)
        {
            skyboxShader->setInt("uEquirectMap", 0);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, resolveTextureId(settings.skyboxTexture, assets, false));
        }

        glBindVertexArray(skyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
        glDepthMask(GL_TRUE);
    }

    void Renderer::renderGizmoOverlay(
        const World& world,
        const Mat4& viewProjection,
        const GizmoRenderState& gizmo
    )
    {
        if (!gizmo.drawGizmo || !lineShader || !dynLineVAO) return;

        auto pushSeg = [](std::vector<LineVertex>& dst, const Vec3& a, const Vec3& b, float r, float g, float bl) {
            dst.push_back(LineVertex{ a.x, a.y, a.z, r, g, bl });
            dst.push_back(LineVertex{ b.x, b.y, b.z, r, g, bl });
        };

        auto axisColor = [&](GizmoAxis axis, float& r, float& g, float& b) {
            if (gizmo.activeAxis == axis) { r = 0.98f; g = 0.88f; b = 0.52f; return; }
            if (gizmo.hoveredAxis == axis) { r = 1.00f; g = 0.95f; b = 0.72f; return; }
            if (axis == GizmoAxis::X) { r = 0.94f; g = 0.28f; b = 0.24f; }
            else if (axis == GizmoAxis::Y) { r = 0.34f; g = 0.86f; b = 0.42f; }
            else if (axis == GizmoAxis::Z) { r = 0.32f; g = 0.60f; b = 0.96f; }
            else { r = 0.87f; g = 0.71f; b = 0.41f; } // Antique Brass (Uniform)
        };

        std::vector<LineVertex> lines;
        lines.reserve(1024);

        // Selection AABB highlight for ALL selected objects (primary brighter antique brass).
        auto drawSelBox = [&](std::uint64_t id, bool primary) {
            const GameObject* o = world.findObjectById(id);
            if (!o || !world.isEntityAlive(id)) return;
            const Vec3 c = world.getWorldPosition(*o);
            AABB selBox = o->getMesh()
                ? o->getMesh()->getLocalBounds()
                : AABB::fromCenterHalfExtents(Vec3(0, 0, 0), Vec3(0.4f, 0.4f, 0.4f));
            const Vec3 sc = o->getTransform().scale;
            const Vec3 he(std::fabs(selBox.halfExtents().x * sc.x) + 0.04f,
                          std::fabs(selBox.halfExtents().y * sc.y) + 0.04f,
                          std::fabs(selBox.halfExtents().z * sc.z) + 0.04f);
            if (primary) appendBoxLines(lines, AABB::fromCenterHalfExtents(c, he), 0.90f, 0.74f, 0.42f);
            else appendBoxLines(lines, AABB::fromCenterHalfExtents(c, he), 0.72f, 0.57f, 0.29f);
        };

        if (!gizmo.selectedObjectIds.empty())
        {
            for (std::uint64_t id : gizmo.selectedObjectIds)
            {
                drawSelBox(id, id == gizmo.selectedObjectId);
            }
        }
        else if (gizmo.selectedObjectId != 0)
        {
            drawSelBox(gizmo.selectedObjectId, true);
        }

        const GameObject* obj = (gizmo.selectedObjectId != 0) ? world.findObjectById(gizmo.selectedObjectId) : nullptr;
        if (obj && world.isEntityAlive(obj->getId()) && gizmo.mode != GizmoMode::None)
        {
            const Vec3 center = world.getWorldPosition(*obj);
            const Mat4 model = world.getWorldModelMatrix(*obj);
            const float len = std::max(0.25f, gizmo.gizmoScale);

            Vec3 ax(1, 0, 0), ay(0, 1, 0), az(0, 0, 1);
            if (gizmo.space == GizmoSpace::Local)
            {
                ax = model.transformDirection(ax).normalized();
                ay = model.transformDirection(ay).normalized();
                az = model.transformDirection(az).normalized();
            }
            const Vec3 basis[3] = { ax, ay, az };
            const GizmoAxis axisEnum[3] = { GizmoAxis::X, GizmoAxis::Y, GizmoAxis::Z };

            if (gizmo.mode == GizmoMode::Move)
            {
                for (int a = 0; a < 3; ++a)
                {
                    float r = 1.0f, g = 1.0f, b = 1.0f;
                    axisColor(axisEnum[a], r, g, b);
                    const Vec3 dir = basis[a];
                    const Vec3 tip = center + dir * len;
                    const Vec3 base = center + dir * (len * 0.78f);
                    pushSeg(lines, center, tip, r, g, b);

                    // 4-fin crisp arrowhead cone.
                    const Vec3 ref = (std::fabs(dir.y) < 0.9f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
                    const Vec3 u = dir.cross(ref).normalized();
                    const Vec3 v = dir.cross(u).normalized();
                    const float headR = len * 0.085f;
                    const Vec3 p0 = base + u * headR;
                    const Vec3 p1 = base - u * headR;
                    const Vec3 p2 = base + v * headR;
                    const Vec3 p3 = base - v * headR;
                    pushSeg(lines, tip, p0, r, g, b);
                    pushSeg(lines, tip, p1, r, g, b);
                    pushSeg(lines, tip, p2, r, g, b);
                    pushSeg(lines, tip, p3, r, g, b);
                    pushSeg(lines, p0, p2, r, g, b);
                    pushSeg(lines, p2, p1, r, g, b);
                    pushSeg(lines, p1, p3, r, g, b);
                    pushSeg(lines, p3, p0, r, g, b);
                }
            }
            else if (gizmo.mode == GizmoMode::Rotate)
            {
                // 3 full 48-segment 3D rotation rings (Red X, Green Y, Blue Z)!
                constexpr int kSegments = 48;
                const float radius = len * 0.92f;
                const float step = (2.0f * kPi) / static_cast<float>(kSegments);
                for (int a = 0; a < 3; ++a)
                {
                    float r = 1.0f, g = 1.0f, b = 1.0f;
                    axisColor(axisEnum[a], r, g, b);
                    const Vec3 dir = basis[a];
                    const Vec3 ref = (std::fabs(dir.y) < 0.9f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
                    const Vec3 u = dir.cross(ref).normalized();
                    const Vec3 v = dir.cross(u).normalized();
                    for (int sIdx = 0; sIdx < kSegments; ++sIdx)
                    {
                        const float a0 = static_cast<float>(sIdx) * step;
                        const float a1 = static_cast<float>(sIdx + 1) * step;
                        const Vec3 p0 = center + (u * std::cos(a0) + v * std::sin(a0)) * radius;
                        const Vec3 p1 = center + (u * std::cos(a1) + v * std::sin(a1)) * radius;
                        pushSeg(lines, p0, p1, r, g, b);
                    }
                    // Inner subtle cross-reference tick indicating local/global axis orientation.
                    pushSeg(lines, center, center + dir * (len * 0.25f), r * 0.85f, g * 0.85f, b * 0.85f);
                }
            }
            else if (gizmo.mode == GizmoMode::Scale)
            {
                const float cubeR = len * 0.068f;
                for (int a = 0; a < 3; ++a)
                {
                    float r = 1.0f, g = 1.0f, b = 1.0f;
                    axisColor(axisEnum[a], r, g, b);
                    const Vec3 end = center + basis[a] * len;
                    pushSeg(lines, center, end, r, g, b);
                    appendBoxLines(lines, AABB::fromCenterHalfExtents(end, Vec3(cubeR, cubeR, cubeR)), r, g, b);
                }
                // Center Uniform Scale handle in Antique Brass.
                float ur = 0.87f, ug = 0.71f, ub = 0.41f;
                axisColor(GizmoAxis::Uniform, ur, ug, ub);
                appendBoxLines(lines, AABB::fromCenterHalfExtents(center, Vec3(cubeR * 1.35f, cubeR * 1.35f, cubeR * 1.35f)), ur, ug, ub);
            }
        }

        if (lines.empty()) return;

        glDisable(GL_DEPTH_TEST);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        lineShader->use();
        lineShader->setMat4("uViewProjection", viewProjection.data());
        glBindVertexArray(dynLineVAO);
        glBindBuffer(GL_ARRAY_BUFFER, dynLineVBO);
        if (lines.size() > dynLineCapacity)
        {
            dynLineCapacity = lines.size() * 2;
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(dynLineCapacity * sizeof(LineVertex)), nullptr, GL_DYNAMIC_DRAW);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(lines.size() * sizeof(LineVertex)), lines.data());
        glDrawArrays(GL_LINES, 0, static_cast<int>(lines.size()));
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);
    }

    void Renderer::renderToFramebuffer(
        const Camera& camera,
        const World& world,
        Framebuffer& target,
        const AssetManager* assets,
        const GizmoRenderState* gizmo
    )
    {
        if (!target.isValid()) return;

        // First run shadow pass BEFORE binding target FBO so viewport stays intact!
        bool hasDirLight = false;
        Light dirLight{};
        for (const auto& obj : world.getObjects())
        {
            if (obj && obj->isVisible() && obj->getLight().enabled && obj->getLight().type == LightType::Directional)
            {
                hasDirLight = true;
                dirLight = obj->getLight();
                break;
            }
        }
        if (!hasDirLight && settings.enableLighting)
        {
            hasDirLight = true;
            dirLight.type = LightType::Directional;
            dirLight.color = Vec3(1.0f, 0.95f, 0.86f);
            dirLight.intensity = 1.2f;
            dirLight.direction = Vec3(-0.45f, -1.0f, -0.35f);
        }

        // Poll any completed async GPU timer queries BEFORE starting this frame's passes.
        gpuTimers.pollResults();
        shadowPassActiveThisFrame = false;

        Mat4 lightSpace = Mat4::identity();
        if (settings.enableLighting && settings.enableShadows && hasDirLight)
        {
            shadowPassActiveThisFrame = true;
            renderShadowPass(camera, world, dirLight, lightSpace, assets);
        }

        target.bind();
        render(camera, world, target.getWidth(), target.getHeight(), assets, gizmo);
        target.unbind();
        shadowPassActiveThisFrame = false;
    }

    void Renderer::render(
        const Camera& camera,
        const World& world,
        int width,
        int height,
        const AssetManager* assets,
        const GizmoRenderState* gizmo
    )
    {
        lastStats = RenderStats{};
        lastStats.objectCount = world.getObjectCount();
        if (!initialized || !pbrShader || width <= 0 || height <= 0) return;

        // Only poll here if not already polled by renderToFramebuffer().
        if (!shadowPassActiveThisFrame) gpuTimers.pollResults();

        const auto cpuSubmitStart = std::chrono::steady_clock::now();
        gpuTimers.beginPass(GpuPass::Main);

        glViewport(0, 0, width, height);
        glClearColor(settings.clearColor[0], settings.clearColor[1], settings.clearColor[2], 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Clean expired GPU meshes.
        for (auto it = meshCache.begin(); it != meshCache.end();)
        {
            if (it->first.expired())
            {
                if (it->second.VBO) glDeleteBuffers(1, &it->second.VBO);
                if (it->second.VAO) glDeleteVertexArrays(1, &it->second.VAO);
                it = meshCache.erase(it);
            }
            else ++it;
        }

        // Release instance buffers whose group is gone (streamed-out chunks). Without this the
        // buffers of every chunk ever visited stay allocated on the GPU.
        if (!instanceBuffers.empty())
        {
            std::unordered_set<std::uint64_t> liveGroups;
            for (const auto& grp : world.getInstancedGroups())
                if (grp) liveGroups.insert(grp->getId());
            for (auto it = instanceBuffers.begin(); it != instanceBuffers.end();)
            {
                if (liveGroups.count(it->first >> 4) == 0)
                {
                    if (it->second.VBO) glDeleteBuffers(1, &it->second.VBO);
                    it = instanceBuffers.erase(it);
                }
                else ++it;
            }
        }

        // Gather lights.
        bool hasDirLight = false;
        Light dirLight{};
        std::vector<PointLightGPU> pointLights;
        const int pointLimit = std::clamp(settings.maxPointLights, 0, kMaxPointLights);

        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible() || !obj->getLight().enabled) continue;
            const Light& l = obj->getLight();
            if (l.type == LightType::Directional && !hasDirLight)
            {
                hasDirLight = true;
                dirLight = l;
            }
            else if (l.type == LightType::Point || l.type == LightType::Spot)
            {
                if (static_cast<int>(pointLights.size()) < pointLimit)
                {
                    PointLightGPU pg{};
                    pg.position = world.getWorldPosition(*obj);
                    pg.color = l.color;
                    pg.intensity = l.intensity;
                    pg.range = l.range;
                    if (l.type == LightType::Spot)
                    {
                        const Mat4 wm = world.getWorldModelMatrix(*obj);
                        Vec3 wDir = wm.transformDirection(l.direction).normalized();
                        if (wDir.lengthSquared() < 1e-5f) wDir = Vec3(0.0f, 0.0f, -1.0f);
                        const float innerRad = toRadians(std::clamp(l.spotInnerAngleDeg, 1.0f, 88.0f));
                        const float outerRad = toRadians(std::clamp(std::max(l.spotOuterAngleDeg, l.spotInnerAngleDeg + 0.5f), 2.0f, 89.0f));
                        pg.direction = wDir;
                        pg.innerCos = std::cos(innerRad);
                        pg.outerCos = std::cos(outerRad);
                    }
                    pointLights.push_back(pg);
                }
                else
                {
                    ++lastStats.droppedPointLights;
                }
            }
        }
        if (lastStats.droppedPointLights > 0 && !warnedPointLightCap)
        {
            std::cerr << "[Horizon Renderer] Warning: " << lastStats.droppedPointLights
                      << " point light(s) exceed active limit (" << pointLimit << ").\n";
            warnedPointLightCap = true;
        }
        else if (lastStats.droppedPointLights == 0)
        {
            warnedPointLightCap = false;
        }
        if (!hasDirLight && settings.enableLighting)
        {
            hasDirLight = true;
            dirLight.type = LightType::Directional;
            dirLight.color = Vec3(1.0f, 0.95f, 0.86f);
            dirLight.intensity = 1.2f;
            dirLight.direction = Vec3(-0.45f, -1.0f, -0.35f);
        }
        lastStats.activeLightCount = (hasDirLight ? 1 : 0) + pointLights.size();

        // Reuse shadow matrix computed in renderToFramebuffer() when available (single source of truth).
        Mat4 lightSpace = lastLightSpaceMatrix;
        if (settings.enableLighting && settings.enableShadows && hasDirLight && !shadowPassActiveThisFrame)
        {
            int boundFbo = 0;
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFbo);
            if (boundFbo == 0)
            {
                renderShadowPass(camera, world, dirLight, lightSpace, assets);
                glViewport(0, 0, width, height);
            }
        }

        Mat4 view{};
        const float* viewPtr = camera.getViewMatrix();
        for (std::size_t i = 0; i < 16; ++i) view[i] = viewPtr[i];

        const float aspect = static_cast<float>(width) / static_cast<float>(height);
        Mat4 projection;
        if (camera.getProjectionMode() == ProjectionMode::Orthographic)
        {
            const float halfH = camera.getOrthoSize() * 0.5f;
            const float halfW = halfH * aspect;
            projection = Mat4::orthographic(-halfW, halfW, -halfH, halfH, settings.nearPlane, settings.farPlane);
        }
        else
        {
            projection = Mat4::perspective(toRadians(camera.getZoom()), aspect, settings.nearPlane, settings.farPlane);
        }
        const Mat4 viewProjection = Mat4::multiply(projection, view);

        // Skybox pass.
        renderSkybox(view, projection, dirLight.direction.normalized(), hasDirLight, assets);

        // Grid & axes pass.
        if (lineShader && (settings.showGrid || settings.showAxes))
        {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            lineShader->use();
            lineShader->setMat4("uViewProjection", viewProjection.data());
            if (settings.showGrid && gridVAO) { glBindVertexArray(gridVAO); glDrawArrays(GL_LINES, 0, gridVertexCount); }
            if (settings.showAxes && axesVAO) { glBindVertexArray(axesVAO); glDrawArrays(GL_LINES, 0, axesVertexCount); }
        }

        // Extract camera frustum once per frame for both ordinary and instanced culling.
        Frustum cameraFrustum;
        cameraFrustum.extractFromViewProjection(viewProjection);

        // Partition opaque & transparent drawables (with conservative world-AABB frustum culling!).
        std::vector<const GameObject*> opaqueList;
        std::vector<const GameObject*> transparentList;
        const float* cp = camera.getPosition();
        const Vec3 camPos(cp[0], cp[1], cp[2]);

        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible()) continue;
            auto mesh = obj->getMesh();
            if (!mesh || mesh->getVertexCount() == 0) continue;
            if (settings.enableFrustumCulling)
            {
                const Mat4 worldMat = world.getWorldModelMatrix(*obj);
                const AABB worldBox = Frustum::transformAABB(mesh->getLocalBounds(), worldMat);
                if (!cameraFrustum.intersectsAABB(worldBox))
                {
                    ++lastStats.culledObjects;
                    continue;
                }
            }
            ++lastStats.visibleObjectCount;
            if (obj->getMaterial().alphaMode == AlphaMode::Blend || obj->getMaterial().transparent || obj->getMaterial().alpha < 0.99f)
                transparentList.push_back(obj.get());
            else
                opaqueList.push_back(obj.get());
        }

        // Sort transparent back-to-front.
        std::sort(transparentList.begin(), transparentList.end(),
            [&world, &camPos](const GameObject* a, const GameObject* b) {
                const float da = (world.getWorldPosition(*a) - camPos).lengthSquared();
                const float db = (world.getWorldPosition(*b) - camPos).lengthSquared();
                return da > db;
            });

        if (settings.enableBackfaceCulling && !settings.wireframeMode) glEnable(GL_CULL_FACE);
        else glDisable(GL_CULL_FACE);
        glPolygonMode(GL_FRONT_AND_BACK, settings.wireframeMode ? GL_LINE : GL_FILL);

        pbrShader->use();
        pbrShader->setMat4("uViewProjection", viewProjection.data());
        pbrShader->setMat4("uLightSpaceMatrix", lightSpace.data());
        pbrShader->setVec3("uViewPos", camPos.x, camPos.y, camPos.z);
        pbrShader->setBool("uEnableLighting", settings.enableLighting);
        pbrShader->setBool("uEnablePBR", settings.enablePBR);
        pbrShader->setBool("uEnableShadows", settings.enableShadows && shadowFbo.isValid());
        pbrShader->setBool("uEnableBloom", settings.enableBloom);
        pbrShader->setFloat("uBloomStrength", settings.bloomStrength);
        pbrShader->setFloat("uExposure", settings.exposure);
        pbrShader->setFloat("uShadowBiasScale", 1.0f);
        pbrShader->setFloat("uShadowNormalBias", 0.0f);
        pbrShader->setInt("uFogMode", 0);
        pbrShader->setBool("uHasEquirectSky", false);

        pbrShader->setInt("uAlbedoMap", 0);
        pbrShader->setInt("uNormalMap", 1);
        pbrShader->setInt("uMetallicMap", 2);
        pbrShader->setInt("uRoughnessMap", 3);
        pbrShader->setInt("uShadowMap", 4);
        pbrShader->setInt("uEmissiveMap", 5);
        pbrShader->setInt("uOcclusionMap", 6);
        pbrShader->setInt("uEquirectMap", 7);

        const bool hasEquirectEnv = settings.enableSkybox && !settings.skyboxTexture.empty() && assets != nullptr &&
                                    assets->getTexture(settings.skyboxTexture) != nullptr;
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, hasEquirectEnv ? resolveTextureId(settings.skyboxTexture, assets, false) : defaultWhiteTex->id());

        glActiveTexture(GL_TEXTURE4);
        const unsigned int shadowTexId = shadowFbo.isValid() ? shadowFbo.getDepthTexture() : defaultWhiteTex->id();
        glBindTexture(GL_TEXTURE_2D, shadowTexId);
        glActiveTexture(GL_TEXTURE0);

        // Per-frame GL state caches to skip redundant texture & VAO binds.
        unsigned int lastBoundTex[7] = { 0, 0, 0, 0, shadowTexId, 0, 0 };
        unsigned int lastBoundVao = 0;

        uploadFogAndEnvUniforms(*pbrShader, world, dirLight, hasDirLight, assets, hasEquirectEnv);

        static const std::string kPointLightPos[kMaxPointLights] = {
            "uPointLights[0].position", "uPointLights[1].position", "uPointLights[2].position", "uPointLights[3].position",
            "uPointLights[4].position", "uPointLights[5].position", "uPointLights[6].position", "uPointLights[7].position"
        };
        static const std::string kPointLightCol[kMaxPointLights] = {
            "uPointLights[0].color", "uPointLights[1].color", "uPointLights[2].color", "uPointLights[3].color",
            "uPointLights[4].color", "uPointLights[5].color", "uPointLights[6].color", "uPointLights[7].color"
        };
        static const std::string kPointLightInt[kMaxPointLights] = {
            "uPointLights[0].intensity", "uPointLights[1].intensity", "uPointLights[2].intensity", "uPointLights[3].intensity",
            "uPointLights[4].intensity", "uPointLights[5].intensity", "uPointLights[6].intensity", "uPointLights[7].intensity"
        };
        static const std::string kPointLightRng[kMaxPointLights] = {
            "uPointLights[0].range", "uPointLights[1].range", "uPointLights[2].range", "uPointLights[3].range",
            "uPointLights[4].range", "uPointLights[5].range", "uPointLights[6].range", "uPointLights[7].range"
        };
        static const std::string kPointLightDir[kMaxPointLights] = {
            "uPointLights[0].direction", "uPointLights[1].direction", "uPointLights[2].direction", "uPointLights[3].direction",
            "uPointLights[4].direction", "uPointLights[5].direction", "uPointLights[6].direction", "uPointLights[7].direction"
        };
        static const std::string kPointLightIC[kMaxPointLights] = {
            "uPointLights[0].innerCos", "uPointLights[1].innerCos", "uPointLights[2].innerCos", "uPointLights[3].innerCos",
            "uPointLights[4].innerCos", "uPointLights[5].innerCos", "uPointLights[6].innerCos", "uPointLights[7].innerCos"
        };
        static const std::string kPointLightOC[kMaxPointLights] = {
            "uPointLights[0].outerCos", "uPointLights[1].outerCos", "uPointLights[2].outerCos", "uPointLights[3].outerCos",
            "uPointLights[4].outerCos", "uPointLights[5].outerCos", "uPointLights[6].outerCos", "uPointLights[7].outerCos"
        };
        pbrShader->setInt("uPointLightCount", static_cast<int>(pointLights.size()));
        for (std::size_t i = 0; i < pointLights.size(); ++i)
        {
            pbrShader->setVec3(kPointLightPos[i], pointLights[i].position.x, pointLights[i].position.y, pointLights[i].position.z);
            pbrShader->setVec3(kPointLightCol[i], pointLights[i].color.x, pointLights[i].color.y, pointLights[i].color.z);
            pbrShader->setFloat(kPointLightInt[i], pointLights[i].intensity);
            pbrShader->setFloat(kPointLightRng[i], pointLights[i].range);
            pbrShader->setVec3(kPointLightDir[i], pointLights[i].direction.x, pointLights[i].direction.y, pointLights[i].direction.z);
            pbrShader->setFloat(kPointLightIC[i], pointLights[i].innerCos);
            pbrShader->setFloat(kPointLightOC[i], pointLights[i].outerCos);
        }

        auto drawObject = [&](const GameObject* obj)
        {
            auto mesh = obj->getMesh();
            const MeshGPU& gpu = getOrUploadMesh(mesh);
            const Mat4 model = world.getWorldModelMatrix(*obj);
            const auto normalMat = model.normalMatrix3x3();
            pbrShader->setMat4("uModel", model.data());
            pbrShader->setMat3("uNormalMatrix", normalMat.data());

            const Material& m = obj->getMaterial();
            pbrShader->setVec3("uBaseColor", m.color.x, m.color.y, m.color.z);
            pbrShader->setFloat("uMetallic", m.metallic);
            pbrShader->setFloat("uRoughness", m.roughness);
            pbrShader->setFloat("uAO", m.ao);
            pbrShader->setVec3("uEmissiveColor", m.emissiveColor.x, m.emissiveColor.y, m.emissiveColor.z);
            pbrShader->setFloat("uEmissiveIntensity", m.emissiveIntensity);
            pbrShader->setFloat("uAlpha", m.alpha);
            pbrShader->setInt("uAlphaMode", static_cast<int>(m.alphaMode));
            pbrShader->setFloat("uAlphaCutoff", m.alphaCutoff);
            pbrShader->setFloat("uOcclusionStrength", m.occlusionStrength);
            pbrShader->setBool("uUnlit", m.unlit);
            pbrShader->setBool("uHasNormalMap", !m.normalMap.empty());
            pbrShader->setBool("uHasEmissiveMap", !m.emissiveMap.empty());
            pbrShader->setBool("uHasOcclusionMap", !m.occlusionMap.empty());
            pbrShader->setVec2("uUVScale", m.uvScaleX, m.uvScaleY);
            pbrShader->setVec2("uUVOffset", m.uvOffsetX, m.uvOffsetY);
            const bool isWaterMat = (m.albedoMap == "horizon_world_water");
            pbrShader->setInt("uIsWater", isWaterMat ? 1 : 0);
            if (isWaterMat)
            {
                const float wt = static_cast<float>(std::chrono::duration<double>(
                    std::chrono::steady_clock::now().time_since_epoch()).count());
                pbrShader->setFloat("uWaterTime", std::fmod(wt, 628.3185f));
            }

            const unsigned int texIds[7] = {
                resolveTextureId(m.albedoMap, assets, false),
                resolveTextureId(m.normalMap, assets, true),
                resolveTextureId(m.metallicMap, assets, false),
                resolveTextureId(m.roughnessMap, assets, false),
                shadowTexId,
                resolveTextureId(m.emissiveMap, assets, false),
                resolveTextureId(m.occlusionMap, assets, false)
            };
            for (int unit : { 0, 1, 2, 3, 5, 6 })
            {
                if (lastBoundTex[unit] != texIds[unit])
                {
                    glActiveTexture(GL_TEXTURE0 + unit);
                    glBindTexture(GL_TEXTURE_2D, texIds[unit]);
                    lastBoundTex[unit] = texIds[unit];
                }
                else
                {
                    ++lastStats.redundantTexBindsSkipped;
                }
            }

            const bool disableCull = (m.doubleSided || mesh->getType() == MeshType::Plane);
            if (disableCull && settings.enableBackfaceCulling && !settings.wireframeMode) glDisable(GL_CULL_FACE);
            if (gpu.VAO != lastBoundVao)
            {
                glBindVertexArray(gpu.VAO);
                lastBoundVao = gpu.VAO;
            }
            else
            {
                ++lastStats.redundantVaoBindsSkipped;
            }
            glDrawArrays(GL_TRIANGLES, 0, gpu.vertexCount);
            if (disableCull && settings.enableBackfaceCulling && !settings.wireframeMode) glEnable(GL_CULL_FACE);

            ++lastStats.drawCalls;
            lastStats.vertexCount += static_cast<std::size_t>(gpu.vertexCount);
            lastStats.triangleCount += static_cast<std::size_t>(gpu.vertexCount / 3);
        };

        for (const GameObject* obj : opaqueList) drawObject(obj);

        // GPU-instanced environmental batches (trees, grass, rocks, props, buildings) with per-instance frustum culling & real LODs!
        if (settings.enableInstancing && pbrInstancedShader && !world.getInstancedGroups().empty())
        {
            pbrInstancedShader->use();
            pbrInstancedShader->setMat4("uViewProjection", viewProjection.data());
            pbrInstancedShader->setMat4("uLightSpaceMatrix", lightSpace.data());
            pbrInstancedShader->setVec3("uViewPos", camPos.x, camPos.y, camPos.z);
            pbrInstancedShader->setBool("uEnableLighting", settings.enableLighting);
            pbrInstancedShader->setBool("uEnablePBR", settings.enablePBR);
            pbrInstancedShader->setBool("uEnableShadows", settings.enableShadows && shadowFbo.isValid());
            pbrInstancedShader->setBool("uEnableBloom", settings.enableBloom);
            pbrInstancedShader->setFloat("uBloomStrength", settings.bloomStrength);
            pbrInstancedShader->setFloat("uExposure", settings.exposure);
            pbrInstancedShader->setInt("uAlbedoMap", 0);
            pbrInstancedShader->setInt("uNormalMap", 1);
            pbrInstancedShader->setInt("uMetallicMap", 2);
            pbrInstancedShader->setInt("uRoughnessMap", 3);
            pbrInstancedShader->setInt("uShadowMap", 4);
            pbrInstancedShader->setInt("uEmissiveMap", 5);
            pbrInstancedShader->setInt("uOcclusionMap", 6);
            pbrInstancedShader->setInt("uEquirectMap", 7);
            uploadFogAndEnvUniforms(*pbrInstancedShader, world, dirLight, hasDirLight, assets, hasEquirectEnv);
            pbrInstancedShader->setInt("uPointLightCount", static_cast<int>(pointLights.size()));
            for (std::size_t i = 0; i < pointLights.size(); ++i)
            {
                pbrInstancedShader->setVec3(kPointLightPos[i], pointLights[i].position.x, pointLights[i].position.y, pointLights[i].position.z);
                pbrInstancedShader->setVec3(kPointLightCol[i], pointLights[i].color.x, pointLights[i].color.y, pointLights[i].color.z);
                pbrInstancedShader->setFloat(kPointLightInt[i], pointLights[i].intensity);
                pbrInstancedShader->setFloat(kPointLightRng[i], pointLights[i].range);
            }

            const float vegDensity = std::clamp(settings.vegetationDensity, 0.0f, 1.0f);
            const float vegMaxDist = std::max(10.0f, settings.vegetationRenderDistance);

            for (const auto& grpPtr : world.getInstancedGroups())
            {
                if (!grpPtr || !grpPtr->isVisible()) continue;
                const InstancedGroup& grp = *grpPtr;
                const LODGroup& lods = grp.getLODGroup();
                if (!lods.isValid()) continue;

                const bool isVeg = (grp.getCategory() == "trees" || grp.getCategory() == "grass" || grp.getCategory() == "vegetation");
                if (grp.lastLodCache.size() != grp.getInstanceCount())
                    grp.lastLodCache.assign(grp.getInstanceCount(), -1);

                for (int l = 0; l < kMaxLodLevels; ++l) instanceScratch[l].clear();

                const auto& insts = grp.getInstances();
                lastStats.totalInstances += insts.size();
                LODGroup tuned = lods;
                tuned.hysteresis = settings.lodHysteresis;

                for (std::size_t idx = 0; idx < insts.size(); ++idx)
                {
                    const auto& inst = insts[idx];
                    if (!inst.visible) { ++lastStats.culledInstances; continue; }
                    if (isVeg && InstancedGroup::stableDensityHash(idx, grp.getId()) > vegDensity)
                    {
                        ++lastStats.culledInstances;
                        continue;
                    }
                    const Vec3 wc = inst.model.transformPoint(grp.getBaseLocalCenter());
                    const float dist = (wc - camPos).length();
                    if (isVeg && dist > vegMaxDist)
                    {
                        ++lastStats.culledInstances;
                        continue;
                    }
                    const float wr = grp.getBaseLocalRadius() * grp.getInstanceMaxScale(idx);
                    if (settings.enableFrustumCulling && grp.isFrustumCullingEnabled() &&
                        !cameraFrustum.intersectsSphere(wc, wr))
                    {
                        ++lastStats.culledInstances;
                        continue;
                    }

                    int lodIdx = 0;
                    if (settings.enableLOD)
                    {
                        lodIdx = tuned.selectLevel(dist, grp.lastLodCache[idx], settings.lodBias);
                        grp.lastLodCache[idx] = static_cast<std::int8_t>(lodIdx);
                    }
                    if (lodIdx < 0 || lodIdx >= kMaxLodLevels || static_cast<std::size_t>(lodIdx) >= lods.levels.size())
                    {
                        ++lastStats.culledInstances;
                        continue;
                    }

                    InstanceGpuPacket pkt;
                    std::memcpy(pkt.model, inst.model.data(), sizeof(pkt.model));
                    pkt.tintAndPad[0] = inst.colorTint.x;
                    pkt.tintAndPad[1] = inst.colorTint.y;
                    pkt.tintAndPad[2] = inst.colorTint.z;
                    pkt.tintAndPad[3] = 1.0f;
                    instanceScratch[lodIdx].push_back(pkt);
                    ++lastStats.visibleInstances;
                    ++lastStats.lodCounts[lodIdx];
                }

                const Material* boundMat = nullptr;
                for (int l = 0; l < kMaxLodLevels; ++l)
                {
                    const std::size_t cnt = instanceScratch[l].size();
                    if (cnt == 0) continue;
                    const LODLevel& lvl = lods.levels[static_cast<std::size_t>(l)];
                    const auto mesh = lvl.mesh;
                    if (!mesh || mesh->getVertexCount() == 0) continue;

                    const Material& m = lvl.hasMaterialOverride ? lvl.material : grp.getMaterial();
                    if (boundMat != &m)
                    {
                        boundMat = &m;
                        pbrInstancedShader->setVec3("uBaseColor", m.color.x, m.color.y, m.color.z);
                        pbrInstancedShader->setFloat("uMetallic", m.metallic);
                        pbrInstancedShader->setFloat("uRoughness", m.roughness);
                        pbrInstancedShader->setFloat("uAO", m.ao);
                        pbrInstancedShader->setVec3("uEmissiveColor", m.emissiveColor.x, m.emissiveColor.y, m.emissiveColor.z);
                        pbrInstancedShader->setFloat("uEmissiveIntensity", m.emissiveIntensity);
                        pbrInstancedShader->setFloat("uAlpha", m.alpha);
                        pbrInstancedShader->setInt("uAlphaMode", static_cast<int>(m.alphaMode));
                        pbrInstancedShader->setFloat("uAlphaCutoff", m.alphaCutoff);
                        pbrInstancedShader->setFloat("uOcclusionStrength", m.occlusionStrength);
                        pbrInstancedShader->setBool("uUnlit", m.unlit);
                        pbrInstancedShader->setBool("uHasNormalMap", !m.normalMap.empty());
                        pbrInstancedShader->setBool("uHasEmissiveMap", !m.emissiveMap.empty());
                        pbrInstancedShader->setBool("uHasOcclusionMap", !m.occlusionMap.empty());
                        pbrInstancedShader->setVec2("uUVScale", m.uvScaleX, m.uvScaleY);
                        pbrInstancedShader->setVec2("uUVOffset", m.uvOffsetX, m.uvOffsetY);

                        const unsigned int texIds[7] = {
                            resolveTextureId(m.albedoMap, assets, false),
                            resolveTextureId(m.normalMap, assets, true),
                            resolveTextureId(m.metallicMap, assets, false),
                            resolveTextureId(m.roughnessMap, assets, false),
                            shadowTexId,
                            resolveTextureId(m.emissiveMap, assets, false),
                            resolveTextureId(m.occlusionMap, assets, false)
                        };
                        for (int unit : { 0, 1, 2, 3, 5, 6 })
                        {
                            if (lastBoundTex[unit] != texIds[unit])
                            {
                                glActiveTexture(GL_TEXTURE0 + unit);
                                glBindTexture(GL_TEXTURE_2D, texIds[unit]);
                                lastBoundTex[unit] = texIds[unit];
                            }
                            else
                            {
                                ++lastStats.redundantTexBindsSkipped;
                            }
                        }

                        if (settings.enableBackfaceCulling && !settings.wireframeMode)
                        {
                            if (m.doubleSided) glDisable(GL_CULL_FACE);
                            else glEnable(GL_CULL_FACE);
                        }
                    }

                    const MeshGPU& gpu = getOrUploadMesh(mesh);
                    const std::uint64_t key = (grp.getId() << 4) | static_cast<std::uint64_t>(l);
                    InstanceBufferGPU& ibuf = instanceBuffers[key];
                    ensureInstanceBuffer(ibuf, instanceScratch[l]);
                    bindInstanceAttributes(gpu.VAO, ibuf.VBO);
                    glDrawArraysInstanced(GL_TRIANGLES, 0, gpu.vertexCount, static_cast<GLsizei>(cnt));
                    lastBoundVao = gpu.VAO;

                    ++lastStats.drawCalls;
                    ++lastStats.instancedDrawCalls;
                    lastStats.vertexCount += static_cast<std::size_t>(gpu.vertexCount) * cnt;
                    lastStats.triangleCount += static_cast<std::size_t>(gpu.vertexCount / 3) * cnt;
                }
                if (settings.enableBackfaceCulling && !settings.wireframeMode) glEnable(GL_CULL_FACE);
            }

            // Switch back to ordinary PBR shader for any subsequent transparent objects!
            pbrShader->use();
        }

        if (!transparentList.empty())
        {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            for (const GameObject* obj : transparentList) drawObject(obj);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        glBindVertexArray(0);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        if (gizmo)
        {
            renderGizmoOverlay(world, viewProjection, *gizmo);
        }

        // Optional transient debug wireframe lines (e.g. vehicle suspension rays, forces, chassis box).
        if (!debugLines.empty() && lineShader && dynLineVAO && dynLineVBO)
        {
            std::vector<LineVertex> dverts;
            dverts.reserve(debugLines.size() * 2);
            for (const auto& dl : debugLines)
            {
                dverts.push_back(LineVertex{ dl.start.x, dl.start.y, dl.start.z, dl.color.x, dl.color.y, dl.color.z });
                dverts.push_back(LineVertex{ dl.end.x, dl.end.y, dl.end.z, dl.color.x, dl.color.y, dl.color.z });
            }
            const std::size_t bytes = dverts.size() * sizeof(LineVertex);
            glBindBuffer(GL_ARRAY_BUFFER, dynLineVBO);
            if (bytes > dynLineCapacity)
            {
                glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(bytes), dverts.data(), GL_DYNAMIC_DRAW);
                dynLineCapacity = bytes;
            }
            else
            {
                glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), dverts.data());
            }
            glDisable(GL_DEPTH_TEST);
            lineShader->use();
            lineShader->setMat4("uViewProjection", viewProjection.data());
            glBindVertexArray(dynLineVAO);
            glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(dverts.size()));
            glEnable(GL_DEPTH_TEST);
            lastBoundVao = dynLineVAO;
        }

        gpuTimers.endPass(GpuPass::Main);
        lastStats.cpuSubmitMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - cpuSubmitStart
        ).count();

        // Populate exact cache counts, estimated GPU memory bytes, and honest async GPU timings.
        lastStats.meshCacheCount = meshCache.size();
        std::uint64_t estMeshBytes = 0;
        for (const auto& entry : meshCache) estMeshBytes += entry.second.estimatedBytes;
        lastStats.estimatedMeshBytes = estMeshBytes;

        lastStats.textureCacheCount = textureCache.size();
        std::uint64_t estTexBytes = 0;
        for (const auto& entry : textureCache)
        {
            if (entry.second && entry.second->isValid())
            {
                const std::uint64_t w = static_cast<std::uint64_t>(entry.second->getWidth());
                const std::uint64_t h = static_cast<std::uint64_t>(entry.second->getHeight());
                // RGBA8 + ~1/3 mipmap pyramid estimate.
                estTexBytes += (w * h * 4ull * 4ull) / 3ull;
            }
        }
        lastStats.estimatedTextureBytes = estTexBytes;

        lastStats.gpuTimerSupported = gpuTimers.isSupported();
        lastStats.gpuSampleValid = gpuTimers.hasValidSample(GpuPass::Main);
        lastStats.gpuShadowMs = gpuTimers.hasValidSample(GpuPass::Shadow) ? gpuTimers.getPassMs(GpuPass::Shadow) : 0.0;
        lastStats.gpuMainMs = gpuTimers.hasValidSample(GpuPass::Main) ? gpuTimers.getPassMs(GpuPass::Main) : 0.0;
        lastStats.gpuFrameMs = (settings.enableShadows && gpuTimers.hasValidSample(GpuPass::Shadow) ? lastStats.gpuShadowMs : 0.0)
                             + lastStats.gpuMainMs;
    }

    void Renderer::setDebugLines(const std::vector<DebugLine>& lines)
    {
        debugLines = lines;
    }

    void Renderer::clearDebugLines()
    {
        debugLines.clear();
    }

    void Renderer::destroy()
    {
        gpuTimers.destroy();
        for (auto& entry : meshCache)
        {
            if (entry.second.VBO) glDeleteBuffers(1, &entry.second.VBO);
            if (entry.second.VAO) glDeleteVertexArrays(1, &entry.second.VAO);
        }
        destroyInstanceBuffers();
        meshCache.clear();
        previewMeshes.clear();
        textureCache.clear();
        defaultWhiteTex.reset();
        defaultNormalTex.reset();
        shadowFbo.destroy();
        destroyAuxResources();
        pbrShader.reset();
        pbrInstancedShader.reset();
        shadowShader.reset();
        shadowInstancedShader.reset();
        skyboxShader.reset();
        lineShader.reset();
        initialized = false;
    }

    GraphicsSettings& Renderer::getGraphicsSettings() noexcept { return settings; }
    const GraphicsSettings& Renderer::getGraphicsSettings() const noexcept { return settings; }
    const RenderStats& Renderer::getLastRenderStats() const noexcept { return lastStats; }
    unsigned int Renderer::getShadowMapTexture() const noexcept { return shadowFbo.getDepthTexture(); }
    bool Renderer::isGpuTimerSupported() const noexcept { return gpuTimers.isSupported(); }
    const std::string& Renderer::getGpuRendererName() const noexcept { return gpuRendererName; }
}
