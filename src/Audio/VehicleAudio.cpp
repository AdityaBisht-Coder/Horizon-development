#include "horizon/Audio/VehicleAudio.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace horizon
{
    namespace
    {
        std::atomic<std::uint32_t> gVehicleAudioInstanceSeq{ 1 };
        constexpr double kTwoPi = 6.28318530717958647692;

        enum ProceduralKind : int
        {
            kProcIdle = 0,
            kProcLow,
            kProcMid,
            kProcHigh,
            kProcExhaust,
            kProcTyreRoll,
            kProcTyreScreech,
            kProcWind,
            kProcBrake,
            kProcGearShift,
            kProcIndTick,
            kProcIndTock,
            kProcHandbrake,
            kProcEngineStart,
            kProcExhaustPopSoft,
            kProcExhaustPopMed,
            kProcExhaustBang
        };

        std::string resolveVehicleWavPath(const char* filename)
        {
            if (!filename || !*filename) return {};
            namespace fs = std::filesystem;
            const fs::path rel = fs::path("Game/Audio/FMOD/HorizonDriveAudio/Assets") / filename;
            const fs::path candidates[] = {
                rel,
                fs::path("..") / rel,
                fs::path("../..") / rel
            };
            std::error_code ec;
            for (const auto& c : candidates)
            {
                if (fs::exists(c, ec) && fs::is_regular_file(c, ec))
                    return c.generic_string();
            }
            return {};
        }

        std::string trimStr(const std::string& s)
        {
            const std::size_t a = s.find_first_not_of(" \t\r\n");
            if (a == std::string::npos) return {};
            const std::size_t b = s.find_last_not_of(" \t\r\n");
            return s.substr(a, b - a + 1);
        }

        float smoothExp(float cur, float target, float rate, float dt) noexcept
        {
            if (dt <= 0.0f || rate <= 0.0f) return target;
            const float a = 1.0f - std::exp(-rate * dt);
            return cur + (target - cur) * a;
        }

        // Deterministic PRNG for clean, reproducible procedural placeholder audio (zero external files).
        std::uint32_t nextRand(std::uint32_t& seed) noexcept
        {
            seed = seed * 1664525u + 1013904223u;
            return seed;
        }

        float randFloat(std::uint32_t& seed) noexcept
        {
            return (static_cast<float>(nextRand(seed) >> 8) / 16777216.0f) * 2.0f - 1.0f;
        }

        std::int16_t toPcm16(float x) noexcept
        {
            const float c = std::clamp(x, -0.96f, 0.96f);
            return static_cast<std::int16_t>(c * 32767.0f);
        }

        void surfaceAudioFactors(SurfaceMaterialType mat, float& outRollGain, float& outScreechGain) noexcept
        {
            switch (mat)
            {
            case SurfaceMaterialType::DryAsphalt: outRollGain = 0.72f; outScreechGain = 1.00f; break;
            case SurfaceMaterialType::WetAsphalt: outRollGain = 0.95f; outScreechGain = 0.72f; break;
            case SurfaceMaterialType::Gravel:     outRollGain = 1.35f; outScreechGain = 0.35f; break;
            case SurfaceMaterialType::Dirt:       outRollGain = 1.15f; outScreechGain = 0.30f; break;
            case SurfaceMaterialType::Grass:      outRollGain = 0.90f; outScreechGain = 0.22f; break;
            default:                              outRollGain = 0.72f; outScreechGain = 1.00f; break;
            }
        }
    }

    void VehicleAudioConfig::sanitize() noexcept
    {
        auto cl = [](float v, float fb, float lo, float hi) noexcept {
            return std::clamp(std::isfinite(v) ? v : fb, lo, hi);
        };
        masterVolume = cl(masterVolume, 0.72f, 0.0f, 1.5f);
        engineVolume = cl(engineVolume, 0.85f, 0.0f, 1.5f);
        exhaustVolume = cl(exhaustVolume, 0.55f, 0.0f, 1.5f);
        tyreVolume = cl(tyreVolume, 0.65f, 0.0f, 1.5f);
        roadVolume = cl(roadVolume, 0.40f, 0.0f, 1.5f);
        windVolume = cl(windVolume, 0.28f, 0.0f, 1.5f);
        effectsVolume = cl(effectsVolume, 0.60f, 0.0f, 1.5f);
        idleRpm = cl(idleRpm, 900.0f, 400.0f, 3000.0f);
        redlineRpm = cl(redlineRpm, 7200.0f, idleRpm + 1000.0f, 16000.0f);
        maxSpeedKmh = cl(maxSpeedKmh, 240.0f, 40.0f, 500.0f);
        minDistance = cl(minDistance, 3.0f, 0.5f, 40.0f);
        maxDistance = cl(maxDistance, 70.0f, minDistance + 5.0f, 500.0f);
        rpmSmoothRate = cl(rpmSmoothRate, 14.0f, 1.0f, 80.0f);
        gainSmoothRate = cl(gainSmoothRate, 10.0f, 1.0f, 60.0f);
        overrunMinRpm = cl(overrunMinRpm, 2200.0f, 1200.0f, 7000.0f);
        overrunThrottleDropThreshold = cl(overrunThrottleDropThreshold, 0.28f, 0.10f, 0.85f);
        overrunVolume = cl(overrunVolume, 0.72f, 0.0f, 1.5f);
    }

    VehicleAudioConfig VehicleAudioConfig::defaultSportsCarConfig()
    {
        VehicleAudioConfig cfg;
        cfg.sanitize();
        return cfg;
    }

    VehicleAudioConfig VehicleAudioConfig::valiantGT1982V8Config()
    {
        VehicleAudioConfig cfg;
        cfg.profileName = "ValiantGT_1982_V8";
        // Engine-forward mix: commanding American V8 upfront with subtle road, wind, and tyre/brake noise.
        cfg.masterVolume = 0.85f;
        cfg.engineVolume = 1.35f;
        cfg.exhaustVolume = 1.05f;
        cfg.tyreVolume = 0.18f;
        cfg.roadVolume = 0.12f;
        cfg.windVolume = 0.08f;
        cfg.effectsVolume = 0.45f;

        cfg.idleRpm = 780.0f;
        cfg.redlineRpm = 6000.0f;
        cfg.maxSpeedKmh = 230.0f;

        // 5 overlapping smooth cosine-crossfaded layers tuned for a classic 5.7L cross-plane V8.
        // Idle uses the approved ElevenLabs V8 idle recording untouched; accel/load layers use the
        // Phase 11.2 timbre-matched *_v8.wav assets with restrained pitch clamps to avoid high-pitched whine.
        cfg.idleLayer    = { resolveVehicleWavPath("valiant_engine_idle_elevenlabs.wav"),  450.0f,  780.0f, 2200.0f,  780.0f, 0.89f, 1.22f, 0.78f };
        cfg.lowLayer     = { resolveVehicleWavPath("valiant_engine_low_v8.wav"),           950.0f, 2250.0f, 3400.0f, 1650.0f, 0.82f, 1.26f, 0.68f };
        cfg.midLayer     = { resolveVehicleWavPath("valiant_engine_mid_v8.wav"),          2100.0f, 3650.0f, 5000.0f, 2900.0f, 0.84f, 1.25f, 0.70f };
        cfg.highLayer    = { resolveVehicleWavPath("valiant_engine_high_v8.wav"),         3600.0f, 5300.0f, 8000.0f, 4500.0f, 0.86f, 1.22f, 0.72f };
        cfg.exhaustLayer = { resolveVehicleWavPath("valiant_exhaust_load_v8.wav"),         600.0f, 3200.0f, 8000.0f, 2200.0f, 0.79f, 1.28f, 0.56f };

        cfg.tyreRollPath      = resolveVehicleWavPath("valiant_road_asphalt.wav");
        cfg.tyreScreechPath   = resolveVehicleWavPath("valiant_tire_skid_asphalt.wav");
        cfg.windPath          = resolveVehicleWavPath("valiant_wind.wav");
        cfg.brakePath         = resolveVehicleWavPath("valiant_brakes.wav");
        cfg.gearShiftPath     = resolveVehicleWavPath("valiant_gearshift.wav");
        cfg.indicatorTickPath = resolveVehicleWavPath("valiant_indicator_tick.wav");
        cfg.indicatorTockPath = resolveVehicleWavPath("valiant_indicator_tock.wav");
        cfg.handbrakePath     = resolveVehicleWavPath("valiant_handbrake.wav");
        cfg.engineStartPath   = resolveVehicleWavPath("valiant_startup.wav");

        cfg.enableExhaustOverrun = true;
        cfg.overrunMinRpm = 2200.0f;
        cfg.overrunThrottleDropThreshold = 0.28f;
        cfg.overrunVolume = 0.76f;
        cfg.exhaustPopFmodEvent.clear(); // Optional: set to "event:/Vehicles/ValiantGT/ExhaustPop" when authored in bank

        cfg.rpmSmoothRate = 16.0f;
        cfg.gainSmoothRate = 12.0f;
        cfg.enableProceduralFallback = true;
        cfg.sanitize();
        return cfg;
    }

    bool VehicleAudioConfig::saveToFile(const std::string& path, std::string* outError) const
    {
        std::ofstream os(path, std::ios::trunc);
        if (!os)
        {
            if (outError) *outError = "Cannot open audio config for writing: " + path;
            return false;
        }
        os << "# Horizon Engine Vehicle Audio Config (.hvaudio)\n";
        os << "[vehicle_audio]\n";
        os << "format_version=" << formatVersion << "\n";
        os << "profile_name=" << profileName << "\n";
        os << "master_volume=" << masterVolume << "\n";
        os << "engine_volume=" << engineVolume << "\n";
        os << "exhaust_volume=" << exhaustVolume << "\n";
        os << "tyre_volume=" << tyreVolume << "\n";
        os << "road_volume=" << roadVolume << "\n";
        os << "wind_volume=" << windVolume << "\n";
        os << "effects_volume=" << effectsVolume << "\n";
        os << "idle_rpm=" << idleRpm << "\n";
        os << "redline_rpm=" << redlineRpm << "\n";
        os << "enable_spatial=" << (enableSpatial ? 1 : 0) << "\n";
        os << "min_distance=" << minDistance << "\n";
        os << "max_distance=" << maxDistance << "\n";
        os << "enable_procedural_fallback=" << (enableProceduralFallback ? 1 : 0) << "\n";
        os << "clip_idle=" << idleLayer.clipPath << "\n";
        os << "clip_low=" << lowLayer.clipPath << "\n";
        os << "clip_mid=" << midLayer.clipPath << "\n";
        os << "clip_high=" << highLayer.clipPath << "\n";
        os << "clip_exhaust=" << exhaustLayer.clipPath << "\n";
        os << "clip_tyre_roll=" << tyreRollPath << "\n";
        os << "clip_tyre_screech=" << tyreScreechPath << "\n";
        os << "clip_wind=" << windPath << "\n";
        os << "clip_brake=" << brakePath << "\n";
        os << "clip_gear_shift=" << gearShiftPath << "\n";
        os << "clip_indicator_tick=" << indicatorTickPath << "\n";
        os << "clip_indicator_tock=" << indicatorTockPath << "\n";
        os << "clip_handbrake=" << handbrakePath << "\n";
        return os.good();
    }

    bool VehicleAudioConfig::loadFromFile(const std::string& path, std::string* outError)
    {
        std::ifstream is(path);
        if (!is)
        {
            if (outError) *outError = "Cannot open audio config: " + path;
            return false;
        }
        VehicleAudioConfig loaded;
        bool sawHeader = false;
        std::string line;
        while (std::getline(is, line))
        {
            const std::string t = trimStr(line);
            if (t.empty() || t[0] == '#') continue;
            if (t == "[vehicle_audio]") { sawHeader = true; continue; }
            const std::size_t eq = t.find('=');
            if (eq == std::string::npos) continue;
            const std::string k = trimStr(t.substr(0, eq));
            const std::string v = trimStr(t.substr(eq + 1));

            try
            {
                if (k == "format_version") loaded.formatVersion = std::stoi(v);
                else if (k == "profile_name") loaded.profileName = v;
                else if (k == "master_volume") loaded.masterVolume = std::stof(v);
                else if (k == "engine_volume") loaded.engineVolume = std::stof(v);
                else if (k == "exhaust_volume") loaded.exhaustVolume = std::stof(v);
                else if (k == "tyre_volume") loaded.tyreVolume = std::stof(v);
                else if (k == "road_volume") loaded.roadVolume = std::stof(v);
                else if (k == "wind_volume") loaded.windVolume = std::stof(v);
                else if (k == "effects_volume") loaded.effectsVolume = std::stof(v);
                else if (k == "idle_rpm") loaded.idleRpm = std::stof(v);
                else if (k == "redline_rpm") loaded.redlineRpm = std::stof(v);
                else if (k == "enable_spatial") loaded.enableSpatial = (v != "0" && v != "false");
                else if (k == "min_distance") loaded.minDistance = std::stof(v);
                else if (k == "max_distance") loaded.maxDistance = std::stof(v);
                else if (k == "enable_procedural_fallback") loaded.enableProceduralFallback = (v != "0" && v != "false");
                else if (k == "clip_idle") loaded.idleLayer.clipPath = v;
                else if (k == "clip_low") loaded.lowLayer.clipPath = v;
                else if (k == "clip_mid") loaded.midLayer.clipPath = v;
                else if (k == "clip_high") loaded.highLayer.clipPath = v;
                else if (k == "clip_exhaust") loaded.exhaustLayer.clipPath = v;
                else if (k == "clip_tyre_roll") loaded.tyreRollPath = v;
                else if (k == "clip_tyre_screech") loaded.tyreScreechPath = v;
                else if (k == "clip_wind") loaded.windPath = v;
                else if (k == "clip_brake") loaded.brakePath = v;
                else if (k == "clip_gear_shift") loaded.gearShiftPath = v;
                else if (k == "clip_indicator_tick") loaded.indicatorTickPath = v;
                else if (k == "clip_indicator_tock") loaded.indicatorTockPath = v;
                else if (k == "clip_handbrake") loaded.handbrakePath = v;
            }
            catch (...)
            {
                if (outError) *outError = "Invalid numeric value for key '" + k + "' in: " + path;
                return false;
            }
        }
        if (!sawHeader)
        {
            if (outError) *outError = "Missing [vehicle_audio] header in: " + path;
            return false;
        }
        loaded.sanitize();
        *this = std::move(loaded);
        return true;
    }

    float VehicleAudioController::evaluateLayerWeight(const VehicleEngineLayerConfig& layer, float rpm) noexcept
    {
        if (rpm <= layer.rpmMin || rpm >= layer.rpmMax) return 0.0f;
        if (rpm <= layer.rpmPeak)
        {
            const float span = std::max(1.0f, layer.rpmPeak - layer.rpmMin);
            const float t = std::clamp((rpm - layer.rpmMin) / span, 0.0f, 1.0f);
            return 0.5f - 0.5f * std::cos(t * 3.14159265f);
        }
        const float span = std::max(1.0f, layer.rpmMax - layer.rpmPeak);
        const float t = std::clamp((layer.rpmMax - rpm) / span, 0.0f, 1.0f);
        return 0.5f - 0.5f * std::cos(t * 3.14159265f);
    }

    void VehicleAudioController::ensureProceduralClip(AudioEngine& audio, const std::string& clipId, int kind)
    {
        if (audio.hasClip(clipId)) return;
        constexpr std::uint32_t kSr = 22050;
        std::vector<std::int16_t> pcm;
        std::uint32_t seed = 0x51A7u + static_cast<std::uint32_t>(kind * 131);

        // Cross-plane 90-degree American V8 firing-order loop synthesizer (4 pulses/rev, uneven bank modulation,
        // deep 0.5x sub-harmonic chest rumble, rich mid-range bark, warm soft saturation & header noise).
        auto synthV8Loop = [&](double fireHz, float subWeight, float bark2, float bark3, float bark4, float bark6,
                               float grit, float chopDepth, float chopHz, float drive, float outGain, float durSec) {
            const std::size_t n = static_cast<std::size_t>(durSec * kSr);
            pcm.resize(n);
            float lp = 0.0f;
            for (std::size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / kSr;
                // Uneven cross-plane bank pairing (1-8-4-3-6-5-7-2 creates characteristic burble).
                const float bankMod = static_cast<float>(
                    1.0 + 0.22 * std::sin(kTwoPi * (fireHz * 0.25) * t + 0.4)
                        + 0.14 * std::sin(kTwoPi * (fireHz * 0.50) * t + 1.1));
                const float camLope = (chopDepth > 0.0f)
                    ? static_cast<float>((1.0f - chopDepth) + chopDepth * (0.5f + 0.5f * std::sin(kTwoPi * chopHz * t)))
                    : 1.0f;
                // Sharpened cylinder-firing pulse envelope layered onto fundamental + harmonics
                const double phase = std::fmod(fireHz * t, 1.0);
                const float pulse = static_cast<float>(0.72 + 0.28 * std::exp(-phase * 4.5));

                double s = subWeight * std::sin(kTwoPi * (fireHz * 0.5) * t)
                         + 0.62 * std::sin(kTwoPi * fireHz * t)
                         + bark2 * std::sin(kTwoPi * fireHz * 2.0 * t + 0.25)
                         + bark3 * std::sin(kTwoPi * fireHz * 3.0 * t + 0.60)
                         + bark4 * std::sin(kTwoPi * fireHz * 4.0 * t + 0.90)
                         + bark6 * std::sin(kTwoPi * fireHz * 6.0 * t + 1.30);

                // Warm exhaust header/intake grit
                lp += (randFloat(seed) - lp) * 0.20f;
                float raw = static_cast<float>(s) * bankMod * camLope * pulse + lp * grit;
                // Tube-style soft saturation adds authentic metallic/header harmonics without digital harshness
                float sat = std::tanh(raw * drive);
                // Seamless cross-fade edges (first/last 20ms) so loop wrap never clicks
                const float edge = std::min(1.0f, static_cast<float>(std::min(i, n - 1 - i)) / (kSr * 0.020f));
                pcm[i] = toPcm16(sat * outGain * (0.85f + 0.15f * edge));
            }
        };

        auto synthNoiseLoop = [&](float lpAlpha, float hpAlpha, float gain, float durSec, float toneHz = 0.0f, float toneGain = 0.0f) {
            const std::size_t n = static_cast<std::size_t>(durSec * kSr);
            pcm.resize(n);
            float lp = 0.0f, prev = 0.0f;
            for (std::size_t i = 0; i < n; ++i)
            {
                const float w = randFloat(seed);
                lp += (w - lp) * lpAlpha;
                const float hp = lp - prev * hpAlpha;
                prev = lp;
                float s = hp * gain;
                if (toneHz > 0.0f)
                {
                    const double t = static_cast<double>(i) / kSr;
                    s += static_cast<float>(std::sin(kTwoPi * toneHz * t) + 0.45 * std::sin(kTwoPi * toneHz * 1.48 * t)) * toneGain;
                }
                pcm[i] = toPcm16(s);
            }
        };

        auto synthExhaustPop = [&](float durSec, float crackGain, float boomHz, float boomGain, float tailDecay) {
            const std::size_t n = static_cast<std::size_t>(durSec * kSr);
            pcm.resize(n);
            float lp = 0.0f, bpPrev = 0.0f;
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(kSr);
                const float noise = randFloat(seed);
                // Fast transient pressure crack
                const float crackEnv = std::exp(-t * 95.0f);
                lp += (noise - lp) * 0.45f;
                const float crack = (lp - bpPrev * 0.55f) * crackEnv * crackGain;
                bpPrev = lp;
                // Warm low-mid muffler boom
                const float boomFreq = boomHz * (0.65f + 0.35f * std::exp(-t * 28.0f));
                const float boomEnv = std::exp(-t * tailDecay);
                const float boom = static_cast<float>(std::sin(kTwoPi * boomFreq * t)) * boomEnv * boomGain;
                // Subtle after-rumble tail
                const float rumble = lp * std::exp(-t * (tailDecay * 0.72f)) * (boomGain * 0.48f);
                const float s = std::tanh((crack + boom + rumble) * 1.45f);
                pcm[i] = toPcm16(s * 0.82f);
            }
        };

        // Firing frequency for a 4-stroke V8 = (RPM / 60) * 4:
        //   780 RPM -> ~52 Hz, 1850 RPM -> ~123 Hz, 3450 RPM -> ~230 Hz, 5100 RPM -> ~340 Hz.
        switch (kind)
        {
        case kProcIdle:           synthV8Loop( 52.0, 0.52f, 0.46f, 0.28f, 0.16f, 0.06f, 0.24f, 0.28f, 6.5f, 1.45f, 0.68f, 1.6f); break;
        case kProcLow:            synthV8Loop(118.0, 0.46f, 0.50f, 0.34f, 0.22f, 0.08f, 0.18f, 0.08f, 4.0f, 1.55f, 0.70f, 1.4f); break;
        case kProcMid:            synthV8Loop(210.0, 0.36f, 0.52f, 0.38f, 0.26f, 0.12f, 0.16f, 0.00f, 0.0f, 1.65f, 0.72f, 1.2f); break;
        case kProcHigh:           synthV8Loop(310.0, 0.28f, 0.48f, 0.40f, 0.30f, 0.16f, 0.18f, 0.00f, 0.0f, 1.75f, 0.74f, 1.2f); break;
        case kProcExhaust:        synthV8Loop( 96.0, 0.58f, 0.56f, 0.32f, 0.20f, 0.10f, 0.30f, 0.14f, 5.2f, 1.80f, 0.66f, 1.4f); break;
        case kProcExhaustPopSoft: synthExhaustPop(0.11f, 0.65f, 125.0f, 0.48f, 36.0f); break;
        case kProcExhaustPopMed:  synthExhaustPop(0.16f, 0.85f,  98.0f, 0.64f, 26.0f); break;
        case kProcExhaustBang:    synthExhaustPop(0.24f, 1.10f,  76.0f, 0.86f, 18.0f); break;
        case kProcTyreRoll:       synthNoiseLoop(0.08f, 0.50f, 0.42f, 1.5f); break;
        case kProcTyreScreech:
        {
            // Phase 4.2 placeholder fix: filtered rubber-scrub noise with gentle low-mid body resonance
            // (replaces the harsh 1180/1746 Hz sustained whine). Still clearly marked as a procedural placeholder.
            const std::size_t n = static_cast<std::size_t>(1.6f * kSr);
            pcm.resize(n);
            float lp1 = 0.0f, lp2 = 0.0f, hpPrev = 0.0f;
            for (std::size_t i = 0; i < n; ++i)
            {
                const double t = static_cast<double>(i) / static_cast<double>(kSr);
                const float w = randFloat(seed);
                lp1 += (w - lp1) * 0.22f;
                lp2 += (lp1 - lp2) * 0.16f;
                const float bp = lp2 - hpPrev * 0.78f;
                hpPrev = lp2;
                const float mod = static_cast<float>(0.80 + 0.20 * std::sin(kTwoPi * 3.1 * t) * std::sin(kTwoPi * 0.85 * t));
                const float subtleBody = static_cast<float>(std::sin(kTwoPi * 680.0 * t + 0.35 * std::sin(kTwoPi * 5.2 * t))) * 0.055f;
                const float sample = (bp * 0.58f + subtleBody) * mod * 0.55f;
                pcm[i] = toPcm16(sample);
            }
            break;
        }
        case kProcWind:        synthNoiseLoop(0.05f, 0.35f, 0.36f, 1.8f); break;
        case kProcBrake:       synthNoiseLoop(0.45f, 0.90f, 0.16f, 0.8f, 1950.0f, 0.06f); break;
        case kProcGearShift:
        {
            const std::size_t n = static_cast<std::size_t>(0.11f * kSr);
            pcm.resize(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / kSr;
                const float env = std::exp(-t * 28.0f);
                const float f = 140.0f - 70.0f * (t / 0.11f);
                pcm[i] = toPcm16((static_cast<float>(std::sin(kTwoPi * f * t)) * 0.55f + randFloat(seed) * 0.2f) * env);
            }
            break;
        }
        case kProcIndTick:
        case kProcIndTock:
        {
            const std::size_t n = static_cast<std::size_t>(0.032f * kSr);
            pcm.resize(n);
            const float freq = (kind == kProcIndTick) ? 1480.0f : 1120.0f;
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / kSr;
                const float env = std::exp(-t * 145.0f);
                pcm[i] = toPcm16((static_cast<float>(std::sin(kTwoPi * freq * t)) * 0.55f + randFloat(seed) * 0.18f) * env);
            }
            break;
        }
        case kProcHandbrake:
        {
            const std::size_t n = static_cast<std::size_t>(0.14f * kSr);
            pcm.resize(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / kSr;
                const float ratchet = (std::fmod(t, 0.032f) < 0.012f) ? 1.0f : 0.25f;
                const float env = std::exp(-t * 18.0f) * ratchet;
                pcm[i] = toPcm16((static_cast<float>(std::sin(kTwoPi * 720.0f * t)) * 0.35f + randFloat(seed) * 0.35f) * env);
            }
            break;
        }
        case kProcEngineStart:
        {
            const std::size_t n = static_cast<std::size_t>(0.55f * kSr);
            pcm.resize(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                const float t = static_cast<float>(i) / kSr;
                const float env = std::sin(std::clamp(t / 0.55f, 0.0f, 1.0f) * 3.14159265f);
                const float f = 42.0f + 110.0f * (t / 0.55f);
                pcm[i] = toPcm16(static_cast<float>(std::sin(kTwoPi * f * t) + 0.4 * std::sin(kTwoPi * f * 2.0 * t)) * env * 0.35f);
            }
            break;
        }
        default: break;
        }

        if (!pcm.empty())
        {
            const auto wav = AudioEngine::buildWavBytes(pcm, kSr, 1);
            audio.loadWavMemory(clipId, wav, nullptr);
        }
    }

    std::string VehicleAudioController::registerOrLoadClip(
        AudioEngine& audio,
        const std::string& clipId,
        const std::string& externalPath,
        int proceduralKind,
        std::size_t& outLoaded,
        std::size_t& outMissing)
    {
        if (!externalPath.empty())
        {
            std::string err;
            if (audio.loadAudioFile(clipId, externalPath, &err))
            {
                state.usingRealWavAssets = true;
                ++outLoaded;
                return clipId;
            }
            ++outMissing;
            if (!config.enableProceduralFallback) return {};
        }

        if (config.enableProceduralFallback)
        {
            ensureProceduralClip(audio, clipId, proceduralKind);
            if (audio.hasClip(clipId))
            {
                state.usingProceduralPlaceholders = true;
                ++outLoaded;
                return clipId;
            }
        }
        ++outMissing;
        return {};
    }

    VoiceHandle VehicleAudioController::startPersistentLoop(AudioEngine& audio, const std::string& clipId, const Vec3& pos)
    {
        if (clipId.empty()) return kInvalidVoiceHandle;
        if (config.enableSpatial)
            return audio.playClip3D(clipId, pos, 0.0f, AudioChannel::SFX, 1.0f, true, config.minDistance, config.maxDistance);
        return audio.playClipEx(clipId, 0.0f, AudioChannel::SFX, 1.0f, true);
    }

    bool VehicleAudioController::bind(AudioEngine& audio, const VehicleAudioConfig& cfg, std::string* outWarning)
    {
        unbind(audio);
        if (!audio.isInitialized())
        {
            if (outWarning) *outWarning = "AudioEngine is not initialized.";
            return false;
        }

        config = cfg;
        config.sanitize();
        state = VehicleAudioState{};
        clipPrefix = "veh_audio_" + std::to_string(gVehicleAudioInstanceSeq.fetch_add(1)) + "_";

        std::size_t loaded = 0, missing = 0;
        const std::string cIdle    = registerOrLoadClip(audio, clipPrefix + "idle",    config.idleLayer.clipPath,    kProcIdle,        loaded, missing);
        const std::string cLow     = registerOrLoadClip(audio, clipPrefix + "low",     config.lowLayer.clipPath,     kProcLow,         loaded, missing);
        const std::string cMid     = registerOrLoadClip(audio, clipPrefix + "mid",     config.midLayer.clipPath,     kProcMid,         loaded, missing);
        const std::string cHigh    = registerOrLoadClip(audio, clipPrefix + "high",    config.highLayer.clipPath,    kProcHigh,        loaded, missing);
        const std::string cExhaust = registerOrLoadClip(audio, clipPrefix + "exhaust", config.exhaustLayer.clipPath, kProcExhaust,     loaded, missing);
        const std::string cRoll    = registerOrLoadClip(audio, clipPrefix + "roll",    config.tyreRollPath,          kProcTyreRoll,    loaded, missing);
        const std::string cScreech = registerOrLoadClip(audio, clipPrefix + "screech", config.tyreScreechPath,       kProcTyreScreech, loaded, missing);
        const std::string cWind    = registerOrLoadClip(audio, clipPrefix + "wind",    config.windPath,              kProcWind,        loaded, missing);
        const std::string cBrake   = registerOrLoadClip(audio, clipPrefix + "brake",   config.brakePath,             kProcBrake,       loaded, missing);

        gearShiftClip      = registerOrLoadClip(audio, clipPrefix + "shift",      config.gearShiftPath,      kProcGearShift,      loaded, missing);
        indicatorTickClip  = registerOrLoadClip(audio, clipPrefix + "ind_tick",   config.indicatorTickPath,  kProcIndTick,        loaded, missing);
        indicatorTockClip  = registerOrLoadClip(audio, clipPrefix + "ind_tock",   config.indicatorTockPath,  kProcIndTock,        loaded, missing);
        handbrakeClip      = registerOrLoadClip(audio, clipPrefix + "handbrake",  config.handbrakePath,      kProcHandbrake,      loaded, missing);
        engineStartClip    = registerOrLoadClip(audio, clipPrefix + "start",      config.engineStartPath,    kProcEngineStart,    loaded, missing);
        exhaustPopSoftClip = registerOrLoadClip(audio, clipPrefix + "pop_soft",   config.exhaustPopSoftPath, kProcExhaustPopSoft, loaded, missing);
        exhaustPopMedClip  = registerOrLoadClip(audio, clipPrefix + "pop_med",    config.exhaustPopMedPath,  kProcExhaustPopMed,  loaded, missing);
        exhaustBangClip    = registerOrLoadClip(audio, clipPrefix + "pop_bang",   config.exhaustBangPath,    kProcExhaustBang,    loaded, missing);

        state.loadedResourceCount = loaded;
        state.missingResourceCount = missing;

        const Vec3 zero{};
        loopVoices[kIdle]        = startPersistentLoop(audio, cIdle, zero);
        loopVoices[kLow]         = startPersistentLoop(audio, cLow, zero);
        loopVoices[kMid]         = startPersistentLoop(audio, cMid, zero);
        loopVoices[kHigh]        = startPersistentLoop(audio, cHigh, zero);
        loopVoices[kExhaust]     = startPersistentLoop(audio, cExhaust, zero);
        loopVoices[kTyreRoll]    = startPersistentLoop(audio, cRoll, zero);
        loopVoices[kTyreScreech] = startPersistentLoop(audio, cScreech, zero);
        loopVoices[kWind]        = startPersistentLoop(audio, cWind, zero);
        loopVoices[kBrake]       = startPersistentLoop(audio, cBrake, zero);

        prevRpm = config.idleRpm;
        prevGear = 1;
        prevGearInit = false;
        prevIndicatorBlink = false;
        prevHandbrake = false;
        playedStart = false;
        resetOverrunState();
        state.smoothedRpm = config.idleRpm;
        state.bound = true;

        if (missing > 0 && outWarning)
            *outWarning = "One or more vehicle audio clips failed to load (" + std::to_string(missing) + ").";
        return true;
    }

    void VehicleAudioController::unbind(AudioEngine& audio) noexcept
    {
        for (auto& vh : loopVoices)
        {
            if (vh != kInvalidVoiceHandle)
            {
                audio.stopVoice(vh);
                vh = kInvalidVoiceHandle;
            }
        }
        state.bound = false;
        state.activeVoiceCount = 0;
    }

    void VehicleAudioController::setMasterVolume(float volume) noexcept
    {
        config.masterVolume = std::clamp(std::isfinite(volume) ? volume : 0.72f, 0.0f, 1.5f);
    }

    void VehicleAudioController::resetOverrunState() noexcept
    {
        prevRawThrottle = 0.0f;
        overrunTimer = 0.0f;
        overrunNextPopTimer = 0.0f;
        overrunCooldown = 0.0f;
        overrunPopsRemaining = 0;
        overrunRng = 0x19820808u;
        state.exhaustPopTriggeredThisFrame = false;
        state.lastExhaustPopIntensity = 0.0f;
    }

    void VehicleAudioController::updateExhaustOverrun(
        float rawRpm,
        float rawThr,
        bool gearUpshift,
        float dt,
        bool& outPop,
        bool& outBang,
        float& outIntensity
    ) noexcept
    {
        outPop = false;
        outBang = false;
        outIntensity = 0.0f;
        state.exhaustPopTriggeredThisFrame = false;
        state.lastExhaustPopIntensity = std::max(0.0f, state.lastExhaustPopIntensity - dt * 5.0f);

        if (!config.enableExhaustOverrun || state.muted || state.paused)
        {
            prevRawThrottle = rawThr;
            overrunTimer = 0.0f;
            overrunPopsRemaining = 0;
            return;
        }

        const float thrDrop = prevRawThrottle - rawThr;
        prevRawThrottle = rawThr;
        if (overrunCooldown > 0.0f) overrunCooldown -= dt;

        // 1. Sharp full-throttle upshift exhaust crack (occasional, above mid RPM).
        if (gearUpshift && rawRpm > config.overrunMinRpm * 1.25f && overrunCooldown <= 0.0f)
        {
            const float r = static_cast<float>(nextRand(overrunRng) >> 8) / 16777216.0f;
            if (r < 0.72f)
            {
                outPop = true;
                outBang = (rawRpm > config.redlineRpm * 0.78f && r < 0.30f);
                outIntensity = outBang ? 0.92f : 0.62f;
                overrunCooldown = 0.24f;
                state.exhaustPopTriggeredThisFrame = true;
                state.lastExhaustPopIntensity = outIntensity;
                ++state.exhaustPopEventCount;
                if (outBang) ++state.exhaustBangEventCount;
                return;
            }
        }

        // 2. Throttle lift-off overrun detection (occasional crackle/pop/bang sequence).
        if (thrDrop >= config.overrunThrottleDropThreshold && rawThr < 0.14f && rawRpm >= config.overrunMinRpm && overrunCooldown <= 0.0f)
        {
            const float r = static_cast<float>(nextRand(overrunRng) >> 8) / 16777216.0f;
            const float rpmFrac = std::clamp((rawRpm - config.overrunMinRpm) / std::max(600.0f, config.redlineRpm - config.overrunMinRpm), 0.0f, 1.0f);
            // Only trigger on ~65-90% of lift-offs depending on RPM so pops feel organic, not robotic.
            if (r < 0.60f + 0.30f * rpmFrac)
            {
                overrunTimer = 0.42f + 0.55f * rpmFrac;
                overrunPopsRemaining = 1 + static_cast<int>(r * 2.5f + rpmFrac * 1.2f);
                overrunPopsRemaining = std::clamp(overrunPopsRemaining, 1, 3);
                overrunNextPopTimer = 0.05f + 0.09f * (1.0f - r);
                overrunCooldown = 0.30f;
            }
        }

        // Cancel active overrun cleanly if driver gets back on throttle or RPM drops low.
        if (rawThr > 0.22f || rawRpm < config.overrunMinRpm * 0.85f)
        {
            overrunTimer = 0.0f;
            overrunPopsRemaining = 0;
            return;
        }

        if (overrunTimer > 0.0f && overrunPopsRemaining > 0)
        {
            overrunTimer -= dt;
            overrunNextPopTimer -= dt;
            if (overrunNextPopTimer <= 0.0f)
            {
                const float r = static_cast<float>(nextRand(overrunRng) >> 8) / 16777216.0f;
                const float rpmFrac = std::clamp((rawRpm - config.overrunMinRpm) / std::max(600.0f, config.redlineRpm - config.overrunMinRpm), 0.0f, 1.0f);
                outPop = true;
                outBang = (rpmFrac > 0.48f && r < (0.28f + 0.25f * rpmFrac));
                outIntensity = outBang ? (0.80f + 0.20f * rpmFrac) : (0.38f + 0.34f * r);
                --overrunPopsRemaining;
                overrunNextPopTimer = 0.11f + 0.17f * r;
                state.exhaustPopTriggeredThisFrame = true;
                state.lastExhaustPopIntensity = outIntensity;
                ++state.exhaustPopEventCount;
                if (outBang) ++state.exhaustBangEventCount;
            }
        }
    }

    void VehicleAudioController::update(AudioEngine& audio, const VehicleAudioInputs& inputs, float deltaTime) noexcept
    {
        if (!state.bound || !audio.isInitialized()) return;
        const float dt = std::clamp(std::isfinite(deltaTime) ? deltaTime : 0.0f, 0.0f, 0.1f);

        const float rawRpm = std::clamp(std::isfinite(inputs.engineRpm) ? inputs.engineRpm : config.idleRpm,
                                        400.0f, config.redlineRpm * 1.15f);
        const float rawThr = std::clamp(std::isfinite(inputs.throttle) ? inputs.throttle : 0.0f, 0.0f, 1.0f);
        const float rawBrk = std::clamp(std::isfinite(inputs.brake) ? inputs.brake : 0.0f, 0.0f, 1.0f);
        const float rawSpd = std::max(0.0f, std::isfinite(inputs.speedMs) ? inputs.speedMs : 0.0f);
        const float rawSat = std::clamp(std::isfinite(inputs.maxTractionSaturation) ? inputs.maxTractionSaturation : 0.0f, 0.0f, 3.0f);

        const float rpmDeltaRate = (dt > 1e-5f) ? ((rawRpm - prevRpm) / dt) : 0.0f;
        prevRpm = rawRpm;
        state.isAccelerating = (rawThr > 0.08f && rpmDeltaRate > -80.0f);

        const float targetLoad = (inputs.engineLoad >= 0.0f)
            ? std::clamp(inputs.engineLoad, 0.0f, 1.0f)
            : std::clamp(rawThr * 0.78f + (state.isAccelerating ? 0.22f : -0.10f) + (rawRpm / config.redlineRpm) * 0.18f, 0.05f, 1.0f);

        state.smoothedRpm = smoothExp(state.smoothedRpm, rawRpm, config.rpmSmoothRate, dt);
        state.smoothedThrottle = smoothExp(state.smoothedThrottle, rawThr, config.gainSmoothRate, dt);
        state.smoothedLoad = smoothExp(state.smoothedLoad, targetLoad, config.gainSmoothRate, dt);
        state.smoothedSpeedMs = smoothExp(state.smoothedSpeedMs, rawSpd, config.gainSmoothRate, dt);
        state.smoothedSaturation = smoothExp(state.smoothedSaturation, rawSat, config.gainSmoothRate * 1.2f, dt);
        state.activeSurface = inputs.surfaceType;

        if (!playedStart && !engineStartClip.empty() && !state.muted)
        {
            playedStart = true;
            audio.playClipEx(engineStartClip, config.masterVolume * config.effectsVolume * 0.45f, AudioChannel::SFX, 1.0f, false);
        }

        // 1. Engine RPM layers + smooth cosine crossfade + load/accel-decel response
        const VehicleEngineLayerConfig* layers[4] = {
            &config.idleLayer, &config.lowLayer, &config.midLayer, &config.highLayer
        };
        static const char* kLayerNames[4] = { "Idle", "Low", "Mid", "High" };

        const float muteMul = (state.muted || state.paused) ? 0.0f : config.masterVolume;
        const float loadGain = 0.62f + 0.42f * state.smoothedLoad + (state.isAccelerating ? 0.10f : -0.06f);
        float maxW = -1.0f;
        int domIdx = 0;
        float sumEngVol = 0.0f;
        float domPitch = 1.0f;

        for (int i = 0; i < 4; ++i)
        {
            const float w = evaluateLayerWeight(*layers[i], state.smoothedRpm);
            state.layerWeights[static_cast<std::size_t>(i)] = w;
            if (w > maxW) { maxW = w; domIdx = i; }
            const float p = std::clamp(state.smoothedRpm / std::max(100.0f, layers[i]->basePitchRpm),
                                       layers[i]->minPitch, layers[i]->maxPitch);
            const float vol = std::clamp(w * layers[i]->baseVolume * loadGain * config.engineVolume * muteMul, 0.0f, 1.0f);
            state.layerVolumes[static_cast<std::size_t>(i)] = vol;
            if (i == domIdx) domPitch = p;
            sumEngVol += vol;
            const VoiceHandle vh = loopVoices[i];
            if (vh != kInvalidVoiceHandle)
            {
                audio.setVoicePitch(vh, p);
                audio.setVoiceVolume(vh, vol);
            }
        }
        state.activeLayerName = kLayerNames[domIdx];
        state.enginePitch = domPitch;
        state.engineVolume = std::min(1.0f, sumEngVol);

        // 2. Exhaust layer (responds smoothly to RPM, throttle & accel/decel overrun)
        const float exW = evaluateLayerWeight(config.exhaustLayer, state.smoothedRpm);
        const float exPitch = std::clamp(state.smoothedRpm / std::max(100.0f, config.exhaustLayer.basePitchRpm),
                                         config.exhaustLayer.minPitch, config.exhaustLayer.maxPitch);
        const float exGain = exW * config.exhaustLayer.baseVolume * (0.48f + 0.56f * state.smoothedThrottle)
                           * config.exhaustVolume * muteMul;
        state.exhaustVolume = std::clamp(exGain, 0.0f, 1.0f);
        state.layerVolumes[4] = state.exhaustVolume;
        if (loopVoices[kExhaust] != kInvalidVoiceHandle)
        {
            audio.setVoicePitch(loopVoices[kExhaust], exPitch);
            audio.setVoiceVolume(loopVoices[kExhaust], state.exhaustVolume);
        }

        // 3. Tyre rolling + surface-aware noise + progressive slip squeal (strictly telemetry-driven!)
        float surfRoll = 1.0f, surfScreech = 1.0f;
        surfaceAudioFactors(inputs.surfaceType, surfRoll, surfScreech);
        state.surfaceRollScale = surfRoll;
        state.surfaceScreechScale = surfScreech;

        const bool grounded = (inputs.groundedWheelCount > 0);
        const float speedNorm = std::clamp((state.smoothedSpeedMs * 3.6f) / config.maxSpeedKmh, 0.0f, 1.0f);
        const float rollVol = grounded ? std::clamp(speedNorm * 0.65f * surfRoll * config.roadVolume * muteMul, 0.0f, 0.85f) : 0.0f;
        const float rollPitch = std::clamp(0.65f + speedNorm * 0.95f, 0.5f, 1.8f);
        state.tyreRollVolume = rollVol;
        state.roadVolume = rollVol;
        if (loopVoices[kTyreRoll] != kInvalidVoiceHandle)
        {
            audio.setVoicePitch(loopVoices[kTyreRoll], rollPitch);
            audio.setVoiceVolume(loopVoices[kTyreRoll], rollVol);
        }

        // Smooth progressive ramp from actual slip/saturation (never sudden threshold, never steering-only!)
        const float satLinear = std::clamp((state.smoothedSaturation - 0.62f) / 0.90f, 0.0f, 1.0f);
        const float satFactor = satLinear * (0.45f + 0.55f * satLinear);
        const float speedGate = std::clamp((state.smoothedSpeedMs - 1.5f) / 4.5f, 0.0f, 1.0f);
        const float screechVol = grounded ? std::clamp(satFactor * speedGate * surfScreech * config.tyreVolume * 0.58f * muteMul, 0.0f, 0.48f) : 0.0f;
        state.tyreScreechVolume = screechVol;
        if (loopVoices[kTyreScreech] != kInvalidVoiceHandle)
        {
            audio.setVoicePitch(loopVoices[kTyreScreech], 0.92f + satFactor * 0.14f);
            audio.setVoiceVolume(loopVoices[kTyreScreech], screechVol);
        }

        // 4. Subtle wind rush at higher speed
        const float windNorm = std::clamp((state.smoothedSpeedMs - 10.0f) / 36.0f, 0.0f, 1.0f);
        state.windVolume = std::clamp(windNorm * windNorm * config.windVolume * muteMul, 0.0f, 0.6f);
        if (loopVoices[kWind] != kInvalidVoiceHandle)
        {
            audio.setVoicePitch(loopVoices[kWind], 0.75f + windNorm * 0.65f);
            audio.setVoiceVolume(loopVoices[kWind], state.windVolume);
        }

        // 5. Brake friction sound (active only when braking while moving!)
        const float brkMove = std::clamp((state.smoothedSpeedMs - 1.0f) / 6.0f, 0.0f, 1.0f);
        state.brakeVolume = (grounded && rawBrk > 0.08f) ? std::clamp(rawBrk * brkMove * config.effectsVolume * 0.45f * muteMul, 0.0f, 0.6f) : 0.0f;
        if (loopVoices[kBrake] != kInvalidVoiceHandle)
        {
            audio.setVoicePitch(loopVoices[kBrake], 0.90f + brkMove * 0.25f);
            audio.setVoiceVolume(loopVoices[kBrake], state.brakeVolume);
        }

        // 6. One-shot gear shift event (strictly on actual gear change!)
        bool gearUpshift = false;
        if (!prevGearInit)
        {
            prevGear = inputs.currentGear;
            prevGearInit = true;
        }
        else if (inputs.currentGear != prevGear)
        {
            gearUpshift = (inputs.currentGear > prevGear && prevGear >= 1);
            prevGear = inputs.currentGear;
            ++state.gearShiftEventCount;
            if (!gearShiftClip.empty() && !state.muted && !state.paused)
                audio.playClipEx(gearShiftClip, config.effectsVolume * muteMul * 0.65f, AudioChannel::SFX, 1.0f, false);
        }
        state.lastGear = inputs.currentGear;

        // 6b. Phase 11: Deterministic exhaust overrun pops & bangs (lift-off & full-throttle upshift)
        {
            bool popNow = false, bangNow = false;
            float popIntensity = 0.0f;
            updateExhaustOverrun(rawRpm, rawThr, gearUpshift, dt, popNow, bangNow, popIntensity);
            if (popNow)
            {
                const std::string& pClip = bangNow ? exhaustBangClip : (popIntensity > 0.55f ? exhaustPopMedClip : exhaustPopSoftClip);
                if (!pClip.empty())
                {
                    const float pPitch = 0.90f + 0.22f * (static_cast<float>(nextRand(overrunRng) >> 8) / 16777216.0f);
                    const float pVol = std::clamp(config.overrunVolume * popIntensity * muteMul, 0.0f, 0.95f);
                    audio.playClipEx(pClip, pVol, AudioChannel::SFX, pPitch, false);
                }
            }
        }

        // 7. Handbrake engage edge event
        if (inputs.handbrakeActive && !prevHandbrake)
        {
            ++state.handbrakeEventCount;
            if (!handbrakeClip.empty() && !state.muted)
                audio.playClipEx(handbrakeClip, config.effectsVolume * muteMul * 0.55f, AudioChannel::SFX, 1.0f, false);
        }
        prevHandbrake = inputs.handbrakeActive;

        // 8. Indicator tick/tock synchronized strictly to Phase 3 lighting oscillator (NO second timer!)
        if (inputs.indicatorActive)
        {
            if (inputs.indicatorBlinkOn != prevIndicatorBlink)
            {
                const std::string& cid = inputs.indicatorBlinkOn ? indicatorTickClip : indicatorTockClip;
                ++state.indicatorClickCount;
                if (!cid.empty() && !state.muted)
                    audio.playClipEx(cid, config.effectsVolume * muteMul * 0.42f, AudioChannel::UI, 1.0f, false);
            }
            prevIndicatorBlink = inputs.indicatorBlinkOn;
        }
        else
        {
            prevIndicatorBlink = false;
        }

        // 9. Update 3D spatial source positions (engine front vs exhaust rear)
        if (config.enableSpatial)
        {
            const Vec3 fwd = inputs.vehicleForward.normalized();
            const Vec3 right = fwd.cross(Vec3(0.0f, 1.0f, 0.0f)).normalized();
            const Vec3 engPos = inputs.vehiclePosition + right * config.engineOffsetLocal.x
                              + Vec3(0.0f, config.engineOffsetLocal.y, 0.0f) - fwd * config.engineOffsetLocal.z;
            const Vec3 exhPos = inputs.vehiclePosition + right * config.exhaustOffsetLocal.x
                              + Vec3(0.0f, config.exhaustOffsetLocal.y, 0.0f) - fwd * config.exhaustOffsetLocal.z;
            for (int i = kIdle; i <= kHigh; ++i)
                if (loopVoices[i] != kInvalidVoiceHandle) audio.setVoicePosition(loopVoices[i], engPos);
            if (loopVoices[kExhaust] != kInvalidVoiceHandle) audio.setVoicePosition(loopVoices[kExhaust], exhPos);
            for (int i = kTyreRoll; i <= kBrake; ++i)
                if (loopVoices[i] != kInvalidVoiceHandle) audio.setVoicePosition(loopVoices[i], inputs.vehiclePosition);
        }

        // Count active voices owned by this vehicle controller
        std::size_t activeCount = 0;
        for (const auto vh : loopVoices)
            if (vh != kInvalidVoiceHandle && audio.isVoicePlaying(vh)) ++activeCount;
        state.activeVoiceCount = activeCount;

        // Keep backend-independent parameter snapshot in sync for diagnostics & tests.
        lastParams.rpm = state.smoothedRpm;
        lastParams.engineLoad = state.smoothedLoad;
        lastParams.throttle = state.smoothedThrottle;
        lastParams.gear = inputs.currentGear;
        lastParams.speedKmh = state.smoothedSpeedMs * 3.6f;
        lastParams.slipAngleDeg = std::max(0.0f, std::isfinite(inputs.maxWheelSlipAngleDeg) ? inputs.maxWheelSlipAngleDeg : 0.0f);
        lastParams.slipAmount = state.smoothedSaturation;
        lastParams.surfaceType = static_cast<int>(inputs.surfaceType);
        lastParams.brakeAmount = rawBrk;
        lastParams.cameraDistance = std::max(0.0f, std::isfinite(inputs.cameraDistance) ? inputs.cameraDistance : 7.0f);
        lastParams.screechIntensity = satFactor * speedGate;
        lastParams.rollIntensity = grounded ? speedNorm * surfRoll : 0.0f;
        lastParams.windIntensity = windNorm;
    }

    bool VehicleAudioController::bindBackend(IAudioBackend& backend, const VehicleAudioConfig& cfg, std::string* outWarning)
    {
        return bindBackend(backend, cfg, VehicleAudioEventPaths{}, outWarning);
    }

    bool VehicleAudioController::bindBackend(
        IAudioBackend& backend,
        const VehicleAudioConfig& cfg,
        const VehicleAudioEventPaths& paths,
        std::string* outWarning)
    {
        unbindBackend(backend);
        if (!backend.isInitialized())
        {
            if (outWarning) *outWarning = "Audio backend is not initialized.";
            return false;
        }
        config = cfg;
        config.sanitize();
        backendPaths = paths;
        state = VehicleAudioState{};
        lastParams = VehicleAudioParameters{};

        const char* kPaths[6] = {
            backendPaths.engine,
            backendPaths.exhaust,
            backendPaths.road,
            backendPaths.tireSkid,
            backendPaths.wind,
            backendPaths.brakes
        };

        std::size_t loaded = 0, missing = 0;
        std::string lastErr;
        for (std::size_t i = 0; i < 6; ++i)
        {
            if (!kPaths[i] || kPaths[i][0] == '\0')
            {
                backendLoopEvents[i] = kInvalidAudioEventHandle;
                continue;
            }
            std::string err;
            const AudioEventHandle h = backend.createEventInstance(kPaths[i], &err);
            backendLoopEvents[i] = h;
            if (h != kInvalidAudioEventHandle)
            {
                backend.startEvent(h);
                ++loaded;
            }
            else
            {
                ++missing;
                if (!err.empty()) lastErr = err;
            }
        }

        prevRpm = config.idleRpm;
        prevGear = 1;
        prevGearInit = false;
        prevIndicatorBlink = false;
        prevHandbrake = false;
        prevEngineOn = true;
        prevEngineOnInit = false;
        stableSurface = SurfaceMaterialType::DryAsphalt;
        candidateSurface = SurfaceMaterialType::DryAsphalt;
        candidateSurfaceTimer = 0.0f;
        surfaceInitialized = false;
        state.smoothedRpm = config.idleRpm;
        state.loadedResourceCount = loaded;
        state.missingResourceCount = missing;
        state.bound = (loaded > 0);
        backendBound = true;
        exhaustPopEventAvailable = false;
        if (!config.exhaustPopFmodEvent.empty())
        {
            std::string popErr;
            const AudioEventHandle probeH = backend.createEventInstance(config.exhaustPopFmodEvent, &popErr);
            if (probeH != kInvalidAudioEventHandle)
            {
                backend.releaseEvent(probeH);
                exhaustPopEventAvailable = true;
            }
        }

        if (missing > 0 && outWarning)
        {
            *outWarning = "Vehicle backend events missing (" + std::to_string(missing) + ")" +
                          (lastErr.empty() ? "." : ": " + lastErr);
        }
        return loaded > 0;
    }

    void VehicleAudioController::unbindBackend(IAudioBackend& backend) noexcept
    {
        if (!backendBound) return;
        for (auto& h : backendLoopEvents)
        {
            if (h != kInvalidAudioEventHandle)
            {
                backend.stopEvent(h, false);
                backend.releaseEvent(h);
                h = kInvalidAudioEventHandle;
            }
        }
        backendBound = false;
        state.bound = false;
        state.activeVoiceCount = 0;
    }

    void VehicleAudioController::updateBackend(IAudioBackend& backend, const VehicleAudioInputs& inputs, float deltaTime) noexcept
    {
        if (!backendBound || !backend.isInitialized()) return;
        const float dt = std::clamp(std::isfinite(deltaTime) ? deltaTime : 0.0f, 0.0f, 0.1f);

        const float rawRpm = std::clamp(std::isfinite(inputs.engineRpm) ? inputs.engineRpm : config.idleRpm,
                                        0.0f, config.redlineRpm * 1.15f);
        const float rawThr = std::clamp(std::isfinite(inputs.throttle) ? inputs.throttle : 0.0f, 0.0f, 1.0f);
        const float rawBrk = std::clamp(std::isfinite(inputs.brake) ? inputs.brake : 0.0f, 0.0f, 1.0f);
        const float rawSpd = std::max(0.0f, std::isfinite(inputs.speedMs) ? inputs.speedMs : 0.0f);
        const float rawSat = std::clamp(std::isfinite(inputs.maxTractionSaturation) ? inputs.maxTractionSaturation : 0.0f, 0.0f, 3.0f);
        const float rawTireLoad = std::clamp(std::isfinite(inputs.tireLoad) ? inputs.tireLoad : 0.5f, 0.0f, 1.0f);

        const float rpmDeltaRate = (dt > 1e-5f) ? ((rawRpm - prevRpm) / dt) : 0.0f;
        prevRpm = rawRpm;
        state.isAccelerating = (rawThr > 0.08f && rpmDeltaRate > -80.0f);

        const float targetLoad = (inputs.engineLoad >= 0.0f)
            ? std::clamp(inputs.engineLoad, 0.0f, 1.0f)
            : std::clamp(rawThr * 0.78f + (state.isAccelerating ? 0.22f : -0.10f) + (rawRpm / config.redlineRpm) * 0.18f, 0.05f, 1.0f);

        state.smoothedRpm = smoothExp(state.smoothedRpm, rawRpm, config.rpmSmoothRate, dt);
        state.smoothedThrottle = smoothExp(state.smoothedThrottle, rawThr, config.gainSmoothRate, dt);
        state.smoothedLoad = smoothExp(state.smoothedLoad, targetLoad, config.gainSmoothRate, dt);
        state.smoothedSpeedMs = smoothExp(state.smoothedSpeedMs, rawSpd, config.gainSmoothRate, dt);
        state.smoothedSaturation = smoothExp(state.smoothedSaturation, rawSat, config.gainSmoothRate * 1.2f, dt);

        // Surface hysteresis (0.16s dwell) prevents rapid Asphalt<->Dirt chatter when grazing road edges.
        if (!surfaceInitialized)
        {
            stableSurface = inputs.surfaceType;
            candidateSurface = inputs.surfaceType;
            candidateSurfaceTimer = 0.0f;
            surfaceInitialized = true;
        }
        else if (inputs.surfaceType == stableSurface)
        {
            candidateSurface = stableSurface;
            candidateSurfaceTimer = 0.0f;
        }
        else if (inputs.surfaceType != candidateSurface)
        {
            candidateSurface = inputs.surfaceType;
            candidateSurfaceTimer = dt;
        }
        else
        {
            candidateSurfaceTimer += dt;
            if (candidateSurfaceTimer >= 0.16f)
            {
                stableSurface = candidateSurface;
                candidateSurfaceTimer = 0.0f;
            }
        }
        state.activeSurface = stableSurface;

        float surfRoll = 1.0f, surfScreech = 1.0f;
        surfaceAudioFactors(stableSurface, surfRoll, surfScreech);
        const bool grounded = (inputs.groundedWheelCount > 0);
        const float speedNorm = std::clamp((state.smoothedSpeedMs * 3.6f) / config.maxSpeedKmh, 0.0f, 1.0f);
        const float satLinear = std::clamp((state.smoothedSaturation - 0.62f) / 0.90f, 0.0f, 1.0f);
        const float satFactor = satLinear * (0.45f + 0.55f * satLinear);
        const float speedGate = std::clamp((state.smoothedSpeedMs - 1.5f) / 4.5f, 0.0f, 1.0f);
        const float windNorm = std::clamp((state.smoothedSpeedMs - 10.0f) / 36.0f, 0.0f, 1.0f);

        // Map Horizon SurfaceMaterialType -> FMOD discrete SurfaceType (0=DryAsphalt, 1=WetAsphalt, 2=Gravel, 3=Grass, 4=Dirt)
        const int surfIdx = static_cast<int>(stableSurface);

        lastParams = VehicleAudioParameters{};
        lastParams.rpm = state.smoothedRpm;
        lastParams.engineLoad = state.smoothedLoad;
        lastParams.throttle = state.smoothedThrottle;
        lastParams.gear = inputs.currentGear;
        lastParams.speedKmh = state.smoothedSpeedMs * 3.6f;
        lastParams.slipAngleDeg = std::max(0.0f, std::isfinite(inputs.maxWheelSlipAngleDeg) ? inputs.maxWheelSlipAngleDeg : 0.0f);
        lastParams.slipAmount = grounded ? state.smoothedSaturation : 0.0f;
        lastParams.surfaceType = surfIdx;
        lastParams.brakeAmount = rawBrk;
        lastParams.cameraDistance = std::max(0.0f, std::isfinite(inputs.cameraDistance) ? inputs.cameraDistance : 7.0f);
        lastParams.screechIntensity = grounded ? satFactor * speedGate * surfScreech : 0.0f;
        lastParams.rollIntensity = grounded ? speedNorm * surfRoll : 0.0f;
        lastParams.windIntensity = windNorm;
        state.engineVolume = inputs.engineOn ? (0.35f + 0.65f * state.smoothedThrottle) * config.masterVolume : 0.0f;
        state.enginePitch = std::clamp(state.smoothedRpm / 2200.0f, 0.5f, 2.5f);
        state.tyreScreechVolume = lastParams.screechIntensity;
        state.tyreRollVolume = lastParams.rollIntensity;
        state.windVolume = windNorm;
        state.brakeVolume = rawBrk * speedGate;

        // Startup / Shutdown ignition edge events
        if (!prevEngineOnInit)
        {
            prevEngineOn = inputs.engineOn;
            prevEngineOnInit = true;
        }
        else if (inputs.engineOn != prevEngineOn)
        {
            prevEngineOn = inputs.engineOn;
            if (!state.muted)
            {
                const char* evName = inputs.engineOn ? backendPaths.startup : backendPaths.shutdown;
                if (evName && evName[0] != '\0')
                    backend.playClipOrEvent(evName, config.effectsVolume * config.masterVolume, 1.0f, false, true, inputs.vehiclePosition);
            }
        }

        // One-shot gear shift edge trigger (prevents duplicate triggers!)
        bool gearUpshiftB = false;
        if (!prevGearInit)
        {
            prevGear = inputs.currentGear;
            prevGearInit = true;
        }
        else if (inputs.currentGear != prevGear)
        {
            gearUpshiftB = (inputs.currentGear > prevGear && prevGear >= 1);
            prevGear = inputs.currentGear;
            lastParams.gearShiftTriggered = true;
            ++state.gearShiftEventCount;
            if (!state.muted && !state.paused && backendPaths.gearshift && backendPaths.gearshift[0] != '\0')
            {
                backend.playClipOrEvent(backendPaths.gearshift, config.effectsVolume * config.masterVolume, 1.0f, false, true, inputs.vehiclePosition);
            }
        }
        state.lastGear = inputs.currentGear;

        // Phase 11: Exhaust overrun pops & bangs state update (drives optional FMOD event + VFX exhaust pulse!)
        {
            bool popNow = false, bangNow = false;
            float popIntensity = 0.0f;
            updateExhaustOverrun(rawRpm, rawThr, gearUpshiftB, dt, popNow, bangNow, popIntensity);
            if (popNow && exhaustPopEventAvailable && !config.exhaustPopFmodEvent.empty())
            {
                backend.playClipOrEvent(config.exhaustPopFmodEvent,
                                        std::clamp(config.overrunVolume * popIntensity * config.masterVolume, 0.0f, 1.0f),
                                        bangNow ? 0.92f : 1.06f, false, true, inputs.vehiclePosition);
            }
        }

        if (inputs.handbrakeActive && !prevHandbrake)
        {
            lastParams.handbrakeTriggered = true;
            ++state.handbrakeEventCount;
            if (!state.muted && backendPaths.handbrake && backendPaths.handbrake[0] != '\0')
                backend.playClipOrEvent(backendPaths.handbrake, config.effectsVolume * config.masterVolume, 1.0f, false, false);
        }
        prevHandbrake = inputs.handbrakeActive;

        if (inputs.indicatorActive)
        {
            if (inputs.indicatorBlinkOn != prevIndicatorBlink)
            {
                lastParams.indicatorTickTriggered = inputs.indicatorBlinkOn;
                lastParams.indicatorTockTriggered = !inputs.indicatorBlinkOn;
                ++state.indicatorClickCount;
                if (!state.muted && backendPaths.indicator && backendPaths.indicator[0] != '\0')
                    backend.playClipOrEvent(backendPaths.indicator, config.effectsVolume * config.masterVolume * 0.65f,
                                            inputs.indicatorBlinkOn ? 1.0f : 0.85f, false, false);
            }
            prevIndicatorBlink = inputs.indicatorBlinkOn;
        }
        else
        {
            prevIndicatorBlink = false;
        }

        // Push zero-allocation parameter updates to persistent backend events.
        const Vec3 fwd = inputs.vehicleForward.normalized();
        const Vec3 right = fwd.cross(Vec3(0.0f, 1.0f, 0.0f)).normalized();
        const Vec3 engPos = inputs.vehiclePosition + right * config.engineOffsetLocal.x
                          + Vec3(0.0f, config.engineOffsetLocal.y, 0.0f) - fwd * config.engineOffsetLocal.z;
        const Vec3 exhPos = inputs.vehiclePosition + right * config.exhaustOffsetLocal.x
                          + Vec3(0.0f, config.exhaustOffsetLocal.y, 0.0f) - fwd * config.exhaustOffsetLocal.z;

        // Avoid double master attenuation! backend.setMasterVolume() already scales the FMOD Master bus.
        const float eventGain = (state.muted || state.paused) ? 0.0f : 1.0f;
        const float engOnF = inputs.engineOn ? 1.0f : 0.0f;
        const float hbF = inputs.handbrakeActive ? 1.0f : 0.0f;
        std::size_t activeCount = 0;

        for (std::size_t i = 0; i < 6; ++i)
        {
            const AudioEventHandle h = backendLoopEvents[i];
            if (h == kInvalidAudioEventHandle) continue;
            backend.setEventPaused(h, state.paused);
            if (!state.paused && !backend.isEventPlaying(h))
            {
                // Auto-recover only if a persistent looping event unexpectedly stops while bound & unpaused.
                if (backend.startEvent(h)) ++state.unexpectedStopRestartCount;
            }
            if (backend.isEventPlaying(h)) ++activeCount;
            backend.setEvent3DAttributes(h, (i == 0) ? engPos : (i == 1 ? exhPos : inputs.vehiclePosition), inputs.vehicleVelocity);
            backend.setEventVolume(h, eventGain);

            if (backendPaths.useValiantSchema)
            {
                // Phase 4.2.2 ValiantGT exact parameter schema (zero per-frame heap alloc under MSVC SSO!)
                if (i == 0) // Engine
                {
                    backend.setEventParameter(h, "RPM", lastParams.rpm);
                    backend.setEventParameter(h, "Throttle", lastParams.throttle);
                    backend.setEventParameter(h, "EngineLoad", lastParams.engineLoad);
                    backend.setEventParameter(h, "Gear", static_cast<float>(lastParams.gear));
                    backend.setEventParameter(h, "EngineOn", engOnF);
                }
                else if (i == 2) // Road
                {
                    backend.setEventParameter(h, "VehicleSpeed", lastParams.speedKmh);
                    backend.setEventParameter(h, "SurfaceType", static_cast<float>(lastParams.surfaceType));
                }
                else if (i == 3) // TireSkid
                {
                    backend.setEventParameter(h, "WheelSlip", lastParams.slipAmount);
                    backend.setEventParameter(h, "VehicleSpeed", lastParams.speedKmh);
                    backend.setEventParameter(h, "SurfaceType", static_cast<float>(lastParams.surfaceType));
                    backend.setEventParameter(h, "TireLoad", rawTireLoad);
                }
                else if (i == 4) // Wind
                {
                    backend.setEventParameter(h, "VehicleSpeed", lastParams.speedKmh);
                }
                else if (i == 5) // Brakes
                {
                    backend.setEventParameter(h, "BrakeInput", lastParams.brakeAmount);
                    backend.setEventParameter(h, "Handbrake", hbF);
                    backend.setEventParameter(h, "VehicleSpeed", lastParams.speedKmh);
                }
            }
            else
            {
                backend.setEventParameter(h, "RPM", lastParams.rpm);
                backend.setEventParameter(h, "EngineLoad", lastParams.engineLoad);
                backend.setEventParameter(h, "Throttle", lastParams.throttle);
                backend.setEventParameter(h, "Gear", static_cast<float>(lastParams.gear));
                backend.setEventParameter(h, "Speed", lastParams.speedKmh);
                backend.setEventParameter(h, "SlipAngle", lastParams.slipAngleDeg);
                backend.setEventParameter(h, "SlipAmount", lastParams.slipAmount);
                backend.setEventParameter(h, "SurfaceType", static_cast<float>(lastParams.surfaceType));
                backend.setEventParameter(h, "BrakeAmount", lastParams.brakeAmount);
                backend.setEventParameter(h, "CameraDistance", lastParams.cameraDistance);
            }
        }
        state.activeVoiceCount = activeCount;
    }
}
