/*
 *  Copyright (c) 2014, Oculus VR, Inc.
 *  All rights reserved.
 *
 *  This source code is licensed under the BSD-style license found in the
 *  LICENSE file in the root directory of this source tree. An additional grant 
 *  of patent rights can be found in the PATENTS file in the same directory.
 *
 */

#include "NativeFeatureIncludes.h"
#if _RAKNET_SUPPORT_ReplicaManager3==1

#include "ReplicaManager3.h"
#include "GetTime.h"
#include "MessageIdentifiers.h"
#include "RakPeerInterface.h"
#include "NetworkIDManager.h"

#if defined(ANDROID)
extern void *cLoggerSingleton __asm__("_ZN4Util10cSingletonI7cLoggerE9mInstanceE") __attribute__((weak));
extern "C" void KleiLoggerLog(void *, int, int, const char *, ...) __asm__("_ZN21cLoggerImplementation3LogENS_9eLogLevelEN7LogType4TypeEPKcz") __attribute__((weak));
#endif

using namespace RakNet;

// DEFINE_MULTILIST_PTR_TO_MEMBER_COMPARISONS(LastSerializationResult,Replica3*,replica);

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool PRO::operator==( const PRO& right ) const
{
	return priority == right.priority && reliability == right.reliability && orderingChannel == right.orderingChannel && sendReceipt == right.sendReceipt;
}

