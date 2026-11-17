//==============================================================================================================================================================================
/// \file
/// \brief     Editor Scene
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorScene.h"
#include "lEditorCamera.h"
#include "lEditorSelection.h"
#include "lImGuiLib.h"
#include "lEngine.h"
#include "lEntity.h"
#include "lTransform.h"

/// \cond
#include <cmath>
#include <format>
#include <string>
/// \endcond

using namespace Lumen;

/// EditorScene::Impl class
class EditorScene::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor scene, the first panel is named Scene, the others get their number
    explicit Impl(const EditorSelectionPtr &selection, int index) :
        mName((index == 0) ? std::string("Scene") : std::format("Scene {}", index + 1)), mSelection(selection), mWindowOpen(true)
    {
        mSelectionCallback = mSelection->AddCallback([this](const EntityWeakPtr &entity) { OnSelection(entity); });
    }

    /// destructor
    ~Impl()
    {
        mSelection->RemoveCallback(mSelectionCallback);
    }

    /// editor scene dialog name
    const char *Name() const
    {
        return mName.c_str();
    }

    /// run editor scene
    void Run(Lumen::EnginePtr engine)
    {
        // a closed panel keeps no render view
        if (!mWindowOpen)
        {
            if (mViewId != Id::Invalid)
            {
                engine->ReleaseRenderView(mViewId);
                mViewId = Id::Invalid;
            }
            mFlying = false;
            return;
        }

        if (!ImGui::Begin(mName.c_str(), &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
        {
            // a panel that is not seen, a tab behind another one, is not drawn
            mFlying = false;
            ImGui::End();
            return;
        }

        // draw the view of the panel in all its space, from the camera of the panel
        const ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();
        if ((viewportPanelSize.x >= 1.f) && (viewportPanelSize.y >= 1.f))
        {
            if (mViewId == Id::Invalid)
            {
                mViewId = engine->CreateRenderView();
            }
            engine->SetRenderViewSize(mViewId, { static_cast<int>(viewportPanelSize.x), static_cast<int>(viewportPanelSize.y) });

            // a view has nothing to show before it was drawn once
            if (const qword handle = engine->GetRenderViewHandle(mViewId, false))
            {
                ImGui::Image(handle, viewportPanelSize);
            }
            else
            {
                ImGui::Dummy(viewportPanelSize);
            }
            const ImVec2 imageMin = ImGui::GetItemRectMin();
            const ImVec2 imageMax = ImGui::GetItemRectMax();

            RunCamera(ImGui::IsItemHovered());
            mCamera.Post(*engine, mViewId);
            RunGizmo(imageMin, imageMax);
        }

        ImGui::End();
    }

    /// return editor scene window visibility
    bool Visible()
    {
        return mWindowOpen;
    }

    /// set editor scene window visibility
    void Show(bool visible)
    {
        mWindowOpen = visible;
    }

private:
    /// move the camera of the panel: while the right mouse button, pressed on the view, is held, the mouse turns the camera,
    /// W, A, S and D move it forward, left, back and right, E and Q up and down, and Shift makes it faster
    void RunCamera(bool hovered)
    {
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            // the keys go to the camera, not to a field that was being edited
            mFlying = true;
            ImGui::SetWindowFocus();
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
        {
            mFlying = false;
        }
        if (!mFlying)
        {
            return;
        }

        const ImGuiIO &io = ImGui::GetIO();
        mCamera.Turn(io.MouseDelta.x * sTurnSpeed, io.MouseDelta.y * sTurnSpeed);

        const float distance = sMoveSpeed * io.DeltaTime * (io.KeyShift ? sFastFactor : 1.f);
        const auto axis = [](ImGuiKey positive, ImGuiKey negative)
        {
            return (ImGui::IsKeyDown(positive) ? 1.f : 0.f) - (ImGui::IsKeyDown(negative) ? 1.f : 0.f);
        };
        mCamera.Move(Math::Vector3(axis(ImGuiKey_D, ImGuiKey_A) * distance, axis(ImGuiKey_E, ImGuiKey_Q) * distance, axis(ImGuiKey_W, ImGuiKey_S) * distance));
    }

    /// called when the selection changes, a stub: it only keeps the entity the gizmo is drawn at, a tool that moves or controls the selected
    /// object starts and ends here
    void OnSelection(const EntityWeakPtr &entity)
    {
        mGizmoEntity = entity;
    }

    /// draw the gizmo of the selected entity over the scene image: its position and its three axes, with a fixed size on the screen
    void RunGizmo(const ImVec2 &imageMin, const ImVec2 &imageMax)
    {
        EntityPtr entity = mGizmoEntity.lock();
        TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        const float width = imageMax.x - imageMin.x;
        const float height = imageMax.y - imageMin.y;
        if (!transform || (width < 1.f) || (height < 1.f))
        {
            return;
        }

        // the view is drawn from the camera of the panel, the gizmo is projected the same way
        Math::Matrix44 cameraWorld;
        Math::Matrix44 world;
        mCamera.GetWorldMatrix(cameraWorld);
        transform->GetWorldMatrix(world);

        // the rows of a world matrix are the three axes and the position
        const auto row = [](const Math::Matrix44 &matrix, size_t index) { return Math::Vector3(matrix(index, 0), matrix(index, 1), matrix(index, 2)); };
        const auto dot = [](const Math::Vector3 &a, const Math::Vector3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
        const auto cross = [](const Math::Vector3 &a, const Math::Vector3 &b) { return Math::Vector3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); };
        const Math::Vector3 right = row(cameraWorld, 0);
        const Math::Vector3 up = row(cameraWorld, 1);
        const Math::Vector3 forward = row(cameraWorld, 2);
        const Math::Vector3 eye = row(cameraWorld, 3);
        const float determinant = dot(right, cross(up, forward));
        const float tanHalfFieldOfView = std::tan(Math::ToRadians(mCamera.GetFieldOfView()) * 0.5f);
        if ((std::abs(determinant) < 1e-12f) || (tanHalfFieldOfView <= 0.f))
        {
            return;
        }

        // project a world position to the image, the same as the inverse of the camera world matrix and a left handed perspective,
        // false when the position is not in front of the camera
        const auto project = [&](const Math::Vector3 &position, ImVec2 &screen, float &depth)
        {
            const Math::Vector3 offset(position.x - eye.x, position.y - eye.y, position.z - eye.z);
            const float x = dot(offset, cross(up, forward)) / determinant;
            const float y = dot(offset, cross(forward, right)) / determinant;
            depth = dot(offset, cross(right, up)) / determinant;
            if (depth <= mCamera.GetNearPlane())
            {
                return false;
            }
            screen.x = imageMin.x + (0.5f + 0.5f * x / (depth * tanHalfFieldOfView * (width / height))) * width;
            screen.y = imageMin.y + (0.5f - 0.5f * y / (depth * tanHalfFieldOfView)) * height;
            return true;
        };

        const Math::Vector3 position = row(world, 3);
        ImVec2 origin;
        float depth = 0.f;
        if (!project(position, origin, depth))
        {
            return;
        }

        // length in the world that covers the size of the gizmo on the screen at the depth of the entity
        const float axisLength = sGizmoSize * ImGui::GetFontSize() * (2.f * depth * tanHalfFieldOfView / height) * std::sqrt(dot(up, up));
        static const ImU32 sAxisColors[3] = { IM_COL32(230, 70, 70, 255), IM_COL32(90, 200, 70, 255), IM_COL32(70, 120, 240, 255) };
        static const char *sAxisLabels[3] = { "X", "Y", "Z" };
        ImDrawList *drawList = ImGui::GetWindowDrawList();
        drawList->PushClipRect(imageMin, imageMax, true);
        for (size_t axis = 0; axis < 3; axis++)
        {
            const Math::Vector3 direction = row(world, axis);
            const float length = std::sqrt(dot(direction, direction));
            ImVec2 end;
            float endDepth = 0.f;
            if ((length > 0.f) && project(Math::Vector3(position.x + direction.x * axisLength / length, position.y + direction.y * axisLength / length,
                position.z + direction.z * axisLength / length), end, endDepth))
            {
                drawList->AddLine(origin, end, sAxisColors[axis], 2.f);
                drawList->AddText(ImVec2(end.x + 4.f, end.y - ImGui::GetFontSize() * 0.5f), sAxisColors[axis], sAxisLabels[axis]);
            }
        }
        drawList->AddCircleFilled(origin, 4.f, IM_COL32(255, 255, 255, 255));
        drawList->PopClipRect();
    }

    /// length of the axes of the gizmo, in font sizes
    inline static constexpr float sGizmoSize = 6.f;

    /// degrees the camera turns for a pixel the mouse moves
    inline static constexpr float sTurnSpeed = 0.2f;

    /// distance the camera moves in a second
    inline static constexpr float sMoveSpeed = 5.f;

    /// how much faster the camera moves with Shift
    inline static constexpr float sFastFactor = 4.f;

    /// editor scene dialog name
    std::string mName;

    /// selection of the editor
    EditorSelectionPtr mSelection;

    /// id of the selection callback
    Id::Type mSelectionCallback = Id::Invalid;

    /// entity the gizmo is drawn at
    EntityWeakPtr mGizmoEntity;

    /// camera of the panel
    EditorCamera mCamera;

    /// render view of the panel, the scene drawn from its camera, created when the panel is first seen
    Id::Type mViewId = Id::Invalid;

    /// the right mouse button was pressed on the view and is held, the mouse and the keys move the camera
    bool mFlying = false;

    /// window open
    bool mWindowOpen;
};

//==============================================================================================================================================================================

/// constructs editor scene
EditorScene::EditorScene(const EditorSelectionPtr &selection, int index) : mImpl(EditorScene::Impl::MakeUniquePtr(selection, index)) {}

/// destructor
EditorScene::~EditorScene() = default;

/// creates a smart pointer version of the editor scene
EditorScenePtr EditorScene::MakePtr(const EditorSelectionPtr &selection, int index)
{
    return EditorScenePtr(new EditorScene(selection, index));
}

/// editor scene dialog name, of this panel
const char *EditorScene::Name() const
{
    return mImpl->Name();
}

/// run editor scene
void EditorScene::Run(Lumen::EnginePtr engine)
{
    mImpl->Run(engine);
}

/// return editor scene window visibility
bool EditorScene::Visible()
{
    return mImpl->Visible();
}

/// set editor scene window visibility
void EditorScene::Show(bool visible)
{
    mImpl->Show(visible);
}
#endif
