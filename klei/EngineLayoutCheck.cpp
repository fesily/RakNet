// Compile-only i386 layout probe for 3rd/RakNet-macos.
// Compiled with:
//   clang++ -arch i386 -mmacosx-version-min=10.6 -std=c++17 -fsyntax-only \
//     -Wno-#warnings -isysroot <sdk> -I Source klei/EngineLayoutCheck.cpp
//
// Assertions cover the r181048 i386 port: MTU 1200, RNS2RecvStruct/RNS2_Generic,
// and the RM3 channel/bitstream/layout deltas (KLEI_DELTA.md §1/§5/§6).

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <list>
#include <algorithm>
#include <functional>
#include <memory>
#include <new>
#include <limits>
#include <cstdio>
#include <cstdlib>
#define protected public
#define private public
#include "RakNetTypes.h"
#include "BitStream.h"
#include "MessageIdentifiers.h"
#include "RakNetSocket2.h"
#include "NetworkIDObject.h"
#include "ReplicaManager3.h"
#undef protected
#undef private

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"

static_assert(sizeof(RakNet::RakNetGUID) == 12, "i386 RakNetGUID must be 12 bytes");
static_assert(sizeof(RakNet::NetworkIDObject) == 24, "i386 NetworkIDObject must be 24 bytes");
static_assert(sizeof(RakNet::SystemAddress) == 20, "i386 SystemAddress must be 20 bytes");
static_assert(sizeof(RakNet::BitStream) == 276, "i386 BitStream must be 276 bytes (0x114)");
static_assert(sizeof(RakNet::PRO) == 16, "i386 PRO must be 16 bytes");

// Layout offsets verified from the i386 baseline dump.
static_assert(offsetof(RakNet::RakNetGUID, systemIndex) == 8, "RakNetGUID::systemIndex @8");
static_assert(offsetof(RakNet::SystemAddress, debugPort) == 16, "SystemAddress::debugPort @16");

// MTU 1200 and RNS2_Generic/receive-buffer facts (r181048 i386).
static_assert(MAXIMUM_MTU_SIZE == 1200, "MAXIMUM_MTU_SIZE must be 1200");
static_assert(sizeof(RakNet::RNS2RecvStruct) == 0x4d4, "i386 RNS2RecvStruct size 0x4d4");
static_assert(offsetof(RakNet::RNS2RecvStruct, data) == 0, "RNS2RecvStruct::data @0");
static_assert(offsetof(RakNet::RNS2RecvStruct, bytesRead) == 0x4b0, "RNS2RecvStruct::bytesRead @0x4b0");
static_assert(offsetof(RakNet::RNS2RecvStruct, systemAddress) == 0x4b4, "RNS2RecvStruct::systemAddress @0x4b4");
static_assert(offsetof(RakNet::RNS2RecvStruct, timeRead) == 0x4c8, "RNS2RecvStruct::timeRead @0x4c8");
static_assert(offsetof(RakNet::RNS2RecvStruct, socket) == 0x4d0, "RNS2RecvStruct::socket @0x4d0");
static_assert(sizeof(RakNet::RNS2_Generic) == 0x94, "i386 RNS2_Generic size 0x94");
static_assert(offsetof(RakNet::RNS2_Generic, slo) == 0x90, "RNS2_Generic::slo @0x90");

// RM3 reference deltas.
static_assert(RakNet::RM3_NUM_OUTPUT_BITSTREAM_CHANNELS == 1, "RM3 channel count must be 1");
static_assert(sizeof(RakNet::LastSerializationResultBS) == 0x118, "LastSerializationResultBS size 0x118");
static_assert(sizeof(RakNet::Replica3) == 0x158, "Replica3 size 0x158");
static_assert(sizeof(RakNet::Connection_RM3) == 0x2a0, "Connection_RM3 size 0x2a0");
static_assert(offsetof(RakNet::Connection_RM3, bitStream1) == 0x74, "Connection_RM3::bitStream1 @0x74");
static_assert(offsetof(RakNet::Connection_RM3, bitStream2) == 0x188, "Connection_RM3::bitStream2 @0x188");
static_assert(offsetof(RakNet::Connection_RM3, unknownTail0x29c) == 0x29c, "Connection_RM3 tail @0x29c");
static_assert(sizeof(RakNet::ReplicaManager3) == 1116, "ReplicaManager3 size 1116 (0x45c)");
static_assert(offsetof(RakNet::ReplicaManager3, frameFlag0x1c) == 0x1c, "ReplicaManager3::frameFlag @0x1c");
static_assert(offsetof(RakNet::ReplicaManager3, frameDeserializeInterval) == 0x20, "ReplicaManager3::frameDeserializeInterval @0x20");
static_assert(offsetof(RakNet::ReplicaManager3, frameAdaptiveCap) == 0x28, "ReplicaManager3::frameAdaptiveCap @0x28");
static_assert(offsetof(RakNet::ReplicaManager3, unknownQword0x30) == 0x30, "ReplicaManager3::unknownQword @0x30");
static_assert(offsetof(RakNet::ReplicaManager3, autoSerializeInterval) == 0x38, "ReplicaManager3::autoSerializeInterval @0x38");

// Reference PacketLogger::BaseIDTOString disasm: 166-entry table (max ID 0xa5).
static_assert(ID_DST_HANDSHAKE_SERVER_INFO == 0x86, "ID_DST_HANDSHAKE_SERVER_INFO == 0x86");
static_assert(ID_DST_REPLICA_MANAGER_FRAME_COMPLETE == 0x8a, "ID_DST_REPLICA_MANAGER_FRAME_COMPLETE == 0x8a");
static_assert(ID_DST_VOICE_PACKET == 0xa5, "ID_DST_VOICE_PACKET == 0xa5");
static_assert(ID_PACKET_ENUM_SIZE == 0xa6, "ID_PACKET_ENUM_SIZE == 0xa6");

#pragma clang diagnostic pop
