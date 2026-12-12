// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== cloth / hair ==== TU3's ROPA particle cloth ("ropa": clothes), the system that moves a skater's loose clothes and long hair
// (research/CLOTH_HAIR.md has the addresses, the data layout and what is RECOVERED / INFERRED / HOST).
//
// TU3 (Skate 3 title update 3) gives each skater part whose material is a `*_ropa` effect (cac_cloth_ropa, cac_hair_ropa,
// defaulthair_ropa, cacstamp_cloth_ropa, defaultcharacter_ropa) a ROPA::Effect: Sk8::SkaterPresEntity::InitCloth 0x82781DE0 loads
// data/ropa2/0x<key>.r2b (big/miscload.big; the path is built at 0x82C2B930, the key is the part model's own id at +0x80 of its
// RW4 0x00EB000D section), one particle per distinct cloth vertex (the position element's w names it, ClothInit 0x827829B8).
// Every frame the skinning job (Sk8::Render::DoSkinMesh_vector 0x8280B828) writes each particle's driver: the skinned vertex
// position and the skinned authored normal, in world space. ROPA::Effect::Update 0x82817DC0 then integrates the particles
// (time-corrected Verlet under a 2 m/s^2 gravity, TCVIntegrate_Vectorized 0x828180F8), solves the particle distance constraints
// and the driver tethers once (SolveConstraints 0x828188E0) and WriteDestination 0x82818548 puts the particle positions back
// into the skinned vertex buffer. Everything here reads the retail files at run time (AGENTS.md): the r2b from miscload.big,
// the tuning from db.big.
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/skate_map.hpp"
#include "skate3/assets/skater_model.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace skate3::assets::ropa {

// ------------------------------------------------------------------ data (ROPA2FILE_0.5)
// ROPA::ConstraintOctet (96 bytes): eight lanes of {u16 a, u16 b} and two floats each. Distance set: a / b are the two particles,
// lo / hi the allowed distance range. Driver set: a = b = the particle (and its driver), lo / hi the tether range. A lane holding
// -1 is empty (TU3 FinishInitialization 0x82817298 points such lanes at a spare particle; here they are skipped).
struct Octet {
    std::array<std::int16_t, 8> a{-1, -1, -1, -1, -1, -1, -1, -1}, b{-1, -1, -1, -1, -1, -1, -1, -1};
    std::array<float, 8> lo{}, hi{};
};
// One r2b as ROPA::Effect::ParseLoadedFile 0x828189C0 keeps it (the plane / sphere volumes, plane / sphere constraints, forces and
// the driver records' contents are read and dropped by TU3's loaders, so they are not kept here either).
struct EffectData {
    std::uint64_t key{};
    std::array<std::uint32_t, 10> header{}; // LoadHeader 0x82818B68 (h0 particles, h1 plane volumes, h2 sphere volumes, h4 distance
                                            // records, h5 sphere / h6 plane constraints, h7 / h8 forces, h9 drivers)
    std::vector<std::array<float, 4>> rest; // LoadParticles 0x82818EF8: position, w = inverse mass (1 when the mass < 1e-5)
    std::vector<float> rest_prev_w;         // the previous position's w: -1 a fixed particle (record flag 1, or a zero driver range), else 1
    std::vector<Octet> distance;            // constraint set 0 (solver ident 1), packed as LoadDistanceConstraints 0x82819928 packs it
    std::vector<Octet> driver;              // constraint set 1 (ident 2): driver i tethers particle i (LoadDrivers 0x82819568)
    std::uint32_t pairs_past_allocation = 0;       // pairs TU3's packing put past the octets it initialised (see ropa.cpp Packer)
    std::uint32_t empty_lanes_past_allocation = 0; // empty lanes it carried off the end of its octets (TU3: undefined; no-op here)
    // ==== props ==== (HOST, a pack's "rope": a chain or a wire, attach_custom_cosmetic_cloth) every point of a thin tube is its own
    // particle, so TU3's driver rule (a particle never behind its driver's plane) let the side a swing leaves stay while the other
    // side moved, and the wire swelled into blobs (user 2026-12-12: "why do the chains go like bubbly ... same with the headphones,
    // its when i wiggle it"). A rope skips that rule and its points move by the smoothed offset of the points around them
    // (Effect::solve), so a cross-section moves as one. TU3's own effects never set it.
    bool rope = false;
    std::size_t particles() const { return rest.size(); }
};
// Throws std::runtime_error("ROPA: ...") for anything that is not a well formed ROPA2FILE_0.5.
EffectData parse_r2b(std::span<const std::uint8_t> r2b, std::uint64_t key = 0);
// "data/ropa2/0x<key>.r2b": lower-case hex without leading zeros, as 0x82C2B930 prints it (miscload.big stores '/').
std::string r2b_path(std::uint64_t key);

