// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/local_cas_graphics.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cwctype>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX // std::min / std::max, not the windows.h macros
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#endif

namespace skate3::assets {
namespace {
// ==== moving pictures ==== RGBA resampling: a box filter where it shrinks, bilinear where it grows, colour weighted by alpha so a
// clear edge does not darken what is next to it.
std::vector<std::uint8_t> resample_rgba(const std::uint8_t* src, std::uint32_t sw, std::uint32_t sh, std::size_t stride,
                                        std::uint32_t dw, std::uint32_t dh) {
    std::vector<std::uint8_t> out(std::size_t(dw) * dh * 4, 0);
    if (!sw || !sh || !dw || !dh) return out;
    const auto px = [&](std::uint32_t x, std::uint32_t y) { return src + std::size_t(y) * stride + std::size_t(x) * 4; };
    const bool grow = dw > sw || dh > sh;
    for (std::uint32_t y = 0; y < dh; ++y) {
        for (std::uint32_t x = 0; x < dw; ++x) {
            double r = 0, g = 0, b = 0, a = 0, n = 0;
            if (grow) {
                const double fx = std::clamp((x + .5) * sw / dw - .5, 0.0, double(sw - 1)), fy = std::clamp((y + .5) * sh / dh - .5, 0.0, double(sh - 1));
                const auto x0 = std::uint32_t(fx), y0 = std::uint32_t(fy);
                const auto x1 = std::min(x0 + 1, sw - 1), y1 = std::min(y0 + 1, sh - 1);
                const double tx = fx - x0, ty = fy - y0;
                const std::pair<const std::uint8_t*, double> taps[4] = {{px(x0, y0), (1 - tx) * (1 - ty)}, {px(x1, y0), tx * (1 - ty)},
                                                                         {px(x0, y1), (1 - tx) * ty}, {px(x1, y1), tx * ty}};
                for (const auto& [p, w] : taps) { const double pa = p[3] * w; r += p[0] * pa; g += p[1] * pa; b += p[2] * pa; a += pa; n += w; }
            } else {
                const std::uint32_t sx0 = std::uint32_t(std::uint64_t(x) * sw / dw), sx1 = std::max(sx0 + 1, std::uint32_t(std::uint64_t(x + 1) * sw / dw));
                const std::uint32_t sy0 = std::uint32_t(std::uint64_t(y) * sh / dh), sy1 = std::max(sy0 + 1, std::uint32_t(std::uint64_t(y + 1) * sh / dh));
                for (std::uint32_t sy = sy0; sy < sy1 && sy < sh; ++sy)
                    for (std::uint32_t sx = sx0; sx < sx1 && sx < sw; ++sx) {
                        const auto* p = px(sx, sy);
                        r += double(p[0]) * p[3]; g += double(p[1]) * p[3]; b += double(p[2]) * p[3]; a += p[3]; n += 1;
                    }
            }
            auto* d = out.data() + (std::size_t(y) * dw + x) * 4;
            if (a > 0) { d[0] = std::uint8_t(std::clamp(r / a + .5, 0.0, 255.0)); d[1] = std::uint8_t(std::clamp(g / a + .5, 0.0, 255.0)); d[2] = std::uint8_t(std::clamp(b / a + .5, 0.0, 255.0)); }
            d[3] = std::uint8_t(std::clamp(n > 0 ? a / n + .5 : 0.0, 0.0, 255.0));
        }
    }
    return out;
}
// A picture fitted in a width x height sheet with a clear border (the retail shader clamps its stamp UVs), as decode_graphic fits one.
SkateTexture fit_rgba(const std::uint8_t* src, std::uint32_t w, std::uint32_t h, std::size_t stride, std::uint32_t width, std::uint32_t height) {
    SkateTexture image;
    image.width = width;
    image.height = height;
    image.rgba.assign(std::size_t(width) * height * 4, 0);
    if (!w || !h || width < 5 || height < 5) return image;
    const double fit = std::min(double(width - 4) / w, double(height - 4) / h);
    const auto fw = std::clamp(static_cast<std::uint32_t>(w * fit + .5), 1u, width - 4);
    const auto fh = std::clamp(static_cast<std::uint32_t>(h * fit + .5), 1u, height - 4);
    const auto pixels = resample_rgba(src, w, h, stride, fw, fh);
    const auto left = (width - fw) / 2, top = (height - fh) / 2;
    for (std::uint32_t y = 0; y < fh; ++y)
        std::copy_n(pixels.data() + std::size_t(y) * fw * 4, std::size_t(fw) * 4, image.rgba.data() + (std::size_t(top + y) * width + left) * 4);
    return image;
}
} // namespace

SkateTexture scale_cas_sheet(const SkateTexture& sheet, std::uint32_t width, std::uint32_t height) {
    SkateTexture out;
    out.name = sheet.name;
    if (!sheet.width || !sheet.height || sheet.rgba.size() < std::size_t(sheet.width) * sheet.height * 4 || !width || !height) return out;
    out.width = width;
    out.height = height;
    out.rgba = width == sheet.width && height == sheet.height ? sheet.rgba : resample_rgba(sheet.rgba.data(), sheet.width, sheet.height, std::size_t(sheet.width) * 4, width, height);
    return out;
}

#ifdef _WIN32
namespace {
using Microsoft::WRL::ComPtr;
using VideoTime = std::chrono::duration<std::int64_t, std::ratio<1, 10000000>>;
constexpr auto frame_interval = std::chrono::microseconds(33333);

struct MediaFoundation {
    HRESULT apartment = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool opened = (SUCCEEDED(apartment) || apartment == RPC_E_CHANGED_MODE) && SUCCEEDED(MFStartup(MF_VERSION));
    ~MediaFoundation() {
        if (opened) MFShutdown();
        if (SUCCEEDED(apartment)) CoUninitialize();
    }
};

class VideoReader {
public:
    enum class Status { picture, skip, end, error };
    struct Frame { ComPtr<IMFSample> sample; LONGLONG time{}, duration{}; };

