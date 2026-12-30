/*
** Byte order of the network packets.
**
** Both games send their packet structures as they lie in memory, with their bit
** fields and padding. On the wire they have the layout of a little-endian
** machine, as in the original games. Net_Wire_Convert() rewrites a whole
** datagram between that layout and the one of a big-endian machine. The code
** that sends and receives the datagrams (RA/wspudp.cpp, TD/ipxstub.cpp) calls it
** on big-endian hosts; on little-endian hosts the datagrams are not touched.
**
** The packets of the games differ, so each game has its own Net_Wire_Convert()
** in its netwire.cpp. This header is used by both.
*/
#ifndef NETWIRE_H
#define NETWIRE_H

#include "hal/platform.h"
#include "hal/endian.h"

/*
** Rewrites one datagram from the layout that the packet structures have on a
** big-endian machine to the one of a little-endian machine (to_little), or back.
** The result does not depend on the byte order of the host.
*/
void Net_Wire_Convert(void *buffer, int length, bool to_little);

inline void Net_To_Wire(void *buffer, int length)
{
	if (HAL_BIG_ENDIAN) Net_Wire_Convert(buffer, length, true);
}

inline void Net_From_Wire(void *buffer, int length)
{
	if (HAL_BIG_ENDIAN) Net_Wire_Convert(buffer, length, false);
}


/*
** A datagram that is being converted. Every access checks the length: the
** datagram comes from the network and can be cut short or belong to another
** program.
*/
struct WireClass
{
	unsigned char *Data;
	int Length;
	bool ToLittle;

	WireClass(void *buffer, int length, bool to_little) :
		Data((unsigned char *)buffer), Length(length), ToLittle(to_little) {}

	bool Has(int offset, int size) const
	{
		return (offset >= 0 && size >= 0 && offset <= Length - size);
	}

	/*
	** The value of a member that was not converted yet.
	*/
	unsigned Get16(int offset) const
	{
		if (!Has(offset, 2)) return (0);
		return (ToLittle ? hal_get_be16(Data + offset) : hal_get_le16(Data + offset));
	}

	uint32_t Get32(int offset) const
	{
		if (!Has(offset, 4)) return (0);
		return (ToLittle ? hal_get_be32(Data + offset) : hal_get_le32(Data + offset));
	}

	/*
	** Reverses the bytes of an integer member.
	*/
	void Swap(int base, int offset, int size)
	{
		if (!Has(base + offset, size)) return;
		unsigned char *first = Data + base + offset;
		unsigned char *last = first + size - 1;
		while (first < last) {
			unsigned char byte = *first;
			*first++ = *last;
			*last-- = byte;
		}
	}

	/*
	** Converts bit fields of one bit each. The compilers fill a byte from the
	** lowest bit on little-endian machines and from the highest bit on
	** big-endian ones, so each flag stays in its byte and moves to the mirrored
	** bit.
	*/
	void Flags(int base, int offset, int size)
	{
		if (!Has(base + offset, size)) return;
		for (unsigned char *ptr = Data + base + offset; size > 0; ptr++, size--) {
			unsigned bits = *ptr;
			bits = (bits & 0xF0) >> 4 | (bits & 0x0F) << 4;
			bits = (bits & 0xCC) >> 2 | (bits & 0x33) << 2;
			bits = (bits & 0xAA) >> 1 | (bits & 0x55) << 1;
			*ptr = (unsigned char)bits;
		}
	}

	/*
	** Converts the word of EventClass that holds Frame (frame_bits wide), ID
	** and IsExecuted (one bit), 32 bits together.
	*/
	void Frame_Word(int offset, int frame_bits)
	{
		if (!Has(offset, 4)) return;
		unsigned char *ptr = Data + offset;
		uint32_t frame_mask = (1u << frame_bits) - 1;
		uint32_t id_mask = (1u << (31 - frame_bits)) - 1;
		if (ToLittle) {
			uint32_t word = hal_get_be32(ptr);		// fields from the highest bit down
			hal_put_le32(ptr, word >> (32 - frame_bits) | ((word >> 1) & id_mask) << frame_bits | (word & 1) << 31);
		} else {
			uint32_t word = hal_get_le32(ptr);		// fields from the lowest bit up
			hal_put_be32(ptr, (word & frame_mask) << (32 - frame_bits) | ((word >> frame_bits) & id_mask) << 1 | word >> 31);
		}
	}
};

#endif
