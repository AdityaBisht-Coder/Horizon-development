#include "horizon/WorldGen/WorldRegions.hpp"
#include "horizon/WorldGen/ChunkGenerator.hpp"
#include "horizon/WorldGen/SceneryKinds.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace horizon::worldgen
{
    namespace
    {
        float smoothstep(float e0, float e1, float x) noexcept
        {
            const float t = std::clamp((x - e0) / std::max(1e-5f, e1 - e0), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        Vec3 lerpV(const Vec3& a, const Vec3& b, float t) noexcept
        {
            return a + (b - a) * t;
        }

        void appendSkirtQuad(std::vector<Vertex>& verts,
                             const Vec3& a, const Vec3& na, float ua, float va,
                             const Vec3& b, const Vec3& nb, float ub, float vb,
                             float depth)
        {
            const Vec3 ad(a.x, a.y - depth, a.z);
            const Vec3 bd(b.x, b.y - depth, b.z);
            verts.push_back(Vertex{ a.x, a.y, a.z, na.x, na.y, na.z, ua, va });
            verts.push_back(Vertex{ ad.x, ad.y, ad.z, na.x, na.y, na.z, ua, va });
            verts.push_back(Vertex{ bd.x, bd.y, bd.z, nb.x, nb.y, nb.z, ub, vb });
            verts.push_back(Vertex{ a.x, a.y, a.z, na.x, na.y, na.z, ua, va });
            verts.push_back(Vertex{ bd.x, bd.y, bd.z, nb.x, nb.y, nb.z, ub, vb });
            verts.push_back(Vertex{ b.x, b.y, b.z, nb.x, nb.y, nb.z, ub, vb });
        }

        using scenery::Kind;

        // Splat texels are sampled so that the first and last texel centres sit exactly on the
        // chunk borders. With the engine's GL_REPEAT sampler this removes the seam lines.
        float splatUv(float t, int size) noexcept
        {
            return (0.5f + t * static_cast<float>(size - 1)) / static_cast<float>(size);
        }

        // Square grid of values covering a chunk, with optional halo cells around it.
        struct Grid
        {
            std::vector<float> v;
            int n = 0, halo = 0;
            float cell = 1.0f;

            template <class Fn>
            void fill(float ox, float oz, float size, int cells, int haloCells, Fn fn)
            {
                halo = haloCells;
                n = cells + 1 + 2 * halo;
                cell = size / static_cast<float>(cells);
                v.resize(static_cast<std::size_t>(n * n));
                for (int z = 0; z < n; ++z)
                {
                    const float wz = (z - halo == cells) ? oz + size : oz + static_cast<float>(z - halo) * cell;
                    for (int x = 0; x < n; ++x)
                    {
                        const float wx = (x - halo == cells) ? ox + size : ox + static_cast<float>(x - halo) * cell;
                        v[static_cast<std::size_t>(z * n + x)] = fn(wx, wz);
                    }
                }
            }

            // lx/lz are chunk-local metres.
            float at(float lx, float lz) const noexcept
            {
                const float gx = std::clamp(lx / cell + static_cast<float>(halo), 0.0f, static_cast<float>(n - 1) - 0.001f);
                const float gz = std::clamp(lz / cell + static_cast<float>(halo), 0.0f, static_cast<float>(n - 1) - 0.001f);
                const int ix = static_cast<int>(gx), iz = static_cast<int>(gz);
                const float fx = gx - static_cast<float>(ix), fz = gz - static_cast<float>(iz);
                const std::size_t i = static_cast<std::size_t>(iz * n + ix);
                const float a = v[i] + (v[i + 1] - v[i]) * fx;
                const float b = v[i + static_cast<std::size_t>(n)] + (v[i + static_cast<std::size_t>(n) + 1] - v[i + static_cast<std::size_t>(n)]) * fx;
                return a + (b - a) * fz;
            }
        };

        struct BiomeGrid
        {
            static constexpr int kCells = 16;
            std::array<std::array<float, kBiomeCount>, (kCells + 1) * (kCells + 1)> w{};
            float cell = 8.0f;

            template <class Height>
            void fill(const NoiseField& noise, float ox, float oz, float size, Height height)
            {
                cell = size / static_cast<float>(kCells);
                for (int z = 0; z <= kCells; ++z)
                    for (int x = 0; x <= kCells; ++x)
                    {
                        const float lx = static_cast<float>(x) * cell, lz = static_cast<float>(z) * cell;
                        w[static_cast<std::size_t>(z * (kCells + 1) + x)] = noise.sampleBiome(ox + lx, oz + lz, height(lx, lz)).weights;
                    }
            }

            std::array<float, kBiomeCount> at(float lx, float lz) const noexcept
            {
                const float gx = std::clamp(lx / cell, 0.0f, static_cast<float>(kCells) - 0.001f);
                const float gz = std::clamp(lz / cell, 0.0f, static_cast<float>(kCells) - 0.001f);
                const int ix = static_cast<int>(gx), iz = static_cast<int>(gz);
                const float fx = gx - static_cast<float>(ix), fz = gz - static_cast<float>(iz);
                const std::size_t i = static_cast<std::size_t>(iz * (kCells + 1) + ix);
                std::array<float, kBiomeCount> out{};
                for (std::size_t b = 0; b < kBiomeCount; ++b)
                {
                    const float a = w[i][b] + (w[i + 1][b] - w[i][b]) * fx;
                    const float c = w[i + kCells + 1][b] + (w[i + kCells + 2][b] - w[i + kCells + 1][b]) * fx;
                    out[b] = a + (c - a) * fz;
                }
                return out;
            }
        };

        // Order of the table entries: Mountain, Valley, Desert, Forest, Snow, Coast.
        float blendTable(const std::array<float, kBiomeCount>& w, const float (&t)[kBiomeCount]) noexcept
        {
            float s = 0.0f;
            for (std::size_t i = 0; i < kBiomeCount; ++i) s += w[i] * t[i];
            return s;
        }

        std::size_t dominantOf(const std::array<float, kBiomeCount>& w) noexcept
        {
            std::size_t best = 0;
            for (std::size_t i = 1; i < kBiomeCount; ++i) if (w[i] > w[best]) best = i;
            return best;
        }

        // Matrix from explicit axes, so placement does not depend on an Euler-angle convention.
        Mat4 basisMatrix(const Vec3& p, const Vec3& x, const Vec3& y, const Vec3& z) noexcept
        {
            Mat4 m = Mat4::identity();
            m.m[0] = x.x; m.m[1] = x.y; m.m[2] = x.z;
            m.m[4] = y.x; m.m[5] = y.y; m.m[6] = y.z;
            m.m[8] = z.x; m.m[9] = z.y; m.m[10] = z.z;
            m.m[12] = p.x; m.m[13] = p.y; m.m[14] = p.z;
            return m;
        }

        // Object whose local +Z runs along `forward` (which may climb). sx/sy/sz scale the axes.
        Mat4 facing(const Vec3& p, const Vec3& forward, float sx = 1.0f, float sy = 1.0f, float sz = 1.0f) noexcept
        {
            const Vec3 f = forward.normalized();
            const Vec3 right = Vec3(f.z, 0.0f, -f.x).normalized();
            const Vec3 up = f.cross(right).normalized();
            return basisMatrix(p, right * sx, up * sy, f * sz);
        }

        // Box appended to the road mesh (and its collider): parapets, piers, viewpoint decks.
        void appendBox(std::vector<Vertex>& verts, std::vector<Vec3>& col, const Vec3& centre,
                       const Vec3& ax, const Vec3& ay, const Vec3& az, bool collide)
        {
            const Vec3 axes[3] = { ax, ay, az };
            for (int a = 0; a < 3; ++a)
                for (int side = -1; side <= 1; side += 2)
                {
                    const Vec3 n = axes[a] * static_cast<float>(side);
                    const Vec3 u = axes[(a + 1) % 3], w = axes[(a + 2) % 3];
                    Vec3 q[4] = { centre + n - u - w, centre + n + u - w, centre + n + u + w, centre + n - u + w };
                    const Vec3 nn = n.normalized();
                    if ((q[1] - q[0]).cross(q[2] - q[0]).dot(nn) < 0.0f) std::swap(q[1], q[3]);
                    const int order[6] = { 0, 1, 2, 0, 2, 3 };
                    for (int k : order)
                    {
                        // u = 0.2 is plain asphalt aggregate in the road texture.
                        verts.push_back(Vertex{ q[k].x, q[k].y, q[k].z, nn.x, nn.y, nn.z, 0.2f, 0.1f });
                        if (collide) col.push_back(q[k]);
                    }
                }
        }

        std::uint64_t cellSeed(std::uint64_t seed, int ix, int iz, std::uint64_t tag) noexcept
        {
            return deriveSubSeed(seed, ix, iz, 0x5039ULL, tag);
        }

        // Calls fn(x, z, rng) once for every jittered world-grid point owned by this chunk. Cells
        // are indexed globally, so neighbours never duplicate or skip a placement.
        template <class Fn>
        void forEachCell(std::uint64_t seed, std::uint64_t tag, float cell, float ox, float oz, float size, Fn fn)
        {
            const int x0 = static_cast<int>(std::floor(ox / cell)), x1 = static_cast<int>(std::floor((ox + size) / cell));
            const int z0 = static_cast<int>(std::floor(oz / cell)), z1 = static_cast<int>(std::floor((oz + size) / cell));
            for (int iz = z0; iz <= z1; ++iz)
                for (int ix = x0; ix <= x1; ++ix)
                {
                    DeterministicRng rng(cellSeed(seed, ix, iz, tag));
                    const float wx = (static_cast<float>(ix) + rng.range(0.05f, 0.95f)) * cell;
                    const float wz = (static_cast<float>(iz) + rng.range(0.05f, 0.95f)) * cell;
                    if (wx < ox || wx >= ox + size || wz < oz || wz >= oz + size) continue;
                    fn(wx, wz, rng);
                }
        }

        struct Building { Vec3 pos; Vec3 facingDir; Kind kind; float radius; float shade; };

        // Homes along the suburban streets plus the authored villages, farms, shelters and ruins.
        // All of it is a pure function of the network, so overlapping chunks agree.
        std::vector<Building> planSettlements(const WorldGenConfig& cfg, const NoiseField& noise, const RoadNetwork& roads,
                                              float ox, float oz, float size)
        {
            constexpr float kReach = 130.0f;
            std::vector<Building> out;
            if (!cfg.enableRoads) return out;
            const auto& net = regions::network(noise, cfg.seed);
            auto near = [&](float x, float z) { return x > ox - kReach && x < ox + size + kReach && z > oz - kReach && z < oz + size + kReach; };

            auto tryPlace = [&](int sample, float side, float setback, Kind kind, float shade) {
                const auto& q = net.samples[static_cast<std::size_t>(sample)];
                if (q.bridge) return;
                const Vec3 right(-q.tz, 0.0f, q.tx);
                Vec3 p = Vec3(q.x, 0.0f, q.z) + right * (side * (q.hw + setback));
                const float radius = kind == Kind::Barn ? 9.0f : 7.5f;
                if (regions::cityDistance(p.x, p.z) < 12.0f) return;
                const RoadQuery here = roads.queryNearestRoad(p.x, p.z);
                if (here.distance < here.halfWidth + here.shoulderWidth + 6.0f) return;
                for (const auto& pad : net.pads) if (regions::padDistance(pad, p.x, p.z) < radius + 2.0f) return;
                for (const Building& b : out) if (std::hypot(b.pos.x - p.x, b.pos.z - p.z) < 13.0f) return;
                float lo = 1e9f, hi = -1e9f;
                for (int k = 0; k < 5; ++k)
                {
                    const float dx = (k == 4) ? 0.0f : ((k & 1) ? 4.5f : -4.5f), dz = (k == 4) ? 0.0f : ((k & 2) ? 4.5f : -4.5f);
                    const float h = roads.sampleFinalHeight(p.x + dx, p.z + dz);
                    lo = std::min(lo, h); hi = std::max(hi, h);
                }
                if (hi - lo > 4.5f || lo < cfg.waterLevel + 1.0f) return;
                p.y = hi - std::min(1.2f, (hi - lo) * 0.5f);
                out.push_back(Building{ p, right * -side, kind, radius, shade });
            };

            // Suburbs: a house about every 24 m on both sides of each street.
            for (std::size_t e = 0; e < net.edges.size(); ++e)
            {
                const auto& edge = net.edges[e];
                if (net.samples[edge.first].cls != regions::RoadClass::Street) continue;
                for (int i = 4; i + 4 < edge.count; i += 6)
                {
                    const auto& q = net.samples[static_cast<std::size_t>(edge.first + i)];
                    if (!near(q.x, q.z)) continue;
                    for (int s = -1; s <= 1; s += 2)
                    {
                        DeterministicRng rng(cellSeed(cfg.seed, edge.first + i, s, 0x535542ULL));
                        if (rng.nextFloat01() < 0.12f) continue;
                        tryPlace(edge.first + i, static_cast<float>(s), rng.range(9.0f, 13.0f), Kind::House, rng.range(0.0f, 3.99f));
                    }
                }
            }
            const int total = static_cast<int>(net.samples.size());
            for (const auto& site : net.sites)
            {
                if (!near(site.x, site.z)) continue;
                const int edge = net.edgeOfSample[static_cast<std::size_t>(site.sample)];
                const auto& E = net.edges[static_cast<std::size_t>(edge)];
                auto along = [&](int offset) { return std::clamp(site.sample + offset, E.first, std::min(total - 1, E.first + E.count - 1)); };
                DeterministicRng rng(cellSeed(cfg.seed, site.sample, 0, 0x534954ULL));
                switch (site.type)
                {
                case regions::Site::Village:
                    for (int k = -5; k <= 5; ++k)
                        for (int s = -1; s <= 1; s += 2)
                        {
                            const float pick = rng.nextFloat01(), back = rng.range(9.0f, 17.0f), shade = rng.range(0.0f, 3.99f);
                            if (pick > 0.80f) continue;
                            tryPlace(along(k * 5), static_cast<float>(s), back, pick < 0.10f ? Kind::Barn : (pick < 0.22f ? Kind::Cabin : Kind::House), shade);
                        }
                    break;
                case regions::Site::Farm:
                    tryPlace(along(0), site.side, 16.0f, Kind::Barn, 1.0f);
                    tryPlace(along(6), site.side, 14.0f, Kind::House, 2.0f);
                    tryPlace(along(-7), site.side, 22.0f, Kind::Barn, 0.0f);
                    break;
                case regions::Site::Shelter:
                    tryPlace(along(0), site.side, 9.0f, Kind::Shelter, 1.0f);
                    tryPlace(along(8), site.side, 12.0f, Kind::Cabin, 2.0f);
                    break;
                case regions::Site::Ruins:
                    for (int k = -1; k <= 1; ++k) tryPlace(along(k * 5), site.side, 14.0f + 5.0f * std::abs(k), Kind::Ruin, 1.0f + k);
                    break;
                case regions::Site::Parking:
                    tryPlace(along(14), site.side, 14.0f, Kind::Cabin, 0.0f);
                    break;
                default: break;
                }
            }
            return out;
        }

        // Guardrails, parapets, poles, signs, fences, lamps and site furniture, derived from the
        // road samples whose strip midpoint lies in this chunk.
        void buildRoadside(const WorldGenConfig& cfg, const NoiseField& noise, const RoadNetwork& roads,
                           ChunkData& data, const std::vector<Building>& buildings)
        {
            if (!cfg.enableRoads) return;
            const auto& net = regions::network(noise, cfg.seed);
            const float wl = cfg.waterLevel;
            const float minX = data.coord.x * cfg.chunkSize, minZ = data.coord.z * cfg.chunkSize;
            const float maxX = minX + cfg.chunkSize, maxZ = minZ + cfg.chunkSize;
            auto owns = [&](float x, float z) { return x >= minX && x < maxX && z >= minZ && z < maxZ; };
            auto put = [&](const Mat4& m, Kind kind, float shade) {
                data.rockInstances.push_back(PropInstanceData{ m, scenery::encodeTint(kind, shade) });
            };
            // Only accept roadside spots that are clear of every carriageway, shoulder and the city.
            auto clear = [&](const Vec3& p, float margin) {
                if (regions::insideCity(p.x, p.z, 3.0f)) return false;
                for (const auto& pad : net.pads) if (regions::padDistance(pad, p.x, p.z) < 0.4f) return false;
                const RoadQuery q = roads.queryNearestRoad(p.x, p.z);
                return q.distance >= q.halfWidth + q.shoulderWidth + margin;
            };
            auto ground = [&](Vec3 p) { p.y = roads.sampleFinalHeight(p.x, p.z); return p; };
            auto solid = [&](const Vec3& centre, const Vec3& ax, const Vec3& ay, const Vec3& az) {
                std::vector<Vertex> unused;          // collider only; the visible part is instanced
                appendBox(unused, data.roadColTris, centre, ax, ay, az, true);
            };

            for (std::size_t e = 0; e < net.edges.size(); ++e)
            {
                const auto& edge = net.edges[e];
                for (int k = 0; k + 1 < edge.count; ++k)
                {
                    const auto &a = net.samples[static_cast<std::size_t>(edge.first + k)], &b = net.samples[static_cast<std::size_t>(edge.first + k + 1)];
                    const Vec3 c0(a.x, a.y, a.z), c1(b.x, b.y, b.z), mid = (c0 + c1) * 0.5f;
                    if (!owns(mid.x, mid.z)) continue;
                    const Vec3 delta = c1 - c0;
                    if (std::hypot(delta.x, delta.z) < 0.5f) continue;
                    const Vec3 dir = delta.normalized();
                    const Vec3 flat = Vec3(delta.x, 0.0f, delta.z).normalized();
                    const Vec3 right(-flat.z, 0.0f, flat.x);
                    const float hw = a.hw;
                    const bool street = a.cls == regions::RoadClass::Street, highway = a.cls == regions::RoadClass::Highway;
                    const bool mountain = a.cls == regions::RoadClass::Mountain;
                    const float fromEnd = 4.0f * std::min(k, edge.count - 1 - k);
                    auto every = [&](int n, int phase) { return k % n == phase; };

                    if (a.bridge && b.bridge)
                    {
                        const float natural = noise.sampleNaturalHeight(mid.x, mid.z);
                        const Vec3 half = dir * (delta.length() * 0.5f + 0.05f);
                        for (int s = -1; s <= 1; s += 2)
                        {
                            const Vec3 edgeOff = right * static_cast<float>(s) * (hw + 1.55f);
                            bool blocked = false;
                            for (const Vec3& point : { c0 + edgeOff, mid + edgeOff, c1 + edgeOff })
                            {
                                const RoadQuery q = roads.queryNearestRoad(point.x, point.z);
                                if (q.distance < q.halfWidth + 1.0f) blocked = true;
                            }
                            if (blocked) continue;
                            appendBox(data.roadVerts, data.roadColTris, mid + edgeOff + Vec3(0.0f, 0.62f, 0.0f),
                                      right * 0.16f, Vec3(0.0f, 0.5f, 0.0f), half, true);
                            appendBox(data.roadVerts, data.roadColTris, mid + edgeOff + Vec3(0.0f, -0.55f, 0.0f),
                                      right * 0.28f, Vec3(0.0f, 0.6f, 0.0f), half, false);
                        }
                        const float depth = (mid.y - 0.5f - natural) * 0.5f;
                        if (every(4, 1) && depth > 0.6f)
                            appendBox(data.roadVerts, data.roadColTris, Vec3(mid.x, mid.y - 0.5f - depth, mid.z),
                                      right * (hw * 0.55f), Vec3(0.0f, depth, 0.0f), flat * 0.8f, false);
                        continue;
                    }

                    const float turn = std::fabs(a.bank);
                    const BiomeType biome = noise.sampleBiome(mid.x, mid.z, mid.y).dominant;
                    bool lamps = street && fromEnd > 8.0f;
                    for (const Building& bd : buildings)
                        if (std::hypot(bd.pos.x - mid.x, bd.pos.z - mid.z) < 34.0f) { lamps = true; break; }

                    for (int s = -1; s <= 1; s += 2)
                    {
                        const Vec3 out = right * static_cast<float>(s);
                        const float verge = hw + 1.9f;
                        const Vec3 probe = mid + out * (verge + 9.0f);
                        const float drop = mid.y - roads.sampleFinalHeight(probe.x, probe.z);
                        if (drop > 3.0f && !street)
                        {
                            const Vec3 p = mid + out * (verge + 0.45f) + Vec3(0.0f, -a.bank * s * verge, 0.0f);
                            if (clear(p, 0.3f))
                            {
                                put(facing(p, dir, 1.0f, 1.0f, delta.length() / 4.0f), Kind::Guardrail, 1.0f);
                                solid(p + Vec3(0.0f, 0.55f, 0.0f), out * 0.1f, Vec3(0.0f, 0.55f, 0.0f), dir * (delta.length() * 0.5f));
                            }
                        }
                        else if (mountain && every(3, 0))
                        {
                            const Vec3 p = ground(mid + out * (verge + 0.7f));
                            if (clear(p, 0.4f)) put(facing(p, flat), Kind::Delineator, 1.0f);
                        }

                        // Wooden fences along country lanes and highways through fields.
                        if (!mountain && !street && drop < 2.0f && (biome == BiomeType::Valley || biome == BiomeType::Forest))
                        {
                            const std::uint64_t h = hashMix64(cfg.seed ^ static_cast<std::uint64_t>((edge.first + k) / 14 * 2 + (s > 0 ? 1 : 0)));
                            if ((h & 7u) < 2u)
                            {
                                const Vec3 fa = ground(c0 + out * (verge + 5.0f)), fb = ground(c1 + out * (verge + 5.0f));
                                if (fa.y > wl + 0.8f && std::fabs(fb.y - fa.y) < 2.5f && clear(fa, 3.0f) && clear(fb, 3.0f))
                                    put(facing((fa + fb) * 0.5f, fb - fa, 1.0f, 1.0f, (fb - fa).length() / 4.0f), Kind::Fence, 1.0f);
                            }
                        }
                        if (s != 1) continue;

                        const Vec3 p = ground(mid + out * (verge + 1.1f));
                        if (highway && drop < 3.0f && every(48, 12) && clear(p, 0.6f)) put(facing(p, flat), Kind::Milestone, 1.0f);
                        if (mountain && turn > 0.045f && every(5, 2) && clear(p, 0.6f))
                            put(facing(ground(mid + out * (verge + 1.5f)), flat), Kind::WarningSign, 1.0f);
                        if (lamps && every(8, 3) && clear(mid + out * (verge + 1.2f), 0.6f))
                        {
                            const Vec3 lp = ground(mid + out * (verge + 1.2f));
                            put(facing(lp, out * -1.0f), Kind::Lamp, 1.0f);
                            solid(lp + Vec3(0.0f, 2.2f, 0.0f), Vec3(0.12f, 0.0f, 0.0f), Vec3(0.0f, 2.2f, 0.0f), Vec3(0.0f, 0.0f, 0.12f));
                        }
                        if (highway && every(10, 0) && drop < 6.0f)
                        {
                            const Vec3 pp = ground(mid + out * (verge + 4.2f));
                            const int ahead = k + 10;
                            if (pp.y > wl + 0.8f && clear(pp, 2.0f))
                            {
                                put(facing(pp, flat), Kind::Pole, 1.0f);
                                solid(pp + Vec3(0.0f, 3.0f, 0.0f), Vec3(0.16f, 0.0f, 0.0f), Vec3(0.0f, 3.0f, 0.0f), Vec3(0.0f, 0.0f, 0.16f));
                                if (ahead + 1 < edge.count)
                                {
                                    const auto& n = net.samples[static_cast<std::size_t>(edge.first + ahead)];
                                    const auto& n2 = net.samples[static_cast<std::size_t>(edge.first + ahead + 1)];
                                    const Vec3 f2 = Vec3(n2.x - n.x, 0.0f, n2.z - n.z).normalized();
                                    const Vec3 q = ground(Vec3((n.x + n2.x) * 0.5f, 0.0f, (n.z + n2.z) * 0.5f) + Vec3(-f2.z, 0.0f, f2.x) * (verge + 4.2f));
                                    const Vec3 span = q - pp;
                                    if (span.length() < 60.0f && q.y > wl + 0.8f && clear(q, 2.0f))
                                        put(facing(pp + Vec3(0.0f, 7.05f, 0.0f), span, 1.0f, 1.0f, span.length()), Kind::Wire, 1.0f);
                                }
                            }
                        }
                        if (every(19, 7) && drop > 0.9f && drop <= 3.0f)
                        {
                            const Vec3 cp = ground(mid + out * (verge + 3.2f));
                            if (clear(cp, 1.8f) && cp.y > wl + 0.5f) put(facing(cp, out), Kind::Culvert, 1.0f);
                        }
                    }
                }
            }

            // Direction boards on the approaches to real junctions.
            for (std::size_t e = 0; e < net.edges.size(); ++e)
            {
                const auto& edge = net.edges[e];
                for (int end = 0; end < 2; ++end)
                {
                    const int node = end ? edge.b : edge.a;
                    if (net.nodes[static_cast<std::size_t>(node)].degree < 3 || edge.count < 14) continue;
                    const auto& q = net.samples[static_cast<std::size_t>(edge.first + (end ? edge.count - 10 : 9))];
                    if (!owns(q.x, q.z)) continue;
                    const Vec3 f = Vec3(q.tx, 0.0f, q.tz) * (end ? 1.0f : -1.0f);   // towards the junction
                    const Vec3 p = ground(Vec3(q.x, 0.0f, q.z) + Vec3(-f.z, 0.0f, f.x) * (q.hw + 4.2f));
                    if (clear(p, 1.0f) && p.y > wl + 0.8f) put(facing(p, f), Kind::DirectionBoard, 1.0f);
                }
            }

            // Rails and benches on viewpoints; posts around car parks.
            std::size_t padIndex = 0;
            for (const auto& site : net.sites)
            {
                if (site.type != regions::Site::Viewpoint && site.type != regions::Site::Parking && site.type != regions::Site::SkidPad) continue;
                const auto& pad = net.pads[padIndex++];
                if (!owns(pad.cx, pad.cz)) continue;
                const Vec3 t(pad.tx, 0.0f, pad.tz), out = Vec3(-pad.tz, 0.0f, pad.tx) * site.side;
                const Vec3 centre(pad.cx, pad.y + regions::kDeckCrown, pad.cz);
                const Vec3 rise(0.0f, pad.slope, 0.0f);
                const float edgeOut = pad.halfWide - 0.3f;
                if (site.type == regions::Site::SkidPad)
                {
                    for (float a = -pad.halfLong + 6.0f; a < pad.halfLong - 3.0f; a += 12.0f)
                        put(facing(centre + (t + rise) * a + out * edgeOut, t), Kind::Delineator, 1.0f);
                    continue;
                }
                const int rails = static_cast<int>(pad.halfLong * 2.0f / 5.0f);
                for (int i = 0; i < rails; ++i)
                {
                    const float a = -pad.halfLong + 2.5f + i * 5.0f;
                    put(facing(centre + (t + rise) * a + out * edgeOut, t, 1.0f, 1.0f, 1.25f), Kind::ViewRail, 1.0f);
                }
                solid(centre + out * edgeOut + Vec3(0.0f, 0.55f, 0.0f), out * 0.12f, Vec3(0.0f, 0.55f, 0.0f), (t + rise) * pad.halfLong);
                for (int i = -1; i <= 1; i += 2)
                    put(facing(centre + (t + rise) * (i * pad.halfLong * 0.45f) + out * (edgeOut - 1.6f), out), Kind::Bench, 1.0f);
            }
        }
    }

    ChunkGenerator::ChunkGenerator(const WorldGenConfig& cfg, const NoiseField& noiseRef, const RoadNetwork& roadRef)
        : config(cfg), noise(noiseRef), roads(roadRef)
    {
        config.sanitize();
    }

    void ChunkGenerator::buildTerrainLod(
        ChunkCoord coord,
        int res,
        std::vector<Vertex>& outVerts,
        float& outMinY,
        float& outMaxY,
        std::vector<Vec3>* outColTris
    ) const
    {
        const float cs = config.chunkSize;
        const float ox = static_cast<float>(coord.x) * cs;
        const float oz = static_cast<float>(coord.z) * cs;
        const int n = res + 1;
        const float step = cs / static_cast<float>(res);

        // Evaluate exact shared border coordinates from the global deterministic function (no drift!)
        // Use a 1-cell halo so central-difference normals are 100% seamless across chunk borders with 5x fewer queries.
        const int hn = n + 2;
        std::vector<float> hHalo(static_cast<std::size_t>(hn * hn));
        for (int hz = -1; hz <= res + 1; ++hz)
        {
            const float wz = (hz == res) ? (static_cast<float>(coord.z + 1) * cs) : (oz + static_cast<float>(hz) * step);
            for (int hx = -1; hx <= res + 1; ++hx)
            {
                const float wx = (hx == res) ? (static_cast<float>(coord.x + 1) * cs) : (ox + static_cast<float>(hx) * step);
                hHalo[static_cast<std::size_t>((hz + 1) * hn + (hx + 1))] = roads.sampleFinalHeight(wx, wz);
            }
        }

        std::vector<Vec3> pos(static_cast<std::size_t>(n * n));
        std::vector<Vec3> nrm(static_cast<std::size_t>(n * n));
        float minY = 1e9f;
        float maxY = -1e9f;
        const float twoStep = 2.0f * step;

        for (int gz = 0; gz < n; ++gz)
        {
            const float wz = (gz == res) ? (static_cast<float>(coord.z + 1) * cs) : (oz + static_cast<float>(gz) * step);
            for (int gx = 0; gx < n; ++gx)
            {
                const float wx = (gx == res) ? (static_cast<float>(coord.x + 1) * cs) : (ox + static_cast<float>(gx) * step);
                const int hx = gx + 1;
                const int hz = gz + 1;
                const float wy = hHalo[static_cast<std::size_t>(hz * hn + hx)];
                const float hL = hHalo[static_cast<std::size_t>(hz * hn + (hx - 1))];
                const float hR = hHalo[static_cast<std::size_t>(hz * hn + (hx + 1))];
                const float hD = hHalo[static_cast<std::size_t>((hz - 1) * hn + hx)];
                const float hU = hHalo[static_cast<std::size_t>((hz + 1) * hn + hx)];
                const std::size_t idx = static_cast<std::size_t>(gz * n + gx);
                pos[idx] = Vec3(wx - ox, wy, wz - oz); // Local to chunk origin
                nrm[idx] = Vec3(hL - hR, twoStep, hD - hU).normalized();
                minY = std::min(minY, wy);
                maxY = std::max(maxY, wy);
            }
        }

        outMinY = minY;
        outMaxY = maxY;
        outVerts.clear();
        outVerts.reserve(static_cast<std::size_t>(res * res * 6 + res * 24));
        if (outColTris)
        {
            outColTris->clear();
            outColTris->reserve(static_cast<std::size_t>(res * res * 6));
        }

        const float invRes = 1.0f / static_cast<float>(res);
        const int splatSize = config.splatTextureSize;
        for (int gz = 0; gz < res; ++gz)
        {
            for (int gx = 0; gx < res; ++gx)
            {
                const std::size_t i00 = static_cast<std::size_t>(gz * n + gx);
                const std::size_t i10 = i00 + 1;
                const std::size_t i01 = i00 + static_cast<std::size_t>(n);
                const std::size_t i11 = i01 + 1;

                const float u0 = splatUv(static_cast<float>(gx) * invRes, splatSize);
                const float u1 = splatUv(static_cast<float>(gx + 1) * invRes, splatSize);
                const float v0 = splatUv(static_cast<float>(gz) * invRes, splatSize);
                const float v1 = splatUv(static_cast<float>(gz + 1) * invRes, splatSize);

                // Counter-clockwise winding when viewed from +Y above
                const Vec3& p00 = pos[i00]; const Vec3& n00 = nrm[i00];
                const Vec3& p10 = pos[i10]; const Vec3& n10 = nrm[i10];
                const Vec3& p01 = pos[i01]; const Vec3& n01 = nrm[i01];
                const Vec3& p11 = pos[i11]; const Vec3& n11 = nrm[i11];

                outVerts.push_back(Vertex{ p00.x, p00.y, p00.z, n00.x, n00.y, n00.z, u0, v0 });
                outVerts.push_back(Vertex{ p01.x, p01.y, p01.z, n01.x, n01.y, n01.z, u0, v1 });
                outVerts.push_back(Vertex{ p11.x, p11.y, p11.z, n11.x, n11.y, n11.z, u1, v1 });

                outVerts.push_back(Vertex{ p00.x, p00.y, p00.z, n00.x, n00.y, n00.z, u0, v0 });
                outVerts.push_back(Vertex{ p11.x, p11.y, p11.z, n11.x, n11.y, n11.z, u1, v1 });
                outVerts.push_back(Vertex{ p10.x, p10.y, p10.z, n10.x, n10.y, n10.z, u1, v0 });

                if (outColTris)
                {
                    outColTris->push_back(Vec3(p00.x + ox, p00.y, p00.z + oz));
                    outColTris->push_back(Vec3(p01.x + ox, p01.y, p01.z + oz));
                    outColTris->push_back(Vec3(p11.x + ox, p11.y, p11.z + oz));
                    outColTris->push_back(Vec3(p00.x + ox, p00.y, p00.z + oz));
                    outColTris->push_back(Vec3(p11.x + ox, p11.y, p11.z + oz));
                    outColTris->push_back(Vec3(p10.x + ox, p10.y, p10.z + oz));
                }
            }
        }

        // Small vertical skirts along the 4 edges to eliminate any cracks between neighbouring LOD levels.
        const float sk = config.skirtDepth;
        if (sk > 0.05f && !outColTris)
        {
            const int sz = config.splatTextureSize;
            const float e0 = splatUv(0.0f, sz), e1 = splatUv(1.0f, sz);
            for (int gx = 0; gx < res; ++gx)
            {
                const float a = splatUv(gx * invRes, sz), b = splatUv((gx + 1) * invRes, sz);
                const std::size_t it0 = static_cast<std::size_t>(gx);
                const std::size_t it1 = it0 + 1;
                appendSkirtQuad(outVerts, pos[it1], nrm[it1], b, e0, pos[it0], nrm[it0], a, e0, sk);

                const std::size_t ib0 = static_cast<std::size_t>(res * n + gx);
                const std::size_t ib1 = ib0 + 1;
                appendSkirtQuad(outVerts, pos[ib0], nrm[ib0], a, e1, pos[ib1], nrm[ib1], b, e1, sk);
            }
            for (int gz = 0; gz < res; ++gz)
            {
                const float a = splatUv(gz * invRes, sz), b = splatUv((gz + 1) * invRes, sz);
                const std::size_t il0 = static_cast<std::size_t>(gz * n);
                const std::size_t il1 = il0 + static_cast<std::size_t>(n);
                appendSkirtQuad(outVerts, pos[il0], nrm[il0], e0, a, pos[il1], nrm[il1], e0, b, sk);

                const std::size_t ir0 = static_cast<std::size_t>(gz * n + res);
                const std::size_t ir1 = ir0 + static_cast<std::size_t>(n);
                appendSkirtQuad(outVerts, pos[ir1], nrm[ir1], e1, b, pos[ir0], nrm[ir0], e1, a, sk);
            }
        }
    }

    void ChunkGenerator::buildSplatTexture(
        ChunkCoord coord,
        std::shared_ptr<TextureData>& outTex,
        BiomeType& outDominant
    ) const
    {
        const int sz = config.splatTextureSize;
        const float cs = config.chunkSize;
        const float ox = static_cast<float>(coord.x) * cs;
        const float oz = static_cast<float>(coord.z) * cs;

        auto tex = std::make_shared<TextureData>();
        tex->name = "worldgen_splat_" + std::to_string(coord.x) + "_" + std::to_string(coord.z);
        tex->width = sz;
        tex->height = sz;
        tex->channels = 4;
        tex->clampToEdge = true;
        tex->pixels.resize(static_cast<std::size_t>(sz) * static_cast<std::size_t>(sz) * 4u);

        std::array<double, kBiomeCount> weightAccum{};

        // Heights every other texel (with a halo for slopes and hollows), biomes every 8 m.
        const float cellStep = cs / static_cast<float>(sz - 1);
        Grid heights;
        heights.fill(ox, oz, cs, sz / 2, 1, [this](float x, float z) { return roads.sampleFinalHeight(x, z); });
        BiomeGrid biomes;
        biomes.fill(noise, ox, oz, cs, [&heights](float lx, float lz) { return heights.at(lx, lz); });
        Grid roadDist;
        roadDist.fill(ox, oz, cs, 16, 0, [this](float x, float z) {
            return config.enableRoads ? roads.queryNearestRoad(x, z).distance : 1e9f; });

        for (int py = 0; py < sz; ++py)
        {
            const float lz = static_cast<float>(py) * cellStep;
            const float wz = (py == sz - 1) ? oz + cs : oz + lz;
            for (int px = 0; px < sz; ++px)
            {
                const float lx = static_cast<float>(px) * cellStep;
                const float wx = (px == sz - 1) ? ox + cs : ox + lx;
                const float e = heights.cell;
                const float wy = heights.at(lx, lz);
                const float hl = heights.at(lx - e, lz), hr = heights.at(lx + e, lz);
                const float hd = heights.at(lx, lz - e), hu = heights.at(lx, lz + e);
                const Vec3 nrm = Vec3(hl - hr, 2.0f * e, hd - hu).normalized();
                const float hollow = std::clamp((hl + hr + hd + hu) * 0.25f - wy, -0.6f, 0.6f);
                const std::array<float, kBiomeCount> w = biomes.at(lx, lz);
                for (std::size_t bi = 0; bi < kBiomeCount; ++bi) weightAccum[bi] += w[bi];

                // World-space detail at three scales prevents flat solid colours close up.
                const float micro = noise.fbm(wx * 0.14f, wz * 0.14f, 2, 2.0f, 0.5f, 0x3A3AULL) * 0.10f;
                const float macro = noise.fbm(wx * 0.032f, wz * 0.032f, 2, 2.0f, 0.5f, 0x4B4BULL) * 0.12f;
                const float patchy = noise.fbm(wx * 0.085f, wz * 0.085f, 1, 2.0f, 0.5f, 0x5C5CULL);
                const float speck = noise.fbm(wx * 0.61f, wz * 0.61f, 1, 2.0f, 0.5f, 0x6D6DULL);

                Vec3 col(0.0f, 0.0f, 0.0f);
                if (config.biomeDebugMode)
                {
                    for (std::size_t bi = 0; bi < kBiomeCount; ++bi)
                        col = col + NoiseField::getBiomeParams(static_cast<BiomeType>(bi)).debugColor * w[bi];
                    // Highlight chunk border crisply in debug mode
                    if (px <= 1 || py <= 1 || px >= sz - 2 || py >= sz - 2)
                        col = Vec3(0.95f, 0.78f, 0.28f);
                }
                else
                {
                    for (std::size_t bi = 0; bi < kBiomeCount; ++bi)
                    {
                        const BiomeParams& bp = NoiseField::getBiomeParams(static_cast<BiomeType>(bi));
                        const float patch = std::clamp(0.5f + macro * 2.5f + micro * 1.4f, 0.0f, 1.0f);
                        col = col + lerpV(bp.primaryColor, bp.secondaryColor, patch) * w[bi];
                    }

                    const float wValley = w[static_cast<std::size_t>(BiomeType::Valley)];
                    const float wForest = w[static_cast<std::size_t>(BiomeType::Forest)];
                    const float wDesert = w[static_cast<std::size_t>(BiomeType::Desert)];
                    const float wSnow = w[static_cast<std::size_t>(BiomeType::Snow)];
                    const float wMountain = w[static_cast<std::size_t>(BiomeType::Mountain)];
                    const float wCoast = w[static_cast<std::size_t>(BiomeType::Coast)];

                    // Meadows: straw-coloured dry patches and flower speckle.
                    col = lerpV(col, Vec3(0.52f, 0.47f, 0.22f), wValley * smoothstep(0.12f, 0.45f, patchy) * 0.55f);
                    if (speck > 0.46f && patchy < -0.05f)
                        col = lerpV(col, (patchy < -0.28f) ? Vec3(0.86f, 0.80f, 0.34f) : Vec3(0.82f, 0.82f, 0.78f), wValley * 0.6f);
                    // Forest floor: leaf litter and moss.
                    col = lerpV(col, Vec3(0.30f, 0.21f, 0.11f), wForest * smoothstep(0.02f, 0.38f, patchy + speck * 0.35f) * 0.7f);
                    col = lerpV(col, Vec3(0.09f, 0.20f, 0.08f), wForest * smoothstep(0.10f, 0.45f, -patchy) * 0.55f);
                    // Desert: wind ripples and gravel pans.
                    if (wDesert > 0.01f)
                    {
                        const float ripple = std::sin((wx * 0.82f + wz * 0.57f) * 1.35f + patchy * 5.0f);
                        col = col * (1.0f + ripple * 0.055f * wDesert);
                        col = lerpV(col, Vec3(0.55f, 0.43f, 0.30f), wDesert * smoothstep(0.20f, 0.50f, macro * 4.0f) * 0.6f);
                    }
                    // Alpine scree and coastal turf.
                    col = lerpV(col, Vec3(0.47f, 0.44f, 0.38f), wMountain * smoothstep(0.14f, 0.45f, patchy + speck * 0.3f) * 0.6f);
                    col = lerpV(col, Vec3(0.34f, 0.43f, 0.20f), wCoast * smoothstep(0.06f, 0.40f, patchy) *
                                smoothstep(config.waterLevel + 2.0f, config.waterLevel + 4.0f, wy) * 0.8f);

                    // Slope-based rock exposure with strata bands.
                    const float slope = 1.0f - std::clamp(nrm.y, 0.0f, 1.0f);
                    const float rockMask = smoothstep(0.07f, 0.22f, slope + micro * 0.25f);
                    if (rockMask > 0.001f)
                    {
                        const float strata = 0.82f + 0.13f * std::sin(wy * 0.95f + micro * 8.0f)
                                                   + 0.09f * std::sin(wy * 0.31f + patchy * 3.0f);
                        const Vec3 desertRock(0.62f, 0.36f, 0.21f);
                        const Vec3 alpineRock(0.41f, 0.39f, 0.36f);
                        const Vec3 rCol = lerpV(alpineRock, desertRock, wDesert) * (strata * (1.0f + speck * 0.10f));
                        col = lerpV(col, rCol, rockMask);
                    }

                    // Snow: ragged snow line, bare windblown ridges, blue shade in hollows.
                    const float snowElev = smoothstep(std::max(config.snowLineY, regions::kSnowLine) - 10.0f, std::max(config.snowLineY, regions::kSnowLine) + 12.0f,
                                                      wy + patchy * 14.0f + hollow * 8.0f);
                    const float snowSlope = 1.0f - smoothstep(0.22f, 0.42f, slope);
                    const float snowMask = std::max(snowElev, wSnow * 0.85f) * snowSlope * (1.0f - wDesert * 0.85f);
                    if (snowMask > 0.001f)
                    {
                        Vec3 snowCol(0.86f + micro * 0.10f, 0.89f + micro * 0.08f, 0.93f + micro * 0.06f);
                        snowCol = lerpV(snowCol, Vec3(0.70f, 0.77f, 0.90f), std::clamp(hollow * 2.0f, 0.0f, 1.0f));
                        col = lerpV(col, snowCol, snowMask);
                    }

                    // Shore: dry sand, then a wet dark band, then a bed that darkens with depth.
                    if (wy < config.waterLevel + 2.4f)
                    {
                        const float sand = 1.0f - smoothstep(config.waterLevel + 0.9f, config.waterLevel + 2.4f, wy + patchy * 0.8f);
                        col = lerpV(col, Vec3(0.66f, 0.57f, 0.40f) * (1.0f + speck * 0.07f), sand * 0.8f);
                        const float wet = 1.0f - smoothstep(config.waterLevel + 0.05f, config.waterLevel + 0.7f, wy);
                        col = lerpV(col, Vec3(0.36f, 0.30f, 0.21f), wet * 0.8f);
                        const float deep = smoothstep(0.6f, 5.0f, config.waterLevel - wy);
                        col = lerpV(col, Vec3(0.10f, 0.17f, 0.16f), deep * 0.85f);
                    }

                    // Gravel shoulder blend right next to road asphalt
                    if (roadDist.at(lx, lz) < 24.0f)
                    {
                        const RoadQuery rq = roads.queryNearestRoad(wx, wz);
                        const float inner = rq.halfWidth + rq.shoulderWidth;
                        if (rq.distance < inner + 3.2f && wy > config.waterLevel + 0.5f)
                        {
                            const float grav = 1.0f - smoothstep(inner, inner + 3.2f, rq.distance + patchy * 1.4f);
                            col = lerpV(col, Vec3(0.41f, 0.38f, 0.33f) * (1.0f + speck * 0.16f), grav * 0.82f);
                        }
                    }

                    // Cheap baked occlusion: hollows darker, crests lighter.
                    col = col * (1.0f + micro * 0.65f) * (1.0f - hollow * 0.30f);
                    if (config.showChunkBounds && (px == 0 || py == 0))
                        col = Vec3(0.95f, 0.78f, 0.28f);
                }

                const std::size_t idx = (static_cast<std::size_t>(py) * static_cast<std::size_t>(sz) + static_cast<std::size_t>(px)) * 4u;
                tex->pixels[idx + 0] = static_cast<std::uint8_t>(std::clamp(col.x * 255.0f, 0.0f, 255.0f));
                tex->pixels[idx + 1] = static_cast<std::uint8_t>(std::clamp(col.y * 255.0f, 0.0f, 255.0f));
                tex->pixels[idx + 2] = static_cast<std::uint8_t>(std::clamp(col.z * 255.0f, 0.0f, 255.0f));
                tex->pixels[idx + 3] = 255;
            }
        }

        double bestSum = -1.0;
        BiomeType bestB = BiomeType::Valley;
        for (std::size_t bi = 0; bi < kBiomeCount; ++bi)
        {
            if (weightAccum[bi] > bestSum)
            {
                bestSum = weightAccum[bi];
                bestB = static_cast<BiomeType>(bi);
            }
        }
        outDominant = bestB;
        outTex = std::move(tex);
    }

    void ChunkGenerator::buildWaterGrid(ChunkCoord coord, float chunkMinY, std::vector<Vertex>& outVerts) const
    {
        outVerts.clear();
        if (!config.enableWater) return;

        // Water is meshed only where the ground dips below it. U stores depth, which the water
        // texture turns into foam, shallow and deep colours with matching transparency.
        constexpr int kCells = 16;
        const float cs = config.chunkSize;
        const float ox = static_cast<float>(coord.x) * cs;
        const float oz = static_cast<float>(coord.z) * cs;

        Grid bed;
        bool filled = false;
        auto surface = [&](float y, auto&& include) {
            if (!filled)
            {
                bed.fill(ox, oz, cs, kCells, 0, [this](float x, float z) { return roads.sampleFinalHeight(x, z); });
                filled = true;
            }
            auto vertex = [&](int gx, int gz) {
                const float lx = static_cast<float>(gx) * bed.cell, lz = static_cast<float>(gz) * bed.cell;
                const float depth = y - bed.v[static_cast<std::size_t>(gz * bed.n + gx)];
                const float u = std::clamp(depth / 6.0f, 0.02f, 0.98f);
                const float v = (oz + lz + (ox + lx) * 0.35f) / 24.0f;
                return Vertex{ lx, y, lz, 0.0f, 1.0f, 0.0f, u, v };
            };
            for (int gz = 0; gz < kCells; ++gz)
                for (int gx = 0; gx < kCells; ++gx)
                {
                    const std::size_t i = static_cast<std::size_t>(gz * bed.n + gx);
                    const std::size_t j = i + static_cast<std::size_t>(bed.n);
                    if (std::min({ bed.v[i], bed.v[i + 1], bed.v[j], bed.v[j + 1] }) >= y + 0.15f) continue;
                    if (!include(ox + (gx + 0.5f) * bed.cell, oz + (gz + 0.5f) * bed.cell)) continue;
                    outVerts.push_back(vertex(gx, gz));
                    outVerts.push_back(vertex(gx, gz + 1));
                    outVerts.push_back(vertex(gx + 1, gz + 1));
                    outVerts.push_back(vertex(gx, gz));
                    outVerts.push_back(vertex(gx + 1, gz + 1));
                    outVerts.push_back(vertex(gx + 1, gz));
                }
        };

        if (chunkMinY < config.waterLevel + 0.15f)
            surface(config.waterLevel, [](float x, float z) { return !regions::insideCity(x, z, 4.0f); });
        for (const auto& t : regions::kTarns)
        {
            if (t.x + t.r * 1.5f < ox || t.x - t.r * 1.5f > ox + cs || t.z + t.r * 1.5f < oz || t.z - t.r * 1.5f > oz + cs) continue;
            surface(t.level, [&t](float x, float z) { return std::hypot(x - t.x, z - t.z) < t.r * 1.4f; });
        }
    }

    void ChunkGenerator::buildVegetation(ChunkCoord coord, ChunkData& data) const
    {
        const float cs = config.chunkSize;
        const float ox = static_cast<float>(coord.x) * cs;
        const float oz = static_cast<float>(coord.z) * cs;
        const float wl = config.waterLevel;

        // Infrastructure first: it exists even when vegetation is switched off.
        const std::vector<Building> buildings = planSettlements(config, noise, roads, ox, oz, cs);
        buildRoadside(config, noise, roads, data, buildings);
        for (const Building& b : buildings)
        {
            if (b.pos.x < ox || b.pos.x >= ox + cs || b.pos.z < oz || b.pos.z >= oz + cs) continue;
            const Mat4 m = facing(b.pos, b.facingDir);
            data.rockInstances.push_back(PropInstanceData{ m, scenery::encodeTint(b.kind, b.shade) });
            std::vector<Vertex> unused;
            const Vec3 f = b.facingDir.normalized();
            const Vec3 r(f.z, 0.0f, -f.x);
            const float hx = (b.kind == Kind::Barn) ? 4.5f : (b.kind == Kind::Shelter ? 2.4f : 3.4f);
            const float hz = (b.kind == Kind::Barn) ? 3.6f : (b.kind == Kind::Shelter ? 1.6f : 2.8f);
            appendBox(unused, data.roadColTris, b.pos + Vec3(0.0f, 1.4f, 0.0f), r * hx, Vec3(0.0f, 1.8f, 0.0f), f * hz, true);
        }

        if (!config.enableVegetation || config.vegetationDensity <= 0.01f) return;
        const float density = config.vegetationDensity;

        Grid heights;
        heights.fill(ox, oz, cs, 32, 1, [this](float x, float z) { return roads.sampleFinalHeight(x, z); });
        BiomeGrid biomes;
        biomes.fill(noise, ox, oz, cs, [&heights](float lx, float lz) { return heights.at(lx, lz); });
        Grid clumps, glades, stand, roadDist;
        clumps.fill(ox, oz, cs, 16, 0, [this](float x, float z) { return noise.fbm(x * 0.011f, z * 0.011f, 2, 2.0f, 0.5f, 0x7A01ULL); });
        glades.fill(ox, oz, cs, 16, 0, [this](float x, float z) { return noise.fbm(x * 0.027f, z * 0.027f, 2, 2.0f, 0.5f, 0x7A02ULL); });
        stand.fill(ox, oz, cs, 8, 0, [this](float x, float z) { return noise.fbm(x * 0.0031f, z * 0.0031f, 2, 2.0f, 0.5f, 0x7A03ULL); });
        roadDist.fill(ox, oz, cs, 32, 0, [this](float x, float z) {
            return config.enableRoads ? roads.queryNearestRoad(x, z).distance : 1e9f; });

        struct Site { float x, y, z, slopeY, roadD; std::array<float, kBiomeCount> w; };
        // Everything that needs an exact query happens here, after the cheap probability test.
        auto place = [&](float wx, float wz, float minSlopeY, float roadClear, float minAbove, Site& s) {
            const float lx = wx - ox, lz = wz - oz;
            const float e = heights.cell;
            s.slopeY = Vec3(heights.at(lx - e, lz) - heights.at(lx + e, lz), 2.0f * e,
                            heights.at(lx, lz - e) - heights.at(lx, lz + e)).normalized().y;
            if (s.slopeY < minSlopeY) return false;
            for (const Building& b : buildings)
                if (std::hypot(b.pos.x - wx, b.pos.z - wz) < b.radius) return false;
            s.roadD = roadDist.at(lx, lz);
            if (config.enableRoads && s.roadD < 30.0f)
            {
                const RoadQuery q = roads.queryNearestRoad(wx, wz);
                s.roadD = q.distance;
                if (q.distance < q.halfWidth + q.shoulderWidth + roadClear) return false;
            }
            if (regions::insideCity(wx, wz, 7.0f)) return false;
            const auto& net = regions::network(noise, config.seed);
            for (const auto& pad : net.pads)
                if (regions::padDistance(pad, wx, wz) < 2.0f + roadClear) return false;
            s.x = wx; s.z = wz;
            s.y = roads.sampleFinalHeight(wx, wz);
            for (const auto& t : regions::kTarns)
                if (s.y < t.level + 0.4f && std::hypot(wx - t.x, wz - t.z) < t.r * 1.5f) return false;
            return s.y >= wl + minAbove;
        };
        auto add = [](std::vector<PropInstanceData>& list, const Site& s, float yaw, float scale, float sink, const Vec3& tint) {
            list.push_back(PropInstanceData{
                Mat4::fromTRS(Vec3(s.x, s.y - sink * scale, s.z), Vec3(0.0f, yaw, 0.0f), Vec3(scale, scale, scale)), tint });
        };
        // Tree cover: dense stands, open ground between them, and clearings inside the stands.
        auto cover = [&](float lx, float lz) {
            const float c = 0.10f + 1.75f * smoothstep(-0.14f, 0.20f, clumps.at(lx, lz));
            return c * (1.0f - 0.92f * smoothstep(0.17f, 0.27f, glades.at(lx, lz)));
        };

        static const float kPine[kBiomeCount]   = { 0.40f, 0.07f, 0.00f, 0.60f, 0.15f, 0.04f };
        static const float kLeaf[kBiomeCount]   = { 0.02f, 0.20f, 0.00f, 0.30f, 0.00f, 0.09f };
        static const float kDead[kBiomeCount]   = { 0.015f, 0.008f, 0.035f, 0.02f, 0.03f, 0.02f };
        static const float kLogs[kBiomeCount]   = { 0.025f, 0.006f, 0.000f, 0.075f, 0.015f, 0.012f };
        static const float kBush[kBiomeCount]   = { 0.10f, 0.20f, 0.075f, 0.36f, 0.02f, 0.28f };
        static const float kRocks[kBiomeCount]  = { 0.55f, 0.09f, 0.36f, 0.14f, 0.46f, 0.20f };
        static const float kGrass[kBiomeCount]  = { 0.13f, 0.50f, 0.035f, 0.24f, 0.00f, 0.36f };
        static const float kBloom[kBiomeCount]  = { 0.05f, 0.17f, 0.00f, 0.03f, 0.00f, 0.07f };
        static const float kCactus[kBiomeCount] = { 0.00f, 0.00f, 0.000f, 0.00f, 0.00f, 0.00f };

        // Conifers and cacti.
        forEachCell(config.seed, 0x101ULL, 8.5f, ox, oz, cs, [&](float wx, float wz, DeterministicRng& rng) {
            const float lx = wx - ox, lz = wz - oz;
            const auto w = biomes.at(lx, lz);
            const float roll = rng.nextFloat01();
            const float h = heights.at(lx, lz);
            const float treeline = 1.0f - smoothstep(125.0f, 165.0f, h);
            const float pine = blendTable(w, kPine) * cover(lx, lz) * treeline * (1.0f - stand.at(lx, lz) * 1.2f) * density;
            const float cactus = blendTable(w, kCactus) * density;
            if (roll > pine + cactus) return;
            Site s;
            if (!place(wx, wz, 0.80f, 3.6f, 0.9f, s)) return;
            const float yaw = rng.range(0.0f, 360.0f);
            const float t = rng.range(0.80f, 1.15f);
            if (roll > pine)
            {
                add(data.rockInstances, s, yaw, rng.range(0.7f, 1.5f), 0.05f, scenery::encodeTint(Kind::Cactus, t));
                return;
            }
            const std::size_t dom = dominantOf(w);
            const bool snowy = dom == static_cast<std::size_t>(BiomeType::Snow) || s.y > std::max(config.snowLineY, regions::kSnowLine) - 8.0f;
            const Vec3 tint = snowy ? Vec3(t * 1.35f, t * 1.55f, t * 1.85f)
                                    : Vec3(t * (0.90f + stand.at(lx, lz) * 0.5f), t * 1.02f, t * 0.90f);
            // Younger trees gather at the thin edges of a stand.
            const float young = (cover(lx, lz) < 0.6f && rng.nextFloat01() < 0.55f) ? 0.55f : 1.0f;
            add(data.pineInstances, s, yaw, rng.range(3.6f, 7.6f) * young, 0.08f, tint);
        });

        // Broadleaf trees, dead snags and fallen logs.
        forEachCell(config.seed, 0x505ULL, 11.0f, ox, oz, cs, [&](float wx, float wz, DeterministicRng& rng) {
            const float lx = wx - ox, lz = wz - oz;
            const auto w = biomes.at(lx, lz);
            const float roll = rng.nextFloat01();
            const float h = heights.at(lx, lz);
            const float lowland = 1.0f - smoothstep(34.0f, 62.0f, h);
            const float leaf = blendTable(w, kLeaf) * cover(lx, lz) * lowland * (1.0f + stand.at(lx, lz) * 1.6f) * density;
            const float dead = blendTable(w, kDead) * density;
            const float log = blendTable(w, kLogs) * density;
            if (roll > leaf + dead + log) return;
            Site s;
            if (!place(wx, wz, 0.82f, 3.8f, 0.8f, s)) return;
            const float yaw = rng.range(0.0f, 360.0f);
            const float t = rng.range(0.82f, 1.12f);
            if (roll <= leaf)
            {
                // A share of each stand has turned: olive and gold among the greens.
                const float autumn = (rng.nextFloat01() < 0.10f) ? 1.0f : 0.0f;
                add(data.bushInstances, s, yaw, rng.range(0.75f, 1.45f), 0.05f,
                    scenery::encodeTint(Kind::Broadleaf, t * (1.0f + autumn * 0.9f), t * (1.0f + autumn * 0.15f), t * 0.9f));
            }
            else if (roll <= leaf + dead)
                add(data.rockInstances, s, yaw, rng.range(0.7f, 1.3f), 0.05f, scenery::encodeTint(Kind::DeadTree, t));
            else
                add(data.rockInstances, s, yaw, rng.range(0.7f, 1.4f), 0.06f, scenery::encodeTint(Kind::Log, t));
        });

        // Bushes and shrubs, thicker near water and beside forest roads.
        forEachCell(config.seed, 0x202ULL, 8.0f, ox, oz, cs, [&](float wx, float wz, DeterministicRng& rng) {
            const float lx = wx - ox, lz = wz - oz;
            const auto w = biomes.at(lx, lz);
            const float roll = rng.nextFloat01();
            const float damp = 1.0f - smoothstep(wl + 1.0f, wl + 5.0f, heights.at(lx, lz));
            const float roadside = (roadDist.at(lx, lz) < 16.0f) ? 1.25f : 1.0f;
            const float p = blendTable(w, kBush) * (0.55f + 0.75f * smoothstep(-0.2f, 0.2f, -glades.at(lx, lz) + clumps.at(lx, lz)))
                          * (1.0f + damp * 0.8f) * roadside * (1.0f - smoothstep(70.0f, 95.0f, heights.at(lx, lz))) * density;
            if (roll > p) return;
            Site s;
            if (!place(wx, wz, 0.74f, 2.4f, 0.65f, s)) return;
            const float t = rng.range(0.80f, 1.15f);
            const std::size_t dom = dominantOf(w);
            Vec3 tint(t * 0.92f, t * 1.04f, t * 0.88f);
            float scale = rng.range(0.75f, 1.7f);
            if (dom == static_cast<std::size_t>(BiomeType::Desert)) { tint = Vec3(t * 1.35f, t * 1.0f, t * 0.62f); scale *= 0.7f; }
            else if (dom == static_cast<std::size_t>(BiomeType::Snow)) { tint = Vec3(t * 1.5f, t * 1.65f, t * 1.9f); scale *= 0.7f; }
            else if (dom == static_cast<std::size_t>(BiomeType::Coast)) tint = Vec3(t * 1.05f, t * 1.02f, t * 0.78f);
            add(data.bushInstances, s, rng.range(0.0f, 360.0f), scale, 0.06f, tint);
        });

        // Rock clusters: one larger boulder with smaller stones gathered around it.
        forEachCell(config.seed, 0x303ULL, 19.0f, ox, oz, cs, [&](float wx, float wz, DeterministicRng& rng) {
            const float lx = wx - ox, lz = wz - oz;
            const auto w = biomes.at(lx, lz);
            const float roll = rng.nextFloat01();
            const float roadD = roadDist.at(lx, lz);
            const float cuttings = (roadD < 24.0f && dominantOf(w) == static_cast<std::size_t>(BiomeType::Mountain)) ? 1.6f : 1.0f;
            if (roll > blendTable(w, kRocks) * cuttings * density) return;
            const std::size_t dom = dominantOf(w);
            const bool big = rng.nextFloat01() < 0.16f;
            const int stones = 1 + static_cast<int>(rng.range(0.0f, 3.6f));
            const float t = rng.range(0.82f, 1.12f);
            const Vec3 tint = (dom == static_cast<std::size_t>(BiomeType::Desert)) ? Vec3(t * 1.35f, t * 0.95f, t * 0.68f)
                            : (dom == static_cast<std::size_t>(BiomeType::Snow)) ? Vec3(t * 1.20f, t * 1.26f, t * 1.38f)
                            : Vec3(t, t, t);
            float mainScale = rng.range(1.1f, 2.4f) * (big ? 2.4f : 1.0f);
            for (int k = 0; k < stones; ++k)
            {
                const float a = rng.range(0.0f, 6.2831853f);
                const float r = (k == 0) ? 0.0f : rng.range(1.0f, 3.2f) * (big ? 1.8f : 1.0f);
                const float sx = std::clamp(wx + std::cos(a) * r, ox, ox + cs - 0.01f);
                const float sz = std::clamp(wz + std::sin(a) * r, oz, oz + cs - 0.01f);
                const float scale = (k == 0) ? mainScale : rng.range(0.45f, 1.0f);
                const float yaw = rng.range(0.0f, 360.0f);
                Site s;
                if (place(sx, sz, 0.50f, 2.8f + scale * 0.6f, 0.65f + 0.18f * scale, s)) add(data.rockInstances, s, yaw, scale, 0.18f, tint);
            }
        });

        // Grass tufts, wildflower drifts and reeds at the water's edge.
        forEachCell(config.seed, 0x404ULL, 5.2f, ox, oz, cs, [&](float wx, float wz, DeterministicRng& rng) {
            const float lx = wx - ox, lz = wz - oz;
            const auto w = biomes.at(lx, lz);
            const float roll = rng.nextFloat01();
            const float h = heights.at(lx, lz);
            const bool reeds = h < wl + 1.5f && h > wl + 0.65f;
            const float roadside = (roadDist.at(lx, lz) < 15.0f) ? 1.35f : 1.0f;
            float p = blendTable(w, kGrass) * roadside * (0.7f + 0.6f * smoothstep(-0.2f, 0.2f, clumps.at(lx, lz)))
                    * (1.0f - smoothstep(66.0f, 90.0f, h)) * density;
            if (reeds) p = 0.6f * (1.0f - w[static_cast<std::size_t>(BiomeType::Snow)]) * density;
            if (roll > p) return;
            Site s;
            if (!place(wx, wz, 0.76f, 1.4f, 0.65f, s)) return;
            const float t = rng.range(0.82f, 1.18f);
            const std::size_t dom = dominantOf(w);
            Vec3 tint(t, t, t);
            float scale = rng.range(0.75f, 1.55f);
            if (reeds) { tint = Vec3(t * 1.5f, t * 1.3f, t * 0.8f); scale = rng.range(1.5f, 2.3f); }
            else if (glades.at(lx, lz) > 0.06f && rng.nextFloat01() < blendTable(w, kBloom) * 4.0f)
            {
                // One colour per drift. Values above 1 lift the green grass material.
                const std::uint64_t h64 = hashMix64(config.seed ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(static_cast<int>(std::floor(wx / 26.0f)))) << 32)
                                                    ^ static_cast<std::uint32_t>(static_cast<int>(std::floor(wz / 26.0f))));
                switch (h64 % 4u)
                {
                case 0:  tint = Vec3(3.6f, 2.4f, 0.55f); break;  // yellow
                case 1:  tint = Vec3(3.4f, 2.5f, 4.6f);  break;  // white
                case 2:  tint = Vec3(2.4f, 0.9f, 3.9f);  break;  // lilac
                default: tint = Vec3(3.8f, 0.75f, 0.9f); break;  // red
                }
                scale *= 0.62f;
            }
            else if (dom == static_cast<std::size_t>(BiomeType::Desert)) tint = Vec3(t * 2.1f, t * 1.45f, t * 0.95f);
            else if (dom == static_cast<std::size_t>(BiomeType::Coast))  tint = Vec3(t * 1.45f, t * 1.22f, t * 0.92f);
            add(data.grassInstances, s, rng.range(0.0f, 360.0f), scale, 0.04f, tint);
        });
    }

    ChunkData ChunkGenerator::generate(ChunkCoord coord) const
    {
        const auto t0 = std::chrono::steady_clock::now();
        ChunkData data{};
        data.coord = coord;
        data.worldSeed = config.seed;
        data.origin = config.chunkOrigin(coord);

        float dummyMin = 0.0f, dummyMax = 0.0f;
        buildTerrainLod(coord, config.terrainResLod0, data.terrainLodVerts[0], data.minY, data.maxY, nullptr);
        buildTerrainLod(coord, config.terrainResLod1, data.terrainLodVerts[1], dummyMin, dummyMax, nullptr);
        buildTerrainLod(coord, config.terrainResLod2, data.terrainLodVerts[2], dummyMin, dummyMax, nullptr);

        // Lightweight Jolt static collision mesh
        std::vector<Vertex> unusedColVerts;
        buildTerrainLod(coord, config.collisionRes, unusedColVerts, dummyMin, dummyMax, &data.terrainColTris);

        // Multi-biome continuous splat albedo texture
        buildSplatTexture(coord, data.splatTexture, data.dominantBiome);
        data.terrainSurface = biomeSurfaceMaterial(data.dominantBiome);

        // Continuous world-space roads intersecting this chunk
        roads.buildChunkRoadGeometry(coord, data.roadVerts, data.roadColTris);
        data.hasRoad = !data.roadVerts.empty();

        // Lightweight translucent water plane (coast ocean / valley rivers)
        buildWaterGrid(coord, data.minY, data.waterVerts);
        data.hasWater = !data.waterVerts.empty();

        // Deterministic biome-dependent instanced props
        buildVegetation(coord, data);

        const auto t1 = std::chrono::steady_clock::now();
        data.generationMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
        return data;
    }

    std::shared_ptr<TextureData> ChunkGenerator::createAsphaltTexture(int size)
    {
        const int sz = std::clamp(size, 64, 512);
        auto tex = std::make_shared<TextureData>();
        tex->name = "horizon_world_asphalt";
        tex->width = sz;
        tex->height = sz;
        tex->channels = 4;
        tex->pixels.resize(static_cast<std::size_t>(sz) * static_cast<std::size_t>(sz) * 4u);

        for (int y = 0; y < sz; ++y)
        {
            const float v = static_cast<float>(y) / static_cast<float>(sz);
            for (int x = 0; x < sz; ++x)
            {
                const float u = static_cast<float>(x) / static_cast<float>(sz);
                // Deterministic subtle aggregate grain
                const std::uint64_t h = hashMix64(static_cast<std::uint64_t>(y * 4099 + x * 131));
                const float grain = (static_cast<float>(h >> 48) / 65536.0f - 0.5f) * 18.0f;

                float r = 46.0f + grain;
                float g = 46.0f + grain;
                float b = 49.0f + grain;

                // Subtle tire wear ruts
                const float rutL = std::exp(-std::pow((u - 0.28f) / 0.09f, 2.0f)) * 10.0f;
                const float rutR = std::exp(-std::pow((u - 0.72f) / 0.09f, 2.0f)) * 10.0f;
                r -= (rutL + rutR); g -= (rutL + rutR); b -= (rutL + rutR);

                // Crisp white outer lane edge lines
                if ((u >= 0.055f && u <= 0.078f) || (u >= 0.922f && u <= 0.945f))
                {
                    r = 216.0f + grain * 0.4f; g = 214.0f + grain * 0.4f; b = 208.0f + grain * 0.4f;
                }
                // Dashed golden-amber highway centerline
                else if (u >= 0.488f && u <= 0.512f && (std::fmod(v * 2.0f, 1.0f) < 0.54f))
                {
                    r = 218.0f + grain * 0.4f; g = 176.0f + grain * 0.4f; b = 58.0f + grain * 0.4f;
                }

                const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(sz) + static_cast<std::size_t>(x)) * 4u;
                tex->pixels[idx + 0] = static_cast<std::uint8_t>(std::clamp(r, 0.0f, 255.0f));
                tex->pixels[idx + 1] = static_cast<std::uint8_t>(std::clamp(g, 0.0f, 255.0f));
                tex->pixels[idx + 2] = static_cast<std::uint8_t>(std::clamp(b, 0.0f, 255.0f));
                tex->pixels[idx + 3] = 255;
            }
        }
        return tex;
    }

    std::shared_ptr<TextureData> ChunkGenerator::createWaterTexture(int size)
    {
        const int sz = std::clamp(size, 64, 256);
        auto tex = std::make_shared<TextureData>();
        tex->name = "horizon_world_water";
        tex->width = sz;
        tex->height = sz;
        tex->channels = 4;
        tex->pixels.resize(static_cast<std::size_t>(sz) * static_cast<std::size_t>(sz) * 4u);
        // U is water depth (see buildWaterQuad): foam line, turquoise shallows, deep blue, with
        // opacity rising with depth. V runs along the surface and tiles seamlessly.
        for (int y = 0; y < sz; ++y)
        {
            const float v = static_cast<float>(y) / static_cast<float>(sz) * 6.2831853f;
            for (int x = 0; x < sz; ++x)
            {
                const float u = static_cast<float>(x) / static_cast<float>(sz - 1);
                const float ripple = 0.5f * std::sin(v * 3.0f + u * 17.0f) + 0.3f * std::sin(v * 7.0f - u * 29.0f)
                                   + 0.2f * std::sin(v * 13.0f + u * 41.0f);
                const float deep = smoothstep(0.04f, 0.75f, u);
                Vec3 col = lerpV(Vec3(0.24f, 0.50f, 0.48f), Vec3(0.035f, 0.17f, 0.30f), deep);
                col = col * (1.0f + ripple * 0.13f);
                float alpha = 0.48f + 0.44f * deep;
                const float foam = (1.0f - smoothstep(0.025f, 0.085f, u + ripple * 0.022f));
                col = lerpV(col, Vec3(0.86f, 0.90f, 0.88f), foam * 0.85f);
                alpha = std::max(alpha, foam * 0.82f);
                const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(sz) + static_cast<std::size_t>(x)) * 4u;
                tex->pixels[idx + 0] = static_cast<std::uint8_t>(std::clamp(col.x * 255.0f, 0.0f, 255.0f));
                tex->pixels[idx + 1] = static_cast<std::uint8_t>(std::clamp(col.y * 255.0f, 0.0f, 255.0f));
                tex->pixels[idx + 2] = static_cast<std::uint8_t>(std::clamp(col.z * 255.0f, 0.0f, 255.0f));
                tex->pixels[idx + 3] = static_cast<std::uint8_t>(std::clamp(alpha * 255.0f, 0.0f, 255.0f));
            }
        }
        return tex;
    }
}
