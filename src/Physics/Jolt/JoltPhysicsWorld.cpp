#include "JoltPhysicsInternal.hpp"

#include <chrono>

namespace horizon::jolt
{
    JoltPhysicsWorld::JoltPhysicsWorld(JoltPhysicsBackend& backendRef)
        : backend(backendRef)
    {
    }

    JoltPhysicsWorld::~JoltPhysicsWorld()
    {
        shutdown();
    }

    bool JoltPhysicsWorld::initialize(std::string* outError)
    {
        if (initialized) return true;
        if (!backend.isInitialized() || !backend.getImpl())
        {
            if (outError) *outError = "JoltPhysicsBackend must be initialized before JoltPhysicsWorld.";
            return false;
        }
        const auto& cfg = backend.getImpl()->config;
        impl = std::make_unique<Impl>();
        impl->physicsSystem.Init(
            cfg.maxBodies,
            cfg.numBodyMutexes,
            cfg.maxBodyPairs,
            cfg.maxContactConstraints,
            impl->bpLayerInterface,
            impl->objVsBpFilter,
            impl->objPairFilter
        );
        impl->physicsSystem.SetGravity(JPH::Vec3(0.0f, -9.81f, 0.0f));
        impl->physicsSystem.SetContactListener(&impl->contactTracker);

        JPH::PhysicsSettings ps = impl->physicsSystem.GetPhysicsSettings();
        ps.mNumVelocitySteps = 10;
        ps.mNumPositionSteps = 2;
        impl->physicsSystem.SetPhysicsSettings(ps);

        initialized = true;
        return true;
    }

    void JoltPhysicsWorld::shutdown() noexcept
    {
        if (!initialized) return;
        vehicles.clear();
        impl.reset();
        initialized = false;
    }

    void JoltPhysicsWorld::setGravity(const Vec3& g) noexcept
    {
        if (impl) impl->physicsSystem.SetGravity(toJolt(g));
    }

    Vec3 JoltPhysicsWorld::getGravity() const noexcept
    {
        return impl ? fromJolt(impl->physicsSystem.GetGravity()) : Vec3(0.0f, -9.81f, 0.0f);
    }

    void JoltPhysicsWorld::setFixedTimeStep(float dt) noexcept
    {
        if (std::isfinite(dt) && dt >= 1.0f / 480.0f && dt <= 1.0f / 30.0f) fixedDt = dt;
    }

    void JoltPhysicsWorld::setMaxSubSteps(int maxSteps) noexcept
    {
        maxSubSteps = std::clamp(maxSteps, 1, 16);
    }

    void JoltPhysicsWorld::optimizeBroadPhase()
    {
        if (impl) impl->physicsSystem.OptimizeBroadPhase();
    }

    JoltRigidBodyHandle JoltPhysicsWorld::addStaticBox(
        const Vec3& center, const Vec3& halfExtents, const Quat& rot,
        SurfaceMaterialType surface, std::uint64_t entityId)
    {
        JoltRigidBodyHandle h{};
        if (!impl) return h;
        JPH::BoxShapeSettings shapeSettings(toJolt(Vec3(
            std::max(0.02f, halfExtents.x),
            std::max(0.02f, halfExtents.y),
            std::max(0.02f, halfExtents.z))));
        auto shapeRes = shapeSettings.Create();
        if (shapeRes.HasError()) return h;

        JPH::BodyCreationSettings bcs(shapeRes.Get(), toJolt(center), toJolt(rot), JPH::EMotionType::Static, kLayerNonMoving);
        bcs.mFriction = surfaceMaterialFriction(surface);
        bcs.mRestitution = 0.05f;
        bcs.mUserData = entityId;
        JPH::BodyInterface& bi = impl->physicsSystem.GetBodyInterface();
        JPH::Body* b = bi.CreateBody(bcs);
        if (!b) return h;
        bi.AddBody(b->GetID(), JPH::EActivation::DontActivate);
        h.rawId = b->GetID().GetIndexAndSequenceNumber();
        h.horizonEntityId = entityId;
        impl->bodySurfaces[h.rawId] = surface;
        return h;
    }

