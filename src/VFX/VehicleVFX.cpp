#include "horizon/VFX/VehicleVFX.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace horizon
{
    namespace
    {
        float clamp01(float x) noexcept
        {
            return std::clamp(std::isfinite(x) ? x : 0.0f, 0.0f, 1.0f);
        }

        float smoothstep01(float edge0, float edge1, float x) noexcept
        {
            const float span = edge1 - edge0;
            if (span <= 1e-6f) return (x >= edge1) ? 1.0f : 0.0f;
            const float t = clamp01((x - edge0) / span);
            return t * t * (3.0f - 2.0f * t);
        }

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

        // Local header-free quaternion -> Mat4 helper (keeps headless VFX independent of cgltf/AnimationSystem).
        Mat4 quatToMat4(const Quat& qIn) noexcept
        {
            const float lsq = qIn.x * qIn.x + qIn.y * qIn.y + qIn.z * qIn.z + qIn.w * qIn.w;
            if (!std::isfinite(lsq) || lsq < 1e-10f) return Mat4::identity();
            const float inv = 1.0f / std::sqrt(lsq);
            const float x = qIn.x * inv, y = qIn.y * inv, z = qIn.z * inv, w = qIn.w * inv;
            Mat4 m = Mat4::identity();
            m[0] = 1.0f - 2.0f * (y * y + z * z);
            m[1] = 2.0f * (x * y + z * w);
            m[2] = 2.0f * (x * z - y * w);
            m[4] = 2.0f * (x * y - z * w);
            m[5] = 1.0f - 2.0f * (x * x + z * z);
            m[6] = 2.0f * (y * z + x * w);
            m[8] = 2.0f * (x * z + y * w);
            m[9] = 2.0f * (y * z - x * w);
            m[10] = 1.0f - 2.0f * (x * x + y * y);
            return m;
        }

        Vec3 skidColorForSurface(SurfaceMaterialType surf) noexcept
        {
            switch (surf)
            {
            case SurfaceMaterialType::DryAsphalt: return Vec3(0.055f, 0.052f, 0.050f);
            case SurfaceMaterialType::WetAsphalt: return Vec3(0.080f, 0.086f, 0.098f);
            case SurfaceMaterialType::Gravel:     return Vec3(0.285f, 0.255f, 0.215f);
            case SurfaceMaterialType::Grass:      return Vec3(0.205f, 0.195f, 0.125f);
            case SurfaceMaterialType::Dirt:       return Vec3(0.305f, 0.215f, 0.138f);
            }
            return Vec3(0.055f, 0.052f, 0.050f);
        }

        float skidAlphaScaleForSurface(SurfaceMaterialType surf) noexcept
        {
            switch (surf)
            {
            case SurfaceMaterialType::DryAsphalt: return 0.72f;
            case SurfaceMaterialType::WetAsphalt: return 0.34f;
            case SurfaceMaterialType::Gravel:     return 0.48f;
            case SurfaceMaterialType::Grass:      return 0.42f;
            case SurfaceMaterialType::Dirt:       return 0.56f;
            }
            return 0.65f;
        }
    }

    void VehicleVfxConfig::sanitize() noexcept
    {
        maxParticles = std::clamp<std::size_t>(maxParticles, 64, 8192);
        maxSkidSegments = std::clamp<std::size_t>(maxSkidSegments, 64, 16384);
        maxEmitDistance = std::clamp(std::isfinite(maxEmitDistance) ? maxEmitDistance : 120.0f, 15.0f, 400.0f);
        maxRenderDistance = std::clamp(std::isfinite(maxRenderDistance) ? maxRenderDistance : 160.0f, maxEmitDistance, 600.0f);
        skidLifetimeSec = std::clamp(std::isfinite(skidLifetimeSec) ? skidLifetimeSec : 28.0f, 2.0f, 120.0f);
        skidMinSegmentLength = std::clamp(skidMinSegmentLength, 0.05f, 1.5f);
        skidMaxSegmentLength = std::clamp(skidMaxSegmentLength, skidMinSegmentLength + 0.5f, 10.0f);
        skidSurfaceOffset = std::clamp(skidSurfaceOffset, 0.005f, 0.12f);
        maxSmokeRatePerWheel = std::clamp(maxSmokeRatePerWheel, 0.0f, 120.0f);
        maxDustRatePerWheel = std::clamp(maxDustRatePerWheel, 0.0f, 120.0f);
        maxChipRatePerWheel = std::clamp(maxChipRatePerWheel, 0.0f, 80.0f);
        maxSprayRatePerWheel = std::clamp(maxSprayRatePerWheel, 0.0f, 120.0f);
        maxBrakeDustRatePerWheel = std::clamp(maxBrakeDustRatePerWheel, 0.0f, 60.0f);
        maxExhaustRatePerOutlet = std::clamp(maxExhaustRatePerOutlet, 0.0f, 60.0f);
        brakeHeatChargeRate = std::clamp(brakeHeatChargeRate, 0.0f, 2.0f);
        brakeHeatCoolRate = std::clamp(brakeHeatCoolRate, 0.01f, 2.0f);
        brakeGlowThreshold = std::clamp(brakeGlowThreshold, 0.2f, 0.9f);
        exhaustDirLocal = safeNorm(exhaustDirLocal, Vec3(0.0f, 0.08f, 1.0f));
        if (rngSeed == 0) rngSeed = 0x56465831u;
    }

    VehicleVfxConfig VehicleVfxConfig::horizonGTCoupe()
    {
        VehicleVfxConfig c;
        // Exact quad exhaust outlet centers verified from horizon_gt_coupe.glb node 4 (GT_WarmSilverTrim, z > 2.0):
        // x = [-0.582,-0.498] -> -0.540; [-0.442,-0.358] -> -0.400; [+0.358,+0.442] -> +0.400; [+0.498,+0.582] -> +0.540
        // y = [0.204, 0.276] -> 0.240; z max = 2.190.
        c.exhaustOutletsLocal = {
            Vec3(-0.540f, 0.240f, 2.190f),
            Vec3(-0.400f, 0.240f, 2.190f),
            Vec3( 0.400f, 0.240f, 2.190f),
            Vec3( 0.540f, 0.240f, 2.190f)
        };
        c.exhaustDirLocal = Vec3(0.0f, 0.09f, 1.0f).normalized();
        c.sanitize();
        return c;
    }

    VehicleVfxConfig VehicleVfxConfig::defaultVehicle()
    {
        VehicleVfxConfig c;
        c.sanitize();
        return c;
    }

    VehicleVFXSystem::VehicleVFXSystem(const VehicleVfxConfig& cfg)
    {
        configure(cfg);
    }

    void VehicleVFXSystem::configure(const VehicleVfxConfig& cfg)
    {
        config = cfg;
        config.sanitize();
        rngState = config.rngSeed;

        particles.assign(config.maxParticles, VfxParticle{});
        particleCursor = 0;

        skidSegments.assign(config.maxSkidSegments, SkidSegment{});
        skidCursor = 0;
        for (auto& ws : wheelStrips) ws = WheelStripState{};

        smokeAccum.fill(0.0f);
        dustAccum.fill(0.0f);
        chipAccum.fill(0.0f);
        sprayAccum.fill(0.0f);
        brakeDustAccum.fill(0.0f);
        exhaustAccum.assign(config.exhaustOutletsLocal.size(), 0.0f);

        // Pre-allocate ALL GPU staging & sort buffers once (zero per-frame heap allocations!).
        sortScratch.clear();
        sortScratch.reserve(config.maxParticles);
        gpuParticles.clear();
        gpuParticles.reserve(config.maxParticles);
        gpuSkidVerts.clear();
        gpuSkidVerts.reserve(config.maxSkidSegments * 6u);

        diag = VehicleVfxDiagnostics{};
        diag.particleCapacity = config.maxParticles;
        diag.skidCapacity = config.maxSkidSegments;
    }

    void VehicleVFXSystem::reset() noexcept
    {
        for (auto& p : particles) p.active = false;
        particleCursor = 0;

        for (auto& s : skidSegments) s.active = false;
        skidCursor = 0;
        for (auto& ws : wheelStrips) ws = WheelStripState{};

        smokeAccum.fill(0.0f);
        dustAccum.fill(0.0f);
        chipAccum.fill(0.0f);
        sprayAccum.fill(0.0f);
        brakeDustAccum.fill(0.0f);
        std::fill(exhaustAccum.begin(), exhaustAccum.end(), 0.0f);

        rngState = config.rngSeed;
        diag = VehicleVfxDiagnostics{};
        diag.particleCapacity = config.maxParticles;
        diag.skidCapacity = config.maxSkidSegments;
    }

    void VehicleVFXSystem::setBrakeBiasFront(float frontBias) noexcept
    {
        frontBrakeBias = std::clamp(std::isfinite(frontBias) ? frontBias : 0.64f, 0.2f, 0.85f);
    }

    void VehicleVFXSystem::triggerExhaustPop(const VehicleTelemetry& telemetry, float intensity) noexcept
    {
        if (!config.engineRunning || config.exhaustOutletsLocal.empty()) return;
        const float k = clamp01(intensity);
        if (k < 0.15f) return;

        Mat4 carMat = quatToMat4(telemetry.orientation);
        carMat[12] = telemetry.position.x;
        carMat[13] = telemetry.position.y;
        carMat[14] = telemetry.position.z;
        const Vec3 exDirW = safeNorm(carMat.transformDirection(config.exhaustDirLocal), Vec3(0.0f, 0.08f, 1.0f));
        const Vec3 carVel = isFiniteVec(telemetry.linearVelocity) ? telemetry.linearVelocity : Vec3(0.0f, 0.0f, 0.0f);

        for (std::size_t ei = 0; ei < config.exhaustOutletsLocal.size(); ++ei)
        {
            const Vec3 tipW = carMat.transformPoint(config.exhaustOutletsLocal[ei]);
            // Subtle warm backfire puff (very short 0.08..0.14s, NOT continuous flames).
            if (k >= 0.60f)
            {
                VfxParticle flash{};
                flash.kind = VfxParticleKind::ExhaustGas;
                flash.position = tipW + exDirW * 0.06f;
                flash.velocity = carVel * 0.55f + exDirW * randRange(4.0f, 6.2f);
                flash.color = Vec3(1.0f, 0.56f + randRange(-0.08f, 0.12f), 0.18f);
                flash.size = 0.055f + 0.045f * k;
                flash.endSize = 0.14f + 0.08f * k;
                flash.baseAlpha = 0.42f + 0.25f * k;
                flash.lifetime = 0.08f + 0.05f * k;
                flash.rotation = randRange(0.0f, 6.283185f);
                flash.rotSpeed = randRange(-4.0f, 4.0f);
                flash.gravity = 0.1f;
                flash.drag = 4.2f;
                emitParticle(flash);
            }
            // Crisp dark exhaust pressure puff accompanying pop/bang.
            VfxParticle puff{};
            puff.kind = VfxParticleKind::ExhaustGas;
            puff.position = tipW + exDirW * 0.08f;
            puff.velocity = carVel * 0.35f + exDirW * (randRange(2.8f, 4.6f) + 2.0f * k)
                          + Vec3(randRange(-0.22f, 0.22f), randRange(0.08f, 0.28f), randRange(-0.22f, 0.22f));
            const float shade = randRange(0.28f, 0.42f);
            puff.color = Vec3(shade, shade * 0.96f, shade * 0.92f);
            puff.size = 0.08f + 0.04f * k;
            puff.endSize = 0.36f + 0.22f * k;
            puff.baseAlpha = 0.18f + 0.16f * k;
            puff.lifetime = randRange(0.26f, 0.44f);
            puff.rotation = randRange(0.0f, 6.283185f);
            puff.rotSpeed = randRange(-2.2f, 2.2f);
            puff.gravity = 0.28f;
            puff.drag = 2.8f;
            emitParticle(puff);
        }
    }

    float VehicleVFXSystem::rand01() noexcept
    {
        // Deterministic xorshift32 PRNG (fast, zero allocations, reproducible tests).
        std::uint32_t x = rngState;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rngState = (x == 0) ? 0x56465831u : x;
        return static_cast<float>(rngState & 0x00FFFFFFu) / 16777216.0f;
    }

    float VehicleVFXSystem::randRange(float lo, float hi) noexcept
    {
        return lo + (hi - lo) * rand01();
    }

    void VehicleVFXSystem::emitParticle(const VfxParticle& p) noexcept
    {
        if (particles.empty()) return;
        particles[particleCursor] = p;
        particles[particleCursor].active = true;
        particles[particleCursor].age = 0.0f;
        particleCursor = (particleCursor + 1) % particles.size();
    }

    void VehicleVFXSystem::breakWheelStrip(std::size_t wheelIdx) noexcept
    {
        if (wheelIdx < 4) wheelStrips[wheelIdx].hasPrev = false;
    }

    void VehicleVFXSystem::emitSkidSegment(
        std::size_t wheelIdx,
        const Vec3& contactPos,
        const Vec3& contactNormal,
        const Vec3& wheelRight,
        float halfWidth,
        float alpha,
        SurfaceMaterialType surface,
        const Vec3& color
    ) noexcept
    {
        if (skidSegments.empty() || wheelIdx >= 4) return;
        if (!isFiniteVec(contactPos) || !isFiniteVec(contactNormal)) { breakWheelStrip(wheelIdx); return; }

        const Vec3 n = safeNorm(contactNormal, Vec3(0.0f, 1.0f, 0.0f));
        const Vec3 lifted = contactPos + n * config.skidSurfaceOffset;
        Vec3 r = wheelRight - n * wheelRight.dot(n);
        r = safeNorm(r, Vec3(1.0f, 0.0f, 0.0f));
        const Vec3 curL = lifted - r * halfWidth;
        const Vec3 curR = lifted + r * halfWidth;

        WheelStripState& ws = wheelStrips[wheelIdx];
        if (!ws.hasPrev || ws.prevSurface != surface)
        {
            ws.hasPrev = true;
            ws.prevCenter = lifted;
            ws.prevLeft = curL;
            ws.prevRight = curR;
            ws.prevNormal = n;
            ws.prevAlpha = alpha;
            ws.prevSurface = surface;
            return;
        }

        const Vec3 delta = lifted - ws.prevCenter;
        const float dist = delta.length();
        if (!std::isfinite(dist) || dist > config.skidMaxSegmentLength)
        {
            // Vehicle reset/teleport or large jump -> break strip cleanly without stretched ribbon!
            ws.prevCenter = lifted;
            ws.prevLeft = curL;
            ws.prevRight = curR;
            ws.prevNormal = n;
            ws.prevAlpha = alpha;
            ws.prevSurface = surface;
            return;
        }
        if (dist < config.skidMinSegmentLength) return;

        // Share exact edge vertices (ws.prevLeft, ws.prevRight) for crack-free continuity.
        SkidSegment& seg = skidSegments[skidCursor];
        seg.p0L = ws.prevLeft;
        seg.p0R = ws.prevRight;
        seg.p1L = curL;
        seg.p1R = curR;
        seg.color = color;
        seg.baseAlpha = std::clamp((ws.prevAlpha + alpha) * 0.5f, 0.0f, 1.0f);
        seg.age = 0.0f;
        seg.lifetime = config.skidLifetimeSec;
        seg.surface = surface;
        seg.active = true;
        skidCursor = (skidCursor + 1) % skidSegments.size();

        ws.prevCenter = lifted;
        ws.prevLeft = curL;
        ws.prevRight = curR;
        ws.prevNormal = n;
        ws.prevAlpha = alpha;
        ws.prevSurface = surface;
    }

    void VehicleVFXSystem::update(
        const VehicleTelemetry& telemetry,
        const VehicleConfig& vehicleCfg,
        const Vec3& cameraPos,
        float deltaTime
    ) noexcept
    {
        const auto t0 = std::chrono::steady_clock::now();
        if (particles.size() != config.maxParticles || skidSegments.size() != config.maxSkidSegments)
        {
            configure(config);
        }

        const float dt = std::clamp(std::isfinite(deltaTime) ? deltaTime : 0.0f, 0.0f, 0.05f);
        const float maxEmitSq = config.maxEmitDistance * config.maxEmitDistance;
        const bool withinEmitDist = isFiniteVec(telemetry.position) && isFiniteVec(cameraPos)
                                  ? ((telemetry.position - cameraPos).lengthSquared() <= maxEmitSq)
                                  : true;

        // 1. Advance existing particles (zero heap allocs).
        std::size_t activeP = 0;
        for (auto& p : particles)
        {
            if (!p.active) continue;
            p.age += dt;
            if (p.age >= p.lifetime)
            {
                p.active = false;
                continue;
            }
            p.velocity.y += p.gravity * dt;
            const float damp = std::max(0.0f, 1.0f - p.drag * dt);
            p.velocity.x *= damp;
            p.velocity.y *= damp;
            p.velocity.z *= damp;
            p.position += p.velocity * dt;
            p.rotation += p.rotSpeed * dt;
            ++activeP;
        }

        // 2. Age existing skid mark segments.
        std::size_t activeS = 0;
        for (auto& s : skidSegments)
        {
            if (!s.active) continue;
            s.age += dt;
            if (s.age >= s.lifetime)
            {
                s.active = false;
                continue;
            }
            ++activeS;
        }

        // Reset per-frame emission diagnostics.
        diag.smokeEmittingMask = 0;
        diag.skidGeneratingMask = 0;
        diag.exhaustEmitting = false;
        diag.totalSmokeRate = 0.0f;
        diag.totalExhaustRate = 0.0f;

        const Mat4 carMat = quatToMat4(telemetry.orientation);
        const Vec3 carFwd = safeNorm(carMat.transformDirection(Vec3(0.0f, 0.0f, -1.0f)), Vec3(0.0f, 0.0f, -1.0f));
        const Vec3 carRight = safeNorm(carMat.transformDirection(Vec3(1.0f, 0.0f, 0.0f)), Vec3(1.0f, 0.0f, 0.0f));
        const Vec3 carVel = isFiniteVec(telemetry.linearVelocity) ? telemetry.linearVelocity : Vec3{};
        const float vehSpeedMs = std::max(0.0f, std::isfinite(telemetry.speedMs) ? telemetry.speedMs : carVel.length());
        const float brakeIn = clamp01(telemetry.brake);
        const float thrIn = clamp01(telemetry.throttle);
        const bool hbOn = telemetry.handbrake;

        // 3. Per-wheel physics-driven smoke, skid marks, surface dust/debris & brake heat proxy.
        for (std::size_t wi = 0; wi < 4; ++wi)
        {
            const VehicleWheelState& w = telemetry.wheels[wi];
            const WheelMountConfig& wc = vehicleCfg.wheels[wi];
            const SurfaceMaterialType surf = w.surfaceType;
            const float wheelRad = std::max(0.15f, std::isfinite(wc.radius) ? wc.radius : 0.34f);
            const float wheelWidth = std::clamp(std::isfinite(wc.width) ? wc.width : 0.23f, 0.14f, 0.42f);
            const float wheelLinSpd = std::fabs(std::isfinite(w.angularVelocity) ? w.angularVelocity : 0.0f) * wheelRad;
            const float effSpd = std::max(vehSpeedMs, wheelLinSpd);
            const float absSlipRatio = std::fabs(std::isfinite(w.slipRatio) ? w.slipRatio : 0.0f);
            const float absSlipAngle = std::fabs(std::isfinite(w.slipAngleDeg) ? w.slipAngleDeg : 0.0f);
            const float sat = std::max(0.0f, std::isfinite(w.tractionSaturation) ? w.tractionSaturation : 0.0f);

            diag.wheelSurface[wi] = surf;
            diag.wheelSlipSat[wi] = sat;
            diag.wheelSlipRatio[wi] = w.slipRatio;
            diag.wheelSlipAngleDeg[wi] = w.slipAngleDeg;
            diag.wheelSmokeIntensity[wi] = 0.0f;
            diag.wheelSkidIntensity[wi] = 0.0f;

            // Visual-only brake heat proxy (NOT physical brake temperature telemetry).
            if (config.enableBrakeHeatProxy)
            {
                const float axleBias = wc.isFront ? (frontBrakeBias * 1.45f) : ((1.0f - frontBrakeBias) * 1.45f);
                const float spdHeat = smoothstep01(3.0f, 22.0f, vehSpeedMs);
                const float hbHeat = (hbOn && wc.handbrakeAffected) ? 0.55f : 0.0f;
                const float loadBrk = w.grounded ? std::max(brakeIn, hbHeat) : 0.0f;
                const float heatIn = (loadBrk > 0.25f) ? (loadBrk * spdHeat * axleBias * (w.absActive || w.isLocked ? 1.25f : 1.0f)) : 0.0f;
                const float cool = config.brakeHeatCoolRate * (1.0f + 0.045f * vehSpeedMs);
                float& hp = diag.brakeHeatProxy[wi];
                hp = clamp01(hp + (heatIn * config.brakeHeatChargeRate - hp * cool) * dt);
                diag.brakeGlowIntensity[wi] = smoothstep01(config.brakeGlowThreshold, 0.96f, hp);
            }
            else
            {
                diag.brakeHeatProxy[wi] = 0.0f;
                diag.brakeGlowIntensity[wi] = 0.0f;
            }

            // Airborne wheel -> ZERO marks, ZERO smoke, ZERO dust, break skid strip cleanly!
            if (!w.grounded || !isFiniteVec(w.contactPoint))
            {
                breakWheelStrip(wi);
                smokeAccum[wi] = 0.0f;
                dustAccum[wi] = 0.0f;
                chipAccum[wi] = 0.0f;
                sprayAccum[wi] = 0.0f;
                brakeDustAccum[wi] = 0.0f;
                continue;
            }

            // Stationary car with no wheelspin -> ZERO smoke/dust/skids!
            if (effSpd < config.minWheelLinearSpeedMs)
            {
                breakWheelStrip(wi);
                continue;
            }

            const Vec3 cPos = w.contactPoint;
            const Vec3 cNorm = safeNorm(w.contactNormal, Vec3(0.0f, 1.0f, 0.0f));
            const float steer = std::isfinite(w.steerAngleRad) ? w.steerAngleRad : 0.0f;
            const float cs = std::cos(steer);
            const float sn = std::sin(steer);
            const Vec3 wheelFwd = safeNorm(carFwd * cs - carRight * sn, carFwd);
            const Vec3 wheelRight = safeNorm(carRight * cs + carFwd * sn, carRight);

            // Unified slip intensity combining actual kinematic slip (sr, sa, lockup, HB) with traction saturation.
            // Note: Jolt can report tractionSaturation ~1.0 while accelerating straight uphill at sr=0, sa=0;
            // gating satI by real kinematic slip prevents false smoke/skids during normal straight-line driving.
            const float kinSlipGate = clamp01(std::max({
                smoothstep01(0.14f, 0.32f, absSlipRatio),
                smoothstep01(4.5f, 10.0f, absSlipAngle),
                (w.isLocked && vehSpeedMs > 2.0f) ? 1.0f : 0.0f,
                (hbOn && wc.handbrakeAffected && vehSpeedMs > 2.0f) ? 1.0f : 0.0f
            }));
            const float satI = smoothstep01(config.smokeSatThreshold, 1.35f, sat) * kinSlipGate;
            const float srI = smoothstep01(config.smokeSlipRatioThreshold, 0.85f, absSlipRatio);
            const float saI = smoothstep01(config.smokeSlipAngleDegThreshold, 22.0f, absSlipAngle);
            const float lockI = (w.isLocked && vehSpeedMs > 2.0f) ? 0.90f : (w.absActive ? 0.55f : 0.0f);
            const float hbI = (hbOn && wc.handbrakeAffected && vehSpeedMs > 2.0f) ? 0.82f : 0.0f;
            const float speedGate = smoothstep01(config.minWheelLinearSpeedMs, 5.5f, effSpd);
            const float slipIntensity = clamp01(std::max({ satI, srI, saI, lockI, hbI }) * speedGate);

            const float skidSatI = smoothstep01(config.skidSatThreshold, 1.30f, sat) * kinSlipGate;
            const float skidSrI = smoothstep01(config.skidSlipRatioThreshold, 0.80f, absSlipRatio);
            const float skidSaI = smoothstep01(config.skidSlipAngleDegThreshold, 20.0f, absSlipAngle);
            const float hardBrkSkid = (brakeIn > 0.72f && vehSpeedMs > 5.0f && (w.absActive || absSlipRatio > 0.16f)) ? 0.65f : 0.0f;
            const float offroadTrack = (surf == SurfaceMaterialType::Dirt || surf == SurfaceMaterialType::Gravel || surf == SurfaceMaterialType::Grass)
                ? smoothstep01(3.0f, 14.0f, vehSpeedMs) * 0.36f
                : 0.0f;
            const float skidIntensity = clamp01(std::max({ skidSatI, skidSrI, skidSaI, lockI, hbI, hardBrkSkid, offroadTrack }) * speedGate);

            diag.wheelSmokeIntensity[wi] = slipIntensity;
            diag.wheelSkidIntensity[wi] = skidIntensity;

            // Skid marks (generated whenever slipping, locking, drifting, or leaving ruts on soft terrain)
            if (skidIntensity > 0.04f)
            {
                const float alpha = skidIntensity * skidAlphaScaleForSurface(surf);
                emitSkidSegment(wi, cPos, cNorm, wheelRight, wheelWidth * 0.48f, alpha, surf, skidColorForSurface(surf));
                diag.skidGeneratingMask |= static_cast<std::uint8_t>(1u << wi);
            }
            else
            {
                breakWheelStrip(wi);
            }

            if (!withinEmitDist) continue;

            // Common spawn origin slightly behind the wheel contact patch so particles hug the tyres.
            const Vec3 spawnBase = cPos + cNorm * 0.07f - wheelFwd * (wheelRad * 0.25f);
            const float rollSpeedI = smoothstep01(3.5f, 24.0f, vehSpeedMs);

            // Surface-dependent particle emitters (exact 5 SurfaceMaterialType values; no invented Sand enum!).
            switch (surf)
            {
            case SurfaceMaterialType::DryAsphalt:
            {
                // Tyre smoke ONLY on actual slip/spin/lockup/drift.
                const float rate = slipIntensity * config.maxSmokeRatePerWheel;
                if (rate > 0.2f)
                {
                    diag.smokeEmittingMask |= static_cast<std::uint8_t>(1u << wi);
                    diag.totalSmokeRate += rate;
                    smokeAccum[wi] += rate * dt;
                    while (smokeAccum[wi] >= 1.0f)
                    {
                        smokeAccum[wi] -= 1.0f;
                        VfxParticle p{};
                        p.kind = VfxParticleKind::TyreSmoke;
                        const float sideOff = randRange(-wheelWidth * 0.42f, wheelWidth * 0.42f);
                        p.position = spawnBase + wheelRight * sideOff + cNorm * randRange(0.0f, 0.08f);
                        p.velocity = carVel * 0.14f - wheelFwd * randRange(0.4f, 1.8f)
                                   + wheelRight * randRange(-0.9f, 0.9f)
                                   + Vec3(0.0f, randRange(0.45f, 1.25f) + slipIntensity * 0.65f, 0.0f);
                        const float tint = randRange(0.76f, 0.89f);
                        p.color = Vec3(tint, tint * 0.99f, tint * 0.96f);
                        p.size = randRange(0.18f, 0.29f);
                        p.endSize = randRange(0.85f, 1.48f) * (0.72f + 0.35f * slipIntensity);
                        p.baseAlpha = (0.20f + 0.28f * slipIntensity) * randRange(0.82f, 1.05f);
                        p.lifetime = randRange(0.85f, 1.65f);
                        p.rotation = randRange(0.0f, 6.283185f);
                        p.rotSpeed = randRange(-1.1f, 1.1f);
                        p.gravity = 0.22f; // Subtle warm smoke buoyancy
                        p.drag = 1.65f;
                        emitParticle(p);
                    }
                }
                else
                {
                    smokeAccum[wi] = 0.0f;
                }
                break;
            }
            case SurfaceMaterialType::WetAsphalt:
            {
                // Restrained water spray driven by speed & slip.
                const float intensity = clamp01(rollSpeedI * 0.55f + slipIntensity * 0.70f);
                const float rate = intensity * config.maxSprayRatePerWheel;
                if (rate > 0.2f)
                {
                    diag.smokeEmittingMask |= static_cast<std::uint8_t>(1u << wi);
                    diag.totalSmokeRate += rate;
                    sprayAccum[wi] += rate * dt;
                    while (sprayAccum[wi] >= 1.0f)
                    {
                        sprayAccum[wi] -= 1.0f;
                        VfxParticle p{};
                        p.kind = VfxParticleKind::WaterSpray;
                        p.position = spawnBase + wheelRight * randRange(-wheelWidth * 0.45f, wheelWidth * 0.45f);
                        p.velocity = carVel * 0.28f - wheelFwd * randRange(1.2f, 3.2f)
                                   + wheelRight * randRange(-0.8f, 0.8f)
                                   + Vec3(0.0f, randRange(0.6f, 1.8f) * (0.5f + 0.5f * rollSpeedI), 0.0f);
                        p.color = Vec3(0.74f, 0.79f, 0.85f);
                        p.size = randRange(0.14f, 0.24f);
                        p.endSize = randRange(0.55f, 1.05f);
                        p.baseAlpha = 0.14f + 0.18f * intensity;
                        p.lifetime = randRange(0.38f, 0.78f);
                        p.rotation = randRange(0.0f, 6.283185f);
                        p.rotSpeed = randRange(-1.4f, 1.4f);
                        p.gravity = -2.4f;
                        p.drag = 2.0f;
                        emitParticle(p);
                    }
                }
                break;
            }
            case SurfaceMaterialType::Gravel:
            {
                const float dustI = clamp01(rollSpeedI * 0.48f + slipIntensity * 0.82f);
                const float dRate = dustI * config.maxDustRatePerWheel;
                if (dRate > 0.2f)
                {
                    diag.smokeEmittingMask |= static_cast<std::uint8_t>(1u << wi);
                    diag.totalSmokeRate += dRate;
                    dustAccum[wi] += dRate * dt;
                    while (dustAccum[wi] >= 1.0f)
                    {
                        dustAccum[wi] -= 1.0f;
                        VfxParticle p{};
                        p.kind = VfxParticleKind::GravelDust;
                        p.position = spawnBase + wheelRight * randRange(-wheelWidth * 0.5f, wheelWidth * 0.5f);
                        p.velocity = carVel * 0.18f - wheelFwd * randRange(0.6f, 1.9f)
                                   + wheelRight * randRange(-0.9f, 0.9f)
                                   + Vec3(0.0f, randRange(0.45f, 1.2f), 0.0f);
                        p.color = Vec3(0.56f, 0.52f, 0.46f);
                        p.size = randRange(0.18f, 0.30f);
                        p.endSize = randRange(0.75f, 1.35f);
                        p.baseAlpha = 0.18f + 0.22f * dustI;
                        p.lifetime = randRange(0.70f, 1.35f);
                        p.rotation = randRange(0.0f, 6.283185f);
                        p.rotSpeed = randRange(-0.9f, 0.9f);
                        p.gravity = 0.10f;
                        p.drag = 1.7f;
                        emitParticle(p);
                    }
                }
                const float cRate = clamp01(rollSpeedI * 0.55f + slipIntensity * 0.95f) * config.maxChipRatePerWheel;
                if (cRate > 0.2f)
                {
                    chipAccum[wi] += cRate * dt;
                    while (chipAccum[wi] >= 1.0f)
                    {
                        chipAccum[wi] -= 1.0f;
                        VfxParticle p{};
                        p.kind = VfxParticleKind::GravelChip;
                        p.position = spawnBase + wheelRight * randRange(-wheelWidth * 0.45f, wheelWidth * 0.45f);
                        p.velocity = carVel * 0.22f - wheelFwd * randRange(1.8f, 4.4f)
                                   + wheelRight * randRange(-1.2f, 1.2f)
                                   + Vec3(0.0f, randRange(1.1f, 2.8f), 0.0f);
                        const float g = randRange(0.32f, 0.50f);
                        p.color = Vec3(g, g * 0.94f, g * 0.86f);
                        p.size = randRange(0.035f, 0.068f);
                        p.endSize = p.size * 0.9f;
                        p.baseAlpha = 0.88f;
                        p.lifetime = randRange(0.34f, 0.65f);
                        p.rotation = randRange(0.0f, 6.283185f);
                        p.rotSpeed = randRange(-8.0f, 8.0f);
                        p.gravity = -9.81f;
                        p.drag = 0.4f;
                        emitParticle(p);
                    }
                }
                break;
            }
            case SurfaceMaterialType::Grass:
            {
                const float gI = clamp01(rollSpeedI * 0.35f + slipIntensity * 0.72f);
                const float dRate = gI * (config.maxDustRatePerWheel * 0.55f);
                if (dRate > 0.2f)
                {
                    diag.smokeEmittingMask |= static_cast<std::uint8_t>(1u << wi);
                    diag.totalSmokeRate += dRate;
                    dustAccum[wi] += dRate * dt;
                    while (dustAccum[wi] >= 1.0f)
                    {
                        dustAccum[wi] -= 1.0f;
                        VfxParticle p{};
                        p.kind = VfxParticleKind::DirtDust;
                        p.position = spawnBase + wheelRight * randRange(-wheelWidth * 0.45f, wheelWidth * 0.45f);
                        p.velocity = carVel * 0.16f + wheelRight * randRange(-0.7f, 0.7f) + Vec3(0.0f, randRange(0.35f, 0.9f), 0.0f);
                        p.color = Vec3(0.50f, 0.48f, 0.36f);
                        p.size = randRange(0.16f, 0.26f);
                        p.endSize = randRange(0.65f, 1.15f);
                        p.baseAlpha = 0.14f + 0.16f * gI;
                        p.lifetime = randRange(0.65f, 1.2f);
                        p.rotation = randRange(0.0f, 6.283185f);
                        p.rotSpeed = randRange(-0.8f, 0.8f);
                        p.gravity = 0.08f;
                        p.drag = 1.8f;
                        emitParticle(p);
                    }
                }
                const float cRate = gI * config.maxChipRatePerWheel * 0.75f;
                if (cRate > 0.2f)
                {
                    chipAccum[wi] += cRate * dt;
                    while (chipAccum[wi] >= 1.0f)
                    {
                        chipAccum[wi] -= 1.0f;
                        VfxParticle p{};
                        p.kind = VfxParticleKind::GrassDebris;
                        p.position = spawnBase + wheelRight * randRange(-wheelWidth * 0.45f, wheelWidth * 0.45f);
                        p.velocity = carVel * 0.18f - wheelFwd * randRange(1.2f, 3.0f)
                                   + wheelRight * randRange(-1.0f, 1.0f)
                                   + Vec3(0.0f, randRange(0.9f, 2.2f), 0.0f);
                        p.color = Vec3(randRange(0.24f, 0.34f), randRange(0.38f, 0.52f), randRange(0.16f, 0.24f));
                        p.size = randRange(0.045f, 0.085f);
                        p.endSize = p.size * 0.85f;
                        p.baseAlpha = 0.85f;
                        p.lifetime = randRange(0.40f, 0.75f);
                        p.rotation = randRange(0.0f, 6.283185f);
                        p.rotSpeed = randRange(-7.0f, 7.0f);
                        p.gravity = -6.8f;
                        p.drag = 0.85f;
                        emitParticle(p);
                    }
                }
                break;
            }
            case SurfaceMaterialType::Dirt:
            {
                const float dI = clamp01(rollSpeedI * 0.55f + slipIntensity * 0.90f);
                const float dRate = dI * config.maxDustRatePerWheel * 1.15f;
                if (dRate > 0.2f)
                {
                    diag.smokeEmittingMask |= static_cast<std::uint8_t>(1u << wi);
                    diag.totalSmokeRate += dRate;
                    dustAccum[wi] += dRate * dt;
                    while (dustAccum[wi] >= 1.0f)
                    {
                        dustAccum[wi] -= 1.0f;
                        VfxParticle p{};
                        p.kind = VfxParticleKind::DirtDust;
                        p.position = spawnBase + wheelRight * randRange(-wheelWidth * 0.55f, wheelWidth * 0.55f);
                        p.velocity = carVel * 0.16f - wheelFwd * randRange(0.5f, 1.8f)
                                   + wheelRight * randRange(-1.05f, 1.05f)
                                   + Vec3(0.0f, randRange(0.55f, 1.45f) + slipIntensity * 0.5f, 0.0f);
                        const float v = randRange(0.88f, 1.12f);
                        p.color = Vec3(0.58f * v, 0.44f * v, 0.30f * v);
                        p.size = randRange(0.22f, 0.34f);
                        p.endSize = randRange(1.05f, 1.85f) * (0.70f + 0.40f * dI);
                        p.baseAlpha = (0.22f + 0.26f * dI) * randRange(0.85f, 1.05f);
                        p.lifetime = randRange(0.95f, 1.75f);
                        p.rotation = randRange(0.0f, 6.283185f);
                        p.rotSpeed = randRange(-0.85f, 0.85f);
                        p.gravity = 0.14f;
                        p.drag = 1.55f;
                        emitParticle(p);
                    }
                }
                break;
            }
            }

            // Restrained brake dust wisps during hard braking at speed (zero during normal driving).
            const float hardBrake = (brakeIn > 0.48f && vehSpeedMs > 4.0f)
                ? smoothstep01(0.48f, 0.95f, brakeIn) * smoothstep01(4.0f, 18.0f, vehSpeedMs)
                : 0.0f;
            if (hardBrake > 0.05f && isFiniteVec(w.worldHubPosition))
            {
                const float bRate = hardBrake * config.maxBrakeDustRatePerWheel * (wc.isFront ? 1.15f : 0.70f);
                brakeDustAccum[wi] += bRate * dt;
                while (brakeDustAccum[wi] >= 1.0f)
                {
                    brakeDustAccum[wi] -= 1.0f;
                    VfxParticle p{};
                    p.kind = VfxParticleKind::BrakeDust;
                    p.position = w.worldHubPosition + Vec3(0.0f, -wheelRad * 0.25f, 0.0f) + wheelRight * randRange(-0.08f, 0.08f);
                    p.velocity = carVel * 0.35f - wheelFwd * randRange(0.4f, 1.2f)
                               + Vec3(0.0f, randRange(0.15f, 0.45f), 0.0f);
                    p.color = Vec3(0.26f, 0.25f, 0.24f);
                    p.size = randRange(0.10f, 0.16f);
                    p.endSize = randRange(0.40f, 0.65f);
                    p.baseAlpha = 0.14f + 0.12f * hardBrake;
                    p.lifetime = randRange(0.35f, 0.62f);
                    p.rotation = randRange(0.0f, 6.283185f);
                    p.rotSpeed = randRange(-1.5f, 1.5f);
                    p.gravity = 0.05f;
                    p.drag = 2.2f;
                    emitParticle(p);
                }
            }
            else
            {
                brakeDustAccum[wi] = 0.0f;
            }
        }

        // 4. Exhaust wisps from verified local exhaust outlet positions (ZERO when engine off!).
        if (config.engineRunning && withinEmitDist && !config.exhaustOutletsLocal.empty())
        {
            const float rpmNorm = clamp01((telemetry.engineRpm - 700.0f) / 6500.0f);
            const float exLoad = clamp01(0.14f + thrIn * 0.68f + rpmNorm * 0.32f);
            const float ratePerTip = exLoad * config.maxExhaustRatePerOutlet;
            const Vec3 exDirW = safeNorm(carMat.transformDirection(config.exhaustDirLocal), Vec3(0.0f, 0.08f, 1.0f));
            if (exhaustAccum.size() != config.exhaustOutletsLocal.size())
                exhaustAccum.assign(config.exhaustOutletsLocal.size(), 0.0f);

            if (ratePerTip > 0.2f)
            {
                diag.exhaustEmitting = true;
                for (std::size_t ei = 0; ei < config.exhaustOutletsLocal.size(); ++ei)
                {
                    diag.totalExhaustRate += ratePerTip;
                    exhaustAccum[ei] += ratePerTip * dt;
                    while (exhaustAccum[ei] >= 1.0f)
                    {
                        exhaustAccum[ei] -= 1.0f;
                        const Vec3 tipW = carMat.transformPoint(config.exhaustOutletsLocal[ei]);
                        VfxParticle p{};
                        p.kind = VfxParticleKind::ExhaustGas;
                        p.position = tipW + exDirW * 0.04f;
                        const float jetSpd = randRange(1.2f, 2.4f) + thrIn * 3.0f;
                        p.velocity = carVel * 0.35f + exDirW * jetSpd
                                   + Vec3(randRange(-0.18f, 0.18f), randRange(0.12f, 0.38f), randRange(-0.18f, 0.18f));
                        const float shade = randRange(0.70f, 0.84f);
                        p.color = Vec3(shade, shade * 0.96f, shade * 0.92f);
                        p.size = randRange(0.055f, 0.085f);
                        p.endSize = randRange(0.24f, 0.42f) * (0.8f + 0.35f * thrIn);
                        p.baseAlpha = 0.06f + 0.09f * exLoad; // Subtle, non-cartoon exhaust!
                        p.lifetime = randRange(0.28f, 0.56f);
                        p.rotation = randRange(0.0f, 6.283185f);
                        p.rotSpeed = randRange(-1.6f, 1.6f);
                        p.gravity = 0.35f;
                        p.drag = 2.6f;
                        emitParticle(p);
                    }
                }
            }
        }
        else
        {
            std::fill(exhaustAccum.begin(), exhaustAccum.end(), 0.0f);
        }

        // Recount active particles accurately after spawns.
        activeP = 0;
        for (const auto& p : particles) if (p.active) ++activeP;
        activeS = 0;
        for (const auto& s : skidSegments) if (s.active) ++activeS;
        diag.activeParticles = activeP;
        diag.activeSkidSegments = activeS;

        const auto t1 = std::chrono::steady_clock::now();
        diag.updateCpuUs = std::chrono::duration<double, std::micro>(t1 - t0).count();
    }

    void VehicleVFXSystem::buildGpuBuffers(const Vec3& cameraPos, const Frustum* frustum) noexcept
    {
        const auto t0 = std::chrono::steady_clock::now();
        const float maxDistSq = config.maxRenderDistance * config.maxRenderDistance;

        // 1. Gather, distance-cull, frustum-cull & back-to-front sort particles (zero heap allocs).
        sortScratch.clear();
        std::size_t culled = 0;
        for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(particles.size()); ++i)
        {
            const VfxParticle& p = particles[i];
            if (!p.active) continue;
            const float dSq = (p.position - cameraPos).lengthSquared();
            if (dSq > maxDistSq) { ++culled; continue; }
            const float t = clamp01(p.age / std::max(0.01f, p.lifetime));
            const float curSize = p.size + (p.endSize - p.size) * t;
            if (frustum && !frustum->intersectsSphere(p.position, curSize * 0.75f))
            {
                ++culled;
                continue;
            }
            sortScratch.push_back(ParticleSortEntry{ i, dSq });
        }

        std::sort(sortScratch.begin(), sortScratch.end(),
                  [](const ParticleSortEntry& a, const ParticleSortEntry& b) {
                      return a.distSq > b.distSq;
                  });

        gpuParticles.clear();
        for (const auto& e : sortScratch)
        {
            const VfxParticle& p = particles[e.poolIndex];
            const float t = clamp01(p.age / std::max(0.01f, p.lifetime));
            // Smooth fade-in (first 12%) + quadratic fade-out (no abrupt disappearance!).
            const float fadeIn = smoothstep01(0.0f, 0.12f, t);
            const float fadeOut = (1.0f - t) * (1.0f - t);
            const float distFade = 1.0f - smoothstep01(config.maxRenderDistance * 0.72f, config.maxRenderDistance, std::sqrt(e.distSq));
            const float curSize = p.size + (p.endSize - p.size) * std::sqrt(t);

            ParticleGpuInstance inst{};
            inst.posX = p.position.x;
            inst.posY = p.position.y;
            inst.posZ = p.position.z;
            inst.size = curSize;
            inst.r = p.color.x;
            inst.g = p.color.y;
            inst.b = p.color.z;
            inst.a = p.baseAlpha * fadeIn * fadeOut * distFade;
            inst.rotation = p.rotation;
            inst.kind = static_cast<float>(p.kind);
            gpuParticles.push_back(inst);
        }

        // 2. Gather & cull active skid segments into 1 batched triangle vertex buffer.
        gpuSkidVerts.clear();
        std::size_t visSkids = 0;
        for (const auto& s : skidSegments)
        {
            if (!s.active) continue;
            const Vec3 mid = (s.p0L + s.p0R + s.p1L + s.p1R) * 0.25f;
            const float dSq = (mid - cameraPos).lengthSquared();
            if (dSq > maxDistSq) continue;
            if (frustum && !frustum->intersectsSphere(mid, 2.2f)) continue;

            const float t = clamp01(s.age / std::max(0.1f, s.lifetime));
            // Hold full mark for first 60% of lifetime, then fade smoothly to 0.
            const float lifeFade = 1.0f - smoothstep01(0.60f, 1.0f, t);
            const float a = s.baseAlpha * lifeFade;
            if (a <= 0.004f) continue;

            const SkidGpuVertex v0L{ s.p0L.x, s.p0L.y, s.p0L.z, s.color.x, s.color.y, s.color.z, a, -1.0f };
            const SkidGpuVertex v0R{ s.p0R.x, s.p0R.y, s.p0R.z, s.color.x, s.color.y, s.color.z, a,  1.0f };
            const SkidGpuVertex v1L{ s.p1L.x, s.p1L.y, s.p1L.z, s.color.x, s.color.y, s.color.z, a, -1.0f };
            const SkidGpuVertex v1R{ s.p1R.x, s.p1R.y, s.p1R.z, s.color.x, s.color.y, s.color.z, a,  1.0f };
            gpuSkidVerts.push_back(v0L);
            gpuSkidVerts.push_back(v1L);
            gpuSkidVerts.push_back(v0R);
            gpuSkidVerts.push_back(v0R);
            gpuSkidVerts.push_back(v1L);
            gpuSkidVerts.push_back(v1R);
            ++visSkids;
        }

        diag.visibleParticles = gpuParticles.size();
        diag.culledParticles = culled;
        diag.visibleSkidSegments = visSkids;
        const auto t1 = std::chrono::steady_clock::now();
        diag.buildGpuCpuUs = std::chrono::duration<double, std::micro>(t1 - t0).count();
    }

    std::size_t VehicleVFXSystem::countParticlesByKind(VfxParticleKind kind) const noexcept
    {
        std::size_t n = 0;
        for (const auto& p : particles)
            if (p.active && p.kind == kind) ++n;
        return n;
    }
}
