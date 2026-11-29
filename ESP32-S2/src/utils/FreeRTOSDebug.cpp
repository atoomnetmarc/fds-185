/**
 * @file FreeRTOSDebug.cpp
 * @brief Per-task CPU usage and stack watermarks.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "utils/FreeRTOSDebug.h"

#include <esp_log.h>
#include <esp_rom_sys.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>

namespace freertos_debug {

    namespace {
        constexpr const char *TAG = "FreeRTOSDebug";

        TaskStatus_t *getTaskStatusData(uint32_t &taskCount, unsigned long &totalRuntime) {
            const UBaseType_t numTasks = uxTaskGetNumberOfTasks();
            if (numTasks == 0) {
                taskCount = 0;
                totalRuntime = 0;
                return nullptr;
            }

            auto *taskArray = new (std::nothrow) TaskStatus_t[numTasks];
            if (taskArray == nullptr) {
                ESP_LOGE(TAG, "Failed to allocate TaskStatus_t array");
                taskCount = 0;
                totalRuntime = 0;
                return nullptr;
            }

            totalRuntime = 0;
            const UBaseType_t actualCount =
                uxTaskGetSystemState(taskArray, numTasks, &totalRuntime);
            if (actualCount == 0) {
                delete[] taskArray;
                taskCount = 0;
                totalRuntime = 0;
                return nullptr;
            }

            taskCount = actualCount;
            return taskArray;
        }
    } // namespace

    char stateToChar(eTaskState state) {
        switch (state) {
            case eRunning:
            case eReady:
                return 'R';
            case eBlocked:
                return 'B';
            case eSuspended:
                return 'S';
            case eDeleted:
                return 'D';
            default:
                return '?';
        }
    }

    std::vector<TaskCpuInfo> getCpuUsageTopTasks(int count, float &idleCpuPercent) {
        idleCpuPercent = 0.0f;

        uint32_t taskCount = 0;
        unsigned long totalRuntime = 0;
        TaskStatus_t *taskArray = getTaskStatusData(taskCount, totalRuntime);
        if (taskArray == nullptr || taskCount == 0) {
            return {};
        }

        uint64_t totalRuntime64 = 0;
        for (uint32_t i = 0; i < taskCount; i++) {
            totalRuntime64 += taskArray[i].ulRunTimeCounter;
        }

        if (totalRuntime64 == 0) {
            idleCpuPercent = 100.0f;
            delete[] taskArray;
            return {};
        }

        std::vector<TaskCpuInfo> result;
        for (uint32_t i = 0; i < taskCount; i++) {
            const float cpuPercent = std::fmin(
                (taskArray[i].ulRunTimeCounter * 100.0f) / totalRuntime64, 100.0f);
            if (strncmp(taskArray[i].pcTaskName, "IDLE", 4) == 0) {
                idleCpuPercent = cpuPercent;
                continue;
            }
            result.push_back(TaskCpuInfo{taskArray[i], cpuPercent});
        }
        delete[] taskArray;

        std::sort(result.begin(), result.end(), [](const TaskCpuInfo &a, const TaskCpuInfo &b) {
            return a.cpuPercent > b.cpuPercent;
        });

        if (static_cast<int>(result.size()) > count) {
            result.resize(count);
        }

        return result;
    }

} // namespace freertos_debug

extern "C" void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
    (void)xTask;
    esp_rom_printf("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    esp_rom_printf("!!! STACK OVERFLOW DETECTED !!!\n");
    esp_rom_printf("!!! Task: %s !!!\n", pcTaskName);
    esp_rom_printf("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
}
