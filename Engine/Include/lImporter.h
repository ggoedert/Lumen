//==============================================================================================================================================================================
/// \file
/// \brief     importer interface, what the importers of every asset type share: their registry, their settings and their stamp, editor only
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#include "lDefs.h"
#include "lAssetPath.h"
#include "lExpected.h"
#include "lHash.h"
#include "lSerializedData.h"
#include "lStringMap.h"

/// \cond
#include <cstdint>
#include <filesystem>
#include <format>
#include <functional>
#include <string>
#include <string_view>
/// \endcond

/// Lumen namespace
namespace Lumen
{
    /// Importer namespace, the importers make the state of an asset from its source in the editor, a game build never imports (its assets come
    /// from the Library)
    namespace Importer
    {
        /// key of the importer settings in a meta, { "Import": { ... } }, the other keys of a meta are not for the importer ("SubAssets" holds the
        /// entries of the assets inside a package, AssetPath::cSubAssetsKey)
        inline constexpr const char *cImportKey = "Import";

        /// importer settings of a meta, its "Import" object, an empty object when it has none
        [[nodiscard]] const Serialized::Type &Settings(const Serialized::Type &meta);

        /// stamp of an import, a hash of the key of its importer, of the version of the importer and of the importer settings of the meta
        [[nodiscard]] Hash Stamp(std::string_view key, uint32_t version, const Serialized::Type &meta);

        /// float setting of the importer settings, the fallback when it is missing or not a number
        [[nodiscard]] float SettingFloat(const Serialized::Type &settings, const char *key, float fallback);

        /// integer setting of the importer settings, the fallback when it is missing or not an integer
        [[nodiscard]] int SettingInt(const Serialized::Type &settings, const char *key, int fallback);

        /// registry of the importers of one asset type, each chosen by a key: an exact path (a builtin one, "|Procedural|Sphere") or an
        /// extension (".glb"), matched whatever their case, the exact path first, the extension of a sub-asset is the one of its package (the
        /// importer of ".glb" imports "Assets/duck.glb|Texture/DuckSkin", it reads the key of the sub-asset from the path)
        template<typename Result>
        class Registry
        {
        public:
            /// importer, makes the state of the asset of a path, with its importer settings (an object whose missing keys mean their defaults and
            /// whose unknown keys are ignored)
            using Function = std::function<Expected<Result>(const std::filesystem::path &path, const Serialized::Type &settings)>;

            /// constructs a registry, the kind of asset names it in the errors ("mesh", "texture")
            explicit Registry(std::string_view kind) : mKind(kind) {}

            /// register an importer for a key, with the version of what it makes (bump it when its output changes, the assets it made are
            /// imported again), a key registered again gets the new importer
            void Register(std::string_view key, uint32_t version, Function importer)
            {
                std::string lowerKey = ToLower(std::string(key));
                mEntries.insert_or_assign(lowerKey, Entry { lowerKey, version, std::move(importer) });
            }

            /// import the asset of a path, with its importer and the importer settings of the meta
            [[nodiscard]] Expected<Result> Import(const std::filesystem::path &path, const Serialized::Type &meta) const
            {
                const Entry *entry = Find(path);
                if (!entry)
                {
                    return Expected<Result>::Unexpected(std::format("No {} importer for {}", mKind, path.generic_string()));
                }
                return entry->mFunction(path, Settings(meta));
            }

            /// stamp of what an import of a path would make, HASH_INVALID when no importer matches: an asset whose stamp changed is imported again
            [[nodiscard]] Hash Stamp(const std::filesystem::path &path, const Serialized::Type &meta) const
            {
                const Entry *entry = Find(path);
                return entry ? Importer::Stamp(entry->mKey, entry->mVersion, meta) : HASH_INVALID;
            }

            /// whether an importer matches a path
            [[nodiscard]] bool Has(const std::filesystem::path &path) const
            {
                return Find(path) != nullptr;
            }

        private:
            /// importer registered for a key
            struct Entry
            {
                /// key, the exact path or the extension, lower case
                std::string mKey;

                /// version of what the importer makes
                uint32_t mVersion = 0;

                /// importer
                Function mFunction;
            };

            /// importer of a path, the one of its exact path, else the one of its extension, nullptr when none matches
            [[nodiscard]] const Entry *Find(const std::filesystem::path &path) const
            {
                auto entryIt = mEntries.find(ToLower(path.generic_string()));
                if (entryIt == mEntries.end())
                {
                    entryIt = mEntries.find(ToLower(AssetPath::SourcePath(path).extension().generic_string()));
                }
                return ((entryIt != mEntries.end()) && entryIt->second.mFunction) ? &entryIt->second : nullptr;
            }

            /// kind of asset, for the errors
            std::string mKind;

            /// importers by key
            StringMap<Entry> mEntries;
        };
    }
}

#endif
