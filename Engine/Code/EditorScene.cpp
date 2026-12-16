//==============================================================================================================================================================================
/// \file
/// \brief     Editor Scene
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorScene.h"
#include "lEditorCamera.h"
#include "lEditorSelection.h"
#include "lEditorTools.h"
#include "lEditorGizmo.h"
#include "lEditorViewGizmo.h"
#include "lEditorContent.h"
#include "lEditorCreate.h"
#include "lCameraProjection.h"
#include "lImGuiLib.h"
#include "lEngine.h"
#include "lDrawLines.h"
#include "lDrawSprites.h"
#include "lCamera.h"
#include "lAmbientVolume.h"
#include "lCollider.h"
#include "lLight.h"
#include "lGeometry.h"
#include "lRenderer.h"
#include "lInput.h"
#include "lMesh.h"
#include "lEntity.h"
#include "lTransform.h"
#include "lSceneManager.h"

/// \cond
#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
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
    explicit Impl(const EditorSelectionPtr &selection, const EditorToolsPtr &tools, int index) :
        mName((index == 0) ? std::string("Scene") : std::format("Scene {}", index + 1)), mSelection(selection), mTools(tools),
        mGizmo(EditorGizmo::MakePtr()), mViewGizmo(EditorViewGizmo::MakePtr()), mWindowOpen(true)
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
            StopMouse();
            return;
        }

        if (!ImGui::Begin(mName.c_str(), &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
        {
            // a panel that is not seen, a tab behind another one, is not drawn
            StopMouse();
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
            if (const qword handle = engine->GetRenderViewHandle(mViewId))
            {
                ImGui::Image(handle, viewportPanelSize);
            }
            else
            {
                ImGui::Dummy(viewportPanelSize);
            }
            const bool viewHovered = ImGui::IsItemHovered();
            const ImVec2 viewOrigin = ImGui::GetItemRectMin();
            const float aspect = viewportPanelSize.x / viewportPanelSize.y;

            // the view gizmo takes the mouse first, the rest of the view does not see the mouse while it is over the gizmo
            Math::Matrix44 cameraWorld;
            mCamera.GetWorldMatrix(cameraWorld);
            const EditorViewGizmo::Click click = mViewGizmo->Pick(ImGuiLib::ToVector2(viewOrigin), ImGuiLib::ToVector2(viewportPanelSize), cameraWorld, IsOrthographic(),
                viewHovered && !mFlying && !mPanning && !mGizmo->IsDragging());
            RunViewClick(click);
            const bool hovered = viewHovered && !mViewGizmo->IsHovered();
            RunCamera(hovered);
            RunPan(hovered, viewOrigin, viewportPanelSize);
            RunWheel(hovered, viewOrigin, viewportPanelSize);
            RunFrame(hovered, aspect);
            mCamera.Post(*engine, mViewId);

            // the grid, the shapes and the icons are drawn in the view with the scene, so the part an object is in front of is seen through the object,
            // the gizmo is drawn over the view with the panel; a click that grabs no handle of the gizmo selects what is under the mouse
            RunSelectedCamera(*engine, aspect);
            CameraProjection projection;
            if (mCamera.GetProjection(ImGuiLib::ToVector2(viewOrigin), ImGuiLib::ToVector2(viewportPanelSize), projection))
            {
                RunGrid(*engine, projection);
                RunSelectedLight(*engine, projection);
                RunSelectedShapes(*engine);
                RunIcons(*engine);
                mGizmo->Run(projection, mSelectedEntity.lock(), *mTools, hovered && !mFlying && !mPanning);
                RunPick(projection, hovered);
                RunDrop(projection, viewOrigin, viewportPanelSize);
            }
            else
            {
                mGizmo->Stop();
            }

            // the view gizmo is drawn over everything, for the camera as it is after this frame moved it
            mCamera.GetWorldMatrix(cameraWorld);
            mViewGizmo->Draw(cameraWorld, IsOrthographic());
        }
        else
        {
            StopMouse();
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

    /// whether the mouse flies or pans the camera of the panel, or drags its gizmo
    bool IsMouseActive() const
    {
        return mFlying || mPanning || mGizmo->IsDragging();
    }

    /// how the panel looks at the scene
    [[nodiscard]] ViewMode GetViewMode() const
    {
        return mViewMode;
    }

    /// whether the panel looks at the scene orthographically, along an axis
    [[nodiscard]] bool IsOrthographic() const
    {
        return mViewMode != ViewMode::Perspective;
    }

    /// set how the panel looks at the scene: the point at the center of the view, the pivot, stays there and keeps its size on the screen; from perspective the
    /// pivot is at the depth of the selected entity when it is in front of the camera, else at the pan depth; an orthographic camera is far back from the pivot,
    /// so what was behind the camera in perspective is seen too
    void SetViewMode(ViewMode mode)
    {
        if (mode == mViewMode)
        {
            return;
        }
        const float tanHalfFieldOfView = std::tan(Math::ToRadians(mCamera.GetFieldOfView()) * 0.5f);
        const Math::Vector3 forward = CameraForward();
        Math::Vector3 pivot;
        float size = 0.f;
        if (IsOrthographic())
        {
            pivot = mCamera.GetPosition() + forward * sOrthoDistance;
            size = mCamera.GetOrthographicSize();
        }
        else
        {
            const float depth = PivotDepth();
            pivot = mCamera.GetPosition() + forward * depth;
            size = depth * tanHalfFieldOfView;
        }

        // back in perspective the direction is kept, the pitch short of straight up and down again
        float yaw = 0.f;
        float pitch = 0.f;
        if (mode == ViewMode::Perspective)
        {
            mCamera.GetDirection(yaw, pitch);
            mCamera.SetDirection(yaw, pitch);
            mCamera.SetOrthographic(false);
            mCamera.SetPosition(pivot - CameraForward() * (size / tanHalfFieldOfView));
        }
        else
        {
            ViewDirection(mode, yaw, pitch);
            mCamera.SetAxisDirection(yaw, pitch);
            mCamera.SetOrthographic(true);
            mCamera.SetOrthographicSize(std::clamp(size, sOrthoMinSize, sOrthoMaxSize));
            mCamera.SetPosition(pivot - CameraForward() * sOrthoDistance);
        }
        mViewMode = mode;
        mFlying = false;
        mPanning = false;
        mGizmo->Stop();
    }

    /// read the view of the panel from the editor settings, set as it was saved: an orthographic mode takes its direction from the mode, perspective the saved
    /// yaw and pitch; a missing or invalid view keeps the one the panel has
    void Load(const Serialized::Type &view)
    {
        if (!view.is_object() || !view.contains(sViewModeKey) || !view[sViewModeKey].is_string() || !view.contains(sPositionKey))
        {
            return;
        }
        const std::string modeName = view[sViewModeKey].get<std::string>();
        const auto found = std::find(std::begin(sViewModeNames), std::end(sViewModeNames), modeName);
        const Serialized::Type &position = view[sPositionKey];
        if ((found == std::end(sViewModeNames)) || !position.is_array() || (position.size() != 3))
        {
            return;
        }
        float coordinates[3] = {};
        for (size_t axis = 0; axis < 3; axis++)
        {
            if (!position[axis].is_number() || !std::isfinite(position[axis].get<float>()))
            {
                return;
            }
            coordinates[axis] = position[axis].get<float>();
        }
        const auto readFloat = [&view](const char *key, float value)
        {
            return (view.contains(key) && view[key].is_number() && std::isfinite(view[key].get<float>())) ? view[key].get<float>() : value;
        };

        const ViewMode mode = static_cast<ViewMode>(found - std::begin(sViewModeNames));
        float yaw = 0.f;
        float pitch = 0.f;
        mCamera.GetDirection(yaw, pitch);
        if (mode == ViewMode::Perspective)
        {
            mCamera.SetDirection(readFloat(sYawKey, yaw), readFloat(sPitchKey, pitch));
            mCamera.SetOrthographic(false);
        }
        else
        {
            ViewDirection(mode, yaw, pitch);
            mCamera.SetAxisDirection(yaw, pitch);
            mCamera.SetOrthographic(true);
        }
        mCamera.SetOrthographicSize(std::clamp(readFloat(sOrthographicSizeKey, mCamera.GetOrthographicSize()), sOrthoMinSize, sOrthoMaxSize));
        mCamera.SetPosition(Math::Vector3(coordinates[0], coordinates[1], coordinates[2]));
        mViewMode = mode;
        StopMouse();
    }

    /// write the view of the panel to the editor settings, its mode by name, the position and direction of its camera and its orthographic size
    void Save(Serialized::Type &view) const
    {
        const Math::Vector3 &position = mCamera.GetPosition();
        float yaw = 0.f;
        float pitch = 0.f;
        mCamera.GetDirection(yaw, pitch);
        view = Serialized::Type::object();
        view[sViewModeKey] = sViewModeNames[static_cast<size_t>(mViewMode)];
        view[sPositionKey] = Serialized::Type::array({ position.x, position.y, position.z });
        view[sYawKey] = yaw;
        view[sPitchKey] = pitch;
        view[sOrthographicSizeKey] = mCamera.GetOrthographicSize();
    }

private:
    /// names of the view modes in the settings, in the order of ViewMode
    inline static constexpr const char *sViewModeNames[] = { "Perspective", "PositiveX", "NegativeX", "PositiveY", "NegativeY", "PositiveZ", "NegativeZ" };

    /// key of the view mode of a view in the settings
    inline static const char *sViewModeKey = "ViewMode";

    /// key of the position of the camera of a view in the settings
    inline static const char *sPositionKey = "Position";

    /// key of the yaw of the camera of a view in the settings, in degrees
    inline static const char *sYawKey = "Yaw";

    /// key of the pitch of the camera of a view in the settings, in degrees
    inline static const char *sPitchKey = "Pitch";

    /// key of the orthographic size of a view in the settings, half the height of the view in the world
    inline static const char *sOrthographicSizeKey = "OrthographicSize";

    /// stop what the mouse does in the view: fly, pan and drag the gizmos
    void StopMouse()
    {
        mFlying = false;
        mPanning = false;
        mGizmo->Stop();
        mViewGizmo->Stop();
    }

    /// direction of the camera along an axis of the world, in degrees, for an orthographic view mode
    static void ViewDirection(ViewMode mode, float &yaw, float &pitch)
    {
        yaw = 0.f;
        pitch = 0.f;
        switch (mode)
        {
        case ViewMode::PositiveX:
            yaw = -90.f;
            break;
        case ViewMode::NegativeX:
            yaw = 90.f;
            break;
        case ViewMode::PositiveY:
            pitch = 90.f;
            break;
        case ViewMode::NegativeY:
            pitch = -90.f;
            break;
        case ViewMode::PositiveZ:
            yaw = 180.f;
            break;
        default:
            break;
        }
    }

    /// axis of the world an orthographic view mode looks along, x, y or z, and y for perspective, whose ground is the plane y = 0
    static int ViewAxis(ViewMode mode)
    {
        switch (mode)
        {
        case ViewMode::PositiveX:
        case ViewMode::NegativeX:
            return 0;
        case ViewMode::PositiveZ:
        case ViewMode::NegativeZ:
            return 2;
        default:
            return 1;
        }
    }

    /// a component of a vector
    static float Component(const Math::Vector3 &vector, int index)
    {
        return (index == 0) ? vector.x : ((index == 1) ? vector.y : vector.z);
    }

    /// direction the camera looks, of unit length
    Math::Vector3 CameraForward() const
    {
        Math::Matrix44 world;
        mCamera.GetWorldMatrix(world);
        Math::Vector3 forward = world.Row3(2);
        forward.Normalize();
        return forward;
    }

    /// depth of the point a perspective camera turns around and zooms toward: the selected entity when it is in front of the camera, else the pan depth
    float PivotDepth() const
    {
        const EntityPtr entity = mSelectedEntity.lock();
        if (const TransformPtr transform = entity ? entity->Transform().lock() : nullptr)
        {
            const float depth = (transform->GetWorldPosition() - mCamera.GetPosition()).Dot(CameraForward());
            if (depth > mCamera.GetNearPlane())
            {
                return depth;
            }
        }
        return sPanDepth;
    }

    /// do what a click on the view gizmo asks: an arrow or the label of a negative axis looks from its tip, the button switches to orthographic along the axis nearest to the direction of the
    /// view, from the side the camera is on, or back to perspective
    void RunViewClick(EditorViewGizmo::Click click)
    {
        switch (click)
        {
        case EditorViewGizmo::Click::AxisX:
            SetViewMode(ViewMode::PositiveX);
            break;
        case EditorViewGizmo::Click::AxisY:
            SetViewMode(ViewMode::PositiveY);
            break;
        case EditorViewGizmo::Click::AxisZ:
            SetViewMode(ViewMode::PositiveZ);
            break;
        case EditorViewGizmo::Click::AxisNegativeX:
            SetViewMode(ViewMode::NegativeX);
            break;
        case EditorViewGizmo::Click::AxisNegativeY:
            SetViewMode(ViewMode::NegativeY);
            break;
        case EditorViewGizmo::Click::AxisNegativeZ:
            SetViewMode(ViewMode::NegativeZ);
            break;
        case EditorViewGizmo::Click::Toggle:
            if (IsOrthographic())
            {
                SetViewMode(ViewMode::Perspective);
            }
            else
            {
                const Math::Vector3 forward = CameraForward();
                int axis = 0;
                for (int i = 1; i < 3; i++)
                {
                    if (std::abs(Component(forward, i)) > std::abs(Component(forward, axis)))
                    {
                        axis = i;
                    }
                }
                // looking toward +X is looking from -X
                const bool positive = Component(forward, axis) < 0.f;
                static constexpr ViewMode cModes[3][2] = { { ViewMode::NegativeX, ViewMode::PositiveX }, { ViewMode::NegativeY, ViewMode::PositiveY },
                    { ViewMode::NegativeZ, ViewMode::PositiveZ } };
                SetViewMode(cModes[axis][positive ? 1 : 0]);
            }
            break;
        default:
            break;
        }
    }

    /// the mouse wheel over the view, in notches: in orthographic it zooms, the point under the mouse stays there, in perspective it moves the camera along
    /// its view, a tenth of the depth of the pivot for each notch, Shift faster
    void RunWheel(bool hovered, const ImVec2 &viewOrigin, const ImVec2 &viewSize)
    {
        const ImGuiIO &io = ImGui::GetIO();
        if (!hovered || mPanning || mGizmo->IsDragging() || (io.MouseWheel == 0.f))
        {
            return;
        }
        if (!IsOrthographic())
        {
            mCamera.Move(Math::Vector3(0.f, 0.f, io.MouseWheel * PivotDepth() * sWheelStep * (io.KeyShift ? sFastFactor : 1.f)));
            return;
        }
        const float size = mCamera.GetOrthographicSize();
        const float newSize = std::clamp(size * std::pow(sWheelZoom, io.MouseWheel), sOrthoMinSize, sOrthoMaxSize);
        ZoomOrthographic(newSize, ImGuiLib::ToVector2(io.MousePos), viewOrigin, viewSize);
    }

    /// change the size of the orthographic view, a point of the screen stays on the same point of the world
    void ZoomOrthographic(float newSize, const Math::Vector2 &screen, const ImVec2 &viewOrigin, const ImVec2 &viewSize)
    {
        // a pixel is twice the size over the height of the view, the camera moves in its plane by what the point under the mouse would move
        const float oldSize = mCamera.GetOrthographicSize();
        const float dx = screen.x - viewOrigin.x - viewSize.x * 0.5f;
        const float dy = viewOrigin.y + viewSize.y * 0.5f - screen.y;
        const float change = 2.f * (oldSize - newSize) / viewSize.y;
        mCamera.SetOrthographicSize(newSize);
        mCamera.Move(Math::Vector3(dx * change, dy * change, 0.f));
    }

    /// pan the camera of the panel: while the middle mouse button, or the left one with the Hand tool, pressed on the view, is held, the camera
    /// moves in its plane so the point under the mouse follows it, a point at the depth of the selected entity, or at a fixed depth when there is
    /// none in front of the camera
    void RunPan(bool hovered, const ImVec2 &viewOrigin, const ImVec2 &viewSize)
    {
        const ImGuiID panId = ImGui::GetID("##Pan");
        const bool handTool = mTools->GetTool() == EditorTools::Tool::Hand;
        if (!mPanning && hovered && !mFlying && !mGizmo->IsDragging())
        {
            const bool middle = ImGui::IsMouseClicked(ImGuiMouseButton_Middle);
            if (middle || (handTool && ImGui::IsMouseClicked(ImGuiMouseButton_Left)))
            {
                CameraProjection projection;
                if (!mCamera.GetProjection(ImGuiLib::ToVector2(viewOrigin), ImGuiLib::ToVector2(viewSize), projection))
                {
                    return;
                }
                mPanButton = middle ? ImGuiMouseButton_Middle : ImGuiMouseButton_Left;
                mPanning = true;
                mPanScale = projection.UnitsPerPixel(sPanDepth);
                const EntityPtr entity = mSelectedEntity.lock();
                if (const TransformPtr transform = entity ? entity->Transform().lock() : nullptr)
                {
                    Math::Matrix44 world;
                    transform->GetWorldMatrix(world);
                    const float depth = projection.WorldToCamera(world.Row3(3)).z;
                    if (depth > projection.GetNearPlane())
                    {
                        mPanScale = projection.UnitsPerPixel(depth);
                    }
                }
                ImGui::SetWindowFocus();
                ImGui::SetActiveID(panId, ImGui::GetCurrentWindow());
            }
        }
        if (!mPanning)
        {
            return;
        }
        if (!ImGui::IsMouseDown(mPanButton))
        {
            mPanning = false;
            return;
        }
        ImGui::KeepAliveID(panId);
        const ImGuiIO &io = ImGui::GetIO();
        mCamera.Move(Math::Vector3(-io.MouseDelta.x * mPanScale, io.MouseDelta.y * mPanScale, 0.f));
    }

    /// move the camera of the panel: while the right mouse button, pressed on the view, is held, the mouse turns the camera,
    /// W, A, S and D move it forward, left, back and right, E and Q up and down, and Shift makes it faster; in orthographic the direction is
    /// locked, the mouse does not turn it, A, D, W and S move it by the size of the view, left, right, up and down on the screen, and E and Q zoom in and out
    void RunCamera(bool hovered)
    {
        // while the camera flies the view is the active item of ImGui, so no other panel or item is hovered: the release of the button
        // over another panel opens no context menu there
        const ImGuiID flyId = ImGui::GetID("##Fly");
        if (hovered && !mPanning && !mGizmo->IsDragging() && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            // the keys go to the camera, not to a field that was being edited
            mFlying = true;
            ImGui::SetWindowFocus();
            ImGui::SetActiveID(flyId, ImGui::GetCurrentWindow());
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
        {
            // the active item is left to end at the start of the next frame, once every panel has seen the release
            mFlying = false;
        }
        if (!mFlying)
        {
            return;
        }
        ImGui::KeepAliveID(flyId);

        const ImGuiIO &io = ImGui::GetIO();
        const float fast = io.KeyShift ? sFastFactor : 1.f;
        const auto axis = [](ImGuiKey positive, ImGuiKey negative)
        {
            return (ImGui::IsKeyDown(positive) ? 1.f : 0.f) - (ImGui::IsKeyDown(negative) ? 1.f : 0.f);
        };
        if (IsOrthographic())
        {
            // the size of the view a second, the zoom of E and Q about the center of the view
            const float size = mCamera.GetOrthographicSize();
            const float distance = size * io.DeltaTime * fast;
            mCamera.Move(Math::Vector3(axis(ImGuiKey_D, ImGuiKey_A) * distance, axis(ImGuiKey_W, ImGuiKey_S) * distance, 0.f));
            const float zoom = std::exp(-axis(ImGuiKey_E, ImGuiKey_Q) * sZoomSpeed * io.DeltaTime * fast);
            mCamera.SetOrthographicSize(std::clamp(size * zoom, sOrthoMinSize, sOrthoMaxSize));
            return;
        }
        mCamera.Turn(io.MouseDelta.x * sTurnSpeed, io.MouseDelta.y * sTurnSpeed);

        const float distance = sMoveSpeed * io.DeltaTime * fast;
        mCamera.Move(Math::Vector3(axis(ImGuiKey_D, ImGuiKey_A) * distance, axis(ImGuiKey_E, ImGuiKey_Q) * distance, axis(ImGuiKey_W, ImGuiKey_S) * distance));
    }

    /// an entity under the mouse, and its distance along the ray of the mouse
    struct Hit
    {
        /// entity
        EntityPtr mEntity;

        /// distance along the ray
        float mDistance = 0.f;

        /// normal of the triangle hit in the world, toward the origin of the ray, (0, 1, 0) when it has no area
        Math::Vector3 mNormal = Math::Vector3(0.f, 1.f, 0.f);
    };

    /// find the nearest entity whose mesh the ray meets, the meshes drawn by a renderer: the ray is taken into the space of each mesh, tested against
    /// the box of its vertices, then against its triangles, from either side; nothing when it meets none
    static std::optional<Hit> PickMesh(const Math::Ray &ray)
    {
        std::optional<Hit> nearest;
        for (const ComponentWeakPtr &component : SceneManager::GetComponents(Renderer::Type()))
        {
            const ComponentPtr renderer = component.lock();
            const EntityPtr entity = renderer ? renderer->Entity().lock() : nullptr;
            const GeometryPtr geometry = entity ? entity->GetComponent<Geometry>().lock() : nullptr;
            const MeshPtr mesh = geometry ? geometry->GetMesh() : nullptr;
            const TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
            if (!mesh || !transform)
            {
                continue;
            }

            // a point of the ray in the space of the mesh is at the same distance along the ray taken there, the direction is scaled with the space
            Math::Matrix44 world;
            transform->GetWorldMatrix(world);
            Math::Matrix33 toMesh;
            if (!Math::Matrix33(world.Row3(0), world.Row3(1), world.Row3(2)).Inverse(toMesh))
            {
                continue;
            }
            const Math::Ray meshRay((ray.mOrigin - world.Row3(3)) * toMesh, ray.mDirection * toMesh);
            float distance = 0.f;
            if (!meshRay.IntersectBounds(mesh->GetBounds(), distance) || (nearest && (distance >= nearest->mDistance)))
            {
                continue;
            }
            const Mesh::Data &data = mesh->GetMeshData();
            for (size_t index = 0; index + 2 < data.mIndices.size(); index += 3)
            {
                const uint32_t a = data.mIndices[index];
                const uint32_t b = data.mIndices[index + 1];
                const uint32_t c = data.mIndices[index + 2];
                if ((a >= data.VertexCount()) || (b >= data.VertexCount()) || (c >= data.VertexCount()))
                {
                    continue;
                }
                if (meshRay.IntersectTriangle(data.mPositions[a], data.mPositions[b], data.mPositions[c], distance) &&
                    (!nearest || (distance < nearest->mDistance)))
                {
                    // the normal of the triangle in the world, its corners taken there, turned toward the ray since a triangle is hit from either side
                    const auto toWorld = [&world](const Math::Vector3 &p) { return world.Row3(3) + world.Row3(0) * p.x + world.Row3(1) * p.y + world.Row3(2) * p.z; };
                    const Math::Vector3 corner = toWorld(data.mPositions[a]);
                    Math::Vector3 normal = (toWorld(data.mPositions[b]) - corner).Cross(toWorld(data.mPositions[c]) - corner);
                    if (!normal.Normalize())
                    {
                        normal = Math::Vector3(0.f, 1.f, 0.f);
                    }
                    else if (normal.Dot(ray.mDirection) > 0.f)
                    {
                        normal = normal * -1.f;
                    }
                    nearest = Hit { entity, distance, normal };
                }
            }
        }
        return nearest;
    }

    /// find the entity whose icon, the one of a camera or a light, is under a point of the screen, the nearest to the camera when icons overlap
    static EntityPtr PickIcon(const CameraProjection &projection, const Math::Vector2 &point)
    {
        const float radius = sIconSize * ImGui::GetFontSize() * 0.5f;
        EntityPtr picked;
        float pickedDepth = 0.f;
        const auto test = [&](const ComponentPtr &component, const Math::Matrix44 &world)
        {
            Math::Vector2 screen;
            const Math::Vector3 position = world.Row3(3);
            if (!projection.WorldToScreen(position, screen) || ((screen - point).Length() > radius))
            {
                return;
            }
            const float depth = projection.WorldToCamera(position).z;
            if (!picked || (depth < pickedDepth))
            {
                picked = component->Entity().lock();
                pickedDepth = depth;
            }
        };
        for (const ComponentWeakPtr &component : SceneManager::GetComponents(Camera::Type()))
        {
            if (auto camera = std::static_pointer_cast<Camera>(component.lock()))
            {
                Math::Matrix44 world;
                camera->GetWorldMatrix(world);
                test(camera, world);
            }
        }
        for (const ComponentWeakPtr &component : SceneManager::GetComponents(Light::Type()))
        {
            if (auto light = std::static_pointer_cast<Light>(component.lock()))
            {
                Math::Matrix44 world;
                light->GetWorldMatrix(world);
                test(light, world);
            }
        }
        return picked;
    }

    /// select what is under the mouse when the left button is pressed on the view and grabs no handle of the gizmo: the icon of a camera or a light first, then
    /// the nearest mesh; a press on nothing clears the selection; the Hand tool pans with the left button and selects nothing
    void RunPick(const CameraProjection &projection, bool hovered)
    {
        if (!hovered || mFlying || mPanning || mGizmo->IsDragging() || (mTools->GetTool() == EditorTools::Tool::Hand) ||
            !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            return;
        }
        ImGui::SetWindowFocus();
        const Math::Vector2 mouse = ImGuiLib::ToVector2(ImGui::GetIO().MousePos);
        EntityPtr picked = PickIcon(projection, mouse);
        if (!picked)
        {
            if (std::optional<Hit> hit = PickMesh(projection.ScreenRay(mouse)))
            {
                picked = hit->mEntity;
            }
        }
        if (picked)
        {
            mSelection->Select(picked);
        }
        else
        {
            mSelection->Clear();
        }
    }

    /// the rotation of a dropped object: its up the normal of the surface, its side the line where the surface meets the plane through the ray and the right of
    /// the camera (the plane the row of the screen under the mouse sees), turned toward the right of the camera, so the side looks level on the screen at the
    /// point on any surface, and its front the cross of the side and the up, along the surface away from the camera; a drop on the ground seen along +Z is not
    /// turned; a surface seen edge on takes the right of the camera laid on it
    static Math::Quaternion DropRotation(const Math::Vector3 &up, const Math::Vector3 &toPoint, const Math::Vector3 &cameraRight)
    {
        const Math::Vector3 rowNormal = toPoint.Cross(cameraRight);
        Math::Vector3 side = up.Cross(rowNormal);
        if (!side.Normalize())
        {
            side = cameraRight - up * cameraRight.Dot(up);
            if (!side.Normalize())
            {
                return Math::Quaternion::cIdentity;
            }
        }
        if (side.Dot(cameraRight) < 0.f)
        {
            side = side * -1.f;
        }
        Math::Vector3 front = side.Cross(up);
        if (!front.Normalize())
        {
            return Math::Quaternion::cIdentity;
        }
        return Math::Quaternion::FromRotationMatrix(Math::Matrix44(side, up, front));
    }

    /// place a mesh or a package dragged from the Content panel and dropped on the view, where the ray of the mouse meets the first mesh, else the ground (the
    /// plane y = 0) when it is near enough, else at a distance in front of the camera, standing on the surface (on the normal of the mesh hit, upright elsewhere)
    /// and turned to the view, its side level on the screen (DropRotation); the new entity is a root and it is selected
    void RunDrop(const CameraProjection &projection, const ImVec2 &viewOrigin, const ImVec2 &viewSize)
    {
        const ImGuiPayload *dragged = ImGui::GetDragDropPayload();
        if (!dragged || !dragged->IsDataType(EditorContent::AssetPayload()) || !dragged->Data || !EditorCreate::CanPlace(static_cast<const char *>(dragged->Data)))
        {
            return;
        }
        if (!ImGui::BeginDragDropTargetCustom(ImRect(viewOrigin, ImVec2(viewOrigin.x + viewSize.x, viewOrigin.y + viewSize.y)), ImGui::GetID("##Drop")))
        {
            return;
        }
        const ImGuiPayload *payload = ImGui::AcceptDragDropPayload(EditorContent::AssetPayload());
        ScenePtr scene = SceneManager::CurrentScene();
        if (payload && scene)
        {
            const Math::Ray ray = projection.ScreenRay(ImGuiLib::ToVector2(ImGui::GetIO().MousePos));
            // an orthographic ray starts far behind the pivot, its distances are not those of the eye: the point in front is on the plane of the pivot,
            // and the ground is taken at any distance
            Math::Vector3 position = ray.GetPoint(IsOrthographic() ? sOrthoDistance : sDropDistance);
            Math::Vector3 up(0.f, 1.f, 0.f);
            float distance = 0.f;
            if (std::optional<Hit> hit = PickMesh(ray))
            {
                position = ray.GetPoint(hit->mDistance);
                up = hit->mNormal;
            }
            else if (ray.IntersectPlane(Math::Vector3(), Math::Vector3(0.f, 1.f, 0.f), distance) && (IsOrthographic() || (distance < sDropMaxDistance)))
            {
                position = ray.GetPoint(distance);
            }
            Math::Matrix44 cameraWorld;
            mCamera.GetWorldMatrix(cameraWorld);
            const std::optional<Math::Quaternion> rotation = DropRotation(up, ray.mDirection, cameraWorld.Row3(0));
            if (EntityPtr entity = EditorCreate::CreateFromAsset(*scene, static_cast<const char *>(payload->Data), {}, position, rotation))
            {
                mSelection->Select(entity);
                ImGui::SetWindowFocus();
            }
        }
        ImGui::EndDragDropTarget();
    }

    /// add the box of the meshes of an entity and its children to a box in the world, the corners of the box of each mesh moved into the world
    static void AddWorldBounds(const EntityPtr &entity, Math::Bounds &bounds)
    {
        const GeometryPtr geometry = entity->GetComponent<Geometry>().lock();
        const MeshPtr mesh = geometry ? geometry->GetMesh() : nullptr;
        const TransformPtr transform = entity->Transform().lock();
        if (mesh && transform && !mesh->GetBounds().IsEmpty())
        {
            Math::Matrix44 world;
            transform->GetWorldMatrix(world);
            const Math::Bounds &local = mesh->GetBounds();
            for (size_t corner = 0; corner < 8; corner++)
            {
                const float x = (corner & 1) ? local.mMax.x : local.mMin.x;
                const float y = (corner & 2) ? local.mMax.y : local.mMin.y;
                const float z = (corner & 4) ? local.mMax.z : local.mMin.z;
                bounds.Add(world.Row3(0) * x + world.Row3(1) * y + world.Row3(2) * z + world.Row3(3));
            }
        }
        for (const EntityWeakPtr &child : entity->GetChildren())
        {
            if (EntityPtr childPtr = child.lock())
            {
                AddWorldBounds(childPtr, bounds);
            }
        }
    }

    /// F moves the camera of the panel, without turning it, so the selected entity, with its children, fills the view; the panel is hovered or focused, and the game has no input
    void RunFrame(bool hovered, float aspect)
    {
        const ImGuiIO &io = ImGui::GetIO();
        if (Input::HasInput() || !(hovered || ImGui::IsWindowFocused()) || mFlying || mPanning || mGizmo->IsDragging() || io.WantTextInput || (io.KeyMods != ImGuiMod_None) ||
            !ImGui::IsKeyPressed(ImGuiKey_F, false))
        {
            return;
        }
        const EntityPtr entity = mSelectedEntity.lock();
        const TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        if (!transform)
        {
            return;
        }

        // an entity without a mesh is framed as a ball of the size of the frame radius around its position
        Math::Bounds bounds;
        AddWorldBounds(entity, bounds);
        const Math::Vector3 center = bounds.IsEmpty() ? transform->GetWorldPosition() : bounds.Center();
        const float radius = bounds.IsEmpty() ? sFrameRadius : (std::max)(bounds.Size().Length() * 0.5f, sFrameMinRadius);

        // the ball fits in the field of view, the narrower one of the panel is the vertical one or the horizontal one
        Math::Matrix44 world;
        mCamera.GetWorldMatrix(world);
        Math::Vector3 forward = world.Row3(2);
        if (!forward.Normalize())
        {
            return;
        }
        if (IsOrthographic())
        {
            // the view is as high as the ball, or as wide when the panel is narrower than it is high
            mCamera.SetOrthographicSize(std::clamp(radius * sFrameOrthoMargin * (std::max)(1.f, 1.f / aspect), sOrthoMinSize, sOrthoMaxSize));
            mCamera.SetPosition(center - forward * sOrthoDistance);
            return;
        }
        const float halfFieldOfView = Math::ToRadians(mCamera.GetFieldOfView()) * 0.5f;
        mCamera.SetPosition(center - forward * (radius / std::sin(halfFieldOfView)));
    }

    /// draw the grid in the view with the scene, hidden by what is in front of it: on the ground, the plane y = 0, in perspective, and on the plane through the origin
    /// that faces the view in orthographic; cells of the move step, ten times larger as the camera rises, or the orthographic view grows, so they stay a few pixels
    /// wide, each tenth line brighter, around the point under the camera
    void RunGrid(Engine &engine, const CameraProjection &projection)
    {
        if (!mTools->IsGridVisible())
        {
            return;
        }
        const Math::Vector3 &eye = projection.GetPosition();
        const int normal = ViewAxis(mViewMode);
        const float reach = IsOrthographic() ? mCamera.GetOrthographicSize() : std::abs(eye.y);
        const float reachCells = IsOrthographic() ? sGridOrthoCells : sGridHeightCells;
        float step = (std::max)(mTools->GetMoveStep(), EditorTools::cMinStep);
        while (reach > step * reachCells)
        {
            step *= 10.f;
        }

        // the two axes of the plane, a point of the plane from its coordinates along them
        const int axisA = (normal + 1) % 3;
        const int axisB = (normal + 2) % 3;
        const auto point = [&](float a, float b)
        {
            float coordinates[3] = { 0.f, 0.f, 0.f };
            coordinates[axisA] = a;
            coordinates[axisB] = b;
            return Math::Vector3(coordinates[0], coordinates[1], coordinates[2]);
        };

        // the lines are counted from the origin so they stay in place as the camera moves, the center snaps to a whole line
        const float centerA = std::round(Component(eye, axisA) / step);
        const float centerB = std::round(Component(eye, axisB) / step);
        const float extent = static_cast<float>(sGridLines) * step;
        std::vector<Math::Vector3> minor;
        std::vector<Math::Vector3> major;
        minor.reserve((2 * sGridLines + 1) * 4);
        major.reserve((2 * sGridLines + 1) * 4 / 10 + 8);
        for (int line = -sGridLines; line <= sGridLines; line++)
        {
            const float indexA = centerA + static_cast<float>(line);
            const float indexB = centerB + static_cast<float>(line);
            const float a = indexA * step;
            const float b = indexB * step;
            std::vector<Math::Vector3> &linesA = (std::fmod(std::abs(indexA), 10.f) == 0.f) ? major : minor;
            linesA.push_back(point(a, centerB * step - extent));
            linesA.push_back(point(a, centerB * step + extent));
            std::vector<Math::Vector3> &linesB = (std::fmod(std::abs(indexB), 10.f) == 0.f) ? major : minor;
            linesB.push_back(point(centerA * step - extent, b));
            linesB.push_back(point(centerA * step + extent, b));
        }
        engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(minor), DrawMode::Normal, sGridColor, sGridColor));
        engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(major), DrawMode::Normal, sGridMajorColor, sGridMajorColor));
    }

    /// called when the selection changes, keeps the entity the gizmo, the frustum and the light shape are drawn for, a drag of the gizmo ends
    void OnSelection(const EntityWeakPtr &entity)
    {
        mSelectedEntity = entity;
        mGizmo->Stop();
    }

    /// draw the frustum of the camera of the selected entity, the volume it sees: the small rectangle of its near plane, the large one of its far plane and the four edges
    /// between them, drawn in the view of the panel with the scene, dimmer where an object is in front of it, nothing is drawn when the selection is no entity with a camera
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
        const Math::Vector3 right = world.Row3(0);
        const Math::Vector3 up = world.Row3(1);
        const Math::Vector3 forward = world.Row3(2);
        const Math::Vector3 eye = world.Row3(3);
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
                corners[plane][corner] = eye + right * x + up * y + forward * distances[plane];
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
        engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(points), DrawMode::All, sDrawColor, sDrawHiddenColor));
    }

    /// add the lines of a circle to a line list, around a center in the plane of two unit axes
    static void AddCircle(std::vector<Math::Vector3> &points, const Math::Vector3 &center, const Math::Vector3 &axisU, const Math::Vector3 &axisV, float radius)
    {
        for (size_t segment = 0; segment < sCircleSegments; segment++)
        {
            const float angle0 = 2.f * Math::PI * static_cast<float>(segment) / static_cast<float>(sCircleSegments);
            const float angle1 = 2.f * Math::PI * static_cast<float>(segment + 1) / static_cast<float>(sCircleSegments);
            points.push_back(center + (axisU * std::cos(angle0) + axisV * std::sin(angle0)) * radius);
            points.push_back(center + (axisU * std::cos(angle1) + axisV * std::sin(angle1)) * radius);
        }
    }

    /// add the points of the lines of an arc, from an angle to another in radians, about a center in the plane of two axes of unit length
    static void AddArc(std::vector<Math::Vector3> &points, const Math::Vector3 &center, const Math::Vector3 &axisU, const Math::Vector3 &axisV, float radius,
        float angleStart, float angleEnd)
    {
        const size_t segments = sCircleSegments / 2;
        for (size_t segment = 0; segment < segments; segment++)
        {
            const float angle0 = angleStart + (angleEnd - angleStart) * static_cast<float>(segment) / static_cast<float>(segments);
            const float angle1 = angleStart + (angleEnd - angleStart) * static_cast<float>(segment + 1) / static_cast<float>(segments);
            points.push_back(center + (axisU * std::cos(angle0) + axisV * std::sin(angle0)) * radius);
            points.push_back(center + (axisU * std::cos(angle1) + axisV * std::sin(angle1)) * radius);
        }
    }

    /// add the points of the lines of a shape placed in the world, grown by a distance: the twelve edges of a box, three circles of a sphere, the circles,
    /// sides and caps of a capsule; everywhere has no lines
    static void AddShapeLines(std::vector<Math::Vector3> &points, const PlacedShape &shape, float grow)
    {
        const Math::Vector3 &right = shape.mAxes[0];
        const Math::Vector3 &up = shape.mAxes[1];
        const Math::Vector3 &forward = shape.mAxes[2];
        const Math::Vector3 &center = shape.mCenter;
        switch (shape.mKind)
        {
        case Shape::Kind::Box:
        {
            // the twelve edges, each from a corner along one axis
            const Math::Vector3 axes[3] = { right * (shape.mHalfSize.x + grow), up * (shape.mHalfSize.y + grow), forward * (shape.mHalfSize.z + grow) };
            for (size_t axis = 0; axis < 3; axis++)
            {
                const Math::Vector3 &other1 = axes[(axis + 1) % 3];
                const Math::Vector3 &other2 = axes[(axis + 2) % 3];
                const float signs[4][2] = { { 1.f, 1.f }, { 1.f, -1.f }, { -1.f, 1.f }, { -1.f, -1.f } };
                for (const auto &sign : signs)
                {
                    const Math::Vector3 middle = center + other1 * sign[0] + other2 * sign[1];
                    points.push_back(middle - axes[axis]);
                    points.push_back(middle + axes[axis]);
                }
            }
            break;
        }

        case Shape::Kind::Sphere:
        {
            const float radius = shape.mRadius + grow;
            AddCircle(points, center, right, up, radius);
            AddCircle(points, center, up, forward, radius);
            AddCircle(points, center, forward, right, radius);
            break;
        }

        case Shape::Kind::Capsule:
        {
            // the circles at the ends of the cylinder, four lines between them, and the half circles of the caps; a capsule not above its diameter is a sphere
            const float radius = shape.mRadius + grow;
            const Math::Vector3 top = center + up * shape.mHalfHeight;
            const Math::Vector3 bottom = center - up * shape.mHalfHeight;
            AddCircle(points, top, right, forward, radius);
            AddCircle(points, bottom, right, forward, radius);
            for (const Math::Vector3 &side : { right, right * -1.f, forward, forward * -1.f })
            {
                points.push_back(top + side * radius);
                points.push_back(bottom + side * radius);
            }
            AddArc(points, top, right, up, radius, 0.f, Math::PI);
            AddArc(points, top, forward, up, radius, 0.f, Math::PI);
            AddArc(points, bottom, right, up, radius, Math::PI, 2.f * Math::PI);
            AddArc(points, bottom, forward, up, radius, Math::PI, 2.f * Math::PI);
            break;
        }

        case Shape::Kind::Infinite:
            break;
        }
    }

    /// draw the colliders and the ambient volumes of the selected entity, drawn in the view of the panel with the scene, dimmer where an object is in
    /// front of them, with the sizes the physics world gives their shapes: a box scaled along each axis of the entity, a sphere by the largest scale, a
    /// capsule by the largest scale across and the scale along Y; a volume also draws its shape grown by its blend distance, dimmer, where it fades out
    void RunSelectedShapes(Engine &engine)
    {
        EntityPtr entity = mSelectedEntity.lock();
        TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        if (!transform)
        {
            return;
        }
        Math::Matrix44 world;
        transform->GetWorldMatrix(world);

        std::vector<Math::Vector3> colliderPoints;
        std::vector<Math::Vector3> volumePoints;
        std::vector<Math::Vector3> blendPoints;
        for (const ComponentWeakPtr &componentWeak : entity->GetAllComponents())
        {
            ComponentPtr component = componentWeak.lock();
            if (!component)
            {
                continue;
            }
            if (Collider::IsCollider(*component))
            {
                AddShapeLines(colliderPoints, std::static_pointer_cast<Collider>(component)->GetShape().Place(world), 0.f);
            }
            else if (component->Type() == AmbientVolume::Type())
            {
                const AmbientVolume &volume = *std::static_pointer_cast<AmbientVolume>(component);
                const PlacedShape placed = volume.GetShape().Place(world);
                AddShapeLines(volumePoints, placed, 0.f);
                if (volume.mBlendDistance > 0.f)
                {
                    AddShapeLines(blendPoints, placed, volume.mBlendDistance);
                }
            }
        }
        if (!colliderPoints.empty())
        {
            engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(colliderPoints), DrawMode::All, sColliderDrawColor, sColliderDrawHiddenColor));
        }
        if (!volumePoints.empty())
        {
            engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(volumePoints), DrawMode::All, sVolumeDrawColor, sVolumeDrawHiddenColor));
        }
        if (!blendPoints.empty())
        {
            engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(blendPoints), DrawMode::All, sVolumeBlendDrawColor, sVolumeDrawHiddenColor));
        }
    }

    /// draw the shape of the light of the selected entity, drawn in the view of the panel with the scene, dimmer where an object is in front of
    /// it: the rays of a directional light, the three circles of the range of a point light, the outer cone of a spot light (and its inner
    /// cone), nothing is drawn when the selection is no entity with a light
    void RunSelectedLight(Engine &engine, const CameraProjection &projection)
    {
        EntityPtr entity = mSelectedEntity.lock();
        ComponentPtr component = entity ? entity->Component(Light::Type()).lock() : nullptr;
        if (!component)
        {
            return;
        }
        auto light = std::static_pointer_cast<Light>(component);
        Math::Matrix44 world;
        light->GetWorldMatrix(world);
        // the axes with a unit length, a light is not scaled by its entity
        Math::Vector3 right = world.Row3(0);
        Math::Vector3 up = world.Row3(1);
        Math::Vector3 forward = world.Row3(2);
        if (!right.Normalize() || !up.Normalize() || !forward.Normalize())
        {
            return;
        }
        const Math::Vector3 position = world.Row3(3);

        // a shape without a size of its own covers a size of the screen at the depth of the light
        float screenLength = 0.f;
        if (!projection.PixelsToWorld(position, sLightShapeSize * ImGui::GetFontSize(), screenLength))
        {
            screenLength = 1.f;
        }

        std::vector<Math::Vector3> points;
        switch (light->GetKind())
        {
        case Light::Kind::Directional:
        {
            // a circle around the light and the parallel rays from it along the direction of the light
            const float radius = screenLength * 0.25f;
            AddCircle(points, position, right, up, radius);
            for (size_t ray = 0; ray < 8; ray++)
            {
                const float angle = 2.f * Math::PI * static_cast<float>(ray) / 8.f;
                const Math::Vector3 start = position + (right * std::cos(angle) + up * std::sin(angle)) * radius;
                points.push_back(start);
                points.push_back(start + forward * screenLength);
            }
            break;
        }

        case Light::Kind::Point:
            // the sphere of the range, a point light without range has no shape
            if (light->GetRange() > 0.f)
            {
                AddCircle(points, position, right, up, light->GetRange());
                AddCircle(points, position, up, forward, light->GetRange());
                AddCircle(points, position, forward, right, light->GetRange());
            }
            break;

        case Light::Kind::Spot:
        {
            // the outer cone to its range, or to a size of the screen without range, with four edges from the light, and the circle of the inner cone
            const float length = (light->GetRange() > 0.f) ? light->GetRange() : screenLength;
            const Math::Vector3 end = position + forward * length;
            const float outerRadius = length * std::tan(Math::ToRadians(light->GetOuterConeAngle()));
            if (light->GetOuterConeAngle() < Light::cMaxConeAngle)
            {
                AddCircle(points, end, right, up, outerRadius);
                const float edges[4][2] = { { 1.f, 0.f }, { 0.f, 1.f }, { -1.f, 0.f }, { 0.f, -1.f } };
                for (const auto &edge : edges)
                {
                    points.push_back(position);
                    points.push_back(end + (right * edge[0] + up * edge[1]) * outerRadius);
                }
            }
            else
            {
                // a cone of a half space has no end, its edge is the circle around the light
                AddCircle(points, position, right, up, length);
            }
            if (light->GetInnerConeAngle() > 0.f)
            {
                AddCircle(points, end, right, up, length * std::tan(Math::ToRadians(light->GetInnerConeAngle())));
            }
            points.push_back(position);
            points.push_back(end);
            break;
        }

        case Light::Kind::Count:
            break;
        }
        if (!points.empty())
        {
            engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(points), DrawMode::All, sLightDrawColor, sLightDrawHiddenColor));
        }
    }

    /// a text drawn as sprites of the glyphs of a font, at a position of the world, with a size in pixels and the corner of the text in pixels from the position
    struct GizmoText
    {
        /// font of the text, and its size in pixels
        ImFont *mFont = nullptr;
        float mSize = 0.f;

        /// text, in UTF-8
        const char *mText = nullptr;

        /// position in the world the text is drawn at
        Math::Vector3 mPosition;

        /// top left corner of the text, in pixels from the position, y down, centered on the position when centered
        Math::Vector2 mOffset;
        bool mCentered = false;

        /// colors of the visible part and of the hidden part
        Math::Vector4 mColor;
        Math::Vector4 mHiddenColor;
    };

    /// next code point of a UTF-8 text, the glyphs of the editor need no more than three bytes, zero at the end of the text
    static ImWchar NextCodePoint(const char *&text)
    {
        const unsigned char first = static_cast<unsigned char>(*text);
        if (first == 0)
        {
            return 0;
        }
        const auto next = [&text]() { return (*text != 0) ? static_cast<unsigned char>(*text++) & 0x3F : 0; };
        text++;
        if (first < 0x80)
        {
            return first;
        }
        if ((first & 0xE0) == 0xC0)
        {
            return static_cast<ImWchar>(((first & 0x1F) << 6) | next());
        }
        const unsigned int second = next();
        return static_cast<ImWchar>(((first & 0x0F) << 12) | (second << 6) | next());
    }

    /// add the glyphs of the texts as sprites, laid out like the UI lays out a text: all the glyphs are made before the corners of any are
    /// read, a glyph made later could move the others in the texture of the font
    static void AddGlyphs(const std::vector<GizmoText> &texts, std::vector<DrawSprites::Sprite> &sprites)
    {
        for (const GizmoText &text : texts)
        {
            ImFontBaked *baked = text.mFont->GetFontBaked(text.mSize);
            for (const char *character = text.mText; const ImWchar codePoint = NextCodePoint(character);)
            {
                baked->FindGlyph(codePoint);
            }
        }
        for (const GizmoText &text : texts)
        {
            // the metrics of a glyph are for the size the font was made at
            ImFontBaked *baked = text.mFont->GetFontBaked(text.mSize);
            const float scale = (baked->Size > 0.f) ? text.mSize / baked->Size : 1.f;
            float width = 0.f;
            for (const char *character = text.mText; const ImWchar codePoint = NextCodePoint(character);)
            {
                width += baked->FindGlyph(codePoint)->AdvanceX * scale;
            }
            Math::Vector2 cursor = text.mCentered ? Math::Vector2(text.mOffset.x - width * 0.5f, text.mOffset.y - text.mSize * 0.5f) : text.mOffset;
            for (const char *character = text.mText; const ImWchar codePoint = NextCodePoint(character);)
            {
                const ImFontGlyph *glyph = baked->FindGlyph(codePoint);
                if (glyph->Visible)
                {
                    sprites.push_back({ text.mPosition, Math::Vector2(cursor.x + glyph->X0 * scale, cursor.y + glyph->Y0 * scale),
                        Math::Vector2(cursor.x + glyph->X1 * scale, cursor.y + glyph->Y1 * scale), Math::Vector4(glyph->U0, glyph->V0, glyph->U1, glyph->V1),
                        text.mColor, text.mHiddenColor });
                }
                cursor.x += glyph->AdvanceX * scale;
            }
        }
    }

    /// color of the hidden part of a gizmo, its color seen through the object in front of it
    static Math::Vector4 HiddenColor(const Math::Vector4 &color)
    {
        return Math::Vector4(color.x, color.y, color.z, color.w * sGizmoHiddenAlpha);
    }

    /// draw the icons in the view of the panel with the scene, drawn whole, with the part an object is in front of seen through it: the icon of
    /// every camera and every light of the scene, the one of the selected entity with the color of the selection, with a fixed size on the screen
    void RunIcons(Engine &engine)
    {
        ImFont *iconFont = ImGuiLib::gMaterialIconsFont;
        const float fontSize = ImGui::GetFontSize();
        std::vector<GizmoText> texts;

        // the icon of every camera and every light, a dark copy under it keeps it readable on a light background
        const EntityPtr selected = mSelectedEntity.lock();
        if (iconFont)
        {
            const auto addIcon = [&](const char *icon, const Math::Matrix44 &world, bool isSelected)
            {
                const Math::Vector3 position = world.Row3(3);
                const Math::Vector4 &color = isSelected ? sIconSelectedColor : sIconColor;
                texts.push_back({ iconFont, sIconSize * fontSize, icon, position, Math::Vector2(1.f, 1.f), true, sIconShadowColor, HiddenColor(sIconShadowColor) });
                texts.push_back({ iconFont, sIconSize * fontSize, icon, position, Math::Vector2(0.f, 0.f), true, color, HiddenColor(color) });
            };
            for (const ComponentWeakPtr &component : SceneManager::GetComponents(Camera::Type()))
            {
                if (auto camera = std::static_pointer_cast<Camera>(component.lock()))
                {
                    Math::Matrix44 world;
                    camera->GetWorldMatrix(world);
                    addIcon(MATERIAL_ICONS_CAMERA, world, selected && (camera->Entity().lock() == selected));
                }
            }
            for (const ComponentWeakPtr &component : SceneManager::GetComponents(Light::Type()))
            {
                if (auto light = std::static_pointer_cast<Light>(component.lock()))
                {
                    static const char *sLightIcons[static_cast<size_t>(Light::Kind::Count)] = { MATERIAL_ICONS_LIGHT_DIRECTIONAL, MATERIAL_ICONS_LIGHT_POINT,
                        MATERIAL_ICONS_LIGHT_SPOT };
                    Math::Matrix44 world;
                    light->GetWorldMatrix(world);
                    addIcon(sLightIcons[static_cast<size_t>(light->GetKind())], world, selected && (light->Entity().lock() == selected));
                }
            }
        }
        if (texts.empty())
        {
            return;
        }

        // the texture of the font is read once its glyphs are made, a texture that is created in this frame has no handle yet, and the icons
        // come back in the next frame
        std::vector<DrawSprites::Sprite> sprites;
        AddGlyphs(texts, sprites);
        ImFontAtlas *atlas = ImGui::GetIO().Fonts;
        const ImTextureID texture = atlas->TexRef.GetTexID();
        if ((texture == ImTextureID_Invalid) || !atlas->TexData || sprites.empty())
        {
            return;
        }
        engine.PostRenderCommand(DrawSprites::MakeUniquePtr(mViewId, static_cast<qword>(texture), Math::Int2 { atlas->TexData->Width, atlas->TexData->Height },
            DrawMode::All, std::move(sprites)));
    }

    /// normal draw color in the selected camera
    inline static const Math::Vector4 sDrawColor = Math::Vector4(0.9f, 0.9f, 0.9f, 1.f);

    /// hidden draw color in the selected camera, the normal color seen through the object in front of it: its alpha blends it with the object
    inline static const Math::Vector4 sDrawHiddenColor = Math::Vector4(0.9f, 0.9f, 0.9f, 0.1f);

    /// draw color of the shape of the selected light
    inline static const Math::Vector4 sLightDrawColor = Math::Vector4(1.f, 230.f / 255.f, 120.f / 255.f, 1.f);

    /// hidden draw color of the shape of the selected light, its alpha blends it with the object in front of it
    inline static const Math::Vector4 sLightDrawHiddenColor = Math::Vector4(1.f, 230.f / 255.f, 120.f / 255.f, 0.1f);

    /// draw color of the colliders of the selected entity
    inline static const Math::Vector4 sColliderDrawColor = Math::Vector4(145.f / 255.f, 244.f / 255.f, 139.f / 255.f, 1.f);

    /// hidden draw color of the colliders of the selected entity, its alpha blends it with the object in front of it
    inline static const Math::Vector4 sColliderDrawHiddenColor = Math::Vector4(145.f / 255.f, 244.f / 255.f, 139.f / 255.f, 0.1f);

    /// draw color of the shape of the ambient volumes of the selected entity
    inline static const Math::Vector4 sVolumeDrawColor = Math::Vector4(1.f, 0.78f, 0.35f, 1.f);

    /// draw color of the shape of the ambient volumes of the selected entity grown by their blend distance, where they fade out
    inline static const Math::Vector4 sVolumeBlendDrawColor = Math::Vector4(1.f, 0.78f, 0.35f, 0.35f);

    /// hidden draw color of the ambient volumes of the selected entity, its alpha blends it with the object in front of it
    inline static const Math::Vector4 sVolumeDrawHiddenColor = Math::Vector4(1.f, 0.78f, 0.35f, 0.08f);

    /// size of the shape of a directional light, and of a point or a spot light without range, in font sizes
    inline static constexpr float sLightShapeSize = 3.f;

    /// number of segments of a circle of the shape of a light
    inline static constexpr size_t sCircleSegments = 32;

    /// size of the icon of a camera or a light, in font sizes
    inline static constexpr float sIconSize = 2.f;

    /// color of the icon of a camera or a light
    inline static const Math::Vector4 sIconColor = Math::Vector4(235.f / 255.f, 235.f / 255.f, 235.f / 255.f, 1.f);

    /// color of the icon of the selected camera or light
    inline static const Math::Vector4 sIconSelectedColor = Math::Vector4(1.f, 190.f / 255.f, 60.f / 255.f, 1.f);

    /// color of the shadow under the icon of a camera or a light
    inline static const Math::Vector4 sIconShadowColor = Math::Vector4(0.f, 0.f, 0.f, 160.f / 255.f);

    /// how much of a gizmo is seen through the object in front of it, the alpha of its hidden part is its alpha times this
    inline static constexpr float sGizmoHiddenAlpha = 0.3f;

    /// degrees the camera turns for a pixel the mouse moves
    inline static constexpr float sTurnSpeed = 0.2f;

    /// distance the camera moves in a second
    inline static constexpr float sMoveSpeed = 5.f;

    /// how much faster the camera moves with Shift
    inline static constexpr float sFastFactor = 4.f;

    /// depth of the point that follows the mouse while the camera pans, when no selected entity is in front of the camera
    inline static constexpr float sPanDepth = 10.f;

    /// distance in front of the camera an asset dropped on the view is placed at when the ray of the mouse meets nothing near enough
    inline static constexpr float sDropDistance = 10.f;

    /// farthest point of the ground an asset dropped on the view is placed at
    inline static constexpr float sDropMaxDistance = 100.f;

    /// radius of the ball framed by F for an entity without a mesh
    inline static constexpr float sFrameRadius = 1.f;

    /// smallest radius of the ball framed by F for an entity with a mesh
    inline static constexpr float sFrameMinRadius = 0.1f;

    /// lines of the grid on each side of the point under the camera
    inline static constexpr int sGridLines = 50;

    /// the cells of the grid grow ten times while the camera is higher than this count of cells above the ground
    inline static constexpr float sGridHeightCells = 20.f;

    /// in orthographic the cells grow ten times while half the height of the view is more than this many cells
    inline static constexpr float sGridOrthoCells = 10.f;

    /// distance of an orthographic camera behind the point at the center of its view, what is that far behind it is still seen
    inline static constexpr float sOrthoDistance = 500.f;

    /// smallest and largest size of an orthographic view, half its height in the world
    inline static constexpr float sOrthoMinSize = 0.01f;
    inline static constexpr float sOrthoMaxSize = 10000.f;

    /// how fast W and S zoom an orthographic view, the size changes by e to this power in a second
    inline static constexpr float sZoomSpeed = 1.5f;

    /// factor of the size of an orthographic view for each notch of the mouse wheel forward
    inline static constexpr float sWheelZoom = 0.85f;

    /// part of the depth of the pivot a perspective camera moves for each notch of the mouse wheel
    inline static constexpr float sWheelStep = 0.1f;

    /// space around a framed entity in orthographic, the view is this much larger than the ball of its bounds
    inline static constexpr float sFrameOrthoMargin = 1.1f;

    /// color of the lines of the grid, its alpha blends it with the scene
    inline static const Math::Vector4 sGridColor = Math::Vector4(0.7f, 0.7f, 0.7f, 0.15f);

    /// color of each tenth line of the grid
    inline static const Math::Vector4 sGridMajorColor = Math::Vector4(0.7f, 0.7f, 0.7f, 0.4f);

    /// editor scene dialog name
    std::string mName;

    /// selection of the editor
    EditorSelectionPtr mSelection;

    /// tools of the editor, shared by the panels
    EditorToolsPtr mTools;

    /// gizmo of the selected entity in this panel
    EditorGizmoPtr mGizmo;

    /// view gizmo, the axes of the world in the corner of the view, and the button between perspective and orthographic
    EditorViewGizmoPtr mViewGizmo;

    /// how the panel looks at the scene
    ViewMode mViewMode = ViewMode::Perspective;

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

    /// the pan button was pressed on the view and is held, the mouse moves the camera in its plane
    bool mPanning = false;

    /// button that pans, the middle one or the left one with the Hand tool
    ImGuiMouseButton mPanButton = ImGuiMouseButton_Middle;

    /// distance the camera pans for a pixel the mouse moves
    float mPanScale = 0.f;

    /// window open
    bool mWindowOpen;
};

