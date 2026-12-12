// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX // std::min / std::max, not the windows.h macros
#endif
#include <wincodec.h>
#include <wrl/client.h>
#endif

namespace skate3::assets {
namespace { bool g_local_cas_graphics_enabled = false; }
bool local_cas_graphics_enabled() { return g_local_cas_graphics_enabled; }
void set_local_cas_graphics_enabled(bool enabled) { g_local_cas_graphics_enabled = enabled; }
namespace {
const std::filesystem::path folder = "custom-graphics";
constexpr std::uintmax_t max_file_bytes = 32u * 1024u * 1024u;
constexpr std::uintmax_t max_video_bytes = 128u * 1024u * 1024u;
constexpr std::uint32_t max_dimension = 4096;
constexpr std::uint32_t image_sheet = 2048, video_sheet = 1024; // PNG / JPEG keep up to 2044 px of detail; video frames are streamed every tick
constexpr auto scaling_setting = "custom-graphics-scaling.txt";

enum class Format { unknown, png, jpeg, mp4, gif };
Format format_of(std::string_view name) {
    const auto dot = name.rfind('.');
    if (dot == std::string_view::npos || name.size() - dot > 5) return Format::unknown;
    std::string ext(name.substr(dot));
    for (auto& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (ext == ".png") return Format::png;
    if (ext == ".jpg" || ext == ".jpeg") return Format::jpeg;
    if (ext == ".mp4") return Format::mp4;
    if (ext == ".gif") return Format::gif; // ==== moving pictures ==== (2026-12-10)
    return Format::unknown;
}
bool moving(Format f) { return f == Format::mp4 || f == Format::gif; }
bool graphic_filename(std::string_view name) {
    if (name.size() < 5 || name.size() > 120 || name.front() == ' ' || name.front() == '.') return false;
    if (format_of(name) == Format::unknown) return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
               c == '.' || c == '_' || c == '-' || c == ' ';
    });
}

bool readable_graphic_file(const std::filesystem::path& path, Format format) {
    std::error_code ec;
    if (!skate3::io::is_regular_file(std::filesystem::symlink_status(path, ec))) return false;
    const auto size = skate3::io::file_size(path, ec);
    return !ec && size && size <= (moving(format) ? max_video_bytes : max_file_bytes);
}

// ==== custom pictures online ==== the pictures other players' games sent, by the name this game gave each (streamed_cas_graphic)
std::mutex g_streamed_mutex;
std::map<std::string, StreamedCasGraphic, std::less<>> g_streamed;
std::string_view streamed_name(std::string_view reference) {
    if (!reference.starts_with(streamed_cas_graphic_prefix)) return {};
    const auto name = reference.substr(streamed_cas_graphic_prefix.size());
    return graphic_filename(name) ? name : std::string_view{};
}

#ifdef _WIN32
struct ComApartment {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~ComApartment() { if (SUCCEEDED(result)) CoUninitialize(); }
};

std::filesystem::path unused_file(const std::filesystem::path& dir, const std::string& stem, const std::string& ext) {
    for (unsigned suffix = 1; suffix <= 10000; ++suffix) {
        const auto path = dir / (stem + (suffix == 1 ? "" : "-" + std::to_string(suffix)) + ext);
        std::error_code ec;
        if (!skate3::io::exists(std::filesystem::symlink_status(path, ec)) &&
            (!ec || ec == std::errc::no_such_file_or_directory)) return path;
        if (ec) break;
    }
    return {};
}
#endif
} // namespace

bool is_local_cas_graphic(std::string_view reference) {
    if (!streamed_name(reference).empty()) return true;
    return reference.starts_with(local_cas_graphic_prefix) &&
           graphic_filename(reference.substr(local_cas_graphic_prefix.size()));
}
bool is_local_cas_video(std::string_view reference) {
    return is_local_cas_graphic(reference) && moving(format_of(reference));
}

void set_streamed_cas_graphic(std::string_view name, StreamedCasGraphic graphic) {
    if (!graphic_filename(name) || graphic.frames.empty()) return;
    std::lock_guard lock(g_streamed_mutex);
    g_streamed[std::string(name)] = std::move(graphic);
}
// ==== moving grip ==== painted textures by name (local_cas_graphics.hpp); the last few kept, oldest dropped first
namespace {
std::mutex g_painter_mutex;
std::vector<std::pair<std::string, std::shared_ptr<const CasVideoPainter>>> g_painters;
constexpr std::size_t kPaintersKept = 6;
}
bool is_cas_painted_video(std::string_view name) { return name.starts_with(cas_painted_video_prefix); }
bool plays_as_cas_video(std::string_view name) { return is_cas_painted_video(name) || is_local_cas_video(name); }
void set_cas_video_painter(std::string name, std::shared_ptr<const CasVideoPainter> painter) {
    if (!is_cas_painted_video(name) || !painter || !painter->paint) return;
    std::lock_guard lock(g_painter_mutex);
    std::erase_if(g_painters, [&](const auto& p) { return p.first == name; });
    g_painters.emplace_back(std::move(name), std::move(painter));
    if (g_painters.size() > kPaintersKept) g_painters.erase(g_painters.begin());
}
std::shared_ptr<const CasVideoPainter> cas_video_painter(std::string_view name) {
    std::lock_guard lock(g_painter_mutex);
    for (const auto& [n, p] : g_painters) if (n == name) return p;
    return {};
}
std::optional<StreamedCasGraphic> streamed_cas_graphic(std::string_view reference) {
    const auto name = streamed_name(reference);
    if (name.empty()) return std::nullopt;
    std::lock_guard lock(g_streamed_mutex);
    const auto it = g_streamed.find(name);
    if (it == g_streamed.end()) return std::nullopt;
    return it->second;
}

