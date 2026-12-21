# Create-A-Skater (Edit Skaters > Edit Skater), TU3 FrontEndState_CaC

Date: 2026-10-31. Goal (user): implement all of Edit Skater 1:1. Labels: **V** verified in TU3 code / data, **I** inferred,
**HOST** a port stand-in. Image: `private/menu/tu3-mapped.bin` (base 0x82000000). Decompiles: a copy of the partial-symbol DB
(`research/private/tu3/symbols/sk83_tu3-cas.i64`, scripts `cas_dump.py` / `cas_dump2.py`, output `cas*/`); the supplied
struct/enum types are from another build and misname fields, so `this` is retyped to `char *` (`cas_dump2.py`) and offsets are
mapped by hand (below). Working notes / generated tables: `research/private/cas/` (ctor stores, option table, decompile
extracts). Data export: `tools/cas/cas_export.py` -> `private/menu/cas/`.

## Front-end state (V)

- `Sk8::FE::FrontEndState_CaC`: vtable 0x82303940 (OnEnter 0x825FB0F8, OnUpdate 0x825FBAE8, OnLeave 0x825FB1D0, ReceiveInput
  0x825FC7E8, OnMenuSelect 0x825FE3C0, OnMenuHilight 0x825FEDB8), ctor 0x825F4B98 (builds the option table), SetScreenState
  0x82600AF8, PushScreenState 0x82600780, PopToScreenState 0x82600820, PopScreenState 0x826008C0, back 0x825FC768 (stack of
  one -> Finish 0x82603290, else pop), CAC_OnThumbnailSelect 0x825FD9F0.
- Natives: GameCmdTranslator::Initialize 0x825A3070 registers the `CAC_*` set (handler names there are shifted by one; the
  addresses that answer each name are in research/private/cas). GetNumItems 0x825A7308, GetTitleText 0x825A7190 (menu 10 ->
  the option's title, menu 30 on a deck -> ID_CUSTOM_EDITDECK, else the menu record's title), GetFilterText "#",
  GetInfoPanelType 0x825A74F0 (banner state 1 "petes", 2 "blurb", Merchandise: thumbnails -> part status / remove "blurb",
  else "noblurb"), IsPartNew 0x825A7600 (NewFilter), GetBannerType 0x825A7988 (0 slappys, 1 petes, else none),
  ButtonHelpTextA 0x825A7A08 (record c: 0 "#", 1 ID_COMMON_SELECT except the main menu's truck / wheel rows, 2
  ID_COMMON_ACCEPT), ButtonHelpTextB 0x825A7B28 (record d: 0 "#", 1 ID_CAC_EXIT, 2 ID_COMMON_BACK, 3
  ID_CAC_CHANGE_GRAPHIC), GetReceiptBalance "", GetColours 0x825A77D8 (3 floats per colour, the cac_colour swatch).
- Option table (this+64, 48 bytes each: title, description, sub-menu, filter object, item type, morph key, camera key, body
  key): 115 options; menu records 0x8302FA10 + 48 m (name, title, movie layout = SetState value, banner, A-text c, B-type d,
  current index +24, window +28, options vector +32), 37 menus, static option lists at 0x83026778 (12 ints per menu, -1
  terminated). Both tables are compiled into `assets/src/create_skater.cpp` (generated from the image).
- Menus: 0 Shops, 1 Merchandise, 2 Accessories (Glasses, Wrist, Necklaces, Rings), 3 Skateboards (Decks, Trucks, Wheels),
  4/5 upper / lower tattoo regions, 6 tattoo categories (dynamic 21+i), 7/8 tattoo adjust, 9 Piercings (not reachable in
  retail), 10 part thumbnails, 11 tattoo thumbnails, 12 graphic categories, 13/14 brand / team graphics, 15 Edit Skater
  (Body Mods, Merchandise, Edit Style, Trucks, Wheels), 16 Edit Style (4 gestures, Stance, Style, Posture), 17 Body Mods
  (Gender, Skin, Hair, Body Shape, Facial Presets, Face Modification, Facial Hair (male only), Upper / Lower Body Tattoo),
  18 Skin, 19 Body Shape, 20 Hair, 21 Facial Hair, 22 Face Modification (Eyes, Brow, Nose, Jaw, Mouth, Chin), 23..28 their
  sliders, 29 Facial Presets, 30 Edit Clothing (Color / Style / graphic rows, dynamic), 31 Filters, 32 Brand filters,
  33 shirt graphic location, 34..36 shirt / board / hat graphic adjust. Movie layouts: 0 list, 1 thumbs, 2 style, 3 morph,
  4 scale, 5 tattoo, 6 thumbscustom; movie SetState 50 UpdateItemValue, 52 UpdateWallet, 53 UpdateThumbnailIcon.
- Value rows (ReceiveInput, left / right): trucks / wheels +-0.1 clamped 0..1 (labels < 0.35 loose / soft, <= 0.75 medium,
  else tight / hard; integer value round(v*10)); gestures cycle the unlocked list (37 gestures, table this+6192: name key +
  animation key); posture / style 0..3 wrap; stance toggles; hair / facial hair / brow style cycle the filtered part list
  (bald = remove for males); presets cycle cac_presets of the gender; wear style cycles alternates; colour rows step the zone's
  colours clamped (not wrapped). Morph rows (OnUpdate): held stick X / D-pad past cac_fe_morph_settings threshold 0.1 move the
  normalized value by 0.01 per 60 Hz tick, clamp 0..1, ApplyMorph; Body Shape Size drives fat above 0.5 and thin below
  (0x825FB5B8). LT / RT turn the skater (sub_82536818). Part thumbnails preview the highlighted part on the 32nd tick
  (the dT 16 sum passes 500). Timing: "Input timing" below.
- Labels: HALifyString = upper case, spaces to underscores: ID_CAC_HAIRSTYLE_<HairStyle>, ID_CAC_FACIAL_HAIR_<style>,
  ID_CAC_EYEBROW_<style>, ID_CAC_SKINTONE_<SkinNormal>, ID_CAC_WEAR_STYLE_OPTION_<n>; gender row ID_CAC_CHOOSE_GENDER_MALE /
  FEMALE.

## Part database (V)

- TU3 CACPart (CACPart::SetUp 0x82DDE1B8, raw record from 0): u64 model +0, u64 material +8, u32 cost +16, five float4
  (StampBorderConstraint, StampUVConstraintQ1..Q4) +20..+99, u8 ComponentType +100 then nine u8 flags (case-insensitive
  alphabetical: IsColourizable, IsDefault, IsDefaultWearStyle, IsLayeredType, IsLogoable, IsNecklaceRemoved, IsSkinned,
  IsTattooViewingChoice, IsUsedInGame; 0xFF missing), 44 u16 string ids (alphabetical, AlternateMaterialName ..
  WearStyle; 0xFFFF missing). CACPart pointer offsets: +32 slot, +36..+68 flags, +72 + 4 k string field k. Checked against
  GetThumbnailPath (Gender +124, MaterialVariantName +176, ModelName +180), the hair lookup (HairStyle +140) and skin tone
  (SkinNormal +208).
- Source (corrected 2026-11-11, research/CAS_PART_TABLE.md): TU3 reads the part table from the binary
  content/createacharacter.big recipe/createacharacter/cas_db_*.recipe (CACPartDB::Initialize 0x82DDC668: the character-recipe
  schema, then a string container and 4593 RawPartDataV6 records, sorted by slot then model / material id descending, then
  the part hacks sub_82DDD2F8). The authored .xml twin (comp -> mod -> lod 0 matvar = 4595 rows; model `ud` + material `ud`
  fields) has two more rows TU3 has no part for (pedestrian_low materials: the white "Stripes" jacket bug), authoring order,
  and "on" / "off" / "no" where the table has "1" / "0". The port reads the .recipe (PartDb::load_recipe); the .xml rows
  (PartDb::load(CasDb)) are the fallback and the comparison in cas_dlc_tests.
