//==============================================================================================================================================================================
/// \file
/// \brief     engine extra code
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lEngine.h"
#include "lSceneManager.h"
#include "lFileSystemResources.h"
#include "lInput.h"
#include "lPhysics.h"
#include "lBuiltinResources.h"
#include "lScene.h"
#include "lMaterial.h"
#include "lTexture.h"
#include "lMesh.h"
#include "lMeshImporter.h"
#include "lTextureImporter.h"
#include "lMaterialImporter.h"
#include "lPackageImporter.h"
#include "lGltfImporter.h"
#include "lShader.h"

#include "EnginePlatform.h"

/// \cond
#include <random>
/// \endcond

using namespace Lumen;

/// Engine::Impl class
class Engine::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructor
    explicit Impl(EnginePlatform *platform, const ApplicationPtr &application) : mPlatform(EnginePlatformPtr(platform)), mApplication(application) {}

    /// destructor
    ~Impl() = default;

    /// set owner
    void SetOwner(EngineWeakPtr owner)
    {
        mOwner = owner;
        mPlatform->SetOwner(mOwner);
        mApplication->SetEngine(mOwner);
    }

    /// get application
    ApplicationWeakPtr GetApplication() const
    {
        return mApplication;
    }

    /// initialization and management
    bool Initialize(const Object &config)
    {
        FileSystem::Initialize(mOwner);

        AssetManager::Initialize(mOwner);
        AssetManager::RegisterFactory(FileSystemResources::MakePtr(1.0f));
#ifdef EDITOR
        // the editor generates the builtin assets, a game build loads them from the Library through the file system resources
        AssetManager::RegisterFactory(BuiltinResources::MakePtr(0.1f));
#endif

        // the asset type of each source file extension, lets an asset be loaded from its asset info alone
        AssetManager::RegisterType(".lumen", Scene::Type());
        AssetManager::RegisterType(".material", Material::Type());
        AssetManager::RegisterType(".shader", Shader::Type());
        AssetManager::RegisterType(".png", Texture::Type());
        AssetManager::RegisterType(".jpg", Texture::Type());
        AssetManager::RegisterType(".jpeg", Texture::Type());

        // the extensions of packages, source files that hold several assets (their sub-assets), named "<package>|<key>"
        AssetManager::RegisterPackage(".glb");
        AssetManager::RegisterPackage(".gltf");

#ifdef EDITOR
        // the importers that make assets from their sources, chosen by the path of the asset (the extension of its package for a sub-asset), with
        // the version of what they make
        MeshImporter::Register(SphereImporter::cPath, 2, SphereImporter::Import);
        MeshImporter::Register(CubeImporter::cPath, 2, CubeImporter::Import);
        MeshImporter::Register(PlaneImporter::cPath, 2, PlaneImporter::Import);
        MeshImporter::Register(CapsuleImporter::cPath, 2, CapsuleImporter::Import);
        MeshImporter::Register(".glb", 6, GltfImporter::Import);
        MeshImporter::Register(".gltf", 6, GltfImporter::Import);
        TextureImporter::Register(".png", 1, ImageImporter::Import);
        TextureImporter::Register(".jpg", 1, ImageImporter::Import);
        TextureImporter::Register(".jpeg", 1, ImageImporter::Import);
        TextureImporter::Register(".glb", 1, GltfImporter::ImportTexture);
        TextureImporter::Register(".gltf", 1, GltfImporter::ImportTexture);
        MaterialImporter::Register(".glb", 3, GltfImporter::ImportMaterial);
        MaterialImporter::Register(".gltf", 3, GltfImporter::ImportMaterial);

        // the listers of the sub-assets of packages
        PackageImporter::Register(".glb", 1, GltfImporter::List);
        PackageImporter::Register(".gltf", 1, GltfImporter::List);
        PackageImporter::RegisterLayout(".glb", 1, GltfImporter::Layout);
        PackageImporter::RegisterLayout(".gltf", 1, GltfImporter::Layout);
#endif

        Physics::Initialize();
        SceneManager::Initialize();

        if (!mApplication)
            return false;

#ifdef EDITOR
        auto time = system_clock::to_time_t(system_clock::now());
        std::tm timeInfo;
        localtime_s(&timeInfo, &time);
        std::ostringstream oss;
        oss << std::put_time(&timeInfo, "%Y-%m-%d");
        DebugLog::Info("[{}] Engine initialized in editor mode", oss.str());
#endif

        // initialize application
        mPlatform->Config(config);
        mApplication->Initialize(GetApplication());
        if (!mPlatform->Initialize())
        {
            return false;
        }

        AssetManager::Scan();

#ifdef EDITOR
        // process initial file changes
        FileSystem::ProcessFileChanges();
#endif

        // success
        return true;
    }

