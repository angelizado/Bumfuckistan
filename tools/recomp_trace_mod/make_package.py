#!/usr/bin/env python3
"""Builds the pop recorder package for other players (the TU3Trace mod for the ReXGlue Skate 3 recomp).

  make_package.py --dll build-recomp-mod/Release/tu3_trace.dll --out "<folder>"

<folder>/TU3Trace/ gets tu3_trace.dll, tu3_trace.ini (the mod's own defaults from tu3_trace.cpp with the values for other
players: blocks kept only around marks, new files every 10 minutes, a 20 GB cap, no replay script), "Zip recordings.bat"
and README.txt; <folder>/README.txt is the same README. Before anything is written, the DLL is scanned: it must not hold a
PDB path, an absolute Windows path, or this PC's user name / profile folder (the package goes to other people).
"""
import argparse
import os
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent

FRIEND_VALUES = {
    "blocks_mode": "marked",
    "split_minutes": "10",
    "recordings_max_gb": "20",
}

README = r"""Skate 3 pop recorder (for the Skate 3 recomp)
==============================================

What it is
----------
A small add-on for the Skate 3 recomp (Skate3Recomp-Windows). While you play, it records
what the real game does when you pop: your controller input, the skater, the board and
the camera, tick by tick. We replay those recordings in Skate 3 Community Edition to make
its pops come out like the real game's. It does not change the game.

It was made for the Skate3Recomp-Windows build of 2026-06-14. On another build it switches
itself off and tells you so in a message box; the game still runs normally. If that
happens, send us Mods\TU3Trace\tu3_trace.log.

Install
-------
1. Close the game.
2. Copy the TU3Trace folder into the Mods folder of your Skate3Recomp-Windows folder, so
   that you have:   Skate3Recomp-Windows\Mods\TU3Trace\tu3_trace.dll
   (If there is no Mods folder, the recomp's mod loader is missing and this cannot work.)
3. Start the game as usual and go skate (Free Skate is best).
   Mods\TU3Trace\STATUS.txt then says "recording", and a folder appears in
   Mods\TU3Trace\recordings\ for each game start.

Please play on Easy if you can (the difficulty is recorded either way).

Marking a pop (the important part)
----------------------------------
Right after a pop you want us to look at (within about 15 seconds of it):

   Hold BACK (View) and tap D-pad DOWN   = "that was the pop I meant"   (you hear a beep)

Then, if you like, tell us how it felt:

   Hold BACK and tap D-pad LEFT          = "that one looked/felt wrong"
   Hold BACK and tap D-pad RIGHT         = "that one looked/felt right"
   Hold BACK and tap D-pad UP            = start a new set of files

The game does not see BACK + D-pad. BACK on its own still works: the game gets it when
you let go of it. The window title shows how many pops you have marked.
On the keyboard (game window in front): F7 = that was the pop, F8 = looked wrong,
F9 = looked right, F6 = new files.

Full detail is only kept for the 20 seconds before each mark and 5 seconds after it, so
pops you do not mark cost almost nothing. Mark every attempt you care about, good or bad.

Which pops to try
-----------------
Do each of these several times (5 or more) and mark every attempt:
- Nate pop: dark catch, land in a manual, pop out of the manual.
- Tomahawk pop (the same without the grab).
- Pops straight out of a manual and a nose manual.
- Pops right after landing a body flip / dark catch.
- Normal ollies and nollies: rolling slowly, at speed, and after a pulldown.
- Fakie and switch ollies.
- A few big ollies over a gap or up a ledge.
- Anything that feels different from how you remember the real game: mark it and tell us
  what felt off.

Sending the recordings
----------------------
1. Close the game.
2. Double-click "Zip recordings.bat" in Mods\TU3Trace.
3. It makes pop-recordings-<date>.zip next to it and opens the folder. Send us that zip
   (it can be a few hundred MB: Google Drive, WeTransfer or similar works).
After sending, you can delete the recordings folder to free the space.

What the recordings contain
---------------------------
- Your controller input while the game is running (buttons, sticks, triggers), as the
  game read it. Nothing from other programs, no keyboard typing apart from the F6-F9 keys
  and only while the game window is in front.
- The game's own state while you skate: skater, board, physics, camera, tricks, frame
  times.
- A copy of your Skate 3 save's skater file (SKATER.P) at the start of every set of
  files: your created skater, clothes, board and the career progress in that save. We
  need it to rebuild the same skater.
- A copy of the recomp's settings.toml (field of view, frame limiter, vsync and the like).
- tu3_trace.log: what the recorder did, which game build it saw. Paths inside your user
  folder are written as %USERPROFILE%, so your Windows user name is not in it.
No screenshots, no video, no sound, no files from outside the game.

Disk space
----------
About 7 MB a minute of skating plus about 25 MB per marked pop (marks close together
share it); the zip is roughly half that. Recording stops by itself if the recordings
folder reaches 20 GB (STATUS.txt then says so).

Removing it
-----------
Delete the Mods\TU3Trace folder.
"""

