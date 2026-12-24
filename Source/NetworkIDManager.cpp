/*
 *  Copyright (c) 2014, Oculus VR, Inc.
 *  All rights reserved.
 *
 *  This source code is licensed under the BSD-style license found in the
 *  LICENSE file in the root directory of this source tree. An additional grant 
 *  of patent rights can be found in the PATENTS file in the same directory.
 *
 */

/// \file
///


#include "NetworkIDManager.h"
#include "NetworkIDObject.h"
#include "RakAssert.h"
#include "GetTime.h"
#include "RakSleep.h"
#include "SuperFastHash.h"
#include "RakPeerInterface.h"

using namespace RakNet;

STATIC_FACTORY_DEFINITIONS(NetworkIDManager,NetworkIDManager)

NetworkIDManager::NetworkIDManager()
{
	// Klei fork (target ctor 0x91f2f8): startingOffset=-2, localRangeLow=0,
	// localRangeHigh=-2; GetNewNetworkID starts at 0 and wraps inside the range.
	startingOffset = (uint64_t) -2;
	localRangeLow = 0;
	localRangeHigh = (uint64_t) -2;
	Clear();
}
void NetworkIDManager::SetLocalRange(uint64_t low, uint64_t high)
{
	// Target 0x91f598: stores low/high at +0x2010/+0x2018, and pulls
	// startingOffset (+0x2008) down to high only when it is >= low and > high.
	uint64_t cur = startingOffset;
	localRangeLow = low;
	localRangeHigh = high;
	// Android target 0x91f598 clamps when cur is outside [low,high]
	// (`ccmp x8,x2,#2,hs; b.ls`).
	if (cur < low || cur > high)
		startingOffset = high;
}
NetworkIDManager::~NetworkIDManager(void)
{

}
void NetworkIDManager::Clear(void)
{
	memset(networkIdHash,0,sizeof(networkIdHash));
}
NetworkIDObject *NetworkIDManager::GET_BASE_OBJECT_FROM_ID(NetworkID x)
{
	unsigned int hashIndex=NetworkIDToHashIndex(x);
	NetworkIDObject *nio=networkIdHash[hashIndex];
	while (nio)
	{
		if (nio->GetNetworkID()==x)
			return nio;
		nio=nio->nextInstanceForNetworkIDManager;
	}
	return 0;
}
NetworkID NetworkIDManager::GetNewNetworkID(void)
{
	uint64_t candidate = ++startingOffset;
	if (candidate <= localRangeHigh)
	{
		do
		{
			NetworkIDObject *nio = networkIdHash[NetworkIDToHashIndex((NetworkID) candidate)];
			if (nio == 0)
				return (NetworkID) candidate;
			while (nio->GetNetworkID() != (NetworkID) candidate)
			{
				nio = nio->nextInstanceForNetworkIDManager;
				if (nio == 0)
					return (NetworkID) startingOffset;
			}
			candidate = ++startingOffset;
		} while (candidate <= localRangeHigh);
	}
	candidate = localRangeLow;
	startingOffset = candidate;
	while (candidate <= localRangeHigh)
	{
		NetworkIDObject *nio = networkIdHash[NetworkIDToHashIndex((NetworkID) candidate)];
		if (nio == 0)
			return (NetworkID) candidate;
		while (nio->GetNetworkID() != (NetworkID) candidate)
		{
			nio = nio->nextInstanceForNetworkIDManager;
			if (nio == 0)
				return (NetworkID) startingOffset;
		}
		candidate = ++startingOffset;
	}
	return (NetworkID) localRangeHigh;
}
unsigned int NetworkIDManager::NetworkIDToHashIndex(NetworkID networkId)
{
//	return SuperFastHash((const char*) &networkId.guid.g,sizeof(networkId.guid.g)) % NETWORK_ID_MANAGER_HASH_LENGTH;
	return (unsigned int) (networkId % NETWORK_ID_MANAGER_HASH_LENGTH);
}
void NetworkIDManager::TrackNetworkIDObject(NetworkIDObject *networkIdObject)
{
	RakAssert(networkIdObject->GetNetworkIDManager()==this);
	NetworkID rawId = networkIdObject->GetNetworkID();
	RakAssert(rawId!=UNASSIGNED_NETWORK_ID);

	networkIdObject->nextInstanceForNetworkIDManager=0;

	unsigned int hashIndex=NetworkIDToHashIndex(rawId);
//	printf("TrackNetworkIDObject hashIndex=%i guid=%s\n",hashIndex, networkIdObject->GetNetworkID().guid.ToString()); // removeme
	if (networkIdHash[hashIndex]==0)
	{
		networkIdHash[hashIndex]=networkIdObject;
		return;
	}
	NetworkIDObject *nio=networkIdHash[hashIndex];
	// Duplicate insertion?
	RakAssert(nio!=networkIdObject);
	// Random GUID conflict?
	RakAssert(nio->GetNetworkID()!=rawId);

	while (nio->nextInstanceForNetworkIDManager!=0)
	{		
		nio=nio->nextInstanceForNetworkIDManager;

		// Duplicate insertion?
		RakAssert(nio!=networkIdObject);
		// Random GUID conflict?
		RakAssert(nio->GetNetworkID()!=rawId);
	}

	nio->nextInstanceForNetworkIDManager=networkIdObject;
}
void NetworkIDManager::StopTrackingNetworkIDObject(NetworkIDObject *networkIdObject)
{
	RakAssert(networkIdObject->GetNetworkIDManager()==this);
	NetworkID rawId = networkIdObject->GetNetworkID();
	RakAssert(rawId!=UNASSIGNED_NETWORK_ID);

	// RakAssert(networkIdObject->GetNetworkID()!=UNASSIGNED_NETWORK_ID);
	unsigned int hashIndex=NetworkIDToHashIndex(rawId);
//	printf("hashIndex=%i\n",hashIndex); // removeme
	NetworkIDObject *nio=networkIdHash[hashIndex];
	if (nio==0)
	{
		RakAssert("NetworkIDManager::StopTrackingNetworkIDObject didn't find object" && 0);
		return;
	}
	if (nio==networkIdObject)
	{
		networkIdHash[hashIndex]=nio->nextInstanceForNetworkIDManager;
		return;
	}

	while (nio)
	{
		if (nio->nextInstanceForNetworkIDManager==networkIdObject)
		{
			nio->nextInstanceForNetworkIDManager=networkIdObject->nextInstanceForNetworkIDManager;
			return;
		}
		nio=nio->nextInstanceForNetworkIDManager;
	}

	RakAssert("NetworkIDManager::StopTrackingNetworkIDObject didn't find object" && 0);
}
