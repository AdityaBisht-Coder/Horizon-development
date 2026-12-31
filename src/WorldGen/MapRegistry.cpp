#include "horizon/WorldGen/MapRegistry.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace horizon::worldgen
{
    namespace fs = std::filesystem;

    namespace
    {
        std::string trim(const std::string& s)
        {
            std::size_t b = 0;
            while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
            std::size_t e = s.size();
            while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
            return s.substr(b, e - b);
        }

        std::string toLower(std::string s)
        {
            for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            return s;
        }

        bool parseBool(const std::string& s, bool fallback) noexcept
        {
            const std::string lo = toLower(trim(s));
            if (lo == "1" || lo == "true" || lo == "yes" || lo == "on") return true;
            if (lo == "0" || lo == "false" || lo == "no" || lo == "off") return false;
            return fallback;
        }

        bool parseVec3(const std::string& s, Vec3& out) noexcept
        {
            std::string clean = s;
            for (char& c : clean) if (c == ',') c = ' ';
            std::istringstream iss(clean);
            float x = 0.0f, y = 0.0f, z = 0.0f;
            if (!(iss >> x >> y >> z)) return false;
            out = Vec3(x, y, z);
            return true;
        }

        bool parseFloat(const std::string& s, float& out) noexcept
        {
            try
            {
                std::size_t pos = 0;
                const float v = std::stof(trim(s), &pos);
                if (pos == 0) return false;
                out = v;
                return true;
            }
            catch (...) { return false; }
        }

        std::vector<std::string> parseTags(const std::string& s)
        {
            std::vector<std::string> out;
            std::istringstream iss(s);
            std::string item;
            while (std::getline(iss, item, ','))
            {
                const std::string t = trim(item);
                if (!t.empty()) out.push_back(t);
            }
            return out;
        }
    }

    const char* mapCategoryToString(MapCategory category) noexcept
    {
        switch (category)
        {
        case MapCategory::City:            return "City";
        case MapCategory::ProceduralWorld: return "Procedural Open World";
        case MapCategory::Mountain:        return "Mountain";
        case MapCategory::Forest:          return "Forest";
        case MapCategory::Valley:          return "Valley";
        case MapCategory::Desert:          return "Desert";
        case MapCategory::Countryside:     return "Countryside";
        default:                           return "Environment";
        }
    }

    bool parseMapCategory(const std::string& text, MapCategory& outCategory) noexcept
    {
        const std::string lo = toLower(trim(text));
        if (lo == "city") { outCategory = MapCategory::City; return true; }
        if (lo == "procedural" || lo == "procedural_world" || lo == "open_world")
        { outCategory = MapCategory::ProceduralWorld; return true; }
        if (lo == "mountain") { outCategory = MapCategory::Mountain; return true; }
        if (lo == "forest") { outCategory = MapCategory::Forest; return true; }
        if (lo == "valley") { outCategory = MapCategory::Valley; return true; }
        if (lo == "desert") { outCategory = MapCategory::Desert; return true; }
        if (lo == "countryside") { outCategory = MapCategory::Countryside; return true; }
        return false;
    }

    const char* mapColliderModeToString(MapColliderMode mode) noexcept
    {
        switch (mode)
        {
        case MapColliderMode::AllSolidSplit: return "all_solid_split";
        case MapColliderMode::PerMeshSolid:  return "per_mesh_solid";
        case MapColliderMode::RoadAndGround: return "road_and_ground";
        case MapColliderMode::Procedural:    return "procedural";
        default:                             return "all_solid_split";
        }
    }

    bool parseMapColliderMode(const std::string& text, MapColliderMode& outMode) noexcept
    {
        const std::string lo = toLower(trim(text));
        if (lo == "all_solid_split" || lo == "split") { outMode = MapColliderMode::AllSolidSplit; return true; }
        if (lo == "per_mesh_solid" || lo == "per_mesh") { outMode = MapColliderMode::PerMeshSolid; return true; }
        if (lo == "road_and_ground" || lo == "ground") { outMode = MapColliderMode::RoadAndGround; return true; }
        if (lo == "procedural") { outMode = MapColliderMode::Procedural; return true; }
        return false;
    }

    void MapRegistry::clear() noexcept
    {
        entries.clear();
    }

    bool MapRegistry::registerEntry(const MapDefinition& def)
    {
        if (def.id.empty() || def.displayName.empty()) return false;
        for (const auto& existing : entries)
        {
            if (existing.id == def.id) return false;
        }
        entries.push_back(def);
        return true;
    }

    bool MapRegistry::loadFromFile(const std::string& filepath, std::string* outError)
    {
        std::ifstream f(filepath);
        if (!f.is_open())
        {
            if (outError) *outError = "Cannot open map config: " + filepath;
            return false;
        }

        MapDefinition def{};
        bool sawHeader = false;
        std::string line;
        while (std::getline(f, line))
        {
            // Strip CR if present
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const std::string t = trim(line);
            if (t.empty() || t[0] == '#' || t[0] == ';') continue;
            if (t == "[map]") { sawHeader = true; continue; }

            const std::size_t eq = t.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = toLower(trim(t.substr(0, eq)));
            const std::string val = trim(t.substr(eq + 1));

            if (key == "id") def.id = val;
            else if (key == "display_name") def.displayName = val;
            else if (key == "description") def.description = val;
            else if (key == "category") (void)parseMapCategory(val, def.category);
            else if (key == "available") def.available = parseBool(val, false);
            else if (key == "is_default") def.isDefault = parseBool(val, false);
            else if (key == "asset_path") def.assetPath = val;
            else if (key == "preview_image") def.previewImagePath = val;
            else if (key == "tags") def.tags = parseTags(val);
            else if (key == "world_offset") parseVec3(val, def.worldOffset);
            else if (key == "world_rotation_deg") parseVec3(val, def.worldRotationDeg);
            else if (key == "world_scale") parseVec3(val, def.worldScale);
            else if (key == "spawn_position") parseVec3(val, def.spawnPosition);
            else if (key == "spawn_yaw_deg") parseFloat(val, def.spawnYawDeg);
            else if (key == "spawn_pitch_deg") parseFloat(val, def.spawnPitchDeg);
            else if (key == "world_seed")
            {
                try { def.worldSeed = std::stoull(val); } catch (...) {}
            }
            else if (key == "skybox_path") def.skyboxPath = val;
            else if (key == "sun_direction") parseVec3(val, def.sunDirection);
            else if (key == "sun_color") parseVec3(val, def.sunColor);
            else if (key == "sun_intensity") parseFloat(val, def.sunIntensity);
            else if (key == "fog_color") parseVec3(val, def.fogColor);
            else if (key == "fog_density") parseFloat(val, def.fogDensity);
            else if (key == "fog_height_base") parseFloat(val, def.fogHeightBase);
            else if (key == "fog_height_falloff") parseFloat(val, def.fogHeightFalloff);
            else if (key == "shadow_distance") parseFloat(val, def.shadowDistance);
            else if (key == "shadow_bias_scale") parseFloat(val, def.shadowBiasScale);
            else if (key == "shadow_normal_bias") parseFloat(val, def.shadowNormalBias);
            else if (key == "far_plane") parseFloat(val, def.farPlane);
            else if (key == "exposure") parseFloat(val, def.exposure);
            else if (key == "ambient_intensity") parseFloat(val, def.ambientIntensity);
            else if (key == "collider_mode") (void)parseMapColliderMode(val, def.colliderMode);
            else if (key == "skip_material_name") def.skipMaterialName = val;
            else if (key == "default_surface")
            {
                SurfaceMaterialType surf = SurfaceMaterialType::DryAsphalt;
                if (classifySurfaceFromName(val, surf)) def.defaultSurface = surf;
            }
        }

        if (!sawHeader || def.id.empty() || def.displayName.empty())
        {
            if (outError) *outError = "Invalid .hmap config (missing [map], id, or display_name): " + filepath;
            return false;
        }
        // Validate non-procedural available entries have an asset_path specified.
        if (def.available && def.category != MapCategory::ProceduralWorld && def.assetPath.empty())
        {
            if (outError) *outError = "Available static map missing asset_path: " + filepath;
            return false;
        }
        if (!registerEntry(def))
        {
            if (outError) *outError = "Duplicate map id '" + def.id + "' in: " + filepath;
            return false;
        }
        return true;
    }

    std::size_t MapRegistry::loadDirectory(const std::string& dirPath, std::string* outError)
    {
        std::error_code ec;
        if (!fs::exists(dirPath, ec) || !fs::is_directory(dirPath, ec))
        {
            if (outError) *outError = "Map config directory not found: " + dirPath;
            return 0;
        }
        std::vector<fs::path> files;
        for (const auto& entry : fs::directory_iterator(dirPath, ec))
        {
            if (!entry.is_regular_file(ec)) continue;
            if (toLower(entry.path().extension().string()) == ".hmap")
                files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());

        std::size_t loaded = 0;
        std::string firstErr;
        for (const auto& p : files)
        {
            std::string fileErr;
            if (loadFromFile(p.string(), &fileErr)) ++loaded;
            else if (firstErr.empty()) firstErr = fileErr;
        }
        if (loaded == 0 && !firstErr.empty() && outError) *outError = firstErr;
        // Keep playable maps first (default first), followed by future COMING SOON slots.
        std::stable_sort(entries.begin(), entries.end(), [](const MapDefinition& a, const MapDefinition& b) {
            if (a.available != b.available) return a.available > b.available;
            if (a.isDefault != b.isDefault) return a.isDefault > b.isDefault;
            return a.displayName < b.displayName;
        });
        return loaded;
    }

    void MapRegistry::registerBuiltInDefaults()
    {
        if (findById("city_lowpoly_01") == nullptr)
        {
            MapDefinition city{};
            city.id = "city_lowpoly_01";
            city.displayName = "Low-Poly City";
            city.description = "Stylized urban district with wide multi-lane avenues, skyscrapers, parks, and solid Jolt building collision.";
            city.category = MapCategory::City;
            city.available = true;
            city.isDefault = true;
            city.assetPath = "Game/low_poly_city.glb";
            city.previewImagePath = "config/maps/previews/city_lowpoly_01.png";
            city.tags = { "City", "249x448m", "47 Materials", "Low-Poly" };
            city.worldScale = Vec3(0.020f, 0.020f, 0.020f);
            city.worldOffset = Vec3(0.0f, 0.166f, 0.0f);
            city.spawnPosition = Vec3(-19.26f, 0.32f, -260.0f);
            city.spawnYawDeg = 180.0f;
            city.sunDirection = Vec3(0.45f, -0.62f, 0.58f);
            city.sunColor = Vec3(1.0f, 0.94f, 0.85f);
            city.sunIntensity = 1.65f;
            city.fogColor = Vec3(0.56f, 0.65f, 0.78f);
            city.fogDensity = 0.00050f;
            city.exposure = 0.78f;
            city.ambientIntensity = 0.26f;
            city.shadowDistance = 115.0f;
            city.colliderMode = MapColliderMode::AllSolidSplit;
            registerEntry(city);
        }
        if (findById("proc_living_world_01") == nullptr)
        {
            MapDefinition proc{};
            proc.id = "proc_living_world_01";
            proc.displayName = "Living Open World";
            proc.description = "Deterministic chunk-streamed open world featuring 6 biomes, connected highways, rivers, landmarks, and dynamic atmosphere.";
            proc.category = MapCategory::ProceduralWorld;
            proc.available = true;
            proc.isDefault = false;
            proc.previewImagePath = "config/maps/previews/proc_living_world_01.png";
            proc.tags = { "Procedural", "6 Biomes", "Chunk-Streamed", "Phase 9" };
            proc.worldSeed = 19820601ULL;
            proc.colliderMode = MapColliderMode::Procedural;
            registerEntry(proc);
        }
    }

    const MapDefinition* MapRegistry::findById(const std::string& id) const noexcept
    {
        for (const auto& e : entries)
        {
            if (e.id == id) return &e;
        }
        return nullptr;
    }

    const MapDefinition* MapRegistry::getDefaultEntry() const noexcept
    {
        for (const auto& e : entries)
        {
            if (e.available && e.isDefault) return &e;
        }
        for (const auto& e : entries)
        {
            if (e.available) return &e;
        }
        return entries.empty() ? nullptr : &entries.front();
    }

    std::size_t MapRegistry::getAvailableCount() const noexcept
    {
        std::size_t count = 0;
        for (const auto& e : entries) if (e.available) ++count;
        return count;
    }
}
