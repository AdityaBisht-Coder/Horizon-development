#include "horizon/Physics/Jolt/JoltPhysicsBackend.hpp"
#include "horizon/Scene/World.hpp"

#include <cmath>

namespace horizon::jolt
{
    JoltRigidBodyHandle JoltPhysicsAdapter::addStaticMeshFromObject(
        JoltPhysicsWorld& joltWorld,
        const World& horizonWorld,
        const GameObject& object,
        SurfaceMaterialType surface)
    {
        const auto mesh = object.getMesh();
        if (!mesh || mesh->getVertexCount() < 3) return JoltRigidBodyHandle{};

        const Mat4 model = horizonWorld.getWorldModelMatrix(object);
        const auto& vd = mesh->getVertexData();
        std::vector<Vec3> worldVerts;
        worldVerts.reserve(vd.size());
        for (const auto& v : vd)
        {
            worldVerts.push_back(model.transformPoint(Vec3(v.px, v.py, v.pz)));
        }
        return joltWorld.addStaticMesh(worldVerts, surface, object.getId());
    }

    std::vector<JoltRigidBodyHandle> JoltPhysicsAdapter::addGuardrailWalls(
        JoltPhysicsWorld& joltWorld,
        const std::vector<VehicleWallSegment>& segments,
        SurfaceMaterialType surface)
    {
        std::vector<JoltRigidBodyHandle> handles;
        handles.reserve(segments.size());
        for (const auto& seg : segments)
        {
            const Vec3 diff = seg.b - seg.a;
            const float lenXZ = std::sqrt(diff.x * diff.x + diff.z * diff.z);
            if (lenXZ < 0.1f) continue;
            const Vec3 mid = (seg.a + seg.b) * 0.5f + Vec3(0.0f, seg.height * 0.5f - 0.1f, 0.0f);
            const float yawDeg = toDegrees(std::atan2(diff.x, diff.z));
            const Quat rot = Quat::fromEulerDeg(Vec3(0.0f, yawDeg, 0.0f));
            const Vec3 he(0.18f, seg.height * 0.55f, lenXZ * 0.52f);
            handles.push_back(joltWorld.addStaticBox(mid, he, rot, surface, 0));
        }
        return handles;
    }

    void JoltPhysicsAdapter::syncVehicleToHierarchy(
        World& horizonWorld,
        GameObject& carRoot,
        const JoltVehicle& vehicle)
    {
        const JoltVehicleTelemetry t = vehicle.getTelemetry();
        carRoot.getTransform().position = t.position;
        carRoot.getTransform().rotation = t.orientation.toEulerDeg();

        if (GameObject* bp = horizonWorld.findObjectByName("BodyPivot"))
        {
            bp->getTransform().position = Vec3(0, 0, 0);
            bp->getTransform().rotation = Vec3(0, 0, 0);
        }

        const auto& cfg = vehicle.getConfig();
        const float yFL = cfg.wheels[0].attachmentLocal.y - t.wheels[0].suspensionLength;
        const float yFR = cfg.wheels[1].attachmentLocal.y - t.wheels[1].suspensionLength;
        const float yRL = cfg.wheels[2].attachmentLocal.y - t.wheels[2].suspensionLength;
        const float yRR = cfg.wheels[3].attachmentLocal.y - t.wheels[3].suspensionLength;

        if (GameObject* sfl = horizonWorld.findObjectByName("SteerPivot_FL"))
        {
            sfl->getTransform().position = Vec3(cfg.wheels[0].attachmentLocal.x, yFL, cfg.wheels[0].attachmentLocal.z);
            sfl->getTransform().rotation = Vec3(0.0f, toDegrees(t.wheels[0].steerAngleRad), 0.0f);
        }
        if (GameObject* sfr = horizonWorld.findObjectByName("SteerPivot_FR"))
        {
            sfr->getTransform().position = Vec3(cfg.wheels[1].attachmentLocal.x, yFR, cfg.wheels[1].attachmentLocal.z);
            sfr->getTransform().rotation = Vec3(0.0f, toDegrees(t.wheels[1].steerAngleRad), 0.0f);
        }
        if (GameObject* wfl = horizonWorld.findObjectByName("Wheel_FL"))
            wfl->getTransform().rotation = Vec3(toDegrees(t.wheels[0].spinAngleRad), 180.0f, 0.0f);
        if (GameObject* wfr = horizonWorld.findObjectByName("Wheel_FR"))
            wfr->getTransform().rotation = Vec3(-toDegrees(t.wheels[1].spinAngleRad), 0.0f, 0.0f);
        if (GameObject* wrl = horizonWorld.findObjectByName("Wheel_RL"))
        {
            wrl->getTransform().position = Vec3(cfg.wheels[2].attachmentLocal.x, yRL, cfg.wheels[2].attachmentLocal.z);
            wrl->getTransform().rotation = Vec3(toDegrees(t.wheels[2].spinAngleRad), 180.0f, 0.0f);
        }
        if (GameObject* wrr = horizonWorld.findObjectByName("Wheel_RR"))
        {
            wrr->getTransform().position = Vec3(cfg.wheels[3].attachmentLocal.x, yRR, cfg.wheels[3].attachmentLocal.z);
            wrr->getTransform().rotation = Vec3(-toDegrees(t.wheels[3].spinAngleRad), 0.0f, 0.0f);
        }
    }
}
