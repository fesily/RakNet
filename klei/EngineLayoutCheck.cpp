// Compile-time proof that klei/RakNetEngineLayout.hpp matches the vendor Source/
// structures at the shipped build's MTU (1200).
//
// This TU is intentionally not part of any target (the vendor tree is not built by
// this repository); run it directly:
//
//   clang++ -std=c++17 -fsyntax-only -I 3rd/RakNet/klei -I 3rd/RakNet/Source \
//           -I . 3rd/RakNet/klei/EngineLayoutCheck.cpp
//   clang++ -std=c++17 -fsyntax-only -DRAKNET_KLEI_SYSTEMADDRESS_VPORT=1 \
//           -I 3rd/RakNet/klei -I 3rd/RakNet/Source -I . \
//           3rd/RakNet/klei/EngineLayoutCheck.cpp
//
// The first run checks the desktop SystemAddress variant, the second the Android one
// (vPort present, sizeof 0x18). Both must pass; see KLEI_DELTA.md §1.6.
//
// It cannot include RakNetTypes.h from RakNetEngineLayout.hpp itself: that header
// defines `const SystemAddress UNASSIGNED_SYSTEM_ADDRESS`, whose constructor lives
// in RakNetTypes.cpp, so every includer would have to link RakNet. Keeping the
// check in its own TU keeps the public header link-free and still makes the
// equality a build-time fact whenever the check is run.

#include "RakNetEngineLayout.hpp"

#include "RakNetTypes.h"
#include "RakNetSocket2.h"
#include "ReplicaManager3.h"
#include "NetworkIDManager.h"
#include "RakPeer.h"
#include "RakPeerSocket.h"
#include "FileListTransferCBInterface.h"

#include <cstddef>
#include <type_traits>

#if (defined(__ANDROID__) || defined(ANDROID)) && defined(__has_include)
#if __has_include(<eos_p2p_types.h>)
#include <eos_p2p_types.h>
#define RAKNET_HAVE_EOS_SDK_TYPES 1
#endif
#endif

using namespace RakNet::Klei;

static_assert(MAXIMUM_MTU_SIZE == 1200);

// --- Klei fork layout deltas, pinned to the shipped builds -------------------
// RM3_NUM_OUTPUT_BITSTREAM_CHANNELS is 1, not upstream's 16. Android 2.3.1 evidence:
// LastSerializationResult::AllocBS allocates exactly 0x128 bytes, i.e. one BitStream
// plus one indicesToSend byte (16 channels would need 0x1210), and the engine's
// Replica3 subclasses start writing at +0x190.
static_assert(RakNet::RM3_NUM_OUTPUT_BITSTREAM_CHANNELS == 1);
static_assert(sizeof(RakNet::BitStream) == 0x120);
static_assert(sizeof(RakNet::LastSerializationResultBS) == 0x128);
static_assert(sizeof(RakNet::LastSerializationResult) == 0x18);

// Replica3 is pointer-width dependent (a 32-bit build measures 0x158).
#if UINTPTR_MAX == 0xFFFFFFFFFFFFFFFFu
static_assert(sizeof(RakNet::Replica3) == 0x190);
#endif

// SystemAddress: 0x14 on desktop, 0x18 on Android (vPort ahead of debugPort).
#if RAKNET_KLEI_SYSTEMADDRESS_VPORT
static_assert(sizeof(RakNet::SystemAddress) == 0x18);
static_assert(offsetof(RakNet::SystemAddress, vPort) == 0x10);
static_assert(offsetof(RakNet::SystemAddress, debugPort) == 0x12);
static_assert(offsetof(RakNet::SystemAddress, systemIndex) == 0x14);
#else
static_assert(sizeof(RakNet::SystemAddress) == 0x14);
static_assert(offsetof(RakNet::SystemAddress, debugPort) == 0x10);
static_assert(offsetof(RakNet::SystemAddress, systemIndex) == 0x12);
#endif

static_assert(sizeof(EngineSystemAddress) == sizeof(RakNet::SystemAddress));
static_assert(offsetof(EngineSystemAddress, address) == offsetof(RakNet::SystemAddress, address));
static_assert(offsetof(EngineSystemAddress, debugPort) ==
              offsetof(RakNet::SystemAddress, debugPort));

static_assert(sizeof(EngineSendParameters) == sizeof(RakNet::RNS2_SendParameters));
static_assert(offsetof(EngineSendParameters, data) == offsetof(RakNet::RNS2_SendParameters, data));
static_assert(offsetof(EngineSendParameters, length) ==
              offsetof(RakNet::RNS2_SendParameters, length));
