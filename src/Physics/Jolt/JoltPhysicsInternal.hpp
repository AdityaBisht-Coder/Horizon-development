#pragma once

#include "horizon/Physics/Jolt/JoltPhysicsBackend.hpp"

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#ifdef JPH_DEBUG_RENDERER
#include <Jolt/Renderer/DebugRendererSimple.h>
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace horizon::jolt
{
    inline JPH::Vec3 toJolt(const Vec3& v) noexcept { return JPH::Vec3(v.x, v.y, v.z); }
    inline Vec3 fromJolt(const JPH::Vec3& v) noexcept { return Vec3(v.GetX(), v.GetY(), v.GetZ()); }
    inline JPH::Quat toJolt(const Quat& q) noexcept
    {
        const Quat n = q.normalized();
        return JPH::Quat(n.x, n.y, n.z, n.w);
    }
    inline Quat fromJolt(const JPH::Quat& q) noexcept { return Quat{ q.GetX(), q.GetY(), q.GetZ(), q.GetW() }.normalized(); }

    namespace BroadPhaseLayers
    {
        static constexpr JPH::BroadPhaseLayer kNonMoving(0);
        static constexpr JPH::BroadPhaseLayer kMoving(1);
        static constexpr JPH::uint kNumLayers = 2;
    }

    class HorizonBPLayerInterface final : public JPH::BroadPhaseLayerInterface
    {
    public:
        HorizonBPLayerInterface() noexcept
        {
            objectToBP[kLayerNonMoving] = BroadPhaseLayers::kNonMoving;
            objectToBP[kLayerMoving] = BroadPhaseLayers::kMoving;
        }
        JPH::uint GetNumBroadPhaseLayers() const override { return BroadPhaseLayers::kNumLayers; }
        JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
        {
            return (layer == kLayerNonMoving) ? objectToBP[0] : objectToBP[1];
        }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
        const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override
        {
            return (layer == BroadPhaseLayers::kNonMoving) ? "NON_MOVING" : "MOVING";
        }
#endif
    private:
        JPH::BroadPhaseLayer objectToBP[2]{};
    };

    class HorizonObjectVsBPLayerFilter final : public JPH::ObjectVsBroadPhaseLayerFilter
    {
    public:
        bool ShouldCollide(JPH::ObjectLayer obj, JPH::BroadPhaseLayer bp) const override
        {
            if (obj == kLayerNonMoving) return bp == BroadPhaseLayers::kMoving;
            return true;
        }
    };

    class HorizonObjectLayerPairFilter final : public JPH::ObjectLayerPairFilter
    {
    public:
        bool ShouldCollide(JPH::ObjectLayer a, JPH::ObjectLayer b) const override
        {
            if (a == kLayerNonMoving) return b == kLayerMoving;
            return true;
        }
    };

    class HorizonContactTracker final : public JPH::ContactListener
    {
    public:
        void clearStepFlags() noexcept { hadDynamicContact.store(false, std::memory_order_relaxed); }
        bool hadContact() const noexcept { return hadDynamicContact.load(std::memory_order_relaxed); }
        void OnContactAdded(const JPH::Body& b1, const JPH::Body& b2, const JPH::ContactManifold&, JPH::ContactSettings&) override
        {
            if (b1.IsDynamic() || b2.IsDynamic())
                hadDynamicContact.store(true, std::memory_order_relaxed);
        }
    private:
        std::atomic<bool> hadDynamicContact{ false };
    };

#ifdef JPH_DEBUG_RENDERER
    class HorizonJoltDebugRenderer final : public JPH::DebugRendererSimple
    {
    public:
        void begin(std::vector<VehicleDebugLine>& dst) noexcept { lines = &dst; }
        void end() noexcept { lines = nullptr; }

        void DrawLine(JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor) override
        {
            if (!lines) return;
            lines->push_back(VehicleDebugLine{
                Vec3(static_cast<float>(inFrom.GetX()), static_cast<float>(inFrom.GetY()), static_cast<float>(inFrom.GetZ())),
                Vec3(static_cast<float>(inTo.GetX()), static_cast<float>(inTo.GetY()), static_cast<float>(inTo.GetZ())),
                Vec3(inColor.r / 255.0f, inColor.g / 255.0f, inColor.b / 255.0f)
            });
        }

        void DrawText3D(JPH::RVec3Arg, const std::string_view&, JPH::ColorArg, float) override {}

    private:
        std::vector<VehicleDebugLine>* lines = nullptr;
    };
#endif

    struct JoltPhysicsBackend::Impl
    {
        JoltBackendConfig config{};
        std::unique_ptr<JPH::TempAllocatorImpl> tempAllocator;
        std::unique_ptr<JPH::JobSystem> jobSystem;
    };

    struct JoltPhysicsWorld::Impl
    {
        HorizonBPLayerInterface bpLayerInterface;
        HorizonObjectVsBPLayerFilter objVsBpFilter;
        HorizonObjectLayerPairFilter objPairFilter;
        HorizonContactTracker contactTracker;
        JPH::PhysicsSystem physicsSystem;
#ifdef JPH_DEBUG_RENDERER
        mutable HorizonJoltDebugRenderer debugRenderer;
#endif
        double totalSimTime = 0.0;
        double lastStepCpuMs = 0.0;
        std::uint64_t totalSubSteps = 0;
        std::unordered_map<std::uint32_t, SurfaceMaterialType> bodySurfaces;
    };
}