    bool open(const std::filesystem::path& path) {
        if (!platform_.opened || path.empty()) return false;
        ComPtr<IMFAttributes> attributes;
        ComPtr<IMFMediaType> wanted, native;
        UINT32 w = 0, h = 0;
        return SUCCEEDED(MFCreateAttributes(&attributes, 1)) &&
               SUCCEEDED(attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE)) &&
               SUCCEEDED(MFCreateSourceReaderFromURL(path.c_str(), attributes.Get(), &reader_)) &&
               SUCCEEDED(reader_->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE)) &&
               SUCCEEDED(reader_->SetStreamSelection(stream, TRUE)) &&
               SUCCEEDED(reader_->GetNativeMediaType(stream, 0, &native)) &&
               SUCCEEDED(MFGetAttributeSize(native.Get(), MF_MT_FRAME_SIZE, &w, &h)) && valid_size(w, h) &&
               SUCCEEDED(MFCreateMediaType(&wanted)) &&
               SUCCEEDED(wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video)) &&
               SUCCEEDED(wanted->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32)) &&
               SUCCEEDED(reader_->SetCurrentMediaType(stream, nullptr, wanted.Get())) && refresh_format();
    }

    Status read(Frame& out) {
        DWORD flags = 0;
        LONGLONG timestamp = 0;
        ComPtr<IMFSample> sample;
        if (FAILED(reader_->ReadSample(stream, 0, nullptr, &flags, &timestamp, &sample)) ||
            (flags & MF_SOURCE_READERF_ERROR)) return Status::error;
        if ((flags & (MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED | MF_SOURCE_READERF_NATIVEMEDIATYPECHANGED)) &&
            !refresh_format()) return Status::error;
        if (!sample) return (flags & MF_SOURCE_READERF_ENDOFSTREAM) ? Status::end : Status::skip;
        out = {std::move(sample), timestamp, 0};
        out.sample->GetSampleDuration(&out.duration);
        return Status::picture;
    }

    bool rewind() {
        PROPVARIANT start{};
        start.vt = VT_I8;
        return SUCCEEDED(reader_->SetCurrentPosition(GUID_NULL, start));
    }
    // ==== moving pictures ==== the clip's length (100 ns units) as its container gives it
    std::optional<LONGLONG> duration() const {
        PROPVARIANT value;
        PropVariantInit(&value);
        std::optional<LONGLONG> out;
        if (SUCCEEDED(reader_->GetPresentationAttribute(static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE), MF_PD_DURATION, &value)) && value.vt == VT_UI8)
            out = static_cast<LONGLONG>(value.uhVal.QuadPart);
        PropVariantClear(&value);
        return out;
    }

    std::optional<SkateTexture> pixels(const Frame& frame, std::uint32_t width, std::uint32_t height) const {
        if (width < 5 || height < 5 || width > 2048 || height > 2048) return std::nullopt;
        ComPtr<IMFMediaBuffer> buffer;
        if (FAILED(frame.sample->ConvertToContiguousBuffer(&buffer))) return std::nullopt;
        BufferLock lock{buffer.Get()};
        if (!lock.open(stride_, width_, height_)) return std::nullopt;

        SkateTexture image;
        image.width = width;
        image.height = height;
        image.rgba.resize(std::size_t(width) * height * 4);
        // Only the display aperture is picture: H.264 pads 1080 to 1088 rows (and odd sizes to 16).
        const double fit = std::min(double(width - 4) / view_w_, double(height - 4) / view_h_);
        const auto w = std::clamp(static_cast<std::uint32_t>(view_w_ * fit + .5), 1u, width - 4);
        const auto h = std::clamp(static_cast<std::uint32_t>(view_h_ * fit + .5), 1u, height - 4);
        const auto x0 = (width - w) / 2, y0 = (height - h) / 2;
        // Read RGB32 in BGRA byte order. The fourth byte is padding, so video is opaque.
        // Shrinking averages every source pixel under the output pixel (box filter), so detail is
        // kept instead of dropped; at 1:1 or when enlarging it reads the nearest source pixel.
        for (std::uint32_t y = 0; y < h; ++y) {
            const std::uint32_t sy0 = view_y_ + std::uint32_t(std::uint64_t(y) * view_h_ / h);
            const std::uint32_t sy1 = std::max(sy0 + 1, view_y_ + std::uint32_t(std::uint64_t(y + 1) * view_h_ / h));
            auto* dst = image.rgba.data() + (std::size_t(y + y0) * width + x0) * 4;
            for (std::uint32_t x = 0; x < w; ++x, dst += 4) {
                const std::uint32_t sx0 = view_x_ + std::uint32_t(std::uint64_t(x) * view_w_ / w);
                const std::uint32_t sx1 = std::max(sx0 + 1, view_x_ + std::uint32_t(std::uint64_t(x + 1) * view_w_ / w));
                std::uint32_t r = 0, g = 0, b = 0;
                for (std::uint32_t sy = sy0; sy < sy1; ++sy) {
                    const auto* src = lock.top + std::ptrdiff_t(sy) * lock.stride + std::size_t(sx0) * 4;
                    for (std::uint32_t sx = sx0; sx < sx1; ++sx, src += 4) { b += src[0]; g += src[1]; r += src[2]; }
                }
                const std::uint32_t n = (sy1 - sy0) * (sx1 - sx0), half = n / 2;
                dst[0] = std::uint8_t((r + half) / n); dst[1] = std::uint8_t((g + half) / n);
                dst[2] = std::uint8_t((b + half) / n); dst[3] = 255;
            }
        }
        return image;
    }

