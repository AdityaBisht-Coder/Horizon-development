#include "horizon/Camera/VehicleCameraController.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    namespace
    {
        bool isFiniteVec(const Vec3& v) noexcept
        {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        }

        Vec3 safeNorm(const Vec3& v, const Vec3& fallback) noexcept
        {
            if (!isFiniteVec(v)) return fallback;
            const float lsq = v.lengthSquared();
            if (!std::isfinite(lsq) || lsq < 1e-8f) return fallback;
            const float inv = 1.0f / std::sqrt(lsq);
            return Vec3(v.x * inv, v.y * inv, v.z * inv);
        }

        Quat safeNormQuat(const Quat& q) noexcept
        {
            const float lsq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
            if (!std::isfinite(lsq) || lsq < 1e-10f) return Quat{ 0.0f, 0.0f, 0.0f, 1.0f };
            const float inv = 1.0f / std::sqrt(lsq);
            return Quat{ q.x * inv, q.y * inv, q.z * inv, q.w * inv };
        }

        Vec3 quatRotateVec(const Quat& qIn, const Vec3& v) noexcept
        {
            const Quat q = safeNormQuat(qIn);
            const Vec3 u(q.x, q.y, q.z);
            const Vec3 uv = u.cross(v);
            const Vec3 uuv = u.cross(uv);
            return v + (uv * (2.0f * q.w)) + (uuv * 2.0f);
        }

        // Extracts orthonormal right-handed basis from quaternion (local -Z forward, +Y up, +X right).
        void basisFromQuat(const Quat& qIn, Vec3& outRight, Vec3& outUp, Vec3& outForward) noexcept
        {
            const Quat q = safeNormQuat(qIn);
            outForward = safeNorm(quatRotateVec(q, Vec3(0.0f, 0.0f, -1.0f)), Vec3(0.0f, 0.0f, -1.0f));
            Vec3 upHint = safeNorm(quatRotateVec(q, Vec3(0.0f, 1.0f, 0.0f)), Vec3(0.0f, 1.0f, 0.0f));
            outRight = outForward.cross(upHint);
            if (outRight.lengthSquared() < 1e-6f)
            {
                const Vec3 alt = (std::fabs(outForward.y) < 0.9f) ? Vec3(0.0f, 1.0f, 0.0f) : Vec3(0.0f, 0.0f, 1.0f);
                outRight = outForward.cross(alt);
            }
            outRight = safeNorm(outRight, Vec3(1.0f, 0.0f, 0.0f));
            outUp = safeNorm(outRight.cross(outForward), Vec3(0.0f, 1.0f, 0.0f));
        }

        float smoothstep01(float t) noexcept
        {
            const float c = std::clamp(t, 0.0f, 1.0f);
            return c * c * (3.0f - 2.0f * c);
        }
    }

    Quat VehicleCameraController::lookRotation(const Vec3& forward, const Vec3& upHint) noexcept
    {
        const Vec3 f = safeNorm(forward, Vec3(0.0f, 0.0f, -1.0f));
        Vec3 r = f.cross(safeNorm(upHint, Vec3(0.0f, 1.0f, 0.0f)));
        if (r.lengthSquared() < 1e-6f)
        {
            const Vec3 alt = (std::fabs(f.y) < 0.9f) ? Vec3(0.0f, 1.0f, 0.0f) : Vec3(0.0f, 0.0f, 1.0f);
            r = f.cross(alt);
        }
        r = safeNorm(r, Vec3(1.0f, 0.0f, 0.0f));
        const Vec3 u = safeNorm(r.cross(f), Vec3(0.0f, 1.0f, 0.0f));
        const Vec3 z = Vec3(-f.x, -f.y, -f.z); // Local -Z maps to f, so local +Z maps to -f.

        // Convert rotation matrix [r | u | z] to quaternion (Shepperd method).
        const float trace = r.x + u.y + z.z;
        Quat q{};
        if (trace > 0.0f)
        {
            const float s = std::sqrt(trace + 1.0f) * 2.0f;
            q.w = 0.25f * s;
            q.x = (u.z - z.y) / s;
            q.y = (z.x - r.z) / s;
            q.z = (r.y - u.x) / s;
        }
        else if (r.x > u.y && r.x > z.z)
        {
            const float s = std::sqrt(std::max(1e-8f, 1.0f + r.x - u.y - z.z)) * 2.0f;
            q.w = (u.z - z.y) / s;
            q.x = 0.25f * s;
            q.y = (u.x + r.y) / s;
            q.z = (z.x + r.z) / s;
        }
        else if (u.y > z.z)
        {
            const float s = std::sqrt(std::max(1e-8f, 1.0f + u.y - r.x - z.z)) * 2.0f;
            q.w = (z.x - r.z) / s;
            q.x = (u.x + r.y) / s;
            q.y = 0.25f * s;
            q.z = (z.y + u.z) / s;
        }
        else
        {
            const float s = std::sqrt(std::max(1e-8f, 1.0f + z.z - r.x - u.y)) * 2.0f;
            q.w = (r.y - u.x) / s;
            q.x = (z.x + r.z) / s;
            q.y = (z.y + u.z) / s;
            q.z = 0.25f * s;
        }
        return safeNormQuat(q);
    }

    Quat VehicleCameraController::slerpShortest(const Quat& aIn, const Quat& bIn, float tIn) noexcept
    {
        Quat a = safeNormQuat(aIn);
        Quat b = safeNormQuat(bIn);
        const float t = std::clamp(std::isfinite(tIn) ? tIn : 0.0f, 0.0f, 1.0f);
        float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
        if (dot < 0.0f)
        {
            dot = -dot;
            b = Quat{ -b.x, -b.y, -b.z, -b.w };
        }
        if (dot > 0.9995f)
        {
            return safeNormQuat(Quat{
                a.x + (b.x - a.x) * t,
                a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t,
                a.w + (b.w - a.w) * t
            });
        }
        const float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
        const float sinT0 = std::sin(theta0);
        if (std::fabs(sinT0) < 1e-6f) return a;
        const float theta = theta0 * t;
        const float sA = std::sin(theta0 - theta) / sinT0;
        const float sB = std::sin(theta) / sinT0;
        return safeNormQuat(Quat{
            a.x * sA + b.x * sB,
            a.y * sA + b.y * sB,
            a.z * sA + b.z * sB,
            a.w * sA + b.w * sB
        });
    }

    void VehicleCameraController::configure(const VehicleAssetConfig& assetCfg) noexcept
    {
        chaseOffsetLocal = isFiniteVec(assetCfg.chaseOffsetLocal) ? assetCfg.chaseOffsetLocal : Vec3(0.0f, 2.15f, 6.6f);
        chaseLookLocal = isFiniteVec(assetCfg.chaseLookLocal) ? assetCfg.chaseLookLocal : Vec3(0.0f, 1.1f, -6.0f);
        chaseFovDeg = std::clamp(std::isfinite(assetCfg.chaseFovDeg) ? assetCfg.chaseFovDeg : 50.0f, 30.0f, 85.0f);
        const Vec3 visOff = isFiniteVec(assetCfg.visualOffsetLocal) ? assetCfg.visualOffsetLocal : Vec3{};
        interiorEyeLocal = (isFiniteVec(assetCfg.interiorEyeLocal) ? assetCfg.interiorEyeLocal : Vec3(-0.35f, 1.015f, 0.14f)) + visOff;
        interiorLookLocal = (isFiniteVec(assetCfg.interiorLookLocal) ? assetCfg.interiorLookLocal : Vec3(-0.35f, 0.895f, -4.0f)) + visOff;
        interiorFovDeg = std::clamp(std::isfinite(assetCfg.interiorFovDeg) ? assetCfg.interiorFovDeg : 62.0f, 35.0f, 90.0f);
    }

    void VehicleCameraController::setMode(VehicleCameraMode newMode) noexcept
    {
        if (newMode == activeMode && poseInitialized) return;
        // Preserve current independent Free Camera pose when leaving Free mode.
        if (activeMode == VehicleCameraMode::Free && !transitioning)
        {
            freePosition = currentPose.position;
        }
        activeMode = newMode;
        if (poseInitialized)
        {
            transitionStart = currentPose;
            transitionElapsed = 0.0f;
            transitioning = (transitionDuration > 0.001f);
        }
    }

    void VehicleCameraController::cycleChasePreset() noexcept
    {
        chasePresetIndex = (chasePresetIndex + 1) % 3;
    }

    void VehicleCameraController::setFreeSpeed(float speed) noexcept
    {
        if (std::isfinite(speed)) freeMoveSpeed = std::clamp(speed, 1.5f, 80.0f);
    }

    void VehicleCameraController::setFreeFastMultiplier(float mul) noexcept
    {
        if (std::isfinite(mul)) freeFastMultiplier = std::clamp(mul, 1.2f, 8.0f);
    }

    void VehicleCameraController::setMouseSensitivity(float sens) noexcept
    {
        if (std::isfinite(sens)) mouseSensitivity = std::clamp(sens, 0.02f, 1.0f);
    }

    void VehicleCameraController::setTransitionDuration(float sec) noexcept
    {
        if (std::isfinite(sec)) transitionDuration = std::clamp(sec, 0.0f, 2.0f);
    }

    void VehicleCameraController::setFreeTransform(const Vec3& position, float yawDeg, float pitchDeg) noexcept
    {
        if (isFiniteVec(position)) freePosition = position;
        if (std::isfinite(yawDeg)) freeYawDeg = yawDeg;
        if (std::isfinite(pitchDeg)) freePitchDeg = std::clamp(pitchDeg, -89.0f, 89.0f);
    }

    VehicleCameraController::CamPose VehicleCameraController::evaluateChaseTarget(const VehicleTelemetry& t) const noexcept
    {
        const Vec3 carPos = isFiniteVec(t.position) ? t.position : Vec3{};
        const Quat carRot = safeNormQuat(t.orientation);
        const Vec3 fwd = safeNorm(quatRotateVec(carRot, Vec3(0.0f, 0.0f, -1.0f)), Vec3(0.0f, 0.0f, -1.0f));
        const Vec3 right = safeNorm(quatRotateVec(carRot, Vec3(1.0f, 0.0f, 0.0f)), Vec3(1.0f, 0.0f, 0.0f));
        const float spdNorm = std::clamp((std::isfinite(t.speedMs) ? t.speedMs : 0.0f) / 35.0f, 0.0f, 1.0f);

        Vec3 wantPos;
        Vec3 lookAt;
        float fov = chaseFovDeg;
        if (chasePresetIndex == 0)
        {
            wantPos = carPos - fwd * (chaseOffsetLocal.z + spdNorm * 1.4f) + Vec3(0.0f, chaseOffsetLocal.y, 0.0f);
            lookAt = carPos + fwd * std::fabs(chaseLookLocal.z) + Vec3(0.0f, chaseLookLocal.y, 0.0f);
            fov = chaseFovDeg + spdNorm * 9.0f;
        }
        else if (chasePresetIndex == 1)
        {
            // Low rear-3/4 hero chase angle
            wantPos = carPos + right * 2.8f - fwd * 5.6f + Vec3(0.0f, 1.55f, 0.0f);
            lookAt = carPos + fwd * 3.0f + Vec3(0.0f, 0.85f, 0.0f);
            fov = 48.0f;
        }
        else
        {
            // High scenic chase angle
            wantPos = carPos - fwd * 9.6f + right * 2.4f + Vec3(0.0f, 3.65f, 0.0f);
            lookAt = carPos + fwd * 9.0f + Vec3(0.0f, 1.25f, 0.0f);
            fov = 48.0f;
        }

        if (groundHeightFn)
        {
            const float gy = groundHeightFn(wantPos.x, wantPos.z);
            if (std::isfinite(gy) && wantPos.y < gy + 0.45f) wantPos.y = gy + 0.45f;
        }

        const Vec3 dir = safeNorm(lookAt - wantPos, fwd);
        return CamPose{ wantPos, lookRotation(dir, Vec3(0.0f, 1.0f, 0.0f)), fov };
    }

    VehicleCameraController::CamPose VehicleCameraController::evaluateFreeTarget() const noexcept
    {
        const float yr = toRadians(freeYawDeg);
        const float pr = toRadians(std::clamp(freePitchDeg, -89.0f, 89.0f));
        const Vec3 f = safeNorm(Vec3(std::cos(yr) * std::cos(pr), std::sin(pr), std::sin(yr) * std::cos(pr)), Vec3(0.0f, 0.0f, -1.0f));
        return CamPose{ freePosition, lookRotation(f, Vec3(0.0f, 1.0f, 0.0f)), freeFovDeg };
    }

    VehicleCameraController::CamPose VehicleCameraController::evaluateInteriorTarget(const VehicleTelemetry& t) const noexcept
    {
        const Vec3 carPos = isFiniteVec(t.position) ? t.position : Vec3{};
        const Quat carRot = safeNormQuat(t.orientation);
        // Vehicle-relative eye position & look direction follow full vehicle pitch, yaw, and roll.
        const Vec3 eyeWorld = carPos + quatRotateVec(carRot, interiorEyeLocal);
        const Vec3 lookWorld = carPos + quatRotateVec(carRot, interiorLookLocal);
        const Vec3 upWorld = safeNorm(quatRotateVec(carRot, Vec3(0.0f, 1.0f, 0.0f)), Vec3(0.0f, 1.0f, 0.0f));
        const Vec3 fwdWorld = safeNorm(lookWorld - eyeWorld, quatRotateVec(carRot, Vec3(0.0f, 0.0f, -1.0f)));
        return CamPose{ eyeWorld, lookRotation(fwdWorld, upWorld), interiorFovDeg };
    }

    VehicleCameraController::CamPose VehicleCameraController::evaluateTargetForMode(
        VehicleCameraMode m,
        const VehicleTelemetry& t
    ) const noexcept
    {
        switch (m)
        {
        case VehicleCameraMode::Chase:    return evaluateChaseTarget(t);
        case VehicleCameraMode::Free:     return evaluateFreeTarget();
        case VehicleCameraMode::Interior: return evaluateInteriorTarget(t);
        }
        return evaluateChaseTarget(t);
    }

    void VehicleCameraController::snapToMode(VehicleCameraMode mode, const VehicleTelemetry& telemetry) noexcept
    {
        activeMode = mode;
        transitioning = false;
        transitionElapsed = transitionDuration;
        const CamPose target = evaluateTargetForMode(mode, telemetry);
        smoothedChasePos = target.position;
        chaseInitialized = (mode == VehicleCameraMode::Chase);
        if (mode == VehicleCameraMode::Free) freePosition = target.position;
        currentPose = target;
        poseInitialized = true;
        storeDiagnosticsFromPose(currentPose, telemetry);
    }

    void VehicleCameraController::update(
        const VehicleTelemetry& telemetry,
        const VehicleCameraInput& input,
        float deltaTime
    ) noexcept
    {
        const float dt = std::clamp(std::isfinite(deltaTime) ? deltaTime : 0.0f, 0.0f, 0.1f);

        // Always update independent Free Camera ONLY when active and window is focused.
        if (activeMode == VehicleCameraMode::Free && input.windowFocused)
        {
            if (std::isfinite(input.scrollDelta) && std::fabs(input.scrollDelta) > 1e-4f)
            {
                freeMoveSpeed = std::clamp(freeMoveSpeed * std::exp(input.scrollDelta * 0.16f), 1.5f, 80.0f);
            }
            if (std::isfinite(input.mouseDeltaX) && std::isfinite(input.mouseDeltaY))
            {
                freeYawDeg += input.mouseDeltaX * mouseSensitivity;
                freePitchDeg = std::clamp(freePitchDeg + input.mouseDeltaY * mouseSensitivity, -89.0f, 89.0f);
                // Keep yaw bounded for numerical precision over long sessions.
                freeYawDeg = std::fmod(freeYawDeg, 360.0f);
            }
            const float yr = toRadians(freeYawDeg);
            const Vec3 flatFwd = safeNorm(Vec3(std::cos(yr), 0.0f, std::sin(yr)), Vec3(0.0f, 0.0f, -1.0f));
            const Vec3 right = safeNorm(flatFwd.cross(Vec3(0.0f, 1.0f, 0.0f)), Vec3(1.0f, 0.0f, 0.0f));
            const float speed = freeMoveSpeed * (input.sprint ? freeFastMultiplier : 1.0f);
            const Vec3 move = flatFwd * std::clamp(input.moveForward, -1.0f, 1.0f)
                            + right * std::clamp(input.moveRight, -1.0f, 1.0f)
                            + Vec3(0.0f, std::clamp(input.moveUp, -1.0f, 1.0f), 0.0f);
            if (isFiniteVec(move) && move.lengthSquared() > 1e-6f)
            {
                freePosition += move * (speed * dt);
            }
            if (groundHeightFn)
            {
                const float gy = groundHeightFn(freePosition.x, freePosition.z);
                if (std::isfinite(gy) && freePosition.y < gy + 0.18f) freePosition.y = gy + 0.18f;
            }
        }

        // Compute smoothed live target for the active mode.
        CamPose target = evaluateTargetForMode(activeMode, telemetry);
        if (activeMode == VehicleCameraMode::Chase)
        {
            if (!chaseInitialized || !isFiniteVec(smoothedChasePos))
            {
                smoothedChasePos = target.position;
                chaseInitialized = true;
            }
            else
            {
                const float alpha = 1.0f - std::exp(-7.5f * dt);
                smoothedChasePos = Vec3::lerp(smoothedChasePos, target.position, alpha);
            }
            if (groundHeightFn)
            {
                const float gy = groundHeightFn(smoothedChasePos.x, smoothedChasePos.z);
                if (std::isfinite(gy) && smoothedChasePos.y < gy + 0.45f) smoothedChasePos.y = gy + 0.45f;
            }
            const Vec3 carPos = isFiniteVec(telemetry.position) ? telemetry.position : Vec3{};
            const Vec3 fwd = safeNorm(quatRotateVec(safeNormQuat(telemetry.orientation), Vec3(0.0f, 0.0f, -1.0f)), Vec3(0.0f, 0.0f, -1.0f));
            const float lookDist = (chasePresetIndex == 0) ? std::fabs(chaseLookLocal.z) : ((chasePresetIndex == 1) ? 3.0f : 9.0f);
            const float lookH = (chasePresetIndex == 0) ? chaseLookLocal.y : ((chasePresetIndex == 1) ? 0.85f : 1.25f);
            const Vec3 lookWorld = carPos + fwd * lookDist + Vec3(0.0f, lookH, 0.0f);
            target.position = smoothedChasePos;
            target.orientation = lookRotation(safeNorm(lookWorld - smoothedChasePos, fwd), Vec3(0.0f, 1.0f, 0.0f));
        }

        if (!poseInitialized)
        {
            currentPose = target;
            poseInitialized = true;
            transitioning = false;
            transitionElapsed = transitionDuration;
        }
        else if (transitioning)
        {
            transitionElapsed += dt;
            const float u = (transitionDuration > 1e-4f) ? std::clamp(transitionElapsed / transitionDuration, 0.0f, 1.0f) : 1.0f;
            const float e = smoothstep01(u);
            currentPose.position = Vec3::lerp(transitionStart.position, target.position, e);
            currentPose.orientation = slerpShortest(transitionStart.orientation, target.orientation, e);
            currentPose.fovDeg = transitionStart.fovDeg + (target.fovDeg - transitionStart.fovDeg) * e;
            if (u >= 1.0f) transitioning = false;
        }
        else
        {
            currentPose = target;
        }

        if (!isFiniteVec(currentPose.position)) currentPose.position = target.position;
        currentPose.orientation = safeNormQuat(currentPose.orientation);
        storeDiagnosticsFromPose(currentPose, telemetry);
    }

    void VehicleCameraController::storeDiagnosticsFromPose(const CamPose& pose, const VehicleTelemetry& t) noexcept
    {
        Vec3 r, u, f;
        basisFromQuat(pose.orientation, r, u, f);
        diag.mode = activeMode;
        diag.position = pose.position;
        diag.forward = f;
        diag.up = u;
        diag.right = r;
        diag.fovDeg = pose.fovDeg;
        diag.yawDeg = toDegrees(std::atan2(f.z, f.x));
        diag.pitchDeg = toDegrees(std::asin(std::clamp(f.y, -1.0f, 1.0f)));
        // Measure roll relative to world up along right vector.
        const Vec3 flatR = safeNorm(f.cross(Vec3(0.0f, 1.0f, 0.0f)), r);
        const Vec3 flatU = safeNorm(flatR.cross(f), u);
        diag.rollDeg = toDegrees(std::atan2(u.dot(flatR), u.dot(flatU)));
        diag.freeMoveSpeed = freeMoveSpeed;
        diag.inTransition = transitioning;
        diag.transitionProgress = transitioning
            ? ((transitionDuration > 1e-4f) ? std::clamp(transitionElapsed / transitionDuration, 0.0f, 1.0f) : 1.0f)
            : 1.0f;
        diag.chasePresetIndex = chasePresetIndex;
        diag.mouseCaptured = (activeMode == VehicleCameraMode::Free);
        const Vec3 carPos = isFiniteVec(t.position) ? t.position : Vec3{};
        diag.interiorAnchorWorld = carPos + quatRotateVec(safeNormQuat(t.orientation), interiorEyeLocal);
    }

    void VehicleCameraController::applyToCamera(Camera& cam) const noexcept
    {
        cam.setZoom(std::clamp(diag.fovDeg, 25.0f, 95.0f));
        cam.setBasis(diag.position, diag.forward, diag.up);
    }
}
