# Sky files the Graphics Overhaul reads (HOST mod)

2026-11-24. The reader is `assets::load_hdr_image` (assets/src/host_graphics.cpp); PIZ is assets/src/exr_piz.cpp, DWAA / DWAB
(2026-12-04) assets/src/exr_dwa.cpp.

| File | What is read |
| --- | --- |
| `.hdr` (Radiance RGBE) | flat, old and new run-length scanlines, `-Y` or `+Y` |
| `.exr` (OpenEXR) | single-part scanline files; compression NONE, RLE, ZIPS, ZIP, **PIZ**, **DWAA** and **DWAB**; HALF, FLOAT or UINT channels named R, G, B (or one Y); no subsampling |

Not read: tiled, multi-part or deep `.exr` files, and the PXR24, B44 and HTJ2K compressions (the log names the one found:
`HOST_SKY sky ... could not be read: unsupported EXR compression (...)`, and the retail sky is shown). Since 2026-12-04 the
game also says so on screen, in its own popup ("The sky "..." can't be loaded: ... The original sky is shown instead.",
tools/deck_viewer/main.cpp after host_graphics_tick); before, a dropped file that could not be read was only in the log.

An image over 8192 x 4096 is averaged down by 2, 4, ... while it is read (each texel the mean of its block), so a 12k or
16k panorama loads. Both readers do this now; before 2026-11-24 only the `.hdr` reader did and a large `.exr` was refused.

## PIZ

Most HDRI sites save `.exr` files with PIZ, so before this two of the three `.exr` skies in the user's folder showed the
retail sky. A PIZ chunk is up to 32 lines:

1. the smallest and largest 16-bit value that occurs, and a bitmap of the values that occur;
2. Huffman-coded 16-bit words: canonical codes, their lengths sent 6 bits each with zero runs, and one extra symbol that
   repeats the previous word;
3. the words are a 2D wavelet transform, one plane per channel word (a FLOAT sample is two words), of each pixel's rank
   among the values that occur; the bitmap turns ranks back into values.

The format is OpenEXR's and the reader follows its reference implementation's algorithms
(docs/licenses/OpenEXR-BSD-3-Clause.txt).

## Checked

- `skate3_sky_dump <sky> <out.f32> [grid]` (assets/tools/sky_dump.cpp) decodes a file with the game's reader and writes it
  averaged to a small grid. The same file decoded by Blender 5.2 (its own OpenEXR), averaged the same way:

  | File | Format | Game | Worst relative difference over 98304 cells |
  | --- | --- | --- | --- |
  | autumn_field_puresky_4k.exr | PIZ, FLOAT, 4096 x 2048 | 1.5 s | 5.9e-8 |
  | DayEnvironmentHDRI046_12K-HDR.exr | PIZ, HALF + alpha, 12288 x 6144 (read as 6144 x 3072) | 5.1 s | 5.8e-8 |
  | rogland_clear_night_4k.exr | ZIP, FLOAT, 4096 x 2048 (control) | 0.9 s | 6.0e-8 |

  That is float rounding: the two decodes agree.
- ctest `host_graphics_sky_files` (tests/rendering/host_graphics_check.cpp, new as a ctest): two tiny PIZ files written by
  OpenEXR's encoder through Blender (tests/rendering/piz_samples.hpp: 19 x 35 HALF in two chunks, 9 x 5 FLOAT) decode
  exactly; a file cut short is refused; 27 copies with one damaged byte each either decode or are refused, none crashes;
  a 16384 x 4 image comes out 8192 x 2 with exact block means; PXR24 is refused by name.

## DWAA / DWAB (2026-12-04)

The user's `red sunset sky.exr` (4500 x 2250 HALF RGB, DWAA) showed the retail sky with nothing said ("why dont this load on
the hdri thing"): DWA was refused. DWAA (32 lines a chunk) and DWAB (256) are one lossy codec (OpenEXR's DwaCompressor,
DreamWorks); exr_dwa.cpp reads version 2 chunks:
- 11 little-endian u64 sizes, the channel rules (suffix, CSC index, scheme LOSSY_DCT / RLE / UNKNOWN, type), then the UNKNOWN
  (zlib), AC (PIZ's Huffman, `exr_huffman_decode`, or zlib), DC (zlib + the ZIP codec's delta and byte split) and RLE (zlib + EXR
  run lengths) parts.
- LOSSY_DCT: 8 x 8 blocks, DC per block and component, AC zig-zag with 0xff nn zero runs and 0xff00 block ends, OpenEXR's
  inverse DCT, Rec. 709 YCbCr -> RGB for an R G B set, round to half, then the curve back to linear (x^2.2 to 1, e^(2.2 (x-1))
  above).
