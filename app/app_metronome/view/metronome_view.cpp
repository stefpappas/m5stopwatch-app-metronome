/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "metronome_view.h"
#include <hal/hal.h>

namespace {

constexpr auto BackgroundColor = mcui::render::Color::FromHex(0x121a28);

constexpr mcui::render::Rect CellRect(int index)
{
    const int b = index / 4;
    const int s = index % 4;
    return {int16_t(view::GridX + s * view::CellPitch), int16_t(view::GridY + b * view::CellPitch),
            int16_t(view::CellSize), int16_t(view::CellSize)};
}

bool same_scene(const view::MetronomeScene& a, const view::MetronomeScene& b)
{
    return a.yellow == b.yellow && a.green == b.green && a.brush == b.brush && a.bpm == b.bpm &&
           a.playing == b.playing && a.step == b.step && a.flash == b.flash;
}

}  // namespace

namespace view {

MetronomeView::MetronomeView()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(_caps.width * StripRows),
      _vector_scratch(_caps.width + 256),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = mcui::render::RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size(),
                   .clear_color       = BackgroundColor})
{
    _rasterizer.SetVectorScratch({_vector_scratch.data(), _vector_scratch.size() * sizeof(float)});
}

int MetronomeView::update(MetronomeScene scene)
{
    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        _touch_down  = false;
        _drawn_valid = false;
    }

    const mcui::render::Rect screen{0, 0, _caps.width, _caps.height};
    const uint32_t now = GetHAL().millis();
    scene.flash = scene.playing && scene.step >= 0 && scene.flash_ms != 0 &&
                  (now - scene.flash_ms) < 110;

    const auto touch = GetHAL().getTouchPoint();
    const bool down  = touch.num > 0 &&
                      screen.Contains({int16_t(touch.x), int16_t(touch.y), 1, 1});
    if (down && !_touch_down) {
        _pending_action = hit_test(touch.x, touch.y);
    }
    _touch_down = down;

    if (!_drawn_valid || !same_scene(scene, _drawn)) {
        render(scene);
        _drawn       = scene;
        _drawn_valid = true;
    }

    const int action = _pending_action;
    _pending_action  = kActionNone;
    return action;
}

int MetronomeView::hit_test(int x, int y) const
{
    const int cx = int(_caps.width) / 2;
    const int cy = int(_caps.height) / 2;

    // Grid cells.
    if (x >= GridX && x < GridX + 4 * CellPitch && y >= GridY && y < GridY + 4 * CellPitch) {
        const int dx = x - GridX;
        const int dy = y - GridY;
        const int col = dx / CellPitch;
        const int row = dy / CellPitch;
        if (col < 4 && row < 4 && (dx % CellPitch) < CellSize && (dy % CellPitch) < CellSize) {
            return kActionCellBase + row * 4 + col;
        }
    }

    // Brush swatches.
    if (x >= BrushX[0] && x < BrushX[0] + BrushSize && y >= BrushY && y < BrushY + BrushSize) {
        return kActionBrushYellow;
    }
    if (x >= BrushX[1] && x < BrushX[1] + BrushSize && y >= BrushY && y < BrushY + BrushSize) {
        return kActionBrushGreen;
    }

    // - and + buttons.
    const auto in_square = [](int px, int py, int sx, int sy, int half) {
        return px >= sx - half && px < sx + half && py >= sy - half && py < sy + half;
    };
    const int btn_cy = cy + 143;
    if (in_square(x, y, cx - 104, btn_cy, 26)) return kActionBpmMinus;
    if (in_square(x, y, cx + 104, btn_cy, 26)) return kActionBpmPlus;

    // Play / stop.
    if (in_square(x, y, cx, cy + 155, 42)) return kActionPlay;

    return kActionNone;
}

void MetronomeView::render(const MetronomeScene& scene)
{
    const mcui::render::Rect screen{0, 0, _caps.width, _caps.height};
    _list.Clear();
    mcui::render::Canvas canvas(_list, screen);
    draw_metronome_scene(canvas, screen, scene, _play_vertices);
    _compositor.RenderFrame(_list);
}

}  // namespace view
