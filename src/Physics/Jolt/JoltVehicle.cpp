#include "JoltPhysicsInternal.hpp"

namespace horizon::jolt
{
    struct JoltVehicle::Impl
    {
        JPH::Ref<JPH::VehicleConstraint> constraint;
        JPH::Ref<JPH::VehicleCollisionTester> tester;
        JPH::WheeledVehicleController* controller = nullptr;
        JPH::Body* body = nullptr;
        float surfaceFrictionOverride = -1.0f;
        bool hadBodyContact = false;
        float stationaryBrakeTimer = 0.0f;
        float lastDt = 1.0f / 120.0f;
        std::array<float, 4> gripRecoveryState{ 1.0f, 1.0f, 1.0f, 1.0f };
        std::array<float, 4> lastEffectiveGrip{ 1.0f, 1.0f, 1.0f, 1.0f };
        std::array<float, 4> lastTractionSat{ 0.0f, 0.0f, 0.0f, 0.0f };
        std::array<float, 4> lastSurfaceFriction{ 1.05f, 1.05f, 1.05f, 1.05f };
        std::array<SurfaceMaterialType, 4> lastSurfaceType{
            SurfaceMaterialType::DryAsphalt, SurfaceMaterialType::DryAsphalt,
            SurfaceMaterialType::DryAsphalt, SurfaceMaterialType::DryAsphalt
        };
        std::array<float, 4> prevSuspLength{ 0.32f, 0.32f, 0.32f, 0.32f };
        std::array<float, 4> compVelocity{ 0.0f, 0.0f, 0.0f, 0.0f };
        std::array<float, 4> baseWheelMaxBrakeNm{ 1600.0f, 1600.0f, 800.0f, 800.0f };
        std::array<float, 4> absPressure{ 1.0f, 1.0f, 1.0f, 1.0f };
        std::array<bool, 4> absWheelActive{ false, false, false, false };
        std::array<float, 4> lastBrakeTorqueNm{ 0.0f, 0.0f, 0.0f, 0.0f };
        float lastEngineTorqueNm = 0.0f;
        bool prevSuspValid = false;
    };

    JoltVehicleExtraConfig JoltVehicleExtraConfig::valiantGT1982MuscleCar()
    {
        JoltVehicleExtraConfig e;
        e.useRwdSportsCar = true;
        e.limitedSlipRatio = 1.55f; // Classic muscle-car limited-slip diff
        e.clutchStrength = 14.5f;
        e.wheelAngularDamping = 0.22f;
        e.brakeMaxTorqueScale = 1.0f;
        e.enableAntiRollBars = true;
        e.enableSpeedSensitiveSteer = true;
        e.enableAbs = true;
        e.absSlipThreshold = 0.22f;
        e.absReleaseThreshold = 0.13f;
        e.absMinPressure = 0.28f;
        e.absMinSpeedMs = 1.6f;
        e.absPressureReleaseRate = 9.0f;
        e.absPressureApplyRate = 6.5f;
        e.brakeRiseRate = 9.5f;
        e.brakeFallRate = 12.5f;
        e.throttleRiseRate = 3.8f;
        e.throttleFallRate = 8.0f;
        e.steerTurnRate = 4.3f;
        e.steerReturnRate = 7.2f;
        // Period-appropriate performance rubber: progressive breakaway, hooked launch & natural recovery
        e.tyre.baseFriction = 1.06f;
        e.tyre.frontGripMultiplier = 0.98f;
        e.tyre.rearGripMultiplier = 1.22f;
        e.tyre.longitudinalGrip = 1.18f;
        e.tyre.lateralGrip = 1.08f;
        e.tyre.loadSensitivity = 0.14f;
        e.tyre.nominalWheelLoadN = 3970.0f; // 1620 kg * 9.81 / 4
        e.tyre.slideGripRetention = 0.80f;
        e.tyre.tractionRecoveryRate = 8.5f;
        // Classic heavy front-engine muscle-car suspension: plush dive/squat with firm rebound control
        e.usePhase2Suspension = true;
        e.suspension.frontFrequencyHz = 1.44f;
        e.suspension.rearFrequencyHz = 1.40f;
        e.suspension.frontCompressionDamping = 0.62f;
        e.suspension.rearCompressionDamping = 0.60f;
        e.suspension.frontReboundDamping = 0.86f;
        e.suspension.rearReboundDamping = 0.84f;
        e.suspension.maxCompressionTravel = 0.17f;
        e.suspension.maxExtensionTravel = 0.14f;
        e.suspension.frontAntiRollScale = 1.45f;
        e.suspension.rearAntiRollScale = 1.05f;
        e.suspension.steerSpeedSensitivity = 0.020f;
        e.debugName = "ValiantGT_1982_MuscleCar";
        return e;
    }

    namespace
    {
        void sanitizeSuspensionDynamics(SuspensionDynamicsConfig& s) noexcept
        {
            auto fix = [](float v, float fallback, float lo, float hi) noexcept {
                return std::clamp(std::isfinite(v) ? v : fallback, lo, hi);
            };
            s.frontFrequencyHz = fix(s.frontFrequencyHz, 1.62f, 0.8f, 4.5f);
            s.rearFrequencyHz = fix(s.rearFrequencyHz, 1.72f, 0.8f, 4.5f);
            s.frontCompressionDamping = fix(s.frontCompressionDamping, 0.72f, 0.25f, 1.5f);
            s.rearCompressionDamping = fix(s.rearCompressionDamping, 0.75f, 0.25f, 1.5f);
            s.frontReboundDamping = fix(s.frontReboundDamping, 0.90f, 0.25f, 1.8f);
            s.rearReboundDamping = fix(s.rearReboundDamping, 0.92f, 0.25f, 1.8f);
            s.maxCompressionTravel = fix(s.maxCompressionTravel, 0.16f, 0.04f, 0.40f);
            s.maxExtensionTravel = fix(s.maxExtensionTravel, 0.12f, 0.04f, 0.40f);
            s.preloadLength = fix(s.preloadLength, 0.0f, -0.10f, 0.15f);
            s.frontAntiRollScale = fix(s.frontAntiRollScale, 1.65f, 0.0f, 8.0f);
            s.rearAntiRollScale = fix(s.rearAntiRollScale, 1.30f, 0.0f, 8.0f);
            s.steerSpeedSensitivity = fix(s.steerSpeedSensitivity, 0.022f, 0.0f, 0.12f);
        }
        void sanitizeTyreGrip(TyreGripConfig& t) noexcept
        {
            auto fix = [](float v, float fallback, float lo, float hi) noexcept {
                return std::clamp(std::isfinite(v) ? v : fallback, lo, hi);
            };
            t.baseFriction = fix(t.baseFriction, 1.05f, 0.15f, 2.5f);
            t.frontGripMultiplier = fix(t.frontGripMultiplier, 1.00f, 0.3f, 2.0f);
            t.rearGripMultiplier = fix(t.rearGripMultiplier, 1.08f, 0.3f, 2.0f);
            t.longitudinalGrip = fix(t.longitudinalGrip, 1.08f, 0.3f, 2.0f);
            t.lateralGrip = fix(t.lateralGrip, 1.12f, 0.3f, 2.0f);
            t.loadSensitivity = fix(t.loadSensitivity, 0.14f, 0.0f, 0.40f);
            t.nominalWheelLoadN = fix(t.nominalWheelLoadN, 3500.0f, 200.0f, 25000.0f);
            t.combinedSlipStrength = fix(t.combinedSlipStrength, 1.0f, 0.0f, 1.0f);
            t.slideGripRetention = fix(t.slideGripRetention, 0.80f, 0.35f, 1.0f);
            t.tractionRecoveryRate = fix(t.tractionRecoveryRate, 9.0f, 1.0f, 40.0f);
            t.surfaceFrictionMultiplier = fix(t.surfaceFrictionMultiplier, 1.0f, 0.1f, 2.0f);
        }

