/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "metronome_scene.h"
#include <array>
#include <cstdint>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <vector>

namespace view {

enum MetronomeAction : int {
    kActionNone        = -1,
    kActionCellBase    = 100,
    kActionPlay        = 200,
    kActionBrushYellow = 201,
    kActionBrushGreen  = 202,
    kActionBpmMinus    = 203,
    kActionBpmPlus     = 204,
};

class MetronomeView {
public:
    MetronomeView();

    /** @brief push the app state and poll touch; returns a pending action (or kActionNone) */
    int update(MetronomeScene scene);

private:
    static constexpr int16_t StripRows = 16;

    void render(const MetronomeScene& scene);
    int hit_test(int x, int y) const;

    bool _touch_down        = false;
    int _pending_action     = kActionNone;
    bool _drawn_valid       = false;
    MetronomeScene _drawn{};
    std::array<mcui::render::PointF, 3> _play_vertices{};

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
    std::vector<float> _vector_scratch;
    std::array<mcui::render::DrawCmd, SceneCommands> _commands{};
    std::array<mcui::render::DrawCmd, SceneCommands> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
