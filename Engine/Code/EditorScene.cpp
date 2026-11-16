//==============================================================================================================================================================================
/// \file
/// \brief     Editor Scene
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorScene.h"
#include "lEditorSelection.h"
#include "lImGuiLib.h"
#include "lEngine.h"
#include "lCamera.h"
#include "lEntity.h"
#include "lTransform.h"
#include "lSceneManager.h"

/// \cond
#include <cmath>
/// \endcond

using namespace Lumen;

/// EditorScene::Impl class
class EditorScene::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor
    explicit Impl(const EditorSelectionPtr &selection) : mSelection(selection), mWindowOpen(true)
    {
        mSelectionCallback = mSelection->AddCallback([this](const EntityWeakPtr &entity) { OnSelection(entity); });
    }

    /// destructor
    ~Impl()
    {
        mSelection->RemoveCallback(mSelectionCallback);
    }

    /// editor scene dialog name
    static const char *Name()
    {
        return sName;
    }

    /// run editor scene
    void Run(Lumen::EnginePtr engine)
    {
        if (mWindowOpen)
        {
            if (!ImGui::Begin(sName, &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
            {
                ImGui::End();
                return;
            }

            // combo box to switch render targets
            static int currentRenderTarget = 0; // 0 - RenderTexture / 1 - DepthStencil
            const char *renderTargets[] = { "RenderTexture", "DepthStencil" };

            // calc the width required by the combo box
            float maxWidth = 0;
            for (int i = 0; i < IM_ARRAYSIZE(renderTargets); i++)
            {
                float width = ImGui::CalcTextSize(renderTargets[i]).x;
                if (width > maxWidth) maxWidth = width;
            }
            float totalWidth = maxWidth + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetFrameHeight();

            // draw the combo box
            ImGui::SetNextItemWidth(totalWidth);
            if (ImGui::Combo("##RenderTarget", &currentRenderTarget, renderTargets, IM_ARRAYSIZE(renderTargets))) {}

            // draw the render texture in the remaining space
            Id::Type texId = static_cast<Id::Type>(currentRenderTarget);
            ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();
            engine->SetRenderTextureSize(texId, { static_cast<int>(viewportPanelSize.x), static_cast<int>(viewportPanelSize.y) });
            ImGui::Image(engine->GetRenderTextureHandle(texId), viewportPanelSize);
            RunGizmo(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());

            ImGui::End();
        }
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
        if (!entity)
        {
            return;
        }

        // the frame is drawn from the first camera of the scene, the gizmo is projected the same way
        const Components cameras = SceneManager::GetComponents(Camera::Type());
        CameraPtr camera = cameras.empty() ? nullptr : static_pointer_cast<Camera>(cameras.front().lock());
        EntityPtr cameraEntity = camera ? camera->Entity().lock() : nullptr;
        TransformPtr cameraTransform = cameraEntity ? cameraEntity->Transform().lock() : nullptr;
        TransformPtr transform = entity->Transform().lock();
        const float width = imageMax.x - imageMin.x;
        const float height = imageMax.y - imageMin.y;
        if (!cameraTransform || !transform || (width < 1.f) || (height < 1.f))
        {
            return;
        }
        Math::Matrix44 cameraWorld;
        Math::Matrix44 world;
        cameraTransform->GetWorldMatrix(cameraWorld);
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
        const float tanHalfFieldOfView = std::tan(Math::ToRadians(camera->GetFieldOfView()) * 0.5f);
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
            if (depth <= camera->GetNearPlane())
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

    /// editor log dialog name
    inline static const char *sName = "Scene";

    /// length of the axes of the gizmo, in font sizes
    inline static constexpr float sGizmoSize = 6.f;

    /// selection of the editor
    EditorSelectionPtr mSelection;

    /// id of the selection callback
    Id::Type mSelectionCallback = Id::Invalid;

    /// entity the gizmo is drawn at
    EntityWeakPtr mGizmoEntity;

    /// window open
    bool mWindowOpen;
};

//==============================================================================================================================================================================

/// constructs editor
EditorScene::EditorScene(const EditorSelectionPtr &selection) : mImpl(EditorScene::Impl::MakeUniquePtr(selection)) {}

/// destructor
EditorScene::~EditorScene() = default;

/// creates a smart pointer version of the editor log
EditorScenePtr EditorScene::MakePtr(const EditorSelectionPtr &selection)
{
    return EditorScenePtr(new EditorScene(selection));
}

/// editor scene dialog name
const char *EditorScene::Name()
{
    return Impl::Name();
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