// ------------------------------------------------------------------ tuning (db.big Attrib animation "ropa")
// Sk8::PointGraphEval::Evaluate 0x82481E10 over an 8-point Sk8::PointNegGraphData8 (x[8] at +16, y[8] at +48 of the field).
struct Curve8 {
    std::array<float, 8> x{}, y{};
    float evaluate(float v) const;
};
// The fields 0x82817930 reads from the animation collection "ropa" (key 0xCBD8223581DBAD33; SkaterPresEntity's constructor
// 0x82780D30 instances it at +0x420). Layout offsets are the class layout's.
struct Tuning {
    Curve8 frequency;  // +16 (Hash_6A2709ED5063AB39) -> Effect +192
    Curve8 wave;       // +96 (Hash_0A3B2EE493FE9C21) -> Effect +224
    Curve8 amplitude;  // +176 (Hash_87DA9498F88CBDE0) -> Effect +208
    std::array<bool, 3> axis{true, true, true}; // Effect +240..242 <- layout bytes 322, 321, 320: the x / y / z sine terms on
    bool fixed_frequency = false;  // 323: Effect +192 = {[384], [380], [376]} instead of the curve
    bool fixed_wave = false;       // 324: Effect +224 = {[396], [392], [388]}
    bool fixed_amplitude = false;  // 325: Effect +208 = {[408], [404], [400]}
    std::array<float, 3> frequency_fixed{}, wave_fixed{}, amplitude_fixed{};
};
// Reads the record from the collections (throws when the class, the record or a field is missing).
Tuning load_tuning(const AttribDatabase&);

// ------------------------------------------------------------------ simulation
struct Particle { std::array<float, 4> pos{}, prev{}; };   // ROPA::Particle (32 bytes)
struct Driver { std::array<float, 4> pos{}, normal{}; };  // the skinning job's cloth vertex (32 bytes, world space)
// TU3's sine clock flt_830CFD68: ONE float shared by every effect and advanced by each TCVIntegrate call (wraps above 3.3 by 3.14).
struct Clock { float time = 0.f; };

class Effect {
public:
    explicit Effect(std::shared_ptr<const EffectData>);
    const EffectData& data() const { return *data_; }
    const std::vector<Particle>& particles() const { return particles_; }
    // 0x82782DE8, SkaterPresEntity+0x40C clear (a new cloth, a LOD / mode change, a time step of 0.1 s or more): every particle's
    // position and previous position take its driver's (w kept), and the next integration starts from the averaged step (+0x8C).
    void snap_to(std::span<const Driver> drivers);
    // ROPA::Effect::Update 0x82817DC0 + DoUpdate 0x82817F60: nothing for dt < 1e-5 (false); else the 30-frame average step,
    // one integration, one constraint pass. `speed` feeds the tuning curves (0x82817930: |SkaterPresEntity+0x370 - +0x380| / dt);
    // `stiffness_input` is SkaterPresEntity+0x3FC (PreClothUpdate 0x82782AE8: the driver blend 1 - x / 8 when x > 0).
    bool update(float dt, std::span<const Driver> drivers, float speed, float stiffness_input, const Tuning&, Clock&);

private:
    void integrate(float dt, Clock&);
    void solve(std::span<const Driver> drivers);
    void smooth_rope(std::span<const Driver> drivers);
    std::shared_ptr<const EffectData> data_;
    std::vector<Particle> particles_;
    // ==== props ==== a rope's smoothing (EffectData::rope): the rest positions binned in kRopeCell cubes; each particle's own cube
    // and the eight cube centres around it with their trilinear weights (-1: an empty cube)
    std::vector<std::uint32_t> rope_cell_;                 // per particle: its cube
    std::vector<std::array<std::int32_t, 8>> rope_corner_; // per particle: the cubes whose centres surround it
    std::vector<std::array<float, 8>> rope_weight_;
    std::uint32_t rope_cells_ = 0;
    bool rope_ = false; // EffectData::rope unless SKATE3_ROPA_NO_ROPE is set
    std::array<float, 30> dt_history_{};      // +0 (1/60 each at construction)
    std::uint32_t dt_index_ = 0;              // +120
    float previous_dt_ = 1.f / 60.f;          // +128
    bool reset_ = true;                       // +140
    // per-frame parameters (0x82817930 + Update)
    std::array<float, 4> gravity_{0.f, -9.81f, 0.f, 0.f}; // +256 (unk_8232F860; y = -[156] each update)
    std::array<float, 3> frequency_{}, amplitude_{}, wave_{}; // +192, +208, +224
    std::array<bool, 3> axis_{};                            // +240..242
    float compression_ = 0.057f;                            // +164
    float vertical_scale_ = 0.375f, normal_scale_ = 1.5f;   // +168, +172
    float stiffness_ = 1.f;                                 // +440 * +436
};

