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

    std::cout << "\nPhysicsTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
