# Trick packs and the Impossibles mod

User, 2026-12-15: "can u find my impossible animations i ripped", "port the trick into the game", "all of the imposibles / i want it to
be a s3ce mod / sce". The impossibles come from the user's own rip of skate. (2024, Frostbite, "dingo") at
`C:\Users\frdri\Documents\Skate4AnimExtract\work` (read only). The rip and the built pack are another game's data: never committed.
Only the tools (`tools/trick_mod`) and the game / launcher code are in the repository.

## What the player gets

`Impossibles.sce`, a `tricks` mod (docs/MODDING.md "Trick packs"). With it enabled in the launcher and Game Settings > Mods > Trick
Packs on (the default): hold the pack's modifier and flick a circle with the right stick from the pop.

| Trick | Flick (PAT coords, +y = stick pulled down) | Selected as | Rides | Twin tag |
| --- | --- | --- | --- | --- |
| Impossible | down, round the right, over the top | Kickflip | Kickflip | IMPO |
| Front Foot Impossible | down, round the left, over the top | Heelflip | Kickflip | IMPF |
| Nollie Impossible | up, round the right, under | N_Kickflip | N_Kickflip | IMPN |
| Nollie Back Foot Impossible | up, round the left, under | N_Heelflip | N_Kickflip | IMPB |

"Selected as" means the pack flick is published to the ActionGraph as that stock flick, so the game's own mapping picks the trick:
mirroring (goofy: the impossible circle gives the front foot impossible, as Skate 2's rows had it), the nose / tail groups (a nollie circle
from the tail is an ollie), the rotated groups (skater90 / skaterN90: the game turns the pack's pattern as the stock files turn theirs),
hold for doubles and triples (KickflipHold), the dark catch and the underflip flicks. Scoring is the kickflip's (Skate 3 has no
impossible; PROVISIONAL), and the HUD shows the kickflip names with "Kickflip" replaced by the pack's word ("Double Impossible",
"Nollie Back Foot Impossible Underflip"); English names only.

Not covered: late impossibles (T_LATE_KICKFLIP stays the kickflip: the rip's lateflip_start clips are not converted), impossibles out
of a grind (the rip's `_fromgrind` gestures), the rip's `mid` height (Skate 3 blends low and high), the rip's gesture pictures
(img_flickit_*), online play (the pack is off in an online game: other players run their own graphs and would see a kickflip).

## Why a modifier

Every circle sweep is taken by a stock pattern before it ends: the impossible's circle (down, right, up) completes PopShuvit at its
third point, the front foot's FSPopShuvit, the nollies' N_PopShuvit / N_FSPopShuvit (checked with the recogniser: the stock
GestureRecognizer publishes the first pattern that completes). The task forbids taking a retail trick's input, so the pack's patterns
are matched only while its modifier is held, and while it is held the three stock flick files publish nothing (their recognisers still
run, so their state is as TU3's when the modifier is let go). Modifier up, or no pack, or the mod off: every flick is exactly TU3's
(ctest `anim_input_unit` ("trick packs")).

## How the game plays it (code)

- `AnimationBanks::set_extra_banks` (animation/data): the pack's bank loads after OnBoard / OffBoard (same hierarchy, clip names
  "<TAG>_<stock clip>"); main.cpp sets it at launch only while the Trick Packs mod is on (`trick_packs_on`).
- `GestureInput::set_pack` / `set_pack_modifier` / `take_pack_flick` (animation/input): the pack's recognisers (one per stock flick
  file) and the publish-as names. A pack flick that is published sets `ActionHost::host_pack_pending` (15 ticks, graph_skater).
- `ActionHost::begin` (animation/host): a CreateTrickIntentFromGesture whose selection is one of the pack's flicks while a pack flick is
  pending begins the pack trick's route (the override name) and puts its tag in `host_clip_tag`, shared with the MotionHost. Any other
  gesture trick clears it; a landing clears it too (graph_skater), so a later late flip or grind flip out is the game's own.
- `MotionHost::host_clip_tag` + `use_twin_clips` (stock_animation.cpp): every tree the skater's MotionHost builds while the tag is set
  plays each clip's twin where the bank has one. The twin keeps the stock clip's frame count, root motion, events and hand-pose
  streams, so the motion graph, physics and scoring run exactly as for the kickflip.
- `trick_pack.hpp` (tools/deck_viewer): reads every `tricks` folder (--tricks-dir; the playtest layout passes gamedata\tricks; a
  checkout reads `tricks` beside the exe and local\tricks), builds the rotated patterns, the HUD words (ScoreFeed::relabel).
- `TrickPacks` (modding/src/builtin_mods.cpp): Game Settings > Mods > Trick Packs (`trick_packs` in config.ini), on by default; its
  page lists the packs and the modifier.
- Launcher: `backend/tricks.py` (validation: tricks.json format 1, a pad-button modifier, the bank present and a type-1 bank; sync into
  gamedata\tricks, taken out when disabled), `tests/test_tricks.py`.

## The converter (tools/trick_mod)

`build_impossibles.py` writes `Impossibles.abin`; `make_pack.py` packs it with tricks.json through the launcher's sce_tool.

    python tools/trick_mod/build_impossibles.py --rip-dir C:/Users/frdri/Documents/Skate4AnimExtract/work \
        --onboard "<root>/local/cache/retail/stock/private/stock/data/anim/OnBoard.abin" \
        --dump-tool build/game/tools/deck_viewer/Release/skate3_clip_bank_list.exe --out Impossibles.abin
    python tools/trick_mod/make_pack.py --bank Impossibles.abin --modifier LB --out F:/downloads/Impossibles.sce

### Slots

Each impossible fills the kickflip family's clips of its route (regular or `N_`), low and high: the pop (`KICKFLIP_IN_*_G`, 13 frames:
the stock ends with the board ~30 deg nose up), the first half (`_A`), the continuing half (`T_*_KICK_CYC1`, 180 -> 360), full turns
(`CYC2/3`), the catches (`4FLIPS_0_OUT1` 180 -> catch, `OUT2/3` and `KICK_OUT4` a full turn + catch), the dark catches (`DCATCH`
1-4) and the underflip outs (`UFLIP` 1-4): 17 slots x 2 heights x 4 tricks = 136 clips, 2.8 MB. `T_DARKTOLIGHT_*` stays stock: the
rip's dark impossible ends with the board rolled 180 about its long axis, as the kickflip's dark catch does.

