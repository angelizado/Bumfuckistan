#pragma once
// Online play: the connection layer under the protocol (skate2-net `transport.rs`): datagrams of at most 1200
// bytes, sealed once the handshake has agreed the connection's keys (crypto.hpp), a reliable channel delivered
// exactly once and in order (cumulative acks and resends), and an unreliable channel for the replay frames.
#include "skate3/online/crypto.hpp"

#include <chrono>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <vector>

namespace skate3::online {

using Clock = std::chrono::steady_clock;
using TimePoint = Clock::time_point;
using Duration = Clock::duration;

inline constexpr std::uint16_t MAGIC = 0x5332;        // identifies the protocol at the start of every datagram
inline constexpr std::uint8_t PROTOCOL_VERSION = 20;  // a mismatch refuses the connection (20: the Rust port's 0.3.8, hardware IDs in Hello; 19 was 0.3.7)
inline constexpr std::size_t MAX_DATAGRAM = 1200;
inline constexpr std::size_t MAX_FRAGMENT = 1000;     // the largest reliable fragment; longer messages are split
inline constexpr std::size_t TRANSPORT_HEADER_BYTES = 12;
inline constexpr std::size_t MAX_PLAIN = MAX_DATAGRAM - SEAL_BYTES; // the room of a datagram before it is sealed
inline constexpr std::size_t MAX_UNRELIABLE = MAX_PLAIN - TRANSPORT_HEADER_BYTES - 4;
inline constexpr std::uint32_t WINDOW = 512;          // reliable fragments in flight, and the receiver's reorder window
inline constexpr std::size_t CLEAR_BYTES = 8;         // of a sealed datagram: magic, version, kind and connection
inline constexpr std::uint16_t DEFAULT_PORT = 32082;

inline constexpr Duration TIMEOUT = std::chrono::seconds(10);          // silence after which a connection is lost
inline constexpr Duration KEEPALIVE = std::chrono::milliseconds(250);  // idle time after which an empty datagram goes
inline constexpr Duration ACK_DELAY = std::chrono::milliseconds(60);   // how long an acknowledgement waits for a ride

// Datagram kinds.
namespace kind {
inline constexpr std::uint8_t CONNECT = 0;    // client: nonce u64, the client's handshake key, its build proof
inline constexpr std::uint8_t ACCEPT = 1;     // server: nonce u64, connection u32, the server's key, its build proof
inline constexpr std::uint8_t REJECT = 2;     // server: nonce u64, reason u8
inline constexpr std::uint8_t DATA = 3;       // either: connection u32, then sealed: ack u32 and chunks
inline constexpr std::uint8_t DISCONNECT = 4; // either: connection u32, then sealed: reason u8
} // namespace kind

struct DatagramHeader {
    std::uint8_t version = 0;
    std::uint8_t kind = 0;
};

// A datagram's version and kind; nullopt for anything that is not this protocol's. The body starts at byte 4.
std::optional<DatagramHeader> read_header(ByteSpan datagram);
// The protocol version the datagrams this thread writes carry (PROTOCOL_VERSION unless set). 19 only for a 0.3.7 server:
// shortcut: the 0.3.7 -> 0.3.8 switch-over build only (user 2026-12-16); remove with SKATE3_ONLINE_FALLBACK_RELEASE_VERSION.
void set_wire_version(std::uint8_t version);
std::uint8_t wire_version();
Bytes connect_datagram(std::uint64_t nonce, const Key32& key, const std::array<std::uint8_t, PROOF_BYTES>& proof);

struct TransportStats {
    std::uint64_t datagrams_sent = 0;
    std::uint64_t datagrams_received = 0;
    std::uint64_t bytes_sent = 0;
    std::uint64_t bytes_received = 0;
    std::uint64_t resent_fragments = 0;
};

// One side of an established connection.
class Endpoint {
public:
    Endpoint(std::uint32_t connection, Session session, TimePoint now);

    std::uint32_t connection() const { return connection_; }
    const TransportStats& stats() const { return stats_; }
    Duration rtt() const { return srtt_; }
    std::size_t unacknowledged() const { return pending_.size(); }
    // Whether the peer is gone: silent for TIMEOUT, or taking none of the reliable data sent that long ago.
    bool timed_out(TimePoint now) const;

    void send_reliable(ByteSpan message);            // exactly once, in order
    bool send_unreliable(Bytes message);             // may be lost; false when it cannot fit one datagram
    bool send_deferred(Bytes message, TimePoint now); // rides on the next datagram, or goes alone after ACK_DELAY
    std::optional<Bytes> take_reliable();
    std::optional<Bytes> take_unreliable();

    enum class Receive { Dropped, Taken, Broken };
    // A sealed DATA datagram from the peer: Dropped when it does not open (not this connection's, altered or
    // replayed), Broken for a malformed body (the caller ends the connection).
    Receive receive_datagram(ByteSpan datagram, TimePoint now);
    // The sealed DISCONNECT datagram telling the peer why the connection ends.
    std::optional<Bytes> disconnect_datagram(std::uint8_t reason);
    // The reason a sealed DISCONNECT datagram from the peer gives; nullopt for one that does not open.
    std::optional<std::uint8_t> open_disconnect(ByteSpan datagram);
    // The datagrams due now: new and expired reliable fragments, queued unreliable messages, and an acknowledgement
    // or keepalive when nothing else would carry one.
    std::vector<Bytes> poll(TimePoint now);

private:
    struct Pending {
        std::uint32_t id;
        bool last;
        Bytes data;
        std::optional<TimePoint> first_sent;
        std::optional<TimePoint> sent_at;
        std::uint32_t sends = 0;
    };
    struct Received {
        bool last;
        Bytes data;
    };

    void push_fragment(Bytes data, bool last);
    bool acknowledge(std::uint32_t ack, TimePoint now);
    bool receive_fragment(std::uint32_t id, bool last, Bytes data);
    void sample_rtt(Duration sample);
    Duration resend_interval() const;

    std::uint32_t connection_;
    std::uint32_t next_id_ = 0;
    std::deque<Pending> pending_;
    std::uint32_t expected_ = 0;
    std::map<std::uint32_t, Received> reordered_;
    Bytes assembling_;
    std::deque<Bytes> reliable_in_;
    std::deque<Bytes> unreliable_out_;
    std::deque<Bytes> deferred_out_; // unreliable messages that ride on the next datagram sent
    std::optional<TimePoint> deferred_since_;
    std::deque<Bytes> unreliable_in_;
    std::optional<TimePoint> ack_due_; // since when a received reliable fragment waits for its acknowledgement
    Duration srtt_ = std::chrono::milliseconds(100);
    Duration rttvar_ = std::chrono::milliseconds(50);
    TimePoint last_received_;
    TimePoint last_sent_;
    TransportStats stats_;
    Session session_;
};

} // namespace skate3::online
