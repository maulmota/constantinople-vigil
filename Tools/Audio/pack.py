"""Build Content/Audio/Vigil.pcm from the first game's read-only sources.

The runtime needs only that single UFS file. Run with Python -B. See README.md
for the directory contract, which is also checked by the native parser.
"""
import os
import sys

sys.dont_write_bytecode = True
os.environ['OPENBLAS_NUM_THREADS'] = '1'
os.environ['OMP_NUM_THREADS'] = '1'

from pathlib import Path
import json
import struct
import time
from collections import Counter

import numpy as np
from scipy import signal
import soundfile as sf

import forge
import music
import movements
from Foundry import response  # Also registers the new dry instruments with forge.
from Sounder import score as sounder
from Armaments import instruments as armaments  # Registers the three optional kits.
from Hour import score as hour
from Keeper import score as keeper

KEEPER = ('name_', 'keeper_', 'warn_keeper_')

ROOT = Path(__file__).resolve().parents[2] / 'Content' / 'Audio'
BANK = ROOT / 'Vigil.pcm'
HEADER = struct.Struct('<8sIIII')
ROW = struct.Struct('<32sIII4Bff')
MAGIC = b'VIGPCM01'
BUS = ('step', 'foley', 'combat', 'creature', 'ambient', 'sting', 'ui', 'score', 'air', 'music', 'room', 'ending')

# Maximum simultaneous copies, minimum gap between onsets in seconds. Sources
# outside the camera, repeated field hits and volleys are also budgeted in C++.
RULE = {'': (3, .038), 'step_': (6, 0), 'hoof': (3, .1), 'scuff_': (2, .13), 'land_': (2, .12),
        'whoosh_': (3, .055), 'contact_': (3, .046), 'hit_': (3, .026), 'death_': (3, .085),
        'thump': (2, .085), 'guard': (2, .06), 'arrow_pass': (2, .105), 'ember': (2, .18),
        'rise_': (2, .24), 'warn_': (2, .15), 'breath_': (1, .56), 'chain_': (2, .16),
        'coins': (1, .12), 'ui_': (2, .045), 'bell': (1, 1.), 'count_': (2, .28),
        'lamp_': (2, .15), 'boss_wake': (1, 2.), 'eruption': (2, .15), 'semantron': (1, 2.),
        'fleck_': (2, .077), 'siphon': (2, .117), 'critical': (2, .18), 'danger': (1, .34),
        'looking_glass': (1, 1.65), 'porphyry': (1, 1.32), 'chariot': (2, .49), 'wreck': (1, .55),
        'sting_': (1, 1.), 'ring_city': (1, 5.), 'great_bell': (2, .46), 'wildfire': (2, .075),
        'bow_horn': (2, .07), 'steam': (2, .16), 'flame_pot': (2, .19), 'valve': (2, .155),
        'foundry_': (1, .22), 'foundry_rise': (1, 1.5), 'foundry_yoke': (2, .26),
        'warn_foundry_': (1, .24), 'hit_wood_fire': (2, .087),
        # The scull and central breaker make simultaneous wet contacts.
        'sounder_bite': (2, 0), 'sounder_wake': (3, 0), 'sounder_foam': (4, 0),
        # Owner-scoped traces and recovery clicks. Two players can release
        # together, and a party member's latch must not steal a local one.
        'mattock_bed': (2, .059), 'bolt_throw': (3, 0), 'bolt_crank': (3, 0),
        'bolt_latch': (3, 0), 'codex_cast': (3, 0), 'codex_trace': (4, 0),
        'codex_turn': (4, .028), 'codex_mark': (2, .047), 'codex_ignite': (2, .066),
        'hour_': (1, .082), 'hour_heel': (2, .105), 'hour_toe': (2, .105),
        'hour_light': (3, .026), 'hour_heavy': (3, .026), 'warn_hour_': (1, .135),
        'name_': (3, 0), 'name_step': (2, .12), 'name_lamp': (2, .185),
        'keeper_': (2, .068), 'keeper_light': (3, .026), 'keeper_heavy': (3, .026),
        'keeper_sole': (2, .085), 'keeper_pour': (3, 0), 'keeper_oil': (3, 0),
        'warn_keeper_': (1, .12)}
