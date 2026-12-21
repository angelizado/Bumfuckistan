// Online play: the protocol's messages (skate2-net `protocol.rs`). See protocol.hpp.
#include "skate3/online/protocol.hpp"

#include "skate3/online/codec.hpp"
#include "skate3/online/transport.hpp"

#include <algorithm>
#include <iterator>

namespace skate3::online {

namespace {

bool alphanumeric(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

void write_attributes(Writer& w, const GameAttributes& attributes) {
    w.string(attributes.game_version);
    w.u8(attributes.challenge_type);
    w.u64(attributes.challenge_key);
    w.boolean(attributes.is_private);
    w.u8(attributes.max_players);
    w.boolean(attributes.ranked);
}

GameAttributes read_attributes(Reader& r) {
    GameAttributes attributes;
    attributes.game_version = r.string(MAX_NAME);
    attributes.challenge_type = r.u8();
    attributes.challenge_key = r.u64();
    attributes.is_private = r.boolean();
    attributes.max_players = r.u8();
    attributes.ranked = r.boolean();
    if (attributes.challenge_type >= challenge::COUNT || attributes.max_players == 0 || attributes.max_players > MAX_PLAYERS) throw DecodeError("game attributes out of range");
    return attributes;
}

PlayerInfo read_player(Reader& r) {
    PlayerInfo info;
    info.user_id = r.u64();
    info.slot = r.u8();
    info.name = r.string(MAX_NAME);
    if (info.slot >= MAX_PLAYERS) throw DecodeError("slot out of range");
    return info;
}

Phase read_phase(Reader& r) {
    const std::uint8_t code = r.u8();
    if (code > 3) throw DecodeError("phase");
    return static_cast<Phase>(code);
}

void write_result(Writer& w, const GameResult& result) {
    w.f32(result.event_time);
    w.signed_(result.score);
    w.varint(result.finish_reason);
    w.u16(result.ranking);
    w.boolean(result.players_choice);
}

GameResult read_result(Reader& r) {
    GameResult result;
    result.event_time = r.f32();
    result.score = r.signed_i32("score");
    result.finish_reason = r.varint_u32();
    result.ranking = r.u16();
    result.players_choice = r.boolean();
    return result;
}

LobbyInfo read_lobby(Reader& r) {
    LobbyInfo lobby;
    lobby.game = r.u32();
    lobby.challenge_type = r.u8();
    lobby.challenge_key = r.u64();
    lobby.players = r.u8();
    lobby.max_players = r.u8();
    lobby.phase = read_phase(r);
    const std::size_t names = r.len(lobby.players); // 0.3.7 (protocol 19): the members' nicknames, at most `players`
    for (std::size_t i = 0; i < names; ++i) lobby.names.push_back(r.string(MAX_NAME));
    if (lobby.challenge_type >= challenge::COUNT || lobby.max_players == 0 || lobby.max_players > MAX_PLAYERS || lobby.players > lobby.max_players) throw DecodeError("lobby out of range");
    return lobby;
}

FactsNotes read_notes(Reader& r) {
    const std::uint32_t counts = r.varint_u32();
    const std::size_t votes = counts & 0xf, left = (counts >> 4) & 0xf, syncing = (counts >> 8) & 1, presented = (counts >> 9) & 0xf,
                      ended = (counts >> 13) & 1;
    if (votes > MAX_PLAYERS || left > MAX_PLAYERS || (counts >> 14) != 0) throw DecodeError("facts notes");
    const auto player = [&r]() {
        const std::uint8_t index = r.u8();
        if (index >= MAX_PLAYERS) throw DecodeError("player out of range");
        return index;
    };
    FactsNotes notes;
    for (std::size_t i = 0; i < votes; ++i) {
        const std::uint8_t index = player();
        notes.votes.emplace_back(index, r.signed_i32("vote"));
    }
    for (std::size_t i = 0; i < left; ++i) notes.left.push_back(player());
    for (std::size_t i = 0; i < presented; ++i) {
        Presented event;
        event.notification = r.u8();
        event.seq = r.varint_u32();
        if (event.notification == 0) {
            event.speech = true;
            event.character = r.signed_i32("speech line");
            event.id = r.signed_i32("speech line");
        }
        notes.presented.push_back(event);
    }
    notes.syncing = syncing == 1;
    notes.ended = ended == 1;
    return notes;
}

// A run: its first tick and length, the frames it is coded against as their distance back from that tick (0 for
// none), then its payload to the end of the message.
void write_run(Writer& w, const EncodedRun& run) {
    w.varint(run.tick);
    w.u8(run.count);
    for (const auto& reference : {run.frame, run.frame_before, run.sample, run.sample_before}) w.varint(reference ? std::uint32_t(run.tick - *reference) : 0u);
    w.raw(run.payload);
}

EncodedRun read_run(Reader& r) {
    EncodedRun run;
    run.tick = r.varint_u32();
    run.count = r.u8();
    if (run.count == 0 || run.count > MAX_RUN) throw DecodeError("run length");
    const auto reference = [&r, &run]() -> std::optional<std::uint32_t> {
        const std::uint32_t distance = r.varint_u32();
        if (distance == 0) return std::nullopt;
        return std::uint32_t(run.tick - distance);
    };
    run.frame = reference();
    run.frame_before = reference();
    run.sample = reference();
    run.sample_before = reference();
    const auto payload = r.raw(r.remaining());
    run.payload.assign(payload.begin(), payload.end());
    return run;
}

std::uint8_t read_slot(Reader& r) {
    const std::uint8_t slot = r.u8();
    if (slot >= MAX_PLAYERS) throw DecodeError("slot out of range");
    return slot;
}

Bytes just(std::uint8_t tag) {
    return Bytes{tag};
}

ServerMessage decode(ByteSpan bytes) {
    using Kind = ServerMessage::Kind;
    Reader r(bytes);
    ServerMessage m;
    const std::uint8_t tag = r.u8();
    if (tag > std::uint8_t(Kind::LobbyCode)) throw DecodeError("unknown server message");
    m.kind = static_cast<Kind>(tag);
    switch (m.kind) {
    case Kind::Welcome: m.user_id = r.u64(); break;
    case Kind::Refused: m.code = r.u8(); break;
    case Kind::PlayNowResult: m.code = r.u8(); break;
    case Kind::GameJoined: {
        m.game = r.u32();
        m.slot = read_slot(r);
        m.attributes = read_attributes(r);
        const std::size_t players = r.len(MAX_PLAYERS);
        for (std::size_t i = 0; i < players; ++i) m.players.push_back(read_player(r));
        m.phase = read_phase(r);
        const std::size_t participants = r.len(MAX_PLAYERS);
        for (std::size_t i = 0; i < participants; ++i) m.participants.push_back(r.u64());
        m.host = r.u64();
        break;
    }
    case Kind::GameAttributes: m.attributes = read_attributes(r); break;
    case Kind::PrivacyChanged: m.is_private = r.boolean(); break;
    case Kind::PlayerJoin: m.players.push_back(read_player(r)); break;
    case Kind::PlayerLeave:
        m.user_id = r.u64();
        m.code = r.u8();
        break;
    case Kind::Recipe: {
        m.user_id = r.u64();
        const auto data = r.bytes(MAX_RECIPE);
        m.data.assign(data.begin(), data.end());
        break;
    }
    case Kind::GameReset:
        m.code = r.u8();
        if (m.code > reset::CHALLENGE) throw DecodeError("reset type");
        m.seed = r.u32();
        m.session = r.u32();
        for (std::uint64_t& participant : m.reset_participants) participant = r.u64();
        m.activity = r.u64();
        break;
    case Kind::SyncPoint: m.round = r.varint_u32(); break;
    case Kind::AllPlayersComplete: break;
    case Kind::FinalResults: {
        const std::size_t count = r.len(MAX_PLAYERS);
        for (std::size_t i = 0; i < count; ++i) {
            PlayerStats row;
            row.user_id = r.u64();
            row.result = read_result(r);
            row.cash = r.signed_i32("value out of range");
            row.exp = r.f32();
            row.wager = r.signed_i32("value out of range");
            row.winnings = r.signed_i32("value out of range");
            m.results.push_back(row);
        }
        break;
    }
    case Kind::GameTimer:
        m.code = r.u8();
        m.value = r.u64();
        break;
    case Kind::ExitPostChallenge: break;
    case Kind::GameChange:
        m.challenge_type = r.u8();
        m.challenge_key = r.u64();
        m.delay = r.u32();
        break;
    case Kind::Kicked: m.code = r.u8(); break;
    case Kind::Facts: {
        m.slot = read_slot(r);
        m.tick = r.varint_u32();
        m.stint = r.varint_u32();
        m.notes = read_notes(r);
        const auto data = r.bytes(MAX_FACTS);
        m.data.assign(data.begin(), data.end());
        break;
    }
    case Kind::RemoteFrames:
        m.slot = read_slot(r);
        m.run = read_run(r);
        return m; // the payload runs to the end
    case Kind::FrameAck:
        m.latest = r.varint_u32();
        m.mask = r.u32();
        break;
    case Kind::Pong: m.value = r.u64(); break;
    case Kind::Vote:
        m.user_id = r.u64();
        m.score = r.signed_i32("vote");
        break;
    case Kind::ChatEnabled: break;
    case Kind::Chat:
        m.user_id = r.u64();
        m.text = r.string(CHAT_CHARACTERS);
        break;
    case Kind::Lobbies: {
        const std::size_t count = r.len(MAX_LOBBIES);
        for (std::size_t i = 0; i < count; ++i) m.lobbies.push_back(read_lobby(r));
        break;
    }
    case Kind::ChallengeLeave: m.user_id = r.u64(); break;
    case Kind::GameProposal:
        m.code = r.u8();
        if (m.code > proposal::MISSED) throw DecodeError("proposal type");
        m.activity = r.u64();
        m.user_id = r.u64();
        m.timeout = r.u32();
        break;
    case Kind::HostChanged: m.user_id = r.u64(); break;
    case Kind::ChallengeOption:
        m.code = r.u8();
        m.value = r.u32();
        break;
    case Kind::ChallengeEnded:
    case Kind::ChallengeJoining: break;
    case Kind::ChallengeCarry: {
        const auto data = r.bytes(MAX_CARRY);
        m.data.assign(data.begin(), data.end());
        break;
    }
    case Kind::LobbyCode: m.lobby_code = r.u32(); break;
    }
    r.finish();
    return m;
}

} // namespace

bool valid_nickname(std::string_view nickname) {
    if (nickname.empty() || nickname.size() > NICKNAME_CHARACTERS) return false;
    if (nickname.front() == ' ' || nickname.back() == ' ') return false;
    bool any = false;
    for (const char c : nickname) {
        if (alphanumeric(c)) any = true;
        else if (c != ' ' && c != '-' && c != '_' && c != '\'') return false;
    }
    return any;
}

std::optional<std::string> own_nickname(std::string_view typed) {
    while (typed.starts_with(' ')) typed.remove_prefix(1);
    while (typed.ends_with(' ')) typed.remove_suffix(1);
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
    if (!valid_nickname(typed) || std::ranges::equal(typed, DEFAULT_NICKNAME, {}, lower, lower)) return std::nullopt;
    return std::string(typed);
}

bool valid_chat(std::string_view text) {
    if (text.empty() || text.size() > CHAT_CHARACTERS) return false;
    if (text.front() == ' ' || text.back() == ' ') return false;
    return std::all_of(text.begin(), text.end(), [](char c) { return c >= ' ' && c <= '~'; });
}

namespace client_message {

Bytes hello(std::string_view nickname, std::string_view game_version, std::span<const hardware::HardwareId> hardware) {
    Writer w;
    w.u8(0);
    w.string(nickname);
    w.string(game_version);
    w.varint(hardware.size());
    for (const hardware::HardwareId& id : hardware) {
        w.u8(id.kind);
        w.raw(id.digest);
    }
    return w.take();
}

Bytes play_now_request(const PlayNow& play) {
    Writer w;
    w.u8(1);
    w.u8(static_cast<std::uint8_t>(play.mode));
    w.boolean(play.ranked);
    w.u8(play.challenge_type);
    w.boolean(play.challenge_key.has_value());
    w.u64(play.challenge_key.value_or(0));
    w.boolean(play.is_private);
    w.boolean(play.create);
    w.u64(play.fallback_key);
    w.string(play.game_version);
    return w.take();
}

Bytes cancel_play_now() { return just(2); }
Bytes leave_game() { return just(3); }

Bytes recipe(ByteSpan data) {
    Writer w;
    w.u8(4);
    w.bytes(data);
    return w.take();
}

Bytes game_request(std::uint8_t request, std::uint64_t value) {
    Writer w;
    w.u8(5);
    w.u8(request);
    w.u64(value);
    return w.take();
}

Bytes reset_attributes(const GameAttributes& attributes) {
    Writer w;
    w.u8(6);
    write_attributes(w, attributes);
    return w.take();
}

Bytes request_change(std::uint8_t challenge_type, std::uint64_t challenge_key) {
    Writer w;
    w.u8(7);
    w.u8(challenge_type);
    w.u64(challenge_key);
    return w.take();
}

Bytes challenge_loaded() { return just(8); }

Bytes sync_point(std::uint32_t round) {
    Writer w;
    w.u8(9);
    w.varint(round);
    return w.take();
}

Bytes complete() { return just(10); }

Bytes results(const GameResult& result) {
    Writer w;
    w.u8(11);
    write_result(w, result);
    return w.take();
}

Bytes facts(std::uint32_t tick, std::uint32_t stint, const FactsNotes& notes, ByteSpan data) {
    Writer w;
    w.u8(12);
    w.varint(tick);
    w.varint(stint);
    const std::size_t votes = std::min(notes.votes.size(), MAX_PLAYERS), left = std::min(notes.left.size(), MAX_PLAYERS), presented = std::min(notes.presented.size(), MAX_PRESENTED);
    w.varint(votes | left << 4 | (notes.syncing ? 1u : 0u) << 8 | presented << 9 | (notes.ended ? 1u : 0u) << 13);
    for (std::size_t i = 0; i < votes; ++i) {
        w.u8(notes.votes[i].first);
        w.signed_(notes.votes[i].second);
    }
    for (std::size_t i = 0; i < left; ++i) w.u8(notes.left[i]);
    for (std::size_t i = 0; i < presented; ++i) {
        const Presented& event = notes.presented[i];
        if (event.speech) {
            w.u8(0);
            w.varint(event.seq);
            w.signed_(event.character);
            w.signed_(event.id);
        } else {
            w.u8(event.notification);
            w.varint(event.seq);
        }
    }
    w.bytes(data);
    return w.take();
}

Bytes frames(const EncodedRun& run) {
    Writer w;
    w.u8(13);
    write_run(w, run);
    return w.take();
}

Bytes frame_acks(const std::vector<FrameAckEntry>& acks) {
    Writer w;
    w.u8(14);
    w.varint(acks.size());
    for (const FrameAckEntry& ack : acks) {
        w.u8(ack.slot);
        w.varint(ack.latest);
        w.u32(ack.mask);
    }
    return w.take();
}

Bytes ping(std::uint64_t time) {
    Writer w;
    w.u8(15);
    w.u64(time);
    return w.take();
}

Bytes vote(std::int32_t score) {
    Writer w;
    w.u8(16);
    w.signed_(score);
    return w.take();
}

Bytes busy() { return just(17); }

Bytes chat(std::string_view text) {
    Writer w;
    w.u8(18);
    w.string(text);
    return w.take();
}

Bytes list_lobbies() { return just(19); }

Bytes join_lobby(std::uint32_t game) {
    Writer w;
    w.u8(20);
    w.u32(game);
    return w.take();
}

Bytes leave_challenge() { return just(21); }

Bytes game_proposal(std::uint8_t kind, std::uint64_t activity) {
    Writer w;
    w.u8(22);
    w.u8(kind);
    w.u64(activity);
    return w.take();
}

Bytes content(const std::vector<std::uint64_t>& challenges) {
    Writer w;
    w.u8(23);
    w.varint(challenges.size());
    for (const std::uint64_t key : challenges) w.u64(key);
    return w.take();
}

Bytes stalled(std::uint64_t user_id, std::uint32_t tick) {
    Writer w;
    w.u8(24);
    w.u64(user_id);
    w.u32(tick);
    return w.take();
}

Bytes enter_challenge() {
    return just(26);
}

Bytes join_by_code(std::uint32_t code) {
    Writer w;
    w.u8(27);
    w.u32(code);
    return w.take();
}

Bytes carry(std::uint32_t session, ByteSpan data) {
    Writer w;
    w.u8(25);
    w.u32(session);
    w.bytes(data.subspan(0, std::min(data.size(), MAX_CARRY)));
    return w.take();
}

} // namespace client_message

std::optional<Bytes> encode_carry(const SpotBattleCarry& carry, const std::vector<std::uint64_t>& players) {
    const auto user = [&](std::int32_t index) -> std::optional<std::uint64_t> {
        if (index < 0 || static_cast<std::size_t>(index) >= players.size()) return std::nullopt;
        return players[static_cast<std::size_t>(index)];
    };
    if (carry.round < 0 || carry.played < 0 || carry.played > 255 || carry.order.size() > 255 || carry.ranking.size() > 255) return std::nullopt;
    Writer w;
    w.u8(1); // CARRY_VERSION
    w.varint(static_cast<std::uint64_t>(carry.round));
    w.u8(static_cast<std::uint8_t>(carry.played));
    w.u8(static_cast<std::uint8_t>(carry.order.size()));
    for (const std::int32_t index : carry.order) {
        const auto id = user(index);
        if (!id) return std::nullopt;
        w.u64(*id);
    }
    w.u8(static_cast<std::uint8_t>(carry.ranking.size()));
    for (const SpotBattleCarry::Rank& rank : carry.ranking) {
        const auto id = user(rank.player);
        if (!id) return std::nullopt;
        w.u64(*id);
        w.signed_(rank.score);
        w.u8(rank.bonus ? 1 : 0);
    }
    const auto voted = carry.vote ? user(carry.vote->second) : std::nullopt; // a vote of a player not in the table: none
    if (voted) {
        w.u8(1);
        w.signed_(carry.vote->first);
        w.u64(*voted);
    } else {
        w.u8(0);
    }
    return w.take();
}

std::optional<SpotBattleCarry> decode_carry(ByteSpan data, const std::vector<std::uint64_t>& players) {
    const auto index = [&](std::uint64_t user_id) -> std::optional<std::int32_t> {
        const auto at = std::find(players.begin(), players.end(), user_id);
        if (at == players.end()) return std::nullopt;
        return static_cast<std::int32_t>(at - players.begin());
    };
    try {
        Reader r(data);
        if (r.u8() != 1) return std::nullopt;
        const std::uint64_t round = r.varint();
        if (round < 1 || round > 0x7fffffffull) return std::nullopt;
        SpotBattleCarry carry;
        carry.round = static_cast<std::int32_t>(round);
        const std::size_t played = r.u8();
        std::size_t count = r.u8();
        if (count > MAX_PLAYERS) return std::nullopt;
        for (std::size_t position = 0; position < count; ++position) {
            const auto player = index(r.u64());
            if (!player) continue;
            if (std::find(carry.order.begin(), carry.order.end(), *player) != carry.order.end()) return std::nullopt;
            carry.order.push_back(*player);
            if (position < played) ++carry.played;
        }
        count = r.u8();
        if (count > MAX_PLAYERS) return std::nullopt;
        for (std::size_t k = 0; k < count; ++k) {
            const std::uint64_t user_id = r.u64();
            const std::int64_t score = r.signed_();
            if (score < INT32_MIN || score > INT32_MAX) return std::nullopt;
            const bool bonus = r.u8() != 0;
            const auto player = index(user_id);
            if (!player) continue;
            for (const auto& ranked : carry.ranking)
                if (ranked.player == *player) return std::nullopt;
            carry.ranking.push_back({*player, static_cast<std::int32_t>(score), bonus});
        }
        if (r.u8() != 0) {
            const std::int64_t score = r.signed_();
            if (score < INT32_MIN || score > INT32_MAX) return std::nullopt;
            if (const auto voted = index(r.u64())) carry.vote = std::make_pair(static_cast<std::int32_t>(score), *voted);
        }
        r.finish();
        for (std::int32_t player = 0; player < static_cast<std::int32_t>(players.size()); ++player) {
            if (std::find(carry.order.begin(), carry.order.end(), player) == carry.order.end()) carry.order.push_back(player);
            if (std::none_of(carry.ranking.begin(), carry.ranking.end(), [&](const SpotBattleCarry::Rank& ranked) { return ranked.player == player; }))
                carry.ranking.push_back({player, 0, false});
        }
        return carry;
    } catch (const DecodeError&) {
        return std::nullopt;
    }
}

// ==== online 0.3.7 1-Up join ==== (online_challenge.rs encode_one_up_carry / decode_one_up_carry, ONE_UP_CARRY_VERSION 2)
std::optional<Bytes> encode_one_up_carry(const OneUpCarry& carry, const std::vector<std::uint64_t>& players) {
    const auto user = [&](std::int32_t index) -> std::optional<std::uint64_t> {
        if (index < 0 || static_cast<std::size_t>(index) >= players.size()) return std::nullopt;
        return players[static_cast<std::size_t>(index)];
    };
    if (carry.players.size() > 255 || carry.alive.size() > 255 || carry.in_round.size() > 255) return std::nullopt;
    Writer w;
    w.u8(2); // ONE_UP_CARRY_VERSION
    w.varint(static_cast<std::uint64_t>(std::max(carry.start, 0)));
    w.varint(static_cast<std::uint64_t>(std::max(carry.wait, 0)));
    w.u8(carry.restarted ? 1 : 0);
    w.u8(static_cast<std::uint8_t>(carry.players.size()));
    for (const OneUpCarry::Player& player : carry.players) {
        const auto id = user(player.player);
        if (!id) return std::nullopt;
        w.u64(*id);
        w.u8(static_cast<std::uint8_t>(std::clamp(player.letters, 0, 255)));
        w.u8(player.eliminated ? 1 : 0);
        w.signed_(player.best);
        w.u8(player.attempted ? 1 : 0);
    }
    for (const std::vector<std::int32_t>* list : {&carry.alive, &carry.in_round}) {
        w.u8(static_cast<std::uint8_t>(list->size()));
        for (const std::int32_t index : *list) {
            const auto id = user(index);
            if (!id) return std::nullopt;
            w.u64(*id);
        }
    }
    if (carry.leader) {
        const auto id = user(carry.leader->first);
        if (!id) return std::nullopt;
        w.u8(1);
        w.u64(*id);
        w.signed_(carry.leader->second);
    } else {
        w.u8(0);
    }
    return w.take();
}

std::optional<OneUpCarry> decode_one_up_carry(ByteSpan data, const std::vector<std::uint64_t>& players) {
    const auto index = [&](std::uint64_t user_id) -> std::optional<std::int32_t> {
        const auto at = std::find(players.begin(), players.end(), user_id);
        if (at == players.end()) return std::nullopt;
        return static_cast<std::int32_t>(at - players.begin());
    };
    try {
        Reader r(data);
        if (r.u8() != 2) return std::nullopt;
        const std::uint64_t start = r.varint(), wait = r.varint();
        if (start > 0x7fffffffull || wait > 0x7fffffffull) return std::nullopt;
        OneUpCarry carry;
        carry.start = static_cast<std::int32_t>(start);
        carry.wait = static_cast<std::int32_t>(wait);
        carry.restarted = r.u8() != 0;
        std::size_t count = r.u8();
        if (count > MAX_PLAYERS) return std::nullopt;
        for (std::size_t k = 0; k < count; ++k) {
            const std::uint64_t user_id = r.u64();
            OneUpCarry::Player row;
            row.letters = r.u8();
            row.eliminated = r.u8() != 0;
            const std::int64_t best = r.signed_();
            if (best < INT32_MIN || best > INT32_MAX) return std::nullopt;
            row.best = static_cast<std::int32_t>(best);
            row.attempted = r.u8() != 0;
            const auto player = index(user_id);
            if (!player) continue;
            for (const auto& other : carry.players)
                if (other.player == *player) return std::nullopt;
            row.player = *player;
            carry.players.push_back(row);
        }
        std::vector<std::int32_t> lists[2];
        for (auto& list : lists) {
            count = r.u8();
            if (count > MAX_PLAYERS) return std::nullopt;
            for (std::size_t k = 0; k < count; ++k) {
                const auto player = index(r.u64());
                if (!player) continue;
                if (std::find(list.begin(), list.end(), *player) != list.end()) return std::nullopt;
                list.push_back(*player);
            }
        }
        if (r.u8() != 0) {
            const std::uint64_t leader = r.u64();
            const std::int64_t score = r.signed_();
            if (score < INT32_MIN || score > INT32_MAX) return std::nullopt;
            if (const auto player = index(leader)) carry.leader = std::make_pair(*player, static_cast<std::int32_t>(score));
            else carry.leader_left = true;
        }
        r.finish();
        for (std::int32_t player = 0; player < static_cast<std::int32_t>(players.size()); ++player)
            if (std::none_of(carry.players.begin(), carry.players.end(), [&](const OneUpCarry::Player& row) { return row.player == player; }))
                carry.joined.push_back(player);
        carry.alive = std::move(lists[0]);
        carry.alive.insert(carry.alive.end(), carry.joined.begin(), carry.joined.end());
        const std::vector<std::int32_t>& in_round = lists[1];
        std::size_t before = in_round.size();
        if (carry.leader)
            if (const auto at = std::find(in_round.begin(), in_round.end(), carry.leader->first); at != in_round.end()) before = static_cast<std::size_t>(at - in_round.begin());
        carry.in_round.assign(in_round.begin(), in_round.begin() + static_cast<std::ptrdiff_t>(before));
        carry.in_round.insert(carry.in_round.end(), carry.joined.begin(), carry.joined.end());
        carry.in_round.insert(carry.in_round.end(), in_round.begin() + static_cast<std::ptrdiff_t>(before), in_round.end());
        return carry;
    } catch (const DecodeError&) {
        return std::nullopt;
    }
}

std::optional<ServerMessage> decode_server_message(ByteSpan bytes) {
    try {
        return decode(bytes);
    } catch (const DecodeError&) {
        return std::nullopt;
    }
}

const char* server_message_name(ServerMessage::Kind kind) {
    static constexpr const char* names[] = {"Welcome",    "Refused",       "PlayNowResult",      "GameJoined",   "GameAttributes", "PrivacyChanged",    "PlayerJoin",
                                            "PlayerLeave", "Recipe",       "GameReset",          "SyncPoint",    "AllPlayersComplete", "FinalResults",  "GameTimer",
                                            "ExitPostChallenge", "GameChange", "Kicked",         "Facts",        "RemoteFrames",   "FrameAck",          "Pong",
                                            "Vote",       "ChatEnabled",   "Chat",               "Lobbies",      "ChallengeLeave", "GameProposal",      "HostChanged",
                                            "ChallengeOption", "ChallengeEnded", "ChallengeJoining", "ChallengeCarry", "LobbyCode"};
    const std::size_t index = static_cast<std::size_t>(kind);
    return index < std::size(names) ? names[index] : "?";
}

} // namespace skate3::online
