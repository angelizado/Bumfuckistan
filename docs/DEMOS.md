# Demo files: record a run, play it back, render it to video

A demo (`.s3demo`) is a recording of what you did, not of what was on screen: the pad of every 60 Hz tick. Playing it
re-runs the game from the same start with those inputs, so the playback is the run itself, and it can be drawn again at
any size and frame rate. Each tick also carries a checksum of the board and the skater's body, so the game can tell
whether a demo plays back exactly as it was recorded (a clip that was edited, or made with changed physics, does not).

The game always keeps the run you are skating, from the moment the map loaded. A demo is a CLIP of that run: the part
you saved, plus everything before it in that map, so that anyone can re-run the whole thing from the load and check it.

The measurements and the design are in `research/DEMO_FILES.md`.

## Record

Press **F9** while skating: the clip starts right there (nothing stops or reloads); a red dot and the clip's time show in
the top right corner. Press **F9** again to save it: "Demo saved" and its length.

Press **F10** at any time to save the last two minutes (the replay buffer: it always runs): "Saved the last 2 min 0 s".

In a challenge, Party Play or online, **F10 saves your last run instead**: the whole of it, from the moment your skater is free
(after the intro scene, the round prompt and the 3-2-1) to where the round ended (its timer ran out and the line you were in at the
buzzer landed, or the spot was owned, or the skater is held again), however long: "Saved your last run" (no length: it is a run, not a stretch of time), file `...-run.s3demo`. The last run
is the last one that ENDED: press F10 after your round, while the others play, the results show or the next round goes on, and you
get the round that ended (a round going on is saved, to now, only while none has ended yet). A round you start again (Better Party
Play's LB + Up, Restart Challenge) is not a run. The run is kept while the challenge goes on and for 20 seconds after it ends; with
no run to save, F10 is the last two minutes as before.
A round of more than five minutes keeps its last five minutes of picture (all of its inputs are kept).

**Rename Demo** (2026-12-09): half a second after the saved notice, a "Rename Demo" box comes up over the game (the game's text
entry, as the online chat's) with the name the demo was saved under. Type a new name and press **Enter** to rename the file, or
**Esc** to keep the name. The game goes on meanwhile; the keyboard types into the box (the pad still plays). A name a file cannot
have (empty, `\ / : * ? " < > |`, CON / NUL ...) or one another demo already has is refused and the old name kept, with a notice
saying why. Not for `--demo-record`'s file.

- The files are `demos\<map>-<date>-<time>.s3demo` (F10: `...-buffer.s3demo`) beside `skate 3.exe` (the dev viewer:
  `local\demos` in its working folder).
- A clip ends with its map: going to another district or reloading the map saves a clip that is still open, and the new
  map starts a new run.
- File size: the run before the clip is kept as compact inputs, about 5 MB an hour of skating; the clip itself a little
  more (every tick's checksum).
- Pedestrians, traffic and the skaters riding around stay as you have them, and they play back with the demo (the game
  runs them in step with its ticks). Players you called with Call Skater and a mission's leader are not in a demo yet.
  Street props (bins, cones, bike racks) are there, each where the map has it, and can be knocked around; whether the
  map's street props are on at all (`world_dmos` in config.ini) is kept in the demo, and so are the career's sign-up
  characters that were standing in the world (a playback puts out the same ones, whatever its own save's progress).
- The session marker works and is recorded, and so are Challenge Map trips inside a district.
- Not in a menu scene (Edit Skater, the Free Play skater picker, Call Skater): there F9 / F10 say "Demos record in Free Skate".
- Online games re-run too (since 2026-12-06): what the online game and its rounds do to your skater is kept with the clip (the
  round holding you through its intro and 3-2-1, its teleports, its wipeout limit, a Skate 2 round's set pieces, the play area,
  the street props an online game takes away), so an online run plays back, renders and verifies like any other. A file saved
  by an older build says "not verifiable: an online game".
- Party Play runs re-run too (since 2026-12-06): the demo keeps the party's set-up (the event, the players, Better Party Play's
  switches) and when it started, each ready screen, cutscene skip, LB + Up reset and end choice; playing it starts the same party
  and the waiting players stand and get knocked over exactly as they did. A file saved by an older build says "not verifiable:
  Party Play".
- A demo keeps what it was recorded in and where (since 2026-12-06): Party Play or online, the spot and its kind (Spot Battle,
  Session Spot, S.K.A.T.E., 1-Up, Hall of Meat), and whether it is a "revert map" (a spot like Library Exit, where a trick banks
  at its landing even if you roll away in a manual). Load Demo's list says so after the name: "Online: Library Exit (Spot
  Battle, revert map)", "Party Play: Megapark (Session Spot)". A re-run scores the way the run did (a revert map banks the
  trick at the landing; no multiplier in a Spot Battle), whatever the game around it is doing.
- The HUD is in the demo too (since 2026-12-06): the trick display, and a challenge's HUD (the score bar with a Session Spot's
  cumulative score, the turn timer, the leaderboard, the messages, the 3-2-1, the S.K.A.T.E. / 1-Up letters, the spot's banner,
  Hall of Meat's bail score) as they were at every moment. A played or rendered online run shows its round's HUD from the file
  (the round itself is not re-run: the other players are not in a demo); Party Play makes its own again.
- Some things cannot be re-run yet. A clip saved after one of them still plays, but says "not verifiable" and why: a career
  challenge, switching the 1.0 bounce pop (F5), changing the pedestrian / traffic / AI skater sliders or a cheat, the object
  dropper or the park editor, called pros riding along.

## Play

```
skate 3.exe clip.s3demo
```

or drop the file on `skate 3.exe`. The game loads the demo's map, play mode, spot and skater (his look and stats are in
the file) and plays it. At the end the screen says "Demo ended: verified" (every tick matched the recording) or "not
verified", and the Replay Editor opens on the clip (see below); leave it and you are skating from where it stopped. Nothing done in a game that played a demo is saved: it is the
demo's skater and run, not yours. Start the game normally to play your own.

