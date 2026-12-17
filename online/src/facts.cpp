// Online play: the challenge facts codec (skate2-core `online/facts.rs`). See facts.hpp. The coding has to match the
// Rust port's bit for bit: every game decodes the others' frames against the same history.
#include "skate3/online/facts.hpp"

#include "skate3/online/codec.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace skate3::online {

namespace {

constexpr std::size_t max_layout = 8 * 1024; // the longest layout accepted
constexpr std::size_t max_list = 256;        // the most entries of a list
constexpr std::size_t zero_run_split = 3;    // zero bytes inside a changed run that stay in it rather than split it

// An MSB-first bit stream with Elias gamma codes (skate2-net `codec.rs` BitWriter / BitReader).
class BitWriter {
public:
    void write(std::uint64_t value, std::uint32_t count) { // the low `count` bits, most significant first
        std::uint32_t remaining = count;
        while (remaining > 0) {
            const std::uint32_t take = std::min<std::uint32_t>(remaining, 32);
            remaining -= take;
            const std::uint64_t chunk = (value >> remaining) & ((std::uint64_t(1) << take) - 1);
            accumulator_ = (accumulator_ << take) | chunk;
            bits_ += take;
            while (bits_ >= 8) {
                bits_ -= 8;
                bytes_.push_back(std::uint8_t(accumulator_ >> bits_));
            }
            accumulator_ &= (std::uint64_t(1) << bits_) - 1;
        }
    }
    void gamma(std::uint64_t value) { // Elias gamma of value + 1: zero is one bit
        const std::uint64_t coded = value + 1;
        if (coded == 0) {
            write(0, 64);
            write(1, 1);
            write(value, 64);
            return;
        }
        const std::uint32_t width = 64 - std::uint32_t(std::countl_zero(coded));
        write(0, width - 1);
        write(coded, width);
    }
    void signed_(std::int64_t value) { gamma(zigzag(value)); }
    Bytes finish() {
        if (bits_ > 0) bytes_.push_back(std::uint8_t(accumulator_ << (8 - bits_)));
        return std::move(bytes_);
    }

private:
    Bytes bytes_;
    std::uint64_t accumulator_ = 0;
    std::uint32_t bits_ = 0;
};

class BitReader {
public:
    explicit BitReader(ByteSpan data) : data_(data) {}
    std::uint64_t read(std::uint32_t count) {
        if (bit_ + count > data_.size() * 8) throw DecodeError("bit stream truncated");
        std::uint64_t value = 0;
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint8_t byte = data_[bit_ / 8];
            value = (value << 1) | ((byte >> (7 - bit_ % 8)) & 1u);
            ++bit_;
        }
        return value;
    }
    std::uint64_t gamma() {
        std::uint32_t zeros = 0;
        while (read(1) == 0) {
            ++zeros;
            if (zeros > 64) throw DecodeError("gamma code too long");
        }
        if (zeros == 64) return read(64);
        const std::uint64_t rest = read(zeros);
        return ((std::uint64_t(1) << zeros) | rest) - 1;
    }
    std::int64_t signed_() { return unzigzag(gamma()); }
    std::size_t byte_len() const { return (bit_ + 7) / 8; } // the bytes read so far, the last one's padding included

private:
    ByteSpan data_;
    std::size_t bit_ = 0;
};

