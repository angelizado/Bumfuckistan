// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "skate3/assets/skate_map.hpp"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::assets {

// Host-only stamp references stored in the existing user-generated stamp field.
// Keep the historical prefix so existing saved PNGs continue to load.
inline constexpr std::string_view local_cas_graphic_prefix = "local-png:";
// HOST (the Custom Logos mod): the Custom Logos picker is shown in Edit Skater's graphic categories only while a
// mod has it on (off = retail). Takes effect the next time Edit Skater opens.
bool local_cas_graphics_enabled();
void set_local_cas_graphics_enabled(bool);
// A picture of the player's ("local-png:<file>": PNG, JPEG, MP4 or GIF in custom-graphics/) or one another player's game sent
// ("net-png:<name>", streamed_cas_graphic below). Both draw the same way everywhere a picture goes (logos, tattoos, the grip).
bool is_local_cas_graphic(std::string_view reference);
// A moving picture: an MP4 or a GIF (user 2026-12-10: "add support for GIFs and mp4s including av1 on all custom like logos
// tattoos n all that"), played on a worker (LocalCasVideo). A one-frame GIF plays as a still.
bool is_local_cas_video(std::string_view reference);
std::filesystem::path local_cas_graphic_path(std::string_view reference);
std::vector<std::string> local_cas_graphics();
std::string local_cas_graphic_revision(std::string_view reference);
std::optional<SkateTexture> load_local_cas_graphic(std::string_view reference,
                                                    std::uint32_t width = 0, std::uint32_t height = 0);
std::optional<std::string> import_local_cas_graphic(const std::filesystem::path& picked);
bool delete_local_cas_graphic(std::string_view reference);
bool read_local_cas_unlimited_scaling();
bool write_local_cas_unlimited_scaling(bool enabled);

// Why a picture file does not import, when its bytes say (an AV1 / HEVC / VP9 video and Windows has no decoder for it); empty else.
std::string local_cas_graphic_problem(const std::filesystem::path& file);

// ==== custom pictures online ==== (user 2026-12-10: "the clients aren't streaming the custom images just the custom textures")
// Another player's picture, received as a custom item (tools/deck_viewer/online_items.hpp) and held in memory under a name this game
// gives it ("<hex>.png" for a still, "<hex>.gif" for a moving one); its reference is streamed_cas_graphic_prefix + name. Its frames
// are square sheets as the sender's game fitted the picture (a clear border), drawn at their own size.
inline constexpr std::string_view streamed_cas_graphic_prefix = "net-png:";
struct StreamedCasGraphic {
    std::vector<std::shared_ptr<const SkateTexture>> frames; // one for a still
    std::uint32_t frame_ms = 100;
};
void set_streamed_cas_graphic(std::string_view name, StreamedCasGraphic graphic);
std::optional<StreamedCasGraphic> streamed_cas_graphic(std::string_view reference);
// A sheet scaled to width x height (box filter down, bilinear up), alpha kept.
SkateTexture scale_cas_sheet(const SkateTexture& sheet, std::uint32_t width, std::uint32_t height);

// A moving picture of the player's: how long one pass of it lasts (ms), and its frames sampled every frame_ms over at most
// max_frames, each a side x side sheet fitted as load_local_cas_graphic fits it. None when it does not decode.
std::optional<std::uint32_t> local_cas_movie_ms(std::string_view reference);
struct CasMovieFrames { std::vector<SkateTexture> frames; std::uint32_t frame_ms = 0; };
std::optional<CasMovieFrames> sample_local_cas_movie(std::string_view reference, std::uint32_t side, std::uint32_t frame_ms, std::uint32_t max_frames);

// ==== moving grip ==== (HOST; user 2026-12-12: "the clothing gifs like tshirts move, however on your board both the bottom at the
// griptape still dont move when its a gif/video") A texture painted from a moving picture's frames: the griptape's picture is painted
// over the deck's map (paint_griptape), so the map itself is not the picture and cannot be played as one. Its builder registers a
// painter under the map's texture name (cas_painted_video_prefix + a key); the renderer plays a texture of that name as it plays a
// moving picture (LocalCasVideo with the painter: each frame of the source painted into the whole map on the video's worker).
// Material maps keep the name (save_material_maps), so the saved skater's grip plays wherever the skater is built in that run.
inline constexpr std::string_view cas_painted_video_prefix = "cas-painted:";
struct CasVideoPainter {
    std::string source;                  // the moving picture ("local-png:<file>" / "net-png:<name>")
    std::uint32_t width = 0, height = 0; // its frames' size as it is played (the picture as load_local_cas_graphic fits it)
    std::function<SkateTexture(const SkateTexture& frame)> paint; // the whole texture for one frame (the texture's own size)
};
bool is_cas_painted_video(std::string_view name); // the name's prefix only (registered or not)
bool plays_as_cas_video(std::string_view name);   // is_local_cas_video or is_cas_painted_video: the renderer plays it
// The last few painters are kept (each holds its base map); a renderer that met the name keeps its own reference.
void set_cas_video_painter(std::string name, std::shared_ptr<const CasVideoPainter>);
std::shared_ptr<const CasVideoPainter> cas_video_painter(std::string_view name);

// Windows video decoding runs on a worker. Only the latest frame is kept. (An MP4 by Media Foundation, a GIF by WIC.)
std::optional<SkateTexture> local_cas_video_poster(const std::filesystem::path&, std::uint32_t width, std::uint32_t height);
class LocalCasVideo {
public:
    LocalCasVideo(std::string reference, std::uint32_t width, std::uint32_t height);
    explicit LocalCasVideo(std::shared_ptr<const CasVideoPainter>); // ==== moving grip ==== the painter's source, each frame painted
    ~LocalCasVideo();
    LocalCasVideo(const LocalCasVideo&) = delete;
    LocalCasVideo& operator=(const LocalCasVideo&) = delete;
    std::shared_ptr<const SkateTexture> latest() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace skate3::assets
