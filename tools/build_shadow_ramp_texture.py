#!/usr/bin/env python3
"""Convert checksum-pinned original SHADOWRAMP pixels; no replacement gradient."""
import argparse
import json
from pathlib import Path
from build_carshadow_texture import build

if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--globalb',type=Path,required=True)
    parser.add_argument('--decoded',type=Path,required=True)
    parser.add_argument('--destination',type=Path,required=True)
    args=parser.parse_args()
    report=build(args,key='badb4475',name='SHADOWRAMP',side=8,stem='shadowramp',
        pixel_sha='2e0d064907b94ffa153dab4585062bb4b7b47782a32853955ff85432c56e2eff')
    print(json.dumps(report,indent=2))
