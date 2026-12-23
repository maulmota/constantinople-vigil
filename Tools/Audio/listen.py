"""Publish 48 kHz listening examples from render.cpp without normalizing.

Run with Python -B from this folder after render.exe. All measurements use the
actual delivered stereo WAV. Only the final fade and editorial joins are added.
"""
from collections import OrderedDict
from pathlib import Path
import json
import sys
import wave

import numpy as np

HERE = Path(__file__).resolve().parent
OUT = HERE/'Auditions'
SR = 48000
SETS = OrderedDict([
    ('01-Combat', ('Music0', 'Music1', 'Music2')),
    ('02-Bosses', ('Boss0', 'Boss1', 'Boss2', 'Boss3')),
    ('03-Weapons', ('Weapons',)),
    ('04-Lamps', ('TwelveLamps', 'Cantors')),
    ('05-RingOut', ('RingOut',)),
    ('06-Voices', ('Voice0', 'Voice1', 'Voice2')),
    ('07-Rooms', ('Room0', 'Room1', 'Room2', 'Room3')),
    ('08-TheWatch', ('TheWatch',)),
    ('09-Bridles', ('Bridles',)),
])


def db(x):
    return float(20*np.log10(max(1e-12, abs(x))))


def raw(name):
    x = np.fromfile(HERE/(name+'.f32'), dtype='<f4').reshape(-1, 2)
    assert len(x) and np.isfinite(x).all() and abs(x).max() < .79001, name
    return x


def publish(name, sources, measure=True):
    if measure:
        from scipy import signal
        import soundfile as sf
        import pack as p

    file = OUT/(name+'.wav')
    out = []
    for src in sources:
        x = raw(src)
        if src == 'RingOut':
            gap = x[round(4.23*SR):round(5.18*SR)]
            assert not np.any(gap), f'Sound in the silence after the beam ({np.max(abs(gap))})'
            assert abs(x[round(5.35*SR):round(8.15*SR)]).max()>.02
        # Preserve opening transients and the full release at the ring-out.
        k = round(SR*(.12 if src.startswith('Voice') else .32 if src.startswith('Boss') else .55))
        x[-k:] *= np.cos(np.linspace(0, np.pi/2, k))[:, None]**2
        out.append(x)
    y = np.concatenate(out)
    if not measure:
        pcm = np.rint(32767*y).astype('<i2')
        with wave.open(str(file), 'wb') as wav:
            wav.setparams((2, 2, SR, 0, 'NONE', 'NONE'))
            wav.writeframes(pcm.tobytes())
        print(f'{file.name}  {len(y)/SR:.2f}s  PCM peak={np.max(abs(pcm))/32768:.5f}'
              f'  clipped={np.count_nonzero(abs(pcm)>=32767)}')
        return
    sf.write(file, np.rint(32767*y).astype('<i2'), SR, 'PCM_16')
    del y, out
    y, sr = sf.read(file, dtype='float32', always_2d=True)
    assert sr == SR and y.shape[1] == 2
    peak = db(np.max(np.abs(y)))
    # Use generous overlap to discard boundary transients on the interpolation.
    true = 0
    stride = SR*4
    for i in range(0, len(y), stride):
        start = max(0, i-128)
        z = signal.resample_poly(y[start:i+stride+128], 4, 1, axis=0, window=('kaiser', 9))
        true = max(true, abs(z[(i-start)*4:(i+stride-start)*4]).max())
    true = db(true)
    lufs = p.forge.orchestra.lufs(y, SR)
    assert true < -.5 and peak < -1.9 and -55 < lufs < -12
    print(f'{name:16} {len(y)/SR:6.2f}s   {lufs:6.2f} LUFS, {peak:6.2f} dBFS, {true:6.2f} dBTP', flush=True)
    return {'seconds': round(len(y)/SR, 3), 'LUFS': round(lufs, 2),
            'dBFS': round(peak, 2), 'estimated_dBTP_4x': round(true, 2)}


