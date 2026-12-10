//==============================================================================================================================================================================
/// \file
/// \brief     Editor Inspector
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorInspector.h"
#include "lEditorSelection.h"
#include "lEditorContent.h"
#include "lEditorProperty.h"
#include "lImGuiLib.h"
#include "lEntity.h"
#include "lScene.h"
#include "lAssetManager.h"
#include "lAssetPath.h"
#include "lTexture.h"
#include "lMaterial.h"
#include "lMesh.h"
#include "lRenderer.h"
#include "lSceneManager.h"

/// \cond
#include <algorithm>
/// \endcond

using namespace Lumen;

/// EditorInspector::Impl class
class EditorInspector::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// an asset of the selected package, shown under a header with its properties
    struct SubAsset
    {
        /// path of the asset, its package, '|' and its key
        std::string mPath;

        /// name in the package, its key without the kind ("Texture/DuckSkin" is DuckSkin)
        std::string mName;

        /// icon of its type
        const char *mIcon;

        /// the asset, empty when it could not be loaded
        AssetPtr mAsset;
    };

    /// constructs editor inspector
    explicit Impl(const EditorSelectionPtr &selection) :
        mSelection(selection), mWindowOpen(true), mReload([this](const std::string &oldPath, const std::string &path) { OnReload(oldPath, path); })
    {
        mSelectionCallback = mSelection->AddCallback([this](const EntityWeakPtr &entity) { OnSelection(entity); });
    }

    /// destructor
    ~Impl()
    {
        mSelection->RemoveCallback(mSelectionCallback);
    }

    /// shutdown editor inspector, what was changed in the asset is saved, nothing in here may outlive the engine
    void Shutdown()
    {
        Save();
        mAsset.reset();
        mSubAssets.clear();
        mObject.reset();
    }

    /// editor inspector dialog name
    static const char *Name()
    {
        return sName;
    }

    /// whether the asset was changed since it was saved
    [[nodiscard]] bool Dirty() const
    {
        return mDirty;
    }

    /// save the asset when it was changed, its source and its Library entry, it stays changed when it can not be saved
    void Save()
    {
        if (!mDirty || !mAsset)
        {
            return;
        }
        const std::string path = mAsset->Path().generic_string();
        if (!FileSystem::Exists(path))
        {
            // saving would bring the asset back
            DebugLog::Warning("Asset {} was removed, what was changed in it is dropped", path);
            mDirty = false;
        }
        else if (mAsset->Save())
        {
            mDirty = false;
        }
        else
        {
            DebugLog::Error("Unable to save asset {}", path);
        }
    }

    /// run editor inspector
    void Run()
    {
        if (mWindowOpen)
        {
            if (!ImGui::Begin(sName, &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
            {
                ImGui::End();
                return;
            }

            // the object is asked for its properties every frame, what the game changes shows as it happens
            if (ObjectPtr object = mObject.lock())
            {
                // the selected entity: its components have a menu on their header, and more can be added under them
                mEntity = mSelection->GetEntity().lock();
                RunObject(*object);
                if (mEntity && (mEntity.get() == object.get()))
                {
                    RunAddComponent(*mEntity);
                    if (mRemovedComponent)
                    {
                        mEntity->RemoveComponent(mRemovedComponent);
                    }
                }
                mRemovedComponent.reset();
                mEntity.reset();
            }
            else if (!mAssetPath.empty())
            {
                RunAsset();
            }
            else
            {
                ImGui::TextDisabled("Nothing is selected");
            }

            ImGui::End();
        }
    }

    /// return editor inspector window visibility
    bool Visible()
    {
        return mWindowOpen;
    }

    /// set editor inspector window visibility
    void Show(bool visible)
    {
        mWindowOpen = visible;
    }

private:
    /// called when the selection of the editor changes: the properties shown, and the object the changes are sent to, are the ones of the
    /// selected entity or asset, what was changed in the asset that was selected is saved first
    void OnSelection(const EntityWeakPtr &entity)
    {
        // the asset that is edited stays as it is, with what was changed in it, when the selection only follows its new path
        const std::string &assetPath = mSelection->GetAssetPath();
        if (mAsset && !assetPath.empty() && AssetManager::SamePath(mAsset->Path(), assetPath))
        {
            mAssetPath = assetPath;
            return;
        }

        Save();
        mAsset.reset();
        mSubAssets.clear();
        mPackage = false;
        mSubAssetsChanged = false;
        mDirty = false;
        mObject = entity;
        mAssetPath = assetPath;
        mAssetNote.clear();
        if (mAssetPath.empty())
        {
            return;
        }
        if (AssetManager::IsPackage(mAssetPath))
        {
            mPackage = true;
            LoadSubAssets();
        }
        else
        {
            LoadAsset();
        }
    }

    /// load the assets of the selected package to show them, one that is not loaded shows a note
    void LoadSubAssets()
    {
        mSubAssets.clear();
        mSubAssetsChanged = false;
        for (const std::string &path : AssetManager::ListSubAssets(mAssetPath))
        {
            const std::string key = AssetPath::SubKey(path);
            SubAsset subAsset { path, key.substr(key.find('/') + 1), SubAssetIcon(AssetManager::GetAssetType(path)), nullptr };
            Expected<AssetInfoPtr> assetInfoExp = AssetManager::GetAssetInfo(path);
            Expected<AssetPtr> assetExp = assetInfoExp.HasValue() ? AssetManager::Load(assetInfoExp.Value()) :
                Expected<AssetPtr>::Unexpected(assetInfoExp.Error());
            if (assetExp.HasValue())
            {
                subAsset.mAsset = assetExp.Value();
            }
            else
            {
                DebugLog::Warning("Unable to load asset {}, {}", path, assetExp.Error());
            }
            mSubAssets.push_back(std::move(subAsset));
        }
    }

    /// icon of an asset in a package, by its type
    static const char *SubAssetIcon(Hash type)
    {
        if (type == static_cast<Hash>(Texture::Type()))
        {
            return MATERIAL_ICONS_TEXTURE;
        }
        if (type == static_cast<Hash>(Material::Type()))
        {
            return MATERIAL_ICONS_MATERIAL;
        }
        if (type == static_cast<Hash>(Mesh::Type()))
        {
            return MATERIAL_ICONS_MESH;
        }
        return MATERIAL_ICONS_ASSET;
    }

    /// load the selected asset to edit it, an asset that is not loaded has a note that says why
    void LoadAsset()
    {
        Expected<AssetInfoPtr> assetInfoExp = AssetManager::GetAssetInfo(mAssetPath);
        if (!assetInfoExp.HasValue() || (static_cast<Hash>(assetInfoExp.Value()->Type()) == HASH_INVALID))
        {
            // a folder, or a file that is not an asset of a known type
            mAssetNote = "Nothing to edit";
            return;
        }
        Expected<AssetPtr> assetExp = AssetManager::Load(assetInfoExp.Value());
        if (!assetExp.HasValue())
        {
            DebugLog::Warning("Unable to load asset {}, {}", mAssetPath, assetExp.Error());
            mAssetNote = "Unable to load the asset";
            return;
        }
        mAsset = assetExp.Value();
    }

    /// called when the source of an asset changed or moved: the asset that is edited is loaded again, what was changed in it here is kept
    void OnReload(const std::string &oldPath, const std::string &path)
    {
        // the assets of the selected package are listed and loaded again on the next run, its source changed and what it holds may too
        if (mPackage && (AssetManager::SamePath(AssetPath::SourcePath(oldPath), mAssetPath) || AssetManager::SamePath(oldPath, mAssetPath)))
        {
            mSubAssetsChanged = true;
            return;
        }
        if (!mAsset || !AssetManager::SamePath(mAsset->Path(), oldPath))
        {
            return;
        }
        const bool moved = !AssetManager::SamePath(oldPath, path);
        if (mDirty && !moved)
        {
            // what was changed here is newer than the source, it is what the next save writes
            return;
        }
        Expected<AssetPtr> assetExp = AssetManager::Load(mAsset->Type(), path);
        if (!assetExp.HasValue())
        {
            DebugLog::Warning("Unable to reload asset {}, {}", path, assetExp.Error());
            return;
        }
        if (mDirty)
        {
            // an asset knows its path, the one at the new path takes what was changed
            try
            {
                Serialized::Type data;
                mAsset->Serialize(data, true);
                assetExp.Value()->Deserialize(data, true);
            }
            catch (const std::exception &e)
            {
                DebugLog::Warning("What was changed in asset {} is dropped, {}", oldPath, e.what());
                mDirty = false;
            }
        }
        mAsset = assetExp.Value();
    }

    /// run the selected asset: its name, marked when it was changed, its path, its properties and the Refresh button
    void RunAsset()
    {
        const std::string name = std::filesystem::path(mAssetPath).filename().generic_string();
        ImGui::Text("%s%s", name.c_str(), mDirty ? " *" : "");
        ImGui::TextDisabled("%s", mAssetPath.c_str());
        ImGui::Separator();
        if (mPackage)
        {
            RunPackage();
            return;
        }
        if (!mAsset)
        {
            ImGui::TextDisabled("%s", mAssetNote.c_str());
            return;
        }

        // the asset is changed until it is saved, when the selection leaves it, with the project or with Refresh
        EditorProperties properties;
        mAsset->GetEditorProperties(properties);
        if (properties.empty())
        {
            ImGui::TextDisabled("Nothing to edit");
            return;
        }
        if (RunProperties(*mAsset, properties))
        {
            mDirty = true;
        }

        // save if changed
        if (mDirty)
        {
            Save();
        }
    }

    /// run the selected package: each asset it holds under a header, with its icon, its name and its properties, read only since the package
    /// is their source, a header is dragged to a field like an asset of the Content panel
    void RunPackage()
    {
        if (mSubAssetsChanged)
        {
            LoadSubAssets();
        }
        if (mSubAssets.empty())
        {
            ImGui::TextDisabled("Holds no assets");
            return;
        }
        ImGui::TextDisabled("Read only, drag an asset to a field to use it");

        for (size_t i = 0; i < mSubAssets.size(); i++)
        {
            const SubAsset &subAsset = mSubAssets[i];
            ImGui::PushID(static_cast<int>(i));

            // the header has no label of its own, the icon font is not the font of the text, the icon and the name are drawn over it where
            // the label goes, after the arrow
            const bool open = ImGui::CollapsingHeader("##SubAsset", ImGuiTreeNodeFlags_DefaultOpen);
            const ImVec2 headerMin = ImGui::GetItemRectMin();
            const ImGuiStyle &style = ImGui::GetStyle();
            const float fontSize = ImGui::GetFontSize();
            const ImVec2 iconPosition(headerMin.x + fontSize + style.FramePadding.x * 3.f, headerMin.y + style.FramePadding.y);
            const ImU32 textColor = ImGui::GetColorU32(ImGuiCol_Text);
            ImDrawList *drawList = ImGui::GetWindowDrawList();
            drawList->AddText(ImGuiLib::gMaterialIconsFont, fontSize, iconPosition, textColor, subAsset.mIcon);
            drawList->AddText(ImVec2(iconPosition.x + fontSize + style.ItemInnerSpacing.x, iconPosition.y), textColor, subAsset.mName.c_str());

            if (ImGui::BeginDragDropSource())
            {
                ImGui::TextUnformatted(subAsset.mName.c_str());
                ImGui::SetDragDropPayload(EditorContent::AssetPayload(), subAsset.mPath.c_str(), subAsset.mPath.size() + 1);
                ImGui::EndDragDropSource();
            }

            if (open)
            {
                if (!subAsset.mAsset)
                {
                    ImGui::TextDisabled("Unable to load the asset");
                }
                else
                {
                    EditorProperties properties;
                    subAsset.mAsset->GetEditorProperties(properties);
                    for (EditorProperty &property : properties)
                    {
                        property.mReadOnly = true;
                    }
                    if (properties.empty())
                    {
                        ImGui::TextDisabled("Nothing to show");
                    }
                    else
                    {
                        RunProperties(*subAsset.mAsset, properties);
                    }
                }
            }
            ImGui::PopID();
        }
    }

    /// run the properties of an object, returns whether one of them was changed
    bool RunObject(Object &object)
    {
        EditorProperties properties;
        object.GetEditorProperties(properties);
        return RunProperties(object, properties);
    }

    /// run properties of an object: its values in two columns, then each object it has under a header, with the properties of that object,
    /// returns whether the object applied a value that was changed
    bool RunProperties(Object &object, EditorProperties &properties)
    {
        bool changed = false;
        bool hasValues = false;
        for (const EditorProperty &property : properties)
        {
            hasValues = hasValues || (property.mType != EditorProperty::Type::Object);
        }
        if (hasValues && ImGui::BeginTable("##Values", 2, ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("##Name", ImGuiTableColumnFlags_WidthStretch, 0.35f);
            ImGui::TableSetupColumn("##Value", ImGuiTableColumnFlags_WidthStretch, 0.65f);
            for (size_t i = 0; i < properties.size(); i++)
            {
                EditorProperty &property = properties[i];
                if (property.mType != EditorProperty::Type::Object)
                {
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(property.mName.c_str());

                    // a property with a default can be put back to it from the menu of its name
                    bool reset = false;
                    if (property.mDefault && ImGui::BeginPopupContextItem("##Reset"))
                    {
                        reset = ImGui::MenuItem("Reset", nullptr, false, !property.mReadOnly);
                        ImGui::EndPopup();
                    }
                    ImGui::TableNextColumn();
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (RunValue(property) || reset)
                    {
                        // the object applies the value, what it made of it is what the next frame shows
                        if (reset)
                        {
                            property.mValue = *property.mDefault;
                        }
                        changed = object.SetEditorProperty(property) || changed;
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndTable();
        }

        for (size_t i = 0; i < properties.size(); i++)
        {
            const EditorProperty &property = properties[i];
            if (property.mType == EditorProperty::Type::Object)
            {
                const ObjectWeakPtr *value = std::get_if<ObjectWeakPtr>(&property.mValue);
                if (ObjectPtr child = value ? value->lock() : nullptr)
                {
                    ImGui::PushID(static_cast<int>(i));
                    const bool open = ImGui::CollapsingHeader(property.mName.c_str(), ImGuiTreeNodeFlags_DefaultOpen);
                    if (mEntity && (&object == mEntity.get()))
                    {
                        changed = RunComponentMenu(child) || changed;
                    }
                    if (open)
                    {
                        changed = RunObject(*child) || changed;
                    }
                    ImGui::PopID();
                }
            }
        }
        return changed;
    }

    /// the name of a component type without its namespaces, the one its header shows
    static std::string_view ShortTypeName(std::string_view name)
    {
        const size_t separator = name.rfind("::");
        return (separator == std::string_view::npos) ? name : name.substr(separator + 2);
    }

    /// run the menu of the header of an object of the selected entity, when the object is one of its components (the transform is not): Reset puts every
    /// property that has a default back to it, Remove Component takes the component off the entity once the properties are shown; returns whether a
    /// property was changed
    bool RunComponentMenu(const ObjectPtr &object)
    {
        ComponentPtr component;
        for (const ComponentWeakPtr &candidate : mEntity->GetAllComponents())
        {
            if (ComponentPtr candidatePtr = candidate.lock(); candidatePtr && (candidatePtr.get() == object.get()))
            {
                component = candidatePtr;
                break;
            }
        }
        if (!component || !ImGui::BeginPopupContextItem("##Component"))
        {
            return false;
        }
        bool changed = false;
        EditorProperties properties;
        component->GetEditorProperties(properties);
        const bool resettable = std::any_of(properties.begin(), properties.end(),
            [](const EditorProperty &property) { return property.mDefault && !property.mReadOnly; });
        if (ImGui::MenuItem("Reset", nullptr, false, resettable))
        {
            for (EditorProperty &property : properties)
            {
                if (property.mDefault && !property.mReadOnly)
                {
                    property.mValue = *property.mDefault;
                    changed = component->SetEditorProperty(property) || changed;
                }
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Remove Component"))
        {
            mRemovedComponent = component;
        }
        ImGui::EndPopup();
        return changed;
    }

    /// run the Add Component button under the components of the entity: it lists the component types by name, with a filter, a type the entity can
    /// not have twice (a renderer) is disabled when it has one
    void RunAddComponent(Entity &entity)
    {
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        const float width = ImGui::GetContentRegionAvail().x * 0.6f;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (ImGui::GetContentRegionAvail().x - width) * 0.5f);
        if (ImGui::Button("Add Component", ImVec2(width, 0.f)))
        {
            mComponentFilter.Clear();
            ImGui::OpenPopup("##AddComponent");
        }
        if (!ImGui::BeginPopup("##AddComponent"))
        {
            return;
        }
        if (ImGui::IsWindowAppearing())
        {
            ImGui::SetKeyboardFocusHere();
        }
        mComponentFilter.Draw("##Filter", width);

        std::vector<SceneManager::ComponentType> types = SceneManager::ListComponentTypes();
        std::sort(types.begin(), types.end(), [](const SceneManager::ComponentType &a, const SceneManager::ComponentType &b)
            { return ShortTypeName(a.mName) < ShortTypeName(b.mName); });
        for (const SceneManager::ComponentType &type : types)
        {
            const std::string label(ShortTypeName(type.mName));
            if (!mComponentFilter.PassFilter(label.c_str()))
            {
                continue;
            }
            const bool allowed = (type.mType != Renderer::Type()) || entity.Component(Renderer::Type()).expired();
            if (ImGui::Selectable(label.c_str(), false, allowed ? ImGuiSelectableFlags_None : ImGuiSelectableFlags_Disabled))
            {
                if (entity.AddComponent(type.mType).expired())
                {
                    DebugLog::Warning("Unable to add a {} to {}", label, entity.Name());
                }
            }
            if (!allowed && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            {
                ImGui::SetTooltip("An entity has at most one %s", label.c_str());
            }
        }
        ImGui::EndPopup();
    }

    /// run the field of a value, returns whether the value was changed and is to be sent to the object
    bool RunValue(EditorProperty &property)
    {
        const bool limited = property.mMin < property.mMax;
        const ImGuiSliderFlags flags = limited ? ImGuiSliderFlags_AlwaysClamp : ImGuiSliderFlags_None;
        bool changed = false;
        ImGui::BeginDisabled(property.mReadOnly);
        switch (property.mType)
        {
        case EditorProperty::Type::Bool:
            if (bool *value = std::get_if<bool>(&property.mValue))
            {
                changed = ImGui::Checkbox("##Value", value);
            }
            break;

        case EditorProperty::Type::Int:
            if (int *value = std::get_if<int>(&property.mValue))
            {
                changed = ImGui::DragInt("##Value", value, 1.f, static_cast<int>(property.mMin), static_cast<int>(property.mMax), "%d", flags);
            }
            break;

        case EditorProperty::Type::Float:
            if (float *value = std::get_if<float>(&property.mValue))
            {
                // a drag moves the value by a part of what it is, 0.1 and 1000 are both easy to set
                const float speed = std::max(0.01f, std::abs(*value) * 0.01f);
                changed = ImGui::DragFloat("##Value", value, speed, property.mMin, property.mMax, "%.3f", flags);
            }
            break;

        case EditorProperty::Type::String:
            if (std::string *value = std::get_if<std::string>(&property.mValue))
            {
                changed = RunText(*value);
            }
            break;

        case EditorProperty::Type::Asset:
            if (std::string *value = std::get_if<std::string>(&property.mValue))
            {
                changed = (property.mAssetType != HASH_INVALID) ? RunAssetField(property.mAssetType, *value) : RunText(*value);
            }
            break;

        case EditorProperty::Type::Vector3:
            if (Math::Vector3 *value = std::get_if<Math::Vector3>(&property.mValue))
            {
                changed = ImGui::DragFloat3("##Value", &value->x, 0.05f, 0.f, 0.f, "%.3f");
            }
            break;

        case EditorProperty::Type::Angles:
            if (Math::Vector3 *value = std::get_if<Math::Vector3>(&property.mValue))
            {
                changed = ImGui::DragFloat3("##Value", &value->x, 0.5f, 0.f, 0.f, "%.2f");
            }
            break;

        case EditorProperty::Type::Color:
            if (Math::Vector4 *value = std::get_if<Math::Vector4>(&property.mValue))
            {
                changed = ImGui::ColorEdit4("##Value", &value->x, ImGuiColorEditFlags_AlphaBar);
            }
            break;

        case EditorProperty::Type::Color3:
            if (Math::Vector3 *value = std::get_if<Math::Vector3>(&property.mValue))
            {
                changed = ImGui::ColorEdit3("##Value", &value->x);
            }
            break;

        case EditorProperty::Type::Choice:
            if (int *value = std::get_if<int>(&property.mValue))
            {
                const bool valid = (*value >= 0) && (static_cast<size_t>(*value) < property.mChoices.size());
                if (ImGui::BeginCombo("##Value", valid ? property.mChoices[static_cast<size_t>(*value)].c_str() : ""))
                {
                    for (size_t choice = 0; choice < property.mChoices.size(); choice++)
                    {
                        const bool chosen = valid && (static_cast<size_t>(*value) == choice);
                        if (ImGui::Selectable(property.mChoices[choice].c_str(), chosen) && !chosen)
                        {
                            *value = static_cast<int>(choice);
                            changed = true;
                        }
                        if (chosen)
                        {
                            ImGui::SetItemDefaultFocus();
                        }
                    }
                    ImGui::EndCombo();
                }
            }
            break;

        case EditorProperty::Type::Object:
            break;
        }
        ImGui::EndDisabled();
        return changed;
    }

    /// run the field of a reference to an asset, it shows the path of the asset: a click opens the list of the assets of the type, to pick one or none, and an asset
    /// of the type that is dragged from the Content panel can be dropped on it, returns whether another asset was picked
    static bool RunAssetField(Hash assetType, std::string &value)
    {
        std::string picked = value;
        ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.f, 0.5f));
        if (ImGui::Button((value.empty() ? std::string("None") : value).append("##Value").c_str(), ImVec2(-FLT_MIN, 0.f)))
        {
            ImGui::OpenPopup("##Assets");
        }
        ImGui::PopStyleVar();

        // the field is a target only for an asset of the type, another one is not taken
        const ImGuiPayload *dragged = ImGui::GetDragDropPayload();
        if (dragged && dragged->IsDataType(EditorContent::AssetPayload()) && dragged->Data &&
            (AssetManager::GetAssetType(static_cast<const char *>(dragged->Data)) == assetType) && ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload(EditorContent::AssetPayload()))
            {
                picked = static_cast<const char *>(payload->Data);
            }
            ImGui::EndDragDropTarget();
        }

        // Cancel, Escape or a click outside of the list leave the asset as it is
        if (ImGui::BeginPopup("##Assets"))
        {
            if (ImGui::Selectable("None", value.empty()))
            {
                picked.clear();
            }
            for (const std::string &path : AssetManager::ListAssets(assetType))
            {
                if (ImGui::Selectable(path.c_str(), AssetManager::SamePath(path, value)))
                {
                    picked = path;
                }
            }
            ImGui::EndPopup();
        }

        if (AssetManager::SamePath(picked, value) && (picked.empty() == value.empty()))
        {
            return false;
        }
        value = picked;
        return true;
    }

    /// run a text field, the text is sent when its edit ends, by Enter or by leaving the field, not while it is typed
    static bool RunText(std::string &value)
    {
        // the field writes the text being typed back every frame, the string grows with it
        std::string text = value;
        auto resize = [](ImGuiInputTextCallbackData *data) -> int
        {
            if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
            {
                std::string *string = static_cast<std::string *>(data->UserData);
                string->resize(static_cast<size_t>(data->BufTextLen));
                data->Buf = string->data();
            }
            return 0;
        };
        ImGui::InputText("##Value", text.data(), text.capacity() + 1, ImGuiInputTextFlags_CallbackResize, resize, &text);
        if (ImGui::IsItemDeactivatedAfterEdit() && (text != value))
        {
            value = text;
            return true;
        }
        return false;
    }

    /// editor inspector dialog name
    inline static const char *sName = "Inspector";

    /// selection of the editor
    EditorSelectionPtr mSelection;

    /// id of the selection callback
    Id::Type mSelectionCallback = Id::Invalid;

    /// window open
    bool mWindowOpen;

    /// object whose properties are shown, the selected entity
    ObjectWeakPtr mObject;

    /// the selected entity while its properties are shown
    EntityPtr mEntity;

    /// component of the entity that the menu of its header removes, once the properties are shown
    ComponentPtr mRemovedComponent;

    /// text that filters the list of the component types to add
    ImGuiTextFilter mComponentFilter;

    /// path of the selected asset, empty when no asset is selected
    std::string mAssetPath;

    /// selected asset, loaded to be edited, empty when it has nothing to edit
    AssetPtr mAsset;

    /// why the selected asset is not loaded
    std::string mAssetNote;

    /// whether the selected asset is a package, its assets are shown instead of its own
    bool mPackage = false;

    /// assets of the selected package
    std::vector<SubAsset> mSubAssets;

    /// whether the source of the selected package changed, its assets are listed and loaded again on the next run
    bool mSubAssetsChanged = false;

    /// whether the asset was changed since it was loaded or saved
    bool mDirty = false;

    /// subscription to the reloads of assets
    ReloadSubscription mReload;
};

//==============================================================================================================================================================================

/// constructs editor inspector
EditorInspector::EditorInspector(const EditorSelectionPtr &selection) : mImpl(EditorInspector::Impl::MakeUniquePtr(selection)) {}

/// destructor
EditorInspector::~EditorInspector() = default;

/// creates a smart pointer version of the editor inspector
EditorInspectorPtr EditorInspector::MakePtr(const EditorSelectionPtr &selection)
{
    return EditorInspectorPtr(new EditorInspector(selection));
}

/// shutdown editor inspector
void EditorInspector::Shutdown()
{
    mImpl->Shutdown();
}

/// editor inspector dialog name
const char *EditorInspector::Name()
{
    return Impl::Name();
}

/// run editor inspector
void EditorInspector::Run()
{
    mImpl->Run();
}

/// whether the asset it edits was changed since it was saved
bool EditorInspector::Dirty() const
{
    return mImpl->Dirty();
}

/// save the asset it edits when it was changed
void EditorInspector::Save()
{
    mImpl->Save();
}

/// return editor inspector window visibility
bool EditorInspector::Visible()
{
    return mImpl->Visible();
}

/// set editor inspector window visibility
void EditorInspector::Show(bool visible)
{
    mImpl->Show(visible);
}
#endif
