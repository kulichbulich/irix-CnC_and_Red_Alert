/*
** Byte order of the network packets of Red Alert, see netwire.h.
**
** A datagram is one of:
**   global:  GlobalHeaderType, then nothing (an ACK), a GlobalPacketType or a
**            RemoteFileTransferType (NET_FILE_CHUNK)
**   private: CommHeaderType, then nothing (an ACK) or the events that
**            Build_Send_Packet() or Send_FrameSync() of queue.cpp wrote
** The magic number of the header tells them apart.
**
** Positions and sizes of the members come from the structures, so they follow a
** change of a type. Keep in step by hand: a new member of a packet, a new
** network command, a new event type, and the format of the event stream of
** Add_Compressed_Events(). The obsolete protocol without compression
** (COMM_PROTOCOL_SINGLE_NO_COMP) sends whole EventClass objects and is not
** converted.
*/
#include "function.h"
#include "netwire.h"

/*
** The layouts that both byte orders share. The compilers of all supported
** platforms agree on them; a platform that does not must not use this code.
*/
static_assert(sizeof(CommHeaderType) == 8 && offsetof(CommHeaderType, PacketID) == 4, "CommHeaderType layout");
static_assert(sizeof(GlobalHeaderType) == 12 && offsetof(GlobalHeaderType, ProductID) == 8, "GlobalHeaderType layout");
static_assert(sizeof(EventClass::EventType) == 1 && offsetof(EventClass, Data) == 8 && sizeof(EventClass) == 32, "EventClass layout");
static_assert(sizeof(SpecialClass) == 4, "SpecialClass is one word of bit fields");
static_assert(offsetof(GlobalPacketType, Name) == 2 && offsetof(GlobalPacketType, PlayerInfo.House) == 16, "GlobalPacketType layout");
static_assert(offsetof(GlobalPacketType, ScenarioInfo.BuildLevel) ==
	offsetof(GlobalPacketType, ScenarioInfo.Credits) + size_of(GlobalPacketType, ScenarioInfo.Credits) + 1,
	"the option bits of ScenarioInfo are one byte after Credits");
static_assert(offsetof(RemoteFileTransferType, BlockNumber) == 2 && offsetof(RemoteFileTransferType, RawData) == 6, "RemoteFileTransferType layout");

/*
** Frame, ID and IsExecuted of EventClass share the word after Type.
*/
static const int EVENT_FRAME_WORD = 4;
static const int EVENT_FRAME_BITS = 26;

/*
** Offset and size of a member, as two arguments.
*/
#define GP(member)	(int)offsetof(GlobalPacketType, member), (int)size_of(GlobalPacketType, member)
#define EV(member)	(int)(offsetof(EventClass, Data.member) - offsetof(EventClass, Data)), (int)size_of(EventClass, Data.member)

