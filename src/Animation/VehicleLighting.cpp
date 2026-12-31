#include "horizon/Animation/VehicleLighting.hpp"

#include "horizon/Scene/World.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

namespace horizon
{
    namespace
    {
        std::string trimCopy(const std::string& s)
        {
            const std::size_t a = s.find_first_not_of(" \t\r\n");
            if (a == std::string::npos) return {};
            const std::size_t b = s.find_last_not_of(" \t\r\n");
            return s.substr(a, b - a + 1);
        }

        Vec3 parseVec3(const std::string& s, const Vec3& fallback)
        {
            Vec3 v = fallback;
            char c1 = 0, c2 = 0;
            std::istringstream iss(s);
            if (!(iss >> v.x >> c1 >> v.y >> c2 >> v.z)) return fallback;
            return v.isFinite() ? v : fallback;
        }

        std::string joinList(const std::vector<std::string>& items)
        {
            std::string out;
            for (std::size_t i = 0; i < items.size(); ++i)
            {
                if (i > 0) out.push_back(',');
                out += items[i];
            }
            return out;
        }

        std::vector<std::string> splitList(const std::string& s)
        {
            std::vector<std::string> out;
            std::istringstream iss(s);
            std::string tok;
            while (std::getline(iss, tok, ','))
            {
                const std::string t = trimCopy(tok);
                if (!t.empty()) out.push_back(t);
            }
            return out;
        }

        float smoothExp(float cur, float target, float rate, float dt) noexcept
        {
            if (dt <= 0.0f || rate <= 0.0f) return target;
            const float alpha = 1.0f - std::exp(-rate * dt);
            return cur + (target - cur) * alpha;
        }

        void collectSubtree(const World& world, std::uint64_t id, std::vector<std::uint64_t>& out)
        {
            out.push_back(id);
            for (const auto* child : world.getChildren(id))
            {
                if (child) collectSubtree(world, child->getId(), out);
            }
        }
    }

    void VehicleLightingConfig::sanitize() noexcept
    {
        lowBeamIntensity = std::clamp(std::isfinite(lowBeamIntensity) ? lowBeamIntensity : 8.5f, 0.0f, 50.0f);
        lowBeamRange = std::clamp(std::isfinite(lowBeamRange) ? lowBeamRange : 38.0f, 2.0f, 150.0f);
        lowBeamInnerDeg = std::clamp(lowBeamInnerDeg, 2.0f, 80.0f);
        lowBeamOuterDeg = std::clamp(std::max(lowBeamOuterDeg, lowBeamInnerDeg + 1.0f), 4.0f, 88.0f);
        lowBeamPitchDeg = std::clamp(lowBeamPitchDeg, -45.0f, 20.0f);

        highBeamIntensity = std::clamp(std::isfinite(highBeamIntensity) ? highBeamIntensity : 16.5f, 0.0f, 60.0f);
        highBeamRange = std::clamp(std::isfinite(highBeamRange) ? highBeamRange : 76.0f, 4.0f, 220.0f);
        highBeamInnerDeg = std::clamp(highBeamInnerDeg, 2.0f, 82.0f);
        highBeamOuterDeg = std::clamp(std::max(highBeamOuterDeg, highBeamInnerDeg + 1.0f), 4.0f, 89.0f);
        highBeamPitchDeg = std::clamp(highBeamPitchDeg, -45.0f, 20.0f);

        blinkFrequencyHz = std::clamp(std::isfinite(blinkFrequencyHz) ? blinkFrequencyHz : 1.8f, 0.25f, 8.0f);
        fadeRate = std::clamp(std::isfinite(fadeRate) ? fadeRate : 16.0f, 1.0f, 100.0f);
        headlightLowEmissive = std::max(0.0f, headlightLowEmissive);
        headlightHighEmissive = std::max(0.0f, headlightHighEmissive);
        tailRunningEmissive = std::max(0.0f, tailRunningEmissive);
        brakeOnEmissive = std::max(0.0f, brakeOnEmissive);
        reverseOnEmissive = std::max(0.0f, reverseOnEmissive);
        indicatorOnEmissive = std::max(0.0f, indicatorOnEmissive);
    }

