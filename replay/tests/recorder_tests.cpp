// ==== replay ==== Recorder (replay/capture/include/skate3/replay/capture.hpp): the recording keeps its own clock across board resets.
// The deck viewer stamps each frame with the game's presentation time, (DeckLab ticks - 1 + alpha) / 60, and DeckLab::reset (a
// respawn, the wipeout teleport, Go To Marker) sets the ticks back to 0. DataSysMan records on through those, so the frames after
// a reset must come after the ones before it: first() / seconds() span the whole recording and sample() finds the right frame.
#include "skate3/replay/capture.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
} // namespace

int main() {
    using skate3::replay::Recorder;
    constexpr double step = 1.0 / 60.0;
    const skate3::render::TransformSnapshot snapshot{};
    const std::vector<skate3::render::Mat4> joints;
    const std::optional<skate3::render::FreeFlyCamera> camera;

    // Two runs: 2 s from the spawn, a reset (the respawn's first frame is a cut at game time (-1 + alpha) / 60), then 1 s more.
    // hips.x tells the runs apart: 100 + game time for the first, 200 + game time for the second.
    Recorder rec;
    for (int t = 0; t <= 120; ++t) rec.capture(t * step, t == 0, snapshot, joints, camera, {100.f + static_cast<float>(t * step), 0.f, 0.f});
    for (int t = 0; t <= 60; ++t) rec.capture((t - 0.5) * step, t == 0, snapshot, joints, camera, {200.f + static_cast<float>((t - 0.5) * step), 0.f, 0.f});
    check(rec.size() == 182, "every frame kept");
    check(rec.ordered(), "frames in time order after the reset");
    check(std::fabs(rec.first()) < 1e-9, "the recording starts at the first run's first frame");
    check(std::fabs(rec.seconds() - (2.0 + step + 60 * step)) < 1e-6, "seconds() spans both runs (3 s + one step)");
    const auto before = rec.sample(rec.first() + 1.0);
    check(std::fabs(before.hips.x - 101.f) < 1e-3f, "1 s in: the first run, 1 s after its spawn");
    const auto cut = rec.sample(rec.first() + 2.0 + 0.5 * step);
    check(std::fabs(cut.hips.x - (200.f - static_cast<float>(0.5 * step))) < 1e-4f, "between the runs: the reset frame unblended (a cut)");
    const auto after = rec.sample(rec.first() + 2.0 + step + 0.5);
    check(std::fabs(after.hips.x - (200.f + static_cast<float>(0.5 * step) + 0.5f - static_cast<float>(step))) < 1e-3f, "2.5 s in: the second run, 0.5 s after its reset");
    const auto end = rec.sample(rec.first() + rec.seconds());
    check(std::fabs(end.hips.x - (200.f + static_cast<float>(59.5 * step))) < 1e-4f, "the end: the second run's last frame");

    // A second reset keeps adding to the clock; clear() (ResetSystem) starts it again from the game's time.
    rec.capture(-0.5 * step, true, snapshot, joints, camera, {300.f, 0.f, 0.f});
    check(rec.ordered() && std::fabs(rec.seconds() - (2.0 + step + 60 * step + step)) < 1e-6, "a second reset continues the clock");
    rec.clear();
    rec.capture(5.0, true, snapshot, joints, camera, {400.f, 0.f, 0.f});
    rec.capture(5.0 + step, false, snapshot, joints, camera, {401.f, 0.f, 0.f});
    check(std::fabs(rec.first() - 5.0) < 1e-9 && std::fabs(rec.seconds() - step) < 1e-9, "clear() drops the offset");

    // HOST: a loaded recording (a demo's track) puts the game's own aside; restore() (leaving the editor) gives it back with its clock,
    // and the game records on after it; restore() without a load changes nothing.
    {
        Recorder own;
        for (int t = 0; t <= 200; ++t) own.capture(t * step, t == 0, snapshot, joints, camera, {static_cast<float>(t), 0.f, 0.f});
        own.capture(-0.5 * step, true, snapshot, joints, camera, {201.f, 0.f, 0.f}); // a reset: the clock now has an offset
        const double seconds = own.seconds();
        check(!own.restore() && own.size() == 202, "restore() without a load keeps the recording");
        std::vector<skate3::replay::Sample> demo(2);
        demo[0].time = 0.0; demo[1].time = step; demo[1].hips.x = 999.f;
        own.load(demo);
        check(own.holds_loaded() && own.size() == 2 && own.sample(own.first() + own.seconds()).hips.x == 999.f, "load() shows the demo's frames");
        own.load(demo); // a second demo over the first: the game's recording stays the one aside
        check(own.restore() && !own.holds_loaded() && own.size() == 202 && std::fabs(own.seconds() - seconds) < 1e-9, "restore() gives the game's recording back");
        own.capture(0.5 * step, false, snapshot, joints, camera, {202.f, 0.f, 0.f}); // the game goes on (its clock is past the reset)
        check(own.size() == 203 && own.ordered() && own.sample(own.first() + own.seconds()).hips.x == 202.f, "the game records on after the restore");
    }

    // Frames closer than one step apart are still dropped (one frame per sim tick), a non-cut backwards frame too.
    Recorder dense;
    dense.capture(0.0, true, snapshot, joints, camera, {});
    dense.capture(0.5 * step, false, snapshot, joints, camera, {});
    dense.capture(step, false, snapshot, joints, camera, {});
    dense.capture(0.2 * step, false, snapshot, joints, camera, {});
    check(dense.size() == 2 && dense.ordered(), "sub-step and non-cut backwards frames dropped");

    // tick_at (the weather's clock in a replay): the stamped history tick, blended as sample() blends; a cut is not blended.
    {
        Recorder ticks;
        for (std::uint64_t k = 10; k <= 12; ++k) { ticks.stamp(k); ticks.capture(static_cast<double>(k) * step, false, snapshot, joints, camera, {}); }
        ticks.stamp(40);
        ticks.capture(13 * step, true, snapshot, joints, camera, {});
        check(std::fabs(ticks.tick_at(10.25 * step) - 10.25) < 1e-9, "tick_at between two frames: their ticks blended");
        check(std::fabs(ticks.tick_at(12.5 * step) - 40.0) < 1e-9, "tick_at before a cut: the cut's tick");
        check(ticks.tick_at(0.0) == 10.0 && ticks.tick_at(1.0) == 40.0, "tick_at past the ends: the end frames' ticks");
    }

    // The 5400-frame ring keeps the newest frames across a reset.
    Recorder ring;
    for (int t = 0; t < 5000; ++t) ring.capture(t * step, t == 0, snapshot, joints, camera, {});
    for (int t = 0; t < 1000; ++t) ring.capture((t - 0.5) * step, t == 0, snapshot, joints, camera, {});
    check(ring.size() == Recorder::kFrames && ring.ordered(), "the ring stays in order when it wraps after a reset");
    check(std::fabs(ring.seconds() - (Recorder::kFrames - 1) * step) < 1e-6, "the ring spans 5400 frames");

    // The living world's record rides with each kept frame (DoSimSubmit 827BF090) and comes back as the two frames around the
    // playhead with the blend between them (UpdateLivingWorldPresentationEntities 827BADD8 (prev, current, percent)).
    {
        struct Tick final : skate3::replay::Extra { int tick = 0; bool restart = false; };
        using skate3::replay::ExtraPtr;
        Recorder lw;
        int built = 0, restarts = 0;
        const auto record = [&](int tick) {
            return std::function<ExtraPtr(bool)>([&built, &restarts, tick](bool restart) {
                ++built; restarts += restart ? 1 : 0;
                auto t = std::make_shared<Tick>(); t->tick = tick; t->restart = restart; return ExtraPtr(std::move(t)); });
        };
        const auto tick_of = [](const ExtraPtr& p) { const auto* t = dynamic_cast<const Tick*>(p.get()); return t ? t->tick : -1; };
        for (int t = 0; t <= 10; ++t) {
            lw.capture(t * step, t == 0, snapshot, joints, camera, {}, record(t));
            lw.capture((t + 0.5) * step, false, snapshot, joints, camera, {}, record(1000 + t)); // a second rendered frame in the tick: dropped
        }
        check(lw.size() == 11 && built == 11, "the record is built only for the kept frames");
        check(restarts == 1, "the first frame of the recording is a restart");
        const auto mid = lw.sample(lw.first() + 4.25 * step);
        check(tick_of(mid.extra_prev) == 4 && tick_of(mid.extra) == 5 && std::fabs(mid.extra_percent - 0.25f) < 1e-4f, "the two ticks around the playhead, 25% of the way");
        const auto start = lw.sample(lw.first());
        check(tick_of(start.extra) == 0 && !start.extra_prev && start.extra_percent == 1.f, "the start: the first tick alone");
        const auto last = lw.sample(lw.first() + lw.seconds() + 1.0);
        check(tick_of(last.extra) == 10 && last.extra_percent == 1.f, "past the end: the last tick alone");
        // A reset is a cut: the new frame alone, never blended from the run before it.
        lw.capture(-0.5 * step, true, snapshot, joints, camera, {}, record(20));
        lw.capture(0.5 * step, false, snapshot, joints, camera, {}, record(21));
        const auto across = lw.sample(lw.first() + 10.5 * step);
        check(tick_of(across.extra) == 20 && across.extra_percent == 1.f, "across a reset: the cut frame unblended");
        const auto after_cut = lw.sample(lw.first() + 11.5 * step);
        check(tick_of(after_cut.extra_prev) == 20 && tick_of(after_cut.extra) == 21 && std::fabs(after_cut.extra_percent - 0.5f) < 1e-4f, "after the cut: blended again");
        // clear() (ResetSystem): the next kept frame restarts the record; a capture without a record keeps none.
        lw.clear();
        lw.capture(0.0, true, snapshot, joints, camera, {}, record(30));
        lw.capture(step, false, snapshot, joints, camera, {});
        check(restarts == 2 && tick_of(lw.sample(lw.first()).extra) == 30 && !lw.sample(lw.first() + step).extra, "clear() restarts the record");
    }

    // The editor's 100-marker limit (0x82613500) counts TU3's keys: a deleted clip's keys go with it (ICELITETake::Delete
    // 0x82C89528), so 60 hard cuts placed and deleted again leave the channel's two keys, not 122.
    {
        skate3::replay::Channel<skate3::replay::CameraKey, skate3::replay::CameraSelectors> c;
        bool inserted = true;
        for (int n = 0; n < 60; ++n) { inserted = inserted && c.insert(0.5, true, 1e-4); c.remove_boundary(0); }
        check(inserted && c.count() == 1 && c.live_keys() == 2, "placed and deleted clips leave two live keys");
        check(c.keys.size() > 100, "(the deleted keys stay in the port's key list)");
        c.insert(0.25, false, 1e-4);
        c.insert(0.75, true, 1e-4);
        check(c.count() == 3 && c.live_keys() == 5, "a soft cut adds one key, a hard cut two (ChangeSize +1 / +2)");
    }

    // ==== living world in replays ==== a joint pose packed into a ActorPose and back stays within 0.1 mm at 2 m from its
    // origin; a sheared one is refused (kept raw); two samples' actors blend like the skater's joints.
    {
        using namespace skate3::replay;
        const float a = 0.7f, c = std::cos(a), s = std::sin(a);
        const skate3::render::Mat4 m{c, 0.f, -s, 0.f, 0.f, 1.f, 0.f, 0.f, s, 0.f, c, 0.f, 12.5f, -3.25f, 400.f, 1.f};
        const std::array<float, 3> origin{12.f, -3.f, 399.f};
        const auto packed = math::pack_joint(m, origin);
        check(packed.has_value(), "a rotation + translation packs");
        if (packed) {
            const auto back = math::unpack_joint(*packed, origin);
            float worst = 0.f;
            for (int k = 0; k < 16; ++k) worst = std::max(worst, std::fabs(back[static_cast<std::size_t>(k)] - m[static_cast<std::size_t>(k)]) * (k < 12 ? 2.f : 1.f));
            check(worst < 1e-3f, "packed joint round trip within 1 mm at 2 m");
        }
        skate3::render::Mat4 foot = m; // a foot's ~1 % non-uniform scale is kept
        for (int k = 0; k < 3; ++k) foot[static_cast<std::size_t>(k)] *= 1.0107f;
        if (const auto pf = math::pack_joint(foot, origin)) {
            const auto back = math::unpack_joint(*pf, origin);
            float worst = 0.f;
            for (int k = 0; k < 12; ++k) worst = std::max(worst, std::fabs(back[static_cast<std::size_t>(k)] - foot[static_cast<std::size_t>(k)]));
            check(worst < 5e-4f, "a non-uniformly scaled joint round trips");
        } else check(false, "a non-uniformly scaled joint packs");
        skate3::render::Mat4 shear = m;
        shear[4] += 0.2f;
        check(!math::pack_joint(shear, origin).has_value(), "a sheared pose is not packed");
        check(!math::pack_joint(m, {100.f, 0.f, 0.f}).has_value(), "a pose past 32 m from the origin is not packed");
        const auto far = math::pack_actor(1, {m, shear});
        check(far.joints.empty() && far.raw.size() == 2, "an actor with an unpackable pose keeps its matrices");
        ActorPose p0, p1;
        p0.instance = p1.instance = 3;
        skate3::render::Mat4 m1 = m;
        m1[12] += 1.f;
        p0 = math::pack_actor(3, {m});
        p1 = math::pack_actor(3, {m1});
        ActorPose other;
        other.instance = 7;
        other = math::pack_actor(7, {m});
        Recorder r;
        int made = 0;
        r.capture_with(0.0, true, snapshot, joints, camera, {}, [&] { ++made; Actors x; x.recorded = true; x.shown = {p0}; return x; });
        r.capture_with(0.5 * step, false, snapshot, joints, camera, {}, [&] { ++made; return Actors{}; }); // dropped: not asked
        r.capture_with(step, false, snapshot, joints, camera, {}, [&] { ++made; Actors x; x.recorded = true; x.shown = {p1, other}; return x; });
        check(made == 2, "actors are made only for the frames kept");
        const auto mid = r.sample(0.5 * step);
        check(mid.actors.recorded && mid.actors.shown.size() == 2, "the newer sample's actors");
        if (mid.actors.shown.size() == 2) {
            const auto blended = math::unpack_actor(mid.actors.shown[0]);
            check(blended.size() == 1 && std::fabs(blended[0][12] - (m[12] + 0.5f)) < 1e-3f, "an actor in both samples is blended halfway");
            const auto fresh = math::unpack_actor(mid.actors.shown[1]);
            check(fresh.size() == 1 && std::fabs(fresh[0][12] - m[12]) < 1e-3f, "an actor new in the newer sample is taken as it is");
        }
    }

    if (failures) { std::printf("replay_recorder_tests: %d failure(s)\n", failures); return EXIT_FAILURE; }
    std::printf("replay_recorder_tests: all passed\n");
    return EXIT_SUCCESS;
}