    JoltRigidBodyHandle JoltPhysicsWorld::addDynamicBox(
        const Vec3& center, const Vec3& halfExtents, float mass,
        const Quat& rot, float friction, float restitution, std::uint64_t entityId)
    {
        JoltRigidBodyHandle h{};
        if (!impl) return h;
        JPH::BoxShapeSettings shapeSettings(toJolt(Vec3(
            std::max(0.02f, halfExtents.x),
            std::max(0.02f, halfExtents.y),
            std::max(0.02f, halfExtents.z))));
        auto shapeRes = shapeSettings.Create();
        if (shapeRes.HasError()) return h;

        JPH::BodyCreationSettings bcs(shapeRes.Get(), toJolt(center), toJolt(rot), JPH::EMotionType::Dynamic, kLayerMoving);
        bcs.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        bcs.mMassPropertiesOverride.mMass = std::max(0.1f, mass);
        bcs.mFriction = friction;
        bcs.mRestitution = restitution;
        bcs.mUserData = entityId;
        JPH::BodyInterface& bi = impl->physicsSystem.GetBodyInterface();
        JPH::Body* b = bi.CreateBody(bcs);
        if (!b) return h;
        bi.AddBody(b->GetID(), JPH::EActivation::Activate);
        h.rawId = b->GetID().GetIndexAndSequenceNumber();
        h.horizonEntityId = entityId;
        return h;
    }

    JoltRigidBodyHandle JoltPhysicsWorld::addDynamicSphere(
        const Vec3& center, float radius, float mass, float friction, float restitution, std::uint64_t entityId)
    {
        JoltRigidBodyHandle h{};
        if (!impl) return h;
        JPH::SphereShapeSettings shapeSettings(std::max(0.02f, radius));
        auto shapeRes = shapeSettings.Create();
        if (shapeRes.HasError()) return h;

        JPH::BodyCreationSettings bcs(shapeRes.Get(), toJolt(center), JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic, kLayerMoving);
        bcs.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        bcs.mMassPropertiesOverride.mMass = std::max(0.1f, mass);
        bcs.mFriction = friction;
        bcs.mRestitution = restitution;
        bcs.mUserData = entityId;
        JPH::BodyInterface& bi = impl->physicsSystem.GetBodyInterface();
        JPH::Body* b = bi.CreateBody(bcs);
        if (!b) return h;
        bi.AddBody(b->GetID(), JPH::EActivation::Activate);
        h.rawId = b->GetID().GetIndexAndSequenceNumber();
        h.horizonEntityId = entityId;
        return h;
    }

    JoltRigidBodyHandle JoltPhysicsWorld::addStaticMesh(
        const std::vector<Vec3>& triangleVerts, SurfaceMaterialType surface, std::uint64_t entityId)
    {
        JoltRigidBodyHandle h{};
        if (!impl || triangleVerts.size() < 3) return h;

        JPH::TriangleList tris;
        tris.reserve(triangleVerts.size() / 3);
        for (std::size_t i = 0; i + 2 < triangleVerts.size(); i += 3)
        {
            const Vec3& a = triangleVerts[i];
            const Vec3& b = triangleVerts[i + 1];
            const Vec3& c = triangleVerts[i + 2];
            const Vec3 cross = (b - a).cross(c - a);
            if (cross.lengthSquared() < 1e-10f) continue; // skip degenerate tris
            tris.push_back(JPH::Triangle(
                JPH::Float3(a.x, a.y, a.z),
                JPH::Float3(b.x, b.y, b.z),
                JPH::Float3(c.x, c.y, c.z)));
        }
        if (tris.empty()) return h;

        JPH::MeshShapeSettings meshSettings(tris);
        meshSettings.mActiveEdgeCosThresholdAngle = 0.996195f; // ~5 deg — reduces ghost collisions over road seams!
        auto shapeRes = meshSettings.Create();
        if (shapeRes.HasError()) return h;

        JPH::BodyCreationSettings bcs(shapeRes.Get(), JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, kLayerNonMoving);
        bcs.mFriction = surfaceMaterialFriction(surface);
        bcs.mRestitution = 0.02f;
        bcs.mUserData = entityId;
        JPH::BodyInterface& bi = impl->physicsSystem.GetBodyInterface();
        JPH::Body* b = bi.CreateBody(bcs);
        if (!b) return h;
        bi.AddBody(b->GetID(), JPH::EActivation::DontActivate);
        h.rawId = b->GetID().GetIndexAndSequenceNumber();
        h.horizonEntityId = entityId;
        impl->bodySurfaces[h.rawId] = surface;
        return h;
    }

