// Online play's wire layer (online/): the primitives against their RFCs' test vectors, the codecs' round trips, the
// replay-frame coder under loss, and two transport endpoints over a lossy link. The interoperability check against
// the Rust server itself is skate3_online_probe (research/ONLINE.md).
#include "skate3/online/audio_record.hpp"
#include "skate3/online/spectate_cycle.hpp"
#include "skate3/online/ce_items.hpp"
#include "skate3/online/client.hpp"
#include "skate3/online/codec.hpp"
#include "skate3/online/crypto.hpp"
#include "skate3/online/demo_owner.hpp"
#include "skate3/online/facts.hpp"
#include "skate3/online/frames.hpp"
#include "skate3/online/protocol.hpp"
#include "skate3/online/range.hpp"
#include "skate3/online/remote_look.hpp"
#include "skate3/online/transport.hpp"

#include <algorithm>
#include <array>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace skate3::online;

int failures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

Bytes unhex(std::string_view hex) {
    Bytes out;
    const auto digit = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2) out.push_back(std::uint8_t(digit(hex[i]) * 16 + digit(hex[i + 1])));
    return out;
}

Key32 key32(std::string_view hex) {
    Key32 key{};
    const Bytes bytes = unhex(hex);
    std::memcpy(key.data(), bytes.data(), std::min(bytes.size(), key.size()));
    return key;
}

ByteSpan text(std::string_view value) {
    return ByteSpan(reinterpret_cast<const std::uint8_t*>(value.data()), value.size());
}