/*
** Converts the part of EventClass::Data that an event of the given type sends.
** 'data' is the offset of the copy of Data in the datagram.
*/
static void Event_Data(WireClass &wire, int data, int type)
{
	switch (type) {
		case EventClass::ALLY:
		case EventClass::GAMESPEED:
			wire.Swap(data, EV(General.Value));
			break;

		case EventClass::MEGAMISSION_F:
			wire.Swap(data, EV(MegaMission_F.Speed));
			wire.Swap(data, EV(MegaMission_F.MaxSpeed));
			// fall through: the other members are those of MegaMission
		case EventClass::MEGAMISSION:
			wire.Swap(data, EV(MegaMission.Whom));
			wire.Swap(data, EV(MegaMission.Mission));
			wire.Swap(data, EV(MegaMission.Target));
			wire.Swap(data, EV(MegaMission.Destination));
			break;

		case EventClass::IDLE:
		case EventClass::SCATTER:
		case EventClass::PRIMARY:
		case EventClass::REPAIR:
		case EventClass::SELL:
			wire.Swap(data, EV(Target.Whom));
			break;

		case EventClass::PLACE:
			wire.Swap(data, EV(Place.Type));
			wire.Swap(data, EV(Place.Cell));
			break;

		case EventClass::PRODUCE:
			wire.Swap(data, EV(Specific.ID));
			// fall through
		case EventClass::SUSPEND:
		case EventClass::ABANDON:
			wire.Swap(data, EV(Specific.Type));
			break;

		case EventClass::SPECIAL_PLACE:
			wire.Swap(data, EV(Special.ID));
			wire.Swap(data, EV(Special.Cell));
			break;

		case EventClass::ANIMATION:
			wire.Swap(data, EV(Anim.What));
			wire.Swap(data, EV(Anim.Owner));
			wire.Swap(data, EV(Anim.Where));
			break;

		case EventClass::SELLCELL:
			wire.Swap(data, EV(SellCell.Cell));
			break;

		case EventClass::SPECIAL:
			wire.Flags(data, EV(Options.Data));
			break;

		case EventClass::FRAMEINFO:
			wire.Swap(data, EV(FrameInfo.CRC));
			wire.Swap(data, EV(FrameInfo.CommandCount));
			break;

		case EventClass::ARCHIVE:
			wire.Swap(data, EV(NavCom.Whom));
			wire.Swap(data, EV(NavCom.Where));
			break;

		case EventClass::TIMING:
			wire.Swap(data, EV(Timing.DesiredFrameRate));
			wire.Swap(data, EV(Timing.MaxAhead));
			break;

		case EventClass::PROCESS_TIME:
			wire.Swap(data, EV(ProcessTime.AverageTicks));
			break;

		/*
		** RESPONSE_TIME sends one byte, ADDPLAYER is done by Events(), the other
		** events send no data.
		*/
		default:
			break;
	}
}


/*
** Converts the events of a private packet, which start at 'pos'. The format is
** the one that Extract_Compressed_Events() reads.
*/
static void Events(WireClass &wire, int pos)
{
	/*
	** The packet starts with an EventClass up to the end of Data.FrameInfo. Its
	** type is FRAMEINFO, or FRAMESYNC in a packet of Send_FrameSync().
	*/
	const int header = (int)(offsetof(EventClass, Data) + size_of(EventClass, Data.FrameInfo));
	if (!wire.Has(pos, header)) return;

	int type = wire.Data[pos];
	wire.Frame_Word(pos + EVENT_FRAME_WORD, EVENT_FRAME_BITS);
	Event_Data(wire, pos + (int)offsetof(EventClass, Data), EventClass::FRAMEINFO);
	pos += header;

	if (type != EventClass::FRAMEINFO) return;
	if (Session.CommProtocol == COMM_PROTOCOL_SINGLE_NO_COMP) return;

	/*
	** Then each event is its type and the bytes of Data that the type uses.
	*/
	while (wire.Has(pos, 1)) {
		type = wire.Data[pos++];
		if (type >= EventClass::LAST_EVENT) break;
		int length = EventClass::EventLength[type];

		switch (type) {

			/*
			** A count follows the type. The events after the first one of a
			** run differ in 'Whom' only and send nothing else.
			*/
			case EventClass::MEGAMISSION:
				{
					int units = wire.Has(pos, 1) ? wire.Data[pos] : 0;
					pos++;
					Event_Data(wire, pos, type);
					pos += length;
					for ( ; units > 1 && wire.Has(pos, 1); units--) {
						wire.Swap(pos, 0, (int)size_of(EventClass, Data.MegaMission.Whom));
						pos += (int)size_of(EventClass, Data.MegaMission.Whom);
					}
				}
				break;

			/*
			** Data.Variable.Size, then that many bytes.
			*/
			case EventClass::ADDPLAYER:
				{
					uint32_t size = wire.Get32(pos);
					wire.Swap(pos, 0, length);
					pos += length;
					if (size > (uint32_t)wire.Length) return;
					pos += (int)size;
				}
				break;

			default:
				Event_Data(wire, pos, type);
				pos += length;
				break;
		}
	}
}


