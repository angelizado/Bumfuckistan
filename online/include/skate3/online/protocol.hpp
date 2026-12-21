#pragma once
// Online play: the messages of the Skate 2 Rust port's online protocol (skate2-net `protocol.rs`, protocol 17, release 0.3.6). The
// lobby half follows the original Sk8::Net::Message set with the dedicated server in the role of EA's game server;
// the recipes and replay frames replace the lockstep. This side builds the client's messages and reads the server's.
#include "skate3/online/crypto.hpp"
#include "skate3/online/frames.hpp"
#include "skate3/online/hardware.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::online {

inline constexpr std::size_t MAX_PLAYERS = 8;  // the most players a game holds
inline constexpr std::size_t MAX_LOBBIES = 64; // the most games one lobby browser listing carries
inline constexpr std::size_t MAX_NAME = 64;    // the longest nickname in bytes
inline constexpr std::size_t MAX_RECIPE = 128 * 1024;
inline constexpr std::size_t MAX_FACTS = 16 * 1024;
inline constexpr std::size_t MAX_CONTENT = 4096;
inline constexpr std::size_t MAX_PRESENTED = 15;
inline constexpr std::size_t NICKNAME_CHARACTERS = 16; // where the game's nickname prompt stops
inline constexpr std::size_t CHAT_CHARACTERS = 200;    // where the game's chat prompt stops
inline constexpr std::size_t MAX_CARRY = 512;          // the most bytes a Spot Battle's carried state takes (Carry)

// Sk8::Net::ChallengeType.
namespace challenge {
inline constexpr std::uint8_t OWN_THE_SPOT = 0, SLAP = 1, BEST_TRICK = 2, JAM = 3, ONE_UP = 4, SKATE = 5, DEATH_RACE = 6, HALL_OF_MEAT = 7, ONLINE_FREE_SKATE = 8, COUNT = 9;
}
// Sk8::Net::RequestType of GameRequest.
namespace request {
inline constexpr std::uint8_t START_GAME = 1, CHANGE_PRIVATE_STATUS = 3, KICK_PLAYER = 4, PAUSE = 5, HEARTBEAT = 7, MAKE_HOST = 32;
// PC port additions (0.3.6): the host sets a challenge option, value = option | setting << 8, taken in lobby skate only
// (the host menu's Challenge Options); the host ends a challenge whose options let it run without end.
inline constexpr std::uint8_t SET_CHALLENGE_OPTION = 33, END_CHALLENGE = 34;
}
// A challenge option the host sets (PC port addition, 0.3.6; ServerMessage ChallengeOption).
namespace option {
inline constexpr std::uint8_t INFINITE_ROUNDS = 1; // Spot Battle: no last round, on until the host ends it (0 off, 1 on)
inline constexpr std::uint8_t ROUND_LOCK = 2;      // 1-Up: every round at the start of this round (1..), 0 off
inline constexpr std::uint32_t MAX_ROUND_LOCK = 32;
inline constexpr std::uint8_t CUSTOM_PHYSICS = 3; // any game, any phase (the Rust port's server from branch custom-physics): the host lets players skate with their own physics settings (Realistic Mod), 0 off, 1 on; told to every joiner, off too
}
// GameReset's reset type.
namespace reset {
inline constexpr std::uint8_t LOBBY_SKATE = 0, LOAD_CHALLENGE = 1, CHALLENGE = 2;
}
// Message_GameProposal::ProposalType: a freeskate activity proposed in an online free skate.
namespace proposal {
inline constexpr std::uint8_t PROPOSE = 0, ACCEPT = 1, BROADCAST = 2, TIMEOUT = 3, MISSED = 4;
}
// Sk8::Net::TimerType of GameTimer.
namespace timer {
inline constexpr std::uint8_t LOCK_TIME = 1, START_TIME = 2, HURRY_TIME = 3, DISPLAY_RESULTS = 4;
}
// What became of a matchmaking request.
namespace play_now {
inline constexpr std::uint8_t JOINED = 0, NO_MATCH = 1, NO_SERVER = 2, CANCELED = 3, FULL = 4;
// Join By Code (0.3.7, PC port addition): the coded game plays another version or a challenge this build has not; the
// address tried too many codes of late; the game plays a freeskate activity, which takes no one in until it ends.
inline constexpr std::uint8_t REFUSED = 5, TOO_MANY_TRIES = 6, BUSY = 7;
}
// A game's lobby code (0.3.7, PC port addition): six digits, the first not 0, from the game's making to its end; its host
// is told it (ServerMessage LobbyCode) and anyone who has it joins the game with it (client_message::join_by_code).
namespace lobby_code {
inline constexpr std::uint32_t FIRST = 100'000, LAST = 999'999;
inline constexpr bool valid(std::uint32_t code) { return code >= FIRST && code <= LAST; }
}
// Why a player left a game.
namespace leave {
inline constexpr std::uint8_t QUIT = 0, LOST_CONNECTION = 1, KICKED_BY_HOST = 4, KICKED_FOR_INACTIVITY = 5, KICKED_FOR_HOST_REQUEST = 6, KICKED_FOR_NICKNAME = 7,
                              KICKED_BEFORE_SIGN_IN = 8, KICKED_FOR_CHAT = 9, KICKED_FOR_FLOOD = 10,
                              KICKED_FOR_IDLE = 11, // 0.3.6: 60 s with neither a frame nor Busy where no round waited on it
                              KICKED_FOR_ITEMS = 12; // 0.3.7: misused the custom items extension (an item message unreliable, a chunk out of order)

}
// Why the server refused a client.
namespace refuse {
inline constexpr std::uint8_t VERSION = 1, FULL = 2, BUILD = 4;
}