std::string local_cas_graphic_problem(const std::filesystem::path& file) {
    // An MP4's sample entry names its codec (the 'stsd' box, in 'moov' at the start or the end of the file): the ones Windows
    // decodes only with a Store extension (Media Foundation has H.264 built in)
    if (format_of(file.filename().string()) != Format::mp4) return {};
    skate3::io::ifstream in(file, std::ios::binary);
    if (!in) return {};
    std::error_code ec;
    const auto size = skate3::io::file_size(file, ec);
    if (ec) return {};
    constexpr std::uintmax_t span = 8u << 20;
    std::string bytes;
    const auto read = [&](std::uintmax_t at, std::uintmax_t n) {
        std::string part(static_cast<std::size_t>(n), '\0');
        in.clear();
        in.seekg(static_cast<std::streamoff>(at));
        in.read(part.data(), static_cast<std::streamsize>(n));
        part.resize(static_cast<std::size_t>(std::max<std::streamsize>(in.gcount(), 0)));
        bytes += part;
    };
    read(0, std::min(size, span));
    if (size > span) read(size - std::min(size - span, span), std::min(size - span, span));
    if (bytes.find("av01") != std::string::npos)
        return "an AV1 video: Windows plays it with the free AV1 Video Extension (Microsoft Store)";
    if (bytes.find("hvc1") != std::string::npos || bytes.find("hev1") != std::string::npos)
        return "an HEVC (H.265) video: Windows plays it with the HEVC Video Extensions (Microsoft Store)";
    if (bytes.find("vp09") != std::string::npos)
        return "a VP9 video: Windows plays it with the VP9 Video Extensions (Microsoft Store)";
    return {};
}
std::filesystem::path local_cas_graphic_path(std::string_view reference) {
    if (!is_local_cas_graphic(reference)) return {};
    const auto path = folder / reference.substr(local_cas_graphic_prefix.size());
    return readable_graphic_file(path, format_of(reference)) ? path : std::filesystem::path{};
}

std::vector<std::string> local_cas_graphics() {
    std::vector<std::string> references;
#ifdef _WIN32
    std::error_code ec;
    for (skate3::io::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        const auto raw = it->path().filename().u8string();
        const std::string name(raw.begin(), raw.end());
        if (!graphic_filename(name)) continue;
        auto reference = std::string(local_cas_graphic_prefix) + name;
        if (!local_cas_graphic_path(reference).empty()) references.push_back(std::move(reference));
    }
    std::sort(references.begin(), references.end());
    if (references.size() > 128) references.resize(128);
#endif
    return references;
}

std::string local_cas_graphic_revision(std::string_view reference) {
    if (!streamed_name(reference).empty()) return streamed_cas_graphic(reference) ? "net" : "missing"; // ==== custom pictures online ====
    const auto path = local_cas_graphic_path(reference);
    if (path.empty()) return "missing";
    std::error_code ec;
    const auto time = skate3::io::last_write_time(path, ec);
    if (ec) return "missing";
    const auto size = skate3::io::file_size(path, ec);
    // Invalidate models cached with the smaller decals.
    return ec ? "missing" : "media5:" + std::to_string(size) + ":" + std::to_string(time.time_since_epoch().count());
}

