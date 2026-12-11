//==============================================================================================================================================================================
/// \file
/// \brief     Editor Gizmo
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorGizmo.h"
#include "lCameraProjection.h"
#include "lEditorTools.h"
#include "lEntity.h"
#include "lTransform.h"
#include "lImGuiLib.h"

/// \cond
#include <algorithm>
#include <cmath>
#include <vector>
/// \endcond

using namespace Lumen;

/// EditorGizmo::Impl class
class EditorGizmo::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

    /// the gizmo draws with the shapes and colors of its implementation
    friend class EditorGizmo;

public:
    /// constructs editor gizmo
    explicit Impl() = default;

    /// destructor
    ~Impl() = default;

    /// run the gizmo of an entity in the view of the current panel with the tool of the editor
    void Run(const CameraProjection &projection, const EntityPtr &entity, const EditorTools &tools, bool hovered)
    {
        // a drag ends when its entity or its tool is gone, the Hand tool has no gizmo
        const TransformPtr transform = entity ? entity->Transform().lock() : nullptr;
        const EditorTools::Tool tool = tools.GetTool();
        mHovered = Handle();
        if (IsDragging() && (!transform || (transform != mTransform.lock()) || (tool != mDragTool)))
        {
            Stop();
        }
        if (!transform || (tool == EditorTools::Tool::Hand))
        {
            return;
        }

        // the drag changes the transform before the gizmo is drawn at it
        if (IsDragging())
        {
            Drag(projection, *transform, tools);
        }
        Frame frame;
        if (!MakeFrame(projection, *transform, tool, tools.IsGlobal(), frame))
        {
            return;
        }

        // while a handle is dragged the squares stay on the sides they were on when the drag started, they do not jump under the mouse
        if (IsDragging())
        {
            std::copy(std::begin(mDragSides), std::end(mDragSides), std::begin(frame.mSides));
        }
        if (!IsDragging() && hovered)
        {
            mHovered = Pick(projection, frame, tool, ImGuiLib::ToVector2(ImGui::GetIO().MousePos));
            if ((mHovered.mPart != Part::None) && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                StartDrag(projection, *transform, frame, tool, mHovered);
            }
        }
        Draw(projection, frame, tool);
    }

    /// whether a handle is dragged
    [[nodiscard]] bool IsDragging() const
    {
        return mDrag.mPart != Part::None;
    }

    /// stop the drag and forget the handle under the mouse
    void Stop()
    {
        mDrag = Handle();
        mHovered = Handle();
        mTransform.reset();
    }