// Whether a nickname is one the game's prompt makes: 1 to 16 letters, digits, spaces, '-', '_' or ''', at least one a
// letter or a digit, no space at either end. The server drops a connection that signs in with any other.
bool valid_nickname(std::string_view nickname);
// Who a player with no valid nickname plays as, and `typed` (the spaces around it off) when it is a nickname of the player's
// own: a valid one other than that, in any case. nullopt: the player has not named themself (the game asks, online_play.hpp).
inline constexpr std::string_view DEFAULT_NICKNAME = "Skater";
std::optional<std::string> own_nickname(std::string_view typed);
// Whether a chat line is one the game's chat prompt sends: 1 to 200 printable ASCII characters, no space at either
// end. The server drops a connection that sends any other.
bool valid_chat(std::string_view text);

struct GameAttributes {
    std::string game_version;
    std::uint8_t challenge_type = 0;
    std::uint64_t challenge_key = 0;
    bool is_private = false;
    std::uint8_t max_players = 0;
    bool ranked = false;
};

enum class PlayNowMode : std::uint8_t { Quick = 0, Custom = 1, Freeskate = 2 };

struct PlayNow {
    PlayNowMode mode = PlayNowMode::Freeskate;
    bool ranked = false;
    std::uint8_t challenge_type = challenge::ONLINE_FREE_SKATE;
    std::optional<std::uint64_t> challenge_key; // the preferred challenge, or any
    bool is_private = false;
    bool create = false;            // the custom match's Create rather than Join
    std::uint64_t fallback_key = 0; // the challenge a new game starts with when none matches
    std::string game_version;
};

struct PlayerInfo {
    std::uint64_t user_id = 0;
    std::uint8_t slot = 0;
    std::string name;
};

enum class Phase : std::uint8_t { LobbySkate = 0, LoadingChallenge = 1, Challenge = 2, Results = 3 };

// One game as the lobby browser lists it.
struct LobbyInfo {
    std::uint32_t game = 0;
    std::uint8_t challenge_type = 0;
    std::uint64_t challenge_key = 0;
    std::uint8_t players = 0;
    std::uint8_t max_players = 0;
    Phase phase = Phase::LobbySkate;
    std::vector<std::string> names; // 0.3.7: the members' nicknames in slot order, at most `players` (the browser's Players popup)
};

struct GameResult {
    float event_time = 0.0f;
    std::int32_t score = 0;
    std::uint32_t finish_reason = 0;
    std::uint16_t ranking = 0;
    bool players_choice = false;
};

struct PlayerStats {
    std::uint64_t user_id = 0;
    GameResult result;
    std::int32_t cash = 0;
    float exp = 0.0f;
    std::int32_t wager = 0;
    std::int32_t winnings = 0;
};

struct Presented {
    bool speech = false;
    std::uint32_t seq = 0;
    std::uint8_t notification = 0; // NIS
    std::int32_t character = 0;    // speech
    std::int32_t id = 0;           // speech
};

struct FactsNotes {
    std::vector<std::pair<std::uint8_t, std::int32_t>> votes;
    std::vector<std::uint8_t> left;
    bool syncing = false;
    std::vector<Presented> presented;
    bool ended = false; // 0.3.6: the host ended the challenge (ChallengeEnded): every console ends it at this tick
};