static_assert(offsetof(EngineSendParameters, address) ==
              offsetof(RakNet::RNS2_SendParameters, systemAddress));
static_assert(offsetof(EngineSendParameters, ttl) == offsetof(RakNet::RNS2_SendParameters, ttl));

// Prefix mirror only: EngineBindParameters stops after the fields tooling reads,
// so sizeof intentionally differs (56 vs the source's 64; the source carries
// remotePortRakNetWasStartedOn_PS3_PS4_PSP2 at +38h). Every mirrored field must
// agree.
static_assert(offsetof(EngineBindParameters, port) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, port));
static_assert(offsetof(EngineBindParameters, hostAddress) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, hostAddress));
static_assert(offsetof(EngineBindParameters, addressFamily) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, addressFamily));
static_assert(offsetof(EngineBindParameters, type) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, type));
static_assert(offsetof(EngineBindParameters, protocol) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, protocol));
static_assert(offsetof(EngineBindParameters, nonBlockingSocket) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, nonBlockingSocket));
static_assert(offsetof(EngineBindParameters, setBroadcast) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, setBroadcast));
static_assert(offsetof(EngineBindParameters, setIPHdrIncl) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, setIPHdrIncl));
static_assert(offsetof(EngineBindParameters, doNotFragment) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, doNotFragment));
static_assert(offsetof(EngineBindParameters, pollingThreadPriority) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, pollingThreadPriority));
static_assert(offsetof(EngineBindParameters, eventHandler) ==
              offsetof(RakNet::RNS2_BerkleyBindParameters, eventHandler));

static_assert(sizeof(EngineRecvStruct) == sizeof(RakNet::RNS2RecvStruct));
static_assert(offsetof(EngineRecvStruct, bytesRead) ==
              offsetof(RakNet::RNS2RecvStruct, bytesRead));
static_assert(offsetof(EngineRecvStruct, systemAddress) ==
              offsetof(RakNet::RNS2RecvStruct, systemAddress));
static_assert(offsetof(EngineRecvStruct, timeRead) ==
              offsetof(RakNet::RNS2RecvStruct, timeRead));
static_assert(offsetof(EngineRecvStruct, socket) == offsetof(RakNet::RNS2RecvStruct, socket));

// RakPeerSocketLayout has no upstream counterpart: RakPeerSocket is Klei-only
// (KLEI_DELTA.md §2.2) and Source/ only forward-declares it in klei/. Its slots
// are pinned by the shipped instructions, not by a source definition, and they
// describe the DESKTOP object; Android's RakPeerSocket is a different 0x40 wrapper.
#if !RAKNET_KLEI_SYSTEMADDRESS_VPORT
static_assert(offsetof(RakPeerSocketLayout, boundAddress) == 0x14);
static_assert(offsetof(RakPeerSocketLayout, socket) == 0x30);
static_assert(offsetof(RakPeerSocketLayout, eventHandler) == 0x68);
static_assert(offsetof(RakPeerSocketLayout, refCount) == 0x78);
static_assert(offsetof(RakPeerSocketLayout, stopFlag) == 0x7C);
#endif