private:
    /// part of the gizmo the mouse picks and drags
    enum class Part
    {
        None,     ///< nothing
        Axis,     ///< an arrow that moves or an axis that scales
        Plane,    ///< a square that moves in a plane
        Ring,     ///< a ring that rotates about an axis
        ViewRing, ///< the outer ring that rotates about the direction of the view
        Free,     ///< the inside of the rings, rotates freely
        Uniform   ///< the center cube that scales on all the axes
    };

    /// a part and its axis: the axis of an arrow, a ring or a scale axis, the normal of a plane, none for the others
    struct Handle
    {
        /// part
        Part mPart = Part::None;

        /// axis, x, y or z
        int mAxis = -1;

        /// equality
        bool operator==(const Handle &other) const = default;
    };

    /// the gizmo of the entity in a frame
    struct Frame
    {
        /// position in the world
        Math::Vector3 mPosition;

        /// directions of the axes in the world, of unit length
        Math::Vector3 mAxes[3];

        /// whether each axis has a direction
        bool mValid[3] = { false, false, false };

        /// how much each axis is seen, 0 when it points at the camera and can not be picked, 1 when it is seen enough
        float mAlpha[3] = { 0.f, 0.f, 0.f };

        /// length of the axes in the world, the one that covers mPixels on the screen
        float mLength = 0.f;

        /// length of the axes on the screen, in pixels
        float mPixels = 0.f;

        /// position on the screen
        Math::Vector2 mCenter;

        /// direction from the position to the camera
        Math::Vector3 mToEye;

        /// direction opposite to the view of the camera, of unit length, the same at every point of the view
        Math::Vector3 mViewBack;

        /// side of each axis the squares of the move gizmo are on, 1 or -1, the side that faces the camera
        float mSides[3] = { 1.f, 1.f, 1.f };
    };

    /// a component of a vector
    static float &Component(Math::Vector3 &vector, int index)
    {
        return (index == 0) ? vector.x : ((index == 1) ? vector.y : vector.z);
    }

    /// a unit vector along a world axis
    static Math::Vector3 Basis(int index)
    {
        return Math::Vector3((index == 0) ? 1.f : 0.f, (index == 1) ? 1.f : 0.f, (index == 2) ? 1.f : 0.f);
    }

    /// a value rounded to a multiple of a step
    static float RoundStep(float value, float step)
    {
        return std::round(value / step) * step;
    }

    /// rotation of a transform in the world, the rotations of its parents and its own, the scales are left out
    static Math::Quaternion WorldRotation(const Transform &transform)
    {
        Math::Quaternion rotation = transform.GetRotation();
        for (TransformPtr parent = transform.GetParent().lock(); parent; parent = parent->GetParent().lock())
        {
            rotation = parent->GetRotation() * rotation;
        }
        rotation.Normalize();
        return rotation;
    }

    /// distance on the screen from a point to a segment, in pixels
    static float SegmentDistance(const Math::Vector2 &point, const Math::Vector2 &start, const Math::Vector2 &end)
    {
        const Math::Vector2 segment = end - start;
        const float lengthSquared = segment.LengthSquared();
        const float t = (lengthSquared > 0.f) ? std::clamp((point - start).Dot(segment) / lengthSquared, 0.f, 1.f) : 0.f;
        return (start + segment * t - point).Length();
    }

    /// whether a point of the screen is inside a convex polygon of the screen
    static bool InsidePolygon(const Math::Vector2 &point, const Math::Vector2 *points, int count)
    {
        bool positive = false;
        bool negative = false;
        for (int i = 0; i < count; i++)
        {
            const Math::Vector2 &a = points[i];
            const Math::Vector2 &b = points[(i + 1) % count];
            const float cross = (b.x - a.x) * (point.y - a.y) - (b.y - a.y) * (point.x - a.x);
            positive |= cross > 0.f;
            negative |= cross < 0.f;
        }
        return !(positive && negative);
    }

    /// two directions of unit length, perpendicular to each other and to an axis of unit length
    static void Perpendiculars(const Math::Vector3 &axis, Math::Vector3 &u, Math::Vector3 &v)
    {
        u = axis.Cross((std::abs(axis.x) < 0.9f) ? Basis(0) : Basis(1));
        u.Normalize();
        v = axis.Cross(u);
    }

    /// color with an alpha
    static ImU32 Color(const Math::Vector4 &color, float alpha = 1.f, float shade = 1.f)
    {
        return ImGui::GetColorU32(ImVec4(color.x * shade, color.y * shade, color.z * shade, color.w * alpha));
    }

    /// set the gizmo of the entity in this frame, false when it is not in front of the camera
    bool MakeFrame(const CameraProjection &projection, const Transform &transform, EditorTools::Tool tool, bool global, Frame &frame) const
    {
        Math::Matrix44 world;
        transform.GetWorldMatrix(world);
        frame.mPosition = world.Row3(3);
        frame.mPixels = sGizmoSize * ImGui::GetFontSize();
        if (!projection.PixelsToWorld(frame.mPosition, frame.mPixels, frame.mLength) || !projection.WorldToScreen(frame.mPosition, frame.mCenter))
        {
            return false;
        }
        frame.mToEye = projection.DirectionToCamera(frame.mPosition);
        frame.mViewBack = -projection.GetForward();
        if (!frame.mViewBack.Normalize())
        {
            frame.mViewBack = frame.mToEye;
        }

        // the axes of the world, of the entity with its scale left out, a scale is always along the axes of the entity
        const Math::Quaternion rotation = WorldRotation(transform);
        for (int axis = 0; axis < 3; axis++)
        {
            if ((tool == EditorTools::Tool::Scale) || ((tool == EditorTools::Tool::Move) && !global))
            {
                frame.mAxes[axis] = world.Row3(axis);
                frame.mValid[axis] = frame.mAxes[axis].Normalize();
            }
            else
            {
                frame.mAxes[axis] = global ? Basis(axis) : rotation.Rotate(Basis(axis));
                frame.mValid[axis] = true;
            }
            frame.mSides[axis] = (frame.mAxes[axis].Dot(frame.mToEye) >= 0.f) ? 1.f : -1.f;

            // an axis that points almost at the camera is short on the screen, it fades out and can not be picked
            Math::Vector2 end;
            frame.mAlpha[axis] = 0.f;
            if (frame.mValid[axis] && projection.WorldToScreen(frame.mPosition + frame.mAxes[axis] * frame.mLength, end))
            {
                const float fraction = (end - frame.mCenter).Length() / frame.mPixels;
                frame.mAlpha[axis] = std::clamp((fraction - sAxisHideFraction) / (sAxisShowFraction - sAxisHideFraction), 0.f, 1.f);
            }
        }
        return true;
    }

    /// the square of a plane of the move gizmo on the screen, in the corner of its two axes that faces the camera, false when the plane is seen
    /// edge on, alpha tells how much it is seen
    bool PlaneSquare(const CameraProjection &projection, const Frame &frame, int normalAxis, Math::Vector2 (&square)[4], float &alpha) const
    {
        const int a = (normalAxis + 1) % 3;
        const int b = (normalAxis + 2) % 3;
        Math::Vector3 normal = frame.mAxes[a].Cross(frame.mAxes[b]);
        if (!frame.mValid[a] || !frame.mValid[b] || !normal.Normalize())
        {
            return false;
        }
        alpha = std::clamp((std::abs(normal.Dot(frame.mToEye)) - sPlaneHideFacing) / (sPlaneShowFacing - sPlaneHideFacing), 0.f, 1.f);
        if (alpha <= 0.f)
        {
            return false;
        }
        const float signA = frame.mSides[a];
        const float signB = frame.mSides[b];
        const float corners[4][2] = { { sPlaneStart, sPlaneStart }, { sPlaneEnd, sPlaneStart }, { sPlaneEnd, sPlaneEnd }, { sPlaneStart, sPlaneEnd } };
        for (int i = 0; i < 4; i++)
        {
            const Math::Vector3 corner = frame.mPosition + frame.mAxes[a] * (signA * corners[i][0] * frame.mLength) +
                frame.mAxes[b] * (signB * corners[i][1] * frame.mLength);
            if (!projection.WorldToScreen(corner, square[i]))
            {
                return false;
            }
        }
        return true;
    }

    /// the points of a ring of the rotate gizmo in the world, and whether each is on the half that faces the camera, the half in front of the plane
    /// across the view, so a ring that faces the view is whole wherever it is on the screen
    static void RingPoints(const Frame &frame, int axis, std::vector<Math::Vector3> &points, std::vector<bool> &front)
    {
        Math::Vector3 u;
        Math::Vector3 v;
        Perpendiculars(frame.mAxes[axis], u, v);
        points.resize(sRingSegments + 1);
        front.resize(sRingSegments + 1);
        for (size_t i = 0; i <= sRingSegments; i++)
        {
            const float angle = 2.f * Math::PI * static_cast<float>(i) / static_cast<float>(sRingSegments);
            const Math::Vector3 offset = u * std::cos(angle) + v * std::sin(angle);
            points[i] = frame.mPosition + offset * frame.mLength;
            front[i] = offset.Dot(frame.mViewBack) > -sRingBackTolerance;
        }
    }

    /// the handle under the mouse, none when it is over no handle
    Handle Pick(const CameraProjection &projection, const Frame &frame, EditorTools::Tool tool, const Math::Vector2 &mouse)
    {
        float closest = sPickPixels;
        Handle picked;
        if (tool == EditorTools::Tool::Move)
        {
            // a plane square, then the closest arrow
            for (int axis = 0; axis < 3; axis++)
            {
                Math::Vector2 square[4];
                float alpha = 0.f;
                if (PlaneSquare(projection, frame, axis, square, alpha) && InsidePolygon(mouse, square, 4))
                {
                    return { Part::Plane, axis };
                }
            }
        }
        if ((tool == EditorTools::Tool::Move) || (tool == EditorTools::Tool::Scale))
        {
            // the center cube of the scale gizmo, then the closest axis
            if (tool == EditorTools::Tool::Scale)
            {
                const float half = sCenterCubeSize * frame.mPixels + 2.f;
                if ((std::abs(mouse.x - frame.mCenter.x) <= half) && (std::abs(mouse.y - frame.mCenter.y) <= half))
                {
                    return { Part::Uniform, -1 };
                }
            }
            for (int axis = 0; axis < 3; axis++)
            {
                Math::Vector2 end;
                if ((frame.mAlpha[axis] > 0.f) && projection.WorldToScreen(frame.mPosition + frame.mAxes[axis] * frame.mLength, end))
                {
                    const float distance = SegmentDistance(mouse, frame.mCenter, end);
                    if (distance <= closest)
                    {
                        closest = distance;
                        picked = { Part::Axis, axis };
                    }
                }
            }
            return picked;
        }

        // the closest ring on its front half, the view ring, then the inside of the rings
        std::vector<Math::Vector3> points;
        std::vector<bool> front;
        for (int axis = 0; axis < 3; axis++)
        {
            RingPoints(frame, axis, points, front);
            Math::Vector2 previous;
            bool previousSeen = false;
            for (size_t i = 0; i < points.size(); i++)
            {
                Math::Vector2 screen;
                const bool seen = front[i] && projection.WorldToScreen(points[i], screen);
                if (seen && previousSeen)
                {
                    const float distance = SegmentDistance(mouse, previous, screen);
                    if (distance <= closest)
                    {
                        closest = distance;
                        picked = { Part::Ring, axis };
                        mPickPoint = points[i];
                    }
                }
                previous = screen;
                previousSeen = seen;
            }
        }
        const float centerDistance = (mouse - frame.mCenter).Length();
        if (std::abs(centerDistance - frame.mPixels * sViewRingScale) <= closest)
        {
            picked = { Part::ViewRing, -1 };
        }
        else if ((picked.mPart == Part::None) && (centerDistance < frame.mPixels))
        {
            picked = { Part::Free, -1 };
        }
        return picked;
    }

    /// distance along the axis of a move, from the position of the entity when the drag started, of the point of the axis closest to the ray
    /// of the camera through a position on the screen, false when the ray is almost parallel to the axis
    bool AxisDistance(const CameraProjection &projection, const Math::Vector2 &screen, float &distance) const
    {
        // the closest points of two lines, the axis has a unit length
        const Math::Ray ray = projection.ScreenRay(screen);
        const Math::Vector3 offset = mStartWorld - ray.mOrigin;
        const float b = mDirection.Dot(ray.mDirection);
        const float c = ray.mDirection.LengthSquared();
        const float d = mDirection.Dot(offset);
        const float e = ray.mDirection.Dot(offset);
        const float denominator = c - b * b;
        if (denominator <= c * sParallelLimit)
        {
            return false;
        }
        distance = (b * e - c * d) / denominator;
        return true;
    }

    /// where the ray of the camera through a position on the screen meets the plane of a square drag, false when it does not meet it in front of
    /// the camera
    bool PlaneHit(const CameraProjection &projection, const Math::Vector2 &screen, Math::Vector3 &hit) const
    {
        const Math::Ray ray = projection.ScreenRay(screen);
        float distance = 0.f;
        if (!ray.IntersectPlane(mStartWorld, mDirection, distance))
        {
            return false;
        }
        hit = ray.GetPoint(distance);
        return true;
    }

    /// start dragging a handle, nothing starts when the handle can not be dragged from where the mouse is
    void StartDrag(const CameraProjection &projection, Transform &transform, const Frame &frame, EditorTools::Tool tool, const Handle &handle)
    {
        const Math::Vector2 mouse = ImGuiLib::ToVector2(ImGui::GetIO().MousePos);
        mStartWorld = frame.mPosition;
        mStartMouse = mouse;
        mPixels = frame.mPixels;
        mLength = frame.mLength;
        mAngle = 0.f;
        mFactor = 1.f;
        switch (handle.mPart)
        {
        case Part::Axis:
            mDirection = frame.mAxes[handle.mAxis];
            if ((tool == EditorTools::Tool::Move) ? !AxisDistance(projection, mouse, mStartDistance) :
                !projection.ScreenDirection(frame.mPosition, mDirection, mTangent))
            {
                return;
            }
            break;
        case Part::Plane:
            mPlaneAxes[0] = frame.mAxes[(handle.mAxis + 1) % 3];
            mPlaneAxes[1] = frame.mAxes[(handle.mAxis + 2) % 3];
            mDirection = mPlaneAxes[0].Cross(mPlaneAxes[1]);
            if (!mDirection.Normalize() || !PlaneHit(projection, mouse, mStartHit))
            {
                return;
            }
            break;
        case Part::Ring:
            // the ring follows the mouse along its tangent at the point grabbed
            mDirection = frame.mAxes[handle.mAxis];
            mRingStart = mPickPoint - frame.mPosition;
            if (!projection.ScreenDirection(mPickPoint, mDirection.Cross(mRingStart), mTangent))
            {
                return;
            }
            break;
        case Part::ViewRing:
            mDirection = projection.GetForward();
            if (!mDirection.Normalize())
            {
                return;
            }
            mScreenAngle = std::atan2(mouse.y - frame.mCenter.y, mouse.x - frame.mCenter.x);
            mTurned = 0.f;
            break;
        case Part::Free:
            mFreeRotation = Math::Quaternion::cIdentity;
            break;
        default:
            break;
        }

        // the start of the transform, and the space of its parent that a change in the world is turned into
        mStartPosition = transform.GetPosition();
        mStartRotation = transform.GetRotation();
        mStartScale = transform.GetScale();
        Math::Matrix44 parentWorld;
        mParentRotation = Math::Quaternion::cIdentity;
        if (const TransformPtr parent = transform.GetParent().lock())
        {
            parent->GetWorldMatrix(parentWorld);
            mParentRotation = WorldRotation(*parent);
        }
        mParentValid = Math::Matrix33(parentWorld.Row3(0), parentWorld.Row3(1), parentWorld.Row3(2)).Inverse(mToParent);
        mTransform = transform.weak_from_this();
        mDrag = handle;
        mDragTool = tool;
        mDragCenter = frame.mCenter;
        std::copy(std::begin(frame.mSides), std::end(frame.mSides), std::begin(mDragSides));

        // while a handle is dragged the view is the active item of ImGui, so the drag does not move the window and no other item takes the mouse
        ImGui::SetWindowFocus();
        ImGui::SetActiveID(ImGui::GetID(sDragId), ImGui::GetCurrentWindow());
    }

    /// drag the handle: change the transform from where it was when the drag started, the release of the button ends the drag, Escape puts the
    /// transform back
    void Drag(const CameraProjection &projection, Transform &transform, const EditorTools &tools)
    {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            Stop();
            return;
        }
        ImGui::KeepAliveID(ImGui::GetID(sDragId));
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            transform.SetPosition(mStartPosition);
            transform.SetRotation(mStartRotation);
            transform.SetScale(mStartScale);
            Stop();
            return;
        }

        // Ctrl held turns snapping on or off for the drag
        const ImGuiIO &io = ImGui::GetIO();
        const bool snap = tools.IsSnapping() != io.KeyCtrl;
        switch (mDragTool)
        {
        case EditorTools::Tool::Move:
            DragMove(projection, transform, snap, tools.IsGlobal(), tools.GetMoveStep());
            break;
        case EditorTools::Tool::Rotate:
            DragRotate(projection, transform, snap, tools.GetRotateStep());
            break;
        case EditorTools::Tool::Scale:
            DragScale(transform, snap, tools.GetScaleStep());
            break;
        default:
            break;
        }
    }

    /// move along an arrow or in the plane of a square, snapped to the grid of the world when global, in steps along the axes when local
    void DragMove(const CameraProjection &projection, Transform &transform, bool snap, bool global, float step)
    {
        const Math::Vector2 mouse = ImGuiLib::ToVector2(ImGui::GetIO().MousePos);
        Math::Vector3 offset;
        if (mDrag.mPart == Part::Axis)
        {
            float distance = 0.f;
            if (!AxisDistance(projection, mouse, distance))
            {
                return;
            }
            const float along = (snap && !global) ? RoundStep(distance - mStartDistance, step) : (distance - mStartDistance);
            offset = mDirection * along;
        }
        else
        {
            Math::Vector3 hit;
            if (!PlaneHit(projection, mouse, hit))
            {
                return;
            }
            offset = hit - mStartHit;
            if (snap && !global)
            {
                offset = mPlaneAxes[0] * RoundStep(offset.Dot(mPlaneAxes[0]), step) + mPlaneAxes[1] * RoundStep(offset.Dot(mPlaneAxes[1]), step);
            }
        }

        // global snapping puts the coordinates that move on the grid, the arrow's axis or the two axes of the plane
        Math::Vector3 position = mStartWorld + offset;
        if (snap && global)
        {
            for (int axis = 0; axis < 3; axis++)
            {
                const bool moves = (mDrag.mPart == Part::Axis) ? (axis == mDrag.mAxis) : (axis != mDrag.mAxis);
                if (moves)
                {
                    Component(position, axis) = RoundStep(Component(position, axis), step);
                }
            }
        }

        // the offset in the world is turned into one in the space of the parent, the space of the local position
        if (mParentValid)
        {
            transform.SetPosition(mStartPosition + (position - mStartWorld) * mToParent);
        }
    }

    /// rotate about the axis of a ring, the direction of the view, or freely, in steps of degrees when snapping
    void DragRotate(const CameraProjection &projection, Transform &transform, bool snap, float step)
    {
        const ImGuiIO &io = ImGui::GetIO();
        const Math::Vector2 mouse = ImGuiLib::ToVector2(io.MousePos);
        Math::Quaternion turn;
        if (mDrag.mPart == Part::Ring)
        {
            // the arc the mouse moves along the tangent, over the radius of the ring
            const float arc = (mouse - mStartMouse).Dot(mTangent);
            mAngle = Math::ToDegrees(arc / mPixels);
            mAngle = snap ? RoundStep(mAngle, step) : mAngle;
            turn = Math::Quaternion::FromAxisAngle(mDirection, Math::ToRadians(mAngle));
        }
        else if (mDrag.mPart == Part::ViewRing)
        {
            // the angle of the mouse about the center, a turn up on the screen from the right is a positive turn about the direction of the view
            const float screenAngle = std::atan2(mouse.y - mDragCenter.y, mouse.x - mDragCenter.x);
            float delta = screenAngle - mScreenAngle;
            delta -= (delta > Math::PI) ? 2.f * Math::PI : ((delta < -Math::PI) ? -2.f * Math::PI : 0.f);
            mTurned += delta;
            mScreenAngle = screenAngle;
            mAngle = Math::ToDegrees(-mTurned);
            mAngle = snap ? RoundStep(mAngle, step) : mAngle;
            turn = Math::Quaternion::FromAxisAngle(mDirection, Math::ToRadians(mAngle));
        }
        else
        {
            // the mouse rolls the entity like a ball, the side that faces the camera follows it
            const Math::Vector2 delta = ImGuiLib::ToVector2(io.MouseDelta);
            const float distance = delta.Length();
            if (distance > 0.f)
            {
                const Math::Vector3 axis = projection.GetUp() * -delta.x + projection.GetRight() * -delta.y;
                mFreeRotation = Math::Quaternion::FromAxisAngle(axis, distance / mPixels) * mFreeRotation;
                mFreeRotation.Normalize();
            }
            turn = mFreeRotation;
        }

        // a turn in the world is a turn of the local rotation in the space of the parent
        Math::Quaternion parentInverse;
        mParentRotation.Inverse(parentInverse);
        Math::Quaternion rotation = parentInverse * turn * mParentRotation * mStartRotation;
        rotation.Normalize();
        transform.SetRotation(rotation);
    }

    /// scale along an axis of the entity or on all of them, in steps of the factor when snapping, never to nothing
    void DragScale(Transform &transform, bool snap, float step)
    {
        const Math::Vector2 move = ImGuiLib::ToVector2(ImGui::GetIO().MousePos) - mStartMouse;
        float factor = 1.f + ((mDrag.mPart == Part::Axis) ? move.Dot(mTangent) : (move.x - move.y)) / mPixels;
        factor = snap ? 1.f + RoundStep(factor - 1.f, step) : factor;
        mFactor = std::max(factor, sMinScaleFactor);
        Math::Vector3 scale = mStartScale;
        for (int axis = 0; axis < 3; axis++)
        {
            if ((mDrag.mPart == Part::Uniform) || (axis == mDrag.mAxis))
            {
                Component(scale, axis) *= mFactor;
            }
        }
        transform.SetScale(scale);
    }

    /// fill a convex polygon of the screen, its points turned clockwise as ImGui needs for anti-aliasing
    static void FillPolygon(ImDrawList *drawList, const std::vector<Math::Vector2> &points, ImU32 color)
    {
        float area = 0.f;
        for (size_t i = 0; i < points.size(); i++)
        {
            const Math::Vector2 &a = points[i];
            const Math::Vector2 &b = points[(i + 1) % points.size()];
            area += a.x * b.y - b.x * a.y;
        }
        std::vector<ImVec2> polygon(points.begin(), points.end());
        if (area < 0.f)
        {
            std::reverse(polygon.begin(), polygon.end());
        }
        drawList->AddConvexPolyFilled(polygon.data(), static_cast<int>(polygon.size()), color);
    }

    /// draw a face of a solid when it faces the camera, shaded by how much it faces it
    static void DrawFace(ImDrawList *drawList, const CameraProjection &projection, const std::vector<Math::Vector3> &corners, const Math::Vector3 &outward,
        const Math::Vector4 &color, float alpha)
    {
        Math::Vector3 center;
        for (const Math::Vector3 &corner : corners)
        {
            center += corner;
        }
        center /= static_cast<float>(corners.size());
        Math::Vector3 normal = outward;
        if (!normal.Normalize())
        {
            return;
        }
        const float facing = normal.Dot(projection.DirectionToCamera(center));
        if (facing <= 0.f)
        {
            return;
        }
        std::vector<Math::Vector2> points(corners.size());
        for (size_t i = 0; i < corners.size(); i++)
        {
            if (!projection.WorldToScreen(corners[i], points[i]))
            {
                return;
            }
        }
        FillPolygon(drawList, points, Color(color, alpha, sShadeMin + (1.f - sShadeMin) * facing));
    }

    /// draw a cone from the center of its base to its tip
    static void DrawCone(ImDrawList *drawList, const CameraProjection &projection, const Math::Vector3 &base, const Math::Vector3 &tip, float radius,
        const Math::Vector4 &color, float alpha)
    {
        Math::Vector3 axis = tip - base;
        if (!axis.Normalize())
        {
            return;
        }
        Math::Vector3 u;
        Math::Vector3 v;
        Perpendiculars(axis, u, v);
        std::vector<Math::Vector3> rim(sConeSegments);
        for (size_t i = 0; i < sConeSegments; i++)
        {
            const float angle = 2.f * Math::PI * static_cast<float>(i) / static_cast<float>(sConeSegments);
            rim[i] = base + u * (std::cos(angle) * radius) + v * (std::sin(angle) * radius);
        }
        std::vector<Math::Vector3> points = rim;
        points.push_back(tip);
        const ImDrawListFlags flags = BeginSolid(drawList, projection, points, color, alpha);
        DrawFace(drawList, projection, rim, -axis, color, alpha);
        for (size_t i = 0; i < sConeSegments; i++)
        {
            const Math::Vector3 &a = rim[i];
            const Math::Vector3 &b = rim[(i + 1) % sConeSegments];
            Math::Vector3 outward = (a - tip).Cross(b - tip);
            if (outward.Dot((a + b) * 0.5f - base) < 0.f)
            {
                outward = -outward;
            }
            DrawFace(drawList, projection, { tip, a, b }, outward, color, alpha);
        }
        drawList->Flags = flags;
    }

    /// the convex hull of points of the screen, its corners in order
    static std::vector<Math::Vector2> ConvexHull(std::vector<Math::Vector2> points)
    {
        std::sort(points.begin(), points.end(), [](const Math::Vector2 &a, const Math::Vector2 &b) { return (a.x < b.x) || ((a.x == b.x) && (a.y < b.y)); });
        if (points.size() < 3)
        {
            return points;
        }
        const auto turn = [](const Math::Vector2 &o, const Math::Vector2 &a, const Math::Vector2 &b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
        std::vector<Math::Vector2> hull(points.size() * 2);
        size_t count = 0;
        for (size_t i = 0; i < points.size(); i++)
        {
            while ((count >= 2) && (turn(hull[count - 2], hull[count - 1], points[i]) <= 0.f))
            {
                count--;
            }
            hull[count++] = points[i];
        }
        for (size_t i = points.size() - 1, lower = count + 1; i-- > 0;)
        {
            while ((count >= lower) && (turn(hull[count - 2], hull[count - 1], points[i]) <= 0.f))
            {
                count--;
            }
            hull[count++] = points[i];
        }
        hull.resize(count - 1);
        return hull;
    }

    /// start drawing a solid: its outline on the screen, the convex shape its points cover, is filled anti-aliased in its darkest shade so its
    /// edge is smooth, then its faces are drawn over it without anti-aliasing, the soft edges of two faces side by side would overlap and show
    /// their shared edge as a line; a faded solid has no outline, its faces would blend over it twice; returns the flags of the draw list to
    /// put back once the faces are drawn
    static ImDrawListFlags BeginSolid(ImDrawList *drawList, const CameraProjection &projection, const std::vector<Math::Vector3> &points,
        const Math::Vector4 &color, float alpha)
    {
        const ImDrawListFlags flags = drawList->Flags;
        std::vector<Math::Vector2> screen(points.size());
        bool seen = alpha >= 1.f;
        for (size_t i = 0; seen && (i < points.size()); i++)
        {
            seen = projection.WorldToScreen(points[i], screen[i]);
        }
        if (seen)
        {
            const std::vector<Math::Vector2> hull = ConvexHull(std::move(screen));
            if (hull.size() >= 3)
            {
                FillPolygon(drawList, hull, Color(color, alpha, sShadeMin));
            }
        }
        drawList->Flags &= ~ImDrawListFlags_AntiAliasedFill;
        return flags;
    }

    /// draw a cube at a center, along three axes of unit length, with half its size
    static void DrawCube(ImDrawList *drawList, const CameraProjection &projection, const Math::Vector3 &center, const Math::Vector3 (&axes)[3], float half,
        const Math::Vector4 &color, float alpha)
    {
        std::vector<Math::Vector3> points;
        for (float x : { -half, half })
        {
            for (float y : { -half, half })
            {
                for (float z : { -half, half })
                {
                    points.push_back(center + axes[0] * x + axes[1] * y + axes[2] * z);
                }
            }
        }
        const ImDrawListFlags flags = BeginSolid(drawList, projection, points, color, alpha);
        for (int axis = 0; axis < 3; axis++)
        {
            const Math::Vector3 a = axes[(axis + 1) % 3] * half;
            const Math::Vector3 b = axes[(axis + 2) % 3] * half;
            for (float side : { -1.f, 1.f })
            {
                const Math::Vector3 faceCenter = center + axes[axis] * (side * half);
                DrawFace(drawList, projection, { faceCenter + a + b, faceCenter + a - b, faceCenter - a - b, faceCenter - a + b }, axes[axis] * side, color, alpha);
            }
        }
        drawList->Flags = flags;
    }

    /// color of a handle, the color of the selection when it is the handle dragged or under the mouse
    Math::Vector4 HandleColor(const Handle &handle, const Math::Vector4 &color) const
    {
        const Handle &active = IsDragging() ? mDrag : mHovered;
        return (handle == active) ? sActiveColor : color;
    }

    /// the axes in the order they are drawn, the farthest first so the nearer ones cover it
    static void AxesFarFirst(const CameraProjection &projection, const Frame &frame, int (&order)[3])
    {
        order[0] = 0;
        order[1] = 1;
        order[2] = 2;
        std::sort(order, order + 3, [&](int a, int b)
        {
            return projection.WorldToCamera(frame.mPosition + frame.mAxes[a] * frame.mLength).z >
                projection.WorldToCamera(frame.mPosition + frame.mAxes[b] * frame.mLength).z;
        });
    }

    /// draw the gizmo of the tool over the view
    void Draw(const CameraProjection &projection, const Frame &frame, EditorTools::Tool tool) const
    {
        ImDrawList *drawList = ImGui::GetWindowDrawList();
        drawList->PushClipRect(projection.GetOrigin(), projection.GetOrigin() + projection.GetSize(), true);
        const float thickness = EditorGizmo::LineThickness();
        switch (tool)
        {
        case EditorTools::Tool::Move:
            DrawMove(drawList, projection, frame, thickness);
            break;
        case EditorTools::Tool::Rotate:
            DrawRotate(drawList, projection, frame, thickness);
            break;
        case EditorTools::Tool::Scale:
            DrawScale(drawList, projection, frame, thickness);
            break;
        default:
            break;
        }
        drawList->PopClipRect();
    }

    /// draw the move gizmo: a square for each plane, then an arrow for each axis
    void DrawMove(ImDrawList *drawList, const CameraProjection &projection, const Frame &frame, float thickness) const
    {
        for (int axis = 0; axis < 3; axis++)
        {
            Math::Vector2 square[4];
            float alpha = 0.f;
            if (PlaneSquare(projection, frame, axis, square, alpha))
            {
                const Math::Vector4 color = HandleColor({ Part::Plane, axis }, sAxisColors[axis]);
                FillPolygon(drawList, std::vector<Math::Vector2>(square, square + 4), Color(color, alpha * sPlaneFillAlpha));
                const ImVec2 outline[4] = { square[0], square[1], square[2], square[3] };
                drawList->AddPolyline(outline, 4, Color(color, alpha), ImDrawFlags_Closed, thickness * 0.5f);
            }
        }
        int order[3];
        AxesFarFirst(projection, frame, order);
        for (int axis : order)
        {
            if (frame.mAlpha[axis] > 0.f)
            {
                const Math::Vector4 color = HandleColor({ Part::Axis, axis }, sAxisColors[axis]);
                DrawArrow(drawList, projection, frame.mPosition, frame.mPosition + frame.mAxes[axis] * frame.mLength, color, frame.mAlpha[axis], thickness,
                    1.f - sArrowShaft, sConeRadius);
            }
        }
    }

    /// draw an arrow from a start to its tip, a shaft then a cone, the length of the cone and its radius are parts of the length of the arrow
    static void DrawArrow(ImDrawList *drawList, const CameraProjection &projection, const Math::Vector3 &start, const Math::Vector3 &tip, const Math::Vector4 &color,
        float alpha, float thickness, float headLength, float headRadius)
    {
        Math::Vector2 startScreen;
        Math::Vector2 base;
        const Math::Vector3 baseWorld = tip + (start - tip) * headLength;
        if (!projection.WorldToScreen(start, startScreen) || !projection.WorldToScreen(baseWorld, base))
        {
            return;
        }
        drawList->AddLine(startScreen, base, Color(color, alpha), thickness);
        DrawCone(drawList, projection, baseWorld, tip, (tip - start).Length() * headRadius, color, alpha);
    }

    /// draw the rotate gizmo: the outline of the inside, the front half of each ring, the view ring, and the angle turned while a ring is dragged
    void DrawRotate(ImDrawList *drawList, const CameraProjection &projection, const Frame &frame, float thickness) const
    {
        const Handle &active = IsDragging() ? mDrag : mHovered;
        if (active.mPart == Part::Free)
        {
            drawList->AddCircleFilled(frame.mCenter, frame.mPixels, Color(sFreeColor, sFreeFillAlpha), sRingSegments);
        }
        drawList->AddCircle(frame.mCenter, frame.mPixels, Color(sFreeColor, sFreeOutlineAlpha), sRingSegments, 1.f);

        // the angle turned, a fan from the start of the drag, its triangles are not anti-aliased: the soft edges of two triangles side by side
        // would overlap and show their shared edge as a line
        if (IsDragging() && (mDrag.mPart == Part::Ring) && (mAngle != 0.f))
        {
            const ImDrawListFlags flags = drawList->Flags;
            drawList->Flags &= ~ImDrawListFlags_AntiAliasedFill;
            const Math::Vector3 &axis = frame.mAxes[mDrag.mAxis];
            const int steps = std::max(2, static_cast<int>(std::abs(mAngle) / 360.f * static_cast<float>(sRingSegments)) + 1);
            Math::Vector2 previous;
            bool previousSeen = false;
            for (int i = 0; i <= steps; i++)
            {
                const float angle = Math::ToRadians(mAngle) * static_cast<float>(i) / static_cast<float>(steps);
                Math::Vector3 offset = Math::Quaternion::FromAxisAngle(axis, angle).Rotate(mRingStart);
                Math::Vector2 screen;
                const bool seen = offset.Normalize() && projection.WorldToScreen(frame.mPosition + offset * frame.mLength, screen);
                if (seen && previousSeen)
                {
                    drawList->AddTriangleFilled(frame.mCenter, previous, screen, Color(sActiveColor, sTurnFillAlpha));
                }
                previous = screen;
                previousSeen = seen;
            }
            drawList->Flags = flags;
        }

        // the front half of each ring, the active one last so it is on top
        std::vector<Math::Vector3> points;
        std::vector<bool> front;
        int order[3] = { 0, 1, 2 };
        if (active.mPart == Part::Ring)
        {
            std::swap(order[active.mAxis], order[2]);
        }
        for (int axis : order)
        {
            RingPoints(frame, axis, points, front);
            const ImU32 color = Color(HandleColor({ Part::Ring, axis }, sAxisColors[axis]));
            Math::Vector2 previous;
            bool previousSeen = false;
            for (size_t i = 0; i < points.size(); i++)
            {
                Math::Vector2 screen;
                const bool seen = front[i] && projection.WorldToScreen(points[i], screen);
                if (seen && previousSeen)
                {
                    drawList->AddLine(previous, screen, color, thickness);
                }
                previous = screen;
                previousSeen = seen;
            }
        }
        drawList->AddCircle(frame.mCenter, frame.mPixels * sViewRingScale, Color(HandleColor({ Part::ViewRing, -1 }, sViewRingColor)), sRingSegments, thickness);
    }

    /// draw the scale gizmo: an axis with a cube at its end for each axis, stretched while it is dragged, and the center cube
    void DrawScale(ImDrawList *drawList, const CameraProjection &projection, const Frame &frame, float thickness) const
    {
        int order[3];
        AxesFarFirst(projection, frame, order);
        for (int axis : order)
        {
            const bool stretched = IsDragging() && ((mDrag.mPart == Part::Uniform) || (mDrag.mAxis == axis));
            const Math::Vector3 end = frame.mPosition + frame.mAxes[axis] * (frame.mLength * (stretched ? mFactor : 1.f));
            Math::Vector2 endScreen;
            if ((frame.mAlpha[axis] <= 0.f) || !projection.WorldToScreen(end, endScreen))
            {
                continue;
            }
            const Math::Vector4 color = HandleColor({ Part::Axis, axis }, sAxisColors[axis]);
            drawList->AddLine(frame.mCenter, endScreen, Color(color, frame.mAlpha[axis]), thickness);
            DrawCube(drawList, projection, end, frame.mAxes, frame.mLength * sAxisCubeSize, color, frame.mAlpha[axis]);
        }
        DrawCube(drawList, projection, frame.mPosition, frame.mAxes, frame.mLength * sCenterCubeSize, HandleColor({ Part::Uniform, -1 }, sCenterColor), 1.f);
    }

    /// id of the active item of ImGui while a handle is dragged
    inline static const char *sDragId = "##Gizmo";

    /// length of the axes of the gizmo, in font sizes
    inline static constexpr float sGizmoSize = 7.f;

    /// thickness of the lines, in font sizes
    inline static constexpr float sLineThickness = 0.17f;

    /// distance from a handle, in pixels, within which the mouse picks it
    inline static constexpr float sPickPixels = 7.f;

    /// an axis shorter than this part of its length on the screen points almost at the camera, it is hidden and can not be picked
    inline static constexpr float sAxisHideFraction = 0.2f;

    /// an axis longer than this part of its length on the screen is drawn whole, between the two it fades
    inline static constexpr float sAxisShowFraction = 0.35f;

    /// a plane that faces the camera less than this is seen edge on, it is hidden and can not be picked
    inline static constexpr float sPlaneHideFacing = 0.1f;

    /// a plane that faces the camera more than this is drawn whole, between the two it fades
    inline static constexpr float sPlaneShowFacing = 0.25f;

    /// start and end of the square of a plane along its two axes, in lengths of the axes
    inline static constexpr float sPlaneStart = 0.1f;
    inline static constexpr float sPlaneEnd = 0.35f;

    /// alpha of the fill of the square of a plane
    inline static constexpr float sPlaneFillAlpha = 0.35f;

    /// where the shaft of an arrow ends and its cone starts, in lengths of the axes
    inline static constexpr float sArrowShaft = 1.f - EditorGizmo::cArrowHeadLength;

    /// radius of the cone of an arrow, in lengths of the axes
    inline static constexpr float sConeRadius = EditorGizmo::cArrowHeadRadius;

    /// number of sides of a cone
    inline static constexpr size_t sConeSegments = 16;

    /// half the size of the cube at the end of a scale axis, in lengths of the axes
    inline static constexpr float sAxisCubeSize = 0.06f;

    /// half the size of the center cube of the scale gizmo, in lengths of the axes
    inline static constexpr float sCenterCubeSize = 0.08f;

    /// number of segments of a ring
    inline static constexpr size_t sRingSegments = 64;

    /// a point of a ring is on its front half while it is no more than this behind the plane that faces the camera, so a ring seen face on is whole
    inline static constexpr float sRingBackTolerance = 0.05f;

    /// size of the view ring, in lengths of the axes
    inline static constexpr float sViewRingScale = 1.15f;

    /// alpha of the fill of the inside of the rings while it is under the mouse or dragged
    inline static constexpr float sFreeFillAlpha = 0.1f;

    /// alpha of the outline of the inside of the rings
    inline static constexpr float sFreeOutlineAlpha = 0.35f;

    /// alpha of the fill of the angle turned
    inline static constexpr float sTurnFillAlpha = 0.3f;

    /// darkest shade of a face of a solid, the one seen edge on
    inline static constexpr float sShadeMin = 0.55f;

    /// below this squared sine of the angle between the ray of the mouse and the axis of a move, the two are parallel and the entity stays where it is
    inline static constexpr float sParallelLimit = 1e-3f;

    /// smallest factor of a scale, a scale never goes to nothing
    inline static constexpr float sMinScaleFactor = 0.01f;

    /// colors of the axes, x, y and z
    inline static const Math::Vector4 sAxisColors[3] = { Math::Vector4(219.f / 255.f, 62.f / 255.f, 29.f / 255.f, 1.f),
        Math::Vector4(154.f / 255.f, 243.f / 255.f, 72.f / 255.f, 1.f), Math::Vector4(58.f / 255.f, 122.f / 255.f, 237.f / 255.f, 1.f) };

    /// color of the handle under the mouse or dragged
    inline static const Math::Vector4 sActiveColor = Math::Vector4(1.f, 230.f / 255.f, 4.f / 255.f, 1.f);

    /// color of the view ring
    inline static const Math::Vector4 sViewRingColor = Math::Vector4(0.8f, 0.8f, 0.8f, 1.f);

    /// color of the inside of the rings
    inline static const Math::Vector4 sFreeColor = Math::Vector4(0.8f, 0.8f, 0.8f, 1.f);

    /// color of the center cube of the scale gizmo
    inline static const Math::Vector4 sCenterColor = Math::Vector4(0.8f, 0.8f, 0.8f, 1.f);

    /// handle under the mouse
    Handle mHovered;

    /// handle dragged, none when nothing is dragged
    Handle mDrag;

    /// tool of the drag
    EditorTools::Tool mDragTool = EditorTools::Tool::Move;

    /// transform dragged
    TransformWeakPtr mTransform;

    /// point of a ring picked under the mouse, in the world
    Math::Vector3 mPickPoint;

    /// position of the entity in the world when the drag started
    Math::Vector3 mStartWorld;

    /// mouse when the drag started
    Math::Vector2 mStartMouse;

    /// center of the gizmo on the screen when the drag started
    Math::Vector2 mDragCenter;

    /// sides of the axes the squares of the move gizmo were on when the drag started, they stay there during the drag
    float mDragSides[3] = { 1.f, 1.f, 1.f };

    /// length of the axes on the screen and in the world when the drag started
    float mPixels = 0.f;
    float mLength = 0.f;

    /// local position, rotation and scale when the drag started, Escape puts them back
    Math::Vector3 mStartPosition;
    Math::Quaternion mStartRotation;
    Math::Vector3 mStartScale;

    /// inverse of the axes of the world matrix of the parent, the identity for a root, an offset in the world times it is a local one
    Math::Matrix33 mToParent;

    /// whether the parent has an inverse, a local offset can be found
    bool mParentValid = false;

    /// rotation of the parent in the world
    Math::Quaternion mParentRotation;

    /// direction of the drag in the world: the axis of an arrow or a ring, the normal of a plane, the direction of the view
    Math::Vector3 mDirection;

    /// the two axes of the plane of a square
    Math::Vector3 mPlaneAxes[2];

    /// distance along the axis of the point under the mouse when an arrow drag started
    float mStartDistance = 0.f;

    /// point of the plane under the mouse when a square drag started
    Math::Vector3 mStartHit;

    /// direction on the screen the mouse follows: the tangent of a ring at the point grabbed, the axis of a scale
    Math::Vector2 mTangent;

    /// offset from the center to the point of a ring grabbed, in the world
    Math::Vector3 mRingStart;

    /// angle of the mouse about the center in the last frame, for the view ring
    float mScreenAngle = 0.f;

    /// angle the mouse turned about the center since the drag started, for the view ring
    float mTurned = 0.f;

    /// rotation of a free drag so far, in the world
    Math::Quaternion mFreeRotation;

    /// angle turned, in degrees
    float mAngle = 0.f;

    /// factor of the scale
    float mFactor = 1.f;
};

