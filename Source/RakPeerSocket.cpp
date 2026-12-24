// Klei fork socket wrapper implementation (Android 2.3.1).
//
// Bodies follow the target libDontStarve.so 2.3.1 disassembly where they are
// self-contained. Functions whose target bodies call engine-only EpicManager /
// EOS symbols are deliberately NOT implemented here (kept out of the module
// export table; see builds/android-raknet/module/replaceability.json).

#include "RakPeerSocket.h"
#include "RakPeer.h"
#include "RakMemoryOverride.h"
#include <new>
tEncryptionHandle InitEncryption(const char *key);
void DeinitEncryption(tEncryptionHandle *handle);
#if defined(ANDROID)
#include <eos_p2p_types.h>
extern void *cLoggerSingleton __asm__("_ZN4Util10cSingletonI7cLoggerE9mInstanceE") __attribute__((weak));
extern "C" void KleiLoggerLog(void *, int, int, const char *, ...) __asm__("_ZN21cLoggerImplementation3LogENS_9eLogLevelEN7LogType4TypeEPKcz") __attribute__((weak));
extern std::string base64_encode(const char *, unsigned int) __asm__("_Z13base64_encodePKhj") __attribute__((weak));
extern "C" std::string EpicManagerConvertProductUserId(EOS_ProductUserId userId) __asm__("_ZN11EpicManager20ConvertProductUserIdEP24EOS_ProductUserIdDetails") __attribute__((weak));
extern "C" EOS_EResult EpicManagerSend(EOS_ProductUserId userId, unsigned char channel, const void *data, unsigned int length, EOS_EPacketReliability reliability) __asm__("_ZN11EpicManager4SendEP24EOS_ProductUserIdDetailshPKvj22EOS_EPacketReliability") __attribute__((weak));
extern "C" EOS_EResult EpicManagerReceive(unsigned char gameIndex, char **dataOut, unsigned int *lengthOut, EOS_ProductUserIdDetails **userIdOut) __asm__("_ZN11EpicManager7ReceiveEhPPcPjPP24EOS_ProductUserIdDetails") __attribute__((weak));
extern "C" EOS_EResult EpicManagerAcceptConnectionUserId(EOS_ProductUserId userId) __asm__("_ZN11EpicManager16AcceptConnectionEP24EOS_ProductUserIdDetails") __attribute__((weak));
extern "C" EOS_EResult EpicManagerAcceptConnectionInfo(const EOS_P2P_OnIncomingConnectionRequestInfo *info) __asm__("_ZN11EpicManager16AcceptConnectionEPK43_tagEOS_P2P_OnIncomingConnectionRequestInfo") __attribute__((weak));
extern "C" EOS_EResult EpicManagerCloseConnection(EOS_ProductUserId userId) __asm__("_ZN11EpicManager15CloseConnectionEP24EOS_ProductUserIdDetails") __attribute__((weak));
extern "C" EOS_NotificationId EpicManagerAddNotifyPeerConnectionRequest(void *context, EOS_P2P_OnIncomingConnectionRequestCallback callback) __asm__("_ZN11EpicManager30AddNotifyPeerConnectionRequestEPvPFvPK43_tagEOS_P2P_OnIncomingConnectionRequestInfoE") __attribute__((weak));
extern "C" EOS_NotificationId EpicManagerAddNotifyPeerConnectionEstablished(void *context, EOS_P2P_OnPeerConnectionEstablishedCallback callback) __asm__("_ZN11EpicManager34AddNotifyPeerConnectionEstablishedEPvPFvPK43_tagEOS_P2P_OnPeerConnectionEstablishedInfoE") __attribute__((weak));
extern "C" EOS_NotificationId EpicManagerAddNotifyPeerConnectionInterrupted(void *context, EOS_P2P_OnPeerConnectionInterruptedCallback callback) __asm__("_ZN11EpicManager34AddNotifyPeerConnectionInterruptedEPvPFvPK43_tagEOS_P2P_OnPeerConnectionInterruptedInfoE") __attribute__((weak));
extern "C" EOS_NotificationId EpicManagerAddNotifyPeerConnectionClosed(void *context, EOS_P2P_OnRemoteConnectionClosedCallback callback) __asm__("_ZN11EpicManager29AddNotifyPeerConnectionClosedEPvPFvPK40_tagEOS_P2P_OnRemoteConnectionClosedInfoE") __attribute__((weak));
extern "C" void EpicManagerRemoveNotifyPeerConnectionRequest(EOS_NotificationId id) __asm__("_ZN11EpicManager33RemoveNotifyPeerConnectionRequestEm") __attribute__((weak));
extern "C" void EpicManagerRemoveNotifyPeerConnectionEstablished(EOS_NotificationId id) __asm__("_ZN11EpicManager37RemoveNotifyPeerConnectionEstablishedEm") __attribute__((weak));
extern "C" void EpicManagerRemoveNotifyPeerConnectionInterrupted(EOS_NotificationId id) __asm__("_ZN11EpicManager37RemoveNotifyPeerConnectionInterruptedEm") __attribute__((weak));
extern "C" void EpicManagerRemoveNotifyPeerConnectionClosed(EOS_NotificationId id) __asm__("_ZN11EpicManager32RemoveNotifyPeerConnectionClosedEm") __attribute__((weak));
#endif

