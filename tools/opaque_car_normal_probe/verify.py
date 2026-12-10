#!/usr/bin/env python3
"""Check actual shader normal directions and explicit native V adaptation.

Synthetic source RGB is zero; K1=64 and alpha1 isolate the environment texture
through the adapter's actual complete opaque draw. No game art is used.
"""
import argparse
import json
from pathlib import Path
MORTON=(0,1,4,5,16,17,20,21)

def pixel(raw,x,y,width=240):
    at=(((y//8)*(width//8)+x//8)*64+MORTON[x&7]+2*MORTON[y&7])*4
    return tuple(raw[at:at+4][::-1])

def verify(path):
    raw=path.read_bytes()
    if len(raw)!=240*400*4:
        raise ValueError('Expected full240x400 RGBA8 framebuffer')
    # PICA sampler V is inverted relative to these explicit raw texture rows.
    expected=(((0,128,0),(255,128,0),(128,0,0),(128,255,0)),
              ((0,128,0),(255,128,0),(128,255,0),(128,0,0)))
    names=('-X','+X','-Y','+Y');cases=[]
    for row in range(2):
        for column in range(4):
            actual=pixel(raw,column*60+30,399-(row*200+100));wanted=expected[row][column]
            delta=[abs(actual[c]-wanted[c])for c in range(3)]
            if max(delta)>4 or actual[3]!=255:
                raise ValueError((names[column],bool(row),actual,wanted,delta))
            cases.append(dict(normal=names[column],environment_v_flip=bool(row),actual_rgba=actual,expected_rgb=wanted,maximum_error=max(delta)))
    output=(path.parent/'opaque-car-perspective-output.raw').read_bytes()
    capture=(path.parent/'opaque-car-perspective-c1.raw').read_bytes()
    if len(output)!=240*400*4 or len(capture)!=256*512*4:
        raise ValueError('Expected perspective output and source C1 target dumps')
    # Framebuffer dumps are top-down. The512-high texture target's400-high
    # bottom viewport starts at raw row112; the400-high output starts at0.
    # These are corresponding raster positions, not a resampled source image.
    maximum=[0]*4;exact=0
    for y in range(400):
        for x in range(240):
            source=pixel(capture,x,y+112,256);actual=pixel(output,x,y)
            wanted=tuple(min(255,source[c]*4)for c in range(3))+(255,)
            error=[abs(a-b)for a,b in zip(actual,wanted)]
            maximum=[max(a,b)for a,b in zip(maximum,error)];exact+=not any(error)
    if any(maximum):
        raise ValueError(('Cropped projective C1 sampling differs',maximum,exact))
    # Independently check source-input ownership/interpolation at each cell
    # centre. The chosen pixel lies in triangle(2,1,3), with per-corner clipW.
    u=30.5/60;v=100.5/200;weights=(1-u,1-v,u+v-1);corners=(2,1,3);ws=(2,1,4)
    divisor=sum(a/b for a,b in zip(weights,ws));centres=[]
    for i in range(8):
        actual=pixel(capture,(i%4)*60+30,112+399-((i//4)*200+100),256)
        expected=[]
        for channel in range(4):
            values=[(i*5+c*7+channel*13)%48 if channel<3 else(i*31+c*13)%256 for c in corners]
            expected.append(int(sum(a*b/c for a,b,c in zip(weights,values,ws))/divisor+.5))
        error=[abs(a-b)for a,b in zip(actual,expected)]
        if max(error)>2:raise ValueError(('Source C1 case ownership/interpolation differs',i,actual,expected))
        centres.append(dict(case=i,actual_rgba=actual,expected_rgba=expected,maximum_error=max(error)))
    return dict(schema=1,scope='Actual opaque-adapter synthetic normal projection, texture-unit/V transport and cropped projective C1 sampling',hardware_checked=False,cases=cases,
        perspective=dict(pixels=96000,exact_pixels=exact,maximum_rgba_error=maximum,clip_w_values=[.5,1,2,4],source_viewport_raw_origin=[0,112],source_centres=centres))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('raw',type=Path);p.add_argument('--report',type=Path);a=p.parse_args()
    result=json.dumps(verify(a.raw),indent=2)+'\n'
    if a.report:a.report.write_text(result)
    print(result,end='')