        float rampValue(float cur, float target, float riseRate, float fallRate, float dt) noexcept
        {
            if (riseRate <= 0.0f || fallRate <= 0.0f || dt <= 0.0f) return target;
            const bool rising = std::fabs(target) > std::fabs(cur);
            const float maxDelta = (rising ? riseRate : fallRate) * dt;
            return cur + std::clamp(target - cur, -maxDelta, maxDelta);
        }
    }

    JoltVehicle::JoltVehicle(
        JoltPhysicsWorld& worldRef,
        const VehicleConfig& cfg,
        const JoltVehicleExtraConfig& extra,
        std::uint64_t ownerEntityId)
        : world(worldRef), baseConfig(cfg), extraConfig(extra), ownerId(ownerEntityId)
    {
        baseConfig.sanitize();
        sanitizeTyreGrip(extraConfig.tyre);
        sanitizeSuspensionDynamics(extraConfig.suspension);
    }

    JoltVehicle::~JoltVehicle()
    {
        shutdown();
    }

    bool JoltVehicle::initialize(std::string* outError)
    {
        if (initialized) return true;
        if (!world.isInitialized() || !world.getImpl())
        {
            if (outError) *outError = "JoltPhysicsWorld is not initialized.";
            return false;
        }
        impl = std::make_unique<Impl>();
        JPH::PhysicsSystem& ps = world.getImpl()->physicsSystem;
        JPH::BodyInterface& bi = ps.GetBodyInterface();

        // Chassis collision box offset to sit above wheel bottom, with explicit lowered COM for realistic stability.
        const Vec3 he = baseConfig.chassisHalfExtents;
        const Vec3 boxOff = baseConfig.chassisColliderOffset;
        JPH::BoxShapeSettings boxSettings(toJolt(he));
        auto boxRes = boxSettings.Create();
        if (boxRes.HasError())
        {
            if (outError) *outError = std::string("Jolt BoxShape creation failed: ") + boxRes.GetError().c_str();
            return false;
        }

        // Shift collision shape up relative to chassis origin (and keep COM lower at baseConfig.centerOfMassLocal).
        const Vec3 comShift = baseConfig.centerOfMassLocal - boxOff;
        JPH::OffsetCenterOfMassShapeSettings comSettings(toJolt(comShift), boxRes.Get());
        auto shapeRes = comSettings.Create();
        if (shapeRes.HasError())
        {
            if (outError) *outError = std::string("Jolt OffsetCenterOfMassShape failed: ") + shapeRes.GetError().c_str();
            return false;
        }

        JPH::BodyCreationSettings bcs(
            shapeRes.Get(),
            toJolt(Vec3(0.0f, 1.5f, 0.0f)),
            JPH::Quat::sIdentity(),
            JPH::EMotionType::Dynamic,
            kLayerMoving);
        bcs.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        bcs.mMassPropertiesOverride.mMass = baseConfig.mass;
        bcs.mFriction = baseConfig.collisionFriction;
        bcs.mRestitution = baseConfig.collisionRestitution;
        bcs.mLinearDamping = baseConfig.linearDamping;
        bcs.mAngularDamping = baseConfig.angularDamping;
        bcs.mUserData = ownerId;

        impl->body = bi.CreateBody(bcs);
        if (!impl->body)
        {
            if (outError) *outError = "Jolt BodyInterface::CreateBody returned null for vehicle chassis.";
            return false;
        }
        bi.AddBody(impl->body->GetID(), JPH::EActivation::Activate);
        bodyHandle.rawId = impl->body->GetID().GetIndexAndSequenceNumber();
        bodyHandle.horizonEntityId = ownerId;

        // Horizon coordinate system: Up = +Y, Forward = -Z, Right = +X!
        JPH::VehicleConstraintSettings vs;
        vs.mUp = JPH::Vec3(0.0f, 1.0f, 0.0f);
        vs.mForward = JPH::Vec3(0.0f, 0.0f, -1.0f);
        vs.mMaxPitchRollAngle = toRadians(std::clamp(extraConfig.maxPitchRollAngleDeg, 20.0f, 180.0f));

        // 4 independent WheelSettingsWV units with tuned Pacejka-inspired friction curves.
        vs.mWheels.resize(4);
        const float maxSteerRad = toRadians(baseConfig.steering.maxSteerAngleDeg);
        const float baseBrake = baseConfig.brakes.maxBrakeTorque * extraConfig.brakeMaxTorqueScale;
        const float baseHb = baseConfig.brakes.handbrakeTorque * extraConfig.brakeMaxTorqueScale;

        for (int i = 0; i < 4; ++i)
        {
            const auto& wc = baseConfig.wheels[i];
            auto* w = new JPH::WheelSettingsWV();
            // Position relative to chassis shape origin (OffsetCenterOfMassShape shifts COM independently).
            w->mPosition = toJolt(wc.attachmentLocal - boxOff);
            // v0.39.2: Apply suspension & tire forces at the real wheel contact patch (mEnableSuspensionForcePoint=false)
            // so cornering lateral forces create a physically accurate roll moment arm around the lowered COM.
            w->mEnableSuspensionForcePoint = false;
            w->mSuspensionDirection = JPH::Vec3(0.0f, -1.0f, 0.0f);
            w->mSteeringAxis = JPH::Vec3(0.0f, 1.0f, 0.0f);
            w->mWheelUp = JPH::Vec3(0.0f, 1.0f, 0.0f);
            w->mWheelForward = JPH::Vec3(0.0f, 0.0f, -1.0f);

            w->mRadius = wc.radius;
            w->mWidth = wc.width;
            w->mInertia = wc.wheelInertia;
            w->mAngularDamping = extraConfig.wheelAngularDamping;

            const SuspensionDynamicsConfig& sd = extraConfig.suspension;
            const float maxComp = extraConfig.usePhase2Suspension ? sd.maxCompressionTravel : wc.suspensionMaxCompression;
            const float maxExt  = extraConfig.usePhase2Suspension ? sd.maxExtensionTravel   : wc.suspensionMaxExtension;
            w->mSuspensionMinLength = std::max(0.04f, wc.suspensionRestLength - maxComp);
            w->mSuspensionMaxLength = wc.suspensionRestLength + maxExt;
            w->mSuspensionPreloadLength = extraConfig.usePhase2Suspension ? sd.preloadLength : 0.0f;
            w->mSuspensionSpring.mMode = JPH::ESpringMode::FrequencyAndDamping;
            if (extraConfig.usePhase2Suspension)
            {
                w->mSuspensionSpring.mFrequency = wc.isFront ? sd.frontFrequencyHz : sd.rearFrequencyHz;
                w->mSuspensionSpring.mDamping   = wc.isFront ? sd.frontCompressionDamping : sd.rearCompressionDamping;
            }
            else
            {
                w->mSuspensionSpring.mFrequency = std::clamp(extraConfig.suspensionFrequencyHz, 0.8f, 4.5f);
                w->mSuspensionSpring.mDamping = std::clamp(extraConfig.suspensionDampingRatio, 0.25f, 1.2f);
            }

            w->mMaxSteerAngle = wc.isFront ? maxSteerRad : 0.0f;
            const float fShare = wc.isFront ? (baseConfig.brakes.frontBrakeBias * 0.5f) : ((1.0f - baseConfig.brakes.frontBrakeBias) * 0.5f);
            w->mMaxBrakeTorque = baseBrake * fShare;
            impl->baseWheelMaxBrakeNm[static_cast<std::size_t>(i)] = w->mMaxBrakeTorque;
            w->mMaxHandBrakeTorque = wc.handbrakeAffected ? (baseHb * 0.5f) : 0.0f;

            // Normalized Pacejka-inspired longitudinal friction curve (X = slip ratio, Y = normalized mu).
            // Actual physical mu is applied linearly in SetCombineFriction via TyreGripConfig & surface friction.
            w->mLongitudinalFriction.Clear();
            w->mLongitudinalFriction.AddPoint(0.00f, 0.00f);
            w->mLongitudinalFriction.AddPoint(0.07f, 0.98f);
            w->mLongitudinalFriction.AddPoint(0.14f, 1.06f);
            w->mLongitudinalFriction.AddPoint(0.28f, 0.95f);
            w->mLongitudinalFriction.AddPoint(0.60f, 0.85f);
            w->mLongitudinalFriction.AddPoint(1.00f, 0.78f);
            w->mLongitudinalFriction.AddPoint(2.00f, 0.72f);

            // Normalized Pacejka-inspired lateral friction curve (X = slip angle DEGREES, Y = normalized mu).
            // Smooth build-up, forgiving peak plateau (6.5..10 deg), and progressive drop-off past the limit.
            w->mLateralFriction.Clear();
            w->mLateralFriction.AddPoint(0.0f, 0.00f);
            w->mLateralFriction.AddPoint(3.0f, 0.80f);
            w->mLateralFriction.AddPoint(6.5f, 1.03f);
            w->mLateralFriction.AddPoint(9.5f, 1.06f);
            w->mLateralFriction.AddPoint(15.0f, 0.94f);
            w->mLateralFriction.AddPoint(25.0f, 0.81f);
            w->mLateralFriction.AddPoint(40.0f, 0.73f);

            vs.mWheels[i] = w;
        }

        if (extraConfig.enableAntiRollBars)
        {
            // Jolt v5.7.0 passes mAntiRollBarImpulse = dLen * mStiffness * dt into AxisConstraintPart's
            // velocity bias (m/s), which is then multiplied by mEffectiveMass (~mass * 0.25) inside the solver.
            // Divide Horizon's N/m stiffness by quarter-vehicle mass to preserve equivalent physical roll stiffness!
            const float quarterMass = std::max(50.0f, baseConfig.mass * 0.25f);
            const float frontScale = extraConfig.usePhase2Suspension ? extraConfig.suspension.frontAntiRollScale : extraConfig.antiRollScale;
            const float rearScale  = extraConfig.usePhase2Suspension ? extraConfig.suspension.rearAntiRollScale  : extraConfig.antiRollScale;
            const float fArb = std::clamp(frontScale, 0.0f, 10.0f) / quarterMass;
            const float rArb = std::clamp(rearScale,  0.0f, 10.0f) / quarterMass;
            vs.mAntiRollBars.resize(2);
            vs.mAntiRollBars[0].mLeftWheel = 0;
            vs.mAntiRollBars[0].mRightWheel = 1;
            vs.mAntiRollBars[0].mStiffness = baseConfig.wheels[0].antiRollStiffness * fArb;
            vs.mAntiRollBars[1].mLeftWheel = 2;
            vs.mAntiRollBars[1].mRightWheel = 3;
            vs.mAntiRollBars[1].mStiffness = baseConfig.wheels[2].antiRollStiffness * rArb;
        }

        // WheeledVehicleController with realistic torque curve, clutch, transmission & RWD/AWD/FWD differentials!
        auto* ctrlSettings = new JPH::WheeledVehicleControllerSettings();
        vs.mController = ctrlSettings;

        float peakTorque = 0.0f;
        for (const auto& pt : baseConfig.drivetrain.torqueCurve) peakTorque = std::max(peakTorque, pt.torqueNm);
        ctrlSettings->mEngine.mMaxTorque = std::max(150.0f, peakTorque);
        ctrlSettings->mEngine.mMinRPM = baseConfig.drivetrain.idleRpm;
        ctrlSettings->mEngine.mMaxRPM = baseConfig.drivetrain.redlineRpm;
        ctrlSettings->mEngine.mInertia = 0.42f;
        ctrlSettings->mEngine.mAngularDamping = 0.25f;
        ctrlSettings->mEngine.mNormalizedTorque.Clear();
        for (const auto& pt : baseConfig.drivetrain.torqueCurve)
        {
            const float normX = std::clamp(pt.rpm / baseConfig.drivetrain.redlineRpm, 0.0f, 1.0f);
            const float normY = std::clamp(pt.torqueNm / ctrlSettings->mEngine.mMaxTorque, 0.0f, 1.0f);
            ctrlSettings->mEngine.mNormalizedTorque.AddPoint(normX, normY);
        }

        ctrlSettings->mTransmission.mMode = baseConfig.drivetrain.automaticTransmission
            ? JPH::ETransmissionMode::Auto : JPH::ETransmissionMode::Manual;
        ctrlSettings->mTransmission.mGearRatios.clear();
        ctrlSettings->mTransmission.mReverseGearRatios.clear();
        for (float gr : baseConfig.drivetrain.gearRatios)
        {
            if (gr > 0.05f) ctrlSettings->mTransmission.mGearRatios.push_back(gr);
            else if (gr < -0.05f) ctrlSettings->mTransmission.mReverseGearRatios.push_back(gr);
        }
        if (ctrlSettings->mTransmission.mGearRatios.empty())
            ctrlSettings->mTransmission.mGearRatios = { 3.60f, 2.24f, 1.54f, 1.16f, 0.92f, 0.74f };
        if (ctrlSettings->mTransmission.mReverseGearRatios.empty())
            ctrlSettings->mTransmission.mReverseGearRatios = { -3.20f };
        ctrlSettings->mTransmission.mSwitchTime = baseConfig.drivetrain.shiftDelaySec;
        ctrlSettings->mTransmission.mClutchReleaseTime = 0.12f;
        ctrlSettings->mTransmission.mSwitchLatency = 0.12f;
        ctrlSettings->mTransmission.mShiftUpRPM = baseConfig.drivetrain.autoShiftUpRpm;
        ctrlSettings->mTransmission.mShiftDownRPM = baseConfig.drivetrain.autoShiftDownRpm;
        ctrlSettings->mTransmission.mClutchStrength = extraConfig.clutchStrength;

        // Prompt asks to begin with a configurable RWD sports car (toggleable to AWD/FWD via useRwdSportsCar).
        const DrivetrainLayout layout = extraConfig.useRwdSportsCar
            ? DrivetrainLayout::RWD : baseConfig.drivetrain.layout;
        ctrlSettings->mDifferentialLimitedSlipRatio = extraConfig.limitedSlipRatio;
        if (layout == DrivetrainLayout::FWD)
        {
            ctrlSettings->mDifferentials.resize(1);
            ctrlSettings->mDifferentials[0].mLeftWheel = 0;
            ctrlSettings->mDifferentials[0].mRightWheel = 1;
            ctrlSettings->mDifferentials[0].mDifferentialRatio = baseConfig.drivetrain.finalDrive;
            ctrlSettings->mDifferentials[0].mEngineTorqueRatio = 1.0f;
            ctrlSettings->mDifferentials[0].mLimitedSlipRatio = extraConfig.limitedSlipRatio;
        }
        else if (layout == DrivetrainLayout::RWD)
        {
            ctrlSettings->mDifferentials.resize(1);
            ctrlSettings->mDifferentials[0].mLeftWheel = 2;
            ctrlSettings->mDifferentials[0].mRightWheel = 3;
            ctrlSettings->mDifferentials[0].mDifferentialRatio = baseConfig.drivetrain.finalDrive;
            ctrlSettings->mDifferentials[0].mEngineTorqueRatio = 1.0f;
            ctrlSettings->mDifferentials[0].mLimitedSlipRatio = extraConfig.limitedSlipRatio;
        }
        else
        {
            ctrlSettings->mDifferentials.resize(2);
            ctrlSettings->mDifferentials[0].mLeftWheel = 0;
            ctrlSettings->mDifferentials[0].mRightWheel = 1;
            ctrlSettings->mDifferentials[0].mDifferentialRatio = baseConfig.drivetrain.finalDrive;
            ctrlSettings->mDifferentials[0].mEngineTorqueRatio = baseConfig.drivetrain.awdFrontSplit;
            ctrlSettings->mDifferentials[0].mLimitedSlipRatio = extraConfig.limitedSlipRatio;
            ctrlSettings->mDifferentials[1].mLeftWheel = 2;
            ctrlSettings->mDifferentials[1].mRightWheel = 3;
            ctrlSettings->mDifferentials[1].mDifferentialRatio = baseConfig.drivetrain.finalDrive;
            ctrlSettings->mDifferentials[1].mEngineTorqueRatio = 1.0f - baseConfig.drivetrain.awdFrontSplit;
            ctrlSettings->mDifferentials[1].mLimitedSlipRatio = extraConfig.limitedSlipRatio;
        }

        impl->constraint = new JPH::VehicleConstraint(*impl->body, vs);
        impl->controller = static_cast<JPH::WheeledVehicleController*>(impl->constraint->GetController());

        // Linear surface friction combiner (fixes sqrt compression bug so Wet Asphalt, Gravel & Grass feel distinct!).
        // Also caches per-wheel surface type/friction directly from the hit body (zero extra raycasts).
        impl->constraint->SetCombineFriction(
            [this](JPH::uint wheelIdx, float& ioLongFric, float& ioLatFric, const JPH::Body& b2, const JPH::SubShapeID&) {
                const TyreGripConfig& tg = extraConfig.tyre;
                const std::uint32_t rawId = b2.GetID().GetIndexAndSequenceNumber();
                const SurfaceMaterialType surfType = world.getBodySurfaceMaterial(rawId);
                const float rawSurfFric = (impl->surfaceFrictionOverride > 0.0f) ? impl->surfaceFrictionOverride : b2.GetFriction();
                const float surfFric = std::clamp(std::isfinite(rawSurfFric) ? rawSurfFric : 1.0f, 0.08f, 2.0f);
                const float effectiveSurf = surfFric * tg.surfaceFrictionMultiplier;

                const std::size_t wi = (wheelIdx < 4u) ? static_cast<std::size_t>(wheelIdx) : 0u;
                const float axleMult = (wheelIdx < 2u) ? tg.frontGripMultiplier : tg.rearGripMultiplier;
                const float recovery = impl->gripRecoveryState[wi];
                const float commonScale = tg.baseFriction * effectiveSurf * axleMult * recovery;

                ioLongFric = std::max(0.02f, ioLongFric * commonScale * tg.longitudinalGrip);
                ioLatFric  = std::max(0.02f, ioLatFric  * commonScale * tg.lateralGrip);

                if (wheelIdx < 4u)
                {
                    impl->lastSurfaceType[wi] = surfType;
                    impl->lastSurfaceFriction[wi] = effectiveSurf;
                }
            });

        // Combined-slip friction ellipse + load sensitivity + smooth ABS-aware tire impulse callback!
        impl->controller->SetTireMaxImpulseCallback(
            [this](JPH::uint wheelIdx, float& outLongImp, float& outLatImp, float suspImp,
                   float longFric, float latFric, float longSlip, float latSlipRad, float dt) {
                if (!std::isfinite(suspImp) || suspImp <= 0.0f)
                {
                    outLongImp = 0.0f;
                    outLatImp = 0.0f;
                    return;
                }
                const TyreGripConfig& tg = extraConfig.tyre;
                const float safeDt = (std::isfinite(dt) && dt > 1e-5f) ? dt : impl->lastDt;
                const float loadN = suspImp / safeDt;

                // Load sensitivity: heavy outer tyres during cornering/braking lose slight mu efficiency,
                // producing believable progressive understeer/oversteer instead of infinite rail grip.
                const float loadRatio = std::clamp(loadN / tg.nominalWheelLoadN, 0.1f, 3.0f);
                const float loadScale = std::clamp(1.0f - tg.loadSensitivity * (loadRatio - 1.0f), 0.72f, 1.15f);

                float lx = longFric * loadScale * suspImp;
                float ly = latFric * loadScale * suspImp;

                // Combined-slip friction ellipse: (Fx/capX)^2 + (Fy/capY)^2 <= 1.
                // Blended smoothly at low slip so stationary/cruising grip stays at 100% with zero jitter.
                const float safeLongSlip = std::isfinite(longSlip) ? std::fabs(longSlip) : 0.0f;
                const float safeLatSlip = std::isfinite(latSlipRad) ? std::fabs(std::tan(std::clamp(latSlipRad, -1.35f, 1.35f))) : 0.0f;
                const float slipX = safeLongSlip / 0.22f;
                const float slipY = safeLatSlip / 0.18f;
                const float slipMag = std::hypot(slipX, slipY);

                if (tg.combinedSlipStrength > 0.001f && slipMag > 0.05f)
                {
                    const float blend = std::clamp((slipMag - 0.05f) / 0.95f, 0.0f, 1.0f) * tg.combinedSlipStrength;
                    const float normX = std::clamp(slipX / slipMag, 0.30f, 1.0f);
                    const float normY = std::clamp(slipY / slipMag, 0.30f, 1.0f);
                    lx *= (1.0f - blend) + blend * normX;
                    ly *= (1.0f - blend) + blend * normY;
                }

                // Phase 11: NEVER cut tire longitudinal friction capacity for ABS!
                // True per-wheel ABS modulates ws->mMaxBrakeTorque in preStep() directly.

                // Handbrake reduces rear lateral grip smoothly for controlled tail-out rotation.
                if (currentInputs.handbrake && wheelIdx >= 2u)
                {
                    ly *= baseConfig.tire.handbrakeGripFactor;
                }

                outLongImp = std::isfinite(lx) ? std::max(0.0f, lx) : 0.0f;
                outLatImp  = std::isfinite(ly) ? std::max(0.0f, ly) : 0.0f;

                if (wheelIdx < 4u)
                {
                    const std::size_t wi = static_cast<std::size_t>(wheelIdx);
                    impl->lastEffectiveGrip[wi] = std::clamp(
                        tg.baseFriction * impl->lastSurfaceFriction[wi] * loadScale * impl->gripRecoveryState[wi],
                        0.0f, 3.0f);
                    impl->lastTractionSat[wi] = std::clamp(slipMag, 0.0f, 3.0f);
                }
            });

        setWheelTesterType(extraConfig.testerType);
        ps.AddConstraint(impl->constraint);
        ps.AddStepListener(impl->constraint);

        initialized = true;
        return true;
    }

