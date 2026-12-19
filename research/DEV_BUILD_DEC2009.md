# Skate 3 dev build "sk83_Code-Main" (Aug-Dec 2009) vs retail: survey

Claude, 2026-12-18. Read-only survey of a pre-release Skate 3 build the user owns, compared with the retail disc data
(`skate 3 files/prepared/game/data`). Nothing from it is in the repository. RECOVERED unless marked.

## What it is

- `sk83_na_m.xex` (2009-12-08), `sk83_na_f.xex` (12-06) and `sk83_na_zd.xex` (08-19): three build flavours, probably
  milestone, final and debug (INFERRED from the names and the `juice/Juice_{m,r,zd}.ini` files), plus dev configs
  `startup*.ini`, `debugfe.ini`, `confvar_menu.ini`, `assetfiltering.ini`.
- `data/`: 5.7 GB, 4100 files (retail: 99 files). The extra files are mostly loose world-stream folders.
- Archive format: the root `big/*.big` files are EB BIGs as in retail. `content/{marquee,missions,livingworld,parkassets,
  createacharacter}.big` are older **`BIGF`** archives with RefPack-compressed (`10 FB`) entries, and the repo's BigArchive does not
  read them. A scratch reader handled them for this survey: big-endian count and header size, then entries of offset, size and name.
- The main districts are earlier versions: University 606 MB vs 798 MB retail, DownTown 602 MB vs 843 MB, Industrial 390 MB vs 477 MB.
  Their proxies are about 40 % of retail size.

## Cut or changed content found

| what | where | notes |
|---|---|---|
| **Test and dev worlds** (loose streams under `content/world/stream/`) | `TEST_DMO`, `TEST_SpatialObjects`, `TEST_Rails`, `TEST_Empty`, `DMO_Transform_tests`, `Dist_Test_Dmo`, `TesT_NewGrinds`, `Test_Challenges`, `LW_TestPlane`, `LW_FN_Testbed`, **`DIST_TrickGuide`**, `DIST_PipeLineTest`, **`DLC_Rob_Fantasy_Plaza`** (105 files), `MAIN_DLC_LIGHTS` | none of these is in retail. Our loader reads world streams from `worldDIST_*.big` or DLC packs, not from loose folders, so these need a loader change before they can be ridden. |
| **Maloof Money Cup and Black Box Park as base-game worlds** | `worldDIST_MaloofMoneyCup.big` (22.7 MB vs 14.5 MB retail), `worldDIST_BlackBoxPark.big` (2.7 MB vs 5.3 MB) | the locators sit under `BAM/` (open world) where retail has them under `PARK/` |
| **Cut unlock movies** | `movies/Unlock_DannyMegaPark`, `Unlock_KingOfMountain`, `Unlock_PublicSkatePark`, `Unlock_Stadium`, `Unlock_TopOfDam` | INFERRED: unlockable locations that were cut or renamed. "DannyMegaPark" fits the "Danny's Mega Compound" name in the DLC prototype (`research/DLC_PROTOTYPES.md`). |
| Other movies | `Tutorial_Skate01..06`, `Tutorial_BasicReplay`, `Tutorial_CreateASpot`, `Tutorial_Map`, `HOM`, `Credits`, **`RedaCarRide`**, `Skate2_EA_Intro`, `Blackbox_bumper` | retail instead has `Coach_frank_intro`, `create_*_intro`, `film_ender_outro`, `skate_park`. Attract and intro are shorter cuts. |
| **Cut Create-A-Skater pieces** (models in cas_db, 47 not in retail) | caps worn **45° left / right / backward / flipped up / pulled down / with headphones** (fitted, New Era, trucker and stampable variants, both genders); **hood-up** zip and pullover hoodies, an open zip hoodie, an open button-up and a top-button-only shirt, a low-hem tee, `angles_tanktop_female`, **`watch_saint`** | retail has one wearing of each cap |
| Cut board | CAS materials `skateboard_gallant_franchise_material` (and `_d` worn) | a Ryan Gallant board |
| **Cut character "mike"** | `marquee.big` recipe `mike` (recipe dated Sun Dec 06 2009), a full model (arm, torso, pants, feet, hair, accessory, board) | not in retail |
| Cut car | `livingworld.big` vehicle `reda_car` | Reda's car (see the RedaCarRide movie) |
| Challenges | db.big: about 120 challenge names not in retail (e.g. `race_*`, `hom_*_sp`, `freeskate_activities_survival` / `_tricklist`, `film_anyw_*`, `photo_anyw_*`, `freeskate_university_east` / `_south`, `freeskate_industrial_north` / `_south`, test ones like `1up_test_01`, `domination_test_01`, `freeskate_testdmo`) | many are probably renumbered in retail. Not yet checked one by one. |
| Front end | fedata.big: 109 extra screens (`nis` 42, `tutorial_videos` 15, `bootflow` 12, `hud2`, `extras`, `movieplayer`, `nucleus`) | the NIS and tutorial-video screens are cut UI |

Retail-only for comparison: the Black Box OTL challenges (`otl_bbx_01*`), the online `*_ol` Own the Spots 10-14, stadium and team-HQ
teleports, French and German speech, `cac_edit_*.abin`.

## Not done yet

- The challenge list was not matched one by one against retail renames.
- The strings tables (fedata / fedynamic) were not diffed.
- The executables were not opened (debug menus, `confvar` values).
- No test world was loaded in game.
- No movie frames were extracted (VP6).
