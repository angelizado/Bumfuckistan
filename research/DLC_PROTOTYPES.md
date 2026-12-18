# Skate 3 DLC prototypes vs retail

Claude, 2026-12-18. Read-only work on three prototype STFS packs the user owns (`F:\downloads\Skate 3 (DLC ... prototype)`), compared
with the retail packs (`D:\New folder (9)\gamedata\DLC`, read only) and their extracted copies (`skate 3 files/prepared/dlc`). No game
data is in the repository. Evidence labels as in `research/DLC_CONTENT.md`: RECOVERED (read in the data), INFERRED (reasoned).

How: STFS read with `tools/dlc/catalog_dlc.py`'s `Stfs` (Python port of `assets/src/stfs_package.cpp`); BIG entries listed with the
reference `tools/owned_game/big.py` `BigArchive` and compared by path + SHA-256; strings with `tools/mission_data/export.py`
`read_localization`; achievements with `decode_xdbf`; textures with the reference `rx2_parser` (`catalog_dlc.decode_pngs`). Scratch
output was on G: and deleted afterwards.

## 1. The three packs (RECOVERED, STFS headers)

All three: `LIVE`, content type `00000002`, title `454108E6`, no publisher, signed with a development licence
(`000901d41d...`, the same licence prefix as the retail-folder Carnival Pack), unlike the retail packs (`ffffffffffffffff`).

| prototype | file / date | display name / description | inner files | build (`.ver`) | retail counterpart |
|---|---|---|---|---|---|
| Filmer Pack | `BBFFA85E...`, 57 344 B, 2009-10-10 | "Filmer Pack" / "Increase your replay storage on the server" | `filmer_00000000.big` (86 B) | none | `9E0AE017...` build 667523 |
| Skate.Create Upgrade Pack | `352E44D8...`, 15 085 568 B, 2010-05-09 | "Skate.Create Upgrade Pack" / same | `creator_00000000.big` (14.9 MB) | 677171 | `E33EB431...` build 695423 (96 MB) |
| "Danny Way's Greatest Hits" | `0BF945A1...`, 123 269 120 B, 2010-05-12 | "Danny Way's Greatest Hits" / same | `dway_park_00000000.big` (121.8 MB), `spa.bin` | 684796 | `E8CB22B7...` "Danny Way's Hawaiian Dream", build 690115 |

## 2. Danny Way's Greatest Hits (early Hawaiian Dream)

1002 BIG entries vs 1057 retail: 453 identical, 514 changed, 35 prototype-only, 90 retail-only. Most "changed" entries are same-size
rebuilds (asset ids / build stamps); the mission prop locators under `data/content/missions/[0x...]` only differ by the random number
in their names.

- **Playable Danny Way** (RECOVERED): prototype `data/unlocks/dwaypark.unlock` = `CHARACTERS,danny_way_vert` + `CLOTHING_UNLOCK,
  cac_dlc_unlock_dwmc_clothing_pack`; retail keeps only the clothing line. The `danny_way_vert` marquee model ships in both. INFERRED:
  the prototype adds Danny Way to the playable character list; retail only uses him as the challenge rival. Retail adds
  `dwayprk0_product00000000.unlock` = `DLC_PRODUCT,CCF0008`.
- **Cut board** (RECOVERED): CAS materials `DW_skateboard_evel_blk_material` (`0x2c7f381700470010`, `IsUsedInGame 1`, Plan B, unlock
  `cac_dlc_unlock_dwmc_clothing_pack`) and its worn twin `..._material_d` (`0x2c7f381700470011`), with diffuse textures
  `0x2c7f38180047001a` / `0x2c7f381800470016` (512x512 DXT5, black Danny Way / Plan B star deck). Missing from retail (3442 vs 3440
  materials). Retail keeps the white `evel_mega_wht` deck.
- **Names**: the park was "Danny's Mega Compound" (string `EBC9DC25`), and the challenge banners were "Mega Compound Films/Photos/OTS/OTL!";
  retail says "Danny Way's Hawaiian Dream". The asset prefixes `dwmc` (mega compound) and `dwgh` (greatest hits) come from these names.
  "No-Foot or Christ-Air the Hit" / "540 Christ-Air the Hit" became "... the Gap"; the tranny match's round 3 was "Jam the Fun Track",
  retail "Solo Run the Fun Track".