TRIMS = {'contact_heavy': -.9, 'contact_light': -.6, 'execution': -1.5, 'thump': -.5,
         'step_marble_giant': -1.7, 'count_go': -.8, 'coins': -1.2, 'chain_slam': -1.5,
         'chain_break': -1.3, 'boss_wake': -1.6, 'perfect_guard': -.6, 'hit_glass_heavy': -.8}
SOURCE = forge.LIBRARY


def rule(name):
    return RULE[max((k for k in RULE if name.startswith(k)), key=len)]


def fit_score(x, rate, target):
    x = x/np.max(np.abs(x))*.81
    return x, forge.db(target - forge.orchestra.lufs(x, rate))


def prepare_score(x, rate, seconds, edge=.1):
    # The original Vorbis tails include actual stationary audio outside each
    # loop. Knit that lead-in into the final 20 ms before discarding both pads.
    start = round(edge*rate)
    end = start+round(seconds*rate)
    k = round(.02*rate)
    assert len(x) >= end
    window = np.linspace(0, 1, k)[:, None]
    x[end-k:end] += (x[start-k:start]-x[end-k:end])*window
    return x[start:end]


def original():
    all_files = set()
    manifest = json.loads((SOURCE / 'sfx' / 'manifest.json').read_text())
    for name, meta in manifest['groups'].items():
        for path in meta['variations']:
            src = SOURCE/'sfx'/path
            all_files.add(src)
            x, rate = sf.read(src)
            assert rate == manifest['sampleRate'] and x.ndim == 1
            trim = meta['gain'] * forge.db(TRIMS.get(name, 0))
            yield name, meta['bus'], meta['priority'], trim, x, rate
    for name, path in manifest['rooms'].items():
        all_files.add(SOURCE/'sfx'/path)
        # Mono send downsampled by four. Multiply the impulse by four to
        # preserve its low-frequency response in a 12 kHz convolution.
        x = signal.resample_poly(music.room(name), 1, 4, axis=0)*4
        peak = abs(x).max()/.85
        yield 'room_'+name, 'room', 0, peak, x/peak, 12000
    assert all_files == set((SOURCE/'sfx').glob('*.ogg'))
    score = json.loads((SOURCE / 'score' / 'score.json').read_text())
    tracks = []
    for section in score['sections'].values():
        tracks.extend(('score', layer, section['bars']*section['bar'], section['edge'])
                      for layer in section['layers'].values())
    tracks.extend(('air', meta, meta['loop'], meta['edge']) for meta in score['ambience'].values())
    tracks.extend(('music', meta, 0, 0) for meta in score['stingers'].values())
    for bus, meta, seconds, edge in tracks:
        src = SOURCE/'score'/meta['file']
        all_files.add(src)
        x, rate = sf.read(src)
        assert x.shape[1] == 2 and rate == meta['rate']
        if seconds:
            x = prepare_score(x, rate, seconds, edge)
        yield src.stem, bus, 12, meta['gain'], x, rate
    assert all_files == set(SOURCE.rglob('*.ogg')), 'An original source was skipped'