bool PRO::operator!=( const PRO& right ) const
{
	return priority != right.priority || reliability != right.reliability || orderingChannel != right.orderingChannel || sendReceipt != right.sendReceipt;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

int Connection_RM3::Replica3LSRComp( Replica3 * const &replica3, LastSerializationResult * const &data )
{
	/*
	if (replica3->GetNetworkID() < data->replica->GetNetworkID())
		return -1;
	if (replica3->GetNetworkID() > data->replica->GetNetworkID())
		return 1;
		*/

	// 7/28/2013 - If GetNetworkID chagned during runtime, the list would be out of order and lookup would always fail or go out of bounds
	// I remember before that I could not directly compare 
	if (replica3->referenceIndex < data->replica->referenceIndex)
		return -1;
	if (replica3->referenceIndex > data->replica->referenceIndex)
		return 1;
	return 0;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

LastSerializationResult::LastSerializationResult()
{
	replica=0;
	lastSerializationResultBS=0;
	whenLastSerialized = 0;
}
LastSerializationResult::~LastSerializationResult()
{
	if (lastSerializationResultBS)
		RakNet::OP_DELETE(lastSerializationResultBS,_FILE_AND_LINE_);
}
LastSerializationResultBS::~LastSerializationResultBS()
{
}
void LastSerializationResult::AllocBS(void)
{
	if (lastSerializationResultBS==0)
	{
		lastSerializationResultBS=RakNet::OP_NEW<LastSerializationResultBS>(_FILE_AND_LINE_);
	}
}
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

ReplicaManager3::ReplicaManager3()
{
	defaultSendParameters.orderingChannel=0;
	defaultSendParameters.priority=HIGH_PRIORITY;
	defaultSendParameters.reliability=RELIABLE_ORDERED;
	defaultSendParameters.sendReceipt=0;
	// Same initial state as the shipped ctor 0x1003f6acc: byte +0x28 = 0,
	// qwords +0x30..+0x50 = 0, bytes +0x58/+0x59 = 0, byte +0x5a = 0xFF.
	// Set before the 0x60 timer pair so the source order matches the observed stores.
	auxFlag0x28=0;
	auxQword0x30=0;
	auxQword0x38=0;
	auxQword0x40=0;
	auxQword0x48=0;
	auxQword0x50=0;
	auxByte0x58=0;
	auxByte0x59=0;
	auxByte0x5a=0xFF;
	autoSerializeInterval=30;
	lastAutoSerializeOccurance=0;
	autoCreateConnections=true;
	autoDestroyConnections=true;
	currentlyDeallocatingReplica=0;

	for (unsigned int i=0; i < 255; i++)
		worldsArray[i]=0;

	AddWorld(0);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

ReplicaManager3::~ReplicaManager3()
{
	if (autoDestroyConnections)
	{
		for (unsigned int i=0; i < worldsList.Size(); i++)
		{
			RakAssert(worldsList[i]->connectionList.Size()==0);
		}
	}
	Clear(true);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::SetAutoManageConnections(bool autoCreate, bool autoDestroy)
{
	autoCreateConnections=autoCreate;
	autoDestroyConnections=autoDestroy;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool ReplicaManager3::GetAutoCreateConnections(void) const
{
	return autoCreateConnections;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool ReplicaManager3::GetAutoDestroyConnections(void) const
{
	return autoDestroyConnections;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::AutoCreateConnectionList(
	DataStructures::List<RakNetGUID> &participantListIn,
	DataStructures::List<Connection_RM3*> &participantListOut,
	WorldId worldId)
{
	for (unsigned int index=0; index < participantListIn.Size(); index++)
	{
		if (GetConnectionByGUID(participantListIn[index], worldId)==0)
		{
			Connection_RM3 *connection = AllocConnection(rakPeerInterface->GetSystemAddressFromGuid(participantListIn[index]), participantListIn[index]);
			if (connection)
			{
				PushConnection(connection);
				participantListOut.Push(connection, _FILE_AND_LINE_);
			}
		}
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool ReplicaManager3::PushConnection(RakNet::Connection_RM3 *newConnection, WorldId worldId)
{
	if (newConnection==0)
		return false;
	if (GetConnectionByGUID(newConnection->GetRakNetGUID(), worldId))
		return false;
	// Was this intended?
	RakAssert(newConnection->GetRakNetGUID()!=rakPeerInterface->GetMyGUID());
	
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	unsigned int index = world->connectionList.GetIndexOf(newConnection);
	if (index==(unsigned int)-1)
	{
		world->connectionList.Push(newConnection,_FILE_AND_LINE_);

		// Send message to validate the connection
		newConnection->SendValidation(rakPeerInterface, worldId);

		Connection_RM3::ConstructionMode constructionMode = newConnection->QueryConstructionMode();
		if (constructionMode==Connection_RM3::QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==Connection_RM3::QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION)
		{
			unsigned int pushIdx;
			for (pushIdx=0; pushIdx < world->userReplicaList.Size(); pushIdx++)
				newConnection->OnLocalReference(world->userReplicaList[pushIdx], this);
		}
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::DeallocReplicaNoBroadcastDestruction(RakNet::Connection_RM3 *connection, RakNet::Replica3 *replica3)
{
	currentlyDeallocatingReplica=replica3;
	replica3->DeallocReplica(connection);
	currentlyDeallocatingReplica=0;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RakNet::Connection_RM3 * ReplicaManager3::PopConnection(unsigned int index, WorldId worldId)
{
	DataStructures::List<Replica3*> replicaList;
	DataStructures::List<NetworkID> destructionList;
	DataStructures::List<Replica3*> broadcastList;
	RakNet::Connection_RM3 *connection;
	unsigned int index2;
	RM3ActionOnPopConnection action;

	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	connection=world->connectionList[index];

	// Clear out downloadGroup
	connection->ClearDownloadGroup(rakPeerInterface);

	RakNetGUID guid = connection->GetRakNetGUID();
	// This might be wrong, I am relying on the variable creatingSystemGuid which is transmitted
	// automatically from the first system to reference the object. However, if an object changes
	// owners then it is not going to be returned here, and therefore QueryActionOnPopConnection()
	// will not be called for the new owner.
	GetReplicasCreatedByGuid(guid, replicaList);

	for (index2=0; index2 < replicaList.Size(); index2++)
	{
		action = replicaList[index2]->QueryActionOnPopConnection(connection);
		replicaList[index2]->OnPoppedConnection(connection);
		if (action==RM3AOPC_DELETE_REPLICA)
		{
			if (replicaList[index2]->GetNetworkIDManager())
				destructionList.Push( replicaList[index2]->GetNetworkID(), _FILE_AND_LINE_  );
		}
		else if (action==RM3AOPC_DELETE_REPLICA_AND_BROADCAST_DESTRUCTION)
		{
			if (replicaList[index2]->GetNetworkIDManager())
				destructionList.Push( replicaList[index2]->GetNetworkID(), _FILE_AND_LINE_  );

			broadcastList.Push( replicaList[index2], _FILE_AND_LINE_  );
		}
		else if (action==RM3AOPC_DO_NOTHING)
		{
			for (unsigned int index3 = 0; index3 < connection->queryToSerializeReplicaList.Size(); index3++)
			{
				LastSerializationResult *lsr = connection->queryToSerializeReplicaList[index3];
				lsr->whenLastSerialized=0;
				if (lsr->lastSerializationResultBS)
				{
					for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
						lsr->lastSerializationResultBS->bitStream[z].Reset();
				}
			}
		}
	}

	BroadcastDestructionList(broadcastList, connection->GetRakNetGUID());
	for (index2=0; index2 < destructionList.Size(); index2++)
	{
		// Do lookup in case DeallocReplica destroyed one of of the later Replica3 instances in the list
		Replica3* replicaToDestroy = world->networkIDManager->GET_OBJECT_FROM_ID<Replica3*>(destructionList[index2]);
		if (replicaToDestroy)
		{
			replicaToDestroy->PreDestruction(connection);
			replicaToDestroy->DeallocReplica(connection);
		}
	}

	world->connectionList.RemoveAtIndex(index);
	return connection;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RakNet::Connection_RM3 * ReplicaManager3::PopConnection(RakNetGUID guid, WorldId worldId)
{
	unsigned int index;

	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	for (index=0; index < world->connectionList.Size(); index++)
	{
		if (world->connectionList[index]->GetRakNetGUID()==guid)
		{
			return PopConnection(index, worldId);
		}
	}
	return 0;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::Reference(RakNet::Replica3 *replica3, WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	unsigned int index = ReferenceInternal(replica3, worldId);

	if (index!=(unsigned int)-1)
	{
		unsigned int pushIdx;
		for (pushIdx=0; pushIdx < world->connectionList.Size(); pushIdx++)
		{
			Connection_RM3::ConstructionMode constructionMode = world->connectionList[pushIdx]->QueryConstructionMode();
			if (constructionMode==Connection_RM3::QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==Connection_RM3::QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION)
			{
				world->connectionList[pushIdx]->OnLocalReference(replica3, this);
			}
		}
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

unsigned int ReplicaManager3::ReferenceInternal(RakNet::Replica3 *replica3, WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	unsigned int index;
	index = world->userReplicaList.GetIndexOf(replica3);
	if (index==(unsigned int)-1)
	{
		RakAssert(world->networkIDManager);
		replica3->SetNetworkIDManager(world->networkIDManager);
		// If it crashes on rakPeerInterface==0 then you didn't call RakPeerInterface::AttachPlugin()
		if (replica3->creatingSystemGUID==UNASSIGNED_RAKNET_GUID && rakPeerInterface != 0)
		{
			replica3->creatingSystemGUID=rakPeerInterface->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS);
		}
		replica3->replicaManager=this;
		if (replica3->referenceIndex==(uint32_t)-1)
		{
			replica3->referenceIndex=nextReferenceIndex++;
		}
		world->userReplicaList.Push(replica3,_FILE_AND_LINE_);
		return world->userReplicaList.Size()-1;
	}
	return (unsigned int) -1;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::Dereference(RakNet::Replica3 *replica3, WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	unsigned int index, index2;
	for (index=0; index < world->userReplicaList.Size(); index++)
	{
		if (world->userReplicaList[index]==replica3)
		{
			world->userReplicaList.RemoveAtIndex(index);
			break;
		}
	}

	// Remove from all connections
	for (index2=0; index2 < world->connectionList.Size(); index2++)
	{
		world->connectionList[index2]->OnDereference(replica3, this);
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::DereferenceList(DataStructures::List<Replica3*> &replicaListIn, WorldId worldId)
{
	unsigned int index;
	for (index=0; index < replicaListIn.Size(); index++)
		Dereference(replicaListIn[index], worldId);
}


// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::GetReplicasCreatedByMe(DataStructures::List<Replica3*> &replicaListOut, WorldId worldId)
{
	//RakNetGUID myGuid = rakPeerInterface->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS);
	GetReplicasCreatedByGuid(rakPeerInterface->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS), replicaListOut, worldId);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::GetReferencedReplicaList(DataStructures::List<Replica3*> &replicaListOut, WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	replicaListOut=world->userReplicaList;
}
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::GetReplicasCreatedByGuid(RakNetGUID guid, DataStructures::List<Replica3*> &replicaListOut, WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	replicaListOut.Clear(false,_FILE_AND_LINE_);
	unsigned int index;
	for (index=0; index < world->userReplicaList.Size(); index++)
	{
		if (world->userReplicaList[index]->creatingSystemGUID==guid)
			replicaListOut.Push(world->userReplicaList[index],_FILE_AND_LINE_);
	}
}


// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

unsigned ReplicaManager3::GetReplicaCount(WorldId worldId) const
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	return world->userReplicaList.Size();
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Replica3 *ReplicaManager3::GetReplicaAtIndex(unsigned index, WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	return world->userReplicaList[index];
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

unsigned int ReplicaManager3::GetConnectionCount(WorldId worldId) const
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	return world->connectionList.Size();
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Connection_RM3* ReplicaManager3::GetConnectionAtIndex(unsigned index, WorldId worldId) const
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	return world->connectionList[index];
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Connection_RM3* ReplicaManager3::GetConnectionBySystemAddress(const SystemAddress &sa, WorldId worldId) const
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	unsigned int index;
	for (index=0; index < world->connectionList.Size(); index++)
	{
		if (world->connectionList[index]->GetSystemAddress()==sa)
		{
			return world->connectionList[index];
		}
	}
	return 0;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Connection_RM3* ReplicaManager3::GetConnectionByGUID(RakNetGUID guid, WorldId worldId) const
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	unsigned int index;
	for (index=0; index < world->connectionList.Size(); index++)
	{
		if (world->connectionList[index]->GetRakNetGUID()==guid)
		{
			return world->connectionList[index];
		}
	}
	return 0;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::SetDefaultOrderingChannel(char def)
{
	defaultSendParameters.orderingChannel=def;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::SetDefaultPacketPriority(PacketPriority def)
{
	defaultSendParameters.priority=def;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::SetDefaultPacketReliability(PacketReliability def)
{
	defaultSendParameters.reliability=def;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::SetAutoSerializeInterval(RakNet::Time intervalMS)
{
	autoSerializeInterval=intervalMS;
}

void ReplicaManager3::SetBucketCount(unsigned short bucketCount)
{
	// Target 0x9596e0 is a bare `ret`; the shipped build compiles it out.
	(void) bucketCount;
}
void ReplicaManager3::SetFrameDeserializeInterval(RakNet::Time intervalMS)
{
	uint64_t adaptive = auxQword0x38;
	if (adaptive > intervalMS)
		adaptive = intervalMS;
	uint8_t old58 = auxByte0x58;
	uint8_t old59 = auxByte0x59;
	uint8_t flag = auxFlag0x28;
	uint8_t intervalNonZero = (intervalMS != 0) ? 1 : 0;
	auxQword0x30 = intervalMS;
	auxQword0x38 = adaptive;
	auxFlag0x28 = flag & intervalNonZero;
	uint8_t new58 = (intervalNonZero && adaptive == 0) ? old58 : 0;
	auxByte0x59 = old59 > new58 ? new58 : old59;
	auxByte0x58 = new58;
}
void ReplicaManager3::SetNetworkTickStartTime(RakNet::Time time)
{
	// Target 0x953c40: str x1,[x0,#0x48]
	auxQword0x48 = time;
}
bool ReplicaManager3::ShouldContinueProcessingPackets(unsigned char param0x5a)
{
	// Target 0x956014, transcribed branch-for-branch.
	if (auxQword0x30 == 0)
		return true;
	uint8_t prev = auxByte0x5a;
	auxByte0x5a = param0x5a;
	if (prev < param0x5a)
		return true;
	uint64_t networkTickStart = auxQword0x48;
	uint64_t previousTickStart = auxQword0x50;
	if (networkTickStart == previousTickStart)
	{
		if (auxQword0x38 != 0)
		{
			auxByte0x59 = 0;
			auxFlag0x28 = 1;
			return false;
		}
		if (auxByte0x59 >= auxByte0x58)
		{
			auxByte0x59 = 0;
			auxFlag0x28 = 1;
			return false;
		}
		auxByte0x59++;
		return true;
	}

	auxByte0x59 = 0;
	RakNet::Time now = RakNet::GetTime();
	uint64_t adaptive = auxQword0x38;
	uint64_t elapsed = (uint64_t) (now - auxQword0x40);
	if (elapsed < adaptive)
	{
		auxFlag0x28 = 1;
		return false;
	}
	if (auxFlag0x28 != 0)
	{
		uint64_t threshold = auxByte0x58;
		if (adaptive != 0)
		{
			if (elapsed < threshold)
				adaptive = adaptive - 1;
			else
				adaptive = adaptive >> 1;
			auxQword0x38 = adaptive;
		}
		else if (threshold != 0xff)
		{
			auxByte0x58 = (uint8_t) (threshold + 1);
		}
		auxFlag0x28 = 0;
	}
	else
	{
		auxQword0x38 = auxQword0x30;
		auxByte0x58 = 0;
	}
	auxQword0x40 = (uint64_t) now;
	auxQword0x50 = networkTickStart;
	return true;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::GetConnectionsThatHaveReplicaConstructed(Replica3 *replica, DataStructures::List<Connection_RM3*> &connectionsThatHaveConstructedThisReplica, WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	connectionsThatHaveConstructedThisReplica.Clear(false,_FILE_AND_LINE_);
	unsigned int index;
	for (index=0; index < world->connectionList.Size(); index++)
	{
		if (world->connectionList[index]->HasReplicaConstructed(replica))
			connectionsThatHaveConstructedThisReplica.Push(world->connectionList[index],_FILE_AND_LINE_);
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool ReplicaManager3::GetAllConnectionDownloadsCompleted(WorldId worldId) const
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	unsigned int index;
	for (index=0; index < world->connectionList.Size(); index++)
	{
		if (world->connectionList[index]->GetDownloadWasCompleted()==false)
			return false;
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::Clear(bool deleteWorlds)
{
	for (unsigned int i=0; i < worldsList.Size(); i++)
	{
		worldsList[i]->Clear(this);
		if (deleteWorlds)
		{
			worldsArray[worldsList[i]->worldId]=0;
			delete worldsList[i];
		}
	} 
	if (deleteWorlds)
		worldsList.Clear(false, _FILE_AND_LINE_);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

ReplicaManager3::RM3World::RM3World()
{
	networkIDManager=0;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::RM3World::Clear(ReplicaManager3 *replicaManager3)
{
	if (replicaManager3->GetAutoDestroyConnections())
	{
		for (unsigned int i=0; i < connectionList.Size(); i++)
			replicaManager3->DeallocConnection(connectionList[i]);
	}
	else
	{
		// Clear out downloadGroup even if not auto destroying the connection, since the packets need to go back to RakPeer
		for (unsigned int i=0; i < connectionList.Size(); i++)
			connectionList[i]->ClearDownloadGroup(replicaManager3->GetRakPeerInterface());
	}
	
	for (unsigned int i=0; i < userReplicaList.Size(); i++)
	{
		userReplicaList[i]->replicaManager=0;
		userReplicaList[i]->SetNetworkIDManager(0);
	}
	connectionList.Clear(true,_FILE_AND_LINE_);
	userReplicaList.Clear(true,_FILE_AND_LINE_);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

PRO ReplicaManager3::GetDefaultSendParameters(void) const
{
	return defaultSendParameters;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::AddWorld(WorldId worldId)
{
	RakAssert(worldsArray[worldId]==0 && "World already in use");

	RM3World *newWorld = RakNet::OP_NEW<RM3World>(_FILE_AND_LINE_);
	newWorld->worldId=worldId;
	worldsArray[worldId]=newWorld;
	worldsList.Push(newWorld,_FILE_AND_LINE_);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::RemoveWorld(WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	for (unsigned int i=0; i < worldsList.Size(); i++)
	{
		if (worldsList[i]==worldsArray[worldId])
		{
			RakNet::OP_DELETE(worldsList[i],_FILE_AND_LINE_);
			worldsList.RemoveAtIndexFast(i);
			break;
		}
	}
	worldsArray[worldId]=0;

}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

NetworkIDManager *ReplicaManager3::GetNetworkIDManager(WorldId worldId) const
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	return world->networkIDManager;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::SetNetworkIDManager(NetworkIDManager *_networkIDManager, WorldId worldId)
{
	RakAssert(worldsArray[worldId]!=0 && "World not in use");
	RM3World *world = worldsArray[worldId];

	world->networkIDManager=_networkIDManager;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

PluginReceiveResult ReplicaManager3::OnReceive(Packet *packet)
{
	// Target 0x954108: Klei frame protocol. WorldId is always 0 and there is
	// no world-id byte on the wire; packet ids 0x87/0x88/0x8b are the frame
	// construct-serialize / serialize / destruction messages.
	if (packet->length == 0)
		return RR_CONTINUE_PROCESSING;

	RakNet::Time timestamp = 0;
	unsigned char packetIdentifier = packet->data[0];
	unsigned char packetDataOffset = 1;
	if (packetIdentifier == ID_TIMESTAMP)
	{
		if (packet->length < (int) (sizeof(unsigned char) + sizeof(RakNet::Time) + sizeof(unsigned char)))
			return RR_STOP_PROCESSING_AND_DEALLOCATE;
		packetIdentifier = packet->data[sizeof(unsigned char) + sizeof(RakNet::Time)];
		uint64_t temp;
		RakNet::BitStream tsBs(packet->data + sizeof(MessageID), sizeof(RakNet::Time), false);
		if (BitStream::IsNetworkOrderInternal())
		{
			tsBs.ReadBits((unsigned char *) &timestamp, 64, true);
		}
		else
		{
			if (tsBs.ReadBits((unsigned char *) &temp, 64, true))
				BitStream::ReverseBytes((unsigned char *) &temp, (unsigned char *) &timestamp, 8);
		}
		packetDataOffset = (unsigned char) (sizeof(unsigned char) * 2 + sizeof(RakNet::Time));
	}

	if (worldsArray[0] == 0)
		return RR_CONTINUE_PROCESSING;

	switch (packetIdentifier)
	{
	case ID_REPLICA_MANAGER_SCOPE_CHANGE:
		{
			Connection_RM3 *connection = GetConnectionByGUID(packet->guid, 0);
			if (connection && connection->isValidated == false)
			{
				connection->isValidated = true;
				connection->SendValidation(rakPeerInterface, 0);
			}
			return RR_CONTINUE_PROCESSING;
		}
	case ID_REPLICA_MANAGER_DOWNLOAD_STARTED:
		if (packet->wasGeneratedLocally == false)
			OnDownloadStarted(packet, packet->data, packet->length, packet->guid, packetDataOffset, 0);
		return RR_CONTINUE_PROCESSING;
	case ID_REPLICA_MANAGER_DOWNLOAD_COMPLETE:
		if (packet->wasGeneratedLocally == false)
			OnDownloadComplete(packet, packet->data, packet->length, packet->guid, packetDataOffset, 0);
		return RR_CONTINUE_PROCESSING;
	case 0x87:
		return OnFramePacket(packet, packet->data, packet->length, packet->guid, packetDataOffset, 0, timestamp, true);
	case 0x88:
		return OnFramePacket(packet, packet->data, packet->length, packet->guid, packetDataOffset, 0, timestamp, false);
	case 0x8b:
		return OnDestruction(packet, packet->data, packet->length, packet->guid, packetDataOffset, 0);
	default:
		return RR_CONTINUE_PROCESSING;
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::AutoConstructByQuery(ReplicaManager3 *replicaManager3, WorldId worldId, RakNet::Time curTime)
{
	ValidateLists(replicaManager3);

	ConstructionMode constructionMode = QueryConstructionMode();

	unsigned int index;
	RM3ConstructionState constructionState;
	LastSerializationResult *lsr;
	index=0;

	constructedReplicasCulled.Clear(false,_FILE_AND_LINE_);
	destroyedReplicasCulled.Clear(false,_FILE_AND_LINE_);

	if (constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION)
	{
		while (index < queryToConstructReplicaList.Size())
		{
			lsr=queryToConstructReplicaList[index];
			constructionState=lsr->replica->QueryConstruction(this, replicaManager3);
			if (constructionState==RM3CS_ALREADY_EXISTS_REMOTELY || constructionState==RM3CS_ALREADY_EXISTS_REMOTELY_DO_NOT_CONSTRUCT)
			{
				OnReplicaAlreadyExists(index, replicaManager3);
				if (constructionState==RM3CS_ALREADY_EXISTS_REMOTELY)
					constructedReplicasCulled.Push(lsr->replica,_FILE_AND_LINE_);

				/*
				if (constructionState==RM3CS_ALREADY_EXISTS_REMOTELY)
				{
					// Serialize construction data to this connection
					RakNet::BitStream bsOut;
					bsOut.Write((MessageID)ID_REPLICA_MANAGER_3_SERIALIZE_CONSTRUCTION_EXISTING);
					bsOut.Write(replicaManager3->GetWorldID());
					NetworkID networkId;
					networkId=lsr->replica->GetNetworkID();
					bsOut.Write(networkId);
					BitSize_t bitsWritten = bsOut.GetNumberOfBitsUsed();
					lsr->replica->SerializeConstructionExisting(&bsOut, this);
					if (bsOut.GetNumberOfBitsUsed()!=bitsWritten)
						replicaManager3->SendUnified(&bsOut,HIGH_PRIORITY,RELIABLE_ORDERED,0,GetSystemAddress(), false);
				}

				// Serialize first serialization to this connection.
				// This is done here, as it isn't done in PushConstruction
				SerializeParameters sp;
				RakNet::BitStream emptyBs;
				for (index=0; index < (unsigned int) RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; index++)
				{
					sp.lastSentBitstream[index]=&emptyBs;
					sp.pro[index]=replicaManager3->GetDefaultSendParameters();
				}
				sp.bitsWrittenSoFar=0;
				sp.destinationConnection=this;
				sp.messageTimestamp=0;
				sp.whenLastSerialized=0;

				RakNet::Replica3 *replica = lsr->replica;

				RM3SerializationResult res = replica->Serialize(&sp);
				if (res!=RM3SR_NEVER_SERIALIZE_FOR_THIS_CONNECTION &&
					res!=RM3SR_DO_NOT_SERIALIZE &&
					res!=RM3SR_SERIALIZED_UNIQUELY)
				{
					bool allIndices[RM3_NUM_OUTPUT_BITSTREAM_CHANNELS];
					for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
					{
						sp.bitsWrittenSoFar+=sp.outputBitstream[z].GetNumberOfBitsUsed();
						allIndices[z]=true;
					}
					if (SendSerialize(replica, allIndices, sp.outputBitstream, sp.messageTimestamp, sp.pro, replicaManager3->GetRakPeerInterface(), replicaManager3->GetWorldID())==SSICR_SENT_DATA)
						lsr->replica->whenLastSerialized=RakNet::GetTimeMS();
				}
				*/
			}
			else if (constructionState==RM3CS_SEND_CONSTRUCTION)
			{
				OnConstructToThisConnection(index, replicaManager3);
				RakAssert(lsr->replica);
				constructedReplicasCulled.Push(lsr->replica,_FILE_AND_LINE_);
			}
			else if (constructionState==RM3CS_NEVER_CONSTRUCT)
			{
				OnNeverConstruct(index, replicaManager3);
			}
			else//  if (constructionState==RM3CS_NO_ACTION)
			{
				// Do nothing
				index++;
			}
		}

		if (constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION)
		{
			RM3DestructionState destructionState;
			index=0;
			while (index < queryToDestructReplicaList.Size())
			{
				lsr=queryToDestructReplicaList[index];
				destructionState=lsr->replica->QueryDestruction(this, replicaManager3);
				if (destructionState==RM3DS_SEND_DESTRUCTION)
				{
					OnSendDestructionFromQuery(index, replicaManager3);
					destroyedReplicasCulled.Push(lsr->replica,_FILE_AND_LINE_);
				}
				else if (destructionState==RM3DS_DO_NOT_QUERY_DESTRUCTION)
				{
					OnDoNotQueryDestruction(index, replicaManager3);
				}
				else//  if (destructionState==RM3CS_NO_ACTION)
				{
					// Do nothing
					index++;
				}
			}
		}
	}
	else if (constructionMode==QUERY_CONNECTION_FOR_REPLICA_LIST)
	{
		QueryReplicaList(constructedReplicasCulled,destroyedReplicasCulled);

		unsigned int idx1, idx2;

		// Create new
		for (idx2=0; idx2 < constructedReplicasCulled.Size(); idx2++)
			OnConstructToThisConnection(constructedReplicasCulled[idx2], replicaManager3);

		bool exists;
		for (idx2=0; idx2 < destroyedReplicasCulled.Size(); idx2++)
		{
			exists=false;
			bool objectExists;
			idx1=constructedReplicaList.GetIndexFromKey(destroyedReplicasCulled[idx2], &objectExists);
			if (objectExists)
			{
				constructedReplicaList.RemoveAtIndex(idx1);

				unsigned int j;
				for (j=0; j < queryToSerializeReplicaList.Size(); j++)
				{
					if (queryToSerializeReplicaList[j]->replica==destroyedReplicasCulled[idx2] )
					{
						queryToSerializeReplicaList.RemoveAtIndex(j);
						break;
					}
				}
			}
		}
	}

	SendConstruction(constructedReplicasCulled,destroyedReplicasCulled,replicaManager3->defaultSendParameters,replicaManager3->rakPeerInterface,worldId,replicaManager3,curTime);
}
void ReplicaManager3::Update(void)
{
	unsigned int index,index2,index3;

	WorldId worldId;
	RM3World *world;
	RakNet::Time time = RakNet::GetTime();

	for (index3=0; index3 < worldsList.Size(); index3++)
	{
		world = worldsList[index3];
		worldId = world->worldId;

		for (index=0; index < world->connectionList.Size(); index++)
		{
			if (world->connectionList[index]->isValidated==false)
				continue;
			world->connectionList[index]->AutoConstructByQuery(this, worldId, time);
		}
	}

	if (time - lastAutoSerializeOccurance >= autoSerializeInterval)
	{
		for (index3=0; index3 < worldsList.Size(); index3++)
		{
			world = worldsList[index3];
			worldId = world->worldId;

			for (index=0; index < world->userReplicaList.Size(); index++)
			{
				world->userReplicaList[index]->forceSendUntilNextUpdate=false;
				// Klei fork: OnUserReplicaPreSerializeTick was removed from the
				// Replica3 vtable; OnUserReplicaPostSerializeTick is called later.
			}

			unsigned int index;
			SerializeParameters sp;
			sp.curTime=time;
			Connection_RM3 *connection;
			SendSerializeIfChangedResult ssicr;
			LastSerializationResult *lsr;

			sp.messageTimestamp=0;
			for (int i=0; i < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; i++)
				sp.pro[i]=defaultSendParameters;
			index2=0;
			for (index=0; index < world->connectionList.Size(); index++)
			{
				connection = world->connectionList[index];
				sp.bitsWrittenSoFar=0;
				index2=0;
				sp.destinationConnection=connection;

				DataStructures::List<Replica3*> replicasToSerialize;
				replicasToSerialize.Clear(true, _FILE_AND_LINE_);
				if (connection->QuerySerializationList(replicasToSerialize))
				{
					// Update replica->lsr so we can lookup in the next block
					// lsr is per connection / per replica
					while (index2 < connection->queryToSerializeReplicaList.Size())
					{
						connection->queryToSerializeReplicaList[index2]->replica->lsr=connection->queryToSerializeReplicaList[index2];
						index2++;
					}


					// User is manually specifying list of replicas to serialize
					index2=0;
					while (index2 < replicasToSerialize.Size())
					{
						lsr=replicasToSerialize[index2]->lsr;
						RakAssert(lsr->replica==replicasToSerialize[index2]);

						sp.whenLastSerialized=lsr->whenLastSerialized;
						ssicr=connection->SendSerializeIfChanged(lsr, &sp, GetRakPeerInterface(), worldId, this, time);
						if (ssicr==SSICR_SENT_DATA)
							lsr->whenLastSerialized=time;
						index2++;
					}
				}
				else
				{
					while (index2 < connection->queryToSerializeReplicaList.Size())
					{
						lsr=connection->queryToSerializeReplicaList[index2];

						sp.destinationConnection=connection;
						sp.whenLastSerialized=lsr->whenLastSerialized;
						ssicr=connection->SendSerializeIfChanged(lsr, &sp, GetRakPeerInterface(), worldId, this, time);
						if (ssicr==SSICR_SENT_DATA)
						{
							lsr->whenLastSerialized=time;
							index2++;
						}
						else if (ssicr==SSICR_NEVER_SERIALIZE)
						{
							// Removed from the middle of the list
						}
						else
							index2++;
					}
				}
			}
		}

		lastAutoSerializeOccurance=time;
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::OnClosedConnection(const SystemAddress &systemAddress, RakNetGUID rakNetGUID, PI2_LostConnectionReason lostConnectionReason )
{
	(void) lostConnectionReason;
	(void) systemAddress;
	if (autoDestroyConnections)
	{
		Connection_RM3 *connection = PopConnection(rakNetGUID);
		if (connection)
			DeallocConnection(connection);
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::OnNewConnection(const SystemAddress &systemAddress, RakNetGUID rakNetGUID, bool isIncoming)
{
	(void) isIncoming;
	if (autoCreateConnections)
	{
		Connection_RM3 *connection = AllocConnection(systemAddress, rakNetGUID);
		if (connection)
			PushConnection(connection);
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::OnRakPeerShutdown(void)
{
	if (autoDestroyConnections)
	{
		RM3World *world;
		unsigned int index3;
		for (index3=0; index3 < worldsList.Size(); index3++)
		{
			world = worldsList[index3];

			while (world->connectionList.Size())
			{
				Connection_RM3 *connection = PopConnection(world->connectionList.Size()-1, world->worldId);
				if (connection)
					DeallocConnection(connection);
			}
		}
	}


	Clear(false);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::OnDetach(void)
{
	OnRakPeerShutdown();
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

PluginReceiveResult ReplicaManager3::OnFramePacket(Packet *packet, unsigned char *packetData, int packetDataLength, RakNetGUID senderGuid, unsigned char packetDataOffset, WorldId worldId, RakNet::Time timestamp, bool hasConstruction)
{
	// Target 0x9547f4: Klei frame receive loop.
	RM3World *world = worldsArray[worldId];
	if (world->connectionList.Size() == 0)
		return RR_CONTINUE_PROCESSING;
	Connection_RM3 *connection = GetConnectionByGUID(senderGuid, worldId);
	if (connection == 0)
		return RR_CONTINUE_PROCESSING;
#if defined(__ANDROID__)
	if (auxQword0x30 != 0)
	{
		uint8_t prev = auxByte0x5a;
		auxByte0x5a = 1;
		if (prev != 0)
		{
			uint64_t networkTickStart = auxQword0x48;
			uint64_t previousTickStart = auxQword0x50;
			bool allowed;
			if (networkTickStart == previousTickStart)
			{
				if (auxQword0x38 != 0)
					allowed = false;
				else if (auxByte0x59 >= auxByte0x58)
					allowed = false;
				else
				{
					auxByte0x59++;
					allowed = true;
				}
			}
			else
			{
				auxByte0x59 = 0;
				RakNet::Time now = RakNet::GetTime();
				uint64_t adaptive = auxQword0x38;
				uint64_t elapsed = (uint64_t) (now - auxQword0x40);
				if (elapsed >= adaptive)
				{
					if (auxFlag0x28 != 0)
					{
						uint64_t threshold = auxByte0x58;
						if (adaptive != 0)
						{
							if (elapsed < threshold)
								adaptive = adaptive - 1;
							else
								adaptive = adaptive >> 1;
							auxQword0x38 = adaptive;
						}
						else if (threshold != 0xff)
							auxByte0x58 = (uint8_t) (threshold + 1);
						auxFlag0x28 = 0;
					}
					else
					{
						auxQword0x38 = auxQword0x30;
						auxByte0x58 = 0;
					}
					auxQword0x40 = (uint64_t) now;
					auxQword0x50 = networkTickStart;
					allowed = true;
				}
				else
					allowed = false;
			}
			if (!allowed)
			{
				auxByte0x59 = 0;
				auxFlag0x28 = 1;
				rakPeerInterface->PushBackPacket(packet, true);
				return (PluginReceiveResult) 3;
			}
		}
	}
#endif

	BitStream bsIn(packetData, packetDataLength, false);
	bsIn.IgnoreBytes(packetDataOffset);
	if (hasConstruction)
		OnConstruction(bsIn, connection, world);
	while (bsIn.GetNumberOfUnreadBits() > 7)
		OnSerialize(bsIn, connection, world, timestamp);
	return RR_CONTINUE_PROCESSING;
}

PluginReceiveResult ReplicaManager3::OnDestruction(Packet *packet, unsigned char *packetData, int packetDataLength, RakNetGUID senderGuid, unsigned char packetDataOffset, WorldId worldId)
{
	// Target 0x9543ac, transcribed branch-for-branch.
	RM3World *world = worldsArray[worldId];
	Connection_RM3 *connection = GetConnectionByGUID(senderGuid, worldId);
	if (connection == 0)
		return RR_CONTINUE_PROCESSING;

#if defined(__ANDROID__)
	if (auxQword0x30 != 0)
	{
		auxByte0x5a = 0;
		uint64_t networkTickStart = auxQword0x48;
		uint64_t previousTickStart = auxQword0x50;
		bool allowed;
		if (networkTickStart == previousTickStart)
		{
			if (auxQword0x38 != 0)
				allowed = false;
			else if (auxByte0x59 >= auxByte0x58)
				allowed = false;
			else
			{
				auxByte0x59++;
				allowed = true;
			}
		}
		else
		{
			auxByte0x59 = 0;
			RakNet::Time now = RakNet::GetTime();
			uint64_t adaptive = auxQword0x38;
			uint64_t elapsed = (uint64_t) (now - auxQword0x40);
			if (elapsed >= adaptive)
			{
				if (auxFlag0x28 != 0)
				{
					uint64_t threshold = auxByte0x58;
					if (adaptive != 0)
					{
						if (elapsed < threshold)
							adaptive = adaptive - 1;
						else
							adaptive = adaptive >> 1;
						auxQword0x38 = adaptive;
					}
					else if (threshold != 0xff)
						auxByte0x58 = (uint8_t) (threshold + 1);
					auxFlag0x28 = 0;
				}
				else
				{
					auxQword0x38 = auxQword0x30;
					auxByte0x58 = 0;
				}
				auxQword0x40 = (uint64_t) now;
				auxQword0x50 = networkTickStart;
				allowed = true;
			}
			else
				allowed = false;
		}
		if (!allowed)
		{
				auxByte0x59 = 0;
			auxFlag0x28 = 1;
			rakPeerInterface->PushBackPacket(packet, true);
			return (PluginReceiveResult) 3;
		}
	}
#endif

	RakNet::BitStream bsIn(packetData, packetDataLength, false);
	bsIn.IgnoreBytes(packetDataOffset);
	while (bsIn.GetNumberOfUnreadBits() > 7)
	{
		NetworkID networkId = 0;
		if (bsIn.ReadBits((unsigned char *) &networkId, 18, true) && BitStream::IsNetworkOrderInternal())
			BitStream::ReverseBytesInPlace((unsigned char *) &networkId, 8);
		Replica3 *replica = world->networkIDManager->GET_OBJECT_FROM_ID<Replica3*>(networkId);
		if (replica == 0)
		{
			bsIn.IgnoreBytes(8);
			continue;
		}
		if (BitStream::IsNetworkOrderInternal())
		{
			bsIn.ReadBits((unsigned char *) &replica->deletingSystemGUID.g, 64, true);
		}
		else
		{
			uint64_t temp;
			if (bsIn.ReadBits((unsigned char *) &temp, 64, true))
				BitStream::ReverseBytes((unsigned char *) &temp, (unsigned char *) &replica->deletingSystemGUID.g, 8);
		}

		replica->PreDestruction(connection);
		if (replica->QueryRelayDestruction(connection))
		{
			DataStructures::List<Replica3*> replicaList;
			replicaList.Push(replica, _FILE_AND_LINE_);
			BroadcastDestructionList(replicaList, senderGuid, 0);
		}

		// Target clean-up always uses worldsArray[0] (worldId only selected
		// the connection lookup above).
		RM3World *cleanupWorld = worldsArray[0];
		for (unsigned int i = 0; i < cleanupWorld->userReplicaList.Size(); i++)
		{
			if (cleanupWorld->userReplicaList[i] == replica)
			{
				cleanupWorld->userReplicaList.RemoveAtIndex(i);
				break;
			}
		}
		for (unsigned int i = 0; i < cleanupWorld->connectionList.Size(); i++)
			cleanupWorld->connectionList[i]->OnDereference(replica, this);
		DeallocReplicaNoBroadcastDestruction(connection, replica);
	}
	return RR_CONTINUE_PROCESSING;
}

PluginReceiveResult ReplicaManager3::OnConstruction(RakNet::BitStream &inBitstream, Connection_RM3 *connection, RM3World *world)
{
	// Target 0x956208: Klei frame-record construction parser.
	RakNetGUID creatingSystemGuid;
	uint32_t constructionObjectListSize = 0;
	uint32_t destructionObjectListSize = 0;
	if (inBitstream.ReadBit())
		inBitstream.ReadBitsFromIntegerRange<uint32_t>(constructionObjectListSize, (uint32_t) 0, (uint32_t) 0x3ff, 32 - BitStream::NumberOfLeadingZeroes((uint32_t) 0x3ff), true);
	if (inBitstream.ReadBit())
		inBitstream.ReadBitsFromIntegerRange<uint32_t>(destructionObjectListSize, (uint32_t) 0, (uint32_t) 0x3ff, 32 - BitStream::NumberOfLeadingZeroes((uint32_t) 0x3ff), true);

	BitStream bs2;
	DataStructures::List<bool> actuallyCreateObjectList;
	DataStructures::List<Replica3*> constructionTickStack;

	for (uint32_t index = 0; index < constructionObjectListSize; index++)
	{
		NetworkID networkId = 0;
		if (inBitstream.ReadBits((unsigned char *) &networkId, 18, true) && BitStream::IsNetworkOrderInternal())
			BitStream::ReverseBytesInPlace((unsigned char *) &networkId, 8);
		Replica3 *existingReplica = world->networkIDManager->GET_OBJECT_FROM_ID<Replica3*>(networkId);
		bool actuallyCreateObject = inBitstream.ReadBit();
		actuallyCreateObjectList.Push(actuallyCreateObject, _FILE_AND_LINE_);

		uint32_t payloadBits = 0;
		inBitstream.ReadBitsFromIntegerRange<uint32_t>(payloadBits, (uint32_t) 0, (uint32_t) 0x3ff, 32 - BitStream::NumberOfLeadingZeroes((uint32_t) 0x3ff), true);

		if (actuallyCreateObject)
		{
			if (existingReplica)
			{
				existingReplica->replicaManager = this;
				connection->OnDownloadExisting(existingReplica, this);
				inBitstream.IgnoreBits(payloadBits);
				constructionTickStack.Push(0, _FILE_AND_LINE_);
				continue;
			}

			inBitstream.Read(bs2, payloadBits);
			if (BitStream::IsNetworkOrderInternal())
			{
				bs2.ReadBits((unsigned char *) &creatingSystemGuid.g, 64, true);
			}
			else
			{
				uint64_t temp;
				if (bs2.ReadBits((unsigned char *) &temp, 64, true))
					BitStream::ReverseBytes((unsigned char *) &temp, (unsigned char *) &creatingSystemGuid.g, 8);
			}

			Replica3 *replica = connection->AllocReplica(&bs2, this);
			if (replica == 0)
			{
				bs2.Reset();
				constructionTickStack.Push(0, _FILE_AND_LINE_);
				continue;
			}

			replica->SetNetworkIDManager(world->networkIDManager);
			replica->SetNetworkID(networkId);
			replica->replicaManager = this;
			replica->creatingSystemGUID = creatingSystemGuid;

			if (!replica->QueryRemoteConstruction(connection) ||
				!replica->DeserializeConstruction(&bs2, connection))
			{
				DeallocReplicaNoBroadcastDestruction(connection, replica);
				bs2.Reset();
				constructionTickStack.Push(0, _FILE_AND_LINE_);
				continue;
			}

			bs2.Reset();
			constructionTickStack.Push(replica, _FILE_AND_LINE_);
			ReferenceInternal(replica, world->worldId);
		}
		else
		{
			if (existingReplica)
			{
				inBitstream.Read(bs2, payloadBits);
				existingReplica->DeserializeConstructionExisting(&bs2, connection);
				bs2.Reset();
				constructionTickStack.Push(existingReplica, _FILE_AND_LINE_);
			}
			else
			{
				inBitstream.IgnoreBits(payloadBits);
				constructionTickStack.Push(0, _FILE_AND_LINE_);
			}
		}
	}

	for (uint32_t index = 0; index < constructionObjectListSize; index++)
	{
		if (constructionTickStack[index] != 0 && actuallyCreateObjectList[index])
		{
			connection->OnDownloadFromThisSystem(constructionTickStack[index], this);
			for (unsigned int index2 = 0; index2 < world->connectionList.Size(); index2++)
			{
				if (world->connectionList[index2] != connection)
					world->connectionList[index2]->OnDownloadFromOtherSystem(constructionTickStack[index], this);
			}
		}
	}

	for (uint32_t index = 0; index < destructionObjectListSize; index++)
	{
		NetworkID networkId = 0;
		if (inBitstream.ReadBits((unsigned char *) &networkId, 18, true) && BitStream::IsNetworkOrderInternal())
			BitStream::ReverseBytesInPlace((unsigned char *) &networkId, 8);
		Replica3 *replica = world->networkIDManager->GET_OBJECT_FROM_ID<Replica3*>(networkId);
		if (replica == 0)
		{
			inBitstream.IgnoreBytes(8);
			continue;
		}
		if (BitStream::IsNetworkOrderInternal())
		{
			inBitstream.ReadBits((unsigned char *) &replica->deletingSystemGUID.g, 64, true);
		}
		else
		{
			uint64_t temp;
			if (inBitstream.ReadBits((unsigned char *) &temp, 64, true))
				BitStream::ReverseBytes((unsigned char *) &temp, (unsigned char *) &replica->deletingSystemGUID.g, 8);
		}
		replica->PreDestruction(connection);
		if (replica->QueryRelayDestruction(connection))
		{
			DataStructures::List<Replica3*> replicaList;
			replicaList.Push(replica, _FILE_AND_LINE_);
			BroadcastDestructionList(replicaList, connection->GetRakNetGUID(), 0);
		}
		Dereference(replica);
		DeallocReplicaNoBroadcastDestruction(connection, replica);
	}

	return RR_CONTINUE_PROCESSING;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

PluginReceiveResult ReplicaManager3::OnSerialize(Packet *packet, unsigned char *packetData, int packetDataLength, RakNetGUID senderGuid, RakNet::Time timestamp, unsigned char packetDataOffset, WorldId worldId)
{
	Connection_RM3 *connection = GetConnectionByGUID(senderGuid, worldId);
	if (connection==0)
		return RR_CONTINUE_PROCESSING;

	RM3World *world = worldsArray[worldId];
	RakAssert(world->networkIDManager);
	RakNet::BitStream bsIn(packetData,packetDataLength,false);
	bsIn.IgnoreBytes(packetDataOffset);

	struct DeserializeParameters ds;
	ds.timeStamp=timestamp;
	ds.sourceConnection=connection;

	Replica3 *replica;
	NetworkID networkId;
	BitSize_t bitsUsed;
	bsIn.Read(networkId);
	//printf("OnSerialize: %i\n",networkId.guid.g); // Removeme
	replica = world->networkIDManager->GET_OBJECT_FROM_ID<Replica3*>(networkId);
	if (replica)
	{
		for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
		{
			bsIn.Read(ds.bitstreamWrittenTo[z]);
			if (ds.bitstreamWrittenTo[z])
			{
				bsIn.ReadCompressed(bitsUsed);
				bsIn.AlignReadToByteBoundary();
				bsIn.Read(ds.serializationBitstream[z], bitsUsed);
			}
		}
		replica->Deserialize(&ds);
	}
	return RR_CONTINUE_PROCESSING;
}
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

PluginReceiveResult ReplicaManager3::OnDownloadStarted(Packet *packet, unsigned char *packetData, int packetDataLength, RakNetGUID senderGuid, unsigned char packetDataOffset, WorldId worldId)
{
	Connection_RM3 *connection = GetConnectionByGUID(senderGuid, worldId);
	if (connection==0)
		return RR_CONTINUE_PROCESSING;
	// Klei fork: QueryGroupDownloadMessages always returns false in the target
	// (0x9596e4), and the group download queue fields no longer exist.
	RakNet::BitStream bsIn(packetData,packetDataLength,false);
	bsIn.IgnoreBytes(packetDataOffset);
	connection->DeserializeOnDownloadStarted(&bsIn);
	return RR_CONTINUE_PROCESSING;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

PluginReceiveResult ReplicaManager3::OnDownloadComplete(Packet *packet, unsigned char *packetData, int packetDataLength, RakNetGUID senderGuid, unsigned char packetDataOffset, WorldId worldId)
{
	Connection_RM3 *connection = GetConnectionByGUID(senderGuid, worldId);
	if (connection==0)
		return RR_CONTINUE_PROCESSING;

	RakNet::BitStream bsIn(packetData,packetDataLength,false);
	bsIn.IgnoreBytes(packetDataOffset);
	connection->gotDownloadComplete=true;
	connection->DeserializeOnDownloadComplete(&bsIn);
	return RR_CONTINUE_PROCESSING;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Replica3* ReplicaManager3::GetReplicaByNetworkID(NetworkID networkId, WorldId worldId)
{
	RM3World *world = worldsArray[worldId];

	unsigned int i;
	for (i=0; i < world->userReplicaList.Size(); i++)
	{
		if (world->userReplicaList[i]->GetNetworkID()==networkId)
			return world->userReplicaList[i];
	}
	return 0;
}


// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------


void ReplicaManager3::BroadcastDestructionList(DataStructures::List<Replica3*> &replicaListSource, const RakNet::RakNetGUID &exclusionAddress, WorldId worldId)
{
	// Target 0x952bec: queue frame destruction records into each connection's
	// bitStream2 (message id 0x8b); CheckSendFrameComplete flushes them.
	RM3World *world = worldsArray[worldId];
	DataStructures::List<Replica3*> replicaList;
	for (unsigned int i = 0; i < replicaListSource.Size(); i++)
	{
		if (replicaListSource[i] == currentlyDeallocatingReplica)
			continue;
		replicaList.Push(replicaListSource[i], _FILE_AND_LINE_);
	}
	if (replicaList.Size() == 0)
		return;

	for (unsigned int i = 0; i < replicaList.Size(); i++)
	{
		if (replicaList[i]->deletingSystemGUID == UNASSIGNED_RAKNET_GUID)
			replicaList[i]->deletingSystemGUID = rakPeerInterface->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS);
	}

	for (unsigned int j = 0; j < world->connectionList.Size(); j++)
	{
		if (world->connectionList[j]->GetRakNetGUID() == exclusionAddress)
			continue;
		BitStream *connectionBitStream = &world->connectionList[j]->bitStream2;
		if (connectionBitStream->GetNumberOfBitsUsed() == 0)
			world->connectionList[j]->SerializeMessageHeader(*connectionBitStream, 0x8b, worldId);
		if (world->connectionList[j]->constructedReplicaList.Size() == 0)
			continue;
		for (unsigned int i = 0; i < replicaList.Size(); i++)
		{
			if (!world->connectionList[j]->HasReplicaConstructed(replicaList[i]))
				continue;
			NetworkID networkId = replicaList[i]->GetNetworkID();
			unsigned char temp[8];
			if (BitStream::IsNetworkOrderInternal())
			{
				BitStream::ReverseBytes((unsigned char *) &networkId, temp, 8);
				connectionBitStream->WriteBits(temp, 18, true);
			}
			else
			{
				connectionBitStream->WriteBits((const unsigned char *) &networkId, 18, true);
			}
			if (BitStream::IsNetworkOrderInternal())
			{
				connectionBitStream->WriteBits((const unsigned char *) &replicaList[i]->deletingSystemGUID.g, 64, true);
			}
			else
			{
				BitStream::ReverseBytes((unsigned char *) &replicaList[i]->deletingSystemGUID.g, temp, 8);
				connectionBitStream->WriteBits(temp, 64, true);
			}
		}
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void ReplicaManager3::BroadcastDestruction(Replica3 *replica, const RakNet::RakNetGUID &exclusionAddress)
{
	DataStructures::List<Replica3*> replicaList;
	replicaList.Push(replica, _FILE_AND_LINE_ );
	BroadcastDestructionList(replicaList,exclusionAddress);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------


// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Connection_RM3::Connection_RM3(const SystemAddress &_systemAddress, RakNetGUID _guid)
: systemAddress(_systemAddress), guid(_guid)
{
		isValidated=false;
		isFirstConstruction=true;
		gotDownloadComplete=false;
	}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Connection_RM3::~Connection_RM3()
{
	unsigned int i;
	for (i=0; i < constructedReplicaList.Size(); i++)
		RakNet::OP_DELETE(constructedReplicaList[i], _FILE_AND_LINE_);
	for (i=0; i < queryToConstructReplicaList.Size(); i++)
		RakNet::OP_DELETE(queryToConstructReplicaList[i], _FILE_AND_LINE_);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::GetConstructedReplicas(DataStructures::List<Replica3*> &objectsTheyDoHave)
{
	objectsTheyDoHave.Clear(true,_FILE_AND_LINE_);
	for (unsigned int idx=0; idx < constructedReplicaList.Size(); idx++)
	{
		objectsTheyDoHave.Push(constructedReplicaList[idx]->replica, _FILE_AND_LINE_ );
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool Connection_RM3::HasReplicaConstructed(RakNet::Replica3 *replica)
{
	bool objectExists;
	constructedReplicaList.GetIndexFromKey(replica, &objectExists);
	return objectExists;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void Connection_RM3::SendSerializeHeader(RakNet::Replica3 *replica, RakNet::Time timestamp, RakNet::BitStream *bs, WorldId worldId)
{
	// Target 0x957cb4: only writes the 18-bit NetworkID (timestamp/worldId ignored).
	(void) timestamp;
	(void) worldId;
	NetworkID networkId = replica->GetNetworkID();
	if (BitStream::IsNetworkOrderInternal())
	{
		unsigned char temp[8];
		BitStream::ReverseBytes((unsigned char *) &networkId, temp, 8);
		bs->WriteBits(temp, 18, true);
	}
	else
	{
		bs->WriteBits((unsigned char *) &networkId, 18, true);
	}
}
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// Klei RM3 message header. r765779 0x1003fb74a / Android 0x9590d8: writes the
// low byte of messageId as eight bits and ignores worldId and `this`.
void Connection_RM3::SerializeMessageHeader(RakNet::BitStream &bitStream, unsigned char messageId, unsigned char worldId) const
{
	(void) worldId;
	bitStream.WriteBits(&messageId, 8, true);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
bool Connection_RM3::QueryGroupDownloadMessages(void) const
{
	// Target 0x9596e4: unconditional false (Klei removed download grouping).
	return false;
}
Connection_RM3::ConstructionMode Connection_RM3::QueryConstructionMode(void) const
{
	// Target 0x9596ec: returns 1 = QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION.
	return QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION;
}
void Connection_RM3::ClearDownloadGroup(RakPeerInterface *rakPeerInterface)
{
	// Klei fork: the downloadGroup queue no longer exists (target has no field).
	(void) rakPeerInterface;
}
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
SendSerializeIfChangedResult Connection_RM3::SendSerialize(RakNet::Replica3 *replica, bool indicesToSend[RM3_NUM_OUTPUT_BITSTREAM_CHANNELS], RakNet::BitStream serializationData[RM3_NUM_OUTPUT_BITSTREAM_CHANNELS], RakNet::Time timestamp, PRO sendParameters[RM3_NUM_OUTPUT_BITSTREAM_CHANNELS], RakPeerInterface *rakPeer, unsigned char worldId, ReplicaManager3 *replicaManager, RakNet::Time curTime)
{
	// Target 0x957d40: writes one Klei frame record into connection->bitStream1
	// (message id 0x88 if the frame is empty).
	(void) timestamp;
	(void) sendParameters;
	(void) rakPeer;
	(void) replicaManager;
	BitSize_t bitsPerChannel[RM3_NUM_OUTPUT_BITSTREAM_CHANNELS];
	if (!indicesToSend[0])
	{
		bitsPerChannel[0] = 0;
		replica->OnSerializeTransmission(&bitStream1, this, bitsPerChannel, curTime);
		return SSICR_DID_NOT_SEND_DATA;
	}
	BitSize_t bitLength = serializationData[0].GetNumberOfBitsUsed();
	if (bitLength == 0)
	{
		bitsPerChannel[0] = 0;
		replica->OnSerializeTransmission(&bitStream1, this, bitsPerChannel, curTime);
		return SSICR_DID_NOT_SEND_DATA;
	}
	if (bitStream1.GetNumberOfBitsUsed() == 0)
		SerializeMessageHeader(bitStream1, 0x88, worldId);
	bitsPerChannel[0] = bitLength;

	NetworkID networkId = replica->GetNetworkID();
	if (BitStream::IsNetworkOrderInternal())
	{
		unsigned char temp[8];
		BitStream::ReverseBytes((unsigned char *) &networkId, temp, 8);
		bitStream1.WriteBits(temp, 18, true);
	}
	else
	{
		bitStream1.WriteBits((unsigned char *) &networkId, 18, true);
	}

	if ((bitLength >> 15) != 0)
	{
		bitStream1.Write1();
		bitStream1.WriteBitsFromIntegerRange<uint32_t>((uint32_t) bitLength, (uint32_t) 0, (uint32_t) 0x7fffffff, false);
	}
	else
	{
		bitStream1.Write0();
		bitStream1.WriteBitsFromIntegerRange<uint16_t>((uint16_t) bitLength, (uint16_t) 0, (uint16_t) 0x7fff, false);
	}
	bitStream1.Write(serializationData[0]);
	serializationData[0].ResetReadPointer();
	replica->OnSerializeTransmission(&bitStream1, this, bitsPerChannel, curTime);
	return SSICR_SENT_DATA;
}
SendSerializeIfChangedResult Connection_RM3::SendSerializeIfChanged(LastSerializationResult *lsr, SerializeParameters *sp, RakNet::RakPeerInterface *rakPeer, unsigned char worldId, ReplicaManager3 *replicaManager, RakNet::Time curTime)
{
	RakNet::Replica3 *replica = lsr->replica;

	if (replica->GetNetworkID()==UNASSIGNED_NETWORK_ID)
		return SSICR_DID_NOT_SEND_DATA;

	RM3QuerySerializationResult rm3qsr = replica->QuerySerialization(this);
	if (rm3qsr==RM3QSR_NEVER_CALL_SERIALIZE)
	{
		// Never again for this connection and replica pair
		OnNeverSerialize(lsr, replicaManager);
		return SSICR_NEVER_SERIALIZE;
	}

	if (rm3qsr==RM3QSR_DO_NOT_CALL_SERIALIZE)
		return SSICR_DID_NOT_SEND_DATA;

	if (replica->forceSendUntilNextUpdate)
	{
		for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
		{
			if (replica->lastSentSerialization.indicesToSend[z])
				sp->bitsWrittenSoFar+=replica->lastSentSerialization.bitStream[z].GetNumberOfBitsUsed();
		}
		return SendSerialize(replica, replica->lastSentSerialization.indicesToSend, replica->lastSentSerialization.bitStream, sp->messageTimestamp, sp->pro, rakPeer, worldId, replicaManager, curTime);
	}

	for (int i=0; i < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; i++)
	{
		sp->outputBitstream[i].Reset();
		if (lsr->lastSerializationResultBS)
			sp->lastSentBitstream[i]=&lsr->lastSerializationResultBS->bitStream[i];
		else
			sp->lastSentBitstream[i]=&replica->lastSentSerialization.bitStream[i];
	}

	RM3SerializationResult serializationResult = replica->Serialize(sp);

	if (serializationResult==RM3SR_NEVER_SERIALIZE_FOR_THIS_CONNECTION)
	{
		// Never again for this connection and replica pair
		OnNeverSerialize(lsr, replicaManager);
		return SSICR_NEVER_SERIALIZE;
	}

	if (serializationResult==RM3SR_DO_NOT_SERIALIZE)
	{
		// Don't serialize this tick only
		return SSICR_DID_NOT_SEND_DATA;
	}

	// This is necessary in case the user in the Serialize() function for some reason read the bitstream they also wrote
	// WIthout this code, the Write calls to another bitstream would not write the entire bitstream
	BitSize_t sum=0;
	for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
	{
		sp->outputBitstream[z].ResetReadPointer();
		sum+=sp->outputBitstream[z].GetNumberOfBitsUsed();
	}

	if (sum==0)
	{
		// Don't serialize this tick only
		return SSICR_DID_NOT_SEND_DATA;
	}

	if (serializationResult==RM3SR_SERIALIZED_ALWAYS)
	{
		bool allIndices[RM3_NUM_OUTPUT_BITSTREAM_CHANNELS];
		for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
		{
			sp->bitsWrittenSoFar+=sp->outputBitstream[z].GetNumberOfBitsUsed();
			allIndices[z]=true;

			lsr->AllocBS();
			lsr->lastSerializationResultBS->bitStream[z].Reset();
			lsr->lastSerializationResultBS->bitStream[z].Write(&sp->outputBitstream[z]);
			sp->outputBitstream[z].ResetReadPointer();
		}
		return SendSerialize(replica, allIndices, sp->outputBitstream, sp->messageTimestamp, sp->pro, rakPeer, worldId, replicaManager, curTime);
	}

	if (serializationResult==RM3SR_SERIALIZED_ALWAYS_IDENTICALLY)
	{
		for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
		{
			replica->lastSentSerialization.indicesToSend[z]=sp->outputBitstream[z].GetNumberOfBitsUsed()>0;
			sp->bitsWrittenSoFar+=sp->outputBitstream[z].GetNumberOfBitsUsed();
			replica->lastSentSerialization.bitStream[z].Reset();
			replica->lastSentSerialization.bitStream[z].Write(&sp->outputBitstream[z]);
			sp->outputBitstream[z].ResetReadPointer();
			replica->forceSendUntilNextUpdate=true;
		}
		return SendSerialize(replica, replica->lastSentSerialization.indicesToSend, sp->outputBitstream, sp->messageTimestamp, sp->pro, rakPeer, worldId, replicaManager, curTime);
	}

	bool indicesToSend[RM3_NUM_OUTPUT_BITSTREAM_CHANNELS];
	if (serializationResult==RM3SR_BROADCAST_IDENTICALLY || serializationResult==RM3SR_BROADCAST_IDENTICALLY_FORCE_SERIALIZATION)
	{
		for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
		{
			if (sp->outputBitstream[z].GetNumberOfBitsUsed() > 0 &&
				(serializationResult==RM3SR_BROADCAST_IDENTICALLY_FORCE_SERIALIZATION ||
				((sp->outputBitstream[z].GetNumberOfBitsUsed()!=replica->lastSentSerialization.bitStream[z].GetNumberOfBitsUsed() ||
				memcmp(sp->outputBitstream[z].GetData(), replica->lastSentSerialization.bitStream[z].GetData(), sp->outputBitstream[z].GetNumberOfBytesUsed())!=0))))
			{
				indicesToSend[z]=true;
				replica->lastSentSerialization.indicesToSend[z]=true;
				sp->bitsWrittenSoFar+=sp->outputBitstream[z].GetNumberOfBitsUsed();
				replica->lastSentSerialization.bitStream[z].Reset();
				replica->lastSentSerialization.bitStream[z].Write(&sp->outputBitstream[z]);
				sp->outputBitstream[z].ResetReadPointer();
				replica->forceSendUntilNextUpdate=true;
			}
			else
			{
				indicesToSend[z]=false;
				replica->lastSentSerialization.indicesToSend[z]=false;
			}
		}
	}
	else
	{
		lsr->AllocBS();

		// RM3SR_SERIALIZED_UNIQUELY
		for (int z=0; z < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; z++)
		{
			if (sp->outputBitstream[z].GetNumberOfBitsUsed() > 0 &&
				(sp->outputBitstream[z].GetNumberOfBitsUsed()!=lsr->lastSerializationResultBS->bitStream[z].GetNumberOfBitsUsed() ||
				memcmp(sp->outputBitstream[z].GetData(), lsr->lastSerializationResultBS->bitStream[z].GetData(), sp->outputBitstream[z].GetNumberOfBytesUsed())!=0)
				)
			{
				indicesToSend[z]=true;
				sp->bitsWrittenSoFar+=sp->outputBitstream[z].GetNumberOfBitsUsed();
				lsr->lastSerializationResultBS->bitStream[z].Reset();
				lsr->lastSerializationResultBS->bitStream[z].Write(&sp->outputBitstream[z]);
				sp->outputBitstream[z].ResetReadPointer();
			}
			else
			{
				indicesToSend[z]=false;
			}
		}
	}


	if (serializationResult==RM3SR_BROADCAST_IDENTICALLY || serializationResult==RM3SR_BROADCAST_IDENTICALLY_FORCE_SERIALIZATION)
		replica->forceSendUntilNextUpdate=true;

	// Send out the data
	return SendSerialize(replica, indicesToSend, sp->outputBitstream, sp->messageTimestamp, sp->pro, rakPeer, worldId, replicaManager, curTime);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void Connection_RM3::OnLocalReference(Replica3* replica3, ReplicaManager3 *replicaManager)
{
	ConstructionMode constructionMode = QueryConstructionMode();
	RakAssert(constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION);
	RakAssert(replica3);
	(void) replicaManager;
	(void) constructionMode;

#ifdef _DEBUG
	for (unsigned int i=0; i < queryToConstructReplicaList.Size(); i++)
	{
		if (queryToConstructReplicaList[i]->replica==replica3)
		{
			RakAssert("replica added twice to queryToConstructReplicaList" && 0);
		}
	}

	if (constructedReplicaList.HasData(replica3)==true)
	{
		RakAssert("replica added to queryToConstructReplicaList when already in constructedReplicaList" && 0);
	}
#endif

	LastSerializationResult* lsr=RakNet::OP_NEW<LastSerializationResult>(_FILE_AND_LINE_);
	lsr->replica=replica3;
	queryToConstructReplicaList.Push(lsr,_FILE_AND_LINE_);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnDereference(Replica3* replica3, ReplicaManager3 *replicaManager)
{
	ValidateLists(replicaManager);

	if (replica3->GetNetworkIDManager() == 0)
		return;

	LastSerializationResult* lsr=0;
	unsigned int idx;

	bool objectExists;
	idx=constructedReplicaList.GetIndexFromKey(replica3, &objectExists);
	if (objectExists)
	{
		lsr=constructedReplicaList[idx];
		constructedReplicaList.RemoveAtIndex(idx);
	}

	for (idx=0; idx < queryToConstructReplicaList.Size(); idx++)
	{
		if (queryToConstructReplicaList[idx]->replica==replica3)
		{
			lsr=queryToConstructReplicaList[idx];
			queryToConstructReplicaList.RemoveAtIndex(idx);
			break;
		}
	}

	for (idx=0; idx < queryToSerializeReplicaList.Size(); idx++)
	{
		if (queryToSerializeReplicaList[idx]->replica==replica3)
		{
			lsr=queryToSerializeReplicaList[idx];
			queryToSerializeReplicaList.RemoveAtIndex(idx);
			break;
		}
	}

	for (idx=0; idx < queryToDestructReplicaList.Size(); idx++)
	{
		if (queryToDestructReplicaList[idx]->replica==replica3)
		{
			lsr=queryToDestructReplicaList[idx];
			queryToDestructReplicaList.RemoveAtIndex(idx);
			break;
		}
	}

	ValidateLists(replicaManager);

	if (lsr)
		RakNet::OP_DELETE(lsr,_FILE_AND_LINE_);

	ValidateLists(replicaManager);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnDownloadFromThisSystem(Replica3* replica3, ReplicaManager3 *replicaManager)
{
	RakAssert(replica3);

	ValidateLists(replicaManager);
	LastSerializationResult* lsr=RakNet::OP_NEW<LastSerializationResult>(_FILE_AND_LINE_);
	lsr->replica=replica3;

	ConstructionMode constructionMode = QueryConstructionMode();
	if (constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION)
	{
		unsigned int j;
		for (j=0; j < queryToConstructReplicaList.Size(); j++)
		{
			if (queryToConstructReplicaList[j]->replica==replica3 )
			{
				queryToConstructReplicaList.RemoveAtIndex(j);
				break;
			}
		}

		queryToDestructReplicaList.Push(lsr,_FILE_AND_LINE_);
	}

	if (constructedReplicaList.Insert(lsr->replica, lsr, true, _FILE_AND_LINE_) != (unsigned) -1)
	{
		//assert(queryToSerializeReplicaList.GetIndexOf(replica3)==(unsigned int)-1);
		queryToSerializeReplicaList.Push(lsr,_FILE_AND_LINE_);
	}

	ValidateLists(replicaManager);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnDownloadFromOtherSystem(Replica3* replica3, ReplicaManager3 *replicaManager)
{
	ConstructionMode constructionMode = QueryConstructionMode();
	if (constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION)
	{
		unsigned int j;
		for (j=0; j < queryToConstructReplicaList.Size(); j++)
		{
			if (queryToConstructReplicaList[j]->replica==replica3 )
			{
				return;
			}
		}

		OnLocalReference(replica3, replicaManager);
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnNeverConstruct(unsigned int queryToConstructIdx, ReplicaManager3 *replicaManager)
{
	ConstructionMode constructionMode = QueryConstructionMode();
	RakAssert(constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION);
	(void) constructionMode;

	ValidateLists(replicaManager);
	LastSerializationResult* lsr = queryToConstructReplicaList[queryToConstructIdx];
	queryToConstructReplicaList.RemoveAtIndex(queryToConstructIdx);
	RakNet::OP_DELETE(lsr,_FILE_AND_LINE_);
	ValidateLists(replicaManager);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnConstructToThisConnection(unsigned int queryToConstructIdx, ReplicaManager3 *replicaManager)
{
	ConstructionMode constructionMode = QueryConstructionMode();
	RakAssert(constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION);
	(void) constructionMode;

	ValidateLists(replicaManager);
	LastSerializationResult* lsr = queryToConstructReplicaList[queryToConstructIdx];
	queryToConstructReplicaList.RemoveAtIndex(queryToConstructIdx);
	//assert(constructedReplicaList.GetIndexOf(lsr->replica)==(unsigned int)-1);
	constructedReplicaList.Insert(lsr->replica,lsr,true,_FILE_AND_LINE_);
	//assert(queryToDestructReplicaList.GetIndexOf(lsr->replica)==(unsigned int)-1);
	queryToDestructReplicaList.Push(lsr,_FILE_AND_LINE_);
	//assert(queryToSerializeReplicaList.GetIndexOf(lsr->replica)==(unsigned int)-1);
	queryToSerializeReplicaList.Push(lsr,_FILE_AND_LINE_);
	ValidateLists(replicaManager);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnConstructToThisConnection(Replica3 *replica, ReplicaManager3 *replicaManager)
{
	RakAssert(replica);
	RakAssert(QueryConstructionMode()==QUERY_CONNECTION_FOR_REPLICA_LIST);
	(void) replicaManager;

	LastSerializationResult* lsr=RakNet::OP_NEW<LastSerializationResult>(_FILE_AND_LINE_);
	lsr->replica=replica;
	constructedReplicaList.Insert(replica,lsr,true,_FILE_AND_LINE_);
	queryToSerializeReplicaList.Push(lsr,_FILE_AND_LINE_);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnNeverSerialize(LastSerializationResult *lsr, ReplicaManager3 *replicaManager)
{
	ValidateLists(replicaManager);

	unsigned int j;
	for (j=0; j < queryToSerializeReplicaList.Size(); j++)
	{
		if (queryToSerializeReplicaList[j]==lsr )
		{
			queryToSerializeReplicaList.RemoveAtIndex(j);
			break;
		}
	}

	ValidateLists(replicaManager);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnReplicaAlreadyExists(unsigned int queryToConstructIdx, ReplicaManager3 *replicaManager)
{
	ConstructionMode constructionMode = QueryConstructionMode();
	RakAssert(constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION);
	(void) constructionMode;

	ValidateLists(replicaManager);
	LastSerializationResult* lsr = queryToConstructReplicaList[queryToConstructIdx];
	queryToConstructReplicaList.RemoveAtIndex(queryToConstructIdx);
	//assert(constructedReplicaList.GetIndexOf(lsr->replica)==(unsigned int)-1);
	constructedReplicaList.Insert(lsr->replica,lsr,true,_FILE_AND_LINE_);
	//assert(queryToDestructReplicaList.GetIndexOf(lsr->replica)==(unsigned int)-1);
	queryToDestructReplicaList.Push(lsr,_FILE_AND_LINE_);
	//assert(queryToSerializeReplicaList.GetIndexOf(lsr->replica)==(unsigned int)-1);
	queryToSerializeReplicaList.Push(lsr,_FILE_AND_LINE_);
	ValidateLists(replicaManager);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnDownloadExisting(Replica3* replica3, ReplicaManager3 *replicaManager)
{
	ValidateLists(replicaManager);

	ConstructionMode constructionMode = QueryConstructionMode();
	if (constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION)
	{
		unsigned int idx;
		for (idx=0; idx < queryToConstructReplicaList.Size(); idx++)
		{
			if (queryToConstructReplicaList[idx]->replica==replica3)
			{
				OnConstructToThisConnection(idx, replicaManager);
				return;
			}
		}
	}
	else
	{
		OnConstructToThisConnection(replica3, replicaManager);
	}
}
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnSendDestructionFromQuery(unsigned int queryToDestructIdx, ReplicaManager3 *replicaManager)
{
	ConstructionMode constructionMode = QueryConstructionMode();
	RakAssert(constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION || constructionMode==QUERY_REPLICA_FOR_CONSTRUCTION_AND_DESTRUCTION);
	(void) constructionMode;

	ValidateLists(replicaManager);
	LastSerializationResult* lsr = queryToDestructReplicaList[queryToDestructIdx];
	queryToDestructReplicaList.RemoveAtIndex(queryToDestructIdx);
	unsigned int j;
	for (j=0; j < queryToSerializeReplicaList.Size(); j++)
	{
		if (queryToSerializeReplicaList[j]->replica==lsr->replica )
		{
			queryToSerializeReplicaList.RemoveAtIndex(j);
			break;
		}
	}
	for (j=0; j < constructedReplicaList.Size(); j++)
	{
		if (constructedReplicaList[j]->replica==lsr->replica )
		{
			constructedReplicaList.RemoveAtIndex(j);
			break;
		}
	}
	//assert(queryToConstructReplicaList.GetIndexOf(lsr->replica)==(unsigned int)-1);
	queryToConstructReplicaList.Push(lsr,_FILE_AND_LINE_);
	ValidateLists(replicaManager);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::OnDoNotQueryDestruction(unsigned int queryToDestructIdx, ReplicaManager3 *replicaManager)
{
	ValidateLists(replicaManager);
	queryToDestructReplicaList.RemoveAtIndex(queryToDestructIdx);
	ValidateLists(replicaManager);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::ValidateLists(ReplicaManager3 *replicaManager) const
{
	(void) replicaManager;
	/*
#ifdef _DEBUG
	// Each object should exist only once in either constructedReplicaList or queryToConstructReplicaList
	// replicaPointer from LastSerializationResult should be same among all lists
	unsigned int idx, idx2;
	for (idx=0; idx < constructedReplicaList.Size(); idx++)
	{
		idx2=queryToConstructReplicaList.GetIndexOf(constructedReplicaList[idx]->replica);
		if (idx2!=(unsigned int)-1)
		{
			int a=5;
			assert(a==0);
			int *b=0;
			*b=5;
		}
	}

	for (idx=0; idx < queryToConstructReplicaList.Size(); idx++)
	{
		idx2=constructedReplicaList.GetIndexOf(queryToConstructReplicaList[idx]->replica);
		if (idx2!=(unsigned int)-1)
		{
			int a=5;
			assert(a==0);
			int *b=0;
			*b=5;
		}
	}

	LastSerializationResult *lsr, *lsr2;
	for (idx=0; idx < constructedReplicaList.Size(); idx++)
	{
		lsr=constructedReplicaList[idx];

		idx2=queryToSerializeReplicaList.GetIndexOf(lsr->replica);
		if (idx2!=(unsigned int)-1)
		{
			lsr2=queryToSerializeReplicaList[idx2];
			if (lsr2!=lsr)
			{
				int a=5;
				assert(a==0);
				int *b=0;
				*b=5;
			}
		}

		idx2=queryToDestructReplicaList.GetIndexOf(lsr->replica);
		if (idx2!=(unsigned int)-1)
		{
			lsr2=queryToDestructReplicaList[idx2];
			if (lsr2!=lsr)
			{
				int a=5;
				assert(a==0);
				int *b=0;
				*b=5;
			}
		}
	}
	for (idx=0; idx < queryToConstructReplicaList.Size(); idx++)
	{
		lsr=queryToConstructReplicaList[idx];

		idx2=queryToSerializeReplicaList.GetIndexOf(lsr->replica);
		if (idx2!=(unsigned int)-1)
		{
			lsr2=queryToSerializeReplicaList[idx2];
			if (lsr2!=lsr)
			{
				int a=5;
				assert(a==0);
				int *b=0;
				*b=5;
			}
		}

		idx2=queryToDestructReplicaList.GetIndexOf(lsr->replica);
		if (idx2!=(unsigned int)-1)
		{
			lsr2=queryToDestructReplicaList[idx2];
			if (lsr2!=lsr)
			{
				int a=5;
				assert(a==0);
				int *b=0;
				*b=5;
			}
		}
	}

	// Verify pointer integrity
	for (idx=0; idx < constructedReplicaList.Size(); idx++)
	{
		if (constructedReplicaList[idx]->replica->replicaManager!=replicaManager)
		{
			int a=5;
			assert(a==0);
			int *b=0;
			*b=5;
		}
	}

	// Verify pointer integrity
	for (idx=0; idx < queryToConstructReplicaList.Size(); idx++)
	{
		if (queryToConstructReplicaList[idx]->replica->replicaManager!=replicaManager)
		{
			int a=5;
			assert(a==0);
			int *b=0;
			*b=5;
		}
	}
#endif
	*/
}
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::SendConstruction(DataStructures::List<Replica3*> &newObjects, DataStructures::List<Replica3*> &deletedObjects, PRO sendParameters, RakNet::RakPeerInterface *rakPeer, unsigned char worldId, ReplicaManager3 *replicaManager3, RakNet::Time curTime)
{
	// Target 0x95873c: queue Klei frame construction + destruction records
	// into connection->bitStream1 (message id 0x87 when the frame is empty).
	unsigned int newObjectsSize = newObjects.Size();
	unsigned int deletedObjectsSize = deletedObjects.Size();
	if (newObjectsSize == 0 && deletedObjectsSize == 0)
		return;

	if (bitStream1.GetNumberOfBitsUsed() == 0)
		SerializeMessageHeader(bitStream1, 0x87, worldId);

	if (newObjectsSize != 0)
	{
		bitStream1.Write1();
		bitStream1.WriteBitsFromIntegerRange<uint32_t>((uint32_t) newObjectsSize, (uint32_t) 0, (uint32_t) 0x3ff, 32 - BitStream::NumberOfLeadingZeroes((uint32_t) 0x3ff), true);
	}
	else
	{
		bitStream1.Write0();
	}
	if (deletedObjectsSize != 0)
	{
		bitStream1.Write1();
		bitStream1.WriteBitsFromIntegerRange<uint32_t>((uint32_t) deletedObjectsSize, (uint32_t) 0, (uint32_t) 0x3ff, 32 - BitStream::NumberOfLeadingZeroes((uint32_t) 0x3ff), true);
	}
	else
	{
		bitStream1.Write0();
	}

	BitStream bs2;
	for (unsigned int newListIndex = 0; newListIndex < newObjectsSize; newListIndex++)
	{
		NetworkID networkId = newObjects[newListIndex]->GetNetworkID();
		if (BitStream::IsNetworkOrderInternal())
		{
			unsigned char temp[8];
			BitStream::ReverseBytes((unsigned char *) &networkId, temp, 8);
			bitStream1.WriteBits(temp, 18, true);
		}
		else
		{
			bitStream1.WriteBits((unsigned char *) &networkId, 18, true);
		}

		RM3ConstructionState cs = newObjects[newListIndex]->QueryConstruction(this, replicaManager3);
		if (cs == RM3CS_SEND_CONSTRUCTION)
		{
			bitStream1.Write1();
			if (BitStream::IsNetworkOrderInternal())
			{
				bs2.WriteBits((const unsigned char *) &newObjects[newListIndex]->creatingSystemGUID.g, 64, true);
			}
			else
			{
				unsigned char temp[8];
				BitStream::ReverseBytes((unsigned char *) &newObjects[newListIndex]->creatingSystemGUID.g, temp, 8);
				bs2.WriteBits(temp, 64, true);
			}
			newObjects[newListIndex]->WriteAllocationID(this, &bs2);
			newObjects[newListIndex]->SerializeConstruction(&bs2, this);
		}
		else
		{
			bitStream1.Write0();
			newObjects[newListIndex]->SerializeConstructionExisting(&bs2, this);
		}
		bitStream1.WriteBitsFromIntegerRange<uint32_t>((uint32_t) bs2.GetNumberOfBitsUsed(), (uint32_t) 0, (uint32_t) 0x3ff, 32 - BitStream::NumberOfLeadingZeroes((uint32_t) 0x3ff), true);
		bitStream1.Write(bs2);
		bs2.Reset();
	}

	for (unsigned int oldListIndex = 0; oldListIndex < deletedObjectsSize; oldListIndex++)
	{
		NetworkID networkId = deletedObjects[oldListIndex]->GetNetworkID();
		if (BitStream::IsNetworkOrderInternal())
		{
			unsigned char temp[8];
			BitStream::ReverseBytes((unsigned char *) &networkId, temp, 8);
			bitStream1.WriteBits(temp, 18, true);
		}
		else
		{
			bitStream1.WriteBits((unsigned char *) &networkId, 18, true);
		}
		deletedObjects[oldListIndex]->deletingSystemGUID = rakPeer->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS);
		if (BitStream::IsNetworkOrderInternal())
		{
			bitStream1.WriteBits((const unsigned char *) &deletedObjects[oldListIndex]->deletingSystemGUID.g, 64, true);
		}
		else
		{
			unsigned char temp[8];
			BitStream::ReverseBytes((unsigned char *) &deletedObjects[oldListIndex]->deletingSystemGUID.g, temp, 8);
			bitStream1.WriteBits(temp, 64, true);
		}
	}

	// Initial download serialize to a new system (target 0x958b14).
	SerializeParameters sp;
	sp.whenLastSerialized = 0;
	BitStream emptyBs;
	for (int index = 0; index < RM3_NUM_OUTPUT_BITSTREAM_CHANNELS; index++)
	{
		sp.lastSentBitstream[index] = &emptyBs;
		sp.pro[index] = sendParameters;
		sp.pro[index].reliability = RELIABLE_ORDERED;
	}
	sp.bitsWrittenSoFar = 0;
	sp.messageTimestamp = curTime;

	for (unsigned int newListIndex = 0; newListIndex < newObjects.Size(); newListIndex++)
	{
		sp.destinationConnection = this;
		Replica3 *replica = newObjects[newListIndex];
		sp.outputBitstream[0].ResetWritePointer();
		RM3SerializationResult res = replica->Serialize(&sp);
		if (res != RM3SR_SERIALIZED_UNIQUELY &&
			res != RM3SR_DO_NOT_SERIALIZE &&
			res != RM3SR_NEVER_SERIALIZE_FOR_THIS_CONNECTION)
		{
			bool allIndices[RM3_NUM_OUTPUT_BITSTREAM_CHANNELS];
			allIndices[0] = true;
			sp.bitsWrittenSoFar += sp.outputBitstream[0].GetNumberOfBitsUsed();
			SendSerialize(replica, allIndices, sp.outputBitstream, sp.messageTimestamp, sp.pro, rakPeer, worldId, replicaManager3, curTime);
			for (unsigned int iw = queryToSerializeReplicaList.Size(); iw > 0; iw--)
			{
				LastSerializationResult *lsr = queryToSerializeReplicaList[iw - 1];
				if (lsr->replica == replica)
				{
					lsr->whenLastSerialized = curTime;
					break;
				}
			}
		}
	}
}
// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Connection_RM3::SendValidation(RakNet::RakPeerInterface *rakPeer, WorldId worldId)
{
	// Target 0x9521a8: frame header 0x28, no worldId byte on the wire.
	RakNet::BitStream bsOut;
	SerializeMessageHeader(bsOut, ID_REPLICA_MANAGER_SCOPE_CHANGE, worldId);
	rakPeer->Send(&bsOut, HIGH_PRIORITY, RELIABLE_ORDERED, 0, AddressOrGUID(guid), false, 0);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Replica3::Replica3()
{
	creatingSystemGUID=UNASSIGNED_RAKNET_GUID;
	deletingSystemGUID=UNASSIGNED_RAKNET_GUID;
	replicaManager=0;
	forceSendUntilNextUpdate=false;
	lsr=0;
	referenceIndex = (uint32_t)-1;
	unknownByte0x18C=false;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

Replica3::~Replica3()
{
	if (replicaManager)
	{
		replicaManager->Dereference(this);
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

void Replica3::OnUserReplicaPostSerializeTick(void)
{
	// Target 0x883dec: empty default body (out-of-line to match the symbol).
}
void Replica3::BroadcastDestruction(void)
{
	replicaManager->BroadcastDestruction(this,UNASSIGNED_RAKNET_GUID);
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RakNetGUID Replica3::GetCreatingSystemGUID(void) const
{
	return creatingSystemGUID;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3ConstructionState Replica3::QueryConstruction_ClientConstruction(RakNet::Connection_RM3 *destinationConnection, bool isThisTheServer)
{
	(void) destinationConnection;
	if (creatingSystemGUID==replicaManager->GetRakPeerInterface()->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS))
		return RM3CS_SEND_CONSTRUCTION;
	// Send back to the owner client too, because they couldn't assign the network ID
	if (isThisTheServer)
		return RM3CS_SEND_CONSTRUCTION;
	return RM3CS_NEVER_CONSTRUCT;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool Replica3::QueryRemoteConstruction_ClientConstruction(RakNet::Connection_RM3 *sourceConnection, bool isThisTheServer)
{
	(void) sourceConnection;
	(void) isThisTheServer;

	// OK to create
	return true;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3ConstructionState Replica3::QueryConstruction_ServerConstruction(RakNet::Connection_RM3 *destinationConnection, bool isThisTheServer)
{
	(void) destinationConnection;

	if (isThisTheServer)
		return RM3CS_SEND_CONSTRUCTION;
	return RM3CS_NEVER_CONSTRUCT;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool Replica3::QueryRemoteConstruction_ServerConstruction(RakNet::Connection_RM3 *sourceConnection, bool isThisTheServer)
{
	(void) sourceConnection;
	if (isThisTheServer)
		return false;
	return true;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3ConstructionState Replica3::QueryConstruction_PeerToPeer(RakNet::Connection_RM3 *destinationConnection, Replica3P2PMode p2pMode)
{
	(void) destinationConnection;

	if (p2pMode==R3P2PM_SINGLE_OWNER)
	{
		// We send to all, others do nothing
		if (creatingSystemGUID==replicaManager->GetRakPeerInterface()->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS))
			return RM3CS_SEND_CONSTRUCTION;

		// RM3CS_NEVER_CONSTRUCT will not send the object, and will not Serialize() it
		return RM3CS_NEVER_CONSTRUCT;
	}
	else if (p2pMode==R3P2PM_MULTI_OWNER_CURRENTLY_AUTHORITATIVE)
	{
		return RM3CS_SEND_CONSTRUCTION;
	}
	else if (p2pMode==R3P2PM_STATIC_OBJECT_CURRENTLY_AUTHORITATIVE)
	{
		return RM3CS_ALREADY_EXISTS_REMOTELY;
	}
	else if (p2pMode==R3P2PM_STATIC_OBJECT_NOT_CURRENTLY_AUTHORITATIVE)
	{
		return RM3CS_ALREADY_EXISTS_REMOTELY_DO_NOT_CONSTRUCT;
	}
	else
	{
		RakAssert(p2pMode==R3P2PM_MULTI_OWNER_NOT_CURRENTLY_AUTHORITATIVE);

		// RM3CS_ALREADY_EXISTS_REMOTELY will not send the object, but WILL call QuerySerialization() and Serialize() on it.
		return RM3CS_ALREADY_EXISTS_REMOTELY;
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

bool Replica3::QueryRemoteConstruction_PeerToPeer(RakNet::Connection_RM3 *sourceConnection)
{
	(void) sourceConnection;

	return true;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3QuerySerializationResult Replica3::QuerySerialization_ClientSerializable(RakNet::Connection_RM3 *destinationConnection, bool isThisTheServer)
{
	// Owner client sends to all
	if (creatingSystemGUID==replicaManager->GetRakPeerInterface()->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS))
		return RM3QSR_CALL_SERIALIZE;
	// Server sends to all but owner client
	if (isThisTheServer && destinationConnection->GetRakNetGUID()!=creatingSystemGUID)
		return RM3QSR_CALL_SERIALIZE;
	// Remote clients do not send
	return RM3QSR_NEVER_CALL_SERIALIZE;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3QuerySerializationResult Replica3::QuerySerialization_ServerSerializable(RakNet::Connection_RM3 *destinationConnection, bool isThisTheServer)
{
	(void) destinationConnection;
	// Server sends to all
	if (isThisTheServer)
		return RM3QSR_CALL_SERIALIZE;

	// Clients do not send
	return RM3QSR_NEVER_CALL_SERIALIZE;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3QuerySerializationResult Replica3::QuerySerialization_PeerToPeer(RakNet::Connection_RM3 *destinationConnection, Replica3P2PMode p2pMode)
{
	(void) destinationConnection;

	if (p2pMode==R3P2PM_SINGLE_OWNER)
	{
		// Owner peer sends to all
		if (creatingSystemGUID==replicaManager->GetRakPeerInterface()->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS))
			return RM3QSR_CALL_SERIALIZE;

		// Remote peers do not send
		return RM3QSR_NEVER_CALL_SERIALIZE;
	}
	else if (p2pMode==R3P2PM_MULTI_OWNER_CURRENTLY_AUTHORITATIVE)
	{
		return RM3QSR_CALL_SERIALIZE;
	}
	else if (p2pMode==R3P2PM_STATIC_OBJECT_CURRENTLY_AUTHORITATIVE)
	{
		return RM3QSR_CALL_SERIALIZE;
	}
	else if (p2pMode==R3P2PM_STATIC_OBJECT_NOT_CURRENTLY_AUTHORITATIVE)
	{
		return RM3QSR_DO_NOT_CALL_SERIALIZE;
	}
	else
	{
		RakAssert(p2pMode==R3P2PM_MULTI_OWNER_NOT_CURRENTLY_AUTHORITATIVE);
		return RM3QSR_DO_NOT_CALL_SERIALIZE;
	}
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3ActionOnPopConnection Replica3::QueryActionOnPopConnection_Client(RakNet::Connection_RM3 *droppedConnection) const
{
	(void) droppedConnection;
	return RM3AOPC_DELETE_REPLICA;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3ActionOnPopConnection Replica3::QueryActionOnPopConnection_Server(RakNet::Connection_RM3 *droppedConnection) const
{
	(void) droppedConnection;
	return RM3AOPC_DELETE_REPLICA_AND_BROADCAST_DESTRUCTION;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

RM3ActionOnPopConnection Replica3::QueryActionOnPopConnection_PeerToPeer(RakNet::Connection_RM3 *droppedConnection) const
{
	(void) droppedConnection;
	return RM3AOPC_DELETE_REPLICA;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// Klei RM3 frame-loop helpers (target disassembly 0x957f28/0x958f3c/0x958cd8/0x958e08).
void Connection_RM3::CheckSendFrameStarted(const PRO &sendParameters, RakPeerInterface *rakPeer, unsigned char worldId, bool flag)
{
	(void) sendParameters;
	(void) rakPeer;
	if (bitStream1.GetNumberOfBitsUsed() != 0)
		return;
	// Target 0x957f28: vtable slot 4 with message id 0x87 when flag is set,
	// 0x88 otherwise (inverted relative to the earlier candidate).
	SerializeMessageHeader(bitStream1, flag ? 0x87 : 0x88, worldId);
}
void Connection_RM3::CheckSendFrameComplete(const PRO &sendParameters, RakPeerInterface *rakPeer, unsigned char worldId)
{
	(void) worldId;
	if (bitStream2.GetNumberOfBitsUsed() >= 2)
	{
		rakPeer->Send(&bitStream2, sendParameters.priority, RELIABLE_ORDERED, sendParameters.orderingChannel, AddressOrGUID(guid), false, sendParameters.sendReceipt);
	}
	bitStream2.Reset();
	if (bitStream1.GetNumberOfBitsUsed() >= 2)
	{
		rakPeer->Send(&bitStream1, sendParameters.priority, RELIABLE_ORDERED, sendParameters.orderingChannel, AddressOrGUID(guid), false, sendParameters.sendReceipt);
	}
	bitStream1.Reset();
}
void Connection_RM3::CheckSendInitialDownloadStarted(const PRO &sendParameters, RakPeerInterface *rakPeer, unsigned char worldId)
{
	if (!isFirstConstruction)
		return;
	BitStream out;
	SerializeMessageHeader(out, 42, worldId);
	SerializeOnDownloadStarted(&out);
	rakPeer->Send(&out, sendParameters.priority, RELIABLE_ORDERED, sendParameters.orderingChannel, AddressOrGUID(guid), false, sendParameters.sendReceipt);
}
void Connection_RM3::CheckSendInitialDownloadComplete(const PRO &sendParameters, RakPeerInterface *rakPeer, unsigned char worldId)
{
	if (!isFirstConstruction)
		return;
	BitStream out;
	SerializeMessageHeader(out, 43, worldId);
	SerializeOnDownloadComplete(&out);
	rakPeer->Send(&out, sendParameters.priority, RELIABLE_ORDERED, sendParameters.orderingChannel, AddressOrGUID(guid), false, sendParameters.sendReceipt);
	isFirstConstruction = false;
}

// Target 0x957630: frame OnSerialize (message id already consumed by caller).
PluginReceiveResult ReplicaManager3::OnSerialize(RakNet::BitStream &inBitstream, Connection_RM3 *sourceConnection, RM3World *world, RakNet::Time timestamp)
{
	DeserializeParameters deserializeParameters;
	deserializeParameters.timeStamp = timestamp;
	deserializeParameters.sourceConnection = sourceConnection;
	uint64_t networkId = 0;
	if (!inBitstream.ReadBits((unsigned char *) &networkId, 18, true))
		return RR_CONTINUE_PROCESSING;
	if (BitStream::IsNetworkOrderInternal())
		BitStream::ReverseBytesInPlace((unsigned char *) &networkId, 8);
	Replica3 *replica = world->networkIDManager->GET_OBJECT_FROM_ID<Replica3*>(networkId);
	if (replica == 0)
	{
#if defined(ANDROID)
		void *logger = reinterpret_cast<char *>(cLoggerSingleton) + 8;
		KleiLoggerLog(logger, 2, 512, "RakNet detected a missing replica (%llu)", (unsigned long long) networkId);
#endif
		return RR_CONTINUE_PROCESSING;
	}
	deserializeParameters.bitstreamWrittenTo[0] = true;
	uint32_t bitLength;
	if (inBitstream.ReadBit())
	{
		uint32_t value;
		inBitstream.ReadBitsFromIntegerRange<uint32_t>(value, (uint32_t) 0, (uint32_t) 0x7fffffff, false);
		bitLength = value;
	}
	else
	{
		uint16_t value;
		bool ok = inBitstream.ReadBitsFromIntegerRange<uint16_t>(value, (uint16_t) 0, (uint16_t) 0x7fff, false);
		bitLength = ok ? value : 0;
	}
	inBitstream.Read(deserializeParameters.serializationBitstream[0], bitLength);
	replica->Deserialize(&deserializeParameters);
	return RR_CONTINUE_PROCESSING;
}

// --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

#endif // _RAKNET_SUPPORT_*
