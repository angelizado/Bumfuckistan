#pragma once
// Online play: the game's side of the connection to the Skate 2 Rust port's dedicated server (skate2-net
// `client.rs`). ClientCore is the logic over datagrams; Client runs it on a UDP socket in its own thread, so neither
// a slow network nor the frame codec ever holds up a simulation tick.
#include "skate3/online/ce_items.hpp"
#include "skate3/online/frames.hpp"
#include "skate3/online/protocol.hpp"
#include "skate3/online/transport.hpp"

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace skate3::online {

// Why the connection ended.
struct Disconnect {
    enum class Kind {
        Unreachable, // the server never answered
        Refused,     // the server refused the connection (code: refuse::*)
        Closed,      // the server closed it (code: leave::*)
        TimedOut,    // no datagram arrived for TIMEOUT
        Network,     // the address could not be resolved or the socket failed (text)
    };
    Kind kind = Kind::Network;
    std::uint8_t code = 0;
    std::string text;
};

// What the game hears from the client.
struct ClientEvent {
    enum class Kind {
        SignedIn,     // user_id
        Disconnected, // disconnect
        Message,      // message
        Frame,        // user_id, frame, run_end: a remote player's replay frame, decoded
        Facts,        // user_id, message (tick, stint, notes, data): a remote player's challenge facts of one tick
        Item,         // item: a custom items message (ce_items.hpp), on a connection the server granted them
    };
    Kind kind = Kind::Message;
    std::uint64_t user_id = 0;
    Disconnect disconnect;
    ServerMessage message;
    NetFrame frame;
    bool run_end = false;
    std::optional<items::Grant> grant; // SignedIn: the custom items the server carries (none: an older server, or turned off)
    items::ServerItemMessage item;
};

// The client's logic over datagrams.
class ClientCore {
public:
    // ask_items: ask the server for custom items (ce_items.hpp) at connect; a server without them ignores the ask.
    // hardware: the IDs the sign-in carries (hardware::local() for a real connection; a 0.3.8 server takes none without).
    ClientCore(std::uint64_t nonce, std::string_view nickname, std::string_view game_version, std::span<const hardware::HardwareId> hardware,
               const Build& build, TimePoint now, bool ask_items = false);

    bool closed() const { return state_ == State::Closed; }
    bool connected() const { return state_ == State::Connected; }
    std::optional<Duration> rtt() const { return rtt_; } // the last ping's round trip
    TransportStats stats() const { return endpoint_ ? endpoint_->stats() : TransportStats(); }
    std::vector<ClientEvent> take_events();
    std::vector<Bytes> take_outgoing();

    void disconnect();                                      // ends the connection, telling the server
    void send(ByteSpan message);                            // an encoded client message, for reliable delivery
    void send_frames(const std::vector<NetFrame>& frames);  // a run of the player's frames
    void receive(ByteSpan datagram, TimePoint now);         // a datagram from the server
    void update(TimePoint now);                             // retries, acks, pings and the connection's datagrams
    // ==== custom items ==== what the server granted (none before the accept, or when it has none)
    const std::optional<items::Grant>& grant() const { return grant_; }
    // The server's ItemUpload answered: the item's bytes go out in chunks, paced (UPLOAD_RATE) and round robin with the other
    // uploads, never while much of the connection's reliable data is in flight. An item it was not granted for is not sent.
    void upload_item(const items::Hash& hash, std::shared_ptr<const Bytes> data);
    // Ends the uploads still going (the game left its game: the server ended them, and their chunks would only be ignored).
    void cancel_uploads() { uploads_.clear(); }
    std::size_t uploading() const { return uploads_.size(); }

private:
    enum class State { Connecting, Connected, Closed };
    void close(Disconnect reason);
    void drain(TimePoint now);
    void handle(ServerMessage message, TimePoint now);
    std::optional<std::uint64_t> user_of(std::uint8_t slot) const;

    State state_ = State::Connecting;
    Build build_;
    Bytes hello_;
    std::uint64_t nonce_ = 0;
    TimePoint next_attempt_;
    TimePoint deadline_;
    std::optional<Handshake> handshake_;
    std::unique_ptr<Endpoint> endpoint_;
    std::vector<ClientEvent> events_;
    std::vector<Bytes> outgoing_;
    FrameSender own_frames_;
    std::unordered_map<std::uint64_t, FrameReceiver> remote_frames_;
    std::unordered_map<std::uint64_t, std::uint8_t> slots_;
    std::unordered_map<std::uint64_t, std::pair<std::uint32_t, std::uint32_t>> acks_sent_;
    TimePoint epoch_;
    std::optional<TimePoint> last_ping_;
    std::optional<Duration> rtt_;
    bool signed_in_ = false;
    // ==== custom items ====
    bool ask_items_ = false;
    std::optional<items::Grant> grant_;
    struct Upload { items::Hash hash{}; std::shared_ptr<const Bytes> data; std::size_t offset = 0; };
    std::deque<Upload> uploads_;
    double upload_tokens_ = 0;
    std::optional<TimePoint> upload_clock_;
    void send_uploads(TimePoint now);
};

// A connection to the dedicated server on its own thread.
class Client {
public:
    // Starts connecting to `server` ("host:port", or a host at the default port) as `nickname`.
    // ask_items: ask for custom items at connect (ClientCore). fallback: when the server refuses this protocol version, connect
    // once more as the previous release (protocol 19, this build, no hardware IDs).
    // shortcut: the 0.3.7 -> 0.3.8 switch-over build only (user 2026-12-16); remove with SKATE3_ONLINE_FALLBACK_RELEASE_VERSION.
    Client(std::string server, std::string nickname, std::string game_version, const Build& build, bool ask_items = false,
           std::optional<Build> fallback = std::nullopt);
    ~Client(); // tells the server and joins the thread
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    void send(Bytes message); // an encoded client message, reliable
    // Reliable messages, then a run of replay frames: one datagram where they fit.
    void send_tick(std::vector<Bytes> messages, std::vector<NetFrame> frames);
    // Whether the game is loading: meanwhile the thread says Busy for it whenever the game has said nothing for a
    // while (the server drops a member silent for two seconds).
    void set_loading(bool loading);
    // ==== custom items ==== (ClientCore::upload_item / cancel_uploads)
    void upload_item(const items::Hash& hash, std::shared_ptr<const Bytes> data);
    void cancel_uploads();
    std::vector<ClientEvent> poll(); // everything heard since the last call
    // The last ping's round trip in milliseconds, or a negative value before one.
    double rtt_ms() const;
    TransportStats stats() const;

    struct Shared; // the thread's side (client.cpp)

private:
    std::shared_ptr<Shared> shared_;
};

} // namespace skate3::online
