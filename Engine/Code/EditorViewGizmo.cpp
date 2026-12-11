//==============================================================================================================================================================================
/// \file
/// \brief     Editor View Gizmo
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorViewGizmo.h"
#include "lEditorGizmo.h"
#include "lCameraProjection.h"
#include "lImGuiLib.h"

/// \cond
#include <algorithm>
#include <cfloat>
#include <cmath>
/// \endcond

using namespace Lumen;

/// EditorViewGizmo::Impl class
class EditorViewGizmo::Impl
{
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor view gizmo
    explicit Impl() = default;

    /// destructor
    ~Impl() = default;

    /// find what the mouse is over and what a left press clicked
    Click Pick(const Math::Vector2 &viewOrigin, const Math::Vector2 &viewSize, const Math::Matrix44 &cameraWorld, bool orthographic, bool hovered)
    {
        mViewOrigin = viewOrigin;
        mViewSize = viewSize;
        mHovered = Part::None;
        mOverGizmo = false;

        // a press on the gizmo keeps the mouse until it is released, nothing else in the view starts with it
        const ImGuiID pressId = ImGui::GetID(sPressId);
        if (mPressed)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                ImGui::KeepAliveID(pressId);
            }
            else
            {
                mPressed = false;
            }
        }

        Layout layout;
        if (!MakeLayout(cameraWorld, orthographic, layout))
        {
            return Click::None;
        }
        const Math::Vector2 mouse = ImGuiLib::ToVector2(ImGui::GetIO().MousePos);
        if (!hovered || mPressed)
        {
            return Click::None;
        }
        mHovered = PickPart(layout, mouse);
        mOverGizmo = (mHovered != Part::None) || ((mouse - layout.mCenter).Length() <= layout.mRadius) || InsideButton(layout, mouse);
        if (!mOverGizmo || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            return Click::None;
        }

        // the press is taken whether it clicked a part or only the space around them
        mPressed = true;
        ImGui::SetWindowFocus();
        ImGui::SetActiveID(pressId, ImGui::GetCurrentWindow());
        switch (mHovered)
        {
        case Part::AxisX:
            return Click::AxisX;
        case Part::AxisY:
            return Click::AxisY;
        case Part::AxisZ:
            return Click::AxisZ;
        case Part::NegativeX:
            return Click::AxisNegativeX;
        case Part::NegativeY:
            return Click::AxisNegativeY;
        case Part::NegativeZ:
            return Click::AxisNegativeZ;
        case Part::Center:
        {
            // the view from the other side of the axis it looks along
            static constexpr Click cPositive[3] = { Click::AxisX, Click::AxisY, Click::AxisZ };
            static constexpr Click cNegative[3] = { Click::AxisNegativeX, Click::AxisNegativeY, Click::AxisNegativeZ };
            return layout.mFromPositive ? cNegative[layout.mViewAxis] : cPositive[layout.mViewAxis];
        }
        case Part::Button:
            return Click::Toggle;
        default:
            return Click::None;
        }
    }

    /// draw the gizmo over the view of the current panel
    void Draw(const Math::Matrix44 &cameraWorld, bool orthographic) const
    {
        Layout layout;
        if (!MakeLayout(cameraWorld, orthographic, layout))
        {
            return;
        }
        ImDrawList *drawList = ImGui::GetWindowDrawList();
        drawList->PushClipRect(mViewOrigin, mViewOrigin + mViewSize, true);

        // a dark disc behind the arrows, lighter while the mouse is over the gizmo
        drawList->AddCircleFilled(layout.mCenter, layout.mRadius, ImGui::GetColorU32(ImVec4(sDiscColor.x, sDiscColor.y, sDiscColor.z, sDiscColor.w)), sDiscSegments);
        if (mOverGizmo || mPressed)
        {
            drawList->AddCircleFilled(layout.mCenter, layout.mRadius, ImGui::GetColorU32(ImVec4(sDiscHoverColor.x, sDiscHoverColor.y, sDiscHoverColor.z, sDiscHoverColor.w)),
                sDiscSegments);
        }

        // the arrows, each with its label past its tip, and the labels of the negative axes alone, from the farthest to the nearest
        const float thickness = EditorGizmo::LineThickness();
        for (int item : layout.mOrder)
        {
            const int axis = item % 3;
            const bool negative = item >= 3;
            if (layout.mAlpha[axis] <= 0.f)
            {
                continue;
            }
            const bool active = mHovered == (negative ? NegativePart(axis) : AxisPart(axis));
            const Math::Vector4 &color = active ? EditorGizmo::ActiveColor() : EditorGizmo::AxisColor(axis);
            const float alpha = layout.mAlpha[axis] * ((negative && !active) ? sGhostAlpha : 1.f);
            if (!negative)
            {
                EditorGizmo::DrawArrow(drawList, layout.mProjection, Math::Vector3(), Basis(axis), color, alpha, thickness, sHeadLength, sHeadRadius);
            }
            DrawLabel(drawList, negative ? sGhostLabels[axis] : sLabels[axis], negative ? layout.mGhostLabels[axis] : layout.mLabels[axis], color, alpha);
        }

        // in orthographic the center under the mouse shows the axis of the view from the other side, its outline and its label
        if ((mHovered == Part::Center) && layout.mOrthographic)
        {
            const Math::Vector4 &color = EditorGizmo::ActiveColor();
            const float radius = sCenterPickRadius * ImGui::GetFontSize();
            drawList->AddCircleFilled(layout.mCenter, radius, ImGui::GetColorU32(ImVec4(sCenterBackColor.x, sCenterBackColor.y, sCenterBackColor.z, sCenterBackColor.w)),
                sDiscSegments);
            drawList->AddCircle(layout.mCenter, radius, ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, sCenterOutlineAlpha)), sDiscSegments, 1.f);
            DrawLabel(drawList, layout.mFromPositive ? sGhostLabels[layout.mViewAxis] : sLabels[layout.mViewAxis], layout.mCenter, color, 1.f);
        }

        // the button, labeled with the projection it switches to
        const bool buttonActive = mHovered == Part::Button;
        drawList->AddRectFilled(layout.mButtonMin, layout.mButtonMax, ImGui::GetColorU32(ImVec4(sButtonBackColor.x, sButtonBackColor.y, sButtonBackColor.z, sButtonBackColor.w)),
            ImGui::GetStyle().FrameRounding);
        drawList->AddRectFilled(layout.mButtonMin, layout.mButtonMax, ImGui::GetColorU32(buttonActive ? ImGuiCol_ButtonHovered : ImGuiCol_Button),
            ImGui::GetStyle().FrameRounding);
        const Math::Vector4 &textColor = buttonActive ? EditorGizmo::ActiveColor() : sButtonTextColor;
        const Math::Vector2 padding = ButtonPadding();
        AddText(drawList, layout.mButtonMin + padding, ImGui::GetColorU32(ImVec4(textColor.x, textColor.y, textColor.z, textColor.w)), ButtonText(orthographic));
        drawList->PopClipRect();
    }

    /// whether the mouse is over the gizmo or holds a press on it
    [[nodiscard]] bool IsHovered() const
    {
        return mOverGizmo || mPressed;
    }

    /// forget the mouse
    void Stop()
    {
        mHovered = Part::None;
        mOverGizmo = false;
        mPressed = false;
    }