To check a clip without watching it (for a leaderboard or a contest):

```
skate 3.exe -demo-verify clip.s3demo
```

Nothing to watch: it runs as fast as the PC can, says what it found, and ends with exit code 0 (the run reproduces the
recording bit for bit) or 2 (it does not; the first tick that differs is in the message and in `gamedata\last_run.log`).
With `--hidden` it shows nothing at all, for scripts.

**Seals.** An official Community Edition build seals every clip of a run you play on your pad: a line at the end of the
file that only an official build can make or check. A demo edited after it was saved, or sealed by another build, says
"not verifiable" (exit code 2), however well it plays back. A demo with no seal still verifies for now, with a warning
("verified, but not sealed"): demos saved before seals (December 2026) have none, but so does a custom build's, a TAS
export or a scripted run, so treat one as suspicious. A build made without the release key cannot check seals at all and
gives the same warning.

Checking re-runs the clip's whole map run from its load, about 7 to 8 times faster than real time on the PC it was measured
on: a clip saved an hour into a session takes about 8 minutes to check. Playing a clip runs the part before it the same
way, unseen, before the clip shows.

## The Replay Editor: load, trim and render a demo

**Load a demo from the game.** Open the Replay Editor (Back while skating), then its menu (X on the edit timeline, Back in the
instant replay; without the Skate.Create pack: B) and pick **Load Demo**: the demos in `demos\` beside `skate 3.exe`, newest
first, five at a time ("More demos" shows the next five). Pick one and the editor shows it at once, in your game as it is:
a demo saves the clip's recorded frames (what was on screen: the skater, the board, the camera, the people on the street), so
nothing is re-run or reloaded. Leave the editor (Quit) and you are back exactly where you were. A demo of another map asks
first ("Go there and watch it?"), then takes you to that map as Free Skate's Locations do (your own skater, the map's loading
screen) and the editor shows the demo there; leave it and you are skating on that map, at its start. An older file without
recorded frames asks first and then re-runs it (your game loads again). A demo of another
skater (someone else's) shows his recorded moves on your skater (the joints matched by name).

In a demo's editor the menu also has:
- **Validate**: the game re-runs the demo out of sight, with a black screen and a progress bar meanwhile (Esc, or B / Back,
  cancels), then the editor says what it found ("Verified ...", "Not verified ...", "Not verifiable ...").
- **View Inputs**: the demo's inputs as a text file, opened in your text editor (Notepad by default): one line per tick where
  a button or trigger changed, with its time from the map's load, what is held and where the sticks are, the clip's start
  and end marked, and a summary per button (presses, the shortest hold, the shortest gap between two presses), for
  moderators looking for macros. The file is in your temp folder ("Skate 3 demo inputs"); Save As keeps it.

Every Replay Editor's menu (a demo's or your own game's) also has **HUD: On / Off**: the game's HUD over the replay as it was at the
moment on screen (scrubbing too): the trick display with its score, and in a challenge the score bar (a Session Spot's
cumulative score), timer, leaderboard and the rest. On by default; Off for clean footage. It is the HUD of the run the editor
shows: a demo's from its file, your own game's from this map's run (with a Party Play or online round still going on, that
round's HUD stays as it is now). A demo played from the start (not Load Demo's recorded frames) follows it too while it plays.
Render Video has its own HUD switch.

Every Replay Editor's menu also has **Controller: Off / Xbox / PlayStation**, the controller cam: a
controller in the bottom right corner showing what was pressed at the moment on screen (buttons and bumpers light up,
triggers fill in, sticks move), like a streamer's GamePad Viewer overlay. Render Video puts it into the video too (also with
the HUD off). The controllers are GamePad Viewer's (https://gamepadviewer.com/), built into the game: the art is in
replay/editor/art/controller (its README says how to change it). Pictures in a `controller` folder beside `skate 3.exe` replace
the game's own, one sheet at a time (`xbox\<sheet>.png`, `ps4\<sheet>.png` and a `controller.txt` with `scale 2`; the sheet
names and places are in replay/editor/src/controller_cam.cpp). `python tools\make_controller_art.py --out "<game folder>\controller"`
makes that folder from the repository's SVGs.

When a played demo ends, the Replay Editor opens on its clip: scrub it, move the start and end heads to trim it (LB with
the left stick / the right stick), place cameras as in the editor in the game. Open the editor's menu and pick **Render Video**:

- the export settings: Resolution, Frame Rate, Quality, HUD on / off, Sound on / off, the File Name (typed in the game's
  text popup; empty = the demo's name), and where the video goes: `videos\` beside `skate 3.exe`;
- **Render**: a copy of the game, out of sight, plays the demo into the video: the part between the heads, through the
  editor's cameras, with the game's sound. The screen is black with a progress bar meanwhile and your game waits, quiet,
  exactly as it is. **Esc**, or **B** / **Back** on the pad, cancels: nothing is kept. Then you are back in the editor where
  you were and it says "Video saved: <name>.mp4".

Not yet: the editor's speed (slow motion) and colour channels are not in the video (it plays the clip at game speed with
the game's look); a long clip takes its own length to play before the editor opens.

## skate.Reel and the launcher's Reel page

**In the game** (2026-12-19): Create > skate.Reel > **My Replays** lists your demos (`demos\` and its folders, PBs too) and your
saved replays (the Replay Editor's Save Replay, `replay-edits\`) together, newest first, in the game's own browser. Each
thumbnail is a card with the name, the map and the length; a demo has a red dot (in a white ring) before its name. Behind them is
a picture of it (since 2026-12-19; older files have the plain card): the game grabs one frame, without the HUD, when it saves:
F9's first frame (the moment you start the clip), the moment you press F10 (the last two minutes, or a challenge's last run), the
moment an auto-saved PB is saved, and the Replay Editor's picture when you Save Replay (that one frame shows no HUD on screen). It is
kept in the file (a demo's `thumb` line, a saved replay's manifest), 320 x 180, about 15 KB. The panel
under them shows the map (Location), the date it was saved (Uploaded) and "Demo" or "Replay" with the length (Tags). **A** opens
it: a demo as Load Demo does (this map's in the Replay Editor at once; another map's after "Go there and watch it?"), a saved
replay as Load Replay does (this map's only). **Y** deletes it after the game's question (to the Recycle Bin). Each one is listed
by its file's name, so a replay named in Name Replay (after Save Replay) or renamed in the launcher shows that name, as Load Replay does.

**In the launcher**: the **Reel** page (sidebar) lists the same demos and saved replays with their pictures (the red dot in the
corner of a demo's), map, length and date. For the one picked:
- **Export Demo...**: a copy of the demo anywhere (a saved replay's ride, as a `.s3demo`);
- **Rename...**: by the game's Rename Demo rule (no `\ / : * ? " < > |`, no CON / NUL ..., not a name another one has);
- **Delete...**: after asking, to the Recycle Bin;
- **Render**: the game, out of sight, draws it into `gamedata\videos\<name>.mp4` at 1920x1080 and 60 frames a second (Render
  Video's defaults), with its sound; the page shows the progress and where the video went, and **Cancel Render** stops it (nothing
  is kept). A saved replay renders its ride through its edit: the Advanced Editor's when it has one, else the normal editor's take
  and trim.