//==============================================================================================================================================================================

/// constructs editor gizmo
EditorGizmo::EditorGizmo() : mImpl(EditorGizmo::Impl::MakeUniquePtr()) {}

/// destructor
EditorGizmo::~EditorGizmo() = default;

/// creates a smart pointer version of the editor gizmo
EditorGizmoPtr EditorGizmo::MakePtr()
{
    return EditorGizmoPtr(new EditorGizmo());
}

/// run the gizmo of an entity in the view of the current panel with the tool of the editor
void EditorGizmo::Run(const CameraProjection &projection, const EntityPtr &entity, const EditorTools &tools, bool hovered)
{
    mImpl->Run(projection, entity, tools, hovered);
}

/// whether a handle is dragged
bool EditorGizmo::IsDragging() const
{
    return mImpl->IsDragging();
}

/// stop the drag, the transform stays as it is, and forget the handle under the mouse
void EditorGizmo::Stop()
{
    mImpl->Stop();
}

/// draw an arrow like the arrows of the move gizmo, from a start to its tip in the world
void EditorGizmo::DrawArrow(ImDrawList *drawList, const CameraProjection &projection, const Math::Vector3 &start, const Math::Vector3 &tip,
    const Math::Vector4 &color, float alpha, float thickness, float headLength, float headRadius)
{
    Impl::DrawArrow(drawList, projection, start, tip, color, alpha, thickness, headLength, headRadius);
}

/// color of an axis of the gizmos
const Math::Vector4 &EditorGizmo::AxisColor(int axis)
{
    return Impl::sAxisColors[std::clamp(axis, 0, 2)];
}

/// color of a handle under the mouse or dragged
const Math::Vector4 &EditorGizmo::ActiveColor()
{
    return Impl::sActiveColor;
}

/// thickness of the lines of the gizmos, in pixels
float EditorGizmo::LineThickness()
{
    return std::max(2.f, ImGui::GetFontSize() * Impl::sLineThickness);
}
#endif
