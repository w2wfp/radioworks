// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Host stand-in for FreeRTOS.h, for dmrRxLogTest only: the heap and the delay core/debuglink/debuglink_dmrlog.c uses
#ifndef RFOUNDRY_TEST_DMRLOG_FREERTOS_H
#define RFOUNDRY_TEST_DMRLOG_FREERTOS_H
#include <stdlib.h>
#define pvPortMalloc(n)		malloc(n)
#define vPortFree(p)		free(p)
#define pdMS_TO_TICKS(ms)	(ms)
#define vTaskDelay(t)		((void)(t))
#endif