namespace RakNet
{
namespace
{
	// Target InitEncryption (0x93e1d8) is a stub that zeroes the 0x40-byte
	// handle; DeinitEncryption (0x93e1e8) is a no-op.
	void KleiInitEncryption(tEncryptionHandle &handle)
	{
		handle.opaque[0]=0;
		handle.opaque[1]=0;
		handle.opaque[2]=0;
		handle.opaque[3]=0;
		handle.data.clear();
		handle.flag=false;
	}
	void KleiDeinitEncryption(tEncryptionHandle *handle)
	{
		(void) handle;
	}
}


RakPeerSocket *CreateRakSocket(RakPeer *peer, RakNetSocket2 *inner)
{
	// Target 0x928e0c: operator new(0x40); tag=1, peer@8, inner@0x10.
	RakPeerSocket *s = new RakPeerSocket;
	s->socketType = SOCKET_TYPE_RAK;
	s->peer = peer;
	s->inner = inner;
	return s;
}
RakPeerSocket *CreateXboxSocket(RakPeer *peer, RakNetSocket2 *inner)
{
	// Target 0x928e40: new(0x40), tag=4, peer@8, inner@0x10, then
	// xboxConnections = new DataStructures::List<XboxConn> (16 bytes, zeroed).
	RakPeerSocket *s = new RakPeerSocket;
	s->socketType = SOCKET_TYPE_XBOX;
	s->peer = peer;
	s->inner = inner;
	s->xboxConnections = new DataStructures::List<RakPeerSocket::XboxConn>();
	return s;
}

SystemAddress RakPeerSocket::GetBoundAddress(void)
{
	int tag = (int) socketType;
	if (tag == 4 || tag == 1)
		return inner->GetBoundAddress();
	return SystemAddress();
}
bool RakPeerSocket::IsEncryptedSocket(void)
{
	// Target 0x928518: tag 4 -> inner->IsEncryptedSocket(); else false.
	if ((int) socketType == 4)
		return inner->IsEncryptedSocket();
	return false;
}

int RakPeerSocket::Send(RNS2_SendParameters *sendParameters, const char *file, unsigned int line)
{
	int tag = (int) socketType;
	if (tag == 4)
	{
		// Target 0x927958: loopback bypasses the XboxConn lookup/encryption.
		if (sendParameters->systemAddress.IsLoopback())
			return inner->Send(sendParameters, file, line);
		if ((int) socketType == 4)
		{
			for (unsigned int i = 0; i < xboxConnections->Size(); i++)
			{
				if (*(*xboxConnections)[i].address == sendParameters->systemAddress)
				{
					if ((*xboxConnections)[i].encryption.flag)
					{
						std::vector<char> cipher;
						{
							std::vector<char> plain(sendParameters->data, sendParameters->data + sendParameters->length);
							cipher = EncryptData(GetEncryptionHandle(sendParameters->systemAddress), plain);
							if (cipher.size())
							{
								sendParameters->data = cipher.data();
								sendParameters->length = (int) cipher.size();
							}
							else
							{
#if defined(ANDROID)
								void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
								KleiLoggerLog(logger, 0, 1, "[RakNetSocket2]Failed to encrypt outgoing data; disconnecting");
#endif
							}
						}
						if (cipher.empty())
							return -1;
						return inner->Send(sendParameters, file, line);
					}
					break;
				}
			}
		}
		return inner->Send(sendParameters, file, line);
	}
	if (tag == 1)
	{
		// Target 0x927928: inner->Send(...) (vtable slot 2).
		return inner->Send(sendParameters, file, line);
	}
#if defined(ANDROID)
	// Target: any tag other than 4/1 sends through EOS EpicManager::Send.
	SystemAddress targetAddress = sendParameters->systemAddress;
	EOS_ProductUserIdDetails *userId = 0;
	unsigned char channel = 0;
	bool interrupted = false;
	if (eosNetConnections->Size())
	{
		for (unsigned int i = 0; i < eosNetConnections->Size(); i++)
		{
			if (*(*eosNetConnections)[i].address == targetAddress)
			{
				interrupted = ((*eosNetConnections)[i].flag0x10 == 0);
				channel = (*eosNetConnections)[i].channel0x11;
				userId = (*eosNetConnections)[i].userId;
				break;
			}
		}
	}
	(void) peer->GetGameIndex();
	if (EOS_ProductUserId_IsValid(userId) && !interrupted)
	{
		EOS_EResult result = EpicManagerSend(userId, channel,
			sendParameters->data, (unsigned int) sendParameters->length,
			EOS_EPacketReliability::EOS_PR_ReliableOrdered);
		if (result != EOS_EResult::EOS_Success)
		{
			void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
			KleiLoggerLog(logger, 2, 1, "[Mobile]EOS_P2P_SendPacket() Error: %s",
				EOS_EResult_ToString(result));
			return -1;
		}
		return 0;
	}
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	if (interrupted)
	{
		KleiLoggerLog(logger, 0, 1,
			"[Mobile]Warning: trying to send on an interrupted EOSNetConnection; skipping");
		KleiLoggerLog(logger, 0, 1,
			"RakPeerSocket::Send failed to have correct socket/connection.");
	}
	else
	{
		KleiLoggerLog(logger, 0, 1,
			"[Mobile]Warning: trying to send on a non-active EOSNetConnection; skipping");
	}
	return -1;
#else
	return -1;
#endif
}

bool RakPeerSocket::IsEncryptionEnabled(SystemAddress systemAddress)
{
	if ((int) socketType != 4)
		return false;
	for (unsigned int i = 0; i < xboxConnections->Size(); i++)
	{
		if (*(*xboxConnections)[i].address == systemAddress)
			return (*xboxConnections)[i].encryption.flag != 0;
	}
	return false;
}

bool RakPeerSocket::InitEncryptionHandle(SystemAddress systemAddress)
{
	if ((int) socketType != 4)
		return false;
	for (unsigned int i = 0; i < xboxConnections->Size(); i++)
	{
		if (*(*xboxConnections)[i].address == systemAddress)
		{
			const char *key = (*xboxConnections)[i].name.c_str();
			(*xboxConnections)[i].encryption = InitEncryption(key);
#if defined(ANDROID)
			std::string encoded = base64_encode(key, (unsigned int) strlen(key) - 1);
			void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
			const char *addrString = systemAddress.ToString(true, 124);
			KleiLoggerLog(logger, 0, 1, "[RakNetSocket2]InitEncryptionHandle for %s with key %s: %s", addrString, encoded.c_str(), (*xboxConnections)[i].encryption.flag ? "256" : "invalid");
#endif
			return (*xboxConnections)[i].encryption.flag != 0;
		}
	}
#if defined(ANDROID)
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	const char *addrString = systemAddress.ToString(true, 124);
	KleiLoggerLog(logger, 0, 1, "[InitEncryptionHandle] Error: could not find key for address %s", addrString);
#endif
	return false;
}
bool RakPeerSocket::InitEncryptionHandle(SystemAddress systemAddress, const char *key)
{
	if ((int) socketType != 4)
		return false;
	for (unsigned int i = 0; i < xboxConnections->Size(); i++)
	{
		if (*(*xboxConnections)[i].address == systemAddress)
		{
			(*xboxConnections)[i].encryption = InitEncryption(key);
#if defined(ANDROID)
			std::string encoded = base64_encode(key, (unsigned int) strlen(key) - 1);
			void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
			const char *addrString = systemAddress.ToString(true, 124);
			KleiLoggerLog(logger, 0, 1, "[RakNetSocket2]InitEncryptionHandle for %s with key %s: %s", addrString, encoded.c_str(), (*xboxConnections)[i].encryption.flag ? "256" : "invalid");
#endif
			return (*xboxConnections)[i].encryption.flag != 0;
		}
	}
#if defined(ANDROID)
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	const char *addrString = systemAddress.ToString(true, 124);
	KleiLoggerLog(logger, 0, 1, "[InitEncryptionHandle] Error: could not find key for address %s", addrString);
#endif
	return false;
}
void RakPeerSocket::DeinitEncryptionHandle(SystemAddress systemAddress)
{
	if ((int) socketType != 4)
		return;
	for (unsigned int i = 0; i < xboxConnections->Size(); i++)
	{
		if (*(*xboxConnections)[i].address == systemAddress)
			DeinitEncryption(&(*xboxConnections)[i].encryption);
	}
}
tEncryptionHandle RakPeerSocket::GetEncryptionHandle(SystemAddress systemAddress)
{
	if ((int) socketType != 4 || xboxConnections->Size() == 0)
		return tEncryptionHandle();
	for (unsigned int i = 0; i < xboxConnections->Size(); i++)
	{
		if (*(*xboxConnections)[i].address == systemAddress)
			return (*xboxConnections)[i].encryption;
	}
	return tEncryptionHandle();
}

SystemAddress *AddEOSNetConn(RakPeerSocket *s, unsigned char channel, EOS_ProductUserIdDetails *userId)
{
	DataStructures::List<RakPeerSocket::EOSNetConn> *list = s->eosNetConnections;
	unsigned short candidate = (unsigned short) list->Size();
	if (candidate != 0)
	{
		for (;;)
		{
			bool used = false;
			for (int i = (int) list->Size() - 1; i >= 0; i--)
			{
				if ((unsigned short) (*list)[(unsigned int) i].address->GetPort() == candidate)
				{
					used = true;
					break;
				}
			}
			if (!used)
				break;
			candidate--;
			if (candidate == 0)
				break;
		}
	}
	SystemAddress *address = new SystemAddress("1.2.3.4", candidate);
	RakPeerSocket::EOSNetConn conn;
	conn.address = address;
	conn.userId = userId;
	conn.flag0x10 = 0;
	conn.channel0x11 = channel;
	list->Push(conn, __FILE__, __LINE__);
#if defined(ANDROID)
	int gameIndex = s->peer->GetGameIndex();
	std::string id = EpicManagerConvertProductUserId(userId);
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1,
		"[Mobile]AddEOSNetConn GameInstance=%d => Added:%d // %s // %s // %d",
		gameIndex, (int) channel, id.c_str(), address->ToString(true, '|'), (int) channel);
#endif
	return address;
}
void AddEOSNetConn(RakPeerSocket *s, unsigned char channel, EOS_ProductUserIdDetails *userId, SystemAddress systemAddress)
{
	DataStructures::List<RakPeerSocket::EOSNetConn> *list = s->eosNetConnections;
	SystemAddress *address = new SystemAddress(systemAddress);
	RakPeerSocket::EOSNetConn conn;
	conn.address = address;
	conn.userId = userId;
	conn.flag0x10 = 0;
	conn.channel0x11 = channel;
	list->Push(conn, __FILE__, __LINE__);
#if defined(ANDROID)
	int gameIndex = s->peer->GetGameIndex();
	std::string id = EpicManagerConvertProductUserId(userId);
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1,
		"[Mobile]AddEOSNetConn GameInstance=%d => Added:%d // %s // %s // %d",
		gameIndex, (int) channel, id.c_str(), address->ToString(true, '|'), (int) channel);
