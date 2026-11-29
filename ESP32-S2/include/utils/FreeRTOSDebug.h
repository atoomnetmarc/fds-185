/**
 * @file FreeRTOSDebug.h
 * @brief Per-task CPU usage and stack watermarks.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <vector>

namespace freertos_debug {

    struct TaskCpuInfo {
        TaskStatus_t task;
        float cpuPercent;
    };

    char stateToChar(eTaskState state);

    std::vector<TaskCpuInfo> getCpuUsageTopTasks(int count, float &idleCpuPercent);

} // namespace freertos_debug
