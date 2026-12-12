#!/usr/bin/env python3
"""Measure same-view shadow on/off captures; reject changes outside its footprint.

Use the isolated NFS_QA_SHADOW build with an unchanged parked source pose.
Mode3 hides the player and skips its shadow; mode2 hides only the player.
The optional modes6/10/14 bypass depth or boost alpha for diagnosis only.
These are screenshot measurements, not an original-console parity oracle.
"""
import argparse
import hashlib
import json
from pathlib import Path
from PIL import Image, ImageChops


def compare(before, after, box):
    a = Image.open(before).convert('RGB')
    b = Image.open(after).convert('RGB')
    if a.size != b.size or not (0 <= box[0] < box[2] <= a.width and 0 <= box[1] < box[3] <= a.height):
        raise ValueError('Captures must share dimensions and contain the selected viewport')
    a, b = a.crop(box), b.crop(box)
    difference = ImageChops.difference(a, b)
    raw = difference.tobytes()
    pixels = [raw[i:i+3] for i in range(0,len(raw),3)]
    changed = sum(any(p) for p in pixels)
    return dict(schema=1, before_sha256=hashlib.sha256(before.read_bytes()).hexdigest(),
                after_sha256=hashlib.sha256(after.read_bytes()).hexdigest(), viewport=box,
                pixels=len(pixels), changed_pixels=changed, changed_bounds=difference.getbbox(),
                maximum_rgb_difference=max(max(p) for p in pixels),
                mean_absolute_rgb_difference=sum(sum(p) for p in pixels)/(3*len(pixels)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    parser.add_argument('--box', required=True, help='Top LCD rectangle: left,top,right,bottom')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    box = tuple(int(v) for v in args.box.split(','))
    if len(box) != 4:
        parser.error('--box requires four integers')
    result = json.dumps(compare(args.before, args.after, box), indent=2)+'\n'
    if args.report:
        args.report.write_text(result)
    print(result, end='')