#ifdef EDITOR
    /// check if initialized
    bool Initialized()
    {
        return mPlatform->Initialized();
    }
#endif

    /// shutdown
    void Shutdown()
    {
        // shutdown application
        if (mApplication)
        {
            mApplication->Shutdown();
        }

        SceneManager::Shutdown();
        AssetManager::Shutdown();
        Physics::Shutdown();
        FileSystem::Shutdown();

        mPlatform->Shutdown();
    }

    /// new project
    bool New()
    {
        mApplication->New();
        return true;
    }

    /// open project
    bool Open()
    {
        mApplication->Open();
        return true;
    }

    /// basic game loop
    bool Run()
    {
        // an exception that reaches the frame is logged and ends the run, the caller then shuts the engine down in the normal way
        try
        {
#ifdef EDITOR
            // process file changes
            FileSystem::ProcessFileChanges();
#endif

            // run application
            if (mApplication)
            {
                return mPlatform->Run(std::function<bool()>([&]() { Input::Update(); return mApplication->Run(mPlatform->GetElapsedTime()); }),
#ifdef EDITOR
                    std::function<void()>([&]() { mApplication->Editor(); }));
#else
                    nullptr);
#endif
            }
        }
        catch (const std::exception &e)
        {
            DebugLog::Error("Unhandled exception in the frame, shutting down, {}", e.what());
        }
        catch (...)
        {
            DebugLog::Error("Unhandled unknown exception in the frame, shutting down");
        }

        return false;
    }

#ifdef EDITOR
    /// get executable name
    std::string GetExecutableName() const
    {
        return mPlatform->GetExecutableName();
    }

    /// get settings
    Settings GetSettings() const
    {
        return mPlatform->GetSettings();
    }

    /// set settings
    void SetSettings(Settings &settings)
    {
        mPlatform->SetSettings(settings);
    }

    /// check if light theme is used
    bool IsLightTheme() const
    {
        return mPlatform->IsLightTheme();
    }

    /// push a batch of items
    void ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch)
    {
        mApplication->ProcessAssetChanges(std::move(assetBatch));
    }
#endif

    /// get fullscreen size
    void GetFullscreenSize(int &width, int &height) const
    {
        return mPlatform->GetFullscreenSize(width, height);
    }

    /// post event
    void PostEvent(EventUniquePtr event)
    {
        return mPlatform->PostEvent(std::move(event));
    }

    /// post render command
    void PostRenderCommand(RenderCommandUniquePtr renderCommand)
    {
        return mPlatform->PostRenderCommand(std::move(renderCommand));
    }

    /// create a texture
    Id::Type CreateTexture(const TexturePtr &texture, int width, int height)
    {
        return mPlatform->CreateTexture(texture, width, height);
    }

    /// release a texture
    void ReleaseTexture(Id::Type texId)
    {
        mPlatform->ReleaseTexture(texId);
    }

    /// whether the platform can ask for the data of a texture again
    bool ReloadsTextureData() const
    {
        return mPlatform->ReloadsTextureData();
    }

    /// create a shader
    Id::Type CreateShader(const ShaderPtr &shader)
    {
        return mPlatform->CreateShader(shader);
    }

    /// release a shader
    void ReleaseShader(Id::Type shaderId)
    {
        return mPlatform->ReleaseShader(shaderId);
    }

    /// create a mesh
    Id::Type CreateMesh(const MeshPtr &mesh)
    {
        return mPlatform->CreateMesh(mesh);
    }

    /// release a mesh
    void ReleaseMesh(Id::Type meshId)
    {
        mPlatform->ReleaseMesh(meshId);
    }

