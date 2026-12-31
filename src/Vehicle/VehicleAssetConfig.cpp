#include "horizon/Vehicle/VehicleAssetConfig.hpp"

#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Scene/GameObject.hpp"
#include "horizon/Scene/World.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace horizon
{
    namespace
    {
        std::string trimStr(const std::string& s)
        {
            const std::size_t a = s.find_first_not_of(" \t\r\n");
            if (a == std::string::npos) return {};
            const std::size_t b = s.find_last_not_of(" \t\r\n");
            return s.substr(a, b - a + 1);
        }

        bool isFiniteVec(const Vec3& v) noexcept
        {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        }

        bool parseVec3Csv(const std::string& s, Vec3& out) noexcept
        {
            std::stringstream ss(s);
            std::string part;
            float vals[3]{};
            int idx = 0;
            while (std::getline(ss, part, ',') && idx < 3)
            {
                try { vals[idx++] = std::stof(trimStr(part)); }
                catch (...) { return false; }
            }
            if (idx != 3) return false;
            Vec3 v(vals[0], vals[1], vals[2]);
            if (!isFiniteVec(v)) return false;
            out = v;
            return true;
        }

        std::string fmtVec3(const Vec3& v)
        {
            std::ostringstream oss;
            oss << v.x << "," << v.y << "," << v.z;
            return oss.str();
        }
    }

    void VehicleAssetConfig::sanitize() noexcept
    {
        if (!isFiniteVec(visualOffsetLocal)) visualOffsetLocal = Vec3{};
        if (!isFiniteVec(visualRotationDeg)) visualRotationDeg = Vec3{};
        if (!isFiniteVec(visualScale) || visualScale.x <= 0.01f || visualScale.y <= 0.01f || visualScale.z <= 0.01f)
            visualScale = Vec3(1.0f, 1.0f, 1.0f);
        visualWheelRadius = std::clamp(std::isfinite(visualWheelRadius) ? visualWheelRadius : 0.315f, 0.12f, 1.5f);
        spinAxisSign = (spinAxisSign >= 0.0f) ? 1.0f : -1.0f;
        steerAxisSign = (steerAxisSign >= 0.0f) ? 1.0f : -1.0f;
        if (!isFiniteVec(interiorEyeLocal)) interiorEyeLocal = Vec3(-0.35f, 1.015f, 0.14f);
        if (!isFiniteVec(interiorLookLocal)) interiorLookLocal = Vec3(-0.35f, 0.895f, -4.0f);
        interiorFovDeg = std::clamp(std::isfinite(interiorFovDeg) ? interiorFovDeg : 62.0f, 35.0f, 90.0f);
        if (!isFiniteVec(chaseOffsetLocal)) chaseOffsetLocal = Vec3(0.0f, 2.15f, 6.6f);
        if (!isFiniteVec(chaseLookLocal)) chaseLookLocal = Vec3(0.0f, 1.1f, -6.0f);
        chaseFovDeg = std::clamp(std::isfinite(chaseFovDeg) ? chaseFovDeg : 50.0f, 30.0f, 85.0f);
        if (!isFiniteVec(exhaustDirLocal) || exhaustDirLocal.lengthSquared() < 1e-6f)
            exhaustDirLocal = Vec3(0.0f, 0.09f, 1.0f);
        exhaustDirLocal = exhaustDirLocal.normalized();
        steeringWheelRatio = std::clamp(std::isfinite(steeringWheelRatio) ? steeringWheelRatio : 9.0f, 0.0f, 25.0f);
    }

    VehicleAssetConfig VehicleAssetConfig::valiantGTV05Default()
    {
        VehicleAssetConfig c;
        c.assetName = "ValiantGT_1982_v05";
        c.modelPath = "prototypes/HorizonVehicleGen/output_blender_v05/ValiantGT_1982_v05.glb";
        c.animationConfigPath = "config/vehicles/valiant_gt_v05.hvanim";
        c.visualOffsetLocal = Vec3(0.0f, 0.0f, 0.0f);
        c.visualRotationDeg = Vec3(0.0f, 0.0f, 0.0f);
        c.visualScale = Vec3(1.0f, 1.0f, 1.0f);
        c.visualWheelRadius = 0.315f;
        c.spinAxisSign = -1.0f;
        c.steerAxisSign = 1.0f;
        c.interiorEyeLocal = Vec3(-0.350f, 1.015f, 0.140f);
        c.interiorLookLocal = Vec3(-0.350f, 0.895f, -4.000f);
        c.interiorFovDeg = 62.0f;
        c.chaseOffsetLocal = Vec3(0.0f, 2.15f, 6.60f);
        c.chaseLookLocal = Vec3(0.0f, 1.10f, -6.00f);
        c.chaseFovDeg = 50.0f;
        c.exhaustOutletsLocal = { Vec3(-0.475f, 0.242f, 2.322f), Vec3(0.475f, 0.242f, 2.322f) };
        c.exhaustDirLocal = Vec3(0.0f, 0.09f, 1.0f).normalized();
        c.suspPivotNodes = { "Suspension_FL_Pivot", "Suspension_FR_Pivot", "Suspension_RL_Pivot", "Suspension_RR_Pivot" };
        c.steerPivotNodes = { "FrontLeft_SteeringPivot", "FrontRight_SteeringPivot" };
        c.spinPivotNodes = { "FrontLeft_WheelSpin", "FrontRight_WheelSpin", "RearLeft_WheelSpin", "RearRight_WheelSpin" };
        c.brakeDiscNodes = { "BrakeDisc_FL", "BrakeDisc_FR", "BrakeDisc_RL", "BrakeDisc_RR" };
        c.steeringWheelPivotNode = "SteeringWheel_Pivot";
        c.steeringWheelRatio = 9.0f;
        c.headlightLeftNodes = { "Light_Headlight_Internal_L" };
        c.headlightRightNodes = { "Light_Headlight_Internal_R" };
        c.brakeLeftNodes = { "Light_Brake_L" };
        c.brakeRightNodes = { "Light_Brake_R" };
        c.reverseLeftNodes = { "Light_Reverse_L" };
        c.reverseRightNodes = { "Light_Reverse_R" };
        c.indicatorLeftNodes = { "Light_Indicator_FL", "Light_Indicator_RL" };
        c.indicatorRightNodes = { "Light_Indicator_FR", "Light_Indicator_RR" };
        c.dialSpeedometerNode = "Dial_Speedometer";
        c.dialTachometerNode = "Dial_Tachometer";
        c.needleSpeedometerNode = "Speedometer_Needle";
        c.needleTachometerNode = "Tachometer_Needle";
        c.needleFuelNode = "Fuel_Needle";
        c.needleTemperatureNode = "Temperature_Needle";
        c.sanitize();
        return c;
    }

    bool VehicleAssetConfig::loadFromFile(const std::string& path, std::string* outError)
    {
        std::ifstream is(path);
        if (!is)
        {
            if (outError) *outError = "Cannot open vehicle asset config: " + path;
            return false;
        }
        VehicleAssetConfig loaded;
        bool sawHeader = false;
        std::string line;
        while (std::getline(is, line))
        {
            const std::string t = trimStr(line);
            if (t.empty() || t[0] == '#') continue;
            if (t == "[vehicle_asset]") { sawHeader = true; continue; }
            const std::size_t eq = t.find('=');
            if (eq == std::string::npos) continue;
            const std::string k = trimStr(t.substr(0, eq));
            const std::string v = trimStr(t.substr(eq + 1));

            try
            {
                if (k == "format_version") loaded.formatVersion = std::stoi(v);
                else if (k == "asset_name") loaded.assetName = v;
                else if (k == "model_path") loaded.modelPath = v;
                else if (k == "animation_config") loaded.animationConfigPath = v;
                else if (k == "visual_offset") parseVec3Csv(v, loaded.visualOffsetLocal);
                else if (k == "visual_rotation_deg") parseVec3Csv(v, loaded.visualRotationDeg);
                else if (k == "visual_scale") parseVec3Csv(v, loaded.visualScale);
                else if (k == "visual_wheel_radius") loaded.visualWheelRadius = std::stof(v);
                else if (k == "spin_axis_sign") loaded.spinAxisSign = std::stof(v);
                else if (k == "steer_axis_sign") loaded.steerAxisSign = std::stof(v);
                else if (k == "interior_eye_local") parseVec3Csv(v, loaded.interiorEyeLocal);
                else if (k == "interior_look_local") parseVec3Csv(v, loaded.interiorLookLocal);
                else if (k == "interior_fov_deg") loaded.interiorFovDeg = std::stof(v);
                else if (k == "chase_offset_local") parseVec3Csv(v, loaded.chaseOffsetLocal);
                else if (k == "chase_look_local") parseVec3Csv(v, loaded.chaseLookLocal);
                else if (k == "chase_fov_deg") loaded.chaseFovDeg = std::stof(v);
                else if (k == "exhaust_dir_local") parseVec3Csv(v, loaded.exhaustDirLocal);
                else if (k.rfind("exhaust_outlet_", 0) == 0 && k != "exhaust_outlet_count")
                {
                    Vec3 ep{};
                    if (parseVec3Csv(v, ep)) loaded.exhaustOutletsLocal.push_back(ep);
                }
                else if (k == "susp_pivot_fl") loaded.suspPivotNodes[0] = v;
                else if (k == "susp_pivot_fr") loaded.suspPivotNodes[1] = v;
                else if (k == "susp_pivot_rl") loaded.suspPivotNodes[2] = v;
                else if (k == "susp_pivot_rr") loaded.suspPivotNodes[3] = v;
                else if (k == "steer_pivot_fl") loaded.steerPivotNodes[0] = v;
                else if (k == "steer_pivot_fr") loaded.steerPivotNodes[1] = v;
                else if (k == "spin_pivot_fl") loaded.spinPivotNodes[0] = v;
                else if (k == "spin_pivot_fr") loaded.spinPivotNodes[1] = v;
                else if (k == "spin_pivot_rl") loaded.spinPivotNodes[2] = v;
                else if (k == "spin_pivot_rr") loaded.spinPivotNodes[3] = v;
                else if (k == "steering_wheel_pivot") loaded.steeringWheelPivotNode = v;
                else if (k == "steering_wheel_ratio") loaded.steeringWheelRatio = std::stof(v);
                else if (k == "brake_disc_fl") loaded.brakeDiscNodes[0] = v;
                else if (k == "brake_disc_fr") loaded.brakeDiscNodes[1] = v;
                else if (k == "brake_disc_rl") loaded.brakeDiscNodes[2] = v;
                else if (k == "brake_disc_rr") loaded.brakeDiscNodes[3] = v;
                else if (k == "light_headlight_l") loaded.headlightLeftNodes.push_back(v);
                else if (k == "light_headlight_r") loaded.headlightRightNodes.push_back(v);
                else if (k == "light_brake_l") loaded.brakeLeftNodes.push_back(v);
                else if (k == "light_brake_r") loaded.brakeRightNodes.push_back(v);
                else if (k == "light_reverse_l") loaded.reverseLeftNodes.push_back(v);
                else if (k == "light_reverse_r") loaded.reverseRightNodes.push_back(v);
                else if (k == "light_indicator_fl" || k == "light_indicator_rl") loaded.indicatorLeftNodes.push_back(v);
                else if (k == "light_indicator_fr" || k == "light_indicator_rr") loaded.indicatorRightNodes.push_back(v);
                else if (k == "light_brake_center") loaded.brakeLeftNodes.push_back(v);
                else if (k == "dial_speedometer") loaded.dialSpeedometerNode = v;
                else if (k == "dial_tachometer") loaded.dialTachometerNode = v;
                else if (k == "needle_speedometer") loaded.needleSpeedometerNode = v;
                else if (k == "needle_tachometer") loaded.needleTachometerNode = v;
                else if (k == "needle_fuel") loaded.needleFuelNode = v;
                else if (k == "needle_temperature") loaded.needleTemperatureNode = v;
                else if (k == "preserve_native_dials") loaded.preserveNativeDials = (std::stoi(v) != 0);
                else if (k == "flip_interior_dial_u") loaded.flipInteriorDialU = (std::stoi(v) != 0);
                else if (k == "needle_zero_rot_z_deg") loaded.needleZeroRotZDeg = std::stof(v);
            }
            catch (...)
            {
                if (outError) *outError = "Invalid value for '" + k + "' in vehicle asset config: " + path;
                return false;
            }
        }
        if (!sawHeader)
        {
            if (outError) *outError = "Missing [vehicle_asset] header in: " + path;
            return false;
        }
        loaded.sanitize();
        *this = std::move(loaded);
        return true;
    }

    bool VehicleAssetConfig::saveToFile(const std::string& path, std::string* outError) const
    {
        std::ofstream os(path, std::ios::trunc);
        if (!os)
        {
            if (outError) *outError = "Cannot open vehicle asset config for writing: " + path;
            return false;
        }
        os << "[vehicle_asset]\n";
        os << "format_version=" << formatVersion << "\n";
        os << "asset_name=" << assetName << "\n";
        os << "model_path=" << modelPath << "\n";
        os << "animation_config=" << animationConfigPath << "\n";
        os << "visual_offset=" << fmtVec3(visualOffsetLocal) << "\n";
        os << "visual_rotation_deg=" << fmtVec3(visualRotationDeg) << "\n";
        os << "visual_scale=" << fmtVec3(visualScale) << "\n";
        os << "visual_wheel_radius=" << visualWheelRadius << "\n";
        os << "spin_axis_sign=" << spinAxisSign << "\n";
        os << "steer_axis_sign=" << steerAxisSign << "\n";
        os << "interior_eye_local=" << fmtVec3(interiorEyeLocal) << "\n";
        os << "interior_look_local=" << fmtVec3(interiorLookLocal) << "\n";
        os << "interior_fov_deg=" << interiorFovDeg << "\n";
        os << "chase_offset_local=" << fmtVec3(chaseOffsetLocal) << "\n";
        os << "chase_look_local=" << fmtVec3(chaseLookLocal) << "\n";
        os << "chase_fov_deg=" << chaseFovDeg << "\n";
        os << "exhaust_dir_local=" << fmtVec3(exhaustDirLocal) << "\n";
        for (std::size_t i = 0; i < exhaustOutletsLocal.size(); ++i)
            os << "exhaust_outlet_" << i << "=" << fmtVec3(exhaustOutletsLocal[i]) << "\n";
        return os.good();
    }

    bool VehicleAssetLoader::instantiateIntoWorld(
        AssetManager& assets,
        World& world,
        std::uint64_t physicsRootId,
        const VehicleAssetConfig& config,
        VehicleVisualInstance& outInstance,
        std::string* outError
    )
    {
        outInstance = VehicleVisualInstance{};
        GameObject* physRoot = world.findObjectById(physicsRootId);
        if (!physRoot)
        {
            if (outError) *outError = "Physics vehicle root object not found in World.";
            return false;
        }
        if (config.modelPath.empty() || !std::filesystem::exists(config.modelPath))
        {
            if (outError) *outError = "Vehicle model file does not exist: " + config.modelPath;
            return false;
        }

        GltfImportData data;
        // Pass absolute path when modelPath exists relative to CWD so AssetManager doesn't prepend projectRoot.
        const std::string resolvedPath = std::filesystem::absolute(config.modelPath).string();
        if (!assets.loadGltfScene(resolvedPath, data, outError))
        {
            return false;
        }
        if (data.nodes.empty())
        {
            if (outError) *outError = "Vehicle model contains zero nodes: " + config.modelPath;
            return false;
        }

        // Clean visual root decoupled from the Jolt physics entity transform.
        GameObject& visRoot = world.createObject(config.assetName + "_Visual");
        visRoot.getTransform().position = config.visualOffsetLocal;
        visRoot.getTransform().rotation = config.visualRotationDeg;
        visRoot.getTransform().scale = config.visualScale;
        world.reparentObject(visRoot.getId(), physicsRootId);

        std::vector<std::uint64_t> createdIds(data.nodes.size(), 0);
        std::unordered_map<std::string, std::uint64_t> byName;
        byName.reserve(data.nodes.size());

        std::size_t meshCount = 0;
        for (std::size_t i = 0; i < data.nodes.size(); ++i)
        {
            const GltfNodeMesh& gn = data.nodes[i];
            GameObject& obj = world.createObject(gn.name.empty() ? ("VehNode_" + std::to_string(i)) : gn.name);
            obj.getTransform().position = gn.localPosition;
            obj.getTransform().rotation = gn.localRotationDeg;
            obj.getTransform().scale = gn.localScale;
            if (gn.hasMesh())
            {
                obj.setMesh(gn.mesh);
                auto& mat = obj.getMaterial();
                mat.usePBR = true;
                mat.color = gn.material.baseColor;
                mat.alpha = gn.material.alpha;
                mat.alphaMode = gn.material.alphaMode;
                mat.alphaCutoff = gn.material.alphaCutoff;
                mat.transparent = (gn.material.alphaMode == AlphaMode::Blend || gn.material.alpha < 0.99f);
                mat.metallic = gn.material.metallic;
                mat.roughness = gn.material.roughness;
                mat.doubleSided = gn.material.doubleSided;
                mat.occlusionStrength = gn.material.occlusionStrength;
                mat.emissiveColor = gn.material.emissiveColor;
                mat.emissiveIntensity = gn.material.emissiveIntensity;
                mat.emissionEnabled = gn.material.emissionEnabled;
                mat.albedoMap = gn.material.resolvedAlbedoKey;
                mat.normalMap = gn.material.resolvedNormalKey;
                mat.metallicMap = gn.material.resolvedMetallicKey;
                mat.roughnessMap = gn.material.resolvedRoughnessKey;
                mat.emissiveMap = gn.material.resolvedEmissiveKey;
                mat.occlusionMap = gn.material.resolvedOcclusionKey;
                ++meshCount;
            }
            createdIds[i] = obj.getId();
            if (!gn.name.empty() && byName.find(gn.name) == byName.end())
                byName[gn.name] = obj.getId();
        }

        // Rebuild exact parent-child hierarchy.
        for (std::size_t i = 0; i < data.nodes.size(); ++i)
        {
            const int pIdx = data.nodes[i].parentNodeIndex;
            const std::uint64_t parentId = (pIdx >= 0 && static_cast<std::size_t>(pIdx) < createdIds.size())
                ? createdIds[static_cast<std::size_t>(pIdx)]
                : visRoot.getId();
            world.reparentObject(createdIds[i], parentId);
        }

        auto resolveId = [&](const std::string& name) -> std::uint64_t {
            if (name.empty()) return 0;
            const auto it = byName.find(name);
            if (it == byName.end()) { ++outInstance.missingRigNodeCount; return 0; }
            return it->second;
        };

        outInstance.physicsRootId = physicsRootId;
        outInstance.visualRootId = visRoot.getId();
        outInstance.importedNodeCount = data.nodes.size();
        outInstance.importedMeshCount = meshCount;
        outInstance.importedTriangleCount = data.totalTriangles;
        outInstance.importedTextureCount = data.images.size();

        for (std::size_t i = 0; i < 4; ++i)
        {
            outInstance.suspPivotIds[i] = resolveId(config.suspPivotNodes[i]);
            if (GameObject* o = world.findObjectById(outInstance.suspPivotIds[i]))
                outInstance.suspRestLocalPos[i] = o->getTransform().position;
            outInstance.spinPivotIds[i] = resolveId(config.spinPivotNodes[i]);
            if (GameObject* o = world.findObjectById(outInstance.spinPivotIds[i]))
                outInstance.spinRestLocalRot[i] = o->getTransform().rotation;
            outInstance.brakeDiscIds[i] = resolveId(config.brakeDiscNodes[i]);
        }
        for (std::size_t i = 0; i < 2; ++i)
        {
            outInstance.steerPivotIds[i] = resolveId(config.steerPivotNodes[i]);
            if (GameObject* o = world.findObjectById(outInstance.steerPivotIds[i]))
                outInstance.steerRestLocalRot[i] = o->getTransform().rotation;
        }
        outInstance.steeringWheelPivotId = resolveId(config.steeringWheelPivotNode);
        if (GameObject* sw = world.findObjectById(outInstance.steeringWheelPivotId))
            outInstance.steeringWheelRestLocalRot = sw->getTransform().rotation;

        auto resolveOptionalId = [&](const std::string& name) -> std::uint64_t {
            if (name.empty()) return 0;
            const auto it = byName.find(name);
            return (it == byName.end()) ? 0 : it->second;
        };
        outInstance.dialSpeedometerId = resolveOptionalId(config.dialSpeedometerNode);
        outInstance.dialTachometerId = resolveOptionalId(config.dialTachometerNode);
        outInstance.needleSpeedometerId = resolveOptionalId(config.needleSpeedometerNode);
        if (GameObject* o = world.findObjectById(outInstance.needleSpeedometerId))
            outInstance.needleSpeedometerRestRot = o->getTransform().rotation;
        outInstance.needleTachometerId = resolveOptionalId(config.needleTachometerNode);
        if (GameObject* o = world.findObjectById(outInstance.needleTachometerId))
            outInstance.needleTachometerRestRot = o->getTransform().rotation;
        outInstance.needleFuelId = resolveOptionalId(config.needleFuelNode);
        outInstance.needleTemperatureId = resolveOptionalId(config.needleTemperatureNode);

        outInstance.valid = true;
        return true;
    }

    void VehicleAssetLoader::syncFromTelemetry(
        World& world,
        const VehicleVisualInstance& instance,
        const VehicleAssetConfig& assetCfg,
        const VehicleConfig& physicsCfg,
        const VehicleTelemetry& telemetry
    ) noexcept
    {
        if (!instance.valid) return;
        if (GameObject* root = world.findObjectById(instance.physicsRootId))
        {
            root->getTransform().position = telemetry.position;
            root->getTransform().rotation = telemetry.orientation.toEulerDeg();
        }

        // Align each visual wheel bottom exactly with Jolt's tire contact height while keeping X/Z fender fit.
        for (std::size_t i = 0; i < 4; ++i)
        {
            const WheelMountConfig& wc = physicsCfg.wheels[i];
            const VehicleWheelState& ws = telemetry.wheels[i];
            if (GameObject* sp = world.findObjectById(instance.suspPivotIds[i]))
            {
                const float physHubY = wc.attachmentLocal.y - ws.suspensionLength;
                const float radiusDelta = wc.radius - assetCfg.visualWheelRadius;
                Vec3 pos = instance.suspRestLocalPos[i];
                // Compensate for visualRoot Y offset so tires remain flush on Jolt contact patch while body sits at arch design height.
                pos.y = (physHubY - radiusDelta) - assetCfg.visualOffsetLocal.y;
                sp->getTransform().position = pos;
            }
            if (GameObject* spin = world.findObjectById(instance.spinPivotIds[i]))
            {
                Vec3 rot = instance.spinRestLocalRot[i];
                rot.x += assetCfg.spinAxisSign * toDegrees(ws.spinAngleRad);
                spin->getTransform().rotation = rot;
            }
        }
        for (std::size_t i = 0; i < 2; ++i)
        {
            if (GameObject* st = world.findObjectById(instance.steerPivotIds[i]))
            {
                Vec3 rot = instance.steerRestLocalRot[i];
                rot.y += assetCfg.steerAxisSign * toDegrees(telemetry.wheels[i].steerAngleRad);
                st->getTransform().rotation = rot;
            }
        }
        if (GameObject* sw = world.findObjectById(instance.steeringWheelPivotId))
        {
            Vec3 rot = instance.steeringWheelRestLocalRot;
            // +steer (left in Horizon) rotates steering wheel CCW looking forward along -Z (+Z axis).
            rot.z += toDegrees(telemetry.wheels[0].steerAngleRad) * assetCfg.steeringWheelRatio;
            sw->getTransform().rotation = rot;
        }
    }

    void VehicleAssetLoader::syncBrakeDiscGlow(
        World& world,
        const VehicleVisualInstance& instance,
        const std::array<float, 4>& brakeGlowIntensity
    ) noexcept
    {
        if (!instance.valid) return;
        for (std::size_t i = 0; i < 4; ++i)
        {
            GameObject* disc = world.findObjectById(instance.brakeDiscIds[i]);
            if (!disc) continue;
            const float g = std::clamp(brakeGlowIntensity[i], 0.0f, 1.0f);
            auto& m = disc->getMaterial();
            if (g > 0.01f)
            {
                m.emissionEnabled = true;
                m.emissiveColor = Vec3(1.0f, 0.24f + 0.14f * g, 0.04f);
                m.emissiveIntensity = g * 2.1f;
            }
            else
            {
                m.emissionEnabled = false;
                m.emissiveIntensity = 0.0f;
            }
        }
    }
}
