/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include "view/metronome_view.h"
#include <apps/common/key_manager/key_manager.h>
#include <mooncake.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <memory>

/**
 * @brief 4/4 metronome as a drum tab. One bar is a 4x4 grid of sixteenths; a tap puts the
 *        selected click on a cell. Two brushes sit either side of the grid - yellow on the left,
 *        green on the right - and they decide which click a tap adds.
 */
class AppMetronome : public mooncake::AppAbility {
public:
    AppMetronome();

    void onCreate() override;
    void onOpen() override;
    void onRunning() override;
    void onClose() override;

private:
    static constexpr int k_beats = 4;
    static constexpr int k_steps = 4;  // sixteenths per beat

    void clock_task();
    void start_clicking();
    void stop_clicking();
    void apply_action(int action);

    std::unique_ptr<input::KeyManager> _key_manager;
    std::unique_ptr<view::MetronomeView> _view;

    std::atomic<int> _bpm_value{120};

    // One bit per sixteenth of the bar, one mask per brush colour.
    std::atomic<uint32_t> _yellow{0x1111};  // beat click on every beat
    std::atomic<uint32_t> _green{0};

    std::atomic<bool> _playing{false};
    std::atomic<int> _step_now{-1};
    std::atomic<uint32_t> _flash_ms{0};

    int _brush = 0;  // 0 = yellow, 1 = green
    TaskHandle_t _task = nullptr;
};
