#include "horizon/Editor/ViewportInteraction.hpp"

#include "horizon/Scene/Mesh.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace horizon
{
    namespace
    {
        float distPointToSegmentSq(float px, float py, float ax, float ay, float bx, float by) noexcept
        {
            const float abx = bx - ax;
            const float aby = by - ay;
            const float lenSq = abx * abx + aby * aby;
            if (lenSq <= 1e-5f)
            {
                const float dx = px - ax;
                const float dy = py - ay;
                return dx * dx + dy * dy;
            }
            const float t = std::clamp(((px - ax) * abx + (py - ay) * aby) / lenSq, 0.0f, 1.0f);
            const float cx = ax + abx * t;
            const float cy = ay + aby * t;
            const float dx = px - cx;
            const float dy = py - cy;
            return dx * dx + dy * dy;
        }

        // Transforms a local AABB by an arbitrary affine Mat4 into a tight world AABB.
        AABB transformAABB(const AABB& local, const Mat4& model) noexcept
        {
            const Vec3 corners[8] = {
                Vec3(local.min.x, local.min.y, local.min.z),
                Vec3(local.max.x, local.min.y, local.min.z),
                Vec3(local.min.x, local.max.y, local.min.z),
                Vec3(local.max.x, local.max.y, local.min.z),
                Vec3(local.min.x, local.min.y, local.max.z),
                Vec3(local.max.x, local.min.y, local.max.z),
                Vec3(local.min.x, local.max.y, local.max.z),
                Vec3(local.max.x, local.max.y, local.max.z)
            };
            Vec3 wmin = model.transformPoint(corners[0]);
            Vec3 wmax = wmin;
            for (int i = 1; i < 8; ++i)
            {
                const Vec3 p = model.transformPoint(corners[i]);
                wmin = Vec3::min(wmin, p);
                wmax = Vec3::max(wmax, p);
            }
            return AABB(wmin, wmax);
        }

        // Möller–Trumbore ray-triangle intersection (double-sided for reliable editor picking).
        bool intersectRayTriangle(
            const Ray& ray,
            const Vec3& v0,
            const Vec3& v1,
            const Vec3& v2,
            float& outT
        ) noexcept
        {
            constexpr float kEps = 1e-6f;
            const Vec3 e1 = v1 - v0;
            const Vec3 e2 = v2 - v0;
            const Vec3 pvec = ray.direction.cross(e2);
            const float det = e1.dot(pvec);
            if (std::fabs(det) < kEps) return false;

            const float invDet = 1.0f / det;
            const Vec3 tvec = ray.origin - v0;
            const float u = tvec.dot(pvec) * invDet;
            if (u < 0.0f || u > 1.0f) return false;

            const Vec3 qvec = tvec.cross(e1);
            const float v = ray.direction.dot(qvec) * invDet;
            if (v < 0.0f || u + v > 1.0f) return false;

            const float t = e2.dot(qvec) * invDet;
            if (t <= kEps) return false;
            outT = t;
            return true;
        }

        bool intersectRaySphereSimple(const Ray& ray, const Vec3& center, float radius, float& outT) noexcept
        {
            const Vec3 oc = ray.origin - center;
            const float b = oc.dot(ray.direction);
            const float c = oc.dot(oc) - radius * radius;
            const float disc = b * b - c;
            if (disc < 0.0f) return false;
            const float sq = std::sqrt(disc);
            float t = -b - sq;
            if (t < 1e-4f) t = -b + sq;
            if (t < 1e-4f) return false;
            outT = t;
            return true;
        }

        // Builds two orthonormal tangent vectors perpendicular to unit normal axis.
        void buildRingBasis(const Vec3& axis, Vec3& outU, Vec3& outV) noexcept
        {
            const Vec3 ref = (std::fabs(axis.y) < 0.9f) ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
            outU = axis.cross(ref).normalized();
            outV = axis.cross(outU).normalized();
        }
    }

    bool ViewportInteraction::invertMat4(const Mat4& m, Mat4& outInverse) noexcept
    {
        // Augmented 4x8 matrix [M | I] in row-major order.
        double aug[4][8]{};
        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 4; ++c)
            {
                aug[r][c] = static_cast<double>(m[static_cast<std::size_t>(c * 4 + r)]);
                aug[r][4 + c] = (r == c) ? 1.0 : 0.0;
            }
        }

        for (int col = 0; col < 4; ++col)
        {
            int pivotRow = col;
            double maxAbs = std::fabs(aug[col][col]);
            for (int r = col + 1; r < 4; ++r)
            {
                const double a = std::fabs(aug[r][col]);
                if (a > maxAbs) { maxAbs = a; pivotRow = r; }
            }
            if (maxAbs < 1e-12) return false;

            if (pivotRow != col)
            {
                for (int k = 0; k < 8; ++k) std::swap(aug[col][k], aug[pivotRow][k]);
            }

            const double diag = aug[col][col];
            for (int k = 0; k < 8; ++k) aug[col][k] /= diag;

            for (int r = 0; r < 4; ++r)
            {
                if (r == col) continue;
                const double factor = aug[r][col];
                for (int k = 0; k < 8; ++k) aug[r][k] -= factor * aug[col][k];
            }
        }

        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 4; ++c)
            {
                outInverse[static_cast<std::size_t>(c * 4 + r)] = static_cast<float>(aug[r][4 + c]);
            }
        }
        return true;
    }

    bool ViewportInteraction::screenPointToRay(
        float mouseX,
        float mouseY,
        const ViewportRect& vp,
        const Mat4& viewProj,
        Ray& outRay
    ) noexcept
    {
        if (vp.width <= 1.0f || vp.height <= 1.0f) return false;
        Mat4 invVP{};
        if (!invertMat4(viewProj, invVP)) return false;

        const float ndcX = ((mouseX - vp.x) / vp.width) * 2.0f - 1.0f;
        const float ndcY = 1.0f - ((mouseY - vp.y) / vp.height) * 2.0f;

        auto unproject = [&](float nx, float ny, float nz, Vec3& outPt) noexcept -> bool {
            const float x = invVP[0] * nx + invVP[4] * ny + invVP[8] * nz + invVP[12];
            const float y = invVP[1] * nx + invVP[5] * ny + invVP[9] * nz + invVP[13];
            const float z = invVP[2] * nx + invVP[6] * ny + invVP[10] * nz + invVP[14];
            const float w = invVP[3] * nx + invVP[7] * ny + invVP[11] * nz + invVP[15];
            if (std::fabs(w) <= 1e-6f) return false;
            outPt = Vec3(x / w, y / w, z / w);
            return outPt.isFinite();
        };

        Vec3 nearPt, farPt;
        if (!unproject(ndcX, ndcY, -1.0f, nearPt) || !unproject(ndcX, ndcY, 1.0f, farPt))
        {
            return false;
        }
        const Vec3 dir = (farPt - nearPt).normalized();
        if (dir.lengthSquared() <= 1e-6f) return false;
        outRay = Ray(nearPt, dir);
        return true;
    }

    bool ViewportInteraction::projectWorldToScreen(
        const Vec3& worldPt,
        const Mat4& viewProj,
        const ViewportRect& vp,
        ScreenPoint& outScreen
    ) noexcept
    {
        if (vp.width <= 1.0f || vp.height <= 1.0f) return false;
        const float x = viewProj[0] * worldPt.x + viewProj[4] * worldPt.y + viewProj[8] * worldPt.z + viewProj[12];
        const float y = viewProj[1] * worldPt.x + viewProj[5] * worldPt.y + viewProj[9] * worldPt.z + viewProj[13];
        const float w = viewProj[3] * worldPt.x + viewProj[7] * worldPt.y + viewProj[11] * worldPt.z + viewProj[15];
        if (w <= 0.001f) return false;
        const float ndcX = x / w;
        const float ndcY = y / w;
        outScreen.x = vp.x + (ndcX * 0.5f + 0.5f) * vp.width;
        outScreen.y = vp.y + (1.0f - (ndcY * 0.5f + 0.5f)) * vp.height;
        return true;
    }

    float ViewportInteraction::computeGizmoScale(
        const Camera& camera,
        const Vec3& objectWorldPos
    ) noexcept
    {
        if (camera.getProjectionMode() == ProjectionMode::Orthographic)
        {
            return std::clamp(camera.getOrthoSize() * 0.16f, 0.55f, 18.0f);
        }
        const float* cp = camera.getPosition();
        const Vec3 camPos(cp[0], cp[1], cp[2]);
        const float dist = (objectWorldPos - camPos).length();
        return std::clamp(dist * 0.16f, 0.55f, 18.0f);
    }

    GizmoBasis ViewportInteraction::computeGizmoBasis(
        const Mat4& worldModel,
        GizmoSpace space,
        float gizmoScale
    ) noexcept
    {
        GizmoBasis b;
        b.scale = std::max(0.1f, gizmoScale);
        if (space == GizmoSpace::Local)
        {
            Vec3 ax = worldModel.transformDirection(Vec3(1, 0, 0)).normalized();
            Vec3 ay = worldModel.transformDirection(Vec3(0, 1, 0)).normalized();
            Vec3 az = worldModel.transformDirection(Vec3(0, 0, 1)).normalized();
            if (ax.lengthSquared() > 1e-4f) b.axes[0] = ax;
            if (ay.lengthSquared() > 1e-4f) b.axes[1] = ay;
            if (az.lengthSquared() > 1e-4f) b.axes[2] = az;
        }
        return b;
    }

    PickResult ViewportInteraction::pickObject(const World& world, const Ray& ray)
    {
        PickResult best;
        float bestDist = std::numeric_limits<float>::max();

        for (const auto& objPtr : world.getObjects())
        {
            if (!objPtr) continue;
            const GameObject& obj = *objPtr;
            if (!obj.isVisible() || !world.isEntityAlive(obj.getId())) continue;

            const Mat4 model = world.getWorldModelMatrix(obj);
            const auto mesh = obj.getMesh();

            if (mesh && mesh->getVertexCount() >= 3)
            {
                // Broadphase: reject using transformed world AABB before triangle testing.
                const AABB worldBox = transformAABB(mesh->getLocalBounds(), model);
                float tBox = 0.0f;
                if (!ray.intersectAABB(worldBox, tBox) || tBox > bestDist)
                {
                    continue;
                }

                // Narrowphase: exact ray-vs-triangle against real scene mesh geometry.
                const auto& verts = mesh->getVertexData();
                bool hitAny = false;
                float minMeshT = bestDist;
                for (std::size_t i = 0; i + 2 < verts.size(); i += 3)
                {
                    const Vec3 v0 = model.transformPoint(Vec3(verts[i].px, verts[i].py, verts[i].pz));
                    const Vec3 v1 = model.transformPoint(Vec3(verts[i + 1].px, verts[i + 1].py, verts[i + 1].pz));
                    const Vec3 v2 = model.transformPoint(Vec3(verts[i + 2].px, verts[i + 2].py, verts[i + 2].pz));
                    float tTri = 0.0f;
                    if (intersectRayTriangle(ray, v0, v1, v2, tTri) && tTri < minMeshT)
                    {
                        minMeshT = tTri;
                        hitAny = true;
                    }
                }
                if (hitAny)
                {
                    bestDist = minMeshT;
                    best.objectId = obj.getId();
                    best.distance = minMeshT;
                    best.point = ray.pointAt(minMeshT);
                }
            }
            else if (obj.getLight().enabled)
            {
                // Meshless enabled lights get a compact selectable proxy sphere.
                const Vec3 center = world.getWorldPosition(obj);
                float tLight = 0.0f;
                if (intersectRaySphereSimple(ray, center, 0.35f, tLight) && tLight < bestDist)
                {
                    bestDist = tLight;
                    best.objectId = obj.getId();
                    best.distance = tLight;
                    best.point = ray.pointAt(tLight);
                }
            }
        }

        return best;
    }

    bool ViewportInteraction::computeObjectFocusBounds(
        const World& world,
        std::uint64_t objectId,
        Vec3& outCenter,
        float& outRadius
    )
    {
        const GameObject* obj = world.findObjectById(objectId);
        if (!obj || !world.isEntityAlive(objectId)) return false;

        const Mat4 model = world.getWorldModelMatrix(*obj);
        if (obj->getMesh())
        {
            const AABB wb = transformAABB(obj->getMesh()->getLocalBounds(), model);
            outCenter = wb.center();
            outRadius = std::max(0.4f, wb.halfExtents().length());
        }
        else
        {
            outCenter = world.getWorldPosition(*obj);
            outRadius = 1.0f;
        }
        return true;
    }

    bool ViewportInteraction::computeSceneFocusBounds(
        const World& world,
        Vec3& outCenter,
        float& outRadius
    )
    {
        bool any = false;
        Vec3 smin(0, 0, 0), smax(0, 0, 0);
        for (const auto& objPtr : world.getObjects())
        {
            if (!objPtr || !objPtr->isVisible()) continue;
            const Mat4 model = world.getWorldModelMatrix(*objPtr);
            const AABB local = objPtr->getMesh()
                ? objPtr->getMesh()->getLocalBounds()
                : AABB::fromCenterHalfExtents(Vec3(0, 0, 0), Vec3(0.5f, 0.5f, 0.5f));
            const AABB wb = transformAABB(local, model);
            if (!any) { smin = wb.min; smax = wb.max; any = true; }
            else { smin = Vec3::min(smin, wb.min); smax = Vec3::max(smax, wb.max); }
        }
        if (!any)
        {
            outCenter = Vec3(0, 0.5f, 0);
            outRadius = 4.0f;
            return false;
        }
        const AABB total(smin, smax);
        outCenter = total.center();
        outRadius = std::max(1.5f, total.halfExtents().length());
        return true;
    }

    GizmoAxis ViewportInteraction::hitTestGizmo(
        GizmoMode mode,
        const Vec3& center,
        const GizmoBasis& basis,
        const Mat4& viewProj,
        const ViewportRect& vp,
        float mouseX,
        float mouseY
    ) noexcept
    {
        if (mode == GizmoMode::None) return GizmoAxis::None;

        ScreenPoint sOrigin{};
        if (!projectWorldToScreen(center, viewProj, vp, sOrigin)) return GizmoAxis::None;

        const float scale = basis.scale;

        if (mode == GizmoMode::Scale)
        {
            // Center uniform handle gets first priority when clicking directly on the cube center.
            const float dx = mouseX - sOrigin.x;
            const float dy = mouseY - sOrigin.y;
            if (dx * dx + dy * dy <= 15.0f * 15.0f)
            {
                return GizmoAxis::Uniform;
            }
        }

        if (mode == GizmoMode::Move || mode == GizmoMode::Scale)
        {
            int bestAxis = -1;
            float bestDistSq = 14.0f * 14.0f; // 14 px handle tolerance
            for (int a = 0; a < 3; ++a)
            {
                ScreenPoint sEnd{};
                if (!projectWorldToScreen(center + basis.axes[a] * scale, viewProj, vp, sEnd)) continue;
                const float dSq = distPointToSegmentSq(mouseX, mouseY, sOrigin.x, sOrigin.y, sEnd.x, sEnd.y);
                if (dSq < bestDistSq)
                {
                    bestDistSq = dSq;
                    bestAxis = a;
                }
            }
            return bestAxis >= 0 ? static_cast<GizmoAxis>(bestAxis) : GizmoAxis::None;
        }

        if (mode == GizmoMode::Rotate)
        {
            const float radius = scale * 0.92f;
            int bestAxis = -1;
            float bestDistSq = 11.0f * 11.0f; // 11 px ring tolerance
            const float step = (2.0f * kPi) / static_cast<float>(kRotateRingSegments);

            for (int a = 0; a < 3; ++a)
            {
                Vec3 u, v;
                buildRingBasis(basis.axes[a], u, v);
                for (int s = 0; s < kRotateRingSegments; ++s)
                {
                    const float a0 = static_cast<float>(s) * step;
                    const float a1 = static_cast<float>(s + 1) * step;
                    const Vec3 p0 = center + (u * std::cos(a0) + v * std::sin(a0)) * radius;
                    const Vec3 p1 = center + (u * std::cos(a1) + v * std::sin(a1)) * radius;
                    ScreenPoint sp0{}, sp1{};
                    if (!projectWorldToScreen(p0, viewProj, vp, sp0) ||
                        !projectWorldToScreen(p1, viewProj, vp, sp1))
                    {
                        continue;
                    }
                    const float dSq = distPointToSegmentSq(mouseX, mouseY, sp0.x, sp0.y, sp1.x, sp1.y);
                    if (dSq < bestDistSq)
                    {
                        bestDistSq = dSq;
                        bestAxis = a;
                    }
                }
            }
            return bestAxis >= 0 ? static_cast<GizmoAxis>(bestAxis) : GizmoAxis::None;
        }

        return GizmoAxis::None;
    }

    float ViewportInteraction::snapValue(float value, float increment) noexcept
    {
        if (increment <= 1e-6f) return value;
        return std::round(value / increment) * increment;
    }

    Vec3 ViewportInteraction::applyMove(
        const Vec3& startPos,
        const Vec3& axis,
        float deltaWorldUnits,
        const ViewportSnapSettings& snap
    ) noexcept
    {
        float d = deltaWorldUnits;
        if (snap.enabled && snap.translation > 0.0f)
        {
            d = snapValue(d, snap.translation);
        }
        return startPos + axis.normalized() * d;
    }

    Vec3 ViewportInteraction::applyRotate(
        const Vec3& startRotDeg,
        const Vec3& /*worldAxis*/,
        GizmoAxis axisId,
        GizmoSpace /*space*/,
        float deltaDegrees,
        const ViewportSnapSettings& snap
    ) noexcept
    {
        float deg = deltaDegrees;
        if (snap.enabled && snap.rotationDegrees > 0.0f)
        {
            deg = snapValue(deg, snap.rotationDegrees);
        }
        Vec3 r = startRotDeg;
        if (axisId == GizmoAxis::X) r.x += deg;
        else if (axisId == GizmoAxis::Y) r.y += deg;
        else if (axisId == GizmoAxis::Z) r.z += deg;
        return r;
    }

    Vec3 ViewportInteraction::applyScale(
        const Vec3& startScale,
        GizmoAxis axisId,
        float scaleDelta,
        bool forceUniform,
        const ViewportSnapSettings& snap
    ) noexcept
    {
        float factor = 1.0f + scaleDelta;
        if (snap.enabled && snap.scale > 0.0f)
        {
            factor = snapValue(factor, snap.scale);
        }
        factor = std::max(kMinScaleValue, factor);

        Vec3 s = startScale;
        if (forceUniform || axisId == GizmoAxis::Uniform)
        {
            s.x = std::max(kMinScaleValue, startScale.x * factor);
            s.y = std::max(kMinScaleValue, startScale.y * factor);
            s.z = std::max(kMinScaleValue, startScale.z * factor);
        }
        else if (axisId == GizmoAxis::X)
        {
            s.x = std::max(kMinScaleValue, startScale.x * factor);
        }
        else if (axisId == GizmoAxis::Y)
        {
            s.y = std::max(kMinScaleValue, startScale.y * factor);
        }
        else if (axisId == GizmoAxis::Z)
        {
            s.z = std::max(kMinScaleValue, startScale.z * factor);
        }
        return s;
    }

    float ViewportInteraction::computeRotationDeltaDegrees(
        const Vec3& center,
        const Vec3& axis,
        float gizmoScale,
        const Mat4& viewProj,
        const ViewportRect& vp,
        float startMouseX,
        float startMouseY,
        float curMouseX,
        float curMouseY
    ) noexcept
    {
        // Project the ring tangent at the point on the ring closest to startMouse for natural drag feel.
        Vec3 u, v;
        buildRingBasis(axis, u, v);
        const float radius = gizmoScale * 0.92f;

        float bestDistSq = 1e30f;
        Vec3 bestPt = center + u * radius;
        Vec3 bestTan = v;
        const float step = (2.0f * kPi) / static_cast<float>(kRotateRingSegments);
        for (int s = 0; s < kRotateRingSegments; ++s)
        {
            const float ang = static_cast<float>(s) * step;
            const Vec3 p = center + (u * std::cos(ang) + v * std::sin(ang)) * radius;
            ScreenPoint sp{};
            if (!projectWorldToScreen(p, viewProj, vp, sp)) continue;
            const float dx = startMouseX - sp.x;
            const float dy = startMouseY - sp.y;
            const float dSq = dx * dx + dy * dy;
            if (dSq < bestDistSq)
            {
                bestDistSq = dSq;
                bestPt = p;
                bestTan = (u * (-std::sin(ang)) + v * std::cos(ang)).normalized();
            }
        }

        ScreenPoint spA{}, spB{};
        const float dx = curMouseX - startMouseX;
        const float dy = curMouseY - startMouseY;
        if (projectWorldToScreen(bestPt, viewProj, vp, spA) &&
            projectWorldToScreen(bestPt + bestTan * (gizmoScale * 0.25f), viewProj, vp, spB))
        {
            const float tx = spB.x - spA.x;
            const float ty = spB.y - spA.y;
            const float tlen = std::sqrt(tx * tx + ty * ty);
            if (tlen > 1e-3f)
            {
                const float projPx = (dx * tx + dy * ty) / tlen;
                return projPx * 0.65f;
            }
        }
        return (dx - dy) * 0.5f;
    }

    ViewportInteractionMode ViewportInteraction::evaluateInteractionStart(
        ViewportInteractionMode currentMode,
        bool uiWantsMouse,
        bool viewportHovered,
        bool rmbPressed,
        bool mmbPressed,
        bool lmbClicked,
        bool hitGizmo
    ) noexcept
    {
        // Keep active exclusive gesture intact until released/cancelled.
        if (currentMode != ViewportInteractionMode::Idle)
        {
            return currentMode;
        }
        if (uiWantsMouse || !viewportHovered)
        {
            return ViewportInteractionMode::Idle;
        }
        // Strict priority: 1. Gizmo Drag > 2. Camera Orbit (RMB) > 3. Camera Pan (MMB) > 4. Object Pick (LMB).
        if (lmbClicked && hitGizmo)
        {
            return ViewportInteractionMode::GizmoDrag;
        }
        if (rmbPressed)
        {
            return ViewportInteractionMode::CameraOrbit;
        }
        if (mmbPressed)
        {
            return ViewportInteractionMode::CameraPan;
        }
        if (lmbClicked)
        {
            return ViewportInteractionMode::ObjectPick;
        }
        return ViewportInteractionMode::Idle;
    }
}
