"""Cross-check compiled C selection against every reachable MPF branch."""
from pathlib import Path
import subprocess
import sys
import tempfile

PROJECT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PROJECT / 'tools'))
from build_score_graph import generate, read_graph


TEST = r'''
#include "mw_score_graph.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    unsigned n = 0;
    assert(mw_score_step(0, &n, 1) == -1);
    assert(mw_score_step(5, &n, 1) == -1);
    assert(mw_score_step(1, NULL, 1) == -1);
    assert(mw_score_step(1, &n, 128) == -1 && n == 0);
    assert(mw_score_entry(0, 10) == ~0u && mw_score_entry(1, 14) == ~0u);
    for (unsigned bank = 1; bank <= MW_SCORE_BANKS; ++bank) {
        assert(mw_score_entry(bank, 17) == 0);
        for (unsigned event = 10; event <= 13; ++event)
            printf("%u\n", mw_score_entry(bank, event));
        for (unsigned node = 0; node < mw_score_banks[bank-1][1]; ++node) {
            for (unsigned control = 0; control <= 127; ++control) {
                unsigned next = node;
                int clip = mw_score_step(bank, &next, control);
                printf("%u %d\n", next, clip);
            }
        }
        n = ~0u;
        assert(mw_score_step(bank, &n, 0) == -1 && n == ~0u);
    }
}
'''


def verify(directory):
    assert generate(directory) == (PROJECT/'include/mw_score_graph.h').read_text()
    with tempfile.TemporaryDirectory() as tmp:
        binary = Path(tmp)/'score'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I',
                        PROJECT/'include', '-x', 'c', '-', '-o', binary],
                       input=TEST, text=True, check=True)
        rows = iter(subprocess.check_output([binary], text=True).splitlines())

    for bank, expected in enumerate(((0, 106, 213, 306), (0, 108, 186, 236),
                                     (0, 73, 134, 236), (0, 66, 166, 272)), 1):
        path = directory / f'MW_MUS_{bank}.MPF'
        roots, graph = read_graph(path)
        assert tuple(roots) == tuple(int(next(rows)) for _ in range(4)) == expected
        for node in range(max(graph)+1):
            for control in range(128):
                target, clip = map(int, next(rows).split())
                if node not in graph:
                    assert (target, clip) == (node, -1)
                    continue
                # Distance to a closed interval is zero while inside it.
                edges = graph[node][1]
                best = min(edges, key=lambda e: max(e[0]-control, control-e[1], 0))
                assert (target, clip) == (best[2], graph[best[2]][0]-1)
        print(path.name, len(graph)*128, 'reachable node/control pairs passed')
    assert next(rows, None) is None


if __name__ == '__main__':
    verify(Path(sys.argv[1]))
