/*
** HAL network between processes on one machine, for tests.
**
** The environment variable HAL_NET=<group>.<n> (n is 1 to 9) gives this process the
** address 127.0.<group>.<n>. Every process then has all ports for itself, and a
** broadcast goes to the other eight addresses of the group. Use HAL_SPEED as well,
** otherwise the clocks of the processes have nothing in common. HAL_NET_LOSS=<n>
** loses n percent of the packets. Without HAL_NET there is no network.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/net.h"

#if defined(_WIN32) || defined(__EMSCRIPTEN__)

int hal_net_init(void) { return 0; }
void hal_net_quit(void) {}
HalUdp *hal_udp_open(uint16_t port) { (void)port; return NULL; }
void hal_udp_close(HalUdp *udp) { (void)udp; }

int hal_udp_send(HalUdp *udp, const HalNetAddress *to, const void *data, int length)
{
	(void)udp; (void)to; (void)data; (void)length;
	return 0;
}

int hal_udp_receive(HalUdp *udp, HalNetAddress *from, void *data, int size)
{
	(void)udp; (void)from; (void)data; (void)size;
	return -1;
}

int hal_net_local_addresses(uint8_t (*hosts)[4], int max)
{
	(void)hosts; (void)max;
	return 0;
}

#else

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define NET_HOSTS 9

struct HalUdp {
	int socket;
	int loss;				/* packets to drop, in percent */
	unsigned random;
};

/* The address of this process. Returns 0 if it has none. */
static int Own_Address(uint8_t host[4])
{
	const char *text = getenv("HAL_NET");
	int group, number;

	if (!text || sscanf(text, "%d.%d", &group, &number) != 2
		|| group < 0 || group > 255 || number < 1 || number > NET_HOSTS) {
		return 0;
	}
	host[0] = 127;
	host[1] = 0;
	host[2] = (uint8_t)group;
	host[3] = (uint8_t)number;
	return 1;
}

static struct sockaddr_in Address(const uint8_t host[4], uint16_t port)
{
	struct sockaddr_in address;

	memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_port = htons(port);
	memcpy(&address.sin_addr, host, 4);
	return address;
}

int hal_net_init(void)
{
	uint8_t host[4];

	return Own_Address(host);
}

void hal_net_quit(void)
{
}

HalUdp *hal_udp_open(uint16_t port)
{
	uint8_t host[4];
	struct sockaddr_in address;
	const char *loss = getenv("HAL_NET_LOSS");
	HalUdp *udp;

	if (!Own_Address(host)) {
		return NULL;
	}
	udp = (HalUdp *)malloc(sizeof(*udp));
	if (!udp) {
		return NULL;
	}
	udp->loss = loss ? atoi(loss) : 0;
	udp->random = host[3];
	udp->socket = socket(AF_INET, SOCK_DGRAM, 0);
	address = Address(host, port);
	if (udp->socket < 0
		|| bind(udp->socket, (struct sockaddr *)&address, sizeof(address)) < 0
		|| fcntl(udp->socket, F_SETFL, O_NONBLOCK) < 0) {
		if (udp->socket >= 0) {
			close(udp->socket);
		}
		free(udp);
		return NULL;
	}
	return udp;
}

void hal_udp_close(HalUdp *udp)
{
	if (udp) {
		close(udp->socket);
		free(udp);
	}
}

int hal_udp_send(HalUdp *udp, const HalNetAddress *to, const void *data, int length)
{
	static const uint8_t everyone[4] = {255, 255, 255, 255};
	struct sockaddr_in address;

	if (memcmp(to->host, everyone, 4) == 0) {
		HalNetAddress one;
		int i, own;

		Own_Address(one.host);
		own = one.host[3];
		one.port = to->port;
		for (i = 1; i <= NET_HOSTS; i++) {
			if (i != own) {
				one.host[3] = (uint8_t)i;
				hal_udp_send(udp, &one, data, length);
			}
		}
		return 1;
	}

	udp->random = udp->random * 1103515245u + 12345u;
	if ((int)((udp->random >> 16) % 100) < udp->loss) {
		return 1;
	}
	address = Address(to->host, to->port);
	return sendto(udp->socket, data, (size_t)length, 0,
		(struct sockaddr *)&address, sizeof(address)) == length;
}

int hal_udp_receive(HalUdp *udp, HalNetAddress *from, void *data, int size)
{
	uint8_t packet[HAL_NET_MAX_PACKET];
	struct sockaddr_in address;
	socklen_t address_length = sizeof(address);
	ssize_t length;

	for (;;) {
		length = recvfrom(udp->socket, packet, sizeof(packet), 0,
			(struct sockaddr *)&address, &address_length);
		if (length < 0) {
			/* nobody listens at an address we sent to */
			if (errno == ECONNREFUSED || errno == EINTR) {
				continue;
			}
			return errno == EAGAIN || errno == EWOULDBLOCK ? 0 : -1;
		}
		if (length > 0 && length <= size) {
			break;
		}
	}
	memcpy(data, packet, (size_t)length);
	memcpy(from->host, &address.sin_addr, 4);
	from->port = ntohs(address.sin_port);
	return (int)length;
}

int hal_net_local_addresses(uint8_t (*hosts)[4], int max)
{
	return max >= 1 && Own_Address(hosts[0]);
}

#endif