def additional():
    for name, (_, _, count, priority, bus, _) in forge.CUES.items():
        if name.startswith(KEEPER):
            continue
        for take in range(count):
            x, gain = forge.render(name, take)
            yield name, bus, priority, gain, x, forge.SR
    for i in range(12):
        x, gain = fit_score(music.lamp(i), 16000, -34.2 if i == 0 else -39.2)
        yield f'cantor_{i+1:02d}', 'score', 10, gain, x, 16000
    for i in range(12):
        x, gain = fit_score(music.lamp(i, seven=True), 16000, -36.9 if i == 0 else -40.1)
        yield f'apse_{i+1:02d}', 'score', 10, gain, x, 16000
    for boss in ['warden', 'empress', 'quadriga', 'echo']:
        x, gain = fit_score(music.boss(boss), 48000, -28.5)
        yield 'answer_' + boss, 'score', 10, gain, x, 48000
    for name in movements.THEMES:
        x, gain = fit_score(movements.theme(name), 48000, -24.6)
        yield 'movement_' + name, 'score', 10, gain, x, 48000
    x = music.wake()
    # Preserve headroom and a clean, effects-controlled attack independent
    # of the musical response. Both are timed by a single audio-clock event.
    x *= .69 / np.max(abs(x))
    yield 'ring_city', 'ending', 15, 1, x, 48000
    x, gain = fit_score(response.performance(), 48000, -28.5)
    yield 'answer_bellfounder', 'score', 10, gain, x, 48000
    yield from pilot()
    yield from observatory()
    yield from keeper_tracks()


def keeper_tracks():
    # Append the new instruments after every earlier performance. All old
    # takes retain their sample bytes, casts, variations and relative order.
    for name, (_, _, count, priority, bus, _) in forge.CUES.items():
        if name.startswith(KEEPER):
            for take in range(count):
                x, gain = forge.render(name, take)
                yield name, bus, priority, gain, x, forge.SR
    x, gain = fit_score(keeper.response(), 16000, -28.5)
    yield 'answer_keeper', 'score', 10, gain, x, 16000


def observatory():
    for name, back, target in [('answer_horologist', False, -28.5), ('hour_after', True, -32.1)]:
        x, gain = fit_score(hour.response(back), 16000, target)
        yield name, 'score', 10, gain, x, 16000


def pilot():
    x, gain = fit_score(sounder.main(), 48000, -28.5)
    yield 'answer_sounder', 'score', 10, gain, x, 48000
    for room in sounder.ROOMS:
        x, gain = fit_score(sounder.shore(room), 16000, -33)
        yield 'prow_' + room, 'score', 10, gain, x, 16000


def pack():
    from itertools import chain
    ROOT.mkdir(parents=True, exist_ok=True)
    start = time.time()
    rows = []
    count = (528 + 22 + sum(spec[2] for spec in forge.CUES.values()) + 24 + 6
             + len(sounder.ROOMS) + len(movements.THEMES) + 1 + 2 + 1)
    assert count <= 1152  # Native director's take table.
    staging = Path(__file__).with_name('Vigil.part')
    with staging.open('wb') as out:
        out.seek(HEADER.size + count * ROW.size)
        for name, bus, priority, gain, x, rate in chain(original(), additional()):
            if len(rows) % 50 == 0 or name.startswith(('cantor_', 'apse_', 'answer_', 'movement_', 'ring_')):
                print(f'{time.time()-start:5.1f}s {len(rows):3d} {name}', flush=True)
            assert len(name) <= 31 and np.isfinite(x).all() and np.max(abs(x)) > .00001
            maximum, gap = rule(name)
            channels = 1 if x.ndim == 1 else x.shape[1]
            if np.max(abs(x)) > .999:
                scale = np.max(abs(x)) / .997
                x = x / scale
                gain *= scale
            rows.append((name.encode('ascii'), out.tell(), len(x), rate, channels, BUS.index(bus),
                         priority, maximum, gain, gap))
            out.write(np.rint(x*32767.).astype('<i2').tobytes())
        assert len(rows) == count and len({row[0] for row in rows}) <= 320
        size = out.tell()
        assert size < 252 * 1024**2
        out.seek(0)
        out.write(HEADER.pack(MAGIC, len(rows), ROW.size, size, 48000))
        for row in sorted(rows, key=lambda it: it[0]):
            out.write(ROW.pack(*row))
    staging.replace(BANK)
    print(f'{len(set(row[0] for row in rows))} cues | {len(rows)} takes | {size / 2**20:.2f} MiB')
    print(dict(Counter(BUS[row[5]] for row in rows)))
    print(f'Done in {time.time()-start:.2f}s')


if __name__ == '__main__':
    pack()
