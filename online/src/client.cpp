// Online play: the client of the Skate 2 Rust port's dedicated server (skate2-net `client.rs`). See client.hpp.
#include "skate3/online/client.hpp"

#include "skate3/online/codec.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <thread>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace skate3::online {

namespace {

constexpr Duration connect_retry = std::chrono::milliseconds(250);
constexpr Duration connect_timeout = std::chrono::seconds(8);
constexpr Duration ping_interval = std::chrono::seconds(1);
// While the game loads, how long the thread lets pass without a replay frame or Busy from the game before it says
// Busy itself, and for how long after the load began it does so.
constexpr Duration loading_busy_interval = std::chrono::milliseconds(250);
constexpr Duration loading_busy_limit = std::chrono::seconds(30);
// ==== custom items ==== an owner's uploads: 1 MiB a second (the server takes 2 MiB a second, 8 MiB at once), at most 256 KiB at
// once, and none while 96 reliable fragments (about 96 KB) are in flight, so the game's own messages never queue behind much item data.
constexpr double upload_rate = 1024.0 * 1024.0;
constexpr double upload_burst = 256.0 * 1024.0;
constexpr std::size_t upload_in_flight = 96;

Duration since(TimePoint now, TimePoint then) {
    return now > then ? now - then : Duration::zero();
}

std::uint64_t micros(Duration duration) {
    return std::uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(duration).count());
}

std::uint32_t read_u32(ByteSpan bytes, std::size_t at) {
    return std::uint32_t(bytes[at]) | (std::uint32_t(bytes[at + 1]) << 8) | (std::uint32_t(bytes[at + 2]) << 16) | (std::uint32_t(bytes[at + 3]) << 24);
}

std::uint64_t read_u64(ByteSpan bytes, std::size_t at) {
    return std::uint64_t(read_u32(bytes, at)) | (std::uint64_t(read_u32(bytes, at + 4)) << 32);
}

} // namespace

ClientCore::ClientCore(std::uint64_t nonce, std::string_view nickname, std::string_view game_version, std::span<const hardware::HardwareId> hardware,
                       const Build& build, TimePoint now, bool ask_items)
    : build_(build), hello_(client_message::hello(nickname, game_version, hardware)), nonce_(nonce), next_attempt_(now), deadline_(now + connect_timeout), epoch_(now),
      ask_items_(ask_items) {
    handshake_ = Handshake::create();
    if (!handshake_) {
        state_ = State::Closed;
        ClientEvent event;
        event.kind = ClientEvent::Kind::Disconnected;
        event.disconnect = Disconnect{Disconnect::Kind::Network, 0, "no system random source"};
        events_.push_back(std::move(event));
    }
}

std::vector<ClientEvent> ClientCore::take_events() {
    return std::exchange(events_, {});
}

std::vector<Bytes> ClientCore::take_outgoing() {
    return std::exchange(outgoing_, {});
}

void ClientCore::close(Disconnect reason) {
    if (closed()) return;
    state_ = State::Closed;
    ClientEvent event;
    event.kind = ClientEvent::Kind::Disconnected;
    event.disconnect = std::move(reason);
    events_.push_back(std::move(event));
}

void ClientCore::disconnect() {
    if (state_ == State::Connected && endpoint_) {
        for (int i = 0; i < 3; ++i)
            if (auto datagram = endpoint_->disconnect_datagram(leave::QUIT)) outgoing_.push_back(std::move(*datagram));
    }
    state_ = State::Closed;
}

void ClientCore::send(ByteSpan message) {
    if (state_ == State::Connected) endpoint_->send_reliable(message);
}

void ClientCore::send_frames(const std::vector<NetFrame>& frames) {
    if (state_ != State::Connected) return;
    const auto run = own_frames_.encode(frames);
    if (!run) return;
    Bytes message = client_message::frames(*run);
    // A run coded whole (no acknowledged baseline yet) may not fit a datagram.
    if (message.size() > MAX_UNRELIABLE) endpoint_->send_reliable(message);
    else endpoint_->send_unreliable(std::move(message));
}

std::optional<std::uint64_t> ClientCore::user_of(std::uint8_t slot) const {
    for (const auto& [user_id, held] : slots_)
        if (held == slot) return user_id;
    return std::nullopt;
}

