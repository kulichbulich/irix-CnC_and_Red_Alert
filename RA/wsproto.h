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
 *                     $Archive:: /Sun/WSProto.h                                              $*
 *                                                                                             *
 *                      $Author:: Joe_b                                                       $*
 *                                                                                             *
 *                     $Modtime:: 8/12/97 5:42p                                               $*
 *                                                                                             *
 *                    $Revision:: 4                                                          $*
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#ifndef WSPROTO_H
#define WSPROTO_H

#include	"_wsproto.h"

/*
** Longest packet that can be sent or received. The maximum of the game is about 550 bytes.
*/
#define WS_RECEIVE_BUFFER_LEN	1024

#define PLANET_WESTWOOD_HANDLE_MAX 20	// Max length of a WChat handle


/*
** Enum to identify the protocols supported by the Winsock interface.
*/
typedef enum tProtocolEnum {
	PROTOCOL_NONE,
	PROTOCOL_IPX,
	PROTOCOL_UDP
} ProtocolEnum;



/*
**
** Interface for connectionless packet protocols. Received packets wait in a queue until the
** game asks for them. Winsock is gone from this port, the name stayed because it is used in
** many places. See UDPInterfaceClass for the protocol.
**
*/
class WinsockInterfaceClass {

	public:

		WinsockInterfaceClass(void);
		virtual ~WinsockInterfaceClass(void);

		bool Init(void);
		virtual void Close(void);

		virtual void Close_Socket(void) {}
		virtual int  Read(void *buffer, int &buffer_len, void *address, int &address_len);
		virtual void WriteTo (void *, int, void *) {}
		virtual void Broadcast (void *, int) {}
		virtual void Discard_In_Buffers (void);
		virtual void Discard_Out_Buffers (void) {}
		virtual bool Start_Listening (void);
		virtual void Stop_Listening (void);
		virtual void Set_Broadcast_Address ( void * ) {}

		virtual ProtocolEnum Get_Protocol (void) {
			return (PROTOCOL_NONE);
		}

		virtual bool Open_Socket ( int ) {
			return (false);
		}

		/*
		** Move the packets that have arrived to the queue. Called by the message loop.
		*/
		virtual void Receive (void) {}

	protected:

		/*
		** This struct contains the information needed for each incoming packet.
		*/
		typedef struct tWinsockBufferType {
			unsigned char		Address [64];	// The IP address is at offset 4, where IPX has the node.
			int					BufferLen;		// Length of data in buffer
			unsigned char		Buffer[WS_RECEIVE_BUFFER_LEN];	// Buffer to store packet in.
		} WinsockBufferType;

		DynamicVectorClass <WinsockBufferType *> InBuffers;

		bool 					WinsockInitialised;
};


#endif	//WSPROTO_H
