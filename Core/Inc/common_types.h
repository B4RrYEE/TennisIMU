#ifndef TENNIS_COMMON_TYPES_WRAPPER_H
#define TENNIS_COMMON_TYPES_WRAPPER_H

/*
 * The BLE Link Layer common_types.h defines a SUCCESS macro. If that macro is
 * seen before stm32wbaxx.h, it breaks the CMSIS ErrorStatus enum member named
 * SUCCESS. Keep the device header first, then include the real middleware file.
 */
#include "stm32wbaxx.h"
#include_next "common_types.h"

#endif /* TENNIS_COMMON_TYPES_WRAPPER_H */
