"""Run with the directory containing the four original paired MPF/MUS banks."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from trace_music_control import trace


def verify(root):
    starts = [[0, 20, 40, 72], [0, 24, 48, 77],
              [0, 21, 42, 56], [0, 12, 24, 44]]
    sequences = [[0, 21, 40, 73, 42, 24, 5], [0, 25, 26, 77, 78, 27, 4],
                 [0, 22, 42, 57, 43, 21, 1], [0, 13, 24, 45, 26, 12, 1]]
    controls = [0, 63, 101, 127, 101, 63, 0]
    for i, expected in enumerate(sequences, 1):
        bank = root / f'MW_MUS_{i}.MPF'
        assert [trace(bank, [x])[0]['index'] for x in controls[:4]] == starts[i-1]
        rows = trace(bank, controls[:len(expected)])
        assert [row['index'] for row in rows] == expected
        assert [trace(bank, [x])[0]['index'] for x in (20, 65, 110)] == starts[i-1][:3]
        invalid = [[-1], [128]]
        if i == 2:
            assert rows[4]['source'] == 79 and rows[4]['target'] == 80
        for sequence in invalid:
            try:
                trace(bank, sequence)
            except ValueError:
                continue
            raise AssertionError((bank, sequence))
        print(bank.name, 'verified', len(rows), 'steps')


if __name__ == '__main__':
    verify(Path(sys.argv[1]))
