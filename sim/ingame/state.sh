#!/usr/bin/env bash
# Save states, run for real in mGBA: plays sim/ingame/state.txt on the counting
# stand-in game (state.c), then compares the picture after each return and load
# with a run that never saved or loaded, at the same count. The same for the
# quick save and quick load keys (quick.txt).
#   sim/ingame/state.sh          (needs python3) → out/shots-state/*.ppm
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
export PATH=${DEVKITPRO:-/opt/devkitpro}/devkitARM/bin:$PATH
"$ROOT/sim/ingame/build.sh" >/dev/null
O=$ROOT/out/shots-state; mkdir -p "$ROOT/sim/build" "$O"
[ "$ROOT/sim/build/shot" -nt "$ROOT/sim/shot.c" ] || gcc -O2 -o "$ROOT/sim/build/shot" "$ROOT/sim/shot.c" -lmgba
ROOT=$ROOT O=$O python3 - <<'PY'
import os, subprocess, sys
root, out = os.environ['ROOT'], os.environ['O']
ok = True
def check(good, text):
    global ok
    ok &= bool(good); print(text, '' if good else 'WRONG')
for rom, play in (('state-test', 'state.txt'), ('quick-test', 'quick.txt')):
    nm = subprocess.run(['arm-none-eabi-nm', f'{root}/sim/build/ingame/{rom}.elf'], capture_output=True, text=True).stdout
    frames = next(l.split()[0] for l in nm.splitlines() if l.endswith(' frames'))
    def run(script):
        s = os.path.join(out, 'script.txt'); open(s, 'w').write(script.replace('FRAMES', frames))
        r = subprocess.run([root + '/sim/build/shot', f'{root}/out/{rom}.gba', s, out],
                           env={**os.environ, 'SHOT_BANKS': '1'}, capture_output=True, text=True, check=True)
        return [int(l.split()[-1]) for l in r.stderr.splitlines() if l.startswith('peek')]
    v = run(open(f'{root}/sim/ingame/{play}').read())
    if rom == 'state-test':
        check(v[1] == v[0] and v[2] > v[1] and v[4] < v[3] and v[5] == v[4] and v[6] == 0xFFFFFFFF - v[4], f'{rom} counts {v}')
        shots = (('5back', v[2]), ('6loaded', v[4]), ('7again', v[8]), ('8b', v[9]))
    else:
        check(v[1] > v[0] and v[3] < v[2], f'{rom} counts {v}')
        shots = (('1saved', v[1]), ('2loaded', v[3]))
    base = run('wait 100\npeek FRAMES 1\n')[0]
    for shot, n in shots:
        at = run(f'wait {100 + n - base}\nshot ref\npeek FRAMES 1\n')[0]
        same = open(f'{out}/{shot}.ppm', 'rb').read() == open(f'{out}/ref.ppm', 'rb').read()
        check(at == n and same, f'{shot}: at {n}, as in an undisturbed run:')
sys.exit(not ok)
PY
