#include "aoe2hd/network/lan_discovery.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

using namespace aoe2hd::network;

int main() {
    LanDiscoverySocket socket;
    assert(!socket.open(0));
    assert(!socket.open(kLanDiscoveryPort, "127.0.0.1"));

    LanBeacon input{};
    for (std::size_t i = 0; i < input.session.size(); ++i)
        input.session[i] = static_cast<std::uint8_t>(i + 1);
    input.build_tag = 0x1234abcd;
    input.game_port = 2300;
    input.players = 3;
    input.max_players = 8;

    std::array<std::uint8_t, kLanBeaconSize> wire{};
    assert(encode_lan_beacon(input, wire));
    const auto decoded = decode_lan_beacon(wire.data(), wire.size());
    assert(decoded);
    assert(decoded->session == input.session);
    assert(decoded->build_tag == input.build_tag);
    assert(decoded->game_port == input.game_port);
    assert(decoded->players == input.players);
    assert(decoded->max_players == input.max_players);

    assert(!decode_lan_beacon(wire.data(), wire.size() - 1));
    assert(!decode_lan_beacon(nullptr, wire.size()));
    auto malformed = wire;
    malformed[0] ^= 0xff;
    assert(!decode_lan_beacon(malformed.data(), malformed.size()));
    malformed = wire;
    malformed[7] = 1;
    assert(!decode_lan_beacon(malformed.data(), malformed.size()));
    malformed = wire;
    malformed[6] = 2;
    assert(!decode_lan_beacon(malformed.data(), malformed.size()));

    input.players = 9;
    assert(!encode_lan_beacon(input, wire));
    input.players = 1;
    input.game_port = 0;
    assert(!encode_lan_beacon(input, wire));
    assert(!socket.announce(input));
}
