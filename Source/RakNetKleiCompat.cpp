// Klei Android 2.3.1 symbol-parity helpers.
//
// The shipped libDontStarve.so exports a number of implicit template
// instantiations and inline emissions that our build does not instantiate
// naturally (the engine's TUs use them). Explicit instantiations here emit the
// same weak symbols without changing any source behaviour. Android-only; the
// desktop build compiles this TU empty.

#if defined(__ANDROID__)

#include "BitStream.h"
#include "RakMemoryOverride.h"
#include "RakNetTypes.h"
#include "InternalPacket.h"
#include "RakPeer.h"
#include "FileListTransfer.h"
#include "FileList.h"
#include "DirectoryDeltaTransfer.h"
#include "StatisticsHistory.h"
#include "ReplicaManager3.h"
#include "RakPeerSocket.h"
#include "NetworkIDManager.h"
#include <typeinfo>
#include "DS_List.h"
#include "DS_Queue.h"
#include "DS_MemoryPool.h"
#include "DS_ThreadsafeAllocatingQueue.h"
#include "Lobby2Message.h"
#include "DS_Map.h"
#include "DS_Heap.h"
#include "DS_RangeList.h"
#include "DS_HuffmanEncodingTree.h"
#include "RPC4Plugin.h"
#include "StringTable.h"
#include "NatPunchthroughClient.h"
#include <new>
#include <string>
#include <cstring>

class cNetworkComponent;

namespace
{
	typedef RakNet::ClanInfo& (RakNet::ClanInfo::*KleiClanAssign)(const RakNet::ClanInfo&);
	typedef RakNet::EmailResult& (RakNet::EmailResult::*KleiEmailAssign)(const RakNet::EmailResult&);
	KleiClanAssign volatile kleiClanAssign = &RakNet::ClanInfo::operator=;
	KleiEmailAssign volatile kleiEmailAssign = &RakNet::EmailResult::operator=;
	RakNet::ClanInfo *volatile kleiClanObjA;
	RakNet::ClanInfo *volatile kleiClanObjB;
	RakNet::EmailResult *volatile kleiEmailObjA;
	RakNet::EmailResult *volatile kleiEmailObjB;
}
extern "C" __attribute__((used)) void klei_force_lobby2_assign()
{
	RakNet::ClanInfo *a = (RakNet::ClanInfo *) kleiClanObjA;
	RakNet::ClanInfo *b = (RakNet::ClanInfo *) kleiClanObjB;
	if (a && b)
		(a->*kleiClanAssign)(*b);
	RakNet::EmailResult *ea = (RakNet::EmailResult *) kleiEmailObjA;
	RakNet::EmailResult *eb = (RakNet::EmailResult *) kleiEmailObjB;
	if (ea && eb)
		(ea->*kleiEmailAssign)(*eb);
}

// Target 0x93e1ac..0x93e350: Klei encryption helper exports. The shipped
// build compiles encryption to stubs: Init* zero the 0x40-byte handle, Deinit*
// are no-ops, and Encrypt/Decrypt return an empty vector.
tEncryptionHandle DoInitEncryption(const char *key)
{
	(void) key;
	return tEncryptionHandle();
}
tEncryptionHandle InitEncryption(const char *key)
{
	(void) key;
	return tEncryptionHandle();
}
void DoDeinitEncryption(tEncryptionHandle *handle)
{
	(void) handle;
}
void DeinitEncryption(tEncryptionHandle *handle)
{
	(void) handle;
}
std::vector<char> DoEncrypt(tEncryptionHandle handle, std::vector<char> input)
{
	(void) handle;
	(void) input;
	return std::vector<char>();
}
std::vector<char> DoDecrypt(tEncryptionHandle handle, std::vector<char> input)
{
	(void) handle;
	(void) input;
	return std::vector<char>();
}
std::vector<char> EncryptData(tEncryptionHandle handle, std::vector<char> input)
{
	return DoEncrypt(handle, input);
}
std::vector<char> DecryptData(tEncryptionHandle handle, std::vector<char> input)
{
	return DoDecrypt(handle, input);
}

