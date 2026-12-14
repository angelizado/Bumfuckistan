/* SPDX-License-Identifier: GPL-3.0-only */
/* ==== TAS ==== The ABI between the game and the TAS core (HOST, Community Edition; docs/TAS.md, research/TAS.md).
 *
 * The TAS tools are a mod. Their core (the input movie and its takes, every edit, stitching, the .s3tas reader / writer, the per-tick
 * input decision and the playback controls) is a DLL whose source is not in this repository: the repository and the game carry it only
 * encrypted (tas/sealed/tas_core.sealed, AES-256-GCM). The key is in the TAS mod (a .sce, type "tas"); without it the core cannot be
 * opened and the TAS cannot be used. Everything the game does with the core goes through this C interface (no C++ types cross it:
 * the core has its own C runtime and heap), so this file is the whole contract. tas/src/core_loader.cpp opens and maps it.
 *
 * Ticks count from 0 at the run's start (the map's load at the TAS run's spawn). A take is one movie: a row (S3TasPad) per tick. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define S3TAS_ABI_VERSION 2u /* 2: markers, RERUN to a given tick */
#define S3TAS_NONE UINT64_MAX /* "no tick" */

/* One tick's pad: XInput's layout (wButtons bits, triggers 0..255, sticks -32768..32767). */
typedef struct S3TasPad {
    uint16_t buttons;
    uint8_t left_trigger, right_trigger;
    int16_t lx, ly, rx, ry;
    uint8_t flags; /* bit 0: the pad's subtype-7 bit (replay::demo::Row::subtype_7) */
    uint8_t reserved[3];
} S3TasPad;

/* Channels: an edit's target, what recording overwrites. */
enum {
    S3TAS_CH_LX = 1u << 0,
    S3TAS_CH_LY = 1u << 1,
    S3TAS_CH_RX = 1u << 2,
    S3TAS_CH_RY = 1u << 3,
    S3TAS_CH_LT = 1u << 4,
    S3TAS_CH_RT = 1u << 5,
    S3TAS_CH_BUTTONS = 1u << 6, /* the buttons named by a mask beside it */
    S3TAS_CH_ALL = 0x7Fu
};

enum S3TasMode {
    S3TAS_MODE_PLAY = 0,  /* the ticks read the take */
    S3TAS_MODE_RECORD = 1 /* the ticks read the player's pad, written into the take (the record channels; the rest from the take) */
};

/* What the game does this frame (s3tas frame()). */
typedef struct S3TasControl {
    uint32_t mode;      /* S3TasMode */
    uint32_t paused;    /* the game is held (no ticks but `step`) */
    uint32_t step;      /* ticks to run this frame while paused (frame advance) */
    uint32_t restart;   /* 1: the run must start again from tick 0 (the game reloads the run's start), then seek */
    uint64_t seek_to;   /* S3TAS_NONE, else run as fast as possible up to this tick (unseen), then hold there */
    double speed;       /* game time per real time while playing (1 = full speed, 0.25 = a quarter) */
} S3TasControl;

/* Playback actions (keys, the editor's buttons). */
enum S3TasAction {
    S3TAS_ACT_TOGGLE_PAUSE = 1,
    S3TAS_ACT_PAUSE = 2,
    S3TAS_ACT_RESUME = 3,
    S3TAS_ACT_FRAME_ADVANCE = 4,  /* arg: ticks (0 = 1) */
    S3TAS_ACT_SPEED_UP = 5,
    S3TAS_ACT_SPEED_DOWN = 6,
    S3TAS_ACT_SPEED_SET = 7,      /* arg: percent (1..400) */
    S3TAS_ACT_TOGGLE_RECORD = 8,
    S3TAS_ACT_PLAY = 9,           /* mode play */
    S3TAS_ACT_RECORD = 10,        /* mode record from the current tick */
    S3TAS_ACT_SEEK = 11,          /* arg: tick; the core decides whether the run restarts */
    S3TAS_ACT_RECORD_CHANNELS = 12, /* arg: channels | (buttons << 16) */
    S3TAS_ACT_RERUN = 13          /* the run again from its start with the inputs as they are now: arg 0 to the current tick (after an edit
                                     before it), arg > 0 to that tick (the take's length: all of it), always from tick 0 */
};

