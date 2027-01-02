/**
 * @file Mesh.hpp
 * @brief Mesh vertex layout, primitive types, and geometry container.
 */
#pragma once

#include "horizon/Core/Math.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public enumeration MeshType declared in Mesh.hpp.
    enum class MeshType
    {
        None,
        Cube,
        Plane,
        Sphere,
        Cylinder,
        Pyramid,
        CustomObj
    };

    /// @brief Public struct Vertex declared in Mesh.hpp.
    struct Vertex
    {
        float px = 0.0f, py = 0.0f, pz = 0.0f;
        float nx = 0.0f, ny = 1.0f, nz = 0.0f;
        float u = 0.0f, v = 0.0f;
    };

    std::string meshTypeToString(MeshType type);
    bool stringToMeshType(const std::string& text, MeshType& outType);

    /// @brief Public class Mesh declared in Mesh.hpp.
    class Mesh
    {
    public:
        // Legacy position-only constructor (computes flat normals automatically).
        explicit Mesh(
            const std::vector<float>& vertices,
            MeshType type = MeshType::Cube,
            std::string assetPath = {}
        );

        // Interleaved vertex constructor with normals and UVs.
        explicit Mesh(
            std::vector<Vertex> vertexData,
            MeshType type = MeshType::CustomObj,
            std::string assetPath = {}
        );

        // Position-only float stream (3 floats per vertex) for compatibility.
        const std::vector<float>& getVertices() const;

        // Interleaved Vertex stream (pos + normal + uv) for lit rendering.
        const std::vector<Vertex>& getVertexData() const;

        std::size_t getVertexCount() const;
        std::size_t getTriangleCount() const;

        MeshType getType() const noexcept;
        const std::string& getAssetPath() const noexcept;
        const AABB& getLocalBounds() const noexcept;

        static std::shared_ptr<Mesh> createCube();
        static std::shared_ptr<Mesh> createPlane();
        static std::shared_ptr<Mesh> createSphere(int segments = 20, int rings = 12);
        static std::shared_ptr<Mesh> createCylinder(int segments = 20);
        static std::shared_ptr<Mesh> createPyramid();

        static std::shared_ptr<Mesh> createPrimitive(MeshType type);

        std::size_t estimatedCpuBytes() const noexcept;

    private:
        void computeBounds();

        // Lazily populated only if legacy getVertices() is requested (saves 12 bytes/vert on every mesh).
        mutable std::vector<float> vertices;
        std::vector<Vertex> vertexData;
        MeshType meshType = MeshType::Cube;
        std::string sourceAssetPath;
        AABB localBounds;
    };
}
