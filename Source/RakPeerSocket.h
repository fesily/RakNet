// Klei fork socket wrapper (Android 2.3.1), recovered from the symbol-bearing
// target libDontStarve.so 2.3.1. RakPeerSocket is a 0x40-byte has-a wrapper
// around RakNetSocket2 (tag@0, RakPeer*@8, inner@0x10) that also carries the
// XboxConnect / EOS state; see KLEI_DELTA.md §2.2.

#pragma once

#include "RakNetTypes.h"
#include "RakNetSocket2.h"
#include "DS_List.h"
#include <string>
#include <vector>
#include <cstdint>

struct EOS_ProductUserIdDetails;
struct _tagEOS_P2P_OnIncomingConnectionRequestInfo;
struct _tagEOS_P2P_OnPeerConnectionEstablishedInfo;
struct _tagEOS_P2P_OnPeerConnectionInterruptedInfo;
struct _tagEOS_P2P_OnRemoteConnectionClosedInfo;

/// Klei fork encryption handle (global namespace; target mangles it as
/// `17tEncryptionHandle`). 0x40 bytes: 32-byte opaque key state, a 24-byte
/// std::vector<char>, and a bool. Target InitEncryption (0x93e1d8) zeroes all
/// 0x40 bytes; DeinitEncryption (0x93e1e8) is a no-op.
struct tEncryptionHandle
{
	uint64_t opaque[4];
	std::vector<char> data;
	bool flag;
};
void DeinitEncryption(tEncryptionHandle *handle);
std::vector<char> DecryptData(tEncryptionHandle handle, std::vector<char> input);
std::vector<char> EncryptData(tEncryptionHandle handle, std::vector<char> input);

namespace RakNet
{

class RakPeer;

/// Klei fork enum; 4-byte underlying type. Observed values: 1=Rak, 2/3=Steam,
/// 4=Xbox, 6/7=EOS (predicates test tag==1, (tag&~1)==2, tag==4, (tag&~1)==6).
enum SocketType
{
	SOCKET_TYPE_RAK = 1,
	SOCKET_TYPE_STEAM = 2,
	SOCKET_TYPE_STEAM_ALT = 3,
	SOCKET_TYPE_XBOX = 4,
	SOCKET_TYPE_EOS = 6,
	SOCKET_TYPE_EOS_ALT = 7
};

/// Klei fork socket wrapper. Layout (0x40 bytes), verified from target
/// disassembly: tag@0x00, peer@0x08, inner@0x10 (EOS notify id for EOS tags),
/// xboxConnections@0x18 (EOS established id for EOS), +0x20/+0x28 EOS notify
/// ids, eosNetConnections@0x30, eosSocketIndex@0x38.
class RakPeerSocket
{
public:
	/// Element of the Xbox (tag 4) connection list; 0x60 bytes (target
	/// List<XboxConn>::Insert stride 0x60, XboxConn::~XboxConn).
	struct XboxConn
	{
		SystemAddress *address;      // +0x00 (pointer, compared via SystemAddress::operator==)
		std::string name;            // +0x08 (24-byte libc++ string)
		tEncryptionHandle encryption; // +0x20..0x60 (64-byte handle: 32 opaque + vector + flag)
		XboxConn() {}
		~XboxConn() {}
	};

	/// Element of the EOS/Steam connection list; 0x18 bytes (target
	/// AddEOSNetConn / Send stride 0x18).
 	struct EOSNetConn
 	{
 		SystemAddress *address;              // +0x00
 		EOS_ProductUserIdDetails *userId;    // +0x08
 		bool flag0x10;                       // +0x10
 		uint8_t channel0x11;                 // +0x11
 		EOSNetConn() : address(0), userId(0), flag0x10(false), channel0x11(0) {}
 	};

	SocketType socketType;               // +0x00
	RakPeer *peer;                       // +0x08
	union
	{
		RakNetSocket2 *inner;            // +0x10
		uint64_t eosNotifyRequest;
	};
	union
	{
		DataStructures::List<XboxConn> *xboxConnections; // +0x18
		uint64_t eosNotifyEstablished;
	};
	uint64_t eosNotifyInterrupted;       // +0x20
	uint64_t eosNotifyClosed;            // +0x28
	DataStructures::List<EOSNetConn> *eosNetConnections; // +0x30
	uint32_t eosSocketIndex;             // +0x38
	uint32_t reserved0x3c;               // +0x3c


