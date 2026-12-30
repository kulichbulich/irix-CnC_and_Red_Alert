/*
** Network: UDP over IPv4.
**
** Addresses are the 4 bytes a.b.c.d in this order. Ports are in host order.
*/
#ifndef HAL_NET_H
#define HAL_NET_H

#include "platform.h"

HAL_BEGIN_C

typedef struct HalUdp HalUdp;

typedef struct HalNetAddress {
	uint8_t host[4];
	uint16_t port;
} HalNetAddress;

/* Largest packet that can be sent or received. */
#define HAL_NET_MAX_PACKET 1024

/* Calls may be nested. Returns 0 on failure. */
int hal_net_init(void);
void hal_net_quit(void);

/* Open a port for sending, broadcasting and receiving. NULL on failure. */
HalUdp *hal_udp_open(uint16_t port);
void hal_udp_close(HalUdp *udp);

/* Returns 1 if the packet was handed to the system. */
int hal_udp_send(HalUdp *udp, const HalNetAddress *to, const void *data, int length);

/*
** Fetch a waiting packet without blocking. Returns its length, 0 if there is
** none, or -1 on an error. Longer packets than the buffer are dropped.
*/
int hal_udp_receive(HalUdp *udp, HalNetAddress *from, void *data, int size);

/* The IPv4 addresses of this machine. Returns the number stored. */
int hal_net_local_addresses(uint8_t (*hosts)[4], int max);

/* Parse "a.b.c.d". Returns 0 if the text is not an address. */
int hal_net_parse_address(const char *text, uint8_t host[4]);

HAL_END_C

#endif
