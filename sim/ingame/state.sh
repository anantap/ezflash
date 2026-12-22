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
clashes = 0
def left_alone(r):
    global clashes
    n = sum(int(l.split()[1]) for l in r.stderr.splitlines() if l.startswith('clash'))
    clashes += n
    if n: print('  ', r.args[1].split('/')[-1], 'used SRAM while the cart copies a state in', n, 'frames')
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
        left_alone(r)
        return [int(l.split()[-1]) for l in r.stderr.splitlines() if l.startswith('peek')]
    v = run(open(f'{root}/sim/ingame/{play}').read())
    if rom == 'state-test':
        check(v[1] == v[0] and v[2] > v[1] and v[4] < v[3] and v[5] == v[4] and v[6] == 0xFFFFFFFF - v[4], f'{rom} counts {v}')
        check(v[10] < 300 and v[11] == 0x74697551, '  Save and quit restarts, with the mark for the kernel:')
        shots = (('5back', v[2]), ('6loaded', v[4]), ('7again', v[8]), ('8b', v[9]))
    else:
        check(v[1] > v[0] and v[3] < v[2], f'{rom} counts {v}')
        shots = (('1saved', v[1]), ('2loaded', v[3]))
    base = run('wait 100\npeek FRAMES 1\n')[0]
    for shot, n in shots:
        at = run(f'wait {100 + n - base}\nshot ref\npeek FRAMES 1\n')[0]
        same = open(f'{out}/{shot}.ppm', 'rb').read() == open(f'{out}/ref.ppm', 'rb').read()
        check(at == n and same, f'{shot}: at {n}, as in an undisturbed run:')
menu = 'hold L+R+START\nwait 6\nrelease\nwait 60\npress DOWN\npress A\nwait 800'
quick = 'hold L+R+SELECT\nwait 6\nrelease\nwait 300'
for rom, how in (('resume-test', menu), ('resume-quick', quick)):
    nm = subprocess.run(['arm-none-eabi-nm', f'{root}/sim/build/ingame/{rom}.elf'], capture_output=True, text=True).stdout
    frames = next(l.split()[0] for l in nm.splitlines() if l.endswith(' frames'))
    def play(script):
        s = os.path.join(out, 'script.txt'); open(s, 'w').write(script.replace('SAVE', how).replace('FRAMES', frames))
        r = subprocess.run([root + '/sim/build/shot', f'{root}/out/{rom}.gba', s, out],
                           env={**os.environ, 'SHOT_BANKS': '1'}, capture_output=True, text=True, check=True)
        left_alone(r)
        return [int(l.split()[-1]) for l in r.stderr.splitlines() if l.startswith('peek')]
    at, saved, normal, booting, resumed, later, next_, waiting, late = v = play(open(f'{root}/sim/ingame/resume.txt').read())
    print(f'{rom} counts {v}')
    check(200 < normal <= 300, '  a normal start after a save starts the game:')
    check(booting < 50, '  resuming, the game starts first:')
    check(at < resumed < at + 160, '  then the state loads:')
    check(later - resumed == 500, '  once:')
    check(next_ <= 400, '  not on the next normal start:')
    check(200 < waiting <= 290 and at < late < at + 160, '  without a sound timer, after 5 seconds:')
    base = play('wait 100\npeek FRAMES 1\n')[0]
    n = play(f'wait {100 + resumed - base}\nshot ref\npeek FRAMES 1\n')[0]
    check(n == resumed and open(f'{out}/1resumed.ppm', 'rb').read() == open(f'{out}/ref.ppm', 'rb').read(), '  the picture as in an undisturbed run:')
# (the conversion writes to SRAM; the kernel does that before the game starts,
# here the game does, so loading waits)
# saved with one patch, loaded with the other (Settings changed in between)
nm = subprocess.run(['arm-none-eabi-nm', f'{root}/sim/build/ingame/layout-test.elf'], capture_output=True, text=True).stdout
frames = next(l.split()[0] for l in nm.splitlines() if l.endswith(' frames'))
def layout(script):
    s = os.path.join(out, 'script.txt'); open(s, 'w').write(script.replace('FRAMES', frames))
    r = subprocess.run([root + '/sim/build/shot', f'{root}/out/layout-test.gba', s, out], env={**os.environ, 'SHOT_BANKS': '1'}, capture_output=True, text=True, check=True)
    left_alone(r)
    return [int(l.split()[-1]) for l in r.stderr.splitlines() if l.startswith('peek')]
