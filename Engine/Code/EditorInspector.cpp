//==============================================================================================================================================================================
/// \file
/// \brief     Editor Inspector
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorInspector.h"
#include "lEditorSelection.h"
#include "lEditorProperty.h"
#include "lImGuiLib.h"
#include "lEntity.h"

using namespace Lumen;

/// EditorInspector::Impl class
class EditorInspector::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor inspector
    explicit Impl(const EditorSelectionPtr &selection) : mSelection(selection), mWindowOpen(true)
    {
        mSelectionCallback = mSelection->AddCallback([this](const EntityWeakPtr &entity) { OnSelection(entity); });
    }

    /// destructor
    ~Impl()
    {
        mSelection->RemoveCallback(mSelectionCallback);
    }

    /// editor inspector dialog name
    static const char *Name()
    {
        return sName;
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
                RunObject(*object);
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
    /// called when the selection of the editor changes: the properties shown, and the object the changes are sent to, are the ones of the selected entity
    void OnSelection(const EntityWeakPtr &entity)
    {
        mObject = entity;
    }

    /// run the properties of an object: its values in two columns, then each object it has under a header, with the properties of that object
    void RunObject(Object &object)
    {
        EditorProperties properties;
        object.GetEditorProperties(properties);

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
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(property.mName.c_str());
                    ImGui::TableNextColumn();
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    ImGui::PushID(static_cast<int>(i));
                    if (RunValue(property))
                    {
                        // the object applies the value, what it made of it is what the next frame shows
                        object.SetEditorProperty(property);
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
                    if (ImGui::CollapsingHeader(property.mName.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
                    {
                        RunObject(*child);
                    }
                    ImGui::PopID();
                }
            }
        }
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
        case EditorProperty::Type::Asset:
            if (std::string *value = std::get_if<std::string>(&property.mValue))
            {
                changed = RunText(*value);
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

        case EditorProperty::Type::Object:
            break;
        }
        ImGui::EndDisabled();
        return changed;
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