- Thumbnails: `fe\cas\<gender>\<slot>\<ModelName>_<MaterialVariantName>` lower case (feet use the skater's gender), from
  big/fedynamic.big (2099 RX2, uniform size); `fe\cas\general\remove` for the remove entry; tattoos `fe\cas\tattoo\`, logos
  `fe/cas/logos/logo_object_<name>`.
- DLC (2026-11-03, R; `assets/cas_sources.hpp`, side-session notes `cas-dlc.md`): the DLC packs ship cumulative copies of the
  database (`cas_db_xfd1ca62f_010` Danny Way, `_012` After Dark, `_015` Skate.Create; 5096 parts, a strict superset of `_000`) plus
  their part RX2s, textures, `data/fe/cas` thumbnails and English strings. TU3 globs `cas_db*.recipe` over every device and loads
  the newest (sub_8257F9B8); GetParts hides a part whose DlcID names a version no mounted file has (sub_825806C8: DlcID 1 and 4,
  72 parts, are never shown). The viewer builds PartDb from that XML at runtime (equal to parts.txt row for row for `_000`), reads
  parts / textures / thumbnails from base + DLC bigs and chains the packs' strings after the base localization.
- PORT POLICY (not retail): the promotion-code items (Dr Pepper Cans hat and tees, Window Shades / Robot glasses, EA caps,
  Kensington socks, Planet Earth deck, the Emerica / etnies promo shoes) are always unlocked: `assets/cas_unlock_policy.hpp`.

## Filters (V, vtables 0x82304308..0x82304710)

GetParts (CASSimManager 0x825368A8): parts of every slot the filter affects (AffectsSlot = slot test), skip DLC parts not
owned, Accept, skip IsUsedInGame, then PruneWearStyles. UpdatePartsList (0x82603480) ANDs the option filter, the gender filter
(Male Parts = not female, Female Parts = not male), Special Filter (0x825F33A0: hide cac_throwback_pack_inventory /
cac_dlc_first_gear_pack_inventory unless granted as CLOTHING_SPONSOR or CLOTHING_UNLOCK), Hidden When Locked (0x825F35A8,
cac_hidden_unlocks: CLOTHING_SPONSOR cac_promo_drpepper1, cac_promo_ps3_invite; the port grants these two by PORT POLICY) and
the Filters menu choice. Unlock = UnlockablesBackEndCore::IsUnlocked 0x82503AE0 (category, FNV-1 of the name; the save's
grants or a DLC .unlock file's). Slot filters accept IsUsedInGame unset; TShirts = TopType tshirt /
ls_tshirt; Button Shirts / Hoodies / Jackets / Sweaters = TopType buttonshirt / hoody / jacket / sweater; Socks = SockStyle !=
tiny; Hair Style = HairModelType full; Eyebrow / Facial Hair Style = heads matching the current head's Gender, SkinTone,
HairlineShadowColour / Style and FacialHairStyle (brow) or EyebrowStyle (facial hair), males never style7; piercings by
Location; New / Owned / Locked / DLC / brand (ManufacturerID == sponsor) as named.

## Cameras, bodies, colours, morphs, presets (V data, cac_* collections)

- cac_camera (47): position, look-at point (both get the set offset 0x830B7D10 = (0, 200, 0), static init 0x82F728B0,
  in CasCamera::SetTargetState 0x82531868; the cac_body position gets it too), a third value, FOV, shadow settings; the option table's camera key selects one
  (hat, chest, legs, feet, face, wrist_left, skateboard, skatetruck, skatewheel, body, head, eyes, brow, nose, jaw, mouth,
  chin, tattoo regions, custom shirt locations; default / standing elsewhere). cac_body (69): the pose (CAS_Stand, ...),
  position -1, 0, -7.05 and turn (Hash_4591287983616615; standing / front 260, left_arm 181.9, ...) of the skater in the set.
  Port: the deck viewer turns the skater by (turn - 260) degrees for the current body key on top of LT / RT (the sign
  checked by the left-arm tattoo screen showing that arm; HOST: no blend between bodies).
- cac_colour (56, family = parent default_<zone>): swatch RGBA, base RGB, highlight RGB, value string (e.g. skin light /
  dark), sort order. cac_colour_zone (11): COLOURIZED_SLOT and default colour.
- cac_morph_params (20): zone, target order, target name (fat, thin, local_*), range 0..0.5 default 0.25. 
- cac_presets: per gender ID_CAC_PRESET_NN, eye / skin colour refs and normalized morph values. The Facial Presets row
  (ReceiveInput, R) uses the leaf presets (GetCollections): the number Hash_0DF636FBCE4D41B0 moves by +-1 clamped to 0..the
  gender's highest (no wrap); 0 (custom) calls RestoreToLastUndoPoint (parts and colours; morphs stay); otherwise
  sub_82604208 applies Hash_9FC1E6E6BACC7ECB morphs except global_fat / global_thin, then SetColourForZone for every
  Hash_08C2C7A755AF4140 (cac_colour_zone, cac_colour) pair (eye colour swaps the eye part, skin re-tones).

## Colours (V)

- COLOURIZED_SLOT 0..12 (13 slots): 0 hat, 1 hair, 2 skin (head), 3 skin2 (arms), 4 skin3 (legs), 5 skin4 (bare torso), 6 eye,
  7 eyebrow, 8 facial hair, 9 top, 10 sock, 11 skateboard, 12 bottom. GetColourZoneForComponent 0x82541310 maps 3..5 to the
  skin zone 2; cac_colour_zone gives each zone its default colour (Hash_74DF44D2C52AFC68, e.g. red_clothing) and colour family
  (Hash_9EE25A772ECA5BD4). GetColourForZone 0x825388B8: the record's colour, else the zone default.
- SetColourForZone 0x82538060: eye (6) swaps the eye part (CACPartDB::GetAlternateEyeColourPartID 0x82DDC078: the first Organ
  part of the current Gender whose EyeColour string = the colour's value string); skateboard (11) installs
  GetAlternateBoardColourPartID 0x82DDC160 (the first SkateBoard part with IsLogoable set, IsUsedInGame clear and DeckColour =
  the value string; kInvalidPartID when none); every other zone calls Customizations::SetColourization(base, highlight, part).
  Hair (1) also sets key 8 (facial hair) with no part.
- The parts a colour tints (the record's apply-to parts the recipe's rgb blocks carry): CASAssembler::CorrectColours 0x8253FFA8
  and CorrectHair 0x82540538 (SetCustomColourApplyToPartID 0x82DDFBB0): 1 the hair part; 2 / 3 / 4 the head / arms / legs
  unconditionally; 5 the outer torso if IsSkinned (+60), else the inner torso if IsSkinned; 9 the outer torso if IsColourizable
  (+36) and not IsSkinned; 10 socks, 12 pants, 0 hat if IsColourizable. (CASPlayerInitializer::GetPartIDForColourSlot 0x8253D110,
  used when a player loads, also requires IsColourizable on hair / head / arms / legs - which only 4 female hair parts have; the
  default recipe's blocks match CorrectColours, so the port uses that.) Data check: the default skater's recipe blocks 1/2/3 =
  hair / head / arms with medium_brown_hair / skin_light_2 base and highlight.
- Render: i_modulateColor1 = cac_colour base (Hash_97462E6ABC78A423), i_modulateColor2 = highlight (Hash_BC3B0D9B2DB64358)
  (I: same-name binding as Skate 2; the default recipe's base / highlight equal the instance_modulate_colors the default banks
  carry). Parts without a colour take white.
- HOST (2026-11-28): hex colours (`#RRGGBB` record colours, Hue / Saturation / Brightness / Colour Code rows), every item
  recolourable (an item without a colour mask is tinted whole on the GPU, host colour slots 13..20) and recolours drawn in place
  without a rebuild: research/modding/CUSTOM_COSMETICS.md "Recolouring and hex colours".
- Port: CasSession::set_colour (SetColourForZone part swaps), colour_target / zone_colour (CorrectColours), profile `tint
  <slot> base highlight` lines; tools/cas/cas_build.py writes them into each part's native profile and the GLB base factor.

## Native shading for every part (HOST pipeline, V against the shipped banks)

Each CAS model's RX2 names its shader (`character.<variant>`); VLT `material_character <variant>` gives the effect and m_params
(as tools/export_character_inputs.py does for the default skater). 12 effects occur over the CAS models: cac_cloth, cac_face,
cac_hair, cacstamp_shift, cacstamp_skin, defaultcharacter (the default skater's) plus cac_alpha, cac_cloth_ropa, cacstamp_cloth,
cac_hair_ropa, character_skin, cacstamp_cloth_ropa (livingworld_stamp on one model is left out). tools/generate_character_shader.py
`--extra-programs ... --programs-meta private/character-native-programs.json` translates all 12 (the 6 existing programs are
byte-identical, the default sidecar regenerates byte-identical); cas_build.py `part_profiles` makes a bank per selected part with
generate_character_shader.make_bank and the part's decoded textures. Rebuilding the default skater's 10 parts this way reproduces
private/character-native.s3matx bit for bit (banks and textures).

## Stamps: tattoos, brand / team graphics (V unless marked; full spec with addresses in the side-session notes `cas-stamps-spec.md`)

- Data: stamps are the Misc-slot parts (440: 170 tattoos with TattooCategory 1..3, the rest logo_object graphics).
  sub_8253E4D8(brand, team, tattoo, category) walks GetParts(10) by MaterialVariantName: RemovePlaceholderStamps 0x8253EC90
  drops "logoEmpty"; "logo_" only in brand lists, "team_logo_" only in team lists; tattoo lists keep TattooCategory = the
  category's number (Hash_C283F7484D8204B6), or no category when the category's Hash_4E26F3294AAED961 is set (category1);
  other lists drop "tattoo_"; "team_brand_logo_" never. Brand list sorted by MaterialVariantName (comparator 0x82535188);
  tattoo list gets the remove placeholder first. Thumbnails "fe/cas/logos/logo_object_%s" (0x8223AE60); descriptions: tattoo
  -> ID_CAC_PART_<MODEL>_<VARIANT> (sub_8253DEA0), brand / team -> ID_CUSTOM_LOGO for every entry (0x825FF160 quirk).
- Record (Customizations +23780): one stamp per KEY (0 hat, 1 shirt, 2 board, 3 upper tattoo, 4 lower tattoo; path =
  MaterialVariantName, the Misc material id, the target part), and per ZONE SLOT (0 shirt, 1 upper, 2 lower, 3 board, 4 hat)
  a location (-1 none) and a placement {Rotate, Scale, TranslateX, TranslateY}; isTopless while no outer torso is worn.
  Correct's tail 0x8253F9D0 drops keys 0..2 whose part is missing or not IsLogoable. Default placements per region
  [male, female] at 0x830442B8, location -> region tables 0x83044438.., cameras / bodies per location 0x83044528.. /
  0x830445C8.. (all in assets/src/create_skater.cpp).
- Flows: Body Mods > Upper / Lower Body Tattoo (menus 4 / 5) -> region (a placed tattoo asks ID_CAC_*_TATTOO_CHANGE_
  CONFIRMATION) -> sets zone, location, sentinel {0, 1, -1, -1}, camera / body, takes the shirt off (saving its graphic) or
  swaps the pants for the white retro shorts (the Tattoo Pants filters match no part, so the fallback ids) -> categories (6)
  -> tattoos (11): placeholder removes, else ApplyStamp -> table default -> adjust 7 / 8. Edit Clothing (30) on an
  IsLogoable part: 100 (shirt) -> location (33, table default) -> 12, or 103 -> 12; 101 / 102 -> brand / team (13 / 14) ->
  ApplyStamp -> adjust 34 / 35 / 36 (board / hat take location 0 and the default there); 104 removes. Adjust screens: A
  keeps (Merchandise; tattoos: Body Mods with shirt / pants back), B back to the list, key 4 (Y, the movie's "Reset") table
  default, key 5 (X) shirt / pants toggle (the spec's X / Y labels were swapped; the host maps Y -> 4, X -> 5); per frame LB - RB rotate x0.01, L-stick Y scale x-0.1 (max 15), R-stick translate x-0.005 / x0.005, then the fit
  test (the stamp's StampBorderConstraint corners, through the inverse of the transform below, inside the part's
  StampUVConstraintQn rectangle) with the translation pushed back (+0.001) and Scale grown x1.001 until it fits (I: the
  push-back's sign bookkeeping).
- Render: CharacterEntity::CreateCopyFromComponents 0x82C25AE0 gives the stamped part the stamp material's "decal" texture
  (i_decal); the cacstamp vertex programs compute the decal coordinate from the second UV set with i_customGraphic (c190 /
  c191, a 2 x 3 affine). SkaterPresEntity 0x82784B88 stores each zone's placement and builds it with 0x82C2E3A8, run
  concretely (research/private/tu3/vmx_run.py, with the rw swizzle table its static initializer 0x82F83480 fills):
  U = s (cos r u - sin r v) + 0.5, V = 2 s (sin r u + cos r v) + 0.5 with u = x + tx - 0.5, v = y + ty - 0.5 (matches the
  game function to 1e-6 over varied inputs). Port: as TU3, the part's i_decal is the stamp sheet itself and the decal
  coordinate is i_customGraphic x the second UV. The cacstamp pixel programs sample i_decal at interpolant o0.zw (all four
  translated programs), so map.frag puts the mapped coordinate there for a stamped part (bank word 12 = zone slot + 1),
  clamped half a texel inside the sheet (so outside the stamp the sheet's edge texels repeat; a retail sheet's are clear at every
  mip). A player's own picture (Custom Logos, bank word 13) is clear only in its 2-texel mip 0 border, and the renderer's blitted
  mips average that into the picture's edge colours: a minified fetch (a grazing angle, a small stamp) smeared them over the part
  (user 2026-12-10: streaks down a shirt's sides, a cross over the back when small). HOST: map.frag fetches such a picture as clear
  outside its 0..1 square (s3_host_stamp_outside / s3_stamp_texel), as assets::cas_tattoo_chart already samples the other tattoos.
  The map comes from the frame (FrameParams::cas_graphics, which the set fills from
  the record every frame, so the adjust screens move / scale / rotate it live with no rebuild) or, outside the set, from the
  bank (words 20..25, the placement it was built with; tools/cas/cas_build.py custom_graphic). Choosing another stamp still
  rebuilds (a new texture), as TU3 loads its sheet.
- Gameplay D-pad gestures (side-session notes `cas-gameplay-gestures.md`): the record's four ids {Up, Down, Left, Right}
  (+8220..+8232) reach CharacterGesture::Update 0x82BAA320 through ISkaterAnim +56; the port already has the node
  (animation/host/src/motion/gesture.cpp, B_GSTR_<NAME>_<BOTH|RIGHT|LEFT>_<INTO|CYC|OUT> from OnBoard.abin) and the D-pad intents,
  and now feeds the selections from the record (GraphSkater::set_gesture_selections) with force_brake_bypass true
  (sub_82594AA8: no FE state 55 / 27 in play). The Down slot scatters pedestrians for 180 s in TU3 (Living World, not ported).
- Shaders: cacstamp_skin multiplies the skin by lerp(1, decal.rgb, decal.a) (the tattoo sheets are opaque, ink on white);
  cacstamp_cloth / cacstamp_shift blend lerp(base, decal.rgb, decal.a) (logo sheets have transparent edges); so the bake
  repeats the sheet's edge texels outside the stamp (I: a clamped sampler), which is neutral for both. The held deck is
  the viewer's articulated retail board (private/retail-board/board.s3skater) dressed with the build's Retail_SkateBoard
  bank; tools/retail_board_export.py now also exports the deck's second UV so its graphic lands (both deck models share the
  primary UV layout; only skateboard_stampable has the stamp chart).

## Gestures, posture, gender in the set (V / I)

- PlayGestureAnimation 0x82604AD0 runs from OnMenuHilight on the four gesture rows and when a row's gesture changes. The clips
  are data/anim/cac_<gender>_<gesture>.abin in miscload.big (CAC hierarchy, 131 bones; bones 0..65 have CAS_STAND's parents);
  the shipped axe files have no clip (nothing plays). Three of the port's table clip names were wrong (getouttheway,
  getoutahere, thumbsdown). Port: tools/cas/bake_gestures.py bakes them to CASC clips; the deck viewer plays one once over the
  CAS_Stand loop, then the loop resumes (HOST: switched, not blended). The gesture clips animate SKATEBOARD_ROOT but park it
  at a fixed (0.651, -1.0, 0) in the CAC frame in every frame (the cac_viewer banks' parked board track), a metre under the
  floor, so the held deck leaves view while a gesture plays and returns with the loop (the port follows the authored track;
  I: TU3 shows the same).
- The set's waiting loop is cac_edit_<gender> CAS_STAND (Character::CASAnimationManager::LoadBaseAnims 82532E58 requests
  cac_edit_male / cac_edit_female), not cac_viewer_*: its right hand grips the held board and SKATEBOARD_ROOT is authored in
  the grip, so the deck is root x SKATEBOARD_ROOT global x inverse(board root bind) with no hand offset (Drifty's
  research/CREATE_A_CHARACTER_POSES_AND_FINGER_ANIMATION.md, merged from origin/main 0b5e024). The port bakes both with
  tools/cas/bake_cas_clip.py --bank-path <game>/data/anim/cac_edit_<gender>.abin (CASC v2, 66 bones); the earlier
  cac_viewer clip left the hand open beside a hand-tuned deck. Gestures (the same 66 CAC bones) and the posture poses
  layer over it; the cac_body turn and LT / RT turn the presentation root and the held deck together.
- Camera FOV: the cac_camera FOV is not a tan-lens angle. The native projection (827FFDD0..D8, 82802BDC..C84) scales y by
  1 / (fov radians x 2 / pi), so the host lens is 2 atan(fov / 90) (35 -> 42.5 deg); the per-menu shots used the raw value
  before and framed too tight (the "face-high" close-ups).
- Twist / helper joints: the CAS clips animate bones 0..65 only; the sleeves and shoulders of the clothing skin to the
  presentation helper joints (LeftArmTwist, RightArmTwist, ...), which TU3 derives every frame from their drivers (82474A80,
  the same pass the gameplay skater uses). The viewer runs that pass on the CAS pose too (drivers' local rotations from the
  CAS globals); copying the arm matrix rigidly instead made a pose-dependent flap on the Customizable Tee's sleeve.
- Posture: sub_82539688 maps record posture (+8216) 1 / 2 / 3 / other to cac_posture posture_stiff / posture_slouch / posture_buff
  / posture_normal and posts it to the CAS skater (message 32 with the body key). cac_posture names CAS_Stand_Stiff / _Slouch /
  _Buff: whole 501-frame waiting loops in the same cac_edit_<gender> bank (CAS_STAND_STIFF / _SLOUCH / _BUFF), each with its
  own held-board grip. Port: the set swaps the loop live (tools/cas/bake_cas_clip.py --clip CAS_STAND_<V> ->
  private/cas/cas_edit_<gender>_<stiff|slouch|buff>.clip). The earlier port layered the gesture files' POSTURE_*_POSE over
  CAS_STAND, which pulled the hand off the board (the user saw it with Hunched); those poses now apply over a gesture only (I).
- Camera: a new state's cac_camera cuts (the user: retail snaps between menus; the earlier 5% per frame blend was a guess).
- Female records show cac_viewer_female's CAS_STAND (pose + loop baked like the male's). The female heads carry a second
  material loop with one fixed material ("lambert1") and global_ethnicity_* morph targets: TU3 names neither a material for that
  loop nor any ethnicity morph (no such string in the image), so cas_build.py passes the fixed material and leaves those morphs
  at 0.

## Brand filters (menu 32) (V)

The FE ctor fills +6128 with AttribSysUtils::GetCollections(sponsor) 0x828DA0D8: the LEAF sponsor collections (a set difference
of keys minus parent keys), sorted by 64-bit collection key (96 brands; default / misc / truck / shoe / wheel / board drop out).
GetNumItems 0x825A7308 (menu 32: that list), GetItemText 0x825FF018 (menu 32: the sponsor's halId), OnMenuSelect 0x825FE4EC (the
brand filter object +5260 takes the sponsor key and the part-string index of its name, becomes the Filters choice, then
PopToScreenState(10)); the filter accepts parts whose ManufacturerID equals that name. GetSponsorLogoFileName 0x825FFA38
(menu 10, not the remove entry): the part's ManufacturerID ("no_brand" when empty) -> sub_82604070, the first brand of that
list whose name field equals it (case-sensitive) -> its logo path field (Hash_FF4850A86FD9E4C9,
"fe\source\images\sponsor_logos\<x>"), else "no_image". The host loads those RX2s (work/retail-ui/authored/source/images/
sponsor_logos, all 96 present) into two pooled UI slots. (I) Menus 31 / 32 are not reachable in
retail: no option has sub-menu 31, ReceiveInput has no key for it, and GetFilterText answers "#" (the filter tab stays hidden).

## The record in gameplay (V; trace in the side-session notes `cas-equipment-feed.md`)

- Records: 5 at 0x8309A800 + 23904 x slot; the CAS edits one in place (sub_825FAFF0 -> CASSimManager::Startup 0x82535D10);
  CACBackEnd::LoadData / SaveData 0x82519878 / 0x825199B8 persist them raw. A fresh record: CACRecord reset sub_82DDE700
  (stance 0, style 3, posture 0, male 1), then sub_82519538 / InitializePlayer 0x8253D470 set truck = wheel = 0.7.
- Character::PlayerLoaderImpl::ApplyPlayerAttributes 0x827D8450 is the only reader; it runs at game start, after
  Create-A-Skater exits (OnSimCharacterLoaded 0x827D8338) and on a difficulty change (sub_8260DE60). It copies into the
  player's Sk8::BE::PlayersBackEnd entry (global 0x83067068, 7 x 168 bytes from +16; the human player is index 0, I):
  truck (+8196) and wheel (+8200) unchanged to entry +144 / +148, stance as a regular flag (+8208 == 1) to +104, style raw
  to +108, male to +105, hat to +152.
- Physics: sub_82593640 (0x82593988 / 94) copies the entry's truck / wheel into AnimOut +10788 / +10792 and
  PhysicalPlayerHiLOD::ProcessAnimOut 0x82DB5BE0 into ProcessedPhysIn +2760 (truck tightness: SpeedWobble / steering tilt)
  / +2764 (wheel hardness: slide friction, straighten); an Actor with an AI controller (type != 4) uses 0.7 (0x821161AC).
  No clamp or remap on the way (the 0..1 clamp is the FE edit).
- Animation: Sk8::GetCACSettings 0x82590B50 (from Actor::Actor / Actor::Reload) -> SkaterAnim::Initialize 0x82B97E38:
  NaturalStance = (regular flag == 0), so record 1 = regular; for a custom skater style 0 = no style call, 1 Loose,
  2 Gonzo, 3 and above Aggressive (a pro takes its own name). Posture 1 / 2 / 3 -> 0 / 1 / 2 goes to SkaterAnim +15000
  (Initialize, and the live path sub_82B987A0 via the subobject at +14960, +40). Its consumer sub_82B984C8 (a virtual,
  vtable entry 0x8231E120) emits SetSQTById(min(+14992 + posture, +14996)) + AddSQT only while the byte at +15004 is set,
  and that byte is written only by the constructor 82B973C8 (0) and sub_82B984C8 itself (0): a scan of every D-form store
  at 14992..15004, of addi forming those addresses and of 64-bit stores finds no other writer, so the posture pose never
  applies in gameplay (V by scan; posture shows only on the CAS skater, message 32). The four gestures go to SkaterAnim
  +15228..+15240 (subobject +268..+280); their readers are a x33 field hash (82B98AA0) and a block copy (82BA9E20).
- Stance of a fresh record: the reset sub_82DDE700 stores 0 and nothing else writes record +8208 except the Edit Style
  toggle (ReceiveInput 0x825FD1C0..E8) and Unpack; GetStringValue 0x82600118 labels 0 ID_CAC_STANCE_GOOFY (0x822025A4) and
  1 ID_CAC_STANCE_REGULAR: a new TU3 record is goofy until edited.
- Port: main.cpp samples the session's record at spawn (each map load, so after Create-A-Skater and a reload): truck ->
  GraphSkater::set_truck_tightness (Processed2760), wheel -> Processed2764, and for a custom skater (not a pro from the
  picker) stance and style -> GraphSkater::set_customisation. HOST: only once a record has been saved (private/cas/
  record.txt); the port has no new-career flow, so without one the default skater keeps the old defaults. Record defaults
  follow a fresh TU3 record (goofy, style 3, truck = wheel = 0.7). Posture needs nothing in gameplay (above). Not ported:
  the live "Default" style call.

## Input timing, navigation, the exit popup (V; full trace in the side-session notes `cas-input-timing.md`)

- Tick: GameModule::Update 0x826D78B0 calls `FrontEndManager::Update(1666)` once per 60 Hz game tick, and
  StateManagerFrontEndBase::Update 0x82D0A158 calls every state's OnUpdate with the constant dT 16. Nothing in CaC's OnUpdate
  scales by time, so every held-input effect is a constant step per tick. Port: main.cpp runs `cas_analog` from a 1/60 s
  accumulator, and the `stick=` test hook counts ticks.
- Turn: LT / RT (byte / 255, no dead zone, used when >= 0.02) post cMsgPresCASCharacterRotate 0x9870ECF8. Its handler 0x8253B618
  adds `value * rate`, where the rate is cac_body `Hash_165367CDE7FF6727` (0.1 rad for every body). At full trigger that is
  6 rad/s. The port previously applied 0.05 per rendered frame.
- Adjust screens (menus 7 / 8 / 34..36): LB - RB times 0.01, L-stick Y times -0.1, R-stick X times -0.005, R-stick Y times
  0.005, once per tick, each gated on |v| > 0.01.
- Sticks: cXenonPadDevice::MapStateToButtons 0x8296D5F8 applies a radial dead zone,
  `s = m < 0.001 ? 0 : clamp((m - 0.25) * 1.4285715, 0, 1) / m`, to both sticks before any FE read. The port's version is
  PauseMenuHost::fe_stick.
- Navigation: input.cfg defines `AptUp = LStickU.repeat || DPadU.repeat` (likewise Down / Left / Right), each with its own pad
  record. cInputPad::Update 0x82966F30, once per tick, works as follows:
  - held is value > 0.5;
  - a change locks the record for 3 polls;
  - repeat pulses on the press poll, 24 polls later, then every 12.
  A / B / X / Y / shoulders / Start are pressed edges only. Port: PauseMenuHost::fe_directions, for every FE screen. HOST:
  the park editor's place mode keeps the stick for its cursor.
- Exit popup (Finish 0x82603290): an sPopupInfo with the constructor defaults (0x82D0B0B0), so mStyle 0 = popup/sk8popup.swf and
  mIsCancellable = 0. sk8popup's Refresh then adds no B Cancel button, only "A Select", and B does nothing. The port's
  ConfirmPopup::cancelable defaults to false. The body field is `wordWrap + multiline + autoSize 'center'` at width 500, so the
  sentence wraps onto two lines. The field is `createTextField('body', 1, 390, 100, 500, 1)`, and the movie spaces its picker
  by `maxscroll * bodyLineHeight`, so maxscroll counts wrapped lines against that 1 px height (retail's spacing fits two
  lines). Port (apt_script / apt_renderer):
  - script `wordWrap` and TextFormat `align` are instance state;
  - a wrapped autoSize field keeps its width;
  - maxscroll counts the wrapped lines.
  The movie's own dim ramps over 23 frames (intro). The user's side-by-side capture shows retail fully dimmed (141 -> 7) on the
  frame the port's ramp began. The port therefore runs the intro to IntroComplete within the popup's first update. I: the
  retail mechanism was not traced. Retail's final dim (about 7) is darker than the movie's 0xE5 alpha gives (about 14).
- APT instance names resolve without case: controls/highlight_category places `mArrowRight` and its script drives
  `mArrowright`. AptInstance::child falls back to a case-insensitive match, which brings back the Edit Style row arrows.
- A clip a script renamed is still found by its placement name (I, from retail). controls/image_renderer's Init sets
  `this.mRenderComponent._name` to its reserved image index each time it is initialised; Create-A-Skater's thumbnails run
  Destroy (DeleteThumbBrowser) and Init again on every visit. AptInstance keeps `placed_name_` as the last lookup fallback.
- Shadows in the set: each cac_camera's rendering collection (`Hash_241CC15BA939C1BA`: csm_cas_body by default, csm_cas_head /
  face / hat / ...). Details are in the side-session notes cas-set-rendering.md. The port loads them for location "cas"
  (retail_shadows.cpp) and switches on the camera (DebugViewer::set_shadow_collection).

## The skater from its parts (in place; 2026-11-01)

TU3 builds the CAS character from components (CharacterEntity::CreateCopyFromComponents 0x82C25AE0) and swaps parts on it
in place; the port did a Python rebuild (old project worker -> glTF -> tools/glb_to_skater.py, about 2 s) and then reloaded
the whole set with a new menu host. That reload was the freeze, it delayed and reordered the hover previews, and its
`open_cas` (crossbar toggled on, then `open_screen` making it play its leave) was the "test menu" flash.

The port now works as follows:
- **Reading the parts:** `assets/cas_parts.hpp` reads the part data straight from the game's
  `data/content/createacharacter.big`:
  - the cas_db recipe XML (`cas_db.cpp`: `<comp>/<mod>/<lod idx=0 arenaid>/<matinst>/<matvar>`, `<mat type>/<sp chn>`);
  - each part model's RX2 (`cas_part_geometry.cpp`: skin, bones, dense morph targets);
  - each material's texture RX2s, plus the per-part native bank (`cas_part_material.cpp`).
- **Assembling:** `tools/deck_viewer/cas_live_skater.hpp` caches parts, textures and banks for the process and assembles on
  a worker thread.
- **Showing:** `DebugViewer::replace_character` swaps the skater in the running scene (`DebugViewerOptions::live_character`):
  - It re-uploaded the set, board and skater with the pipelines reused. Since 2026-12-11 it replaces the skater's part of the
    upload alone and uploads only the textures that changed ("Item switch frame" below).
  - The new skin is renumbered onto the live joint table by name.
  - Joints the host has not posed ride on their parent.
- **Morphs:** a morph-only change sets the new positions at once (`set_character_positions`).
- **Gender switch:** this still reloads the set, because the set's animation and posture loops are per gender.
- **Opening:** `open_cas` opens Edit Skater with no crossbar (`PauseFrontEnd::open_screen_alone`).
- **Finish:** writes the player's skater from the same assembly (`save_skater_model` / `save_material_maps`).
- **No fallback (2026-11-11):** the Python build (`tools/cas/cas_build.py` through the old recomp project's venv) is no longer
  run. It only ran when the live builder was not ready, i.e. without createacharacter.big / db.big / shaders_final.big, which
  the Python build needed as well. Without the live builder Edit Skater now keeps the skater it entered with, releases its input
  and logs `CAS revision N not built`; Finish logs `CAS final build failed (no live builder ...)`.

## Runtime data (2026-11-11, branch cas-retail-direct)

Edit Skater and the Free Play skater picker read every input from the game's own files at run time. Nothing is converted
first. The table lists what replaced each converted file, the reader, and how it was checked against the file it replaces.

| Input | Read from (retail) | Reader | Replaces (converted, no longer read) | Check |
| --- | --- | --- | --- | --- |
| Attrib collections: the 18 classes of cas_export.py `CLASSES` (cac_* tables, sponsor, camera_shots) | `data/big/db.big` skaterschema + skatercollections vault, both summary reports for names | `assets/src/cas_attrib.cpp` `AttribDb::load(AttribDatabase)` | `private/menu/cas/attrib.txt` (cas_export.py from `private/mission-data/collections.jsonl`) | `skate3_cas_retail_tests`: 612 collections in vault order, all 612 named, 13,496 fields with identical text; 33 ms |
| Part database | `data/content/createacharacter.big` + DLC packs | `cas_sources.cpp` (unchanged); since 2026-11-11 the part table from the chosen `.recipe` (`PartDb::load_recipe`, research/CAS_PART_TABLE.md) | `private/menu/cas/parts.txt` fallback dropped: `ensure_loaded` fails without the cas_db | `memcard_save_tests` CasSession checks now run on the cas_db; `cas_dlc_tests` compares the `.recipe` table with the `.xml` rows |
| The set (DIST_CreateSakter) | `data/big/miscload.big` `data/content/world/models/DIST_CreateSakter.rx2` + `_Textures.rx2` | `assets/src/cas_set.cpp` `load_cas_set` (the water / sky-scenery reader `load_world_model_map`) | `private/cas/CreateSkater.skate` (pack_createskater.py) | `skate3_cas_retail_tests`: 7 materials (retail blocks, bindings, parameters), 17 textures (every texel of the RGBA decode), 170 vertices bit-identical, 309 indices; 13 ms |
| Waiting loop CAS_STAND, posture loops CAS_STAND_STIFF / _SLOUCH / _BUFF | `data/anim/cac_edit_<gender>.abin` (loose on the disc), else the same retail file under `--anim-assets` `private/stock/data/anim` | `tools/deck_viewer/cas_bank.hpp` `CasBank::clip` (skate3_anim_data `AnimationFrames`, new `PartCoverage::leading`) | `private/cas/cas_edit_<gender>[_<posture>].clip` (bake_cas_clip.py) | `skate3_cas_bank_tests`: 8 loops x 33,132 SQTs bit-identical, parents and bone names equal |
| Gestures | `miscload.big` `data/anim/gesture/cac_<gender>_<gesture>.abin` | `CasBank::clip` (the file's one clip, bound to CAC_MALE / CAC_FEMALE) | `private/menu/cas/gestures/*.clip` (+ the extracted `.abin`; bake_gestures.py) | 90 files, 88 with a clip (the two axe files have none, as before), 374,682 SQTs bit-identical |
| Posture poses (layered on a gesture) | `miscload.big` `cac_<gender>_wave.abin` POSTURE_STIFF_POSE / _SLOUCH_ / _BUFF_ | `CasBank::pose` | `private/menu/cas/gestures/posture_<gender>.casp` | 2 x 198 SQTs bit-identical |

Labels:
- RECOVERED: the data layouts (vault records, RX2 model / texture records, ABIN parts).
- HOST, kept for parity with the converted files (not TU3 behaviour):
  - Attrib value text. Numbers are Python repr, vectors comma joined, refs `class:KEY:name`. The readers parse this text, so
    it is rebuilt by cas_export.py's rules.
  - The set's placement. It moves from (-3.5, 200, -7) to the origin and turns 90 degrees about +Y.
  - The set's render-only collision (its visible triangles) and the converter's texture / material names.
  - Clip bones: the bakers' first 66 bones, with identity for bone 0 and for bones a clip does not animate.
- INFERRED: `PartCoverage::leading`. The CAS banks' clips have 16 parts against the hierarchy's 17. Hierarchy part 10 (12
  bones from bone 70) has no clip part, so clip parts 10..15 do not line up positionally. Decoding stops at the first part that
  does not line up. Bones 0..69 come from parts 0..8, as the reference decoder's positional placement gave them. TU3's
  part-id matching for the later parts is not traced (nothing reads those bones).

Choices:
- **Set frames.** The set keeps the packer's face-averaged normals and zero frames (`CasSetOptions::retail_frames = false`)
  so it looks as before. The packer decoded no RX2 frames, and the set never had a `.s3frames` sidecar. With `true` the
  environment.default / .decal / environmentsimple meshes take the RX2 frames a district reads. That is closer to TU3 but
  changes the set's shading: check it against retail footage before switching.
- **Set textures.** These are the stored originals (format and mips), like the world districts. With `--no-world-textures`
  they are the RGBA decode the packed file held. The captures below compare both.

Captures (2026-11-11). Setup:
- Two scratch copies of the playtest's `_internal` (the playtest itself untouched) under the session scratchpad, outside the
  repo tree, so no "skate 3 data" folder up the tree is found.
- "before" keeps the converted files and runs main's build (build-main, 8878408).
- "after" has `private/cas/{CreateSkater.skate, CreateSkater.source.json, *.clip, *.sqt}`, `private/menu/cas/{attrib.txt,
  parts.txt, gestures/}` removed (the playtest has no collections.jsonl) and runs this branch.
- Both use a copy of the playtest save, `--hidden --no-controller --mute-audio --menu-screen MyCareerTeam`, scripted
  `--menu-input`, and `--screenshot` (fixed 1/60 s scene steps).

Results (1600x900):

| Screen | Default (stored set textures) | `--no-world-textures` (RGBA, as packed) |
| --- | --- | --- |
| Edit Skater main (set, saved skater, held board, waiting loop) | 61.0% of pixels differ, max 57: the set's wall / floor texels (BCn decode + mips) and what shows through the translucent menu (panel: 1,055 px, max 3) | 0 of 1,440,000 differ |
| Body Mods > Body Shape (Size morph row) | 60.8%, max 57, the set | 0 differ |
| Merchandise > T-Shirts (part list, brand panel, hover preview built in place: revision 1) | 56.9%, max 7, the set | 0 differ |

- The "after" logs show CAS_ATTRIB (612 from `private\game-data\big/db.big`), CAS_SET (miscload.big, 0 unresolved slots),
  CAS_ANIM (the stock copy of cac_edit_male.abin) and `CAS showing revision N in place`.
- Every run shut down clean with 0 validation messages.
- Not covered: a morph value change. The scripted `pad=right/N` hold does not reach the morph rows, which read the left stick
  X or the held D-pad. The morph table itself is field-identical by test.

Game data lookup:
- The set and gestures come from `--game-data`'s miscload.big, else `assets::find_cas_game_file`.
- `find_cas_game_file` searches, in order: the folder of `--game-data`; the folder of the createacharacter.big in use;
  `private/game-data`, `../game_data[/data]` and `../data`; then `skate 3 data/game/data` up from the working folder.
- The playtest's `private/game-data` has no `anim/` folder, so it finds `cac_edit_<gender>.abin` in the installation's stock
  folder (`--anim-assets`). That copy is the same retail file, SHA-256 `9a0e7d01...` for the male bank (see
  CREATE_A_CHARACTER_POSES_AND_FINGER_ANIMATION.md).

Not changed here:
- The item thumbnails (`private/menu/cas/thumbs`, from fedynamic.big by cas_export.py). The cas-skater-photo session may move
  them.
- `private/cas/profile.txt` (cas_setup.py's default skater). It is used only when neither the save nor record.txt has a
  skater. CACRecord::Init's own defaults are not recovered.
- The offline scripts (cas_export.py, pack_createskater.py, bake_*.py, cas_build.py) remain in tools/cas. The runtime no
  longer needs their outputs.

## Undershirts (HOST, 2026-11-29; user: "the outtorsos in skate 3 that select a white undershirt that actually uses the same UVs as the normal shirts have a button that when clicked takes you to the normal tshirt select menu so you can pick the undershirt")

Labels: R recovered from the game's data (tests: cas_dlc_tests), V seen in the game (hidden runs), H host policy.

- R: the tops with an undershirt are the ones with `InnerCutTypeRequired`: the open jackets, zip hoodies and open shirts. 18 models in
  the cumulative DLC database (157 shop parts, 154 in the base game's): male "under open long sleeve" (12: flannel / flight / leather /
  track / vato jacket open, hoodie_zipup(_logoable)_male_open, shirt_ls_buttonup_male_open and _top_button_only,
  shortsleeve_buttonup_shirt_open_male, windbreaker_open / colourizable_open_male; 105 parts) and female "under shortsleeve" (6: flannel
  / leather / track / vato jacket open, hoodie_zipup(_logoable)_open_female; 52 parts). Every other top asks for none.
- R: the Assembler gives them the retail InnerTorso part of that cut (CASAssembler::Correct, `inner_required`; research/SAVE_RECIPE_REGEN.md
  4.4). The InnerTorso slot holds exactly two parts: male `shortsleeve_tshirt_medium_hem_inner_male` (model ae9ed937cdae2b01, material
  1e2a03e38817 "blinn91") and female `shortsleeve_tshirt_medium_inner_female` (99682ac8c94c94ac / 237903e38817), both `cac_cloth` with
  diffuse 19f703e38818 (the white), decal2 bc103e38818 and the model's own normal; 412 / 321 vertices, shader variant `cloth` (not
  `cloth_ropa`), with the per-vertex ROPA data present. The port never let a player pick one: the record's inner torso was only ever
  the default, derived each build.
- R/V: a T-shirt's picture fits that mesh. The T-shirts (`TopType` tshirt / ls_tshirt: 916 parts, 910 once the 6 colour-mask blanks
  (IsColourizable: the Customizable Tees) are left out = 478 different pictures; a wear style shares its material with the shirt) use the
  same channel set (diffuse, decal2, normal), and the mesh takes the picture as it is: the Trefoil Tee's logo and hem tag sit at the same
  place under a jacket as on the tee worn (side by side captures, male and female), the Example PBR Tee (a pack tee) too.
- H: an undershirt is one more InnerTorso part, the retail inner model with the T-shirt's material (`PartDb::add_undershirt_parts`, 478
  parts with the DLC data, 426 base, one per picture; called once after the last part is in, so a pack's tee gets one). The grid never
  lists an InnerTorso part, so nothing else sees them; the record, the profile save (SKATER.P ids), the readable record and the recipe
  builder carry it as any part (the recipe's InnerTorso list names it; TU3 itself would render it as it does any material). A top that
  needs no inner torso hides the record's inner torso and the choice stays for the next open jacket (`Assembler::correct` only
  derives, never overwrites, `Record::installed`). The inner torso is never cloth: `cas_live_skater.hpp` clears the ROPA flag for the
  InnerTorso slot (a `cac_cloth_ropa` T-shirt material would otherwise make the inner mesh cloth).
- H (UI): Edit Clothing (menu 30) gets the row **Undershirt** (option 120, `#Undershirt`) when the WORN style of the top needs one (the
  closed style of a jacket has no row; stepping the wear style row to the open one adds it). A opens the T-Shirts list (the normal
  grid, filter `f_tshirts`, its Filters / search) titled Undershirt: first entry the plain white undershirt (the list's remove entry
  slot, a round arrow; it puts the retail one back), then the T-shirt worn under the top (check mark, the highlight starts on it), then
  the rest. Highlighting an entry previews it under the top after 500 ms (`undershirt_preview`); A wears it and returns to Edit Clothing
  of the top (`CreateSkaterScreen::choose_undershirt`, `pop`: the top's own list gets its filter, title and highlight back); B backs
  out without a change. The colour-mask blanks are not offered (no colour row for them under the top).
- H (2026-11-29, user: "we are still missing the buttons on normal shirts n shi to take them off"): CASAssembler::IsNullablePartSlot
  0x82541008 has no OuterTorso, so TU3's top lists have no remove entry. The port's five top lists now do (create_skater.cpp,
  `nullable` in the part list): it takes the top off as `remove(outer_torso)` does for the tattoo flow's shirt toggle (the bare
  torso: the first IsSkinned OuterTorso of the gender in the arm's skin tone / body; Customizations isTopless; the shirt's graphic goes
  with the top; an open jacket's undershirt hides with it). Highlighting the entry previews the bare torso, and a top list opens on the
  worn top (not on the entry before it). The Pants list has it too (user: "pants do shoes dont"): R the part table has no Underwear part
  and the Leg parts (140: skin legs by length and skin tone) are only drawn under a pair of pants that names one (`LegModelRequired`;
  most pants have none and cover the legs), so removing the pants outright would leave no lower body; the entry puts on the white
  retro shorts (a0e50e9ccc8ba75b / 00000c7f03e38817 male, ddc34edd2879190d / 000023ad03e38817 female), which is what TU3 shows for the
  lower-body tattoo view (sub_825FB8C8, `toggle_pants`). Shoes have none.
- Not done: tinting the undershirt (the Colour rows still tint the top only); a long-sleeve T-shirt's picture lands on the short-sleeve
  mesh, so its sleeve part is not shown (the sleeves under a long-sleeve jacket are covered anyway).

## Multi-select rings and necklaces (HOST, 2026-11-29; user: "make so things like rings and necklaces can be multiselected and clicking a selected one just turns it off")

- R: the record holds one part per slot (`installed[slot]`, one id in SKATER.P), so TU3 wears one ring (Accessory) and one necklace
  (Jewellery) at a time. The piercing slot has no part in the shipped table and Edit Skater has no way to its menu: left out.
- H: `cac::multi_slot` (Accessory, Jewellery). `Record::extras[slot]` holds the others; `worn(slot)` = installed then extras,
  `set_worn` takes the first for installed (turning the first off promotes the next). SKATER.P keeps the first only; the readable record
  (`Record::save` / `load`, `extra<TAB>Slot<TAB>model<TAB>material` lines) keeps the rest, and `CasSession::ensure_loaded` applies them to a
  record read from the save only while record.txt's first part of that slot is the save's (another save's record.txt adds nothing).
  The teammates' records carry the first only. Skater setups (saved looks) carry the rest as a host text beside the CAC record
  (research/SKATER_SETUPS.md; added after the user found a swapped-in setup lost its stacked items; the stacked tattoos too).
- H: the built skater: `record_profile_text` writes one `select` line per part, the others under a part name of their own,
  `extra_slot_name(slot, k)` = "Accessory_1", "Jewellery_2" ...; each also gets the slot's `tint` line (one colour for all the rings / all
  the necklaces: colour slots 18 / 19). `CasLiveSkater` keeps a part's geometry per model and slot name (its material is named after the
  slot). Online looks take the lines as they are (names allow `_`). `corrected_record` drops the extras of a slot Correct emptied (a top with
  IsNecklaceRemoved takes every necklace off). `CasSession::built` wears a previewed ring / necklace with the others.
- H (UI): the Rings and Necklaces lists keep their order and the list stays open: A turns the highlighted item on (check mark) or off, the
  Remove Item entry takes off every one, the skater previews a highlighted item that is not worn (not the one just turned off), X opens
  Edit Clothing (the colour rows of the slot) and A there returns to the list with its camera / body; the button strip shows
  X Colour / A Toggle / B Back (`update_logo_footer`, as Custom Logos' X / Y).
- Checked: cas_dlc_tests (three rings / two necklaces in the built text, first off promotes the next, a top that takes the necklace off takes
  them all, a previewed ring joins the others, Finish + reload keeps them, another save's record.txt adds none); hidden runs: two rings and
  two necklaces on the hand / chest, one off with no preview of it, Remove Item, X then A back to the list.
- Not done: a colour per ring (one colour for the slot); piercings.

## Items from Skate 2 and Skate 1, and the Y filter (HOST, 2026-11-30; user: "make it implement all of the skate 2 and skate 1 make a filter popup that uses the same like bg that the settings page does that lets you toggle off types so you can just show skate 3/2/1 or only custom cosmetics make the filter show up when pressing Y on the controller")

Code: `assets/include/skate3/assets/foreign_cosmetics.hpp` + `assets/src/foreign_cosmetics.cpp`, `cosmetic_source.hpp`, `PartDb::add_foreign_parts` and
`CasSession::set_source` (create_skater.cpp), `CasLiveSkater::material` (tools/deck_viewer/cas_live_skater.hpp), the host's
`register_cas_filter_screen` (viewer/examples/pause_menu_host.hpp). Test: `skate3_foreign_cosmetics_tests`. Nothing is converted or copied: the
other game's `createacharacter.big` is read in place (an extracted folder or the disc image, the same inputs as the worlds: config.ini
`skate2_data` / `skate1_data`, env SKATE2_DATA / SKATE1_DATA).

- R (the bytes): **Skate 2's `data/content/createacharacter.big`** (BIGF, `Skate2Big`) holds the SAME database as Skate 3's:
  `data/content/recipe/createacharacter/cas_db_000.xml` (schema 6.0, `<ud n="cas">` attributes with Skate 3's names and values), part meshes
  `model/cas_db/<Slot>/0x<arena>.rx2`, textures `texture/0x<id>.rx2`, and the pictures of the lists in `data/fe/cas.big` under the names Skate 3's
  fedynamic.big uses (`data/fe/cas/<gender>/<slot>/<model>_<variant>.rx2`). 430 models, 3234 materials. The part meshes are the same RW4
  (`read_cas_part_geometry` reads them as they are; every joint of the sampled clothes is in Skate 3's skeleton, only the board parts' wheel / truck
  joints are not), the textures decode with `decode_cas_texture`, the shader variants are `cloth` / `default_cloth` / `default_skin` / `hair`
  (CasLiveSkater adds the flat stand-ins for the maps Skate 2's cloth lacks, as `skate2_skater.hpp` does for a Skate 2 player's parts).
- R: **Skate 1's** (the disc image) is `data/content/recipe/createacharacter/big_cac.{xml,recipe,parts,strings}`, schema 5.5: `<ud n="FE">`
  attributes (StyleGroup, IsInner, InnerModel, female, skinModel1, hatType, pantType; materials assetCost, sponsorshipID, lockGroup ...), part meshes
  `model/big_cac/<Component>/` (its component for wrist items is "Wristband"), 188 models, material classes of its own (`normalMapSpecClothROPAClass`
  ...), no thumbnails. Its strings are `data/big/english.big` LANGUAGE_English_Global.BIN (added as the last text fallback).
- H: the merge. `parse_cas_db` also reads `<FE.Name value=...>` (kept as "FE.Name"); `merge_foreign_cas` offers only the clothes and wearables (Skate 2:
  accessories, shoes, glasses, hair, hats, necklaces, tops, pants, socks, wrist items, board parts; Skate 1: tops, pants, hats, shoes, glasses, wrist
  bands, belts, board parts); never the body skins in a list (Arm, Leg, Rostral, Organ, bare torsos: merged for the body base only, below; Misc and InnerTorso
  not at all): Skate 3's own body is worn under another game's clothes unless the Body row picks another (the Assembler picks arms and legs by their type
  strings, so a Skate 3 body fits). A model's hashed id is the hash of its name, so a
  model both games have is the SAME id: the merged models carry the source's marker in their top 16 bits (`foreign_model_id`: 0x5332 Skate 2,
  0x5331 Skate 1) and a saved skater names the marked id (a save whose game is no longer set up wears the slot's default part). A material or texture
  id Skate 3 already holds is not replaced (that variant is left out, logged `FOREIGN_CAS ... ids Skate 3 holds`: 0 for both games). Skate 1's
  attributes become Skate 3's (`skate1_top_type` by the model's name, `skate1_arm_type` from skinModel1: wrist / bicept / shoulder, `skate1_leg_type`:
  thigh down under shorts, an open long-sleeved top asks for the undershirt; male cuts, shoes / hats / glasses / wrist items / board parts for anyone).
  PROVISIONAL: those name rules; a Skate 1 top's arm and leg types were not checked against a picture of Skate 1.
- R / H (Skate 1's worn decks; 2026-12-21, user: "make sure there arent dirty and clean copies of the same board in the skate 1 board tab just show
  the dirty in game and clean in edit skater"): big_cac.xml has 75 deck pairs on `skateboard_trim_LOD` (all its FE.inGameMatVar entries are decks):
  the shop's clean `board_<x>c_material` (assetCost 75, a lockGroup) names the scuffed `board_<x>_material` (cost 0) in `FE.inGameMatVar`; the other
  decks (`board_haptard_01`, `hero_skater_board`, some pro decks) have no twin. Skate 3's own decks pair the same way (its part table: 162 `_d` decks
  IsUsedInGame 1, each pair naming the other as AlternateMaterialName; Skate 2's data marks its 107 `_d` decks IsUsedInGame itself, so its list
  had no copies). `pair_skate1_twins` puts the pairs in
  those words, so a list shows the clean one only, Correct (GetInGamePart 0x82DDBAD0) wears the scuffed one going into the game (rides, replays,
  online: the sent profile text is the in-game one), and a save from an older build that picked a scuffed copy loads as its clean twin
  (`display_twins`, GetDisplayOnlyPart 0x82DDC350; going into the game takes the scuffed one again). Before this every pair was listed twice.
- H: the part rows (`PartDb::add_foreign_parts`, one per LOD 0 variant like `load(CasDb)`): `Part::source` (skate3 / skate2 / skate1 / custom, a pack's
  item is recognised by its marked ids in `PartDb::add`); never IsDefault (a slot's default part is Skate 3's), never locked or DLC, the compiled
  spellings (on -> 1, off / no -> 0), a wear-style group of their own game (`s2:` / `s1:` before StyleSubcategory, a hat's picture; Skate 1: its
  tops and pants by the picture's name, as each cut has a material and texture of its own: the loose, tight and long tee of one
  picture are one entry with three wear styles; user 2026-12-19), Skate 2 hairs' style `s2:` (a hair's
  hat variant is found among its own game's). A skinned (bare torso) variant is left out. Skate 1's tees get no undershirt part (their UVs are their own).
- H: the lists show Skate 3, Skate 2, Skate 1 items in that order, custom packs first (`sort_parts`). Names: `ID_CAC_PART_<MODEL>_<VARIANT>` through the
  text fallbacks (Skate 2's `_skate2ng.BIN` was already one), else the model and picture in words (`foreign_item_name`). Pictures: the movie asks for
  `fe\cas\skate2\<material id>\<gender>\<slot>\<name>`, the host's pool answers with `load_foreign_cosmetic_thumbnail` (Skate 2's own picture, else the
  item's diffuse map fitted into the square, which is what Skate 1 has).
- H (badges; user 2026-12-01: "generate a icon to put skate 1 and skate 2's items so there are easy to differentiate like U can with custom one"): a Skate 2 / Skate 1 item's
  tile is in the "dlc" state (`part_status`, after the worn tick) and `CreateSkaterScreen::shape_override` types "S2" / "S1" (`CreateSkaterScreen::game_item_badges`) in the
  movie's own bitmap font (Futura Std Medium, the glyph quads of its atlas, the S3CE badge's light blue, fitted to the DLC glyph's box; user 2026-12-01: "if you just gonna
  type S1 or S2 just use skate 3s normal font") where the DLC glyph is, as the custom items' S3CE mark is (the picture's name, `fe\cas\skate2\...` / `skate1`, says which).
- H (the filter): `CasSession::shown` (the four sources, `has` = the ones with items), changed by `set_source` (the last source with items stays on) and
  saved as config.ini `cosmetics_sources` (`skate3,skate2,skate1,custom`; written by `playtest_config::save_setting` on a change, read at start).
  `update_parts_list` skips a part of a source that is off, but only in a list that holds items of more than one source (`list_sources_`): a list of
  Skate 3's items only (Body Mods' faces, tattoos, skin) is never emptied, and has no Y. A saved filter that shows no source with items (the games
  were set up then, not now) is dropped at load: every source is shown. The open list is built again at once. Y (`FeInput::legend`) on a part list calls
  `CreateSkaterScreen::open_filter`; the host sets `OptionsScreen::open_on = "core:cas/filter"` and pushes Game Settings over Edit Skater
  (`PauseFrontEnd::push_overlay`, the Replay Editor's Render Video pattern): the retail options/options movie with its background and widgets, one
  selector row per source (On / Off / Not found; left / right or A toggles, `HostSettingRow::select_toggles`), B closes it. The part lists' button
  strip shows `Y Filter` (`update_logo_footer`) when the list holds items of more than one source.
- H (Skate 1's meshes): `read_cas_part_geometry` has a Skate 1 branch for parts with no 0x00EB0023 mesh descriptor: its mesh object is `pegasus::tRMeshData`
  (type 0x00EB0000: vertex declaration / index / vertex buffer descriptor ids at +0x20 / +0x28 / +0x2C, every id literal, the vertex count from the buffer's
  bytes, the bone palette a 0x200EB descriptor at +0x38 whose raw bytes (the section before it) are u16 model bone indices, length at +0x40). RECOVERED (all 562
  Skate 1 part files, side-session notes `ce-cosmetics-filter-skate1-mesh.md`, `s1part.py`): the vertex declaration (stride 32: SHORT4N position with the same
  +0.8 m bias, NORMAL, TEXCOORD0, BINORMAL, TANGENT, UBYTE4 indices and weights) and the model data section are Skate 3's, so the existing decoders read them.
  Skate 1's blend shapes (bm1 / bm3 / bm7 / bm9, per-vertex factors on the heads) are left out; its tops take fat / thin targets from Skate 3's undershirt and its
  pants / belts from Skate 3's jeans (`transfer_morphs`: each vertex follows the closest point of the Skate 3 part, barycentric), so the body-shape slider moves
  them (Skate 3's hair and hats have no morph targets, so neither do Skate 1's). A Skate 1 material names an
  Attribulator class (`model_normalspeccloth`) instead of `character.<variant>`: PROVISIONAL cloth for clothes and shoes, default_skin for the board parts.
- H (shading of a foreign part, `CasLiveSkater::material`): the flat stand-ins for the maps Skate 3's effect samples and the other game's material lacks (Skate 2's
  cloth has no specular); a variant Skate 3's effects do not name: the diffuse map as the base colour; never cloth (no r2b data).
- H (Skate 1's look; user 2026-12-01: "skate 1s rendering is shiny and skate 1s hairs shadows look off"). Skate 1's shader source
  (`Native build\skate 1 codebase\Skate 1 Shaders\Source\xbox2`: `charactercloth.psh`, `hairnormalspec.psh`, `character_defines.h`; the Skate1Recompiled repo
  has no shaders) against Skate 3's `map.frag`: Skate 1's normal maps are plain RGB with alpha 255, Skate 3 reads them as `.ag` (DXT5nm) -> `skate1_normal_to_skate3`
  repacks them (most of the shine was this); Skate 1's cloth gloss is its specular map's one channel (two Blinn lobes), Skate 3's the diffuse alpha squared, and
  Skate 1's diffuse alpha is 255 -> `skate1_gloss_to_diffuse_alpha` puts the specular map there (34 when a part has none). Hair: Skate 1 blends its strand cards
  (out alpha = the diffuse alpha, its "transparency" map is the same texture); Skate 3 masks them with an alpha map: the cut x2.5 as the mask, the colour turned
  grey (the Color row tints it, user: "just modify the texture at runtime so its desaturated"), and the cut is in the masked list, so a card's shadow is cut out
  (they cast solid shadows before).
- H (fit). `fit_skate1_headwear`: Skate 3's skull is taller and wider than Skate 1's (top y 1.758 vs 1.744, x +-0.084 vs +-0.077), so Skate 1 hair and hats are
  widened x1.09 and stretched up from the brow (y 1.60) to Skate 3's crown. A Skate 2 / Skate 1 top is fitted over Skate 3's body (`fit_garment`; a first
  version, one push 6 mm outside the undershirt at its fattest after the user's "pad through shape key ... at the fattest", made a normal skater's tops
  balloon: "the shapekeys expand thing it doesnt work it looks goofy asf find a better way", and the arms were not part of the body: "clipping on the
  arms"). The body is Skate 3's undershirt, the arms the top's ArmModelRequired asks for and a pair of its jeans; the top is kept 3 mm outside them at the
  base shape, at Body Shape's fat end and at its thin end, each on its own (body and top each at that end's targets): the base is the top's shape, each end's
  extra move a target of that end (`fat_fit` / `thin_fit`), so between them it follows the body as it swells (a top without targets Skate 3 drives,
  Skate 1's, takes the body's first: `fat_from_body`). Each point moves along the top's own normal, welded (a seam's copies as one), with a spread that
  fades within a few rings (a longer one swelled whole panels); faces looking away from the body (a collar's inside) are not pushed (user: "The jackets are
  not clean tf it's jagged asf" about a per-point version); the body's pieces (torso, each arm) take the winding sense most of their area agrees with, and
  each point moves as far as the piece that asks most needs (by the nearest piece alone, a sleeve point by the armpit sat outside the torso while inside
  the arm). Then `transfer_skin_weights`: a sleeve point (its own weights mostly on arm joints, or an arm nearer than the torso: a Skate 1 sleeve's hem at
  the back is weighted to its torso joints) takes the arms' skin weights within 6 cm, fading to its own at 12 cm; any other point the undershirt's within
  3 / 7 cm (barycentric, by joint name), so a sleeve bends with the arm under it. The arm under the top is
  then trimmed (`trim_custom_cosmetic_covered`, the Custom Cosmetics meshes' rule, with 5 cm of cover for these tops): a Skate 1 loose tee's sleeve,
  outside the arm in the bind pose (foreign_cosmetics_tests "INFO ARM": 4 arm points out by at most 3.5 mm once fitted), still let the top of the arm
  through at its back in the hanging pose (`SKATE3_CAS_SKIP_SLOT=Arm`, a HOST diagnostic, showed the sleeve whole without the arm: the mesh has no hole,
  "INFO OPEN": neck, hem, two sleeve ends; its winding is consistent, "INFO WINDING"). A sliver of arm still showed at the back of that tee's sleeve
  hem in the Edit Skater pose (user: "Fix the sliver"; unchanged by sleeve points nearer the arm taking its weights): the push looks from the top's
  points, and every point of that sleeve was outside the arm while the arm's own points poked out between them, through the middle of the sleeve's
  long hem faces. So `pushed_outside` also looks from the body's side: after the spread, each body point (welded, its faces' normals averaged) finds
  the nearest face of the top as moved; when the body faces the same way there (normals within ~73 degrees) and its closest spot is inside the face
  (each corner's share at least 2 %: the forearm below a hem or the neck above a collar is past the face's edge, not under it) but less than the
  margin inside it, that face's corners need the shortfall more (at most 2 cm a pass, 3 cm in all); two passes, the spread again after each
  (foreign_cosmetics_tests: a body point poking 1 cm out under the middle of a face whose corners all sit 3 mm out: the face ends 3 mm over it). Checked
  2026-12-01 night (hidden runs, scratchpad fit_after8): no arm at that sleeve's hem from either side, the seven tops as before (no ballooning), the
  Skate 2 tee's back hem clean. Before the fit, a Skate 2 top on Skate 3's body is brought from Skate 2's body onto Skate 3's
  (`retarget_garment`; user 2026-12-01: "females tshirts sit like high asf she look like she got shoulder pads"). The games' skeletons bind
  the same (foreign_cosmetics_tests "INFO BODY": every shared joint within 5 mm, both genders), but Skate 2's women are broader in the
  shoulder: its bare torso `arms_female_wholetorso_female` (2883 points; Skate 3's of that name 3371) reaches 0.243 out above y 1.40 to
  Skate 3's 0.220, and its women's tees sit about 2 cm higher at |x| 12 cm and 2 cm wider (shortsleeve_tshirt_female 1.497 / 0.269 to
  Skate 3's 1.474 / 0.244); the men's match (the soccer jersey 1.490 / 1.491). Pushed only outward, a women's top kept Skate 2's
  shoulders. The two bare torsos share no point order, so they are matched by surface: each point of Skate 2's moves to the nearest spot
  of Skate 3's facing the same way (within 6 cm), smoothed over its neighbours; each point of the top moves as the spot of Skate 2's body
  under it does, in full within 10 cm, fading out at 25 cm. HOST diagnostic `SKATE3_NO_RETARGET=1`: without it. Then (user: "why are
  her shoulders pointy bro") the fit itself raised the top of a women's shoulder 1-1.3 cm into a point: with HOST diagnostics
  `SKATE3_NO_FIT=1` / `SKATE3_NO_REWEIGHT=1` the raw and reshaped tees are round and only the fit makes the point; ray-down cross-sections
  across the shoulder (foreign_cosmetics_tests "INFO SECTION", |x| 0.06 .. 0.15 per cm of z) show Skate 3's female undershirt
  (shortsleeve_tshirt_medium_inner_female) there is only a front panel whose top rim is at y 1.485, z 0: every point of the top behind
  that rim, within reach, took the rim triangle's half-space for "inside" and was pushed the most a pass allows (2 cm). Now a piece whose
  nearest spot to a point is on its rim (an edge no other triangle shares, or a corner on one) does not push it (`on_open_edge`); the
  fitted shoulder line equals the reshaped one ("INFO FITSTEP"), and "INFO ARM" moved by one point on two tops (both fewer). This covers Skate 3's neck flap, the pale patches at the collar,
  the jeans' back pockets through a Skate 2 tee's hem. Skate 1 tops ask for no undershirt (user: "just turn off the undershirt it doesnt need it").
  `add_scalp_layer` (OFF by default; HOST diagnostic `SKATE3_SKATE1_SCALP=1`): Skate 1 drew sparse strand cards over a hairline painted on its heads;
  Skate 3's head has none, so a band of forehead shows under a Skate 1 cut. NOT SOLVED: every version below drew as dark fragments or slivers across
  the forehead in the game (hidden-run close-ups, 2026-12-01), worse than the band, so the band stays. The layer is made per hair model from the bare
  `head_mesh`; the head the skater wears (its face sliders, the head variant) is not that, and the layer sits in the strands' shadow. Next: make it
  when the skater is put together (`CasLiveSkater::build`), from the head worn, morphed. The last version:
  the layer is Skate 3's own scalp under the hair, following the head's morph targets by name: each head triangle above the ears whose outward ray meets a strand card within 8 cm (Skate 1's
  fringes stand 3-6 cm off the head), or with a hair point within 2 cm, copied 2.5 mm out along the head's normals, skinned as the nearest hair point,
  both UV sets on one texel of solid strands in the cut's own map (`skate1_scalp_uv`: the middle of its largest opaque patch, the grey nearest the
  strands' mean; Skate 3's hair programs read the cut-out through TEXCOORD_1, so the second UVs must move too): the layer Skate 1 had painted (user
  picked it: "1 if it's closer to the game"). Earlier versions: a corner of the map painted solid (the cards that use that corner showed as dark
  squares around an afro); the cards lying on the head copied onto it (the front, where the cards stand off the head, stayed bare). A Skate 1 belt sits at Skate 1's waist and Skate 3's jeans can hide it (user: fine,
  "I believe that's how it would be in skate 1").
- H (pictures of Skate 1's items; user 2026-12-01: "render the icons for the skate 1 items using the existing render thing for cosmetics, make sure the graphics
  overhaul is off", then "I'm ok with packing these icons directly into the exe ... we're not distributeding actual skate 1 IP just a image of what it looks like
  in-game, so ye put it in the repo"). Skate 1's disc has no pictures for its clothes. Its tops, pants, hats, glasses, shoes and decks (1,620 pictures) were
  taken with the game's cosmetic picture tool (`--cosmetic-thumbnail` + `--cosmetic-thumbnail-retail <names>`, Graphics Overhaul off, the frame cap off: a hidden
  window counts as background, 30 fps) and kept as 128 px PNGs in `assets/art/skate1_cas_icons` (`tools/render_skate1_icons.py` takes them again). The exe
  packs them as `RCDATA` resources `S1_<model>_<variant>` (`tools/deck_viewer/CMakeLists.txt`), and `load_foreign_cosmetic_thumbnail` shows the one named by
  the picture path's tail (`decode_image_resource`, WIC from memory) before falling back to the diffuse map. Belts, wrist items, trucks and wheels keep the
  diffuse-map picture (the tool frames them on nothing useful).
- H (items Skate 3 has no list for; user 2026-12-01: "if a skate 1/2 thing isn't in skate 3 like I think skate 1 has belts put a new category together where U
  think it makes sense like belts in accessories"): Skate 1's belts (6 models) are offered in a new **Belts** list in the Accessories menu (after Rings): Skate 3's
  part table has the Belt slot (PARTSLOT 19) and no menu for it, so the list is a HOST option (kOptions 121 "#Belts", filter `f_belts`, the legs' camera), the slot
  nullable (a Remove Item entry), recolourable (colour slot 21, `belt_colour_slot`: the colour rows, hex tint) and saved with the skater (SKATER.P holds the slot).
  Everything else Skate 2 / Skate 1 have maps onto an existing Skate 3 list; their hair and body skins are the ones not offered. Checked in a hidden run: the list
  (title, the six belts by their texture, Remove Item, Y Filter) and a belt built into the skater (CAS_PARTS built 9 parts); a Skate 1 belt sits at Skate 1's waist,
  so Skate 3's thicker jeans can hide it (not seen on the skater in that run).
- H (men's legs): Skate 3's male legs are "knee" / "thigh" and the "... down" ones the women's; a man's short pants of Skate 2 / Skate 1 name the male ones
  (`add_foreign_parts`), else the legs vanish below the shorts.
- Checked (hidden runs, `--hidden --mute-audio`, scratch profile): the Y popup (rows, A / left-right, live lists, last source stays on), Skate 2 tee, cap, shoes,
  glasses, deck, Skate 1 tee, shorts, wrist watch; a Skate 2 cap saved with Finish and read back from SKATER.P; Edit Clothing (colour rows, hex tint) on a foreign
  item; Skate 2 necklace list (pictures, names, multi-select strip with Y Filter). `skate3_foreign_cosmetics_tests`: every merged part file and texture is in the
  archive, a part of every slot reads, Skate 1's and Skate 2's joints are in Skate 3's skeleton (board parts: their own).
- H (cached builds): a skater built with a Skate 2 / Skate 1 item is stamped (`<skater>.cosmetics.txt`, `custom_cosmetics_build_stamp`: the item's id and
  `foreign_cosmetics_build_version`), so the caches (the saved skater, setups, teammates, demos) are built again when the rules above change; a build with no
  stamp whose profile names a foreign item was made before the stamp and is built again too.
- H (the body base; user 2026-12-01: "allow in the body mods section to pick which body base you want skate 1 2 or 3"): Body Mods > Body Shape has a
  first row **Body** (HOST option 122, a selector: Skate 3 / Skate 2 / Skate 1, the games set up that have a body of the skater's gender; Skate 1 has no
  women). The body's game is its head's (`CasSession::body`, saved with the skater as its head: SKATER.P, setups and the online profile carry it). The other
  games' body skins are merged but never listed (`ForeignMergeStats::body`): Skate 2's arms, legs, heads, eyes, bare torsos (Skate 3's words already, its
  male legs renamed knee / thigh as Skate 3's); Skate 1's arms (shoulder / bicep / wrist cut), legs (thigh, calf), its one head (1160 baked faces: eight
  tones, eight beards, four beard and five hair colours) and its bare torso (with the shoulder-down arms). Skate 1's words (`normalise_skate1`): SkinTone
  `s1:tone<N>`; its beards are Skate 3's eight facial hair styles (RECOVERED, Skate 1 source CACBeardSelectorInfo: Stubble, SoulPatch, Magnum, Handlebar,
  Goatee, Full, BillyGoat, None = stubble, soul patch, stache, handle bar, goatee, full beard, billy goat, clean shaven); hair colour 0 blonde, 1 / 2 brown,
  3 black (RECOVERED: the colour words of its cachair_ materials of each hairColor; PROVISIONAL that the beard colours run the same way); one brow style.
  `set_body` puts on that game's head nearest the one worn (`body_head`: the tone, the hairline the hair asks for in the hair colour, the beard and its
  colour, the brows; `Assembler::closest_rostral` scores them where no head matches every field). Every body pick of the Assembler stays in the head's game
  (`Assembler::body`: heads, arms for the top, legs for the pants, eyes, a bare torso); without it a Skate 2 head of the same words could be "the last head
  that matches" a Skate 3 skater's. Skate 1: the tone comes from the skin colour (`skate1_tone`: its place between the lightest and darkest skin preset,
  0 cauc_light .. 7 african_dark), no eyes part (its head carries them: Skate 1's record has 14 slots and no eyes), arms / legs of any body type and no
  socked legs (the socks come off). The built skater (`CasLiveSkater`): a Skate 1 part is bound with Skate 3's joints (`skate3_binds`: its own inverse
  binds turn the arm twist joints up to 180 degrees apart, foreign_cosmetics_tests "INFO BIND"; the parts compose in slot order and a Skate 1 body's arms
  come first). Skate 1's skins keep the cloth program its parts take (Skate 3's `skin` / `face` programs drew them near white) and are tinted with the
  skin colour's hue at one brightness (luminance 0.72; RECOVERED: Skate 1's characterskin.psh multiplies its pale maps by a `diffuse_tint`; the tone map
  gives the lightness, so a dark tone is not darkened twice). They take Skate 3's targets of the same cut (`transfer_all_morphs`: the face sliders from
  head_mesh, Body Shape from the arms / legs / undershirt), and the shape those make at the sliders' defaults is taken back out of the base (Skate 3's
  neutral face is made of its targets part-way in; added onto Skate 1's head it pulled the face). Skate 3's and Skate 2's hair and hats are brought down
  to a Skate 1 skull (`fit_headwear_to_skate1`); tops are not fitted on a Skate 1 body (its chest is flatter). Online / Swap Skater: a
  player without that game sees the nearest Skate 3 head (`without_sources`: `body_head`; the arms, legs and eyes follow it in Correct; a skater built
  with Skate 1's body has no eyes part, so Skate 3's in the record's eye colour are put back: `eyes_in_colour`, also when `set_body` leaves Skate 1's), a
  Skate 2 game is sent a Skate 2 body as itself and a Skate 1 body as Skate 3's.
- Not done / known: a saved skater whose game is gone wears the slot's default part (code in `CasSession::ensure_loaded`, not run in the game: Skate 2 is
  also found beside the game's folders); for a body of that game the default head (its face choices are in the other game's parts).

## Marquee items (HOST, 2026-12-02; user: "your gonna add all of marquee from skate 3 too ... this will include rendering the photos for these ... we will be adding the custom shi like the cigerettes and backpacks")

Every marquee character's clothes and props (the pros, Cuz, Seb, Mike, Sammy, Coach Frank, the ai_skater challenge characters ...) are Edit Skater
items of a fifth source, **Marquee** (`CosmeticSource::marquee` = 4, key `marquee`, the Y filter's fifth row, badge "MQ", the DLC status row). Code:
`open_marquee_cas` / `marquee_item_name` (assets/src/foreign_cosmetics.cpp), `CasLiveSkater::marquee_rebind` (tools/deck_viewer/cas_live_skater.hpp),
the Props row (create_skater.cpp option 123). Test: `skate3_foreign_cosmetics_tests` (synthetic marker / name checks; the data test's marquee block).

- R (the bytes): Skate 3's own `data/content/marquee.big`, read in place: the recipes `data/content/recipe/marquee/<name>.xml` (the cas_db schema, no `<ud>`
  attributes), the parts `data/content/marquee/model/<recipe>/<slot>/0x<arena>.rx2`, the textures `data/content/marquee/texture/0x<id>.rx2` (some in
  createacharacter.big). A `<pro>_prop` recipe repeats his clothes and adds a prop. The characters' bodies bind within 1 cm of Skate 3's male
  (SKATE3_MARQUEE_SURVEY), their face rigs 2 - 5 cm apart. 3 ai_skater recipes are women (their Arm / Leg / Rostral names say "female").
- H (the merge): 303 items of 63 characters (104 repeats by slot + diffuse texture, and items whose material Skate 3 already lists, left out). Left out:
  the scene props `z_*`, `dem_bones*` (the skeleton character), `security_*`, and **z_legend** = Isaac Clarke, the Dead Space cheat character
  (cheat_codes.cpp kDeadSpaceToo): its "backpack" (InnerTorso) is his suit's spine, its "backpack1" a flat teal quad over the face. Slots: Torso /
  OuterTorso -> OuterTorso (TopType from the name: hoody, jacket, sweater, buttonshirt, ls_tshirt, tshirt; ArmModelRequired = Skate 3's arm cut nearest
  the character's own arms' top), Pants (LegModelRequired: the nearest leg cut, the men's knee / thigh), Feet, Hat (HatType new era; a headband takes
  full hair), Hair (HairModelType full, its Style row named by the item), Glasses, WristItem, SkateBoard as they are; the marquee Jewellery (rings) ->
  Accessory (Skate 3's rings), Accessory -> Jewellery for the pendant, else Equipment (the props), Equipment -> Equipment. Gender: garments, hats and hair
  the character's; shoes and boards for both. Item names `#<Character> <Part>` (`marquee_item_name`: "Dan Drehobl Cigarette", "Mike Backpack",
  "Skater 03 Shirt"). Model ids carry the marker 0x534D ("SM") in the top 16 bits; online the source bit is 4 (a Skate 2 game has no marquee.big:
  `online_sources_text` / mask 6 for the Skate 2 look).
- H (**Props**, option 123, Accessories menu): the Equipment slot (multi-select like rings and necklaces): Andrew Reynolds Cell Phone, Attiba Jefferson DSLR
  Camera, Cuz Pop Can, Dan Drehobl Cigarette, Dennis Busenitz Coffee Cup, Giovanni Reda Video Camera, Josh Kalis Water Bottle, Lizard King Pen, Mike
  Backpack, Mike Crowbar, Sammy Piercing, Sammy Bolt Cutter, Seb Bullhorn, Shingo Accessory.
- H (on Skate 3's skeleton; user 2026-12-02: "The cigarette offset will need moving btw"): `marquee_rebind` moves every marquee part from its
  character's skeleton onto Skate 3's of the skater's gender (each point by its joints' bind moves blended by its weights, the authored T / B frame turned
  with it, then Skate 3's inverse binds). Drehobl's cigarette rides his lip joints (LEFTLOWERLIP / LOWERLIP / LEFTMOUTH, 1 - 2 cm in front of Skate 3's):
  it now sits at the corner of the skater's lips; and the skater's joint table takes a joint's bind from the first part (Equipment before Rostral), so a
  prop with his face binds bent the head's lips toward his.
- H (**the cigarette's smoke**, 2026-12-06; user: "make the cigerette model thats used in props always have a small smoke effect on it, use
  a billboard card looping texture so its performant, just find one on the internet"): one camera-facing card a frame at the cigarette's
  lit end, upright (the smoke rises), turned to the camera about the vertical, 20 x 50 cm, playing a looping flipbook at 24 fps through
  the retail particle pass (alpha blended, depth tested). The art: Unity Labs' CC0 "CandleSmoke01" flipbook (20 x 4 frames, a thin
  rising column that loops cleanly: frame 79 -> 0 differs no more than neighbours), `assets/art/fx/cigarette_smoke.png` (credits
  `assets/art/fx/README.md`), built into the exe (`fx_art_file`); lightened toward white and its alpha x 2.5 at load (the file is a sheer
  mid grey, alpha median 12 / 255: unchanged it vanished at play distance). The end: `DebugViewer::character_lip_prop_tip` finds, once
  per character model, the part whose every vertex rides a lip / mouth joint most (the uploaded model's material ids, not names: a CAS
  part's material is "Retail_<slot>"), its point farthest from those joints' bind positions (6.3 cm from LeftLowerLip on Skate 3's
  male), and returns it through the joint's current pose. Only the drawn player skater (not Call Skater / online puppets / Free Play
  pros: the `_prop` recipes' built model puts the cigarette on RIGHT_PROP, the hand). Main.cpp `cigarette_smoke`; diagnostic
  `SKATE3_LIP_PROP_TRACE=1` lists each part's lip share. Hidden check: the test folder's record.txt with `part Equipment
  534d024e704b62be 2c7f38170017301a` (the cigarette: marquee model / material), `--saved-skater`.
  Later the same day (user: "the smoke is too much need to be half as big also can we make it so the smoke being on a option in edit
  skater"): the card is 10 x 25 cm (half), and Edit Clothing of the Props cigarette (X on it in the Props list; `cac::is_smoking_prop`:
  Equipment model 534d024e704b62be) ends with a **Smoke** row (On / Off; left / right switch it, A confirms Edit Clothing like its other rows and leaves it as it is;
  option 130; it was 125 until Drifty's hair colour took 125). The choice is
  `cac::Record::smoke` (default On): record.txt has `smoke 0` only when it is off; the host text a Swap Skater setup carries keeps the
  line (host_overlay_text / apply_host_overlay), the profile save has no field for it. main.cpp draws the card only while
  `PauseMenuHost::cas_session().record.smoke`. Checked: cas_dlc_tests (a setup's Smoke Off swaps in and stays in record.txt, one
  without the line smokes); hidden runs in a throwaway packed folder with the cigarette in record.txt: "CIGARETTE_SMOKE card at ..."
  with the default, no card with `smoke 0`. Not run: the Edit Clothing row itself in a hidden Edit Skater session.
- H (**the Deerman's balaclava**, 2026-12-07; user: "deer man of the dark woods hair crashes/softlocks the game i suspect its cause its
  actually a mask so move it to props and fix its crashing"): the Deerman's marquee "Hair" component is a black knit balaclava
  (deerman_of_darkwoods__balaclarva, marquee_cloth, model 534da03d31ca7ca4 / material 2c7f381700090c82). R (the log): "CAS save failed:
  CAS part Hair: Retail_Hair requires TEXCOORD_1": it has no secondary UVs, which read_cas_part_geometry demands of a Hair part, so the
  saved skater fell back to the default one and Edit Skater's preview never finished building. Fixes:
  - foreign_cosmetics.cpp open_marquee_cas: a Hair component named *balac* / *mask* is a prop (Equipment, the Props list) with a
    MarqueeHead; an old record's Hair line for it now wears it as the prop (the part's slot decides).
  - cas_live_skater.hpp: a non-Skate 3 part reads its geometry with hair_uv2 off (zero secondary UVs, as Free Play's marquee build
    does): no foreign / marquee hair fails a skater again (the other 35 marquee haircuts all have the stream: foreign_cosmetics_tests).
  - Part::head_mask (an Equipment model with a MarqueeHead) -> corrected_record leaves the hair off while it is worn (the record keeps
    it: taking the mask off brings it back).
  - Fit: the Deerman's own "head" (his Rostral) is only the face under the mask (12 x 12 cm, the front alone: foreign_cosmetics_tests
    INFO MARQUEE MASK), so the hat fit from it stretched the mask x1.36 wide / x2.03 deep; and moved point by point by its face joints
    (the cigarette's way) it sat a few centimetres high, the eye holes over the brows. Now marquee_rebind(rigid_head) puts every point
    on the Head joint, moved by that joint's bind move alone, and the fit runs from Skate 3's own head (no reshaping, only the push-out
    where the skater's head would come through).
  Checked (throwaway packed folder, the clone's record.txt + the mask): the skater builds, the Free Play picker's front view shows the
  mask as on the Deerman (eye / mouth holes on the eyes / mouth, no hair); an old record with the mask on its Hair line builds with
  it as the prop. Edit Skater (hidden run: Merchandise > Accessories > Props, the grid's fifth entry, A): "Deerman Balaclava" ticks on,
  the skater wears it with no hair, no hang. Its picture (user: "have u rendered a thumb for it too"): it had none (its render had
  failed with the skater build), so the grid showed its plain texture; rendered alone like the other props (tools/render_skate1_icons.py
  --set marquee --names deerman_of_darkwoods__balaclarva_deermanbalaclarvamat --only-slots Equipment,Accessory,Jewellery,WristItem,
  Glasses) into assets/art/marquee_cas_icons (MQ_ resource). Its name reads "Balaclava" (marquee.big spells it "balaclarva").
- R / I (the hand props): the phone, cameras, can, cup, bottle, pen, crowbar, bolt cutter and horn are skinned to the skater rig's root prop joint
  RIGHT_PROP (bound at the origin; MarqueeSkeletonPres.abin lists LEFT_PROP / RIGHT_PROP, no clips). Skate 3's skater has no such joint (they sat on
  the floor: "nothing drawn"). They ride the right hand with the grip TU3's own clips give that joint in the hand's frame: `skate3_clip_bank_list
  PedestrianSkeletonPres.abin --hold PEDESTRIAN_RIG_TPOSE RIGHTHAND RIGHTHANDPROP <clip>` (first frame, the prop channel as a model-space placement
  as the sign-up characters do, CHALLENGE_SIGNUP_CHARACTERS.md 4): the cameras PHOT_STAND_IDLE_N_0_CYC's (10.3 cm along the hand), the rest
  IP_WNDR_STNDWHORN_IDLE1_0_CYC's (Seb's horn, 7.8 cm). The pedestrians' own NPC_CARRY_* clips carry the channel hand-relative instead (7.5 cm along
  the hand, no turn: the "chain" row). INFERRED that one grip suits the other props; pictured, they sit in the hand.
- R / H (the decks): a marquee board is ONE mesh (deck, trucks, wheels) on one atlas (grip band, graphic band, ply, then trucks and
  wheels; shader marquee_skin_skateboard, like Skate 3's own "skateboard" deck). Every skater rides the stock board's mesh (the default
  recipe's deck, trucks and wheels) and Edit Skater only gives it the picked deck's maps (debug_viewer rebuild_live_upload), so the atlas
  read with Skate 3's deck UVs (top half grip, bottom half graphic, a ply strip at the right) was a jumble of grip, graphic and baseplate.
  `assets::marquee_deck_texture` lays the atlas out as Skate 3's deck map: each texel of Skate 3's deck "skateboard" takes the atlas at
  the same spot of the marquee deck (its points on SKATEBOARD_ROOT; s along, t across, each deck's own bounds), the grip from the top
  lying face there, the underside from the next one down (the decks are not wound one way, and a marquee deck carries its baseplates
  under it), the edge from the nearest standing face; a deck whose underside's u runs the other way along the deck than Skate 3's is
  read turned 180 degrees (ai_skater_02's ZERO came out upside down). The normal map is Skate 3's deck's. The trucks and wheels stay the
  ones picked. SKATE3_DECK_DEBUG=1 prints the runs; the data test's INFO MARQUEE BOARD, SKATE3_MARQUEE_BOARD_DUMP=<folder> writes atlases
  and laid maps as PPM.
- H (pictures): Skate 3 has none for them. 128 px PNGs in `assets/art/marquee_cas_icons` (resources `MQ_<name>`, tools/deck_viewer/CMakeLists.txt),
  rendered by the game's own picture tool: `tools/render_skate1_icons.py --set marquee` with the names the data test writes
  (SKATE3_MARQUEE_PICTURES=<prefix>: `_worn` tops / pants / shoes / hats on the skater, `_alone` props / rings / wrist items / the pendant / glasses with
  `--only-slots Equipment,Accessory,Jewellery,WristItem,Glasses` (SKATE3_CAS_ONLY_SLOTS), `_boards`). Hair has none (its Style row names it).
  An item drawn alone is grown about its middle to some 35 cm across (at most x12; `CasLiveSkater::grown_for_picture`): in the standing
  shot a ring is ~10 pixels, blown up to the picture a blur; its middle is that of the points on its main joint, and a piece far from it
  (Big Black's ring's 14 points on the head) is left out. The decks' pictures show the laid-out map on the stock board.
  `--cosmetic-thumbnail-retail` is replaced, not appended, when the set reloads (a woman's item switches the gender and the command line is read again:
  appending made two board names run for 2 hours). The women's items are rendered as their own run with `--prime` (the run starts as
  a man; the first woman's item switches the gender and its picture showed the man in his tank top: that first picture is thrown
  away); the picture tool also restarts its settling wait 3 s after a gender reload (`CosmeticPreview::reloaded_at`).
- H (hats and hair on Skate 3's head; user 2026-12-02: "stuff doesn't fit especially like hats"; then of the trucker, the flat cap and
  the fedora "these three look wrong"): each marquee hat / cut was made over its own character's head (every pro has his own head mesh;
  the item's `MarqueeHead` attribute names its recipe's Rostral part). As made, eight caps sat 7 - 17 mm inside Skate 3's head at the
  crown (data test INFO MARQUEE HATS) and the skater's forehead came through the front of others. `assets::fit_marquee_headwear`
  (cas_live_skater.hpp, Hat and Hair, on a Skate 3 body): the part moves as one piece by how the skulls' top 12 cm differ (width,
  depth, crown height), then where it covers the skull (its points over the top 10 cm, above the ears, within 3 cm) it is pushed out
  until 5 mm clear (Skate 3's tightest cap leaves 5 mm over the crown for the hat hair, its caps 5 - 16 mm), each short point's push
  spread over the part by a 3 cm bell so the brims stay straight; against `skate3_head_worn` (head_mesh / female_thin_head with the face
  targets at the sliders' defaults). Tried and dropped: point-by-point retarget_garment + push_outside (the brims bent and crumpled),
  growing the whole hat about the skull (the trucker, flat cap and fedora stood tall and wide; growth was also driven by the ears).
  SKATE3_NO_HEAD_FIT=1: without it. Then (user's list of eight, 2026-12-02: Attiba "clipping", the LOW CARD trucker "too big", Reda's
  flat cap "too large") the part first moves as one piece (never grown, 1 cm at most) toward where its short points want to be, the
  clearance is 5 mm over the crown easing to 2 mm at the band (Skate 3's caps hug the forehead), and a part standing off the skull more
  than Skate 3's caps do (their median 1.5 cm over the top 10 cm, 1.0 - 1.9: data test INFO MARQUEE HATS; the trucker 2.3) is shrunk
  evenly to 1.5 cm and settled again.
- H (tops of several layers, the same list: "clipping top of the chest", "small clipping of undershirt", Navarette's and Gallant's
  "doesnt need undershirt"): no Skate 3 undershirt is drawn under a marquee top (it asks for none); the white is the character's own
  tee inside the same mesh. fit_garment pushed every point to one 3 mm shell over the body and the tee and the jacket's lining came to
  lie on one another (Navarette's lining showed through his tee as a grey print). `assets::fit_garment_layered`: the fit made on a copy,
  each point then moved by the moves near it (2 cm bell), so a layer over a pushed one goes out with it; in the hem's lowest 8 cm each
  point takes at least its own push (averaged there, the jeans came through Lizard King's raglan hem). `assets::drop_hidden_layers`
  (before the fit): the map's islands (Gallant's tee is sewn to the hoodie by position, its own island in the map), each one's points
  looked at straight out from the body: an island 85 % under others and not at the hem (the inside of a hem's fold is hidden too:
  taken, the hem went see-through), or a band of an under layer hanging out below the main layer's hem (at most 12 cm tall, 1 cm or
  more lower, inside it: Gallant's and Mark Appleyard's white strips) loses its triangles; open jackets keep their tees. The head's
  neck flap is trimmed where a marquee top covers it (specks of it came through the collars). SKATE3_LAYER_DEBUG=1: the islands.
- H (shorts, "shorts knees clip"): Jason Dill's shorts have no hole (data test INFO MARQUEE OPEN: open edges only at the waist); they
  bent at the knee as his own legs did and Skate 3's knee came through. Men's marquee pants that ask for a leg cut are kept outside
  Skate 3's legs of that cut (fit_garment_layered) and take the legs' skin weights near them (transfer_skin_weights), as Skate 2 / 1
  sleeves take the arms'. (Cut away under the shorts instead, the shorts showed holes where they had turned inside out.)
- I (loose garments): `assets::measure_garment_excess` (data test INFO MARQUEE LOOSE): a garment's outline over the body's middle
  against Skate 3's bare torso ("wholetorso"; the first InnerTorso is only a front panel) or a pair of its jeans: Skate 3's men's tops
  2.4 cm past it on median (loosest 6.1), its pants 1.7 (3.0); Big Black's tee 12.4 and jeans 10.5 (made for his body), a few pants
  3.1 - 3.8. A narrowing toward Skate 3's loosest was tried and taken out (his tee kept its width, his jeans came out pinched, pockets of
  the near ones squeezed); whether to bring his clothes to a normal fit is the user's call.
- R + P (Mike's backpack; user 2026-12-02: "a bug from retail with this backpack but fix it in ours", "how it looks shiny", "do the
  strap too"): R: its part file runs "default_skin" and its cas_db material is Mike's arm material (shader marquee_skin_light, an
  environment map, a 16 x 16 specular, a diffuse atlas shared with his arms, alpha 255): the skin program on a nylon bag, shiny in the
  original game too; every other cloth prop runs "default_cloth" (data test INFO MARQUEE VARIANT / MATERIAL). P: drawn with
  "default_cloth", no environment map, its gloss (the diffuse alpha) Skate 3's cloth average 34, and its normal map repacked: it is an
  RGB one (mean 128 127 251, alpha 255) and the cloth program reads Skate 3's packing (y in green, x in alpha), so drawn as it was every
  normal leant one way (user: "it still looks off rendered ... like normals"); repacked as Skate 1's maps are (skate1_normal_to_skate3). R: its strap (one loop round the left
  shoulder, the pieces weighted to LEFTSHOULDER) stood a median 6.8 cm off Skate 3's male undershirt, the bag 6 cm behind its back (INFO
  MARQUEE ISLAND): made round Mike's own top. P: `assets::fit_marquee_backpack` when the skater is put together (cas_live_skater build():
  the top worn, the undershirt under an open one, the arms; by bag + those parts): the bag and the tools in it moved as one to 12 mm off
  the back, the strap wrapped to 6 mm off what is worn (its inner face, moves smoothed over 2.5 cm, faded near the bag), its points
  reweighted to the body under them, the bag given the top's body-shape targets. On a woman in a tee the strap went from 34 to 13 mm off
  on median, the bag from 22 to 12 mm; posed (the picture pose, exported), the strap's points stand 1 - 2.5 cm off the tee and arm
  vertices. HOST diagnostics SKATE3_NO_BACKPACK_FIT=1, SKATE3_PREVIEW_GENDER=male|female.
- P (user 2026-12-02: "make wrist items available for multiselect"): Wrist Items is a multi-select list too (multi_slot), as rings,
  necklaces and props: a wristband on each wrist, a watch with them.
- P (item codes, user 2026-12-02): with the launcher's developer mode the game gets `--developer-mode`; over an item list Edit Skater
  shows a Ctrl+C keycap at the top left and Ctrl+C copies the highlighted item's code (not the worn one): `0x<model>:0x<variant>`, what a
  custom cosmetics pack's `model` and the Cosmetic Builder's Model box take (research/modding/CUSTOM_COSMETICS.md "Marquee props and item
  codes"); the aliases `cigarette` and `backpack` name the two props.
- Not done / known: marquee hair has no hat-hair twin (it is pressed in under the hat instead: "A marquee cut under a hat" below); LEFT_PROP has no item; a man's prop on a woman sits in her hand by her bind
  (not pictured); the props do not animate (no TU3 clip holds them on the riding skater).

## A marquee cut under a hat (HOST, 2026-12-21; user: "is it possible to use the same deforming target the backpack uses to stick the mesh
to the body to get like the skate 1/2 MQ hair to always go under the hat", then "build it")

- Before: a marquee cut has no hat cut (HairModelType full, its own HairStyle), so under a hat that asks for hat hair Correct's
  GetHairModelByStyle fell back to the first hair part: the skater lost the cut. Skate 2's cuts have their own hat cuts and Skate 1's
  pairs (cachair_ / cachathair_) likewise; unchanged.
- Now (create_skater.cpp CorrectHair) a marquee cut stays under such a hat, and the live skater presses it in under the hat as worn
  (cas_live_skater.hpp after the backpack fit; `assets::fit_hair_under_hat`, by hair + hat + head; SKATE3_NO_HAT_HAIR_FIT=1: as it
  is). Not the backpack's way (that wraps a strap along the body's normals and takes the body's weights and targets): the hair already
  rides the head's joints and targets, so only its shape changes. Directions from the skull's middle (9 cm under its crown) in 5 degree
  bins; in each the hat's inside radius (its triangles sampled every 1.5 mm, the nearest; a snapback's opening filled from the crown
  above and the strap below) and the skull's outside. Where the hat covers, the hair between the skull (2 mm off) and its furthest point
  is squeezed along the direction into the room under the hat less 4 mm, so its layers keep their order. Over the hat's lowest three
  bins (15 degrees: its band) the squeeze fades in from none at the edge, and under the band the cut is as it is (user, of a fringe
  pressed flat under a beanie's band with skin bare under it: "by the edge smooth it through it doesn't matter if it clips a little
  just along as it's clipping on the underside"; an ease UNDER the band, tried first, pulled the fringe up and left the skin bare).
  A point is never left past its own bin's room over the band (a fedora's pinched crown, a helmet's vents: specks came through).
  Headbands (RequiresHairModelType full) are untouched; hats that ask for no hair (none: Skate 3's folded and bobble beanies among
  them) still take the cut off, as retail does for its own cuts. SKATE3_HAT_HAIR_EDGE=<bins>: another fade (HOST diagnostic).
- Checked: foreign_cosmetics_tests (a ball head, a cap with an opening, a 13 cm hair shell: 3104 points outside the cap before, 485
  after, all in the band's fade; over the band and in the opening at 9.6 cm; nothing under the band moved). Pictures (the cosmetic picture tool with the new HOST
  diagnostics SKATE3_PREVIEW_HAT=<picture name> and SKATE3_PREVIEW_LIST=1): the 33 men's and 2 women's marquee cuts under Skate 3's
  fitted cap, backward cap, New Era, beanies, bucket hat, helmet, fedora, five panel, castro cap, a Skate 2 cap and three marquee hats,
  front and back (session notes). The picture tool now waits for a shader set to finish compiling before it takes a picture (user:
  "its cause the shader aint compiled"): before, a first run drew the hair flat and faint.

## A top off: the bare torso of the skater's gender (HOST, 2026-12-03; user: "taking your shirt off when female puts the male arms on")

- R (data test cas_dlc "topless"): the bare torsos (`arms_female_wholetorso_female`, `male_arms_wholetorso_male`, IsSkinned) are whole-torso
  meshes with the arms; they name no ArmModelRequired, so Correct gives no arms part with one (a woman's or a man's). RemovePart's stand-in
  (CreateSkaterScreen::bare_torso_part, CasSession::bare_torso, the custom tops' skin line) took the first bare torso of the gender of the
  ARMS part in the record.
- P: they take the skater's gender (record.male); Correct also swaps a bare torso of the other gender (a record saved so) for the skater's
  own. Checked: a woman's tee off, a jacket over an undershirt off, the Skate 2 body, a man's arms left in her record, a man's bare torso in
  her record, going into the game: all her own whole torso. NOT reproduced: the male arms the user saw (default Remove Item, the ce_women
  Crop style then Remove Item, the tattoo flow all gave her own); asked the user for the steps.

## Several tattoos, Custom Tattoos, no scale limit (HOST, 2026-12-03; user: "allow multi tattoo, like I can with cosmetics, also allow a person while on tattoo editor to just be able to drag a png in and it then be a tattoo you can use that shows up in the list, remove the scale limit too that skate 3 has")

- Record: retail keeps ONE tattoo per zone (stamp key 3 / 4, `locations` / `placements` [1] / [2]; SKATER.P holds only that). The port
  keeps that one as the zone's own (the one the adjust screen moves live through FrameParams::cas_graphics) and the others in
  `Record::tattoos` {zone, location, placement, path, material}, saved as record.txt `tattoo` lines (kept on load while the txt's
  stamp of that zone is the save's). Swap Skater setups carry the SKATER.P record only (no other tattoos, as no ring extras).
- Flow: the region menu no longer asks ID_CAC_*_TATTOO_CHANGE_CONFIRMATION and no longer moves the zone's tattoo there: the region is
  remembered (FeState::tattoo_location). The tattoo list toggles like the ring lists: A on one not worn at that region puts it on (the
  zone's own joins the others; the new one takes the zone's slot) and opens its adjust screen; A on one worn there takes it off (a
  zone whose own went takes the last of its others back into the slot); the remove entry takes off every tattoo at the region; X
  (Adjust) brings a worn one back into the slot and opens its adjust screen. The tattoo grid's tiles have no status icon (the movie
  asks CAC_GetInfoPanelType for the highlighted entry only), so a worn one is not ticked. A in the adjust screen returns to the list;
  Tattoo Categories now has B Back (retail: none, a tattoo had to be picked or removed to leave), which puts the shirt / pants back.
- Custom Tattoos: the last tattoo category (option 124) lists the player's pictures (the Custom Logos folder, `custom-graphics/`; no
  videos). A PNG / JPG dropped on the window while the tattoo screens are open is imported as for Custom Logos and the Custom Tattoos
  list opens on it ("Added X to Custom Tattoos."). Test aid: `--menu-input "F:drop=<file>"`.
- Scale: the tattoo adjust screens skip retail's max-15 scale and the StampUVConstraint fit (Custom Logos' Unlimited path).
- Drawing: the profile text gives the zone's other tattoos as stamp lines of the same part BEFORE the zone's own (a reader takes the
  last line of a part as its stamp and earlier lines of the same tattoo zone as others; an older build, online, keeps the zone's own).
  CasLiveSkater bakes the others into the part's tattoo chart (assets::cas_tattoo_chart, the second-UV square, map kind 16 -> bank
  word 15): cacstamp_skin multiplies the skin by lerp(1, decal.rgb, decal.a), so the chart is the others' ink multiplier (white = none)
  and map.frag's i_decal fetch (s3_decal_grad / _lod, bridged by tools/generate_character_shader.py) returns the stamp's multiplier
  times the chart's. The player's own pictures among them also get the colour fix the zone's own picture gets (word 13 path): their
  colours over one another (map kind 17 -> bank word 19), laid over the lit result at its brightness.

## Eyebrow colour and more facial hair (HOST, 2026-12-07; user: "make it so eyebrows have there own colour picker for and make more extensive facial hair types port the ones from skate 1 and 2 and also add goatees")

How the games do it (RECOVERED from the three cas_db files and their textures): there is no beard or brow part. Each head (Rostral)
material is one 512 x 512 diffuse map per skin tone x FacialHairStyle x colour x EyebrowStyle x colour. All three games have the same eight
facial hair words (clean shaven, stubble, soul patch, stache, handle bar, goatee, full beard, billy goat) with different drawings.

- **Getting the hair** (assets/src/face_hair.cpp): a black bearded light head against the clean shaven one gives the hair's coverage.
  Skate 2's face layout is Skate 3's; Skate 1's is brought over by a thin plate spline through 19 face landmarks (PROVISIONAL, by eye).
  Everything is read from the player's own games at run time; nothing is converted or shipped.
- **Styles**: 10 new ones cut from Skate 3's own beard with outlines (7 goatees, a chin strap, two chops), 7 from Skate 2, 7 from Skate 1.
  A game's seven are listed only when that game is set up. Men on the Skate 3 body only; worn on the clean shaven head.
- **Pencil Stache Goatee** (2026-12-11, user: "make this beard" with a reference photo): an 11th cut style, `new_pencil_goatee`: a pencil
  moustache thinning and dipping at the corners, a small soul patch with a gap, a rounded band along the chin's lower curve and a little
  under it. Head map rows (seen in game): the chin's front is ~295..335, below ~345 is under the chin. No thumbnail (the row is text).
- **Brows**: with a colour picked, the painted brows are taken out (men: Skate 3's browless heads; women have none, so the six styles are
  compared and each column filled from the skin around it) and the same brow style is drawn again in the colour.
- **Drawing**: through i_decal of TU3's face program cac_face_defaultPS (RECOVERED, listing 12 / 20 / 22 / 23: mix(diffuse^2 x skin colour,
  decal.rgb, decal.a x i_params.z), on the diffuse UVs), which nothing else binds on a face. It comes after the skin colour, so a colour does not change with the skin. Brightness of a colour: kShine (PROVISIONAL).
- **Menu**: Brow gets the hair presets (option 125) and the Colour sliders. With nothing picked the brows are retail's, following the hair
  colour. The sliders commit every 12 ticks there (each step rebuilds the head).
- **Beard colour** (2026-12-10, user: "the eyebrow and beard thing are meant to be seperate from the hair in color they currently are not";
  before, beards always took the hair colour): Facial Hair gets the hair presets (option 132), the Colour sliders and the Colour Code on
  Skate 3's heads (men). A new style takes it as its colour. One of the game's eight (a head painted with it) is drawn as the brows are:
  the same head clean shaven under it (the maps agree texel for texel outside the hair: skate3_foreign_cosmetics_tests checks that every
  bearded head has that twin), the style's hair (`art`, Skate 3's black beard against the clean shaven head) drawn again in the colour;
  the head keeps its own normal and specular maps (the beard's). With nothing picked the beard follows the hair, as in TU3.
- **Hair colour leaves them alone** (same request): picking a hair colour in Edit Skater (the colour row, the sliders, a typed code) first
  gives brows and a beard that still follow the hair the hair's colour so far as their own (`CasSession::keep_face_colours`), so they look
  the same afterwards. Skate 3's heads only. A face preset (Presets) still sets the hair with brows / beard that follow it.
- **Record**: colour slot 22 = the brow colour, 23 = the style's id, 26 = the beard colour; saved, undone and kept in saved setups as the
  other host colours are.
- **Profile text / online**: `tint FaceBrow`, `tint FaceHair_<style id>` (in the beard colour) and `tint FaceBeard` (the game's beard in
  its own colour) lines. Tints of slots no part has pass every build's checked_profile_text, so an older build shows the skater without
  them (INFERRED from that code, not seen with two games): there a game beard is in the hair colour.
- Check: skate3_foreign_cosmetics_tests (`SKATE3_FACE_HAIR_SHEET=<out.pam>` draws every style on a light and a dark head).

## Griptape colour and graphic (HOST, 2026-12-07; user: "a colour picker exclusively for the griptape and also a graphics picker", then "i just want the same stuff from the clothing graphics dropper including drop in pngs")

Edit Skater > Merchandise > Skateboards > Griptape (menu 38, options 126..129): the colour row, the Colour sliders and code (116..119), Add
Graphic, Remove Graphic. The skater is turned round and the camera moved .48 m sideways (`CasSession::camera_pan`): the board is held with
its underside to the front.

- **Where it is drawn** (assets/src/griptape.cpp): every skater rides Skate 3's deck mesh with the picked deck's map on it, so one set of
  texels (`deck_grip_texels`, from that mesh's faces) is the grip of every deck. The deck's diffuse map (kind 5; a PBR pack deck's base
  colour, kind 12) is enlarged to at least 1024 a side and painted on the CPU: the colour, the picture over it, the eight bolt heads over
  both. The map's alpha (gloss) is kept. The rim's up-facing bevel reads the ply strips (u > .905) and is left out.
- **The tape's own shading** (2026-12-10, user: "colored griptape has no scratches"): the colour and the picture take the deck's own grip
  texel's lightness against the grip's median (`tape_median`, every second texel of the grip): darker scales the colour down (grain,
  dirt), lighter moves it towards white by (t - median) / (255 - median) (a scuff shows pale on any colour; scaling up would clip a light
  tape and only brighten a red one). Skate 3's decks carry grain and some carry worn patches round the trucks; before, a colour replaced
  them with an even made-up grain. A red grip's average stays the pick's (204,25,25 -> 194,27,27 between the trucks).
- **A deck with its own colour** (the whole-item tint, bank word 14): baked into the painted map, the word left off. A grip with a colour of
  its own does not take the deck's. No grip look: nothing of this runs and the board is as before.
- **Graphics**: the clothes' own lists (Graphic Categories > Brand / Team / Custom Logos, with file drop, X Delete and Y Unlimited), known to be
  for the grip by menu 38 in the menu stack. Then menu 39, Graphic Adjust with the clothes' controls. Videos are refused. The size is free.
- **Record**: colour slot 24 = "#RRGGBB" (empty: the deck's own grip), 25 = `<material id or local-png:file>|turn|size|along|across`.
- **Live changes**: while a grip look is on, every change streams the painted map in place (`MaterialMapPatch::image`); the first one and the last one
  gone rebuild the board.
- **Profile text / online**: `tint GripColour`, `tint GripGraphic_<material id>` (placement in its numbers); these pass every build's
  checked_profile_text. The player's own picture is a `stamp_png` line, which is never sent: others see the grip without it.
- Check: skate3_griptape_tests (`SKATE3_GRIP_SHEET=<out.pam>`: plain and painted deck maps).

## Port

`assets/include/skate3/assets/create_skater.hpp`, `assets/src/create_skater.cpp`: PartDb, AttribDb, Record, CasSession and
CreateSkaterScreen (the FE state). HOST policy: every progression unlock is unlocked (there is no career save), so promo /
special packs stay hidden and the rest is available. The skater is assembled in place ("The skater from its parts" above).

## The held board's trucks (HOST, 2026-12-07; user: "truck falls to the side in edit skater it shouldnt")

- The skater sets (Edit Skater, Swap Skater, the Free Play / Call Skater pickers) draw the board in the hand from the board's
  physics bodies as they were when the set loaded (main.cpp `scene_board_rest`), turned onto the hand. board_skin_poses leans each
  truck by its axle (the two wheel bodies) against the deck; wheels that had not settled level leaned a truck for the whole visit,
  most with Loose trucks (the rig's lean gain). A held board has no ground to lean on: `DebugViewer::set_board_at_rest(true)` in the
  sets makes board_skin_poses draw the trucks as built (no lean, no compression). Riding is unchanged.
- Checked: Edit Skater with the "My version" profile (Loose trucks): the old build's lower truck leaned to the side, the new build's
  trucks are square to the deck; rendering_tests "A board at rest keeps its trucks as built"; ctest 247/247.

## Skate 2's trucker at Option 3 (HOST, 2026-12-08; user: "option 3 on some hats broken", "its male option 3 black hat")

- The Style row of a hat lists its wear-style group in Edit Skater's part order (the .recipe rows, then the other games'). Skate 2's
  truckers (eleven pictures, men's) run normal, 45 left, **45 right**, backward, pulled down: Option 3 is `trucker_cap_45right_male`.
  That one model is skinned to Skate 2's whole head rig, 53 joints (HeadEnd 381 points, Face 108, the rest on its eye, brow and hair
  joints), where every other Skate 2 cap (and its trucker's other four styles) hangs on Head alone. On Skate 3's head those joints do
  not stand where Skate 2's did: the cap was pulled up out of shape, the head showing through.
- Fix (`assets::hat_rigid_on_head`, cas_live_skater.hpp): every point of a Skate 2 Hat part goes onto its Head joint with its whole
  weight, keeping the bind-pose shape. Only that model changes (log: "572 points moved onto Head").
- Survey: `SKATE3_HAT_STYLES=1 skate3_foreign_cosmetics_tests <game data> <Skate 2 data>` lists every hat's Style options in Edit
  Skater's order with the hair cut each asks for; `SKATE3_HAT_MESHES=name,...` dumps those meshes (bounds, joints, heaviest joint per
  point). Skate 3's own Option 3s (its truckers' normal cap, New Era headphone, fitted caps) and Skate 2's New Era and fitted caps at
  45 degrees draw fine (pictures, and the user's skater turned round in Edit Skater).
- Also seen, not changed: the marquee pros' hair cuts have no "hat" cut, so under any hat their hair falls back to the first hair part
  (GetHairModelByStyle's fallback, as TU3).
- Checked: the picture tool on the Skate 2 trucker's five styles before / after (Option 3 stretched before, a cap at 45 degrees after;
  the others identical); foreign_cosmetics "hat_rigid_on_head".

## Edit Skater fixes of 2026-12-09 (branch `ce-bugs-dec09`)

User: "switching genderes resets trucks and wheels", "in edit skater pretty much all the time you can rotate the player, sometimes in
ours you cant", "in edit skater the preset colors gets stuck when selecting it seems to 3 at a time then get stuck".

- **Gender switch keeps the board (HOST).** TU3's switch (research/BUGFIX_NOV20.md 5) gives the other gender's InitializePlayer
  skater (GetDefaultPartID for every slot, the board too, truck / wheel 0.7) or the outfit stored in the closet. The board is not the
  skater's: `keep_board` (create_skater.cpp) puts back the deck, trucks and wheels (and their extras), colour slots 11 / 16 / 17, the
  griptape's colour and picture (24 / 25), the board graphic (stamp key 2, zone slot 3) and the truck / wheel feel, on both paths.
  Checked (hidden): Trucks set to Tight with red wheels, switched to female: the main menu still reads Tight, the red wheels stay.
- **The skater turns everywhere.** `CreateSkaterScreen::analog` applied LT / RT after three early returns: a Colour slider row
  (116..118), the mouse holding a slider, and `swapping()` (a part rebuild: every highlight in an item list). The turn now comes
  right after the ready / popup check. Not run with a pad: the scripted pad's triggers do not reach Edit Skater's analog input.
- **Preset colours no longer stick.** A preset picked for an item tinted whole is stored as its hex; `colour_index` matched a hex
  to the nearest preset by its UNCLAMPED colour, and a preset brighter than white in a channel (the clothing yellow, hex #FFFF4D)
  was nearer another preset (tan), so Right picked yellow again and again: red -> tan -> yellow, stuck (the logged steps:
  `1 -> 2 (was "#FFFF4D")`). Now the preset whose hex it is comes first, then the nearest on clamped colours; and with no swatch
  highlighted (an item tinted whole in its own colours, a slider colour) the first press goes to the nearest swatch, not one past
  it. Checked (hidden, the default tank top's Edit Clothing): red, tan, yellow, green ... black (all 10), the 11th press stays.
  Skin (7 presets) and hair (10) were never stuck: they stop at the row's end (clamped, as GetColourIndex's row is).

## Closet kept between runs (2026-12-10)

User: "switching genders now just sometimes resets the skater completely".

- Within one run the switch was right: a hidden run (the default male with a red cap, switched to female and back) gave the cap
  back. TU3 keeps the closet (CACRecord's two outfits, StoreCurrentOutfitInCloset 0x82DDF3A0 / SwitchToOutfit 0x82DDF428) IN THE
  SAVE, so the other gender's look comes back after a restart; the port kept CasSession::closet for the process only (the save's
  closet bytes are kept as read, not mapped) and Swap Skater cleared it. So the first switch of a run, or after a swap, gave
  InitializePlayer's new skater of that gender: the "sometimes".
- Now (HOST): save_record writes the player's other-gender outfit beside record_path (`closet-male.txt` / `closet-female.txt`,
  Record::save's own text format; the worn gender's file is removed, its outfit is the record) and ensure_loaded reads it back into
  the closet (CAS_CLOSET log line); a body part the file names that the run has not (a pack switched off) takes that gender's
  default part. swap_in removes the files with the in-memory closet. Teammate slots (cac_slot != 0) are left as they were.
- The save's own Closet bytes are still not mapped (a closet set by the retail game on the console is not read).
- Test: memcard_save_tests "closet".

### Still lost three ways (2026-12-14)

User: "it still fully resets your skater if you haven't been on the other gender for awhile and saved skaters still seems a bit
buggy". Read from the code (CasSession), not seen in a tester's files:

1. **Swap Skater dropped it.** `swap_in` emptied the closet and removed its files ("the last skater's other-gender outfit is not
   this one's"). Anyone who swaps a saved skater in lost the other gender's skater: the next switch was a new default one.
2. **Customize Teammate emptied it.** `switch_slot` clears the in-memory closet (a teammate has none) and, back at slot 0, left it
   empty; `save_closet` then REMOVED the other gender's file at the player's next Finish, because an empty entry meant "no outfit".
3. **The file was in the game's cache.** It was beside `record_path`, and a player's `record_path` is
   `gamedata\cache\files\private\cas\record.txt` (the game's working folder: record.txt there is only a readable mirror of the
   save). A cleared cache, or a new install folder with the save copied over, had no closet.

Now (HOST):
- `closet_file` is beside the profile save (`gamedata\profile\closet-male.txt` / `closet-female.txt`; beside record_path only
  with no profile). `load_closet` reads the new place, then the old one (an older build's file), into an EMPTY entry only; the
  next save writes the new place and removes the old file.
- `load_closet` runs in ensure_loaded, in switch_slot back at slot 0, at the top of swap_in, and before a gender switch looks
  at the other gender's entry.
- `save_closet` replaces the other gender's file when the session holds its outfit and never removes it otherwise (the worn
  gender's file still goes: its outfit is the record).
- `swap_in` keeps the closet. A swapped-in skater of the OTHER gender stores the one worn first (as a gender switch does), so
  switching back, or swapping back, returns it. The other gender's earlier closet outfit is replaced by the swapped-in skater:
  that one is the record now.
- Test: memcard_save_tests "closet: kept through an emptied closet, a swap, and swaps between genders" (needs `--cas <dir with
  parts.txt> --cas-db <cas_db xml>`, which ctest's run does not pass: run by hand with `skate 3 cpp\private\menu\cas` and
  `data/content/recipe/createacharacter/cas_db_xfd1ca62f_000.xml` taken out of createacharacter.big by skate3_big_extract).
- Not done: a saved setup does not carry its own other-gender outfit (the closet is the player's, one for all setups).

## Item switch frame (HOST, 2026-12-11; user: "switching items in edit skater in the current playtest, it like drops the fps by like 100")

**What it was (MEASURED).** Hidden runs of the dev build (CE main e6ccdaa2) on a copy of the user's profile and config.ini
(Career > Edit Skaters > Edit Skater > Hats, 2560x1440, uncapped, `SKATE3_FRAME_TIMES` + `--frame-timing`):
- Every item switch is ONE long frame, 33 to 58 ms. The frames before and after it are normal, and nothing stays slower: the
  idle rate after 20 switches was no lower than before them. The builder's work on its worker thread (CAS_PARTS, ~70 to 90 ms)
  does not slow the frames.
- The FPS counter averages over 0.5 s (DebugViewer `fps_frames`), so that one frame is what it shows. At ~1000 fps a 40 ms frame
  reads ~920, at ~450 fps ~420.
- The frame was `DebugViewer::replace_character`, ~37 to 40 ms on a quiet run:
  - ~25 ms: `rebuild_live_upload` built and uploaded the WHOLE set again (511 to 517 textures, 498+ of them from the texture
    cache; `upload_visual_map` waits for the GPU and remakes every list).
  - ~9 to 10 ms: `attach_material_maps` copied the skater's maps (24 decoded maps, ~62 MB, plus ~60 banks / strips).
  - ~2 ms: freeing the old copies.

**First try, slower.** Online's in-place model update (research/ONLINE.md "The join freeze": `keep_live_room`,
`VulkanRenderer::update_visual_model`) alone made a switch ~60 ms. Its texture serials mixed in a generation that moved on at
every swap, so all ~120 of the skater's textures were uploaded again (44 ms), where the whole upload had taken them from the
texture cache.

**Now:**
- `keep_live_room` also with `live_character` (Edit Skater, the Free Play picker / Swap Skater, Party Play turns), so a swap
  replaces the skater model's part of the upload.
- Texture serials by exact match (`live_texture_serials`). The last upload's board and character textures are kept with their
  serials (`live_model_textures` / `live_model_serials`). A new texture with the same name, size and pixels takes the kept one's
  serial, so the renderer keeps its image. Pixels are compared byte for byte, in parallel; a texture with a game original is
  matched by its original. Every other texture gets a serial never given before. A slot that `patch_character_maps` recoloured
  (hex colours, griptape) is never matched again: its image is no longer the kept pixels.
- `assets::take_material_maps` moves the character's maps into the model instead of copying them. The board's maps stay for
  `rebuild_live_upload`. Online keeps copying, because it keeps the maps (`live_character_maps`).
- The replaced textures are freed on a worker thread (`release_live_model_textures`).

**After (MEASURED, same build, back to back):**
- A switch uploads 3 to 33 textures and keeps 83 to 119. The uploads are the item's own maps, plus the banks whose texture ids
  moved because an item before them gained or lost maps.
- Both runs had heavy outside GPU load (OBS and another game: ~100 to 200 fps instead of ~400), so all times are high:
  - `replace_character` with the old route (`SKATE3_LIVE_UPLOAD=full`): 25 to 53 ms, average 42. That is already without the
    map copy, which both routes now skip.
  - With the new route: 17 to 34 ms, average 27. Of that: waiting for the busy GPU (`update_visual_model`'s
    `vkDeviceWaitIdle`) 5 to 12 ms, the item's texture uploads 3 to 14 ms, serials ~3 ms, lists ~1 ms, prepare 0.1 ms (was
    ~10).
- The final screenshot (same hat, New Era Raw Dog) is the same on both routes apart from the idle pose's timing.
- Log lines:
  - `LIVE_SWAP replace_character N ms: prepare P (maps attached A), upload U`
  - `LIVE_UPLOAD model updated in ...` with its steps
  - `LIVE_UPLOAD renderer (ms): ... (K textures kept, M uploaded: slots)`
- Test: rendering_tests `test_native_material_inputs` (take_material_maps builds attach_material_maps' model and moves only the
  matching maps).
- The other `live_character` scenes take the same route now (hidden runs, clean shutdowns, validation 0):
  - Swap Skater: the user's three saved skaters previewed in place, 22 to 36 ms a swap, each with his own clothes and deck
    (screenshots).
  - Party Play (`ots_univ_01_ol:mike_carroll,chris_cole`, 7 turns): every turn "model updated" with the pro's board. 50 to 78 ms
    a turn, 29 to 41 textures uploaded, 1099 kept (main.cpp's note put the old whole upload at ~0.6 s). Screenshots of turns 1 to
    3 show each pro in his own clothes.

**Not done / left:**
- Each fresh texture gets its own image and memory allocation (~0.25 ms each on a quiet GPU). The ~20 one-row banks re-uploaded
  when ids move could be written into their old images instead.
- The serials' full compare reads ~120 MB (~3 ms). Builder-side identities (the CasLiveSkater cache entries) would make it free.
- Not tried by hand in the game yet, and no hidden run reached the colour pickers (a recolour then a switch: the recoloured slot
  is uploaded again by design).

**Also seen (not the switch):** the shader-variant compile on entering the set. A cold pipeline cache (a new build, or the dev
worktrees' shared `local/cache` overwritten by another build) compiled masks 0x380139 / 0x380171 for ~50 s on 4 workers, the
base set drawing meanwhile. It happens once per cache, not per switch: no MAP_VARIANT line follows any switch.

## Moving pictures on the griptape (HOST, 2026-12-12; user: "the clothing gifs like tshirts move, however on your board both the bottom at the griptape still dont move when its a gif/video")

**Found (hidden runs, Customizable Board, a 4-frame test GIF in Custom Logos):**
- The deck's bottom graphic (Add Team Logo on the Customizable Board) already played. It is a stamp like a shirt's (i_decal, kind 9,
  named by the picture), and the renderer plays it (animated_decals: "CAS_GRAPHIC video playing"). Seen in Edit Skater (the deck
  changing colour between screenshots), after Finish and on a fresh start in the world.
- The griptape's picture did not play: grip_map paints it over the deck's map once (paint_griptape, a moving picture's first
  frame). The map is not the picture, so nothing could play it.

**Now:**
- `local_cas_graphics.hpp` adds painted videos: `CasVideoPainter` (source picture, its frame size, paint = the whole texture for one
  frame), registered by name (`cas-painted:` + key; the last 6 kept).
- `LocalCasVideo(painter)` plays the source and paints each frame on its own worker; painting a deck map takes ~2 ms
  (griptape_tests).
- The renderer plays a texture with a painted name as it plays a picture, and skips a frame of another size.
- `CasLiveSkater::grip_map` registers a painter when the grip's picture moves. The name is an FNV-1a hash of the look (material,
  map size, tints, the grip text and the picture's revision), so it is the same in every run.
- `apply_tint` keeps that name on the deck's map.
- A change to a moving grip, or to the deck's colour under it, rebuilds instead of patching in place (an image patch is a still
  over the slot).
- The material maps keep a painted map's name (S3MATX02, any kind), so the saved skater's grip plays wherever the skater is built
  in that run: the world after Finish, and a fresh start (the saved skater is rebuilt at start).
- Other players' grip GIFs ("net-png:") take the same path.

**Checked:**
- Hidden runs: the grip in Edit Skater (4 screenshots, 4 frames, shaded by the tape's grain).
- "video playing cas-painted:grip-a87ef9930eb8f2cb" after Finish and on a fresh start (the same name).
- griptape_tests: registry, name kept by the maps, painted frames from a streamed source.
- ctest 257/257.

**Not checked:**
- By hand; an MP4 on the grip (same player as a shirt's MP4).
- Online, another player's moving grip.
- The test GIF was 256 px. A long, large GIF costs ~2 ms of painting a frame on the video's worker.

**Held still while it moves (2026-12-12; user: "moving a gif drops fps significatly when the user interacts with a gif on the editor
freeze it for a set amount of time like a cooldown"):**
- Cause: the rule above made every Adjust Graphic step on a moving grip (kGripAdjustTicks = 2 ticks) a whole board rebuild plus a new
  painter / player. The deck bottom's own graphic is not affected: its placement is live in the shader (set_placement changed(false)).
- Now: CreateSkaterScreen::adjust_grip_graphic sets `FeState::grip_still` while the sticks move a moving grip picture, and analog()
  counts kGripStillTicks (36, 0.6 s) after they let go (A / B / Y on the screen ends it at once). The host copies it onto the request
  (`Request::grip_still`, never in the profile text); `plays_grip()` is then false, so grip_map paints the still (its cache key says
  which) and retinted() repaints it in place. One rebuild where play stops and one where it starts again.

## Board graphic limits (HOST, 2026-12-12; user: "scale ranges on board graphics the boundaries limit movement too much")

- adjust_stamp, zone 3 (the deck, not the Unlimited path): the fit test uses the stamp's border box shrunk to a quarter about its
  centre, so a graphic hangs off the deck's area by up to 3/8 of its size and grows to four times the size that fitted (TU3's rule:
  the whole border box inside the region's StampUVConstraint rectangle). The smallest size is placement[1] 40 (was 15), with a
  floor of 0.05 on the inverse scale. Shirts, hats and tattoos keep TU3's rule.

## Both Genders filter (HOST, 2026-12-16; user: "add an option in the clothing filters to show the opposite gender's items too")

- R: UpdatePartsList / GetParts drops the other gender's parts (`update_parts_list`: male skater -> no `Gender` female part, and the
  other way round). Retail's own Filters menu (gCACMenu 31, options 105..110) is never opened by any option in TU3's table; the clothing
  filter players use is the host's Y popup (`core:cas/filter`), so the switch is that popup's last row.
- R: both skeletons bind every joint at the same place (research/modding/CUSTOM_COSMETICS.md "rig JSON"), so a part of the other gender
  animates on the skater; only the surfaces differ. Retail picks the arms by the TOP's gender (GetArmPartForTorso) and the legs by the
  PANTS' gender (GetLegForPants), and the inner torso by the top's gender.
- H: `CasSession::FeState::both_genders` (off at every Edit Skater start). On, Merchandise lists (banner 0) skip the gender check; Body
  Mods never. Y opens the Filter on every Merchandise list (it needed two sources before).
- H: a Skate 3 top of the other gender (a garment: TopType set) takes the skater's own arms of the cut it asks for where that gender has
  them (`correct`, CorrectTorso), and the host fits it like a Skate 2 / Skate 1 top (`fit_garment` over the skater's gender's undershirt,
  those arms and jeans; `transfer_skin_weights`). Before the fit a woman's long-sleeve tee on a man showed his chest (the head's neck
  flap) through the collar; a man's tank on a woman gave her a man's arms.
- V (hidden runs, build/game Release of branch cas-both-genders): male T-Shirts 274 entries off, 322 on; "tank" 4 / 6. Female 237 / 322.
  Worn: stampable_longsleeve_tshirt_female on the man (male_arms_wristdown, no skin through), tanktop (White Tank) on the woman
  (arms_female_shoulderdown_female).
- Not checked: hats / glasses on the other head shape, the other gender's pants and shorts (they bring that gender's legs, retail's
  GetLegForPants), shoes, by hand with a pad, online (other players build the same parts from the profile text: unseen).
