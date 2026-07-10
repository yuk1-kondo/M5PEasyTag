#pragma once

// Minimal compatibility stub for driver/rmt_tx.h used by epdiy when building under Arduino
// This header provides lightweight typedefs and declarations so compilation can proceed.

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Minimal APIs that may be used by epdiy. Implementations are provided by esp-idf normally.
// This header intentionally does not redefine types that are provided by rmt_types.h.

#ifdef __cplusplus
}
#endif
