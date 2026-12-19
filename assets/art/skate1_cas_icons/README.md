# Skate 1 clothing pictures (built into the game)

Skate 1's disc has no Edit Skater pictures for its clothes, decks and shoes, so these were taken in this game: each PNG
is the Skate 1 item worn by the default skater (or the deck on its own), rendered by the game's cosmetic picture tool
(`--cosmetic-thumbnail` with `--cosmetic-thumbnail-retail`) with Graphics Overhaul off, then scaled to 128 x 128.
`tools/render_skate1_icons.py` takes them again (it needs your own Skate 1 and Skate 3 files and a built game).

A file's name is the item's picture name: the tail of the part's thumbnail path, `<model>_<material variant>` in lower
case. The build packs every PNG here into the exe as an `RCDATA` resource named `S1_<name>`
(`tools/deck_viewer/CMakeLists.txt`), and `load_foreign_cosmetic_thumbnail` (`assets/src/foreign_cosmetics.cpp`) shows
it in the Edit Skater grid. The pictures are only used when the player's own Skate 1 files are there: they are pictures
of how the clothes look in game, not the game's files (user, 2026-12-01). Belts, wrist items, trucks and wheels keep the
picture the game makes from their texture. A tee's tight and long cut and the cargo shorts' low cut have no picture:
they are wear styles of the loose (hip) cut's tile, named alike (user, 2026-12-19). See `research/CREATE_A_SKATER.md`.
