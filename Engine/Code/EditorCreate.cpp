//==============================================================================================================================================================================
/// \file
/// \brief     Editor Create, the entities the editor makes: from the Create menu, from an asset, as a copy
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorCreate.h"
#include "lImGuiLib.h"
#include "lAssetManager.h"
#include "lAssetPath.h"
#include "lPackageImporter.h"
#include "lBuiltinResources.h"
#include "lCamera.h"
#include "lCollider.h"
#include "lEntity.h"
#include "lGeometry.h"
#include "lLight.h"
#include "lAmbientVolume.h"
#include "lMesh.h"
#include "lRenderer.h"
#include "lScene.h"
#include "lTransform.h"

/// \cond
#include <algorithm>
#include <cctype>
#include <format>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// name of the entity of a mesh, the last part of its path ("RubberDuck" for "Assets/duck.glb|Mesh/RubberDuck", "Sphere" for a builtin)
    static std::string MeshEntityName(const std::string &path)
    {
        const size_t separator = path.find_last_of("/|");
        return (separator == std::string::npos) ? path : path.substr(separator + 1);
    }

    /// put an entity at a position and a rotation in the world, it keeps the ones it has without them
    static void Place(const EntityPtr &entity, const std::optional<Math::Vector3> &position, const std::optional<Math::Quaternion> &rotation = std::nullopt)
    {
        TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        if (transform && rotation)
        {
            transform->SetWorldRotation(*rotation);
        }
        if (transform && position)
        {
            transform->SetWorldPosition(*position);
        }
    }

    /// create the entity of a mesh under a parent, with a geometry that holds the mesh and a renderer that takes its materials, nullptr when the mesh does not load
    static EntityPtr CreateMeshEntity(Scene &scene, const std::string &path, std::string_view name, const EntityWeakPtr &parent)
    {
        Expected<AssetPtr> meshExp = AssetManager::Load(Mesh::Type(), path);
        if (!meshExp.HasValue())
        {
            DebugLog::Warning("Unable to load mesh {}, {}", path, meshExp.Error());
            return nullptr;
        }
        const MeshPtr mesh = static_pointer_cast<Mesh>(meshExp.Value());
        EntityPtr entity = scene.CreateEntity(name).lock();
        if (!entity)
        {
            return nullptr;
        }
        entity->SetParent(parent);
        if (GeometryPtr geometry = entity->AddComponent<Geometry>().lock())
        {
            geometry->SetMesh(mesh);
        }
        if (RendererPtr renderer = entity->AddComponent<Renderer>().lock())
        {
            renderer->UseMeshMaterials(mesh);
        }
        return entity;
    }

    /// create an entity with a light of a kind under a parent
    static EntityPtr CreateLightEntity(Scene &scene, std::string_view name, Light::Kind kind, const EntityWeakPtr &parent)
    {
        EntityPtr entity = scene.CreateEntity(name).lock();
        if (!entity)
        {
            return nullptr;
        }
        entity->SetParent(parent);
        if (LightPtr light = entity->AddComponent<Light>().lock())
        {
            light->SetKind(kind);
        }
        return entity;
    }

    /// the name without the number of a copy, "Cube" for "Cube (2)"
    static std::string_view BaseName(std::string_view name)
    {
        const size_t open = name.rfind(" (");
        if ((open == std::string_view::npos) || (name.size() < open + 4) || (name.back() != ')'))
        {
            return name;
        }
        const std::string_view number = name.substr(open + 2, name.size() - open - 3);
        const bool digits = std::all_of(number.begin(), number.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; });
        return digits ? name.substr(0, open) : name;
    }
}

//==============================================================================================================================================================================