void ClientCore::receive(ByteSpan datagram, TimePoint now) {
    const auto header = read_header(datagram);
    if (!header) return;
    const ByteSpan body = datagram.subspan(4);
    if (state_ == State::Connecting && header->kind == kind::ACCEPT) {
        // nonce u64, connection u32, the server's handshake key, its build proof.
        if (body.size() < 8 + 4 + KEY_BYTES + PROOF_BYTES) return;
        const std::uint64_t answer = read_u64(body, 0);
        const std::uint32_t connection = read_u32(body, 8);
        Key32 server;
        std::copy_n(body.begin() + 12, KEY_BYTES, server.begin());
        const ByteSpan proof = body.subspan(12 + KEY_BYTES, PROOF_BYTES);
        // Only a server of this build can prove itself, and only to this connect.
        if (answer != nonce_ || !build_.verify_accept(answer, connection, handshake_->public_key(), server, proof)) return;
        auto session = Session::client(build_, *handshake_, server, answer, connection);
        if (!session) return;
        // ==== custom items ==== the grant after the proof (asked for only; an older server sends none)
        if (ask_items_) grant_ = items::read_grant(body.subspan(12 + KEY_BYTES + PROOF_BYTES));
        if (grant_ && !grant_->items()) grant_.reset();
        endpoint_ = std::make_unique<Endpoint>(connection, std::move(*session), now);
        endpoint_->send_reliable(hello_);
        state_ = State::Connected;
    } else if (state_ == State::Connecting && header->kind == kind::REJECT) {
        if (body.size() < 9) return;
        if (read_u64(body, 0) == nonce_) close(Disconnect{Disconnect::Kind::Refused, body[8], {}});
    } else if (state_ == State::Connected && header->kind == kind::DATA) {
        if (body.size() < 4 || read_u32(body, 0) != endpoint_->connection()) return;
        switch (endpoint_->receive_datagram(datagram, now)) {
        case Endpoint::Receive::Taken: drain(now); break;
        case Endpoint::Receive::Dropped: break;
        case Endpoint::Receive::Broken: close(Disconnect{Disconnect::Kind::Closed, leave::LOST_CONNECTION, {}}); break;
        }
    } else if (state_ == State::Connected && header->kind == kind::DISCONNECT) {
        if (body.size() < 4 || read_u32(body, 0) != endpoint_->connection()) return;
        if (const auto reason = endpoint_->open_disconnect(datagram)) close(Disconnect{Disconnect::Kind::Closed, *reason, {}});
    }
}

void ClientCore::drain(TimePoint now) {
    for (;;) {
        if (state_ != State::Connected) return;
        bool reliable = true;
        std::optional<Bytes> bytes = endpoint_->take_reliable();
        if (!bytes) {
            bytes = endpoint_->take_unreliable();
            reliable = false;
        }
        if (!bytes) return;
        // ==== custom items ==== on a connection granted them (on any other the tag is an unknown message, as before)
        if (grant_ && items::is_item_message(*bytes)) {
            if (!reliable) continue; // the server sends them reliably only
            try {
                ClientEvent event;
                event.kind = ClientEvent::Kind::Item;
                event.item = items::decode_server_item_message(*bytes);
                events_.push_back(std::move(event));
            } catch (const DecodeError&) {
                close(Disconnect{Disconnect::Kind::Closed, leave::LOST_CONNECTION, {}});
                return;
            }
            continue;
        }
        auto message = decode_server_message(*bytes);
        if (!message) {
            if (reliable) {
                close(Disconnect{Disconnect::Kind::Closed, leave::LOST_CONNECTION, {}});
                return;
            }
            continue;
        }
        handle(std::move(*message), now);
    }
}