/* Edits of the active take. Each one is one undo step. */
enum S3TasEditOp {
    S3TAS_EDIT_SET = 1,     /* channels = value0; buttons (mask): value0 0 off, 1 on, 2 toggle */
    S3TAS_EDIT_LINE = 2,    /* channels from value0 at `from` to value1 at from + count - 1 */
    S3TAS_EDIT_SMOOTH = 3,  /* channels averaged over +-amount ticks (a box blur, edges held) */
    S3TAS_EDIT_SCALE = 4,   /* channels * amount (sticks about 0, triggers about 0) */
    S3TAS_EDIT_SHIFT = 5,   /* channels + value0 (clamped) */
    S3TAS_EDIT_PASTE = 6,   /* `rows` (count of them) written over [from, from + count): only `channels` / `buttons` */
    S3TAS_EDIT_INSERT = 7,  /* count ticks put in before `from` (copies of `rows` if given, else neutral); later ticks move on */
    S3TAS_EDIT_DELETE = 8,  /* [from, from + count) taken out; later ticks move back */
    S3TAS_EDIT_CLEAR = 9,   /* channels / buttons back to neutral */
    S3TAS_EDIT_TRUNCATE = 10 /* the take ends at `from` */
};

typedef struct S3TasEdit {
    uint32_t op;       /* S3TasEditOp */
    uint32_t channels; /* S3TAS_CH_* */
    uint16_t buttons;  /* the buttons an edit of S3TAS_CH_BUTTONS touches */
    uint16_t reserved;
    uint32_t reserved2;
    uint64_t from, count;
    int32_t value0, value1;
    float amount;
    uint32_t reserved3;
    const S3TasPad* rows; /* PASTE / INSERT: `count` rows */
} S3TasEdit;

/* Takes: side by side in one project; one is active (the one played, recorded and edited). */
enum S3TasTakeOp {
    S3TAS_TAKE_SELECT = 1, /* a: take */
    S3TAS_TAKE_BRANCH = 2, /* a copy of the active take (to tick a, S3TAS_NONE: all of it) as a new take, made active */
    S3TAS_TAKE_DELETE = 3, /* a: take (the last one stays) */
    S3TAS_TAKE_STITCH = 4  /* a new take = take a's ticks before c + take b's ticks from d on (placed from c); made active */
};

typedef struct S3TasInfo {
    uint32_t takes, active;
    uint64_t length;      /* the active take's ticks */
    uint64_t tick;        /* the game's tick (the playhead) as the core last saw it */
    uint64_t greenzone;   /* ticks from 0 whose checksum is known for the active take's inputs as they are */
    uint64_t desync;      /* the first tick whose re-run differed with the same inputs (S3TAS_NONE: none) */
    uint64_t stale_from;  /* the first tick edited before the playhead since it got there (S3TAS_NONE: the run is current) */
    uint32_t mode, paused;
    double speed;
    uint32_t record_channels;
    uint32_t record_buttons;
    uint32_t can_undo, can_redo, unsaved;
    uint32_t reserved;
    char name[64];
} S3TasInfo;

/* What the game gives the core. */
typedef struct S3TasHost {
    uint32_t abi;
    void* user;
    void (*log)(void* user, const char* line);
} S3TasHost;

typedef struct S3TasCore S3TasCore; /* one TAS session (opaque) */
typedef void (*S3TasWrite)(void* context, const uint8_t* bytes, size_t size);