    void JoltVehicle::shutdown() noexcept
    {
        if (!initialized || !impl) return;
        if (world.isInitialized() && world.getImpl())
        {
            JPH::PhysicsSystem& ps = world.getImpl()->physicsSystem;
            if (impl->constraint)
            {
                ps.RemoveStepListener(impl->constraint);
                ps.RemoveConstraint(impl->constraint);
            }
            if (impl->body)
            {
                ps.GetBodyInterface().RemoveBody(impl->body->GetID());
                ps.GetBodyInterface().DestroyBody(impl->body->GetID());
            }
        }
        impl.reset();
        bodyHandle = JoltRigidBodyHandle{};
        initialized = false;
    }

    void JoltVehicle::setWheelTesterType(WheelTesterType testerType)
    {
        if (!impl || !impl->constraint) return;
        extraConfig.testerType = testerType;
        const float maxSlope = toRadians(extraConfig.maxSlopeAngleDeg);
        if (testerType == WheelTesterType::Ray)
            impl->tester = new JPH::VehicleCollisionTesterRay(kLayerMoving, JPH::Vec3::sAxisY(), maxSlope);
        else if (testerType == WheelTesterType::CastSphere)
            impl->tester = new JPH::VehicleCollisionTesterCastSphere(kLayerMoving, baseConfig.wheels[0].width * 0.5f, JPH::Vec3::sAxisY(), maxSlope);
        else
            impl->tester = new JPH::VehicleCollisionTesterCastCylinder(kLayerMoving, 0.1f);
        impl->constraint->SetVehicleCollisionTester(impl->tester);
    }