// The client's messages, encoded.
namespace client_message {
// 0.3.8 (protocol 20): the sign-in carries the machine's hardware IDs (hardware.hpp), at most hardware::MAX_IDS.
Bytes hello(std::string_view nickname, std::string_view game_version, std::span<const hardware::HardwareId> hardware = {});
Bytes play_now_request(const PlayNow& play);
Bytes cancel_play_now();
Bytes leave_game();
Bytes recipe(ByteSpan data);
Bytes game_request(std::uint8_t request, std::uint64_t value);
Bytes reset_attributes(const GameAttributes& attributes);
Bytes request_change(std::uint8_t challenge_type, std::uint64_t challenge_key);
Bytes challenge_loaded();
Bytes sync_point(std::uint32_t round);
Bytes complete();
Bytes results(const GameResult& result);
// One challenge tick's facts of the local player (facts.hpp): `tick` its own tick counter, `stint` which run of facts
// this is, `data` the coder's bytes.
Bytes facts(std::uint32_t tick, std::uint32_t stint, const FactsNotes& notes, ByteSpan data);
Bytes frames(const EncodedRun& run);
struct FrameAckEntry {
    std::uint8_t slot;
    std::uint32_t latest;
    std::uint32_t mask;
};
Bytes frame_acks(const std::vector<FrameAckEntry>& acks);
Bytes ping(std::uint64_t time);
Bytes vote(std::int32_t score);
Bytes busy();
Bytes chat(std::string_view text);
Bytes list_lobbies();
Bytes join_lobby(std::uint32_t game);
Bytes leave_challenge();
Bytes game_proposal(std::uint8_t kind, std::uint64_t activity);
Bytes content(const std::vector<std::uint64_t>& challenges);
Bytes stalled(std::uint64_t user_id, std::uint32_t tick);
// 0.3.6: a Spot Battle's state at the turn it has just ended, for a player who waits to join it (ChallengeJoining).
Bytes carry(std::uint32_t session, ByteSpan data);
// 0.3.7: the pause menu's Enter Challenge (a member who left the Spot Battle in play joins it again at its next turn), and
// the Online options' Join By Code (the game with that lobby code; else PlayNowResult says why).
Bytes enter_challenge();
Bytes join_by_code(std::uint32_t code);
} // namespace client_message

// A Spot Battle's state carried to a player who joins it in play (0.3.6, online_challenge.rs encode_carry / decode_carry,
// CARRY_VERSION 1): players are indices into the round's table here, user ids on the wire.
struct SpotBattleCarry {
    std::int32_t round = 1;
    std::int32_t played = 0;          // how many of `order` had this round's turn
    std::vector<std::int32_t> order;  // player indices in turn order
    struct Rank {
        std::int32_t player = 0, score = 0;
        bool bonus = false;
    };
    std::vector<Rank> ranking;        // best rank first
    std::optional<std::pair<std::int32_t, std::int32_t>> vote; // the highest vote: score, player
};
// The state for the server, its players named by `players` (the round's user ids by index); nullopt when it names a
// player the table has not.
std::optional<Bytes> encode_carry(const SpotBattleCarry& carry, const std::vector<std::uint64_t>& players);
// The state a restarted battle starts from, for its own table: the carried players in their turn order, then the ones
// who joined (last in the round, no score); a carried player no longer in the table is left out. nullopt for bytes that
// are no such state.
std::optional<SpotBattleCarry> decode_carry(ByteSpan data, const std::vector<std::uint64_t>& players);

