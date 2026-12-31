#include "horizon/UI/WorldSelectionMenu.hpp"

#include "horizon/Editor/EditorTheme.hpp"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace horizon::ui
{
    namespace fs = std::filesystem;

    namespace
    {
        ImU32 colU32(float r, float g, float b, float a = 1.0f)
        {
            return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a));
        }

        ImVec4 colV4(float r, float g, float b, float a = 1.0f)
        {
            return ImVec4(r, g, b, a);
        }

        void drawProceduralMapArt(
            ImDrawList* dl,
            const ImVec2& p0,
            const ImVec2& p1,
            const worldgen::MapDefinition& def,
            bool isSelected
        )
        {
            const float w = p1.x - p0.x;
            const float h = p1.y - p0.y;
            const bool isCity = (def.category == worldgen::MapCategory::City);
            const bool isOpen = (def.category == worldgen::MapCategory::ProceduralWorld);
            const bool avail = def.available;

            // Subtle sky/backdrop gradient matched to Horizon Graphite / Charcoal aesthetic.
            const ImU32 topCol = !avail
                ? colU32(0.075f, 0.080f, 0.092f, 1.0f)
                : (isCity ? colU32(0.11f, 0.14f, 0.20f, 1.0f)
                          : colU32(0.14f, 0.20f, 0.26f, 1.0f));
            const ImU32 botCol = !avail
                ? colU32(0.11f, 0.115f, 0.130f, 1.0f)
                : (isCity ? colU32(0.24f, 0.22f, 0.20f, 1.0f)
                          : colU32(0.32f, 0.29f, 0.25f, 1.0f));
            dl->AddRectFilledMultiColor(p0, p1, topCol, topCol, botCol, botCol);

            // Minimalist silhouette illustration if PNG preview is absent.
            const float baseY = p0.y + h * 0.78f;
            if (isCity)
            {
                const ImU32 bColA = avail ? colU32(0.10f, 0.11f, 0.13f, 0.95f) : colU32(0.12f, 0.125f, 0.14f, 0.55f);
                const ImU32 bColB = avail ? colU32(0.15f, 0.16f, 0.19f, 0.95f) : colU32(0.15f, 0.155f, 0.17f, 0.45f);
                const float bars[][3] = {
                    { 0.06f, 0.11f, 0.24f }, { 0.18f, 0.09f, 0.44f }, { 0.28f, 0.12f, 0.31f },
                    { 0.42f, 0.10f, 0.56f }, { 0.54f, 0.13f, 0.38f }, { 0.69f, 0.09f, 0.49f },
                    { 0.80f, 0.14f, 0.27f }
                };
                for (int i = 0; i < 7; ++i)
                {
                    const ImVec2 a(p0.x + w * bars[i][0], baseY - h * bars[i][2]);
                    const ImVec2 b(p0.x + w * (bars[i][0] + bars[i][1]), baseY);
                    dl->AddRectFilled(a, b, (i % 2 == 0) ? bColA : bColB);
                    if (avail && isSelected)
                        dl->AddLine(ImVec2(a.x, a.y), ImVec2(b.x, a.y),
                                    colU32(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 0.55f), 1.5f);
                }
                // Perspective avenue strip
                dl->AddQuadFilled(
                    ImVec2(p0.x + w * 0.44f, baseY),
                    ImVec2(p0.x + w * 0.56f, baseY),
                    ImVec2(p0.x + w * 0.80f, p1.y),
                    ImVec2(p0.x + w * 0.20f, p1.y),
                    avail ? colU32(0.18f, 0.185f, 0.20f, 1.0f) : colU32(0.12f, 0.125f, 0.14f, 0.7f));
                dl->AddLine(
                    ImVec2(p0.x + w * 0.50f, baseY),
                    ImVec2(p0.x + w * 0.50f, p1.y),
                    colU32(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, avail ? 0.65f : 0.22f), 2.0f);
            }
            else if (isOpen || def.category == worldgen::MapCategory::Mountain)
            {
                const ImU32 mBack = avail ? colU32(0.16f, 0.19f, 0.23f, 0.90f) : colU32(0.14f, 0.145f, 0.16f, 0.55f);
                const ImU32 mFront = avail ? colU32(0.12f, 0.15f, 0.14f, 0.95f) : colU32(0.11f, 0.115f, 0.13f, 0.60f);
                dl->AddTriangleFilled(
                    ImVec2(p0.x + w * 0.05f, baseY + h * 0.04f),
                    ImVec2(p0.x + w * 0.34f, p0.y + h * 0.24f),
                    ImVec2(p0.x + w * 0.68f, baseY + h * 0.04f), mBack);
                dl->AddTriangleFilled(
                    ImVec2(p0.x + w * 0.36f, baseY + h * 0.04f),
                    ImVec2(p0.x + w * 0.72f, p0.y + h * 0.30f),
                    ImVec2(p0.x + w * 1.02f, baseY + h * 0.04f), mFront);
                dl->AddRectFilled(ImVec2(p0.x, baseY), p1, avail ? colU32(0.14f, 0.18f, 0.13f, 0.95f) : colU32(0.11f, 0.115f, 0.125f, 0.8f));
                dl->AddBezierCubic(
                    ImVec2(p0.x + w * 0.48f, baseY),
                    ImVec2(p0.x + w * 0.34f, baseY + h * 0.08f),
                    ImVec2(p0.x + w * 0.66f, baseY + h * 0.14f),
                    ImVec2(p0.x + w * 0.46f, p1.y),
                    colU32(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, avail ? 0.50f : 0.18f), 4.0f);
            }
            else
            {
                dl->AddRectFilled(ImVec2(p0.x, baseY), p1, colU32(0.12f, 0.125f, 0.14f, 0.85f));
            }
        }
    }

    WorldSelectionMenu::~WorldSelectionMenu()
    {
        destroy();
    }

    void WorldSelectionMenu::initialize(const worldgen::MapRegistry& registry)
    {
        if (selectedMapId.empty() || !registry.findById(selectedMapId))
        {
            if (const auto* def = registry.getDefaultEntry())
                selectedMapId = def->id;
            else if (!registry.empty())
                selectedMapId = registry.getEntries().front().id;
        }
    }

    void WorldSelectionMenu::destroy()
    {
        for (auto& kv : previewCache)
        {
            if (kv.second.texture)
                kv.second.texture->destroy();
        }
        previewCache.clear();
    }

    void WorldSelectionMenu::setSelectedMapId(const std::string& id)
    {
        selectedMapId = id;
    }

    unsigned int WorldSelectionMenu::getOrLoadPreviewTexture(const worldgen::MapDefinition& def, int& outW, int& outH)
    {
        outW = 0;
        outH = 0;
        if (def.previewImagePath.empty()) return 0;

        auto& entry = previewCache[def.id];
        if (entry.loadAttempted)
        {
            if (entry.texture && entry.texture->isValid())
            {
                outW = entry.width;
                outH = entry.height;
                return entry.texture->id();
            }
            return 0;
        }

        entry.loadAttempted = true;
        std::error_code ec;
        if (!fs::exists(def.previewImagePath, ec) || !fs::is_regular_file(def.previewImagePath, ec))
            return 0;

        std::string err;
        auto data = TextureLoader::loadFromFile(def.previewImagePath, &err);
        if (!data || !data->isValid())
            return 0;

        auto gpu = std::make_unique<GpuTexture>();
        if (!gpu->upload(*data, false))
            return 0;

        entry.width = data->width;
        entry.height = data->height;
        entry.texture = std::move(gpu);
        outW = entry.width;
        outH = entry.height;
        return entry.texture->id();
    }

    WorldMenuAction WorldSelectionMenu::render(
        const worldgen::MapRegistry& registry,
        float viewportWidth,
        float viewportHeight,
        std::string& outSelectedMapId
    )
    {
        initialize(registry);
        WorldMenuAction action = WorldMenuAction::None;

        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(viewportWidth, viewportHeight), ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, colV4(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, 1.0f));

        constexpr ImGuiWindowFlags kRootFlags =
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

        ImGuiIO& mio = ImGui::GetIO();
        ImFont* uiFont = (mio.Fonts && mio.Fonts->Fonts.Size > 1) ? mio.Fonts->Fonts[1] : nullptr;
        if (uiFont) ImGui::PushFont(uiFont);

        ImGui::Begin("##HorizonWorldSelectionRoot", nullptr, kRootFlags);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // Subtle atmospheric background gradient + top brass accent rule.
        dl->AddRectFilledMultiColor(
            ImVec2(0.0f, 0.0f),
            ImVec2(viewportWidth, viewportHeight),
            colU32(0.070f, 0.074f, 0.086f, 1.0f),
            colU32(0.095f, 0.099f, 0.114f, 1.0f),
            colU32(0.115f, 0.110f, 0.105f, 1.0f),
            colU32(0.078f, 0.082f, 0.094f, 1.0f));
        dl->AddRectFilled(
            ImVec2(0.0f, 0.0f),
            ImVec2(viewportWidth, 3.0f),
            colU32(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 0.95f));

        const float padX = std::clamp(viewportWidth * 0.045f, 28.0f, 72.0f);
        const float topBarY = 30.0f;

        // Branding header
        ImGui::SetCursorPos(ImVec2(padX, topBarY));
        ImGui::BeginGroup();
        ImGui::SetWindowFontScale(0.76f);
        ImGui::TextColored(colV4(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f),
                           "HORIZON DRIVE  //  HORIZON ENGINE");
        ImGui::SetWindowFontScale(1.38f);
        ImGui::TextColored(colV4(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, 1.0f),
                           "WORLD SELECTION");
        ImGui::SetWindowFontScale(0.70f);
        ImGui::TextColored(colV4(Palette::kMutedR, Palette::kMutedG, Palette::kMutedB, 1.0f),
                           "Select a driving environment. Maps load on demand to keep memory lightweight.");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::EndGroup();

        // Top-right available map counter pill
        {
            char pill[64];
            std::snprintf(pill, sizeof(pill), "%zu READY  |  %zu TOTAL",
                          registry.getAvailableCount(), registry.getEntries().size());
            ImGui::SetWindowFontScale(0.62f);
            const ImVec2 ts = ImGui::CalcTextSize(pill);
            const float px = viewportWidth - padX - ts.x - 28.0f;
            const float py = topBarY + 12.0f;
            dl->AddRectFilled(ImVec2(px, py), ImVec2(px + ts.x + 28.0f, py + 30.0f),
                              colU32(Palette::kCharcoalR, Palette::kCharcoalG, Palette::kCharcoalB, 0.95f), 4.0f);
            dl->AddRect(ImVec2(px, py), ImVec2(px + ts.x + 28.0f, py + 30.0f),
                        colU32(Palette::kBorderR, Palette::kBorderG, Palette::kBorderB, 1.0f), 4.0f);
            dl->AddText(ImVec2(px + 14.0f, py + 7.0f),
                        colU32(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f), pill);
            ImGui::SetWindowFontScale(1.0f);
        }

        const float headerEndY = topBarY + 106.0f;
        dl->AddLine(ImVec2(padX, headerEndY), ImVec2(viewportWidth - padX, headerEndY),
                    colU32(Palette::kBorderR, Palette::kBorderG, Palette::kBorderB, 0.85f), 1.0f);

        // Card row geometry
        const float footerH = 152.0f;
        const float cardsTopY = headerEndY + 26.0f;
        const float availCardsW = viewportWidth - padX * 2.0f;
        const float availCardsH = std::max(210.0f, viewportHeight - cardsTopY - footerH - 22.0f);
        const auto& entries = registry.getEntries();
        const int cardCount = static_cast<int>(entries.size());
        const float gap = 20.0f;
        const int cols = std::max(1, std::min(cardCount, 4));
        const float cardW = std::clamp((availCardsW - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols), 220.0f, 380.0f);
        const float cardH = std::clamp(availCardsH, 230.0f, 340.0f);

        const float rowTotalW = cardW * static_cast<float>(cols) + gap * static_cast<float>(cols - 1);
        const float startX = padX + std::max(0.0f, (availCardsW - rowTotalW) * 0.5f);

        const worldgen::MapDefinition* selectedDef = nullptr;

        for (int i = 0; i < cardCount; ++i)
        {
            const auto& def = entries[static_cast<std::size_t>(i)];
            const bool isSelected = (def.id == selectedMapId);
            if (isSelected) selectedDef = &def;

            const float cx = startX + static_cast<float>(i % cols) * (cardW + gap);
            const float cy = cardsTopY;
            const ImVec2 p0(cx, cy);
            const ImVec2 p1(cx + cardW, cy + cardH);

            ImGui::PushID(def.id.c_str());
            ImGui::SetCursorPos(p0);
            ImGui::InvisibleButton("##MapCardBtn", ImVec2(cardW, cardH));
            const bool hovered = ImGui::IsItemHovered();
            const bool clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
            const bool doubleClicked = hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

            if (clicked && def.available)
            {
                selectedMapId = def.id;
                selectedDef = &def;
                errorMessage.clear();
            }
            if (doubleClicked && def.available)
            {
                selectedMapId = def.id;
                selectedDef = &def;
                action = WorldMenuAction::PlaySelected;
            }

            // Card container
            const ImU32 cardBg = isSelected
                ? colU32(Palette::kElevatedR, Palette::kElevatedG, Palette::kElevatedB, 1.0f)
                : colU32(Palette::kCharcoalR, Palette::kCharcoalG, Palette::kCharcoalB, def.available ? 0.96f : 0.62f);
            dl->AddRectFilled(p0, p1, cardBg, 6.0f);

            // Preview area
            const float imgH = cardH * 0.58f;
            const ImVec2 imgP0(p0.x + 2.0f, p0.y + 2.0f);
            const ImVec2 imgP1(p1.x - 2.0f, p0.y + imgH);
            int tw = 0, th = 0;
            const unsigned int texId = getOrLoadPreviewTexture(def, tw, th);
            if (texId != 0 && tw > 0 && th > 0)
            {
                // Aspect-fill crop so landscape screenshots fit cleanly with zero stretching.
                const float dstAspect = (imgP1.x - imgP0.x) / std::max(1.0f, imgP1.y - imgP0.y);
                const float srcAspect = static_cast<float>(tw) / static_cast<float>(th);
                ImVec2 uv0(0.0f, 1.0f), uv1(1.0f, 0.0f);
                // TextureLoader::loadFromFile returns top-down RGBA uploaded straight to GL (v=0 is top).
                uv0 = ImVec2(0.0f, 0.0f);
                uv1 = ImVec2(1.0f, 1.0f);
                if (srcAspect > dstAspect)
                {
                    const float crop = (1.0f - dstAspect / srcAspect) * 0.5f;
                    uv0.x = crop; uv1.x = 1.0f - crop;
                }
                else
                {
                    const float crop = (1.0f - srcAspect / dstAspect) * 0.5f;
                    uv0.y = crop; uv1.y = 1.0f - crop;
                }
                const ImU32 tint = def.available ? colU32(1.0f, 1.0f, 1.0f, 1.0f) : colU32(0.45f, 0.45f, 0.48f, 0.8f);
                dl->AddImage(static_cast<ImTextureID>(static_cast<std::uintptr_t>(texId)), imgP0, imgP1, uv0, uv1, tint);
                // Subtle bottom vignette for crisp title separation
                dl->AddRectFilledMultiColor(
                    ImVec2(imgP0.x, imgP1.y - 36.0f), imgP1,
                    colU32(0.0f, 0.0f, 0.0f, 0.0f), colU32(0.0f, 0.0f, 0.0f, 0.0f),
                    colU32(Palette::kCharcoalR, Palette::kCharcoalG, Palette::kCharcoalB, 0.92f),
                    colU32(Palette::kCharcoalR, Palette::kCharcoalG, Palette::kCharcoalB, 0.92f));
            }
            else
            {
                drawProceduralMapArt(dl, imgP0, imgP1, def, isSelected);
            }

            // Availability / Category badge top-left inside preview
            ImGui::SetWindowFontScale(0.55f);
            const char* badgeText = !def.available
                ? "COMING SOON"
                : (def.isDefault ? "DEFAULT  //  CITY" : (def.category == worldgen::MapCategory::ProceduralWorld ? "OPEN WORLD" : worldgen::mapCategoryToString(def.category)));
            const ImVec2 bsz = ImGui::CalcTextSize(badgeText);
            const ImVec2 bp0(p0.x + 12.0f, p0.y + 12.0f);
            const ImVec2 bp1(bp0.x + bsz.x + 16.0f, bp0.y + 22.0f);
            dl->AddRectFilled(bp0, bp1,
                              def.available ? colU32(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, 0.88f)
                                            : colU32(0.14f, 0.14f, 0.16f, 0.92f), 3.0f);
            dl->AddRect(bp0, bp1,
                        def.available ? colU32(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 0.85f)
                                      : colU32(Palette::kBorderR, Palette::kBorderG, Palette::kBorderB, 0.7f), 3.0f);
            dl->AddText(ImVec2(bp0.x + 8.0f, bp0.y + 3.5f),
                        def.available ? colU32(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f)
                                      : colU32(Palette::kMutedR, Palette::kMutedG, Palette::kMutedB, 0.9f), badgeText);

            // Top-right SELECTED check pill
            if (isSelected && def.available)
            {
                const char* selTxt = "SELECTED";
                const ImVec2 ssz = ImGui::CalcTextSize(selTxt);
                const ImVec2 sp1(p1.x - 12.0f, p0.y + 34.0f);
                const ImVec2 sp0(sp1.x - ssz.x - 16.0f, p0.y + 12.0f);
                dl->AddRectFilled(sp0, sp1, colU32(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 0.95f), 3.0f);
                dl->AddText(ImVec2(sp0.x + 8.0f, sp0.y + 3.5f),
                            colU32(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, 1.0f), selTxt);
            }
            ImGui::SetWindowFontScale(1.0f);

            // Card text content
            const float textX = p0.x + 14.0f;
            float textY = p0.y + imgH + 12.0f;
            ImGui::SetWindowFontScale(0.84f);
            dl->AddText(ImVec2(textX, textY),
                        def.available ? colU32(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, 1.0f)
                                      : colU32(Palette::kMutedR, Palette::kMutedG, Palette::kMutedB, 0.72f),
                        def.displayName.c_str());
            textY += 28.0f;

            ImGui::SetWindowFontScale(0.56f);
            dl->AddText(nullptr, ImGui::GetFontSize(), ImVec2(textX, textY),
                        def.available ? colU32(Palette::kMutedR, Palette::kMutedG, Palette::kMutedB, 0.95f)
                                      : colU32(Palette::kMutedR, Palette::kMutedG, Palette::kMutedB, 0.48f),
                        def.description.c_str(), nullptr, cardW - 28.0f);

            // Bottom tag strip
            if (!def.tags.empty())
            {
                float tagX = textX;
                const float tagY = p1.y - 30.0f;
                ImGui::SetWindowFontScale(0.50f);
                const std::size_t maxTags = std::min<std::size_t>(def.tags.size(), 3);
                for (std::size_t ti = 0; ti < maxTags; ++ti)
                {
                    const ImVec2 tsz = ImGui::CalcTextSize(def.tags[ti].c_str());
                    if (tagX + tsz.x + 14.0f > p1.x - 10.0f) break;
                    dl->AddRectFilled(ImVec2(tagX, tagY), ImVec2(tagX + tsz.x + 12.0f, tagY + 19.0f),
                                      colU32(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, def.available ? 0.92f : 0.45f), 3.0f);
                    dl->AddText(ImVec2(tagX + 6.0f, tagY + 2.5f),
                                colU32(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, def.available ? 0.85f : 0.42f),
                                def.tags[ti].c_str());
                    tagX += tsz.x + 18.0f;
                }
            }
            ImGui::SetWindowFontScale(1.0f);

            // Card border highlight
            const ImU32 borderCol = isSelected
                ? colU32(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f)
                : (hovered && def.available
                   ? colU32(Palette::kBrassHoverR, Palette::kBrassHoverG, Palette::kBrassHoverB, 0.72f)
                   : colU32(Palette::kBorderR, Palette::kBorderG, Palette::kBorderB, def.available ? 0.85f : 0.40f));
            dl->AddRect(p0, p1, borderCol, 6.0f, 0, isSelected ? 2.5f : 1.0f);

            ImGui::PopID();
        }

        // Bottom details + action bar panel
        const float footY = viewportHeight - footerH;
        dl->AddRectFilled(ImVec2(0.0f, footY), ImVec2(viewportWidth, viewportHeight),
                          colU32(Palette::kCharcoalR, Palette::kCharcoalG, Palette::kCharcoalB, 0.98f));
        dl->AddLine(ImVec2(0.0f, footY), ImVec2(viewportWidth, footY),
                    colU32(Palette::kBorderR, Palette::kBorderG, Palette::kBorderB, 1.0f), 1.0f);

        // Selected environment info on the left
        ImGui::SetCursorPos(ImVec2(padX, footY + 22.0f));
        ImGui::BeginGroup();
        if (selectedDef)
        {
            ImGui::SetWindowFontScale(0.60f);
            ImGui::TextColored(colV4(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f),
                               "SELECTED ENVIRONMENT  //  %s",
                               worldgen::mapCategoryToString(selectedDef->category));
            ImGui::SetWindowFontScale(0.95f);
            ImGui::TextColored(colV4(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, 1.0f),
                               "%s", selectedDef->displayName.c_str());
            ImGui::SetWindowFontScale(0.60f);
            ImGui::PushTextWrapPos(viewportWidth - padX - 360.0f);
            ImGui::TextColored(colV4(Palette::kMutedR, Palette::kMutedG, Palette::kMutedB, 1.0f),
                               "%s", selectedDef->description.c_str());
            ImGui::PopTextWrapPos();
            if (!errorMessage.empty())
            {
                ImGui::Spacing();
                ImGui::TextColored(colV4(0.95f, 0.36f, 0.30f, 1.0f), "ERROR: %s", errorMessage.c_str());
            }
            else if (isLoading)
            {
                ImGui::Spacing();
                ImGui::TextColored(colV4(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f),
                                   "%s", loadingLabel.empty() ? "Loading environment..." : loadingLabel.c_str());
            }
        }
        ImGui::SetWindowFontScale(1.0f);
        ImGui::EndGroup();

        // Action buttons on the right: BACK / QUIT and primary brass PLAY
        const float btnH = 52.0f;
        const float playW = 190.0f;
        const float backW = 132.0f;
        const float btnY = footY + (footerH - btnH) * 0.5f;
        const float playX = viewportWidth - padX - playW;
        const float backX = playX - backW - 14.0f;

        ImGui::SetWindowFontScale(0.72f);
        ImGui::SetCursorPos(ImVec2(backX, btnY));
        ImGui::PushStyleColor(ImGuiCol_Button, colV4(Palette::kElevatedR, Palette::kElevatedG, Palette::kElevatedB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colV4(Palette::kBorderR, Palette::kBorderG, Palette::kBorderB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, colV4(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, colV4(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
        if (ImGui::Button("BACK", ImVec2(backW, btnH)))
            action = WorldMenuAction::BackOrQuit;
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);

        const bool canPlay = (selectedDef != nullptr && selectedDef->available && !isLoading);
        ImGui::SetCursorPos(ImVec2(playX, btnY));
        if (!canPlay) ImGui::BeginDisabled();
        ImGui::PushStyleColor(ImGuiCol_Button, colV4(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colV4(Palette::kBrassHoverR, Palette::kBrassHoverG, Palette::kBrassHoverB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, colV4(Palette::kBrassActiveR, Palette::kBrassActiveG, Palette::kBrassActiveB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, colV4(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
        if (ImGui::Button(isLoading ? "LOADING..." : "PLAY", ImVec2(playW, btnH)))
            action = WorldMenuAction::PlaySelected;
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);
        if (!canPlay) ImGui::EndDisabled();
        ImGui::SetWindowFontScale(1.0f);

        // Required CC-BY 4.0 city model attribution (always visible on the selection screen)
        ImGui::SetCursorPos(ImVec2(padX, viewportHeight - 20.0f));
        ImGui::SetWindowFontScale(0.42f);
        ImGui::TextColored(colV4(Palette::kMutedR, Palette::kMutedG, Palette::kMutedB, 0.90f),
                           "City credit: \"low poly city\" by Igor Tretyakov (sketchfab.com/vdv77), CC-BY 4.0 — modified (rescaled, recoloured, tiled, simplified).");
        ImGui::SetWindowFontScale(1.0f);

        // Keyboard shortcuts: Enter = Play selected, Escape = Back/Quit
        if (canPlay && ImGui::IsKeyPressed(ImGuiKey_Enter, false))
            action = WorldMenuAction::PlaySelected;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            action = WorldMenuAction::BackOrQuit;

        ImGui::End();
        if (uiFont) ImGui::PopFont();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);

        outSelectedMapId = selectedMapId;
        return action;
    }

    PauseMenuAction WorldSelectionMenu::renderPauseOverlay(
        const std::string& activeMapDisplayName,
        float viewportWidth,
        float viewportHeight
    )
    {
        PauseMenuAction action = PauseMenuAction::None;

        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(viewportWidth, viewportHeight), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, colV4(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, 0.62f));
        ImGui::Begin("##PauseDimBackdrop", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs);
        ImGui::End();
        ImGui::PopStyleColor();

        const float pw = 360.0f;
        const float ph = 330.0f;
        ImGui::SetNextWindowPos(ImVec2((viewportWidth - pw) * 0.5f, (viewportHeight - ph) * 0.5f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(pw, ph), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, colV4(Palette::kCharcoalR, Palette::kCharcoalG, Palette::kCharcoalB, 0.98f));
        ImGui::PushStyleColor(ImGuiCol_Border, colV4(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 0.85f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(28.0f, 24.0f));
        ImGuiIO& pio = ImGui::GetIO();
        ImFont* pFont = (pio.Fonts && pio.Fonts->Fonts.Size > 1) ? pio.Fonts->Fonts[1] : nullptr;
        if (pFont) ImGui::PushFont(pFont);
        ImGui::Begin("##HorizonPausePanel", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

        ImGui::SetWindowFontScale(0.62f);
        ImGui::TextColored(colV4(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f), "HORIZON DRIVE  //  PAUSED");
        ImGui::SetWindowFontScale(0.95f);
        ImGui::TextColored(colV4(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, 1.0f), "%s", activeMapDisplayName.c_str());
        ImGui::SetWindowFontScale(1.0f);
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const float bw = pw - 56.0f;
        ImGui::SetWindowFontScale(0.68f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, colV4(Palette::kBrassR, Palette::kBrassG, Palette::kBrassB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colV4(Palette::kBrassHoverR, Palette::kBrassHoverG, Palette::kBrassHoverB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, colV4(Palette::kBrassActiveR, Palette::kBrassActiveG, Palette::kBrassActiveB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, colV4(Palette::kGraphiteR, Palette::kGraphiteG, Palette::kGraphiteB, 1.0f));
        if (ImGui::Button("RESUME", ImVec2(bw, 42.0f))) action = PauseMenuAction::Resume;
        ImGui::PopStyleColor(4);

        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Button, colV4(Palette::kElevatedR, Palette::kElevatedG, Palette::kElevatedB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, colV4(Palette::kBorderR, Palette::kBorderG, Palette::kBorderB, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, colV4(Palette::kSilverR, Palette::kSilverG, Palette::kSilverB, 1.0f));
        if (ImGui::Button("WORLD SELECTION", ImVec2(bw, 42.0f))) action = PauseMenuAction::OpenWorldSelection;
        ImGui::Spacing();
        if (ImGui::Button("QUIT", ImVec2(bw, 42.0f))) action = PauseMenuAction::Quit;
        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar();
        ImGui::Spacing();
        ImGui::SetWindowFontScale(0.40f);
        ImGui::TextWrapped("City: \"low poly city\" by Igor Tretyakov (sketchfab.com/vdv77), CC-BY 4.0 (modified).");
        ImGui::SetWindowFontScale(1.0f);

        ImGui::End();
        if (pFont) ImGui::PopFont();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);
        return action;
    }
}
