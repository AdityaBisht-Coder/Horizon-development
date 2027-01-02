/**
 * @file ScriptComponent.hpp
 * @brief Attached C# script reference and persisted SerializeField values.
 */
#pragma once

#include "horizon/Core/Math.hpp"
#include "horizon/Scripting/ScriptInterop.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Public struct SerializedScriptField declared in ScriptComponent.hpp.
    struct SerializedScriptField
    {
        std::string name;
        ScriptFieldType type = ScriptFieldType::Float;
        float floatValue = 0.0f;
        std::int32_t intValue = 0;
        bool boolValue = false;
        std::string stringValue;
        Vec3 vec3Value;
    };

    /// @brief Public struct ScriptComponent declared in ScriptComponent.hpp.
    struct ScriptComponent
    {
        std::string typeName;
        bool enabled = true;
        std::vector<SerializedScriptField> fields;

        // Runtime-only handle (never serialized).
        std::uint64_t instanceId = 0;
        bool awakeCalled = false;
        bool startCalled = false;
        std::string lastError;

        SerializedScriptField* findField(const std::string& fieldName)
        {
            for (auto& f : fields)
            {
                if (f.name == fieldName) return &f;
            }
            return nullptr;
        }

        const SerializedScriptField* findField(const std::string& fieldName) const
        {
            for (const auto& f : fields)
            {
                if (f.name == fieldName) return &f;
            }
            return nullptr;
        }
    };
}