// ==== online 0.3.7 1-Up join ==== A Skate 3 1-Up's state where its next run is about to be set up (setup_run), carried to a
// player who joins it in play (the Skate 2 Rust port's 0.3.7: challenge/players.rs OneUpCarry, session/online/
// online_challenge.rs encode_one_up_carry / decode_one_up_carry, ONE_UP_CARRY_VERSION 2; its first byte tells it from a Spot
// Battle's). Players are indices into the round's table here (Competitor[i].ID = i - 1), user ids on the wire.
struct OneUpCarry {
    struct Player {
        std::int32_t player = 0, letters = 0; // NumLetters
        bool eliminated = false;              // Eliminated, also for a player who left (Disconnected)
        std::int32_t best = 0;                // BestScore
        bool attempted = false;               // AttemptedChallenge
        bool operator==(const Player&) const = default;
    };
    std::int32_t start = 0, wait = 0;   // CurrentStartIndex / CurrentWaitIndex, from 1
    bool restarted = false;             // RoundRestarted
    std::vector<Player> players;        // every Competitor row
    std::vector<std::int32_t> alive;    // NonEliminatedPlayers, in its order
    std::vector<std::int32_t> in_round; // PlayersInRound from the player whose run is next on, in its order
    std::optional<std::pair<std::int32_t, std::int32_t>> leader; // RoundLeaderPlayerIndex and RoundBestScore, where the round has one
    bool leader_left = false;           // (decoded) the round's leader is no longer in the table: the round starts again
    std::vector<std::int32_t> joined;   // (decoded) the table's players who were not in the 1-Up before, in table order
    bool operator==(const OneUpCarry&) const = default;
};
// The state for the server, its players named by `players`; nullopt when it names a player the table has not.
std::optional<Bytes> encode_one_up_carry(const OneUpCarry& carry, const std::vector<std::uint64_t>& players);
// The state a restarted 1-Up starts from, for its own table. A carried player no longer in the table is left out (a leader
// who left marks the round to start again); the players who were not in the 1-Up before (`joined`) are still in it, after
// the players carried, and in the round after the carried players who have still to run against the round's leader (before
// the leader, who comes last of the round from its next run on), else after all of them. nullopt for bytes that are no such
// state.
std::optional<OneUpCarry> decode_one_up_carry(ByteSpan data, const std::vector<std::uint64_t>& players);

// A message from the server. `kind` says which fields are set.
struct ServerMessage {
    enum class Kind : std::uint8_t {
        Welcome = 0,        // user_id
        Refused,            // code (refuse::*)
        PlayNowResult,      // code (play_now::*)
        GameJoined,         // game, slot, attributes, players, phase, participants, host
        GameAttributes,     // attributes
        PrivacyChanged,     // is_private
        PlayerJoin,         // players[0]
        PlayerLeave,        // user_id, code (leave::*)
        Recipe,             // user_id, data
        GameReset,          // code (reset::*), seed, session, reset_participants, activity
        SyncPoint,          // round
        AllPlayersComplete, //
        FinalResults,       // results
        GameTimer,          // code (timer::*), value
        ExitPostChallenge,  //
        GameChange,         // challenge_type, challenge_key, delay (milliseconds)
        Kicked,             // code (leave::*)
        Facts,              // slot, tick, stint, notes, data
        RemoteFrames,       // slot, run
        FrameAck,           // latest, mask
        Pong,               // value
        Vote,               // user_id, score
        ChatEnabled,        //
        Chat,               // user_id, text
        Lobbies,            // lobbies
        ChallengeLeave,     // user_id
        GameProposal,       // code (proposal::*), activity, user_id, timeout (milliseconds)
        HostChanged,        // user_id
        ChallengeOption,    // code (option::*), value: as the host set it (0.3.6)
        ChallengeEnded,     // the host ended the challenge in play (0.3.6)
        ChallengeJoining,   // a player waits to join the Spot Battle in play: send its state (0.3.6)
        ChallengeCarry,     // data: the state the battle about to load starts from (0.3.6)
        LobbyCode,          // lobby_code: the game's code, to its host after GameJoined / HostChanged (0.3.7)
    };
    Kind kind = Kind::Welcome;
    std::uint64_t user_id = 0;
    std::uint8_t code = 0;
    std::uint32_t game = 0;
    std::uint8_t slot = 0;
    GameAttributes attributes;
    std::vector<PlayerInfo> players;
    Phase phase = Phase::LobbySkate;
    std::vector<std::uint64_t> participants;
    std::uint64_t host = 0;
    bool is_private = false;
    Bytes data;
    std::uint32_t seed = 0;
    std::uint32_t session = 0;
    std::array<std::uint64_t, MAX_PLAYERS> reset_participants{};
    std::uint64_t activity = 0;
    std::uint32_t round = 0;
    std::vector<PlayerStats> results;
    std::uint64_t value = 0;
    std::uint8_t challenge_type = 0;
    std::uint64_t challenge_key = 0;
    std::uint32_t delay = 0;
    std::uint32_t tick = 0;
    std::uint32_t stint = 0;
    FactsNotes notes;
    EncodedRun run;
    std::uint32_t latest = 0;
    std::uint32_t mask = 0;
    std::int32_t score = 0;
    std::string text;
    std::vector<LobbyInfo> lobbies;
    std::uint32_t timeout = 0;
    std::uint32_t lobby_code = 0;
};

// The message in `bytes`; nullopt for a malformed one.
std::optional<ServerMessage> decode_server_message(ByteSpan bytes);
const char* server_message_name(ServerMessage::Kind kind);

} // namespace skate3::online