// Target 0x89f214 / 0x89f338: string-table index helpers (Klei additions).
void SerializeStringNum(RakNet::BitStream &bs, const std::string &input, const char **stringList, unsigned char stringListSize)
{
	const char *inputCString = input.c_str();
	for (unsigned int i = 0; i < stringListSize; i++)
	{
		if (strcmp(inputCString, stringList[i]) == 0)
		{
			bs.Write1();
			unsigned char out[4];
			int bits = 8 - RakNet::BitStream::NumberOfLeadingZeroes((unsigned char) 0x0f);
			unsigned char idx = (unsigned char) i;
			unsigned char *writePtr = &idx;
			if (RakNet::BitStream::IsNetworkOrderInternal())
			{
				RakNet::BitStream::ReverseBytes(&idx, out, 1);
				writePtr = out;
			}
			bs.WriteBits(writePtr, bits, true);
			return;
		}
	}
	bs.Write0();
	RakNet::RakString::Serialize(input.c_str(), &bs);
}
bool DeserializeStringNum(RakNet::BitStream &bs, std::string &out, const char **stringList, unsigned char stringListSize)
{
	if (bs.GetNumberOfUnreadBits() == 0)
		return false;
	if (bs.ReadBit())
	{
		unsigned char idx = 0;
		int bits = 8 - RakNet::BitStream::NumberOfLeadingZeroes((unsigned char) 0x0f);
		if (!bs.ReadBits(&idx, bits, true))
			return false;
		if (RakNet::BitStream::IsNetworkOrderInternal())
			RakNet::BitStream::ReverseBytesInPlace(&idx, 1);
		if (idx >= stringListSize)
			return false;
		out.assign(stringList[idx]);
		return true;
	}
	RakNet::RakString temp;
	if (!temp.Deserialize(&bs))
		return false;
	out.assign(temp.C_String());
	return true;
}

// --- Klei SocketLayerOverride typeinfo --------------------------------------
// Target exports typeinfo/typeinfo-name for RakNet::SocketLayerOverride on
// Android. A derived probe with its typeid referenced forces emission of both
// the derived and the base RTTI.
namespace
{
	struct KleiSocketLayerOverrideProbe : RakNet::SocketLayerOverride
	{
		int RakNetSendTo(const char *, int, const RakNet::SystemAddress &) override { return 0; }
		int RakNetRecvFrom(char *, RakNet::SystemAddress *, bool) override { return 0; }
		bool IsExternalAddressOverridden(const RakNet::SystemAddress &) override { return false; }
	};
}
const std::type_info &klei_socket_layer_override_typeinfo()
{
	return typeid(RakNet::SocketLayerOverride);
}
void *klei_socket_layer_override_probe_instance()
{
	static KleiSocketLayerOverrideProbe probe;
	return &probe;
}

namespace RakNet
{
	// --- BitStream template methods (target emits these weak symbols) -------
	template void BitStream::Write<float>(float const &);
	template bool BitStream::Read<float>(float &);
	template bool BitStream::Read<int>(int &);
	template bool BitStream::Read<short>(short &);
	template bool BitStream::Read<float[4]>(float (&)[4]);

	template void BitStream::WriteCasted<int, long>(long const &);
	template void BitStream::WriteCasted<unsigned int, long>(long const &);
	template void BitStream::WriteCasted<short, long>(long const &);

	template void BitStream::WriteBitsFromIntegerRange<unsigned char>(const unsigned char, const unsigned char, const unsigned char, bool);
	template void BitStream::WriteBitsFromIntegerRange<unsigned char>(const unsigned char, const unsigned char, const unsigned char, const int, bool);
	template void BitStream::WriteBitsFromIntegerRange<int>(const int, const int, const int, const int, bool);
	template void BitStream::WriteBitsFromIntegerRange<unsigned int>(const unsigned int, const unsigned int, const unsigned int, const int, bool);
	template void BitStream::WriteBitsFromIntegerRange<unsigned short>(const unsigned short, const unsigned short, const unsigned short, bool);
	template void BitStream::WriteBitsFromIntegerRange<unsigned short>(const unsigned short, const unsigned short, const unsigned short, const int, bool);

	template bool BitStream::ReadBitsFromIntegerRange<unsigned char>(unsigned char &, const unsigned char, const unsigned char, bool);
	template bool BitStream::ReadBitsFromIntegerRange<int>(int &, const int, const int, const int, bool);
	template bool BitStream::ReadBitsFromIntegerRange<unsigned int>(unsigned int &, const unsigned int, const unsigned int, bool);
	template bool BitStream::ReadBitsFromIntegerRange<unsigned int>(unsigned int &, const unsigned int, const unsigned int, const int, bool);
	template bool BitStream::ReadBitsFromIntegerRange<unsigned short>(unsigned short &, const unsigned short, const unsigned short, bool);
	template bool BitStream::ReadBitsFromIntegerRange<unsigned short>(unsigned short &, const unsigned short, const unsigned short, const int, bool);

	// --- RakMemoryOverride wrappers (target weak instantiations) ------------
	template FriendInfo *OP_NEW_ARRAY<FriendInfo>(int, const char *, unsigned int);
	template SubmittedMatch *OP_NEW_ARRAY<SubmittedMatch>(int, const char *, unsigned int);
	template DirectoryDeltaTransfer *OP_NEW<DirectoryDeltaTransfer>(const char *, unsigned int);
}