void ClientCore::handle(ServerMessage message, TimePoint now) {
    using Kind = ServerMessage::Kind;
    switch (message.kind) {
    case Kind::Welcome: {
        signed_in_ = true;
        ClientEvent event;
        event.kind = ClientEvent::Kind::SignedIn;
        event.user_id = message.user_id;
        event.grant = grant_;
        events_.push_back(std::move(event));
        return;
    }
    case Kind::Refused: close(Disconnect{Disconnect::Kind::Refused, message.code, {}}); return;
    case Kind::RemoteFrames: {
        const auto user_id = user_of(message.slot);
        if (!user_id) return;
        FrameReceiver& receiver = remote_frames_[*user_id];
        std::optional<std::vector<QuantFrame>> decoded;
        try {
            decoded = receiver.decode(message.run);
        } catch (const DecodeError&) {
            return;
        }
        if (!decoded) return;
        for (std::size_t index = 0; index < decoded->size(); ++index) {
            ClientEvent event;
            event.kind = ClientEvent::Kind::Frame;
            event.user_id = *user_id;
            event.frame = receiver.complete((*decoded)[index]);
            event.run_end = index + 1 == decoded->size();
            events_.push_back(std::move(event));
        }
        return;
    }
    case Kind::Facts: {
        const auto user_id = user_of(message.slot);
        if (!user_id) return;
        ClientEvent event;
        event.kind = ClientEvent::Kind::Facts;
        event.user_id = *user_id;
        event.message = std::move(message);
        events_.push_back(std::move(event));
        return;
    }
    case Kind::FrameAck: own_frames_.acknowledge(message.latest, message.mask); return;
    case Kind::Pong: {
        const std::uint64_t elapsed = micros(since(now, epoch_));
        rtt_ = std::chrono::duration_cast<Duration>(std::chrono::microseconds(elapsed > message.value ? elapsed - message.value : 0));
        return;
    }
    case Kind::Kicked: uploads_.clear(); break; // out of its game: the server ended its uploads
    case Kind::GameJoined:
        uploads_.clear();
        slots_.clear();
        for (const PlayerInfo& player : message.players) slots_[player.user_id] = player.slot;
        remote_frames_.clear();
        acks_sent_.clear();
        own_frames_.reset();
        break;
    case Kind::PlayerJoin:
        if (!message.players.empty()) {
            slots_[message.players[0].user_id] = message.players[0].slot;
            remote_frames_.erase(message.players[0].user_id);
        }
        break;
    case Kind::PlayerLeave:
        slots_.erase(message.user_id);
        remote_frames_.erase(message.user_id);
        acks_sent_.erase(message.user_id);
        break;
    default: break;
    }
    ClientEvent event;
    event.kind = ClientEvent::Kind::Message;
    event.message = std::move(message);
    events_.push_back(std::move(event));
}

void ClientCore::update(TimePoint now) {
    if (state_ == State::Connecting) {
        if (now >= deadline_) {
            close(Disconnect{Disconnect::Kind::Unreachable, 0, {}});
        } else if (now >= next_attempt_) {
            next_attempt_ = now + connect_retry;
            const Key32& key = handshake_->public_key();
            Bytes connect = connect_datagram(nonce_, key, build_.connect_proof(nonce_, key));
            if (ask_items_) { // ==== custom items ==== asked after the proof (a server without them reads up to the proof only)
                const Bytes ask = items::connect_extension(items::FEATURE_ITEMS);
                connect.insert(connect.end(), ask.begin(), ask.end());
            }
            outgoing_.push_back(std::move(connect));
        }
        return;
    }
    if (state_ != State::Connected) return;
    if (endpoint_->timed_out(now)) {
        close(Disconnect{Disconnect::Kind::TimedOut, 0, {}});
        return;
    }
    std::vector<client_message::FrameAckEntry> acks;
    for (const auto& [user_id, receiver] : remote_frames_) {
        const auto ack = receiver.ack();
        const auto slot = slots_.find(user_id);
        if (!ack || slot == slots_.end()) continue;
        const auto sent = acks_sent_.find(user_id);
        if (sent == acks_sent_.end() || sent->second != *ack) {
            acks_sent_[user_id] = *ack;
            acks.push_back({slot->second, ack->first, ack->second});
        }
    }
    if (!acks.empty()) endpoint_->send_deferred(client_message::frame_acks(acks), now);
    send_uploads(now);
    if (signed_in_ && (!last_ping_ || since(now, *last_ping_) >= ping_interval)) {
        last_ping_ = now;
        endpoint_->send_unreliable(client_message::ping(micros(since(now, epoch_))));
    }
    for (Bytes& datagram : endpoint_->poll(now)) outgoing_.push_back(std::move(datagram));
}

