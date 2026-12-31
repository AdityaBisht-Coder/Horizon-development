#include "horizon/Assets/AssetRegistry.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace horizon
{
    namespace
    {
        std::string toLowerAscii(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            return s;
        }

        std::filesystem::path makeTempRegistryPath(const std::filesystem::path& dest)
        {
            static std::atomic<std::uint64_t> counter{ 0 };
            const auto ts = std::chrono::steady_clock::now().time_since_epoch().count();
            std::filesystem::path tmp = dest;
            tmp += ".tmp-" + std::to_string(ts) + "-" + std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
            return tmp;
        }

        bool replaceFileAtomic(const std::filesystem::path& tmp, const std::filesystem::path& dest, std::string& err)
        {
#ifdef _WIN32
            if (MoveFileExW(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            {
                return true;
            }
            const DWORD winErr = GetLastError();
            err = "Could not finalize asset registry (Windows error " + std::to_string(winErr) + ").";
            return false;
#else
            if (std::rename(tmp.c_str(), dest.c_str()) == 0)
            {
                return true;
            }
            const int renameErr = errno;
            err = "Could not finalize asset registry: " + std::system_category().message(renameErr);
            return false;
#endif
        }

        std::uint64_t fnv1aUpdate(std::uint64_t hash, const unsigned char* data, std::size_t len)
        {
            for (std::size_t i = 0; i < len; ++i)
            {
                hash ^= data[i];
                hash *= 1099511628211ull;
            }
            return hash;
        }

        AssetType stringToAssetType(const std::string& s)
        {
            if (s == "model") return AssetType::Model;
            if (s == "texture") return AssetType::Texture;
            if (s == "audio") return AssetType::Audio;
            if (s == "scene") return AssetType::Scene;
            if (s == "prefab") return AssetType::Prefab;
            if (s == "script") return AssetType::Script;
            if (s == "material") return AssetType::Material;
            return AssetType::Unknown;
        }
    }

    std::string assetTypeToString(AssetType type)
    {
        switch (type)
        {
        case AssetType::Model: return "model";
        case AssetType::Texture: return "texture";
        case AssetType::Audio: return "audio";
        case AssetType::Scene: return "scene";
        case AssetType::Prefab: return "prefab";
        case AssetType::Script: return "script";
        case AssetType::Material: return "material";
        case AssetType::Unknown: break;
        }
        return "unknown";
    }

    AssetType assetTypeFromExtension(const std::filesystem::path& path)
    {
        const std::string ext = toLowerAscii(path.extension().string());
        if (ext == ".obj" || ext == ".gltf" || ext == ".glb") return AssetType::Model;
        if (ext == ".bmp" || ext == ".tga" || ext == ".ppm" || ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".hdr") return AssetType::Texture;
        if (ext == ".wav" || ext == ".mp3" || ext == ".m4a" || ext == ".aac" || ext == ".flac" || ext == ".wma") return AssetType::Audio;
        if (ext == ".hscene") return AssetType::Scene;
        if (ext == ".hprefab") return AssetType::Prefab;
        if (ext == ".cs" || ext == ".dll") return AssetType::Script;
        if (ext == ".hmat") return AssetType::Material;
        return AssetType::Unknown;
    }

    // =============================================================
    // PATH RESOLVER
    // =============================================================

    std::string PathResolver::normalizeSlashes(const std::filesystem::path& p)
    {
        std::string s = p.lexically_normal().generic_string();
        if (s.rfind("./", 0) == 0)
        {
            s.erase(0, 2);
        }
        return s;
    }

    bool PathResolver::isInsideDirectory(
        const std::filesystem::path& root,
        const std::filesystem::path& candidate
    )
    {
        if (root.empty()) return false;
        std::error_code ec;
        const std::filesystem::path normRoot = std::filesystem::weakly_canonical(root, ec);
        if (ec) return false;
        const std::filesystem::path normCand = std::filesystem::weakly_canonical(candidate, ec);
        if (ec) return false;

        auto rIt = normRoot.begin();
        auto cIt = normCand.begin();
        for (; rIt != normRoot.end(); ++rIt, ++cIt)
        {
            if (cIt == normCand.end()) return false;
#ifdef _WIN32
            if (toLowerAscii(rIt->string()) != toLowerAscii(cIt->string())) return false;
#else
            if (*rIt != *cIt) return false;
#endif
        }
        return true;
    }

    std::string PathResolver::makeRelativeNormalized(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& fullPath
    )
    {
        std::error_code ec;
        const std::filesystem::path normRoot = std::filesystem::weakly_canonical(projectRoot, ec);
        const std::filesystem::path normFull = std::filesystem::weakly_canonical(fullPath, ec);
        if (ec)
        {
            return normalizeSlashes(fullPath);
        }
        const std::filesystem::path rel = normFull.lexically_relative(normRoot);
        if (rel.empty())
        {
            return normalizeSlashes(fullPath);
        }
        return normalizeSlashes(rel);
    }

    bool PathResolver::resolveInProject(
        const std::filesystem::path& projectRoot,
        const std::string& inputPath,
        std::filesystem::path& outResolved,
        std::string* outMigratedRelative,
        std::string* errorMessage
    )
    {
        if (outMigratedRelative) outMigratedRelative->clear();
        if (inputPath.empty())
        {
            if (errorMessage) *errorMessage = "Asset path is empty.";
            return false;
        }
        if (projectRoot.empty())
        {
            if (errorMessage) *errorMessage = "Project root directory is empty.";
            return false;
        }

        // Normalize Windows backslashes so cross-machine paths resolve identically.
        std::string normalized = inputPath;
        std::replace(normalized.begin(), normalized.end(), '\\', '/');
        const std::filesystem::path candidate(normalized);

        if (candidate.is_absolute())
        {
            if (!isInsideDirectory(projectRoot, candidate))
            {
                if (errorMessage) *errorMessage = "Asset path escapes project directory: " + inputPath;
                return false;
            }
            outResolved = std::filesystem::weakly_canonical(candidate);
            if (outMigratedRelative)
            {
                *outMigratedRelative = makeRelativeNormalized(projectRoot, outResolved);
            }
            if (errorMessage) errorMessage->clear();
            return true;
        }

        // Reject explicit parent escapes quickly.
        const std::filesystem::path combined = (projectRoot / candidate).lexically_normal();
        if (!isInsideDirectory(projectRoot, combined))
        {
            if (errorMessage) *errorMessage = "Relative asset path escapes project root: " + inputPath;
            return false;
        }

        std::error_code ec;
        outResolved = std::filesystem::weakly_canonical(combined, ec);
        if (ec)
        {
            outResolved = combined;
        }
        if (outMigratedRelative)
        {
            *outMigratedRelative = normalizeSlashes(candidate);
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

    // =============================================================
    // ASSET REGISTRY
    // =============================================================

    std::string AssetRegistry::generateGuid(const std::string& seedPath)
    {
        static std::atomic<std::uint64_t> counter{ 1 };
        const std::uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
        const std::uint64_t now = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count()
        );

        std::uint64_t h1 = 14695981039346656037ull;
        h1 = fnv1aUpdate(h1, reinterpret_cast<const unsigned char*>(seedPath.data()), seedPath.size());
        h1 = fnv1aUpdate(h1, reinterpret_cast<const unsigned char*>(&now), sizeof(now));

        std::uint64_t h2 = 14695981039346656037ull;
        h2 = fnv1aUpdate(h2, reinterpret_cast<const unsigned char*>(&seq), sizeof(seq));
        h2 = fnv1aUpdate(h2, reinterpret_cast<const unsigned char*>(seedPath.data()), seedPath.size());

        std::ostringstream oss;
        oss << std::hex << std::setfill('0')
            << std::setw(16) << h1
            << std::setw(16) << h2;
        return oss.str();
    }

    std::uint64_t AssetRegistry::computeFileHash(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open()) return 0;
        std::uint64_t hash = 14695981039346656037ull;
        unsigned char buf[4096];
        while (file)
        {
            file.read(reinterpret_cast<char*>(buf), sizeof(buf));
            const auto got = static_cast<std::size_t>(file.gcount());
            if (got > 0) hash = fnv1aUpdate(hash, buf, got);
        }
        return hash;
    }

    bool AssetRegistry::save(const std::filesystem::path& registryPath, std::string* errorMessage) const
    {
        if (registryPath.empty())
        {
            if (errorMessage) *errorMessage = "Asset registry path is empty.";
            return false;
        }

        std::error_code ec;
        if (registryPath.has_parent_path())
        {
            std::filesystem::create_directories(registryPath.parent_path(), ec);
            if (ec)
            {
                if (errorMessage) *errorMessage = "Could not create asset registry directory: " + ec.message();
                return false;
            }
        }

        const std::filesystem::path tempPath = makeTempRegistryPath(registryPath);
        {
            std::ofstream f(tempPath, std::ios::out | std::ios::trunc);
            if (!f.is_open())
            {
                if (errorMessage) *errorMessage = "Could not open asset registry temp file.";
                return false;
            }

            const auto all = getAllRecords();
            f << "HORIZON_ASSET_REGISTRY " << kAssetRegistryFormatVersion << "\n";
            f << "COUNT " << all.size() << "\n";
            for (const auto& rec : all)
            {
                f << "ASSET "
                  << std::quoted(rec.guid) << " "
                  << std::quoted(rec.relativePath) << " "
                  << assetTypeToString(rec.type) << " "
                  << rec.fileSize << " "
                  << rec.lastWriteTicks << " "
                  << rec.contentHash << " "
                  << rec.importGeneration << "\n";
            }
            for (const auto& rec : all)
            {
                if (!rec.importSettings.empty())
                {
                    f << "SETTINGS " << std::quoted(rec.guid) << " " << std::quoted(rec.importSettings) << "\n";
                }
                for (const auto& dep : rec.dependencies)
                {
                    f << "DEP " << std::quoted(rec.guid) << " " << std::quoted(dep) << "\n";
                }
            }
            f << "END_REGISTRY\n";
            f.flush();
            const bool writeOk = f.good();
            f.close();
            if (!writeOk || f.fail())
            {
                std::error_code removeEc;
                std::filesystem::remove(tempPath, removeEc);
                if (errorMessage) *errorMessage = "Failed writing asset registry.";
                return false;
            }
        }

        std::string replaceErr;
        if (!replaceFileAtomic(tempPath, registryPath, replaceErr))
        {
            std::error_code removeEc;
            std::filesystem::remove(tempPath, removeEc);
            if (errorMessage) *errorMessage = replaceErr;
            return false;
        }

        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool AssetRegistry::load(const std::filesystem::path& registryPath, std::string* errorMessage)
    {
        std::ifstream f(registryPath);
        if (!f.is_open())
        {
            if (errorMessage) *errorMessage = "Asset registry not found: " + registryPath.string();
            return false;
        }

        std::string header;
        int version = 0;
        if (!(f >> header >> version) || header != "HORIZON_ASSET_REGISTRY" || (version != 1 && version != 2))
        {
            if (errorMessage) *errorMessage = "Invalid or unsupported asset registry file.";
            return false;
        }

        std::string token;
        std::size_t count = 0;
        if (!(f >> token >> count) || token != "COUNT" || count > 250000)
        {
            if (errorMessage) *errorMessage = "Invalid asset registry COUNT.";
            return false;
        }

        std::unordered_map<std::string, AssetRecord> loadedByGuid;
        std::unordered_map<std::string, std::string> loadedByPath;

        for (std::size_t i = 0; i < count; ++i)
        {
            AssetRecord rec;
            std::string typeStr;
            if (!(f >> token >> std::quoted(rec.guid) >> std::quoted(rec.relativePath)
                    >> typeStr >> rec.fileSize >> rec.lastWriteTicks
                    >> rec.contentHash >> rec.importGeneration) || token != "ASSET")
            {
                if (errorMessage) *errorMessage = "Malformed ASSET entry in registry.";
                return false;
            }
            rec.type = stringToAssetType(typeStr);
            rec.relativePath = PathResolver::normalizeSlashes(rec.relativePath);
            if (rec.guid.empty() || rec.relativePath.empty())
            {
                if (errorMessage) *errorMessage = "Empty GUID or path in asset registry.";
                return false;
            }
            if (loadedByGuid.find(rec.guid) != loadedByGuid.end())
            {
                if (errorMessage) *errorMessage = "Duplicate GUID detected in asset registry: " + rec.guid;
                return false;
            }
            if (loadedByPath.find(rec.relativePath) != loadedByPath.end())
            {
                if (errorMessage) *errorMessage = "Duplicate relative path detected in asset registry: " + rec.relativePath;
                return false;
            }
            loadedByPath[rec.relativePath] = rec.guid;
            loadedByGuid[rec.guid] = std::move(rec);
        }

        bool sawEnd = false;
        while (f >> token)
        {
            if (token == "END_REGISTRY")
            {
                sawEnd = true;
                break;
            }
            if (version >= 2 && token == "SETTINGS")
            {
                std::string guid, settings;
                if (!(f >> std::quoted(guid) >> std::quoted(settings)))
                {
                    if (errorMessage) *errorMessage = "Malformed SETTINGS entry in registry.";
                    return false;
                }
                auto it = loadedByGuid.find(guid);
                if (it != loadedByGuid.end()) it->second.importSettings = std::move(settings);
            }
            else if (version >= 2 && token == "DEP")
            {
                std::string guid, dep;
                if (!(f >> std::quoted(guid) >> std::quoted(dep)))
                {
                    if (errorMessage) *errorMessage = "Malformed DEP entry in registry.";
                    return false;
                }
                auto it = loadedByGuid.find(guid);
                if (it != loadedByGuid.end()) it->second.dependencies.push_back(std::move(dep));
            }
            else
            {
                if (errorMessage) *errorMessage = "Unexpected token in asset registry: " + token;
                return false;
            }
        }
        if (!sawEnd)
        {
            if (errorMessage) *errorMessage = "Missing END_REGISTRY marker.";
            return false;
        }

        recordsByGuid = std::move(loadedByGuid);
        guidByRelPath = std::move(loadedByPath);
        if (errorMessage) errorMessage->clear();
        return true;
    }

    AssetRecord* AssetRegistry::registerOrUpdate(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& fullFilePath
    )
    {
        std::error_code ec;
        if (!std::filesystem::exists(fullFilePath, ec) || !std::filesystem::is_regular_file(fullFilePath, ec))
        {
            return nullptr;
        }
        const AssetType type = assetTypeFromExtension(fullFilePath);
        if (type == AssetType::Unknown)
        {
            return nullptr;
        }

        const std::string rel = PathResolver::makeRelativeNormalized(projectRoot, fullFilePath);
        const std::uint64_t fsize = static_cast<std::uint64_t>(std::filesystem::file_size(fullFilePath, ec));
        const auto mtime = std::filesystem::last_write_time(fullFilePath, ec);
        const std::int64_t ticks = static_cast<std::int64_t>(mtime.time_since_epoch().count());

        auto pathIt = guidByRelPath.find(rel);
        if (pathIt != guidByRelPath.end())
        {
            AssetRecord& existing = recordsByGuid[pathIt->second];
            existing.missing = false;
            if (existing.fileSize != fsize || existing.lastWriteTicks != ticks)
            {
                const std::uint64_t newHash = computeFileHash(fullFilePath);
                if (newHash != existing.contentHash)
                {
                    existing.contentHash = newHash;
                    ++existing.importGeneration;
                }
                existing.fileSize = fsize;
                existing.lastWriteTicks = ticks;
            }
            return &existing;
        }

        AssetRecord rec;
        rec.guid = generateGuid(rel);
        rec.relativePath = rel;
        rec.type = type;
        rec.fileSize = fsize;
        rec.lastWriteTicks = ticks;
        rec.contentHash = computeFileHash(fullFilePath);
        rec.importGeneration = 1;
        rec.missing = false;

        guidByRelPath[rel] = rec.guid;
        auto [it, _] = recordsByGuid.emplace(rec.guid, std::move(rec));
        return &it->second;
    }

    bool AssetRegistry::hasChangedOnDisk(
        const std::filesystem::path& projectRoot,
        const AssetRecord& record
    ) const
    {
        std::filesystem::path resolved;
        if (!PathResolver::resolveInProject(projectRoot, record.relativePath, resolved))
        {
            return true;
        }
        std::error_code ec;
        if (!std::filesystem::exists(resolved, ec)) return true;
        const std::uint64_t fsize = static_cast<std::uint64_t>(std::filesystem::file_size(resolved, ec));
        const std::int64_t ticks = static_cast<std::int64_t>(
            std::filesystem::last_write_time(resolved, ec).time_since_epoch().count()
        );
        if (fsize != record.fileSize) return true;
        if (ticks != record.lastWriteTicks)
        {
            return computeFileHash(resolved) != record.contentHash;
        }
        return false;
    }

    bool AssetRegistry::markMissingIfDeleted(const std::filesystem::path& projectRoot)
    {
        bool anyMissing = false;
        std::error_code ec;
        for (auto& [guid, rec] : recordsByGuid)
        {
            std::filesystem::path resolved;
            const bool valid = PathResolver::resolveInProject(projectRoot, rec.relativePath, resolved) &&
                               std::filesystem::exists(resolved, ec);
            rec.missing = !valid;
            if (rec.missing) anyMissing = true;
        }
        return anyMissing;
    }

    bool AssetRegistry::moveOrRenameAsset(
        const std::string& oldRelPath,
        const std::string& newRelPath,
        const std::filesystem::path& projectRoot
    )
    {
        const std::string normOld = PathResolver::normalizeSlashes(oldRelPath);
        const std::string normNew = PathResolver::normalizeSlashes(newRelPath);
        if (normOld.empty() || normNew.empty() || normOld == normNew) return false;

        const auto oldIt = guidByRelPath.find(normOld);
        if (oldIt == guidByRelPath.end()) return false;
        if (guidByRelPath.find(normNew) != guidByRelPath.end()) return false;

        const std::string guid = oldIt->second;
        AssetRecord& rec = recordsByGuid[guid];
        guidByRelPath.erase(oldIt);
        rec.relativePath = normNew;
        const AssetType newType = assetTypeFromExtension(normNew);
        if (newType != AssetType::Unknown) rec.type = newType;
        guidByRelPath[normNew] = guid;

        if (!projectRoot.empty())
        {
            std::filesystem::path resolved;
            std::error_code ec;
            if (PathResolver::resolveInProject(projectRoot, normNew, resolved) &&
                std::filesystem::exists(resolved, ec))
            {
                rec.fileSize = static_cast<std::uint64_t>(std::filesystem::file_size(resolved, ec));
                rec.lastWriteTicks = static_cast<std::int64_t>(
                    std::filesystem::last_write_time(resolved, ec).time_since_epoch().count()
                );
                rec.contentHash = computeFileHash(resolved);
                rec.missing = false;
            }
            else
            {
                rec.missing = true;
            }
        }
        return true;
    }

    bool AssetRegistry::removeByGuid(const std::string& guid)
    {
        const auto it = recordsByGuid.find(guid);
        if (it == recordsByGuid.end()) return false;
        guidByRelPath.erase(it->second.relativePath);
        recordsByGuid.erase(it);
        return true;
    }

    void AssetRegistry::setDependencies(const std::string& guidOrRelPath, std::vector<std::string> deps)
    {
        AssetRecord* rec = findMutableByGuid(guidOrRelPath);
        if (!rec) rec = findMutableByRelativePath(guidOrRelPath);
        if (rec) rec->dependencies = std::move(deps);
    }

    void AssetRegistry::setImportSettings(const std::string& guidOrRelPath, const std::string& settings)
    {
        AssetRecord* rec = findMutableByGuid(guidOrRelPath);
        if (!rec) rec = findMutableByRelativePath(guidOrRelPath);
        if (rec) rec->importSettings = settings;
    }

    std::vector<std::vector<AssetRecord>> AssetRegistry::findDuplicatesByHash() const
    {
        std::unordered_map<std::uint64_t, std::vector<AssetRecord>> buckets;
        for (const auto& [_, rec] : recordsByGuid)
        {
            if (rec.missing || rec.contentHash == 0) continue;
            buckets[rec.contentHash].push_back(rec);
        }
        std::vector<std::vector<AssetRecord>> dupes;
        for (auto& [_, group] : buckets)
        {
            if (group.size() > 1)
            {
                std::sort(group.begin(), group.end(), [](const AssetRecord& a, const AssetRecord& b) {
                    return a.relativePath < b.relativePath;
                });
                dupes.push_back(std::move(group));
            }
        }
        return dupes;
    }

    std::vector<std::string> AssetRegistry::validateDependencies(
        const std::filesystem::path& projectRoot,
        const AssetRecord& record
    ) const
    {
        std::vector<std::string> missingDeps;
        if (record.dependencies.empty() || projectRoot.empty()) return missingDeps;
        std::filesystem::path assetAbs;
        if (!PathResolver::resolveInProject(projectRoot, record.relativePath, assetAbs))
        {
            return record.dependencies;
        }
        const std::filesystem::path parentDir = assetAbs.parent_path();
        std::error_code ec;
        for (const auto& dep : record.dependencies)
        {
            std::filesystem::path depPath = (parentDir / dep).lexically_normal();
            if (!std::filesystem::exists(depPath, ec))
            {
                missingDeps.push_back(dep);
            }
        }
        return missingDeps;
    }

    AssetScanReport AssetRegistry::scanDirectory(
        const std::filesystem::path& projectRoot,
        const std::string& assetsSubDir
    )
    {
        AssetScanReport report;
        std::error_code ec;
        const std::filesystem::path targetDir = projectRoot / assetsSubDir;
        if (!std::filesystem::is_directory(targetDir, ec))
        {
            markMissingIfDeleted(projectRoot);
            report.missing = getMissingRecords().size();
            return report;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(targetDir, ec))
        {
            if (ec) { report.warnings.push_back("Scan error: " + ec.message()); break; }
            if (!entry.is_regular_file(ec)) continue;

            const AssetType t = assetTypeFromExtension(entry.path());
            if (t == AssetType::Unknown)
            {
                report.unsupportedFiles.push_back(
                    PathResolver::makeRelativeNormalized(projectRoot, entry.path())
                );
                continue;
            }

            ++report.discovered;
            const std::string rel = PathResolver::makeRelativeNormalized(projectRoot, entry.path());
            const auto existingIt = guidByRelPath.find(rel);
            const std::uint64_t prevGen = (existingIt != guidByRelPath.end())
                ? recordsByGuid[existingIt->second].importGeneration
                : 0;

            AssetRecord* rec = registerOrUpdate(projectRoot, entry.path());
            if (!rec) continue;
            if (existingIt == guidByRelPath.end()) ++report.added;
            else if (rec->importGeneration != prevGen) ++report.updated;
        }

        markMissingIfDeleted(projectRoot);
        report.missing = getMissingRecords().size();
        return report;
    }

    const AssetRecord* AssetRegistry::findByGuid(const std::string& guid) const
    {
        const auto it = recordsByGuid.find(guid);
        return it != recordsByGuid.end() ? &it->second : nullptr;
    }

    const AssetRecord* AssetRegistry::findByRelativePath(const std::string& relPath) const
    {
        const std::string norm = PathResolver::normalizeSlashes(relPath);
        const auto it = guidByRelPath.find(norm);
        if (it == guidByRelPath.end()) return nullptr;
        return findByGuid(it->second);
    }

    AssetRecord* AssetRegistry::findMutableByGuid(const std::string& guid)
    {
        const auto it = recordsByGuid.find(guid);
        return it != recordsByGuid.end() ? &it->second : nullptr;
    }

    AssetRecord* AssetRegistry::findMutableByRelativePath(const std::string& relPath)
    {
        const std::string norm = PathResolver::normalizeSlashes(relPath);
        const auto it = guidByRelPath.find(norm);
        if (it == guidByRelPath.end()) return nullptr;
        return findMutableByGuid(it->second);
    }

    std::vector<AssetRecord> AssetRegistry::getAllRecords() const
    {
        std::vector<AssetRecord> list;
        list.reserve(recordsByGuid.size());
        for (const auto& [_, rec] : recordsByGuid) list.push_back(rec);
        std::sort(list.begin(), list.end(), [](const AssetRecord& a, const AssetRecord& b) {
            return a.relativePath < b.relativePath;
        });
        return list;
    }

    std::vector<AssetRecord> AssetRegistry::getMissingRecords() const
    {
        std::vector<AssetRecord> list;
        for (const auto& [_, rec] : recordsByGuid)
        {
            if (rec.missing) list.push_back(rec);
        }
        return list;
    }

    std::size_t AssetRegistry::size() const noexcept { return recordsByGuid.size(); }

    void AssetRegistry::clear()
    {
        recordsByGuid.clear();
        guidByRelPath.clear();
    }
}