/*
** Converts the packet of the global channel that starts at 'pos'.
*/
static void Global_Packet(WireClass &wire, int pos)
{
	unsigned command = wire.Get16(pos + (int)offsetof(GlobalPacketType, Command));
	wire.Swap(pos, GP(Command));

	switch (command) {
		case NET_ANSWER_GAME:
			wire.Flags(pos, GP(GameInfo));
			break;

		case NET_ANSWER_PLAYER:
		case NET_QUERY_JOIN:
		case NET_CONFIRM_JOIN:
			wire.Swap(pos, GP(PlayerInfo.House));
			wire.Swap(pos, GP(PlayerInfo.Color));
			wire.Swap(pos, GP(PlayerInfo.NameCRC));
			wire.Swap(pos, GP(PlayerInfo.MinVersion));
			wire.Swap(pos, GP(PlayerInfo.MaxVersion));
			wire.Swap(pos, GP(PlayerInfo.CheatCheck));
			break;

		case NET_CHAT_ANNOUNCE:
			wire.Swap(pos, GP(Chat.ID));
			wire.Swap(pos, GP(Chat.Color));
			break;

		case NET_REJECT_JOIN:
			wire.Swap(pos, GP(Reject.Why));
			break;

		case NET_GAME_OPTIONS:
		case NET_FILE_INFO:
			wire.Swap(pos, GP(ScenarioInfo.Credits));
			wire.Flags(pos, (int)offsetof(GlobalPacketType, ScenarioInfo.BuildLevel) - 1, 1);
			wire.Swap(pos, GP(ScenarioInfo.Seed));
			wire.Flags(pos, GP(ScenarioInfo.Special));
			wire.Swap(pos, GP(ScenarioInfo.GameSpeed));
			wire.Swap(pos, GP(ScenarioInfo.Version));
			wire.Swap(pos, GP(ScenarioInfo.FileLength));
			break;

		case NET_GO:
		case NET_LOADGAME:
			wire.Swap(pos, GP(ResponseTime.OneWay));
			break;

		case NET_MESSAGE:
			wire.Swap(pos, GP(Message.Color));
			wire.Swap(pos, GP(Message.NameCRC));
			break;

		/*
		** A block of a scenario file. This packet is a RemoteFileTransferType;
		** its command has the place and size of the one of GlobalPacketType.
		*/
		case NET_FILE_CHUNK:
			wire.Swap(pos, (int)offsetof(RemoteFileTransferType, BlockNumber), (int)size_of(RemoteFileTransferType, BlockNumber));
			wire.Swap(pos, (int)offsetof(RemoteFileTransferType, BlockLength), (int)size_of(RemoteFileTransferType, BlockLength));
			break;

		/*
		** The other commands use the name at most.
		*/
		default:
			break;
	}
}

void Net_Wire_Convert(void *buffer, int length, bool to_little)
{
	WireClass wire(buffer, length, to_little);

	if (!wire.Has(0, sizeof(CommHeaderType))) return;

	unsigned magic = wire.Get16((int)offsetof(CommHeaderType, MagicNumber));
	wire.Swap(0, (int)offsetof(CommHeaderType, MagicNumber), (int)size_of(CommHeaderType, MagicNumber));
	wire.Swap(0, (int)offsetof(CommHeaderType, PacketID), (int)size_of(CommHeaderType, PacketID));

	if (magic == IPXGlobalConnClass::GLOBAL_MAGICNUM) {
		wire.Swap(0, (int)offsetof(GlobalHeaderType, ProductID), (int)size_of(GlobalHeaderType, ProductID));
		if (wire.Has(sizeof(GlobalHeaderType), sizeof(NetCommandType))) {
			Global_Packet(wire, sizeof(GlobalHeaderType));
		}
	} else {
		Events(wire, sizeof(CommHeaderType));
	}
}