void ClientCore::upload_item(const items::Hash& hash, std::shared_ptr<const Bytes> data) {
    if (!grant_ || !data || data->empty() || data->size() > grant_->max_item) return;
    for (const Upload& upload : uploads_)
        if (upload.hash == hash) return; // asked again: the one going on serves it
    uploads_.push_back(Upload{hash, std::move(data), 0});
}

void ClientCore::send_uploads(TimePoint now) {
    if (uploads_.empty() || !grant_ || state_ != State::Connected) {
        upload_clock_.reset();
        return;
    }
    if (upload_clock_) upload_tokens_ = std::min(upload_burst, upload_tokens_ + std::chrono::duration<double>(since(now, *upload_clock_)).count() * upload_rate);
    upload_clock_ = now;
    const std::size_t chunk = std::max<std::size_t>(1, std::min<std::size_t>(grant_->chunk, items::CHUNK));
    while (!uploads_.empty() && endpoint_->unacknowledged() < upload_in_flight) {
        Upload upload = std::move(uploads_.front());
        uploads_.pop_front();
        const std::size_t n = std::min(chunk, upload.data->size() - upload.offset);
        if (upload_tokens_ < double(n)) {
            uploads_.push_front(std::move(upload));
            break;
        }
        upload_tokens_ -= double(n);
        endpoint_->send_reliable(items::chunk_message(upload.hash, static_cast<std::uint32_t>(upload.offset), ByteSpan(upload.data->data() + upload.offset, n)));
        upload.offset += n;
        if (upload.offset < upload.data->size()) uploads_.push_back(std::move(upload)); // round robin: every upload moves on
    }
}

// ---- The thread ----

struct Client::Shared {
    struct Command {
        enum class Kind { Send, Tick, Loading, Shutdown, Upload, CancelUploads } kind = Kind::Send;
        std::vector<Bytes> messages;
        std::vector<NetFrame> frames;
        bool loading = false;
        items::Hash hash{};                 // Upload
        std::shared_ptr<const Bytes> item;  // Upload
    };
    std::mutex mutex;
    std::vector<Command> commands;
    std::vector<ClientEvent> events;
    std::atomic<double> rtt_ms{-1.0};
    TransportStats stats;
    std::thread thread;
#ifdef _WIN32
    HANDLE wake = nullptr;
#endif

    void push(Command command) {
        {
            const std::lock_guard lock(mutex);
            commands.push_back(std::move(command));
        }
#ifdef _WIN32
        if (wake) SetEvent(wake);
#endif
    }
    void emit(ClientEvent event) {
        const std::lock_guard lock(mutex);
        events.push_back(std::move(event));
    }
    void fail(std::string text) {
        ClientEvent event;
        event.kind = ClientEvent::Kind::Disconnected;
        event.disconnect = Disconnect{Disconnect::Kind::Network, 0, std::move(text)};
        emit(std::move(event));
    }
};

namespace {

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket no_socket = INVALID_SOCKET;
void close_socket(Socket socket) { closesocket(socket); }
#else
using Socket = int;
constexpr Socket no_socket = -1;
void close_socket(Socket socket) { ::close(socket); }
#endif

// "host:port", or a host at the default port, as an IPv4 UDP socket connected to it.
Socket open_socket(const std::string& server, std::string& error) {
    std::string host = server;
    std::string port = std::to_string(DEFAULT_PORT);
    if (const auto colon = server.rfind(':'); colon != std::string::npos) {
        const std::string tail = server.substr(colon + 1);
        const bool digits = !tail.empty() && tail.size() <= 5 && tail.find_first_not_of("0123456789") == std::string::npos;
        if (digits && std::stoul(tail) <= 65535) {
            host = server.substr(0, colon);
            port = tail;
        }
    }
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    addrinfo* found = nullptr;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &found) != 0 || !found) {
        error = server + ": the address could not be resolved";
        return no_socket;
    }
    const Socket socket = ::socket(found->ai_family, found->ai_socktype, found->ai_protocol);
    if (socket == no_socket) {
        freeaddrinfo(found);
        error = "no socket";
        return no_socket;
    }
    const int connected = ::connect(socket, found->ai_addr, static_cast<int>(found->ai_addrlen));
    freeaddrinfo(found);
    if (connected != 0) {
        close_socket(socket);
        error = server + ": no route";
        return no_socket;
    }
    return socket;
}

