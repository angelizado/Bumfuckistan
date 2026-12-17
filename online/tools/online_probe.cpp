// skate3_online_probe: the wire layer against a real Skate 2 Rust port server, from the command line. Signs in, asks
// for the lobby list, optionally matchmakes or joins a free skate and stays in it (saying Busy, or sending synthetic
// replay frames), and prints what it hears. research/ONLINE.md.
//
//   skate3_online_probe [--server host:port] [--name nickname] [--secret <64 hex>] [--version <game version>]
//                       [--seconds n] [--freeskate <challenge key hex>] [--join <game id>] [--code <lobby code>] [--frames] [--chat "line"] [--load]
//
// --load: answer a challenge's load (GameReset LoadChallenge) with ChallengeLoaded, so a challenge that takes this member in
// starts with it (a stand-in for a player joining a Spot Battle or 1-Up in play: it sends no facts, so the server takes it out
// of the challenge again after its five seconds).
//
// Without --secret / --server the build's own release secret and default server are used (online/CMakeLists.txt).
#include "skate3/online/client.hpp"
#include "skate3/online/release.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <string>
#include <thread>

namespace {

using namespace skate3::online;

const char* disconnect_name(Disconnect::Kind kind) {
    switch (kind) {
    case Disconnect::Kind::Unreachable: return "unreachable";
    case Disconnect::Kind::Refused: return "refused";
    case Disconnect::Kind::Closed: return "closed";
    case Disconnect::Kind::TimedOut: return "timed out";
    case Disconnect::Kind::Network: return "network";
    }
    return "?";
}

std::uint32_t bits(float value) {
    std::uint32_t out;
    std::memcpy(&out, &value, 4);
    return out;
}

// A skater standing and slowly turning: a valid frame of 148 neutral bones.
NetFrame synthetic_frame(std::uint32_t tick, bool sample) {
    NetFrame frame;
    frame.tick = tick;
    const float heading = float(tick) * 0.01f;
    frame.header[ROOT_WORD + 1] = bits(std::sin(heading * 0.5f));
    frame.header[ROOT_WORD + 3] = bits(std::cos(heading * 0.5f));
    frame.header[ROOT_WORD + 4] = bits(0.0f);
    frame.header[ROOT_WORD + 5] = bits(0.0f);
    frame.header[ROOT_WORD + 6] = bits(0.0f);
    frame.header[ROOT_WORD + 7] = bits(1.0f);
    if (sample) frame.pose = std::vector<Bone>(148, Bone{1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1});
    return frame;
}

} // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0); // a script reads the lobby code while this runs
    std::string server(default_server());
    std::string name = "S3Probe";
    std::string version(game_version());
    Build build = release_build();
    double seconds = 6.0;
    std::optional<std::uint64_t> freeskate;
    std::optional<std::uint32_t> join, code;
    bool send_frames = false, answer_loads = false;
    std::string chat;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const auto value = [&]() -> std::string { return i + 1 < argc ? argv[++i] : std::string(); };
        if (arg == "--server") server = value();
        else if (arg == "--name") name = value();
        else if (arg == "--version") version = value();
        else if (arg == "--seconds") seconds = std::atof(value().c_str());
        else if (arg == "--freeskate") freeskate = std::strtoull(value().c_str(), nullptr, 16);
        else if (arg == "--join") join = std::uint32_t(std::strtoul(value().c_str(), nullptr, 10));
        else if (arg == "--code") code = std::uint32_t(std::strtoul(value().c_str(), nullptr, 10)); // a lobby code (0.3.7)
        else if (arg == "--frames") send_frames = true;
        else if (arg == "--load") answer_loads = true;
        else if (arg == "--chat") chat = value();
        else if (arg == "--secret") {
            const auto parsed = Build::from_hex(value());
            if (!parsed) {
                std::cerr << "--secret takes 64 hexadecimal digits\n";
                return 2;
            }
            build = *parsed;
        } else {
            std::cerr << "unknown argument " << arg << "\n";
            return 2;
        }
    }
    if (!valid_nickname(name)) {
        std::cerr << "not a nickname the server takes: " << name << "\n";
        return 2;
    }
    std::printf("server %s, build %s%s, version %s, as %s\n", server.c_str(), build.id().c_str(), build.is_development() ? " (development: no release key)" : "", version.c_str(), name.c_str());
    Client client(server, name, version, build, false, fallback_build());
    const auto start = std::chrono::steady_clock::now();
    auto last_busy = start;
    bool signed_in = false, in_game = false, done = false, chat_sent = false;
    std::uint64_t self = 0;
    std::uint32_t tick = 0;
    std::vector<NetFrame> run;
    std::size_t frames_heard = 0;
    int result = 1;
    while (!done && std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < seconds) {
        for (ClientEvent& event : client.poll()) {
            switch (event.kind) {
            case ClientEvent::Kind::SignedIn:
                signed_in = true;
                self = event.user_id;
                result = 0;
                std::printf("signed in: user %016llx\n", static_cast<unsigned long long>(self));
                client.send(client_message::list_lobbies());
                if (freeskate) {
                    PlayNow play;
                    play.mode = PlayNowMode::Freeskate;
                    play.challenge_type = challenge::ONLINE_FREE_SKATE;
                    play.challenge_key = *freeskate;
                    play.fallback_key = *freeskate;
                    play.game_version = version;
                    client.send(client_message::play_now_request(play));
                } else if (code) {
                    client.send(client_message::join_by_code(*code));
                } else if (join) {
                    client.send(client_message::join_lobby(*join));
                }
                break;
            case ClientEvent::Kind::Disconnected:
                std::printf("disconnected: %s code %u %s\n", disconnect_name(event.disconnect.kind), event.disconnect.code, event.disconnect.text.c_str());
                done = true;
                if (!signed_in) result = 1;
                break;
            case ClientEvent::Kind::Frame:
                if (++frames_heard % 60 == 1)
                    std::printf("frame of %016llx tick %u%s (%zu bones, %zu audio words, %zu hud words)\n", static_cast<unsigned long long>(event.user_id), event.frame.tick, event.frame.pose ? " sample" : "",
                                event.frame.pose ? event.frame.pose->size() : 0, event.frame.audio_words.size(), event.frame.hud.size());
                break;
            case ClientEvent::Kind::Facts: break;
            case ClientEvent::Kind::Message: {
                const ServerMessage& m = event.message;
                std::printf("%s", server_message_name(m.kind));
                switch (m.kind) {
                case ServerMessage::Kind::Lobbies:
                    std::printf(": %zu game(s)", m.lobbies.size());
                    for (const LobbyInfo& lobby : m.lobbies) {
                        std::printf("\n  game %u type %u key %016llx players %u/%u phase %u", lobby.game, lobby.challenge_type, static_cast<unsigned long long>(lobby.challenge_key), lobby.players, lobby.max_players,
                                    unsigned(lobby.phase));
                        for (const std::string& member : lobby.names) std::printf(" %s", member.c_str());
                    }
                    break;
                case ServerMessage::Kind::LobbyCode: std::printf(": %u", m.lobby_code); break;
                case ServerMessage::Kind::PlayNowResult: std::printf(": result %u", m.code); break;
                case ServerMessage::Kind::GameJoined:
                    in_game = true;
                    std::printf(": game %u slot %u type %u key %016llx version %s host %016llx phase %u", m.game, m.slot, m.attributes.challenge_type, static_cast<unsigned long long>(m.attributes.challenge_key),
                                m.attributes.game_version.c_str(), static_cast<unsigned long long>(m.host), unsigned(m.phase));
                    for (const PlayerInfo& player : m.players) std::printf("\n  slot %u %016llx %s", player.slot, static_cast<unsigned long long>(player.user_id), player.name.c_str());
                    client.send(client_message::recipe({}));
                    break;
                case ServerMessage::Kind::PlayerJoin: std::printf(": slot %u %s", m.players[0].slot, m.players[0].name.c_str()); break;
                case ServerMessage::Kind::PlayerLeave: std::printf(": %016llx reason %u", static_cast<unsigned long long>(m.user_id), m.code); break;
                case ServerMessage::Kind::Recipe: std::printf(": %016llx %zu bytes", static_cast<unsigned long long>(m.user_id), m.data.size()); break;
                case ServerMessage::Kind::Chat: std::printf(": %016llx \"%s\"", static_cast<unsigned long long>(m.user_id), m.text.c_str()); break;
                case ServerMessage::Kind::Kicked: std::printf(": reason %u", m.code); break;
                case ServerMessage::Kind::GameReset:
                    std::printf(": kind %u", m.code);
                    if (answer_loads && m.code == reset::LOAD_CHALLENGE) {
                        client.send(client_message::challenge_loaded());
                        std::printf(" (answered ChallengeLoaded)");
                    }
                    break;
                case ServerMessage::Kind::ChatEnabled:
                    if (!chat.empty() && !chat_sent && valid_chat(chat)) {
                        client.send(client_message::chat(chat));
                        chat_sent = true;
                    }
                    break;
                default: break;
                }
                std::printf("\n");
                break;
            }
            }
        }
        const auto now = std::chrono::steady_clock::now();
        if (in_game && send_frames) {
            // 60 ticks a second in runs of three, the last a sample.
            const std::uint32_t due = std::uint32_t(std::chrono::duration<double>(now - start).count() * 60.0);
            while (tick < due) {
                ++tick;
                run.push_back(synthetic_frame(tick, tick % INTERVAL == 0));
                if (tick % INTERVAL == 0) {
                    client.send_tick({}, std::move(run));
                    run.clear();
                }
            }
        } else if (in_game && now - last_busy >= std::chrono::milliseconds(250)) {
            last_busy = now;
            client.send(client_message::busy());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    const TransportStats stats = client.stats();
    std::printf("%llu datagrams out (%llu bytes), %llu in (%llu bytes), %llu resent, ping %.1f ms, %zu frames heard\n", static_cast<unsigned long long>(stats.datagrams_sent),
                static_cast<unsigned long long>(stats.bytes_sent), static_cast<unsigned long long>(stats.datagrams_received), static_cast<unsigned long long>(stats.bytes_received),
                static_cast<unsigned long long>(stats.resent_fragments), client.rtt_ms(), frames_heard);
    if (!signed_in) std::printf("never signed in\n");
    return result;
}
