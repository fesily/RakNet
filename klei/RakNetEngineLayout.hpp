#pragma once
// Engine-aligned RakNet layout, self-contained.
//
// The shipped DST binaries were built from this vendor tree with two facts the
// 4.081 headers do not express (the tree is aligned to the engine build, not to
// byte-identical upstream):
//
//   1. MAXIMUM_MTU_SIZE is 1200 (Source/MTUSize.h is edited to that value; proven
//      by the shipped recv prologue `mov r8d,4B0h` and by SystemAddress landing at
//      packet+4B4h).
//   2. The object handed to the socket layer is Klei's RakPeerSocket (absent from
//      Source/, see KLEI_DELTA.md §3.4). Only the slots tooling reads are
//      modelled; each carries the instruction that proves it.
//
// Why a mirror instead of including Source/RakNetTypes.h directly: that header
// defines `const SystemAddress UNASSIGNED_SYSTEM_ADDRESS`, whose constructor is
// only defined in RakNetTypes.cpp — any TU that includes it would need to link
// RakNet. This header is header-only and link-free, and a separate compile-time
// test asserts it equals the real source struct (include this header and
// RakNetTypes.h/RakNetSocket2.h in one TU and compare sizeof/offsetof).

#include <cstddef>
#include <cstdint>

#include "../Source/MTUSize.h"
#include "../Source/RakNetDefines.h" // RAKNET_KLEI_SYSTEMADDRESS_VPORT (per-platform fork delta)

namespace RakNet::Klei {

    inline constexpr size_t kEngineMtu = MAXIMUM_MTU_SIZE;
    static_assert(kEngineMtu == 1200, "vendor tree MTU must match the shipped engine build");

    constexpr size_t align_up(size_t value, size_t alignment) {
        return (value + alignment - 1) & ~(alignment - 1);
    }

    // Mirrors sockaddr_in as used by SystemAddress (RAKNET_SUPPORT_IPV6 == 0).
    struct EngineSockaddrIn {
        uint16_t family; // +00
        uint16_t port;   // +02, network order
        uint32_t address;// +04, network order
        uint32_t zero[2];// +08
    };
    static_assert(sizeof(EngineSockaddrIn) == 16);

    // Mirrors SystemAddress. The Klei fork inserts vPort ahead of debugPort on Android
    // only; the same switch that selects the Source/ layout selects it here, so the
    // net.ipv6 plugin keeps the desktop shape while the Android build can be checked.
    // Desktop: address 16, debugPort +10, systemIndex +12            -> 0x14
    // Android: address 16, vPort +10, debugPort +12, systemIndex +14 -> 0x18
    struct EngineSystemAddress {
        union {
            EngineSockaddrIn in4;
            unsigned char raw[16];
        } address;
#if RAKNET_KLEI_SYSTEMADDRESS_VPORT
        uint16_t vPort;
#endif
        uint16_t debugPort;
        uint16_t systemIndex;
    };
    static_assert(offsetof(EngineSystemAddress, address) == 0x00);
#if RAKNET_KLEI_SYSTEMADDRESS_VPORT
    static_assert(offsetof(EngineSystemAddress, vPort) == 0x10);
    static_assert(offsetof(EngineSystemAddress, debugPort) == 0x12);
    static_assert(offsetof(EngineSystemAddress, systemIndex) == 0x14);
    static_assert(sizeof(EngineSystemAddress) == 0x18);
#else
    static_assert(offsetof(EngineSystemAddress, debugPort) == 0x10);
    static_assert(offsetof(EngineSystemAddress, systemIndex) == 0x12);
    static_assert(sizeof(EngineSystemAddress) == 0x14);
#endif

    // Mirrors RNS2_SendParameters { char *data; int length; SystemAddress; int ttl; }
    struct EngineSendParameters {
        void *data;                 // +00
        int32_t length;             // +08
        EngineSystemAddress address;// +0C
        int32_t ttl;                // +20 (desktop) / +24 (Android, vPort shifts it)
    };
    static_assert(offsetof(EngineSendParameters, data) == 0x00);
    static_assert(offsetof(EngineSendParameters, length) == 0x08);
    static_assert(offsetof(EngineSendParameters, address) == 0x0C);
#if RAKNET_KLEI_SYSTEMADDRESS_VPORT
    static_assert(offsetof(EngineSendParameters, ttl) == 0x24);
#else
    static_assert(offsetof(EngineSendParameters, ttl) == 0x20);
#endif

    // Mirrors RNS2_BerkleyBindParameters (only the fields the injector reads).
    struct EngineBindParameters {
        uint16_t port;// +00
        uint16_t pad_0x02;
        uint32_t pad_0x04;
        char *hostAddress;     // +08
        uint16_t addressFamily;// +10
        uint16_t pad_0x12;
        int32_t type;          // +14
        int32_t protocol;      // +18
        bool nonBlockingSocket;// +1C
        uint8_t pad_0x1D[3];
        int32_t setBroadcast;         // +20
        int32_t setIPHdrIncl;         // +24
        int32_t doNotFragment;        // +28
        int32_t pollingThreadPriority;// +2C
        void *eventHandler;           // +30
    };
    static_assert(offsetof(EngineBindParameters, hostAddress) == 0x08);
    static_assert(offsetof(EngineBindParameters, addressFamily) == 0x10);
    static_assert(offsetof(EngineBindParameters, type) == 0x14);
    static_assert(offsetof(EngineBindParameters, protocol) == 0x18);
    static_assert(offsetof(EngineBindParameters, nonBlockingSocket) == 0x1C);
    static_assert(offsetof(EngineBindParameters, setBroadcast) == 0x20);
    static_assert(offsetof(EngineBindParameters, setIPHdrIncl) == 0x24);
    static_assert(offsetof(EngineBindParameters, doNotFragment) == 0x28);
    static_assert(offsetof(EngineBindParameters, pollingThreadPriority) == 0x2C);
    static_assert(offsetof(EngineBindParameters, eventHandler) == 0x30);