    bool VehicleLightingConfig::saveToFile(const std::string& path, std::string* outError) const
    {
        std::ofstream os(path, std::ios::trunc);
        if (!os)
        {
            if (outError) *outError = "Cannot open lighting config for writing: " + path;
            return false;
        }
        os << "# Horizon Engine Vehicle Lighting Config (.hvlight)\n";
        os << "[vehicle_lighting]\n";
        os << "format_version=" << formatVersion << "\n";
        os << "profile_name=" << profileName << "\n";
        os << "enable_dynamic_lights=" << (enableDynamicLights ? 1 : 0) << "\n";
        os << "headlight_left_offset=" << headlightLeftOffset.x << "," << headlightLeftOffset.y << "," << headlightLeftOffset.z << "\n";
        os << "headlight_right_offset=" << headlightRightOffset.x << "," << headlightRightOffset.y << "," << headlightRightOffset.z << "\n";
        os << "low_color=" << lowBeamColor.x << "," << lowBeamColor.y << "," << lowBeamColor.z << "\n";
        os << "low_intensity=" << lowBeamIntensity << "\n";
        os << "low_range=" << lowBeamRange << "\n";
        os << "low_inner_deg=" << lowBeamInnerDeg << "\n";
        os << "low_outer_deg=" << lowBeamOuterDeg << "\n";
        os << "low_pitch_deg=" << lowBeamPitchDeg << "\n";
        os << "high_color=" << highBeamColor.x << "," << highBeamColor.y << "," << highBeamColor.z << "\n";
        os << "high_intensity=" << highBeamIntensity << "\n";
        os << "high_range=" << highBeamRange << "\n";
        os << "high_inner_deg=" << highBeamInnerDeg << "\n";
        os << "high_outer_deg=" << highBeamOuterDeg << "\n";
        os << "high_pitch_deg=" << highBeamPitchDeg << "\n";
        os << "blink_hz=" << blinkFrequencyHz << "\n";
        os << "fade_rate=" << fadeRate << "\n";
        os << "emissive_headlight_low=" << headlightLowEmissive << "\n";
        os << "emissive_headlight_high=" << headlightHighEmissive << "\n";
        os << "emissive_tail_running=" << tailRunningEmissive << "\n";
        os << "emissive_brake=" << brakeOnEmissive << "\n";
        os << "emissive_reverse=" << reverseOnEmissive << "\n";
        os << "emissive_indicator=" << indicatorOnEmissive << "\n";
        os << "nodes_headlight_l=" << joinList(headlightLeftNodes) << "\n";
        os << "nodes_headlight_r=" << joinList(headlightRightNodes) << "\n";
        os << "nodes_brake_l=" << joinList(brakeLeftNodes) << "\n";
        os << "nodes_brake_r=" << joinList(brakeRightNodes) << "\n";
        os << "nodes_reverse_l=" << joinList(reverseLeftNodes) << "\n";
        os << "nodes_reverse_r=" << joinList(reverseRightNodes) << "\n";
        os << "nodes_indicator_l=" << joinList(indicatorLeftNodes) << "\n";
        os << "nodes_indicator_r=" << joinList(indicatorRightNodes) << "\n";
        return os.good();
    }