#endif
}
EOS_ProductUserIdDetails *GetEOSNetConn(RakPeerSocket *s, SystemAddress systemAddress, unsigned char *channelOut, bool *connectedOut)
{
	for (unsigned int i = 0; i < s->eosNetConnections->Size(); i++)
	{
		if (*(*s->eosNetConnections)[i].address == systemAddress)
		{
			*channelOut = (*s->eosNetConnections)[i].channel0x11;
			*connectedOut = (*s->eosNetConnections)[i].flag0x10;
#if defined(ANDROID)
			__asm__ volatile("" ::: "memory");
#endif
			return (*s->eosNetConnections)[i].userId;
		}
	}
	return 0;
}
SystemAddress GetAddressFromEOSNetConn(RakPeerSocket *s, EOS_ProductUserIdDetails *userId, unsigned char channel)
{
	for (unsigned int i = 0; i < s->eosNetConnections->Size(); i++)
	{
		RakPeerSocket::EOSNetConn &conn = (*s->eosNetConnections)[i];
		if (conn.userId == userId && conn.channel0x11 == channel)
			return *conn.address;
	}
	return UNASSIGNED_SYSTEM_ADDRESS;
}
bool IsEOSNetConnConnected(RakPeerSocket *s, EOS_ProductUserIdDetails *userId)
{
	for (size_t i = 0; i < s->eosNetConnections->Size(); i++)
	{
		if ((*s->eosNetConnections)[i].userId == userId)
			return (*s->eosNetConnections)[i].flag0x10 != 0;
	}
	return false;
}
void RemoveEOSNetConn(RakPeerSocket *s, EOS_ProductUserIdDetails *userId)
{
	unsigned int size = s->eosNetConnections->Size();
	if (size == 0)
		return;
	unsigned int index = 0;
	SystemAddress *address = 0;
	for (; index < size; index++)
	{
		if ((*s->eosNetConnections)[index].userId == userId)
		{
			address = (*s->eosNetConnections)[index].address;
			break;
		}
	}
	if (index == size)
		return;
#if defined(ANDROID)
	int gameIndex = s->peer->GetGameIndex();
	std::string id = EpicManagerConvertProductUserId(userId);
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1, "[Mobile]RemoveEOSNetConn() %d => %s", gameIndex, id.c_str());
#endif
	s->eosNetConnections->RemoveAtIndex(index);
	if (address)
		delete address;
}
void SetEOSNetConnConnectionState(RakPeerSocket *s, EOS_ProductUserIdDetails *userId, bool connected)
{
	DataStructures::List<RakPeerSocket::EOSNetConn> *list = s->eosNetConnections;
	for (size_t i = 0; i < list->Size(); i++)
	{
		if ((*list)[i].userId == userId)
		{
			(*list)[i].flag0x10 = connected;
			list = s->eosNetConnections;
		}
	}
}