quick_load = 'hold L+R+START\nwait 6\nrelease\nwait 200'
menu_load = menu.split('press A')[0] + 'press DOWN\npress DOWN\npress A\nwait 200'
base = layout('wait 100\npeek FRAMES 1\n')[0]
for text, one, two in (('menu to quick keys', menu + '\nhold SELECT\nreset\nwait 8\nrelease\nwait 660', quick_load),
                       ('quick keys to menu', 'hold SELECT\nreset\nwait 8\nrelease\nwait 492\n' + quick + '\nreset\nwait 660', menu_load)):
    n = layout(f'wait 500\n{one}\n{two}\nshot crossed\npeek FRAMES 1\nwait 100\npeek FRAMES 1\n')
    at = layout(f'wait {100 + n[0] - base}\nshot ref\npeek FRAMES 1\n')[0] if 0 < n[0] < 5000 else 0
    check(n[0] > 450 and n[1] - n[0] == 100 and at == n[0] and open(f'{out}/crossed.ppm', 'rb').read() == open(f'{out}/ref.ppm', 'rb').read(), f'{text} {n}:')
# saved while the game waits in the BIOS for the next frame, loaded while it
# doesn't, and the other way round: it has to go on, not start again
for rom, how, load in (('wait-test', menu, menu_load), ('wait-quick', quick, quick_load)):
    nm = subprocess.run(['arm-none-eabi-nm', f'{root}/sim/build/ingame/{rom}.elf'], capture_output=True, text=True).stdout
    frames = next(l.split()[0] for l in nm.splitlines() if l.endswith(' frames'))
    for start, text in ((300, 'saved waiting'), (520, 'saved busy')):
        s = os.path.join(out, 'script.txt')
        # on to the other half of the 512 frames, then load
        open(s, 'w').write(f'wait {start}\npeek {frames} 1\n{how}\nwait 660\nuntil {frames} {1060 if start == 300 else 1300}\npeek {frames} 1\n{load}\npeek {frames} 1\nwait 700\npeek {frames} 1\n')
        r = subprocess.run([root + '/sim/build/shot', f'{root}/out/{rom}.gba', s, out], env={**os.environ, 'SHOT_BANKS': '1'}, capture_output=True, text=True, check=True)
        left_alone(r)
        a, b, c, d = v = [int(l.split()[-1]) for l in r.stderr.splitlines() if l.startswith('peek')]
        check((a >> 8 & 1) != (b >> 8 & 1) and a <= c < a + 260 and d - c == 700, f'{rom}: {text}, loaded in the other: {v}:')
# what is heard while a state loads: the stand-in game's steady tone or nothing,
# never noise (its sound DMAs running on into what is being written)
import struct, wave
for rom, how, load in (('sound-test', menu, menu_load),
                       ('sound-quick', quick, 'hold L+R+START\nwait 6\nrelease\nwait 200')):
    s = os.path.join(out, 'script.txt')
    open(s, 'w').write(f'wait 500\n{how}\nhold SELECT\nreset\nwait 8\nrelease\nwav resume\nwait 250\nwavend\nwav load\n{load}\nwavend\n')
    subprocess.run([root + '/sim/build/shot', f'{root}/out/{rom}.gba', s, out], env={**os.environ, 'SHOT_BANKS': '1'}, capture_output=True, check=True)
    for part in ('resume', 'load'):
        w = wave.open(f'{out}/{part}.wav'); n = w.getnframes(); d = struct.unpack(f'<{2 * n}h', w.readframes(n))[::2]
        rough = lambda b: sum(abs(x - y) for x, y in zip(b, b[1:])) / len(b)
        tone = rough(d[-9000:])
        worst = max(rough(d[i:i + 1638]) for i in range(0, n - 1638, 1638))
        check(tone > 100 and worst < 1.4 * tone, f'{rom}: {part}: no noise, and the sound is back ({worst / max(tone, 1):.2f} of the tone):')
check(clashes == 0, f'SRAM used while the cart copies a state: {clashes} frames:')
sys.exit(not ok)
PY