    void JoltVehicle::setSurfaceFrictionOverride(float friction)
    {
        if (impl) impl->surfaceFrictionOverride = friction;
    }

    void JoltVehicle::setTyreGripConfig(const TyreGripConfig& tyreCfg) noexcept
    {
        extraConfig.tyre = tyreCfg;
        sanitizeTyreGrip(extraConfig.tyre);
    }

    void JoltVehicle::setSuspensionDynamicsConfig(const SuspensionDynamicsConfig& suspCfg) noexcept
    {
        extraConfig.suspension = suspCfg;
        sanitizeSuspensionDynamics(extraConfig.suspension);
        if (!impl || !impl->constraint) return;
        const SuspensionDynamicsConfig& sd = extraConfig.suspension;
        for (int i = 0; i < 4; ++i)
        {
            const auto& wc = baseConfig.wheels[i];
            auto* ws = const_cast<JPH::WheelSettings*>(impl->constraint->GetWheel(i)->GetSettings());
            ws->mSuspensionMinLength = std::max(0.04f, wc.suspensionRestLength - sd.maxCompressionTravel);
            ws->mSuspensionMaxLength = wc.suspensionRestLength + sd.maxExtensionTravel;
            ws->mSuspensionPreloadLength = sd.preloadLength;
            ws->mSuspensionSpring.mFrequency = wc.isFront ? sd.frontFrequencyHz : sd.rearFrequencyHz;
            ws->mSuspensionSpring.mDamping   = wc.isFront ? sd.frontCompressionDamping : sd.rearCompressionDamping;
        }
        auto& arbs = impl->constraint->GetAntiRollBars();
        if (arbs.size() >= 2)
        {
            const float qm = std::max(50.0f, baseConfig.mass * 0.25f);
            arbs[0].mStiffness = baseConfig.wheels[0].antiRollStiffness * (sd.frontAntiRollScale / qm);
            arbs[1].mStiffness = baseConfig.wheels[2].antiRollStiffness * (sd.rearAntiRollScale / qm);
        }
    }

