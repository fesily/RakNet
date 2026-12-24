/*
 *  Copyright (c) 2014, Oculus VR, Inc.
 *  All rights reserved.
 *
 *  This source code is licensed under the BSD-style license found in the
 *  LICENSE file in the root directory of this source tree. An additional grant 
 *  of patent rights can be found in the PATENTS file in the same directory.
 *
 */

#include "IncrementalReadInterface.h"
#include <stdio.h>
#include <string.h>
using namespace RakNet;
#if defined(ANDROID)
namespace
{
	struct ZipStatProbe
	{
		unsigned char pad0[24];
		unsigned long long size;
		unsigned char pad1[32];
	};
	typedef void zip_t;
	typedef void zip_file_t;
	extern "C" int ZipUtils_ContainsZipDir(const char *) __attribute__((weak));
	extern "C" int ZipUtils_OpenFile(const char *, zip_t **, zip_file_t **, void *) __attribute__((weak));
	extern "C" void ZipUtils_DiscardFile(zip_t *, zip_file_t *) __attribute__((weak));
	extern "C" long zip_fread(zip_file_t *, void *, unsigned int) __attribute__((weak));
	extern "C" void *GetGameForThisNetworkManager(cNetworkManager *) __asm__("_Z28GetGameForThisNetworkManagerP15cNetworkManager") __attribute__((weak));
	extern "C" void *GetPersistentStorageForGame(void *) __asm__("_Z27GetPersistentStorageForGameP5cGame") __attribute__((weak));
	extern "C" void LoadFileChunk(void *, const char *, void *, int, int, int &) __asm__("_ZN17PersistentStorage13LoadFileChunkEPKcPviiRi") __attribute__((weak));
}
#endif
unsigned int IncrementalReadInterface::GetFilePart( const char *filename, unsigned int startReadBytes, unsigned int numBytesToRead, void *preallocatedDestination, FileListNodeContext context, cNetworkManager *networkManager)
{
	(void) context;
#if defined(ANDROID)
	if (ZipUtils_ContainsZipDir(filename) == 0)
	{
		int bytesRead = 0;
		void *game = GetGameForThisNetworkManager(this->networkManager);
		void *storage = GetPersistentStorageForGame(game);
		LoadFileChunk(storage, filename, preallocatedDestination, (int) startReadBytes, (int) numBytesToRead, bytesRead);
		return (unsigned int) bytesRead;
	}
	ZipStatProbe stat;
	zip_t *z = 0;
	zip_file_t *f = 0;
	if (startReadBytes != 0)
		return 0;
	if (ZipUtils_OpenFile(filename, &z, &f, &stat) == 0)
		return 0;
	unsigned int bytesRead = (unsigned int) zip_fread(f, preallocatedDestination, numBytesToRead);
	if (bytesRead == stat.size)
		ZipUtils_DiscardFile(z, f);
	return bytesRead;
#else
	(void) networkManager;
	FILE *fp = fopen(filename, "rb");
	if (fp==0)
		return 0;
	fseek(fp,startReadBytes,SEEK_SET);
	unsigned int numRead = (unsigned int) fread(preallocatedDestination,1,numBytesToRead, fp);
	fclose(fp);
	return numRead;
#endif
}
