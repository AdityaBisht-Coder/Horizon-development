#include "horizon/Assets/ObjLoader.hpp"

#include "horizon/Core/Math.hpp"

#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace horizon
{
    namespace
    {
        struct TexCoord
        {
            float u = 0.0f;
            float v = 0.0f;
        };

        struct FaceRef
        {
            int posIndex = 0;
            int uvIndex = 0;
            int normIndex = 0;
        };

        bool parseIndex(
            const std::string& token,
            std::size_t count,
            int& outIndex
        )
        {
            if (token.empty())
            {
                outIndex = 0;
                return true;
            }

            long long value = 0;
            try
            {
                std::size_t pos = 0;
                value = std::stoll(token, &pos);
                if (pos != token.size())
                {
                    return false;
                }
            }
            catch (...)
            {
                return false;
            }

            if (value == 0)
            {
                return false;
            }

            long long resolved = value > 0
                ? value - 1
                : static_cast<long long>(count) + value;

            if (resolved < 0 || resolved >= static_cast<long long>(count))
            {
                return false;
            }

            outIndex = static_cast<int>(resolved) + 1;
            return true;
        }

        bool parseFaceToken(
            const std::string& token,
            std::size_t posCount,
            std::size_t uvCount,
            std::size_t normCount,
            FaceRef& outRef
        )
        {
            const std::size_t firstSlash = token.find('/');
            if (firstSlash == std::string::npos)
            {
                return parseIndex(token, posCount, outRef.posIndex) &&
                       outRef.posIndex > 0;
            }

            const std::string posStr = token.substr(0, firstSlash);
            if (!parseIndex(posStr, posCount, outRef.posIndex) ||
                outRef.posIndex <= 0)
            {
                return false;
            }

            const std::size_t secondSlash = token.find('/', firstSlash + 1);
            if (secondSlash == std::string::npos)
            {
                const std::string uvStr = token.substr(firstSlash + 1);
                return parseIndex(uvStr, uvCount, outRef.uvIndex);
            }

            const std::string uvStr = token.substr(firstSlash + 1, secondSlash - firstSlash - 1);
            const std::string normStr = token.substr(secondSlash + 1);

            return parseIndex(uvStr, uvCount, outRef.uvIndex) &&
                   parseIndex(normStr, normCount, outRef.normIndex);
        }
    }

    std::shared_ptr<Mesh> ObjLoader::loadFromFile(
        const std::string& filepath,
        std::string* errorMessage
    )
    {
        auto fail = [errorMessage](const std::string& msg) -> std::shared_ptr<Mesh>
        {
            if (errorMessage != nullptr)
            {
                *errorMessage = msg;
            }
            return nullptr;
        };

        if (filepath.empty())
        {
            return fail("OBJ filepath is empty.");
        }

        std::ifstream file(filepath);
        if (!file.is_open())
        {
            return fail("Could not open OBJ file: " + filepath);
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        if (file.bad())
        {
            return fail("Error reading OBJ file: " + filepath);
        }

        return loadFromString(buffer.str(), filepath, errorMessage);
    }

    std::shared_ptr<Mesh> ObjLoader::loadFromString(
        const std::string& content,
        const std::string& sourceLabel,
        std::string* errorMessage
    )
    {
        auto fail = [errorMessage](const std::string& msg) -> std::shared_ptr<Mesh>
        {
            if (errorMessage != nullptr)
            {
                *errorMessage = msg;
            }
            return nullptr;
        };

        constexpr std::size_t kMaxVertices = 200000;

        std::vector<Vec3> positions;
        std::vector<Vec3> normals;
        std::vector<TexCoord> uvs;
        std::vector<Vertex> outputVertices;

        std::istringstream stream(content);
        std::string line;
        std::size_t lineNumber = 0;

        while (std::getline(stream, line))
        {
            ++lineNumber;

            // Trim trailing CR for Windows line endings.
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }

            std::istringstream lineStream(line);
            std::string prefix;
            if (!(lineStream >> prefix) || prefix[0] == '#')
            {
                continue;
            }

            if (prefix == "v")
            {
                Vec3 p;
                if (!(lineStream >> p.x >> p.y >> p.z) || !p.isFinite())
                {
                    return fail("Invalid vertex position at line " + std::to_string(lineNumber));
                }
                if (positions.size() >= kMaxVertices)
                {
                    return fail("OBJ file exceeds maximum supported vertex count.");
                }
                positions.push_back(p);
            }
            else if (prefix == "vn")
            {
                Vec3 n;
                if (!(lineStream >> n.x >> n.y >> n.z) || !n.isFinite())
                {
                    return fail("Invalid vertex normal at line " + std::to_string(lineNumber));
                }
                normals.push_back(n.normalized());
            }
            else if (prefix == "vt")
            {
                TexCoord tc;
                if (!(lineStream >> tc.u >> tc.v))
                {
                    return fail("Invalid texture coordinate at line " + std::to_string(lineNumber));
                }
                uvs.push_back(tc);
            }
            else if (prefix == "f")
            {
                std::vector<FaceRef> face;
                std::string token;
                while (lineStream >> token)
                {
                    FaceRef ref;
                    if (!parseFaceToken(
                            token,
                            positions.size(),
                            uvs.size(),
                            normals.size(),
                            ref))
                    {
                        return fail("Invalid face index at line " + std::to_string(lineNumber));
                    }
                    face.push_back(ref);
                }

                if (face.size() < 3)
                {
                    return fail("Face has fewer than 3 vertices at line " + std::to_string(lineNumber));
                }

                // Fan-triangulate polygon faces (supports triangles, quads, n-gons).
                for (std::size_t i = 1; i + 1 < face.size(); ++i)
                {
                    const FaceRef refs[3] = { face[0], face[i], face[i + 1] };

                    const Vec3& p0 = positions[static_cast<std::size_t>(refs[0].posIndex - 1)];
                    const Vec3& p1 = positions[static_cast<std::size_t>(refs[1].posIndex - 1)];
                    const Vec3& p2 = positions[static_cast<std::size_t>(refs[2].posIndex - 1)];

                    Vec3 faceNormal = (p1 - p0).cross(p2 - p0).normalized();
                    if (faceNormal.lengthSquared() <= 1e-6f)
                    {
                        faceNormal = Vec3(0.0f, 1.0f, 0.0f);
                    }

                    for (const auto& r : refs)
                    {
                        const Vec3& pos = positions[static_cast<std::size_t>(r.posIndex - 1)];
                        const Vec3 norm = r.normIndex > 0
                            ? normals[static_cast<std::size_t>(r.normIndex - 1)]
                            : faceNormal;
                        const TexCoord tc = r.uvIndex > 0
                            ? uvs[static_cast<std::size_t>(r.uvIndex - 1)]
                            : TexCoord{};

                        outputVertices.push_back(Vertex{
                            pos.x, pos.y, pos.z,
                            norm.x, norm.y, norm.z,
                            tc.u, tc.v
                        });
                    }
                }
            }
        }

        if (outputVertices.empty())
        {
            return fail("OBJ file contains no valid faces.");
        }

        if (errorMessage != nullptr)
        {
            errorMessage->clear();
        }

        return std::make_shared<Mesh>(
            std::move(outputVertices),
            MeshType::CustomObj,
            sourceLabel
        );
    }
}
