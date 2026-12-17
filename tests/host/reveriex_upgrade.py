"""Compare old saved TXT/EPUB frames with new warm and cold opens on the same book."""
import argparse
from pathlib import Path
import shutil
import tempfile

from test_resume import fixture, run


def compare(old, new, font):
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        fixture(root)
        for kind in ('epub', 'txt'):
            book = root / ('book.' + kind)
            seed = root / (kind + '-seed')
            initial, _ = run(old, kind, book, font, seed, root / (kind + '-initial'), 'seed')
            assert initial['stored'] == 2, initial
            reference = None
            for label, binary in [('old', old), ('warm', new), ('cold', new)]:
                state = root / (kind + '-' + label)
                shutil.copytree(seed, state)
                if label == 'cold':
                    shutil.rmtree(state / 'reading' / 'resume')
                data, frames = run(binary, kind, book, font, state, root / (state.name + '-frames'))
                assert len(frames) == 3, (kind, label, data)
                assert (data['hits'] > 0) == (label != 'cold'), (kind, label, data)
                if reference is None:
                    reference = frames
                assert frames == reference, (kind, label, 'resumed pixels changed')
                print(kind, label, 'hits', data['hits'], 'frames', len(frames))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('previous', type=Path)
    parser.add_argument('current', type=Path)
    args = parser.parse_args()
    compare(args.previous.resolve(), args.current.resolve(),
            str(Path(__file__).resolve().parents[2] / 'assets/fonts/reverie-default.ttf'))