private:
    static constexpr DWORD stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    MediaFoundation platform_;
    ComPtr<IMFSourceReader> reader_;
    UINT32 width_{}, height_{};
    UINT32 view_x_{}, view_y_{}, view_w_{}, view_h_{}; // the display aperture inside the decoded frame
    LONG stride_{};

    static bool valid_size(UINT32 w, UINT32 h) { return w && h && w <= 4096 && h <= 4096; }
    bool refresh_format() {
        ComPtr<IMFMediaType> type;
        GUID subtype{};
        UINT32 pitch = 0;
        if (FAILED(reader_->GetCurrentMediaType(stream, &type)) || FAILED(type->GetGUID(MF_MT_SUBTYPE, &subtype)) ||
            subtype != MFVideoFormat_RGB32 || FAILED(MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &width_, &height_)) ||
            !valid_size(width_, height_)) return false;
        if (SUCCEEDED(type->GetUINT32(MF_MT_DEFAULT_STRIDE, &pitch))) stride_ = std::bit_cast<LONG>(pitch);
        else if (FAILED(MFGetStrideForBitmapInfoHeader(MFVideoFormat_RGB32.Data1, width_, &stride_))) return false;
        view_x_ = view_y_ = 0;
        view_w_ = width_;
        view_h_ = height_;
        // The converted RGB32 type often drops the aperture; the stream's native (compressed) type carries it.
        ComPtr<IMFMediaType> native;
        reader_->GetNativeMediaType(stream, static_cast<DWORD>(MF_SOURCE_READER_CURRENT_TYPE_INDEX), &native);
        const auto aperture = [&](IMFMediaType* source) {
            MFVideoArea area{};
            for (const GUID& key : {MF_MT_MINIMUM_DISPLAY_APERTURE, MF_MT_GEOMETRIC_APERTURE}) {
                if (!source || FAILED(source->GetBlob(key, reinterpret_cast<UINT8*>(&area), sizeof area, nullptr))) continue;
                const LONG x = area.OffsetX.value, y = area.OffsetY.value; // whole-pixel offsets (fract is unused for apertures)
                if (x < 0 || y < 0 || area.Area.cx <= 0 || area.Area.cy <= 0 ||
                    UINT32(x) + UINT32(area.Area.cx) > width_ || UINT32(y) + UINT32(area.Area.cy) > height_) continue;
                view_x_ = UINT32(x); view_y_ = UINT32(y); view_w_ = UINT32(area.Area.cx); view_h_ = UINT32(area.Area.cy);
                return true;
            }
            return false;
        };
        if (!aperture(type.Get())) aperture(native.Get());
        return true;
    }

    struct BufferLock {
        IMFMediaBuffer* buffer;
        ComPtr<IMF2DBuffer2> two_d;
        BYTE* top = nullptr;
        LONG stride = 0;
        bool locked = false;

        bool open(LONG default_stride, UINT32 w, UINT32 h) {
            BYTE* start = nullptr;
            DWORD bytes = 0;
            if (SUCCEEDED(buffer->QueryInterface(IID_PPV_ARGS(two_d.GetAddressOf())))) {
                locked = SUCCEEDED(two_d->Lock2DSize(MF2DBuffer_LockFlags_Read, &top, &stride, &start, &bytes));
            } else {
                locked = SUCCEEDED(buffer->Lock(&start, nullptr, &bytes));
                stride = default_stride;
                top = start;
                const auto bottom = -std::int64_t(stride) * (h - 1u);
                if (locked && stride < 0 && bottom < bytes) top += bottom;
            }
            if (!locked) return false;
            const auto delta = std::int64_t(stride) * (h - 1u);
            const auto first = std::int64_t(top - start);
            const auto row_bytes = std::uint64_t(w) * 4;
            return std::uint64_t(std::abs(std::int64_t(stride))) >= row_bytes &&
                   std::min(first, first + delta) >= 0 && std::uint64_t(std::max(first, first + delta)) + row_bytes <= bytes;
        }
        ~BufferLock() {
            if (locked) { if (two_d) two_d->Unlock2D(); else buffer->Unlock(); }
        }
    };
};

