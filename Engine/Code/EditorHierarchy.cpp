//==============================================================================================================================================================================
/// \file
/// \brief     Editor Hierarchy
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorHierarchy.h"
#include "lEditorSelection.h"
#include "lImGuiLib.h"
#include "lEditorContent.h"
#include "lEntity.h"
#include "lSceneManager.h"
#include "lAssetManager.h"
#include "lAssetPath.h"
#include "lGeometry.h"
#include "lRenderer.h"
#include "lMesh.h"

using namespace Lumen;

/// EditorHierarchy::Impl class
class EditorHierarchy::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor hierarchy
    explicit Impl(const EditorSelectionPtr &selection) : mSelection(selection), mWindowOpen(true)
    {
        // a selection that is cleared has no place to follow, only one whose entity was destroyed is looked for again
        mSelectionCallback = mSelection->AddCallback([this](const EntityWeakPtr &entity) { if (entity.expired()) { mSelectedPath.clear(); } });
    }

    /// destructor
    ~Impl()
    {
        mSelection->RemoveCallback(mSelectionCallback);
    }

    /// editor hierarchy dialog name
    static const char *Name()
    {
        return sName;
    }

    /// run editor hierarchy
    void Run()
    {
        ScenePtr scene = SceneManager::CurrentScene();
        TrackSelection(scene);

        if (mWindowOpen)
        {
            if (!ImGui::Begin(sName, &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
            {
                ImGui::End();
                return;
            }

            if (scene)
            {
                // the scene is the root of the tree
                const std::string sceneName = scene->Path().stem().string();
                const bool open = ImGui::TreeNodeEx("##Scene", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth,
                    "%s", sceneName.c_str());

                // an entity dropped on the scene becomes a root, a mesh or a package dropped on it is placed as a root
                RunDropTarget({});
                if (ImGui::BeginPopupContextItem())
                {
                    RunCreateMenu();
                    ImGui::EndPopup();
                }
                if (open)
                {
                    size_t index = 0;
                    for (const EntityWeakPtr &root : scene->GetRootEntities())
                    {
                        if (EntityPtr rootPtr = root.lock())
                        {
                            RunEntity(rootPtr, index++);
                        }
                    }
                    ImGui::TreePop();
                }

                // the empty space of the window: a click clears the selection, the context menu creates a root
                if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                {
                    mSelection->Clear();
                }
                if (ImGui::BeginPopupContextWindow("##HierarchyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
                {
                    RunCreateMenu();
                    ImGui::EndPopup();
                }

                // the scene is changed once the tree is drawn
                ApplyAction(*scene);
            }

            ImGui::End();
        }
    }

    /// return editor hierarchy window visibility
    bool Visible()
    {
        return mWindowOpen;
    }

    /// set editor hierarchy window visibility
    void Show(bool visible)
    {
        mWindowOpen = visible;
    }

private:
    /// change of the scene asked from the tree
    struct Action
    {
        /// kind of change
        enum class Type { None, Create, Destroy, Parent, CreateFromAsset };

        /// kind of change
        Type mType = Type::None;

        /// entity that is destroyed or gets a parent
        EntityWeakPtr mEntity;

        /// parent of the entity that is created or gets a parent, empty for a root
        EntityWeakPtr mParent;

        /// path of the mesh or the package an entity is created from
        std::string mPath;
    };

    /// run the node of an entity and of its children
    void RunEntity(const EntityPtr &entity, size_t index)
    {
        const Entities children = entity->GetChildren();
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (children.empty())
        {
            flags |= ImGuiTreeNodeFlags_Leaf;
        }
        if (mSelection->IsSelected(entity))
        {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        // the id is the place among the siblings, not the entity: Stop makes the entities again and the open nodes stay open
        ImGui::PushID(static_cast<int>(index));
        const std::string_view name = entity->Name();
        const bool open = ImGui::TreeNodeEx("##Entity", flags, "%.*s", static_cast<int>(name.size()), name.data());
        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
        {
            mSelection->Select(entity);
        }

        // an entity dragged to another one becomes its child
        if (ImGui::BeginDragDropSource())
        {
            mDragged = entity;
            ImGui::SetDragDropPayload(sPayload, nullptr, 0);
            ImGui::TextUnformatted(name.data(), name.data() + name.size());
            ImGui::EndDragDropSource();
        }
        RunDropTarget(entity);

        if (ImGui::BeginPopupContextItem())
        {
            if (ImGui::MenuItem("Create Empty Child"))
            {
                mAction = { Action::Type::Create, {}, entity };
            }
            if (ImGui::MenuItem("Delete"))
            {
                mAction = { Action::Type::Destroy, entity, {} };
            }
            ImGui::EndPopup();
        }

        if (open)
        {
            size_t childIndex = 0;
            for (const EntityWeakPtr &child : children)
            {
                if (EntityPtr childPtr = child.lock())
                {
                    RunEntity(childPtr, childIndex++);
                }
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }

    /// run the menu that creates a root entity
    void RunCreateMenu()
    {
        if (ImGui::MenuItem("Create Empty"))
        {
            mAction = { Action::Type::Create, {}, {} };
        }
    }

    /// the last item as a drop target: a dragged entity becomes a child of the parent, a dragged mesh or package is placed under it, the parent is empty for the scene (a root)
    void RunDropTarget(const EntityWeakPtr &parent)
    {
        // an asset is taken only when it can be placed, another one is not
        const ImGuiPayload *dragged = ImGui::GetDragDropPayload();
        const bool placeable = dragged && dragged->IsDataType(EditorContent::AssetPayload()) && dragged->Data &&
            CanPlace(static_cast<const char *>(dragged->Data));
        if (!ImGui::BeginDragDropTarget())
        {
            return;
        }
        if (ImGui::AcceptDragDropPayload(sPayload))
        {
            mAction = { Action::Type::Parent, mDragged, parent, {} };
        }
        else if (const ImGuiPayload *payload = placeable ? ImGui::AcceptDragDropPayload(EditorContent::AssetPayload()) : nullptr)
        {
            mAction = { Action::Type::CreateFromAsset, {}, parent, static_cast<const char *>(payload->Data) };
        }
        ImGui::EndDragDropTarget();
    }

    /// whether an asset can be placed in the scene: a mesh, or a package (its meshes)
    static bool CanPlace(const std::filesystem::path &path)
    {
        return (AssetManager::GetAssetType(path) == Mesh::Type()) || AssetManager::IsPackage(path);
    }

    /// name of the entity of a mesh, the last part of its path ("RubberDuck" for "Assets/duck.glb|Mesh/RubberDuck", "Sphere" for a builtin)
    static std::string MeshEntityName(const std::string &path)
    {
        const size_t separator = path.find_last_of("/|");
        return (separator == std::string::npos) ? path : path.substr(separator + 1);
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
        if (GeometryPtr geometry = std::static_pointer_cast<Geometry>(entity->AddComponent(Geometry::Type()).lock()))
        {
            geometry->SetMesh(mesh);
        }
        if (RendererPtr renderer = std::static_pointer_cast<Renderer>(entity->AddComponent(Renderer::Type()).lock()))
        {
            renderer->UseMeshMaterials(mesh);
        }
        return entity;
    }

    /// create the entities of a dropped asset under a parent: a mesh is one entity, a package of one mesh is one entity named after the file, a package of several is
    /// an entity named after the file with one child per mesh (all at its origin until the nodes of a glTF file are imported), nullptr when nothing is created
    static EntityPtr CreateFromAsset(Scene &scene, const std::string &path, const EntityWeakPtr &parent)
    {
        if (!AssetManager::IsPackage(path))
        {
            return CreateMeshEntity(scene, path, MeshEntityName(path), parent);
        }

        std::vector<std::string> meshes;
        for (const std::string &subAsset : AssetManager::ListSubAssets(path))
        {
            if (AssetManager::GetAssetType(subAsset) == Mesh::Type())
            {
                meshes.push_back(subAsset);
            }
        }
        const std::string name = std::filesystem::path(path).stem().string();
        if (meshes.empty())
        {
            DebugLog::Warning("{} has no mesh to place", path);
            return nullptr;
        }
        if (meshes.size() == 1)
        {
            return CreateMeshEntity(scene, meshes.front(), name, parent);
        }
        EntityPtr root = scene.CreateEntity(name).lock();
        if (!root)
        {
            return nullptr;
        }
        root->SetParent(parent);
        for (const std::string &mesh : meshes)
        {
            CreateMeshEntity(scene, mesh, MeshEntityName(mesh), root);
        }
        return root;
    }

    /// apply the change asked from the tree
    void ApplyAction(Scene &scene)
    {
        const Action action = mAction;
        mAction = {};
        switch (action.mType)
        {
        case Action::Type::Create:
            if (EntityPtr entity = scene.CreateEntity("Entity").lock())
            {
                entity->SetParent(action.mParent);
                mSelection->Select(entity);
            }
            break;

        case Action::Type::Destroy:
            // the selection goes with the entity when it is the entity or one of its children
            scene.DestroyEntity(action.mEntity);
            if (mSelection->GetEntity().expired() && mSelection->GetAssetPath().empty())
            {
                mSelection->Clear();
            }
            break;

        case Action::Type::Parent:
            if (EntityPtr entity = action.mEntity.lock())
            {
                // an entity dropped on itself or on one of its descendants stays where it is
                for (EntityPtr ancestor = action.mParent.lock(); ancestor; ancestor = ancestor->GetParent().lock())
                {
                    if (ancestor == entity)
                    {
                        return;
                    }
                }
                entity->SetParent(action.mParent);
            }
            break;

        case Action::Type::CreateFromAsset:
            if (EntityPtr entity = CreateFromAsset(scene, action.mPath, action.mParent))
            {
                mSelection->Select(entity);
            }
            break;

        case Action::Type::None:
            break;
        }
    }

    /// follow the selected entity by its place in the hierarchy: Stop makes the entities of the scene again, and the entity with the same
    /// name at the same place is selected instead of the one that is gone
    void TrackSelection(const ScenePtr &scene)
    {
        if (EntityPtr selected = mSelection->GetEntity().lock())
        {
            mSelectedName = selected->Name();
            mSelectedPath = scene ? PathOf(*scene, selected) : std::vector<size_t>();
            return;
        }

        EntityPtr found = (scene && !mSelectedPath.empty()) ? Find(*scene, mSelectedPath) : nullptr;
        mSelectedPath.clear();
        if (found && (found->Name() == mSelectedName))
        {
            mSelection->Select(found);
        }
        else if (mSelection->GetAssetPath().empty())
        {
            // a selected asset is not an entity that is gone, it stays selected
            mSelection->Clear();
        }
    }

    /// get the place of an entity in the hierarchy, its index among its siblings at each level from the roots, empty when it is not in the scene
    static std::vector<size_t> PathOf(const Scene &scene, EntityPtr entity)
    {
        std::vector<size_t> path;
        while (entity)
        {
            EntityPtr parent = entity->GetParent().lock();
            const Entities siblings = parent ? parent->GetChildren() : scene.GetRootEntities();
            size_t index = 0;
            while ((index < siblings.size()) && (siblings[index].lock() != entity))
            {
                index++;
            }
            if (index == siblings.size())
            {
                return {};
            }
            path.insert(path.begin(), index);
            entity = parent;
        }
        return path;
    }

    /// find the entity at a place in the hierarchy
    static EntityPtr Find(const Scene &scene, const std::vector<size_t> &path)
    {
        EntityPtr entity;
        for (size_t index : path)
        {
            const Entities siblings = entity ? entity->GetChildren() : scene.GetRootEntities();
            entity = (index < siblings.size()) ? siblings[index].lock() : nullptr;
            if (!entity)
            {
                break;
            }
        }
        return entity;
    }

    /// editor hierarchy dialog name
    inline static const char *sName = "Hierarchy";

    /// drag and drop payload type of an entity
    inline static const char *sPayload = "LUMEN_ENTITY";

    /// selection of the editor
    EditorSelectionPtr mSelection;

    /// id of the selection callback
    Id::Type mSelectionCallback = Id::Invalid;

    /// window open
    bool mWindowOpen;

    /// entity that is being dragged
    EntityWeakPtr mDragged;

    /// change of the scene asked while the tree is drawn
    Action mAction;

    /// place of the selected entity in the hierarchy
    std::vector<size_t> mSelectedPath;

    /// name of the selected entity
    std::string mSelectedName;
};

//==============================================================================================================================================================================

/// constructs editor hierarchy
EditorHierarchy::EditorHierarchy(const EditorSelectionPtr &selection) : mImpl(EditorHierarchy::Impl::MakeUniquePtr(selection)) {}

/// destructor
EditorHierarchy::~EditorHierarchy() = default;

/// creates a smart pointer version of the editor hierarchy
EditorHierarchyPtr EditorHierarchy::MakePtr(const EditorSelectionPtr &selection)
{
    return EditorHierarchyPtr(new EditorHierarchy(selection));
}

/// editor hierarchy dialog name
const char *EditorHierarchy::Name()
{
    return Impl::Name();
}

/// run editor hierarchy
void EditorHierarchy::Run()
{
    mImpl->Run();
}

/// return editor hierarchy window visibility
bool EditorHierarchy::Visible()
{
    return mImpl->Visible();
}

/// set editor hierarchy window visibility
void EditorHierarchy::Show(bool visible)
{
    mImpl->Show(visible);
}
#endif