Renaming or deleting a demo in `demos\PBs` from the launcher leaves the PB Leaderboard's run without its demo.

## Render to video from the command line

```
skate 3.exe -demo-play --render 2160x1440 -fps 240 -o "some/output/folder/video.mp4" clip.s3demo
```

The game draws every frame of the video at that size, however long each takes. A PC that plays the game at 720p and 60
frames a second still makes a 2160x1440 video at 240: it just takes longer than the clip lasts. The window shows the
frames as they are drawn and its title the progress; a box says when the video is written.

The video has the game's sound, in step with the picture however slowly the frames are drawn: the sound is mixed by
the video's clock, not the real one, and nothing plays through the speakers while it renders. It is the sound as your
own sound settings have it (music and effects volumes).

| Option | Meaning | Default |
| --- | --- | --- |
| `--render WIDTHxHEIGHT` | the video's size (every pass renders at it; nothing is upscaled) | `1920x1080` |
| `-fps N` | frames a second | `60` |
| `-o FILE` | the video | the demo's name with `.mp4`, beside the demo |
| `--quality N` | 1 to 100: how close each frame is to the game's picture; the file is as large as that takes | `60` |
| `--bitrate MBIT` | a fixed rate in megabits a second instead of a quality | off |
| `--encoder NAME` | `auto`, `h264`, `software`, `hevc` or `ffmpeg` | `auto` |
| `--no-hud` | the scene alone, without the game's HUD | off |
| `--no-sound` | the picture alone | off |