void run_client(const std::shared_ptr<Client::Shared>& shared, const std::string& server, const std::string& nickname, const std::string& game_version, const Build& build,
                bool ask_items, std::optional<Build> fallback);

} // namespace

Client::Client(std::string server, std::string nickname, std::string game_version, const Build& build, bool ask_items, std::optional<Build> fallback)
    : shared_(std::make_shared<Shared>()) {
#ifdef _WIN32
    shared_->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
#endif
    shared_->thread = std::thread([shared = shared_, server = std::move(server), nickname = std::move(nickname), game_version = std::move(game_version), build, ask_items,
                                  fallback] {
        run_client(shared, server, nickname, game_version, build, ask_items, fallback);
    });
}

Client::~Client() {
    Shared::Command command;
    command.kind = Shared::Command::Kind::Shutdown;
    shared_->push(std::move(command));
    if (shared_->thread.joinable()) shared_->thread.join();
#ifdef _WIN32
    if (shared_->wake) CloseHandle(shared_->wake);
    shared_->wake = nullptr;
#endif
}

void Client::send(Bytes message) {
    Shared::Command command;
    command.kind = Shared::Command::Kind::Send;
    command.messages.push_back(std::move(message));
    shared_->push(std::move(command));
}

void Client::send_tick(std::vector<Bytes> messages, std::vector<NetFrame> frames) {
    Shared::Command command;
    command.kind = Shared::Command::Kind::Tick;
    command.messages = std::move(messages);
    command.frames = std::move(frames);
    shared_->push(std::move(command));
}

void Client::set_loading(bool loading) {
    Shared::Command command;
    command.kind = Shared::Command::Kind::Loading;
    command.loading = loading;
    shared_->push(std::move(command));
}

void Client::upload_item(const items::Hash& hash, std::shared_ptr<const Bytes> data) {
    Shared::Command command;
    command.kind = Shared::Command::Kind::Upload;
    command.hash = hash;
    command.item = std::move(data);
    shared_->push(std::move(command));
}

void Client::cancel_uploads() {
    Shared::Command command;
    command.kind = Shared::Command::Kind::CancelUploads;
    shared_->push(std::move(command));
}

std::vector<ClientEvent> Client::poll() {
    const std::lock_guard lock(shared_->mutex);
    return std::exchange(shared_->events, {});
}

double Client::rtt_ms() const {
    return shared_->rtt_ms.load();
}

TransportStats Client::stats() const {
    const std::lock_guard lock(shared_->mutex);
    return shared_->stats;
}