def check_library():
    import pack as p

    with p.BANK.open('rb') as f:
        magic, count, row_size, length, rate = p.HEADER.unpack(f.read(p.HEADER.size))
        assert magic == p.MAGIC and rate == SR and length == p.BANK.stat().st_size
        assert row_size == p.ROW.size and count == 1150 and length < 252*1024**2
        rows = [p.ROW.unpack(f.read(row_size)) for _ in range(count)]
        rows.sort(key=lambda r: r[1])
        assert len({row[0] for row in rows}) == 318
        assert f.tell() == rows[0][1]
        for row in rows:
            key, off, size, rate, channels, bus, priority, copies, gain, gap = row
            assert f.tell() == off
            pcm = np.frombuffer(f.read(size*channels*2), '<i2').reshape(-1, channels)
            assert np.any(pcm) and abs(pcm.astype('int32')).max()<32767, key
            assert np.isfinite(gain) and 0 < gain < 32 and 1 <= copies <= 16
            if p.BUS[bus] in ('score', 'air') or key.rstrip(b'\0') in (
                    b'dome_hold', b'chain_taut', b'charge', b'draw_creak',
                    b'fire_gather', b'wildfire', b'heartbeat', b'sounder_wake',
                    b'sounder_foam', b'sounder_keel', b'codex_trace', b'hour_needle', b'hour_hold'):
                distance = np.max(abs(pcm[0].astype('int32')-pcm[-1]))
                # Any loop seam must be quieter than the loudest ordinary
                # difference in the next and last half second.
                edge = max(abs(np.diff(a.astype('int32'), axis=0)).max()
                           for a in (pcm[:rate//2], pcm[-rate//2:]))
                assert distance <= max(edge, 4), (key, distance, edge)
        assert f.tell() == length
        compared = 0
        for i, (name, bus, priority, gain, x, rate) in enumerate(p.original()):
            key, off, size, sr, channels, strip, pri, copies, g, gap = rows[i]
            assert name.encode() == key.rstrip(b'\0') and p.BUS[strip] == bus
            assert len(x) == size and sr == rate and pri == priority
            if np.max(abs(x))>.999:
                scale = abs(x).max()/.997
                gain *= scale
                x = x/scale
            assert abs(g-gain)<1e-6
            f.seek(off)
            assert f.read(size*channels*2) == np.rint(x*32767.).astype('<i2').tobytes(), name
            compared += 1
        assert compared == 550
        print(f'All {compared} original sources match packed PCM after decoding and loop/IR processing.')


if __name__ == '__main__':
    if '--verify' in sys.argv:
        check_library()
    OUT.mkdir(exist_ok=True)
    if '--sounder' in sys.argv:
        examples = {'17-Sounder': ('Sounder',), '18-FindTheGap': ('FindTheGap',),
                    '19-ThreeNaves': ('ProwGilded', 'ProwDrowned', 'ProwBurning')}
        proof = {name: publish(name, sources) for name, sources in examples.items()}
        (OUT/'sounder-levels.json').write_text(json.dumps(proof, indent=2)+'\n', encoding='utf8')
        if '--clean' in sys.argv:
            for group in examples.values():
                for name in group:
                    (HERE/(name+'.f32')).unlink(missing_ok=True)
        sys.exit(0)
    if any(opt in sys.argv for opt in ('--foundry', '--chords', '--armaments', '--hour', '--deck', '--dawn', '--keeper')):
        if '--keeper' in sys.argv:
            names = ('LostName', 'LampBearing', 'UnderTheHood', 'NamesAtDawn')
            start, report = 35, 'keeper-levels.json'
        elif '--dawn' in sys.argv:
            names = ('Rosette', 'OpenDoors', 'LeaveTheApse')
            start, report = 32, 'dawn-levels.json'
        elif '--deck' in sys.argv:
            names = ('FiveChords', 'TwinTanks', 'Signatures', 'ThreeTerms')
            start, report = 28, 'deck-levels.json'
        elif '--hour' in sys.argv:
            names = ('Noon', 'Gnomon', 'FourDials', 'Eleven')
            start, report = 24, 'hour-levels.json'
        elif '--armaments' in sys.argv:
            names = ('WarMattock', 'Windlass', 'IlluminatedPage', 'InTheMirror')
            start, report = 20, 'armaments-levels.json'
        elif '--chords' in sys.argv:
            names = ('Water', 'Glass', 'SixChoices')
            start, report = 14, 'chord-levels.json'
        else:
            names = ('PracticePost', 'Bellfounder', 'FoundryScore')
            start, report = 11, 'foundry-levels.json'
        proof = {name: publish(f'{index}-{name}', (name,)) for index, name in enumerate(names, start)}
        (OUT/report).write_text(json.dumps(proof, indent=2)+'\n', encoding='utf8')
        if '--clean' in sys.argv:
            for name in names:
                (HERE/(name+'.f32')).unlink(missing_ok=True)
        sys.exit(0)
    if '--range' in sys.argv:
        # Focused review from the shipping bank, without the source project
        # or a full suite of float renders. Leave the gallery report intact.
        publish('10-DrownedRange', ('DrownedRange',), measure=False)
        if '--clean' in sys.argv:
            (HERE/'DrownedRange.f32').unlink(missing_ok=True)
        sys.exit(0)
    proof = {name: publish(name, sources) for name, sources in SETS.items()}
    (OUT/'levels.json').write_text(json.dumps(proof, indent=2)+'\n', encoding='utf8')
    if '--clean' in sys.argv:
        for group in SETS.values():
            for source in group:
                (HERE/(source+'.f32')).unlink(missing_ok=True)
