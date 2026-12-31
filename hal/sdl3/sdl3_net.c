/* HAL network on SDL3_net. */
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3_net/SDL_net.h>

#include "hal/net.h"

struct HalUdp {
	NET_DatagramSocket *socket;
};

/*
** SDL_net sends to a NET_Address, which it makes from a text in another thread.
** The games send to few addresses, so those are kept.
*/
#define KEPT_ADDRESSES 32
#define RESOLVE_TIMEOUT_MS 2000

typedef struct KeptAddress {
	uint8_t host[4];
	NET_Address *address;	/* NULL = unused */
	uint32_t used;			/* value of Clock at the last use */
} KeptAddress;

static KeptAddress Kept[KEPT_ADDRESSES];
static uint32_t Clock;
static int InitCount;

int hal_net_init(void)
{
	/* SDL_net counts nested calls. */
	if (!NET_Init()) {
		return 0;
	}
	InitCount++;
	return 1;
}

void hal_net_quit(void)
{
	int i;

	if (InitCount <= 0) {
		return;
	}
	if (--InitCount == 0) {
		for (i = 0; i < KEPT_ADDRESSES; i++) {
			if (Kept[i].address) {
				NET_UnrefAddress(Kept[i].address);
				Kept[i].address = NULL;
			}
		}
	}
	NET_Quit();
}

static NET_Address *Address(const uint8_t host[4])
{
	KeptAddress *oldest = &Kept[0];
	NET_Address *address;
	char text[16];
	int i, waited;

	Clock++;
	for (i = 0; i < KEPT_ADDRESSES; i++) {
		if (Kept[i].address && memcmp(Kept[i].host, host, 4) == 0) {
			Kept[i].used = Clock;
			return Kept[i].address;
		}
		if (!Kept[i].address) {
			oldest = &Kept[i];
		} else if (oldest->address && (int32_t)(Kept[i].used - oldest->used) < 0) {
			oldest = &Kept[i];
		}
	}

	/* A number needs no name server, so this does not take long. */
	SDL_snprintf(text, sizeof(text), "%d.%d.%d.%d", host[0], host[1], host[2], host[3]);
	address = NET_ResolveHostname(text);
	if (!address) {
		return NULL;
	}
	/*
	** Not NET_WaitUntilResolved: on IRIX (seen in the iris emulator) one of three
	** games hung in it. The thread library did not wake the main thread any more.
	*/
	for (waited = 0; NET_GetAddressStatus(address) == NET_WAITING && waited < RESOLVE_TIMEOUT_MS; waited++) {
		SDL_Delay(1);
	}
	if (NET_GetAddressStatus(address) != NET_SUCCESS) {
		NET_UnrefAddress(address);
		return NULL;
	}

	if (oldest->address) {
		NET_UnrefAddress(oldest->address);
	}
	memcpy(oldest->host, host, 4);
	oldest->address = address;
	oldest->used = Clock;
	return address;
}

HalUdp *hal_udp_open(uint16_t port)
{
	HalUdp *udp = (HalUdp *)calloc(1, sizeof(HalUdp));

	if (!udp) {
		return NULL;
	}
	/* All interfaces. SDL_net enables broadcasts on every datagram socket. */
	udp->socket = NET_CreateDatagramSocket(NULL, port);
	if (!udp->socket) {
		free(udp);
		return NULL;
	}
	return udp;
}

void hal_udp_close(HalUdp *udp)
{
	if (udp) {
		NET_DestroyDatagramSocket(udp->socket);
		free(udp);
	}
}

int hal_udp_send(HalUdp *udp, const HalNetAddress *to, const void *data, int length)
{
	NET_Address *address;

	if (!udp || length <= 0) {
		return 0;
	}
	address = Address(to->host);
	return address && NET_SendDatagram(udp->socket, address, to->port, data, length);
}

int hal_udp_receive(HalUdp *udp, HalNetAddress *from, void *data, int size)
{
	if (!udp) {
		return -1;
	}
	for (;;) {
		NET_Datagram *datagram = NULL;
		uint8_t host[4];
		int length;

		if (!NET_ReceiveDatagram(udp->socket, &datagram)) {
			return -1;
		}
		if (!datagram) {
			return 0;
		}
		length = datagram->buflen;

		/* Too long, or not from an IPv4 address: as if it had been lost. */
		if (length <= 0 || length > HAL_NET_MAX_PACKET || length > size
			|| !hal_net_parse_address(NET_GetAddressString(datagram->addr), host)) {
			NET_DestroyDatagram(datagram);
			continue;
		}
		memcpy(data, datagram->buf, (size_t)length);
		if (from) {
			memcpy(from->host, host, 4);
			from->port = datagram->port;
		}
		NET_DestroyDatagram(datagram);
		return length;
	}
}

int hal_net_local_addresses(uint8_t (*hosts)[4], int max)
{
	int total = 0, count = 0, i;
	NET_Address **addresses = NET_GetLocalAddresses(&total);

	if (!addresses) {
		return 0;
	}
	for (i = 0; i < total && count < max; i++) {
		const char *text = NET_GetAddressString(addresses[i]);

		/* The others are IPv6 addresses. */
		if (text && hal_net_parse_address(text, hosts[count])) {
			count++;
		}
	}
	NET_FreeLocalAddresses(addresses);
	return count;
}