//==============================================================================================================================================================================

/// constructs editor scene
EditorScene::EditorScene(const EditorSelectionPtr &selection, const EditorToolsPtr &tools, int index) :
    mImpl(EditorScene::Impl::MakeUniquePtr(selection, tools, index))
{
}

/// destructor
EditorScene::~EditorScene() = default;

/// creates a smart pointer version of the editor scene
EditorScenePtr EditorScene::MakePtr(const EditorSelectionPtr &selection, const EditorToolsPtr &tools, int index)
{
    return EditorScenePtr(new EditorScene(selection, tools, index));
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

/// whether the mouse flies or pans the camera of the panel, or drags its gizmo
bool EditorScene::IsMouseActive() const
{
    return mImpl->IsMouseActive();
}

/// how the panel looks at the scene
EditorScene::ViewMode EditorScene::GetViewMode() const
{
    return mImpl->GetViewMode();
}

/// set how the panel looks at the scene, as the view gizmo does
void EditorScene::SetViewMode(ViewMode mode)
{
    mImpl->SetViewMode(mode);
}

/// whether the panel looks at the scene orthographically, along an axis
bool EditorScene::IsOrthographic() const
{
    return mImpl->IsOrthographic();
}

/// read the view of the panel from the editor settings, a missing or invalid view keeps the one the panel has
void EditorScene::Load(const Serialized::Type &view)
{
    mImpl->Load(view);
}

/// write the view of the panel to the editor settings
void EditorScene::Save(Serialized::Type &view) const
{
    mImpl->Save(view);
}
#endif