#ifdef _WIN32
static std::optional<SkateTexture> decode_graphic(const std::filesystem::path& path, Format kind, std::uint32_t width, std::uint32_t height) {
    if (kind == Format::unknown || !readable_graphic_file(path, kind) || width < 5 || height < 5 || width > image_sheet || height > image_sheet)
        return std::nullopt;
    if (moving(kind)) return local_cas_video_poster(path, width, height); // an MP4 / GIF: its first picture
    const ComApartment apartment;
    if (FAILED(apartment.result) && apartment.result != RPC_E_CHANGED_MODE) return std::nullopt;
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    ComPtr<IWICBitmapScaler> scaler;
    GUID format{};
    UINT w = 0, h = 0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetContainerFormat(&format)) || format != (kind == Format::png ? GUID_ContainerFormatPng : GUID_ContainerFormatJpeg) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) ||
        !w || !h || w > max_dimension || h > max_dimension) return std::nullopt;

    // Fit the image in a transparent sheet. The retail shader clamps its stamp UVs,
    // so a clear border is needed even for artwork supplied without alpha.
    const double fit = std::min(double(width - 4) / w, double(height - 4) / h);
    const UINT fit_w = std::clamp(static_cast<UINT>(w * fit + .5), 1u, width - 4);
    const UINT fit_h = std::clamp(static_cast<UINT>(h * fit + .5), 1u, height - 4);
    // The scaler can choose BGRA internally. Request RGBA on the final stage so
    // CopyPixels emits the byte order expected by both the picker and renderer.
    if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(frame.Get(), fit_w, fit_h, WICBitmapInterpolationModeFant)) ||
        FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                     nullptr, 0, WICBitmapPaletteTypeCustom))) return std::nullopt;
    const UINT stride = fit_w * 4;
    std::vector<std::uint8_t> pixels(std::size_t(stride) * fit_h);
    if (FAILED(converter->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()), pixels.data()))) return std::nullopt;

    SkateTexture image;
    image.width = width;
    image.height = height;
    image.rgba.resize(std::size_t(width) * height * 4, 0);
    const auto left = (width - fit_w) / 2;
    const auto top = (height - fit_h) / 2;
    for (UINT y = 0; y < fit_h; ++y)
        std::copy_n(pixels.data() + std::size_t(y) * stride, stride,
                    image.rgba.data() + (std::size_t(top + y) * width + left) * 4);
    return image;
}
#endif

std::optional<SkateTexture> load_local_cas_graphic(std::string_view reference, std::uint32_t width, std::uint32_t height) {
    if (!streamed_name(reference).empty()) { // ==== custom pictures online ==== its first frame, at its own size unless one is asked
        const auto streamed = streamed_cas_graphic(reference);
        if (!streamed || !streamed->frames.front() || !streamed->frames.front()->width) return std::nullopt;
        const auto& first = *streamed->frames.front();
        auto image = (width == 0 && height == 0) || (width == first.width && height == first.height) ? first
                     : width >= 5 && height >= 5 && width <= image_sheet && height <= image_sheet ? scale_cas_sheet(first, width, height) : SkateTexture{};
        if (!image.width) return std::nullopt;
        image.name = reference;
        return image;
    }
#ifdef _WIN32
    const auto kind = format_of(reference);
    if (width == 0 && height == 0) width = height = moving(kind) ? video_sheet : image_sheet;
    if (auto image = decode_graphic(local_cas_graphic_path(reference), kind, width, height)) {
        image->name = reference;
        return image;
    }
#endif
    return std::nullopt;
}

std::optional<std::string> import_local_cas_graphic(const std::filesystem::path& picked) {
#ifdef _WIN32
    const auto extension = picked.extension().u8string();
    std::string ext(extension.begin(), extension.end());
    for (auto& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    const auto kind = format_of(ext);
    if (!decode_graphic(picked, kind, 32, 32)) return std::nullopt;
    std::error_code ec;
    if (!skate3::io::equivalent(picked.parent_path(), folder, ec)) {
        if (local_cas_graphics().size() >= 128) return std::nullopt;
        std::string stem;
        for (wchar_t c : picked.stem().wstring()) {
            if (stem.size() == 96) break;
            const bool plain = (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L' ';
            stem += plain ? static_cast<char>(c) : '_';
        }
        if (stem.empty() || stem.front() == ' ') stem.insert(stem.begin(), '_');
        // Avoid Windows device names, even when a dropped file came from a long-path namespace.
        if (!graphic_filename(stem + ext)) return std::nullopt;
        skate3::io::create_directories(folder, ec);
        if (ec) return std::nullopt;
        const auto into = unused_file(folder, stem, ext);
        if (into.empty() || !skate3::io::copy_file(picked, into, ec)) return std::nullopt;
        return std::string(local_cas_graphic_prefix) + into.filename().string();
    }
    const auto filename = picked.filename().u8string();
    auto reference = std::string(local_cas_graphic_prefix) + std::string(filename.begin(), filename.end());
    if (!local_cas_graphic_path(reference).empty()) return reference;
#endif
    return std::nullopt;
}

bool delete_local_cas_graphic(std::string_view reference) {
#ifdef _WIN32
    const auto path = local_cas_graphic_path(reference);
    if (path.empty()) return false;
    const std::filesystem::path trash = "local/deleted-custom-graphics";
    std::error_code ec;
    skate3::io::create_directories(trash, ec);
    if (ec) return false;
    const auto deleted = unused_file(trash, path.stem().string(), path.extension().string());
    if (deleted.empty()) return false;
    skate3::io::rename(path, deleted, ec);
    return !ec;
#else
    return false;
#endif
}

bool read_local_cas_unlimited_scaling() {
    skate3::io::ifstream in(scaling_setting);
    int value = 0;
    return (in >> value) && value == 1;
}

bool write_local_cas_unlimited_scaling(bool enabled) {
    skate3::io::ofstream out(scaling_setting);
    return static_cast<bool>(out << (enabled ? 1 : 0) << '\n' << std::flush);
}

} // namespace skate3::assets