    void JoltVehicle::reset(const Vec3& worldPos, const Quat& worldRot)
    {
        if (!initialized || !impl || !impl->body || !world.getImpl()) return;
        JPH::BodyInterface& bi = world.getImpl()->physicsSystem.GetBodyInterface();
        // Body shape is shifted by chassisColliderOffset relative to Horizon's car origin.
        const Quat q = worldRot.normalized();
        const Vec3 bodyWorldPos = worldPos + q.toMatrix().transformDirection(baseConfig.chassisColliderOffset);
        bi.SetPositionAndRotation(impl->body->GetID(), toJolt(bodyWorldPos), toJolt(q), JPH::EActivation::Activate);
        bi.SetLinearVelocity(impl->body->GetID(), JPH::Vec3::sZero());
        bi.SetAngularVelocity(impl->body->GetID(), JPH::Vec3::sZero());
        if (impl->controller)
        {
            impl->controller->SetDriverInput(0.0f, 0.0f, 0.0f, 0.0f);
            impl->controller->GetEngine().SetCurrentRPM(baseConfig.drivetrain.idleRpm);
            impl->controller->GetTransmission().Set(1, 1.0f);
        }
        for (int i = 0; i < 4; ++i)
        {
            auto* w = impl->constraint->GetWheel(i);
            w->SetAngularVelocity(0.0f);
            w->SetRotationAngle(0.0f);
            w->SetSteerAngle(0.0f);
        }
        currentInputs = VehicleInputs{};
        smoothedSteerInput = 0.0f;
        smoothedThrottleInput = 0.0f;
        smoothedBrakeInput = 0.0f;
        impl->stationaryBrakeTimer = 0.0f;
        impl->gripRecoveryState = { 1.0f, 1.0f, 1.0f, 1.0f };
        impl->lastEffectiveGrip = { extraConfig.tyre.baseFriction, extraConfig.tyre.baseFriction,
                                    extraConfig.tyre.baseFriction, extraConfig.tyre.baseFriction };
        impl->lastTractionSat = { 0.0f, 0.0f, 0.0f, 0.0f };
        impl->compVelocity = { 0.0f, 0.0f, 0.0f, 0.0f };
        impl->absPressure = { 1.0f, 1.0f, 1.0f, 1.0f };
        impl->absWheelActive = { false, false, false, false };
        impl->lastBrakeTorqueNm = { 0.0f, 0.0f, 0.0f, 0.0f };
        impl->lastEngineTorqueNm = 0.0f;
        impl->prevSuspValid = false;
        prevPosition = worldPos;
        prevOrientation = q;
        prevVelocity = Vec3(0, 0, 0);
        lastAccel = Vec3(0, 0, 0);
        simTime = 0.0;
    }

    void JoltVehicle::setInputs(const VehicleInputs& inputs)
    {
        currentInputs.throttle = std::clamp(std::isfinite(inputs.throttle) ? inputs.throttle : 0.0f, 0.0f, 1.0f);
        currentInputs.brake = std::clamp(std::isfinite(inputs.brake) ? inputs.brake : 0.0f, 0.0f, 1.0f);
        currentInputs.steer = std::clamp(std::isfinite(inputs.steer) ? inputs.steer : 0.0f, -1.0f, 1.0f);
        currentInputs.handbrake = inputs.handbrake;
    }

