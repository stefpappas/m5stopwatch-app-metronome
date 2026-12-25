/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_metronome.h"

#include <icon_metronome.h>
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>
#include <apps/common/audio/audio.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_timer.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace mooncake;



AppMetronome::AppMetronome()
{
    setAppInfo().name = "Metronome";
    setAppInfo().icon = const_cast<mcui::render::SurfaceView*>(&stopwatch_assets::icon_metronome);
}

void AppMetronome::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
}

void AppMetronome::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");

    _key_manager = std::make_unique<input::KeyManager>();

    /* One clock task for the life of the app, asleep on a notification while stopped. */
    if (_task == nullptr) {
        xTaskCreate(
            [](void* arg) { static_cast<AppMetronome*>(arg)->clock_task(); }, "metronome", 4096,
            this, 6, &_task);
    }

    _view = std::make_unique<view::MetronomeView>();

}

void AppMetronome::onClose()
{
    stop_clicking();

    _key_manager.reset();
    _view.reset();

    mclog::tagInfo(getAppInfo().name, "on close");
}

void AppMetronome::apply_action(int action)
{
    if (action >= view::kActionCellBase && action < view::kActionCellBase + 16) {
        const int index      = action - view::kActionCellBase;
        const uint32_t bit   = 1u << index;
        uint32_t y           = _yellow.load();
        uint32_t g           = _green.load();
        const bool was_y     = (y & bit) != 0;
        const bool was_g     = (g & bit) != 0;

        // A tap always leaves the cell holding the selected brush, or empty if it already did.
        y &= ~bit;
        g &= ~bit;
        if (_brush == 0) {
            if (!was_y) y |= bit;
        } else {
            if (!was_g) g |= bit;
        }
        _yellow.store(y);
        _green.store(g);
        return;
    }

    switch (action) {
        case view::kActionPlay:
            if (_playing.load()) {
                stop_clicking();
            } else {
                start_clicking();
            }
            break;
        case view::kActionBrushYellow:
            _brush = 0;
            break;
        case view::kActionBrushGreen:
            _brush = 1;
            break;
        case view::kActionBpmMinus:
            _bpm_value.store(std::clamp(_bpm_value.load() - 5, 40, 240));
            break;
        case view::kActionBpmPlus:
            _bpm_value.store(std::clamp(_bpm_value.load() + 5, 40, 240));
            break;
        default:
            break;
    }
}

/* -------------------------------------------------------------------------- */
/* clock                                                                      */
/* -------------------------------------------------------------------------- */

void AppMetronome::start_clicking()
{
    _playing.store(true);
    _step_now.store(-1);
    _flash_ms.store(0);
    if (_task != nullptr) {
        xTaskNotifyGive(_task);
    }
}

void AppMetronome::stop_clicking()
{
    _playing.store(false);
    _step_now.store(-1);
    _flash_ms.store(0);
    if (_task != nullptr) {
        xTaskNotifyGive(_task);
    }
}

/* Walks the bar a sixteenth at a time, but a row with nothing lit takes no time at all: it is
 * skipped, so the previous row's last click runs straight into the next lit row. */
void AppMetronome::clock_task()
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        int64_t next_us = esp_timer_get_time();

        auto row_lit = [](int r, uint32_t mask) { return ((mask >> (r * k_steps)) & 0xFu) != 0; };

        auto next_lit_row = [&](int from, uint32_t mask) {
            for (int i = 1; i <= k_beats; i++) {
                const int r = (from + i) % k_beats;
                if (row_lit(r, mask)) {
                    return r;
                }
            }
            return -1;
        };

        int row = 0;
        int col = 0;

        while (_playing.load()) {
            const int64_t now = esp_timer_get_time();

            const int bpm         = std::clamp(_bpm_value.load(), 40, 240);
            const int64_t step_us = 60000000 / ((int64_t)bpm * 4);  // a sixteenth

            if (now + 2000 >= next_us) {
                const uint32_t mask = _yellow.load() | _green.load();

                if (!row_lit(row, mask)) {
                    const int r = next_lit_row(row, mask);
                    if (r < 0) {
                        vTaskDelay(pdMS_TO_TICKS(20));  // nothing lit at all
                        next_us = esp_timer_get_time();
                        continue;
                    }
                    row = r;
                    col = 0;
                }

                const int index    = row * k_steps + col;
                const uint32_t bit = 1u << index;

                if ((_yellow.load() & bit) != 0) {
                    if (index == 0) {
                        audio::play_tone(1760, 0.030f, 0.95f);
                    } else if (col == 0) {
                        audio::play_tone(1320, 0.030f, 0.72f);
                    } else {
                        audio::play_tone(1320, 0.026f, 0.55f);
                    }
                } else if ((_green.load() & bit) != 0) {
                    audio::play_tone(2200, 0.018f, 0.42f);
                }

                _step_now.store(index);
                _flash_ms.store(GetHAL().millis());

                col++;
                if (col >= k_steps) {
                    col = 0;
                    const int r = next_lit_row(row, mask);
                    if (r >= 0) {
                        row = r;
                    }
                }

                next_us += step_us;
                if (now - next_us > 40000) {
                    next_us = now;
                }
            }

            int32_t wait_ms = (int32_t)((next_us - esp_timer_get_time()) / 1000);
            if (wait_ms < 1) {
                wait_ms = 1;
            }
            vTaskDelay(pdMS_TO_TICKS(wait_ms));
        }
    }
}

/* -------------------------------------------------------------------------- */
/* frame                                                                      */
/* -------------------------------------------------------------------------- */

void AppMetronome::onRunning()
{
    if (_key_manager != nullptr) {
        const input::KeyEvent ev = _key_manager->update();
        if (ev == input::KeyEvent::GoHome) {
            close();
            return;
        }
        if (ev == input::KeyEvent::GoPrevious || ev == input::KeyEvent::GoNext) {
            const int now  = GetHAL().getSpeakerVolume(true);
            const int want = std::clamp(now + (ev == input::KeyEvent::GoNext ? 10 : -10), 0, 100);
            GetHAL().setSpeakerVolume(want, true);
            mclog::tagInfo(getAppInfo().name, "volume {}", want);
        }
    }

    if (!_view) {
        return;
    }

    view::MetronomeScene scene;
    scene.yellow   = _yellow.load();
    scene.green    = _green.load();
    scene.brush    = _brush;
    scene.bpm      = _bpm_value.load();
    scene.playing  = _playing.load();
    scene.step     = scene.playing ? _step_now.load() : -1;
    scene.flash_ms = _flash_ms.load();

    const int action = _view->update(scene);
    if (action != view::kActionNone) {
        apply_action(action);
    }
}