- **Added for retail**: the four teleport challenges `teleport_dwmc_01..04` ("Teleport to Fun Track / Upper Plaza / Tranny Plaza", their
  vaults, missions and locators), the DLC achievement progression (`dwmc_*_complete_achievement` stategraphs, `dlc_dwmc_all_complete`,
  `dlc_dwmc_demos`), the map filter / online freeskate listing (`map_filter.class/freeskate_locations_dwmegacompounddlc`,
  `map_listing.class/online_freeskate_dlc_dw_megacompound`), an audio emitter, "Complete the Danny Way Street/Tranny Demo/OTL/Photo/Film"
  strings, and the debug string `9123A3F5` "Beau is great!  No need to translate that!!" (retail only).
- **Achievements** (`spa.bin`, 59 in both): only two descriptions differ. 54 "Lei it on the Line": prototype "Complete both Danny Way
  Street Challenges", retail names "Touch and Go" and "Gazebo Film"; 56 "Argh! Flying Monkies!": prototype "Complete both Danny Way
  Tranny Challenges", retail names "Jungle Step" and "Danny's Mega Gaps".
- **Park art**: the world is still being built. `DIST_DW_MegaCompund_Textures.rx2` is 1.57 MB vs 2.22 MB retail, `DIST_DW_MegaCompund.rx2`
  109 KB vs 126 KB, and many `cPres_*` cells differ by tens to hundreds of KB. Five static textures are prototype-only (blue paint,
  dark red, a white cornice and its normal map, a dark strip); three are retail-only (two concrete textures at 1024, one normal map).
  OTS model `0x2c701707004201f8` is 588 KB in the prototype vs 178 KB retail, with the same RW4 section layout. Some locators moved
  (spawn and challenge starts, a Domination target 1.5 m up), and `vert_dwmc_01` gained two round-1 visual markers.
- Female Danny Way tees are named `shortsleeve_tshirt_medium_female_dw_*` in the prototype and `shortsleeve_tshirt_female_dw_*` in
  retail. Only the names changed.

## 3. Skate.Create Upgrade Pack, build 677171

313 BIG entries vs 1262 retail; no prototype-only paths. It is an early test pack with **only the Back Lot park**:

- `dlc_creator_summaryreport.txt` lists only `world.class/dist_backlotpark{,_empty,_full}`. There is no Downtown Night Park, no CAS items
  (hair, glasses, Biker/Prison sets, Miracle Whip and Fabio/Slappy marquee items), no park objects, no challenges, no audio, no
  `dlc_mapping`, no front-end, and none of the replay-editor features retail adds (green screen, tint/frames, saturation, shake).
- English text is just "Skate.Create Upgrade Pack" and **"Placeholder description."** (retail: 181 strings).
- **Back Lot was "spacepark"**: the freeskate locator is `freeskate_spacepark_locator` (retail `freeskate_backlotpark_locator`), and every
  locator sits about 137 m / 49 m away from the retail spot (e.g. -64.0, 0, 0 vs -201.0, 0, 49.1). INFERRED: the park was moved in the world.
- The park streams have no `cTex_*` texture cells (retail has 164) and 135 + 135 `cPres`/`cSim` cells vs 182 + 182 retail
  (14.8 MB vs 21.3 MB). INFERRED: untextured or early geometry.

## 4. Filmer Pack, October 2009

The 86-byte BIG is an older `BIGF` archive with one RefPack-compressed (`10 FB`) entry, `data\unlocks\filmpack.unlock` =
`REPLAY,filmpack`. That is the same text as retail, which stores it uncompressed. The reference `BigArchive` rejects this file ("index/name
blocks exceed file"); it was read by hand. Retail adds the strings for nine languages (with the dev string "test string") and
`filmerpk.ver`. The only other difference is the header description, "Increase your replay storage on the server" (retail: "Filmer Pack").

## 5. Side findings

- The retail `dway_park_00000000.big` read from the raw STFS with the Python `Stfs` reader is byte-identical to the extracted copy
  (`cmp`), so the past-byte-48418816 mismatch noted elsewhere does not come from the Python reader. It may still be in the C++ reader
  or in an old extraction.
- The retail DLC folder also holds `694A8C54...` "Test Pack" (59 MB, 2010-05-10, licence flags `...00000000`), which is not in
  `prepared/dlc`. It was not examined here.
