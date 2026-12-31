#include "JoltPhysicsInternal.hpp"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <thread>

namespace horizon::jolt
{
    namespace
    {
        std::mutex gJoltInitMutex;
        int gJoltRefCount = 0;

        void joltTraceImpl(const char*, ...) {}

#ifdef JPH_ENABLE_ASSERTS
        bool joltAssertFailed(const char* inExpression, const char* inMessage, const char* inFile, JPH::uint inLine)
        {
            std::fprintf(stderr, "[Jolt ASSERT] %s:%u (%s): %s\n", inFile, inLine, inExpression, inMessage ? inMessage : "");
            return false; // never hard-break automated tests
        }
#endif
    }

    JoltPhysicsBackend::JoltPhysicsBackend() = default;

    JoltPhysicsBackend::~JoltPhysicsBackend()
    {
        shutdown();
    }

    bool JoltPhysicsBackend::initialize(const JoltBackendConfig& cfg, std::string* outError)
    {
        if (initialized) return true;
        if (cfg.tempAllocatorBytes < 1024u * 1024u)
        {
            if (outError) *outError = "Jolt tempAllocatorBytes must be at least 1 MB.";
            return false;
        }

        {
            std::lock_guard<std::mutex> lock(gJoltInitMutex);
            if (gJoltRefCount == 0)
            {
                JPH::RegisterDefaultAllocator();
                JPH::Trace = joltTraceImpl;
                JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = joltAssertFailed;)
                JPH::Factory::sInstance = new JPH::Factory();
                JPH::RegisterTypes();
            }
            ++gJoltRefCount;
        }

        impl = std::make_unique<Impl>();
        impl->config = cfg;
        impl->tempAllocator = std::make_unique<JPH::TempAllocatorImpl>(static_cast<JPH::uint>(cfg.tempAllocatorBytes));

        const unsigned hw = std::thread::hardware_concurrency();
        const int defaultWorkers = (hw > 2) ? static_cast<int>(std::min(4u, hw - 1u)) : 0;
        const int workers = std::clamp(cfg.maxWorkerThreads, 0, std::max(0, defaultWorkers));
        if (workers > 0)
        {
            impl->jobSystem = std::make_unique<JPH::JobSystemThreadPool>(
                JPH::cMaxPhysicsJobs,
                JPH::cMaxPhysicsBarriers,
                workers
            );
        }
        else
        {
            impl->jobSystem = std::make_unique<JPH::JobSystemSingleThreaded>(JPH::cMaxPhysicsJobs);
        }

        initialized = true;
        return true;
    }

    void JoltPhysicsBackend::shutdown() noexcept
    {
        if (!initialized) return;
        impl.reset();
        {
            std::lock_guard<std::mutex> lock(gJoltInitMutex);
            if (gJoltRefCount > 0) --gJoltRefCount;
            if (gJoltRefCount == 0)
            {
                JPH::UnregisterTypes();
                delete JPH::Factory::sInstance;
                JPH::Factory::sInstance = nullptr;
            }
        }
        initialized = false;
    }

    VehicleTelemetry JoltVehicleTelemetry::toHorizonTelemetry() const noexcept
    {
        VehicleTelemetry out{};
        out.position = position;
        out.orientation = orientation;
        out.linearVelocity = linearVelocity;
        out.angularVelocity = angularVelocity;
        out.speedMs = speedMs;
        out.forwardSpeedMs = forwardSpeedMs;
        out.verticalVelocityMs = verticalVelocityMs;
        out.chassisRollDeg = chassisRollDeg;
        out.chassisPitchDeg = chassisPitchDeg;
        out.frontLoadShare = frontLoadShare;
        out.rearLoadShare = rearLoadShare;
        out.speedKmh = speedKmh;
        out.engineRpm = engineRpm;
        out.engineTorqueNm = engineTorqueNm;
        out.currentGear = currentGear;
        out.throttle = throttle;
        out.brake = brake;
        out.steerAngleDeg = steerAngleDeg;
        out.fixedTimeStep = fixedTimeStep;
        out.simulationTime = simulationTime;
        out.lastStepCpuMs = lastStepCpuMs;
        out.groundedWheelCount = groundedWheelCount;
        out.handbrake = (handbrake > 0.5f);
        out.collisionOccurred = collisionOccurred;
        for (int i = 0; i < 4; ++i)
        {
            auto& dw = out.wheels[i];
            const auto& sw = wheels[i];
            dw.grounded = sw.grounded;
            dw.suspensionLength = sw.suspensionLength;
            dw.compression = sw.compression;
            dw.extension = sw.extension;
            dw.compressionVelocity = sw.compressionVelocity;
            dw.maxCompressionTravel = sw.maxCompressionTravel;
            dw.maxExtensionTravel = sw.maxExtensionTravel;
            dw.suspensionForce = (fixedTimeStep > 1e-5f) ? (sw.suspensionImpulse / fixedTimeStep) : 0.0f;
            dw.normalLoad = dw.suspensionForce;
            dw.longForce = (fixedTimeStep > 1e-5f) ? (sw.longitudinalImpulse / fixedTimeStep) : 0.0f;
            dw.latForce = (fixedTimeStep > 1e-5f) ? (sw.lateralImpulse / fixedTimeStep) : 0.0f;
            dw.slipRatio = sw.longitudinalSlip;
            dw.slipAngleRad = sw.lateralSlipRad;
            dw.slipAngleDeg = sw.lateralSlipDeg;
            dw.tractionSaturation = sw.tractionSaturation;
            dw.effectiveGrip = sw.effectiveGrip;
            dw.surfaceType = sw.surfaceType;
            dw.surfaceFriction = sw.surfaceFriction;
            dw.angularVelocity = sw.angularVelocity;
            dw.spinAngleRad = sw.spinAngleRad;
            dw.steerAngleRad = sw.steerAngleRad;
            dw.brakeTorque = sw.brakeTorqueNm;
            dw.absPressure = sw.absPressure;
            dw.absActive = sw.absActive;
            dw.isLocked = (sw.grounded && std::fabs(sw.longitudinalSlip) > 0.72f && std::fabs(sw.angularVelocity) < 0.8f);
            dw.contactPoint = sw.contactPoint;
            dw.contactNormal = sw.contactNormal;
            dw.worldHubPosition = sw.worldHubPosition;
        }
        return out;
    }
}
