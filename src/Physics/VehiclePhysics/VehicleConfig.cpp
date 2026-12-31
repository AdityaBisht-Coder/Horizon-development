#include "horizon/Physics/VehiclePhysics/VehicleConfig.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace horizon
{
    void VehicleConfig::sanitize() noexcept
    {
        if (!std::isfinite(mass) || mass < 50.0f) mass = 1420.0f;
        chassisHalfExtents.x = std::clamp(std::isfinite(chassisHalfExtents.x) ? chassisHalfExtents.x : 0.92f, 0.25f, 4.0f);
        chassisHalfExtents.y = std::clamp(std::isfinite(chassisHalfExtents.y) ? chassisHalfExtents.y : 0.56f, 0.20f, 3.0f);
        chassisHalfExtents.z = std::clamp(std::isfinite(chassisHalfExtents.z) ? chassisHalfExtents.z : 2.18f, 0.50f, 8.0f);
        gravity = std::clamp(std::isfinite(gravity) ? gravity : 9.81f, 0.0f, 50.0f);
        aerodynamicDragCoeff = std::clamp(aerodynamicDragCoeff, 0.0f, 3.0f);
        frontalArea = std::clamp(frontalArea, 0.1f, 15.0f);
        airDensity = std::clamp(airDensity, 0.0f, 5.0f);
        downforceCoeff = std::clamp(downforceCoeff, 0.0f, 8.0f);
        linearDamping = std::clamp(linearDamping, 0.0f, 2.0f);
        angularDamping = std::clamp(angularDamping, 0.0f, 5.0f);
        collisionRestitution = std::clamp(collisionRestitution, 0.0f, 0.95f);
        collisionFriction = std::clamp(collisionFriction, 0.0f, 2.0f);

        for (auto& w : wheels)
        {
            w.radius = std::clamp(std::isfinite(w.radius) ? w.radius : 0.34f, 0.12f, 1.5f);
            w.wheelInertia = std::clamp(std::isfinite(w.wheelInertia) ? w.wheelInertia : 1.15f, 0.1f, 25.0f);
            w.suspensionRestLength = std::clamp(w.suspensionRestLength, 0.08f, 1.5f);
            w.suspensionMaxCompression = std::clamp(w.suspensionMaxCompression, 0.02f, w.suspensionRestLength - 0.02f);
            w.suspensionMaxExtension = std::clamp(w.suspensionMaxExtension, 0.02f, 0.8f);
            w.springStiffness = std::clamp(w.springStiffness, 1000.0f, 250000.0f);
            w.compressionDamping = std::clamp(w.compressionDamping, 0.0f, 40000.0f);
            w.reboundDamping = std::clamp(w.reboundDamping, 0.0f, 40000.0f);
            w.antiRollStiffness = std::clamp(w.antiRollStiffness, 0.0f, 60000.0f);
            w.brakeBias = std::clamp(w.brakeBias, 0.0f, 1.0f);
        }

        steering.maxSteerAngleDeg = std::clamp(steering.maxSteerAngleDeg, 5.0f, 60.0f);
        steering.steerRateDegPerSec = std::clamp(steering.steerRateDegPerSec, 10.0f, 360.0f);
        steering.returnRateDegPerSec = std::clamp(steering.returnRateDegPerSec, 10.0f, 360.0f);
        steering.speedSensitivity = std::clamp(steering.speedSensitivity, 0.0f, 0.25f);
        steering.wheelbase = std::max(0.6f, steering.wheelbase);
        steering.trackWidth = std::max(0.4f, steering.trackWidth);

        tire.peakGripLong = std::clamp(tire.peakGripLong, 0.1f, 3.0f);
        tire.peakGripLat = std::clamp(tire.peakGripLat, 0.1f, 3.0f);
        tire.nominalLoad = std::max(100.0f, tire.nominalLoad);
        tire.loadSensitivity = std::clamp(tire.loadSensitivity, 0.0f, 0.45f);
        tire.rollingResistance = std::clamp(tire.rollingResistance, 0.0f, 0.2f);
        tire.handbrakeGripFactor = std::clamp(tire.handbrakeGripFactor, 0.05f, 1.0f);
        tire.lowSpeedRegularization = std::clamp(tire.lowSpeedRegularization, 0.2f, 5.0f);

        drivetrain.idleRpm = std::clamp(drivetrain.idleRpm, 400.0f, 3000.0f);
        drivetrain.redlineRpm = std::clamp(drivetrain.redlineRpm, drivetrain.idleRpm + 1000.0f, 16000.0f);
        drivetrain.finalDrive = std::clamp(drivetrain.finalDrive, 1.0f, 8.0f);
        drivetrain.drivetrainEfficiency = std::clamp(drivetrain.drivetrainEfficiency, 0.3f, 1.0f);
        drivetrain.awdFrontSplit = std::clamp(drivetrain.awdFrontSplit, 0.0f, 1.0f);
        if (drivetrain.gearRatios.size() < 3)
            drivetrain.gearRatios = { -3.2f, 0.0f, 3.6f, 2.2f, 1.5f, 1.15f, 0.9f, 0.72f };
        if (drivetrain.torqueCurve.empty())
            drivetrain.torqueCurve = { { drivetrain.idleRpm, 180.0f }, { drivetrain.redlineRpm * 0.7f, 380.0f }, { drivetrain.redlineRpm, 300.0f } };

        brakes.maxBrakeTorque = std::clamp(brakes.maxBrakeTorque, 200.0f, 30000.0f);
        brakes.handbrakeTorque = std::clamp(brakes.handbrakeTorque, 0.0f, 25000.0f);
        brakes.frontBrakeBias = std::clamp(brakes.frontBrakeBias, 0.1f, 0.9f);
        brakes.absSlipThreshold = std::clamp(brakes.absSlipThreshold, 0.06f, 0.6f);
        brakes.absReleaseThreshold = std::clamp(brakes.absReleaseThreshold, 0.02f, brakes.absSlipThreshold);
        brakes.absMinPressure = std::clamp(brakes.absMinPressure, 0.05f, 0.85f);
        brakes.absMinSpeedMs = std::clamp(brakes.absMinSpeedMs, 0.2f, 10.0f);
        brakes.absPressureReleaseRate = std::clamp(brakes.absPressureReleaseRate, 1.0f, 40.0f);
        brakes.absPressureApplyRate = std::clamp(brakes.absPressureApplyRate, 0.5f, 30.0f);
        brakes.brakeRiseRate = std::clamp(brakes.brakeRiseRate, 1.0f, 40.0f);
        brakes.brakeFallRate = std::clamp(brakes.brakeFallRate, 1.0f, 40.0f);
    }

    VehicleConfig VehicleConfig::defaultRoadCarConfig()
    {
        VehicleConfig cfg;
        cfg.name = "HorizonGT_RoadCar";
        cfg.mass = 1420.0f;
        cfg.centerOfMassLocal = Vec3(0.0f, 0.42f, -0.05f);
        cfg.chassisHalfExtents = Vec3(0.92f, 0.56f, 2.18f);
        cfg.chassisColliderOffset = Vec3(0.0f, 0.80f, 0.0f);

        // Compute static weight per wheel (~1420*9.81/4 = 3483 N) -> static sag = 3483/34000 ≈ 0.102 m.
        // Wheel hub sits at y = 0.34m at static ride height, so attach point = 0.34 + (restLen - sag) ≈ 0.56m.
        const float restLen = 0.32f;
        const float attachY = 0.56f;
        const float halfTrack = 0.87f;
        const float frontZ = -1.32f; // Horizon forward is -Z
        const float rearZ = 1.32f;

        auto makeWheel = [&](Vec3 attach, bool isFront, bool isLeft) {
            WheelMountConfig w;
            w.attachmentLocal = attach;
            w.isFront = isFront;
            w.isLeft = isLeft;
            w.driven = true; // AWD default
            w.handbrakeAffected = !isFront;
            w.brakeBias = isFront ? 0.32f : 0.18f;
            w.radius = 0.34f;
            w.width = 0.24f;
            w.wheelInertia = 1.25f;
            w.suspensionRestLength = restLen;
            w.suspensionMaxCompression = 0.16f;
            w.suspensionMaxExtension = 0.15f;
            w.springStiffness = 34000.0f;
            w.compressionDamping = 3400.0f;
            w.reboundDamping = 4400.0f;
            w.antiRollStiffness = isFront ? 10500.0f : 8500.0f;
            return w;
        };

        cfg.wheels[0] = makeWheel(Vec3(-halfTrack, attachY, frontZ), true,  true);  // FL
        cfg.wheels[1] = makeWheel(Vec3( halfTrack, attachY, frontZ), true,  false); // FR
        cfg.wheels[2] = makeWheel(Vec3(-halfTrack, attachY, rearZ),  false, true);  // RL
        cfg.wheels[3] = makeWheel(Vec3( halfTrack, attachY, rearZ),  false, false); // RR

        cfg.steering.wheelbase = rearZ - frontZ;
        cfg.steering.trackWidth = halfTrack * 2.0f;
        cfg.sanitize();
        return cfg;
    }

    VehicleConfig VehicleConfig::valiantGT1982MuscleCarConfig()
    {
        VehicleConfig cfg = defaultRoadCarConfig();
        cfg.name = "ValiantGT_1982_MuscleCar";

        // Heavy classic 1982 American front-engine V8 RWD grand tourer / muscle coupe
        cfg.mass = 1620.0f;
        cfg.centerOfMassLocal = Vec3(0.0f, 0.46f, -0.14f); // ~53% front / 47% rear (hooks up cleanly on launch!)
        cfg.aerodynamicDragCoeff = 0.37f;
        cfg.frontalArea = 2.16f;
        cfg.downforceCoeff = 0.18f; // Classic coupe body — minimal aero downforce
        cfg.linearDamping = 0.025f;
        cfg.angularDamping = 0.14f;

        // Slightly softer springs & heavier wheels for authentic weight transfer & body roll
        const float restLen = 0.33f;
        const float attachY = 0.56f;
        for (int i = 0; i < 4; ++i)
        {
            auto& w = cfg.wheels[i];
            w.attachmentLocal.y = attachY;
            w.suspensionRestLength = restLen;
            w.suspensionMaxCompression = 0.17f;
            w.suspensionMaxExtension = 0.14f;
            w.wheelInertia = 1.55f;
            w.driven = !w.isFront; // Pure Rear-Wheel Drive
            w.springStiffness = w.isFront ? 31000.0f : 27500.0f;
            w.compressionDamping = w.isFront ? 3000.0f : 2800.0f;
            w.reboundDamping = w.isFront ? 4200.0f : 3900.0f;
            w.antiRollStiffness = w.isFront ? 9200.0f : 6600.0f;
            w.brakeBias = w.isFront ? 0.34f : 0.16f;
        }

        // Authentic 1982 5.7L (350 cid) pushrod V8 torque curve + taller classic 5-speed gearing
        cfg.drivetrain.layout = DrivetrainLayout::RWD;
        cfg.drivetrain.idleRpm = 780.0f;
        cfg.drivetrain.redlineRpm = 6000.0f;
        cfg.drivetrain.engineBrakingTorque = 85.0f;
        cfg.drivetrain.finalDrive = 3.08f;
        cfg.drivetrain.drivetrainEfficiency = 0.87f;
        cfg.drivetrain.automaticTransmission = true;
        cfg.drivetrain.autoShiftUpRpm = 5050.0f;
        cfg.drivetrain.autoShiftDownRpm = 1850.0f;
        cfg.drivetrain.shiftDelaySec = 0.18f;
        cfg.drivetrain.gearRatios = { -2.95f, 0.0f, 2.55f, 1.72f, 1.24f, 0.96f, 0.72f };
        cfg.drivetrain.torqueCurve = {
            {  780.0f, 255.0f },
            { 1600.0f, 385.0f },
            { 2800.0f, 455.0f },
            { 3600.0f, 490.0f },
            { 4800.0f, 435.0f },
            { 5600.0f, 365.0f },
            { 6000.0f, 305.0f }
        };

        // Predictable, strong front-biased vented braking with tuned per-wheel ABS
        cfg.brakes.maxBrakeTorque = 5800.0f;
        cfg.brakes.handbrakeTorque = 4600.0f;
        cfg.brakes.frontBrakeBias = 0.68f;
        cfg.brakes.enableAbs = true;
        cfg.brakes.absSlipThreshold = 0.22f;
        cfg.brakes.absReleaseThreshold = 0.13f;
        cfg.brakes.absMinPressure = 0.28f;
        cfg.brakes.absMinSpeedMs = 1.6f;
        cfg.brakes.absPressureReleaseRate = 9.0f;
        cfg.brakes.absPressureApplyRate = 6.5f;
        cfg.brakes.brakeRiseRate = 9.5f;
        cfg.brakes.brakeFallRate = 12.5f;

        cfg.steering.maxSteerAngleDeg = 34.0f;
        cfg.steering.steerRateDegPerSec = 88.0f;
        cfg.steering.returnRateDegPerSec = 125.0f;
        cfg.steering.speedSensitivity = 0.020f;

        cfg.tire.peakGripLong = 1.02f;
        cfg.tire.peakGripLat = 1.06f;
        cfg.tire.handbrakeGripFactor = 0.34f;
        cfg.tire.rollingResistance = 0.016f;

        cfg.sanitize();
        return cfg;
    }

    bool VehicleConfig::saveToFile(const std::string& path, std::string* outError) const
    {
        std::ofstream f(path, std::ios::trunc);
        if (!f)
        {
            if (outError) *outError = "Cannot open vehicle config for writing: " + path;
            return false;
        }
        f << "HORIZON_VEHICLE 1\n";
        f << "NAME " << name << "\n";
        f << "MASS " << mass << "\n";
        f << "COM " << centerOfMassLocal.x << " " << centerOfMassLocal.y << " " << centerOfMassLocal.z << "\n";
        f << "CHASSIS_HALF " << chassisHalfExtents.x << " " << chassisHalfExtents.y << " " << chassisHalfExtents.z << "\n";
        f << "AERO " << aerodynamicDragCoeff << " " << frontalArea << " " << downforceCoeff << "\n";
        f << "STEER " << steering.maxSteerAngleDeg << " " << steering.steerRateDegPerSec << " "
          << steering.returnRateDegPerSec << " " << steering.speedSensitivity << " " << (steering.enableAckermann ? 1 : 0) << "\n";
        f << "TIRE " << tire.peakGripLong << " " << tire.peakGripLat << " " << tire.loadSensitivity << " "
          << tire.rollingResistance << " " << tire.handbrakeGripFactor << "\n";
        f << "DRIVE " << static_cast<int>(drivetrain.layout) << " " << drivetrain.awdFrontSplit << " "
          << drivetrain.idleRpm << " " << drivetrain.redlineRpm << " " << drivetrain.finalDrive << " "
          << (drivetrain.automaticTransmission ? 1 : 0) << "\n";
        f << "BRAKE " << brakes.maxBrakeTorque << " " << brakes.handbrakeTorque << " "
          << brakes.frontBrakeBias << " " << (brakes.enableAbs ? 1 : 0) << "\n";
        for (int i = 0; i < 4; ++i)
        {
            const auto& w = wheels[i];
            f << "WHEEL " << i << " " << w.attachmentLocal.x << " " << w.attachmentLocal.y << " " << w.attachmentLocal.z
              << " " << w.radius << " " << w.suspensionRestLength << " " << w.springStiffness
              << " " << w.compressionDamping << " " << w.reboundDamping << " " << w.antiRollStiffness << "\n";
        }
        f << "END_VEHICLE\n";
        return f.good();
    }

    bool VehicleConfig::loadFromFile(const std::string& path, std::string* outError)
    {
        std::ifstream f(path);
        if (!f)
        {
            if (outError) *outError = "Cannot open vehicle config: " + path;
            return false;
        }
        std::string header;
        int ver = 0;
        if (!(f >> header >> ver) || header != "HORIZON_VEHICLE" || ver != 1)
        {
            if (outError) *outError = "Invalid HORIZON_VEHICLE header/version in: " + path;
            return false;
        }
        *this = defaultRoadCarConfig();
        std::string line;
        std::getline(f, line);
        bool sawEnd = false;
        while (std::getline(f, line))
        {
            if (line.empty()) continue;
            std::istringstream iss(line);
            std::string tok;
            iss >> tok;
            if (tok == "NAME") iss >> name;
            else if (tok == "MASS") iss >> mass;
            else if (tok == "COM") iss >> centerOfMassLocal.x >> centerOfMassLocal.y >> centerOfMassLocal.z;
            else if (tok == "CHASSIS_HALF") iss >> chassisHalfExtents.x >> chassisHalfExtents.y >> chassisHalfExtents.z;
            else if (tok == "AERO") iss >> aerodynamicDragCoeff >> frontalArea >> downforceCoeff;
            else if (tok == "STEER")
            {
                int ack = 1;
                iss >> steering.maxSteerAngleDeg >> steering.steerRateDegPerSec
                    >> steering.returnRateDegPerSec >> steering.speedSensitivity >> ack;
                steering.enableAckermann = (ack != 0);
            }
            else if (tok == "TIRE")
            {
                iss >> tire.peakGripLong >> tire.peakGripLat >> tire.loadSensitivity
                    >> tire.rollingResistance >> tire.handbrakeGripFactor;
            }
            else if (tok == "DRIVE")
            {
                int lay = 2, autoMode = 1;
                iss >> lay >> drivetrain.awdFrontSplit >> drivetrain.idleRpm
                    >> drivetrain.redlineRpm >> drivetrain.finalDrive >> autoMode;
                drivetrain.layout = static_cast<DrivetrainLayout>(std::clamp(lay, 0, 2));
                drivetrain.automaticTransmission = (autoMode != 0);
            }
            else if (tok == "BRAKE")
            {
                int absFlag = 1;
                iss >> brakes.maxBrakeTorque >> brakes.handbrakeTorque >> brakes.frontBrakeBias >> absFlag;
                brakes.enableAbs = (absFlag != 0);
            }
            else if (tok == "WHEEL")
            {
                int idx = -1;
                iss >> idx;
                if (idx >= 0 && idx < 4)
                {
                    auto& w = wheels[idx];
                    iss >> w.attachmentLocal.x >> w.attachmentLocal.y >> w.attachmentLocal.z
                        >> w.radius >> w.suspensionRestLength >> w.springStiffness
                        >> w.compressionDamping >> w.reboundDamping >> w.antiRollStiffness;
                }
            }
            else if (tok == "END_VEHICLE")
            {
                sawEnd = true;
                break;
            }
        }
        if (!sawEnd)
        {
            if (outError) *outError = "Truncated vehicle config (missing END_VEHICLE): " + path;
            return false;
        }
        sanitize();
        return true;
    }
}