std::uint32_t bits_of(float value) {
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

float float_of(std::uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

// A float's bits in value order: negative values below positive ones, each side in order.
std::uint32_t ordered(float value) {
    const std::uint32_t bits = bits_of(value);
    return (bits >> 31) == 1 ? ~bits : bits | 0x80000000u;
}

float unordered(std::uint32_t value) {
    return float_of((value >> 31) == 1 ? value & 0x7fffffffu : ~value);
}

// Another game's float as the challenge reads it: one that is no number reads as zero.
float finite(float value) {
    return std::isfinite(value) ? value : 0.f;
}

std::array<float, FactsCoder::smooth_values> smooth(const MissionFrame& f) {
    const HomBail& bail = f.hom_bail;
    return {f.tester_base[0], f.tester_base[1], f.tester_base[2], f.tester_top[0], f.tester_top[1], f.tester_top[2], f.tester_centre_of_mass[0], f.tester_centre_of_mass[1],
            f.tester_centre_of_mass[2], f.deck_speed, f.surface_speed, f.time_until_wipeout_teleport, bail.overall_duration, bail.moving_duration, bail.skeleton_over_duration,
            bail.severe_duration, bail.rotation, bail.accumulated_air_drop_height, bail.max_air_drop_height, bail.bail_speed, f.manual_length, f.manual_time, f.moving_wipeout_duration};
}

void set_smooth(MissionFrame& f, const std::array<float, FactsCoder::smooth_values>& v) {
    f.tester_base = {v[0], v[1], v[2]};
    f.tester_top = {v[3], v[4], v[5]};
    f.tester_centre_of_mass = {v[6], v[7], v[8]};
    f.deck_speed = v[9];
    f.surface_speed = v[10];
    f.time_until_wipeout_teleport = v[11];
    HomBail& bail = f.hom_bail;
    bail.overall_duration = v[12];
    bail.moving_duration = v[13];
    bail.skeleton_over_duration = v[14];
    bail.severe_duration = v[15];
    bail.rotation = v[16];
    bail.accumulated_air_drop_height = v[17];
    bail.max_air_drop_height = v[18];
    bail.bail_speed = v[19];
    f.manual_length = v[20];
    f.manual_time = v[21];
    f.moving_wipeout_duration = v[22];
}

// The layout's length change, then each changed run after the zero run before it.
void write_delta(Writer& w, const Bytes& previous, const Bytes& current) {
    w.signed_(static_cast<std::int64_t>(current.size()) - static_cast<std::int64_t>(previous.size()));
    Bytes changes(current.size());
    for (std::size_t i = 0; i < current.size(); ++i) changes[i] = std::uint8_t(current[i] ^ (i < previous.size() ? previous[i] : 0));
    std::size_t at = 0;
    while (at < changes.size()) {
        std::size_t start = at;
        while (start < changes.size() && changes[start] == 0) ++start;
        if (start >= changes.size()) break;
        std::size_t end = start;
        while (end < changes.size()) {
            if (changes[end] != 0) {
                ++end;
                continue;
            }
            std::size_t gap = 0;
            while (end + gap < changes.size() && changes[end + gap] == 0) ++gap;
            if (gap >= zero_run_split || end + gap >= changes.size()) break;
            end += gap;
        }
        w.varint(start - at);
        w.bytes(ByteSpan(changes.data() + start, end - start));
        at = end;
    }
}

Bytes read_delta(const Bytes& previous, Reader& r) {
    const std::int64_t change = r.signed_();
    const std::int64_t before = static_cast<std::int64_t>(previous.size());
    if ((change > 0 && before > INT64_MAX - change) || (change < 0 && before + change < 0) || static_cast<std::uint64_t>(before + change) > max_layout) throw DecodeError("facts layout out of range");
    const std::size_t length = static_cast<std::size_t>(before + change);
    Bytes out(length, 0);
    for (std::size_t i = 0; i < length && i < previous.size(); ++i) out[i] = previous[i];
    std::size_t at = 0;
    while (!r.empty()) {
        const std::uint64_t offset = r.varint();
        if (offset > max_layout) throw DecodeError("facts layout out of range");
        at += static_cast<std::size_t>(offset);
        const auto run = r.bytes(max_layout);
        if (at > length || run.size() > length - at) throw DecodeError("facts run past the frame");
        for (std::size_t i = 0; i < run.size(); ++i) out[at + i] ^= run[i];
        at += run.size();
    }
    return out;
}

void write_i32(Writer& w, std::int32_t value) { w.u32(static_cast<std::uint32_t>(value)); }
std::int32_t read_i32(Reader& r) { return static_cast<std::int32_t>(r.u32()); }
float read_f32(Reader& r) { return finite(r.f32()); }

template <std::size_t N>
std::uint64_t pack(const std::array<bool, N>& bits) {
    std::uint64_t word = 0;
    for (std::size_t i = 0; i < N; ++i) word |= std::uint64_t(bits[i] ? 1 : 0) << i;
    return word;
}

template <std::size_t N>
std::uint32_t pack_pairs(const std::array<std::array<bool, 2>, N>& pairs) {
    std::uint32_t word = 0;
    for (std::size_t i = 0; i < N; ++i)
        for (std::size_t k = 0; k < 2; ++k) word |= std::uint32_t(pairs[i][k] ? 1 : 0) << (2 * i + k);
    return word;
}

// The frame's flags, one bit each in this order.
std::array<bool, 40> flags(const MissionFrame& f) {
    return {f.tester_valid,
            f.physics_requested_teleport,
            f.teleporting,
            f.is_regular_stance,
            f.just_wiped_out,
            f.hom_bail_in_progress,
            f.hom_bail_completed,
            f.is_teleport_finished,
            f.is_wipeout_teleport_pending,
            f.is_in_state_grinding,
            f.filtered_grinding,
            f.is_in_state_air,
            f.skateboard_airborne,
            f.in_a_current_trick,
            f.sequence_begun,
            f.in_sequence,
            f.is_onboard_or_hippy_jumping,
            f.was_onboard_or_hippy_jumping,
            f.is_offboard_and_not_hippy_jumping,
            f.was_offboard_and_not_hippy_jumping,
            f.is_grabbing_object,
            f.finished_pattern_matches[0],
            f.finished_pattern_matches[1],
            f.finished_pattern_matches[2],
            f.current_pattern_matches[0],
            f.current_pattern_matches[1],
            f.current_pattern_matches[2],
            f.finished_grind_object.valid,
            f.finished_grind.has_value(),
            f.finished_air.has_value(),
            f.finished_manual.has_value(),
            f.finished_powerslide.has_value(),
            f.performed_gesture.has_value(),
            f.sequence_completed.has_value(),
            f.sequence_completed && f.sequence_completed->successfully,
            f.sequence_completed_successfully,
            f.is_in_state_ground,
            f.wiping_out,
            f.is_riding_fakie,
            f.is_riding_switch};
}

void write_contexts(Writer& w, const ContextUidLists& lists) {
    for (const auto& group : lists.uids)
        for (const auto& [id, kind] : group) {
            w.u32(id);
            write_i32(w, kind);
        }
    for (const std::uint32_t count : lists.counts) w.u32(count);
}

ContextUidLists read_contexts(Reader& r) {
    ContextUidLists lists;
    for (auto& group : lists.uids)
        for (auto& entry : group) {
            entry.first = r.u32();
            entry.second = read_i32(r);
        }
    for (std::uint32_t& count : lists.counts) count = r.u32();
    return lists;
}

void write_air(Writer& w, const FinishedAir& air) {
    w.u8(std::uint8_t((air.landed_successfully ? 1 : 0) | (air.landing_was_sketchy ? 2 : 0) | (air.started_switched ? 4 : 0) | (air.grab_occured ? 8 : 0) | (air.tweak_occured ? 16 : 0)));
    write_i32(w, air.first_scorable_id);
    write_i32(w, air.player_spin180_count);
    write_i32(w, air.in_air_frames);
    w.f32(air.height_to_peak);
    w.f32(air.horizontal_distance);
    w.f32(air.grab_time);
    write_i32(w, air.player_num_flips);
    w.u32(pack_pairs(air.big_trick_thresholds));
    write_contexts(w, air.initial_context);
    write_contexts(w, air.end_context);
    write_contexts(w, air.accumulated_context);
}

FinishedAir read_air(Reader& r) {
    FinishedAir air;
    const std::uint8_t bits = r.u8();
    air.landed_successfully = (bits & 1) != 0;
    air.landing_was_sketchy = (bits & 2) != 0;
    air.started_switched = (bits & 4) != 0;
    air.grab_occured = (bits & 8) != 0;
    air.tweak_occured = (bits & 16) != 0;
    air.first_scorable_id = read_i32(r);
    air.player_spin180_count = read_i32(r);
    air.in_air_frames = read_i32(r);
    air.height_to_peak = read_f32(r);
    air.horizontal_distance = read_f32(r);
    air.grab_time = read_f32(r);
    air.player_num_flips = read_i32(r);
    const std::uint32_t thresholds = r.u32();
    for (std::size_t i = 0; i < air.big_trick_thresholds.size(); ++i)
        for (std::size_t k = 0; k < 2; ++k) air.big_trick_thresholds[i][k] = ((thresholds >> (2 * i + k)) & 1) != 0;
    air.initial_context = read_contexts(r);
    air.end_context = read_contexts(r);
    air.accumulated_context = read_contexts(r);
    return air;
}

// The bail's values other than its save image and smooth values.
void write_hom(Writer& w, const HomBail& bail) {
    for (const std::int32_t level : bail.bone_damage_levels) write_i32(w, level);
    w.u32(bail.score);
    for (const std::uint32_t score : bail.bone_scores) w.u32(score);
    for (const std::uint32_t score : bail.bonus_scores) w.u32(score);
    w.u32(bail.max_air_frames);
    for (const std::uint32_t count : bail.entity_counts) w.u32(count);
    w.u32(bail.security_guards_hit);
    w.u32(bail.accumulated_air_drop_frames);
    w.u32(bail.bone_score);
    w.u32(bail.bonus_score);
    w.u32(bail.rotation_score);
    w.u32(bail.num_body_tweaks_performed);
    write_i32(w, bail.current_body_tweak);
}

HomBail read_hom(Reader& r) {
    HomBail bail;
    for (std::int32_t& level : bail.bone_damage_levels) level = read_i32(r);
    bail.score = r.u32();
    for (std::uint32_t& score : bail.bone_scores) score = r.u32();
    for (std::uint32_t& score : bail.bonus_scores) score = r.u32();
    bail.max_air_frames = r.u32();
    for (std::uint32_t& count : bail.entity_counts) count = r.u32();
    bail.security_guards_hit = r.u32();
    bail.accumulated_air_drop_frames = r.u32();
    bail.bone_score = r.u32();
    bail.bonus_score = r.u32();
    bail.rotation_score = r.u32();
    bail.num_body_tweaks_performed = r.u32();
    bail.current_body_tweak = read_i32(r);
    return bail;
}

std::uint16_t list_length(std::size_t length) {
    return std::uint16_t(std::min(length, max_list));
}

} // namespace

MissionFrame FactsScope::shared(const MissionFrame& frame) const {
    using namespace facts_group;
    MissionFrame shared;
    shared.player = frame.player;
    shared.local = frame.local;
    shared.position = frame.tester_base;
    shared.tester_base = frame.tester_base;
    shared.tester_top = frame.tester_top;
    shared.tester_centre_of_mass = frame.tester_centre_of_mass;
    shared.tester_valid = frame.tester_valid;
    shared.is_teleport_finished = frame.is_teleport_finished;
    shared.physics_requested_teleport = frame.physics_requested_teleport;
    shared.teleporting = frame.teleporting;
    shared.is_regular_stance = frame.is_regular_stance;
    shared.just_wiped_out = frame.just_wiped_out;
    shared.hom_bail_in_progress = frame.hom_bail_in_progress;
    shared.hom_bail_completed = frame.hom_bail_completed;
    shared.current_air_initial_scorable = -1;
    shared.current_gesture = GESTURE_NONE;
    if (frame.local) {
        shared.is_pushing = frame.is_pushing;
        shared.is_physically_pushing = frame.is_physically_pushing;
        shared.is_new_auto_pump = frame.is_new_auto_pump;
    }
    if (has(DECK_SPEED)) shared.deck_speed = frame.deck_speed;
    if (has(SURFACE_SPEED)) shared.surface_speed = frame.surface_speed;
    if (has(WIPEOUT_ALMOST_OVER)) {
        shared.is_wipeout_teleport_pending = frame.is_wipeout_teleport_pending;
        shared.time_until_wipeout_teleport = frame.time_until_wipeout_teleport;
    }
    if (has(GRIND)) shared.finished_grind = frame.finished_grind;
    if (has(GRIND_STATE)) shared.is_in_state_grinding = frame.is_in_state_grinding;
    if (has(GRIND_DISTANCE)) shared.finished_grind_length = frame.finished_grind_length;
    if (has(GRINDING)) {
        shared.filtered_grinding = frame.filtered_grinding;
        shared.filtered_grind_pathed_guid = frame.filtered_grind_pathed_guid;
        shared.filtered_grind_local_guid = frame.filtered_grind_local_guid;
    }
    if (has(AIR) && frame.finished_air) {
        FinishedAir air = *frame.finished_air;
        if (!has(ACHIEVEMENTS)) air.big_trick_thresholds = {};
        if (!has(AIR_CONTEXTS)) {
            air.initial_context = {};
            air.end_context = {};
            air.accumulated_context = {};
        }
        shared.finished_air = air;
    }
    if (has(ACHIEVEMENTS)) {
        shared.big_trick_achieved = frame.big_trick_achieved;
        shared.finished_grind_object = frame.finished_grind_object;
        shared.finished_manual = frame.finished_manual;
        shared.finished_powerslide = frame.finished_powerslide;
    }
    if (has(AIR_STATE)) {
        shared.is_in_state_air = frame.is_in_state_air;
        shared.current_air_initial_scorable = frame.current_air_initial_scorable;
    }
    if (has(AIRBORNE)) shared.skateboard_airborne = frame.skateboard_airborne;
    if (has(TRICKS)) shared.tricks_ended = frame.tricks_ended;
    if (has(TRICK_ACTIVE)) shared.in_a_current_trick = frame.in_a_current_trick;
    if (has(ACTIVE_TRICKS)) {
        shared.active_trick_types = frame.active_trick_types;
        shared.active_tricks = frame.active_tricks;
    }
    if (has(SEQUENCE)) {
        shared.sequence_begun = frame.sequence_begun;
        shared.sequence_completed = frame.sequence_completed;
    }
    if (has(IN_SEQUENCE)) shared.in_sequence = frame.in_sequence;
    if (has(SEQUENCE_SCORE)) shared.finished_sequence_score = frame.finished_sequence_score;
    if (has(PATTERNS)) {
        shared.finished_pattern_matches = frame.finished_pattern_matches;
        shared.current_pattern_matches = frame.current_pattern_matches;
    }
    if (has(SEQUENCE_TYPES)) shared.trick_types_in_completed_sequence = frame.trick_types_in_completed_sequence;
    if (has(POINTS)) shared.banked_point_change = frame.banked_point_change;
    if (has(HOM_SCORE)) shared.hom_score = frame.hom_score;
    if (has(HOM_BAIL)) shared.hom_bail = frame.hom_bail;
    if (has(GESTURES)) shared.performed_gesture = frame.performed_gesture;
    if (has(GESTURE_STATE)) shared.current_gesture = frame.current_gesture;
    if (has(BOARD)) {
        shared.is_onboard_or_hippy_jumping = frame.is_onboard_or_hippy_jumping;
        shared.was_onboard_or_hippy_jumping = frame.was_onboard_or_hippy_jumping;
        shared.is_offboard_and_not_hippy_jumping = frame.is_offboard_and_not_hippy_jumping;
        shared.was_offboard_and_not_hippy_jumping = frame.was_offboard_and_not_hippy_jumping;
    }
    if (has(GRABBING)) shared.is_grabbing_object = frame.is_grabbing_object;
    if (has(PLAYER_STATE)) {
        shared.sequence_completed_successfully = frame.sequence_completed_successfully;
        shared.is_in_state_ground = frame.is_in_state_ground;
        shared.moving_wipeout_duration = frame.moving_wipeout_duration;
        shared.manual_length = frame.manual_length;
        shared.manual_time = frame.manual_time;
        shared.anim_trick_bits = frame.anim_trick_bits;
        shared.wiping_out = frame.wiping_out;
        shared.is_riding_fakie = frame.is_riding_fakie;
        shared.is_riding_switch = frame.is_riding_switch;
    }
    return shared;
}

MissionFrame standing_frame(const MissionFrame& frame) {
    MissionFrame standing = frame;
    standing.is_pushing = false;
    standing.is_physically_pushing = false;
    standing.is_new_auto_pump = false;
    standing.is_teleport_finished = false;
    standing.physics_requested_teleport = false;
    standing.teleporting = false;
    standing.just_wiped_out = false;
    standing.hom_bail_completed = false;
    standing.finished_grind.reset();
    standing.finished_air.reset();
    standing.finished_manual.reset();
    standing.finished_powerslide.reset();
    standing.tricks_ended.clear();
    standing.performed_gesture.reset();
    standing.sequence_begun = false;
    standing.sequence_completed.reset();
    standing.banked_point_change = 0;
    standing.was_onboard_or_hippy_jumping = frame.is_onboard_or_hippy_jumping;
    standing.was_offboard_and_not_hippy_jumping = frame.is_offboard_and_not_hippy_jumping;
    standing.vote.reset();
    return standing;
}

MissionFrame scoreless_frame(const MissionFrame& frame) {
    MissionFrame scoreless = frame;
    scoreless.finished_grind.reset();
    scoreless.finished_air.reset();
    scoreless.finished_manual.reset();
    scoreless.finished_powerslide.reset();
    scoreless.tricks_ended.clear();
    scoreless.performed_gesture.reset();
    scoreless.sequence_begun = false;
    if (scoreless.sequence_completed && scoreless.sequence_completed->successfully) scoreless.sequence_completed.reset();
    scoreless.banked_point_change = 0;
    return scoreless;
}

std::int64_t FactsCoder::History::predict(std::size_t index) const {
    const std::int64_t value = last[index];
    if (samples == 0) return 0;
    if (samples == 1) return value;
    return std::clamp<std::int64_t>(2 * value - std::int64_t(before[index]), 0, 0xffffffffll);
}

void FactsCoder::History::push(const std::array<std::uint32_t, smooth_values>& values) {
    before = last;
    last = values;
    samples = std::uint8_t(std::min(samples + 1, 2));
}

Bytes FactsCoder::encode(const MissionFrame& frame) {
    const auto floats = smooth(frame);
    std::array<std::uint32_t, smooth_values> values;
    for (std::size_t i = 0; i < smooth_values; ++i) values[i] = ordered(floats[i]);
    BitWriter bits;
    for (std::size_t i = 0; i < smooth_values; ++i)
        if (scope_.reads_smooth(i)) bits.signed_(std::int64_t(values[i]) - history_.predict(i));
    history_.push(values);
    // The frame's fixed layout, then its lists. Absent events write their last value.
    Writer w;
    w.u64(pack(flags(frame)));
    w.u32(pack_pairs(frame.big_trick_achieved));
    write_i32(w, frame.current_air_initial_scorable);
    write_i32(w, frame.current_gesture);
    w.u32(frame.finished_sequence_score);
    w.u32(frame.hom_score);
    w.u32(frame.anim_trick_bits);
    write_i32(w, frame.banked_point_change);
    w.f32(frame.finished_grind_length);
    w.raw(frame.trick_types_in_completed_sequence);
    write_i32(w, frame.finished_grind_object.kind);
    w.u32(frame.finished_grind_object.id);
    w.u64(frame.filtered_grind_pathed_guid);
    w.u64(frame.filtered_grind_local_guid);
    if (frame.finished_grind) sticky_.grind = *frame.finished_grind;
    w.f32(sticky_.grind.length);
    w.u64(sticky_.grind.pathed_guid);
    w.u64(sticky_.grind.local_guid);
    if (frame.finished_manual) sticky_.manual = *frame.finished_manual;
    w.f32(sticky_.manual);
    if (frame.finished_powerslide) sticky_.powerslide = *frame.finished_powerslide;
    w.f32(sticky_.powerslide);
    if (frame.performed_gesture) sticky_.gesture = *frame.performed_gesture;
    write_i32(w, sticky_.gesture);
    if (frame.sequence_completed) sticky_.sequence = *frame.sequence_completed;
    for (const std::uint32_t value : {sticky_.sequence.score, sticky_.sequence.start_visual_tick, sticky_.sequence.start_sim_tick, sticky_.sequence.replay_start_frame, sticky_.sequence.trick_count,
                                      sticky_.sequence.stored_trick_count})
        w.u32(value);
    write_hom(w, frame.hom_bail);
    if (frame.finished_air) sticky_.air = *frame.finished_air;
    write_air(w, sticky_.air);
    w.u16(list_length(frame.active_trick_types.size()));
    for (std::size_t i = 0; i < frame.active_trick_types.size() && i < max_list; ++i) write_i32(w, frame.active_trick_types[i]);
    w.u16(list_length(frame.active_tricks.size()));
    for (std::size_t i = 0; i < frame.active_tricks.size() && i < max_list; ++i) {
        w.boolean(frame.active_tricks[i].first);
        write_i32(w, frame.active_tricks[i].second);
    }
    w.u16(list_length(frame.tricks_ended.size()));
    for (std::size_t i = 0; i < frame.tricks_ended.size() && i < max_list; ++i) {
        const EndedTrick& trick = frame.tricks_ended[i];
        w.u8(std::uint8_t((trick.is_valid ? 1 : 0) | (trick.was_a_tap_trick ? 2 : 0) | (trick.started_switched ? 4 : 0)));
        w.u32(trick.trick_index);
        write_i32(w, trick.trick_type);
        w.f32(trick.score);
        w.u64(trick.trick_attrib_key);
    }
    Bytes layout = w.take();
    Writer out;
    out.raw(bits.finish());
    write_delta(out, previous_, layout);
    previous_ = std::move(layout);
    return out.take();
}

std::optional<MissionFrame> FactsCoder::decode(ByteSpan data, std::int32_t player) {
    try {
        BitReader bits(data);
        std::array<std::uint32_t, smooth_values> values;
        values.fill(ordered(0.f));
        for (std::size_t i = 0; i < smooth_values; ++i) {
            if (!scope_.reads_smooth(i)) continue;
            const std::int64_t decoded = history_.predict(i) + bits.signed_();
            if (decoded < 0 || decoded > 0xffffffffll) throw DecodeError("facts value out of range");
            values[i] = std::uint32_t(decoded);
        }
        Reader delta(data.subspan(bits.byte_len()));
        Bytes layout = read_delta(previous_, delta);
        Reader r(layout);
        MissionFrame f;
        const std::uint64_t word = r.u64();
        const auto flag = [word](int bit) { return ((word >> bit) & 1) != 0; };
        f.tester_valid = flag(0);
        f.physics_requested_teleport = flag(1);
        f.teleporting = flag(2);
        f.is_regular_stance = flag(3);
        f.just_wiped_out = flag(4);
        f.hom_bail_in_progress = flag(5);
        f.hom_bail_completed = flag(6);
        f.is_teleport_finished = flag(7);
        f.is_wipeout_teleport_pending = flag(8);
        f.is_in_state_grinding = flag(9);
        f.filtered_grinding = flag(10);
        f.is_in_state_air = flag(11);
        f.skateboard_airborne = flag(12);
        f.in_a_current_trick = flag(13);
        f.sequence_begun = flag(14);
        f.in_sequence = flag(15);
        f.is_onboard_or_hippy_jumping = flag(16);
        f.was_onboard_or_hippy_jumping = flag(17);
        f.is_offboard_and_not_hippy_jumping = flag(18);
        f.was_offboard_and_not_hippy_jumping = flag(19);
        f.is_grabbing_object = flag(20);
        f.finished_pattern_matches = {flag(21), flag(22), flag(23)};
        f.current_pattern_matches = {flag(24), flag(25), flag(26)};
        f.finished_grind_object.valid = flag(27);
        const bool has_grind = flag(28), has_air = flag(29), has_manual = flag(30), has_powerslide = flag(31), has_gesture = flag(32), has_sequence = flag(33), sequence_successfully = flag(34);
        f.sequence_completed_successfully = flag(35);
        f.is_in_state_ground = flag(36);
        f.wiping_out = flag(37);
        f.is_riding_fakie = flag(38);
        f.is_riding_switch = flag(39);
        const std::uint32_t big = r.u32();
        for (std::size_t i = 0; i < f.big_trick_achieved.size(); ++i)
            for (std::size_t k = 0; k < 2; ++k) f.big_trick_achieved[i][k] = ((big >> (2 * i + k)) & 1) != 0;
        f.current_air_initial_scorable = read_i32(r);
        f.current_gesture = read_i32(r);
        f.finished_sequence_score = r.u32();
        f.hom_score = r.u32();
        f.anim_trick_bits = r.u32();
        f.banked_point_change = read_i32(r);
        f.finished_grind_length = read_f32(r);
        const auto types = r.raw(f.trick_types_in_completed_sequence.size());
        std::copy(types.begin(), types.end(), f.trick_types_in_completed_sequence.begin());
        f.finished_grind_object.kind = read_i32(r);
        f.finished_grind_object.id = r.u32();
        f.filtered_grind_pathed_guid = r.u64();
        f.filtered_grind_local_guid = r.u64();
        FinishedGrind grind;
        grind.length = read_f32(r);
        grind.pathed_guid = r.u64();
        grind.local_guid = r.u64();
        if (has_grind) f.finished_grind = grind;
        const float manual = read_f32(r);
        if (has_manual) f.finished_manual = manual;
        const float powerslide = read_f32(r);
        if (has_powerslide) f.finished_powerslide = powerslide;
        const std::int32_t gesture = read_i32(r);
        if (has_gesture) f.performed_gesture = gesture;
        FinishedSequence sequence;
        sequence.score = r.u32();
        sequence.start_visual_tick = r.u32();
        sequence.start_sim_tick = r.u32();
        sequence.replay_start_frame = r.u32();
        sequence.trick_count = r.u32();
        sequence.stored_trick_count = r.u32();
        sequence.successfully = sequence_successfully;
        if (has_sequence) f.sequence_completed = sequence;
        f.hom_bail = read_hom(r);
        const FinishedAir air = read_air(r);
        if (has_air) f.finished_air = air;
        std::size_t count = std::min<std::size_t>(r.u16(), max_list);
        for (std::size_t i = 0; i < count; ++i) f.active_trick_types.push_back(read_i32(r));
        count = std::min<std::size_t>(r.u16(), max_list);
        for (std::size_t i = 0; i < count; ++i) {
            const bool valid = r.boolean();
            f.active_tricks.emplace_back(valid, read_i32(r));
        }
        count = std::min<std::size_t>(r.u16(), max_list);
        for (std::size_t i = 0; i < count; ++i) {
            EndedTrick trick;
            const std::uint8_t bits_byte = r.u8();
            trick.is_valid = (bits_byte & 1) != 0;
            trick.was_a_tap_trick = (bits_byte & 2) != 0;
            trick.started_switched = (bits_byte & 4) != 0;
            trick.trick_index = r.u32();
            trick.trick_type = read_i32(r);
            trick.score = read_f32(r);
            trick.trick_attrib_key = r.u64();
            f.tricks_ended.push_back(trick);
        }
        r.finish();
        std::array<float, smooth_values> floats;
        for (std::size_t i = 0; i < smooth_values; ++i) floats[i] = finite(unordered(values[i]));
        set_smooth(f, floats);
        f.position = f.tester_base;
        f.player = player;
        f.local = false;
        history_.push(values);
        previous_ = std::move(layout);
        return f;
    } catch (const DecodeError&) {
        return std::nullopt;
    }
}

} // namespace skate3::online
