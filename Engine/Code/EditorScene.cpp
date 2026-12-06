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
#include "lCameraProjection.h"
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
    explicit Impl(const EditorSelectionPtr &selection, const EditorToolsPtr &tools, int index) :
        mName((index == 0) ? std::string("Scene") : std::format("Scene {}", index + 1)), mSelection(selection), mTools(tools),
        mGizmo(EditorGizmo::MakePtr()), mWindowOpen(true)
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
            RunPan(hovered, viewOrigin, viewportPanelSize);
            mCamera.Post(*engine, mViewId);

            // the shapes and the icons are drawn in the view with the scene, so the part an object is in front of is seen through the object,
            // the gizmo is drawn over the view with the panel
            RunSelectedCamera(*engine, viewportPanelSize.x / viewportPanelSize.y);
            CameraProjection projection;
            if (mCamera.GetProjection(ImGuiLib::ToVector2(viewOrigin), ImGuiLib::ToVector2(viewportPanelSize), projection))
            {
                RunSelectedLight(*engine, projection);
                RunIcons(*engine);
                mGizmo->Run(projection, mSelectedEntity.lock(), *mTools, hovered && !mFlying && !mPanning);
            }
            else
            {
                mGizmo->Stop();
            }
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

private:
    /// stop what the mouse does in the view: fly, pan and drag the gizmo
    void StopMouse()
    {
        mFlying = false;
        mPanning = false;
        mGizmo->Stop();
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
                mPanScale = sPanDepth / projection.PixelsPerUnit();
                const EntityPtr entity = mSelectedEntity.lock();
                if (const TransformPtr transform = entity ? entity->Transform().lock() : nullptr)
                {
                    Math::Matrix44 world;
                    transform->GetWorldMatrix(world);
                    const float depth = projection.WorldToCamera(world.Row3(3)).z;
                    if (depth > projection.GetNearPlane())
                    {
                        mPanScale = depth / projection.PixelsPerUnit();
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
    /// W, A, S and D move it forward, left, back and right, E and Q up and down, and Shift makes it faster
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
        mCamera.Turn(io.MouseDelta.x * sTurnSpeed, io.MouseDelta.y * sTurnSpeed);

        const float distance = sMoveSpeed * io.DeltaTime * (io.KeyShift ? sFastFactor : 1.f);
        const auto axis = [](ImGuiKey positive, ImGuiKey negative)
        {
            return (ImGui::IsKeyDown(positive) ? 1.f : 0.f) - (ImGui::IsKeyDown(negative) ? 1.f : 0.f);
        };
        mCamera.Move(Math::Vector3(axis(ImGuiKey_D, ImGuiKey_A) * distance, axis(ImGuiKey_E, ImGuiKey_Q) * distance, axis(ImGuiKey_W, ImGuiKey_S) * distance));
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

    /// editor scene dialog name
    std::string mName;

    /// selection of the editor
    EditorSelectionPtr mSelection;

    /// tools of the editor, shared by the panels
    EditorToolsPtr mTools;

    /// gizmo of the selected entity in this panel
    EditorGizmoPtr mGizmo;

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
#endif
