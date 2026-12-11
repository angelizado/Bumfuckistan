/* SPDX-License-Identifier: GPL-3.0-only */
/* ==== plugins ==== The ABI between the game and a plugin mod (HOST, Community Edition; docs/MODDING.md "Plugin mods",
 * research/modding/PLUGINS.md).
 *
 * A plugin mod is code that ships in its .sce instead of in the game (user, 2026-12-08: "pack as much code into the sce ... so were not
 * wasting compile time on fun code"): a .sce of type "plugin" holding mod/plugin.dll (x64), signed with the Community Edition release key
 * (mod/plugin.dll.sig; the launcher installs only signed plugins). The launcher copies each enabled plugin pack into gamedata\plugins\<id>;
 * the game loads every plugin it finds there and lists each one on Game Settings > Mods like a built-in mod, with the rows the plugin
 * declares. Without the pack the mod does not exist: no Mods entry, no code.
 *
 * Everything crosses this C interface (no C++ types: the plugin has its own C runtime and heap). Strings the game passes are valid for
 * the call; strings and tables the plugin returns stay valid while the plugin is loaded. Coordinates are the game's world: metres, +y up.
 * One export: `s3_plugin_api` (S3PluginGetApi). The game calls it with its ABI version; the plugin returns its table, or NULL when it
 * cannot work with that version. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define S3PLUGIN_ABI_VERSION 1u
#define S3PLUGIN_ENTRY "s3_plugin_api"

/* A hit of the game's world collision. */
typedef struct S3PluginHit {
    float fraction;    /* 0..1 along the sweep */
    float position[3]; /* the contact point */
    float normal[3];   /* unit, pointing out of the surface toward the swept sphere */
} S3PluginHit;

/* What the game offers the plugin (valid while it is loaded). */
typedef struct S3PluginHost {
    uint32_t abi_version; /* S3PLUGIN_ABI_VERSION */
    uint32_t size;        /* sizeof(S3PluginHost) */
    void* context;
    /* A line for the game's log (written as "PLUGIN <id>: <line>"). */
    void (*log)(void* context, const char* line);
    /* A sphere of `radius` metres swept from `a` to `b` through the world's collision (TU3's fat-line query: the ground, buildings,
     * rails, props): 1 and *hit for the first contact along the way, 0 when the way is free. */
    int (*sweep)(void* context, const float a[3], const float b[3], float radius, S3PluginHit* hit);
    const char* pack_dir; /* the pack's folder (UTF-8): its mod\ holds the plugin's own files */
    const char* data_dir; /* the player's folder for this mod (local\mod-data\<id>, UTF-8; may not exist yet) */
    const char* test;     /* test aid: the env SKATE3_PLUGIN_TEST ("" when unset) */
} S3PluginHost;

/* One row of the mod's page on Game Settings > Mods: a choice between named values (left / right step through them). The game keeps
 * the picked index in the mod's storage under `key` and tells the plugin (set_setting) before the first frame and on every change. */
typedef struct S3PluginSetting {
    const char* key;        /* saved under this key: letters, digits, '_' */
    const char* title;      /* the row's title */
    const char* values;     /* the choices, '\n' between them */
    uint32_t default_index; /* 0-based */
} S3PluginSetting;

/* The game's frame, as the plugin sees it (frame() is called once every presented frame while the plugin is loaded). */
typedef struct S3PluginFrame {
    uint32_t size;        /* sizeof(S3PluginFrame) */
    uint32_t scene;       /* counts map loads / travels: a new value = a new scene (start over) */
    uint32_t enabled;     /* the mod is switched on (Game Settings > Mods > <mod> > Enabled) */
    uint32_t allowed;     /* the plugin may take the player now: free roam (not a challenge, a cutscene, the Replay Editor, a demo,
                             an online challenge's round, the park editor; an online free skate is free roam: the other games
                             see the player as a T-posing skater at `focus`, facing the view's horizontal way, no board) */
    uint32_t held;        /* the game is held (paused, a menu, loading): nothing moves this frame */
    uint32_t hidden;      /* a hidden test run (no window input) */
    double seconds;       /* game time since the last frame (0 while held) */
    /* the pad (XInput's layout: wButtons bits, triggers 0..255, sticks -32768..32767); zero without a pad */
    uint32_t pad_connected;
    uint16_t buttons;
    uint8_t left_trigger, right_trigger;
    int16_t lx, ly, rx, ry;
    uint8_t keys[256];    /* virtual keys held now (1), the game window in front; the mouse buttons as VK_LBUTTON .. VK_XBUTTON2 */
    float mouse_dx, mouse_dy; /* window pixels the mouse moved since the last frame while the plugin held it (capture_mouse) */
    float wheel;          /* mouse wheel notches this frame (+ = rolled away) */
    float player[3];      /* the player's skater (the board while on it, else his feet), metres */
    float camera[3];      /* the game camera's position */
    float camera_forward[3]; /* and its unit view direction */
    float aspect;         /* the view's width / height */
} S3PluginFrame;

/* What the plugin wants this frame (zeroed by the game before each frame()). */
typedef struct S3PluginOutput {
    uint32_t possess;          /* 1: the plugin has the player: his skater held still and hidden, the view and world streaming below */
    float eye[3];              /* possess: the view's position */
    float forward[3];          /*          its unit direction */
    float fov_y_degrees;       /*          vertical field of view (0: the game's) */
    float focus[3];            /*          the world streams around this point */
    uint32_t place;            /* 1: put the player's skater here, on foot, now (also when giving him back: possess 0) */
    float place_at[3];         /*    his feet */
    float place_forward[3];    /*    the way he faces (horizontal) */
    uint32_t capture_mouse;    /* 1: hide the cursor and hold it in the window (mouse_dx / dy) */
    uint32_t crosshair;        /* 1: a small cross in the middle of the screen */
    char hud[64];              /* a line of text at the bottom of the screen ("" = none) */
} S3PluginOutput;

typedef struct S3PluginApi {
    uint32_t abi_version; /* S3PLUGIN_ABI_VERSION */
    uint32_t size;        /* sizeof(S3PluginApi) */
    const char* version;  /* the plugin's own version, for the log */
    uint32_t setting_count;
    const S3PluginSetting* settings;
    /* One instance for the game's run (it lives across scenes). NULL: the plugin cannot start (it said why through host->log). */
    void* (*create)(const S3PluginHost* host);
    void (*destroy)(void* plugin);
    void (*set_setting)(void* plugin, const char* key, uint32_t index);
    void (*frame)(void* plugin, const S3PluginFrame* in, S3PluginOutput* out);
} S3PluginApi;

typedef const S3PluginApi* (*S3PluginGetApi)(uint32_t host_abi_version);

#ifdef __cplusplus
}
#endif
