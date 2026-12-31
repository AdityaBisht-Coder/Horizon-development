#include "horizon/Scene/Mesh.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace horizon
{
    namespace
    {
        Vec3 computeFaceNormal(const Vec3& a, const Vec3& b, const Vec3& c) noexcept
        {
            const Vec3 edge1 = b - a;
            const Vec3 edge2 = c - a;
            const Vec3 normal = edge1.cross(edge2).normalized();
            if (normal.lengthSquared() <= 1e-6f)
            {
                return Vec3(0.0f, 1.0f, 0.0f);
            }
            return normal;
        }

        void pushTriangle(
            std::vector<Vertex>& out,
            const Vec3& a, const Vec3& b, const Vec3& c,
            float ua = 0.0f, float va = 0.0f,
            float ub = 1.0f, float vb = 0.0f,
            float uc = 1.0f, float vc = 1.0f
        )
        {
            const Vec3 n = computeFaceNormal(a, b, c);
            out.push_back(Vertex{ a.x, a.y, a.z, n.x, n.y, n.z, ua, va });
            out.push_back(Vertex{ b.x, b.y, b.z, n.x, n.y, n.z, ub, vb });
            out.push_back(Vertex{ c.x, c.y, c.z, n.x, n.y, n.z, uc, vc });
        }

        void pushQuad(
            std::vector<Vertex>& out,
            const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d
        )
        {
            const Vec3 n = computeFaceNormal(a, b, c);
            out.push_back(Vertex{ a.x, a.y, a.z, n.x, n.y, n.z, 0.0f, 0.0f });
            out.push_back(Vertex{ b.x, b.y, b.z, n.x, n.y, n.z, 1.0f, 0.0f });
            out.push_back(Vertex{ c.x, c.y, c.z, n.x, n.y, n.z, 1.0f, 1.0f });
            out.push_back(Vertex{ c.x, c.y, c.z, n.x, n.y, n.z, 1.0f, 1.0f });
            out.push_back(Vertex{ d.x, d.y, d.z, n.x, n.y, n.z, 0.0f, 1.0f });
            out.push_back(Vertex{ a.x, a.y, a.z, n.x, n.y, n.z, 0.0f, 0.0f });
        }
    }

    std::string meshTypeToString(MeshType type)
    {
        switch (type)
        {
        case MeshType::None: return "none";
        case MeshType::Cube: return "cube";
        case MeshType::Plane: return "plane";
        case MeshType::Sphere: return "sphere";
        case MeshType::Cylinder: return "cylinder";
        case MeshType::Pyramid: return "pyramid";
        case MeshType::CustomObj: return "obj";
        }
        return "none";
    }

    bool stringToMeshType(const std::string& text, MeshType& outType)
    {
        if (text == "none") { outType = MeshType::None; return true; }
        if (text == "cube") { outType = MeshType::Cube; return true; }
        if (text == "plane") { outType = MeshType::Plane; return true; }
        if (text == "sphere") { outType = MeshType::Sphere; return true; }
        if (text == "cylinder") { outType = MeshType::Cylinder; return true; }
        if (text == "pyramid") { outType = MeshType::Pyramid; return true; }
        if (text == "obj") { outType = MeshType::CustomObj; return true; }
        return false;
    }

    Mesh::Mesh(
        const std::vector<float>& positionData,
        MeshType type,
        std::string assetPath
    )
        : vertices(positionData),
          meshType(type),
          sourceAssetPath(std::move(assetPath))
    {
        const std::size_t count = vertices.size() / 3;
        vertexData.reserve(count);

        for (std::size_t i = 0; i + 2 < count; i += 3)
        {
            const Vec3 a(vertices[(i + 0) * 3], vertices[(i + 0) * 3 + 1], vertices[(i + 0) * 3 + 2]);
            const Vec3 b(vertices[(i + 1) * 3], vertices[(i + 1) * 3 + 1], vertices[(i + 1) * 3 + 2]);
            const Vec3 c(vertices[(i + 2) * 3], vertices[(i + 2) * 3 + 1], vertices[(i + 2) * 3 + 2]);
            const Vec3 n = computeFaceNormal(a, b, c);
            vertexData.push_back(Vertex{ a.x, a.y, a.z, n.x, n.y, n.z, 0.0f, 0.0f });
            vertexData.push_back(Vertex{ b.x, b.y, b.z, n.x, n.y, n.z, 1.0f, 0.0f });
            vertexData.push_back(Vertex{ c.x, c.y, c.z, n.x, n.y, n.z, 0.5f, 1.0f });
        }

        // Handle any trailing non-triangle vertices safely.
        for (std::size_t i = (count / 3) * 3; i < count; ++i)
        {
            vertexData.push_back(Vertex{
                vertices[i * 3], vertices[i * 3 + 1], vertices[i * 3 + 2],
                0.0f, 1.0f, 0.0f, 0.0f, 0.0f
            });
        }

        computeBounds();
    }

    Mesh::Mesh(
        std::vector<Vertex> interleavedVertices,
        MeshType type,
        std::string assetPath
    )
        : vertexData(std::move(interleavedVertices)),
          meshType(type),
          sourceAssetPath(std::move(assetPath))
    {
        computeBounds();
    }

    void Mesh::computeBounds()
    {
        if (vertexData.empty())
        {
            localBounds = AABB(Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 0.0f));
            return;
        }

        Vec3 minPt(vertexData[0].px, vertexData[0].py, vertexData[0].pz);
        Vec3 maxPt = minPt;

        for (const auto& v : vertexData)
        {
            const Vec3 p(v.px, v.py, v.pz);
            minPt = Vec3::min(minPt, p);
            maxPt = Vec3::max(maxPt, p);
        }

        localBounds = AABB(minPt, maxPt);
    }

    const std::vector<float>& Mesh::getVertices() const
    {
        if (vertices.empty() && !vertexData.empty())
        {
            vertices.reserve(vertexData.size() * 3);
            for (const auto& v : vertexData)
            {
                vertices.push_back(v.px);
                vertices.push_back(v.py);
                vertices.push_back(v.pz);
            }
        }
        return vertices;
    }

    std::size_t Mesh::estimatedCpuBytes() const noexcept
    {
        return vertexData.size() * sizeof(Vertex) + vertices.size() * sizeof(float);
    }

    const std::vector<Vertex>& Mesh::getVertexData() const
    {
        return vertexData;
    }

    std::size_t Mesh::getVertexCount() const
    {
        return vertexData.size();
    }

    std::size_t Mesh::getTriangleCount() const
    {
        return vertexData.size() / 3;
    }

    MeshType Mesh::getType() const noexcept
    {
        return meshType;
    }

    const std::string& Mesh::getAssetPath() const noexcept
    {
        return sourceAssetPath;
    }

    const AABB& Mesh::getLocalBounds() const noexcept
    {
        return localBounds;
    }

    std::shared_ptr<Mesh> Mesh::createCube()
    {
        std::vector<Vertex> data;
        data.reserve(36);

        const Vec3 p000(-0.5f, -0.5f, -0.5f);
        const Vec3 p100( 0.5f, -0.5f, -0.5f);
        const Vec3 p110( 0.5f,  0.5f, -0.5f);
        const Vec3 p010(-0.5f,  0.5f, -0.5f);
        const Vec3 p001(-0.5f, -0.5f,  0.5f);
        const Vec3 p101( 0.5f, -0.5f,  0.5f);
        const Vec3 p111( 0.5f,  0.5f,  0.5f);
        const Vec3 p011(-0.5f,  0.5f,  0.5f);

        pushQuad(data, p001, p101, p111, p011); // Front
        pushQuad(data, p100, p000, p010, p110); // Back
        pushQuad(data, p000, p001, p011, p010); // Left
        pushQuad(data, p101, p100, p110, p111); // Right
        pushQuad(data, p011, p111, p110, p010); // Top
        pushQuad(data, p000, p100, p101, p001); // Bottom

        return std::make_shared<Mesh>(std::move(data), MeshType::Cube);
    }

    std::shared_ptr<Mesh> Mesh::createPlane()
    {
        std::vector<Vertex> data;
        data.reserve(6);

        // Slight thickness for clean AABB collision fallback while reading as a flat slab.
        const Vec3 a(-0.5f, 0.0f,  0.5f);
        const Vec3 b( 0.5f, 0.0f,  0.5f);
        const Vec3 c( 0.5f, 0.0f, -0.5f);
        const Vec3 d(-0.5f, 0.0f, -0.5f);
        pushQuad(data, a, b, c, d);

        return std::make_shared<Mesh>(std::move(data), MeshType::Plane);
    }

    std::shared_ptr<Mesh> Mesh::createSphere(int segments, int rings)
    {
        segments = std::max(8, segments);
        rings = std::max(6, rings);

        std::vector<Vertex> data;
        data.reserve(static_cast<std::size_t>(segments * rings * 6));

        const float radius = 0.5f;

        auto spherePoint = [radius](float u, float v) -> Vertex
        {
            const float phi = u * 2.0f * kPi;
            const float theta = v * kPi;
            const float sinTheta = std::sin(theta);
            const float nx = sinTheta * std::cos(phi);
            const float ny = std::cos(theta);
            const float nz = sinTheta * std::sin(phi);
            return Vertex{
                nx * radius, ny * radius, nz * radius,
                nx, ny, nz,
                u, 1.0f - v
            };
        };

        for (int r = 0; r < rings; ++r)
        {
            const float v0 = static_cast<float>(r) / static_cast<float>(rings);
            const float v1 = static_cast<float>(r + 1) / static_cast<float>(rings);

            for (int s = 0; s < segments; ++s)
            {
                const float u0 = static_cast<float>(s) / static_cast<float>(segments);
                const float u1 = static_cast<float>(s + 1) / static_cast<float>(segments);

                const Vertex a = spherePoint(u0, v0);
                const Vertex b = spherePoint(u1, v0);
                const Vertex c = spherePoint(u1, v1);
                const Vertex d = spherePoint(u0, v1);

                // CCW outward winding.
                data.push_back(a);
                data.push_back(b);
                data.push_back(c);
                data.push_back(c);
                data.push_back(d);
                data.push_back(a);
            }
        }

        return std::make_shared<Mesh>(std::move(data), MeshType::Sphere);
    }

    std::shared_ptr<Mesh> Mesh::createCylinder(int segments)
    {
        segments = std::max(8, segments);

        std::vector<Vertex> data;
        data.reserve(static_cast<std::size_t>(segments * 12));

        const float radius = 0.5f;
        const float halfHeight = 0.5f;
        const Vec3 topCenter(0.0f, halfHeight, 0.0f);
        const Vec3 bottomCenter(0.0f, -halfHeight, 0.0f);

        for (int i = 0; i < segments; ++i)
        {
            const float u0 = static_cast<float>(i) / static_cast<float>(segments);
            const float u1 = static_cast<float>(i + 1) / static_cast<float>(segments);
            const float a0 = u0 * 2.0f * kPi;
            const float a1 = u1 * 2.0f * kPi;

            const float c0 = std::cos(a0), s0 = std::sin(a0);
            const float c1 = std::cos(a1), s1 = std::sin(a1);

            const Vec3 bt0(c0 * radius, -halfHeight, s0 * radius);
            const Vec3 bt1(c1 * radius, -halfHeight, s1 * radius);
            const Vec3 tp0(c0 * radius,  halfHeight, s0 * radius);
            const Vec3 tp1(c1 * radius,  halfHeight, s1 * radius);

            // Smooth side normals.
            data.push_back(Vertex{ bt0.x, bt0.y, bt0.z, c0, 0.0f, s0, u0, 0.0f });
            data.push_back(Vertex{ tp0.x, tp0.y, tp0.z, c0, 0.0f, s0, u0, 1.0f });
            data.push_back(Vertex{ tp1.x, tp1.y, tp1.z, c1, 0.0f, s1, u1, 1.0f });

            data.push_back(Vertex{ tp1.x, tp1.y, tp1.z, c1, 0.0f, s1, u1, 1.0f });
            data.push_back(Vertex{ bt1.x, bt1.y, bt1.z, c1, 0.0f, s1, u1, 0.0f });
            data.push_back(Vertex{ bt0.x, bt0.y, bt0.z, c0, 0.0f, s0, u0, 0.0f });

            // Top cap.
            data.push_back(Vertex{ topCenter.x, topCenter.y, topCenter.z, 0.0f, 1.0f, 0.0f, 0.5f, 0.5f });
            data.push_back(Vertex{ tp1.x, tp1.y, tp1.z, 0.0f, 1.0f, 0.0f, 0.5f + 0.5f * c1, 0.5f + 0.5f * s1 });
            data.push_back(Vertex{ tp0.x, tp0.y, tp0.z, 0.0f, 1.0f, 0.0f, 0.5f + 0.5f * c0, 0.5f + 0.5f * s0 });

            // Bottom cap.
            data.push_back(Vertex{ bottomCenter.x, bottomCenter.y, bottomCenter.z, 0.0f, -1.0f, 0.0f, 0.5f, 0.5f });
            data.push_back(Vertex{ bt0.x, bt0.y, bt0.z, 0.0f, -1.0f, 0.0f, 0.5f + 0.5f * c0, 0.5f + 0.5f * s0 });
            data.push_back(Vertex{ bt1.x, bt1.y, bt1.z, 0.0f, -1.0f, 0.0f, 0.5f + 0.5f * c1, 0.5f + 0.5f * s1 });
        }

        return std::make_shared<Mesh>(std::move(data), MeshType::Cylinder);
    }

    std::shared_ptr<Mesh> Mesh::createPyramid()
    {
        std::vector<Vertex> data;
        data.reserve(18);

        const Vec3 apex(0.0f, 0.5f, 0.0f);
        const Vec3 fl(-0.5f, -0.5f,  0.5f);
        const Vec3 fr( 0.5f, -0.5f,  0.5f);
        const Vec3 br( 0.5f, -0.5f, -0.5f);
        const Vec3 bl(-0.5f, -0.5f, -0.5f);

        pushTriangle(data, fl, fr, apex);
        pushTriangle(data, fr, br, apex);
        pushTriangle(data, br, bl, apex);
        pushTriangle(data, bl, fl, apex);
        pushQuad(data, bl, br, fr, fl); // Bottom

        return std::make_shared<Mesh>(std::move(data), MeshType::Pyramid);
    }

    std::shared_ptr<Mesh> Mesh::createPrimitive(MeshType type)
    {
        switch (type)
        {
        case MeshType::Cube: return createCube();
        case MeshType::Plane: return createPlane();
        case MeshType::Sphere: return createSphere();
        case MeshType::Cylinder: return createCylinder();
        case MeshType::Pyramid: return createPyramid();
        case MeshType::None:
        case MeshType::CustomObj:
            return nullptr;
        }
        return nullptr;
    }
}