// ------------------------------------------------------------------ a skater's cloth
// The r2b store: miscload.big opened once (find_cas_game_file("big/miscload.big") unless a path is given), effects loaded by key and
// shared, the tuning read once from db.big. Thread-safe.
// ==== Custom Cosmetics cloth ==== (HOST, user 2026-11-29: "it also needs the wiggle physics the shirts have") an effect the host
// builds for a pack's own mesh (no r2b exists for it), under a key marked 0xCE5F: put() registers it; the cloth sidecar carries it.
constexpr std::uint64_t host_cloth_key_tag = 0xCE5Full << 48;
// ==== props ==== the cube a rope's offsets are averaged over (the earbud wire is ~2 mm thick, its rings ~1 cm apart; a chain link ~1 cm)
inline constexpr float kRopeCell = 0.005f;
constexpr bool is_host_cloth_key(std::uint64_t key) { return (key >> 48) == 0xCE5Fu; }
class Store {
public:
    static Store& process(); // the process-wide store (cas_sources.hpp game data folders)
    explicit Store(std::filesystem::path miscload_big = {}, std::filesystem::path db_big = {});
    ~Store();
    std::shared_ptr<const EffectData> effect(std::uint64_t key); // nullptr when the r2b is missing (a DLC part) or unreadable
    void put(std::shared_ptr<const EffectData>);                 // a host-built effect under its key (replaces one there)
    const Tuning* tuning();                                       // nullptr when db.big is missing
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// A skater's ROPA effects for its SkaterModel::cloth parts (TU3 InitCloth: at most four attempts in part order; a part whose
// r2b is missing takes no slot, one whose particles are not all mapped by its vertices takes a slot and gets no effect).
class SkaterCloth {
public:
    SkaterCloth(const SkaterModel&, Store&);
    bool empty() const { return effects_.empty(); }
    std::size_t effect_count() const { return effects_.size(); }
    std::uint64_t step_count() const { return steps_; } // cloth steps taken (resets included), for tests and traces
    // After skin_character_vertices: `skinned` are the model's vertices posed in world space by `joints` (bind-space -> world,
    // column-major). Writes the particle positions over the cloth vertices. dt: the time since the last call in seconds (a playing
    // skater: TU3 0x82782C48's sim frame count change / 60; a set's preview: the real frame time, as CACPresEntity passes it). The
    // effects step once per game tick (kClothStep, 1/60 s) with the time gathered, one step per tick passed; a drawn frame between
    // steps carries the particles with their drivers. reset: TU3 SkaterPresEntity+0x40C clear (also forced for the first call and for a
    // step of 0.1 s or more).
    void apply(const SkaterModel&, std::span<const std::array<float, 16>> joints, std::span<SkateVertex> skinned, float dt, bool reset);
private:
    struct Bound {
        std::size_t part{};                  // SkaterModel::cloth index
        std::vector<std::uint32_t> vertex;   // per particle: the model vertex that drives it (the last one naming it, ClothInit)
        Effect effect;
        std::vector<Driver> at_update;       // the drivers of the last step (what a reset snaps to, what drawn frames carry from)
    };
    std::vector<Bound> effects_;
    Store* store_{};
    Clock* clock_{};
    bool started_ = false;
    float pending_ = 0.f;  // presentation time not yet stepped
    std::uint64_t steps_ = 0;
};
// TU3's presentation frame, 1/30 s (0x3D088889; INFERRED rate, see SkaterCloth::apply).
// HOST (user 2026-12-07: "wiggle on clothing is frame rate dependent, tie it to tickrate"): one cloth step per game tick. It was one
// step per 1/30 s (TU3's 30 Hz presentation, INFERRED) with a late frame's whole time in one step, so the cloth's look changed
// with the frame rate (a 30 Hz step drawn at 300 fps moves rigidly with the body for nine frames, then jumps).
inline constexpr float kClothStep = 1.f / 60.f;
inline constexpr int kClothMaxSteps = 6; // ticks stepped in one call; more (0.1 s or over) is a reset, as before (0x827825B0)
Clock& process_clock(); // flt_830CFD68 for the viewer's skaters

// ------------------------------------------------------------------ the runtime cache beside a built skater bundle
// <bundle folder>/<bundle stem>.ropa ("S3ROPA02"): the bundle's SkaterModel::cloth, written by the run-time builders (Create-A-Skater,
// marquee) right after the .s3skater they cache, with the bundle's byte size and a hash of its vertices: private/ is shared with
// builds that rewrite the bundle without it, so a sidecar that does not match its bundle is ignored. The r2b data itself is always
// read from miscload.big. "S3ROPA04" (a skater wearing a pack mesh with "cloth"): the same, then the host-built effects its parts
// name (is_host_cloth_key), which load_cloth_sidecar puts into Store::process().
std::filesystem::path cloth_sidecar_path(const std::filesystem::path& bundle);
std::uint64_t vertex_fingerprint(const SkaterModel&); // FNV-1a 64 over the vertex array
// Writes the sidecar of `bundle` (already saved from `model`).
void save_cloth_sidecar(const SkaterModel& model, const std::filesystem::path& bundle);
// The cloth parts for `model` loaded from `bundle`: nullopt when there is no sidecar or it belongs to another build of the bundle.
std::optional<std::vector<SkaterModel::ClothPart>> load_cloth_sidecar(const std::filesystem::path& bundle, const SkaterModel& model);
// Cheap cache check (no bundle load): the sidecar exists and was written for the bundle's current byte size.
bool cloth_sidecar_current(const std::filesystem::path& bundle);

} // namespace skate3::assets::ropa