Rip sources per slot: the plain clip (`<trick>_<low|high>`) for the pop, first half and single catch; the high `held_loop` (one wrap
every ~24 frames) for the CYCs and the first half of OUT2-4, `held_exit` for their catch; `_dark` and `_uflip` for theirs (the high
held clips serve the low slots too). Markers are found from the board in the board frame: the nose angle from forward (0..180; the
wrap's half is its peak: the grip stays towards the foot, so the board is never simply upside down) and its cumulative turn. Within a
slot the stock frames map onto the rip by the board's progress through the turn (70 %) and time (30 %, so a held board does not freeze
the skater).

### Retarget

- Frame: the dingo board frame (AITrajectory's rotation x 90 deg about y, origin at the board root) is Skate 3's trajectory frame
  (the board root sits at the trajectory origin and only turns; checked: both rigs put the left foot on the tail at z -0.32..-0.38).
- Bones: Skate 3's 25 body / board bones have dingo joints of the same name (upper case). World rotation = dingo world rotation x a
  per-bone offset taken from a matched riding pose (dingo frame 0 of the trick's low clip vs the family's `KICKFLIP_IN_LOW_G` frame 0),
  so frame 0 is the stock pose exactly (checked: every bone within 0.02 of the stock values). HIPS: the dingo hips position + the
  same pose's offset. Non-root translations stay the bind pose's (stock clips carry 0).
- Copied from the stock clip, frame by frame: TRAJECTORY (root motion) and the six truck / wheel bones.
- SKATEBOARD_PROCEDURAL (the reparented toes and hands, bones 32-35): the FK toe / hand in the board's frame, as every stock clip
  carries them (checked to 1-2 cm on five stock clips).
- Values are written bind-relative (the bank's convention: local = RIG_TPOSE (+) motion), rotations normalised.
- Feet stay within ~5-10 cm of the rip's on the board through the wrap (bone lengths differ); no IK pass.

### Bank writing

`abin_write.py`: a type-1 wrapper, the stock hierarchy record copied, then one RAW-codec ("RD") clip record per twin: the stock
clip's header words (loop, fps, frame count, speed, flags), eight RAW parts (every channel's rotation + translation as f32), and the
stock record's tail (hand-pose stream table and streams, then the attribute records) copied with their payload-relative offsets moved
by a multiple of 16. The port's reader takes it (`skate3_clip_bank_list --decode / --dump`).

## Eclipse clip format (the rip)

`eclipse.py`: EBX partitions (RIFF EBX/EBXS: EBXD, EFIX, EBXX, RFL2; chunks padded to even) and DofCodecAnim RES:

- Header u32 LE: [0] rotations, [1] their table (12 B: n, times, values), [3] translations, [4] table (48 B: n, a, b, 0, A.xyz, 0,
  B.xyz, 0), [6] scalars, [7] table (20 B: n, a, b, lo, hi), [15] data base; offsets from the base. Key times u8 when (b-a) == n, else
  u16 BE; keys interpolate linearly (nlerp).
- Rotation key: 6 B, 3 x u16 BE, value ((u >> 1) / 32767 x 2 - 1) / sqrt 2, smallest three, dropped index = (lane0 & 1) << 1 |
  (lane1 & 1). A constant rotation (n == 1) is inline 64 bits (b << 32 | a): 3 x 21-bit two's complement, x = f2, y = f1, z = f0,
  scale (1/sqrt 2) / 2^21, w positive.
- Translation key: 3 x u16 BE, A + u / 65535 x B. Scalar key: u8, lo + u / 255 x (hi - lo).
- Channels: toolchanneltodofassetdata ids -> the rig's DofIds (its DofSets concatenated) -> DofSet LayoutData names ("Hips.q").
  Rest pose: the rig's DefaultPose arrays. y up, metres; the skater clip carries the board (Skateboard_Root, parent AITrajectory).

## Checks

- ctest `anim_input_unit` ("trick packs"): the circle is the stock PopShuvit without the modifier or without a pack, the pack's flick
  (published as Kickflip) with it.
- launcher `tests/test_tricks.py`: install, warnings, refusals, the sync in and out of gamedata\tricks.
- Hidden runs: see HANDOFF.md (the latest entry) for what was run and what was seen.
