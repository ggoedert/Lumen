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
#include "lDrawSprites.h"
#include "lCamera.h"
#include "lLight.h"
#include "lEntity.h"
#include "lTransform.h"
#include "lSceneManager.h"

/// \cond
#include <algorithm>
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
            StopMove();
            return;
        }

        if (!ImGui::Begin(mName.c_str(), &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
        {
            // a panel that is not seen, a tab behind another one, is not drawn
            mFlying = false;
            StopMove();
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
            const bool hovered = ImGui::IsItemHovered();
            const ImVec2 viewOrigin = ImGui::GetItemRectMin();
            RunCamera(hovered);
            mCamera.Post(*engine, mViewId);

            // the gizmos are drawn in the view with the scene, so the part of a gizmo an object is in front of is seen through the object
            RunSelectedCamera(*engine, viewportPanelSize.x / viewportPanelSize.y);
            Projection projection;
            if (projection.Set(mCamera, viewOrigin, viewportPanelSize))
            {
                RunMove(projection, hovered);
                RunSelectedLight(*engine, projection);
                RunGizmos(*engine, projection);
            }
            else
            {
                StopMove();
            }
        }
        else
        {
            StopMove();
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

    /// set whether the gizmo moves along the world axes (global) or along the axes of the selected entity (local)
    void SetGlobalTransform(bool global)
    {
        mGlobalTransform = global;
    }

private:
    /// move the camera of the panel: while the right mouse button, pressed on the view, is held, the mouse turns the camera,
    /// W, A, S and D move it forward, left, back and right, E and Q up and down, and Shift makes it faster
    void RunCamera(bool hovered)
    {
        // while the camera flies the view is the active item of ImGui, so no other panel or item is hovered: the release of the button
        // over another panel opens no context menu there
        const ImGuiID flyId = ImGui::GetID("##Fly");
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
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

    /// how the view of the panel is projected: from the world to the space of its camera, the same as the inverse of the camera world
    /// matrix, and the size of the world at a depth, with a left handed perspective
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

        /// a position plus a direction times a length
        static Math::Vector3 AddScaled(const Math::Vector3 &a, const Math::Vector3 &direction, float length)
        {
            return Math::Vector3(a.x + direction.x * length, a.y + direction.y * length, a.z + direction.z * length);
        }

        /// the coordinates of a vector along three axes, the numbers that sum the axes into it, false when the axes are flat
        static bool Solve(const Math::Vector3 (&axes)[3], const Math::Vector3 &vector, Math::Vector3 &coordinates)
        {
            const float determinant = Dot(axes[0], Cross(axes[1], axes[2]));
            if (std::abs(determinant) < 1e-12f)
            {
                return false;
            }
            coordinates = Math::Vector3(Dot(vector, Cross(axes[1], axes[2])) / determinant, Dot(vector, Cross(axes[2], axes[0])) / determinant,
                Dot(vector, Cross(axes[0], axes[1])) / determinant);
            return true;
        }

        /// set from the camera of the panel and the place of its view on the screen, its top left corner and its size, false when nothing can be projected
        bool Set(const EditorCamera &camera, const ImVec2 &origin, const ImVec2 &size)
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
            mOrigin = origin;
            mWidth = size.x;
            mHeight = size.y;
            return (mHeight >= 1.f) && (std::abs(mDeterminant) >= 1e-12f) && (mTanHalfFieldOfView > 0.f);
        }

        /// position in the space of the camera of a world position, z is its depth
        Math::Vector3 ToCamera(const Math::Vector3 &position) const
        {
            const Math::Vector3 offset(position.x - mEye.x, position.y - mEye.y, position.z - mEye.z);
            return Math::Vector3(Dot(offset, Cross(mUp, mForward)) / mDeterminant, Dot(offset, Cross(mForward, mRight)) / mDeterminant,
                Dot(offset, Cross(mRight, mUp)) / mDeterminant);
        }

        /// length in the world that covers a number of pixels of the view at the depth of a world position, false when the position is not in front of the camera
        bool PixelsToWorld(const Math::Vector3 &position, float pixels, float &length) const
        {
            const float depth = ToCamera(position).z;
            if (depth <= mNearPlane)
            {
                return false;
            }
            length = pixels * (2.f * depth * mTanHalfFieldOfView / mHeight) * std::sqrt(Dot(mUp, mUp));
            return true;
        }

        /// pixels of the view that a length of the world covers at a depth of one
        float PixelScale() const
        {
            return mHeight / (2.f * mTanHalfFieldOfView);
        }

        /// position on the screen of a world position, false when the position is not in front of the camera
        bool ToScreen(const Math::Vector3 &position, ImVec2 &screen) const
        {
            const Math::Vector3 local = ToCamera(position);
            if (local.z <= mNearPlane)
            {
                return false;
            }
            const float scale = PixelScale() / local.z;
            screen = ImVec2(mOrigin.x + mWidth * 0.5f + local.x * scale, mOrigin.y + mHeight * 0.5f - local.y * scale);
            return true;
        }

        /// direction in the world of the ray from the camera through a position on the screen
        Math::Vector3 Ray(const ImVec2 &screen) const
        {
            const float scale = PixelScale();
            const float x = (screen.x - mOrigin.x - mWidth * 0.5f) / scale;
            const float y = (mOrigin.y + mHeight * 0.5f - screen.y) / scale;
            return AddScaled(AddScaled(mForward, mRight, x), mUp, y);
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

        /// top left corner of the view on the screen
        ImVec2 mOrigin;

        /// width of the view, in pixels
        float mWidth = 0.f;

        /// height of the view, in pixels
        float mHeight = 0.f;
    };

    /// the gizmo of the selected entity: its position, the direction of each axis with a unit length, and the length of the axes in the world
    struct GizmoAxes
    {
        /// position of the gizmo, the one of the entity
        Math::Vector3 mPosition;

        /// direction of each axis, x, y and z
        Math::Vector3 mDirections[3];

        /// whether each axis has a direction, the axis of an entity scaled to nothing has none
        bool mValid[3] = { false, false, false };

        /// length of the axes in the world, the one that covers the size of the gizmo on the screen
        float mLength = 0.f;

        /// end of an axis in the world
        Math::Vector3 End(size_t axis) const
        {
            return Projection::AddScaled(mPosition, mDirections[axis], mLength);
        }
    };

    /// the gizmo of the selected entity, along the world axes when global and else along the axes of the entity, false when there is no
    /// entity or it is not in front of the camera
    bool GetGizmoAxes(const Projection &projection, GizmoAxes &gizmo) const
    {
        const EntityPtr entity = mSelectedEntity.lock();
        const TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        if (!transform)
        {
            return false;
        }
        Math::Matrix44 world;
        transform->GetWorldMatrix(world);
        gizmo.mPosition = Projection::Row(world, 3);
        if (!projection.PixelsToWorld(gizmo.mPosition, sGizmoSize * ImGui::GetFontSize(), gizmo.mLength))
        {
            return false;
        }
        for (size_t axis = 0; axis < 3; axis++)
        {
            const Math::Vector3 direction = mGlobalTransform ? Math::Vector3((axis == 0) ? 1.f : 0.f, (axis == 1) ? 1.f : 0.f, (axis == 2) ? 1.f : 0.f) :
                Projection::Row(world, axis);
            const float length = std::sqrt(Projection::Dot(direction, direction));
            gizmo.mValid[axis] = length > 0.f;
            if (gizmo.mValid[axis])
            {
                gizmo.mDirections[axis] = Projection::AddScaled(Math::Vector3(), direction, 1.f / length);
            }
        }
        return true;
    }

    /// distance on the screen from a point to a segment, in pixels
    static float SegmentDistance(const ImVec2 &point, const ImVec2 &start, const ImVec2 &end)
    {
        const float dx = end.x - start.x;
        const float dy = end.y - start.y;
        const float lengthSquared = dx * dx + dy * dy;
        const float t = (lengthSquared > 0.f) ? std::clamp(((point.x - start.x) * dx + (point.y - start.y) * dy) / lengthSquared, 0.f, 1.f) : 0.f;
        const float ex = start.x + dx * t - point.x;
        const float ey = start.y + dy * t - point.y;
        return std::sqrt(ex * ex + ey * ey);
    }

    /// distance along the axis of the move, from the position of the entity when the move started, of the point of the axis closest to the ray
    /// of the camera through a position on the screen, false when the ray is almost parallel to the axis
    bool MoveDistance(const Projection &projection, const ImVec2 &screen, float &distance) const
    {
        // the closest points of two lines, the axis has a unit length
        const Math::Vector3 ray = projection.Ray(screen);
        const Math::Vector3 offset(mMoveStart.x - projection.mEye.x, mMoveStart.y - projection.mEye.y, mMoveStart.z - projection.mEye.z);
        const float b = Projection::Dot(mMoveDirection, ray);
        const float c = Projection::Dot(ray, ray);
        const float d = Projection::Dot(mMoveDirection, offset);
        const float e = Projection::Dot(ray, offset);
        const float denominator = c - b * b;
        if (denominator <= c * sMoveParallelLimit)
        {
            return false;
        }
        distance = (b * e - c * d) / denominator;
        return true;
    }

    /// stop moving the selected entity, it stays where it is, and forget the axis under the mouse
    void StopMove()
    {
        mMoveAxis = -1;
        mHoveredAxis = -1;
    }

    /// move the selected entity along an axis of its gizmo: the axis under the mouse is highlighted, pressing the left mouse button on it
    /// starts a move, the entity follows the mouse along the axis while the button is held, and Escape puts it back where it was
    void RunMove(const Projection &projection, bool hovered)
    {
        // while the entity moves the view is the active item of ImGui, so the drag does not move the window and no other item takes the mouse
        const ImGuiID moveId = ImGui::GetID("##Move");
        mHoveredAxis = -1;
        const EntityPtr entity = mSelectedEntity.lock();
        const TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        if (mMoveAxis >= 0)
        {
            if (!transform || (transform != mMoveTransform.lock()) || !ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                StopMove();
                return;
            }
            ImGui::KeepAliveID(moveId);
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            {
                transform->SetPosition(mMoveLocalStart);
                StopMove();
                return;
            }

            // the offset in the world is turned into one in the space of the parent, the space of the local position
            float distance = 0.f;
            Math::Vector3 localOffset;
            if (MoveDistance(projection, ImGui::GetIO().MousePos, distance) &&
                Projection::Solve(mMoveParentAxes, Projection::AddScaled(Math::Vector3(), mMoveDirection, distance - mMoveStartDistance), localOffset))
            {
                transform->SetPosition(Math::Vector3(mMoveLocalStart.x + localOffset.x, mMoveLocalStart.y + localOffset.y, mMoveLocalStart.z + localOffset.z));
            }
            return;
        }

        // the axis closest to the mouse, within a few pixels of it
        GizmoAxes gizmo;
        ImVec2 center;
        if (!hovered || mFlying || !GetGizmoAxes(projection, gizmo) || !projection.ToScreen(gizmo.mPosition, center))
        {
            return;
        }
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const float minScreenLength = sGizmoSize * ImGui::GetFontSize() * sAxisMinScreenFraction;
        float closest = sAxisPickPixels;
        for (size_t axis = 0; axis < 3; axis++)
        {
            ImVec2 end;
            if (!gizmo.mValid[axis] || !projection.ToScreen(gizmo.End(axis), end))
            {
                continue;
            }

            // an axis that points almost at the camera is short on the screen, a small move of the mouse would move the entity far, it is not picked
            const float dx = end.x - center.x;
            const float dy = end.y - center.y;
            const float screenLength = std::sqrt(dx * dx + dy * dy);
            if (screenLength < minScreenLength)
            {
                continue;
            }

            // the dot at the center belongs to no axis, an axis is picked from the edge of the dot
            const float startFraction = std::min(sAxisPickStartPixels / screenLength, 1.f);
            const ImVec2 start(center.x + dx * startFraction, center.y + dy * startFraction);
            const float distance = SegmentDistance(mouse, start, end);
            if (distance <= closest)
            {
                closest = distance;
                mHoveredAxis = static_cast<int>(axis);
            }
        }
        if ((mHoveredAxis < 0) || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            return;
        }

        // the move starts from the point of the axis under the mouse, so the entity does not jump to the mouse
        mMoveDirection = gizmo.mDirections[mHoveredAxis];
        mMoveStart = gizmo.mPosition;
        if (!MoveDistance(projection, mouse, mMoveStartDistance))
        {
            return;
        }
        Math::Matrix44 parentWorld;
        if (const TransformPtr parent = transform->GetParent().lock())
        {
            parent->GetWorldMatrix(parentWorld);
        }
        for (size_t axis = 0; axis < 3; axis++)
        {
            mMoveParentAxes[axis] = Projection::Row(parentWorld, axis);
        }
        mMoveLocalStart = transform->GetPosition();
        mMoveTransform = transform;
        mMoveAxis = mHoveredAxis;
        ImGui::SetWindowFocus();
        ImGui::SetActiveID(moveId, ImGui::GetCurrentWindow());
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
        engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, std::move(points), DrawMode::All, sDrawColor, sDrawHiddenColor));
    }

    /// a world position offset along two axes
    static Math::Vector3 Offset(const Math::Vector3 &position, const Math::Vector3 &axisA, float a, const Math::Vector3 &axisB, float b)
    {
        return Math::Vector3(position.x + axisA.x * a + axisB.x * b, position.y + axisA.y * a + axisB.y * b, position.z + axisA.z * a + axisB.z * b);
    }

    /// axis of a world matrix with a unit length, a light is not scaled by its entity, false when the axis has no length
    static bool UnitRow(const Math::Matrix44 &world, size_t index, Math::Vector3 &axis)
    {
        axis = Projection::Row(world, index);
        const float length = std::sqrt(Projection::Dot(axis, axis));
        if (length <= 0.f)
        {
            return false;
        }
        axis = Math::Vector3(axis.x / length, axis.y / length, axis.z / length);
        return true;
    }

    /// add the lines of a circle to a line list, around a center in the plane of two unit axes
    static void AddCircle(std::vector<Math::Vector3> &points, const Math::Vector3 &center, const Math::Vector3 &axisU, const Math::Vector3 &axisV, float radius)
    {
        for (size_t segment = 0; segment < sCircleSegments; segment++)
        {
            const float angle0 = 2.f * Math::PI * static_cast<float>(segment) / static_cast<float>(sCircleSegments);
            const float angle1 = 2.f * Math::PI * static_cast<float>(segment + 1) / static_cast<float>(sCircleSegments);
            points.push_back(Offset(center, axisU, std::cos(angle0) * radius, axisV, std::sin(angle0) * radius));
            points.push_back(Offset(center, axisU, std::cos(angle1) * radius, axisV, std::sin(angle1) * radius));
        }
    }

    /// draw the shape of the light of the selected entity, drawn in the view of the panel with the scene, dimmer where an object is in front of
    /// it: the rays of a directional light, the three circles of the range of a point light, the outer cone of a spot light (and its inner
    /// cone), nothing is drawn when the selection is no entity with a light
    void RunSelectedLight(Engine &engine, const Projection &projection)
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
        Math::Vector3 right;
        Math::Vector3 up;
        Math::Vector3 forward;
        if (!UnitRow(world, 0, right) || !UnitRow(world, 1, up) || !UnitRow(world, 2, forward))
        {
            return;
        }
        const Math::Vector3 position = Projection::Row(world, 3);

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
                const Math::Vector3 start = Offset(position, right, std::cos(angle) * radius, up, std::sin(angle) * radius);
                points.push_back(start);
                points.push_back(Offset(start, forward, screenLength, forward, 0.f));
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
            const Math::Vector3 end = Offset(position, forward, length, forward, 0.f);
            const float outerRadius = length * std::tan(Math::ToRadians(light->GetOuterConeAngle()));
            if (light->GetOuterConeAngle() < Light::cMaxConeAngle)
            {
                AddCircle(points, end, right, up, outerRadius);
                const float edges[4][2] = { { 1.f, 0.f }, { 0.f, 1.f }, { -1.f, 0.f }, { 0.f, -1.f } };
                for (const auto &edge : edges)
                {
                    points.push_back(position);
                    points.push_back(Offset(end, right, edge[0] * outerRadius, up, edge[1] * outerRadius));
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

    /// draw the gizmos in the view of the panel with the scene, drawn whole, with the part an object is in front of seen through it: the icon of
    /// every camera of the scene, the one of the selected camera with the color of the selection, and the gizmo of the selected entity, its
    /// position and its three axes, both with a fixed size on the screen
    void RunGizmos(Engine &engine, const Projection &projection)
    {
        ImFont *iconFont = ImGuiLib::gMaterialIconsFont;
        ImFont *textFont = ImGui::GetFont();
        const float fontSize = ImGui::GetFontSize();
        std::vector<GizmoText> texts;

        // the icon of every camera and every light, a dark copy under it keeps it readable on a light background
        const EntityPtr selected = mSelectedEntity.lock();
        if (iconFont)
        {
            const auto addIcon = [&](const char *icon, const Math::Matrix44 &world, bool isSelected)
            {
                const Math::Vector3 position = Projection::Row(world, 3);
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

        // the axes of the selected entity, from its position, with the length that covers the size of the gizmo on the screen at its depth,
        // and the letter of each axis past its end
        Math::Vector3 dotPosition;
        bool drawSquareDot = false;
        GizmoAxes gizmo;
        if (GetGizmoAxes(projection, gizmo))
        {
            // the axis that moves the entity, or the one under the mouse, has the color of the selection
            static const char *sAxisLabels[3] = { "X", "Y", "Z" };
            const int activeAxis = (mMoveAxis >= 0) ? mMoveAxis : mHoveredAxis;
            for (size_t axis = 0; axis < 3; axis++)
            {
                if (!gizmo.mValid[axis])
                {
                    continue;
                }
                const Math::Vector3 end = gizmo.End(axis);
                const Math::Vector4 &color = (static_cast<int>(axis) == activeAxis) ? sAxisActiveColor : sAxisColors[axis];
                engine.PostRenderCommand(DrawLines::MakeUniquePtr(mViewId, { gizmo.mPosition, end }, DrawMode::All, color, HiddenColor(color)));
                texts.push_back({ textFont, fontSize, sAxisLabels[axis], end, Math::Vector2(4.f, -fontSize * 0.5f), false, color, HiddenColor(color) });
            }
            // the dot is the glyph of a dot of the icons, or a square of the white pixel of the font texture when the font has none
            if (iconFont && iconFont->GetFontBaked(sGizmoDotSize)->FindGlyphNoFallback(sGizmoDotCodePoint))
            {
                texts.push_back({ iconFont, sGizmoDotSize, MATERIAL_ICONS_DOT, gizmo.mPosition, Math::Vector2(0.f, 0.f), true, sGizmoDotColor,
                    HiddenColor(sGizmoDotColor) });
            }
            else
            {
                dotPosition = gizmo.mPosition;
                drawSquareDot = true;
            }
        }
        if (texts.empty() && !drawSquareDot)
        {
            return;
        }

        // the texture of the font is read once its glyphs are made, a texture that is created in this frame has no handle yet, and the gizmos
        // come back in the next frame
        std::vector<DrawSprites::Sprite> sprites;
        AddGlyphs(texts, sprites);
        ImFontAtlas *atlas = ImGui::GetIO().Fonts;
        const ImTextureID texture = atlas->TexRef.GetTexID();
        if (drawSquareDot)
        {
            const float half = sGizmoDotSize * 0.25f;
            sprites.push_back({ dotPosition, Math::Vector2(-half, -half), Math::Vector2(half, half),
                Math::Vector4(atlas->TexUvWhitePixel.x, atlas->TexUvWhitePixel.y, atlas->TexUvWhitePixel.x, atlas->TexUvWhitePixel.y), sGizmoDotColor,
                HiddenColor(sGizmoDotColor) });
        }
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

    /// length of the axes of the gizmo, in font sizes
    inline static constexpr float sGizmoSize = 6.f;

    /// colors of the axes of the gizmo, x, y and z
    inline static const Math::Vector4 sAxisColors[3] = { Math::Vector4(230.f / 255.f, 70.f / 255.f, 70.f / 255.f, 1.f),
        Math::Vector4(90.f / 255.f, 200.f / 255.f, 70.f / 255.f, 1.f), Math::Vector4(70.f / 255.f, 120.f / 255.f, 240.f / 255.f, 1.f) };

    /// color of the axis of the gizmo under the mouse or moving the entity
    inline static const Math::Vector4 sAxisActiveColor = Math::Vector4(1.f, 220.f / 255.f, 60.f / 255.f, 1.f);

    /// distance from an axis of the gizmo, in pixels, within which the mouse picks it
    inline static constexpr float sAxisPickPixels = 6.f;

    /// an axis shorter than this part of its length on the screen points almost at the camera and is not picked
    inline static constexpr float sAxisMinScreenFraction = 0.2f;

    /// below this squared sine of the angle between the ray of the mouse and the axis of the move, the two are parallel and the entity stays where it is
    inline static constexpr float sMoveParallelLimit = 1e-3f;

    /// size of the dot at the position of the gizmo, in pixels, the glyph of a dot fills part of its size
    inline static constexpr float sGizmoDotSize = 14.f;

    /// distance from the center of the gizmo, in pixels, where an axis starts to be picked, the dot at the center is no axis
    inline static constexpr float sAxisPickStartPixels = sGizmoDotSize * 0.5f;

    /// code point of the glyph of the dot, MATERIAL_ICONS_DOT
    inline static constexpr ImWchar sGizmoDotCodePoint = 0xE061;

    /// color of the dot at the position of the gizmo
    inline static const Math::Vector4 sGizmoDotColor = Math::Vector4(1.f, 1.f, 1.f, 1.f);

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

    /// whether the gizmo moves along the world axes (global) or along the axes of the selected entity (local)
    bool mGlobalTransform = true;

    /// axis of the gizmo under the mouse, -1 for none
    int mHoveredAxis = -1;

    /// axis of the gizmo the entity moves along while the left mouse button is held, -1 when it does not move
    int mMoveAxis = -1;

    /// transform that moves
    TransformWeakPtr mMoveTransform;

    /// direction of the move in the world, with a unit length
    Math::Vector3 mMoveDirection;

    /// position of the entity in the world when the move started
    Math::Vector3 mMoveStart;

    /// local position of the entity when the move started, Escape puts it back there
    Math::Vector3 mMoveLocalStart;

    /// distance along the axis of the point under the mouse when the move started
    float mMoveStartDistance = 0.f;

    /// axes of the world matrix of the parent of the entity, the identity for a root, an offset in the world is turned into a local one with them
    Math::Vector3 mMoveParentAxes[3];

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

/// set whether the gizmo moves along the world axes (global) or along the axes of the selected entity (local)
void EditorScene::SetGlobalTransform(bool global)
{
    mImpl->SetGlobalTransform(global);
}
#endif
