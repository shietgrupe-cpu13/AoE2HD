#include "aoe2hd/network/lan_discovery.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace aoe2hd::network {
namespace {
constexpr std::array<std::uint8_t, 4> kMagic{'A', '2', 'L', 'N'};
constexpr std::uint8_t kVersion = 1;

void write_u16(std::uint8_t* out, std::uint16_t value) noexcept {
    out[0] = static_cast<std::uint8_t>(value >> 8);
    out[1] = static_cast<std::uint8_t>(value);
}

void write_u32(std::uint8_t* out, std::uint32_t value) noexcept {
    out[0] = static_cast<std::uint8_t>(value >> 24);
    out[1] = static_cast<std::uint8_t>(value >> 16);
    out[2] = static_cast<std::uint8_t>(value >> 8);
    out[3] = static_cast<std::uint8_t>(value);
}

std::uint16_t read_u16(const std::uint8_t* in) noexcept {
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(in[0]) << 8) | in[1]);
}

std::uint32_t read_u32(const std::uint8_t* in) noexcept {
    return (static_cast<std::uint32_t>(in[0]) << 24) |
           (static_cast<std::uint32_t>(in[1]) << 16) |
           (static_cast<std::uint32_t>(in[2]) << 8) |
           static_cast<std::uint32_t>(in[3]);
}
} // namespace

bool encode_lan_beacon(const LanBeacon& beacon,
                       std::array<std::uint8_t, kLanBeaconSize>& out) noexcept {
    if (beacon.game_port == 0 || beacon.max_players == 0 || beacon.max_players > 8 ||
        beacon.players > beacon.max_players) {
        return false;
    }
    std::copy(kMagic.begin(), kMagic.end(), out.begin());
    out[4] = kVersion;
    out[5] = beacon.players;
    out[6] = beacon.max_players;
    out[7] = 0; // Reserved flags must stay zero until defined by a version bump.
    std::copy(beacon.session.begin(), beacon.session.end(), out.begin() + 8);
    write_u32(out.data() + 24, beacon.build_tag);
    write_u16(out.data() + 28, beacon.game_port);
    return true;
}

std::optional<LanBeacon> decode_lan_beacon(const std::uint8_t* data,
                                           std::size_t size) noexcept {
    if (data == nullptr || size != kLanBeaconSize ||
        !std::equal(kMagic.begin(), kMagic.end(), data) || data[4] != kVersion || data[7] != 0) {
        return std::nullopt;
    }
    LanBeacon beacon;
    beacon.players = data[5];
    beacon.max_players = data[6];
    std::copy(data + 8, data + 24, beacon.session.begin());
    beacon.build_tag = read_u32(data + 24);
    beacon.game_port = read_u16(data + 28);
    if (beacon.game_port == 0 || beacon.max_players == 0 || beacon.max_players > 8 ||
        beacon.players > beacon.max_players) {
        return std::nullopt;
    }
    return beacon;
}

LanDiscoverySocket::~LanDiscoverySocket() { close(); }

bool LanDiscoverySocket::open(std::uint16_t port, std::string_view group) noexcept {
    close();
    if (port == 0 || group.empty() || group.size() >= INET_ADDRSTRLEN) return false;
    char group_text[INET_ADDRSTRLEN]{};
    std::memcpy(group_text, group.data(), group.size());
    in_addr address{};
    if (inet_pton(AF_INET, group_text, &address) != 1 || !IN_MULTICAST(ntohl(address.s_addr))) {
        return false;
    }

    const int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return false;
    int reuse = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0) {
        ::close(fd);
        return false;
    }
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = htons(port);
    if (bind(fd, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) != 0) {
        ::close(fd);
        return false;
    }
    ip_mreq membership{};
    membership.imr_multiaddr = address;
    membership.imr_interface.s_addr = htonl(INADDR_ANY);
    if (setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &membership, sizeof(membership)) != 0) {
        ::close(fd);
        return false;
    }
    unsigned char ttl = 1;
    unsigned char loop = 1;
    (void)setsockopt(fd, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof(ttl));
    (void)setsockopt(fd, IPPROTO_IP, IP_MULTICAST_LOOP, &loop, sizeof(loop));
    socket_ = fd;
    std::memcpy(group_.data(), &address.s_addr, group_.size());
    port_ = port;
    return true;
}

void LanDiscoverySocket::close() noexcept {
    if (socket_ >= 0) {
        ip_mreq membership{};
        std::memcpy(&membership.imr_multiaddr.s_addr, group_.data(), group_.size());
        membership.imr_interface.s_addr = htonl(INADDR_ANY);
        (void)setsockopt(socket_, IPPROTO_IP, IP_DROP_MEMBERSHIP, &membership, sizeof(membership));
        ::close(socket_);
    }
    socket_ = -1;
    group_.fill(0);
    port_ = 0;
}

bool LanDiscoverySocket::announce(const LanBeacon& beacon) noexcept {
    if (socket_ < 0) return false;
    std::array<std::uint8_t, kLanBeaconSize> packet{};
    if (!encode_lan_beacon(beacon, packet)) return false;
    sockaddr_in destination{};
    destination.sin_family = AF_INET;
    std::memcpy(&destination.sin_addr.s_addr, group_.data(), group_.size());
    destination.sin_port = htons(port_);
    const auto sent = sendto(socket_, packet.data(), packet.size(), 0,
                             reinterpret_cast<const sockaddr*>(&destination), sizeof(destination));
    return sent == static_cast<ssize_t>(packet.size());
}

std::optional<LanPeer> LanDiscoverySocket::receive(int timeout_ms) noexcept {
    if (socket_ < 0 || timeout_ms < 0) return std::nullopt;
    pollfd wait{socket_, POLLIN, 0};
    int ready;
    do { ready = poll(&wait, 1, timeout_ms); } while (ready < 0 && errno == EINTR);
    if (ready <= 0 || (wait.revents & POLLIN) == 0) return std::nullopt;

    std::array<std::uint8_t, kLanBeaconSize + 1> packet{};
    sockaddr_in sender{};
    socklen_t sender_size = sizeof(sender);
    const auto count = recvfrom(socket_, packet.data(), packet.size(), 0,
                                reinterpret_cast<sockaddr*>(&sender), &sender_size);
    if (count != static_cast<ssize_t>(kLanBeaconSize)) return std::nullopt;
    const auto beacon = decode_lan_beacon(packet.data(), static_cast<std::size_t>(count));
    if (!beacon) return std::nullopt;
    LanPeer peer{*beacon, {}};
    std::memcpy(peer.ipv4.data(), &sender.sin_addr.s_addr, peer.ipv4.size());
    return peer;
}

} // namespace aoe2hd::network