void crypto_vectors() {
    check(to_hex(sha256(text("abc"))) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 abc");
    check(to_hex(sha256({})) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 empty");
    {
        // A message across block boundaries, fed in pieces.
        const std::string message(1000, 'a');
        Sha256 pieces;
        for (std::size_t at = 0; at < message.size(); at += 37) pieces.update(std::string_view(message).substr(at, 37));
        check(pieces.finish() == sha256(text(message)), "SHA-256 in pieces");
    }
    {
        const Bytes key(20, 0x0b);
        check(to_hex(hmac_sha256(key, {text("Hi There")})) == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", "HMAC RFC 4231 case 1");
        check(to_hex(hmac_sha256(text("Jefe"), {text("what do ya want "), text("for nothing?")})) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", "HMAC RFC 4231 case 2");
    }
    {
        const Bytes input(22, 0x0b);
        const Bytes salt = unhex("000102030405060708090a0b0c");
        const Bytes info = unhex("f0f1f2f3f4f5f6f7f8f9");
        Bytes out(42);
        hkdf_sha256(salt, input, info, out);
        check(to_hex(out) == "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865", "HKDF RFC 5869 case 1");
    }
    {
        const Key32 key = key32("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b");
        check(to_hex(poly1305(key, text("Cryptographic Forum Research Group"))) == "a8061dc1305136c6c22b8baf0c0127a9", "Poly1305 RFC 8439 2.5.2");
    }
    {
        const Key32 key = key32("808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f");
        const std::array<std::uint8_t, 12> nonce{0x07, 0, 0, 0, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47};
        const Bytes header = unhex("50515253c0c1c2c3c4c5c6c7");
        const std::string plain = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";
        Bytes body(plain.begin(), plain.end());
        const auto tag = aead_seal(key, nonce, header, body);
        check(to_hex(ByteSpan(body.data(), 16)) == "d31a8d34648e60db7b86afbc53ef7ec2", "ChaCha20-Poly1305 RFC 8439 2.8.2 ciphertext");
        check(to_hex(tag) == "1ae10b594f09e26a7e902ecbd0600691", "ChaCha20-Poly1305 RFC 8439 2.8.2 tag");
        check(aead_open(key, nonce, header, body, tag) && std::string(body.begin(), body.end()) == plain, "ChaCha20-Poly1305 opens");
        Bytes altered(plain.begin(), plain.end());
        auto bad = aead_seal(key, nonce, header, altered);
        bad[3] ^= 1;
        check(!aead_open(key, nonce, header, altered, bad), "an altered tag is refused");
    }
    {
        const Key32 alice = key32("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a");
        const Key32 bob = key32("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb");
        check(to_hex(x25519_base(alice)) == "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a", "X25519 RFC 7748 Alice's public key");
        check(to_hex(x25519_base(bob)) == "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f", "X25519 RFC 7748 Bob's public key");
        check(to_hex(x25519(alice, x25519_base(bob))) == "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742", "X25519 RFC 7748 shared secret");
        const Key32 scalar = key32("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4");
        const Key32 point = key32("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c");
        check(to_hex(x25519(scalar, point)) == "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552", "X25519 RFC 7748 5.2 vector 1");
    }
}

void sessions() {
    Key32 secret{};
    secret.fill(9);
    const Build ours(secret);
    secret.fill(8);
    const Build theirs(secret);
    const auto client = Handshake::create();
    const auto server = Handshake::create();
    check(client && server, "handshakes from the random source");
    if (!client || !server) return;
    const std::uint64_t nonce = 77;
    const std::uint32_t connection = 5;
    check(ours.verify_connect(nonce, client->public_key(), ours.connect_proof(nonce, client->public_key())), "a build proves its connect");
    check(!ours.verify_connect(nonce, client->public_key(), theirs.connect_proof(nonce, client->public_key())), "another build's connect is refused");
    check(ours.verify_accept(nonce, connection, client->public_key(), server->public_key(), ours.accept_proof(nonce, connection, client->public_key(), server->public_key())), "a build proves its accept");
    auto to_server = Session::client(ours, *client, server->public_key(), nonce, connection);
    auto to_client = Session::server(ours, *server, client->public_key(), nonce, connection);
    check(to_server && to_client, "sessions");
    if (!to_server || !to_client) return;
    const auto sealed = to_server->seal(text("HDR!hello server"), 4);
    check(sealed && std::string(sealed->begin(), sealed->begin() + 4) == "HDR!", "the clear bytes stay readable");
    const auto opened = to_client->open(*sealed, 4);
    check(opened && std::string(opened->begin(), opened->end()) == "hello server", "the server opens the client's datagram");
    check(!to_client->open(*sealed, 4), "a replay is refused");
    auto altered = *to_server->seal(text("HDR!hello again"), 4);
    altered[0] ^= 1;
    check(!to_client->open(altered, 4), "the readable header is authenticated");
    auto other = Session::server(theirs, *server, client->public_key(), nonce, connection);
    check(other && !other->open(*to_server->seal(text("HDR!hello"), 4), 4), "another build's keys do not open");
    // Late datagrams open within the window of 128.
    std::vector<Bytes> many;
    for (int i = 0; i < 200; ++i) many.push_back(*to_server->seal(text("HDR!x"), 4));
    check(to_client->open(many[150], 4).has_value(), "counter 150");
    check(to_client->open(many[100], 4).has_value(), "50 behind is in the window");
    check(!to_client->open(many[10], 4).has_value(), "140 behind is out of it");
    check(to_client->open(many[199], 4).has_value(), "the newest");
    check(!to_client->open(many[150], 4).has_value(), "already opened");
    check(to_client->open(many[80], 4).has_value(), "119 behind, across the window's two words");
    check(ours.id().size() == 8 && Build().is_development() && !ours.is_development(), "build ids");
}

std::uint64_t random(std::uint64_t& seed) {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return seed;
}

void codecs() {
    Writer w;
    w.u8(7);
    w.boolean(true);
    w.u16(0xbeef);
    w.u32(0xdeadbeef);
    w.u64(UINT64_MAX - 3);
    w.f32(-1.5f);
    const std::uint64_t unsigneds[] = {0, 1, 127, 128, 300, UINT64_MAX};
    const std::int64_t signeds[] = {0, -1, 1, -64, 64, INT64_MIN, INT64_MAX};
    for (const auto value : unsigneds) w.varint(value);
    for (const auto value : signeds) w.signed_(value);
    w.string("Skater99");
    const Bytes bytes = w.take();
    try {
        Reader r(bytes);
        bool ok = r.u8() == 7 && r.boolean() && r.u16() == 0xbeef && r.u32() == 0xdeadbeef && r.u64() == UINT64_MAX - 3 && r.f32() == -1.5f;
        for (const auto value : unsigneds) ok = ok && r.varint() == value;
        for (const auto value : signeds) ok = ok && r.signed_() == value;
        ok = ok && r.string(15) == "Skater99";
        r.finish();
        check(ok, "scalars and varints round trip");
    } catch (const DecodeError& error) {
        check(false, std::string("codec: ") + error.what());
    }
    bool threw = false;
    try {
        const Bytes truncated{0x80, 0x80};
        Reader r(truncated);
        r.varint();
    } catch (const DecodeError&) {
        threw = true;
    }
    check(threw, "a truncated varint is an error");

    // The range coder: skewed decisions, direct bits and integers of every size.
    std::uint64_t seed = 0x9e3779b97f4a7c15ull;
    std::array<BitContext, 4> bits{};
    std::array<IntegerContext, 3> integers{};
    struct Step {
        int kind;
        std::size_t index;
        std::uint64_t value;
    };
    std::vector<Step> script;
    RangeEncoder encoder;
    for (int i = 0; i < 5000; ++i) {
        const std::uint64_t pick = random(seed);
        switch (pick % 5) {
        case 0:
        case 1: {
            const std::size_t context = std::size_t(pick >> 8) % 4;
            const bool bit = random(seed) % 8 < context;
            encoder.bit(bits[context], bit);
            script.push_back({0, context, bit ? 1u : 0u});
            break;
        }
        case 2: {
            const std::uint32_t count = std::uint32_t(random(seed) % 33);
            const std::uint64_t value = random(seed) & ((std::uint64_t(1) << count) - 1);
            encoder.direct(value, count);
            script.push_back({1, count, value});
            break;
        }
        case 3: {
            const std::uint64_t width = random(seed) % 64;
            std::int64_t value = static_cast<std::int64_t>(random(seed) >> width);
            if (pick & 0x100) value = static_cast<std::int64_t>(std::uint64_t(0) - std::uint64_t(value));
            encoder.signed_(integers[0], value);
            script.push_back({2, 0, static_cast<std::uint64_t>(value)});
            break;
        }
        default: {
            const std::uint64_t value = random(seed) >> (random(seed) % 64);
            encoder.unsigned_(integers[1], value);
            script.push_back({3, 1, value});
            break;
        }
        }
    }
    for (const std::int64_t value : {std::int64_t(0), std::int64_t(1), std::int64_t(-1), INT64_MIN, INT64_MAX, INT64_MIN + 1}) {
        encoder.signed_(integers[2], value);
        script.push_back({2, 2, static_cast<std::uint64_t>(value)});
    }
    for (const std::uint64_t value : {std::uint64_t(0), std::uint64_t(1), UINT64_MAX, UINT64_MAX - 1, UINT64_MAX - 2, std::uint64_t(1) << 63}) {
        encoder.unsigned_(integers[2], value);
        script.push_back({3, 2, value});
    }
    const Bytes coded = encoder.finish();
    bits = {};
    integers = {};
    RangeDecoder decoder(coded);
    bool ok = true;
    try {
        for (const Step& step : script) {
            switch (step.kind) {
            case 0: ok = ok && (decoder.bit(bits[step.index]) ? 1u : 0u) == step.value; break;
            case 1: ok = ok && decoder.direct(std::uint32_t(step.index)) == step.value; break;
            case 2: ok = ok && static_cast<std::uint64_t>(decoder.signed_(integers[step.index])) == step.value; break;
            default: ok = ok && decoder.unsigned_(integers[step.index]) == step.value; break;
            }
        }
    } catch (const DecodeError&) {
        ok = false;
    }
    check(ok, "range coder decisions and integers round trip");
    {
        RangeEncoder still;
        BitContext context;
        for (int i = 0; i < 2000; ++i) still.bit(context, false);
        check(still.finish().size() <= 12, "a decision that never changes costs next to nothing");
        check(RangeEncoder().finish().empty(), "an empty message is no bytes");
    }
}

NetFrame test_frame(std::uint32_t tick, bool sampled) {
    const auto bits = [](float value) {
        std::uint32_t out;
        std::memcpy(&out, &value, 4);
        return out;
    };
    const float phase = float(tick) * 0.2f;
    NetFrame frame;
    frame.tick = tick;
    frame.header[0] = 0x3f800000;
    const float heading = phase * 0.05f;
    frame.header[ROOT_WORD + 1] = bits(std::sin(heading));
    frame.header[ROOT_WORD + 3] = bits(std::cos(heading));
    frame.header[ROOT_WORD + 4] = bits(100.0f + phase * 3.0f);
    frame.header[ROOT_WORD + 6] = bits(-20.0f + phase);
    frame.header[SPEED_WORD] = bits(4.0f + std::sin(phase));
    frame.header[48] = tick % 50 < 3 ? 0x00001000 : 0x0000c000;
    if (sampled) {
        std::vector<Bone> pose;
        for (int bone = 0; bone < 140; ++bone) {
            const float angle = phase * 0.01f * float(bone % 7);
            pose.push_back(Bone{1.0f, 1.0f, 1.0f, 1.0f, std::sin(angle), 0.0f, 0.0f, std::cos(angle), 0.1f * float(bone), 0.25f, -0.5f, 1.0f});
        }
        frame.pose = std::move(pose);
    }
    frame.twist = {0.5f, 0.25f, 0.125f, 0.0f};
    frame.camera = {phase, 2.0f * phase, 0.0f, 0.0f, std::sin(phase * 0.05f), 0.0f, std::cos(phase * 0.05f), 60.0f};
    for (int i = 0; i < 160; ++i) frame.audio_floats.push_back(i % 3 == 0 ? phase * float(i) : 0.0f);
    for (std::uint32_t i = 0; i < 40; ++i) frame.audio_words.push_back(i == 5 ? tick / 10 : 7);
    for (std::uint32_t i = 0; i < 15; ++i) frame.hud.push_back(i == 7 ? tick / 4 : (i == 1 ? 1u : 0u));
    if (tick % 40 < 10) {
        frame.hud.push_back(0x80000003);
        frame.hud.push_back(0x41200000);
    }
    return frame;
}

void frames() {
    FrameSender sender;
    FrameReceiver receiver;
    std::vector<std::size_t> sizes;
    std::uint32_t seed = 99;
    bool ok = true;
    for (std::uint32_t first = 0; first < 480; first += INTERVAL) {
        std::vector<NetFrame> run;
        for (std::uint32_t tick = first; tick < first + INTERVAL; ++tick) run.push_back(test_frame(tick, tick + 1 == first + INTERVAL));
        const auto encoded = sender.encode(run);
        check(encoded.has_value(), "a run codes");
        if (!encoded) return;
        sizes.push_back(encoded->payload.size());
        seed = seed * 1103515245u + 12345u;
        if (seed % 100 < 20) continue; // lost
        try {
            const auto decoded = receiver.decode(*encoded);
            if (!decoded || decoded->size() != run.size()) {
                ok = false;
                continue;
            }
            for (std::size_t i = 0; i < run.size(); ++i) {
                ok = ok && (*decoded)[i] == QuantFrame::quantize(run[i]);
                const NetFrame restored = receiver.complete((*decoded)[i]);
                ok = ok && restored.header[0] == 0 && restored.header[48] == run[i].header[48] && restored.audio_words == run[i].audio_words && restored.hud == run[i].hud;
                if (restored.pose && run[i].pose) {
                    ok = ok && restored.pose->size() == run[i].pose->size() && restored.camera.size() == CAMERA_VALUES;
                    for (std::size_t bone = 0; ok && bone < restored.pose->size(); ++bone)
                        for (std::size_t lane = 0; lane < BONE_LANES; ++lane) ok = ok && std::fabs((*restored.pose)[bone][lane] - (*run[i].pose)[bone][lane]) < 1e-3f;
                } else {
                    ok = ok && restored.camera.empty();
                }
            }
        } catch (const DecodeError&) {
            ok = false;
        }
        if (seed % 100 < 60)
            if (const auto ack = receiver.ack()) sender.acknowledge(ack->first, ack->second);
    }
    check(ok, "runs survive loss and restore the frames");
    std::size_t steady = 0;
    for (std::size_t i = 80; i < sizes.size(); ++i) steady += sizes[i];
    steady /= sizes.size() - 80;
    check(steady * 4 < sizes[0], "runs shrink against acknowledged baselines (" + std::to_string(steady) + " vs " + std::to_string(sizes[0]) + ")");

    AckState acks;
    acks.update(10, 0b101);
    check(acks.holds(10) && acks.holds(9) && !acks.holds(8) && acks.holds(7), "acks record held ticks");
    acks.update(12, 0);
    check(acks.holds(12) && !acks.holds(11) && acks.holds(10) && acks.holds(9) && acks.holds(7), "a newer ack carries the older bits");
    acks.update(11, 0);
    check(acks.holds(11), "an older ack adds its tick");
    acks.update(60, 0);
    check(acks.holds(60) && !acks.holds(12), "a far newer ack drops the old ones");
    check(tick_before(1, 2) && !tick_before(2, 2) && tick_before(UINT32_MAX, 0), "ticks order across the wrap");
    check(!sender.encode({test_frame(12, true), test_frame(11, true)}).has_value() && !sender.encode({}).has_value(), "ticks run forward");
}

void transport() {
    const TimePoint start = Clock::now();
    Key32 one{}, two{};
    random_bytes(one);
    random_bytes(two);
    Endpoint a(9, Session(one, two), start);
    Endpoint b(9, Session(two, one), start);
    std::vector<Bytes> messages;
    for (std::uint32_t i = 0; i < 200; ++i) {
        Bytes message((i * 37) % 3000);
        for (std::size_t j = 0; j < message.size(); ++j) message[j] = std::uint8_t(i + j);
        messages.push_back(message);
        a.send_reliable(message);
    }
    std::uint32_t seed = 12345;
    const auto lose = [&seed] {
        seed = seed * 1103515245u + 12345u;
        return seed % 100 < 30;
    };
    std::vector<Bytes> received;
    bool broken = false;
    for (int step = 0; step < 2000; ++step) {
        const TimePoint now = start + std::chrono::milliseconds(step * 10);
        for (const Bytes& datagram : a.poll(now))
            if (!lose()) broken = broken || b.receive_datagram(datagram, now) != Endpoint::Receive::Taken;
        for (const Bytes& datagram : b.poll(now))
            if (!lose()) broken = broken || a.receive_datagram(datagram, now) != Endpoint::Receive::Taken;
        while (auto message = b.take_reliable()) received.push_back(std::move(*message));
        if (received.size() == messages.size() && a.unacknowledged() == 0) break;
    }
    check(!broken, "datagrams open");
    check(received == messages && a.unacknowledged() == 0, "reliable messages arrive once, in order, under loss");

    Endpoint c(1, Session(one, two), start);
    Endpoint d(1, Session(two, one), start);
    for (std::uint8_t i = 0; i < 20; ++i) check(c.send_unreliable(Bytes(200, i)), "an unreliable message queues");
    check(!c.send_unreliable(Bytes(MAX_DATAGRAM, 0)), "one too long for a datagram is dropped");
    check(c.send_unreliable(Bytes(MAX_UNRELIABLE, 7)), "the largest unreliable message fits");
    const auto datagrams = c.poll(start);
    bool sized = datagrams.size() == 5;
    for (const Bytes& datagram : datagrams) sized = sized && datagram.size() <= MAX_DATAGRAM && d.receive_datagram(datagram, start) == Endpoint::Receive::Taken;
    int count = 0;
    while (d.take_unreliable()) ++count;
    check(sized && count == 21, "unreliable messages pack into datagrams");
    check(c.poll(start).empty() && c.poll(start + KEEPALIVE).size() == 1 && c.timed_out(start + TIMEOUT), "an idle endpoint sends keepalives and times out");
}

void protocol() {
    for (const char* name : {"Rob", "skater_99", "Mc'Gill", "the-kid", "Big Bob", "0", "yyyyyyyyyyyyyyyy"}) check(valid_nickname(name), std::string("nickname ") + name);
    for (const char* name : {"", " Rob", "Rob ", "---", "_ '", "Rob!", "a.b", "Tab\tName", "yyyyyyyyyyyyyyyyy"}) check(!valid_nickname(name), std::string("not a nickname: ") + name);
    for (const char* name : {"", "   ", "Skater", "skater", "SKATER", "  sKaTeR ", "Rob!", "---"}) check(!own_nickname(name), std::string("not the player's own nickname: ") + name);
    check(own_nickname("Skater1") == "Skater1" && own_nickname("The Skater") == "The Skater" && own_nickname(" Rob  ") == "Rob" && own_nickname("Rob") == "Rob", "the player's own nickname, the spaces around it off");
    check(valid_chat("hi") && valid_chat(std::string(CHAT_CHARACTERS, 'x')) && !valid_chat(std::string(CHAT_CHARACTERS + 1, 'x')) && !valid_chat("") && !valid_chat(" hi") && !valid_chat("hi\nthere"), "chat lines");
    // Messages as the Rust port encodes them (protocol.rs).
    check(client_message::hello("Rob", "v1") == Bytes({0, 3, 'R', 'o', 'b', 2, 'v', '1', 0}), "Hello (protocol 20: no hardware IDs = a count of 0)");
    check(client_message::game_request(request::KICK_PLAYER, 77) == Bytes({5, 4, 77, 0, 0, 0, 0, 0, 0, 0}), "GameRequest");
    EncodedRun run;
    run.tick = 70;
    run.count = 3;
    run.frame = 66;
    run.frame_before = 65;
    run.sample_before = 60;
    run.payload = {5, 6, 7};
    check(client_message::frames(run) == Bytes({13, 70, 3, 4, 5, 0, 10, 5, 6, 7}), "Frames");
    check(client_message::frame_acks({{1, 500, 0xffff}}) == Bytes({14, 1, 1, 0xf4, 0x03, 0xff, 0xff, 0, 0}), "FrameAcks");
    const auto welcome = decode_server_message(Bytes({0, 5, 0, 0, 0, 0, 0, 0, 0}));
    check(welcome && welcome->kind == ServerMessage::Kind::Welcome && welcome->user_id == 5, "Welcome");
    const auto remote = decode_server_message(Bytes({18, 5, 9, 1, 0, 0, 1, 3}));
    check(remote && remote->kind == ServerMessage::Kind::RemoteFrames && remote->slot == 5 && remote->run.tick == 9 && remote->run.count == 1 && !remote->run.frame && remote->run.sample == 8u && remote->run.sample_before == 6u,
          "RemoteFrames");
    check(!decode_server_message(Bytes({200})) && !decode_server_message(Bytes({18, 8, 5, 1, 0, 0, 0, 0})) && !decode_server_message(Bytes({3, 1})), "garbage is rejected");
    // GameJoined: game 3, slot 1, attributes, one player, phase Challenge, two participants, host 5.
    Writer w;
    w.u8(3);
    w.u32(3);
    w.u8(1);
    w.string("skate2-pc");
    w.u8(challenge::ONLINE_FREE_SKATE);
    w.u64(0x0123456789abcdefull);
    w.boolean(false);
    w.u8(8);
    w.boolean(false);
    w.varint(1);
    w.u64(5);
    w.u8(1);
    w.string("Rob");
    w.u8(2);
    w.varint(2);
    w.u64(2);
    w.u64(9);
    w.u64(5);
    const auto joined = decode_server_message(w.data());
    check(joined && joined->kind == ServerMessage::Kind::GameJoined && joined->game == 3 && joined->slot == 1 && joined->attributes.challenge_key == 0x0123456789abcdefull && joined->players.size() == 1 &&
              joined->players[0].name == "Rob" && joined->phase == Phase::Challenge && joined->participants.size() == 2 && joined->host == 5,
          "GameJoined");
}

// The challenge facts (facts.hpp): a run of one player's frames through the coder and back (its state is the whole
// round's: smooth values against their extrapolation, the layout against the last one), the standing frame, and the
// Facts message as the server relays it.
void facts() {
    FactsScope scope;
    FactsCoder encoder, decoder;
    MissionFrame frame;
    frame.player = 3;
    frame.local = true;
    frame.tester_valid = true;
    frame.is_regular_stance = true;
    bool all = true;
    std::size_t bytes = 0;
    for (int tick = 0; tick < 240; ++tick) {
        const float t = float(tick) / 60.f;
        frame.tester_base = {170.f + 4.f * t, 64.f + 0.3f * std::sin(3.f * t), -199.f - 2.f * t * t};
        frame.tester_top = {frame.tester_base[0], frame.tester_base[1] + 1.7f, frame.tester_base[2]};
        frame.tester_centre_of_mass = {frame.tester_base[0], frame.tester_base[1] + 0.9f, frame.tester_base[2]};
        frame.position = frame.tester_base;
        frame.deck_speed = 4.f + t;
        frame.is_in_state_air = frame.skateboard_airborne = tick % 60 >= 40;
        frame.current_air_initial_scorable = frame.is_in_state_air ? 17 : -1;
        frame.sequence_begun = tick % 60 == 40;
        frame.finished_air.reset();
        frame.sequence_completed.reset();
        frame.tricks_ended.clear();
        frame.is_teleport_finished = tick == 5;
        if (tick % 60 == 59) {
            FinishedAir air;
            air.landed_successfully = tick != 119;
            air.first_scorable_id = 17;
            air.player_spin180_count = tick / 60;
            frame.finished_air = air;
            FinishedSequence sequence;
            sequence.score = std::uint32_t(100 * tick);
            sequence.successfully = air.landed_successfully;
            frame.sequence_completed = sequence;
            frame.finished_sequence_score = sequence.score;
            EndedTrick trick;
            trick.is_valid = true;
            trick.trick_index = 17;
            trick.score = 123.5f;
            frame.tricks_ended.push_back(trick);
        }
        frame.just_wiped_out = tick == 119;
        frame.wiping_out = frame.hom_bail_in_progress = tick >= 119 && tick < 150;
        frame.hom_score = frame.wiping_out ? 2500u : 0u;
        const MissionFrame shared = scope.shared(frame);
        const Bytes data = encoder.encode(shared);
        bytes += data.size();
        const auto back = decoder.decode(data, 3);
        MissionFrame expected = shared;
        expected.local = false;
        if (!back || !(*back == expected)) {
            if (all) std::cerr << "facts: tick " << tick << (back ? " differs" : " does not decode") << "\n";
            all = false;
        }
    }
    check(all, "a run of facts through the coder");
    check(bytes < 240 * 40, "facts stay small (" + std::to_string(bytes / 240) + " bytes a tick)");
    check(!decoder.decode(Bytes{0xff, 0xff, 0xff}, 3), "malformed facts are refused");

    MissionFrame standing = standing_frame(frame);
    check(!standing.finished_air && !standing.sequence_completed && standing.tricks_ended.empty() && !standing.is_teleport_finished && standing.tester_base == frame.tester_base, "a standing frame keeps the place and drops the events");

    // ==== Skate 2 timer cut ==== the stall (user 2026-12-15): Skate 2's Own the Spot takes the run timer away at the turn player's
    // bail and ends the turn at its wipeoutover (hom_bail_completed). The cut began at the bail; facts held from that frame never
    // reported the bail's end, so no game of the round ended the turn. Every game posts what the decoded facts say.
    {
        const FactsScope ots = FactsScope::for_challenge_type(9);
        FactsCoder send(ots), receive(ots);
        MissionFrame bail;
        bail.player = 1;
        bail.local = true;
        bail.just_wiped_out = bail.wiping_out = bail.hom_bail_in_progress = true;
        bool held_over = false, cut_over = false, cut_scored = false;
        for (int tick = 0; tick < 120; ++tick) {
            MissionFrame live = bail; // the bail's frames: its end at tick 100, a landed line from the free skating after it
            live.just_wiped_out = tick == 0;
            live.wiping_out = live.hom_bail_in_progress = tick < 100;
            live.hom_bail_completed = tick == 100;
            live.is_teleport_finished = tick == 101;
            if (tick == 110) {
                FinishedSequence line;
                line.score = 900;
                line.successfully = true;
                live.sequence_completed = line;
                live.banked_point_change = 900;
            }
            held_over = held_over || standing_frame(bail).hom_bail_completed; // before: the bail's first frame, held
            const auto back = receive.decode(send.encode(ots.shared(scoreless_frame(live))), 1);
            cut_over = cut_over || (back && back->hom_bail_completed);
            cut_scored = cut_scored || (back && (back->sequence_completed || back->banked_point_change != 0));
            if (tick == 101) check(back && back->is_teleport_finished, "a cut run's teleport still finishes");
        }
        check(!held_over, "held facts never end the bail (the stall)");
        check(cut_over, "a cut run's bail ends for every game (wipeoutover, the turn ends)");
        check(!cut_scored, "a cut run's line still scores nothing");
        MissionFrame bailed_line;
        bailed_line.sequence_completed = FinishedSequence{};
        check(scoreless_frame(bailed_line).sequence_completed.has_value(), "a bailed line's end is kept (it scores nothing)");
    }

    FactsNotes notes;
    notes.votes.emplace_back(std::uint8_t(2), -3);
    notes.left.push_back(5);
    notes.syncing = true;
    Presented nis;
    nis.notification = 1;
    nis.seq = 7;
    notes.presented.push_back(nis);
    Presented speech;
    speech.speech = true;
    speech.seq = 2;
    speech.character = -4;
    speech.id = 99;
    notes.presented.push_back(speech);
    const Bytes payload{1, 2, 3, 4, 5};
    Bytes relayed = client_message::facts(1234567, 3, notes, payload); // the client's (tag 12) as the server relays it (tag 17, the sender's slot)
    check(!relayed.empty() && relayed[0] == 12, "Facts is client message 12");
    relayed[0] = 4;
    relayed.insert(relayed.begin(), 17);
    const auto message = decode_server_message(relayed);
    check(message && message->kind == ServerMessage::Kind::Facts && message->slot == 4 && message->tick == 1234567 && message->stint == 3 && message->data == payload && message->notes.syncing &&
              message->notes.votes.size() == 1 && message->notes.votes[0].first == 2 && message->notes.votes[0].second == -3 && message->notes.left == std::vector<std::uint8_t>{5} &&
              message->notes.presented.size() == 2 && !message->notes.presented[0].speech && message->notes.presented[0].notification == 1 && message->notes.presented[0].seq == 7 &&
              message->notes.presented[1].speech && message->notes.presented[1].seq == 2 && message->notes.presented[1].character == -4 && message->notes.presented[1].id == 99,
          "Facts round trip");
}

// Protocol 19 (the Skate 2 Rust port's 0.3.7, protocol.rs): the lobby listing carries its members' nicknames, the host
// is told the game's lobby code, Enter Challenge and Join By Code, Join By Code's answers and the custom items kick.
void protocol_19() {
    check(PROTOCOL_VERSION == 20, "protocol 20 (the Rust port's 0.3.8; 19's wire changes below still hold)");
    const auto lobbies = [](std::uint8_t players, const std::vector<std::string>& names) {
        Writer w;
        w.u8(24);
        w.varint(1);
        w.u32(7);
        w.u8(0);
        w.u64(0x55);
        w.u8(players);
        w.u8(8);
        w.u8(0);
        w.varint(names.size());
        for (const std::string& name : names) w.string(name);
        return w.take();
    };
    const auto listed = decode_server_message(lobbies(3, {"Host", "Mc'Gill", "Big Bob"}));
    check(listed && listed->kind == ServerMessage::Kind::Lobbies && listed->lobbies.size() == 1 && listed->lobbies[0].players == 3 &&
              listed->lobbies[0].names == std::vector<std::string>{"Host", "Mc'Gill", "Big Bob"},
          "a lobby's nicknames");
    const auto unnamed = decode_server_message(lobbies(8, {}));
    check(unnamed && unnamed->lobbies.size() == 1 && unnamed->lobbies[0].names.empty(), "a lobby with no nicknames");
    check(!decode_server_message(lobbies(2, {"A", "B", "C"})), "more nicknames than players is refused");
    check(decode_server_message(lobbies(2, {"A", "B"})).has_value(), "as many nicknames as players");
    const auto code = decode_server_message(Bytes{32, 0x3f, 0x42, 0x0f, 0x00});
    check(code && code->kind == ServerMessage::Kind::LobbyCode && code->lobby_code == 999'999, "LobbyCode is server message 32");
    check(!decode_server_message(Bytes{32, 1, 2, 3}), "a short lobby code is refused");
    check(!decode_server_message(Bytes{33}), "server message 33 is unknown");
    check(std::string(server_message_name(ServerMessage::Kind::LobbyCode)) == "LobbyCode", "LobbyCode's name");
    check(client_message::enter_challenge() == Bytes{26}, "Enter Challenge is client message 26");
    check(client_message::join_by_code(482'913) == Bytes{27, 0x61, 0x5e, 0x07, 0x00}, "Join By Code is client message 27: the code");
    check(lobby_code::valid(100'000) && lobby_code::valid(999'999) && !lobby_code::valid(99'999) && !lobby_code::valid(1'000'000), "lobby codes are six digits");
    check(play_now::REFUSED == 5 && play_now::TOO_MANY_TRIES == 6 && play_now::BUSY == 7 && leave::KICKED_FOR_ITEMS == 12, "the new codes");
}

// Protocol 17 (the Skate 2 Rust port's 0.3.6, protocol.rs): the host's challenge options, its end of an endless Spot Battle
// (the facts notes' `ended`, bit 13) and a Spot Battle's carried state for a player who joins it in play.
void protocol_17() {
    FactsNotes notes;
    notes.ended = true;
    Bytes relayed = client_message::facts(9, 1, notes, Bytes{1});
    relayed[0] = 2;
    relayed.insert(relayed.begin(), 17);
    const auto ended = decode_server_message(relayed);
    check(ended && ended->kind == ServerMessage::Kind::Facts && ended->notes.ended && !ended->notes.syncing && ended->data == Bytes{1}, "the notes' ended bit round trip");
    Bytes counts = relayed; // the notes' counts 1 << 13 (varint 80 40) made 1 << 14 (80 80 01): no such field
    const std::uint8_t pattern[2]{0x80, 0x40};
    const auto at = std::search(counts.begin(), counts.end(), std::begin(pattern), std::end(pattern));
    check(at != counts.end(), "the ended bit's counts in the message");
    if (at != counts.end()) {
        const auto offset = at - counts.begin();
        counts[std::size_t(offset) + 1] = 0x80;
        counts.insert(counts.begin() + offset + 2, std::uint8_t(0x01));
        check(!decode_server_message(counts), "a notes field past bit 13 is refused");
    }
    const auto option = decode_server_message(Bytes{28, 1, 1, 0, 0, 0});
    check(option && option->kind == ServerMessage::Kind::ChallengeOption && option->code == option::INFINITE_ROUNDS && option->value == 1, "ChallengeOption is server message 28");
    const auto lock = decode_server_message(Bytes{28, 2, 3, 0, 0, 0});
    check(lock && lock->code == option::ROUND_LOCK && lock->value == 3, "a round lock");
    const auto end = decode_server_message(Bytes{29});
    check(end && end->kind == ServerMessage::Kind::ChallengeEnded, "ChallengeEnded is server message 29");
    const auto joining = decode_server_message(Bytes{30});
    check(joining && joining->kind == ServerMessage::Kind::ChallengeJoining, "ChallengeJoining is server message 30");
    const auto carried = decode_server_message(Bytes{31, 3, 9, 8, 7});
    check(carried && carried->kind == ServerMessage::Kind::ChallengeCarry && carried->data == Bytes{9, 8, 7}, "ChallengeCarry is server message 31");
    check(!decode_server_message(Bytes{29, 0}), "trailing bytes are refused");
    check(std::string(server_message_name(ServerMessage::Kind::ChallengeCarry)) == "ChallengeCarry", "the new messages' names");
    check(client_message::carry(7, Bytes{1, 2, 3}) == Bytes{25, 7, 0, 0, 0, 3, 1, 2, 3}, "Carry is client message 25: the session, then the state");
    check(client_message::game_request(request::SET_CHALLENGE_OPTION, option::INFINITE_ROUNDS | 1u << 8)[0] == client_message::game_request(request::START_GAME, 0)[0],
          "a challenge option goes as a GameRequest");
    check(leave::KICKED_FOR_IDLE == 11 && MAX_CARRY == 512, "the idle kick and the carry's limit");

    // A Spot Battle's carried state (online_challenge.rs encode_carry / decode_carry). Players 1 and 2 were in round 2,
    // player 2 ahead on 900 with the bonus objective and the highest vote, player 1 had had this round's turn; a third
    // joins: it goes last in the round and on the board, with no score.
    SpotBattleCarry carry;
    carry.round = 2;
    carry.played = 1;
    carry.order = {0, 1};
    carry.ranking = {{1, 900, true}, {0, 400, false}};
    carry.vote = std::make_pair(3, 1);
    const std::vector<std::uint64_t> two{10, 20}, three{10, 20, 30};
    const auto coded = encode_carry(carry, two);
    check(coded.has_value() && coded->size() <= MAX_CARRY, "a battle's state encodes");
    const auto joined = coded ? decode_carry(*coded, three) : std::nullopt;
    check(joined && joined->round == 2 && joined->played == 1 && joined->order == std::vector<std::int32_t>{0, 1, 2} && joined->ranking.size() == 3 &&
              joined->ranking[0].player == 1 && joined->ranking[0].score == 900 && joined->ranking[0].bonus && joined->ranking[1].player == 0 &&
              joined->ranking[1].score == 400 && !joined->ranking[1].bonus && joined->ranking[2].player == 2 && joined->ranking[2].score == 0 &&
              joined->vote == std::make_pair(3, 1),
          "the joiner goes last in the round and on the board");
    const auto left = coded ? decode_carry(*coded, std::vector<std::uint64_t>{20, 30}) : std::nullopt; // player 10 left: not counted as played
    check(left && left->played == 0 && left->order == std::vector<std::int32_t>{0, 1} && left->ranking.size() == 2 && left->ranking[0].player == 0 &&
              left->ranking[0].score == 900 && left->vote == std::make_pair(3, 0),
          "a carried player who left is left out");
    SpotBattleCarry one;
    one.order = {0};
    one.ranking = {{0, 5, false}};
    check(encode_carry(one, std::vector<std::uint64_t>{0x0102030405060708ull}) ==
              Bytes{1, 1, 0, 1, 8, 7, 6, 5, 4, 3, 2, 1, 1, 8, 7, 6, 5, 4, 3, 2, 1, 10, 0, 0},
          "the carry's bytes: version, round, played, order, ranking (zigzag score, bonus), no vote");
    check(!encode_carry(carry, std::vector<std::uint64_t>{10}), "a state naming a player the table has not");
    Bytes bad = *coded;
    bad[0] = 2;
    check(!decode_carry(bad, three), "another carry version");
    bad = *coded;
    bad.push_back(0);
    check(!decode_carry(bad, three), "trailing bytes after a carry");
    check(!decode_carry(Bytes{1, 0, 0, 0, 0, 0}, three), "round 0");

    // ==== online 0.3.7 1-Up join ==== A 1-Up's carried state (online_challenge.rs encode_one_up_carry / decode_one_up_carry and
    // its tests a_one_up_s_state_reads_back_for_the_same_players, a_one_up_joiner_runs_before_the_round_comes_back_to_its_leader,
    // bytes_that_are_no_one_up_state_read_as_none). A 1-Up of users 10, 20, 30 and 40 at its second start: 10 leads the round on
    // 5000, 20 has a letter, 30 two and the next run, 40 is out on three. The round goes 30, 20, then 10.
    const auto one_up = [] {
        OneUpCarry c;
        c.start = c.wait = 2;
        c.players = {{0, 0, false, 5000, true}, {1, 1, false, 4000, true}, {2, 2, false, 300, true}, {3, 3, true, 100, true}};
        c.alive = {0, 1, 2};
        c.in_round = {2, 1, 0};
        c.leader = std::make_pair(0, 5000);
        return c;
    };
    const std::vector<std::uint64_t> four{10, 20, 30, 40};
    const auto up = encode_one_up_carry(one_up(), four);
    check(up.has_value() && decode_one_up_carry(*up, four) == one_up(), "a 1-Up's state reads back for the same players");
    {
        OneUpCarry full;
        std::vector<std::uint64_t> table;
        full.start = full.wait = INT32_MAX;
        for (std::int32_t player = 0; player < static_cast<std::int32_t>(MAX_PLAYERS); ++player) {
            table.push_back(UINT64_MAX - static_cast<std::uint64_t>(player));
            full.players.push_back({player, 2, false, INT32_MIN, true});
            full.alive.push_back(player);
            full.in_round.push_back(player);
        }
        full.leader = std::make_pair(0, INT32_MIN);
        const auto data = encode_one_up_carry(full, table);
        check(data.has_value() && data->size() <= MAX_CARRY && decode_one_up_carry(*data, table) == full, "a full table's 1-Up state fits a carry and reads back");
    }
    // The 1-Up restarted for a joiner has another table: 50 joined, and 40, who was out, left.
    const auto restarted = up ? decode_one_up_carry(*up, std::vector<std::uint64_t>{10, 20, 30, 50}) : std::nullopt;
    check(restarted && restarted->joined == std::vector<std::int32_t>{3} && restarted->alive == std::vector<std::int32_t>{0, 1, 2, 3} &&
              restarted->in_round == std::vector<std::int32_t>{2, 1, 3, 0} && restarted->leader == std::make_pair(0, 5000) && !restarted->leader_left &&
              restarted->players.size() == 3 && restarted->players[0].player == 0 && restarted->players[1].player == 1 && restarted->players[2].player == 2,
          "a 1-Up's joiner runs before the round comes back to its leader (30, 20, the joiner, the leader); a player who left takes its row");
    {
        OneUpCarry open = one_up();
        open.leader.reset();
        const auto data = encode_one_up_carry(open, four);
        const auto joined_open = data ? decode_one_up_carry(*data, std::vector<std::uint64_t>{10, 20, 30, 40, 50}) : std::nullopt;
        check(joined_open && joined_open->in_round == std::vector<std::int32_t>{2, 1, 0, 4}, "with no leader yet the joiner runs after every player of the round");
        const auto leader_gone = up ? decode_one_up_carry(*up, std::vector<std::uint64_t>{20, 30, 50}) : std::nullopt;
        check(leader_gone && !leader_gone->leader && leader_gone->leader_left && leader_gone->joined == std::vector<std::int32_t>{2} &&
                  leader_gone->in_round == std::vector<std::int32_t>{1, 0, 2},
              "the round's leader left meanwhile: the round starts again");
    }
    if (up) {
        check(!decode_one_up_carry(ByteSpan(up->data(), up->size() - 1), four), "a 1-Up's state cut short");
        Bytes longer = *up;
        longer.push_back(0);
        check(!decode_one_up_carry(longer, four), "bytes left over after a 1-Up's state");
        check(!decode_carry(*up, four), "a 1-Up's state is no battle's");
        check(coded && !decode_one_up_carry(*coded, three), "a battle's state is no 1-Up's");
        OneUpCarry twice = one_up();
        twice.in_round = {2, 2};
        const auto data = encode_one_up_carry(twice, four);
        check(data && !decode_one_up_carry(*data, four), "a player twice in the round");
        OneUpCarry stranger = one_up();
        stranger.alive = {0, 7};
        check(!encode_one_up_carry(stranger, four), "a 1-Up's state naming a player the table has not");
        OneUpCarry one_player;
        one_player.start = 1;
        one_player.wait = 3;
        one_player.restarted = true;
        one_player.players = {{0, 2, false, -3, true}};
        one_player.alive = {0};
        one_player.in_round = {0};
        one_player.leader = std::make_pair(0, 5);
        check(encode_one_up_carry(one_player, std::vector<std::uint64_t>{0x0102030405060708ull}) ==
                  Bytes{2, 1, 3, 1, 1, 8, 7, 6, 5, 4, 3, 2, 1, 2, 0, 5, 1, 1, 8, 7, 6, 5, 4, 3, 2, 1, 1, 8, 7, 6, 5, 4, 3, 2, 1, 1, 8, 7, 6, 5, 4, 3, 2, 1, 10},
              "a 1-Up carry's bytes: version 2, start, wait, restarted, the rows (user, letters, eliminated, zigzag best, attempted), alive, the round, the leader");
    }
}

// FactsScope (skate2-core online/facts.rs): the masks of each challenge type, the round's scope, and that module's tests
// (every_scope_round_trips, the_shared_frame_drops_what_no_other_console_reads, a_scope_sends_only_the_smooth_values_it_reads,
// an_unchanged_tick_is_a_few_bytes, an_event_costs_one_tick, a_standing_frame_keeps_the_state_and_drops_the_events).
MissionFrame scope_sample(std::uint32_t tick) {
    const float t = float(tick);
    MissionFrame frame;
    frame.player = 3;
    frame.local = true;
    frame.position = {10.f + t * 0.1f, 2.f, -40.f + t * 0.05f};
    frame.tester_base = {10.f + t * 0.1f, 1.2f, -40.f + t * 0.05f};
    frame.tester_top = {10.f + t * 0.1f, 2.9f, -40.f + t * 0.05f};
    frame.tester_centre_of_mass = {10.02f + t * 0.1f, 2.1f, -40.f + t * 0.05f};
    frame.tester_valid = true;
    frame.is_pushing = tick % 2 == 0;
    frame.deck_speed = 4.5f + t * 0.01f;
    frame.surface_speed = 4.4f + t * 0.01f;
    frame.is_in_state_ground = true;
    frame.manual_time = t;
    frame.is_riding_fakie = tick % 3 == 1;
    frame.is_riding_switch = tick % 2 == 1;
    frame.current_gesture = 35;
    frame.current_air_initial_scorable = -1;
    if (tick == 3) {
        FinishedAir air;
        air.landed_successfully = true;
        air.first_scorable_id = 17;
        air.player_spin180_count = -2;
        frame.finished_air = air;
        EndedTrick trick;
        trick.is_valid = true;
        trick.trick_index = 5;
        trick.score = 250.f;
        trick.trick_attrib_key = 0x1234;
        frame.tricks_ended.push_back(trick);
        frame.hom_bail.bone_damage_levels[4] = 2;
        frame.hom_bail.overall_duration = 0.5f;
        frame.hom_score = 9000;
        frame.vote = 3;
        frame.is_teleport_finished = true;
    }
    return frame;
}

void facts_scopes() {
    using namespace facts_group;
    // The masks, from facts.rs for_challenge_type (OBJECTIVES = 0x0C252110).
    check(OBJECTIVES == 0x0C252110u, "the objectives' groups");
    check(FactsScope::for_challenge_type(4).groups() == 0x000F0901u, "S.K.A.T.E. scope");
    check(FactsScope::for_challenge_type(8).groups() == 0x0C752112u && FactsScope::for_challenge_type(15).groups() == 0x0C752112u, "Best Trick / Jam scope");
    check(FactsScope::for_challenge_type(9).groups() == 0x0C252118u, "Spot Battle scope");
    check(FactsScope::for_challenge_type(19).groups() == 0x0C257150u, "Death Race scope");
    check(FactsScope::for_challenge_type(31).groups() == 0x0C652118u, "Hall of Meat scope");
    check(FactsScope::for_challenge_type(32).groups() == 0x00011820u, "1-Up scope (Skate 2's graph)");
    check(FactsScope::for_challenge_type(42).groups() == 0xffffffffu && FactsScope::for_challenge_type(53) == FactsScope::all(), "other types read everything");
    // The round's scope: a game running Skate 3's own graph reads everything, else the lobby's net type's game type.
    check(FactsScope::for_round(4, true) == FactsScope::all(), "a 1-Up on Skate 3's own graph reads everything");
    check(FactsScope::for_round(5, false) == FactsScope::for_challenge_type(4) && FactsScope::for_round(0, false) == FactsScope::for_challenge_type(9) &&
              FactsScope::for_round(7, false) == FactsScope::for_challenge_type(31) && FactsScope::for_round(6, false) == FactsScope::for_challenge_type(19) &&
              FactsScope::for_round(200, false) == FactsScope::all(),
          "net challenge types to scopes");
    // Smooth values: the tester's points always, the rest with their groups.
    const FactsScope skate = FactsScope::for_challenge_type(4), spot = FactsScope::for_challenge_type(9);
    int skate_reads = 0, spot_reads = 0, all_reads = 0;
    for (std::size_t i = 0; i < FactsCoder::smooth_values; ++i) {
        skate_reads += skate.reads_smooth(i) ? 1 : 0;
        spot_reads += spot.reads_smooth(i) ? 1 : 0;
        all_reads += FactsScope::all().reads_smooth(i) ? 1 : 0;
    }
    check(skate_reads == 10 && skate.reads_smooth(9) && spot_reads == 10 && spot.reads_smooth(11) && all_reads == 23, "the smooth values each scope reads");

    bool trips = true;
    for (const int type : {4, 8, 9, 15, 19, 31, 32, 42}) {
        const FactsScope scope = FactsScope::for_challenge_type(type);
        FactsCoder sender(scope), receiver(scope);
        for (std::uint32_t tick = 0; tick < 8; ++tick) {
            const auto data = sender.encode(scope.shared(scope_sample(tick)));
            const auto decoded = receiver.decode(data, 3);
            MissionFrame remote_in = scope_sample(tick);
            remote_in.local = false;
            const MissionFrame remote = scope.shared(remote_in);
            if (!decoded || !(*decoded == remote)) {
                if (trips) std::cerr << "facts scope " << type << " tick " << tick << (decoded ? " differs" : " does not decode") << "\n";
                trips = false;
            }
        }
    }
    check(trips, "every scope round trips");

    MissionFrame pushing = scope_sample(3);
    pushing.is_pushing = true;
    const MissionFrame shared = spot.shared(pushing);
    check(shared.position == pushing.tester_base && shared.hom_bail == HomBail{} && shared.hom_score == 0 && shared.manual_time == 0.f && shared.is_pushing && shared.is_teleport_finished && !shared.vote &&
              shared.tricks_ended.size() == 1,
          "the shared frame drops what no other console reads");
    check(FactsScope::all().shared(pushing).hom_bail.bone_damage_levels[4] == 2, "everything keeps the bail");
    const MissionFrame activity = FactsScope::for_challenge_type(42).shared(pushing);
    check(activity.manual_time == pushing.manual_time && activity.is_in_state_ground, "an activity reads every player's own state");
    check(skate.shared(pushing).current_air_initial_scorable == -1 && skate.shared(pushing).current_gesture == GESTURE_NONE && spot.shared(pushing).deck_speed == 0.f, "out-of-scope groups stay at their defaults");

    {
        MissionFrame frame = skate.shared(scope_sample(0));
        frame.surface_speed = 7.f;
        frame.hom_bail.bail_speed = 3.f;
        FactsCoder scoped(skate), everything;
        const auto a = scoped.encode(frame), b = everything.encode(frame);
        const auto decoded = FactsCoder(skate).decode(a, 3);
        check(a.size() + 4 <= b.size() && decoded && decoded->surface_speed == 0.f && decoded->hom_bail.bail_speed == 0.f && decoded->deck_speed == frame.deck_speed,
              "a scope sends only the smooth values it reads");
        check(!FactsCoder(spot).decode(a, 3) || !(*FactsCoder(spot).decode(a, 3) == *decoded), "another scope does not read a scope's facts alike");
    }
    {
        const FactsScope best = FactsScope::for_challenge_type(8);
        FactsCoder sender;
        const MissionFrame frame = best.shared(scope_sample(0));
        (void)sender.encode(frame);
        (void)sender.encode(frame);
        check(sender.encode(frame).size() <= 4, "an unchanged tick is a few bytes");
        FactsCoder moving_sender;
        for (const std::uint32_t tick : {0u, 1u, 2u, 4u, 5u}) (void)moving_sender.encode(best.shared(scope_sample(tick)));
        check(moving_sender.encode(best.shared(scope_sample(6))).size() <= 12, "a skater moving steadily is a few bytes");
        FactsCoder event_sender;
        MissionFrame still = best.shared(scope_sample(0));
        still.tester_base = still.tester_top = still.tester_centre_of_mass = {0.f, 0.f, 0.f};
        still.deck_speed = still.surface_speed = 0.f;
        (void)event_sender.encode(still);
        (void)event_sender.encode(still);
        MissionFrame landed = still;
        FinishedAir air;
        air.landed_successfully = true;
        air.first_scorable_id = 9;
        air.height_to_peak = 1.5f;
        landed.finished_air = air;
        const auto landing = event_sender.encode(landed).size(), after = event_sender.encode(still).size();
        check(landing > 12 && after <= 8, "an event costs one tick");
    }
    const MissionFrame all_shared = FactsScope::all().shared(scope_sample(3));
    const MissionFrame standing = standing_frame(all_shared);
    check(standing.tester_base == all_shared.tester_base && !standing.finished_air && standing.tricks_ended.empty() && !standing.is_teleport_finished && standing.hom_bail == all_shared.hom_bail,
          "a standing frame keeps the state and drops the events");
}

// ---- a player's look in the Recipe message (remote_look.hpp) ----
struct BigWriter { // the Rust replay archive's codec and the game's recipe stream: big-endian
    Bytes b;
    void u8(std::uint8_t v) { b.push_back(v); }
    void u32(std::uint32_t v) { for (int s = 24; s >= 0; s -= 8) b.push_back(std::uint8_t(v >> s)); }
    void u64(std::uint64_t v) { u32(std::uint32_t(v >> 32)); u32(std::uint32_t(v)); }
    void f32(float v) { std::uint32_t bits; std::memcpy(&bits, &v, 4); u32(bits); }
    void str32(std::string_view s) { u32(std::uint32_t(s.size())); b.insert(b.end(), s.begin(), s.end()); }
    void str64(std::string_view s) { u64(s.size()); b.insert(b.end(), s.begin(), s.end()); }
};

// A small recipe as a Skate 2 game packs one (CharacterEntity::Pack v7): `components` parts of one model with LODs 0 and 2.
Bytes skate2_recipe(std::uint32_t components = 1, bool customized = true) {
    BigWriter w;
    w.u32(7); w.str32("cas_db"); w.u32(3); w.u32(15); w.u32(3);
    w.u32(components);
    for (std::uint32_t c = 0; c < components; ++c) {
        w.str32("Hair");
        w.u32(1);
        w.u64(0x1111); w.u32(2);
        for (const std::uint8_t level : {std::uint8_t(0), std::uint8_t(2)}) {
            w.u8(level); w.u64(0x2222u + level); w.u64(0xABCDEF0123456789ull + level);
            w.u32(1); w.u32(1); w.u64(0x3333); w.u32(2);
            w.str32("diffuse"); w.u64(0x4444);
            w.str32("normal"); w.u64(0x5555);
        }
    }
    w.u8(customized ? 1 : 0);
    if (customized) {
        w.u32(2); w.u8(1);
        w.u32(13); w.u32(1); // one colour: a value over the cap and one that is not a number
        w.u32(5); w.f32(.5f); w.f32(20.f); w.f32(std::nanf("")); w.f32(.1f); w.f32(.2f); w.f32(.3f); w.u64(0x1111); w.u64(0x3333);
        w.u32(5); w.u32(1); w.str32("some/path"); w.u64(1); w.u64(2); w.u64(3); w.u8(0); w.u8(2);
        w.u32(5); w.u32(1); w.u8(1); w.u8(2);
        w.u32(2); w.f32(9.f); w.f32(-.25f);
    }
    while (w.b.size() % 4) w.u8(0);
    w.u32(std::uint32_t(w.b.size()));
    return w.b;
}

// The whole version 1 blob around a recipe (Rust remote_skater.rs encode_character): `bones` hierarchy bones, one skinning
// part whose second remap entry is `remap`.
Bytes skate2_blob(const Bytes& recipe, std::string_view category = "createacharacter", std::uint64_t bones = 3, std::uint64_t remap = 1) {
    BigWriter w;
    w.u8(1);
    w.u64(1); w.str64(category); w.u64(recipe.size()); w.b.insert(w.b.end(), recipe.begin(), recipe.end());
    w.u64(1); w.u64(0); w.u8(0);
    w.u64(bones); for (std::uint64_t k = 0; k < bones * 16; ++k) w.f32(0.f);
    w.u64(1);
    w.u64(0); w.u64(0); w.u64(0); w.u64(2); w.u64(0); w.u64(remap); w.u64(0); w.u64(2);
    w.u64(1);
    w.u64(bones); for (std::uint64_t k = 0; k < bones; ++k) w.u32(0xffffffffu);
    w.u8(1); w.u64(0);
    w.u64(1); w.str64("body"); w.u64(0); w.u64(bones);
    w.u64(bones); for (std::uint64_t k = 0; k < bones * 12; ++k) w.f32(0.f);
    w.u64(bones); for (std::uint64_t k = 0; k < bones * 16; ++k) w.f32(0.f);
    w.u64(0); w.u64(1); for (int k = 0; k < 14; ++k) w.u64(0);
    for (int k = 0; k < 6; ++k) w.f32(0.f);
    return w.b;
}

void remote_looks() {
    using Format = DecodedLook::Format;
    using Kind = Skate3Look::Kind;
    check(decode_look({}).format == Format::Empty, "no bytes: no look");
    {
        const Bytes stock = encode_skate3_look({});
        check(stock == Bytes({'S', '3', 1, 0}), "the stock look's bytes");
        const auto look = decode_look(stock);
        check(look.format == Format::Skate3 && look.skate3.kind == Kind::Default, "the stock look decodes");
    }
    {
        const Bytes pro = encode_skate3_look({Kind::Marquee, "danny_way"});
        check(pro.size() == 5 + 9 && pro[0] != 1, "a pro's look is its recipe name; a Skate 2 game does not read it as its version 1");
        const auto look = decode_look(pro);
        check(look.format == Format::Skate3 && look.skate3 == Skate3Look{Kind::Marquee, "danny_way"}, "a pro's look round trip");
        check(decode_look(ByteSpan(pro).first(pro.size() - 1)).format == Format::Unknown, "a cut name is refused");
        Bytes extended = pro;
        extended.push_back(7);
        check(decode_look(extended).skate3.text == "danny_way", "bytes after the look are ignored");
        check(encode_skate3_look({Kind::Marquee, "../danny"}) == Bytes({'S', '3', 1, 0}), "a name that could be a path is not sent");
        Bytes hostile{'S', '3', 1, 1, 8, '.', '.', '/', '.', '.', '/', 'x', 'y'};
        const auto refused = decode_look(hostile);
        check(refused.format == Format::Unknown && !refused.error.empty(), "a received name that could be a path is refused");
        check(!valid_look_name("") && !valid_look_name("Danny") && !valid_look_name(std::string(49, 'a')) && valid_look_name("ai_skater_03"), "recipe names");
        hostile = {'S', '3', 2, 0};
        check(decode_look(hostile).format == Format::Unknown, "another format byte is refused");
    }
    {
        const std::string text = "select\tArm\tc1bfb2aab883833c\t2c7f3817001721df\r\n"
                                 "select\tSkateBoard\ta841a65d5c4dd593\t000044e603e38817\n"
                                 "scalar\tmorphs.local_nose_width\t0.25\nscalar\tmorphs.fat\t0\nscalar\ttruck\t0.3\nposture\t2\n"
                                 "colour\t1\tmedium_brown_hair\ntint\tHair\t0.02,0.01,0.01\t0.05,0.03,0.01\n"
                                 "stamp\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\nmale\t1\ncorrected\n";
        const std::string kept = checked_profile_text(text);
        check(kept == "select\tArm\tc1bfb2aab883833c\t2c7f3817001721df\nselect\tSkateBoard\ta841a65d5c4dd593\t000044e603e38817\n"
                      "scalar\tmorphs.local_nose_width\t0.25\nscalar\tmorphs.fat\t0\ntint\tHair\t0.02,0.01,0.01\t0.05,0.03,0.01\n"
                      "stamp\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\nmale\t1\n",
              "the profile text keeps the lines a builder reads");
        check(checked_profile_text(kept) == kept, "a checked text checks to itself");
        // ==== face hair ==== the brow colour and the added styles travel as tints of slots no part has, which every build accepts
        const std::string face = "select\tArm\t12\t12\ntint\tFaceBrow\t0.5,0.1,0.1\t0.5,0.1,0.1\n"
                                 "tint\tFaceHair_s2_goatee\t0.1,0.1,0.1\t0.1,0.1,0.1\n"
                                 "tint\tFaceBeard\t0.6,0.3,0.1\t0.6,0.3,0.1\n"; // (2026-12-10) the game's beard in its own colour
        check(checked_profile_text(face) == face, "the face hair lines are kept");
        const Bytes created = encode_skate3_look({Kind::Created, text});
        const auto look = decode_look(created);
        check(look.format == Format::Skate3 && look.skate3.kind == Kind::Created && look.skate3.text == kept, "a created skater's look round trip");
        check(decode_look(ByteSpan(created).first(created.size() - 3)).format == Format::Unknown, "a cut text is refused");
        for (const char* bad : {"select\tArm\tzz\t12\n", "select\tArm/..\t12\t12\n", "select\tArm\t12\n", "scalar\tmorphs.fat\tnan\n", "scalar\tmorphs.fat\t1e99\n",
                                "tint\tHair\t1,2\t1,2,3\n", "stamp\tHat\t12\t0\t1\t-1\t-1\t12\n", "male\t2\n", "run\tsomething\n", "male\t1\n"})
            check(checked_profile_text(bad).empty(), std::string("a profile text is refused whole: ") + bad);
        check(encode_skate3_look({Kind::Created, "run\tsomething\n"}) == Bytes({'S', '3', 1, 0}), "a text that does not check is not sent");
        // ==== Custom Cosmetics / hex colours ==== (user, 2026-11-30: two clients in custom cosmetics each saw their own skater twice,
        // because the text of such a skater was refused whole and both sent the stock look): the lines those features write are kept
        {
            const std::string custom = "select\tOuterTorso\tc1bfb2aab883833c\t2c7f3817001721df\nselect\tAccessory_1\ta841a65d5c4dd593\t000044e603e38817\n"
                                       "tint\tOuterTorso\t0.5,0.4,0.3\t0.9,0.8,0.7\twhole\ntint\tHair\t0.02,0.01,0.01\t0.05,0.03,0.01\n"
                                       "skin\tOuterTorso\t1122334455667788\taabbccddeeff0011\n"
                                       "stamp_png\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\tlocal/graphics/mine.png\t7\n"
                                       "stamp\tHat\t00000c4c03e38817\t0\t1\t-1\t-1\t4\nmale\t1\ncorrected\n";
            std::string why = "x";
            const std::string kept_custom = checked_profile_text(custom, &why);
            check(why.empty() && kept_custom.find("\twhole\n") != std::string::npos && kept_custom.find("skin\tOuterTorso\t1122334455667788\taabbccddeeff0011\n") != std::string::npos &&
                      kept_custom.find("stamp_png") == std::string::npos && kept_custom.find("select\tAccessory_1\t") != std::string::npos && kept_custom.find("stamp\tHat\t") != std::string::npos,
                  "a custom-cosmetics skater's text is kept (a whole tint, a skin line, the extras), a graphic line that names a path left out");
            check(checked_profile_text(kept_custom) == kept_custom, "and checks to itself");
            check(decode_look(encode_skate3_look({Kind::Created, custom})).skate3.text == kept_custom, "and goes through the Recipe");
            check(checked_profile_text("select\tArm\t1\t2\ntint\tHair\t0.1,0.1,0.1\t0.2,0.2,0.2\tpart\n", &why).empty() && why == "line 2 (tint)", "a tint's fifth field is only 'whole'; the refusal names the line");
            check(checked_profile_text("select\tArm\t1\t2\nskin\tOuterTorso\tzz\t1\n").empty(), "a skin line's ids are hex");
            check(checked_profile_text("male\t1\n", &why).empty() && why == "no part selected", "no part selected");
            // ==== griptape ==== its colour and a game graphic go (an older build takes the lines too), the player's own picture's line too
            // (==== custom pictures online ==== 2026-12-10: a receiver draws it from the item the sender's game sends)
            const std::string grip = "select\tSkateBoard\t1\t2\ntint\tGripColour\t0.2,0.4,0.6\t0.2,0.4,0.6\ntint\tGripGraphic_00000c4c03e38817\t1,2,0\t0,0,0\n";
            const std::string grip_picture = "stamp_png\tGripGraphic\t0\t0\t1\t0\t0\t0\tlocal-png:mine.png\tmedia5:1:2\n";
            check(checked_profile_text(grip + grip_picture, &why) == grip + grip_picture && why.empty(), "a griptape's lines");
            // ==== custom pictures online ==== a picture line is kept only when every field reads; else it is dropped, not a refusal
            for (const char* moving : {"local-png:clip.mp4", "local-png:Spin 2.GIF", "local-png:a-b_c.jpeg"}) {
                const std::string line = std::string("stamp_png\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\t") + moving + "\tmedia5:10:20\n";
                check(checked_profile_text(grip + line) == grip + line, std::string("a picture line is kept: ") + moving);
            }
            for (const char* bad : {"stamp_png\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\tnet-png:x.png\tnet\n",         // only the sender's own names
                                    "stamp_png\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\tlocal-png:../x.png\tmedia5:1:2\n", // no path
                                    "stamp_png\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\tlocal-png:x.exe\tmedia5:1:2\n",    // a picture's name
                                    "stamp_png\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\tlocal-png:x.png\tmedia5/1\n",      // the revision's characters
                                    "stamp_png\tOuterTorso\tzz\t0\t1\t-1\t-1\t1\tlocal-png:x.png\tmedia5:1:2\n",                  // a hex material
                                    "stamp_png\tOuterTorso\t00000c4c03e38817\tnan\t1\t-1\t-1\t1\tlocal-png:x.png\tmedia5:1:2\n",  // numbers
                                    "stamp_png\tOuterTorso\t00000c4c03e38817\t0\t1\t-1\t-1\t1\tlocal-png:x.png\n"})               // ten fields
                check(checked_profile_text(grip + bad, &why) == grip && why.empty(), std::string("a picture line that does not read is dropped: ") + bad);
        }
        check(checked_profile_text(std::string(SKATE3_LOOK_TEXT + 1, 'a')).empty(), "a text over the limit is refused");
        std::string many;
        for (std::size_t k = 0; k <= SKATE3_LOOK_LINES; ++k) many += "male\t1\n";
        check(checked_profile_text("select\tArm\t1\t2\n" + many).empty(), "too many lines are refused");
    }
    { // ==== foreign cosmetics ==== a skater wearing a Skate 2 cap and a Skate 1 tee, with how it is drawn without those games
        const std::string text = "select\tHat\t5332aaaaaaaaaaaa\t0000000000000001\n"
                                 "select\tOuterTorso\t53311111111111111\t0000000000000002\n" // 17 digits: refused below
                                 "male\t1\n";
        check(checked_profile_text(text).empty(), "an id of more than 16 digits is refused");
        const std::string sent = "select\tArm\taf71f8ae8ef28d10\t0000557b03e38817\n"
                                 "select\tHat\t5332aaaaaaaaaaaa\t0000000000000001\n"
                                 "select\tOuterTorso\t5331111111111111\t0000000000000002\n"
                                 "tint\tHair\t0.02,0.01,0.01\t0.05,0.03,0.01\nmale\t1\n"
                                 "without\t1\tArm\taf71f8ae8ef28d10\t0000557b03e38817\n" // without Skate 2: no hat, the Skate 1 tee kept
                                 "without\t1\tOuterTorso\t5331111111111111\t0000000000000002\n"
                                 "without\t2\tArm\tc1bfb2aab883833c\t2c7f3817001721df\n" // without Skate 1: the default top, its arms
                                 "without\t2\tHat\t5332aaaaaaaaaaaa\t0000000000000001\n"
                                 "without\t2\tOuterTorso\ta3a732c5dd7e7e2c\t0000129b03e38817\n"
                                 "without\t3\tArm\tc1bfb2aab883833c\t2c7f3817001721df\n"
                                 "without\t3\tOuterTorso\ta3a732c5dd7e7e2c\t0000129b03e38817\n";
        const auto kept = checked_profile_text(sent);
        check(kept == sent, "the without lines are kept and checked");
        check(foreign_bit(0x5332aaaaaaaaaaaaull) == 1 && foreign_bit(0x5331111111111111ull) == 2 && foreign_bit(0xaf71f8ae8ef28d10ull) == 0,
              "the games by the model's marker");
        const std::string all = "select\tArm\taf71f8ae8ef28d10\t0000557b03e38817\nselect\tHat\t5332aaaaaaaaaaaa\t0000000000000001\n"
                                "select\tOuterTorso\t5331111111111111\t0000000000000002\ntint\tHair\t0.02,0.01,0.01\t0.05,0.03,0.01\nmale\t1\n";
        check(profile_text_for(kept, 0) == all, "a receiver with both games draws the skater's own parts");
        check(profile_text_for(kept, 2) == "select\tArm\tc1bfb2aab883833c\t2c7f3817001721df\nselect\tHat\t5332aaaaaaaaaaaa\t0000000000000001\n"
                                           "select\tOuterTorso\ta3a732c5dd7e7e2c\t0000129b03e38817\ntint\tHair\t0.02,0.01,0.01\t0.05,0.03,0.01\nmale\t1\n",
              "a receiver without Skate 1 draws the sender's parts without it (tints and the rest kept)");
        check(profile_text_for(kept, 3) == "select\tArm\tc1bfb2aab883833c\t2c7f3817001721df\nselect\tOuterTorso\ta3a732c5dd7e7e2c\t0000129b03e38817\n"
                                           "tint\tHair\t0.02,0.01,0.01\t0.05,0.03,0.01\nmale\t1\n",
              "a receiver without either game draws the sender's parts without both");
        check(profile_text_for(all, 3) == all, "an older sender (no without lines): the text as it is");
        const std::string only_s2 = "select\tHat\t5332aaaaaaaaaaaa\t0000000000000001\nmale\t1\nwithout\t1\tArm\taf71f8ae8ef28d10\t0000557b03e38817\n";
        check(profile_text_for(only_s2, 3) == "select\tArm\taf71f8ae8ef28d10\t0000557b03e38817\nmale\t1\n",
              "a receiver without both games, a skater wearing Skate 2 only: the lines without Skate 2");
        for (const char* bad : {"select\tArm\t1\t2\nwithout\t8\tArm\t1\t2\n", "select\tArm\t1\t2\nwithout\t0\tArm\t1\t2\n",
                                "select\tArm\t1\t2\nwithout\t1\tArm\t1\n", "select\tArm\t1\t2\nwithout\t1\tArm/..\t1\t2\n"})
            check(checked_profile_text(bad).empty(), std::string("a bad without line refuses the text: ") + bad);
        // ==== marquee items ==== a marquee cap (marker 0x534D, bit 4) with a Skate 2 tee: masks 4, 1 and 5 are sent and must check
        const std::string marquee = "select\tHat\t534d000000000001\t0000000000000001\n"
                                    "select\tOuterTorso\t5332bbbbbbbbbbbb\t0000000000000002\nmale\t1\n"
                                    "without\t1\tOuterTorso\ta3a732c5dd7e7e2c\t0000129b03e38817\n"
                                    "without\t1\tHat\t534d000000000001\t0000000000000001\n"
                                    "without\t4\tOuterTorso\t5332bbbbbbbbbbbb\t0000000000000002\n"
                                    "without\t5\tOuterTorso\ta3a732c5dd7e7e2c\t0000129b03e38817\n";
        check(foreign_bit(0x534d000000000001ull) == 4, "a marquee model's bit");
        const auto marquee_kept = checked_profile_text(marquee);
        check(marquee_kept == marquee, "the without lines of a skater wearing marquee items (masks 4 and 5) are kept");
        check(profile_text_for(marquee_kept, 4) == "select\tOuterTorso\t5332bbbbbbbbbbbb\t0000000000000002\nmale\t1\n",
              "a receiver without the marquee items draws the sender's parts without them");
    }
    {
        const Bytes blob = skate2_blob(skate2_recipe());
        const auto look = decode_look(blob);
        check(look.format == Format::Skate2, "a Skate 2 game's character decodes" + (look.error.empty() ? std::string() : ": " + look.error));
        const auto& s = look.skate2;
        check(s.category == "createacharacter" && s.schema == "cas_db" && s.components.size() == 1 && s.components[0].name == "Hair", "its recipe's names");
        check(s.components[0].models.size() == 1 && s.components[0].models[0].lods.size() == 2 && s.components[0].models[0].lods[1].level == 2 &&
                  s.components[0].models[0].lods[0].arena == 0xABCDEF0123456789ull,
              "its LODs name their mesh files");
        const auto& material = s.components[0].models[0].lods[0].instances.at(0).at(0);
        check(material.asset == 0x3333 && material.parameters.size() == 2 && material.parameters[1].channel == "normal" && material.parameters[1].texture == 0x5555,
              "its materials name their textures");
        check(s.customized && s.male && s.colours.size() == 1 && s.colours[0].key == 5 && s.colours[0].base[1] == 8.f && s.colours[0].base[2] == 1.f &&
                  s.colours[0].model == 0x1111 && s.colours[0].material == 0x3333,
              "its colours, held to the sender's range");
        check(s.morphs.size() == 2 && s.morphs[0] == 4.f && s.morphs[1] == -.25f && s.bones == 3 && s.lod_level == 0, "its body weights and hierarchy size");
        check(decode_look(skate2_blob(skate2_recipe(1, false), "marquee")).format == Format::Skate2, "a pro's character (no customizations)");

        Bytes trailing = blob;
        trailing.push_back(0);
        check(decode_look(trailing).format == Format::Unknown, "bytes after the character are refused");
        check(decode_look(skate2_blob(skate2_recipe(), "createacharacter", 3, 3)).format == Format::Unknown, "a bone remap outside the hierarchy is refused");
        check(decode_look(skate2_blob(skate2_recipe(), "vehicle")).format == Format::Unknown, "a category no player has is refused");
        check(decode_look(skate2_blob(skate2_recipe(33))).format == Format::Unknown, "more parts than any look has are refused");
        check(decode_look(skate2_blob(skate2_recipe(32))).format == Format::Skate2, "32 parts are a look");
        Bytes footer = skate2_recipe();
        footer.back() ^= 1;
        check(decode_look(skate2_blob(footer)).format == Format::Unknown, "a recipe whose size footer is wrong is refused");
        bool all_refused = true;
        for (std::size_t cut = 1; cut < blob.size(); ++cut) all_refused = all_refused && decode_look(ByteSpan(blob).first(cut)).format == Format::Unknown;
        check(all_refused, "a character cut anywhere is refused");
        // counts far over the bytes sent: refused before anything is allocated
        for (std::size_t at = 1; at + 8 <= blob.size(); at += 8) {
            Bytes huge = blob;
            for (std::size_t k = 0; k < 8; ++k) huge[at + k] = 0xff;
            (void)decode_look(huge);
        }
        Bytes noise(4096, 0xA5);
        noise[0] = 1;
        check(decode_look(noise).format == Format::Unknown, "noise under the version byte is refused");
        check(decode_look(Bytes(128 * 1024 + 1, 1)).format == Format::Unknown, "more than a recipe holds is refused");
        check(decode_look(Bytes{2, 0, 0}).error == "character format 2", "a version this game does not know says so");
    }
    { // this port's skater as a Skate 2 character (encode_skate2_look), with its own look riding along
        const Bytes recipe = skate2_recipe(1, false);
        std::string schema;
        const auto parts = recipe_components(recipe, &schema);
        check(schema == "cas_db" && parts.size() == 1 && parts[0].name == "Hair" && parts[0].models.size() == 1 && parts[0].models[0].lods.size() == 2 &&
                  parts[0].models[0].lods[1].arena == 0xABCDEF0123456789ull + 2,
              "a recipe's parts are listed whatever its customizations");
        Skate2LookWrite w;
        w.skate3_recipe = recipe;
        w.male = false;
        w.colours = {{1, {.5f, .25f, 9.f}, {.1f, .2f, .3f}, 0x1111, 0x3333}};
        w.morphs.assign(21, .5f);
        w.morphs[3] = -.25f;
        w.parents = {-1, 0, 1};
        w.bind.assign(3, {1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1});
        w.hierarchy_inverse_bind.assign(3, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1});
        w.parts = {{0, 0, 0, {0, 1}, 0, 2}};
        w.hips = 1;
        w.board = 2;
        const std::string text = "select\tArm\tc1bfb2aab883833c\t2c7f3817001721df\nmale\t0\n";
        w.embedded_look = encode_skate3_look({Kind::Created, text});
        std::string why;
        const Bytes blob = encode_skate2_look(w, &why);
        check(!blob.empty() && blob[0] == 1, "a Skate 2 character is written" + (why.empty() ? std::string() : ": " + why));
        const auto look = decode_look(blob);
        check(look.format == Format::Skate3 && look.embedded && look.skate3.kind == Kind::Created && look.skate3.text == checked_profile_text(text),
              "this port's own look comes back out of the Skate 2 character" + (look.error.empty() ? std::string() : ": " + look.error));
        const auto& s = look.skate2;
        check(s.category == "createacharacter" && s.components.size() == 1 && s.customized && !s.male && s.bones == 3 && s.lod_level == 0,
              "the Skate 2 character's recipe and hierarchy as written");
        check(s.colours.size() == 1 && s.colours[0].key == 1 && s.colours[0].base[2] == 8.f && s.colours[0].model == 0x1111 && s.morphs.size() == 21 && s.morphs[3] == -.25f,
              "its tints (held to the range a Skate 2 game reads) and its 21 body weights");
        w.embedded_look.clear();
        const auto plain = decode_look(encode_skate2_look(w));
        check(plain.format == Format::Skate2 && !plain.embedded && plain.skate2.embedded_look.empty(), "without this port's look it is a Skate 2 character only");
        Skate2LookWrite bad = w;
        bad.parents.push_back(0);
        check(encode_skate2_look(bad, &why).empty() && !why.empty(), "a hierarchy that does not fit its bind pose is not written");
        bad = w;
        bad.parts[0].remap = {0, 3};
        check(encode_skate2_look(bad).empty(), "a bone remap outside the hierarchy is not written");
        bad = w;
        bad.morphs.resize(20);
        check(encode_skate2_look(bad).empty(), "body weights are none or 21");
        Bytes broken = encode_skate2_look(w);
        broken.resize(broken.size() - 1);
        check(decode_look(broken).format == Format::Unknown, "a cut Skate 2 character of this port's is refused");
    }
}

// Characters real Skate 2 Rust port games sent (kept by SKATE3_ONLINE_RECIPE_DUMP into the ignored
// research/private/online-looks: rust-default-tutorial_male.bin = the game's default skater, rust-created-cas_db.bin = a
// created skater). Skipped when the folder is not there.
void captured_looks(const std::filesystem::path& folder) {
    std::error_code ec;
    if (!std::filesystem::is_directory(folder, ec)) {
        std::cout << "online_net_tests: no captured characters in " << folder.string() << " (skipped)\n";
        return;
    }
    std::size_t seen = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
        if (entry.path().extension() != ".bin") continue;
        std::ifstream in(entry.path(), std::ios::binary);
        const Bytes blob((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const auto look = decode_look(blob);
        const std::string name = entry.path().filename().string();
        ++seen;
        check(look.format == DecodedLook::Format::Skate2, name + " decodes as a Skate 2 character" + (look.error.empty() ? std::string() : ": " + look.error));
        if (look.format != DecodedLook::Format::Skate2) continue;
        const auto& s = look.skate2;
        std::size_t lods = 0;
        for (const auto& component : s.components)
            for (const auto& model : component.models) lods += model.lods.size();
        check(s.bones == 148 && !s.components.empty() && lods >= s.components.size(), name + ": the Skate 2 hierarchy and a LOD for every part");
        if (name == "rust-default-tutorial_male.bin") check(s.category == "marquee" && s.schema == "tutorial_male" && s.components.size() == 10 && !s.customized, name + ": the default skater's recipe");
        if (name == "rust-created-cas_db.bin") check(s.category == "createacharacter" && s.schema == "cas_db" && s.customized && s.morphs.size() == 21 && !s.colours.empty(), name + ": a created skater's recipe, colours and body weights");
        bool cut_refused = true; // cut at a few places: refused, never read past the end
        for (const std::size_t cut : {blob.size() - 1, blob.size() / 2, std::size_t{100}, std::size_t{9}}) cut_refused = cut_refused && decode_look(ByteSpan(blob).first(cut)).format == DecodedLook::Format::Unknown;
        check(cut_refused, name + ": refused when cut");
    }
    std::cout << "online_net_tests: " << seen << " captured character(s) checked\n";
}

// The audio record (audio_record.hpp): the Rust port's layout (123 floats; 35 integers then 2 words of 43 flags), a round
// trip, a short list refused, and the positions about the root (the Rust test `records_round_trip`).
void audio_records() {
    SkaterAudioRecord record;
    const auto [empty_floats, empty_words] = flatten(record);
    check(empty_floats.size() == 123 && empty_words.size() == 37, "audio record layout: 123 floats, 37 words");
    record.centre_of_mass = {1.f, 2.f, 3.f, 0.f};
    record.wheel_pos[3] = {-4.f, 5.5f, 6.f, 1.f};
    record.is_manual = true;
    record.wheel_landed = {true, false, true, false};
    record.averaged_skeleton_collision_info.is_face_contact = true;
    record.raw_scorable_id = -7;
    record.hom_score = 1234;
    record.hom_effect_enabled = true;
    const auto [floats, words] = flatten(record);
    check(unflatten(floats, words) == record, "audio record round trip");
    check(!unflatten(std::vector<float>(floats.begin(), floats.begin() + 10), words), "a short audio record is refused");
    check(!unflatten(floats, std::vector<std::uint32_t>(words.begin(), words.begin() + 3)), "an audio record without its words is refused");
    const std::array<float, 3> root{100.f, -40.f, 900.f};
    const auto relative = relative_to_root(record, root);
    check(relative.wheel_pos[3] == Lanes{-104.f, 45.5f, -894.f, 1.f}, "audio record positions about the root");
    check(at_root(relative, root) == record, "audio record positions back at the root");
    // This port's own flag (the board dark side up) rides in the top bit of the last flag word: the layout's counts stay Skate
    // 2's, every flag Skate 2 reads is untouched, and a record without the bit (a Skate 2 game's) reads it false.
    SkaterAudioRecord dark = record;
    dark.ce_board_dark = true;
    const auto [dark_floats, dark_words] = flatten(dark);
    check(dark_floats == floats && dark_words.size() == words.size(), "the dark flag adds no value to the record");
    check(dark_words.back() == (words.back() | 0x80000000u) && (words.back() & 0x80000000u) == 0, "the dark flag is the last flag word's top bit, free in Skate 2's layout");
    const auto dark_back = unflatten(dark_floats, dark_words);
    check(dark_back && dark_back->ce_board_dark && *dark_back == dark, "the dark flag comes back");
    check(!unflatten(floats, words)->ce_board_dark, "a record without the bit is not dark");
}

// ==== custom items ==== (ce_items.hpp) the container and the item messages: round trips, every rule refused, and corrupted bytes
// either refused or read back exactly (never a crash, never a value outside the rules).
items::Item test_item(bool mesh) {
    using items::Item;
    Item item;
    item.pack = "ce_props";
    item.key = "chain_1_f";
    item.name = "Wallet Chain (1 strand)";
    item.model = 0x1234567890abcdefull;
    item.material = 0x0fedcba987654321ull;
    item.cloth = 0.03f;
    item.flags = Item::Rope | Item::OverClothes;
    Item::Texture t;
    t.role = Item::Image;
    t.format = Item::Bc1;
    t.width = 8;
    t.height = 4;
    t.data.assign(items::texture_bytes(t.format, t.width, t.height), 0x5a);
    item.textures.push_back(t);
    if (mesh) {
        item.slot = "Belt";
        Item::Shape m;
        m.joints = {"Hips", "LeftUpLeg"};
        m.positions = {{0.f, 1.f, 0.f}, {0.1f, 1.f, 0.f}, {0.f, 1.1f, 0.05f}, {0.1f, 1.1f, 0.05f}};
        m.normals = {{0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}, {0.f, 0.f, 1.f}};
        m.uvs = {{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}};
        m.joint_index = {{0, 1, 0, 0}, {0, 0, 0, 0}, {1, 0, 0, 0}, {1, 1, 0, 0}};
        m.weights = {{0.5f, 0.5f, 0.f, 0.f}, {1.f, 0.f, 0.f, 0.f}, {1.f, 0.f, 0.f, 0.f}, {0.25f, 0.75f, 0.f, 0.f}};
        m.indices = {0, 1, 2, 2, 1, 3};
        item.meshes.push_back(m);
    }
    return item;
}

void custom_items() {
    using items::Item;
    for (const bool mesh : {false, true}) {
        const Item item = test_item(mesh);
        const Bytes bytes = items::encode_item(item);
        check(items::decode_item(bytes) == item, mesh ? "custom item with a mesh round trip" : "custom item round trip");
        // every cut and every extra byte refused
        bool cuts = true;
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            try { (void)items::decode_item(ByteSpan(bytes.data(), n)); cuts = false; } catch (const DecodeError&) {}
        }
        check(cuts, "every truncated custom item is refused");
        Bytes longer = bytes;
        longer.push_back(0);
        bool trailing = false;
        try { (void)items::decode_item(longer); } catch (const DecodeError&) { trailing = true; }
        check(trailing, "a custom item with a trailing byte is refused");
        // corrupted bytes: refused, or read as exactly those bytes (so whatever passes holds every rule)
        std::uint32_t seed = mesh ? 99u : 7u;
        const auto next = [&] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
        bool held = true;
        for (int round = 0; round < 20000; ++round) {
            Bytes bad = bytes;
            const int flips = 1 + int(next() % 4);
            for (int f = 0; f < flips; ++f) bad[next() % bad.size()] = std::uint8_t(next());
            try {
                const Item read = items::decode_item(bad);
                if (items::encode_item(read) != bad) held = false;
            } catch (const DecodeError&) {
            } catch (...) { held = false; }
        }
        check(held, "corrupted custom items are refused or read back exactly");
    }
    // each rule, written: the sender's own check
    const auto refused = [](Item item, const char* what) {
        bool ok = false;
        try { (void)items::encode_item(item); } catch (const std::invalid_argument&) { ok = true; }
        check(ok, std::string("a custom item is refused: ") + what);
    };
    { auto i = test_item(false); i.flags = 64; refused(i, "unknown flag"); }
    { auto i = test_item(false); i.pack = ""; refused(i, "empty pack id"); }
    { auto i = test_item(false); i.pack = "../x"; refused(i, "pack id with a slash"); }
    { auto i = test_item(false); i.key = std::string(129, 'a'); refused(i, "long key"); }
    { auto i = test_item(false); i.name = "a\"b"; refused(i, "name with a quote"); }
    { auto i = test_item(false); i.slot = "Belt1"; refused(i, "slot with a digit"); }
    { auto i = test_item(false); i.location = "Lip"; refused(i, "location in capitals"); }
    { auto i = test_item(false); i.cloth = std::nanf(""); refused(i, "NaN cloth"); }
    { auto i = test_item(false); i.cloth = 0.6f; refused(i, "cloth past 0.5"); }
    { auto i = test_item(false); i.textures[0].width = 12; refused(i, "texture not a power of two"); }
    { auto i = test_item(false); i.textures[0].width = 2048; refused(i, "texture past 1024"); }
    { auto i = test_item(false); i.textures[0].data.pop_back(); refused(i, "texture data short"); }
    { auto i = test_item(false); i.textures[0].format = 2; refused(i, "texture format"); }
    { auto i = test_item(false); i.textures.push_back(i.textures[0]); refused(i, "texture role twice"); }
    { auto i = test_item(false); i.textures[0].role = Item::Normal; refused(i, "no image"); }
    { auto i = test_item(true); i.flags |= Item::WearStyle; i.meshes[0].role = Item::SkinMesh; refused(i, "wear style without its mesh"); }
    { auto i = test_item(true); i.meshes[0].positions[1][0] = INFINITY; refused(i, "infinite position"); }
    { auto i = test_item(true); i.meshes[0].positions[1][1] = 9.f; refused(i, "position past 8"); }
    { auto i = test_item(true); i.meshes[0].normals[0][2] = 3.f; refused(i, "normal past 2"); }
    { auto i = test_item(true); i.meshes[0].uvs[0][0] = 100.f; refused(i, "uv past 64"); }
    { auto i = test_item(true); i.meshes[0].joint_index[2][0] = 2; refused(i, "joint index past the joints"); }
    { auto i = test_item(true); i.meshes[0].weights[0][0] = -0.1f; refused(i, "negative weight"); }
    { auto i = test_item(true); i.meshes[0].indices[4] = 4; refused(i, "index past the vertices"); }
    { auto i = test_item(true); i.meshes[0].indices.pop_back(); refused(i, "index count not a multiple of 3"); }
    { auto i = test_item(true); i.meshes[0].joints[0] = "Hips.001"; refused(i, "joint name with a dot"); }
    { auto i = test_item(true); i.meshes[0].normals.pop_back(); refused(i, "normals short"); }
    { auto i = test_item(true); i.meshes.push_back(i.meshes[0]); refused(i, "mesh role twice"); }
    // each rule, read: bytes the writer would not make
    const auto unread = [](Bytes bytes, const char* what) {
        bool ok = false;
        try { (void)items::decode_item(bytes); } catch (const DecodeError&) { ok = true; }
        check(ok, std::string("custom item bytes are refused: ") + what);
    };
    {
        const Bytes good = items::encode_item(test_item(true));
        Bytes b = good; b[0] = 'X'; unread(b, "magic");
        b = good; b[4] = 2; unread(b, "version");
        b = good; b[6] = 0x40; unread(b, "flags");
        b = good; b[good.size() - 4] = 4; unread(b, "last index past the vertices"); // the last index's low byte
        // the first position's x (offset from the end: indices, weights, joints, uvs, normals, positions)
        const std::size_t v = 4, n = 6, first = good.size() - n * 4 - v * 16 - v * 4 - v * 8 - v * 12 - v * 12;
        b = good; b[first + 3] = 0x7f; b[first + 2] = 0xc0; unread(b, "a NaN position");
        b = good; b[good.size() - n * 4 - v * 16 - v * 4] = 9; unread(b, "a joint index past the joints");
    }
    // the messages
    {
        std::vector<items::ItemRef> refs;
        for (std::uint64_t k = 0; k < 3; ++k) {
            items::ItemRef r;
            r.key = 0xCE5C000000000000ull | k;
            r.hash = sha256(text(std::to_string(k)));
            r.size = std::uint32_t(1000 + k);
            refs.push_back(r);
        }
        const auto back = items::decode_client_item_message(items::manifest_message(refs));
        check(back.kind == items::ClientItemMessage::Kind::Manifest && back.items == refs, "item manifest round trip");
        items::ServerItemMessage m;
        m.kind = items::ServerItemMessage::Kind::Manifest;
        m.user_id = 77;
        m.items = refs;
        const auto server = items::decode_server_item_message(items::encode_server_item_message(m));
        check(server.user_id == 77 && server.items == refs, "item manifest from the server round trip");
        const auto throws_invalid = [](auto&& f) { try { f(); } catch (const std::invalid_argument&) { return true; } return false; };
        const auto throws_decode = [](auto&& f) { try { f(); } catch (const DecodeError&) { return true; } return false; };
        auto twice = refs;
        twice[1].key = twice[0].key;
        check(throws_invalid([&] { (void)items::manifest_message(twice); }), "a manifest with a key twice is refused");
        auto many = std::vector<items::ItemRef>(items::MAX_MANIFEST_ITEMS + 1, refs[0]);
        for (std::size_t k = 0; k < many.size(); ++k) many[k].key = k;
        check(throws_invalid([&] { (void)items::manifest_message(many); }), "a manifest past 24 items is refused");
        auto big = refs;
        for (auto& r : big) r.size = items::MAX_ITEM;
        big.push_back(big[0]); big.back().key = 99;
        big.push_back(big[0]); big.back().key = 98;
        check(throws_invalid([&] { (void)items::manifest_message(big); }), "a manifest past 32 MiB summed is refused");
        auto zero = refs;
        zero[0].size = 0;
        check(throws_invalid([&] { (void)items::manifest_message(zero); }), "an item of no bytes is refused");
        // a server manifest past the limits (written by hand: the writer would not)
        Writer w;
        w.u8(0xC0); w.u64(1); w.varint(25);
        check(throws_decode([&] { (void)items::decode_server_item_message(w.data()); }), "a server manifest past 24 items is refused");
        items::ServerItemMessage chunk;
        chunk.kind = items::ServerItemMessage::Kind::Chunk;
        chunk.hash = refs[0].hash;
        chunk.total = 100;
        chunk.offset = 90;
        chunk.data.assign(10, 1);
        check(items::decode_server_item_message(items::encode_server_item_message(chunk)).data == chunk.data, "item chunk round trip");
        chunk.data.assign(11, 1);
        check(throws_decode([&] { (void)items::decode_server_item_message(items::encode_server_item_message(chunk)); }), "a chunk past its item's end is refused");
        chunk.data.clear();
        check(throws_decode([&] { (void)items::decode_server_item_message(items::encode_server_item_message(chunk)); }), "an empty chunk is refused");
        chunk.total = items::MAX_ITEM + 1; chunk.offset = 0; chunk.data.assign(4, 1);
        check(throws_decode([&] { (void)items::decode_server_item_message(items::encode_server_item_message(chunk)); }), "a chunk of an item past 8 MiB is refused");
        check(throws_invalid([&] { (void)items::chunk_message(refs[0].hash, 0, Bytes(items::CHUNK + 1, 0)); }), "a chunk past 16 KiB is not written");
        Bytes upload = items::encode_server_item_message({items::ServerItemMessage::Kind::Upload, 0, {}, refs[1].hash});
        check(items::decode_server_item_message(upload).hash == refs[1].hash, "item upload round trip");
        upload.push_back(0);
        check(throws_decode([&] { (void)items::decode_server_item_message(upload); }), "an item message with a trailing byte is refused");
        check(throws_decode([&] { (void)items::decode_server_item_message(Bytes{0xC4}); }), "an unknown item message is refused");
        check(items::is_item_message(Bytes{0xC0}) && !items::is_item_message(Bytes{25}) && !items::is_item_message(Bytes{}), "item messages by tag");
    }
    // the handshake
    {
        const items::Grant g{items::FEATURE_ITEMS, items::MAX_ITEM, 32u << 20, items::CHUNK};
        const auto back = items::read_grant(items::grant_bytes(g));
        check(back && back->items() && back->max_item == g.max_item && back->chunk == g.chunk, "grant round trip");
        check(!items::read_grant(Bytes{}), "no grant after an old server's accept");
        Bytes wrong = items::grant_bytes(g);
        wrong[0] = 'X';
        check(!items::read_grant(wrong), "a grant with another magic is no grant");
        const auto high = items::read_grant(items::grant_bytes({0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu}));
        check(high && high->features == items::FEATURE_ITEMS && high->max_item == items::MAX_ITEM && high->chunk == items::CHUNK, "a grant is held to this build's limits");
        check(items::connect_extension(items::FEATURE_ITEMS).size() == items::EXTENSION_BYTES, "the connect extension's size");
    }
}

// ==== custom items ==== the client asks at connect only when told to, reads the grant, decodes item messages only on a connection
// granted them, and uploads an item in paced chunks the server reassembles.
void custom_items_client() {
    Key32 secret{};
    secret.fill(3);
    const Build build(secret);
    const auto server = Handshake::create();
    if (!server) { check(false, "a handshake for the items client test"); return; }
    const std::uint32_t connection = 9;
    struct Run { ClientCore core; std::unique_ptr<Endpoint> server; };
    // a client, its connect, and the server's accept (with `grant` after the proof when given)
    const auto start = [&](bool ask, std::optional<items::Grant> grant, TimePoint now, Bytes& connect) {
        Run run{ClientCore(77, "Tester", "v", {}, build, now, ask), nullptr};
        run.core.update(now);
        const auto out = run.core.take_outgoing();
        connect = out.empty() ? Bytes{} : out[0];
        Key32 key{};
        if (connect.size() >= 12 + KEY_BYTES) std::copy_n(connect.begin() + 12, KEY_BYTES, key.begin());
        Writer w;
        w.u16(MAGIC); w.u8(PROTOCOL_VERSION); w.u8(kind::ACCEPT);
        w.u64(77); w.u32(connection); w.raw(server->public_key()); w.raw(build.accept_proof(77, connection, key, server->public_key()));
        if (grant) w.raw(items::grant_bytes(*grant));
        run.core.receive(w.data(), now);
        if (auto session = Session::server(build, *server, key, 77, connection)) run.server = std::make_unique<Endpoint>(connection, std::move(*session), now);
        return run;
    };
    // datagrams both ways until quiet
    const auto pump = [](Run& run, TimePoint& now, int rounds) {
        for (int i = 0; i < rounds; ++i) {
            now += std::chrono::milliseconds(4);
            run.core.update(now);
            for (const Bytes& d : run.core.take_outgoing()) run.server->receive_datagram(d, now);
            for (const Bytes& d : run.server->poll(now)) run.core.receive(d, now);
        }
    };
    const items::Grant grant{items::FEATURE_ITEMS, items::MAX_ITEM, 32u << 20, items::CHUNK};
    {   // not asked: the connect is the one every build sends, a grant is not taken, an item tag is an unknown message
        TimePoint now = Clock::now();
        Bytes connect;
        auto run = start(false, grant, now, connect);
        check(connect.size() == 4 + 8 + KEY_BYTES + PROOF_BYTES, "a client not asking for items sends the plain connect");
        check(run.core.connected() && !run.core.grant(), "a grant is not taken unasked");
        Writer welcome; welcome.u8(0); welcome.u64(5);
        run.server->send_reliable(welcome.data());
        run.server->send_reliable(items::encode_server_item_message({items::ServerItemMessage::Kind::Upload, 0, {}, sha256(text("x"))}));
        pump(run, now, 10);
        check(run.core.closed(), "an item message on a connection not granted them closes it, as any unknown message");
    }
    {   // asked, from an older server: no grant, and the connection is as any
        TimePoint now = Clock::now();
        Bytes connect;
        auto run = start(true, std::nullopt, now, connect);
        const Bytes ask = items::connect_extension(items::FEATURE_ITEMS);
        check(connect.size() == 4 + 8 + KEY_BYTES + PROOF_BYTES + ask.size() && std::equal(ask.begin(), ask.end(), connect.end() - std::ptrdiff_t(ask.size())),
              "a client asking for items adds the extension after the proof");
        check(run.core.connected() && !run.core.grant(), "an accept without a grant leaves items off");
    }
    {   // asked and granted: the grant comes with the sign-in, item messages are events, an upload goes out in order and paced
        TimePoint now = Clock::now();
        Bytes connect;
        auto run = start(true, grant, now, connect);
        check(run.core.connected() && run.core.grant() && run.core.grant()->items(), "the grant is read after the accept's proof");
        Writer welcome; welcome.u8(0); welcome.u64(5);
        run.server->send_reliable(welcome.data());
        const auto hash = sha256(text("item"));
        run.server->send_reliable(items::encode_server_item_message({items::ServerItemMessage::Kind::Upload, 0, {}, hash}));
        pump(run, now, 5);
        bool signed_in = false, upload = false;
        for (const auto& e : run.core.take_events()) {
            if (e.kind == ClientEvent::Kind::SignedIn) signed_in = e.grant.has_value();
            if (e.kind == ClientEvent::Kind::Item) upload = e.item.kind == items::ServerItemMessage::Kind::Upload && e.item.hash == hash;
        }
        check(signed_in && upload, "the sign-in carries the grant and the upload request is an item event");
        auto data = std::make_shared<Bytes>(100000);
        for (std::size_t i = 0; i < data->size(); ++i) (*data)[i] = std::uint8_t(i * 7 + 3);
        run.core.upload_item(hash, data);
        Bytes got;
        bool in_order = true;
        const TimePoint began = now;
        for (int i = 0; i < 2000 && got.size() < data->size(); ++i) {
            pump(run, now, 1);
            while (auto m = run.server->take_reliable()) {
                if (!items::is_item_message(*m)) continue; // the hello
                const auto c = items::decode_client_item_message(*m);
                if (c.kind != items::ClientItemMessage::Kind::Chunk || c.hash != hash || c.offset != got.size()) in_order = false;
                got.insert(got.end(), c.data.begin(), c.data.end());
            }
        }
        check(in_order && got == *data, "an upload arrives whole, in order");
        const double seconds = std::chrono::duration<double>(now - began).count();
        check(seconds > 0.05 && seconds < 1.0, "an upload is paced near 1 MiB a second (" + std::to_string(seconds) + " s for 100 KB)");
        check(run.core.uploading() == 0, "the finished upload is done");
    }
}

void spectate_cycle() {
    using skate3::online::next_watch;
    const std::set<std::uint64_t> three{30, 10, 20};
    check(next_watch(three, 0) == 10 && next_watch(three, 10) == 20 && next_watch(three, 20) == 30, "watched in id order");
    check(next_watch(three, 30) == 10, "watching wraps round");
    check(next_watch({10, 30}, 10) == 30, "a player who cannot be watched is skipped");
    check(next_watch({10}, 10) == 10 && next_watch({10}, 0) == 10, "one player: stay on them");
    check(next_watch({}, 0) == 0 && next_watch({}, 10) == 0, "nobody to watch");
    check(next_watch(three, 25) == 30 && next_watch(three, 40) == 10, "the watched player gone: the next one");
    skate3::online::SpectateCombo combo;
    check(!combo.update(true, false, true) && !combo.held, "LB alone");
    check(combo.update(true, true, true) && combo.held, "LB + B presses");
    check(!combo.update(true, true, true) && combo.held, "once a press");
    check(!combo.update(false, true, false) && combo.held, "LB let go first: the B is still the combo's");
    check(!combo.update(false, false, true) && !combo.held, "B let go");
    check(!combo.update(false, true, true) && !combo.held, "B alone is the game's");
    check(!combo.update(true, true, true) && !combo.held, "LB after B is not the combo");
    combo.update(true, false, true);
    check(!combo.update(true, true, false) && !combo.held, "not allowed: B passes");
}

} // namespace

// ==== hardware IDs ==== (0.3.8 hardware.rs) digests from Python's hmac (HMAC-SHA-256, key "skate2-pc hardware id v1", the kind
// byte then the normalized value), and the Rust port's own placeholder / SMBIOS cases.
// ==== demo owner ==== (demo_owner.hpp) a demo's owner line: sealed to a key, opened only with its secret half, refused changed
void demo_owner() {
    Key32 secret{}, other{};
    check(random_bytes(secret) && random_bytes(other), "random keys");
    DemoOwner owner{"Skater 1", {hardware::id_of(hardware::kind::MACHINE_ID, "0123456789abcdef0123"), hardware::id_of(hardware::kind::BOARD_SERIAL, "PF2ABC12")}};
    const Bytes box = seal_demo_owner(owner, x25519_base(secret));
    check(box.size() == 32 + 1 + 1 + 8 + 1 + 2 * 33 + 16, "a box: the ephemeral key, the payload, the tag");
    check(open_demo_owner(box, secret) == owner, "the secret half opens it: the name and the IDs");
    check(!open_demo_owner(box, other), "another key does not");
    Bytes changed = box;
    changed[40] ^= 1;
    check(!open_demo_owner(changed, secret) && !open_demo_owner(ByteSpan(box).first(box.size() - 1), secret), "a changed or cut box is refused");
    check(seal_demo_owner(owner, x25519_base(secret)) != box, "each box is fresh (its ephemeral key)");
    DemoOwner none{std::string(80, 'x'), {}};
    check(open_demo_owner(seal_demo_owner(none, x25519_base(secret)), secret)->name.size() == 64, "a long name is cut to 64 bytes; no IDs is a box too");
}

void hardware_ids() {
    namespace hw = hardware;
    const auto hex = [](const hw::HardwareId& id) {
        std::string out;
        char pair[3];
        for (const std::uint8_t b : id.digest) std::snprintf(pair, sizeof pair, "%02x", b), out += pair;
        return out;
    };
    check(hex(hw::id_of(hw::kind::BOARD_SERIAL, std::string_view("  pf2abc\0" "12 \t x ", 15))) == "78c0c39ced871c41b78a25c9f71c8e75eda6abc789bef514f93a94c540126b50",
          "a hardware ID: keyed, NULs / white space / case passed over (Python's hmac)");
    check(hw::id_of(hw::kind::SYSTEM_SERIAL, "PF2ABC12 X").digest != hw::id_of(hw::kind::BOARD_SERIAL, "PF2ABC12 X").digest, "the kind keeps IDs apart");
    for (const char* placeholder : {"To be filled by O.E.M.", "Default string", "System Serial Number", "Base Board Serial Number", "Chassis Serial Number", "Not Specified",
                                    "N/A", "None", "0123456789", "123456789", "987654321", "00000000", "FFFFFFFFFFFF", "........", "OEM", "Unknown", "INVALID", "  ", "1212"})
        check(!hw::real_serial(placeholder), std::string("a placeholder serial: ") + placeholder);
    for (const char* serial : {"PF2ABC12", "/7XJ2K12/CN1296317T00RS/", "MBX-1H5T9", "S467NX0M123456", "W1N4A0"}) check(hw::real_serial(serial), std::string("a serial: ") + serial);
    const std::array<std::uint8_t, 16> uuid{0x44, 0x45, 0x4c, 0x4c, 0x37, 0x00, 0x10, 0x4d, 0x80, 0x52, 0xb4, 0xc0, 0x4f, 0x4d, 0x31, 0x32};
    std::array<std::uint8_t, 16> counting{3, 0, 2, 0, 4, 0, 5, 0, 0, 6, 0, 7, 0, 8, 0, 9};
    check(hw::real_uuid(uuid) && !hw::real_uuid({}) && !hw::real_uuid(std::array<std::uint8_t, 16>{0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff}) &&
              !hw::real_uuid(counting), "system UUIDs");
    check(hw::real_machine_id("{6BA7B810-9DAD-11D1-80B4-00C04FD430C8}") && !hw::real_machine_id("00000000-0000-0000-0000-000000000000") && !hw::real_machine_id("abc"), "machine ids");
    check(hw::uuid_text(uuid, {2, 5}) == "44454c4c-3700-104d-8052-b4c04f4d3132" && hw::uuid_text(uuid, {3, 4}) == "4c4c4544-0037-4d10-8052-b4c04f4d3132", "UUID text by SMBIOS version");
    // An SMBIOS table: a type 0, a type 1 (serial string 4, the UUID), two type 2s (only the first counts), the end (127), then one never read.
    const auto structure = [](std::uint8_t type, std::vector<std::uint8_t> formatted, std::vector<std::string> strings) {
        std::vector<std::uint8_t> bytes{type, static_cast<std::uint8_t>(formatted.size() + 4), 0, 1};
        bytes.insert(bytes.end(), formatted.begin(), formatted.end());
        for (const auto& s : strings) bytes.insert(bytes.end(), s.begin(), s.end()), bytes.push_back(0);
        if (strings.empty()) bytes.push_back(0);
        bytes.push_back(0);
        return bytes;
    };
    std::vector<std::uint8_t> system{1, 2, 3, 4};
    system.insert(system.end(), uuid.begin(), uuid.end());
    system.insert(system.end(), {6, 5, 6});
    std::vector<std::uint8_t> table;
    for (const auto& part : {structure(0, {1, 2, 0, 3}, {"Vendor", "1.0", "01/01/2020"}), structure(1, system, {"Maker", "Model", "1.0", "PF2ABC12", "SKU", "Family"}),
                             structure(2, {1, 2, 3, 4}, {"Maker", "Board", "1.0", "MBX-1H5T9"}), structure(2, {1, 2, 3, 4}, {"Maker", "Board", "1.0", "SECOND-BOARD-1"}),
                             structure(127, {}, {}), structure(2, {1, 2, 3, 4}, {"After", "The", "End", "NEVER-READ-9"})})
        table.insert(table.end(), part.begin(), part.end());
    const auto ids = hw::smbios_ids(table, {3, 4});
    check(ids.size() == 3 && ids[0].kind == hw::kind::SYSTEM_SERIAL && hex(ids[0]) == "7e28367412b21ab0aebdde7044ecf0969dec7d69d21604356bd3a43aa5cc9448" &&
              ids[1].kind == hw::kind::SYSTEM_UUID && hex(ids[1]) == "d4ef122dfb6e7da51347e88fd0f7caa79f72635c923f3c197ba04d3d25607f00" &&
              ids[2].kind == hw::kind::BOARD_SERIAL && hex(ids[2]) == "ec08848d8c1d60af8c992476b2a7da4a046664674cf38cf81cfd0a9f55402121",
          "an SMBIOS table's system serial, UUID and first board serial");
    const auto whole = structure(1, system, {"Maker", "Model", "1.0", "PF2ABC12"});
    bool cut_clean = true;
    for (std::size_t cut = 0; cut + 1 < whole.size(); ++cut) cut_clean = cut_clean && hw::smbios_ids(std::span(whole).first(cut), {3, 0}).empty();
    check(cut_clean && hw::smbios_ids(structure(1, {1, 2}, {"A", "B"}), {3, 0}).empty() && hw::smbios_ids(std::vector<std::uint8_t>{1, 2, 0, 0, 0, 0}, {3, 0}).empty(),
          "a cut or short SMBIOS table gives nothing");
    // This machine: what a 0.3.8 server's hardware::flaw takes (1..16 IDs of kinds 1..5, no digest twice, 16+ different bytes each).
    const auto& local = hw::local();
    bool sound = !local.empty() && local.size() <= hw::MAX_IDS;
    for (std::size_t i = 0; i < local.size(); ++i) {
        sound = sound && local[i].kind >= hw::kind::MACHINE_ID && local[i].kind <= hw::kind::DISK && std::set<std::uint8_t>(local[i].digest.begin(), local[i].digest.end()).size() >= 16;
        for (std::size_t j = 0; j < i; ++j) sound = sound && local[i].digest != local[j].digest;
    }
    check(sound, "this machine's hardware IDs pass a 0.3.8 server's check (" + std::to_string(local.size()) + " IDs)");
    std::cout << "hardware IDs on this machine: " << local.size() << "\n";
    // The sign-in carries them (protocol 20): the count, then each kind and digest.
    const std::vector<hw::HardwareId> two{hw::id_of(hw::kind::MACHINE_ID, "3f2a9c0e7b2d4a6f8e1d5c3b2a190807"), ids[2]};
    const Bytes hello = client_message::hello("Rob", "v1", two);
    Bytes expected{0, 3, 'R', 'o', 'b', 2, 'v', '1', 2, hw::kind::MACHINE_ID};
    expected.insert(expected.end(), two[0].digest.begin(), two[0].digest.end());
    expected.push_back(hw::kind::BOARD_SERIAL);
    expected.insert(expected.end(), two[1].digest.begin(), two[1].digest.end());
    check(hello == expected, "Hello with hardware IDs");
}

int main(int argc, char** argv) {
    audio_records();
    spectate_cycle();
    remote_looks();
    if (argc > 1) captured_looks(argv[1]);
    crypto_vectors();
    sessions();
    codecs();
    frames();
    transport();
    protocol();
    facts();
    protocol_17();
    protocol_19();
    hardware_ids();
    demo_owner();
    facts_scopes();
    for (const auto& [name, test] : {std::pair<const char*, void (*)()>{"custom items", custom_items}, {"custom items client", custom_items_client}}) {
        try { test(); } catch (const std::exception& e) { check(false, std::string(name) + " threw: " + e.what()); }
    }
    if (failures == 0) std::cout << "online_net_tests: all passed\n";
    return failures == 0 ? 0 : 1;
}
