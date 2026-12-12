# Goldberg LAN code and Android ARM64 scope

This note records source-level behavior from Goldberg fork revision
`e7d3b8ea26291f4a30944f2d6e7c2586218c7697` and Eendor
`battle-realms-recomp` revision `3d29e9e4b8ff71adba49af738d8b5a2b541e65a4`.
It does not use AoE II HD binary analysis. The account fork and Android scope
note are at [AoE2HD-Goldberg-LAN](https://github.com/shietgrupe-cpu13/AoE2HD-Goldberg-LAN/tree/aoe2hd-android-lan-scope).

## What the upstream code does

- Goldberg `dll/network.cpp` enumerates IPv4 interfaces and subnet broadcast
  addresses (`get_broadcast_info`, `send_broadcasts`) and creates UDP and TCP
  sockets in `Networking::Networking`. Its `sendTo` serializes the shared
  message and chooses TCP for reliable or not-yet-pinged connections, then UDP
  for an established unreliable path.
- `dll/steam_matchmaking.cpp` holds lobby state locally and exchanges lobby
  messages through that network object. `RequestLobbyList` schedules an
  asynchronous result; `CreateLobby`, `JoinLobby`, and lobby-data operations
  use Goldberg's local Steam-ID and app-ID state. This is a LAN lobby emulator,
  not a raw socket-only library.
- `dll/dll.cpp` documents that `SteamAPI_RestartAppIfNecessary` ensures launch
  through Steam, then its implementation always returns `false`. `SteamAPI_Init`
  creates Goldberg's own local client and returns `true`. Those behaviors do not
  verify Steam ownership or authentication. AoE2HD must not inherit them as an
  ownership check.
- `LICENSE` is LGPL-3.0. A future binary integration must retain the license,
  notices, corresponding source, and LGPL relinking/replacement rights. The
  repository also contains separately licensed dependencies listed in
  `CREDITS.md`; each selected component needs its own license review.

## Eendor integration and target suitability

Eendor's `recomp/gen_modules.py` and `recomp/build_recomp.ps1` support lifting a
Windows DLL as guest code and combining its entries/imports with the main guest
image. Its pinned playbook documents Goldberg's `steam_api.dll` as the module
used for offline LAN. That is a Windows-x86 guest-module route: the DLL is
translated into ARM64 guest code; it is not evidence that Goldberg's complete
Steam API emulator builds or runs natively on Android ARM64.

Goldberg's CMake selects Windows or generic Unix targets and rejects other
platforms, but that selection alone does not establish Android support. The
network code uses OS sockets plus interface enumeration, and the project has a
large protobuf dependency. Android NDK compilation, device multicast reception,
ABI compatibility, callbacks, and the game's actual lobby/P2P path all still
need isolated validation. No Android ARM64 build or multiplayer session is
claimed here.

## Implemented independent piece

`aoe2hd::network::LanDiscoverySocket` in this repository is a small POSIX UDP
multicast beacon transport, with a strict versioned packet codec and synthetic
tests. A beacon carries an ephemeral session token, build tag, game port, and
player counts. It carries no Steam ID, entitlement result, ticket, or account
identity. It is discovery only; it neither implements Goldberg's Steam API nor
creates/join game lobbies or forwards game packets. The caller must retain the
game's legitimate ownership/session gate before joining a result.

On Android, the app must hold the Wi-Fi multicast lock while listening and
provide the necessary network permissions. The device path still needs a
two-device test on the same Wi-Fi network. Future work can connect this
discovery transport to a verified game session after the app has an
ownership-preserving Steam API path; it must not treat a beacon as proof of
identity or entitlement.