#ifdef EDITOR
    /// create a render view
    Id::Type CreateRenderView()
    {
        return mPlatform->CreateRenderView();
    }

    /// release a render view
    void ReleaseRenderView(Id::Type viewId)
    {
        mPlatform->ReleaseRenderView(viewId);
    }

    /// set the size a render view is shown with
    void SetRenderViewSize(Id::Type viewId, Math::Int2 size)
    {
        mPlatform->SetRenderViewSize(viewId, size);
    }

    /// get the size a render view is shown with
    Math::Int2 GetRenderViewSize(Id::Type viewId) const
    {
        return mPlatform->GetRenderViewSize(viewId);
    }

    /// get the handle the UI shows a render view with
    qword GetRenderViewHandle(Id::Type viewId)
    {
        return mPlatform->GetRenderViewHandle(viewId);
    }
#endif

private:
    /// owner
    EngineWeakPtr mOwner;

    /// platform virtual interface
    EnginePlatformPtr mPlatform;

    // application
    ApplicationPtr mApplication;
};

//==============================================================================================================================================================================

/// create a smart pointer version of the engine
EnginePtr Engine::MakePtr(EnginePlatform *platform, const ApplicationPtr &application)
{
    auto engine = EnginePtr(new Engine(platform, application));
    engine->mImpl->SetOwner(engine);
    return engine;
}

/// constructor
Engine::Engine(EnginePlatform *platform, const ApplicationPtr &application) : mImpl(Engine::Impl::MakeUniquePtr(platform, application)) {}

/// destructor
Engine::~Engine() = default;

/// get application
ApplicationWeakPtr Engine::GetApplication() const
{
    return mImpl->GetApplication();
}

/// initialization and management
bool Engine::Initialize(const Object &config)
{
    return mImpl->Initialize(config);
}

#ifdef EDITOR
/// check if initialized
bool Engine::Initialized()
{
    return mImpl->Initialized();
}
#endif

/// shutdown
void Engine::Shutdown()
{
    mImpl->Shutdown();
}

/// new project
bool Engine::New()
{
    return mImpl->New();
}

/// open project
bool Engine::Open()
{
    return mImpl->Open();
}

/// basic game loop
bool Engine::Run()
{
    return mImpl->Run();
}

#ifdef EDITOR
/// get executable name
std::string Engine::GetExecutableName() const
{
    return mImpl->GetExecutableName();
}

/// get settings
Engine::Settings Engine::GetSettings() const
{
    return mImpl->GetSettings();
}

/// set settings
void Engine::SetSettings(Engine::Settings &settings)
{
    mImpl->SetSettings(settings);
}

/// check if light theme is used
bool Engine::IsLightTheme() const
{
    return mImpl->IsLightTheme();
}
/// process asset changes

void Engine::ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch)
{
    mImpl->ProcessAssetChanges(std::move(assetBatch));
}
#endif

/// get fullscreen size
void Engine::GetFullscreenSize(int &width, int &height) const
{
    return mImpl->GetFullscreenSize(width, height);
}

/// post event
void Engine::PostEvent(EventUniquePtr event)
{
    return mImpl->PostEvent(std::move(event));
}

/// post render command
void Engine::PostRenderCommand(RenderCommandUniquePtr renderCommand)
{
    return mImpl->PostRenderCommand(std::move(renderCommand));
}

/// create a texture
Id::Type Engine::CreateTexture(const TexturePtr &texture, int width, int height)
{
    return mImpl->CreateTexture(texture, width, height);
}

/// release a texture
void Engine::ReleaseTexture(Id::Type texId)
{
    mImpl->ReleaseTexture(texId);
}

/// whether the platform can ask for the data of a texture again
bool Engine::ReloadsTextureData() const
{
    return mImpl->ReloadsTextureData();
}

/// create a shader
Id::Type Engine::CreateShader(const ShaderPtr &shader)
{
    return mImpl->CreateShader(shader);
}

