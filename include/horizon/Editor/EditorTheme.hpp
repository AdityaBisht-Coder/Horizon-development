/**
 * @file EditorTheme.hpp
 * @brief Horizon Studio Graphite and Antique Brass Dear ImGui color theme.
 */
#pragma once

namespace horizon
{
    // Official Horizon Studio Visual Identity (Horizon Engine v0.32.0):
    // Graphite primary background, dark charcoal panels,
    // antique brass primary accent, warm silver secondary accent.
    namespace Palette
    {
        inline constexpr float kGraphiteR = 0.086f, kGraphiteG = 0.090f, kGraphiteB = 0.102f;
        inline constexpr float kCharcoalR = 0.122f, kCharcoalG = 0.129f, kCharcoalB = 0.149f;
        inline constexpr float kElevatedR = 0.157f, kElevatedG = 0.169f, kElevatedB = 0.196f;
        inline constexpr float kBorderR   = 0.216f, kBorderG   = 0.227f, kBorderB   = 0.259f;

        inline constexpr float kBrassR        = 0.773f, kBrassG        = 0.608f, kBrassB        = 0.306f;
        inline constexpr float kBrassHoverR   = 0.867f, kBrassHoverG   = 0.706f, kBrassHoverB   = 0.408f;
        inline constexpr float kBrassActiveR  = 0.624f, kBrassActiveG  = 0.478f, kBrassActiveB  = 0.212f;

        inline constexpr float kSilverR = 0.784f, kSilverG = 0.769f, kSilverB = 0.737f;
        inline constexpr float kMutedR  = 0.549f, kMutedG  = 0.541f, kMutedB  = 0.518f;
    }

    /// @brief Public class EditorTheme declared in EditorTheme.hpp.
    class EditorTheme
    {
    public:
        static void apply();
    };
}