    void JoltVehicle::setAutomaticTransmission(bool autoMode)
    {
        if (impl && impl->controller)
            impl->controller->GetTransmission().mMode = autoMode ? JPH::ETransmissionMode::Auto : JPH::ETransmissionMode::Manual;
    }

    void JoltVehicle::setGear(int displayGear)
    {
        if (impl && impl->controller)
            impl->controller->GetTransmission().Set(displayGear, 1.0f);
    }

    void JoltVehicle::preStep(float dt)
    {
        if (!initialized || !impl || !impl->body || !impl->controller) return;
        const Vec3 bodyPos = fromJolt(impl->body->GetPosition());
        const Quat bodyRot = fromJolt(impl->body->GetRotation());
        prevPosition = bodyPos - bodyRot.toMatrix().transformDirection(baseConfig.chassisColliderOffset);
        prevOrientation = bodyRot;
        prevVelocity = fromJolt(impl->body->GetLinearVelocity());
        impl->lastDt = (std::isfinite(dt) && dt > 1e-5f) ? dt : (1.0f / 120.0f);

        // Progressive keyboard-friendly throttle, brake, and speed-sensitive steering response.
        smoothedThrottleInput = rampValue(smoothedThrottleInput, currentInputs.throttle,
                                          extraConfig.throttleRiseRate, extraConfig.throttleFallRate, dt);
        smoothedBrakeInput = rampValue(smoothedBrakeInput, currentInputs.brake,
                                       extraConfig.brakeRiseRate, extraConfig.brakeFallRate, dt);

        const float speedMs = prevVelocity.length();
        const float steerSensK = extraConfig.usePhase2Suspension
            ? extraConfig.suspension.steerSpeedSensitivity
            : baseConfig.steering.speedSensitivity;
        const float speedSens = extraConfig.enableSpeedSensitiveSteer
            ? (1.0f / (1.0f + speedMs * steerSensK)) : 1.0f;
        const float targetSteer = currentInputs.steer * speedSens;
        smoothedSteerInput = rampValue(smoothedSteerInput, targetSteer,
                                       extraConfig.steerTurnRate, extraConfig.steerReturnRate, dt);

        // Apply asymmetric compression vs rebound damping directly on Jolt's native WheelSettings spring!
        // Zero duplicate suspension force math — Jolt still solves 100% of spring/damper impulses natively.
        if (extraConfig.usePhase2Suspension && impl->constraint)
        {
            const SuspensionDynamicsConfig& sd = extraConfig.suspension;
            for (int i = 0; i < 4; ++i)
            {
                const std::size_t wi = static_cast<std::size_t>(i);
                const bool isFront = (i < 2);
                const bool rebounding = impl->prevSuspValid && (impl->compVelocity[wi] < -0.02f);
                const float targetDamp = isFront
                    ? (rebounding ? sd.frontReboundDamping : sd.frontCompressionDamping)
                    : (rebounding ? sd.rearReboundDamping  : sd.rearCompressionDamping);
                auto* ws = const_cast<JPH::WheelSettings*>(impl->constraint->GetWheel(i)->GetSettings());
                ws->mSuspensionSpring.mDamping = targetDamp;
            }
        }

        // Jolt auto-transmission expects negative forward input to reverse; ONLY allow brake->reverse inversion
        // after a crisp standstill hold (|fwdSpeed| < 0.25 m/s) so service braking ALWAYS stops cleanly!
        // In Manual mode, NEVER invert brake into reverse: S always brakes, W in gear -1 reverses.
        float fwdInput = smoothedThrottleInput;
        float brkInput = smoothedBrakeInput;
        const bool isAutoMode = (impl->controller->GetTransmission().mMode == JPH::ETransmissionMode::Auto);
        const JPH::Vec3 fwdWorldJ = impl->body->GetRotation() * JPH::Vec3(0.0f, 0.0f, -1.0f);
        const float fwdSpeed = impl->body->GetLinearVelocity().Dot(fwdWorldJ);
        if (isAutoMode)
        {
            if (brkInput > 0.1f && fwdInput < 0.05f && std::fabs(fwdSpeed) < 0.25f)
            {
                impl->stationaryBrakeTimer += dt;
                if (impl->stationaryBrakeTimer >= 0.75f)
                {
                    fwdInput = -brkInput;
                    brkInput = 0.0f;
                }
            }
            else if (fwdInput > 0.1f && brkInput < 0.05f && fwdSpeed < -0.50f)
            {
                // Rolling backwards and driver pressed forward throttle -> apply service brakes cleanly first!
                brkInput = fwdInput;
                fwdInput = 0.0f;
                impl->stationaryBrakeTimer = 0.0f;
            }
            else
            {
                impl->stationaryBrakeTimer = 0.0f;
            }
        }
        else
        {
            impl->stationaryBrakeTimer = 0.0f;
        }

        // Phase 11: True individual-wheel ABS brake-pressure regulator using reference vehicle speed
        // and regularized wheel braking slip ratio. Directly modulates Jolt WheelSettings::mMaxBrakeTorque!
        if (impl->constraint)
        {
            const float absSlipTh = std::clamp(extraConfig.absSlipThreshold, 0.06f, 0.55f);
            const float absRelTh = std::clamp(extraConfig.absReleaseThreshold, 0.02f, absSlipTh);
            const float absMinP = std::clamp(extraConfig.absMinPressure, 0.05f, 0.85f);
            const float absMinSpd = std::max(0.2f, extraConfig.absMinSpeedMs);
            const float vRef = std::fabs(fwdSpeed);
            const bool absEligible = extraConfig.enableAbs && baseConfig.brakes.enableAbs &&
                                     (brkInput > 0.15f) && !currentInputs.handbrake && (vRef > absMinSpd);

            for (int i = 0; i < 4; ++i)
            {
                const std::size_t wi = static_cast<std::size_t>(i);
                auto* w = static_cast<JPH::WheelWV*>(impl->constraint->GetWheel(i));
                auto* ws = const_cast<JPH::WheelSettingsWV*>(w->GetSettings());
                float& p = impl->absPressure[wi];
                if (absEligible && w->HasContact())
                {
                    const Vec3 relVel = fromJolt(impl->body->GetPointVelocity(w->GetContactPosition()) - w->GetContactPointVelocity());
                    const float vLong = relVel.dot(fromJolt(w->GetContactLongitudinal()));
                    const float vWheel = w->GetAngularVelocity() * ws->mRadius;
                    const float denom = std::max({ std::fabs(vLong), std::fabs(vWheel), baseConfig.tire.lowSpeedRegularization });
                    const float slipRatio = (vWheel - vLong) / denom;
                    const bool approachingLock = (vLong >= 0.0f) ? (slipRatio < -absSlipTh) : (slipRatio > absSlipTh);
                    const bool recovered = (std::fabs(slipRatio) < absRelTh);

                    if (approachingLock)
                    {
                        p = std::max(absMinP, p - extraConfig.absPressureReleaseRate * dt);
                        impl->absWheelActive[wi] = true;
                    }
                    else if (recovered)
                    {
                        p = std::min(1.0f, p + extraConfig.absPressureApplyRate * dt);
                        if (p >= 0.98f) impl->absWheelActive[wi] = false;
                    }
                }
                else
                {
                    p = std::min(1.0f, p + extraConfig.absPressureApplyRate * 1.5f * dt);
                    impl->absWheelActive[wi] = false;
                }

                const float modMaxBrake = impl->baseWheelMaxBrakeNm[wi] * p;
                ws->mMaxBrakeTorque = modMaxBrake;
                const float hbTq = (currentInputs.handbrake && baseConfig.wheels[i].handbrakeAffected)
                    ? (baseConfig.brakes.handbrakeTorque * extraConfig.brakeMaxTorqueScale * 0.5f) : 0.0f;
                impl->lastBrakeTorqueNm[wi] = modMaxBrake * brkInput + hbTq;
            }
        }

        impl->controller->SetDriverInput(fwdInput, smoothedSteerInput, brkInput, currentInputs.handbrake ? 1.0f : 0.0f);

        // Track approximate delivered engine torque (Nm) for diagnostics overlay.
        {
            const float rpm = impl->controller->GetEngine().GetCurrentRPM();
            const float maxTq = impl->controller->GetEngine().GetTorque(std::fabs(fwdInput));
            impl->lastEngineTorqueNm = (rpm > 0.0f && std::fabs(fwdInput) > 0.01f) ? maxTq : 0.0f;
        }

        // Wake vehicle immediately when driver provides any control input.
        if (std::fabs(fwdInput) > 0.01f || brkInput > 0.01f || std::fabs(smoothedSteerInput) > 0.01f || currentInputs.handbrake)
        {
            world.getImpl()->physicsSystem.GetBodyInterface().ActivateBody(impl->body->GetID());
        }

        // Aerodynamic drag & downforce matching Horizon's VehicleConfig parameters.
        if (speedMs > 0.5f)
        {
            const float q = 0.5f * baseConfig.airDensity * speedMs * speedMs;
            const Vec3 drag = (-prevVelocity / speedMs) * (q * baseConfig.aerodynamicDragCoeff * baseConfig.frontalArea);
            const Vec3 down = -bodyRot.toMatrix().transformDirection(Vec3(0, 1, 0)) * (q * baseConfig.downforceCoeff);
            impl->body->AddForce(toJolt(drag + down));
        }
    }

