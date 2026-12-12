#ifndef AOE2HD_NETWORK_LAN_DISCOVERY_HPP
#define AOE2HD_NETWORK_LAN_DISCOVERY_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace aoe2hd::network {

// A small LAN presence datagram. It contains no account, license, or peer
// authentication claims; joining a discovered session still requires the
// game's normal ownership and session checks.
struct LanBeacon {
    std::array<std::uint8_t, 16> session{};
    std::uint32_t build_tag{};
    std::uint16_t game_port{};
    std::uint8_t players{};
    std::uint8_t max_players{};
};

constexpr std::size_t kLanBeaconSize = 30;
constexpr std::uint16_t kLanDiscoveryPort = 43211;
constexpr std::string_view kLanDiscoveryGroup = "239.255.42.99";

bool encode_lan_beacon(const LanBeacon& beacon,
                       std::array<std::uint8_t, kLanBeaconSize>& out) noexcept;
std::optional<LanBeacon> decode_lan_beacon(const std::uint8_t* data,
                                           std::size_t size) noexcept;

struct LanPeer {
    LanBeacon beacon;
    std::array<std::uint8_t, 4> ipv4{};
};

// IPv4 multicast discovery for Android and other POSIX hosts. Android callers
// must hold a Wi-Fi multicast lock while receiving. This transport advertises
// only; it does not implement Steam identity, ownership, or game matchmaking.
class LanDiscoverySocket {
public:
    LanDiscoverySocket() noexcept = default;
    ~LanDiscoverySocket();
    LanDiscoverySocket(const LanDiscoverySocket&) = delete;
    LanDiscoverySocket& operator=(const LanDiscoverySocket&) = delete;

    bool open(std::uint16_t port = kLanDiscoveryPort,
              std::string_view multicast_group = kLanDiscoveryGroup) noexcept;
    void close() noexcept;
    bool announce(const LanBeacon& beacon) noexcept;
    std::optional<LanPeer> receive(int timeout_ms) noexcept;

private:
    int socket_{-1};
    std::array<std::uint8_t, 4> group_{};
    std::uint16_t port_{};
};

} // namespace aoe2hd::network

#endif