// ==== moving pictures ==== (user 2026-12-10: "add support for GIFs") An animated GIF read by Windows' own decoder (WIC): each frame drawn
// on the logical screen at its place, the previous one disposed of as its control block says (keep, clear to clear, or restore what
// was there), shown for its delay (under 20 ms as 100 ms, as browsers play them).
class GifReader {
public:
    bool open(const std::filesystem::path& path) {
        if (FAILED(com_.result) && com_.result != RPC_E_CHANGED_MODE) return false;
        GUID format{};
        UINT count = 0;
        if (path.empty() || FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory_.GetAddressOf()))) ||
            FAILED(factory_->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder_)) ||
            FAILED(decoder_->GetContainerFormat(&format)) || format != GUID_ContainerFormatGif || FAILED(decoder_->GetFrameCount(&count)) || !count)
            return false;
        width_ = height_ = 0;
        ComPtr<IWICMetadataQueryReader> screen;
        if (SUCCEEDED(decoder_->GetMetadataQueryReader(&screen))) { width_ = number(screen.Get(), L"/logscrdesc/Width"); height_ = number(screen.Get(), L"/logscrdesc/Height"); }
        frames_.clear();
        for (UINT i = 0; i < count && i < max_frames; ++i) {
            ComPtr<IWICBitmapFrameDecode> frame;
            if (FAILED(decoder_->GetFrame(i, &frame))) break;
            Frame f;
            UINT w = 0, h = 0;
            frame->GetSize(&w, &h);
            f.w = w; f.h = h;
            ComPtr<IWICMetadataQueryReader> meta;
            if (SUCCEEDED(frame->GetMetadataQueryReader(&meta))) {
                f.x = number(meta.Get(), L"/imgdesc/Left");
                f.y = number(meta.Get(), L"/imgdesc/Top");
                const auto delay = number(meta.Get(), L"/grctlext/Delay") * 10;
                f.ms = delay < 20 ? 100 : delay;
                f.disposal = number(meta.Get(), L"/grctlext/Disposal");
            }
            if (!width_ || !height_) { width_ = std::max(width_, f.x + f.w); height_ = std::max(height_, f.y + f.h); }
            frames_.push_back(f);
        }
        if (frames_.empty() || !width_ || !height_ || width_ > 4096 || height_ > 4096) return false;
        rewind();
        return true;
    }
    std::size_t frames() const { return frames_.size(); }
    std::uint32_t width() const { return width_; }
    std::uint32_t height() const { return height_; }
    std::uint64_t pass_ms() const { std::uint64_t ms = 0; for (const auto& f : frames_) ms += f.ms; return ms; }
    void rewind() { next_ = 0; canvas_.assign(std::size_t(width_) * height_ * 4, 0); saved_.clear(); }
    // The next frame composited (the first again after the last): its time on screen, 0 when it does not decode.
    std::uint32_t next() {
        if (frames_.empty()) return 0;
        if (next_ >= frames_.size()) rewind();
        if (next_ > 0) { // the previous frame's disposal
            const auto& p = frames_[next_ - 1];
            if (p.disposal == 2) clear(p);
            else if (p.disposal == 3 && saved_.size() == canvas_.size()) canvas_ = saved_;
        }
        const auto& f = frames_[next_];
        if (f.disposal == 3) saved_ = canvas_;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        if (FAILED(decoder_->GetFrame(static_cast<UINT>(next_), &frame)) || FAILED(factory_->CreateFormatConverter(&converter)) ||
            FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
            return 0;
        std::vector<std::uint8_t> pixels(std::size_t(f.w) * f.h * 4);
        if (FAILED(converter->CopyPixels(nullptr, f.w * 4, static_cast<UINT>(pixels.size()), pixels.data()))) return 0;
        for (std::uint32_t y = 0; y < f.h && f.y + y < height_; ++y)
            for (std::uint32_t x = 0; x < f.w && f.x + x < width_; ++x) {
                const auto* s = pixels.data() + (std::size_t(y) * f.w + x) * 4;
                if (s[3] < 128) continue; // a GIF's transparency is one index: keep what is under it
                std::copy_n(s, 4, canvas_.data() + (std::size_t(f.y + y) * width_ + f.x + x) * 4);
            }
        ++next_;
        return f.ms;
    }
    const std::vector<std::uint8_t>& canvas() const { return canvas_; }

private:
    struct Com {
        HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ~Com() { if (SUCCEEDED(result)) CoUninitialize(); }
    };
    struct Frame { std::uint32_t x = 0, y = 0, w = 0, h = 0, ms = 100, disposal = 0; };
    static constexpr std::size_t max_frames = 4096;
    Com com_;
    ComPtr<IWICImagingFactory> factory_;
    ComPtr<IWICBitmapDecoder> decoder_;
    std::vector<Frame> frames_;
    std::uint32_t width_ = 0, height_ = 0;
    std::size_t next_ = 0;
    std::vector<std::uint8_t> canvas_, saved_;

    static std::uint32_t number(IWICMetadataQueryReader* q, const wchar_t* name) {
        PROPVARIANT v;
        PropVariantInit(&v);
        std::uint32_t out = 0;
        if (SUCCEEDED(q->GetMetadataByName(name, &v))) {
            if (v.vt == VT_UI1) out = v.bVal;
            else if (v.vt == VT_UI2) out = v.uiVal;
            else if (v.vt == VT_UI4) out = v.ulVal;
        }
        PropVariantClear(&v);
        return out;
    }
    void clear(const Frame& f) {
        for (std::uint32_t y = f.y; y < f.y + f.h && y < height_; ++y)
            for (std::uint32_t x = f.x; x < f.x + f.w && x < width_; ++x) std::fill_n(canvas_.data() + (std::size_t(y) * width_ + x) * 4, 4, std::uint8_t(0));
    }
};

