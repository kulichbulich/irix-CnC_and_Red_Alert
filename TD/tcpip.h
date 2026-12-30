/*
**	Command & Conquer(tm)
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


/***************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D    S T U D I O S        **
 ***************************************************************************
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : TCPIP.CPP                                *
 *                                                                         *
 *                   Programmer : Steve Tall                               *
 *                                                                         *
 *                   Start Date : March 11th, 1996                         *
 *                                                                         *
 *                  Last Update : March 11th, 1996 [ST]                    *
 *                                                                         *
 *-------------------------------------------------------------------------*
 *                                                                         *
 *                                                                         *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 *                                                                         *
 *                                                                         *
 *                                                                         *
 *                                                                         *
 *                                                                         *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

extern bool Server;

#define PLANET_WESTWOOD_HANDLE_MAX 20
#define PLANET_WESTWOOD_PASSWORD_MAX 20
#define IP_ADDRESS_MAX 40
#define PORT_NUMBER_MAX 6

#define	VSS_ID					-1			// ID of the VSS connection.
/*
**	The TCP/IP code that worked together with Westwood Chat is not part of this port: the
**	servers are gone, and it was tied to Winsock and DDE. Games over a network use UDP
**	packets in place of IPX. This class only tells the rest of the code that there is
**	no such connection.
*/
class TcpipManagerClass {

	public:
		bool Init(void) {return(false);}
		void Start_Server(void) {}
		void Start_Client(void) {}
		int  Read(void *, int) {return(0);}
		void Write(void *, int) {}
		void Close(void) {}
		void Set_Host_Address(char *) {}
		void Set_Protocol_UDP(bool) {}
		bool Get_Connected(void) {return(false);}

		typedef enum ConnectStatusEnum {
			CONNECTED_OK = 0,
			NOT_CONNECTING,
			CONNECTING,
			UNABLE_TO_CONNECT_TO_SERVER,
			CONTACTING_SERVER,
			SERVER_ADDRESS_LOOKUP_FAILED,
			RESOLVING_HOST_ADDRESS,
			UNABLE_TO_ACCEPT_CLIENT,
			UNABLE_TO_CONNECT,
			CONNECTION_LOST
		} ConnectStatusEnum;

		ConnectStatusEnum Get_Connection_Status(void) {return(NOT_CONNECTING);}
};


extern TcpipManagerClass Winsock;

extern char PlanetWestwoodIPAddress[IP_ADDRESS_MAX];
extern long PlanetWestwoodPortNumber;
extern bool PlanetWestwoodIsHost;
extern int  Read_Game_Options(char *);
extern bool UseVirtualSubnetServer;
extern int  InternetMaxPlayers;


#define TXT_WINSOCK_CONNECTING							4567+13
#define TXT_WINSOCK_NOT_CONNECTING					4567+14
#define TXT_WINSOCK_UNABLE_TO_CONNECT_TO_SERVER	4567+15
#define TXT_WINSOCK_CONTACTING_SERVER				4567+16
#define TXT_WINSOCK_SERVER_ADDRESS_LOOKUP_FAILED	4567+17
#define TXT_WINSOCK_UNABLE_TO_ACCEPT_CLIENT		4567+18
#define TXT_WINSOCK_UNABLE_TO_CONNECT				4567+19
#define TXT_WINSOCK_CONNECTION_LOST					4567+20
#define TXT_WINSOCK_RESOLVING_HOST_ADDRESS			4567+21


#if (0)


struct tag tGameStatisticsStruct{
	char	WinnersName[20];
	char	LosersName[20];
	int	WinnersTeam;
	int	LosersTeam;
	int	WinnersCredits;
	int	LosersCredits;
	int	WinnersKills;
	int	LosersKills;
	int	ScenarioPlayed;
	int	GameTimeElapsed;
	int	VersionNumber;
	char	TimeDateStamp[12];
} GameStatisticsStruct;





extern GameStatisticsStruct GameStatistics;

#endif	//(0)


