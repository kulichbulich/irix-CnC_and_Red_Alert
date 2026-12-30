/*
** Integers with a fixed byte order for use in file and packet structures.
**
** The value is stored as bytes, so the types have no alignment requirement and
** no padding, and they can be used on every CPU. Compilers turn the access into
** a single load where the CPU allows it.
*/
#ifndef HAL_ENDIAN_H
#define HAL_ENDIAN_H

#include "platform.h"

#ifdef __cplusplus

namespace hal_endian {

template <class T, unsigned N> struct Load {
	static T little(const uint8_t *p) { return (T)(p[0] | (T)(Load<T, N - 1>::little(p + 1) << 8)); }
	static T big(const uint8_t *p) { return (T)(p[N - 1] | (T)(Load<T, N - 1>::big(p) << 8)); }
	static void store_little(uint8_t *p, T v) { p[0] = (uint8_t)v; Load<T, N - 1>::store_little(p + 1, (T)(v >> 8)); }
	static void store_big(uint8_t *p, T v) { p[N - 1] = (uint8_t)v; Load<T, N - 1>::store_big(p, (T)(v >> 8)); }
};

template <class T> struct Load<T, 1> {
	static T little(const uint8_t *p) { return p[0]; }
	static T big(const uint8_t *p) { return p[0]; }
	static void store_little(uint8_t *p, T v) { p[0] = (uint8_t)v; }
	static void store_big(uint8_t *p, T v) { p[0] = (uint8_t)v; }
};

/* T is the value type, U the unsigned type of the same size. */
template <class T, class U> struct Little {
	uint8_t bytes[sizeof(U)];
	operator T() const { return (T)Load<U, sizeof(U)>::little(bytes); }
	Little &operator=(T v) { Load<U, sizeof(U)>::store_little(bytes, (U)v); return *this; }
	Little &operator+=(T v) { return *this = (T)(T(*this) + v); }
	Little &operator-=(T v) { return *this = (T)(T(*this) - v); }
	Little &operator|=(T v) { return *this = (T)(T(*this) | v); }
	Little &operator&=(T v) { return *this = (T)(T(*this) & v); }
};

template <class T, class U> struct Big {
	uint8_t bytes[sizeof(U)];
	operator T() const { return (T)Load<U, sizeof(U)>::big(bytes); }
	Big &operator=(T v) { Load<U, sizeof(U)>::store_big(bytes, (U)v); return *this; }
};

}

typedef hal_endian::Little<uint16_t, uint16_t> le_uint16;
typedef hal_endian::Little<int16_t, uint16_t> le_int16;
typedef hal_endian::Little<uint32_t, uint32_t> le_uint32;
typedef hal_endian::Little<int32_t, uint32_t> le_int32;
typedef hal_endian::Big<uint16_t, uint16_t> be_uint16;
typedef hal_endian::Big<uint32_t, uint32_t> be_uint32;
typedef hal_endian::Big<int32_t, uint32_t> be_int32;

static_assert(sizeof(le_uint32) == 4 && alignof(le_uint32) == 1, "le_uint32 must be 4 plain bytes");

/* Access to little-endian values at any address. */
inline uint16_t hal_get_le16(const void *p) { return hal_endian::Load<uint16_t, 2>::little((const uint8_t *)p); }
inline uint32_t hal_get_le32(const void *p) { return hal_endian::Load<uint32_t, 4>::little((const uint8_t *)p); }
inline uint32_t hal_get_be32(const void *p) { return hal_endian::Load<uint32_t, 4>::big((const uint8_t *)p); }
inline uint16_t hal_get_be16(const void *p) { return hal_endian::Load<uint16_t, 2>::big((const uint8_t *)p); }
inline void hal_put_be16(void *p, uint16_t v) { hal_endian::Load<uint16_t, 2>::store_big((uint8_t *)p, v); }
inline void hal_put_be32(void *p, uint32_t v) { hal_endian::Load<uint32_t, 4>::store_big((uint8_t *)p, v); }
inline void hal_put_le16(void *p, uint16_t v) { hal_endian::Load<uint16_t, 2>::store_little((uint8_t *)p, v); }
inline void hal_put_le32(void *p, uint32_t v) { hal_endian::Load<uint32_t, 4>::store_little((uint8_t *)p, v); }

inline uint16_t hal_swap16(uint16_t v) { return (uint16_t)(v << 8 | v >> 8); }
inline uint32_t hal_swap32(uint32_t v) { return v << 24 | (v & 0xFF00) << 8 | (v >> 8 & 0xFF00) | v >> 24; }

/* Convert between native and network (big-endian) order, like htons and htonl. */
inline uint16_t hal_be16(uint16_t v) { return HAL_BIG_ENDIAN ? v : hal_swap16(v); }
inline uint32_t hal_be32(uint32_t v) { return HAL_BIG_ENDIAN ? v : hal_swap32(v); }

/*
** Convert between native and little-endian order, which is the order of the data
** files, saved settings and network packets of the games.
*/
inline uint16_t hal_le16(uint16_t v) { return HAL_BIG_ENDIAN ? hal_swap16(v) : v; }
inline uint32_t hal_le32(uint32_t v) { return HAL_BIG_ENDIAN ? hal_swap32(v) : v; }

#endif

#endif
