//==============================================================================================================================================================================
/// \file
/// \brief     ImGui lib for editor support
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#ifdef EDITOR

#define IMGUI_DISABLE_OBSOLETE_FUNCTIONS
#include "imgui.h"
#include "imgui_internal.h"

#include "lMath.h"

#define MATERIAL_ICONS_HAND              "\xee\x9d\xa4" // E764
#define MATERIAL_ICONS_MOVE              "\xee\xa2\x9f" // E89F
#define MATERIAL_ICONS_ROTATE            "\xee\x80\xa8" // E028
#define MATERIAL_ICONS_SCALE             "\xef\x87\x8e" // F1CE
#define MATERIAL_ICONS_GRID_SNAP         "\xee\x8f\xac" // E3EC

#define MATERIAL_ICONS_PLAY              "\xee\x80\xb7" // E037
#define MATERIAL_ICONS_PAUSE             "\xee\x80\xb4" // E034
#define MATERIAL_ICONS_STEP              "\xee\x81\x84" // E044

#define MATERIAL_ICONS_DOT               "\xee\x81\xa1" // E061

#define MATERIAL_ICONS_CAMERA            "\xee\x81\x8b" // E04B

#define MATERIAL_ICONS_LIGHT_DIRECTIONAL "\xee\x90\xb0" // E430
#define MATERIAL_ICONS_LIGHT_POINT       "\xee\x83\xb0" // E0F0
#define MATERIAL_ICONS_LIGHT_SPOT        "\xee\x89\x9f" // E25F

#define MATERIAL_ICONS_FILE              "\xee\x89\x8d" // E24D
#define MATERIAL_ICONS_FOLDER            "\xee\x8b\x87" // E2C7
#define MATERIAL_ICONS_ASSET             "\xee\xa7\xbe" // E9FE
#define MATERIAL_ICONS_TEXTURE           "\xee\x8f\xb4" // E3F4
#define MATERIAL_ICONS_MATERIAL          "\xee\x90\x8a" // E40A
#define MATERIAL_ICONS_MESH              "\xee\xa1\xab" // E86B

namespace Lumen::ImGuiLib
{
    extern ImFont *gMaterialIconsFont;
    extern const char *gMaterialIconsFontFilename;
    extern ImWchar gMaterialIconsIconsRanges[];
    extern float gMaterialIconsFontSize;
    extern float gMaterialIconsIconsGlyphOffset;
    extern ImVec4 gLogLevelColors[];

    /// lumen theme
    void LumenTheme(bool nLight);

    /// custom version ImGui::Button with round value and draw flags
    bool Button(const char *label, float round_val, ImDrawFlags draw_flags = ImDrawFlags_None, const ImVec2 &size = ImVec2(0, 0));

    /// a position or a size of ImGui as a vector, a vector converts to ImVec2 by itself
    inline Math::Vector2 ToVector2(const ImVec2 &vector) { return Math::Vector2(vector.x, vector.y); }
}
#endif