// ---------------------------------------------------------------------------
// Klei Android 2.3.1 ABI alignment (KLEI_DELTA.md §1.3/§1.5/§1.6). All numbers
// below were read from the symbol-bearing target libDontStarve.so 2.3.1.
// Vtable slot order (_ZTVN6RakNet8Replica3E 39 slots, Connection_RM3 16 slots,
// ReplicaManager3 Update pure) is verified against the produced module's ELF by
// tools/raknet/android/build_android.py (see REPORT.md).
// ---------------------------------------------------------------------------
namespace {
struct ReplicaManager3LayoutProbe : RakNet::ReplicaManager3 {
    using RakNet::ReplicaManager3::defaultSendParameters;
    using RakNet::ReplicaManager3::auxFlag0x28;
    using RakNet::ReplicaManager3::auxQword0x30;
    using RakNet::ReplicaManager3::auxQword0x38;
    using RakNet::ReplicaManager3::auxQword0x40;
    using RakNet::ReplicaManager3::auxQword0x48;
    using RakNet::ReplicaManager3::auxQword0x50;
    using RakNet::ReplicaManager3::auxByte0x58;
    using RakNet::ReplicaManager3::auxByte0x59;
    using RakNet::ReplicaManager3::auxByte0x5a;
    using RakNet::ReplicaManager3::autoSerializeInterval;
    using RakNet::ReplicaManager3::worldsArray;
    using RakNet::ReplicaManager3::worldsList;
};
struct ConnectionRM3LayoutProbe : RakNet::Connection_RM3 {
    using RakNet::Connection_RM3::systemAddress;
    using RakNet::Connection_RM3::guid;
    using RakNet::Connection_RM3::gotDownloadComplete;
    using RakNet::Connection_RM3::bitStream1;
    using RakNet::Connection_RM3::bitStream2;
    using RakNet::Connection_RM3::unknownTail0x2e0;
};
struct NetworkIDManagerLayoutProbe : RakNet::NetworkIDManager {
    using RakNet::NetworkIDManager::startingOffset;
    using RakNet::NetworkIDManager::localRangeLow;
    using RakNet::NetworkIDManager::localRangeHigh;
};
struct RakNetSocket2LayoutProbe : RakNet::RakNetSocket2 {
    using RakNet::RakNetSocket2::eventHandler;
    using RakNet::RakNetSocket2::socketType;
    using RakNet::RakNetSocket2::boundAddress;
    using RakNet::RakNetSocket2::userConnectionSocketIndex;
    using RakNet::RakNetSocket2::isEncryptedSocket;
};
struct RNS2BerkleyLayoutProbe : RakNet::RNS2_Berkley {
    using RakNet::RNS2_Berkley::slo;
};
#if RAKNET_KLEI_RAKPEER_ANDROID_LAYOUT
struct RakPeerLayoutProbe : RakNet::RakPeer {
    using RakNet::RakPeer::EncryptionKeyRequest;
    using RakNet::RakPeer::pendingKeyRequestKey;
    using RakNet::RakPeer::pendingKeyRequestRegion;
    using RakNet::RakPeer::pendingKeyRequests;
    using RakNet::RakPeer::endThreads;
    using RakNet::RakPeer::maximumNumberOfPeers;
    using RakNet::RakPeer::maximumIncomingConnections;
    using RakNet::RakPeer::offlinePingResponse;
    using RakNet::RakPeer::incomingPassword;
    using RakNet::RakPeer::incomingPasswordLength;
    using RakNet::RakPeer::rakPeerMutexes;
    using RakNet::RakPeer::connectionCancelQueue;
    using RakNet::RakPeer::requestedConnectionQueueMutex;
    using RakNet::RakPeer::connectionCancelQueueMutex;
    using RakNet::RakPeer::bufferedCommands;
    using RakNet::RakPeer::socketList;
    using RakNet::RakPeer::packetAllocationPool;
    using RakNet::RakPeer::packetReturnQueue;
    using RakNet::RakPeer::sendReceiptSerial;
    using RakNet::RakPeer::steamSocketInterface;
    using RakNet::RakPeer::networkManager;
    using RakNet::RakPeer::gameBase;
    using RakNet::RakPeer::gameIndex;
};
#endif
} // namespace

static_assert(sizeof(RakNet::ReplicaManager3) == 0x890, "ReplicaManager3 sizeof (target 0x890)");
static_assert(offsetof(ReplicaManager3LayoutProbe, defaultSendParameters) == 0x18);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxFlag0x28) == 0x28);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxQword0x30) == 0x30);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxQword0x38) == 0x38);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxQword0x40) == 0x40);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxQword0x48) == 0x48);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxQword0x50) == 0x50);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxByte0x58) == 0x58);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxByte0x59) == 0x59);
static_assert(offsetof(ReplicaManager3LayoutProbe, auxByte0x5a) == 0x5a);
static_assert(offsetof(ReplicaManager3LayoutProbe, autoSerializeInterval) == 0x60);
static_assert(offsetof(ReplicaManager3LayoutProbe, worldsArray) == 0x88);
static_assert(offsetof(ReplicaManager3LayoutProbe, worldsList) == 0x880);

static_assert(std::is_same<decltype(&RakNet::Replica3::OnUserReplicaPostSerializeTick),
                           void (RakNet::Replica3::*)()>::value,
              "Replica3::OnUserReplicaPostSerializeTick (Klei slot 21)");

