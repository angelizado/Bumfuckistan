// Online play: the connection layer (skate2-net `transport.rs`). See transport.hpp.
#include "skate3/online/transport.hpp"

#include "skate3/online/codec.hpp"
#include "skate3/online/protocol.hpp"

#include <algorithm>

namespace skate3::online {

namespace {

thread_local std::uint8_t g_wire_version = PROTOCOL_VERSION; // set_wire_version

constexpr std::uint32_t half_range = 1u << 31;
// The largest reliable message either side sends: a recipe with its header.
constexpr std::size_t largest_message = MAX_RECIPE + 1024;
constexpr Duration min_resend = std::chrono::milliseconds(40);
constexpr Duration max_resend = std::chrono::milliseconds(600);
constexpr std::size_t max_packets_per_poll = 64;
constexpr std::uint8_t chunk_reliable = 1;
constexpr std::uint8_t chunk_unreliable = 2;
constexpr std::uint8_t fragment_last = 1;

Writer write_header(std::uint8_t kind) {
    Writer writer;
    writer.u16(MAGIC);
    writer.u8(g_wire_version);
    writer.u8(kind);
    return writer;
}

Writer open_data(std::uint32_t connection, std::uint32_t ack) {
    Writer writer = write_header(kind::DATA);
    writer.u32(connection);
    writer.u32(ack);
    return writer;
}

Duration since(TimePoint now, TimePoint then) {
    return now > then ? now - then : Duration::zero();
}

} // namespace

void set_wire_version(std::uint8_t version) { g_wire_version = version; }
std::uint8_t wire_version() { return g_wire_version; }

std::optional<DatagramHeader> read_header(ByteSpan datagram) {
    if (datagram.size() < 4) return std::nullopt;
    if ((std::uint16_t(datagram[0]) | (std::uint16_t(datagram[1]) << 8)) != MAGIC) return std::nullopt;
    return DatagramHeader{datagram[2], datagram[3]};
}

Bytes connect_datagram(std::uint64_t nonce, const Key32& key, const std::array<std::uint8_t, PROOF_BYTES>& proof) {
    Writer writer = write_header(kind::CONNECT);
    writer.u64(nonce);
    writer.raw(key);
    writer.raw(proof);
    return writer.take();
}

Endpoint::Endpoint(std::uint32_t connection, Session session, TimePoint now) : connection_(connection), last_received_(now), last_sent_(now), session_(std::move(session)) {}

bool Endpoint::timed_out(TimePoint now) const {
    if (since(now, last_received_) >= TIMEOUT) return true;
    if (!pending_.empty() && pending_.front().first_sent && since(now, *pending_.front().first_sent) >= TIMEOUT) return true;
    return false;
}

void Endpoint::send_reliable(ByteSpan message) {
    if (message.empty()) {
        push_fragment({}, true);
        return;
    }
    for (std::size_t at = 0; at < message.size(); at += MAX_FRAGMENT) {
        const std::size_t take = std::min(MAX_FRAGMENT, message.size() - at);
        push_fragment(Bytes(message.begin() + std::ptrdiff_t(at), message.begin() + std::ptrdiff_t(at + take)), at + take == message.size());
    }
}

void Endpoint::push_fragment(Bytes data, bool last) {
    Pending pending;
    pending.id = next_id_++;
    pending.last = last;
    pending.data = std::move(data);
    pending_.push_back(std::move(pending));
}

bool Endpoint::send_unreliable(Bytes message) {
    if (message.size() > MAX_UNRELIABLE) return false;
    unreliable_out_.push_back(std::move(message));
    return true;
}

bool Endpoint::send_deferred(Bytes message, TimePoint now) {
    if (message.size() > MAX_UNRELIABLE) return false;
    deferred_out_.push_back(std::move(message));
    if (!deferred_since_) deferred_since_ = now;
    return true;
}

std::optional<Bytes> Endpoint::take_reliable() {
    if (reliable_in_.empty()) return std::nullopt;
    Bytes message = std::move(reliable_in_.front());
    reliable_in_.pop_front();
    return message;
}

std::optional<Bytes> Endpoint::take_unreliable() {
    if (unreliable_in_.empty()) return std::nullopt;
    Bytes message = std::move(unreliable_in_.front());
    unreliable_in_.pop_front();
    return message;
}

Endpoint::Receive Endpoint::receive_datagram(ByteSpan datagram, TimePoint now) {
    const auto plain = session_.open(datagram, CLEAR_BYTES);
    if (!plain) return Receive::Dropped;
    stats_.datagrams_received += 1;
    stats_.bytes_received += datagram.size();
    try {
        // A DATA datagram's plaintext body: ack u32, then chunks.
        Reader body(*plain);
        if (!acknowledge(body.u32(), now)) return Receive::Broken;
        while (!body.empty()) {
            const std::uint8_t chunk = body.u8();
            if (chunk == chunk_reliable) {
                const std::uint32_t id = body.u32();
                const std::uint8_t flags = body.u8();
                const std::size_t length = body.len(MAX_FRAGMENT);
                const auto data = body.raw(length);
                if (!ack_due_) ack_due_ = now;
                if (!receive_fragment(id, (flags & fragment_last) != 0, Bytes(data.begin(), data.end()))) return Receive::Broken;
            } else if (chunk == chunk_unreliable) {
                const std::size_t length = body.len(MAX_UNRELIABLE);
                const auto data = body.raw(length);
                unreliable_in_.emplace_back(data.begin(), data.end());
            } else {
                return Receive::Broken;
            }
        }
    } catch (const DecodeError&) {
        return Receive::Broken;
    }
    last_received_ = now;
    return Receive::Taken;
}

std::optional<Bytes> Endpoint::disconnect_datagram(std::uint8_t reason) {
    Writer writer = write_header(kind::DISCONNECT);
    writer.u32(connection_);
    writer.u8(reason);
    return session_.seal(writer.data(), CLEAR_BYTES);
}

std::optional<std::uint8_t> Endpoint::open_disconnect(ByteSpan datagram) {
    const auto plain = session_.open(datagram, CLEAR_BYTES);
    if (!plain || plain->empty()) return std::nullopt;
    return plain->front();
}

bool Endpoint::acknowledge(std::uint32_t ack, TimePoint now) {
    const std::uint32_t oldest = pending_.empty() ? next_id_ : pending_.front().id;
    const std::uint32_t newly = ack - oldest;
    if (newly > std::uint32_t(next_id_ - oldest)) {
        // Behind the oldest pending fragment is a late datagram; ahead of the next id is data that was never sent.
        return std::uint32_t(oldest - ack) < half_range;
    }
    for (std::uint32_t i = 0; i < newly && !pending_.empty(); ++i) {
        const Pending& pending = pending_.front();
        if (pending.sends == 1 && pending.sent_at) sample_rtt(since(now, *pending.sent_at));
        pending_.pop_front();
    }
    return true;
}

void Endpoint::sample_rtt(Duration sample) {
    const Duration difference = srtt_ > sample ? srtt_ - sample : sample - srtt_;
    rttvar_ = (rttvar_ * 3 + difference) / 4;
    srtt_ = (srtt_ * 7 + sample) / 8;
}

bool Endpoint::receive_fragment(std::uint32_t id, bool last, Bytes data) {
    const std::uint32_t offset = id - expected_;
    if (offset >= WINDOW) {
        // Behind the window is a resend of delivered data whose ack was lost.
        return std::uint32_t(expected_ - id) < half_range;
    }
    reordered_.try_emplace(id, Received{last, std::move(data)});
    for (auto it = reordered_.find(expected_); it != reordered_.end(); it = reordered_.find(expected_)) {
        Received received = std::move(it->second);
        reordered_.erase(it);
        ++expected_;
        if (assembling_.size() + received.data.size() > largest_message) return false;
        assembling_.insert(assembling_.end(), received.data.begin(), received.data.end());
        if (received.last) {
            reliable_in_.push_back(std::move(assembling_));
            assembling_.clear();
        }
    }
    return true;
}

Duration Endpoint::resend_interval() const {
    return std::clamp(srtt_ + rttvar_ * 4, min_resend, max_resend);
}

std::vector<Bytes> Endpoint::poll(TimePoint now) {
    const Duration resend = resend_interval();
    std::vector<Bytes> datagrams;
    std::optional<Writer> current;
    // The pending fragments are consecutive from the oldest unacknowledged one; the receiver buffers at most a
    // window of them.
    std::size_t index = 0;
    for (Pending& pending : pending_) {
        if (index++ >= WINDOW) break;
        const bool due = !pending.sent_at || since(now, *pending.sent_at) >= resend;
        if (!due) continue;
        const std::size_t size = 1 + 4 + 1 + 3 + pending.data.size();
        if (current && current->size() + size > MAX_PLAIN) {
            datagrams.push_back(current->take());
            current.reset();
            if (datagrams.size() >= max_packets_per_poll) break;
        }
        if (!current) current = open_data(connection_, expected_);
        current->u8(chunk_reliable);
        current->u32(pending.id);
        current->u8(pending.last ? fragment_last : 0);
        current->bytes(pending.data);
        if (pending.sent_at) stats_.resent_fragments += 1;
        if (!pending.first_sent) pending.first_sent = now;
        pending.sent_at = now;
        pending.sends += 1;
    }
    const bool deferred_due = deferred_since_ && since(now, *deferred_since_) >= ACK_DELAY;
    if (!deferred_out_.empty() && (current || !datagrams.empty() || !unreliable_out_.empty() || deferred_due)) {
        for (Bytes& message : deferred_out_) unreliable_out_.push_back(std::move(message));
        deferred_out_.clear();
        deferred_since_.reset();
    }
    while (!unreliable_out_.empty()) {
        Bytes message = std::move(unreliable_out_.front());
        unreliable_out_.pop_front();
        const std::size_t size = 1 + 3 + message.size();
        if (current && current->size() + size > MAX_PLAIN) {
            datagrams.push_back(current->take());
            current.reset();
        }
        if (datagrams.size() >= max_packets_per_poll) {
            unreliable_out_.clear();
            break;
        }
        if (!current) current = open_data(connection_, expected_);
        current->u8(chunk_unreliable);
        current->bytes(message);
    }
    if (current) datagrams.push_back(current->take());
    const bool ack_due = ack_due_ && since(now, *ack_due_) >= ACK_DELAY;
    if (datagrams.empty() && (ack_due || since(now, last_sent_) >= KEEPALIVE)) datagrams.push_back(open_data(connection_, expected_).take());
    std::vector<Bytes> sealed;
    sealed.reserve(datagrams.size());
    for (const Bytes& datagram : datagrams) {
        if (auto out = session_.seal(datagram, CLEAR_BYTES)) sealed.push_back(std::move(*out));
    }
    if (!sealed.empty()) {
        ack_due_.reset();
        last_sent_ = now;
        stats_.datagrams_sent += sealed.size();
        for (const Bytes& datagram : sealed) stats_.bytes_sent += datagram.size();
    }
    return sealed;
}

} // namespace skate3::online
