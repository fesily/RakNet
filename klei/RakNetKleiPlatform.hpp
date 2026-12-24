// Klei platform-backend seam of DST's vendored RakNet.
//
// Evidence: every `namespace RakNet` symbol of DST Android libDontStarve.so 2.3.1
// (Ghidra program /android_libDontStarve_2.3.1.so); full list and per-symbol verdict in
// evidence/android_2.3.1_raknet_symbols.tsv, narrative in ../KLEI_DELTA.md.
//
// HEADER ONLY, ON PURPOSE. Two reasons, both hard limits rather than choices:
//   1. Epic Online Services / Steamworks / Xbox SDKs are out of scope by request -
//      their types stay opaque here, so nothing in this file can be called.
//   2. Itanium mangling does NOT encode return types. Every signature below is proven
//      except its return type, which KLEI_DELTA.md marks `(inv)` when inferred from the
//      name/role and `?` when genuinely unknown. Emitting invented return types into a
//      compilable header would make the tree look more real than the evidence allows.
//
// This file therefore declares types only. It is self-contained (includes nothing) and
// may be included next to the pristine upstream headers: every forward declaration below
// repeats an upstream keyword exactly (struct/class), so redeclaration stays legal.

#pragma once

// ---------------------------------------------------------------------------
// Opaque external SDK / engine types (definitions live outside RakNet)
// ---------------------------------------------------------------------------

// Epic Online Services handle passed across the RakNet seam. Mangles as the global
// `24EOS_ProductUserIdDetails`, i.e. no enclosing namespace. The Android build links the
// real SDK (25+ EOS_* imports: EOS_Initialize, EOS_Platform_Create/Tick/Release,
// EOS_P2P_*, EOS_Connect_Login); an incomplete type here is enough to name the seam.
struct EOS_ProductUserIdDetails;

// Steamworks. Present as a parameter type but NEVER instantiated on Android: there is no
// `Steam[A-Za-z]+0[0-9][0-9]` interface-version string and 0 of 593 imports contain
// "team". Kept because the setter/getter pair exists in the binary.
class ISteamNetworkingSockets;

// DST engine objects that RakPeer was taught to hold. Global scope in the mangled names.
class cGameBase;
class cNetworkManager;

// ---------------------------------------------------------------------------
// Forward declarations mirroring upstream RakNet 4.081 keywords
// ---------------------------------------------------------------------------

namespace RakNet {

class RakPeer;                 // Source/RakPeer.h        - class
class RakNetSocket2;           // Source/RakNetSocket2.h  - class
// RNS2Type (Source/RakNetSocket2.h) is an unscoped enum upstream and cannot be
// forward-declared in ISO C++; include that header instead when you need it.

struct SystemAddress;          // Source/RakNetTypes.h    - struct
struct AddressOrGUID;          // Source/RakNetTypes.h    - struct
struct PublicKey;              // Source/RakNetTypes.h    - struct
struct RNS2_SendParameters;    // Source/RakNetSocket2.h  - struct

// --- Klei-only: socket identity -------------------------------------------------
//
// `RakPeerSocket` has NO counterpart upstream (grep: absent from Source/ and
// DependentExtensions/). Settled by disassembly (2026-12-07): it is a 0x40-byte
// has-a wrapper / runtime dispatcher, NOT a subclass or an alias of RakNetSocket2.
//   +0x00  SocketType tag   (1 = Rak, 4 = Xbox; see Create*Socket below)
//   +0x08  RakPeer*
//   +0x10  RakNetSocket2*  inner  (the real socket)
// The binary carries no `_ZTV`/`_ZTI` for it (RakNetSocket2 has both), so it has no
// vtable of its own. `CreateRakSocket @0xa28e0c` news 0x40 and stores tag=1;
// `CreateXboxSocket @0xa28e40` stores tag=4. Dispatch is hardcoded, not virtual:
// `Send @0xa278d8` forwards tag 1/4 to `inner->Send` (socket vtable slot 2),
// `GetRakSocket @0xa278b8` returns `inner` for the same tags, else nullptr.
// Adding a backend therefore means a new `Create*Socket` factory plus a tag branch,
// not a subclass. Left incomplete rather than guessed; layout evidence is in
// ../KLEI_DELTA.md §2.2.
class RakPeerSocket;

// Also Klei-only: the argument type of RakNet::CreateEOSSocket(..., RakNet::SocketType).
// Upstream has no such name (only RNS2Type and the RakNetSocket2::Set/GetSocketType
// accessors). It is a 4-byte integer tag: stored with `str w8`, compared with `ldr w8`,
// observed values 1 (Rak) and 4 (Xbox) in RakPeerSocket. The full enumerator set is
// unknown, so it still is NOT declared here - a wrong underlying type would be worse
// than an opaque name.
//   enum SocketType;   // probe the remaining enumerators before declaring

} // namespace RakNet