#if UINTPTR_MAX == 0xFFFFFFFFFFFFFFFFu
#if RAKNET_KLEI_SYSTEMADDRESS_VPORT
// Connection_RM3 embeds SystemAddress, so these offsets hold only for the
// Android SystemAddress variant (sizeof 0x18).
static_assert(sizeof(RakNet::Connection_RM3) == 0x2E8, "Connection_RM3 sizeof (target 0x2e8)");
static_assert(offsetof(ConnectionRM3LayoutProbe, systemAddress) == 0x0c);
static_assert(offsetof(ConnectionRM3LayoutProbe, guid) == 0x28);
static_assert(offsetof(ConnectionRM3LayoutProbe, gotDownloadComplete) == 0x98);
static_assert(offsetof(ConnectionRM3LayoutProbe, bitStream1) == 0xa0);
static_assert(offsetof(ConnectionRM3LayoutProbe, bitStream2) == 0x1c0);
static_assert(offsetof(ConnectionRM3LayoutProbe, unknownTail0x2e0) == 0x2e0);
#endif

static_assert(sizeof(RakNet::NetworkIDObject) == 0x28);
static_assert(sizeof(RakNet::NetworkIDManager) == 0x2020);
static_assert(offsetof(NetworkIDManagerLayoutProbe, startingOffset) == 0x2008);
static_assert(offsetof(NetworkIDManagerLayoutProbe, localRangeLow) == 0x2010);
static_assert(offsetof(NetworkIDManagerLayoutProbe, localRangeHigh) == 0x2018);
#endif

#if defined(__ANDROID__) || defined(ANDROID)
static_assert(sizeof(::tEncryptionHandle) == 0x40);
static_assert(sizeof(RakNet::SocketType) == 4);
static_assert(sizeof(RakNet::RakPeerSocket) == 0x40);
static_assert(offsetof(RakNet::RakPeerSocket, socketType) == 0x00);
static_assert(offsetof(RakNet::RakPeerSocket, peer) == 0x08);
static_assert(offsetof(RakNet::RakPeerSocket, inner) == 0x10);
static_assert(offsetof(RakNet::RakPeerSocket, xboxConnections) == 0x18);
static_assert(offsetof(RakNet::RakPeerSocket, eosNotifyInterrupted) == 0x20);
static_assert(offsetof(RakNet::RakPeerSocket, eosNotifyClosed) == 0x28);
static_assert(offsetof(RakNet::RakPeerSocket, eosNetConnections) == 0x30);
static_assert(offsetof(RakNet::RakPeerSocket, eosSocketIndex) == 0x38);
static_assert(sizeof(RakNet::RakPeerSocket::XboxConn) == 0x60);
static_assert(offsetof(RakNet::RakPeerSocket::XboxConn, address) == 0x00);
static_assert(offsetof(RakNet::RakPeerSocket::XboxConn, name) == 0x08);
static_assert(offsetof(RakNet::RakPeerSocket::XboxConn, encryption) == 0x20);
static_assert(offsetof(RakNet::RakPeerSocket::XboxConn, encryption) + offsetof(tEncryptionHandle, opaque) == 0x20);
static_assert(offsetof(RakNet::RakPeerSocket::XboxConn, encryption) + offsetof(tEncryptionHandle, data) == 0x40);
static_assert(offsetof(RakNet::RakPeerSocket::XboxConn, encryption) + offsetof(tEncryptionHandle, flag) == 0x58);
static_assert(sizeof(RakNet::RakPeerSocket::EOSNetConn) == 0x18);
static_assert(offsetof(RakNet::RakPeerSocket::EOSNetConn, address) == 0x00);
static_assert(offsetof(RakNet::RakPeerSocket::EOSNetConn, userId) == 0x08);
static_assert(offsetof(RakNet::RakPeerSocket::EOSNetConn, flag0x10) == 0x10);
static_assert(offsetof(RakNet::RakPeerSocket::EOSNetConn, channel0x11) == 0x11);
static_assert(offsetof(RakNet::RakPeerSocket, eosNotifyRequest) == 0x10);
static_assert(offsetof(RakNet::RakPeerSocket, eosNotifyEstablished) == 0x18);
static_assert(offsetof(RakNet::SocketDescriptor, isEncrypted) == 0x2d);
static_assert(offsetof(RakNet::SocketDescriptor, unknownField0x3c) == 0x3c);
#ifdef RAKNET_HAVE_EOS_SDK_TYPES
static_assert(sizeof(EOS_ProductUserId) == 8);
static_assert(sizeof(EOS_P2P_SocketId) == 40);
static_assert(offsetof(EOS_P2P_SocketId, SocketName) == 4);
static_assert(sizeof(EOS_P2P_OnIncomingConnectionRequestInfo) == 32);
static_assert(offsetof(EOS_P2P_OnIncomingConnectionRequestInfo, RemoteUserId) == 16);
static_assert(sizeof(EOS_P2P_OnPeerConnectionEstablishedInfo) == 40);
static_assert(offsetof(EOS_P2P_OnPeerConnectionEstablishedInfo, ClientData) == 0);
static_assert(offsetof(EOS_P2P_OnPeerConnectionEstablishedInfo, RemoteUserId) == 16);
static_assert(offsetof(EOS_P2P_OnPeerConnectionEstablishedInfo, ConnectionType) == 32);
static_assert(offsetof(EOS_P2P_OnPeerConnectionInterruptedInfo, RemoteUserId) == 16);
static_assert(sizeof(EOS_P2P_OnRemoteConnectionClosedInfo) == 40);
static_assert(offsetof(EOS_P2P_OnRemoteConnectionClosedInfo, SocketId) == 24);
static_assert((int) EOS_EPacketReliability::EOS_PR_ReliableOrdered == 2);
#endif
#if UINTPTR_MAX == 0xFFFFFFFFFFFFFFFFu
static_assert(sizeof(RakNet::RakNetSocket2) == 0x38);
static_assert(offsetof(RakNetSocket2LayoutProbe, socketType) == 0x10);
static_assert(offsetof(RakNetSocket2LayoutProbe, boundAddress) == 0x14);
static_assert(offsetof(RakNetSocket2LayoutProbe, isEncryptedSocket) == 0x30);
static_assert(sizeof(RakNet::RNS2_Berkley) == 0xb0);
static_assert(offsetof(RNS2BerkleyLayoutProbe, slo) == 0xa8);
#endif
#endif // Android

