#include "horizon/Core/Math.hpp"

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

    const Vec3 a(1.0f, 2.0f, 3.0f);
    const Vec3 b(4.0f, 5.0f, 6.0f);
    check((a + b) == Vec3(5.0f, 7.0f, 9.0f), "Vec3 addition");
    check((b - a) == Vec3(3.0f, 3.0f, 3.0f), "Vec3 subtraction");
    check(nearlyEqual(a.dot(b), 32.0f), "Vec3 dot product");
    check(Vec3(1.0f, 0.0f, 0.0f).cross(Vec3(0.0f, 1.0f, 0.0f)) == Vec3(0.0f, 0.0f, 1.0f), "Vec3 cross product");
    check(nearlyEqual(Vec3(3.0f, 4.0f, 0.0f).length(), 5.0f), "Vec3 length");
    check(nearlyEqual(Vec3(3.0f, 4.0f, 0.0f).normalized().length(), 1.0f), "Vec3 normalization");

    const Mat4 id = Mat4::identity();
    const Vec3 pt = id.transformPoint(Vec3(2.0f, -3.0f, 5.0f));
    check(nearlyEqual(pt.x, 2.0f) && nearlyEqual(pt.y, -3.0f) && nearlyEqual(pt.z, 5.0f), "Mat4 identity transform");

    const Mat4 trs = Mat4::fromTRS(Vec3(10.0f, 2.0f, -4.0f), Vec3(0.0f, 0.0f, 0.0f), Vec3(2.0f, 2.0f, 2.0f));
    const Vec3 tp = trs.transformPoint(Vec3(1.0f, 1.0f, 1.0f));
    check(nearlyEqual(tp.x, 12.0f) && nearlyEqual(tp.y, 4.0f) && nearlyEqual(tp.z, -2.0f), "Mat4 TRS transform");

    const Mat4 scaled = Mat4::scale(Vec3(2.0f, 4.0f, 1.0f));
    const auto nm = scaled.normalMatrix3x3();
    check(nearlyEqual(nm[0], 0.5f) && nearlyEqual(nm[4], 0.25f) && nearlyEqual(nm[8], 1.0f), "Mat4 normal matrix inverse-transpose");

    const AABB boxA = AABB::fromCenterHalfExtents(Vec3(0.0f, 0.0f, 0.0f), Vec3(1.0f, 1.0f, 1.0f));
    const AABB boxB = AABB::fromCenterHalfExtents(Vec3(1.5f, 0.0f, 0.0f), Vec3(1.0f, 1.0f, 1.0f));
    const AABB boxC = AABB::fromCenterHalfExtents(Vec3(5.0f, 0.0f, 0.0f), Vec3(1.0f, 1.0f, 1.0f));
    check(boxA.intersects(boxB), "AABB overlap detected");
    check(!boxA.intersects(boxC), "AABB separation detected");

    const Ray ray(Vec3(0.0f, 0.0f, 5.0f), Vec3(0.0f, 0.0f, -1.0f));
    float tHit = 0.0f;
    Vec3 hitNormal;
    check(ray.intersectAABB(boxA, tHit, &hitNormal), "Ray hits AABB");
    check(nearlyEqual(tHit, 4.0f) && nearlyEqual(hitNormal.z, 1.0f), "Ray hit distance and normal accurate");

    const Ray missRay(Vec3(10.0f, 10.0f, 5.0f), Vec3(0.0f, 0.0f, -1.0f));
    check(!missRay.intersectAABB(boxA, tHit), "Ray misses distant AABB");

    std::cout << "\nMathTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
