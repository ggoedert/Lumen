//==============================================================================================================================================================================
/// \file
/// \brief     FileSystemResources
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lExpected.h"
#include "lMaterial.h"
#include "lTexture.h"
#include "lMesh.h"
#include "lShader.h"
#include "lScene.h"
#include "lEngine.h"
#include "lFileSystem.h"
#include "lAssetManager.h"
#include "lAssetPath.h"
#include "lFileSystemResources.h"

using namespace Lumen;

/// FileSystemResources::Impl class
class FileSystemResources::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructor
    explicit Impl() = default;

    /// destructor
    ~Impl() = default;

    /// check if asset exists
    [[nodiscard]] bool Exists(const std::filesystem::path &path) const
    {
        // the source of a sub-asset is its package, a sub-asset path is no file name
        const std::filesystem::path source = AssetPath::SourcePath(path);
#ifdef EDITOR
        return FileSystem::Exists(source);
#else
        // a game build also has the assets that only exist in the Library (the builtin ones at least), their FileInfo comes from their entry
        return FileSystem::Exists(source) || AssetManager::GetAssetInfo(path).HasValue();
#endif
    }

    /// load asset
    [[nodiscard]] Expected<AssetPtr> Load(EngineWeakPtr &engine, HashType type, const std::filesystem::path &path) const
    {
        Expected<AssetPtr> assetExpected = MakeAsset(engine, type, path);
        if (!assetExpected)
        {
            return assetExpected;
        }
        AssetPtr asset = assetExpected.Value();
        if (!AssetManager::LoadAsset(*asset))
        {
            return Expected<AssetPtr>::Unexpected(FileSystem::Exists(AssetPath::SourcePath(path)) ?
                std::format("Unable to load {} from its source", path.generic_string()) :
                std::format("No up to date Library entry for {}, and it has no source", path.generic_string()));
        }
        return asset;
    }

private:
    /// make the empty asset of a type
    [[nodiscard]] static Expected<AssetPtr> MakeAsset(EngineWeakPtr &engine, HashType type, const std::filesystem::path &path)
    {
        if (type == Mesh::Type())
        {
            return Mesh::MakePtr(engine, path);
        }
        if (type == Texture::Type())
        {
            return Texture::MakePtr(engine, path);
        }
        if (type == Material::Type())
        {
            return Material::MakePtr(path);
        }
        if (type == Shader::Type())
        {
            return Shader::MakePtr(engine, path, "");
        }
        if (type == Scene::Type())
        {
            // a scene needs the application it is loaded into
            auto engineLock = engine.lock();
            auto applicationLock = engineLock ? engineLock->GetApplication().lock() : nullptr;
            if (!applicationLock)
            {
                return Expected<AssetPtr>::Unexpected(std::format("Unable to load scene resource, no application, {}", path.generic_string()));
            }
            return Scene::MakePtr(*applicationLock, path);
        }
        return Expected<AssetPtr>::Unexpected(std::format("Unknown resource type, {}", path.generic_string()));
    }
};

//==============================================================================================================================================================================

/// constructs folder resources
FileSystemResources::FileSystemResources(float priority) : AssetFactory(priority), mImpl(FileSystemResources::Impl::MakeUniquePtr()) {}

/// creates a smart pointer version of the folder resources
AssetFactoryPtr FileSystemResources::MakePtr(float priority)
{
    return AssetFactoryPtr(new FileSystemResources(priority));
}

/// check if asset exists
[[nodiscard]] bool FileSystemResources::Exists(const std::filesystem::path &path) const
{
    return mImpl->Exists(path);
}

/// load asset
Expected<AssetPtr> FileSystemResources::Load(EngineWeakPtr &engine, HashType type, const std::filesystem::path &path) const
{
    return mImpl->Load(engine, type, path);
}
