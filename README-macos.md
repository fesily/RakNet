# RakNet-macos (Phase 1 i386 port)

Provenance and purpose:

- Upstream base: `3rd/RakNet` (RakNet 4.081, `facebookarchive/RakNet` commit
  `1a169895a900c9fc4841c556e16514182b75faf8`), LF-normalized, no `.git`.
- Applied compile patch: `tools/raknet/patches/0001-replica-manager3-null-check.patch`
  (SHA-256 `d762172d38a7e876404bfe68370f9ad7de635bcbb06e6646e80c09e395968daf`):
  `Source/ReplicaManager3.cpp:141` `GetConnectionByGUID(...) == false` → `== 0`.
- Target reference: symbol-rich DST macOS i386 client
  `macos_dontstarve_steam_x86_r181048` (SHA-256
  `919e9a0280c0769a254c8b30968ee7878cf6441d9b68f549c49e6bcd4441fb9c`).
  - Phase 1 adds only r181048-evidenced Klei/RakNet deltas in `Source/`:
  - RM3 framing/vtable/layout: `RM3_NUM_OUTPUT_BITSTREAM_CHANNELS = 1`,
    `SerializeMessageHeader`, `CheckSendFrame*`/`CheckSendInitialDownload*`,
    bitstream-based `OnFramePacket`/`OnConstruction`/`OnSerialize`/`OnDestruction`,
    `ReplicaManager3` i386 frame fields (`frameFlag0x1c` @0x1c,
    `frameDeserializeInterval` @0x20, `frameAdaptiveCap` @0x28,
    `unknownQword0x30` @0x30), `Connection_RM3` bitstreams at +0x74/+0x188
    (size 0x2a0), `Replica3` size 0x158, and the reference `Replica3` vtable
    including `OnUserReplicaPreSerializeTick` (`0x24b908`),
    `OnUserReplicaPostSerializeTick` (`0x18c486`), and pure slots for
    `SerializeDestruction`/`DeserializeDestruction`.
  - RNS2/macOS: `MAXIMUM_MTU_SIZE = 1200`, `SocketLayerOverride` and
    `RNS2_Generic` (`slo` @0x90, size 0x94), `RNS2RecvStruct` size 0x4d4.
  - `RakString` split into non-variadic literal constructors plus `RakStringF`
    variadic constructors; `Initialize`/`Finalize`/published pool mutex.
  - `RakPeer` reason-aware close/shutdown/notification APIs, 5-argument `Ping`,
    and 11-argument `_InternalSendConnectionRequest(..., RakNetSocket2*)`.
  - P2 APIs: `NetworkIDManager::SetLocalRange`, const
    `NetworkIDObject::GetNetworkID()`, `SystemAddress::IPToUInt()`.
  - Packet enum/table: `ID_RESERVED_2`, `ID_PACKET_ENUM_SIZE = 0xa6`, verified
    32 `ID_DST_*` entries (`0x86..0xa5`) and exact 166-entry
    `PacketLogger::BaseIDTOString` table.
- Build: macOS `i386` static archive only (`Source/*.cpp` excluding the 10
  `RakNetSocket2_*` aggregator TUs, plus three Lobby2 TUs:
  `Lobby2Message`, `Lobby2Presence`, `Lobby2ResultCode`).
  Host has no i386 linker/SDK stubs, so no executable/dylib link or runtime
  test is possible; use:
  `python3 tools/raknet/build_macos_i386.py --source 3rd/RakNet-macos --out builds/raknet/macos-i386/module --clean`.
- Verification: compile-only layout probe is `klei/EngineLayoutCheck.cpp`;
  run with `clang++ -arch i386 -mmacosx-version-min=10.6 -std=c++17
  -fsyntax-only -Wno-#warnings -isysroot <sdk> -I Source
  klei/EngineLayoutCheck.cpp`.
- ABI caveat: host SDK uses libc++ (`std::__1`, 12-byte i386 SSO), while
  r181048 uses old `libstdc++.6` (4-byte COW string, `Ss` mangling). Build
  record records `std_abi: "libc++-mismatch"`; std::string/vector/map signatures
  are not claimed ABI-identical.
- No Android-donor material remains: the four `ANDROID`/`__ANDROID__` blocks
  copied into `ReplicaManager3.cpp` were removed, and no `RakPeerSocket`/EOS/
  Epic/`vPort` APIs or Android-only source files are present. Upstream 4.081's
  own platform `#if defined(ANDROID)` conditionals remain only in untouched
  upstream files.