#if RAKNET_KLEI_RAKPEER_ANDROID_LAYOUT
static_assert(sizeof(RakPeerLayoutProbe::EncryptionKeyRequest) == 0x60);
static_assert(sizeof(RakNet::RakPeer) == 0x8e8, "RakPeer sizeof (Android 2.3.1 target 0x8e8)");
static_assert(offsetof(RakPeerLayoutProbe, pendingKeyRequestKey) == 0x10);
static_assert(offsetof(RakPeerLayoutProbe, pendingKeyRequestRegion) == 0x28);
static_assert(offsetof(RakPeerLayoutProbe, pendingKeyRequests) == 0x40);
static_assert(offsetof(RakPeerLayoutProbe, endThreads) == 0x50);
static_assert(offsetof(RakPeerLayoutProbe, maximumNumberOfPeers) == 0x54);
static_assert(offsetof(RakPeerLayoutProbe, maximumIncomingConnections) == 0x58);
static_assert(offsetof(RakPeerLayoutProbe, offlinePingResponse) == 0x60);
static_assert(offsetof(RakPeerLayoutProbe, incomingPassword) == 0x180);
static_assert(offsetof(RakPeerLayoutProbe, incomingPasswordLength) == 0x280);
static_assert(offsetof(RakPeerLayoutProbe, rakPeerMutexes) == 0x2c8);
static_assert(offsetof(RakPeerLayoutProbe, connectionCancelQueue) == 0x3c0);
static_assert(offsetof(RakPeerLayoutProbe, requestedConnectionQueueMutex) == 0x3d8);
static_assert(offsetof(RakPeerLayoutProbe, connectionCancelQueueMutex) == 0x400);
static_assert(offsetof(RakPeerLayoutProbe, bufferedCommands) == 0x428);
static_assert(offsetof(RakPeerLayoutProbe, socketList) == 0x5e8);
static_assert(offsetof(RakPeerLayoutProbe, packetAllocationPool) == 0x838);
static_assert(offsetof(RakPeerLayoutProbe, packetReturnQueue) == 0x880);
static_assert(offsetof(RakPeerLayoutProbe, sendReceiptSerial) == 0x8c0);
static_assert(offsetof(RakPeerLayoutProbe, steamSocketInterface) == 0x8c8);
static_assert(offsetof(RakPeerLayoutProbe, networkManager) == 0x8d0);
static_assert(offsetof(RakPeerLayoutProbe, gameBase) == 0x8d8);
static_assert(offsetof(RakPeerLayoutProbe, gameIndex) == 0x8e0);
#endif

int main() {}

// Klei OnFileStruct extension: +624 networkManager, sizeof 632 (DDTCallback::OnFile).
static_assert(sizeof(RakNet::FileListTransferCBInterface::OnFileStruct) == 632);
static_assert(offsetof(RakNet::FileListTransferCBInterface::OnFileStruct, networkManager) == 624);
