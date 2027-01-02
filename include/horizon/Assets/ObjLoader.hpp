/**
 * @file ObjLoader.hpp
 * @brief Wavefront OBJ mesh loader.
 */
#pragma once

#include "horizon/Scene/Mesh.hpp"

#include <memory>
#include <string>

namespace horizon
{
    /// @brief Public class ObjLoader declared in ObjLoader.hpp.
    class ObjLoader
    {
    public:
        static std::shared_ptr<Mesh> loadFromFile(
            const std::string& filepath,
            std::string* errorMessage = nullptr
        );

        static std::shared_ptr<Mesh> loadFromString(
            const std::string& content,
            const std::string& sourceLabel = "memory.obj",
            std::string* errorMessage = nullptr
        );
    };
}