    void JoltVehicle::postStep(float dt)
    {
        if (!initialized || !impl || !impl->body || dt <= 0.0f) return;
        const Vec3 vel = fromJolt(impl->body->GetLinearVelocity());
        lastAccel = (vel - prevVelocity) / dt;
        simTime += static_cast<double>(dt);
        impl->hadBodyContact = world.getImpl()->contactTracker.hadContact();

        // Smooth per-wheel traction recovery state (eliminates sudden snap-back after sliding!)
        // plus measured suspension compression velocity (+ compressing, - rebounding).
        if (impl->constraint)
        {
            const TyreGripConfig& tg = extraConfig.tyre;
            const float recAlpha = 1.0f - std::exp(-tg.tractionRecoveryRate * dt);
            for (int i = 0; i < 4; ++i)
            {
                const std::size_t wi = static_cast<std::size_t>(i);
                const auto* w = static_cast<const JPH::WheelWV*>(impl->constraint->GetWheel(i));
                if (!w || !w->HasContact())
                {
                    impl->compVelocity[wi] = 0.0f;
                    impl->prevSuspLength[wi] = baseConfig.wheels[i].suspensionRestLength + extraConfig.suspension.maxExtensionTravel;
                    impl->gripRecoveryState[wi] += (1.0f - impl->gripRecoveryState[wi]) * recAlpha;
                    continue;
                }
                const float curLen = w->GetSuspensionLength();
                if (impl->prevSuspValid && dt > 1e-5f)
                {
                    const float rawVel = (impl->prevSuspLength[wi] - curLen) / dt;
                    impl->compVelocity[wi] = std::isfinite(rawVel) ? std::clamp(rawVel, -15.0f, 15.0f) : 0.0f;
                }
                impl->prevSuspLength[wi] = curLen;

                const float sat = impl->lastTractionSat[wi];
                const float excess = std::clamp((sat - 0.95f) / 1.15f, 0.0f, 1.0f);
                const float targetGrip = 1.0f - excess * (1.0f - tg.slideGripRetention);
                // Grip drops slightly faster when sliding than it recovers when grip returns.
                const float alpha = (targetGrip < impl->gripRecoveryState[wi])
                    ? std::min(1.0f, recAlpha * 1.35f)
                    : recAlpha;
                impl->gripRecoveryState[wi] += (targetGrip - impl->gripRecoveryState[wi]) * alpha;
                if (!std::isfinite(impl->gripRecoveryState[wi])) impl->gripRecoveryState[wi] = 1.0f;
            }
            impl->prevSuspValid = true;
        }
    }