/// run the items of the Create menu
EditorCreate::Kind EditorCreate::RunMenu()
{
    Kind kind = Kind::None;
    if (ImGui::MenuItem("Create Empty"))
    {
        kind = Kind::Empty;
    }
    ImGui::Separator();
    if (ImGui::BeginMenu("3D Object"))
    {
        static constexpr std::pair<const char *, Kind> sObjects[] = {
            { "Cube", Kind::Cube }, { "Sphere", Kind::Sphere }, { "Capsule", Kind::Capsule }, { "Plane", Kind::Plane } };
        for (const auto &[label, objectKind] : sObjects)
        {
            if (ImGui::MenuItem(label))
            {
                kind = objectKind;
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Light"))
    {
        static constexpr std::pair<const char *, Kind> sLights[] = {
            { "Directional Light", Kind::DirectionalLight }, { "Point Light", Kind::PointLight }, { "Spot Light", Kind::SpotLight },
            { "Ambient Volume", Kind::AmbientVolume } };
        for (const auto &[label, lightKind] : sLights)
        {
            if (ImGui::MenuItem(label))
            {
                kind = lightKind;
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem("Camera"))
    {
        kind = Kind::Camera;
    }
    return kind;
}

/// create an entity of a kind under a parent
EntityPtr EditorCreate::Create(Scene &scene, Kind kind, const EntityWeakPtr &parent, const std::optional<Math::Vector3> &position)
{
    EntityPtr entity;
    switch (kind)
    {
    case Kind::Empty:
        entity = scene.CreateEntity("Entity").lock();
        if (entity)
        {
            entity->SetParent(parent);
        }
        break;

    case Kind::Cube:
        entity = Hidden::CreateMeshEntity(scene, BuiltinResources::sCubeMeshPath, "Cube", parent);
        if (entity)
        {
            entity->AddComponent<BoxCollider>();
        }
        break;

    case Kind::Sphere:
        entity = Hidden::CreateMeshEntity(scene, BuiltinResources::sSphereMeshPath, "Sphere", parent);
        if (entity)
        {
            entity->AddComponent<SphereCollider>();
        }
        break;

    case Kind::Capsule:
        entity = Hidden::CreateMeshEntity(scene, BuiltinResources::sCapsuleMeshPath, "Capsule", parent);
        if (entity)
        {
            entity->AddComponent<CapsuleCollider>();
        }
        break;

    case Kind::Plane:
        entity = Hidden::CreateMeshEntity(scene, BuiltinResources::sPlaneMeshPath, "Plane", parent);
        // a thin box under the plane, the plane is seen from above only
        if (BoxColliderPtr collider = entity ? entity->AddComponent<BoxCollider>().lock() : nullptr)
        {
            collider->mSize = Math::Vector3(10.f, 0.1f, 10.f);
            collider->mCenter = Math::Vector3(0.f, -0.05f, 0.f);
        }
        break;

    case Kind::DirectionalLight:
        // turned down 50 degrees and 30 to the left, a light that comes from above the scene
        entity = Hidden::CreateLightEntity(scene, "Directional Light", Light::Kind::Directional, parent);
        if (TransformPtr transform = entity ? entity->Transform().lock() : nullptr)
        {
            transform->SetWorldRotation(Math::Quaternion::FromYawPitchRoll(-30.f, 50.f, 0.f));
        }
        break;

    case Kind::PointLight:
        entity = Hidden::CreateLightEntity(scene, "Point Light", Light::Kind::Point, parent);
        break;

    case Kind::SpotLight:
        entity = Hidden::CreateLightEntity(scene, "Spot Light", Light::Kind::Spot, parent);
        break;

    case Kind::AmbientVolume:
        entity = scene.CreateEntity("Ambient Volume").lock();
        if (entity)
        {
            entity->SetParent(parent);
            entity->AddComponent<Lumen::AmbientVolume>();
        }
        break;

    case Kind::Camera:
        // a camera at the origin of a root would be inside what is placed there, it is put back from it, looking at it
        entity = scene.CreateEntity("Camera").lock();
        if (entity)
        {
            entity->SetParent(parent);
            entity->AddComponent<Lumen::Camera>();
            if (TransformPtr transform = parent.expired() ? entity->Transform().lock() : nullptr)
            {
                transform->SetPosition(Math::Vector3(0.f, 1.f, -10.f));
            }
        }
        break;

    case Kind::None:
        break;
    }
    Hidden::Place(entity, position);
    return entity;
}

/// whether an asset can be placed in the scene
bool EditorCreate::CanPlace(const std::filesystem::path &path)
{
    return (AssetManager::GetAssetType(path) == Mesh::Type()) || AssetManager::IsPackage(path);
}

/// create the entities of an asset under a parent, at a position and a rotation in the world or at the origin of the parent
EntityPtr EditorCreate::CreateFromAsset(Scene &scene, const std::string &path, const EntityWeakPtr &parent, const std::optional<Math::Vector3> &position,
    const std::optional<Math::Quaternion> &rotation)
{
    if (!AssetManager::IsPackage(path))
    {
        EntityPtr entity = Hidden::CreateMeshEntity(scene, path, Hidden::MeshEntityName(path), parent);
        Hidden::Place(entity, position, rotation);
        return entity;
    }
    const std::string name = std::filesystem::path(path).stem().string();

    // the scene of the package, its nodes placed like a small scene at the position: a lone mesh node is the entity itself, under the cursor
    if (Expected<AssetInfoPtr> info = AssetManager::GetAssetInfo(path); info.HasValue())
    {
        Expected<PackageImporter::Layout> layoutExpected = PackageImporter::ReadLayout(path, info.Value()->Meta());
        if (!layoutExpected.HasValue())
        {
            DebugLog::Detail("No layout for {}, its meshes are placed at its origin, {}", path, layoutExpected.Error());
        }
        else if (!layoutExpected.Value().empty())
        {
            const PackageImporter::Layout &layout = layoutExpected.Value();
            if ((layout.size() == 1) && !layout.front().mMeshKey.empty())
            {
                // its rotation and scale under the rotation of the drop, its offset is left out so it lands where it is dropped
                const PackageImporter::Node &node = layout.front();
                EntityPtr entity = Hidden::CreateMeshEntity(scene, AssetPath::SubAssetPath(path, node.mMeshKey).generic_string(), name, parent);
                if (TransformPtr transform = entity ? entity->Transform().lock() : nullptr)
                {
                    transform->SetScale(node.mScale);
                    transform->SetRotation(node.mRotation);
                    if (rotation)
                    {
                        const Math::Matrix44 world = Math::Matrix44::FromQuaternion(node.mRotation) * Math::Matrix44::FromQuaternion(*rotation);
                        transform->SetWorldRotation(Math::Quaternion::FromRotationMatrix(world));
                    }
                }
                Hidden::Place(entity, position, std::nullopt);
                return entity;
            }

            EntityPtr root = scene.CreateEntity(name).lock();
            if (!root)
            {
                return nullptr;
            }
            root->SetParent(parent);
            Hidden::Place(root, position, rotation);
            std::vector<EntityPtr> entities;
            for (const PackageImporter::Node &node : layout)
            {
                const EntityPtr nodeParent = ((node.mParent >= 0) && (static_cast<size_t>(node.mParent) < entities.size()) && entities[node.mParent]) ?
                    entities[node.mParent] : root;
                // a mesh that does not load leaves an empty entity, so the nodes under it keep their place
                EntityPtr entity = node.mMeshKey.empty() ? nullptr :
                    Hidden::CreateMeshEntity(scene, AssetPath::SubAssetPath(path, node.mMeshKey).generic_string(), node.mName, nodeParent);
                if (!entity)
                {
                    entity = scene.CreateEntity(node.mName).lock();
                    if (entity)
                    {
                        entity->SetParent(nodeParent);
                    }
                }
                if (TransformPtr transform = entity ? entity->Transform().lock() : nullptr)
                {
                    transform->SetPosition(node.mPosition);
                    transform->SetRotation(node.mRotation);
                    transform->SetScale(node.mScale);
                }
                entities.push_back(entity);
            }
            return root;
        }
    }

    // without a layout, the meshes of the package at its origin
    std::vector<std::string> meshes;
    for (const std::string &subAsset : AssetManager::ListSubAssets(path))
    {
        if (AssetManager::GetAssetType(subAsset) == Mesh::Type())
        {
            meshes.push_back(subAsset);
        }
    }
    if (meshes.empty())
    {
        DebugLog::Warning("{} has no mesh to place", path);
        return nullptr;
    }
    if (meshes.size() == 1)
    {
        EntityPtr entity = Hidden::CreateMeshEntity(scene, meshes.front(), name, parent);
        Hidden::Place(entity, position, rotation);
        return entity;
    }
    EntityPtr root = scene.CreateEntity(name).lock();
    if (!root)
    {
        return nullptr;
    }
    root->SetParent(parent);
    for (const std::string &mesh : meshes)
    {
        Hidden::CreateMeshEntity(scene, mesh, Hidden::MeshEntityName(mesh), root);
    }
    Hidden::Place(root, position, rotation);
    return root;
}

/// copy an entity and its children under the same parent
EntityPtr EditorCreate::Duplicate(Scene &scene, const EntityPtr &entity)
{
    EntityPtr copy = entity ? scene.DuplicateEntity(entity).lock() : nullptr;
    if (!copy)
    {
        return nullptr;
    }

    // the copy takes the first number that no sibling has with the same name
    const std::string base(Hidden::BaseName(entity->Name()));
    EntityPtr parent = entity->GetParent().lock();
    const Entities siblings = parent ? parent->GetChildren() : scene.GetRootEntities();
    for (int number = 1;; number++)
    {
        const std::string name = std::format("{} ({})", base, number);
        const bool taken = std::any_of(siblings.begin(), siblings.end(), [&name](const EntityWeakPtr &sibling)
        {
            EntityPtr siblingPtr = sibling.lock();
            return siblingPtr && (siblingPtr->Name() == name);
        });
        if (!taken)
        {
            copy->SetName(name);
            break;
        }
    }
    return copy;
}
#endif
