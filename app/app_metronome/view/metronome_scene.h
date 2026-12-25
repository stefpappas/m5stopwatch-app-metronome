/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <UiMontserrat24.h>
#include <mooncake_ui/render/canvas.h>

namespace view {

inline constexpr int CellSize    = 54;
inline constexpr int CellPitch   = 59;
inline constexpr int GridX       = 117;
inline constexpr int GridY       = 96;
inline constexpr int BrushSize   = 54;
inline constexpr int BrushY      = 186;
inline constexpr int BrushX[2]   = {36, 376};
inline constexpr int SceneCommands = 36;

struct MetronomeScene {
    uint32_t yellow   = 0x1111;
    uint32_t green    = 0;
    int brush         = 0;
    int bpm           = 120;
    bool playing      = false;
    int step          = -1;
    uint32_t flash_ms = 0;
    bool flash        = false;  // derived: flash still visible for the playing step
};

inline void draw_metronome_scene(mcui::render::Canvas& canvas, const mcui::render::Rect& screen,
                                 const MetronomeScene& scene,
                                 std::array<mcui::render::PointF, 3>& play_vertices)
{
    using namespace mcui::render;

    constexpr auto Bg        = Color::FromHex(0x121a28);
    constexpr auto CellOff   = Color::FromHex(0x161d29);
    constexpr auto TextCol   = Color::FromHex(0xeef3fa);
    constexpr auto DimCol    = Color::FromHex(0x8b97a9);
    constexpr auto Accent    = Color::FromHex(0x5ad1a0);
    constexpr auto Gold      = Color::FromHex(0xf3c552);
    constexpr auto LineCol   = Color::FromHex(0x3d4a60);
    constexpr auto GoldDim   = Color::FromHex(0x6b5416);
    constexpr auto GreenDim  = Color::FromHex(0x1e5a44);
    constexpr auto White     = Color::FromHex(0xffffff);
    constexpr auto ButtonBg  = Color::FromHex(0x2a3346);
    constexpr auto PlayGreen = Color::FromHex(0x2f7f5c);
    constexpr auto StopRed   = Color::FromHex(0x7a3030);

    const int cx = screen.x + screen.width / 2;
    const int cy = screen.y + screen.height / 2;

    canvas.FillRect(1, screen, Bg);

    const auto centered_text = [&](uint32_t id, int center_x, int top_y, const char* str,
                                   const BitmapFont& font, Color color) {
        const auto size = font.MeasureText(str, std::strlen(str));
        canvas.Text(id, {int16_t(center_x - size.width / 2), int16_t(top_y)}, str, font, color);
    };

    // Top row: "4/4", the tempo, and the unit caption.
    centered_text(2, cx - 90, 20, "4/4", UiMontserrat24, DimCol);
    char bpm_text[8];
    std::snprintf(bpm_text, sizeof(bpm_text), "%d", scene.bpm);
    centered_text(3, cx + 10, 20, bpm_text, UiMontserrat24, TextCol);
    centered_text(4, cx + 85, 24, "BPM", UiMontserrat24, DimCol);

    // The bar as a drum tab: 4 beats x 4 sixteenths.
    for (int b = 0; b < 4; ++b) {
        for (int s = 0; s < 4; ++s) {
            const int index = b * 4 + s;
            const bool is_y = ((scene.yellow >> index) & 1u) != 0;
            const bool is_g = ((scene.green >> index) & 1u) != 0;

            Color fill   = CellOff;
            Color border = LineCol;
            if (is_y) {
                fill   = GoldDim;
                border = Gold;
            } else if (is_g) {
                fill   = GreenDim;
                border = Accent;
            }
            if (scene.flash && scene.step == index) {
                fill   = is_g ? Accent : Gold;
                border = White;
            }

            const Rect cell{int16_t(GridX + s * CellPitch), int16_t(GridY + b * CellPitch),
                            int16_t(CellSize), int16_t(CellSize)};
            canvas.RoundRect(5 + index, cell, 9, fill, 2, border);
        }
    }

    // Brushes: yellow on the left, green on the right.
    for (int i = 0; i < 2; ++i) {
        const bool selected = scene.brush == i;
        const Rect brush{int16_t(BrushX[i]), int16_t(BrushY), int16_t(BrushSize),
                         int16_t(BrushSize)};
        canvas.RoundRect(21 + i, brush, 12, i == 0 ? GoldDim : GreenDim, selected ? 4 : 2,
                         i == 0 ? Gold : Accent);
    }

    // - and + under the grid.
    const int minus_cx = cx - 104;
    const int plus_cx  = cx + 104;
    const int btn_cy   = cy + 143;
    canvas.RoundRect(23, {int16_t(minus_cx - 26), int16_t(btn_cy - 26), 52, 52}, 26, ButtonBg, 1,
                     LineCol);
    canvas.RoundRect(24, {int16_t(plus_cx - 26), int16_t(btn_cy - 26), 52, 52}, 26, ButtonBg, 1,
                     LineCol);
    canvas.RoundRect(25, {int16_t(minus_cx - 9), int16_t(btn_cy - 2), 18, 4}, 2, TextCol);
    canvas.RoundRect(26, {int16_t(plus_cx - 9), int16_t(btn_cy - 2), 18, 4}, 2, TextCol);
    canvas.RoundRect(29, {int16_t(plus_cx - 2), int16_t(btn_cy - 9), 4, 18}, 2, TextCol);

    // Play / stop.
    const int play_cy = cy + 155;
    const Rect play_rect{int16_t(cx - 42), int16_t(play_cy - 42), 84, 84};
    canvas.RoundRect(27, play_rect, 42, scene.playing ? StopRed : PlayGreen, 2,
                     scene.playing ? Color::FromHex(0xff9a9a) : Accent);
    if (scene.playing) {
        canvas.FillRect(28, {int16_t(cx - 13), int16_t(play_cy - 13), 26, 26}, White);
    } else {
        play_vertices = {{{float(cx - 14), float(play_cy - 19)},
                          {float(cx + 20), float(play_cy)},
                          {float(cx - 14), float(play_cy + 19)}}};
        static constexpr PathVerb PlayVerbs[]{PathVerb::kMoveTo, PathVerb::kLineTo,
                                              PathVerb::kLineTo, PathVerb::kClose};
        const PathView path{PlayVerbs, play_vertices.data(), uint16_t(4),
                            uint16_t(play_vertices.size())};
        canvas.FillPath(28, path, Paint::Solid(White));
    }
}

}  // namespace view