#if defined(ANDROID)
__attribute__((visibility("hidden"))) void EosOnIncomingConnectionRequest(const EOS_P2P_OnIncomingConnectionRequestInfo *info)
{
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1, "[Mobile]EOS_P2P_OnIncomingConnectionRequestInfo");
	EOS_EResult result = EpicManagerAcceptConnectionInfo(info);
	if (result != EOS_EResult::EOS_Success)
	{
		KleiLoggerLog(logger, 0, 1, "[Mobile]Error while accepting connection: %s",
			EOS_EResult_ToString(result));
	}
	else
	{
		KleiLoggerLog(logger, 0, 1, "[Mobile]Connection Accepted.");
	}
}
__attribute__((visibility("hidden"))) void EosOnPeerConnectionEstablished(const EOS_P2P_OnPeerConnectionEstablishedInfo *info)
{
	std::string remote = EpicManagerConvertProductUserId(info->RemoteUserId);
	std::string local = EpicManagerConvertProductUserId(info->LocalUserId);
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1,
		"[Mobile]EOS_P2P_OnPeerConnectionEstablished Remote:%s Local:%s ConnectionType: %s",
		remote.c_str(), local.c_str(),
		info->ConnectionType == EOS_EConnectionEstablishedType::EOS_CET_NewConnection ? "NEW" : "RECONNECTION");
	RakPeerSocket *s = (RakPeerSocket *) info->ClientData;
	DataStructures::List<RakPeerSocket::EOSNetConn> *list = s->eosNetConnections;
	unsigned int size = list->Size();
	for (unsigned int i = 0; i < size; i++)
	{
		if ((*list)[i].userId == info->RemoteUserId)
		{
			(*list)[i].flag0x10 = 1;
			list = s->eosNetConnections;
		}
	}
}
__attribute__((visibility("hidden"))) void EosOnPeerConnectionInterrupted(const EOS_P2P_OnPeerConnectionInterruptedInfo *info)
{
	std::string id = EpicManagerConvertProductUserId(info->RemoteUserId);
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1,
		"[Mobile][%s] EOS_P2P_OnPeerConnectionInterrupted:%s",
		info->SocketId->SocketName, id.c_str());
}
__attribute__((visibility("hidden"))) void EosOnRemoteConnectionClosed(const EOS_P2P_OnRemoteConnectionClosedInfo *info)
{
	std::string id = EpicManagerConvertProductUserId(info->RemoteUserId);
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1,
		"[Mobile][%s] EOS_P2P_OnRemoteConnectionClosed:%s",
		info->SocketId->SocketName, id.c_str());
	RemoveEOSNetConn((RakPeerSocket *) info->ClientData, info->RemoteUserId);
}
RakPeerSocket *CreateEOSSocket(RakPeer *peer, unsigned char gameIndex, SystemAddress systemAddress, unsigned int socketIndex, SocketType socketType)
{
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1, "[Mobile]CreateEOSSocket[%d]:%s",
		(int) gameIndex, systemAddress.ToString(true, '|'));
	RakPeerSocket *s = new RakPeerSocket;
	s->socketType = socketType;
	s->peer = peer;
	s->eosSocketIndex = socketIndex;
	s->eosNetConnections = new DataStructures::List<RakPeerSocket::EOSNetConn>();
	s->eosNotifyRequest = EpicManagerAddNotifyPeerConnectionRequest(0, EosOnIncomingConnectionRequest);
	s->eosNotifyEstablished = EpicManagerAddNotifyPeerConnectionEstablished(s, EosOnPeerConnectionEstablished);
	s->eosNotifyInterrupted = EpicManagerAddNotifyPeerConnectionInterrupted(s, EosOnPeerConnectionInterrupted);
	s->eosNotifyClosed = EpicManagerAddNotifyPeerConnectionClosed(s, EosOnRemoteConnectionClosed);
	return s;
}
void DestroyEOSSocket(RakPeerSocket *s)
{
	void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
	KleiLoggerLog(logger, 0, 1, "[Mobile]DestroyEOSSocket");
	EpicManagerRemoveNotifyPeerConnectionRequest(s->eosNotifyRequest);
	EpicManagerRemoveNotifyPeerConnectionEstablished(s->eosNotifyEstablished);
	EpicManagerRemoveNotifyPeerConnectionInterrupted(s->eosNotifyInterrupted);
	EpicManagerRemoveNotifyPeerConnectionClosed(s->eosNotifyClosed);
	s->eosNotifyRequest = 0;
	s->eosNotifyEstablished = 0;
	s->eosNotifyInterrupted = 0;
	s->eosNotifyClosed = 0;
}
#else
RakPeerSocket *CreateEOSSocket(RakPeer *peer, unsigned char gameIndex, SystemAddress systemAddress, unsigned int socketIndex, SocketType socketType)
{
	(void) peer; (void) gameIndex; (void) systemAddress; (void) socketIndex; (void) socketType;
	return 0;
}
void DestroyEOSSocket(RakPeerSocket *s)
{
	(void) s;
}
#endif

bool EnableEncryption(RakPeerSocket *s, RakPeer *peer, SystemAddress systemAddress)
{
	// Target 0x936898: only for tag 4 when the inner socket reports encrypted;
	// otherwise returns true; on a failed InitEncryptionHandle returns false.
	(void) peer;
	if ((int) s->socketType == 4)
	{
		if (s->inner->IsEncryptedSocket())
		{
			if (s->InitEncryptionHandle(systemAddress) == false)
			{
#if defined(ANDROID)
				void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
				const char *addrString = systemAddress.ToString(true, 124);
				KleiLoggerLog(logger, 0, 1, "[RakPeer] Failed to init encryption handle for addr %s; connection will fail.", addrString);
#endif
				return false;
			}
		}
	}
	return true;
}

} // namespace RakNet
