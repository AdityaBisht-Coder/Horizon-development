#include "horizon/Editor/EditorTheme.hpp"

#include "imgui.h"

namespace horizon
{
    void EditorTheme::apply()
    {
        ImGuiStyle& style = ImGui::GetStyle();

        style.WindowPadding = ImVec2(10.0f, 9.0f);
        style.FramePadding = ImVec2(8.0f, 5.0f);
        style.CellPadding = ImVec2(6.0f, 4.0f);
        style.ItemSpacing = ImVec2(8.0f, 6.0f);
        style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
        style.IndentSpacing = 18.0f;
        style.ScrollbarSize = 11.0f;
        style.GrabMinSize = 10.0f;

        style.WindowRounding = 3.0f;
        style.ChildRounding = 3.0f;
        style.FrameRounding = 3.0f;
        style.PopupRounding = 3.0f;
        style.ScrollbarRounding = 5.0f;
        style.GrabRounding = 3.0f;
        style.TabRounding = 3.0f;

        style.WindowBorderSize = 1.0f;
        style.ChildBorderSize = 1.0f;
        style.PopupBorderSize = 1.0f;
        style.FrameBorderSize = 1.0f;
        style.TabBorderSize = 0.0f;
        style.WindowTitleAlign = ImVec2(0.02f, 0.5f);

        const ImVec4 graphite(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, 1.0f);
        const ImVec4 charcoal(Palette::kCharcoalR, Palette::kCharcoalG, Palette::kCharcoalB, 1.0f);
        const ImVec4 elevated(Palette::kElevatedR, Palette::kElevatedG, Palette::kElevatedB, 1.0f);
        const ImVec4 border(Palette::kBorderR, Palette::kBorderG, Palette::kBorderB, 1.0f);
        const ImVec4 brass(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f);
        const ImVec4 brassSoft(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 0.30f);
        const ImVec4 brassHover(Palette::kBrassHoverR, Palette::kBrassHoverG, Palette::kBrassHoverB, 1.0f);
        const ImVec4 brassActive(Palette::kBrassActiveR, Palette::kBrassActiveG, Palette::kBrassActiveB, 1.0f);
        const ImVec4 silver(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, 1.0f);
        const ImVec4 muted(Palette::kMutedR, Palette::kMutedG, Palette::kMutedB, 1.0f);
        const ImVec4 inputBg(0.072f, 0.076f, 0.088f, 1.0f);

        ImVec4* c = style.Colors;
        c[ImGuiCol_Text] = ImVec4(0.91f, 0.898f, 0.875f, 1.0f);
        c[ImGuiCol_TextDisabled] = muted;
        c[ImGuiCol_WindowBg] = charcoal;
        c[ImGuiCol_ChildBg] = ImVec4(0.105f, 0.110f, 0.126f, 1.0f);
        c[ImGuiCol_PopupBg] = ImVec4(0.135f, 0.143f, 0.165f, 0.98f);
        c[ImGuiCol_Border] = border;
        c[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

        c[ImGuiCol_FrameBg] = inputBg;
        c[ImGuiCol_FrameBgHovered] = ImVec4(0.19f, 0.20f, 0.23f, 1.0f);
        c[ImGuiCol_FrameBgActive] = ImVec4(0.24f, 0.25f, 0.28f, 1.0f);

        c[ImGuiCol_TitleBg] = graphite;
        c[ImGuiCol_TitleBgActive] = ImVec4(0.14f, 0.148f, 0.170f, 1.0f);
        c[ImGuiCol_TitleBgCollapsed] = graphite;
        c[ImGuiCol_MenuBarBg] = graphite;

        c[ImGuiCol_ScrollbarBg] = ImVec4(0.08f, 0.085f, 0.095f, 0.6f);
        c[ImGuiCol_ScrollbarGrab] = ImVec4(0.28f, 0.29f, 0.32f, 1.0f);
        c[ImGuiCol_ScrollbarGrabHovered] = brass;
        c[ImGuiCol_ScrollbarGrabActive] = brassHover;

        c[ImGuiCol_CheckMark] = brass;
        c[ImGuiCol_SliderGrab] = brass;
        c[ImGuiCol_SliderGrabActive] = brassHover;

        c[ImGuiCol_Button] = elevated;
        c[ImGuiCol_ButtonHovered] = ImVec4(0.24f, 0.22f, 0.18f, 1.0f);
        c[ImGuiCol_ButtonActive] = brassActive;

        c[ImGuiCol_Header] = ImVec4(0.21f, 0.19f, 0.15f, 1.0f);
        c[ImGuiCol_HeaderHovered] = ImVec4(0.29f, 0.24f, 0.16f, 1.0f);
        c[ImGuiCol_HeaderActive] = ImVec4(0.38f, 0.30f, 0.17f, 1.0f);

        c[ImGuiCol_Separator] = border;
        c[ImGuiCol_SeparatorHovered] = brass;
        c[ImGuiCol_SeparatorActive] = brassHover;

        c[ImGuiCol_ResizeGrip] = ImVec4(brass.x, brass.y, brass.z, 0.22f);
        c[ImGuiCol_ResizeGripHovered] = brass;
        c[ImGuiCol_ResizeGripActive] = brassHover;

        c[ImGuiCol_Tab] = graphite;
        c[ImGuiCol_TabHovered] = ImVec4(0.28f, 0.23f, 0.15f, 1.0f);
        c[ImGuiCol_TabSelected] = ImVec4(0.20f, 0.18f, 0.14f, 1.0f);
        c[ImGuiCol_TabSelectedOverline] = brass;
        c[ImGuiCol_TabDimmed] = graphite;
        c[ImGuiCol_TabDimmedSelected] = elevated;

        c[ImGuiCol_PlotLines] = brass;
        c[ImGuiCol_PlotLinesHovered] = brassHover;
        c[ImGuiCol_PlotHistogram] = silver;
        c[ImGuiCol_PlotHistogramHovered] = brassHover;

        c[ImGuiCol_TableHeaderBg] = graphite;
        c[ImGuiCol_TableBorderStrong] = border;
        c[ImGuiCol_TableBorderLight] = ImVec4(border.x, border.y, border.z, 0.5f);
        c[ImGuiCol_TableRowBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        c[ImGuiCol_TableRowBgAlt] = ImVec4(1.0f, 1.0f, 1.0f, 0.02f);

        c[ImGuiCol_TextSelectedBg] = brassSoft;
        c[ImGuiCol_DragDropTarget] = brassHover;
        c[ImGuiCol_NavCursor] = brass;
        c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.04f, 0.04f, 0.05f, 0.68f);
    }
}