    bool VehicleLightingConfig::loadFromFile(const std::string& path, std::string* outError)
    {
        std::ifstream is(path);
        if (!is)
        {
            if (outError) *outError = "Cannot open lighting config: " + path;
            return false;
        }
        VehicleLightingConfig loaded;
        bool sawHeader = false;
        std::string line;
        while (std::getline(is, line))
        {
            const std::string t = trimCopy(line);
            if (t.empty() || t[0] == '#') continue;
            if (t == "[vehicle_lighting]") { sawHeader = true; continue; }
            const std::size_t eq = t.find('=');
            if (eq == std::string::npos) continue;
            const std::string k = trimCopy(t.substr(0, eq));
            const std::string v = trimCopy(t.substr(eq + 1));

            if (k == "format_version") loaded.formatVersion = std::stoi(v);
            else if (k == "profile_name") loaded.profileName = v;
            else if (k == "enable_dynamic_lights") loaded.enableDynamicLights = (v != "0" && v != "false");
            else if (k == "headlight_left_offset") loaded.headlightLeftOffset = parseVec3(v, loaded.headlightLeftOffset);
            else if (k == "headlight_right_offset") loaded.headlightRightOffset = parseVec3(v, loaded.headlightRightOffset);
            else if (k == "low_color") loaded.lowBeamColor = parseVec3(v, loaded.lowBeamColor);
            else if (k == "low_intensity") loaded.lowBeamIntensity = std::stof(v);
            else if (k == "low_range") loaded.lowBeamRange = std::stof(v);
            else if (k == "low_inner_deg") loaded.lowBeamInnerDeg = std::stof(v);
            else if (k == "low_outer_deg") loaded.lowBeamOuterDeg = std::stof(v);
            else if (k == "low_pitch_deg") loaded.lowBeamPitchDeg = std::stof(v);
            else if (k == "high_color") loaded.highBeamColor = parseVec3(v, loaded.highBeamColor);
            else if (k == "high_intensity") loaded.highBeamIntensity = std::stof(v);
            else if (k == "high_range") loaded.highBeamRange = std::stof(v);
            else if (k == "high_inner_deg") loaded.highBeamInnerDeg = std::stof(v);
            else if (k == "high_outer_deg") loaded.highBeamOuterDeg = std::stof(v);
            else if (k == "high_pitch_deg") loaded.highBeamPitchDeg = std::stof(v);
            else if (k == "blink_hz") loaded.blinkFrequencyHz = std::stof(v);
            else if (k == "fade_rate") loaded.fadeRate = std::stof(v);
            else if (k == "emissive_headlight_low") loaded.headlightLowEmissive = std::stof(v);
            else if (k == "emissive_headlight_high") loaded.headlightHighEmissive = std::stof(v);
            else if (k == "emissive_tail_running") loaded.tailRunningEmissive = std::stof(v);
            else if (k == "emissive_brake") loaded.brakeOnEmissive = std::stof(v);
            else if (k == "emissive_reverse") loaded.reverseOnEmissive = std::stof(v);
            else if (k == "emissive_indicator") loaded.indicatorOnEmissive = std::stof(v);
            else if (k == "nodes_headlight_l") loaded.headlightLeftNodes = splitList(v);
            else if (k == "nodes_headlight_r") loaded.headlightRightNodes = splitList(v);
            else if (k == "nodes_brake_l") loaded.brakeLeftNodes = splitList(v);
            else if (k == "nodes_brake_r") loaded.brakeRightNodes = splitList(v);
            else if (k == "nodes_reverse_l") loaded.reverseLeftNodes = splitList(v);
            else if (k == "nodes_reverse_r") loaded.reverseRightNodes = splitList(v);
            else if (k == "nodes_indicator_l") loaded.indicatorLeftNodes = splitList(v);
            else if (k == "nodes_indicator_r") loaded.indicatorRightNodes = splitList(v);
        }
        if (!sawHeader)
        {
            if (outError) *outError = "Missing [vehicle_lighting] header in: " + path;
            return false;
        }
        loaded.sanitize();
        *this = std::move(loaded);
        return true;
    }

    VehicleLightingConfig VehicleLightingConfig::fromAnimationConfig(const VehicleAnimationConfig& animCfg)
    {
        VehicleLightingConfig lc;
        lc.profileName = animCfg.profileName + "_Lights";
        lc.blinkFrequencyHz = animCfg.indicatorBlinkHz;
        for (std::size_t i = 0; i < animCfg.headlights.size(); ++i)
            ((i % 2 == 0) ? lc.headlightLeftNodes : lc.headlightRightNodes).push_back(animCfg.headlights[i].nodeName);
        for (std::size_t i = 0; i < animCfg.brakeLights.size(); ++i)
            ((i % 2 == 0) ? lc.brakeLeftNodes : lc.brakeRightNodes).push_back(animCfg.brakeLights[i].nodeName);
        for (std::size_t i = 0; i < animCfg.reverseLights.size(); ++i)
            ((i % 2 == 0) ? lc.reverseLeftNodes : lc.reverseRightNodes).push_back(animCfg.reverseLights[i].nodeName);
        for (const auto& b : animCfg.leftIndicators) lc.indicatorLeftNodes.push_back(b.nodeName);
        for (const auto& b : animCfg.rightIndicators) lc.indicatorRightNodes.push_back(b.nodeName);
        lc.sanitize();
        return lc;
    }

