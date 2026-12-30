/* HAL network on SDL2_net. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL_net.h>

#include "hal/net.h"

struct HalUdp {
	UDPsocket socket;
};

int hal_net_init(void)
{
	/* SDL_net counts nested calls. */
	return SDLNet_Init() == 0;
}

void hal_net_quit(void)
{
	SDLNet_Quit();
}

HalUdp *hal_udp_open(uint16_t port)
{
	HalUdp *udp = (HalUdp *)calloc(1, sizeof(HalUdp));

	if (!udp) {
		return NULL;
	}
	/* SDL_net enables broadcasts on every UDP socket. */
	udp->socket = SDLNet_UDP_Open(port);
	if (!udp->socket) {
		free(udp);
		return NULL;
	}
	return udp;
}

void hal_udp_close(HalUdp *udp)
{
	if (udp) {
		SDLNet_UDP_Close(udp->socket);
		free(udp);
	}
}

int hal_udp_send(HalUdp *udp, const HalNetAddress *to, const void *data, int length)
{
	UDPpacket packet;

	memset(&packet, 0, sizeof(packet));
	packet.channel = -1;
	packet.data = (Uint8 *)data;
	packet.len = length;
	packet.maxlen = length;
	memcpy(&packet.address.host, to->host, 4);
	SDLNet_Write16(to->port, &packet.address.port);

	return SDLNet_UDP_Send(udp->socket, -1, &packet) > 0;
}

int hal_udp_receive(HalUdp *udp, HalNetAddress *from, void *data, int size)
{
	/* One byte more than allowed shows which packets are too long. */
	Uint8 buffer[HAL_NET_MAX_PACKET + 1];
	UDPpacket packet;

	for (;;) {
		int result;

		memset(&packet, 0, sizeof(packet));
		packet.data = buffer;
		packet.maxlen = sizeof(buffer);

		result = SDLNet_UDP_Recv(udp->socket, &packet);
		if (result <= 0) {
			return result;
		}
		if (packet.len <= 0 || packet.len > HAL_NET_MAX_PACKET || packet.len > size) {
			continue;
		}
		memcpy(data, buffer, (size_t)packet.len);
		if (from) {
			memcpy(from->host, &packet.address.host, 4);
			from->port = SDLNet_Read16(&packet.address.port);
		}
		return packet.len;
	}
}

int hal_net_local_addresses(uint8_t (*hosts)[4], int max)
{
	IPaddress addresses[32];
	int count, i;

	if (max > 32) {
		max = 32;
	}
	count = SDLNet_GetLocalAddresses(addresses, max);
	for (i = 0; i < count; i++) {
		memcpy(hosts[i], &addresses[i].host, 4);
	}
	return count < 0 ? 0 : count;
}