    // Mirrors RNS2RecvStruct { char data[MTU]; int bytesRead; SystemAddress;
    //   TimeUS timeRead; RakNetSocket2 *socket; }
    struct EngineRecvStruct {
#if defined(ANDROID)
        // Android 2.3.1 target: recv buffer is 1170 bytes (recvfrom length #1170
        // at 0x92642c); bytesRead @1172, SystemAddress @1176, timeRead @1200,
        // socket @1208, sizeof 1216 (RakPeer::AllocRNS2RecvStruct #1216).
        unsigned char data[kEngineMtu - 30];
#else
        unsigned char data[kEngineMtu];
#endif
        int32_t bytesRead;
        EngineSystemAddress systemAddress;
        uint64_t timeRead;// TimeUS is 64-bit: aligned up, which 1200 already satisfies
        void *socket;
    };
#if defined(ANDROID)
    static_assert(offsetof(EngineRecvStruct, bytesRead) == 0x494);
    static_assert(offsetof(EngineRecvStruct, systemAddress) == 0x498);
    static_assert(offsetof(EngineRecvStruct, timeRead) == 0x4B0);
    static_assert(offsetof(EngineRecvStruct, socket) == 0x4B8);
    static_assert(sizeof(EngineRecvStruct) == 0x4C0);
#else
    static_assert(offsetof(EngineRecvStruct, bytesRead) == 0x4B0);
    static_assert(offsetof(EngineRecvStruct, systemAddress) == 0x4B4);
#if RAKNET_KLEI_SYSTEMADDRESS_VPORT
    // Android branch is arithmetic from the 0x14 -> 0x18 SystemAddress delta, not a
    // measured displacement: 0x4B4 + 0x18 = 0x4CC, aligned up to 0x4D0.
    static_assert(offsetof(EngineRecvStruct, timeRead) == 0x4D0);
    static_assert(offsetof(EngineRecvStruct, socket) == 0x4D8);
#else
    static_assert(offsetof(EngineRecvStruct, timeRead) == 0x4C8);
    static_assert(offsetof(EngineRecvStruct, socket) == 0x4D0);
#endif
#endif
    static_assert(offsetof(EngineRecvStruct, timeRead) ==
                  align_up(offsetof(EngineRecvStruct, systemAddress) + sizeof(EngineSystemAddress),
                           alignof(uint64_t)));

    // Klei-only RakPeerSocket: the slots the injector reads, with their evidence.
    //   +14  create: lea rdx,[rbx+14h] then bind(..., 10h) / getsockname(..., 10h)
    //   +30  recv: movsxd rcx,[rcx+30h]; send/bind use the same fd
    //   +68  recv thread: mov rcx,[rbx+68h] -> RNS2EventHandler vtable
    //   +78  recv thread: add rcx,78h (lockless thread refcount)
    //   +7C recv thread: movzx eax,byte [rbx+7Ch] (stop flag)
    //
    // This is the DESKTOP object (x64), measured from the shipped build; it is not the
    // Android one. Android 2.3.1's RakPeerSocket is a different, 0x40-byte has-a wrapper
    // (SocketType tag@+0, RakPeer*@+8, RakNetSocket2*@+0x10) with no vtable of its own -
    // see KLEI_DELTA.md §2.2. The two are not describable by one struct, so this block
    // is scoped to the desktop SystemAddress variant.
#if !RAKNET_KLEI_SYSTEMADDRESS_VPORT
    struct RakPeerSocketLayout {
        void *vtable;                    // +00
        unsigned char opaque_0x08[0x0C]; // +08..+13 (unknown members)
        EngineSystemAddress boundAddress;// +14
        unsigned char opaque_0x28[0x08]; // +28..+2F
        int32_t socket;                  // +30 (RNS2Socket is int)
        unsigned char opaque_0x34[0x34]; // +34..+67 (recv pool binding etc.)
        void *eventHandler;              // +68 (RNS2EventHandler*)
        unsigned char opaque_0x70[0x08]; // +70..+77
        uint32_t refCount;               // +78 (engine's LocklessUint32_t)
        volatile bool stopFlag;          // +7C
    };
    static_assert(offsetof(RakPeerSocketLayout, boundAddress) == 0x14);
    static_assert(offsetof(RakPeerSocketLayout, socket) == 0x30);
    static_assert(offsetof(RakPeerSocketLayout, eventHandler) == 0x68);
    static_assert(offsetof(RakPeerSocketLayout, refCount) == 0x78);
    static_assert(offsetof(RakPeerSocketLayout, stopFlag) == 0x7C);
#endif

    // RNS2EventHandler vtable order (Source/RakNetSocket2.h):
    // virtual ~ (0), OnRNS2Recv (1), DeallocRNS2RecvStruct (2), AllocRNS2RecvStruct (3)
    inline constexpr size_t kHandlerPush = 0x08;
    inline constexpr size_t kHandlerFree = 0x10;
    inline constexpr size_t kHandlerAlloc = 0x18;

}// namespace RakNet::Klei
