#include "horizon/Animation/VehicleAnimation.hpp"

#include "horizon/Scene/World.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace horizon
{
    namespace
    {
        constexpr float kDegToRad = 0.017453292519943295f;
        constexpr float kRadToDeg = 57.29577951308232f;
        constexpr float kTwoPi = 6.283185307179586f;

        bool isFiniteVec3(const Vec3& v) noexcept
        {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        }

        Quat quatFromAxisAngleDeg(const Vec3& axis, float angleDeg) noexcept
        {
            const float half = angleDeg * kDegToRad * 0.5f;
            const float s = std::sin(half);
            return Quat{ axis.x * s, axis.y * s, axis.z * s, std::cos(half) }.normalized();
        }

        Quat quatMul(const Quat& a, const Quat& b) noexcept
        {
            return Quat{
                a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
                a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
                a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z
            }.normalized();
        }

        float wrap360(float deg) noexcept
        {
            float r = std::fmod(deg, 360.0f);
            if (r < 0.0f) r += 360.0f;
            return r;
        }

        float moveTowardsVal(float current, float target, float maxDelta) noexcept
        {
            const float diff = target - current;
            if (std::fabs(diff) <= maxDelta) return target;
            return current + std::copysign(maxDelta, diff);
        }

        std::string trim(const std::string& s)
        {
            const auto start = s.find_first_not_of(" \t\r\n");
            if (start == std::string::npos) return {};
            const auto end = s.find_last_not_of(" \t\r\n");
            return s.substr(start, end - start + 1);
        }

        std::vector<std::string> splitCsv(const std::string& s)
        {
            std::vector<std::string> out;
            std::stringstream ss(s);
            std::string item;
            while (std::getline(ss, item, ','))
            {
                out.push_back(trim(item));
            }
            return out;
        }

        bool parseVec3(const std::string& s, Vec3& out) noexcept
        {
            const auto parts = splitCsv(s);
            if (parts.size() != 3) return false;
            try
            {
                Vec3 v(std::stof(parts[0]), std::stof(parts[1]), std::stof(parts[2]));
                if (!isFiniteVec3(v)) return false;
                out = v;
                return true;
            }
            catch (...)
            {
                return false;
            }
        }

        std::string fmtVec3(const Vec3& v)
        {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(4) << v.x << "," << v.y << "," << v.z;
            return oss.str();
        }

        void writePart(std::ostream& os, const std::string& section, const VehiclePartBinding& p)
        {
            if (!p.isConfigured()) return;
            os << "[" << section << "]\n"
               << "node=" << p.nodeName << "\n"
               << "mode=" << (p.mode == VehicleMotionMode::Translate ? "translate" : "rotate") << "\n"
               << "axis=" << fmtVec3(p.localAxis) << "\n"
               << "pivot=" << fmtVec3(p.pivotOffsetLocal) << "\n"
               << "min=" << p.minValue << "\n"
               << "max=" << p.maxValue << "\n"
               << "neutral=" << p.neutralValue << "\n"
               << "speed=" << p.speed << "\n"
               << "scale=" << p.inputScale << "\n"
               << "exp_smooth=" << (p.useExponentialSmoothing ? 1 : 0) << "\n"
               << "invert=" << (p.invert ? 1 : 0) << "\n\n";
        }

        void writeLightList(std::ostream& os, const std::string& prefix, const std::vector<VehicleLightBinding>& list)
        {
            for (std::size_t i = 0; i < list.size(); ++i)
            {
                if (!list[i].isConfigured()) continue;
                os << "[" << prefix << "." << i << "]\n"
                   << "node=" << list[i].nodeName << "\n"
                   << "color=" << fmtVec3(list[i].onColor) << "\n"
                   << "on_intensity=" << list[i].onIntensity << "\n"
                   << "off_intensity=" << list[i].offIntensity << "\n"
                   << "toggle_visibility=" << (list[i].toggleVisibility ? 1 : 0) << "\n\n";
            }
        }

        void collectSubtreeIds(const World& world, std::uint64_t rootId, std::vector<std::uint64_t>& outIds)
        {
            outIds.clear();
            std::vector<std::uint64_t> queue;
            queue.push_back(rootId);
            outIds.push_back(rootId);
            std::size_t head = 0;
            while (head < queue.size())
            {
                const std::uint64_t cur = queue[head++];
                const auto children = world.getChildren(cur);
                for (const GameObject* child : children)
                {
                    if (!child) continue;
                    const std::uint64_t cid = child->getId();
                    outIds.push_back(cid);
                    queue.push_back(cid);
                }
            }
        }

        std::uint64_t findInSubtree(const World& world, const std::vector<std::uint64_t>& subtreeIds, const std::string& name)
        {
            if (name.empty()) return 0;
            for (const std::uint64_t id : subtreeIds)
            {
                if (const GameObject* obj = world.findObjectById(id))
                {
                    if (obj->getName() == name) return id;
                }
            }
            return 0;
        }
    }

    bool VehiclePartBinding::sanitize(std::vector<std::string>* outWarnings, const char* label) noexcept
    {
        bool ok = true;
        if (!isFiniteVec3(localAxis) || localAxis.lengthSquared() < 1e-8f)
        {
            localAxis = Vec3(0.0f, 1.0f, 0.0f);
            ok = false;
            if (outWarnings && isConfigured())
            {
                outWarnings->push_back(std::string(label ? label : nodeName) + ": invalid zero/NaN axis; defaulted to (0,1,0).");
            }
        }
        else
        {
            localAxis = localAxis.normalized();
        }
        if (!isFiniteVec3(pivotOffsetLocal))
        {
            pivotOffsetLocal = Vec3(0.0f, 0.0f, 0.0f);
            ok = false;
        }
        if (!std::isfinite(minValue)) { minValue = 0.0f; ok = false; }
        if (!std::isfinite(maxValue)) { maxValue = 0.0f; ok = false; }
        if (minValue > maxValue)
        {
            std::swap(minValue, maxValue);
            if (outWarnings && isConfigured())
            {
                outWarnings->push_back(std::string(label ? label : nodeName) + ": min > max swapped.");
            }
        }
        if (!std::isfinite(neutralValue)) { neutralValue = 0.0f; ok = false; }
        neutralValue = std::clamp(neutralValue, minValue, maxValue);
        if (!std::isfinite(speed) || speed < 0.0f) { speed = 10.0f; ok = false; }
        if (!std::isfinite(inputScale)) { inputScale = 1.0f; ok = false; }
        return ok;
    }

    bool VehicleAnimationConfig::sanitize(std::vector<std::string>* outWarnings) noexcept
    {
        bool allOk = true;
        if (!std::isfinite(wheelRadius) || wheelRadius <= 0.01f) { wheelRadius = 0.33f; allOk = false; }
        if (!std::isfinite(maxSteerAngleDeg) || maxSteerAngleDeg <= 0.0f) { maxSteerAngleDeg = 30.0f; allOk = false; }
        if (!std::isfinite(maxSpeedKmh) || maxSpeedKmh <= 1.0f) { maxSpeedKmh = 240.0f; allOk = false; }
        if (!std::isfinite(maxEngineRpm) || maxEngineRpm <= 100.0f) { maxEngineRpm = 8000.0f; allOk = false; }
        if (!std::isfinite(indicatorBlinkHz) || indicatorBlinkHz <= 0.1f) { indicatorBlinkHz = 1.8f; allOk = false; }
        if (!std::isfinite(wiperSweepHz) || wiperSweepHz <= 0.1f) { wiperSweepHz = 0.85f; allOk = false; }

        allOk &= steeringWheel.sanitize(outWarnings, "steering_wheel");
        const char* wheelNames[4] = { "fl", "fr", "rl", "rr" };
        for (int i = 0; i < 4; ++i)
        {
            std::string lSteer = std::string("wheel_steer.") + wheelNames[i];
            std::string lSpin = std::string("wheel_spin.") + wheelNames[i];
            std::string lSusp = std::string("suspension.") + wheelNames[i];
            std::string lCal = std::string("caliper.") + wheelNames[i];
            allOk &= wheelSteering[i].sanitize(outWarnings, lSteer.c_str());
            allOk &= wheelSpin[i].sanitize(outWarnings, lSpin.c_str());
            allOk &= suspension[i].sanitize(outWarnings, lSusp.c_str());
            allOk &= brakeCaliper[i].sanitize(outWarnings, lCal.c_str());
        }
        allOk &= leftDoor.sanitize(outWarnings, "door_left");
        allOk &= rightDoor.sanitize(outWarnings, "door_right");
        allOk &= bonnet.sanitize(outWarnings, "bonnet");
        allOk &= boot.sanitize(outWarnings, "boot");
        allOk &= acceleratorPedal.sanitize(outWarnings, "pedal_accelerator");
        allOk &= brakePedal.sanitize(outWarnings, "pedal_brake");
        allOk &= clutchPedal.sanitize(outWarnings, "pedal_clutch");
        allOk &= gearLever.sanitize(outWarnings, "gear_lever");
        allOk &= speedometerNeedle.sanitize(outWarnings, "needle_speed");
        allOk &= tachometerNeedle.sanitize(outWarnings, "needle_tach");
        allOk &= fuelNeedle.sanitize(outWarnings, "needle_fuel");
        allOk &= tempNeedle.sanitize(outWarnings, "needle_temp");
        allOk &= leftWiper.sanitize(outWarnings, "wiper_left");
        allOk &= rightWiper.sanitize(outWarnings, "wiper_right");
        if (gearAnglesDeg.empty()) gearAnglesDeg = { 0.0f };
        return allOk;
    }

    bool VehicleAnimationConfig::saveToFile(const std::string& path, std::string* outError) const
    {
        try
        {
            const std::filesystem::path fp(path);
            if (fp.has_parent_path())
            {
                std::error_code ec;
                std::filesystem::create_directories(fp.parent_path(), ec);
            }
            std::ofstream os(fp, std::ios::trunc);
            if (!os)
            {
                if (outError) *outError = "Failed to open vehicle animation config for write: " + path;
                return false;
            }
            os << "# Horizon Engine Vehicle Animation Config (.hvanim)\n"
               << "[vehicle_animation]\n"
               << "format_version=" << formatVersion << "\n"
               << "profile_name=" << profileName << "\n"
               << "wheel_radius=" << wheelRadius << "\n"
               << "max_steer_deg=" << maxSteerAngleDeg << "\n"
               << "max_speed_kmh=" << maxSpeedKmh << "\n"
               << "max_engine_rpm=" << maxEngineRpm << "\n"
               << "indicator_blink_hz=" << indicatorBlinkHz << "\n"
               << "wiper_sweep_hz=" << wiperSweepHz << "\n"
               << "gear_angles=";
            for (std::size_t i = 0; i < gearAnglesDeg.size(); ++i)
            {
                if (i > 0) os << ",";
                os << gearAnglesDeg[i];
            }
            os << "\n\n";

            writePart(os, "steering_wheel", steeringWheel);
            const char* w[4] = { "fl", "fr", "rl", "rr" };
            for (int i = 0; i < 4; ++i)
            {
                writePart(os, std::string("wheel_steer.") + w[i], wheelSteering[i]);
                writePart(os, std::string("wheel_spin.") + w[i], wheelSpin[i]);
                writePart(os, std::string("suspension.") + w[i], suspension[i]);
                writePart(os, std::string("caliper.") + w[i], brakeCaliper[i]);
            }
            writePart(os, "door_left", leftDoor);
            writePart(os, "door_right", rightDoor);
            writePart(os, "bonnet", bonnet);
            writePart(os, "boot", boot);
            writePart(os, "pedal_accelerator", acceleratorPedal);
            writePart(os, "pedal_brake", brakePedal);
            writePart(os, "pedal_clutch", clutchPedal);
            writePart(os, "gear_lever", gearLever);
            writePart(os, "needle_speed", speedometerNeedle);
            writePart(os, "needle_tach", tachometerNeedle);
            writePart(os, "needle_fuel", fuelNeedle);
            writePart(os, "needle_temp", tempNeedle);
            writePart(os, "wiper_left", leftWiper);
            writePart(os, "wiper_right", rightWiper);

            writeLightList(os, "light.headlights", headlights);
            writeLightList(os, "light.brake", brakeLights);
            writeLightList(os, "light.reverse", reverseLights);
            writeLightList(os, "light.indicator_left", leftIndicators);
            writeLightList(os, "light.indicator_right", rightIndicators);
            return static_cast<bool>(os);
        }
        catch (const std::exception& ex)
        {
            if (outError) *outError = ex.what();
            return false;
        }
    }

    bool VehicleAnimationConfig::loadFromFile(const std::string& path, std::string* outError, std::vector<std::string>* outWarnings)
    {
        std::ifstream is(path);
        if (!is)
        {
            if (outError) *outError = "Failed to open vehicle animation config: " + path;
            return false;
        }

        *this = VehicleAnimationConfig{};
        headlights.clear();
        brakeLights.clear();
        reverseLights.clear();
        leftIndicators.clear();
        rightIndicators.clear();

        auto getPartPtr = [&](const std::string& section) -> VehiclePartBinding* {
            if (section == "steering_wheel") return &steeringWheel;
            if (section == "door_left") return &leftDoor;
            if (section == "door_right") return &rightDoor;
            if (section == "bonnet") return &bonnet;
            if (section == "boot") return &boot;
            if (section == "pedal_accelerator") return &acceleratorPedal;
            if (section == "pedal_brake") return &brakePedal;
            if (section == "pedal_clutch") return &clutchPedal;
            if (section == "gear_lever") return &gearLever;
            if (section == "needle_speed") return &speedometerNeedle;
            if (section == "needle_tach") return &tachometerNeedle;
            if (section == "needle_fuel") return &fuelNeedle;
            if (section == "needle_temp") return &tempNeedle;
            if (section == "wiper_left") return &leftWiper;
            if (section == "wiper_right") return &rightWiper;
            const char* w[4] = { "fl", "fr", "rl", "rr" };
            for (int i = 0; i < 4; ++i)
            {
                if (section == std::string("wheel_steer.") + w[i]) return &wheelSteering[i];
                if (section == std::string("wheel_spin.") + w[i]) return &wheelSpin[i];
                if (section == std::string("suspension.") + w[i]) return &suspension[i];
                if (section == std::string("caliper.") + w[i]) return &brakeCaliper[i];
            }
            return nullptr;
        };

        auto getOrAddLight = [&](const std::string& section) -> VehicleLightBinding* {
            auto matchPrefix = [&](const std::string& prefix, std::vector<VehicleLightBinding>& vec) -> VehicleLightBinding* {
                if (section.rfind(prefix, 0) != 0) return nullptr;
                try
                {
                    const std::size_t idx = static_cast<std::size_t>(std::stoul(section.substr(prefix.size())));
                    if (idx >= vec.size()) vec.resize(idx + 1);
                    return &vec[idx];
                }
                catch (...)
                {
                    return nullptr;
                }
            };
            if (auto* p = matchPrefix("light.headlights.", headlights)) return p;
            if (auto* p = matchPrefix("light.brake.", brakeLights)) return p;
            if (auto* p = matchPrefix("light.reverse.", reverseLights)) return p;
            if (auto* p = matchPrefix("light.indicator_left.", leftIndicators)) return p;
            if (auto* p = matchPrefix("light.indicator_right.", rightIndicators)) return p;
            return nullptr;
        };

        std::string section;
        std::string line;
        bool sawHeader = false;
        while (std::getline(is, line))
        {
            const std::string t = trim(line);
            if (t.empty() || t[0] == '#' || t[0] == ';') continue;
            if (t.front() == '[' && t.back() == ']')
            {
                section = trim(t.substr(1, t.size() - 2));
                if (section == "vehicle_animation") sawHeader = true;
                continue;
            }
            const auto eq = t.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = trim(t.substr(0, eq));
            const std::string val = trim(t.substr(eq + 1));

            try
            {
                if (section == "vehicle_animation")
                {
                    if (key == "format_version") formatVersion = std::stoi(val);
                    else if (key == "profile_name") profileName = val;
                    else if (key == "wheel_radius") wheelRadius = std::stof(val);
                    else if (key == "max_steer_deg") maxSteerAngleDeg = std::stof(val);
                    else if (key == "max_speed_kmh") maxSpeedKmh = std::stof(val);
                    else if (key == "max_engine_rpm") maxEngineRpm = std::stof(val);
                    else if (key == "indicator_blink_hz") indicatorBlinkHz = std::stof(val);
                    else if (key == "wiper_sweep_hz") wiperSweepHz = std::stof(val);
                    else if (key == "gear_angles")
                    {
                        gearAnglesDeg.clear();
                        for (const auto& tok : splitCsv(val))
                        {
                            if (!tok.empty()) gearAnglesDeg.push_back(std::stof(tok));
                        }
                    }
                }
                else if (VehiclePartBinding* p = getPartPtr(section))
                {
                    if (key == "node") p->nodeName = val;
                    else if (key == "mode") p->mode = (val == "translate") ? VehicleMotionMode::Translate : VehicleMotionMode::Rotate;
                    else if (key == "axis") parseVec3(val, p->localAxis);
                    else if (key == "pivot") parseVec3(val, p->pivotOffsetLocal);
                    else if (key == "min") p->minValue = std::stof(val);
                    else if (key == "max") p->maxValue = std::stof(val);
                    else if (key == "neutral") p->neutralValue = std::stof(val);
                    else if (key == "speed") p->speed = std::stof(val);
                    else if (key == "scale") p->inputScale = std::stof(val);
                    else if (key == "exp_smooth") p->useExponentialSmoothing = (val == "1" || val == "true");
                    else if (key == "invert") p->invert = (val == "1" || val == "true");
                }
                else if (VehicleLightBinding* l = getOrAddLight(section))
                {
                    if (key == "node") l->nodeName = val;
                    else if (key == "color") parseVec3(val, l->onColor);
                    else if (key == "on_intensity") l->onIntensity = std::stof(val);
                    else if (key == "off_intensity") l->offIntensity = std::stof(val);
                    else if (key == "toggle_visibility") l->toggleVisibility = (val == "1" || val == "true");
                }
            }
            catch (...)
            {
                if (outWarnings) outWarnings->push_back("Failed parsing key '" + key + "' in section [" + section + "].");
            }
        }

        if (!sawHeader)
        {
            if (outError) *outError = "Missing [vehicle_animation] header in config: " + path;
            return false;
        }
        sanitize(outWarnings);
        return true;
    }

    VehicleAnimationConfig VehicleAnimationConfig::defaultGenericConfig()
    {
        VehicleAnimationConfig cfg;
        cfg.profileName = "GenericVehicle";
        cfg.steeringWheel = { "SteeringWheel", VehicleMotionMode::Rotate, Vec3(0, 0, -1), Vec3(), -360.0f, 360.0f, 0.0f, 14.0f, 360.0f, true, false };
        const char* steerNames[4] = { "FrontLeftWheel", "FrontRightWheel", "", "" };
        const char* spinNames[4] = { "FrontLeftWheel", "FrontRightWheel", "RearLeftWheel", "RearRightWheel" };
        for (int i = 0; i < 4; ++i)
        {
            cfg.wheelSteering[i] = { steerNames[i], VehicleMotionMode::Rotate, Vec3(0, 1, 0), Vec3(), -32.0f, 32.0f, 0.0f, 12.0f, 1.0f, true, false };
            cfg.wheelSpin[i] = { spinNames[i], VehicleMotionMode::Rotate, Vec3(1, 0, 0), Vec3(), -1e9f, 1e9f, 0.0f, 1.0f, 1.0f, false, false };
            cfg.suspension[i] = { "", VehicleMotionMode::Translate, Vec3(0, 1, 0), Vec3(), -0.14f, 0.16f, 0.0f, 16.0f, 1.0f, true, false };
        }
        cfg.leftDoor = { "DoorLeft", VehicleMotionMode::Rotate, Vec3(0, 1, 0), Vec3(), 0.0f, 70.0f, 0.0f, 95.0f, 1.0f, false, true };
        cfg.rightDoor = { "DoorRight", VehicleMotionMode::Rotate, Vec3(0, 1, 0), Vec3(), 0.0f, 70.0f, 0.0f, 95.0f, 1.0f, false, false };
        cfg.bonnet = { "Bonnet", VehicleMotionMode::Rotate, Vec3(1, 0, 0), Vec3(), 0.0f, 60.0f, 0.0f, 80.0f, 1.0f, false, false };
        cfg.boot = { "Boot", VehicleMotionMode::Rotate, Vec3(1, 0, 0), Vec3(), 0.0f, 58.0f, 0.0f, 80.0f, 1.0f, false, true };
        cfg.acceleratorPedal = { "AcceleratorPedal", VehicleMotionMode::Rotate, Vec3(1, 0, 0), Vec3(), 0.0f, 22.0f, 0.0f, 18.0f, 1.0f, true, false };
        cfg.brakePedal = { "BrakePedal", VehicleMotionMode::Rotate, Vec3(1, 0, 0), Vec3(), 0.0f, 20.0f, 0.0f, 18.0f, 1.0f, true, false };
        cfg.gearLever = { "GearLever", VehicleMotionMode::Rotate, Vec3(1, 0, 0), Vec3(), -20.0f, 20.0f, 0.0f, 16.0f, 1.0f, true, false };
        cfg.speedometerNeedle = { "SpeedometerNeedle", VehicleMotionMode::Rotate, Vec3(0, 0, -1), Vec3(), -135.0f, 135.0f, -135.0f, 10.0f, 1.0f, true, false };
        cfg.tachometerNeedle = { "TachometerNeedle", VehicleMotionMode::Rotate, Vec3(0, 0, -1), Vec3(), -135.0f, 135.0f, -135.0f, 14.0f, 1.0f, true, false };
        cfg.headlights.push_back({ "Headlights", Vec3(0.95f, 0.97f, 1.0f), 2.2f, 0.0f, false });
        cfg.brakeLights.push_back({ "BrakeLights", Vec3(1.0f, 0.12f, 0.08f), 2.4f, 0.2f, false });
        cfg.reverseLights.push_back({ "ReverseLights", Vec3(0.96f, 0.96f, 0.98f), 1.8f, 0.0f, false });
        cfg.leftIndicators.push_back({ "IndicatorsLeft", Vec3(1.0f, 0.55f, 0.08f), 1.8f, 0.0f, false });
        cfg.rightIndicators.push_back({ "IndicatorsRight", Vec3(1.0f, 0.55f, 0.08f), 1.8f, 0.0f, false });
        return cfg;
    }

    VehicleAnimationConfig VehicleAnimationConfig::valiantGtV05Preset()
    {
        VehicleAnimationConfig cfg = defaultGenericConfig();
        cfg.profileName = "ValiantGT_v05";
        cfg.wheelRadius = 0.315f;
        cfg.steeringWheel = { "SteeringWheel_Pivot", VehicleMotionMode::Rotate, Vec3(0, 0, -1), Vec3(), -360.0f, 360.0f, 0.0f, 14.0f, 360.0f, true, false };
        cfg.wheelSteering[0] = { "FrontLeft_SteeringPivot", VehicleMotionMode::Rotate, Vec3(0, 1, 0), Vec3(), -30.0f, 30.0f, 0.0f, 12.0f, 1.0f, true, false };
        cfg.wheelSteering[1] = { "FrontRight_SteeringPivot", VehicleMotionMode::Rotate, Vec3(0, 1, 0), Vec3(), -30.0f, 30.0f, 0.0f, 12.0f, 1.0f, true, false };
        cfg.wheelSteering[2] = {};
        cfg.wheelSteering[3] = {};
        cfg.wheelSpin[0].nodeName = "FrontLeft_WheelSpin";
        cfg.wheelSpin[1].nodeName = "FrontRight_WheelSpin";
        cfg.wheelSpin[2].nodeName = "RearLeft_WheelSpin";
        cfg.wheelSpin[3].nodeName = "RearRight_WheelSpin";
        cfg.suspension[0].nodeName = "Suspension_FL_Pivot";
        cfg.suspension[1].nodeName = "Suspension_FR_Pivot";
        cfg.suspension[2].nodeName = "Suspension_RL_Pivot";
        cfg.suspension[3].nodeName = "Suspension_RR_Pivot";
        cfg.brakeCaliper[0] = { "BrakeCaliper_FL", VehicleMotionMode::Rotate, Vec3(0, 1, 0), Vec3(), -30.0f, 30.0f, 0.0f, 12.0f, 1.0f, true, false };
        cfg.brakeCaliper[1] = { "BrakeCaliper_FR", VehicleMotionMode::Rotate, Vec3(0, 1, 0), Vec3(), -30.0f, 30.0f, 0.0f, 12.0f, 1.0f, true, false };
        cfg.leftDoor.nodeName = "Door_Left_Pivot";
        cfg.leftDoor.maxValue = 68.0f;
        cfg.rightDoor.nodeName = "Door_Right_Pivot";
        cfg.rightDoor.maxValue = 68.0f;
        cfg.bonnet.nodeName = "Bonnet_Pivot";
        cfg.bonnet.maxValue = 60.0f;
        cfg.boot.nodeName = "Boot_Pivot";
        cfg.boot.maxValue = 58.0f;
        cfg.acceleratorPedal.nodeName = "Pedal_Accelerator_Pivot";
        cfg.brakePedal.nodeName = "Pedal_Brake_Pivot";
        cfg.clutchPedal = { "Pedal_Clutch_Pivot", VehicleMotionMode::Rotate, Vec3(1, 0, 0), Vec3(), 0.0f, 20.0f, 0.0f, 18.0f, 1.0f, true, false };
        cfg.gearLever.nodeName = "GearSelector_Pivot";
        cfg.speedometerNeedle.nodeName = "Speedometer_Needle";
        cfg.tachometerNeedle.nodeName = "Tachometer_Needle";
        cfg.fuelNeedle = { "Fuel_Needle", VehicleMotionMode::Rotate, Vec3(0, 0, -1), Vec3(), -130.0f, 130.0f, -130.0f, 6.0f, 1.0f, true, false };
        cfg.tempNeedle = { "Temperature_Needle", VehicleMotionMode::Rotate, Vec3(0, 0, -1), Vec3(), -130.0f, 130.0f, -130.0f, 6.0f, 1.0f, true, false };
        cfg.leftWiper = { "Wiper_Left_Pivot", VehicleMotionMode::Rotate, Vec3(0, 0, -1), Vec3(), 0.0f, 75.0f, 0.0f, 18.0f, 1.0f, true, false };
        cfg.rightWiper = { "Wiper_Right_Pivot", VehicleMotionMode::Rotate, Vec3(0, 0, -1), Vec3(), 0.0f, 75.0f, 0.0f, 18.0f, 1.0f, true, false };
        cfg.headlights = {
            { "Light_Headlight_Internal_L", Vec3(0.94f, 0.97f, 1.0f), 2.0f, 0.0f, false },
            { "Light_Headlight_Internal_R", Vec3(0.94f, 0.97f, 1.0f), 2.0f, 0.0f, false }
        };
        cfg.brakeLights = {
            { "Light_Brake_L", Vec3(1.0f, 0.14f, 0.08f), 2.4f, 0.15f, false },
            { "Light_Brake_R", Vec3(1.0f, 0.14f, 0.08f), 2.4f, 0.15f, false }
        };
        cfg.reverseLights = {
            { "Light_Reverse_L", Vec3(0.95f, 0.96f, 0.98f), 1.8f, 0.0f, false },
            { "Light_Reverse_R", Vec3(0.95f, 0.96f, 0.98f), 1.8f, 0.0f, false }
        };
        cfg.leftIndicators = {
            { "Light_Indicator_FL", Vec3(0.98f, 0.52f, 0.08f), 1.8f, 0.0f, false },
            { "Light_Indicator_RL", Vec3(0.98f, 0.52f, 0.08f), 1.8f, 0.0f, false }
        };
        cfg.rightIndicators = {
            { "Light_Indicator_FR", Vec3(0.98f, 0.52f, 0.08f), 1.8f, 0.0f, false },
            { "Light_Indicator_RR", Vec3(0.98f, 0.52f, 0.08f), 1.8f, 0.0f, false }
        };
        return cfg;
    }

    void VehicleAnimationState::applyFromTelemetry(const ScriptVehicleTelemetry& t) noexcept
    {
        vehicleSpeedKmh = std::fabs(t.speedKmh);
        engineRpm = std::max(0.0f, t.engineRpm);
        gear = t.currentGear;
        throttleInput = std::clamp(t.throttle, 0.0f, 1.0f);
        brakeInput = std::clamp(t.brake, 0.0f, 1.0f);
        brakeLightState = (brakeInput > 0.05f || t.handbrake != 0);
        reverseLightState = (t.currentGear == 0);
        useDirectWheelSteerDeg = true;
        useDirectWheelSpinDeg = true;
        for (int i = 0; i < 4; ++i)
        {
            wheelAngularVelocity[i] = t.wheels[i].angularVelocity;
            wheelSteerDeg[i] = t.wheels[i].steerAngleDeg;
            wheelSpinAngleDeg[i] = t.wheels[i].spinAngleDeg;
            suspensionCompression[i] = t.wheels[i].compression;
        }
    }

    VehicleAnimationController::ResolvedPart VehicleAnimationController::resolvePart(
        const std::vector<std::uint64_t>& subtreeIds,
        World& world,
        const VehiclePartBinding& binding,
        bool trackMissing
    )
    {
        ResolvedPart out;
        out.binding = binding;
        if (!binding.isConfigured()) return out;

        const std::uint64_t id = findInSubtree(world, subtreeIds, binding.nodeName);
        if (id == 0)
        {
            if (trackMissing)
            {
                ++report.missingOptionalCount;
                report.missingNodeNames.push_back(binding.nodeName);
            }
            return out;
        }
        GameObject* obj = world.findObjectById(id);
        if (!obj) return out;

        out.entityId = id;
        out.restPosition = obj->getTransform().position;
        out.restRotationDeg = obj->getTransform().rotation;
        out.restRotationQuat = Quat::fromEulerDeg(out.restRotationDeg);
        out.currentValue = binding.neutralValue;
        out.valid = true;
        ++report.boundPartCount;
        return out;
    }

    void VehicleAnimationController::resolveLights(
        const std::vector<std::uint64_t>& subtreeIds,
        World& world,
        const std::vector<VehicleLightBinding>& src,
        std::vector<ResolvedLight>& dst
    )
    {
        dst.clear();
        dst.reserve(src.size());
        for (const auto& lb : src)
        {
            if (!lb.isConfigured()) continue;
            const std::uint64_t id = findInSubtree(world, subtreeIds, lb.nodeName);
            if (id == 0)
            {
                ++report.missingOptionalCount;
                report.missingNodeNames.push_back(lb.nodeName);
                continue;
            }
            ResolvedLight rl;
            rl.entityId = id;
            rl.binding = lb;
            rl.valid = true;
            dst.push_back(rl);
            ++report.boundLightCount;
        }
    }

    bool VehicleAnimationController::bind(World& world, std::uint64_t rootEntityId, const VehicleAnimationConfig& config)
    {
        unbind();
        if (rootEntityId == 0 || !world.findObjectById(rootEntityId))
        {
            report.warnings.push_back("VehicleAnimationController::bind: invalid or missing root entity ID.");
            return false;
        }

        activeConfig = config;
        if (!activeConfig.sanitize(&report.warnings))
        {
            ++report.invalidConfigCount;
        }

        rootId = rootEntityId;
        boundWorldRevision = world.getRevision();
        report.rootEntityId = rootEntityId;

        std::vector<std::uint64_t> subtreeIds;
        collectSubtreeIds(world, rootEntityId, subtreeIds);

        steeringWheel = resolvePart(subtreeIds, world, activeConfig.steeringWheel, true);
        for (int i = 0; i < 4; ++i)
        {
            wheelSteering[i] = resolvePart(subtreeIds, world, activeConfig.wheelSteering[i], true);
            wheelSpin[i] = resolvePart(subtreeIds, world, activeConfig.wheelSpin[i], true);
            suspension[i] = resolvePart(subtreeIds, world, activeConfig.suspension[i], true);
            brakeCaliper[i] = resolvePart(subtreeIds, world, activeConfig.brakeCaliper[i], false);
        }
        leftDoor = resolvePart(subtreeIds, world, activeConfig.leftDoor, true);
        rightDoor = resolvePart(subtreeIds, world, activeConfig.rightDoor, true);
        bonnet = resolvePart(subtreeIds, world, activeConfig.bonnet, true);
        boot = resolvePart(subtreeIds, world, activeConfig.boot, true);
        acceleratorPedal = resolvePart(subtreeIds, world, activeConfig.acceleratorPedal, true);
        brakePedal = resolvePart(subtreeIds, world, activeConfig.brakePedal, true);
        clutchPedal = resolvePart(subtreeIds, world, activeConfig.clutchPedal, true);
        gearLever = resolvePart(subtreeIds, world, activeConfig.gearLever, true);
        speedometerNeedle = resolvePart(subtreeIds, world, activeConfig.speedometerNeedle, true);
        tachometerNeedle = resolvePart(subtreeIds, world, activeConfig.tachometerNeedle, true);
        fuelNeedle = resolvePart(subtreeIds, world, activeConfig.fuelNeedle, true);
        tempNeedle = resolvePart(subtreeIds, world, activeConfig.tempNeedle, true);
        leftWiper = resolvePart(subtreeIds, world, activeConfig.leftWiper, true);
        rightWiper = resolvePart(subtreeIds, world, activeConfig.rightWiper, true);

        resolveLights(subtreeIds, world, activeConfig.headlights, headlights);
        resolveLights(subtreeIds, world, activeConfig.brakeLights, brakeLights);
        resolveLights(subtreeIds, world, activeConfig.reverseLights, reverseLights);
        resolveLights(subtreeIds, world, activeConfig.leftIndicators, leftIndicators);
        resolveLights(subtreeIds, world, activeConfig.rightIndicators, rightIndicators);

        bound = true;
        return true;
    }

    void VehicleAnimationController::unbind() noexcept
    {
        bound = false;
        rootId = 0;
        boundWorldRevision = 0;
        elapsedAnimTime = 0.0f;
        wiperPhase = 0.0f;
        lastUpdateCpuUs = 0.0f;
        report = VehicleBindingReport{};
        steeringWheel = {};
        wheelSteering = {};
        wheelSpin = {};
        suspension = {};
        brakeCaliper = {};
        leftDoor = {};
        rightDoor = {};
        bonnet = {};
        boot = {};
        acceleratorPedal = {};
        brakePedal = {};
        clutchPedal = {};
        gearLever = {};
        speedometerNeedle = {};
        tachometerNeedle = {};
        fuelNeedle = {};
        tempNeedle = {};
        leftWiper = {};
        rightWiper = {};
        headlights.clear();
        brakeLights.clear();
        reverseLights.clear();
        leftIndicators.clear();
        rightIndicators.clear();
    }

    void VehicleAnimationController::resetToRestPose(World& world) noexcept
    {
        auto resetOne = [&](ResolvedPart& p) noexcept {
            if (!p.valid) return;
            if (GameObject* obj = world.findObjectById(p.entityId))
            {
                obj->getTransform().position = p.restPosition;
                obj->getTransform().rotation = p.restRotationDeg;
            }
            p.currentValue = p.binding.neutralValue;
            p.wheelAngleDeg = 0.0f;
        };
        resetOne(steeringWheel);
        for (int i = 0; i < 4; ++i)
        {
            resetOne(wheelSteering[i]);
            resetOne(wheelSpin[i]);
            resetOne(suspension[i]);
            resetOne(brakeCaliper[i]);
        }
        resetOne(leftDoor);
        resetOne(rightDoor);
        resetOne(bonnet);
        resetOne(boot);
        resetOne(acceleratorPedal);
        resetOne(brakePedal);
        resetOne(clutchPedal);
        resetOne(gearLever);
        resetOne(speedometerNeedle);
        resetOne(tachometerNeedle);
        resetOne(fuelNeedle);
        resetOne(tempNeedle);
        resetOne(leftWiper);
        resetOne(rightWiper);
    }

    float VehicleAnimationController::stepScalar(float current, float target, float speed, bool expSmooth, float dt) noexcept
    {
        if (dt <= 0.0f || speed <= 0.0f) return target;
        if (expSmooth)
        {
            const float alpha = 1.0f - std::exp(-speed * dt);
            return current + (target - current) * alpha;
        }
        return moveTowardsVal(current, target, speed * dt);
    }

    void VehicleAnimationController::applyPartTransform(World& world, ResolvedPart& part, float value) noexcept
    {
        if (!part.valid) return;
        GameObject* obj = world.findObjectById(part.entityId);
        if (!obj)
        {
            part.valid = false;
            return;
        }

        const float signedVal = part.binding.invert ? -value : value;
        Transform& tr = obj->getTransform();
        if (part.binding.mode == VehicleMotionMode::Translate)
        {
            tr.position = part.restPosition + part.binding.localAxis * signedVal;
            return;
        }

        const Quat deltaQ = quatFromAxisAngleDeg(part.binding.localAxis, signedVal);
        const Quat finalQ = quatMul(part.restRotationQuat, deltaQ);
        tr.rotation = finalQ.toEulerDeg();

        // Preserve exact hinge world point even if node origin != hinge axis!
        if (part.binding.pivotOffsetLocal.lengthSquared() > 1e-10f)
        {
            const Mat4 deltaM = deltaQ.toMatrix();
            const Vec3 rotatedPivot = deltaM.transformDirection(part.binding.pivotOffsetLocal);
            tr.position = part.restPosition + (part.binding.pivotOffsetLocal - rotatedPivot);
        }
    }

    void VehicleAnimationController::applyLightGroup(World& world, std::vector<ResolvedLight>& group, bool active) noexcept
    {
        for (auto& rl : group)
        {
            if (!rl.valid) continue;
            if (rl.initialized && rl.lastActive == active) continue;
            GameObject* obj = world.findObjectById(rl.entityId);
            if (!obj)
            {
                rl.valid = false;
                continue;
            }
            if (rl.binding.toggleVisibility)
            {
                obj->setVisible(active);
            }
            else
            {
                Material& mat = obj->getMaterial();
                mat.emissiveColor = rl.binding.onColor;
                mat.emissiveIntensity = active ? rl.binding.onIntensity : rl.binding.offIntensity;
                mat.emissionEnabled = active || (rl.binding.offIntensity > 1e-4f);
            }
            rl.lastActive = active;
            rl.initialized = true;
        }
    }

    void VehicleAnimationController::update(World& world, float deltaTime) noexcept
    {
        if (!bound || rootId == 0) return;
        const auto t0 = std::chrono::steady_clock::now();
        const float dt = std::max(0.0f, std::min(deltaTime, 0.25f));
        elapsedAnimTime += dt;

        auto updateBounded = [&](ResolvedPart& p, float rawTarget) noexcept {
            if (!p.valid) return;
            const float target = std::clamp(rawTarget, p.binding.minValue, p.binding.maxValue);
            p.currentValue = stepScalar(p.currentValue, target, p.binding.speed, p.binding.useExponentialSmoothing, dt);
            applyPartTransform(world, p, p.currentValue);
        };

        // Steering wheel
        updateBounded(steeringWheel, std::clamp(state.steeringInput, -1.0f, 1.0f) * steeringWheel.binding.inputScale);

        // Wheels (steering, spin, suspension, optional steering-coupled calipers)
        for (int i = 0; i < 4; ++i)
        {
            const float steerTarget = state.useDirectWheelSteerDeg
                ? state.wheelSteerDeg[i]
                : (std::clamp(state.steeringInput, -1.0f, 1.0f) * activeConfig.maxSteerAngleDeg);
            updateBounded(wheelSteering[i], steerTarget * wheelSteering[i].binding.inputScale);
            updateBounded(brakeCaliper[i], steerTarget * brakeCaliper[i].binding.inputScale);

            ResolvedPart& sp = wheelSpin[i];
            if (sp.valid)
            {
                if (state.useDirectWheelSpinDeg)
                {
                    sp.wheelAngleDeg = wrap360(state.wheelSpinAngleDeg[i] * sp.binding.inputScale);
                }
                else
                {
                    sp.wheelAngleDeg = wrap360(sp.wheelAngleDeg + state.wheelAngularVelocity[i] * kRadToDeg * dt * sp.binding.inputScale);
                }
                applyPartTransform(world, sp, sp.wheelAngleDeg);
            }
            updateBounded(suspension[i], state.suspensionCompression[i] * suspension[i].binding.inputScale);
        }

        // Hinged body panels (0 = closed, 1 = open)
        updateBounded(leftDoor, leftDoor.binding.minValue + (leftDoor.binding.maxValue - leftDoor.binding.minValue) * std::clamp(state.leftDoorTarget, 0.0f, 1.0f));
        updateBounded(rightDoor, rightDoor.binding.minValue + (rightDoor.binding.maxValue - rightDoor.binding.minValue) * std::clamp(state.rightDoorTarget, 0.0f, 1.0f));
        updateBounded(bonnet, bonnet.binding.minValue + (bonnet.binding.maxValue - bonnet.binding.minValue) * std::clamp(state.bonnetTarget, 0.0f, 1.0f));
        updateBounded(boot, boot.binding.minValue + (boot.binding.maxValue - boot.binding.minValue) * std::clamp(state.bootTarget, 0.0f, 1.0f));

        // Pedals & gear lever
        updateBounded(acceleratorPedal, acceleratorPedal.binding.minValue + (acceleratorPedal.binding.maxValue - acceleratorPedal.binding.minValue) * std::clamp(state.throttleInput, 0.0f, 1.0f));
        updateBounded(brakePedal, brakePedal.binding.minValue + (brakePedal.binding.maxValue - brakePedal.binding.minValue) * std::clamp(state.brakeInput, 0.0f, 1.0f));
        updateBounded(clutchPedal, clutchPedal.binding.minValue + (clutchPedal.binding.maxValue - clutchPedal.binding.minValue) * std::clamp(state.clutchInput, 0.0f, 1.0f));
        if (gearLever.valid && !activeConfig.gearAnglesDeg.empty())
        {
            const std::size_t gIdx = static_cast<std::size_t>(std::clamp(state.gear, 0, static_cast<std::int32_t>(activeConfig.gearAnglesDeg.size() - 1)));
            updateBounded(gearLever, activeConfig.gearAnglesDeg[gIdx] * gearLever.binding.inputScale);
        }

        // Instrument needles
        const float spdFrac = std::clamp(state.vehicleSpeedKmh / std::max(1.0f, activeConfig.maxSpeedKmh), 0.0f, 1.0f);
        const float rpmFrac = std::clamp(state.engineRpm / std::max(100.0f, activeConfig.maxEngineRpm), 0.0f, 1.0f);
        updateBounded(speedometerNeedle, speedometerNeedle.binding.minValue + (speedometerNeedle.binding.maxValue - speedometerNeedle.binding.minValue) * spdFrac);
        updateBounded(tachometerNeedle, tachometerNeedle.binding.minValue + (tachometerNeedle.binding.maxValue - tachometerNeedle.binding.minValue) * rpmFrac);
        updateBounded(fuelNeedle, fuelNeedle.binding.minValue + (fuelNeedle.binding.maxValue - fuelNeedle.binding.minValue) * std::clamp(state.fuelLevel, 0.0f, 1.0f));
        updateBounded(tempNeedle, tempNeedle.binding.minValue + (tempNeedle.binding.maxValue - tempNeedle.binding.minValue) * std::clamp(state.engineTemp, 0.0f, 1.0f));

        // Windshield wipers
        if (state.wipersActive)
        {
            wiperPhase += dt * activeConfig.wiperSweepHz * kTwoPi;
        }
        else
        {
            wiperPhase = 0.0f;
        }
        const float wiperNorm = state.wipersActive ? (0.5f - 0.5f * std::cos(wiperPhase)) : 0.0f;
        updateBounded(leftWiper, leftWiper.binding.minValue + (leftWiper.binding.maxValue - leftWiper.binding.minValue) * wiperNorm);
        updateBounded(rightWiper, rightWiper.binding.minValue + (rightWiper.binding.maxValue - rightWiper.binding.minValue) * wiperNorm);

        // Lighting channels (blink phase for indicators)
        const bool blinkOn = (std::fmod(elapsedAnimTime * activeConfig.indicatorBlinkHz, 1.0f) < 0.5f);
        const bool leftIndActive = blinkOn && (state.indicatorState == VehicleIndicatorState::Left || state.indicatorState == VehicleIndicatorState::Hazard);
        const bool rightIndActive = blinkOn && (state.indicatorState == VehicleIndicatorState::Right || state.indicatorState == VehicleIndicatorState::Hazard);
        applyLightGroup(world, headlights, state.headlightState);
        applyLightGroup(world, brakeLights, state.brakeLightState || state.brakeInput > 0.05f);
        applyLightGroup(world, reverseLights, state.reverseLightState || state.gear == 0);
        applyLightGroup(world, leftIndicators, leftIndActive);
        applyLightGroup(world, rightIndicators, rightIndActive);

        lastUpdateCpuUs = static_cast<float>(
            std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count()
        );
    }
}