namespace DataStructures
{
	// --- Container template member emissions (target weak instantiations) ---
	// Additional weak emissions recovered from target symbols.
	template void OrderedList<RakNet::uint24_t, RangeNode<RakNet::uint24_t>, &RangeNodeComp<RakNet::uint24_t> >::RemoveAtIndex(unsigned int);
	template void OrderedList<unsigned short, RakNet::SplitPacketChannel*, &RakNet::SplitPacketChannelComp>::~OrderedList();
	template void OrderedList<char*, StrAndBool, &RakNet::StrAndBoolComp>::~OrderedList();
	template void OrderedList<unsigned char, RakNet::RPC4::LocalCallback*, &RakNet::RPC4::LocalCallbackComp>::~OrderedList();
	template void Map<RakNet::Replica3*, RakNet::Replica3*, &defaultMapKeyComparison<RakNet::Replica3*> >::Set(RakNet::Replica3* const&, RakNet::Replica3* const&);
	template void Map<int, RakNet::HuffmanEncodingTree*, &defaultMapKeyComparison<int> >::Set(int const&, RakNet::HuffmanEncodingTree* const&);
	template void Map<unsigned short, RakNet::FileListReceiver*, &defaultMapKeyComparison<unsigned short> >::Set(unsigned short const&, RakNet::FileListReceiver* const&);
	template void Heap<unsigned long, RakNet::InternalPacket*, false>::~Heap();
	template void List<Map<RakNet::Replica3*, RakNet::Replica3*, &defaultMapKeyComparison<RakNet::Replica3*> >::MapNode>::Insert(const Map<RakNet::Replica3*, RakNet::Replica3*, &defaultMapKeyComparison<RakNet::Replica3*> >::MapNode&, unsigned int, const char*, unsigned int);
	template void List<Map<int, RakNet::HuffmanEncodingTree*, &defaultMapKeyComparison<int> >::MapNode>::Insert(const Map<int, RakNet::HuffmanEncodingTree*, &defaultMapKeyComparison<int> >::MapNode&, unsigned int, const char*, unsigned int);
	template void ThreadsafeAllocatingQueue<RakNet::RakPeer::BufferedCommandStruct>::Push(RakNet::RakPeer::BufferedCommandStruct*);
	template void ThreadsafeAllocatingQueue<RakNet::RakPeer::SocketQueryOutput>::Push(RakNet::RakPeer::SocketQueryOutput*);
	template void List<RakNet::FileListTransfer::KleiFileToPushRecipient*>::~List();
	template void Queue<RakNet::FileListTransfer::KleiThreadData>::~Queue();
	template void Queue<int (*)(RakNet::FileListTransfer::KleiThreadData, bool*, void*)>::~Queue();
	template void List<RakNet::NatPunchthroughClient::KleiAddrAndGuid>::~List();
	template void Queue<RakNet::NatPunchthroughClient::KleiDSTAndFac>::~Queue();
	template void Queue<RakNet::ReliabilityLayer::KleiDatagramHistoryNode>::~Queue();
	template void List<RakNet::ReliabilityLayer::KleiUnreliableWithAckReceiptNode>::~List();
	template void List<RakNet::RakPeerSocket::XboxConn>::Insert(RakNet::RakPeerSocket::XboxConn const &, const char *, unsigned int);
	// Member-only instantiations: full-class instantiation pulls in members
	// (e.g. List<T>::GetIndexOf) that need per-type operators the target never
	// emitted. These are exactly the methods the target exports.
	template List<RakNet::FileListNode>::~List();
	template List<RakNet::FileListProgress *>::~List();
	template List<RakNet::PluginInterface2 *>::~List();
	template List<RakNet::RakString>::~List();
	template List<RakNet::ReplicaManager3::RM3World *>::~List();

	template Queue<RakNet::SystemAddress>::~Queue();
	template Queue<RakNet::InternalPacket *>::~Queue();
	template Queue<RakNet::Packet *>::~Queue();
	template Queue<int>::~Queue();

	template MemoryPool<RakNet::SystemAddress>::~MemoryPool();
	template MemoryPool<RakNet::InternalPacket>::~MemoryPool();
	template MemoryPool<RakNet::Packet>::~MemoryPool();
	template MemoryPool<RakNet::RemoteSystemIndex>::~MemoryPool();

	template void ThreadsafeAllocatingQueue<RakNet::SystemAddress>::Push(RakNet::SystemAddress *);
}

namespace RakNet
{
	template <>
	cNetworkComponent* NetworkIDManager::GET_OBJECT_FROM_ID<cNetworkComponent*>(NetworkID x)
	{
		NetworkIDObject *nio = GET_BASE_OBJECT_FROM_ID(x);
		if (nio == 0)
			return 0;
		if (nio->GetParent())
			return (cNetworkComponent*) nio->GetParent();
		return (cNetworkComponent*) ((char*) nio - 32);
	}
}

#endif // defined(__ANDROID__)
