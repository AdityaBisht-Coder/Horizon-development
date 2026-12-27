#include "horizon/Assets/AssetManager.hpp"
#include "horizon/Assets/ObjLoader.hpp"
#include "horizon/Scene/Mesh.hpp"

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

    AssetManager assets;
    auto cube1 = assets.getOrCreatePrimitive(MeshType::Cube);
    auto cube2 = assets.getOrCreatePrimitive(MeshType::Cube);
    check(cube1 != nullptr && cube1 == cube2, "Primitive cube is cached and reused");
    check(cube1->getVertexCount() == 36 && cube1->getTriangleCount() == 12, "Cube has 36 verts / 12 tris");

    auto plane = assets.getOrCreatePrimitive(MeshType::Plane);
    auto sphere = assets.getOrCreatePrimitive(MeshType::Sphere);
    auto cylinder = assets.getOrCreatePrimitive(MeshType::Cylinder);
    auto pyramid = assets.getOrCreatePrimitive(MeshType::Pyramid);
    check(plane && plane->getVertexCount() == 6, "Plane primitive created");
    check(sphere && sphere->getVertexCount() > 100, "Sphere primitive created");
    check(cylinder && cylinder->getVertexCount() > 100, "Cylinder primitive created");
    check(pyramid && pyramid->getVertexCount() == 18, "Pyramid primitive created");
    check(assets.getLoadedMeshCount() == 5, "All 5 primitives tracked in cache");

    const std::string validObj =
        "# Simple quad OBJ\n"
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n"
        "vt 0 0\n"
        "vt 1 0\n"
        "vt 1 1\n"
        "vt 0 1\n"
        "vn 0 0 1\n"
        "f 1/1/1 2/2/1 3/3/1 4/4/1\n";

    std::string err;
    auto loadedObj = ObjLoader::loadFromString(validObj, "quad.obj", &err);
    check(loadedObj != nullptr, "OBJ loader parses quad with UVs and normals");
    check(loadedObj && loadedObj->getVertexCount() == 6, "OBJ quad fan-triangulated into 2 triangles (6 verts)");
    check(loadedObj && loadedObj->getType() == MeshType::CustomObj, "OBJ mesh type is CustomObj");

    auto invalidObj = ObjLoader::loadFromString("v 0 0 0\nf 1 2 99\n", "bad.obj", &err);
    check(invalidObj == nullptr && !err.empty(), "OBJ loader rejects out-of-range face indices");

    auto emptyObj = ObjLoader::loadFromString("# empty\n", "empty.obj", &err);
    check(emptyObj == nullptr && !err.empty(), "OBJ loader rejects OBJ with no faces");

    const std::size_t unloaded = assets.unloadUnused();
    check(unloaded == 0, "Referenced primitives stay loaded");
    cube1.reset();
    cube2.reset();
    plane.reset();
    sphere.reset();
    cylinder.reset();
    pyramid.reset();
    check(assets.unloadUnused() == 5, "Unreferenced cached meshes are freed");

    std::cout << "\nAssetsTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
