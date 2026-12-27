#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace horizon
{
    class InputMap
    {
    public:
        InputMap();

        void bindAction(const std::string& action, int keyCode);
        void clearAction(const std::string& action);
        void resetDefaults();

        std::vector<int> getBindings(const std::string& action) const;
        bool isActionDown(const std::string& action, const bool* keyStates, int keyCount = 512) const;
        float getAxis(
            const std::string& negativeAction,
            const std::string& positiveAction,
            const bool* keyStates,
            int keyCount = 512
        ) const;

    private:
        std::unordered_map<std::string, std::vector<int>> bindings;
    };
}