/// release a shader
void Engine::ReleaseShader(Id::Type shaderId)
{
    return mImpl->ReleaseShader(shaderId);
}

/// create a mesh
Id::Type Engine::CreateMesh(const MeshPtr &mesh)
{
    return mImpl->CreateMesh(mesh);
}

/// release a mesh
void Engine::ReleaseMesh(Id::Type meshId)
{
    mImpl->ReleaseMesh(meshId);
}

#ifdef EDITOR
/// create a render view
Id::Type Engine::CreateRenderView()
{
    return mImpl->CreateRenderView();
}

/// release a render view
void Engine::ReleaseRenderView(Id::Type viewId)
{
    mImpl->ReleaseRenderView(viewId);
}

/// set the size a render view is shown with
void Engine::SetRenderViewSize(Id::Type viewId, Math::Int2 size)
{
    mImpl->SetRenderViewSize(viewId, size);
}

/// get the size a render view is shown with
Math::Int2 Engine::GetRenderViewSize(Id::Type viewId) const
{
    return mImpl->GetRenderViewSize(viewId);
}

/// get the handle the UI shows a render view with
qword Engine::GetRenderViewHandle(Id::Type viewId)
{
    return mImpl->GetRenderViewHandle(viewId);
}
#endif

//==============================================================================================================================================================================

#ifdef TYPEINFO
/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// function-local static to avoid static initialization order issues
    inline std::unordered_map<Hash, std::string> &GetTypeHashRegistry()
    {
        static std::unordered_map<Hash, std::string> registry;
        return registry;
    }

    /// hash (FNV-1a) name from current type, typeinfo version
    /// the names are the ones of classes and of constants in the code, never data, so a collision is a programming error and is checked in every
    /// build that has the names, a build without them has the same names as the debug and editor builds made from the same code
    void RegisterTypeHash(Hash hash, std::string_view name)
    {
        auto &registry = GetTypeHashRegistry();
        auto it = registry.find(hash);
        if (it != registry.end())
        {
            L_CHECK_MSG(it->second == name, "Hash collision detected for type names '{}' and '{}'", it->second, name);
        }
        else
        {
            registry[hash] = name;
        }
    }
}

/// hash (FNV-1a) type from type name, typeinfo version
HashType Lumen::EncodeType(const char *typeName)
{
    size_t end = std::string_view(typeName).size();
    Hash hash = HASH_OFFSET;
    size_t hashPos = 0;
    while (hashPos < end)
    {
        hash ^= *(typeName + hashPos);
        hash *= HASH_PRIME;
        hashPos++;
    }
    std::string_view name(typeName, end);
    Hidden::RegisterTypeHash(hash, name);
    return HashType(hash, name);
}

/// hash (FNV-1a) type from current function name, typeinfo version
HashType Lumen::ClassType(const char *currentFunction)
{
    size_t end = std::string_view(currentFunction).find_last_of('(');
    end = std::string_view(currentFunction, end).find_last_of(':') - 1;
    size_t begin = std::string_view(currentFunction, end).find_last_of(' ') + 1;
    Hash hash = HASH_OFFSET;
    size_t hashPos = begin;
    while (hashPos < end)
    {
        hash ^= *(currentFunction + hashPos);
        hash *= HASH_PRIME;
        hashPos++;
    }
    std::string_view name(currentFunction + begin, end - begin);
    Hidden::RegisterTypeHash(hash, name);
    return HashType(hash, name);
}

/// decode the hash type to a string, typeinfo version
const char *Lumen::DecodeType(Hash type)
{
    auto &registry = Hidden::GetTypeHashRegistry();
    auto it = registry.find(type);
    if (it != registry.end())
    {
        return it->second.c_str();
    }
    return "UnknownType";
}
#endif

/// fast static generator
UUID Lumen::UUIDGenerate()
{
    // use thread-local RNG
    thread_local std::random_device rd;
    thread_local std::mt19937_64 gen(rd());
    std::uniform_int_distribution<UUID> dis;
    UUID uuid;
    do
    {
        uuid = dis(gen);
    }
    while ((uuid == UUID_INVALID) || UUIDIsBuiltin(uuid));
    return uuid;
}
