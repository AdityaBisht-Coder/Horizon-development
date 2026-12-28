#include "horizon/Editor/EditorPreferences.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace horizon
{
    namespace
    {
        std::string normalizePathStr(const std::filesystem::path& p)
        {
            return p.lexically_normal().generic_string();
        }

        bool pathsEqualCaseInsensitive(const std::string& a, const std::string& b)
        {
#ifdef _WIN32
            if (a.size() != b.size()) return false;
            for (std::size_t i = 0; i < a.size(); ++i)
            {
                const unsigned char ca = static_cast<unsigned char>(a[i]);
                const unsigned char cb = static_cast<unsigned char>(b[i]);
                if (std::tolower(ca) != std::tolower(cb)) return false;
            }
            return true;
#else
            return a == b;
#endif
        }

        std::string getEnvStr(const char* name)
        {
#ifdef _WIN32
            char* buf = nullptr;
            std::size_t len = 0;
            if (_dupenv_s(&buf, &len, name) == 0 && buf != nullptr)
            {
                std::string out(buf);
                std::free(buf);
                return out;
            }
            return {};
#else
            const char* val = std::getenv(name);
            return val ? std::string(val) : std::string();
#endif
        }
    }

    std::filesystem::path EditorPreferences::computeDefaultProjectDir()
    {
#ifdef _WIN32
        const std::string userProfile = getEnvStr("USERPROFILE");
        if (!userProfile.empty())
        {
            return std::filesystem::path(userProfile) / "Documents" / "Horizon Projects";
        }
#else
        const std::string home = getEnvStr("HOME");
        if (!home.empty())
        {
            return std::filesystem::path(home) / "Horizon Projects";
        }
#endif
        return std::filesystem::current_path() / "Horizon Projects";
    }

    std::filesystem::path EditorPreferences::getDefaultPreferencesPath()
    {
#ifdef _WIN32
        const std::string localAppData = getEnvStr("LOCALAPPDATA");
        if (!localAppData.empty())
        {
            return std::filesystem::path(localAppData) / "HorizonEngine" / "preferences.ini";
        }
#else
        const std::string home = getEnvStr("HOME");
        if (!home.empty())
        {
            return std::filesystem::path(home) / ".config" / "horizon-engine" / "preferences.ini";
        }
#endif
        return std::filesystem::path("editor_prefs.ini");
    }

    std::string EditorPreferences::currentUtcTimestamp()
    {
        const auto now = std::chrono::system_clock::now();
        const std::time_t tt = std::chrono::system_clock::to_time_t(now);
        std::tm utc{};
#ifdef _WIN32
        gmtime_s(&utc, &tt);
#else
        gmtime_r(&tt, &utc);
#endif
        std::ostringstream oss;
        oss << std::put_time(&utc, "%Y-%m-%d %H:%M UTC");
        return oss.str();
    }

    void EditorPreferences::ensureDefaultProjectDir()
    {
        if (defaultProjectDir.empty())
        {
            defaultProjectDir = computeDefaultProjectDir().string();
        }
    }

    void EditorPreferences::addOrTouchRecentProject(const std::string& name, const std::filesystem::path& hprojPath)
    {
        if (hprojPath.empty()) return;
        std::error_code ec;
        const std::filesystem::path canon = std::filesystem::weakly_canonical(hprojPath, ec);
        const std::string normalized = normalizePathStr(ec ? hprojPath : canon);

        recentProjects.erase(
            std::remove_if(recentProjects.begin(), recentProjects.end(),
                [&](const RecentProjectEntry& e) {
                    return pathsEqualCaseInsensitive(normalizePathStr(e.hprojPath), normalized);
                }),
            recentProjects.end()
        );

        RecentProjectEntry entry;
        entry.name = name.empty() ? hprojPath.stem().string() : name;
        entry.hprojPath = normalized;
        entry.lastOpenedUtc = currentUtcTimestamp();
        recentProjects.insert(recentProjects.begin(), std::move(entry));

        if (recentProjects.size() > kMaxRecentProjects)
        {
            recentProjects.resize(kMaxRecentProjects);
        }
    }

    void EditorPreferences::removeRecentProject(const std::string& hprojPath)
    {
        const std::string normalized = normalizePathStr(hprojPath);
        recentProjects.erase(
            std::remove_if(recentProjects.begin(), recentProjects.end(),
                [&](const RecentProjectEntry& e) {
                    return pathsEqualCaseInsensitive(normalizePathStr(e.hprojPath), normalized);
                }),
            recentProjects.end()
        );
    }

    void EditorPreferences::sanitize()
    {
        formatVersion = kEditorPreferencesFormatVersion;
        ensureDefaultProjectDir();
        if (recentProjects.size() > kMaxRecentProjects)
        {
            recentProjects.resize(kMaxRecentProjects);
        }
        preferredQualityPreset = std::clamp(preferredQualityPreset, 0, 4);
        if (!std::isfinite(customRenderScale)) customRenderScale = 1.0f;
        customRenderScale = std::clamp(customRenderScale, 0.5f, 1.0f);
        customShadowMapSize = std::clamp(customShadowMapSize, 0, 4096);
        customMaxPointLights = std::clamp(customMaxPointLights, 0, 8);
        if (profilerHistoryLength != 60 && profilerHistoryLength != 180 && profilerHistoryLength != 360)
            profilerHistoryLength = 180;
    }

    bool EditorPreferences::saveToFile(const std::filesystem::path& path, std::string* errorMessage) const
    {
        std::error_code ec;
        if (path.has_parent_path())
        {
            std::filesystem::create_directories(path.parent_path(), ec);
        }

        const std::filesystem::path tempPath = path.string() + ".tmp";
        {
            std::ofstream f(tempPath, std::ios::out | std::ios::trunc);
            if (!f.is_open())
            {
                if (errorMessage) *errorMessage = "Could not open preferences temp file for writing.";
                return false;
            }

            f << "HORIZON_PREFS " << kEditorPreferencesFormatVersion << "\n";
            f << "showWelcome " << (showWelcomeOnStartup ? 1 : 0) << "\n";
            f << "defaultProjectDir " << std::quoted(defaultProjectDir) << "\n";
            f << "preferredQuality " << preferredQualityPreset << "\n";
            f << "customRenderScale " << customRenderScale << "\n";
            f << "customShadowMapSize " << customShadowMapSize << "\n";
            f << "customPBR " << (customEnablePBR ? 1 : 0) << "\n";
            f << "customShadows " << (customEnableShadows ? 1 : 0) << "\n";
            f << "customSkybox " << (customEnableSkybox ? 1 : 0) << "\n";
            f << "customBloom " << (customEnableBloom ? 1 : 0) << "\n";
            f << "customMaxPointLights " << customMaxPointLights << "\n";
            f << "profilerHistoryLength " << profilerHistoryLength << "\n";
            f << "recentCount " << recentProjects.size() << "\n";
            for (const auto& entry : recentProjects)
            {
                f << "RECENT "
                  << std::quoted(entry.name) << " "
                  << std::quoted(entry.hprojPath) << " "
                  << std::quoted(entry.lastOpenedUtc) << "\n";
            }
            f << "END_PREFS\n";
            f.flush();
            if (!f.good())
            {
                if (errorMessage) *errorMessage = "Failed writing preferences file.";
                return false;
            }
        }

        std::filesystem::rename(tempPath, path, ec);
        if (ec)
        {
            std::filesystem::remove(path, ec);
            ec.clear();
            std::filesystem::rename(tempPath, path, ec);
            if (ec)
            {
                std::filesystem::remove(tempPath, ec);
                if (errorMessage) *errorMessage = "Could not finalize preferences file: " + ec.message();
                return false;
            }
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool EditorPreferences::loadFromFile(const std::filesystem::path& path, std::string* errorMessage)
    {
        std::ifstream f(path);
        if (!f.is_open())
        {
            ensureDefaultProjectDir();
            if (errorMessage) *errorMessage = "Preferences file not found; using defaults.";
            return false;
        }

        std::string header;
        int version = 0;
        if (!(f >> header >> version) || header != "HORIZON_PREFS" || version != kEditorPreferencesFormatVersion)
        {
            *this = EditorPreferences{};
            ensureDefaultProjectDir();
            if (errorMessage) *errorMessage = "Invalid or unsupported preferences file; reverted to defaults.";
            return false;
        }

        EditorPreferences loaded;
        std::string key;
        bool sawEnd = false;
        while (f >> key)
        {
            if (key == "showWelcome")
            {
                int v = 1;
                if (f >> v) loaded.showWelcomeOnStartup = (v != 0);
            }
            else if (key == "defaultProjectDir")
            {
                f >> std::quoted(loaded.defaultProjectDir);
            }
            else if (key == "preferredQuality") { f >> loaded.preferredQualityPreset; }
            else if (key == "customRenderScale") { f >> loaded.customRenderScale; }
            else if (key == "customShadowMapSize") { f >> loaded.customShadowMapSize; }
            else if (key == "customPBR") { int v = 1; if (f >> v) loaded.customEnablePBR = (v != 0); }
            else if (key == "customShadows") { int v = 1; if (f >> v) loaded.customEnableShadows = (v != 0); }
            else if (key == "customSkybox") { int v = 1; if (f >> v) loaded.customEnableSkybox = (v != 0); }
            else if (key == "customBloom") { int v = 0; if (f >> v) loaded.customEnableBloom = (v != 0); }
            else if (key == "customMaxPointLights") { f >> loaded.customMaxPointLights; }
            else if (key == "profilerHistoryLength") { f >> loaded.profilerHistoryLength; }
            else if (key == "recentCount")
            {
                std::size_t count = 0;
                f >> count;
                (void)count;
            }
            else if (key == "RECENT")
            {
                RecentProjectEntry entry;
                if (f >> std::quoted(entry.name) >> std::quoted(entry.hprojPath) >> std::quoted(entry.lastOpenedUtc))
                {
                    if (!entry.hprojPath.empty() && loaded.recentProjects.size() < kMaxRecentProjects)
                    {
                        loaded.recentProjects.push_back(std::move(entry));
                    }
                }
            }
            else if (key == "END_PREFS")
            {
                sawEnd = true;
                break;
            }
        }

        if (!sawEnd)
        {
            *this = EditorPreferences{};
            ensureDefaultProjectDir();
            if (errorMessage) *errorMessage = "Corrupted preferences file (missing END_PREFS); reverted to defaults.";
            return false;
        }

        loaded.sanitize();
        *this = std::move(loaded);
        if (errorMessage) errorMessage->clear();
        return true;
    }
}
