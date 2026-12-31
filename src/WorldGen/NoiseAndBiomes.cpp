#include "horizon/WorldGen/WorldRegions.hpp"
#include "horizon/WorldGen/NoiseAndBiomes.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace horizon::worldgen
{
    namespace
    {
        constexpr float kPi = 3.14159265358979323846f;

        float fade5(float t) noexcept { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }
        float lerpF(float a, float b, float t) noexcept { return a + (b - a) * t; }
        float smoothstep(float e0, float e1, float x) noexcept
        {
            const float t = std::clamp((x - e0) / std::max(1e-5f, e1 - e0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        float hashToUnit(std::uint64_t seed, int ix, int iz, std::uint64_t salt) noexcept
        {
            const std::uint64_t h = hashMix64(
                (seed ^ salt)
                ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ix)) * 0x9E3779B185EBCA87ULL)
                ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(iz)) * 0xC2B2AE3D27D4EB4FULL)
            );
            return static_cast<float>(h >> 40) * (1.0f / 16777216.0f);
        }

        float gradDot(std::uint64_t seed, int ix, int iz, float dx, float dz, std::uint64_t salt) noexcept
        {
            static constexpr float kGrad16[16][2] = {
                {  1.000000f,  0.000000f }, {  0.923880f,  0.382683f },
                {  0.707107f,  0.707107f }, {  0.382683f,  0.923880f },
                {  0.000000f,  1.000000f }, { -0.382683f,  0.923880f },
                { -0.707107f,  0.707107f }, { -0.923880f,  0.382683f },
                { -1.000000f,  0.000000f }, { -0.923880f, -0.382683f },
                { -0.707107f, -0.707107f }, { -0.382683f, -0.923880f },
                {  0.000000f, -1.000000f }, {  0.382683f, -0.923880f },
                {  0.707107f, -0.707107f }, {  0.923880f, -0.382683f }
            };
            const std::uint64_t h = hashMix64(
                (seed ^ salt)
                ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ix)) * 0x9E3779B185EBCA87ULL)
                ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(iz)) * 0xC2B2AE3D27D4EB4FULL)
            );
            const auto& g = kGrad16[h & 15u];
            return g[0] * dx + g[1] * dz;
        }

        // Climate fields vary over hundreds of metres but were re-evaluated (domain warp + fBm)
        // for every height sample. They are now sampled on a 12 m lattice and interpolated.
        // Each node is a pure function of (key, ix, iz), so results do not depend on the order
        // in which chunks or threads ask for them.
        constexpr float kClimateCell = 12.0f;

        std::uint64_t floatBits(float f) noexcept { std::uint32_t u = 0; std::memcpy(&u, &f, sizeof(u)); return u; }

        template <int Field, class Raw>
        float latticeSample(std::uint64_t key, float wx, float wz, Raw raw) noexcept
        {
            struct Entry { std::uint64_t key; int ix; int iz; float v; bool used; };
            thread_local std::array<Entry, 8192> cache{};
            const float gx = wx / kClimateCell, gz = wz / kClimateCell;
            const int ix = static_cast<int>(std::floor(gx)), iz = static_cast<int>(std::floor(gz));
            const float fx = gx - static_cast<float>(ix), fz = gz - static_cast<float>(iz);
            auto node = [&](int x, int z) noexcept {
                Entry& e = cache[(static_cast<std::uint32_t>(x) * 73856093u ^ static_cast<std::uint32_t>(z) * 19349663u) & 8191u];
                if (!e.used || e.ix != x || e.iz != z || e.key != key)
                    e = Entry{ key, x, z, raw(static_cast<float>(x) * kClimateCell, static_cast<float>(z) * kClimateCell), true };
                return e.v;
            };
            return lerpF(lerpF(node(ix, iz), node(ix + 1, iz), fx), lerpF(node(ix, iz + 1), node(ix + 1, iz + 1), fx), fz);
        }

        // Stepped rock ledges.
        float terrace(float h, float step) noexcept
        {
            const float k = h / step;
            const float f = std::floor(k);
            return (f + smoothstep(0.62f, 0.94f, k - f)) * step;
        }

        // Asymmetric dune profile: long windward face, short steep lee face. p in wavelengths.
        float duneProfile(float p) noexcept
        {
            const float t = p - std::floor(p);
            return (t < 0.72f) ? smoothstep(0.0f, 0.72f, t) : 1.0f - smoothstep(0.72f, 1.0f, t);
        }

        struct RiverShape { float channel = 0.0f; float plain = 0.0f; float bank = 0.0f; };

        // Main meandering river plus two tributaries joining it from the west.
        template <class Fbm>
        RiverShape riverShape(float wx, float wz, Fbm fbmFn) noexcept
        {
            RiverShape out{};
            auto add = [&](float d, float halfWidth, float plainWidth, float strength) {
                const float channel = (1.0f - smoothstep(halfWidth * 0.55f, halfWidth + 9.0f, d)) * strength;
                const float plain = (1.0f - smoothstep(halfWidth + 6.0f, halfWidth + plainWidth, d)) * strength;
                if (channel > out.channel) out.channel = channel;
                if (plain > out.plain) { out.plain = plain; out.bank = std::max(0.0f, d - halfWidth); }
            };
            const float base = -220.0f + 165.0f * std::sin(wz * 0.0026f + 0.6f);
            if (std::fabs(wx - base) > 720.0f) return out;
            const float centre = base + 55.0f * fbmFn(wx * 0.0018f, wz * 0.0018f, 0x9191ULL);
            add(std::fabs(wx - centre), 16.0f + 9.0f * std::sin(wz * 0.0071f + 2.0f) * std::sin(wz * 0.0033f), 75.0f, 1.0f);
            const float west = centre - wx;
            if (west > 0.0f && west < 520.0f)
            {
                const float taper = 1.0f - smoothstep(260.0f, 520.0f, west);
                for (int k = 0; k < 2; ++k)
                {
                    const float zc = (k == 0 ? 190.0f : -250.0f) + 85.0f * std::sin(wx * 0.0062f + 2.1f * static_cast<float>(k))
                                   + 22.0f * std::sin(wx * 0.019f);
                    add(std::fabs(wz - zc), 3.0f + 4.0f * taper, 30.0f, taper);
                }
            }
            return out;
        }
    }

    void WorldGenConfig::sanitize() noexcept
    {
        chunkSize = std::clamp(chunkSize, 32.0f, 512.0f);
        terrainResLod0 = std::clamp(terrainResLod0, 8, 96);
        terrainResLod1 = std::clamp(terrainResLod1, 4, terrainResLod0);
        terrainResLod2 = std::clamp(terrainResLod2, 4, terrainResLod1);
        collisionRes = std::clamp(collisionRes, 8, 48);
        splatTextureSize = std::clamp(splatTextureSize, 64, 256);
        loadRadiusChunks = std::clamp(loadRadiusChunks, 1, 6);
        unloadRadiusChunks = std::max(loadRadiusChunks + 1, std::clamp(unloadRadiusChunks, 2, 8));
        syncSpawnRadiusChunks = std::clamp(syncSpawnRadiusChunks, 1, loadRadiusChunks);
        maxUploadsPerFrame = std::clamp(maxUploadsPerFrame, 1, 8);
        heightScale = std::clamp(heightScale, 0.25f, 3.0f);
        terrainDetail = std::clamp(terrainDetail, 0.2f, 2.5f);
        mountainIntensity = std::clamp(mountainIntensity, 0.2f, 2.5f);
        desertDistribution = std::clamp(desertDistribution, 0.0f, 2.0f);
        forestDensity = std::clamp(forestDensity, 0.0f, 2.0f);
        vegetationDensity = std::clamp(vegetationDensity, 0.0f, 2.0f);
        roadDensity = std::clamp(roadDensity, 0.0f, 2.0f);
    }

    ChunkCoord WorldGenConfig::worldToChunk(float wx, float wz) const noexcept
    {
        return ChunkCoord{
            static_cast<int>(std::floor(wx / chunkSize)),
            static_cast<int>(std::floor(wz / chunkSize))
        };
    }

    Vec3 WorldGenConfig::chunkOrigin(ChunkCoord c) const noexcept
    {
        return Vec3(static_cast<float>(c.x) * chunkSize, 0.0f, static_cast<float>(c.z) * chunkSize);
    }

    NoiseField::NoiseField(const WorldGenConfig& cfg) noexcept
        : config(cfg), seed(cfg.seed)
    {
        config.sanitize();
    }

    float NoiseField::valueNoise2D(float x, float z, std::uint64_t salt) const noexcept
    {
        const int ix = static_cast<int>(std::floor(x));
        const int iz = static_cast<int>(std::floor(z));
        const float fx = fade5(x - static_cast<float>(ix));
        const float fz = fade5(z - static_cast<float>(iz));
        const float a = hashToUnit(seed, ix, iz, salt);
        const float b = hashToUnit(seed, ix + 1, iz, salt);
        const float c = hashToUnit(seed, ix, iz + 1, salt);
        const float d = hashToUnit(seed, ix + 1, iz + 1, salt);
        return lerpF(lerpF(a, b, fx), lerpF(c, d, fx), fz) * 2.0f - 1.0f;
    }

    float NoiseField::gradientNoise2D(float x, float z, std::uint64_t salt) const noexcept
    {
        const int ix = static_cast<int>(std::floor(x));
        const int iz = static_cast<int>(std::floor(z));
        const float dx = x - static_cast<float>(ix);
        const float dz = z - static_cast<float>(iz);
        const float fx = fade5(dx);
        const float fz = fade5(dz);
        const float n00 = gradDot(seed, ix,     iz,     dx,        dz,        salt);
        const float n10 = gradDot(seed, ix + 1, iz,     dx - 1.0f, dz,        salt);
        const float n01 = gradDot(seed, ix,     iz + 1, dx,        dz - 1.0f, salt);
        const float n11 = gradDot(seed, ix + 1, iz + 1, dx - 1.0f, dz - 1.0f, salt);
        return lerpF(lerpF(n00, n10, fx), lerpF(n01, n11, fx), fz);
    }

    float NoiseField::fbm(float x, float z, int octaves, float lacunarity, float gain, std::uint64_t salt) const noexcept
    {
        float sum = 0.0f;
        float amp = 0.5f;
        float freq = 1.0f;
        float norm = 0.0f;
        for (int i = 0; i < octaves; ++i)
        {
            sum += amp * gradientNoise2D(x * freq, z * freq, salt + static_cast<std::uint64_t>(i) * 0x9E37ULL);
            norm += amp;
            freq *= lacunarity;
            amp *= gain;
        }
        return (norm > 1e-6f) ? (sum / norm) : 0.0f;
    }

    float NoiseField::ridgedFbm(float x, float z, int octaves, float lacunarity, float gain, std::uint64_t salt) const noexcept
    {
        float sum = 0.0f;
        float amp = 0.5f;
        float freq = 1.0f;
        float norm = 0.0f;
        for (int i = 0; i < octaves; ++i)
        {
            const float n = 1.0f - std::fabs(gradientNoise2D(x * freq, z * freq, salt + static_cast<std::uint64_t>(i) * 0x7F4AULL));
            sum += amp * (n * n);
            norm += amp;
            freq *= lacunarity;
            amp *= gain;
        }
        return (norm > 1e-6f) ? (sum / norm) : 0.0f;
    }

    void NoiseField::domainWarp(float& x, float& z, float freq, float amp, std::uint64_t salt) const noexcept
    {
        const float wx = fbm(x * freq, z * freq, 2, 2.0f, 0.5f, salt);
        const float wz = fbm(x * freq + 5.2f, z * freq + 1.3f, 2, 2.0f, 0.5f, salt + 0xB529ULL);
        x += wx * amp;
        z += wz * amp;
    }

    const BiomeParams& NoiseField::getBiomeParams(BiomeType b) noexcept
    {
        static const std::array<BiomeParams, kBiomeCount> kTable = {{
            // Mountain: crisp alpine pine stands, exposed granite, cool thin haze showing distant ranges
            { BiomeType::Mountain, 28.0f, 75.0f,
              0.42f, 0.08f, 0.28f, 0.80f, 0.35f, 0.14f, 0.18f,
              Vec3(0.28f, 0.34f, 0.19f), Vec3(0.40f, 0.35f, 0.24f), Vec3(0.44f, 0.43f, 0.41f), Vec3(0.55f, 0.48f, 0.40f),
              BiomeAtmosphere{ Vec3(0.58f, 0.66f, 0.79f), 0.00090f, 40.0f, 0.0060f, Vec3(1.00f, 0.95f, 0.88f), 2.05f } },
            // Valley: open meadows, countryside & farms, clear warm daylight
            { BiomeType::Valley, 9.0f, 16.0f,
              0.28f, 0.68f, 0.48f, 0.20f, 0.92f, 0.78f, 0.14f,
              Vec3(0.23f, 0.40f, 0.15f), Vec3(0.36f, 0.44f, 0.19f), Vec3(0.40f, 0.37f, 0.33f), Vec3(0.24f, 0.78f, 0.26f),
              BiomeAtmosphere{ Vec3(0.63f, 0.68f, 0.74f), 0.00100f, 20.0f, 0.0070f, Vec3(1.00f, 0.94f, 0.83f), 2.00f } },
            // Desert / rocky ochre country
            { BiomeType::Desert, 14.0f, 22.0f,
              0.02f, 0.10f, 0.12f, 0.45f, 0.05f, 0.02f, 0.08f,
              Vec3(0.74f, 0.60f, 0.38f), Vec3(0.64f, 0.44f, 0.27f), Vec3(0.54f, 0.36f, 0.24f), Vec3(0.92f, 0.74f, 0.26f),
              BiomeAtmosphere{ Vec3(0.76f, 0.68f, 0.56f), 0.00095f, 20.0f, 0.0070f, Vec3(1.00f, 0.91f, 0.74f), 2.18f } },
            // Forest: dense mixed conifers + broadleafs, cool forest mist
            { BiomeType::Forest, 15.0f, 24.0f,
              0.95f, 0.34f, 0.82f, 0.25f, 0.86f, 0.36f, 0.52f,
              Vec3(0.16f, 0.30f, 0.12f), Vec3(0.27f, 0.24f, 0.15f), Vec3(0.36f, 0.36f, 0.34f), Vec3(0.10f, 0.46f, 0.18f),
              BiomeAtmosphere{ Vec3(0.52f, 0.60f, 0.62f), 0.00125f, 20.0f, 0.0080f, Vec3(0.96f, 0.95f, 0.86f), 1.92f } },
            // Snow: sparse wind-swept alpine conifers, crisp blue-white alpine haze
            { BiomeType::Snow, 46.0f, 65.0f,
              0.30f, 0.00f, 0.12f, 0.58f, 0.08f, 0.00f, 0.16f,
              Vec3(0.84f, 0.87f, 0.91f), Vec3(0.64f, 0.69f, 0.76f), Vec3(0.36f, 0.37f, 0.40f), Vec3(0.88f, 0.94f, 1.00f),
              BiomeAtmosphere{ Vec3(0.70f, 0.76f, 0.87f), 0.00095f, 60.0f, 0.0050f, Vec3(0.96f, 0.98f, 1.00f), 2.15f } },
            // Coast / lakes / southern shore
            { BiomeType::Coast, 2.0f, 14.0f,
              0.16f, 0.45f, 0.30f, 0.42f, 0.32f, 0.22f, 0.10f,
              Vec3(0.72f, 0.65f, 0.48f), Vec3(0.36f, 0.42f, 0.22f), Vec3(0.45f, 0.43f, 0.40f), Vec3(0.20f, 0.66f, 0.88f),
              BiomeAtmosphere{ Vec3(0.64f, 0.72f, 0.82f), 0.00095f, 12.0f, 0.0070f, Vec3(1.00f, 0.96f, 0.88f), 2.08f } }
        }};
        const std::size_t idx = std::min<std::size_t>(static_cast<std::size_t>(b), kBiomeCount - 1);
        return kTable[idx];
    }

    BiomeAtmosphere NoiseField::blendAtmosphere(const BiomeSample& bs) noexcept
    {
        BiomeAtmosphere out{};
        out.fogColor = Vec3(0.0f, 0.0f, 0.0f);
        out.fogDensity = 0.0f;
        out.fogHeightBase = 0.0f;
        out.fogHeightFalloff = 0.0f;
        out.sunTint = Vec3(0.0f, 0.0f, 0.0f);
        out.sunIntensity = 0.0f;
        for (std::size_t i = 0; i < kBiomeCount; ++i)
        {
            const float w = bs.weights[i];
            if (w <= 1e-4f) continue;
            const BiomeAtmosphere& ba = getBiomeParams(static_cast<BiomeType>(i)).atmosphere;
            out.fogColor = out.fogColor + ba.fogColor * w;
            out.fogDensity += ba.fogDensity * w;
            out.fogHeightBase += ba.fogHeightBase * w;
            out.fogHeightFalloff += ba.fogHeightFalloff * w;
            out.sunTint = out.sunTint + ba.sunTint * w;
            out.sunIntensity += ba.sunIntensity * w;
        }
        return out;
    }

    ClimateSample NoiseField::sampleClimate(float wx, float wz) const noexcept
    {
        ClimateSample cs{};
        cs.continentalness = sampleContinentalness(wx, wz);
        cs.temperature = sampleTemperature(wx, wz);
        cs.moisture = sampleMoisture(wx, wz);
        cs.riverMask = sampleRiverCorridor(wx, wz);
        cs.lakeMask = 0.0f;
        cs.ridgeChain = regions::mountainWeight(wx, wz);
        return cs;
    }

    float NoiseField::sampleForestClustering(float wx, float wz) const noexcept
    {
        return std::clamp(0.5f + 0.5f * fbm(wx * 0.0085f, wz * 0.0085f, 3, 2.0f, 0.5f, 0x7107ULL), 0.0f, 1.0f);
    }

    float NoiseField::sampleNaturalHeightWithClimate(float wx, float wz, const ClimateSample& /*cs*/) const noexcept
    {
        return sampleNaturalHeight(wx, wz);
    }

    BiomeSample NoiseField::sampleBiomeWithClimate(const ClimateSample& cs, float finalHeightY) const noexcept
    {
        BiomeSample bs{};
        bs.temperature = cs.temperature;
        bs.moisture = cs.moisture;
        bs.elevationHint = finalHeightY;
        const float cont = cs.continentalness;

        float wCoast = (1.0f - smoothstep(0.26f, 0.38f, cont)) + (1.0f - smoothstep(config.waterLevel + 1.5f, config.waterLevel + 6.5f, finalHeightY)) * 0.65f;
        float wSnow = smoothstep(std::max(config.snowLineY, regions::kSnowLine) - 12.0f, std::max(config.snowLineY, regions::kSnowLine) + 12.0f, finalHeightY)
                    + (1.0f - smoothstep(0.18f, 0.34f, bs.temperature)) * smoothstep(26.0f, 44.0f, finalHeightY) * 0.85f;
        float wDesert = smoothstep(0.54f, 0.72f, bs.temperature) * (1.0f - smoothstep(0.34f, 0.54f, bs.moisture)) * (1.0f - wCoast * 0.7f) * (1.0f - wSnow);
        float wMountain = smoothstep(0.50f, 0.72f, cont) * (1.0f - wSnow * 0.80f) * (1.0f - wDesert * 0.5f);
        float wForest = smoothstep(0.46f, 0.66f, bs.moisture) * (1.0f - wCoast * 0.6f) * (1.0f - wSnow * 0.85f) * (1.0f - wDesert) * (1.0f - wMountain * 0.65f);
        float wValley = std::max(0.05f, 1.0f - (wCoast + wSnow + wDesert + wMountain + wForest) * 0.82f);

        bs.weights[static_cast<std::size_t>(BiomeType::Mountain)] = std::max(0.0f, wMountain);
        bs.weights[static_cast<std::size_t>(BiomeType::Valley)]   = std::max(0.0f, wValley);
        bs.weights[static_cast<std::size_t>(BiomeType::Desert)]   = std::max(0.0f, wDesert);
        bs.weights[static_cast<std::size_t>(BiomeType::Forest)]   = std::max(0.0f, wForest);
        bs.weights[static_cast<std::size_t>(BiomeType::Snow)]     = std::max(0.0f, wSnow);
        bs.weights[static_cast<std::size_t>(BiomeType::Coast)]    = std::max(0.0f, wCoast);

        float sum = 0.0f;
        for (float w : bs.weights) sum += w;
        if (sum < 1e-5f)
        {
            bs.weights[static_cast<std::size_t>(BiomeType::Valley)] = 1.0f;
            bs.dominant = BiomeType::Valley;
            return bs;
        }
        float bestW = -1.0f;
        BiomeType best = BiomeType::Valley;
        for (std::size_t i = 0; i < kBiomeCount; ++i)
        {
            bs.weights[i] /= sum;
            if (bs.weights[i] > bestW)
            {
                bestW = bs.weights[i];
                best = static_cast<BiomeType>(i);
            }
        }
        bs.dominant = best;
        return bs;
    }

    // Large, coherent geographical climate layout (~1.5 km wide regions)
    // Guarantees all 6 biomes exist organically around the Grand Loop (~780 m radius).
    float NoiseField::sampleTemperature(float wx, float wz) const noexcept
    {
        // Phase 10: climate follows the designed geography (see WorldRegions.hpp).
        float t = 0.50f + 0.04f * fbm(wx * 0.004f, wz * 0.004f, 2, 2.0f, 0.5f, 0x2202ULL);
        t = regions::mix(t, 0.38f, regions::mountainWeight(wx, wz));
        return std::clamp(regions::mix(t, 0.90f, regions::rockyWeight(wx, wz)), 0.0f, 1.0f);
    }

    float NoiseField::sampleMoisture(float wx, float wz) const noexcept
    {
        float m = 0.40f + 0.12f * fbm(wx * 0.004f, wz * 0.004f, 2, 2.0f, 0.5f, 0x4404ULL);
        m = regions::mix(m, std::min(1.0f, 0.86f * config.forestDensity), regions::forestWeight(wx, wz));
        return std::clamp(regions::mix(m, 0.14f, regions::rockyWeight(wx, wz)), 0.0f, 1.0f);
    }

    float NoiseField::sampleContinentalness(float wx, float wz) const noexcept
    {
        float c = 0.45f;
        c = regions::mix(c, 0.80f, regions::mountainWeight(wx, wz));
        return std::clamp(regions::mix(c, 0.14f, regions::sstep(1850.0f, 2250.0f, wz)), 0.0f, 1.0f);
    }

    float NoiseField::sampleRiverCorridor(float wx, float wz) const noexcept
    {
        const float d = std::min(std::fabs(wx - regions::eastRiverX(wz)), std::fabs(wx - regions::westStreamX(wz)) * 2.0f);
        return 1.0f - regions::sstep(10.0f, 24.0f, d);
    }

    float NoiseField::sampleNaturalHeight(float wx, float wz) const noexcept
    {
        return regions::naturalHeight(*this, wx, wz) * config.heightScale;
    }

    BiomeSample NoiseField::sampleBiome(float wx, float wz, float finalHeightY) const noexcept
    {
        BiomeSample bs{};
        bs.temperature = sampleTemperature(wx, wz);
        bs.moisture = sampleMoisture(wx, wz);
        bs.elevationHint = finalHeightY;
        const float cont = sampleContinentalness(wx, wz);

        float wCoast = (1.0f - smoothstep(0.26f, 0.38f, cont)) + (1.0f - smoothstep(config.waterLevel + 1.5f, config.waterLevel + 6.5f, finalHeightY)) * 0.65f;
        float wSnow = smoothstep(std::max(config.snowLineY, regions::kSnowLine) - 12.0f, std::max(config.snowLineY, regions::kSnowLine) + 12.0f, finalHeightY)
                    + (1.0f - smoothstep(0.18f, 0.34f, bs.temperature)) * smoothstep(26.0f, 44.0f, finalHeightY) * 0.85f;
        float wDesert = smoothstep(0.54f, 0.72f, bs.temperature) * (1.0f - smoothstep(0.34f, 0.54f, bs.moisture)) * (1.0f - wCoast * 0.7f) * (1.0f - wSnow);
        float wMountain = smoothstep(0.50f, 0.72f, cont) * (1.0f - wSnow * 0.80f) * (1.0f - wDesert * 0.5f);
        float wForest = smoothstep(0.46f, 0.66f, bs.moisture) * (1.0f - wCoast * 0.6f) * (1.0f - wSnow * 0.85f) * (1.0f - wDesert) * (1.0f - wMountain * 0.65f);
        float wValley = std::max(0.05f, 1.0f - (wCoast + wSnow + wDesert + wMountain + wForest) * 0.82f);

        bs.weights[static_cast<std::size_t>(BiomeType::Mountain)] = std::max(0.0f, wMountain);
        bs.weights[static_cast<std::size_t>(BiomeType::Valley)]   = std::max(0.0f, wValley);
        bs.weights[static_cast<std::size_t>(BiomeType::Desert)]   = std::max(0.0f, wDesert);
        bs.weights[static_cast<std::size_t>(BiomeType::Forest)]   = std::max(0.0f, wForest);
        bs.weights[static_cast<std::size_t>(BiomeType::Snow)]     = std::max(0.0f, wSnow);
        bs.weights[static_cast<std::size_t>(BiomeType::Coast)]    = std::max(0.0f, wCoast);

        float sum = 0.0f;
        for (float w : bs.weights) sum += w;
        if (sum < 1e-5f)
        {
            bs.weights[static_cast<std::size_t>(BiomeType::Valley)] = 1.0f;
            bs.dominant = BiomeType::Valley;
            return bs;
        }
        float bestW = -1.0f;
        BiomeType best = BiomeType::Valley;
        for (std::size_t i = 0; i < kBiomeCount; ++i)
        {
            bs.weights[i] /= sum;
            if (bs.weights[i] > bestW)
            {
                bestW = bs.weights[i];
                best = static_cast<BiomeType>(i);
            }
        }
        bs.dominant = best;
        return bs;
    }

    Vec3 NoiseField::sampleNaturalNormal(float wx, float wz, float eps) const noexcept
    {
        const float hL = sampleNaturalHeight(wx - eps, wz);
        const float hR = sampleNaturalHeight(wx + eps, wz);
        const float hD = sampleNaturalHeight(wx, wz - eps);
        const float hU = sampleNaturalHeight(wx, wz + eps);
        return Vec3(hL - hR, 2.0f * eps, hD - hU).normalized();
    }
}
