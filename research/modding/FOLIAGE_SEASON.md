# Foliage Season (Graphics Overhaul > Enhancements)

How it works: a tint in `renderer/shaders/map.frag` (search `const int season`), not a texture swap. Only retail foliage
materials run it (`foliage`: m3.x 9 `tree.default`, 10 `animated.tree`), only in the lit view. A leaf mask from the
pixel's own green-ness (`(g - r) / g`) picks the canopy; bark, which is not green, keeps its colour. The season is
`host_glow_params.z` (vk_renderer.cpp, `HostLighting::foliage_season`), stored as `foliage_season` in
`graphics-overhaul/storage.txt`: original, spring, summer, autumn, winter, cherry_blossom (0..5). Off / Original = no change.

## Cherry Blossom (5), 2026-12-16

User: "i want cherry blossom trees like in where the tree season changes are".

- Pink = mix of a mid pink (1.78, 0.74, 1.04) and a pale pink (1.56, 1.10, 1.22) by a smooth world-space shade
  (two crossed sines of world x/z, ~35-70 m wavelength) so neighbouring trees differ with no hard seams, and a little
  paler where the leaf was yellow-green. The leaf's luminance is lifted (x1.5 + 0.05) so blossom reads lighter than leaves.
- It also tints conifers (they are the same materials); a tint cannot tell a pine from a cherry.
- Cost: none measurable. University, hidden 1600x900, SKATE3_GPU_PASSES total 2.77-2.87 ms Cherry vs 2.85-2.95 ms Original.
- Checked: hidden runs on University (plaza tree, 312,80,-425), DownTown and Industrial spawn views; heavy fog; Christmas
  decorations on (University). Not checked: a night sky (no night HDRI on this PC), by hand in the menu.
- A real blossom look (petal clusters, white-pink flowers, no pink pines) would need blossom textures swapped in for
  the leaf cards of broadleaf trees only, and a per-tree id; the shader has neither. Falling petals: no leaf-fall or
  petal particle exists to reuse, so not done.
