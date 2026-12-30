// The IPX functions of the original assembly and DOS driver, over UDP.
// A node address holds the IP address in its first 4 bytes.
#include <cstdio>
#include <cstring>

#include "hal/net.h"

#include "ipx95.h"
#include "ipx.h"

#include "netpoll.h"
#include "netwire.h"

extern long PlanetWestwoodPortNumber;

static HalUdp *Socket = NULL;

static const int MAX_LOCAL_ADDRESSES = 16;
static uint8_t LocalAddresses[MAX_LOCAL_ADDRESSES][4];
static int LocalCount = 0;

struct RecvBuffer
{
    HalNetAddress From;
    unsigned char Buffer[HAL_NET_MAX_PACKET];
    int Len;
    RecvBuffer *Next;
};

static RecvBuffer *NextRecvBuffer = NULL, *LastRecvBuffer = NULL;

static void Discard_Buffers()
{
    while(NextRecvBuffer)
    {
        auto old_buf = NextRecvBuffer;
        NextRecvBuffer = old_buf->Next;
        delete old_buf;
    }
    LastRecvBuffer = NULL;
}

// A broadcast also comes back to its sender.
static bool Is_Own_Address(const uint8_t *host)
{
    for(int i = 0; i < LocalCount; i++)
    {
        if(memcmp(LocalAddresses[i], host, 4) == 0)
            return true;
    }
    return false;
}

static void Receive_Packets(void *)
{
    if(!Socket)
        return;

    HalNetAddress from;
    unsigned char data[HAL_NET_MAX_PACKET];
    int length;

    while((length = hal_udp_receive(Socket, &from, data, sizeof(data))) > 0)
    {
        if(Is_Own_Address(from.host))
            continue;

        Net_From_Wire(data, length);

        // add to list
        auto new_buf = new RecvBuffer;
        new_buf->From = from;
        memcpy(new_buf->Buffer, data, length);
        new_buf->Len = length;
        new_buf->Next = NULL;

        if(LastRecvBuffer)
            LastRecvBuffer->Next = new_buf;
        else
            NextRecvBuffer = new_buf;

        LastRecvBuffer = new_buf;
    }
}

static int Send(const uint8_t *host, const void *data, int length)
{
    if(!Socket)
        return 0;

    HalNetAddress to;
    memcpy(to.host, host, 4);
    to.port = (uint16_t)PlanetWestwoodPortNumber;

    // the caller keeps its packet for a resend, so a big-endian machine converts a copy
    unsigned char wire[HAL_NET_MAX_PACKET];
    if(HAL_BIG_ENDIAN && length > 0 && length <= (int)sizeof(wire))
    {
        memcpy(wire, data, length);
        Net_To_Wire(wire, length);
        data = wire;
    }

    return hal_udp_send(Socket, &to, data, length);
}

bool __stdcall IPX_Initialise(void)
{
    // the IPX functions are used without a matching shutdown
    static bool done = false;

    if(!done)
        done = hal_net_init() != 0;

    return done;
}

bool __stdcall IPX_Get_Outstanding_Buffer95(unsigned char *buffer)
{
    if(!NextRecvBuffer)
        return false;

    auto old_buf = NextRecvBuffer;
    auto header = (IPXHeaderType *)buffer;

    // fill in header
    memset(header, 0, sizeof(IPXHeaderType));

    // the length is big-endian
    int length = old_buf->Len + sizeof(IPXHeaderType);
    auto length_bytes = (unsigned char *)&header->Length;
    length_bytes[0] = length >> 8;
    length_bytes[1] = length;

    // store addr in the node field
    memcpy(header->SourceNetworkNode, old_buf->From.host, 4);

    memcpy(buffer + sizeof(IPXHeaderType), old_buf->Buffer, old_buf->Len);

    // clean up
    NextRecvBuffer = old_buf->Next;
    if(!NextRecvBuffer)
        LastRecvBuffer = NULL;

    delete old_buf;

    return true;
}

void __stdcall IPX_Shut_Down95(void)
{

}

int __stdcall IPX_Send_Packet95(unsigned char *address, unsigned char *buf, int len, unsigned char *network, unsigned char *node)
{
    return Send(node, buf, len);
}

int __stdcall IPX_Broadcast_Packet95(unsigned char *buf, int len)
{
    static const uint8_t everyone[4] = {255, 255, 255, 255};
    return Send(everyone, buf, len);
}

bool __stdcall IPX_Start_Listening95(void)
{
    return Network_Register_Poll(Receive_Packets, NULL);
}

int __stdcall IPX_Open_Socket95(int socket)
{
    if(Socket || !IPX_Initialise())
        return IPXERR_SOCKET_ERROR;

    Socket = hal_udp_open((uint16_t)PlanetWestwoodPortNumber);
    if(!Socket)
        return IPXERR_SOCKET_ERROR;

    LocalCount = hal_net_local_addresses(LocalAddresses, MAX_LOCAL_ADDRESSES);
    return 0;
}

void __stdcall IPX_Close_Socket95(int socket)
{
    if(Socket)
    {
        Network_Unregister_Poll(Receive_Packets, NULL);
        hal_udp_close(Socket);
        Socket = NULL;
    }
    Discard_Buffers();
}

int __stdcall IPX_Get_Connection_Number95(void)
{
    printf("IPX_Get_Connection_Number\n");
    return 0;
}

int __stdcall IPX_Get_Local_Target95(unsigned char *dest_network, unsigned char *dest_node, unsigned short dest_socket, unsigned char *bridge_address)
{
    printf("IPX_Get_Local_Target\n");
    return 0;
}
