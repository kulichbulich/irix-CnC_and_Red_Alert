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
 *                     $Archive:: /Sun/WSProto.cpp                                            $*
 *                                                                                             *
 *                      $Author:: Joe_b                                                       $*
 *                                                                                             *
 *                     $Modtime:: 8/20/97 10:54a                                              $*
 *                                                                                             *
 *                    $Revision:: 5                                                           $*
 *                                                                                             *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 *                                                                                             *
 *  WSProto.CPP WinsockInterfaceClass to provide an interface to Winsock protocols             *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 *                                                                                             *
 * Functions:                                                                                  *
 *                                                                                             *
 * WIC::WinsockInterfaceClass -- constructor for the WinsockInterfaceClass                     *
 * WIC::~WinsockInterfaceClass -- destructor for the WinsockInterfaceClass                     *
 * WIC::Close -- Releases any currently in use Winsock resources.                              *
 * WIC::Start_Listening -- Enable callbacks for read/write events on our socket                *
 * WIC::Stop_Listening -- Disable the winsock event callback                                   *
 * WIC::Discard_In_Buffers -- Discard any packets in our incoming packet holding buffers       *
 * WIC::Init -- Initialised Winsock and this class for use.                                    *
 * WIC::Read -- read any pending input from the communications socket                          *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include	"function.h"
#include	"wsproto.h"

#include	"netpoll.h"


static void Receive_Packets(void *data)
{
	((WinsockInterfaceClass *)data)->Receive();
}


WinsockInterfaceClass::WinsockInterfaceClass(void)
{
	WinsockInitialised = false;
}


WinsockInterfaceClass::~WinsockInterfaceClass(void)
{
	Stop_Listening();
	Discard_In_Buffers();
}


bool WinsockInterfaceClass::Init(void)
{
	Discard_In_Buffers();
	WinsockInitialised = true;
	return (true);
}


void WinsockInterfaceClass::Close(void)
{
	Stop_Listening();
	Close_Socket();
	WinsockInitialised = false;
}


/*
** Let the message loop fetch the packets that arrive.
*/
bool WinsockInterfaceClass::Start_Listening (void)
{
	Network_Register_Poll(Receive_Packets, this);
	return (true);
}


void WinsockInterfaceClass::Stop_Listening (void)
{
	Network_Unregister_Poll(Receive_Packets, this);
}


void WinsockInterfaceClass::Discard_In_Buffers (void)
{
	while ( InBuffers.Count() ) {
		delete InBuffers[0];
		InBuffers.Delete (0);
	}
}


/*
** Get the oldest packet. Returns its length or 0 if there is none.
*/
int WinsockInterfaceClass::Read(void *buffer, int &buffer_len, void *address, int &address_len)
{
	/*
	** Call the message loop to fetch new packets.
	*/
	Keyboard->Check();

	if ( InBuffers.Count() == 0 ) return (0);

	WinsockBufferType *packet = InBuffers [0];

	assert ( buffer_len >= packet->BufferLen );
	assert ( address_len >= (int)sizeof (packet->Address) );

	memcpy ( buffer, packet->Buffer, packet->BufferLen );
	memcpy ( address, packet->Address, sizeof (packet->Address) );
	buffer_len = packet->BufferLen;

	InBuffers.Delete ( 0 );
	delete packet;

	return ( buffer_len );
}
