/*
** Compiler and CPU properties used by the hardware abstraction layer (HAL).
**
** HAL headers contain neither SDL nor operating system types, so that game
** code can include them anywhere.
*/
#ifndef HAL_PLATFORM_H
#define HAL_PLATFORM_H

#include <stddef.h>
#include <stdint.h>

/*
** Always 0 or 1. The BIG_ENDIAN macros of the system headers are not usable:
** some systems (IRIX) define only _BIG_ENDIAN, others define BIG_ENDIAN on
** little-endian machines too.
*/
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__)
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define HAL_BIG_ENDIAN 1
#else
#define HAL_BIG_ENDIAN 0
#endif
#elif defined(_MSC_VER)
#define HAL_BIG_ENDIAN 0
#else
#error "Unknown byte order"
#endif

#ifdef __cplusplus
#define HAL_BEGIN_C extern "C" {
#define HAL_END_C }
#else
#define HAL_BEGIN_C
#define HAL_END_C
#endif

#endif