bool is_gif(const std::filesystem::path& path) {
    auto ext = path.extension().wstring();
    for (auto& c : ext) c = static_cast<wchar_t>(std::towlower(c));
    return ext == L".gif";
}
} // namespace
#endif

std::optional<SkateTexture> local_cas_video_poster(const std::filesystem::path& path, std::uint32_t width, std::uint32_t height) {
#ifdef _WIN32
    if (is_gif(path)) { // ==== moving pictures ==== a GIF's first frame
        if (width < 5 || height < 5 || width > 2048 || height > 2048) return std::nullopt;
        GifReader gif;
        if (!gif.open(path) || !gif.next()) return std::nullopt;
        return fit_rgba(gif.canvas().data(), gif.width(), gif.height(), std::size_t(gif.width()) * 4, width, height);
    }
    VideoReader reader;
    if (!reader.open(path)) return std::nullopt;
    for (unsigned i = 0; i < 32; ++i) {
        VideoReader::Frame frame;
        const auto status = reader.read(frame);
        if (status == VideoReader::Status::picture) return reader.pixels(frame, width, height);
        if (status != VideoReader::Status::skip) break;
    }
#endif
    return std::nullopt;
}

// ==== custom pictures online ==== a moving picture's length and frames for another player's game (online_items.hpp make_picture_item)
std::optional<std::uint32_t> local_cas_movie_ms(std::string_view reference) {
#ifdef _WIN32
    const auto path = local_cas_graphic_path(reference);
    if (path.empty()) return std::nullopt;
    if (is_gif(path)) {
        GifReader gif;
        if (!gif.open(path)) return std::nullopt;
        return static_cast<std::uint32_t>(std::min<std::uint64_t>(gif.pass_ms(), 3600000));
    }
    VideoReader reader;
    if (!reader.open(path)) return std::nullopt;
    if (const auto d = reader.duration(); d && *d > 0) return static_cast<std::uint32_t>(std::min<LONGLONG>(*d / 10000, 3600000));
#else
    (void)reference;
#endif
    return std::nullopt;
}