ZIP_BAT = r"""@echo off
rem Zips this folder's recordings (and the recorder's log, settings and status) into pop-recordings-<date>.zip
rem next to this file, for sending back.
setlocal
cd /d "%~dp0"
tasklist /fi "imagename eq skate3.exe" 2>nul | find /i "skate3.exe" >nul
if not errorlevel 1 (
  echo Skate 3 is still running. Close the game first, then run this again.
  pause
  exit /b 1
)
if not exist "recordings\" (
  echo There is no recordings folder here yet. Play with the recorder installed first.
  pause
  exit /b 1
)
for /f %%i in ('powershell -NoProfile -Command "Get-Date -Format yyyyMMdd-HHmm"') do set STAMP=%%i
if "%STAMP%"=="" set STAMP=recordings
set OUT=pop-recordings-%STAMP%.zip
if exist "%OUT%" del "%OUT%"
echo Zipping the recordings into %OUT% ... (this can take a minute)
set FILES=recordings
if exist "tu3_trace.log" set FILES=%FILES% tu3_trace.log
if exist "tu3_trace.ini" set FILES=%FILES% tu3_trace.ini
if exist "STATUS.txt" set FILES=%FILES% STATUS.txt
tar.exe -a -c -f "%OUT%" %FILES% 2>nul
if not exist "%OUT%" (
  powershell -NoProfile -Command "Compress-Archive -Path %FILES: =,% -DestinationPath '%OUT%' -Force"
)
if not exist "%OUT%" (
  echo Zipping failed. Please zip the recordings folder by hand ^(right click, Send to, Compressed folder^).
  pause
  exit /b 1
)
echo Done: %OUT%
explorer /select,"%CD%\%OUT%"
pause
"""


def c_string_block(source, name):
    """The text of `const char* NAME = "..." "...";` (adjacent string literals) from tu3_trace.cpp."""
    m = re.search(r"const char\* %s =(.*?);\n" % re.escape(name), source, re.S)
    if not m:
        raise SystemExit("tu3_trace.cpp: %s not found" % name)
    parts = re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1))
    text = "".join(parts)
    return text.encode("latin-1").decode("unicode_escape")


def friend_ini(source):
    text = c_string_block(source, "kDefaultIni") + c_string_block(source, "kDefaultBlocksIni") + c_string_block(source, "kDefaultPopIni")
    out, seen = [], set()
    for line in text.splitlines():
        key = line.split("=", 1)[0] if "=" in line and not line.startswith("#") else None
        if key == "replay":
            continue
        if key in FRIEND_VALUES:
            line = "%s=%s" % (key, FRIEND_VALUES[key])
            seen.add(key)
        out.append(line)
    missing = set(FRIEND_VALUES) - seen
    if missing:
        raise SystemExit("ini keys not found in the defaults: %s" % ", ".join(sorted(missing)))
    head = ["# tu3_trace.ini for recordings by other players (made by make_package.py from the mod's defaults).",
            "# blocks_mode=marked: full detail only around the marks; split_minutes=10; recordings_max_gb=20."]
    return "\n".join(head + out) + "\n"


def privacy_scan(dll):
    data = dll.read_bytes()
    texts = [m.group().decode("latin-1") for m in re.finditer(rb"[\x20-\x7e]{5,}", data)]
    texts += [m.group().decode("utf-16-le") for m in re.finditer(rb"(?:[\x20-\x7e]\x00){5,}", data)]
    bad = []
    names = {os.environ.get("USERNAME", ""), Path(os.environ.get("USERPROFILE", "x")).name}
    names = {n.lower() for n in names if len(n) >= 3}
    for t in texts:
        low = t.lower()
        if re.search(r"\b[a-z]:[\\/]", low) or "\\users\\" in low or "/users/" in low or ".pdb" in low or "rsds" == low[:4]:
            bad.append(t)
        elif any(n in low for n in names):
            bad.append(t)
    if b"RSDS" in data:
        bad.append("an RSDS (PDB) debug record")
    return bad


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--dll", required=True)
    p.add_argument("--out", required=True)
    a = p.parse_args()
    dll = Path(a.dll)
    bad = privacy_scan(dll)
    if bad:
        print("REFUSED: the DLL holds text that must not leave this PC:")
        for b in bad[:20]:
            print("   ", b)
        return 1
    print("privacy scan: no absolute path, PDB record or user name in %s (%d bytes)" % (dll, dll.stat().st_size))
    source = (HERE / "tu3_trace.cpp").read_text(encoding="utf-8")
    out = Path(a.out)
    mod = out / "TU3Trace"
    mod.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(dll, mod / "tu3_trace.dll")
    (mod / "tu3_trace.ini").write_text(friend_ini(source), encoding="utf-8", newline="\r\n")
    (mod / "Zip recordings.bat").write_text(ZIP_BAT, encoding="ascii", newline="\r\n")
    (mod / "README.txt").write_text(README, encoding="utf-8", newline="\r\n")
    (out / "README.txt").write_text(README, encoding="utf-8", newline="\r\n")
    for f in sorted(out.rglob("*")):
        if f.is_file():
            print("  %-40s %10d" % (f.relative_to(out), f.stat().st_size))
    return 0


if __name__ == "__main__":
    sys.exit(main())