    std::size_t VehicleLightingController::resolveNodeList(
        const std::vector<std::uint64_t>& subtree,
        World& world,
        const std::vector<std::string>& names,
        std::vector<std::uint64_t>& outIds,
        std::size_t& missingCounter)
    {
        outIds.clear();
        for (const auto& name : names)
        {
            if (name.empty()) continue;
            bool found = false;
            for (std::uint64_t id : subtree)
            {
                const auto* go = world.findObjectById(id);
                if (go && go->getName() == name)
                {
                    if (go->getMesh() != nullptr)
                    {
                        outIds.push_back(id);
                    }
                    else
                    {
                        // Multi-primitive GLB lamp assembly: bind non-black mesh children (lens/reflector/projector)
                        // so bezels/housings (Trim_Gloss_Black) never glow erroneously.
                        std::vector<std::uint64_t> kids;
                        collectSubtree(world, id, kids);
                        std::size_t added = 0;
                        for (std::uint64_t kid : kids)
                        {
                            if (kid == id) continue;
                            const auto* kgo = world.findObjectById(kid);
                            if (!kgo || kgo->getMesh() == nullptr) continue;
                            const auto& c = kgo->getMaterial().color;
                            const float lum = std::max({ c.x, c.y, c.z });
                            if (lum > 0.08f || kgo->getMaterial().emissionEnabled)
                            {
                                outIds.push_back(kid);
                                ++added;
                            }
                        }
                        if (added == 0) outIds.push_back(id);
                    }
                    found = true;
                    break;
                }
            }
            if (!found)
            {
                ++missingCounter;
                std::cerr << "[VehicleLighting] Warning: Lamp node '" << name << "' not found under vehicle root.\n";
            }
        }
        return outIds.size();
    }

    void VehicleLightingController::applyEmissiveList(
        World& world,
        const std::vector<std::uint64_t>& ids,
        const Vec3& color,
        float intensity) noexcept
    {
        const bool enabled = (intensity > 0.005f);
        for (std::uint64_t id : ids)
        {
            if (auto* go = world.findObjectById(id))
            {
                auto& m = go->getMaterial();
                m.emissiveColor = color;
                m.emissiveIntensity = intensity;
                m.emissionEnabled = enabled;
            }
        }
    }

    bool VehicleLightingController::bind(World& world, std::uint64_t vehicleRootId, const VehicleLightingConfig& cfg)
    {
        unbind(&world);
        if (!world.findObjectById(vehicleRootId)) return false;

        rootId = vehicleRootId;
        config = cfg;
        config.sanitize();

        std::vector<std::uint64_t> subtree;
        collectSubtree(world, vehicleRootId, subtree);
        resetState();
        std::size_t missing = 0;
        state.boundHeadlightLeft  = resolveNodeList(subtree, world, config.headlightLeftNodes, headlightLeftIds, missing);
        state.boundHeadlightRight = resolveNodeList(subtree, world, config.headlightRightNodes, headlightRightIds, missing);
        state.boundBrakeLeft      = resolveNodeList(subtree, world, config.brakeLeftNodes, brakeLeftIds, missing);
        state.boundBrakeRight     = resolveNodeList(subtree, world, config.brakeRightNodes, brakeRightIds, missing);
        state.boundReverseLeft    = resolveNodeList(subtree, world, config.reverseLeftNodes, reverseLeftIds, missing);
        state.boundReverseRight   = resolveNodeList(subtree, world, config.reverseRightNodes, reverseRightIds, missing);
        state.boundIndicatorLeft  = resolveNodeList(subtree, world, config.indicatorLeftNodes, indicatorLeftIds, missing);
        state.boundIndicatorRight = resolveNodeList(subtree, world, config.indicatorRightNodes, indicatorRightIds, missing);
        state.missingBindingCount = missing;

        // Create 2 persistent Spot headlight emitters parented to vehicle root (zero per-frame alloc).
        const char* kNames[2] = { "HeadlightEmitter_L", "HeadlightEmitter_R" };
        const Vec3 kOffsets[2] = { config.headlightLeftOffset, config.headlightRightOffset };
        for (int i = 0; i < 2; ++i)
        {
            GameObject* existing = nullptr;
            for (const auto* child : world.getChildren(vehicleRootId))
            {
                if (child && child->getName() == kNames[i]) { existing = world.findObjectById(child->getId()); break; }
            }
            GameObject& emitter = existing ? *existing : world.createObject(kNames[i]);
            if (!existing) world.reparentObject(emitter.getId(), vehicleRootId);
            emitter.getTransform().position = kOffsets[i];
            auto& l = emitter.getLight();
            l.type = LightType::Spot;
            l.enabled = false;
            l.color = config.lowBeamColor;
            l.intensity = 0.0f;
            l.range = config.lowBeamRange;
            l.spotInnerAngleDeg = config.lowBeamInnerDeg;
            l.spotOuterAngleDeg = config.lowBeamOuterDeg;
            l.direction = Vec3(0.0f, std::sin(toRadians(config.lowBeamPitchDeg)), -std::cos(toRadians(config.lowBeamPitchDeg))).normalized();
            emitterIds[static_cast<std::size_t>(i)] = emitter.getId();
        }

        bound = true;
        return true;
    }