std::optional<CasMovieFrames> sample_local_cas_movie(std::string_view reference, std::uint32_t side, std::uint32_t frame_ms, std::uint32_t max_frames) {
#ifdef _WIN32
    const auto path = local_cas_graphic_path(reference);
    if (path.empty() || side < 8 || side > 2048 || !frame_ms || !max_frames) return std::nullopt;
    CasMovieFrames out;
    out.frame_ms = frame_ms;
    // each target time k * frame_ms takes the frame on screen then (a frame [t, t + d) covers the targets in it)
    std::uint64_t target = 0;
    const auto take = [&](std::uint64_t start, std::uint64_t length, const auto& picture) {
        std::optional<SkateTexture> made;
        while (out.frames.size() < max_frames && target < start + std::max<std::uint64_t>(length, 1)) {
            if (!made) { made = picture(); if (!made) return false; }
            out.frames.push_back(*made);
            target += frame_ms;
        }
        return true;
    };
    if (is_gif(path)) {
        GifReader gif;
        if (!gif.open(path)) return std::nullopt;
        std::uint64_t at = 0;
        for (std::size_t i = 0; i < gif.frames() && out.frames.size() < max_frames; ++i) {
            const auto ms = gif.next();
            if (!ms) break;
            if (!take(at, ms, [&]() -> std::optional<SkateTexture> { return fit_rgba(gif.canvas().data(), gif.width(), gif.height(), std::size_t(gif.width()) * 4, side, side); })) break;
            at += ms;
        }
    } else {
        VideoReader reader;
        if (!reader.open(path)) return std::nullopt;
        std::optional<LONGLONG> first;
        for (unsigned guard = 0; out.frames.size() < max_frames && guard < 200000; ++guard) {
            VideoReader::Frame frame;
            const auto status = reader.read(frame);
            if (status == VideoReader::Status::skip) continue;
            if (status != VideoReader::Status::picture) break;
            if (!first) first = frame.time;
            const auto start = static_cast<std::uint64_t>(std::max<LONGLONG>(0, frame.time - *first) / 10000);
            const auto length = static_cast<std::uint64_t>(std::clamp<LONGLONG>(frame.duration, 0, 10000000) / 10000);
            if (!take(start, length ? length : 33, [&] { return reader.pixels(frame, side, side); })) break;
        }
    }
    if (out.frames.empty()) return std::nullopt;
    return out;
#else
    (void)reference; (void)side; (void)frame_ms; (void)max_frames;
    return std::nullopt;
#endif
}

