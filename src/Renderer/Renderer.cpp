#include "horizon/Renderer.hpp"
#include "horizon/Core/Version.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <string>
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
        };

        struct LineVertex
        {
            float x, y, z;
            float r, g, b;
        };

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
            uniform vec2 uUVScale;
            uniform vec2 uUVOffset;

            out vec3 vWorldPos;
            out vec3 vNormal;
            out vec2 vUV;
            out vec4 vLightSpacePos;

            void main()
            {
                vec4 worldPos = uModel * vec4(aPosition, 1.0);
                vWorldPos = worldPos.xyz;
                vNormal = normalize(uNormalMatrix * aNormal);
                vUV = aTexCoord * uUVScale + uUVOffset;
                vLightSpacePos = uLightSpaceMatrix * worldPos;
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
            };

            in vec3 vWorldPos;
            in vec3 vNormal;
            in vec2 vUV;
            in vec4 vLightSpacePos;

            uniform vec3 uViewPos;
            uniform vec3 uBaseColor;
            uniform float uMetallic;
            uniform float uRoughness;
            uniform float uAO;
            uniform vec3 uEmissiveColor;
            uniform float uEmissiveIntensity;
            uniform float uAlpha;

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
            uniform int uHasNormalMap;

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
                vec3 T = normalize(Q1 * st2.t - Q2 * st1.t);
                vec3 B = -normalize(cross(N, T));
                if (length(T) < 0.0001 || isnan(T.x)) return N;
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

                float bias = max(0.004 * (1.0 - dot(N, L)), 0.0008);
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
                vec3 albedo = uBaseColor * texture(uAlbedoMap, vUV).rgb;
                if (uEnableLighting == 0 || uUnlit != 0)
                {
                    vec3 unlitCol = albedo + uEmissiveColor * uEmissiveIntensity;
                    FragColor = vec4(clamp(unlitCol, 0.0, 1.0), uAlpha);
                    return;
                }

                vec3 N = normalize(vNormal);
                if (uHasNormalMap != 0)
                {
                    N = perturbNormal(N, vWorldPos, vUV);
                }
                vec3 V = normalize(uViewPos - vWorldPos);

                float metallic = clamp(uMetallic * texture(uMetallicMap, vUV).r, 0.0, 1.0);
                float roughness = clamp(uRoughness * texture(uRoughnessMap, vUV).r, 0.05, 1.0);
                vec3 albedoLinear = pow(max(albedo, vec3(0.0)), vec3(2.2));
                vec3 F0 = mix(vec3(0.04), albedoLinear, metallic);

                // Environment hemisphere irradiance.
                float hemi = N.y * 0.5 + 0.5;
                vec3 envColor = mix(uSkyGround, uSkyZenith, hemi);
                vec3 ambient = (envColor * 0.45 + uSceneAmbientColor * uSceneAmbientIntensity) * albedoLinear * uAO;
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
                    vec3 radiance = uPointLights[i].color * uPointLights[i].intensity * att * 2.4;
                    if (uEnablePBR != 0)
                        Lo += evalPBR(L, V, N, albedoLinear, metallic, roughness, F0, radiance);
                    else
                    {
                        float diff = max(dot(N, L), 0.0);
                        Lo += diff * albedoLinear * radiance * 0.45;
                    }
                }

                vec3 emissive = uEmissiveColor * uEmissiveIntensity;
                vec3 hdr = (ambient + Lo) * uExposure + emissive;
                if (uEnableBloom != 0)
                {
                    float lum = dot(hdr, vec3(0.2126, 0.7152, 0.0722));
                    float bloomAmt = max(0.0, lum - 0.85) * uBloomStrength;
                    hdr += hdr * bloomAmt;
                }

                vec3 mapped = acesTonemap(hdr);
                mapped = pow(mapped, vec3(1.0 / 2.2));
                FragColor = vec4(mapped, uAlpha);
            }
        )";

        const std::string shadowVert = R"(
            #version 330 core
            layout (location = 0) in vec3 aPosition;
            uniform mat4 uLightSpaceMatrix;
            uniform mat4 uModel;
            void main()
            {
                gl_Position = uLightSpaceMatrix * uModel * vec4(aPosition, 1.0);
            }
        )";
        const std::string shadowFrag = R"(
            #version 330 core
            void main() {}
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
            in vec2 vNdc;
            uniform vec3 uSkyZenith;
            uniform vec3 uSkyHorizon;
            uniform vec3 uSkyGround;
            uniform vec3 uSunDir;
            uniform int uHasSun;
            out vec4 FragColor;
            void main()
            {
                float y = clamp(vNdc.y * 0.5 + 0.5, 0.0, 1.0);
                vec3 col = y > 0.45
                    ? mix(uSkyHorizon, uSkyZenith, smoothstep(0.45, 1.0, y))
                    : mix(uSkyGround, uSkyHorizon, smoothstep(0.0, 0.45, y));
                if (uHasSun != 0)
                {
                    vec2 sunScreen = vec2(-uSunDir.x * 0.6, clamp(-uSunDir.y * 0.7, 0.15, 0.85));
                    float d = length(vNdc - sunScreen);
                    col += vec3(0.95, 0.78, 0.48) * smoothstep(0.28, 0.0, d) * 0.22;
                }
                FragColor = vec4(col, 1.0);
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
        shadowShader = std::make_unique<Shader>();
        skyboxShader = std::make_unique<Shader>();
        lineShader = std::make_unique<Shader>();

        if (!pbrShader->create(pbrVert, pbrFrag) ||
            !shadowShader->create(shadowVert, shadowFrag) ||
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
                if (!data || !data->isValid())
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
        if (!data || !data->isValid())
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
            if (cached->second->getUploadedGeneration() == data->generation)
            {
                return cached->second->id();
            }
            cached->second->upload(*data, true);
            return cached->second->id();
        }

        auto gpuTex = std::make_unique<GpuTexture>();
        if (!gpuTex->upload(*data, true)) return fallback;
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

        pbrShader->setVec3("uBaseColor", material.color.x, material.color.y, material.color.z);
        pbrShader->setFloat("uMetallic", material.metallic);
        pbrShader->setFloat("uRoughness", material.roughness);
        pbrShader->setFloat("uAO", material.ao);
        pbrShader->setVec3("uEmissiveColor", material.emissiveColor.x, material.emissiveColor.y, material.emissiveColor.z);
        pbrShader->setFloat("uEmissiveIntensity", material.emissionEnabled ? material.emissiveIntensity : 0.0f);
        pbrShader->setFloat("uAlpha", material.alpha);
        pbrShader->setBool("uUnlit", material.unlit);
        pbrShader->setBool("uHasNormalMap", !material.normalMap.empty());

        pbrShader->setInt("uAlbedoMap", 0);
        pbrShader->setInt("uNormalMap", 1);
        pbrShader->setInt("uMetallicMap", 2);
        pbrShader->setInt("uRoughnessMap", 3);
        pbrShader->setInt("uShadowMap", 4);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.albedoMap, assets, false));
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.normalMap, assets, true));
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.metallicMap, assets, false));
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, resolveTextureId(material.roughnessMap, assets, false));
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, defaultWhiteTex->id());

        const bool useBlend = material.transparent || material.alpha < 0.99f;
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

    void Renderer::renderShadowPass(const Camera& camera, const World& world, const Light& dirLight, Mat4& outLightSpaceMatrix)
    {
        // Fit shadow frustum around the camera's forward focus point and snap to texel increments
        // to handle scenes away from origin and eliminate shadow shimmering during camera motion.
        const float* cp = camera.getPosition();
        const float* cf = camera.getFront();
        const float shadowRadius = 18.0f;
        Vec3 focus(cp[0] + cf[0] * 10.0f, cp[1] + cf[1] * 10.0f, cp[2] + cf[2] * 10.0f);
        const Vec3 dir = dirLight.direction.normalized();
        if (settings.shadowMapSize > 0)
        {
            const float worldUnitsPerTexel = (shadowRadius * 2.0f) / static_cast<float>(settings.shadowMapSize);
            focus.x = std::floor(focus.x / worldUnitsPerTexel) * worldUnitsPerTexel;
            focus.y = std::floor(focus.y / worldUnitsPerTexel) * worldUnitsPerTexel;
            focus.z = std::floor(focus.z / worldUnitsPerTexel) * worldUnitsPerTexel;
        }
        const Vec3 lightPos = focus - dir * 24.0f;
        const Mat4 lightView = Mat4::lookAt(lightPos, focus, Vec3(0.0f, 1.0f, 0.0f));
        const Mat4 lightProj = Mat4::orthographic(-shadowRadius, shadowRadius, -shadowRadius, shadowRadius, 1.0f, 60.0f);
        outLightSpaceMatrix = Mat4::multiply(lightProj, lightView);

        if (!settings.enableShadows || settings.shadowMapSize <= 0 || !shadowShader) return;

        if (!shadowFbo.isValid() || shadowFbo.getWidth() != settings.shadowMapSize)
        {
            shadowFbo.createDepthOnly(settings.shadowMapSize, settings.shadowMapSize);
        }
        if (!shadowFbo.isValid()) return;

        shadowFbo.bind();
        glClear(GL_DEPTH_BUFFER_BIT);
        glCullFace(GL_FRONT);

        gpuTimers.beginPass(GpuPass::Shadow);
        shadowShader->use();
        shadowShader->setMat4("uLightSpaceMatrix", outLightSpaceMatrix.data());

        unsigned int lastShadowVao = 0;
        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible() || obj->getMaterial().transparent) continue;
            auto mesh = obj->getMesh();
            if (!mesh || mesh->getVertexCount() == 0) continue;
            const MeshGPU& gpu = getOrUploadMesh(mesh);
            const Mat4 model = world.getWorldModelMatrix(*obj);
            shadowShader->setMat4("uModel", model.data());
            if (gpu.VAO != lastShadowVao)
            {
                glBindVertexArray(gpu.VAO);
                lastShadowVao = gpu.VAO;
            }
            glDrawArrays(GL_TRIANGLES, 0, gpu.vertexCount);
        }
        gpuTimers.endPass(GpuPass::Shadow);

        glCullFace(GL_BACK);
        shadowFbo.unbind();
    }

    void Renderer::renderSkybox(const Mat4&, const Mat4&, const Vec3& dirLightDir, bool hasDirLight)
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
            renderShadowPass(camera, world, dirLight, lightSpace);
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
            else if (l.type == LightType::Point)
            {
                if (static_cast<int>(pointLights.size()) < pointLimit)
                {
                    pointLights.push_back(PointLightGPU{ world.getWorldPosition(*obj), l.color, l.intensity, l.range });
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

        // Check if rendering directly (not via renderToFramebuffer); compute lightSpace matrix.
        Mat4 lightSpace = Mat4::identity();
        if (settings.enableLighting && settings.enableShadows && hasDirLight)
        {
            int boundFbo = 0;
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFbo);
            if (boundFbo == 0)
            {
                renderShadowPass(camera, world, dirLight, lightSpace);
                glViewport(0, 0, width, height);
            }
            else
            {
                const float* cp = camera.getPosition();
                const float* cf = camera.getFront();
                const float shadowRadius = 18.0f;
                Vec3 focus(cp[0] + cf[0] * 10.0f, cp[1] + cf[1] * 10.0f, cp[2] + cf[2] * 10.0f);
                if (settings.shadowMapSize > 0)
                {
                    const float texel = (shadowRadius * 2.0f) / static_cast<float>(settings.shadowMapSize);
                    focus.x = std::floor(focus.x / texel) * texel;
                    focus.y = std::floor(focus.y / texel) * texel;
                    focus.z = std::floor(focus.z / texel) * texel;
                }
                const Vec3 dir = dirLight.direction.normalized();
                const Mat4 lv = Mat4::lookAt(focus - dir * 24.0f, focus, Vec3(0,1,0));
                const Mat4 lp = Mat4::orthographic(-shadowRadius, shadowRadius, -shadowRadius, shadowRadius, 1.0f, 60.0f);
                lightSpace = Mat4::multiply(lp, lv);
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
        renderSkybox(view, projection, dirLight.direction.normalized(), hasDirLight);

        // Grid & axes pass.
        if (lineShader && (settings.showGrid || settings.showAxes))
        {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            lineShader->use();
            lineShader->setMat4("uViewProjection", viewProjection.data());
            if (settings.showGrid && gridVAO) { glBindVertexArray(gridVAO); glDrawArrays(GL_LINES, 0, gridVertexCount); }
            if (settings.showAxes && axesVAO) { glBindVertexArray(axesVAO); glDrawArrays(GL_LINES, 0, axesVertexCount); }
        }

        // Partition opaque & transparent drawables.
        std::vector<const GameObject*> opaqueList;
        std::vector<const GameObject*> transparentList;
        const float* cp = camera.getPosition();
        const Vec3 camPos(cp[0], cp[1], cp[2]);

        for (const auto& obj : world.getObjects())
        {
            if (!obj || !obj->isVisible()) continue;
            ++lastStats.visibleObjectCount;
            if (!obj->getMesh() || obj->getMesh()->getVertexCount() == 0) continue;
            if (obj->getMaterial().transparent || obj->getMaterial().alpha < 0.99f)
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

        pbrShader->setInt("uAlbedoMap", 0);
        pbrShader->setInt("uNormalMap", 1);
        pbrShader->setInt("uMetallicMap", 2);
        pbrShader->setInt("uRoughnessMap", 3);
        pbrShader->setInt("uShadowMap", 4);

        glActiveTexture(GL_TEXTURE4);
        const unsigned int shadowTexId = shadowFbo.isValid() ? shadowFbo.getDepthTexture() : defaultWhiteTex->id();
        glBindTexture(GL_TEXTURE_2D, shadowTexId);

        // Per-frame GL state caches to skip redundant texture & VAO binds.
        unsigned int lastBoundTex[5] = { 0, 0, 0, 0, shadowTexId };
        unsigned int lastBoundVao = 0;

        const auto& sl = world.getLightingSettings();
        pbrShader->setVec3("uSceneAmbientColor", sl.ambientColor.x, sl.ambientColor.y, sl.ambientColor.z);
        pbrShader->setFloat("uSceneAmbientIntensity", sl.ambientIntensity);
        pbrShader->setVec3("uSkyZenith", settings.skyZenith[0], settings.skyZenith[1], settings.skyZenith[2]);
        pbrShader->setVec3("uSkyGround", settings.skyGround[0], settings.skyGround[1], settings.skyGround[2]);

        pbrShader->setBool("uHasDirLight", hasDirLight);
        if (hasDirLight)
        {
            pbrShader->setVec3("uDirLightDirection", dirLight.direction.x, dirLight.direction.y, dirLight.direction.z);
            pbrShader->setVec3("uDirLightColor", dirLight.color.x, dirLight.color.y, dirLight.color.z);
            pbrShader->setFloat("uDirLightIntensity", dirLight.intensity);
        }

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
        pbrShader->setInt("uPointLightCount", static_cast<int>(pointLights.size()));
        for (std::size_t i = 0; i < pointLights.size(); ++i)
        {
            pbrShader->setVec3(kPointLightPos[i], pointLights[i].position.x, pointLights[i].position.y, pointLights[i].position.z);
            pbrShader->setVec3(kPointLightCol[i], pointLights[i].color.x, pointLights[i].color.y, pointLights[i].color.z);
            pbrShader->setFloat(kPointLightInt[i], pointLights[i].intensity);
            pbrShader->setFloat(kPointLightRng[i], pointLights[i].range);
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
            pbrShader->setBool("uUnlit", m.unlit);
            pbrShader->setBool("uHasNormalMap", !m.normalMap.empty());
            pbrShader->setVec2("uUVScale", m.uvScaleX, m.uvScaleY);
            pbrShader->setVec2("uUVOffset", m.uvOffsetX, m.uvOffsetY);

            const unsigned int texIds[4] = {
                resolveTextureId(m.albedoMap, assets, false),
                resolveTextureId(m.normalMap, assets, true),
                resolveTextureId(m.metallicMap, assets, false),
                resolveTextureId(m.roughnessMap, assets, false)
            };
            for (int unit = 0; unit < 4; ++unit)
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

            const bool isPlane = (mesh->getType() == MeshType::Plane);
            if (isPlane && settings.enableBackfaceCulling && !settings.wireframeMode) glDisable(GL_CULL_FACE);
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
            if (isPlane && settings.enableBackfaceCulling && !settings.wireframeMode) glEnable(GL_CULL_FACE);

            ++lastStats.drawCalls;
            lastStats.vertexCount += static_cast<std::size_t>(gpu.vertexCount);
            lastStats.triangleCount += static_cast<std::size_t>(gpu.vertexCount / 3);
        };

        for (const GameObject* obj : opaqueList) drawObject(obj);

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

        gpuTimers.endPass(GpuPass::Main);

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

    void Renderer::destroy()
    {
        gpuTimers.destroy();
        for (auto& entry : meshCache)
        {
            if (entry.second.VBO) glDeleteBuffers(1, &entry.second.VBO);
            if (entry.second.VAO) glDeleteVertexArrays(1, &entry.second.VAO);
        }
        meshCache.clear();
        previewMeshes.clear();
        textureCache.clear();
        defaultWhiteTex.reset();
        defaultNormalTex.reset();
        shadowFbo.destroy();
        destroyAuxResources();
        pbrShader.reset();
        shadowShader.reset();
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
