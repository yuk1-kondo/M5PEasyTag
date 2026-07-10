#pragma once

// Minimal stub for driver/rmt_types.h used by epdiy in Arduino builds

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t rmt_channel_t;

typedef struct {
    uint32_t duration0;
    uint32_t level0;
    uint32_t duration1;
    uint32_t level1;
    uint32_t val;
} rmt_item32_t;

#ifdef __cplusplus
}
#endif