namespace {

void run_client(const std::shared_ptr<Client::Shared>& shared, const std::string& server, const std::string& nickname, const std::string& game_version, const Build& build,
                bool ask_items, std::optional<Build> fallback) {
    set_wire_version(PROTOCOL_VERSION);
    using Command = Client::Shared::Command;
#ifdef _WIN32
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        shared->fail("the network could not be started");
        return;
    }
#endif
    std::string error;
    const Socket socket = open_socket(server, error);
    // Waits for the game's Shutdown, so it can read why the connection ended.
    const auto linger = [&shared] {
        for (;;) {
            {
                const std::lock_guard lock(shared->mutex);
                for (const Command& command : shared->commands)
                    if (command.kind == Command::Kind::Shutdown) return;
                shared->commands.clear();
            }
#ifdef _WIN32
            WaitForSingleObject(shared->wake, 50);
#else
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
#endif
        }
    };
    if (socket == no_socket) {
        shared->fail(error);
        linger();
#ifdef _WIN32
        WSACleanup();
#endif
        return;
    }
#ifdef _WIN32
    const WSAEVENT readable = WSACreateEvent();
    WSAEventSelect(socket, readable, FD_READ); // also makes the socket non-blocking
#else
    fcntl(socket, F_SETFL, fcntl(socket, F_GETFL, 0) | O_NONBLOCK);
#endif
    std::uint64_t nonce = 0x5eed;
    {
        std::array<std::uint8_t, 8> bytes{};
        if (random_bytes(bytes))
            for (const std::uint8_t byte : bytes) nonce = (nonce << 8) | byte;
        nonce |= 1;
    }
    std::optional<ClientCore> core;
    core.emplace(nonce, nickname, game_version, hardware::local(), build, Clock::now(), ask_items);
    std::array<std::uint8_t, 2048> buffer;
    std::optional<TimePoint> loading;
    TimePoint alive_sent = Clock::now();
    bool shutdown = false;
    while (!shutdown) {
        std::vector<Command> commands;
        {
            const std::lock_guard lock(shared->mutex);
            commands.swap(shared->commands);
        }
        for (Command& command : commands) {
            switch (command.kind) {
            case Command::Kind::Send:
                for (const Bytes& message : command.messages) {
                    if (message.size() == 1 && message[0] == 17) alive_sent = Clock::now(); // Busy
                    core->send(message);
                }
                break;
            case Command::Kind::Tick:
                for (const Bytes& message : command.messages) core->send(message);
                if (!command.frames.empty()) {
                    alive_sent = Clock::now();
                    core->send_frames(command.frames);
                }
                break;
            case Command::Kind::Loading:
                if (command.loading) {
                    if (!loading) loading = Clock::now();
                } else {
                    loading.reset();
                }
                break;
            case Command::Kind::Shutdown: shutdown = true; break;
            case Command::Kind::Upload: core->upload_item(command.hash, std::move(command.item)); break;
            case Command::Kind::CancelUploads: core->cancel_uploads(); break;
            }
        }
        if (shutdown) {
            core->disconnect();
            for (const Bytes& datagram : core->take_outgoing()) ::send(socket, reinterpret_cast<const char*>(datagram.data()), static_cast<int>(datagram.size()), 0);
            break;
        }
#ifdef _WIN32
        WSANETWORKEVENTS network{};
        WSAEnumNetworkEvents(socket, readable, &network); // resets the event; the reads below drain the socket
#endif
        for (;;) {
            const auto length = ::recv(socket, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0);
            if (length > 0) {
                core->receive(ByteSpan(buffer.data(), static_cast<std::size_t>(length)), Clock::now());
                continue;
            }
            // Nothing waiting, or an ICMP port-unreachable from a datagram the server was not up for.
            break;
        }
        const TimePoint now = Clock::now();
        if (loading && since(now, *loading) < loading_busy_limit && since(now, alive_sent) >= loading_busy_interval) {
            core->send(client_message::busy());
            alive_sent = now;
        }
        core->update(Clock::now());
        for (const Bytes& datagram : core->take_outgoing()) ::send(socket, reinterpret_cast<const char*>(datagram.data()), static_cast<int>(datagram.size()), 0);
        auto events = core->take_events();
        // A 0.3.7 server refuses protocol 20 (refuse::VERSION) before anything is signed in: connect again once as that release.
        // shortcut: the 0.3.7 -> 0.3.8 switch-over build only (user 2026-12-16); remove with SKATE3_ONLINE_FALLBACK_RELEASE_VERSION.
        if (fallback && core->closed() && std::any_of(events.begin(), events.end(), [](const ClientEvent& e) {
                return e.kind == ClientEvent::Kind::Disconnected && e.disconnect.kind == Disconnect::Kind::Refused && e.disconnect.code == refuse::VERSION;
            })) {
            set_wire_version(19);
            core.emplace(nonce + 2, nickname, game_version, std::span<const hardware::HardwareId>{}, *fallback, Clock::now(), ask_items);
            fallback.reset();
            continue;
        }
        {
            const std::lock_guard lock(shared->mutex);
            for (ClientEvent& event : events) shared->events.push_back(std::move(event));
            shared->stats = core->stats();
        }
        if (const auto rtt = core->rtt()) shared->rtt_ms.store(std::chrono::duration<double, std::milli>(*rtt).count());
        if (core->closed()) {
            linger();
            break;
        }
#ifdef _WIN32
        const HANDLE handles[2] = {shared->wake, readable};
        WaitForMultipleObjects(2, handles, FALSE, 4);
#else
        pollfd descriptor{socket, POLLIN, 0};
        ::poll(&descriptor, 1, 2);
#endif
    }
#ifdef _WIN32
    WSACloseEvent(readable);
#endif
    close_socket(socket);
#ifdef _WIN32
    WSACleanup();
#endif
}

} // namespace

} // namespace skate3::online
