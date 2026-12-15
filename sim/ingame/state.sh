#!/usr/bin/env bash
# Save states, run for real in mGBA: plays sim/ingame/state.txt on the counting
# stand-in game (state.c), then compares the picture after each return and load
# with a run that never opened the menu, at the same count.
#   sim/ingame/state.sh          (needs python3) → out/shots-state/*.ppm
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
export PATH=${DEVKITPRO:-/opt/devkitpro}/devkitARM/bin:$PATH
"$ROOT/sim/ingame/build.sh" >/dev/null
O=$ROOT/out/shots-state; mkdir -p "$ROOT/sim/build" "$O"
[ "$ROOT/sim/build/shot" -nt "$ROOT/sim/shot.c" ] || gcc -O2 -o "$ROOT/sim/build/shot" "$ROOT/sim/shot.c" -lmgba
F=$(arm-none-eabi-nm "$ROOT/sim/build/ingame/state-test.elf" | awk '$3 == "frames" { print $1 }')
ROOT=$ROOT O=$O F=$F python3 - <<'PY'
import os, subprocess, sys
root, out, f = os.environ['ROOT'], os.environ['O'], os.environ['F']
def run(script):
    s = os.path.join(out, 'script.txt'); open(s, 'w').write(script.replace('FRAMES', f))
    r = subprocess.run([root + '/sim/build/shot', root + '/out/state-test.gba', s, out],
                       env={**os.environ, 'SHOT_BANKS': '1'}, capture_output=True, text=True, check=True)
    return [int(l.split()[-1]) for l in r.stderr.splitlines() if l.startswith('peek')]
v = run(open(root + '/sim/ingame/state.txt').read())
ok = v[1] == v[0] and v[2] > v[1] and v[4] < v[3] and v[5] == v[4] and v[6] == 0xFFFFFFFF - v[4]
print('counts:', *v, '' if ok else 'WRONG')
base = run('wait 100\npeek FRAMES 1\n')[0]
for shot, n in (('5back', v[2]), ('6loaded', v[4]), ('7again', v[8]), ('8b', v[9])):
    at = run(f'wait {100 + n - base}\nshot ref\npeek FRAMES 1\n')[0]
    same = at == n and open(f'{out}/{shot}.ppm', 'rb').read() == open(f'{out}/ref.ppm', 'rb').read()
    print(f'{shot}: at {n},', 'as in an undisturbed run' if same else 'DIFFERENT'); ok &= same
sys.exit(not ok)
PY