typedef struct S3TasApi {
    uint32_t abi;  /* S3TAS_ABI_VERSION */
    uint32_t size; /* sizeof(S3TasApi) */
    const char* (*version)(void);
    S3TasCore* (*create)(const S3TasHost* host);
    void (*destroy)(S3TasCore*);

    /* ---- the project: a new one starts at `start` (the run's start as demo header lines, replay/demo demo_file.hpp) */
    int (*project_new)(S3TasCore*, const char* name, const char* start);
    /* an .s3tas file's bytes; 0 and `error` filled when it cannot be read */
    int (*project_load)(S3TasCore*, const uint8_t* bytes, size_t size, char* error, size_t error_size);
    /* the project as an .s3tas file, handed to `write` in pieces; then it counts as saved */
    int (*project_save)(S3TasCore*, S3TasWrite write, void* context);
    /* the run's start (demo header lines); returns its length (the text is cut to `capacity` - 1) */
    size_t (*project_start)(S3TasCore*, char* out, size_t capacity);
    void (*info)(S3TasCore*, S3TasInfo* out);

    /* ---- takes */
    uint64_t (*take_length)(S3TasCore*, uint32_t take);
    size_t (*take_name)(S3TasCore*, uint32_t take, char* out, size_t capacity);
    int (*take_rename)(S3TasCore*, uint32_t take, const char* name);
    int (*take_op)(S3TasCore*, uint32_t op, uint64_t a, uint64_t b, uint64_t c, uint64_t d);
    /* rows [from, from + count) of a take into `out`; returns how many there were */
    uint64_t (*rows)(S3TasCore*, uint32_t take, uint64_t from, uint64_t count, S3TasPad* out);
    /* checksums [from, from + count) of the active take (0 where not known); returns how many there were */
    uint64_t (*checks)(S3TasCore*, uint64_t from, uint64_t count, uint64_t* out);

    /* ---- edits (the active take); `first_changed` = the first tick whose input changed (S3TAS_NONE: none) */
    int (*edit)(S3TasCore*, const S3TasEdit* edit, uint64_t* first_changed);
    int (*undo)(S3TasCore*, uint64_t* first_changed);
    int (*redo)(S3TasCore*, uint64_t* first_changed);

    /* ---- the run */
    int (*action)(S3TasCore*, uint32_t action, int64_t arg);
    /* once a frame, before its ticks: the game's tick and this frame's seconds -> what to do */
    void (*frame)(S3TasCore*, uint64_t tick, double seconds, S3TasControl* out);
    /* the game restarted the run (tick 0 is next) */
    void (*run_started)(S3TasCore*);
    /* before tick `tick` runs: the pad it reads (`live`: the player's pad now); returns flags (S3TAS_TICK_*) */
    uint32_t (*tick_pad)(S3TasCore*, uint64_t tick, const S3TasPad* live, S3TasPad* out);
    /* after it ran: its checksum (every board body's and skater part's words); returns flags (S3TAS_TICK_*) */
    uint32_t (*tick_done)(S3TasCore*, uint64_t tick, uint64_t checksum);
    /* a line for the player ("" none), taken */
    size_t (*take_message)(S3TasCore*, char* out, size_t capacity);

    /* ---- markers (ABI 2): named ticks of the project, saved in its file, one a tick, in tick order. An edit that inserts or deletes
       ticks of the active take moves the markers after it; marker changes are undo steps. */
    /* `name` "" (or NULL) removes the marker at `tick`, else sets or renames it */
    int (*marker_set)(S3TasCore*, uint64_t tick, const char* name);
    /* marker `index` (in tick order) into `tick` / `name` when there is one; returns how many markers there are */
    uint32_t (*marker_get)(S3TasCore*, uint32_t index, uint64_t* tick, char* name, size_t capacity);
} S3TasApi;

enum {
    S3TAS_TICK_RECORDED = 1u << 0, /* the row was written from the live pad */
    S3TAS_TICK_END = 1u << 1,      /* past the take's end (play: a neutral pad, the core pauses) */
    S3TAS_TICK_DESYNC = 1u << 2    /* the checksum differs from the last run of the same inputs */
};

/* The one export of the core DLL. */
typedef const S3TasApi* (*S3TasGetApi)(uint32_t abi);
#define S3TAS_EXPORT_NAME "s3tas_core_api"

#ifdef __cplusplus
}
#endif