    bool JoltPhysicsWorld::removeBody(JoltRigidBodyHandle& handle)
    {
        if (!impl || !handle.isValid()) return false;
        const JPH::BodyID bid(handle.rawId);
        JPH::BodyInterface& bi = impl->physicsSystem.GetBodyInterface();
        bi.RemoveBody(bid);
        bi.DestroyBody(bid);
        impl->bodySurfaces.erase(handle.rawId);
        handle = JoltRigidBodyHandle{};
        return true;
    }

    Vec3 JoltPhysicsWorld::getBodyPosition(const JoltRigidBodyHandle& handle) const
    {
        if (!impl || !handle.isValid()) return Vec3(0, 0, 0);
        return fromJolt(impl->physicsSystem.GetBodyInterface().GetPosition(JPH::BodyID(handle.rawId)));
    }

    Quat JoltPhysicsWorld::getBodyOrientation(const JoltRigidBodyHandle& handle) const
    {
        if (!impl || !handle.isValid()) return Quat{};
        return fromJolt(impl->physicsSystem.GetBodyInterface().GetRotation(JPH::BodyID(handle.rawId)));
    }

    Vec3 JoltPhysicsWorld::getBodyLinearVelocity(const JoltRigidBodyHandle& handle) const
    {
        if (!impl || !handle.isValid()) return Vec3(0, 0, 0);
        return fromJolt(impl->physicsSystem.GetBodyInterface().GetLinearVelocity(JPH::BodyID(handle.rawId)));
    }

    Vec3 JoltPhysicsWorld::getBodyAngularVelocity(const JoltRigidBodyHandle& handle) const
    {
        if (!impl || !handle.isValid()) return Vec3(0, 0, 0);
        return fromJolt(impl->physicsSystem.GetBodyInterface().GetAngularVelocity(JPH::BodyID(handle.rawId)));
    }

    void JoltPhysicsWorld::setBodyPositionAndRotation(const JoltRigidBodyHandle& handle, const Vec3& pos, const Quat& rot)
    {
        if (!impl || !handle.isValid()) return;
        impl->physicsSystem.GetBodyInterface().SetPositionAndRotation(JPH::BodyID(handle.rawId), toJolt(pos), toJolt(rot), JPH::EActivation::Activate);
    }

    void JoltPhysicsWorld::setBodyLinearVelocity(const JoltRigidBodyHandle& handle, const Vec3& vel)
    {
        if (!impl || !handle.isValid()) return;
        impl->physicsSystem.GetBodyInterface().SetLinearVelocity(JPH::BodyID(handle.rawId), toJolt(vel));
    }

    void JoltPhysicsWorld::setBodySurfaceMaterial(std::uint32_t bodyIdRaw, SurfaceMaterialType surface)
    {
        if (impl && bodyIdRaw != 0xFFFFFFFFu) impl->bodySurfaces[bodyIdRaw] = surface;
    }

    SurfaceMaterialType JoltPhysicsWorld::getBodySurfaceMaterial(std::uint32_t bodyIdRaw) const noexcept
    {
        if (!impl) return SurfaceMaterialType::DryAsphalt;
        const auto it = impl->bodySurfaces.find(bodyIdRaw);
        return (it != impl->bodySurfaces.end()) ? it->second : SurfaceMaterialType::DryAsphalt;
    }

