"""Ember Vale, an original 32-bar D minor score. py -3 tools/ember_vale.py [--check]"""
from pathlib import Path
from struct import pack
import argparse

PPQ = 96
END = 32 * 4 * PPQ
SONG = Path(__file__).resolve().parents[1] / 'examples/engine2d/audio/ember_vale.mid'


def vlq(n):
    assert 0 <= n < 1 << 28
    data = [n & 127]
    while n >= 128:
        n >>= 7
        data.insert(0, 128 | (n & 127))
    return bytes(data)


def track(events):
    data = bytearray()
    last = 0
    for tick, msg in sorted(events, key=lambda e: e[0]):
        data.extend(vlq(tick - last) + bytes(msg))
        last = tick
    data.extend(vlq(END - last) + bytes([255, 47, 0]))
    return b'MTrk' + pack('>I', len(data)) + data


def compose():
    parts = [[(0, [255, 81, 3, 7, 161, 32])]]  # 120 BPM
    for channel, program in [(0, 71), (1, 48), (2, 42), (9, None)]:
        events = [] if program is None else [(0, [192 + channel, program])]
        parts.append(events)

        def note(t, key, length, velocity):
            events.append((t, [144 + channel, key, velocity]))
            events.append((t + length, [128 + channel, key, 0]))

        for bar in range(32):
            start = bar * 384
            section, step = divmod(bar, 8)
            root = [38, 34, 41, 36, 38, 31, 34, 33][step]
            third = 3 if root in (38, 31) else 4
            chord = [root + x for x in (24, 24 + third, 31, 36)]
            if channel == 0:
                phrase = [[2, 1, 0, 1, 2], [0, 2, 3, 2, 1],
                          [3, 2, 1, 0, 2], [2, 0, 1, 2, 0]][(section + bar % 2) % 4]
                for t, degree, length in zip([0, 96, 144, 192, 288], phrase, [82, 41, 40, 85, 67]):
                    if t != 288 or step != 7:
                        note(start + t, chord[degree], length, 84 if t % 192 == 0 else 68)
            elif channel == 1:
                for key in chord[:3]:
                    note(start, key - 12, 300 if step == 7 else 350, 42 + section * 3)
            elif channel == 2:
                for i, offset in enumerate([0, 7, 12, 7]):
                    note(start + 96 * i, root + offset, 62, 82 if i == 0 else 65)
            else:
                for i in range(8):
                    if i % 2 == 0 or section in (1, 2):
                        note(start + i * 48, 42, 16, 38 if i % 2 else 52)
                    if i in (0, 3, 4, 6):
                        note(start + i * 48, [36, 41, 36, 45][(0, 3, 4, 6).index(i)], 24, 84)
    return b'MThd' + pack('>IHHH', 6, 1, len(parts), PPQ) + b''.join(map(track, parts))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    if parser.parse_args().check:
        if SONG.read_bytes() != compose():
            raise SystemExit('Ember Vale score differs from the packaged MIDI')
    else:
        with SONG.open('xb') as output:
            output.write(compose())
    print('Ember Vale GM, 5 tracks, 64 seconds OK')
