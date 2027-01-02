# Procedural World Generation Architecture

[← Asset Registry v2](asset-registry-v2.md) · [Docs Index](../index.md) · Next: [Vehicle Subsystem](vehicle-subsystem.md)

## Status in `v0.39.2`

**C++ / Library Only** — Compiled into `Horizon` core and verified by `ProceduralWorldTest` and `MapRegistryAndCityTest`. Not currently exposed as a dedicated authoring tab inside Horizon Studio Editor.

## Module Inventory (`include/horizon/WorldGen/`, 11 headers)

| Header | Core Types | Responsibility |
| --- | --- | --- |
| `WorldGenConfig.hpp` | `BiomeType`, `RoadType`, `BiomeAtmosphere`, `ChunkCoord`, `DeterministicRng` | Deterministic seeding, biome/road enums, atmosphere profiles |
| `NoiseAndBiomes.hpp` | `NoiseField` | Seeded multi-octave procedural height & biome sampling |
| `RoadNetwork.hpp` | `RoadNetwork`, `LoopSample` | Connected procedural road graph sampling & clearance |
| `ChunkGenerator.hpp` | `ChunkGenerator`, `ChunkData`, `PropInstanceData`, `HeightGridCache` | Generates chunk terrain meshes, road strips, and prop instance transforms |
| `ProceduralWorldManager.hpp` | `ProceduralWorldManager`, `LoadedChunk`, `WorldStreamingStats`, `WorldPropPalette` | Streams/unloads chunks around player position, registers Jolt static collision bodies & instanced groups |
| `MapRegistry.hpp` | `MapRegistry`, `MapDefinition`, `MapCategory`, `MapColliderMode` | Registers playable maps & metadata from config directories |
| `CityMapLoader.hpp` | `CityMapLoader`, `CityMapStats` | Loads static city meshes & collision geometry with clean unload parity |
| `CityAndHorizon.hpp`, `SceneryKinds.hpp`, `SceneryMeshes.hpp`, `WorldRegions.hpp` | `Tile`, `City`, `Kind`, `Builder`, `Split` | Regional layout & procedural scenery helpers |

## Key Engineering Properties

- **Deterministic:** Same seed + `ChunkCoord` yields identical terrain height, biome classification, road layout, and prop placement.
- **Clean Unload Parity:** Switching maps unloads chunks, instanced groups, and Jolt bodies cleanly without leaking object or texture counts (verified by `MapRegistryAndCityTest` and `ProceduralWorldTest`).
- **Engine Reuse:** Renders streamed vegetation via `v0.38.0` `InstancedGroup` + `LODGroup` + `Frustum` culling, and registers collision meshes against `HorizonJolt`.
