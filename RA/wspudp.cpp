/*
**	Command & Conquer Red Alert(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer                                            *
 *                                                                                             *
 *                     $Archive:: /Sun/WSPUDP.cpp                                             $*
 *                                                                                             *
 *                      $Author:: Joe_b                                                       $*
 *                                                                                             *
 *                     $Modtime:: 8/05/97 6:45p                                               $*
 *                                                                                             *
 *                    $Revision:: 3                                                           $*
 *                                                                                             *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 *                                                                                             *
 *  WSProto.CPP WinsockInterfaceClass to provide an interface to Winsock protocols             *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 *                                                                                             *
 * Functions:                                                                                  *
 * UDPInterfaceClass::UDPInterfaceClass -- Class constructor.                                  *
 * UDPInterfaceClass::Set_Broadcast_Address -- Sets the address to send broadcast packets to   *
 * UDPInterfaceClass::Open_Socket -- Opens a socket for communications via the UDP protocol    *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include	"function.h"
#include	"internet.h"
#include	"wspudp.h"
#include	"netwire.h"


UDPInterfaceClass::UDPInterfaceClass (void) : WinsockInterfaceClass()
{
	Socket = NULL;
	BroadcastCount = 0;
	LocalCount = 0;
}


UDPInterfaceClass::~UDPInterfaceClass (void)
{
	Close();
}


void UDPInterfaceClass::Close (void)
{
	WinsockInterfaceClass::Close();
}


/*
** Add an address "a.b.c.d" that packets are sent to by Broadcast.
*/
void UDPInterfaceClass::Set_Broadcast_Address (void *address)
{
	if (BroadcastCount < MAX_ADDRESSES &&
		hal_net_parse_address((const char *)address, BroadcastAddresses[BroadcastCount])) {
		BroadcastCount++;
	}
}


/*
** The IPX socket number is not used, all machines use the same UDP port.
*/
bool UDPInterfaceClass::Open_Socket ( int )
{
	Close_Socket();

	if ( !WinsockInitialised && !Init() ) return ( false );

	if ( !hal_net_init() ) return (false);

	Socket = hal_udp_open((uint16_t)PlanetWestwoodPortNumber);
	if ( !Socket ) {
		hal_net_quit();
		return (false);
	}

	LocalCount = hal_net_local_addresses(LocalAddresses, MAX_ADDRESSES);
	return (true);
}


void UDPInterfaceClass::Close_Socket (void)
{
	if ( Socket ) {
		hal_udp_close(Socket);
		Socket = NULL;
		hal_net_quit();
	}
}


/*
** A packet that cannot be sent is lost, like one that gets lost on the way: the connection
** classes send everything again that was not acknowledged.
*/
void UDPInterfaceClass::Send_To (const unsigned char *host, const void *buffer, int buffer_len)
{
	if ( !Socket ) return;

	HalNetAddress to;
	memcpy ( to.host, host, 4 );
	to.port = (uint16_t)PlanetWestwoodPortNumber;

	/*
	** The caller keeps its packet for a resend, so a big-endian machine
	** converts a copy.
	*/
	unsigned char wire[WS_RECEIVE_BUFFER_LEN];
	if ( HAL_BIG_ENDIAN && buffer_len > 0 && buffer_len <= (int)sizeof(wire) ) {
		memcpy ( wire, buffer, buffer_len );
		Net_To_Wire ( wire, buffer_len );
		buffer = wire;
	}

	hal_udp_send(Socket, &to, buffer, buffer_len);
}


void UDPInterfaceClass::WriteTo (void *buffer, int buffer_len, void *address)
{
	Send_To ((unsigned char *)address + 4, buffer, buffer_len);

	/*
	** Make sure the message loop gets called.
	*/
	Keyboard->Check();
}


void UDPInterfaceClass::Broadcast (void *buffer, int buffer_len)
{
	for ( int i=0 ; i<BroadcastCount ; i++ ) {
		Send_To (BroadcastAddresses[i], buffer, buffer_len);
	}

	Keyboard->Check();
}


void UDPInterfaceClass::Receive (void)
{
	unsigned char buffer[WS_RECEIVE_BUFFER_LEN];
	HalNetAddress from;
	int length;

	while ( Socket && (length = hal_udp_receive(Socket, &from, buffer, sizeof(buffer))) > 0 ) {

		/*
		** Make sure this packet didn't come from us. If it did then throw it away.
		*/
		bool own = false;
		for ( int i=0 ; i<LocalCount ; i++ ) {
			if ( memcmp (LocalAddresses[i], from.host, 4) == 0 ) own = true;
		}
		if ( own ) continue;

		Net_From_Wire ( buffer, length );

		WinsockBufferType *packet = new WinsockBufferType;
		packet->BufferLen = length;
		memcpy ( packet->Buffer, buffer, length );
		memset ( packet->Address, 0, sizeof (packet->Address) );
		memcpy ( packet->Address+4, from.host, 4 );
		InBuffers.Add (packet);
	}
}
