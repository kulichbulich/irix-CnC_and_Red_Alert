/*
** Byte order of the network packets of Tiberian Dawn, see RA/netwire.h.
**
** A datagram is one of:
**   global:  GlobalHeaderType, then nothing (an ACK) or a GlobalPacketType
**   private: CommHeaderType, then nothing (an ACK) or the events that
**            Build_Send_Packet() or Send_FrameSync() of queue.cpp wrote
** The magic number of the header tells them apart.
**
** Positions and sizes of the members come from the structures, so they follow a
** change of a type. Keep in step by hand: a new member of a packet, a new
** network command, a new event type, and the format of the event streams of
** Add_Compressed_Events() and Add_Uncompressed_Events().
*/
#include "function.h"
#include "netwire.h"

/*
** The layouts that both byte orders share. The compilers of all supported
** platforms agree on them; a platform that does not must not use this code.
*/
static_assert(sizeof(CommHeaderType) == 8 && offsetof(CommHeaderType, PacketID) == 4, "CommHeaderType layout");
static_assert(sizeof(GlobalHeaderType) == 20 && offsetof(GlobalHeaderType, ProductID) == 18, "GlobalHeaderType layout");
static_assert(sizeof(EventClass::EventType) == 1 && offsetof(EventClass, MPlayerID) == 8 &&
	offsetof(EventClass, Data) == 12 && sizeof(EventClass) == 24, "EventClass layout");
static_assert(sizeof(SpecialClass) == 4, "SpecialClass is one word of bit fields");
static_assert(sizeof(GlobalPacketType) == 52 && offsetof(GlobalPacketType, PlayerInfo.House) == 16, "GlobalPacketType layout");
static_assert(offsetof(GlobalPacketType, ScenarioInfo.BuildLevel) ==
	offsetof(GlobalPacketType, ScenarioInfo.Credits) + size_of(GlobalPacketType, ScenarioInfo.Credits) + 1,
	"the option bits of ScenarioInfo are one byte after Credits");

/*
** Frame, ID and IsExecuted of EventClass share the word after Type.
*/
static const int EVENT_FRAME_WORD = 4;
static const int EVENT_FRAME_BITS = 27;

/*
** Offset and size of a member, as two arguments.
*/
#define GP(member)	(int)offsetof(GlobalPacketType, member), (int)size_of(GlobalPacketType, member)
#define EV(member)	(int)(offsetof(EventClass, Data.member) - offsetof(EventClass, Data)), (int)size_of(EventClass, Data.member)

/*
** Converts the part of EventClass::Data that an event of the given type uses.
** 'data' is the offset of the copy of Data in the datagram.
*/
static void Event_Data(WireClass &wire, int data, int type)
{
	switch (type) {
		case EventClass::ALLY:
		case EventClass::GAMESPEED:
			wire.Swap(data, EV(General.Value));
			break;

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

		case EventClass::SPECIAL:
			wire.Flags(data, EV(Options.Data));
			break;

		case EventClass::FRAMEINFO:
			wire.Swap(data, EV(FrameInfo.CRC));
			wire.Swap(data, EV(FrameInfo.CommandCount));
			break;

		case EventClass::TIMING:
			wire.Swap(data, EV(Timing.DesiredFrameRate));
			wire.Swap(data, EV(Timing.MaxAhead));
			break;

		case EventClass::PROCESS_TIME:
			wire.Swap(data, EV(ProcessTime.AverageTicks));
			break;

		/*
		** RESPONSE_TIME uses one byte, the other events no data.
		*/
		default:
			break;
	}
}


/*
** Converts the events of a private packet, which start at 'pos'.
*/
static void Events(WireClass &wire, int pos)
{
	const int data = (int)offsetof(EventClass, Data);

	/*
	** The packet starts with an EventClass up to the end of Data.FrameInfo. Its
	** type is FRAMEINFO, or FRAMESYNC in a packet of Send_FrameSync().
	*/
	const int header = data + (int)size_of(EventClass, Data.FrameInfo);
	if (!wire.Has(pos, header)) return;

	int type = wire.Data[pos];
	wire.Frame_Word(pos + EVENT_FRAME_WORD, EVENT_FRAME_BITS);
	Event_Data(wire, pos + data, EventClass::FRAMEINFO);

	if (type != EventClass::FRAMEINFO) return;

	/*
	** The protocol of the LAN game sends whole EventClass objects, the first one
	** included.
	*/
	if (CommProtocol == COMM_PROTOCOL_SINGLE_NO_COMP) {
		for (pos += (int)sizeof(EventClass); wire.Has(pos, sizeof(EventClass)); pos += (int)sizeof(EventClass)) {
			wire.Frame_Word(pos + EVENT_FRAME_WORD, EVENT_FRAME_BITS);
			Event_Data(wire, pos + data, wire.Data[pos]);
		}
		return;
	}

	/*
	** Otherwise each event is its type and the bytes of Data that the type uses,
	** see Extract_Compressed_Events().
	*/
	pos += header;
	while (wire.Has(pos, 1)) {
		type = wire.Data[pos++];
		if (type >= EventClass::LAST_EVENT) break;

		/*
		** A count follows a MEGAMISSION. The events after the first one of a run
		** differ in 'Whom' only and send nothing else.
		*/
		int units = 1;
		if (type == EventClass::MEGAMISSION && wire.Has(pos, 1)) {
			units = wire.Data[pos++];
		}
		Event_Data(wire, pos, type);
		pos += EventClass::EventLength[type];
		for ( ; units > 1 && wire.Has(pos, 1); units--) {
			wire.Swap(pos, 0, (int)size_of(EventClass, Data.MegaMission.Whom));
			pos += (int)size_of(EventClass, Data.MegaMission.Whom);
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
			wire.Swap(pos, GP(GameInfo.Version));
			wire.Flags(pos, (int)offsetof(GlobalPacketType, GameInfo.Version) + (int)size_of(GlobalPacketType, GameInfo.Version), 4);
			break;

		case NET_ANSWER_PLAYER:
		case NET_QUERY_JOIN:
		case NET_CONFIRM_JOIN:
			wire.Swap(pos, GP(PlayerInfo.House));
			wire.Swap(pos, GP(PlayerInfo.Color));
			wire.Swap(pos, GP(PlayerInfo.NameCRC));
			break;

		case NET_GAME_OPTIONS:
			wire.Swap(pos, GP(ScenarioInfo.Credits));
			wire.Flags(pos, (int)offsetof(GlobalPacketType, ScenarioInfo.BuildLevel) - 1, 1);
			wire.Swap(pos, GP(ScenarioInfo.Seed));
			wire.Flags(pos, GP(ScenarioInfo.Special));
			wire.Swap(pos, GP(ScenarioInfo.GameSpeed));
			break;

		case NET_GO:
			wire.Swap(pos, GP(ResponseTime.OneWay));
			break;

		/*
		** The last four bytes of the text buffer are two 16-bit numbers, the
		** magic number and the CRC of a message that was split.
		*/
		case NET_MESSAGE:
			wire.Swap(pos, (int)offsetof(GlobalPacketType, Message.Buf) + COMPAT_MESSAGE_LENGTH - 4, 2);
			wire.Swap(pos, (int)offsetof(GlobalPacketType, Message.Buf) + COMPAT_MESSAGE_LENGTH - 2, 2);
			wire.Swap(pos, GP(Message.NameCRC));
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
