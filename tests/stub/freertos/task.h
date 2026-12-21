#pragma once
#include <cstdint>
typedef void (*TaskFunction_t)(void *);
typedef void *TaskHandle_t;
BaseType_t xTaskCreate(TaskFunction_t fn, const char *name, uint32_t stack, void *arg, unsigned prio, TaskHandle_t *h);
void vTaskDelete(TaskHandle_t h);
void vTaskSuspendAll();
BaseType_t xTaskResumeAll();