    JoltVehicleTelemetry JoltVehicle::getTelemetry() const
    {
        JoltVehicleTelemetry t{};
        if (!initialized || !impl || !impl->body || !impl->constraint || !impl->controller) return t;

        const Quat q = fromJolt(impl->body->GetRotation());
        const Vec3 bodyPos = fromJolt(impl->body->GetPosition());
        t.position = bodyPos - q.toMatrix().transformDirection(baseConfig.chassisColliderOffset);
        t.orientation = q;
        t.linearVelocity = fromJolt(impl->body->GetLinearVelocity());
        t.angularVelocity = fromJolt(impl->body->GetAngularVelocity());
        t.linearAcceleration = lastAccel;
        t.speedMs = t.linearVelocity.length();
        t.verticalVelocityMs = t.linearVelocity.y;
        const Mat4 rotM = q.toMatrix();
        const Vec3 bodyUp = rotM.transformDirection(Vec3(0.0f, 1.0f, 0.0f));
        const Vec3 bodyRight = rotM.transformDirection(Vec3(1.0f, 0.0f, 0.0f));
        const Vec3 bodyFwd = rotM.transformDirection(Vec3(0.0f, 0.0f, -1.0f));
        const Vec3 flatRight = Vec3(bodyRight.x, 0.0f, bodyRight.z).normalized();
        const Vec3 flatFwd = Vec3(bodyFwd.x, 0.0f, bodyFwd.z).normalized();
        t.chassisRollDeg = toDegrees(std::asin(std::clamp(bodyUp.dot(flatRight), -1.0f, 1.0f)));
        t.chassisPitchDeg = toDegrees(std::asin(std::clamp(bodyFwd.y, -1.0f, 1.0f)));
        (void)flatFwd;
        t.forwardSpeedMs = t.linearVelocity.dot(bodyFwd);
        t.speedKmh = t.speedMs * 3.6f;
        t.engineRpm = impl->controller->GetEngine().GetCurrentRPM();
        t.engineTorqueNm = impl->lastEngineTorqueNm;
        t.currentGear = impl->controller->GetTransmission().GetCurrentGear();
        t.throttle = currentInputs.throttle;
        t.brake = currentInputs.brake;
        t.steerInput = smoothedSteerInput;
        t.steerAngleDeg = -smoothedSteerInput * baseConfig.steering.maxSteerAngleDeg;
        t.handbrake = currentInputs.handbrake ? 1.0f : 0.0f;
        t.fixedTimeStep = world.getFixedTimeStep();
        t.simulationTime = simTime;
        t.lastStepCpuMs = world.getStats().lastStepCpuMs;
        t.collisionOccurred = impl->hadBodyContact;

        int grounded = 0;
        float frontImpSum = 0.0f;
        float rearImpSum = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            const auto* w = static_cast<const JPH::WheelWV*>(impl->constraint->GetWheel(i));
            const auto* ws = w->GetSettings();
            const float restLen = baseConfig.wheels[i].suspensionRestLength;
            auto& ow = t.wheels[i];
            ow.grounded = w->HasContact();
            ow.suspensionLength = w->GetSuspensionLength();
            ow.compression = ws->mSuspensionMaxLength - ow.suspensionLength;
            ow.extension = std::max(0.0f, ow.suspensionLength - restLen);
            ow.compressionVelocity = impl->compVelocity[static_cast<std::size_t>(i)];
            ow.maxCompressionTravel = std::max(0.0f, restLen - ws->mSuspensionMinLength);
            ow.maxExtensionTravel = std::max(0.0f, ws->mSuspensionMaxLength - restLen);
            ow.suspensionImpulse = w->GetSuspensionLambda();
            if (i < 2) frontImpSum += std::max(0.0f, ow.suspensionImpulse);
            else       rearImpSum  += std::max(0.0f, ow.suspensionImpulse);
            ow.longitudinalImpulse = w->GetLongitudinalLambda();
            ow.lateralImpulse = w->GetLateralLambda();
            ow.angularVelocity = w->GetAngularVelocity();
            ow.spinAngleRad = w->GetRotationAngle();
            ow.steerAngleRad = w->GetSteerAngle();
            // v0.39.2: Regularize longitudinal slip ratio at low speed so telemetry matches Horizon's bounded [-2, 2] convention
            // instead of spiking near standstill when wheel contact speed approaches zero.
            if (ow.grounded)
            {
                const Vec3 relVel = fromJolt(impl->body->GetPointVelocity(w->GetContactPosition()) - w->GetContactPointVelocity());
                const float vLong = relVel.dot(fromJolt(w->GetContactLongitudinal()));
                const float vWheel = ow.angularVelocity * ws->mRadius;
                const float denom = std::max({ std::fabs(vLong), std::fabs(vWheel), baseConfig.tire.lowSpeedRegularization });
                ow.longitudinalSlip = std::clamp((vWheel - vLong) / denom, -2.0f, 2.0f);
            }
            else
            {
                ow.longitudinalSlip = 0.0f;
            }
            ow.lateralSlipRad = w->mLateralSlip;
            ow.lateralSlipDeg = toDegrees(w->mLateralSlip);
            ow.tractionSaturation = impl->lastTractionSat[static_cast<std::size_t>(i)];
            ow.effectiveGrip = impl->lastEffectiveGrip[static_cast<std::size_t>(i)];
            ow.surfaceType = impl->lastSurfaceType[static_cast<std::size_t>(i)];
            ow.surfaceFriction = impl->lastSurfaceFriction[static_cast<std::size_t>(i)];
            ow.combinedLongFriction = w->mCombinedLongitudinalFriction;
            ow.combinedLatFriction = w->mCombinedLateralFriction;
            ow.brakeImpulse = w->mBrakeImpulse;
            ow.brakeTorqueNm = impl->lastBrakeTorqueNm[static_cast<std::size_t>(i)];
            ow.absPressure = impl->absPressure[static_cast<std::size_t>(i)];
            ow.absActive = impl->absWheelActive[static_cast<std::size_t>(i)];
            if (ow.grounded)
            {
                ++grounded;
                ow.contactPoint = fromJolt(JPH::Vec3(w->GetContactPosition()));
                ow.contactNormal = fromJolt(w->GetContactNormal());
            }
            const JPH::RMat44 wMat = impl->constraint->GetWheelWorldTransform(i, JPH::Vec3::sAxisX(), JPH::Vec3::sAxisY());
            ow.worldHubPosition = fromJolt(JPH::Vec3(wMat.GetTranslation()));
        }
        t.groundedWheelCount = grounded;
        const float totalImp = frontImpSum + rearImpSum;
        if (totalImp > 1e-4f)
        {
            t.frontLoadShare = frontImpSum / totalImp;
            t.rearLoadShare  = rearImpSum / totalImp;
        }
        else
        {
            t.frontLoadShare = 0.5f;
            t.rearLoadShare  = 0.5f;
        }
        return t;
    }

    Vec3 JoltVehicle::getInterpolatedPosition(float alpha) const noexcept
    {
        if (!initialized || !impl || !impl->body) return prevPosition;
        const Quat q = fromJolt(impl->body->GetRotation());
        const Vec3 cur = fromJolt(impl->body->GetPosition()) - q.toMatrix().transformDirection(baseConfig.chassisColliderOffset);
        return Vec3::lerp(prevPosition, cur, std::clamp(alpha, 0.0f, 1.0f));
    }

    Quat JoltVehicle::getInterpolatedOrientation(float alpha) const noexcept
    {
        if (!initialized || !impl || !impl->body) return prevOrientation;
        return Quat::slerp(prevOrientation, fromJolt(impl->body->GetRotation()), std::clamp(alpha, 0.0f, 1.0f));
    }

    void JoltVehicle::collectDebugLines(std::vector<VehicleDebugLine>& outLines) const
    {
        if (!initialized || !impl || !impl->body || !impl->constraint) return;
        const JoltVehicleTelemetry t = getTelemetry();
        const Mat4 m = t.orientation.toMatrix();
        const Vec3 hc = baseConfig.chassisHalfExtents;
        const Vec3 off = baseConfig.chassisColliderOffset;
        const Vec3 corners[8] = {
            t.position + m.transformDirection(off + Vec3(-hc.x, -hc.y, -hc.z)),
            t.position + m.transformDirection(off + Vec3( hc.x, -hc.y, -hc.z)),
            t.position + m.transformDirection(off + Vec3( hc.x, -hc.y,  hc.z)),
            t.position + m.transformDirection(off + Vec3(-hc.x, -hc.y,  hc.z)),
            t.position + m.transformDirection(off + Vec3(-hc.x,  hc.y, -hc.z)),
            t.position + m.transformDirection(off + Vec3( hc.x,  hc.y, -hc.z)),
            t.position + m.transformDirection(off + Vec3( hc.x,  hc.y,  hc.z)),
            t.position + m.transformDirection(off + Vec3(-hc.x,  hc.y,  hc.z))
        };
        constexpr int edges[12][2] = { {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7} };
        const Vec3 brass(0.77f, 0.61f, 0.31f);
        for (auto& e : edges) outLines.push_back({ corners[e[0]], corners[e[1]], brass });

        const Vec3 com = t.position + m.transformDirection(baseConfig.centerOfMassLocal);
        outLines.push_back({ com - Vec3(0.25f, 0, 0), com + Vec3(0.25f, 0, 0), Vec3(1.0f, 0.35f, 0.25f) });
        outLines.push_back({ com - Vec3(0, 0.25f, 0), com + Vec3(0, 0.25f, 0), Vec3(1.0f, 0.35f, 0.25f) });
        outLines.push_back({ com - Vec3(0, 0, 0.25f), com + Vec3(0, 0, 0.25f), Vec3(1.0f, 0.35f, 0.25f) });

        for (int i = 0; i < 4; ++i)
        {
            const auto& w = t.wheels[i];
            const Vec3 attachW = t.position + m.transformDirection(baseConfig.wheels[i].attachmentLocal);
            outLines.push_back({ attachW, w.worldHubPosition, w.grounded ? Vec3(0.20f, 0.92f, 0.50f) : Vec3(0.95f, 0.25f, 0.25f) });
            if (w.grounded)
            {
                outLines.push_back({ w.contactPoint, w.contactPoint + w.contactNormal * 0.45f, Vec3(0.30f, 0.85f, 1.0f) });
            }
        }
    }
}
