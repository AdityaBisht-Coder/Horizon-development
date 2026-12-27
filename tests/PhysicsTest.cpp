#include "horizon/Physics/PhysicsWorld.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"

#include <iostream>
#include <string>

int main()
{
    using namespace horizon;

    int passed = 0;
    int failed = 0;
    auto check = [&](bool cond, const std::string& label)
    {
        if (cond) { ++passed; std::cout << "[PASS] " << label << '\n'; }
        else { ++failed; std::cerr << "[FAIL] " << label << '\n'; }
    };

    World world;
    PhysicsWorld physics;
    auto cube = Mesh::createCube();

    GameObject& floor = world.createObject("Floor");
    floor.getTransform().position = Vec3(0.0f, -0.5f, 0.0f);
    floor.getTransform().scale = Vec3(10.0f, 1.0f, 10.0f);
    floor.setMesh(cube);
    floor.getPhysics().enabled = true;
    floor.getPhysics().type = BodyType::Static;

    GameObject& box = world.createObject("DynamicBox");
    box.getTransform().position = Vec3(0.0f, 3.0f, 0.0f);
    box.setMesh(cube);
    box.getPhysics().enabled = true;
    box.getPhysics().type = BodyType::Dynamic;
    box.getPhysics().restitution = 0.0f;

    for (int i = 0; i < 120; ++i)
    {
        physics.fixedUpdate(world, 1.0f / 60.0f);
    }

    check(box.getTransform().position.y >= 0.45f && box.getTransform().position.y <= 0.55f,
          "Dynamic box lands on top of static floor without tunneling");
    check(box.getPhysics().isGrounded, "Landed dynamic box reports isGrounded");

    // Trigger overlap check.
    GameObject& coin = world.createObject("Coin");
    coin.getTransform().position = box.getTransform().position;
    coin.setMesh(cube);
    coin.getPhysics().enabled = true;
    coin.getPhysics().type = BodyType::Static;
    coin.getPhysics().isTrigger = true;

    physics.step(world, 1.0f / 60.0f);
    check(physics.hadTriggerOverlap(box.getId(), coin.getId()),
          "Trigger overlap event detected between box and coin");

    // Raycast test.
    RaycastHit hit;
    const Ray downRay(Vec3(0.0f, 10.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f));
    check(physics.raycast(world, downRay, hit, coin.getId()),
          "Raycast hits box from above");
    check(hit.objectId == box.getId(), "Raycast selects closest object");

    // Spatial-hash broadphase candidate reduction test (64 spread bodies).
    {
        World bpWorld;
        PhysicsWorld bp;
        bp.setBroadphaseCellSize(4.0f);
        bp.setProfilingEnabled(true);
        for (int gx = 0; gx < 8; ++gx)
        {
            for (int gz = 0; gz < 8; ++gz)
            {
                GameObject& b = bpWorld.createObject("Body_" + std::to_string(gx * 8 + gz));
                b.getTransform().position = Vec3(static_cast<float>(gx) * 8.0f, 0.0f, static_cast<float>(gz) * 8.0f);
                b.setMesh(cube);
                b.getPhysics().enabled = true;
                b.getPhysics().type = BodyType::Static;
            }
        }
        bp.fixedUpdate(bpWorld, 1.0f / 60.0f);
        const PhysicsStats& st = bp.getLastStats();
        check(st.totalBodies == 64 && st.allPairsBaseline == (64u * 63u) / 2u,
              "PhysicsStats reports body count and all-pairs baseline (2016)");
        check(st.broadphaseCandidatePairs < st.allPairsBaseline / 10u,
              "Spatial-hash broadphase dramatically reduces candidate pairs on spread bodies");
    }

    // Exact shape-specific overlapSphere (Sphere corner vs AABB corner!).
    {
        World ovWorld;
        PhysicsWorld ov;
        GameObject& sph = ovWorld.createObject("BallShape");
        sph.getTransform().position = Vec3(0.0f, 0.0f, 0.0f);
        sph.getPhysics().enabled = true;
        sph.getPhysics().shape = ColliderShape::Sphere;
        sph.getPhysics().radius = 1.0f;

        // Query centered at diagonal corner (1.1, 1.1, 0): inside AABB corner distance,
        // wait: distance to sphere center = sqrt(1.21+1.21) = 1.5556 > 1.0 + 0.35 = 1.35!
        // With old AABB approximation, distance to AABB [1,1,0] would be sqrt(0.01+0.01)=0.14 <= 0.35!
        const auto missCorner = ov.overlapSphere(ovWorld, Vec3(1.1f, 1.1f, 0.0f), 0.35f);
        check(missCorner.empty(), "overlapSphere uses true sphere distance (no false AABB corner hit)");

        const auto hitSide = ov.overlapSphere(ovWorld, Vec3(1.2f, 0.0f, 0.0f), 0.3f);
        check(hitSide.size() == 1 && hitSide[0] == sph.getId(), "overlapSphere hits true sphere surface");

        // Capsule shape + exact Capsule raycast.
        GameObject& cap = ovWorld.createObject("CapShape");
        cap.getTransform().position = Vec3(5.0f, 1.0f, 0.0f);
        cap.getPhysics().enabled = true;
        cap.getPhysics().shape = ColliderShape::Capsule;
        cap.getPhysics().radius = 0.5f;
        cap.getPhysics().height = 2.0f; // shaft y in [0.5, 1.5], caps centered at 0.5 and 1.5, total y in [0, 2]

        RaycastHit capHit;
        const Ray sideRay(Vec3(0.0f, 1.0f, 0.0f), Vec3(1.0f, 0.0f, 0.0f));
        check(ov.raycast(ovWorld, sideRay, capHit, sph.getId()) && capHit.objectId == cap.getId() &&
              capHit.distance >= 4.45f && capHit.distance <= 4.55f,
              "Raycast hits Capsule cylinder shaft accurately (d ~ 4.5)");

        RaycastHit topHit;
        const Ray topRay(Vec3(5.0f, 5.0f, 0.0f), Vec3(0.0f, -1.0f, 0.0f));
        check(ov.raycast(ovWorld, topRay, topHit) && topHit.objectId == cap.getId() &&
              topHit.distance >= 2.95f && topHit.distance <= 3.05f,
              "Raycast hits Capsule top hemisphere cap accurately (d ~ 3.0)");

        // Corner beside hemisphere cap should MISS (whereas AABB would falsely hit!).
        RaycastHit cornerMiss;
        const Ray missCapRay(Vec3(5.48f, 5.0f, 0.48f), Vec3(0.0f, -1.0f, 0.0f));
        check(!ov.raycast(ovWorld, missCapRay, cornerMiss),
              "Raycast misses Capsule rounded corner (no false AABB hit)");
    }

    std::cout << "\nPhysicsTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
