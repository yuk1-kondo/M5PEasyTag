#pragma once

// Provide compatibility shim for libraries expecting the ESP-IDF private header.
// The Arduino core re-exports the public driver header only.
#include <driver/periph_ctrl.h>