One dash or two both work, and the `.s3demo` may stand anywhere on the line.

**File size.** By quality, a video is as large as its picture needs, and a fast game picture full of ground texture needs
a lot: a 42 second demo is about 230 MB at 1920x1080 and 60 frames a second, and about 1 GB at 2160x1440 and 240. That
is footage to edit. For a small file to post, give a rate instead: `--bitrate 12`.

**Encoders.** `auto` uses what Windows has: H.264 on the graphics card, H.264 in software, then H.265. H.264 stops at
about 2560x1440 at 144 or 1920x1080 at 240 frames a second; above that the video is written as H.265, which needs a
graphics card with an H.265 encoder (most cards from about 2016 on; Windows 11 has no software one). An H.265 `.mp4` plays
in VLC and imports into video editors; Windows' own player wants the "HEVC Video Extensions" from the Store. With
`ffmpeg.exe` beside `skate 3.exe` or on PATH, `--encoder ffmpeg` writes H.264 (libx264) at any size and rate, into
whatever container the file's name ends in; with neither Windows encoder able to take a size and rate, `auto` uses it too.

The colours are BT.709, limited range, tagged in the file. The sound is AAC, 48 kHz stereo, 192 kbit/s (with
`--encoder ffmpeg`, ffmpeg's AAC is added when the picture is finished).

## Export a demo to Blender

In the Replay Editor of a demo (Load Demo, or a played demo's editor), its menu's **Export to Blender** renders the clip as Render
Video would (the same trim, cameras and export settings: Resolution, Frame Rate, ...), with the same black screen, bar and cancel
("Blender is building the scene" at the end), then says where the scene went: `blender\<name>\<name>.blend` beside `videos\`,
next to the video in `videos\`. From the command line:

```
skate 3.exe -demo-play clip.s3demo --export-blend "D:\Blender\my clip"
```

The demo renders as above (the video is written too), then the folder gets a Blender scene, `clip.blend`, made by Blender itself in
the background (install Blender from blender.org; the game finds it as it does for custom maps, or set `blender = ...` in
config.ini). `--render`, `-fps` and `--render-take` work as for a video: the scene has one camera key per video frame.

In the scene:
- **Game camera**: the camera of the video, keyed on every frame (position, rotation, tilt, field of view).
- **World**: every piece of the map the game drew during the clip, with its textures and lightmaps; **World (far)** the
  low-detail distant world it drew; **Sky** the sky dome, which follows the camera. Surfaces glow with their own lit colour, as
  the game's lightmaps light them: Blender lamps don't change them. Skate 3, Skate 2 and Skate 1 maps each use their own game's
  lighting, haze and exposure (the exposure changes over the clip in Skate 1 and 2, as in the game). **S3 World Light** sets the
  brightness, **S3 Tone** is the game's tone curve.
- **Skater**: your skater and board, moving exactly as in the game (clothes and hair included): the shapes of every frame are in
  `skater.pc2`, played by a Mesh Cache modifier. He is shaded the way the game shades characters (**S3 Character Shading**: its
  sun, sky light and exposure, matte).

Keep the folder together: the scene reads `skater.pc2` and the `textures` folder from it. A 20 second clip is about 300 MB.
Not in the scene yet: other skaters and people, dropped props, swaying trees, lens effects (fisheye, depth of field), weather and
the HUD.

## What a demo holds

A text file: a header (the game's build, the map, the play mode, the start spot and heading, the skater's look, and his
set-up: truck tightness, wheel hardness, stance, style, posture, gestures, plus the game settings that change physics)
and a line per tick (the pad, the camera's facing for walking, the checksum), plus the teleports that were asked for
from outside the simulation (session marker, menu). About 8 KB a second. A playback uses the file's skater and set-up,
never the ones of the PC it plays on.

## Limits

- A demo plays back exactly only on the build that recorded it: any change to the physics changes the run. The header
  names the build.
- A seal proves an official build recorded the run from a pad, not who held the pad: an input tool outside the game
  feeding a fake controller is still sealed, and the key sits inside the official exe.
- Other PCs: the same exe should give the same run, but that is not yet tested across different processors.
- Not recorded yet: called skaters; the other players of an online game; career challenges and their scoring; props you
  dropped or moved before recording.
- The camera is the game's own, run again during playback with the camera options of the PC that plays the demo.
