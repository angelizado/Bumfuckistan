"""Bakes a world's reflection probes (what the wet ground reflects where the on-screen reflection runs out; research/modding/
WEATHER.md "Baked reflections") into local/cache/reflections/<Map>.s3probes, where the game reads them. One hidden, muted run of
the built game with SKATE3_BAKE_REFLECTIONS (tools/deck_viewer/main.cpp): it spreads the probes over the ground from the spawn and
the Challenge Map's places, stands the camera at each and reads the renderer's reflection cube back, then closes.

The run uses the game's own look whatever the config says (mods off, weather off, brightness 0 EV): the game relights the probes
from that as it plays. Needs a built deck viewer, your game files (SKATE3_FILES) and, for Skate 1 / 2 worlds, a config.ini whose
skate1_data / skate2_data lines point at their data.

    python tools/bake_reflections.py --config "<a config.ini>" --map University
    python tools/bake_reflections.py --config "<a config.ini>" --map University --area 230,-500,360,-370   # a box only (x0,z0,x1,z1)
"""
import argparse
import os
import re
import subprocess
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 'build', 'game', 'tools', 'deck_viewer', 'Release', 'skate3_deck_viewer.exe')


def write_config(source, path):
    text = open(source, encoding='utf-8-sig').read()
    # the game's own look at its own brightness, and no frame cap (a hidden window would be held at background_fps)
    for key, value in (('weather', 'off'), ('exposure_ev', '0'), ('performance_mode', 'off'), ('max_fps', '0'), ('vsync', 'off'),
                       ('background_fps', '0'), ('discord_status', 'off')):
        line = f'{key} = {value}'
        text, n = re.subn(rf'(?m)^{key}\s*=.*$', line, text)
        if n == 0:
            text += ('' if text.endswith('\n') else '\n') + line + '\n'
    open(path, 'w', encoding='utf-8').write(text)  # no BOM: the game reads one as part of a setting


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--config', required=True, help='a config.ini of the game (its data folders; its look is not used)')
    parser.add_argument('--map', default='University', help='the world to bake (default University)')
    parser.add_argument('--exe', default=EXE)
    parser.add_argument('--out', help='the pack (default local/cache/reflections/<map>.s3probes under the repository)')
    parser.add_argument('--spacing', type=float, help='metres between probes (default 24)')
    parser.add_argument('--area', help='only the nodes inside x0,z0,x1,z1 (metres)')
    parser.add_argument('--size', type=int, choices=(64, 128, 256, 512), help='a probe\'s pictures across (default 128)')
    parser.add_argument('--reach', type=float, help='metres from the spawn / a Challenge Map place a probe may stand (default 150)')
    parser.add_argument('--work', help='keep the run (its log, config and profile) in this folder')
    args = parser.parse_args()
    work = args.work or tempfile.mkdtemp(prefix='bake_reflections_')
    profile = os.path.join(work, 'profile')
    os.makedirs(profile, exist_ok=True)
    config = os.path.join(work, 'config.ini')
    write_config(args.config, config)
    out = os.path.abspath(args.out or os.path.join(ROOT, 'local', 'cache', 'reflections', args.map + '.s3probes'))
    env = dict(os.environ, SKATE3_BAKE_REFLECTIONS=out, SKATE3_HIDDEN_UNCAPPED='1')
    if args.spacing:
        env['SKATE3_BAKE_SPACING'] = str(args.spacing)
    if args.area:
        env['SKATE3_BAKE_AREA'] = args.area
    if args.size:
        env['SKATE3_BAKE_SIZE'] = str(args.size)
    if args.reach:
        env['SKATE3_BAKE_REACH'] = str(args.reach)
    command = [args.exe, 'retail', args.map + '.skate', '--config', config, '--mods', 'off', '--hidden', '--mute-audio', '--no-controller',
               '--no-online', '--no-aa', '--window-size', '640,360', '--profile-dir', profile, '--career-progress-save', profile]
    log = os.path.join(work, 'log.txt')
    with open(log, 'w') as stream:
        subprocess.run(command, cwd=ROOT, env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=6 * 3600,
                       creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0))  # the PC stays free for other work
    for line in open(log, errors='replace'):
        if line.startswith('REFLECTION_BAKE'):
            print(line.rstrip())
    print(f'pack: {out} ({os.path.getsize(out) // (1 << 20) if os.path.exists(out) else 0} MB); log {log}')


if __name__ == '__main__':
    main()