private:
    /// part of the gizmo under the mouse
    enum class Part
    {
        None,      ///< nothing
        AxisX,     ///< the X arrow or its label
        AxisY,     ///< the Y arrow or its label
        AxisZ,     ///< the Z arrow or its label
        NegativeX, ///< the label of -X or where its axis would be
        NegativeY, ///< the label of -Y or where its axis would be
        NegativeZ, ///< the label of -Z or where its axis would be
        Center,    ///< the center, in orthographic, flips the view to the other side of its axis
        Button     ///< the button under the arrows
    };

    /// where the gizmo is on the screen in this frame
    struct Layout
    {
        /// orthographic projection of the axes of the world, of unit length, turned like the camera sees them, the origin at the center of the gizmo
        CameraProjection mProjection;

        /// center of the arrows on the screen
        Math::Vector2 mCenter;

        /// radius of the disc of the arrows, in pixels
        float mRadius = 0.f;

        /// tips of the arrows on the screen
        Math::Vector2 mTips[3];

        /// centers of the labels on the screen
        Math::Vector2 mLabels[3];

        /// where the tips of the negative axes would be on the screen, opposite the arrows
        Math::Vector2 mGhostTips[3];

        /// centers of the labels of the negative axes on the screen
        Math::Vector2 mGhostLabels[3];

        /// how much each axis is seen, its arrow and its negative label, 0 when they are not drawn and can not be picked
        float mAlpha[3] = { 0.f, 0.f, 0.f };

        /// what is drawn, in the order it is drawn, the farthest first: 0 to 2 the arrows of x, y and z, 3 to 5 the labels of their negative axes
        int mOrder[6] = { 0, 1, 2, 3, 4, 5 };

        /// corners of the button
        Math::Vector2 mButtonMin;
        Math::Vector2 mButtonMax;

        /// whether the view is orthographic
        bool mOrthographic = false;

        /// axis of the world nearest to the direction of the view, x, y or z
        int mViewAxis = 0;

        /// whether the camera is on the positive side of that axis, looking toward its negative side
        bool mFromPositive = true;
    };

    /// a unit vector along a world axis
    static Math::Vector3 Basis(int axis)
    {
        return Math::Vector3((axis == 0) ? 1.f : 0.f, (axis == 1) ? 1.f : 0.f, (axis == 2) ? 1.f : 0.f);
    }

    /// part of an axis
    static Part AxisPart(int axis)
    {
        return (axis == 0) ? Part::AxisX : ((axis == 1) ? Part::AxisY : Part::AxisZ);
    }

    /// part of the negative side of an axis
    static Part NegativePart(int axis)
    {
        return (axis == 0) ? Part::NegativeX : ((axis == 1) ? Part::NegativeY : Part::NegativeZ);
    }

    /// size of the text of the gizmo, smaller than the font of the panel
    static float TextFontSize()
    {
        return ImGui::GetFontSize() * sTextScale;
    }

    /// size of a text of the gizmo on the screen
    static Math::Vector2 TextSize(const char *text)
    {
        return ImGuiLib::ToVector2(ImGui::GetFont()->CalcTextSizeA(TextFontSize(), FLT_MAX, 0.f, text));
    }

    /// draw a text of the gizmo from its top left corner
    static void AddText(ImDrawList *drawList, const Math::Vector2 &position, ImU32 color, const char *text)
    {
        drawList->AddText(ImGui::GetFont(), TextFontSize(), position, color, text);
    }

    /// space between the edges of the button and its text
    static Math::Vector2 ButtonPadding()
    {
        return ImGuiLib::ToVector2(ImGui::GetStyle().FramePadding) * sButtonPaddingScale;
    }

    /// draw a label centered on a point of the screen, over its shadow
    static void DrawLabel(ImDrawList *drawList, const char *label, const Math::Vector2 &center, const Math::Vector4 &color, float alpha)
    {
        const Math::Vector2 textSize = TextSize(label);
        const ImVec2 textPosition(center.x - textSize.x * 0.5f, center.y - textSize.y * 0.5f);
        AddText(drawList, Math::Vector2(textPosition.x + 1.f, textPosition.y + 1.f), ImGui::GetColorU32(ImVec4(sLabelShadowColor.x, sLabelShadowColor.y, sLabelShadowColor.z,
            sLabelShadowColor.w * alpha)), label);
        AddText(drawList, Math::Vector2(textPosition.x, textPosition.y), ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, color.w * alpha)), label);
    }

    /// text of the button, the projection it switches to
    static const char *ButtonText(bool orthographic)
    {
        return orthographic ? "Persp" : "Ortho";
    }

    /// distance on the screen from a point to a segment, in pixels
    static float SegmentDistance(const Math::Vector2 &point, const Math::Vector2 &start, const Math::Vector2 &end)
    {
        const Math::Vector2 segment = end - start;
        const float lengthSquared = segment.LengthSquared();
        const float t = (lengthSquared > 0.f) ? std::clamp((point - start).Dot(segment) / lengthSquared, 0.f, 1.f) : 0.f;
        return (start + segment * t - point).Length();
    }

    /// set where the gizmo is on the screen for a camera, false when the view is too small for it
    bool MakeLayout(const Math::Matrix44 &cameraWorld, bool orthographic, Layout &layout) const
    {
        const float fontSize = ImGui::GetFontSize();
        const float side = sSize * fontSize;
        const float margin = sMargin * fontSize;
        const Math::Vector2 buttonText = TextSize(ButtonText(orthographic));
        const Math::Vector2 padding = ButtonPadding();
        if ((mViewSize.x < side + 2.f * margin) || (mViewSize.y < side + buttonText.y + 2.f * padding.y + 2.f * margin))
        {
            return false;
        }
        const Math::Vector2 squareOrigin(mViewOrigin.x + mViewSize.x - margin - side, mViewOrigin.y + margin);
        layout.mCenter = squareOrigin + Math::Vector2(side * 0.5f, side * 0.5f);
        layout.mRadius = side * 0.5f;

        // the axes of the camera, without its position, looking at the origin from a distance, projected so a unit of the world is the length of an arrow
        Math::Vector3 axes[3] = { cameraWorld.Row3(0), cameraWorld.Row3(1), cameraWorld.Row3(2) };
        for (Math::Vector3 &axis : axes)
        {
            if (!axis.Normalize())
            {
                return false;
            }
        }
        Math::Matrix44 world;
        for (size_t row = 0; row < 3; row++)
        {
            world(row, 0) = axes[row].x;
            world(row, 1) = axes[row].y;
            world(row, 2) = axes[row].z;
        }
        const Math::Vector3 eye = axes[2] * -sEyeDistance;
        world(3, 0) = eye.x;
        world(3, 1) = eye.y;
        world(3, 2) = eye.z;
        const float pixels = sArrowLength * fontSize;
        if (!layout.mProjection.SetOrthographic(world, side * 0.5f / pixels, sNearPlane, squareOrigin, Math::Vector2(side, side)))
        {
            return false;
        }

        // an arrow that points almost at the camera fades out, in orthographic only the two arrows across the view are shown
        int viewAxis = 0;
        for (int axis = 1; axis < 3; axis++)
        {
            if (std::abs(axes[2].Dot(Basis(axis))) > std::abs(axes[2].Dot(Basis(viewAxis))))
            {
                viewAxis = axis;
            }
        }
        layout.mOrthographic = orthographic;
        layout.mViewAxis = viewAxis;
        layout.mFromPositive = axes[2].Dot(Basis(viewAxis)) < 0.f;
        for (int axis = 0; axis < 3; axis++)
        {
            layout.mAlpha[axis] = 0.f;
            if (!layout.mProjection.WorldToScreen(Basis(axis), layout.mTips[axis]))
            {
                continue;
            }
            const Math::Vector2 arm = layout.mTips[axis] - layout.mCenter;
            const float fraction = arm.Length() / pixels;
            layout.mAlpha[axis] = (orthographic && (axis == viewAxis)) ? 0.f :
                std::clamp((fraction - sAxisHideFraction) / (sAxisShowFraction - sAxisHideFraction), 0.f, 1.f);
            Math::Vector2 direction = arm;
            if (!direction.Normalize())
            {
                direction = Math::Vector2(0.f, -1.f);
            }
            layout.mLabels[axis] = layout.mTips[axis] + direction * (sLabelOffset * fontSize);

            // the negative axis is the mirror of the arrow through the center
            layout.mGhostTips[axis] = layout.mCenter - arm;
            layout.mGhostLabels[axis] = layout.mGhostTips[axis] - direction * (sLabelOffset * fontSize);
        }
        const auto depth = [&](int item)
        {
            return layout.mProjection.WorldToCamera(Basis(item % 3) * ((item >= 3) ? -1.f : 1.f)).z;
        };
        std::sort(std::begin(layout.mOrder), std::end(layout.mOrder), [&](int a, int b) { return depth(a) > depth(b); });

        // the button is centered under the disc
        const Math::Vector2 buttonSize(buttonText.x + 2.f * padding.x, buttonText.y + 2.f * padding.y);
        layout.mButtonMin = Math::Vector2(layout.mCenter.x - buttonSize.x * 0.5f, squareOrigin.y + side);
        layout.mButtonMax = layout.mButtonMin + buttonSize;
        return true;
    }

    /// whether a point of the screen is on the button
    static bool InsideButton(const Layout &layout, const Math::Vector2 &point)
    {
        return (point.x >= layout.mButtonMin.x) && (point.x <= layout.mButtonMax.x) && (point.y >= layout.mButtonMin.y) && (point.y <= layout.mButtonMax.y);
    }

    /// the part under a point of the screen: the button, else the nearest arrow, negative axis or label within reach, the nearer one when two are as near; a
    /// negative axis is picked from a part of its length out, the center is left to the arrows
    static Part PickPart(const Layout &layout, const Math::Vector2 &point)
    {
        if (InsideButton(layout, point))
        {
            return Part::Button;
        }
        const float fontSize = ImGui::GetFontSize();
        if (layout.mOrthographic && ((point - layout.mCenter).Length() <= sCenterPickRadius * fontSize))
        {
            return Part::Center;
        }
        Part picked = Part::None;
        float best = 0.f;
        for (int i = 5; i >= 0; i--)
        {
            const int item = layout.mOrder[i];
            const int axis = item % 3;
            const bool negative = item >= 3;
            if (layout.mAlpha[axis] <= 0.f)
            {
                continue;
            }
            float line = 0.f;
            float label = 0.f;
            if (negative)
            {
                const Math::Vector2 start = layout.mCenter + (layout.mGhostTips[axis] - layout.mCenter) * sGhostPickStart;
                line = SegmentDistance(point, start, layout.mGhostTips[axis]);
                label = (point - layout.mGhostLabels[axis]).Length() - sLabelPickRadius * fontSize;
            }
            else
            {
                line = SegmentDistance(point, layout.mCenter, layout.mTips[axis]);
                label = (point - layout.mLabels[axis]).Length() - sLabelPickRadius * fontSize;
            }
            const float distance = (std::min)(line, label);
            if ((distance <= sPickPixels) && ((picked == Part::None) || (distance < best)))
            {
                picked = negative ? NegativePart(axis) : AxisPart(axis);
                best = distance;
            }
        }
        return picked;
    }

    /// id of the active item of ImGui while a press on the gizmo is held
    inline static const char *sPressId = "##ViewGizmo";

    /// labels of the axes
    inline static const char *sLabels[3] = { "X", "Y", "Z" };

    /// labels of the negative axes
    inline static const char *sGhostLabels[3] = { "-X", "-Y", "-Z" };

    /// alpha of the label of a negative axis, dimmer than the arrows, while the mouse is not over it
    inline static constexpr float sGhostAlpha = 0.55f;

    /// part of the length of a negative axis from which the mouse picks it, nearer the center the arrows are picked
    inline static constexpr float sGhostPickStart = 0.35f;

    /// radius of the center that flips an orthographic view, in font sizes
    inline static constexpr float sCenterPickRadius = 0.7f;

    /// alpha of the outline of the center under the mouse
    inline static constexpr float sCenterOutlineAlpha = 0.6f;

    /// color of the center under the mouse, over the arrows, so its label is read
    inline static const Math::Vector4 sCenterBackColor = Math::Vector4(0.f, 0.f, 0.f, 0.75f);

    /// size of the square of the gizmo, in font sizes
    inline static constexpr float sSize = 7.125f;

    /// size of the labels and the text of the button, a part of the font size, so they fit the small gizmo and are still read
    inline static constexpr float sTextScale = 0.9f;

    /// space around the text of the button, a part of the padding of the frames of ImGui
    inline static constexpr float sButtonPaddingScale = 0.75f;

    /// space between the gizmo and the edges of the view, in font sizes
    inline static constexpr float sMargin = 0.5f;

    /// length of an arrow, in font sizes
    inline static constexpr float sArrowLength = 2.4f;

    /// distance from the tip of an arrow to the center of its label, in font sizes
    inline static constexpr float sLabelOffset = 0.6f;

    /// radius around the center of a label within which the mouse picks its arrow, in font sizes
    inline static constexpr float sLabelPickRadius = 0.45f;

    /// distance from an arrow, in pixels, within which the mouse picks it
    inline static constexpr float sPickPixels = 6.f;

    /// length of the cone of an arrow, a part of the length of the arrow, longer than in the move gizmo, the arrows are short
    inline static constexpr float sHeadLength = 0.32f;

    /// radius of the cone of an arrow, a part of the length of the arrow
    inline static constexpr float sHeadRadius = 0.12f;

    /// an arrow shorter than this part of its length on the screen points almost at the camera, it is hidden and can not be picked
    inline static constexpr float sAxisHideFraction = 0.2f;

    /// an arrow longer than this part of its length on the screen is drawn whole, between the two it fades
    inline static constexpr float sAxisShowFraction = 0.35f;

    /// distance of the eye of the projection of the axes from their origin, and its near plane
    inline static constexpr float sEyeDistance = 10.f;
    inline static constexpr float sNearPlane = 0.1f;

    /// color of the disc behind the arrows, so they are seen over a bright scene
    inline static const Math::Vector4 sDiscColor = Math::Vector4(0.f, 0.f, 0.f, 0.3f);

    /// color of the disc while the mouse is over the gizmo, drawn over the other
    inline static const Math::Vector4 sDiscHoverColor = Math::Vector4(1.f, 1.f, 1.f, 0.1f);

    /// color of the shadow of a label
    inline static const Math::Vector4 sLabelShadowColor = Math::Vector4(0.f, 0.f, 0.f, 0.8f);

    /// number of segments of the disc
    inline static constexpr int sDiscSegments = 48;

    /// color under the button, so it is seen over a bright scene
    inline static const Math::Vector4 sButtonBackColor = Math::Vector4(0.f, 0.f, 0.f, 0.6f);

    /// color of the text of the button
    inline static const Math::Vector4 sButtonTextColor = Math::Vector4(0.9f, 0.9f, 0.9f, 1.f);

    /// top left corner and size of the view, from the last pick
    Math::Vector2 mViewOrigin;
    Math::Vector2 mViewSize;

    /// part under the mouse
    Part mHovered = Part::None;

    /// whether the mouse is over the gizmo, its disc or its button
    bool mOverGizmo = false;

    /// whether a press on the gizmo is held
    bool mPressed = false;
};

