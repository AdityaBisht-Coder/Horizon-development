#include "horizon/Input/InputMap.hpp"

#include <algorithm>

namespace horizon
{
    InputMap::InputMap()
    {
        resetDefaults();
    }

    void InputMap::resetDefaults()
    {
        bindings.clear();
        // GLFW key codes (W=87, S=83, A=65, D=68, Space=32, Arrows=262..265, P=80, R=82, E=69)
        bindAction("MoveForward", 87);
        bindAction("MoveForward", 265);
        bindAction("MoveBackward", 83);
        bindAction("MoveBackward", 264);
        bindAction("MoveLeft", 65);
        bindAction("MoveLeft", 263);
        bindAction("MoveRight", 68);
        bindAction("MoveRight", 262);
        bindAction("Jump", 32);
        bindAction("Pause", 80);
        bindAction("Restart", 82);
        bindAction("Interact", 69);
    }

    void InputMap::bindAction(const std::string& action, int keyCode)
    {
        if (action.empty()) return;
        auto& list = bindings[action];
        if (std::find(list.begin(), list.end(), keyCode) == list.end())
        {
            list.push_back(keyCode);
        }
    }

    void InputMap::clearAction(const std::string& action)
    {
        bindings.erase(action);
    }

    std::vector<int> InputMap::getBindings(const std::string& action) const
    {
        const auto it = bindings.find(action);
        return it != bindings.end() ? it->second : std::vector<int>{};
    }

    bool InputMap::isActionDown(const std::string& action, const bool* keyStates, int keyCount) const
    {
        if (!keyStates) return false;
        const auto it = bindings.find(action);
        if (it == bindings.end()) return false;
        for (int key : it->second)
        {
            if (key >= 0 && key < keyCount && keyStates[key]) return true;
        }
        return false;
    }

    float InputMap::getAxis(
        const std::string& negativeAction,
        const std::string& positiveAction,
        const bool* keyStates,
        int keyCount
    ) const
    {
        float value = 0.0f;
        if (isActionDown(negativeAction, keyStates, keyCount)) value -= 1.0f;
        if (isActionDown(positiveAction, keyStates, keyCount)) value += 1.0f;
        return value;
    }
}