- Found on the way: assets/src/zlib_inflate.cpp refused a dynamic block with an empty distance code (zlib's own output for
  data with no repeats: the DWAA sample's RLE part). zlib allows it; so does the reader now (inflate_tests has that stream).

Checked against OpenEXR's own decode (Blender 5.2 reading the files):
- the user's sunset: 30 373 352 of 30 375 000 values identical, the rest within 0.27 % (float rounding in the DCT / colour
  transform near a half's rounding edge); a ZIP copy re-saved by Blender (`red sunset sky (zip).exr`) also loads.
- ctest `host_graphics_sky_files`: tests/rendering/dwa_samples.hpp, two files written by OpenEXR's encoder through Blender
  (21 x 40 HALF RGBA DWAA: lossy DCT + alpha as RLE + a chunk stored as is; 24 x 20 FLOAT RGB DWAB) decode to exactly
  OpenEXR's values; 64 copies with one damaged byte decode or are refused, none crashes.

## Not checked

- PIZ with data needing the 16-bit wavelet path is only covered by the two real skies above (by hand), not by ctest: a
  sample with more than 16384 distinct values in a chunk would be too large to embed.

## Shipped looks (2026-12-20)

User: "make some graphics overhaul presets to ship using the hdris i got in my downloads". Six built-in presets in
`modding/data/graphics-overhaul/presets/*.txt` (the same format 1 files Save New Preset writes), each with its sky in `skies/`:
2048 x 1024 half-float `.exr`, DWAA (~0.9-1.7 MB each; Red Night 1024 x 512 ZIP 1.3 MB; 7.8 MB in all) averaged down by OpenCV INTER_AREA from Poly Haven's 4k-16k `.hdr`
(values clipped at 65000 for half; the clear sun of Sunny Day peaked at 71 509 after averaging). Credits:
`docs/licenses/PolyHaven-HDRIs-CC0.txt` (copied as `CREDITS.txt` beside them).

- Size (user: "is there any ways to make it smaller without fucking up qual"): ZIP 15.5 MB, PIZ the same, DWAA 7.1 MB. Decoded by the game's
  reader (skate3_sky_dump, 1024-wide grid) against the ZIP files, tone-mapped x / (1 + x) at the median: worst 0.7-1.4 / 255, mean < 0.09 / 255,
  energy within 0.5 % (Sunny Day's sun). Red Night's near-black red sky showed 12 / 255, so it stays ZIP. OpenCV's DWAA (its bundled
  OpenEXR 2) is refused by the game's reader ("bad EXR chunk line") and OpenCV cannot read it back either; Blender 5.3's (OpenEXR 3) reads.
  Not looked into: why the game refuses OpenEXR 2's DWAA.
- Found by `shipped_looks()` (modding/src/builtin_mods.cpp): `modding/data/graphics-overhaul` under the working folder (packed in
  skate 3.exe, tools/playtest_files.txt), else `<exe>/mods/graphics-overhaul/looks` (post-build copy: deck viewer and mods_check).
- The Presets page lists the player's own first; a shipped one whose name the player already used is hidden. Loading a shipped look
  copies its sky into `local/mod-data/graphics-overhaul/skies` (import_sky), so the Sky row lists it after; a player's file of the
  same name is used as is.
- Tuning (University spawn, hidden 1280 x 720 shots): every look turns on Dynamic Lighting (the sun's direction comes from the sky).
  | Preset | Sky (Poly Haven) | Rotation | Brightness | Other |
  | --- | --- | --- | --- | --- |
  | Sunny Day | kloofendal_48d_partly_cloudy_puresky | 0 | auto | Sun Rays 4, light fog |
  | Golden Hour | belfast_sunset_puresky | 180 (sun in view at spawn) | -1 | Sun 3500 K, Sun Rays 7, God Rays 5, medium smog fog, bloom 6 |
  | Overcast | overcast_soil_puresky | 0 | auto | medium grey fog from 40 m, density 130 % |
  | Moonlit Night | qwantani_night_puresky | 0 | -5 | Street Lamps on (6), bloom 7, God Rays 4 (lamp shafts), night-blue fog 40 % |
  | Red Night (2026-12-20, user: "a red night preset where all the lights are red and the sky is dark as fuck", "more red") | Red Night.exr: qwantani_night tinted red (B 0.05, G 0.06 of the luminance), 1024 x 512, 1.3 MB | 0 | -6 | lamps on at 10 in red (hue 0), bloom 6, heavy fog in the sky's colour (density 160 %, from 10 m), God Rays 6. The grey sky with red lamps and red fog stayed grey-pink (the ambient is the sky's): the red sky is what turns it red |
  | Driiftys Look (2026-12-20, user: "can u add my current graphics overhaul settings as a preset") | Moonlit Night.exr (his sky was the 16k qwantani_night_puresky, the same HDRI) | 0 | -7 | his storage.txt as is: autumn foliage, heavy fog (density 250 %, from 10 m), lamps auto at 7, 2500 K, bloom 7, Sun Rays 7, God Rays 7. Not in a preset (the format leaves them out): his Depth of Field (on, 50 m, strength 2, range 32), Surface Detail and Ambient Occlusion. The name has no apostrophe: preset names are letters, digits and spaces |
  | Big Sky | wasteland_clouds_puresky | 90 (side-lit) | -1 | Sun Rays 6, God Rays 6, blue fog |
  | Bright Morning | kloppenheim_06_puresky | 90 | -1 | Sun Rays 5, light fog from 100 m |
  At rotation 0 / 180 Big Sky's and Bright Morning's low sun washed the view out white; Moonlit Night at -2 read as grey day.
- Left out: the three hdri-skies.com files (751, 763, 809): their free licence's redistribution terms could not be confirmed. Poly Haven
  files with ground in them (moonless_golf, satara_night, minedump_flats) and the rest (citrus_orchard_road, kloppenheim_07) not used.
- ctest mods_builtin: a fresh profile lists the shipped looks; loading Big Sky copies its sky, turns on Dynamic Lighting and God Rays,
  and the EXR decodes (host_sky_status ready).
- Not checked: other maps, by hand with a pad, a packed playtest build (the packed path is the glow paint's, unchanged).
