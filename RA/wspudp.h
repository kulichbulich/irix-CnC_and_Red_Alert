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
 *                     $Archive:: /Sun/WSPUDP.h                                               $*
 *                                                                                             *
 *                      $Author:: Joe_b                                                       $*
 *                                                                                             *
 *                     $Modtime:: 8/05/97 6:45p                                               $*
 *                                                                                             *
 *                    $Revision:: 3                                                           $*
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#ifndef WSPUDP_H
#define WSPUDP_H

#include	"wsproto.h"
#include	"hal/net.h"


/*
** Packets over UDP. The address of a packet has the layout of an IPX address: 4 bytes network
** number (always 0), then the IP address in the first 4 bytes of the node address.
**
*/
class UDPInterfaceClass : public WinsockInterfaceClass {

	public:

		UDPInterfaceClass (void);
		virtual ~UDPInterfaceClass(void);

		virtual void Close(void);
		virtual bool Open_Socket ( int socketnum );
		virtual void Close_Socket(void);
		virtual void Set_Broadcast_Address ( void *address );
		virtual void WriteTo (void *buffer, int buffer_len, void *address);
		virtual void Broadcast (void *buffer, int buffer_len);
		virtual void Receive (void);

		virtual ProtocolEnum Get_Protocol (void) {
			return (PROTOCOL_UDP);
		}

	private:

		enum {
			MAX_ADDRESSES = 16
		};

		void Send_To (const unsigned char *host, const void *buffer, int buffer_len);

		HalUdp *Socket;

		/*
		** Addresses to use when broadcasting a packet.
		*/
		unsigned char BroadcastAddresses[MAX_ADDRESSES][4];
		int BroadcastCount;

		/*
		** Addresses of this machine. A broadcast also comes back to its sender, such packets
		** are thrown away.
		*/
		unsigned char LocalAddresses[MAX_ADDRESSES][4];
		int LocalCount;
};



#endif