    void VehicleLightingController::unbind(World* world) noexcept
    {
        if (world)
        {
            for (std::uint64_t eid : emitterIds)
            {
                if (eid != 0)
                {
                    if (auto* go = world->findObjectById(eid)) go->getLight().enabled = false;
                }
            }
        }
        emitterIds = { 0, 0 };
        headlightLeftIds.clear();
        headlightRightIds.clear();
        brakeLeftIds.clear();
        brakeRightIds.clear();
        reverseLeftIds.clear();
        reverseRightIds.clear();
        indicatorLeftIds.clear();
        indicatorRightIds.clear();
        rootId = 0;
        bound = false;
    }

    void VehicleLightingController::resetState() noexcept
    {
        state = VehicleLightingState{};
        blinkTimer = 0.0f;
    }

    void VehicleLightingController::toggleHeadlights() noexcept
    {
        state.headlightsEnabled = !state.headlightsEnabled;
        if (!state.headlightsEnabled)
            state.highBeamSelected = false;
    }

    void VehicleLightingController::toggleHighBeam() noexcept
    {
        if (!state.headlightsEnabled)
        {
            state.headlightsEnabled = true;
            state.highBeamSelected = true;
        }
        else
        {
            state.highBeamSelected = !state.highBeamSelected;
        }
    }

    void VehicleLightingController::toggleLeftIndicator() noexcept
    {
        const bool next = !state.leftIndicatorSelected;
        state.leftIndicatorSelected = next;
        if (next) state.rightIndicatorSelected = false;
        if (next && !state.hazardsEnabled) blinkTimer = 0.0f;
    }

    void VehicleLightingController::toggleRightIndicator() noexcept
    {
        const bool next = !state.rightIndicatorSelected;
        state.rightIndicatorSelected = next;
        if (next) state.leftIndicatorSelected = false;
        if (next && !state.hazardsEnabled) blinkTimer = 0.0f;
    }

    void VehicleLightingController::toggleHazards() noexcept
    {
        state.hazardsEnabled = !state.hazardsEnabled;
        if (state.hazardsEnabled) blinkTimer = 0.0f;
    }

