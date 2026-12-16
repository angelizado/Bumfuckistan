#pragma once
#include "skate3/assets/text_edit.hpp"
#include "skate3/render/vk_renderer.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Minimal Win32 event capture for viewer hosts. Character input is queued as UTF-16.
namespace skate3::viewer {

struct Click { int x{}, y{}; };

class Win32Window {
public:
    // visible = false creates the window without showing it (no taskbar entry, no focus change).
    Win32Window(const std::wstring& title, int client_width, int client_height, bool visible = true, void* parent_window = nullptr);
    ~Win32Window();
    Win32Window(const Win32Window&) = delete;
    Win32Window& operator=(const Win32Window&) = delete;

    // Processes pending messages; returns false once the window was closed.
    bool pump();
    bool is_open() const { return open_; }
    // ==== TAS tools ==== (HOST) a tool window (the TAS editor popped out): its close button only closes it (hidden, is_open() false),
    // it does not end the game as the game window's does.
    void set_ends_game(bool ends) { ends_game_ = ends; }
    render::NativeWindow native() const;
    std::uint32_t width() const { return width_; }
    std::uint32_t height() const { return height_; }
    bool minimized() const { return minimized_; }
    bool consume_resized();

    bool key_down(int virtual_key) const;
    bool key_pressed(int virtual_key) const; // went down since the previous pump()
    // A fresh press (not an auto-repeat) of the key since the last take: kept until taken, however many pumps or skipped frames pass
    // (key_pressed is gone at the next pump, and needs the key's previous release to have been seen).
    bool take_key_press(int virtual_key);
    std::wstring consume_text(); // queued WM_CHAR/WM_UNICHAR input since the previous consume
    // Text entry (assets::TextEdit, the editor behind every typed entry): while enabled, the typed characters and the editing
    // keys (Backspace, Delete, Left, Right, Home, End, Ctrl+A / C / X / V) are queued in the order typed, with the system's key
    // repeat (WM_CHAR and every WM_KEYDOWN, so a held key repeats at the user's Windows rate). Enabling starts from an empty
    // queue, so the key that opened the entry is not typed into it.
    void set_text_keys(bool enabled);
    std::vector<assets::TextKey> consume_text_keys();
    assets::TextClipboard text_clipboard(); // the system clipboard's text, for TextEdit::apply (valid while this window lives)
    bool look_active() const { return right_button_; }
    std::pair<float, float> consume_mouse_delta();
    float consume_wheel();
    std::optional<Click> consume_click();
    // ==== replay studio ==== (HOST) the cursor in client pixels (where it last moved over the window) and the buttons held, for
    // the mouse-driven Replay Editor. `inside`: the cursor is over the client area (or a button is held with the mouse captured).
    struct MouseState {
        int x = 0, y = 0;
        bool inside = false, left = false, middle = false, right = false;
    };
    MouseState mouse() const { return mouse_; }

    void set_title(const std::wstring&);
    void set_client_size(int width, int height);
    void minimize();
    void restore();
    void close();
    // Alt+Enter: a borderless window covering its monitor, and back to the saved window (not for embedded child windows).
    void toggle_borderless();
    bool borderless() const { return borderless_; }
    // A double click on the window does what Alt+Enter does while enabled (the host: gameplay only, menus time their own).
    void set_double_click_fullscreen(bool enabled) { double_click_fullscreen_ = enabled; }

    // Called by the window procedure (WPARAM/LPARAM/LRESULT on x64).
    long long handle(void* hwnd, unsigned message, unsigned long long wparam, long long lparam);

private:
    void queue_text_key(unsigned long long virtual_key);
    void* hinstance_{};
    void* hwnd_{};
    void* parent_window_{};
    std::vector<assets::TextKey> text_keys_;
    bool text_keys_enabled_ = false;
    std::uint32_t width_{}, height_{};
    bool open_ = true, resized_ = false, minimized_ = false, right_button_ = false, borderless_ = false;
    bool closed_by_program_ = false; // ==== closing ==== close() posted the WM_CLOSE (not the player)
    bool ends_game_ = true;          // ==== TAS tools ==== false: a tool window (set_ends_game)
    std::array<std::uint8_t, 64> saved_placement_{}; // WINDOWPLACEMENT before going borderless
    std::array<bool, 256> down_{}, pressed_{}, latched_{};
    std::wstring text_input_;
    int last_x_{}, last_y_{};
    float dx_{}, dy_{}, wheel_{};
    std::optional<Click> click_;
    MouseState mouse_;
    bool tracking_leave_ = false; // TrackMouseEvent(TME_LEAVE) armed
    bool double_click_fullscreen_ = false;
    long last_press_time_ = -0x40000000; // GetMessageTime of the last left press (LONG)
    Click last_press_;
    void release_capture_if_idle();
};

} // namespace skate3::viewer
