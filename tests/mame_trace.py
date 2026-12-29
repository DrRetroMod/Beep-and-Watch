#!/usr/bin/env python3
"""Compare our cores with MAME, instruction by instruction, on real ROMs.

usage: mame_trace.py MAME ROMDIR GW_TRACE [-s SECONDS] [-j JOBS] [-w WORKDIR] [game ...]

Both emulators get the same pseudo-random button presses. Every executed
instruction's PC, ACC, C, BM, BL and W must match.
"""
import argparse, concurrent.futures as cf, itertools, os, random, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = {8: 'BA', 9: 'B', 10: 'ACL'}

def table():
    src = open(os.path.join(HERE, '../core/games.inc')).read()
    return {n: [(int(p), int(m, 16), a) for p, m, a in re.findall(r'\{(\d+), (0x\w+), Action::(\w+)', b)]
            for n, b in re.findall(r'InputDef in_(gnw_\w+)\[\] = \{(.*?)\n\};', src, re.S)}

def make_script(inputs, seconds, seed):
    """[(frame, port, mask, on)]: start game A or B, then mash buttons."""
    rng = random.Random(seed)
    by = {a: (p, m) for p, m, a in inputs}
    play = [(p, m) for p, m, a in inputs if a not in ('GameA', 'GameB', 'Time', 'Alarm', 'Acl', 'Cheat')]
    ev, end = [], int(seconds * 60)
    def tap(f, key, n=6): ev.extend([(f, *key, 1), (f + n, *key, 0)])
    if 'Time' in by: tap(90, by['Time'], 12)
    f = 180
    while f < end - 30:
        tap(f, by[rng.choice([k for k in ('GameA', 'GameA', 'GameB') if k in by])], 12)
        stop = f + 60 * rng.randint(8, 14)
        f += 30
        while f < min(stop, end - 30):
            n = rng.randint(3, 14); tap(f, rng.choice(play), n); f += n + rng.randint(2, 20)
        if rng.random() < .3 and 'Acl' in by: tap(f + 10, by['Acl'], 10); f += 40
        f += 20
    return sorted(ev)

LUA = '''local d = manager.machine.debugger
d:command('trace mame.log,maincpu,noloop,{tracelog "@%%x %%x %%x %%x %%x %%x\\n",pc,acc,c,bm,bl,w}')
d.execution_state = 'run'
local ev = {%s}
local co = coroutine.wrap(function()
  for _, e in ipairs(ev) do
    local dt = (e[1] - 0.5) / 60 - manager.machine.time:as_double()
    if dt > 0 then emu.wait(dt) end
    manager.machine.ioport.ports[e[2]]:field(e[3]):set_value(e[4])
  end
end)
co()
'''

def run(game, a, inputs):
    d = os.path.join(a.work, game); shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    ev = make_script(inputs, a.seconds, game)
    with open(d + '/in.lua', 'w') as f:
        f.write(LUA % ','.join('{%d,":%s",%d,%d}' % (e[0], NAMES.get(e[1], 'IN.%d' % e[1]), e[2], e[3]) for e in ev))
    with open(d + '/in.txt', 'w') as f:
        # MAME's frames are truncated to end just before the exact tick, hence the -1
        for e in ev: f.write('%d %d %d %d\n' % ((e[0] * 32768 - 1) // 60, e[1], e[2], e[3]))
    p = subprocess.run(['nice', '-n', '15', a.mame, game, '-rompath', a.roms, '-video', 'none', '-sound', 'none', '-nothrottle', '-debug',
                        '-debugger', 'none', '-numprocessors', '1', '-autoboot_delay', '0', '-autoboot_script', 'in.lua',
                        '-str', str(int(a.seconds)), '-skip_gameinfo'], cwd=d, capture_output=True, text=True, errors='replace')
    if not os.path.exists(d + '/mame.log'): return game, 'no MAME trace: ' + p.stderr[-300:], 0
    ours = subprocess.Popen(['nice', '-n', '15', a.trace, game, os.path.join(a.roms, game + '.zip'), d + '/in.txt', str(a.seconds)], stdout=subprocess.PIPE, text=True)
    n, bad, hist, spare = 0, None, [], [0, 0]
    with open(d + '/mame.log', errors='replace') as f:
        for ref, got in itertools.zip_longest((l[1:].strip().lower() for l in f if l[0] == '@'), (l.strip() for l in ours.stdout)):
            if ref is None or got is None: # one side has ended; count what the other still has
                spare[ref is None] += 1
                continue
            n += 1; hist = (hist + [ref])[-4:]
            if ref != got: bad = 'differs at instruction %d: MAME %s | ours %s | before: %s' % (n, ref, got, hist[:-1]); break
    ours.stdout.close()
    if bad: ours.kill()
    code = ours.wait()
    # The two stop at slightly different moments, but MAME by about a frame (up to 265 seen)
    if not bad and code: bad = 'gw-trace exited with %d after %d instructions' % (code, n)
    if not bad and max(spare) > 600: bad = '%s stopped early: the other ran %d more instructions' % ('ours' if spare[0] else 'MAME', max(spare))
    if not bad and p.returncode: bad = 'MAME exited with %d: %s' % (p.returncode, p.stderr[-300:])
    if not a.keep: os.remove(d + '/mame.log')
    return game, bad, n

if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('mame'); ap.add_argument('roms'); ap.add_argument('trace'); ap.add_argument('games', nargs='*')
    ap.add_argument('-s', '--seconds', type=float, default=60); ap.add_argument('-j', type=int, default=2)
    ap.add_argument('-w', '--work', default='build/trace'); ap.add_argument('--keep', action='store_true')
    a = ap.parse_intermixed_args(); a.work = os.path.abspath(a.work); a.trace = os.path.abspath(a.trace)
    t = table(); games = a.games or [g for g in t if os.path.exists(os.path.join(a.roms, g + '.zip'))]
    fails = 0
    with cf.ThreadPoolExecutor(a.j) as ex:
        for g, bad, n in ex.map(lambda g: run(g, a, t[g]), games):
            print('%-14s %-5s %9d instructions %s' % (g, 'FAIL' if bad or not n else 'ok', n, bad or ''), flush=True)
            fails += bool(bad or not n)
    print('%d of %d match' % (len(games) - fails, len(games))); sys.exit(bool(fails))