    void VehicleLightingController::update(World& world, const VehicleLightingInputs& inputs, float deltaTime) noexcept
    {
        if (!bound) return;
        const float dt = std::max(0.0f, std::min(deltaTime, 0.25f));

        // 1. Edge-triggered manual commands
        if (inputs.toggleHeadlights) toggleHeadlights();
        if (inputs.toggleHighBeam) toggleHighBeam();
        if (inputs.toggleLeftIndicator) toggleLeftIndicator();
        if (inputs.toggleRightIndicator) toggleRightIndicator();
        if (inputs.toggleHazards) toggleHazards();

        // 2. Active beam selection (prevent contradictory states)
        if (!state.headlightsEnabled) state.activeBeam = VehicleBeamMode::Off;
        else state.activeBeam = state.highBeamSelected ? VehicleBeamMode::High : VehicleBeamMode::Low;

        // 3. Synchronized indicator / hazard blink oscillator (zero allocation)
        const bool anyBlinker = state.hazardsEnabled || state.leftIndicatorSelected || state.rightIndicatorSelected;
        if (anyBlinker)
        {
            blinkTimer += dt;
            const float period = 1.0f / std::max(0.25f, config.blinkFrequencyHz);
            if (blinkTimer >= period) blinkTimer = std::fmod(blinkTimer, period);
            state.oscillatorPhase = std::clamp(blinkTimer / period, 0.0f, 1.0f);
            state.blinkPhaseOn = (state.oscillatorPhase < 0.5f);
        }
        else
        {
            blinkTimer = 0.0f;
            state.oscillatorPhase = 0.0f;
            state.blinkPhaseOn = false;
        }
        state.leftIndicatorLit  = state.blinkPhaseOn && (state.hazardsEnabled || state.leftIndicatorSelected);
        state.rightIndicatorLit = state.blinkPhaseOn && (state.hazardsEnabled || state.rightIndicatorSelected);

        // 4. Automatic brake & reverse lights (brake stays active while stationary if driver brakes!)
        state.lastBrakeInput = std::clamp(inputs.brakeInput, 0.0f, 1.0f);
        state.lastHandbrakeActive = inputs.handbrakeActive;
        state.lastGear = inputs.currentGear;
        state.brakeLightsLit   = (state.lastBrakeInput > 0.05f) || state.lastHandbrakeActive;
        state.reverseLightsLit = (state.lastGear < 0);

        // 5. Smooth emissive intensity targets
        const float hlTarget = (state.activeBeam == VehicleBeamMode::High) ? config.headlightHighEmissive :
                               (state.activeBeam == VehicleBeamMode::Low  ? config.headlightLowEmissive : 0.0f);
        const float brkTarget = state.brakeLightsLit ? config.brakeOnEmissive
            : (state.headlightsEnabled ? config.tailRunningEmissive : 0.0f);
        const float revTarget = state.reverseLightsLit ? config.reverseOnEmissive : 0.0f;
        const float indLTarget = state.leftIndicatorLit ? config.indicatorOnEmissive : 0.0f;
        const float indRTarget = state.rightIndicatorLit ? config.indicatorOnEmissive : 0.0f;

        state.headlightEmissive = smoothExp(state.headlightEmissive, hlTarget, config.fadeRate, dt);
        state.brakeEmissive = smoothExp(state.brakeEmissive, brkTarget, config.fadeRate, dt);
        state.reverseEmissive = smoothExp(state.reverseEmissive, revTarget, config.fadeRate, dt);
        state.leftIndicatorEmissive = smoothExp(state.leftIndicatorEmissive, indLTarget, config.fadeRate * 1.4f, dt);
        state.rightIndicatorEmissive = smoothExp(state.rightIndicatorEmissive, indRTarget, config.fadeRate * 1.4f, dt);

        const Vec3 hlColor = (state.activeBeam == VehicleBeamMode::High) ? config.highBeamColor : config.lowBeamColor;
        applyEmissiveList(world, headlightLeftIds, hlColor, state.headlightEmissive);
        applyEmissiveList(world, headlightRightIds, hlColor, state.headlightEmissive);
        applyEmissiveList(world, brakeLeftIds, config.brakeColor, state.brakeEmissive);
        applyEmissiveList(world, brakeRightIds, config.brakeColor, state.brakeEmissive);
        applyEmissiveList(world, reverseLeftIds, config.reverseColor, state.reverseEmissive);
        applyEmissiveList(world, reverseRightIds, config.reverseColor, state.reverseEmissive);
        applyEmissiveList(world, indicatorLeftIds, config.indicatorColor, state.leftIndicatorEmissive);
        applyEmissiveList(world, indicatorRightIds, config.indicatorColor, state.rightIndicatorEmissive);

        // 6. Update persistent dynamic LightType::Spot headlight emitters
        const bool dynOn = config.enableDynamicLights && (state.activeBeam != VehicleBeamMode::Off);
        state.dynamicLightsActive = dynOn;
        const bool isHigh = (state.activeBeam == VehicleBeamMode::High);
        const float targetInt = dynOn ? (isHigh ? config.highBeamIntensity : config.lowBeamIntensity) : 0.0f;
        const float targetRng = isHigh ? config.highBeamRange : config.lowBeamRange;
        state.emitterIntensity = smoothExp(state.emitterIntensity, targetInt, config.fadeRate, dt);
        state.emitterRange = targetRng;

        const float pitchDeg = isHigh ? config.highBeamPitchDeg : config.lowBeamPitchDeg;
        const Vec3 localDir = Vec3(0.0f, std::sin(toRadians(pitchDeg)), -std::cos(toRadians(pitchDeg))).normalized();
        const Vec3 beamColor = isHigh ? config.highBeamColor : config.lowBeamColor;
        const float innerDeg = isHigh ? config.highBeamInnerDeg : config.lowBeamInnerDeg;
        const float outerDeg = isHigh ? config.highBeamOuterDeg : config.lowBeamOuterDeg;

        for (std::uint64_t eid : emitterIds)
        {
            if (auto* go = world.findObjectById(eid))
            {
                auto& l = go->getLight();
                l.type = LightType::Spot;
                l.enabled = (state.emitterIntensity > 0.02f);
                l.color = beamColor;
                l.intensity = state.emitterIntensity;
                l.range = state.emitterRange;
                l.spotInnerAngleDeg = innerDeg;
                l.spotOuterAngleDeg = outerDeg;
                l.direction = localDir;
            }
        }
    }
}