    bool JoltPhysicsWorld::raycast(
        const Vec3& origin, const Vec3& direction, float maxDist,
        JoltRaycastResult& outResult, std::uint32_t ignoreBodyRaw) const
    {
        outResult = JoltRaycastResult{};
        if (!impl || maxDist <= 0.0f) return false;
        const Vec3 dir = direction.normalized();
        if (dir.lengthSquared() < 1e-6f) return false;

        JPH::RRayCast ray(toJolt(origin), toJolt(dir * maxDist));
        JPH::RayCastResult hit;
        JPH::IgnoreSingleBodyFilter bodyFilter(
            ignoreBodyRaw != 0xFFFFFFFFu ? JPH::BodyID(ignoreBodyRaw) : JPH::BodyID());
        const bool ok = impl->physicsSystem.GetNarrowPhaseQuery().CastRay(ray, hit, {}, {}, bodyFilter);
        if (!ok) return false;

        outResult.hit = true;
        outResult.bodyIdRaw = hit.mBodyID.GetIndexAndSequenceNumber();
        outResult.distance = hit.mFraction * maxDist;
        outResult.point = origin + dir * outResult.distance;

        JPH::BodyLockRead lock(impl->physicsSystem.GetBodyLockInterface(), hit.mBodyID);
        if (lock.Succeeded())
        {
            const JPH::Body& b = lock.GetBody();
            outResult.normal = fromJolt(b.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, toJolt(outResult.point)));
            outResult.friction = b.GetFriction();
        }
        return true;
    }

    int JoltPhysicsWorld::update(float frameDt)
    {
        if (!impl || frameDt <= 0.0f) return 0;
        const float clamped = std::min(frameDt, fixedDt * static_cast<float>(maxSubSteps));
        accumulator += clamped;
        int steps = 0;
        while (accumulator >= fixedDt && steps < maxSubSteps)
        {
            stepFixed(fixedDt);
            accumulator -= fixedDt;
            ++steps;
        }
        return steps;
    }

    void JoltPhysicsWorld::stepFixed(float dt)
    {
        if (!impl || !backend.getImpl() || dt <= 0.0f) return;
        const auto t0 = std::chrono::steady_clock::now();
        impl->contactTracker.clearStepFlags();

        for (auto& v : vehicles)
            if (v && v->isValid()) v->preStep(dt);

        // 1 collision step per fixed 120 Hz tick (recommended by Jolt docs for <= 1/60s steps).
        impl->physicsSystem.Update(
            dt,
            1,
            backend.getImpl()->tempAllocator.get(),
            backend.getImpl()->jobSystem.get());

        for (auto& v : vehicles)
            if (v && v->isValid()) v->postStep(dt);

        impl->totalSimTime += static_cast<double>(dt);
        ++impl->totalSubSteps;
        impl->lastStepCpuMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - t0).count();
    }

    JoltVehicle* JoltPhysicsWorld::createVehicle(
        const VehicleConfig& cfg, const JoltVehicleExtraConfig& extra,
        std::uint64_t entityId, std::string* outError)
    {
        auto v = std::make_unique<JoltVehicle>(*this, cfg, extra, entityId);
        if (!v->initialize(outError)) return nullptr;
        JoltVehicle* raw = v.get();
        vehicles.push_back(std::move(v));
        return raw;
    }

    bool JoltPhysicsWorld::destroyVehicle(JoltVehicle* vehicle)
    {
        for (auto it = vehicles.begin(); it != vehicles.end(); ++it)
        {
            if (it->get() == vehicle)
            {
                vehicles.erase(it);
                return true;
            }
        }
        return false;
    }

    void JoltPhysicsWorld::collectDebugLines(std::vector<VehicleDebugLine>& outLines, bool drawShapes, bool drawConstraints) const
    {
        if (!impl) return;
#ifdef JPH_DEBUG_RENDERER
        impl->debugRenderer.begin(outLines);
        if (drawShapes)
        {
            JPH::BodyManager::DrawSettings ds;
            ds.mDrawShape = true;
            ds.mDrawShapeWireframe = true;
            ds.mDrawBoundingBox = false;
            ds.mDrawCenterOfMassTransform = true;
            impl->physicsSystem.DrawBodies(ds, &impl->debugRenderer);
        }
        if (drawConstraints)
        {
            impl->physicsSystem.DrawConstraints(&impl->debugRenderer);
        }
        impl->debugRenderer.end();
#else
        (void)drawShapes;
        (void)drawConstraints;
#endif
        for (const auto& v : vehicles)
            if (v && v->isValid()) v->collectDebugLines(outLines);
    }

    JoltWorldStats JoltPhysicsWorld::getStats() const noexcept
    {
        JoltWorldStats s{};
        if (!impl) return s;
        s.totalBodies = impl->physicsSystem.GetNumBodies();
        s.activeBodies = impl->physicsSystem.GetNumActiveBodies(JPH::EBodyType::RigidBody);
        s.activeVehicles = static_cast<std::uint32_t>(vehicles.size());
        s.lastStepCpuMs = impl->lastStepCpuMs;
        s.totalSimTime = impl->totalSimTime;
        s.totalSubSteps = impl->totalSubSteps;
        if (backend.getImpl() && backend.getImpl()->tempAllocator)
            s.tempAllocatorUsedBytes = backend.getImpl()->tempAllocator->GetSize();
        return s;
    }
}