struct LocalCasVideo::Impl {
    std::atomic<std::shared_ptr<const SkateTexture>> latest;
    std::shared_ptr<const CasVideoPainter> painter; // ==== moving grip ==== (set before the worker starts)
    std::jthread worker;

    Impl(std::string reference, std::uint32_t width, std::uint32_t height, std::shared_ptr<const CasVideoPainter> paint = {})
        : painter(std::move(paint)), worker([this, reference = std::move(reference), width, height](std::stop_token stop) {
#ifdef _WIN32
            try { play(reference, width, height, stop); }
            catch (const std::exception& e) { std::clog << "CAS_GRAPHIC video stopped: " << e.what() << '\n'; }
#endif
        }) {}

#ifdef _WIN32
    using Clock = std::chrono::steady_clock;
    // A frame becomes the latest; with a painter, the whole texture painted from it (on this worker: the renderer only copies it)
    void store(std::shared_ptr<const SkateTexture> frame) {
        if (frame && painter) frame = std::make_shared<const SkateTexture>(painter->paint(*frame));
        latest.store(std::move(frame), std::memory_order_release);
    }
    // ==== custom pictures online ==== another player's picture: its frames in turn, each for frame_ms (scaled when the decal is
    // another size than they are)
    void play_streamed(const StreamedCasGraphic& movie, std::uint32_t width, std::uint32_t height, std::stop_token stop) {
        std::mutex mutex;
        std::condition_variable_any wake;
        std::unique_lock lock(mutex);
        const auto frame = [&](std::size_t i) -> std::shared_ptr<const SkateTexture> {
            const auto& f = movie.frames[i];
            if (!f || (f->width == width && f->height == height)) return f;
            return std::make_shared<const SkateTexture>(scale_cas_sheet(*f, width, height));
        };
        if (movie.frames.size() == 1) { store(frame(0)); wake.wait(lock, stop, [] { return false; }); return; }
        auto due = Clock::now();
        for (std::size_t i = 0; !stop.stop_requested(); i = (i + 1) % movie.frames.size()) {
            if (auto f = frame(i)) store(std::move(f));
            due += std::chrono::milliseconds(std::clamp<std::uint32_t>(movie.frame_ms, 20, 1000));
            if (due < Clock::now()) due = Clock::now(); // (behind: no catching up)
            wake.wait_until(lock, stop, due, [] { return false; });
        }
    }
    // ==== moving pictures ==== a GIF of the player's: each frame for its delay, looped
    void play_gif(const std::filesystem::path& path, std::uint32_t width, std::uint32_t height, std::stop_token stop) {
        GifReader gif;
        if (!gif.open(path)) return;
        std::mutex mutex;
        std::condition_variable_any wake;
        std::unique_lock lock(mutex);
        const auto publish = [&] { store(std::make_shared<const SkateTexture>(fit_rgba(gif.canvas().data(), gif.width(), gif.height(), std::size_t(gif.width()) * 4, width, height))); };
        if (gif.frames() == 1) { if (gif.next()) publish(); wake.wait(lock, stop, [] { return false; }); return; }
        auto due = Clock::now();
        while (!stop.stop_requested()) {
            const auto ms = gif.next();
            if (!ms) break;
            publish();
            due += std::chrono::milliseconds(ms);
            if (due < Clock::now()) due = Clock::now();
            wake.wait_until(lock, stop, due, [] { return false; });
        }
    }
    void play(const std::string& reference, std::uint32_t width, std::uint32_t height, std::stop_token stop) {
        if (const auto streamed = streamed_cas_graphic(reference)) { play_streamed(*streamed, width, height, stop); return; }
        if (const auto path = local_cas_graphic_path(reference); is_gif(path)) { play_gif(path, width, height, stop); return; }
        VideoReader reader;
        if (!reader.open(local_cas_graphic_path(reference))) return;
        std::mutex mutex;
        std::condition_variable_any wake;
        std::unique_lock lock(mutex);
        auto start = Clock::now(), previous = Clock::time_point::min();
        std::optional<LONGLONG> first_time;
        auto end = start;
        while (!stop.stop_requested()) {
            VideoReader::Frame frame;
            const auto status = reader.read(frame);
            if (status == VideoReader::Status::skip) continue;
            if (status == VideoReader::Status::error) break;
            if (status == VideoReader::Status::end) {
                if (!first_time || !reader.rewind()) break;
                wake.wait_until(lock, stop, end, [] { return false; });
                start = Clock::now();
                previous = Clock::time_point::min();
                first_time.reset();
                continue;
            }
            if (!first_time) first_time = frame.time;
            // Clamp malformed time stamps before duration conversion. A normal clip loops at its actual end.
            constexpr LONGLONG max_time = 24LL * 60 * 60 * 10000000;
            if (frame.time < -max_time || frame.time > max_time) break;
            const auto due = start + VideoTime{std::max<LONGLONG>(0, frame.time - *first_time)};
            end = due + std::max(VideoTime{std::clamp(frame.duration, 0LL, max_time)}, VideoTime{frame_interval});
            if (previous != Clock::time_point::min() && due - previous < frame_interval) continue;
            auto image = reader.pixels(frame, width, height);
            if (!image) break;
            wake.wait_until(lock, stop, due, [] { return false; });
            if (stop.stop_requested()) break;
            store(std::make_shared<const SkateTexture>(std::move(*image)));
            previous = due;
        }
    }
#endif
};

LocalCasVideo::LocalCasVideo(std::string reference, std::uint32_t width, std::uint32_t height)
    : impl_(std::make_unique<Impl>(std::move(reference), width, height)) {}
LocalCasVideo::LocalCasVideo(std::shared_ptr<const CasVideoPainter> painter)
    : impl_(painter ? std::make_unique<Impl>(painter->source, painter->width, painter->height, painter) : std::make_unique<Impl>(std::string(), 0u, 0u)) {}
LocalCasVideo::~LocalCasVideo() = default;
std::shared_ptr<const SkateTexture> LocalCasVideo::latest() const { return impl_->latest.load(std::memory_order_acquire); }

} // namespace skate3::assets
