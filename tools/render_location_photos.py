"""Photographs the Challenge Map Locations rows that have no photo in any game's files (Skate 1 / 2 / 3 and their DLC worlds; not
custom or Skater XL maps) into assets/art/location_photos, 512 x 256 JPEGs as the retail photos (a 16:9 shot
squeezed: the details panel's 16:9 photo box stretches it back) the exe packs as resources LP_<name>
(tools/deck_viewer/CMakeLists.txt; PauseMenuHost::location_photo_name names them). One hidden, muted run of the built game with
SKATE3_LOCATION_PHOTOS (tools/deck_viewer/main.cpp): it teleports to each such row, one world after another, and takes a still from
behind the row's spawn with the skater and HUD hidden. A row that already has a photo here (in the exe) is skipped, so delete a JPEG
and rebuild the game to take it again.

Needs Pillow (on this machine: the recomp's package-venv python), a built deck viewer, your game files (SKATE3_FILES) and a
config.ini whose skate2_data / skate1_data lines point at Skate 2's data folder and Skate 1's disc (or SKATE2_DATA / SKATE1_DATA).
The run uses the config's look (Graphics Overhaul and so on) with the weather off and no frame cap.

    python tools/render_location_photos.py --config "<a config.ini>"
    python tools/render_location_photos.py --from-renders <folder of PNGs>   # only convert earlier stills

Framed by hand instead: start the game with SKATE3_LOCATION_PHOTOS=<folder> and SKATE3_LOCATION_PHOTOS_MANUAL=1 (a test folder's
"Location Photos.bat"). At each row the F2 debug camera opens on the view this tool would take; A (or Enter) takes the photo, B (or
Esc) skips the row.Then convert the folder with --from-renders.
"""
import argparse
import os
import re
import shutil
import subprocess
import tempfile

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'assets', 'art', 'location_photos')
EXE = os.path.join(ROOT, 'build', 'game', 'tools', 'deck_viewer', 'Release', 'skate3_deck_viewer.exe')
SIZE = (512, 256)  # the retail photos' size (PauseMenuHost kOwnPhotoWidth / Height); the 16:9 shot is squeezed into it


def write_config(source, path):
    text = open(source, encoding='utf-8-sig').read()
    # clear skies, and no frame cap: a hidden window is never in front, so background_fps would hold the run at 30 frames a second
    for key, value in (('weather', 'off'), ('max_fps', '0'), ('vsync', 'off'), ('background_fps', '0'), ('discord_status', 'off')):
        line = f'{key} = {value}'
        text, n = re.subn(rf'(?m)^{key}\s*=.*$', line, text)
        if n == 0:
            text += ('' if text.endswith('\n') else '\n') + line + '\n'
    open(path, 'w', encoding='utf-8').write(text)  # no BOM: the game reads one as part of a setting


def convert(renders, out):
    os.makedirs(out, exist_ok=True)
    made = 0
    for name in sorted(os.listdir(renders)):
        if not name.endswith('.png'):
            continue
        with Image.open(os.path.join(renders, name)) as image:
            image = image.convert('RGB')
            w, h = image.size
            if w * 9 > h * 16:  # a 16:9 crop from the middle (a 16:9 screen keeps all of it), then squeezed to the photo size
                image = image.crop(((w - h * 16 // 9) // 2, 0, (w - h * 16 // 9) // 2 + h * 16 // 9, h))
            elif w * 9 < h * 16:
                image = image.crop((0, (h - w * 9 // 16) // 2, w, (h - w * 9 // 16) // 2 + w * 9 // 16))
            image.resize(SIZE, Image.LANCZOS).save(os.path.join(out, name[:-4] + '.jpg'), quality=85, optimize=True)
            made += 1
    return made


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--config', help='the config.ini to run with (its look; skate2_data / skate1_data)')
    parser.add_argument('--exe', default=EXE)
    parser.add_argument('--map', default='University.skate', help='where the run starts (default University.skate)')
    parser.add_argument('--out', default=OUT)
    parser.add_argument('--work', help='keep the run (log, stills) in this folder')
    parser.add_argument('--from-renders', help='convert the PNGs in this folder into --out; no run')
    args = parser.parse_args()
    if args.from_renders:
        print(f'{convert(args.from_renders, args.out)} photos in {args.out}')
        return
    if not args.config:
        parser.error('--config is needed for a run')
    work = args.work or tempfile.mkdtemp(prefix='location_photos_')
    renders, profile = os.path.join(work, 'renders'), os.path.join(work, 'profile')
    shutil.rmtree(renders, ignore_errors=True)
    os.makedirs(profile, exist_ok=True)
    config = os.path.join(work, 'config.ini')
    write_config(args.config, config)
    env = dict(os.environ, SKATE3_LOCATION_PHOTOS=renders)
    command = [args.exe, 'retail', args.map, '--config', config, '--hidden', '--mute-audio', '--no-controller', '--no-hud',
               '--window-size', '1280,720', '--profile-dir', profile, '--career-progress-save', profile]
    with open(os.path.join(work, 'log.txt'), 'w') as log:
        subprocess.run(command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=4 * 3600,
                       creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0))  # the PC stays free for other work
    made = convert(renders, args.out) if os.path.isdir(renders) else 0
    print(f'{made} photos in {args.out}; log {os.path.join(work, "log.txt")}')
    if not args.work:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == '__main__':
    main()
