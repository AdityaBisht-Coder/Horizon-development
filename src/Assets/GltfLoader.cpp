#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include "horizon/Assets/GltfLoader.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace horizon
{
    namespace
    {
        constexpr std::size_t kMaxVertices = 1'000'000;
        constexpr std::size_t kMaxIndices = 3'000'000;

        bool isFiniteVec3(const Vec3& v) noexcept
        {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        }

        Vec3 transformPoint(const float m[16], const Vec3& p) noexcept
        {
            return Vec3(
                m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
                m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]
            );
        }

        Vec3 transformNormal(const float m[16], const Vec3& n) noexcept
        {
            Vec3 r(
                m[0] * n.x + m[4] * n.y + m[8] * n.z,
                m[1] * n.x + m[5] * n.y + m[9] * n.z,
                m[2] * n.x + m[6] * n.y + m[10] * n.z
            );
            const float len = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z);
            if (len > 1e-6f)
            {
                r.x /= len; r.y /= len; r.z /= len;
            }
            else
            {
                r = Vec3(0.0f, 1.0f, 0.0f);
            }
            return r;
        }

        void computeFlatNormals(std::vector<Vertex>& verts)
        {
            for (std::size_t i = 0; i + 2 < verts.size(); i += 3)
            {
                const Vec3 p0(verts[i + 0].px, verts[i + 0].py, verts[i + 0].pz);
                const Vec3 p1(verts[i + 1].px, verts[i + 1].py, verts[i + 1].pz);
                const Vec3 p2(verts[i + 2].px, verts[i + 2].py, verts[i + 2].pz);
                const Vec3 e1 = p1 - p0;
                const Vec3 e2 = p2 - p0;
                Vec3 n(
                    e1.y * e2.z - e1.z * e2.y,
                    e1.z * e2.x - e1.x * e2.z,
                    e1.x * e2.y - e1.y * e2.x
                );
                const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                if (len > 1e-6f) { n.x /= len; n.y /= len; n.z /= len; }
                else n = Vec3(0.0f, 1.0f, 0.0f);
                verts[i + 0].nx = n.x; verts[i + 0].ny = n.y; verts[i + 0].nz = n.z;
                verts[i + 1].nx = n.x; verts[i + 1].ny = n.y; verts[i + 1].nz = n.z;
                verts[i + 2].nx = n.x; verts[i + 2].ny = n.y; verts[i + 2].nz = n.z;
            }
        }

        float linearToSRGBChannel(float c) noexcept
        {
            const float clamped = std::clamp(c, 0.0f, 1.0f);
            if (clamped <= 0.0031308f) return clamped * 12.92f;
            return 1.055f * std::pow(clamped, 1.0f / 2.4f) - 0.055f;
        }

        Vec3 linearToSRGB(const Vec3& c) noexcept
        {
            return Vec3(linearToSRGBChannel(c.x), linearToSRGBChannel(c.y), linearToSRGBChannel(c.z));
        }

        // Exact decomposition matching Mat4::fromTRS = T * Rz * Ry * Rx * S.
        void decomposeMatrixToHorizonTRS(
            const float m[16],
            Vec3& outPos,
            Vec3& outRotDeg,
            Vec3& outScale
        ) noexcept
        {
            outPos = Vec3(m[12], m[13], m[14]);

            Vec3 c0(m[0], m[1], m[2]);
            Vec3 c1(m[4], m[5], m[6]);
            Vec3 c2(m[8], m[9], m[10]);

            float sx = c0.length();
            float sy = c1.length();
            float sz = c2.length();

            const float det = c0.dot(c1.cross(c2));
            if (det < 0.0f)
            {
                sx = -sx;
            }

            if (std::fabs(sx) > 1e-7f) { c0.x /= sx; c0.y /= sx; c0.z /= sx; }
            else { c0 = Vec3(1.0f, 0.0f, 0.0f); sx = 1.0f; }
            if (std::fabs(sy) > 1e-7f) { c1.x /= sy; c1.y /= sy; c1.z /= sy; }
            else { c1 = Vec3(0.0f, 1.0f, 0.0f); sy = 1.0f; }
            if (std::fabs(sz) > 1e-7f) { c2.x /= sz; c2.y /= sz; c2.z /= sz; }
            else { c2 = Vec3(0.0f, 0.0f, 1.0f); sz = 1.0f; }

            // Re-orthonormalize (Gram-Schmidt) to keep shear from distorting Euler extraction.
            const float d01 = c0.dot(c1);
            c1 = (c1 - c0 * d01);
            if (c1.lengthSquared() > 1e-10f) c1 = c1.normalized();
            else c1 = Vec3(0.0f, 1.0f, 0.0f);
            c2 = c0.cross(c1);
            if (c2.lengthSquared() > 1e-10f) c2 = c2.normalized();
            else c2 = Vec3(0.0f, 0.0f, 1.0f);

            // R = Rz(rz) * Ry(ry) * Rx(rx):
            //   r20 = c0.z = -sin(ry)
            //   r21 = c1.z = cos(ry) * sin(rx)
            //   r22 = c2.z = cos(ry) * cos(rx)
            //   r10 = c0.y = sin(rz) * cos(ry)
            //   r00 = c0.x = cos(rz) * cos(ry)
            const float sinY = std::clamp(-c0.z, -1.0f, 1.0f);
            const float ry = std::asin(sinY);
            const float cosY = std::cos(ry);
            float rx = 0.0f;
            float rz = 0.0f;
            if (std::fabs(cosY) > 1e-5f)
            {
                rx = std::atan2(c1.z, c2.z);
                rz = std::atan2(c0.y, c0.x);
            }
            else
            {
                // Gimbal lock: set rz = 0 and fold angle into rx using r11=c1.y, r12=c2.y.
                rz = 0.0f;
                rx = std::atan2(-c2.y, c1.y);
            }

            constexpr float kRadToDeg = 57.29577951308232f;
            outRotDeg = Vec3(rx * kRadToDeg, ry * kRadToDeg, rz * kRadToDeg);
            outScale = Vec3(sx, sy, sz);
        }

        void extractNodeLocalTRS(const cgltf_node* node, Vec3& outPos, Vec3& outRotDeg, Vec3& outScale) noexcept
        {
            float localMat[16];
            cgltf_node_transform_local(node, localMat);
            decomposeMatrixToHorizonTRS(localMat, outPos, outRotDeg, outScale);
        }

        // Spec-Gloss -> Metallic-Roughness factor conversion (Khronos reference heuristic).
        float solveMetallicFromSpecGloss(float diffuseLum, float specularLum) noexcept
        {
            constexpr float kDielectricSpec = 0.04f;
            if (specularLum < kDielectricSpec) return 0.0f;
            const float a = kDielectricSpec;
            const float b = diffuseLum * (1.0f - kDielectricSpec) / (1.0f - a) + specularLum - 2.0f * kDielectricSpec;
            const float c = kDielectricSpec - specularLum;
            const float d = std::max(b * b - 4.0f * a * c, 0.0f);
            return std::clamp((-b + std::sqrt(d)) / (2.0f * a), 0.0f, 1.0f);
        }

        bool decodeBase64(const std::string& input, std::vector<std::uint8_t>& out)
        {
            static const int kTable[256] = {
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
                52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
                -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
                15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
                -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
                41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
            };
            out.clear();
            out.reserve((input.size() * 3) / 4);
            int val = 0;
            int valb = -8;
            for (unsigned char c : input)
            {
                if (c == '=') break;
                const int d = kTable[c];
                if (d == -1) continue;
                val = (val << 6) + d;
                valb += 6;
                if (valb >= 0)
                {
                    out.push_back(static_cast<std::uint8_t>((val >> valb) & 0xFF));
                    valb -= 8;
                }
            }
            return !out.empty();
        }

        int imageIndexOf(const cgltf_data* data, const cgltf_image* img) noexcept
        {
            if (!data || !img || !data->images) return -1;
            const std::ptrdiff_t diff = img - data->images;
            if (diff < 0 || static_cast<cgltf_size>(diff) >= data->images_count) return -1;
            return static_cast<int>(diff);
        }

        GltfMaterialInfo extractMaterial(const cgltf_data* data, const cgltf_material* mat, std::vector<std::string>& warnings)
        {
            GltfMaterialInfo info;
            if (!mat) return info;
            if (mat->name) info.name = mat->name;

            info.doubleSided = (mat->double_sided != 0);
            if (mat->alpha_mode == cgltf_alpha_mode_mask)
            {
                info.alphaMode = AlphaMode::Mask;
                info.alphaCutoff = std::clamp(mat->alpha_cutoff, 0.0f, 1.0f);
            }
            else if (mat->alpha_mode == cgltf_alpha_mode_blend)
            {
                info.alphaMode = AlphaMode::Blend;
            }
            else
            {
                info.alphaMode = AlphaMode::Opaque;
            }

            if (mat->has_pbr_metallic_roughness)
            {
                const auto& mr = mat->pbr_metallic_roughness;
                // Convert linear glTF baseColorFactor to sRGB to match Horizon Material convention.
                info.baseColor = linearToSRGB(Vec3(mr.base_color_factor[0], mr.base_color_factor[1], mr.base_color_factor[2]));
                info.alpha = std::clamp(mr.base_color_factor[3], 0.0f, 1.0f);
                info.metallic = std::clamp(mr.metallic_factor, 0.0f, 1.0f);
                info.roughness = std::clamp(mr.roughness_factor, 0.05f, 1.0f);
                if (mr.base_color_texture.texture && mr.base_color_texture.texture->image)
                {
                    info.baseColorImageIndex = imageIndexOf(data, mr.base_color_texture.texture->image);
                    info.baseColorTexCoord = static_cast<int>(mr.base_color_texture.texcoord);
                    if (mr.base_color_texture.texture->image->uri &&
                        std::string(mr.base_color_texture.texture->image->uri).rfind("data:", 0) != 0)
                    {
                        info.baseColorTextureUri = mr.base_color_texture.texture->image->uri;
                    }
                }
                if (mr.metallic_roughness_texture.texture && mr.metallic_roughness_texture.texture->image)
                {
                    info.metallicRoughnessImageIndex = imageIndexOf(data, mr.metallic_roughness_texture.texture->image);
                    if (mr.metallic_roughness_texture.texture->image->uri &&
                        std::string(mr.metallic_roughness_texture.texture->image->uri).rfind("data:", 0) != 0)
                    {
                        info.metallicRoughnessTextureUri = mr.metallic_roughness_texture.texture->image->uri;
                    }
                }
            }
            else if (mat->has_pbr_specular_glossiness)
            {
                const auto& sg = mat->pbr_specular_glossiness;
                const Vec3 diffLin(sg.diffuse_factor[0], sg.diffuse_factor[1], sg.diffuse_factor[2]);
                const float diffLum = 0.2126f * diffLin.x + 0.7152f * diffLin.y + 0.0722f * diffLin.z;
                const float specLum = 0.2126f * sg.specular_factor[0] + 0.7152f * sg.specular_factor[1] + 0.0722f * sg.specular_factor[2];

                info.baseColor = linearToSRGB(diffLin);
                info.alpha = std::clamp(sg.diffuse_factor[3], 0.0f, 1.0f);
                // Sketchfab SpecGloss exports specularFactor=[1,1,1] purely as a texture multiplier;
                // without sampling RGB specular metalness, treat textured SpecGloss materials as dielectric
                // so concrete walls/roofs do not turn into mirrors.
                info.metallic = (sg.specular_glossiness_texture.texture != nullptr)
                    ? 0.0f
                    : solveMetallicFromSpecGloss(diffLum, specLum);
                info.roughness = std::clamp(1.0f - sg.glossiness_factor, 0.05f, 1.0f);
                info.convertedFromSpecGloss = true;

                if (sg.diffuse_texture.texture && sg.diffuse_texture.texture->image)
                {
                    info.baseColorImageIndex = imageIndexOf(data, sg.diffuse_texture.texture->image);
                    info.baseColorTexCoord = static_cast<int>(sg.diffuse_texture.texcoord);
                    if (sg.diffuse_texture.texture->image->uri &&
                        std::string(sg.diffuse_texture.texture->image->uri).rfind("data:", 0) != 0)
                    {
                        info.baseColorTextureUri = sg.diffuse_texture.texture->image->uri;
                    }
                }
                if (sg.specular_glossiness_texture.texture && sg.specular_glossiness_texture.texture->image)
                {
                    info.specularGlossinessImageIndex = imageIndexOf(data, sg.specular_glossiness_texture.texture->image);
                }
                warnings.push_back(
                    "Material '" + (info.name.empty() ? std::string("<unnamed>") : info.name) +
                    "' uses KHR_materials_pbrSpecularGlossiness; converted diffuse/glossiness to metallic-roughness."
                );
            }

            if (mat->normal_texture.texture && mat->normal_texture.texture->image)
            {
                info.normalImageIndex = imageIndexOf(data, mat->normal_texture.texture->image);
                info.normalTexCoord = static_cast<int>(mat->normal_texture.texcoord);
                if (mat->normal_texture.texture->image->uri &&
                    std::string(mat->normal_texture.texture->image->uri).rfind("data:", 0) != 0)
                {
                    info.normalTextureUri = mat->normal_texture.texture->image->uri;
                }
            }

            if (mat->occlusion_texture.texture && mat->occlusion_texture.texture->image)
            {
                info.occlusionImageIndex = imageIndexOf(data, mat->occlusion_texture.texture->image);
                info.occlusionStrength = std::clamp(mat->occlusion_texture.scale, 0.0f, 1.0f);
                if (mat->occlusion_texture.texture->image->uri &&
                    std::string(mat->occlusion_texture.texture->image->uri).rfind("data:", 0) != 0)
                {
                    info.occlusionTextureUri = mat->occlusion_texture.texture->image->uri;
                }
            }

            const Vec3 emLin(mat->emissive_factor[0], mat->emissive_factor[1], mat->emissive_factor[2]);
            const float emMax = std::max({ emLin.x, emLin.y, emLin.z });
            if (mat->emissive_texture.texture && mat->emissive_texture.texture->image)
            {
                info.emissiveImageIndex = imageIndexOf(data, mat->emissive_texture.texture->image);
                info.emissionEnabled = true;
                info.emissiveColor = (emMax > 1e-4f) ? linearToSRGB(emLin) : Vec3(1.0f, 1.0f, 1.0f);
                info.emissiveIntensity = (emMax > 1e-4f) ? std::max(1.0f, emMax) : 1.0f;
                if (mat->emissive_texture.texture->image->uri &&
                    std::string(mat->emissive_texture.texture->image->uri).rfind("data:", 0) != 0)
                {
                    info.emissiveTextureUri = mat->emissive_texture.texture->image->uri;
                }
            }
            else if (emMax > 1e-4f)
            {
                info.emissionEnabled = true;
                info.emissiveColor = linearToSRGB(emLin);
                info.emissiveIntensity = std::max(1.0f, emMax);
            }

            return info;
        }

        bool extractPrimitiveVertices(
            const cgltf_primitive& prim,
            std::vector<Vertex>& outVerts,
            std::string* err,
            int preferredTexCoord = 0
        )
        {
            if (prim.type != cgltf_primitive_type_triangles)
            {
                return true; // Skip non-triangle primitives safely
            }

            const cgltf_accessor* posAcc = nullptr;
            const cgltf_accessor* nrmAcc = nullptr;
            const cgltf_accessor* uvAcc0 = nullptr;
            const cgltf_accessor* uvAccPref = nullptr;

            for (cgltf_size a = 0; a < prim.attributes_count; ++a)
            {
                const auto& attr = prim.attributes[a];
                if (attr.type == cgltf_attribute_type_position && !posAcc) posAcc = attr.data;
                else if (attr.type == cgltf_attribute_type_normal && !nrmAcc) nrmAcc = attr.data;
                else if (attr.type == cgltf_attribute_type_texcoord)
                {
                    if (attr.index == 0 && !uvAcc0) uvAcc0 = attr.data;
                    if (static_cast<int>(attr.index) == preferredTexCoord && !uvAccPref) uvAccPref = attr.data;
                }
            }
            const cgltf_accessor* uvAcc = uvAccPref ? uvAccPref : uvAcc0;
            if (!posAcc || posAcc->count == 0)
            {
                return true;
            }
            if (posAcc->count > kMaxVertices)
            {
                if (err) *err = "glTF primitive exceeds maximum vertex limit.";
                return false;
            }

            const std::size_t idxCount = prim.indices ? static_cast<std::size_t>(prim.indices->count)
                                                      : static_cast<std::size_t>(posAcc->count);
            if (idxCount > kMaxIndices)
            {
                if (err) *err = "glTF primitive exceeds maximum index limit.";
                return false;
            }

            const std::size_t startSize = outVerts.size();
            outVerts.reserve(startSize + idxCount);
            for (std::size_t i = 0; i < idxCount; ++i)
            {
                const cgltf_size vIdx = prim.indices ? cgltf_accessor_read_index(prim.indices, i) : i;
                if (vIdx >= posAcc->count)
                {
                    if (err) *err = "glTF index out of bounds.";
                    return false;
                }

                float pf[3] = { 0, 0, 0 };
                cgltf_accessor_read_float(posAcc, vIdx, pf, 3);
                Vertex v;
                v.px = pf[0]; v.py = pf[1]; v.pz = pf[2];
                if (!isFiniteVec3(Vec3(v.px, v.py, v.pz)))
                {
                    if (err) *err = "glTF vertex contains NaN or Inf.";
                    return false;
                }

                if (nrmAcc && vIdx < nrmAcc->count)
                {
                    float nf[3] = { 0, 1, 0 };
                    cgltf_accessor_read_float(nrmAcc, vIdx, nf, 3);
                    if (isFiniteVec3(Vec3(nf[0], nf[1], nf[2])))
                    {
                        v.nx = nf[0]; v.ny = nf[1]; v.nz = nf[2];
                    }
                    else
                    {
                        v.nx = 0.0f; v.ny = 1.0f; v.nz = 0.0f;
                    }
                }
                else
                {
                    v.nx = 0.0f; v.ny = 1.0f; v.nz = 0.0f;
                }

                if (uvAcc && vIdx < uvAcc->count)
                {
                    float uf[2] = { 0, 0 };
                    cgltf_accessor_read_float(uvAcc, vIdx, uf, 2);
                    v.u = std::isfinite(uf[0]) ? uf[0] : 0.0f;
                    v.v = std::isfinite(uf[1]) ? uf[1] : 0.0f;
                }
                outVerts.push_back(v);
            }

            if (!nrmAcc)
            {
                std::vector<Vertex> tmp(outVerts.begin() + static_cast<std::ptrdiff_t>(startSize), outVerts.end());
                computeFlatNormals(tmp);
                for (std::size_t i = 0; i < tmp.size(); ++i)
                {
                    outVerts[startSize + i].nx = tmp[i].nx;
                    outVerts[startSize + i].ny = tmp[i].ny;
                    outVerts[startSize + i].nz = tmp[i].nz;
                }
            }
            return true;
        }
    }

    bool GltfLoader::loadScene(
        const std::string& filepath,
        GltfImportData& outData,
        std::string* errorMessage,
        const std::string& assetPathOverride
    )
    {
        const std::string storedPath = assetPathOverride.empty() ? filepath : assetPathOverride;
        outData = GltfImportData{};
        outData.sourcePath = storedPath;

        std::error_code ec;
        if (filepath.empty() || !std::filesystem::exists(filepath, ec))
        {
            if (errorMessage) *errorMessage = "glTF file not found: " + filepath;
            return false;
        }

        cgltf_options options{};
        cgltf_data* data = nullptr;
        const cgltf_result parseRes = cgltf_parse_file(&options, filepath.c_str(), &data);
        if (parseRes != cgltf_result_success || !data)
        {
            if (errorMessage) *errorMessage = "Failed to parse glTF/GLB file (invalid or corrupted format).";
            return false;
        }

        struct Cleanup { cgltf_data* d; ~Cleanup() { if (d) cgltf_free(d); } } cleanup{ data };

        // Track external buffer / image dependencies (skip embedded data: URIs).
        for (cgltf_size b = 0; b < data->buffers_count; ++b)
        {
            const char* uri = data->buffers[b].uri;
            if (uri && uri[0] != '\0' && std::string(uri).rfind("data:", 0) != 0)
            {
                outData.dependencies.emplace_back(uri);
            }
        }
        for (cgltf_size im = 0; im < data->images_count; ++im)
        {
            const char* uri = data->images[im].uri;
            if (uri && uri[0] != '\0' && std::string(uri).rfind("data:", 0) != 0)
            {
                outData.dependencies.emplace_back(uri);
            }
        }

        const cgltf_result bufRes = cgltf_load_buffers(&options, data, filepath.c_str());
        if (bufRes != cgltf_result_success)
        {
            if (errorMessage) *errorMessage = "Failed to load glTF buffers (missing or unreadable .bin dependency).";
            return false;
        }

        if (cgltf_validate(data) != cgltf_result_success)
        {
            if (errorMessage) *errorMessage = "glTF validation failed (malformed schema or accessor references).";
            return false;
        }

        // Extract & decode all embedded GLB bufferView / data: URI images once by index.
        const std::filesystem::path srcDir = std::filesystem::path(filepath).parent_path();
        outData.images.reserve(static_cast<std::size_t>(data->images_count));
        for (cgltf_size im = 0; im < data->images_count; ++im)
        {
            const cgltf_image& srcImg = data->images[im];
            GltfEmbeddedImage imgEntry;
            imgEntry.imageIndex = static_cast<int>(im);
            imgEntry.name = (srcImg.name && srcImg.name[0] != '\0')
                ? std::string(srcImg.name)
                : ("image_" + std::to_string(im));
            if (srcImg.mime_type) imgEntry.mimeType = srcImg.mime_type;

            if (srcImg.buffer_view)
            {
                const cgltf_buffer_view* bv = srcImg.buffer_view;
                if (!bv->buffer || !bv->buffer->data)
                {
                    imgEntry.error = "Embedded image '" + imgEntry.name + "' references an unloaded bufferView.";
                    outData.warnings.push_back(imgEntry.error);
                }
                else if (bv->offset > bv->buffer->size || bv->size > bv->buffer->size - bv->offset)
                {
                    imgEntry.error = "Embedded image '" + imgEntry.name + "' bufferView exceeds buffer bounds.";
                    outData.warnings.push_back(imgEntry.error);
                }
                else
                {
                    const std::uint8_t* ptr = static_cast<const std::uint8_t*>(bv->buffer->data) + bv->offset;
                    imgEntry.rawBytes.assign(ptr, ptr + bv->size);
                    std::string decErr;
                    imgEntry.decoded = TextureLoader::loadFromMemory(
                        imgEntry.rawBytes.data(), imgEntry.rawBytes.size(),
                        imgEntry.name, imgEntry.mimeType, &decErr
                    );
                    if (!imgEntry.decoded)
                    {
                        imgEntry.error = "Embedded GLB image '" + imgEntry.name + "' decode failed: " + decErr;
                        outData.warnings.push_back(imgEntry.error);
                    }
                }
            }
            else if (srcImg.uri && srcImg.uri[0] != '\0')
            {
                const std::string uriStr(srcImg.uri);
                if (uriStr.rfind("data:", 0) == 0)
                {
                    const std::size_t comma = uriStr.find(',');
                    const std::size_t semi = uriStr.find(';');
                    if (comma == std::string::npos)
                    {
                        imgEntry.error = "Malformed data: URI for image '" + imgEntry.name + "'.";
                        outData.warnings.push_back(imgEntry.error);
                    }
                    else
                    {
                        if (imgEntry.mimeType.empty() && semi != std::string::npos && semi < comma && semi > 5)
                            imgEntry.mimeType = uriStr.substr(5, semi - 5);
                        const std::string payload = uriStr.substr(comma + 1);
                        if (decodeBase64(payload, imgEntry.rawBytes))
                        {
                            std::string decErr;
                            imgEntry.decoded = TextureLoader::loadFromMemory(
                                imgEntry.rawBytes.data(), imgEntry.rawBytes.size(),
                                imgEntry.name, imgEntry.mimeType, &decErr
                            );
                            if (!imgEntry.decoded)
                            {
                                imgEntry.error = "Embedded data: image '" + imgEntry.name + "' decode failed: " + decErr;
                                outData.warnings.push_back(imgEntry.error);
                            }
                        }
                        else
                        {
                            imgEntry.error = "Base64 decode failed for image '" + imgEntry.name + "'.";
                            outData.warnings.push_back(imgEntry.error);
                        }
                    }
                }
                else
                {
                    imgEntry.uri = uriStr;
                    const std::filesystem::path extTex = srcDir / uriStr;
                    std::string decErr;
                    imgEntry.decoded = TextureLoader::loadFromFile(extTex.string(), &decErr);
                    if (!imgEntry.decoded)
                    {
                        imgEntry.error = "External texture '" + uriStr + "' failed to load: " + decErr;
                        outData.warnings.push_back(imgEntry.error);
                    }
                }
            }
            outData.images.push_back(std::move(imgEntry));
        }

        std::vector<Vertex> combinedVerts;
        std::unordered_map<const cgltf_node*, int> nodeIndexMap;
        std::vector<const cgltf_node*> entryNodes;

        // First pass: mark every glTF node that has a mesh OR is an ancestor of a mesh node
        // so empty transform parent nodes (e.g., Sketchfab Z-up->Y-up / unit-scale roots) are preserved.
        std::unordered_set<const cgltf_node*> requiredNodes;
        for (cgltf_size n = 0; n < data->nodes_count; ++n)
        {
            const cgltf_node* node = &data->nodes[n];
            if (!node->mesh) continue;
            const cgltf_node* cur = node;
            while (cur)
            {
                if (!requiredNodes.insert(cur).second) break;
                cur = cur->parent;
            }
        }

        // Report unsupported required extensions transparently.
        for (cgltf_size e = 0; e < data->extensions_required_count; ++e)
        {
            const char* extName = data->extensions_required[e];
            if (!extName) continue;
            const std::string extStr(extName);
            if (extStr != "KHR_materials_pbrSpecularGlossiness")
            {
                outData.warnings.push_back("glTF requires extension '" + extStr + "' which is not fully supported.");
            }
        }

        std::size_t skippedNonTrianglePrims = 0;

        for (cgltf_size n = 0; n < data->nodes_count; ++n)
        {
            const cgltf_node* node = &data->nodes[n];
            if (requiredNodes.find(node) == requiredNodes.end()) continue;

            Vec3 localPos(0.0f, 0.0f, 0.0f);
            Vec3 localRotDeg(0.0f, 0.0f, 0.0f);
            Vec3 localScale(1.0f, 1.0f, 1.0f);
            extractNodeLocalTRS(node, localPos, localRotDeg, localScale);

            const std::string nodeLabel = node->name
                ? node->name
                : (node->mesh && node->mesh->name ? node->mesh->name : ("Node_" + std::to_string(outData.nodes.size() + 1)));

            // Case 1: Empty transform ancestor node (no mesh).
            if (!node->mesh)
            {
                GltfNodeMesh groupEntry;
                groupEntry.name = nodeLabel;
                groupEntry.localPosition = localPos;
                groupEntry.localRotationDeg = localRotDeg;
                groupEntry.localScale = localScale;
                const int groupIdx = static_cast<int>(outData.nodes.size());
                nodeIndexMap[node] = groupIdx;
                entryNodes.push_back(node);
                outData.nodes.push_back(std::move(groupEntry));
                continue;
            }

            float worldMat[16];
            cgltf_node_transform_world(node, worldMat);

            // Count valid triangle primitives on this node first.
            std::vector<cgltf_size> triPrims;
            triPrims.reserve(static_cast<std::size_t>(node->mesh->primitives_count));
            for (cgltf_size p = 0; p < node->mesh->primitives_count; ++p)
            {
                if (node->mesh->primitives[p].type != cgltf_primitive_type_triangles)
                {
                    ++skippedNonTrianglePrims;
                    continue;
                }
                triPrims.push_back(p);
            }
            if (triPrims.empty())
            {
                // Keep transform node empty if it has children depending on it.
                GltfNodeMesh groupEntry;
                groupEntry.name = nodeLabel;
                groupEntry.localPosition = localPos;
                groupEntry.localRotationDeg = localRotDeg;
                groupEntry.localScale = localScale;
                const int groupIdx = static_cast<int>(outData.nodes.size());
                nodeIndexMap[node] = groupIdx;
                entryNodes.push_back(node);
                outData.nodes.push_back(std::move(groupEntry));
                continue;
            }

            // If a node has multiple triangle primitives, emit ONE transform group node carrying the node's
            // TRS and attach each primitive as a child with identity local TRS (so transforms apply exactly once!).
            int multiPrimParentIdx = -1;
            if (triPrims.size() > 1)
            {
                GltfNodeMesh groupEntry;
                groupEntry.name = nodeLabel;
                groupEntry.localPosition = localPos;
                groupEntry.localRotationDeg = localRotDeg;
                groupEntry.localScale = localScale;
                multiPrimParentIdx = static_cast<int>(outData.nodes.size());
                nodeIndexMap[node] = multiPrimParentIdx;
                entryNodes.push_back(node);
                outData.nodes.push_back(std::move(groupEntry));
            }

            for (std::size_t ti = 0; ti < triPrims.size(); ++ti)
            {
                const cgltf_size p = triPrims[ti];
                const GltfMaterialInfo matInfo = extractMaterial(data, node->mesh->primitives[p].material, outData.warnings);
                std::vector<Vertex> primVerts;
                std::string pErr;
                if (!extractPrimitiveVertices(node->mesh->primitives[p], primVerts, &pErr, matInfo.baseColorTexCoord))
                {
                    if (errorMessage) *errorMessage = pErr;
                    return false;
                }
                if (primVerts.empty()) continue;

                GltfNodeMesh entry;
                entry.name = (triPrims.size() > 1)
                    ? (nodeLabel + "_prim" + std::to_string(ti))
                    : nodeLabel;
                entry.material = matInfo;
                if (multiPrimParentIdx >= 0)
                {
                    entry.parentNodeIndex = multiPrimParentIdx;
                }
                else
                {
                    entry.localPosition = localPos;
                    entry.localRotationDeg = localRotDeg;
                    entry.localScale = localScale;
                }
                const int idx = static_cast<int>(outData.nodes.size());
                entry.mesh = std::make_shared<Mesh>(primVerts, MeshType::CustomObj, storedPath + "#node:" + std::to_string(idx));

                if (multiPrimParentIdx < 0)
                {
                    nodeIndexMap[node] = idx;
                    entryNodes.push_back(node);
                }
                else
                {
                    entryNodes.push_back(nullptr); // parentNodeIndex already set to multiPrimParentIdx
                }

                // Bake world-transformed vertices into combinedMesh for single-object placement & previews.
                for (const Vertex& v : primVerts)
                {
                    const Vec3 wp = transformPoint(worldMat, Vec3(v.px, v.py, v.pz));
                    const Vec3 wn = transformNormal(worldMat, Vec3(v.nx, v.ny, v.nz));
                    Vertex wv;
                    wv.px = wp.x; wv.py = wp.y; wv.pz = wp.z;
                    wv.nx = wn.x; wv.ny = wn.y; wv.nz = wn.z;
                    wv.u = v.u; wv.v = v.v;
                    combinedVerts.push_back(wv);
                }

                outData.nodes.push_back(std::move(entry));
            }
        }

        if (skippedNonTrianglePrims > 0)
        {
            outData.warnings.push_back(
                "Skipped " + std::to_string(skippedNonTrianglePrims) + " non-triangle primitive(s)."
            );
        }

        // Second pass resolves parent links even when children appear before parents in glTF nodes[].
        for (std::size_t i = 0; i < entryNodes.size(); ++i)
        {
            if (!entryNodes[i]) continue;
            const cgltf_node* anc = entryNodes[i]->parent;
            while (anc)
            {
                const auto pit = nodeIndexMap.find(anc);
                if (pit != nodeIndexMap.end())
                {
                    outData.nodes[i].parentNodeIndex = pit->second;
                    break;
                }
                anc = anc->parent;
            }
        }

        // Fallback: if no node references meshes, load standalone meshes directly.
        if (combinedVerts.empty() && data->meshes_count > 0)
        {
            for (cgltf_size m = 0; m < data->meshes_count; ++m)
            {
                for (cgltf_size p = 0; p < data->meshes[m].primitives_count; ++p)
                {
                    std::vector<Vertex> primVerts;
                    std::string pErr;
                    if (!extractPrimitiveVertices(data->meshes[m].primitives[p], primVerts, &pErr))
                    {
                        if (errorMessage) *errorMessage = pErr;
                        return false;
                    }
                    if (primVerts.empty()) continue;

                    GltfNodeMesh entry;
                    const GltfMaterialInfo matInfo = extractMaterial(data, data->meshes[m].primitives[p].material, outData.warnings);
                    entry.name = data->meshes[m].name ? data->meshes[m].name : ("Mesh_" + std::to_string(outData.nodes.size() + 1));
                    entry.material = matInfo;
                    const int idx = static_cast<int>(outData.nodes.size());
                    entry.mesh = std::make_shared<Mesh>(primVerts, MeshType::CustomObj, storedPath + "#node:" + std::to_string(idx));
                    combinedVerts.insert(combinedVerts.end(), primVerts.begin(), primVerts.end());
                    outData.nodes.push_back(std::move(entry));
                }
            }
        }

        if (combinedVerts.empty())
        {
            if (errorMessage) *errorMessage = "glTF/GLB contains no valid triangle geometry.";
            return false;
        }

        outData.totalVertices = combinedVerts.size();
        outData.totalTriangles = combinedVerts.size() / 3;
        outData.combinedMesh = std::make_shared<Mesh>(combinedVerts, MeshType::CustomObj, storedPath);
        if (errorMessage) errorMessage->clear();
        return true;
    }

    std::shared_ptr<Mesh> GltfLoader::loadCombinedMesh(
        const std::string& filepath,
        std::string* errorMessage,
        const std::string& assetPathOverride
    )
    {
        GltfImportData data;
        if (!loadScene(filepath, data, errorMessage, assetPathOverride))
        {
            return nullptr;
        }
        return data.combinedMesh;
    }
}
