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
#include "lDrawLines.h"
#include "lCamera.h"
#include "lEntity.h"
#include "lTransform.h"
#include "lSceneManager.h"

/// \cond
#include <cfloat>
#include <cmath>
#include <format>
#include <string>
#include <vector>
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
            RunSelectedCamera(*engine, viewportPanelSize.x / viewportPanelSize.y);

            // what is drawn over the view is projected like the view, from the camera of the panel
            Projection projection;
            if (projection.Set(mCamera, imageMin, imageMax))
            {
                ImDrawList *drawList = ImGui::GetWindowDrawList();
                drawList->PushClipRect(imageMin, imageMax, true);
                RunCameraIcons(projection, drawList);
                RunGizmo(projection, drawList);
                drawList->PopClipRect();
            }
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

    /// called when the selection changes, a stub: it only keeps the entity the gizmo and the frustum are drawn for, a tool that moves or controls the selected
    /// object starts and ends here
    void OnSelection(const EntityWeakPtr &entity)
    {
        mSelectedEntity = entity;
    }

    /// how the view of the panel is projected: from the world to the space of its camera, and from there to the image, the same as
    /// the inverse of the camera world matrix and a left handed perspective
    struct Projection
    {
        /// row of a world matrix, its rows are the three axes and the position
        static Math::Vector3 Row(const Math::Matrix44 &matrix, size_t index)
        {
            return Math::Vector3(matrix(index, 0), matrix(index, 1), matrix(index, 2));
        }

        /// dot product
        static float Dot(const Math::Vector3 &a, const Math::Vector3 &b)
        {
            return a.x * b.x + a.y * b.y + a.z * b.z;
        }

        /// cross product
        static Math::Vector3 Cross(const Math::Vector3 &a, const Math::Vector3 &b)
        {
            return Math::Vector3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
        }

        /// set from the camera of the panel and the rectangle of the image, false when nothing can be projected
        bool Set(const EditorCamera &camera, const ImVec2 &imageMin, const ImVec2 &imageMax)
        {
            Math::Matrix44 world;
            camera.GetWorldMatrix(world);
            mRight = Row(world, 0);
            mUp = Row(world, 1);
            mForward = Row(world, 2);
            mEye = Row(world, 3);
            mDeterminant = Dot(mRight, Cross(mUp, mForward));
            mTanHalfFieldOfView = std::tan(Math::ToRadians(camera.GetFieldOfView()) * 0.5f);
            mNearPlane = camera.GetNearPlane();
            mImageMin = imageMin;
            mWidth = imageMax.x - imageMin.x;
            mHeight = imageMax.y - imageMin.y;
            return (mWidth >= 1.f) && (mHeight >= 1.f) && (std::abs(mDeterminant) >= 1e-12f) && (mTanHalfFieldOfView > 0.f);
        }

        /// position in the space of the camera of a world position, z is its depth
        Math::Vector3 ToCamera(const Math::Vector3 &position) const
        {
            const Math::Vector3 offset(position.x - mEye.x, position.y - mEye.y, position.z - mEye.z);
            return Math::Vector3(Dot(offset, Cross(mUp, mForward)) / mDeterminant, Dot(offset, Cross(mForward, mRight)) / mDeterminant,
                Dot(offset, Cross(mRight, mUp)) / mDeterminant);
        }

        /// position on the image of a position in the space of the camera, that is in front of it
        ImVec2 ToScreen(const Math::Vector3 &position) const
        {
            return ImVec2(mImageMin.x + (0.5f + 0.5f * position.x / (position.z * mTanHalfFieldOfView * (mWidth / mHeight))) * mWidth,
                mImageMin.y + (0.5f - 0.5f * position.y / (position.z * mTanHalfFieldOfView)) * mHeight);
        }

        /// project a world position to the image, false when the position is not in front of the camera
        bool Project(const Math::Vector3 &position, ImVec2 &screen, float &depth) const
        {
            const Math::Vector3 cameraPosition = ToCamera(position);
            depth = cameraPosition.z;
            if (depth <= mNearPlane)
            {
                return false;
            }
            screen = ToScreen(cameraPosition);
            return true;
        }

        /// axes and position of the camera
        Math::Vector3 mRight;
        Math::Vector3 mUp;
        Math::Vector3 mForward;
        Math::Vector3 mEye;

        /// determinant of the axes
        float mDeterminant = 0.f;

        /// tangent of half the vertical field of view
        float mTanHalfFieldOfView = 0.f;

        /// distance of the near plane
        float mNearPlane = 0.f;

        /// corner and size of the image
        ImVec2 mImageMin;
        float mWidth = 0.f;
        float mHeight = 0.f;
    };

    /// draw the frustum of the camera of the selected entity, the volume it sees: the small rectangle of its near plane, the large one of
    /// its far plane and the four edges between them, drawn in the view of the panel with the scene, dimmer where an object is in front of it,
    /// nothing is drawn when the selection is no entity with a camera
    void RunSelectedCamera(Engine &engine, float panelAspect)
    {
        EntityPtr entity = mSelectedEntity.lock();
        ComponentPtr component = entity ? entity->Component(Camera::Type()).lock() : nullptr;
        if (!component)
        {
            return;
        }
        auto camera = std::static_pointer_cast<Camera>(component);
        Math::Matrix44 world;
        camera->GetWorldMatrix(world);
        const Math::Vector3 right = Projection::Row(world, 0);
        const Math::Vector3 up = Projection::Row(world, 1);
        const Math::Vector3 forward = Projection::Row(world, 2);
        const Math::Vector3 eye = Projection::Row(world, 3);
        const float tanHalfFieldOfView = std::tan(Math::ToRadians(camera->GetFieldOfView()) * 0.5f);

        // the frustum has the shape of the view of the game, the one of this panel while the Game panel was never seen
        const Math::Int2 gameSize = engine.GetRenderViewSize(Engine::cGameView);
        const float aspect = ((gameSize.x > 0) && (gameSize.y > 0)) ? static_cast<float>(gameSize.x) / static_cast<float>(gameSize.y) : panelAspect;

        // the four corners of the near plane and of the far plane, around each plane
        const float distances[2] = { camera->GetNearPlane(), camera->GetFarPlane() };
        Math::Vector3 corners[2][4];
        for (size_t plane = 0; plane < 2; plane++)
        {
            for (size_t corner = 0; corner < 4; corner++)
            {
                const float x = (((corner == 0) || (corner == 3)) ? -1.f : 1.f) * distances[plane] * tanHalfFieldOfView * aspect;
                const float y = ((corner < 2) ? -1.f : 1.f) * distances[plane] * tanHalfFieldOfView;
                const float z = distances[plane];
                corners[plane][corner] = Math::Vector3(eye.x + right.x * x + up.x * y + forward.x * z, eye.y + right.y * x + up.y * y + forward.y * z,
                    eye.z + right.z * x + up.z * y + forward.z * z);
            }
        }
        // a line is two points: a side of the near rectangle, the side of the far one and the edge between them, for each corner
        std::vector<Math::Vector3> points;
        points.reserve(4 * 3 * 2);
        for (size_t corner = 0; corner < 4; corner++)
        {
            points.insert(points.end(), { corners[0][corner], corners[0][(corner + 1) % 4] });
            points.insert(points.end(), { corners[1][corner], corners[1][(corner + 1) % 4] });
            points.insert(points.end(), { corners[0][corner], corners[1][corner] });
        }
        engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(points), DrawLines::Mode::All, sDrawColor, sDrawHiddenColor));
    }

    /// draw the icon of every camera of the scene over the scene image, at its position and with a fixed size on the screen: it is drawn over
    /// the scene, so a camera behind an object is still seen, and the icon of the selected camera has the color of the selection
    void RunCameraIcons(const Projection &projection, ImDrawList *drawList)
    {
        ImFont *font = ImGuiLib::gMaterialIconsFont;
        if (!font)
        {
            return;
        }
        const float size = sCameraIconSize * ImGui::GetFontSize();
        const ImVec2 textSize = font->CalcTextSizeA(size, FLT_MAX, 0.f, MATERIAL_ICONS_CAMERA);
        const EntityPtr selected = mSelectedEntity.lock();
        for (const ComponentWeakPtr &component : SceneManager::GetComponents(Camera::Type()))
        {
            auto camera = std::static_pointer_cast<Camera>(component.lock());
            if (!camera)
            {
                continue;
            }
            Math::Matrix44 world;
            camera->GetWorldMatrix(world);
            ImVec2 center;
            float depth = 0.f;
            if (!projection.Project(Projection::Row(world, 3), center, depth))
            {
                continue;
            }

            // a dark copy under the icon keeps it readable on a light background
            const bool isSelected = selected && (camera->Entity().lock() == selected);
            const ImVec2 position(center.x - textSize.x * 0.5f, center.y - textSize.y * 0.5f);
            drawList->AddText(font, size, ImVec2(position.x + 1.f, position.y + 1.f), sCameraIconShadowColor, MATERIAL_ICONS_CAMERA);
            drawList->AddText(font, size, position, isSelected ? sCameraIconSelectedColor : sCameraIconColor, MATERIAL_ICONS_CAMERA);
        }
    }

    /// draw the gizmo of the selected entity over the scene image: its position and its three axes, with a fixed size on the screen
    void RunGizmo(const Projection &projection, ImDrawList *drawList)
    {
        EntityPtr entity = mSelectedEntity.lock();
        TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        if (!transform)
        {
            return;
        }
        Math::Matrix44 world;
        transform->GetWorldMatrix(world);

        const Math::Vector3 position = Projection::Row(world, 3);
        ImVec2 origin;
        float depth = 0.f;
        if (!projection.Project(position, origin, depth))
        {
            return;
        }

        // length in the world that covers the size of the gizmo on the screen at the depth of the entity
        const float axisLength = sGizmoSize * ImGui::GetFontSize() * (2.f * depth * projection.mTanHalfFieldOfView / projection.mHeight) *
            std::sqrt(Projection::Dot(projection.mUp, projection.mUp));
        static const ImU32 sAxisColors[3] = { IM_COL32(230, 70, 70, 255), IM_COL32(90, 200, 70, 255), IM_COL32(70, 120, 240, 255) };
        static const char *sAxisLabels[3] = { "X", "Y", "Z" };
        for (size_t axis = 0; axis < 3; axis++)
        {
            const Math::Vector3 direction = Projection::Row(world, axis);
            const float length = std::sqrt(Projection::Dot(direction, direction));
            ImVec2 end;
            float endDepth = 0.f;
            if ((length > 0.f) && projection.Project(Math::Vector3(position.x + direction.x * axisLength / length, position.y + direction.y * axisLength / length,
                position.z + direction.z * axisLength / length), end, endDepth))
            {
                drawList->AddLine(origin, end, sAxisColors[axis], 2.f);
                drawList->AddText(ImVec2(end.x + 4.f, end.y - ImGui::GetFontSize() * 0.5f), sAxisColors[axis], sAxisLabels[axis]);
            }
        }
        drawList->AddCircleFilled(origin, 4.f, IM_COL32(255, 255, 255, 255));
    }

    /// normal draw color in the selected camera
    inline static const Math::Vector4 sDrawColor = Math::Vector4(0.9f, 0.9f, 0.9f, 1.f);

    /// hidden draw color in the selected camera, the normal color seen through the object in front of it: its alpha blends it with the object
    inline static const Math::Vector4 sDrawHiddenColor = Math::Vector4(0.9f, 0.9f, 0.9f, 0.1f);

    /// size of the icon of a camera, in font sizes
    inline static constexpr float sCameraIconSize = 2.f;

    /// color of the icon of a camera
    inline static constexpr ImU32 sCameraIconColor = IM_COL32(235, 235, 235, 255);

    /// color of the icon of the selected camera
    inline static constexpr ImU32 sCameraIconSelectedColor = IM_COL32(255, 190, 60, 255);

    /// color of the shadow under the icon of a camera
    inline static constexpr ImU32 sCameraIconShadowColor = IM_COL32(0, 0, 0, 160);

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

    /// selected entity, the gizmo is drawn at it and the frustum of its camera
    EntityWeakPtr mSelectedEntity;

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