/// constructs editor view gizmo
EditorViewGizmo::EditorViewGizmo() : mImpl(EditorViewGizmo::Impl::MakeUniquePtr()) {}

/// destructor
EditorViewGizmo::~EditorViewGizmo() = default;

/// creates a smart pointer version of the editor view gizmo
EditorViewGizmoPtr EditorViewGizmo::MakePtr()
{
    return EditorViewGizmoPtr(new EditorViewGizmo());
}

/// find what the mouse is over in a view and what a left press clicked
EditorViewGizmo::Click EditorViewGizmo::Pick(const Math::Vector2 &viewOrigin, const Math::Vector2 &viewSize, const Math::Matrix44 &cameraWorld, bool orthographic,
    bool hovered)
{
    return mImpl->Pick(viewOrigin, viewSize, cameraWorld, orthographic, hovered);
}

/// draw the gizmo over the view of the current panel
void EditorViewGizmo::Draw(const Math::Matrix44 &cameraWorld, bool orthographic) const
{
    mImpl->Draw(cameraWorld, orthographic);
}

/// whether the mouse is over the gizmo or holds a press on it
bool EditorViewGizmo::IsHovered() const
{
    return mImpl->IsHovered();
}

/// forget the mouse
void EditorViewGizmo::Stop()
{
    mImpl->Stop();
}
#endif
