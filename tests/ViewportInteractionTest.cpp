#include "horizon/Camera.hpp"
#include "horizon/Core/Math.hpp"
#include "horizon/Editor/EditorHistory.hpp"
#include "horizon/Editor/ViewportInteraction.hpp"
#include "horizon/Scene/Mesh.hpp"
#include "horizon/Scene/World.hpp"

#include <cmath>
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

    // ---------------------------------------------------------------
    // 1. Camera Orbit / Pan / Zoom / Focus / Pitch Limits / Resize
    // ---------------------------------------------------------------
    {
        Camera cam;
        cam.resetSceneView();
        const Vec3 initialPivot = cam.getPivot();
        const float initialYaw = cam.getYaw();
        const float initialDist = cam.getOrbitDistance();

        cam.orbit(120.0f, 0.0f);
        check(cam.getYaw() > initialYaw &&
              nearlyEqual(cam.getPivot().x, initialPivot.x, 1e-3f) &&
              nearlyEqual(cam.getPivot().y, initialPivot.y, 1e-3f) &&
              nearlyEqual(cam.getPivot().z, initialPivot.z, 1e-3f),
              "Camera orbit rotates yaw around fixed pivot");

        // Extreme vertical orbit must clamp safely without flipping.
        cam.orbit(0.0f, -5000.0f);
        check(cam.getPitch() <= 89.01f && cam.getPitch() >= 88.9f,
              "Camera orbit clamps positive pitch to +89 degrees");
        cam.orbit(0.0f, 10000.0f);
        check(cam.getPitch() >= -89.01f && cam.getPitch() <= -88.9f,
              "Camera orbit clamps negative pitch to -89 degrees");

        // Zoom respects min/max limits and moves closer/farther smoothly.
        cam.resetSceneView();
        cam.zoomToPivot(4.0f);
        check(cam.getOrbitDistance() < initialDist, "Camera zoom-in decreases orbit distance");
        cam.zoomToPivot(-40.0f);
        check(nearlyEqual(cam.getOrbitDistance(), cam.getMaxZoomDistance(), 1e-2f),
              "Camera zoom-out clamps to maxZoomDistance");
        cam.zoomToPivot(40.0f);
        check(nearlyEqual(cam.getOrbitDistance(), cam.getMinZoomDistance(), 1e-2f),
              "Camera zoom-in clamps to minZoomDistance");

        // Pan moves BOTH camera position and pivot consistently in view space.
        cam.resetSceneView();
        const Vec3 p0(cam.getPosition()[0], cam.getPosition()[1], cam.getPosition()[2]);
        const Vec3 piv0 = cam.getPivot();
        cam.pan(100.0f, 50.0f);
        const Vec3 p1(cam.getPosition()[0], cam.getPosition()[1], cam.getPosition()[2]);
        const Vec3 piv1 = cam.getPivot();
        const Vec3 dp = p1 - p0;
        const Vec3 dpiv = piv1 - piv0;
        check(dp.length() > 0.1f && nearlyEqual(dp.x, dpiv.x, 1e-3f) &&
              nearlyEqual(dp.y, dpiv.y, 1e-3f) && nearlyEqual(dp.z, dpiv.z, 1e-3f),
              "Camera pan translates position and pivot equally along view plane");

        // Focus selected object bounds.
        cam.focusOnBounds(Vec3(12.0f, 3.0f, -8.0f), 2.5f);
        check(nearlyEqual(cam.getPivot().x, 12.0f, 1e-2f) &&
              nearlyEqual(cam.getPivot().y, 3.0f, 1e-2f) &&
              nearlyEqual(cam.getPivot().z, -8.0f, 1e-2f) &&
              cam.getOrbitDistance() > 2.5f,
              "Camera focusOnBounds centers pivot on target and fits distance");

        // Orthographic projection & viewport resize matrix sanity.
        cam.setProjectionMode(ProjectionMode::Orthographic);
        const Mat4 pWide = cam.getProjectionMatrix(16.0f / 9.0f, 0.1f, 200.0f);
        const Mat4 pTall = cam.getProjectionMatrix(9.0f / 16.0f, 0.1f, 200.0f);
        check(pWide[0] < pTall[0], "Resizing viewport aspect ratio updates projection matrix cleanly");
    }

    // ---------------------------------------------------------------
    // 2. Ray Generation & Exact Geometry Object Picking
    // ---------------------------------------------------------------
    {
        World world;
        auto cube = Mesh::createCube();
        auto sphere = Mesh::createSphere();

        GameObject& nearObj = world.createObject("NearCube");
        nearObj.getTransform().position = Vec3(0.0f, 0.0f, 0.0f);
        nearObj.setMesh(cube);

        GameObject& farObj = world.createObject("FarSphere");
        farObj.getTransform().position = Vec3(0.0f, 0.0f, -6.0f);
        farObj.setMesh(sphere);

        GameObject& hiddenObj = world.createObject("HiddenCloser");
        hiddenObj.getTransform().position = Vec3(0.0f, 0.0f, 2.5f);
        hiddenObj.setMesh(cube);
        hiddenObj.setVisible(false);

        GameObject& deadObj = world.createObject("DeadCloser");
        const std::uint64_t deadId = deadObj.getId();
        deadObj.getTransform().position = Vec3(0.0f, 0.0f, 3.0f);
        deadObj.setMesh(cube);
        world.removeObject(deadId);

        Camera cam;
        cam.setPosition(0.0f, 0.0f, 8.0f);
        cam.lookAt(0.0f, 0.0f, 0.0f);

        // Offset viewport (simulating sidebars/toolbar surrounding the central viewport!).
        const ViewportRect vp{ 270.0f, 60.0f, 800.0f, 600.0f };
        const Mat4 viewProj = Mat4::multiply(
            cam.getProjectionMatrix(vp.width / vp.height, 0.1f, 180.0f),
            cam.getViewMatrixMat4()
        );

        Ray centerRay;
        check(ViewportInteraction::screenPointToRay(vp.x + vp.width * 0.5f, vp.y + vp.height * 0.5f, vp, viewProj, centerRay),
              "screenPointToRay succeeds for offset viewport center");

        const PickResult hit = ViewportInteraction::pickObject(world, centerRay);
        check(hit.hit() && hit.objectId == nearObj.getId(),
              "pickObject selects nearest visible alive mesh (ignores hidden & destroyed)");

        Ray cornerRay;
        ViewportInteraction::screenPointToRay(vp.x + 12.0f, vp.y + 12.0f, vp, viewProj, cornerRay);
        const PickResult miss = ViewportInteraction::pickObject(world, cornerRay);
        check(!miss.hit(), "pickObject returns empty PickResult on viewport miss");

        // World focus bounds helper.
        Vec3 fc;
        float fr = 0.0f;
        check(ViewportInteraction::computeObjectFocusBounds(world, farObj.getId(), fc, fr) &&
              nearlyEqual(fc.z, -6.0f, 1e-2f) && fr >= 0.4f,
              "computeObjectFocusBounds returns accurate world center and radius");
    }

    // ---------------------------------------------------------------
    // 3. Gizmo Hit-Testing (Move Arrows, Rotate 3D Rings, Scale + Uniform)
    // ---------------------------------------------------------------
    {
        Camera cam;
        cam.setPosition(0.0f, 1.5f, 6.0f);
        cam.lookAt(0.0f, 0.0f, 0.0f);
        const ViewportRect vp{ 0.0f, 0.0f, 1280.0f, 720.0f };
        const Mat4 viewProj = Mat4::multiply(
            cam.getProjectionMatrix(vp.width / vp.height, 0.1f, 180.0f),
            cam.getViewMatrixMat4()
        );

        const Vec3 center(0, 0, 0);
        const float gScale = ViewportInteraction::computeGizmoScale(cam, center);
        const GizmoBasis globalBasis = ViewportInteraction::computeGizmoBasis(Mat4::identity(), GizmoSpace::Global, gScale);

        // Move X arrow hit test.
        ScreenPoint spX{};
        ViewportInteraction::projectWorldToScreen(center + Vec3(gScale * 0.7f, 0.0f, 0.0f), viewProj, vp, spX);
        check(ViewportInteraction::hitTestGizmo(GizmoMode::Move, center, globalBasis, viewProj, vp, spX.x, spX.y) == GizmoAxis::X,
              "Move gizmo hit-test accurately selects X axis arrow");

        // Rotate Y ring hit test (point on Y ring in XZ plane at +X).
        ScreenPoint spRingY{};
        ViewportInteraction::projectWorldToScreen(center + Vec3(gScale * 0.92f, 0.0f, 0.0f), viewProj, vp, spRingY);
        const GizmoAxis rHit = ViewportInteraction::hitTestGizmo(GizmoMode::Rotate, center, globalBasis, viewProj, vp, spRingY.x, spRingY.y);
        check(rHit == GizmoAxis::Y || rHit == GizmoAxis::Z,
              "Rotate gizmo hit-test detects interactive 3D rotation ring");

        // Scale Uniform center cube hit test.
        ScreenPoint spCenter{};
        ViewportInteraction::projectWorldToScreen(center, viewProj, vp, spCenter);
        check(ViewportInteraction::hitTestGizmo(GizmoMode::Scale, center, globalBasis, viewProj, vp, spCenter.x, spCenter.y) == GizmoAxis::Uniform,
              "Scale gizmo hit-test selects center Uniform handle");

        // Local vs Global basis rotation difference.
        const Mat4 rot90Y = Mat4::fromTRS(Vec3(0, 0, 0), Vec3(0, 90, 0), Vec3(1, 1, 1));
        const GizmoBasis localBasis = ViewportInteraction::computeGizmoBasis(rot90Y, GizmoSpace::Local, gScale);
        check(nearlyEqual(std::fabs(localBasis.axes[0].z), 1.0f, 1e-3f),
              "Local gizmo basis rotates X axis with object transform");
    }

    // ---------------------------------------------------------------
    // 4. Snapping, Safe Scaling & Undo/Redo + Cancel Transactions
    // ---------------------------------------------------------------
    {
        ViewportSnapSettings snap;
        snap.enabled = true;
        snap.translation = 0.5f;
        snap.rotationDegrees = 15.0f;
        snap.scale = 0.1f;

        const Vec3 moved = ViewportInteraction::applyMove(Vec3(0, 0, 0), Vec3(1, 0, 0), 1.27f, snap);
        check(nearlyEqual(moved.x, 1.5f), "Translation snapping rounds to 0.5-unit increments");

        const Vec3 rotated = ViewportInteraction::applyRotate(Vec3(0, 0, 0), Vec3(0, 1, 0), GizmoAxis::Y, GizmoSpace::Global, 23.0f, snap);
        check(nearlyEqual(rotated.y, 30.0f), "Rotation snapping rounds to 15-degree increments");

        const Vec3 scaled = ViewportInteraction::applyScale(Vec3(1, 1, 1), GizmoAxis::X, -5.0f, false, snap);
        check(scaled.x >= ViewportInteraction::kMinScaleValue && nearlyEqual(scaled.y, 1.0f),
              "Scale clamps safely above zero without affecting unlocked axes");

        const Vec3 uniScaled = ViewportInteraction::applyScale(Vec3(1, 2, 1), GizmoAxis::Uniform, 0.52f, false, snap);
        check(nearlyEqual(uniScaled.x, 1.5f) && nearlyEqual(uniScaled.y, 3.0f) && nearlyEqual(uniScaled.z, 1.5f),
              "Uniform scale multiplies all axes proportionally with snapping");

        // Cancel transaction leaves undo stack empty.
        World w;
        EditorHistory h;
        GameObject& o = w.createObject("Box");
        o.getTransform().position = Vec3(1, 2, 3);
        h.beginTransaction(w, "Gizmo Move");
        o.getTransform().position = Vec3(9, 9, 9);
        h.cancelTransaction();
        check(h.getUndoCount() == 0 && !h.isTransactionActive(),
              "Escape/cancel discards active transaction without polluting undo history");
    }

    // ---------------------------------------------------------------
    // 5. Interaction Priority State Machine
    // ---------------------------------------------------------------
    {
        check(ViewportInteraction::evaluateInteractionStart(
                  ViewportInteractionMode::Idle, false, true, true, true, true, true) == ViewportInteractionMode::GizmoDrag,
              "Gizmo drag takes priority over camera orbit/pan and object pick");
        check(ViewportInteraction::evaluateInteractionStart(
                  ViewportInteractionMode::Idle, false, true, true, false, false, false) == ViewportInteractionMode::CameraOrbit,
              "RMB initiates CameraOrbit cleanly");
        check(ViewportInteraction::evaluateInteractionStart(
                  ViewportInteractionMode::Idle, false, true, false, true, false, false) == ViewportInteractionMode::CameraPan,
              "MMB initiates CameraPan cleanly");
        check(ViewportInteraction::evaluateInteractionStart(
                  ViewportInteractionMode::Idle, false, true, false, false, true, false) == ViewportInteractionMode::ObjectPick,
              "LMB away from gizmo initiates ObjectPick");
        check(ViewportInteraction::evaluateInteractionStart(
                  ViewportInteractionMode::Idle, true, true, true, true, true, true) == ViewportInteractionMode::Idle,
              "ImGui UI capture blocks viewport interaction completely");
        check(ViewportInteraction::evaluateInteractionStart(
                  ViewportInteractionMode::Idle, false, false, true, true, true, true) == ViewportInteractionMode::Idle,
              "Non-hovered viewport ignores mouse gestures");
        check(ViewportInteraction::evaluateInteractionStart(
                  ViewportInteractionMode::CameraOrbit, false, true, false, true, true, true) == ViewportInteractionMode::CameraOrbit,
              "Active exclusive mode cannot be hijacked mid-drag");
    }

    std::cout << "\nViewportInteractionTest Passed: " << passed << " Failed: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