	// Target: member symbols (RakPeerSocket::...)
	__attribute__((used)) bool IsBerkleySocket(void)
	{
		int tag = (int) socketType;
		if (tag == 4 || tag == 1)
			return inner->IsBerkleySocket();
		return false;
	}
	__attribute__((used)) SystemAddress GetBoundAddress(void);
	bool IsEncryptedSocket(void);
	bool IsEncryptionEnabled(SystemAddress systemAddress);
	int Send(RNS2_SendParameters *sendParameters, const char *file, unsigned int line);
	bool InitEncryptionHandle(SystemAddress systemAddress);
	bool InitEncryptionHandle(SystemAddress systemAddress, const char *key);
	void DeinitEncryptionHandle(SystemAddress systemAddress);
	tEncryptionHandle GetEncryptionHandle(SystemAddress systemAddress);
};

/// Target: free functions in namespace RakNet.
inline __attribute__((used)) bool IsRakSocket(RakPeerSocket const *s) { return (int) s->socketType == 1; }
inline __attribute__((used)) bool IsXboxSocket(RakPeerSocket const *s) { return (int) s->socketType == 4; }
inline __attribute__((used)) bool IsEOSSocket(RakPeerSocket *s) { return (((int) s->socketType) & ~1) == 6; }
inline __attribute__((used)) bool IsSteamSocket(RakPeerSocket *s) { return (((int) s->socketType) & ~1) == 2; }
inline __attribute__((used)) RakNetSocket2 *GetRakSocket(RakPeerSocket *s)
{
	int tag = (int) s->socketType;
	if (tag == 1 || tag == 4)
		return s->inner;
	return 0;
}
inline __attribute__((used)) int GetEOSSocketIndex(RakPeerSocket *s) { return (int) s->eosSocketIndex; }
RakPeerSocket *CreateRakSocket(RakPeer *peer, RakNetSocket2 *inner);
RakPeerSocket *CreateXboxSocket(RakPeer *peer, RakNetSocket2 *inner);
bool EnableEncryption(RakPeerSocket *s, RakPeer *peer, SystemAddress systemAddress);

// Klei EOS net-connection list helpers (pure list operations; target 0x92869c..).
SystemAddress *AddEOSNetConn(RakPeerSocket *s, unsigned char channel, EOS_ProductUserIdDetails *userId);
void AddEOSNetConn(RakPeerSocket *s, unsigned char channel, EOS_ProductUserIdDetails *userId, SystemAddress systemAddress);
EOS_ProductUserIdDetails *GetEOSNetConn(RakPeerSocket *s, SystemAddress systemAddress, unsigned char *channelOut, bool *connectedOut);
SystemAddress GetAddressFromEOSNetConn(RakPeerSocket *s, EOS_ProductUserIdDetails *userId, unsigned char channel);
bool IsEOSNetConnConnected(RakPeerSocket *s, EOS_ProductUserIdDetails *userId);
void RemoveEOSNetConn(RakPeerSocket *s, EOS_ProductUserIdDetails *userId);
void SetEOSNetConnConnectionState(RakPeerSocket *s, EOS_ProductUserIdDetails *userId, bool connected);
#if defined(ANDROID)
RakPeerSocket *CreateEOSSocket(RakPeer *peer, unsigned char gameIndex, SystemAddress systemAddress, unsigned int socketIndex, SocketType socketType);
void DestroyEOSSocket(RakPeerSocket *s);
// Local EOS notify callbacks (target unnamed local functions 0x93cabc/0x93cb4c/
// 0x93cd10/0x93cdd8); hidden so they do not enter the module export table.
void EosOnIncomingConnectionRequest(const struct _tagEOS_P2P_OnIncomingConnectionRequestInfo *info) __attribute__((visibility("hidden")));
void EosOnPeerConnectionEstablished(const struct _tagEOS_P2P_OnPeerConnectionEstablishedInfo *info) __attribute__((visibility("hidden")));
void EosOnPeerConnectionInterrupted(const struct _tagEOS_P2P_OnPeerConnectionInterruptedInfo *info) __attribute__((visibility("hidden")));
void EosOnRemoteConnectionClosed(const struct _tagEOS_P2P_OnRemoteConnectionClosedInfo *info) __attribute__((visibility("hidden")));
#endif
} // namespace RakNet
