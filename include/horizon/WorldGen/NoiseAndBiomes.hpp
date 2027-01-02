/**
 * @file NoiseAndBiomes.hpp
 * @brief Seeded multi-octave procedural height and biome sampling.
 */
#pragma once

#include "horizon/WorldGen/WorldGenConfig.hpp"

namespace horizon::worldgen
{
    /// @brief Public class NoiseField declared in NoiseAndBiomes.hpp.
    class NoiseField
    {
    public:
        explicit NoiseField(const WorldGenConfig& cfg) noexcept;

        [[nodiscard]] const WorldGenConfig& getConfig() const noexcept { return config; }
        [[nodiscard]] std::uint64_t getSeed() const noexcept { return seed; }

        [[nodiscard]] float valueNoise2D(float x, float z, std::uint64_t salt = 0) const noexcept;
        [[nodiscard]] float gradientNoise2D(float x, float z, std::uint64_t salt = 0) const noexcept;
        [[nodiscard]] float fbm(float x, float z, int octaves, float lacunarity, float gain, std::uint64_t salt = 0) const noexcept;
        [[nodiscard]] float ridgedFbm(float x, float z, int octaves, float lacunarity, float gain, std::uint64_t salt = 0) const noexcept;
        void domainWarp(float& x, float& z, float freq, float amp, std::uint64_t salt = 0) const noexcept;

        [[nodiscard]] float sampleTemperature(float wx, float wz) const noexcept;
        [[nodiscard]] float sampleMoisture(float wx, float wz) const noexcept;
        [[nodiscard]] float sampleContinentalness(float wx, float wz) const noexcept;
        [[nodiscard]] float sampleRiverCorridor(float wx, float wz) const noexcept;

        // Phase 9: Combined climate sampler & fast overloads (eliminates 3x duplicate noise calls).
        [[nodiscard]] ClimateSample sampleClimate(float wx, float wz) const noexcept;
        [[nodiscard]] float sampleForestClustering(float wx, float wz) const noexcept;
        [[nodiscard]] float sampleNaturalHeight(float wx, float wz) const noexcept;
        [[nodiscard]] float sampleNaturalHeightWithClimate(float wx, float wz, const ClimateSample& cs) const noexcept;
        [[nodiscard]] BiomeSample sampleBiome(float wx, float wz, float finalHeightY) const noexcept;
        [[nodiscard]] BiomeSample sampleBiomeWithClimate(const ClimateSample& cs, float finalHeightY) const noexcept;
        [[nodiscard]] Vec3 sampleNaturalNormal(float wx, float wz, float eps = 1.0f) const noexcept;

        [[nodiscard]] static const BiomeParams& getBiomeParams(BiomeType b) noexcept;
        [[nodiscard]] static BiomeAtmosphere blendAtmosphere(const BiomeSample& bs) noexcept;

    private:
        WorldGenConfig config{};
        std::uint64_t seed = 0;
    };
}
