#!/usr/bin/env python3
"""Lower SHA-pinned pure dual-body collision math to fixed native C control flow.
No instruction decoding, game executable bytes or runtime emulation is emitted.
Vector/friction leaves call independently authored native implementations.
"""
import argparse,hashlib,re
from pathlib import Path
from capstone import Cs,CS_ARCH_PPC,CS_MODE_32,CS_MODE_BIG_ENDIAN
from vehicle_dol import DolImage
from vehicle_ppc_reference import DOL_SHA256
START,END=0x80084690,0x80085cb4
PRE=r'''/* Fixed native dual-body collision math. Regenerate with the private DOL and
 tools/generate_body_object_react.py. No executable data or decoder is used. */
#include "mw_body_object_collision.h"
#include "mw_body_collision.h"
#include "mw_gekko_math.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
_Static_assert(sizeof(MwBodyObjectMoment)==276,"source moment numerical layout");
_Static_assert(offsetof(MwBodyObjectMoment,mass)==208,"source mass offset");
typedef struct {unsigned char data[4096];bool bad;} ObjectWorkspace;
static uint32_t obj_read(ObjectWorkspace *,uint32_t);
static void obj_write(ObjectWorkspace *w,uint32_t p,uint32_t v){if(p<0x1000||p>0x1ffcu){w->bad=true;return;}memcpy(w->data+p-0x1000,&v,4);}
static float obj_float(ObjectWorkspace *w,uint32_t p){uint32_t v=obj_read(w,p);float f;memcpy(&f,&v,4);return f;}
static double obj_double(ObjectWorkspace *w,uint32_t p){uint64_t bits=(uint64_t)obj_read(w,p)<<32|obj_read(w,p+4);double f;memcpy(&f,&bits,8);return f;}
static void obj_store(ObjectWorkspace *w,uint32_t p,float f){uint32_t v;memcpy(&v,&f,4);obj_write(w,p,v);}
static unsigned obj_cmp(double a,double b){return isnan(a)||isnan(b)?1:a<b?8:a>b?4:2;}
static unsigned obj_icmp(int32_t a,int32_t b){return a<b?8:a>b?4:2;}
static float obj_dot(const float a[3],const float b[3]){return fmaf(a[2],b[2],(a[0]*b[0])+(a[1]*b[1]));}
static void obj_call(ObjectWorkspace *w,uint32_t target,uint32_t r[32],double f[32]){
 float a[16],b[16],o[3],s=(float)f[1];unsigned an=3,bn=3;uint32_t out=r[5];
 if(target==0x80193420){f[1]=mw_gekko_sqrt_newton1(s);return;}
 if(target==0x801933d8)bn=0;
 if(target==0x801931c0)bn=0;
 if(target==0x801935a4)bn=16;
 if(target==0x80083680)an=2;
 for(unsigned k=0;k<an;k++)a[k]=obj_float(w,r[3]+k*4);
 for(unsigned k=0;k<bn;k++)b[k]=obj_float(w,r[4]+k*4);
 switch(target){
 case 0x801933d8:f[1]=obj_dot(a,a);return;
 case 0x80193088:f[1]=obj_dot(a,b);return;
 case 0x801930e8:for(unsigned k=0;k<3;k++)o[k]=a[k]+b[k];break;
 case 0x80193154:for(unsigned k=0;k<3;k++)o[k]=a[k]-b[k];break;
 case 0x801931c0:for(unsigned k=0;k<3;k++)o[k]=a[k]*s;out=r[4];break;
 case 0x801931dc:for(unsigned k=0;k<3;k++)o[k]=a[k]*b[k];break;
 case 0x80193010:
  o[0]=fmaf(a[1],b[2],-a[2]*b[1]);o[1]=-fmaf(a[0],b[2],-a[2]*b[0]);o[2]=-fmaf(a[1],b[0],-a[0]*b[1]);break;
 case 0x801935a4:
  for(unsigned k=0;k<3;k++)o[k]=fmaf(b[8+k],a[2],fmaf(b[4+k],a[1],b[k]*a[0]));
  break;
 case 0x80083680:{
  float n[3];for(unsigned k=0;k<3;k++)n[k]=obj_float(w,r[5]+k*4);
  int branch=mw_body_collision_tangent_response(a,b,n,s,o);if(branch<0){w->bad=true;return;}
  for(unsigned k=0;k<3;k++)obj_store(w,r[6]+k*4,o[k]);
  r[3]=(uint32_t)branch;return;
 }
 default:w->bad=true;return;
 }
 for(unsigned k=0;k<3;k++)obj_store(w,out+k*4,o[k]);
}
'''
POST=r'''
int mw_body_object_react(MwBodyObjectMoment *a,MwBodyObjectMoment *b,const MwBodyObjectPlane *p,unsigned passes){
 if(!a||!b||!p||a==b||passes<1||passes>64)return -1;
 const MwBodyObjectMoment *s[2]={a,b};
 for(unsigned j=0;j<2;j++){
  const float *v=(const float *)s[j];
  for(unsigned i=0;i<50;i++)if(!isfinite(v[i]))return -1;
  if(s[j]->immobile>1||s[j]->fixed_cg>1||!isfinite(s[j]->braking_force)||!isfinite(s[j]->mass)||s[j]->mass<=0||!isfinite(s[j]->inverse_mass)||s[j]->inverse_mass<0||!isfinite(s[j]->elasticity))return -1;
 }
 const float *v=(const float *)p;for(unsigned i=0;i<8;i++)if(!isfinite(v[i]))return -1;
 if(p->friction[0]<0||p->friction[1]<0)return -1;
 ObjectWorkspace w={0};memcpy(w.data+0x500,a,276);memcpy(w.data+0x680,b,276);memcpy(w.data+0x800,p,32);
 int hit=obj_react(&w,0x1500,0x1680,0x1800,passes);if(w.bad)return -1;
 MwBodyObjectMoment x,y;memcpy(&x,w.data+0x500,276);memcpy(&y,w.data+0x680,276);
 for(unsigned j=0;j<2;j++){
  MwBodyObjectMoment *s=j?&y:&x;const float *v=s->velocity;
  for(unsigned i=0;i<6;i++)if(!isfinite(v[i]))return -1;
 }
 *a=x;*b=y;return hit;
}
'''
def generate(path,out):
 raw=path.read_bytes()
 if hashlib.sha256(raw).hexdigest()!=DOL_SHA256:raise ValueError('Unknown executable revision')
 im=DolImage(raw);cs=Cs(CS_ARCH_PPC,CS_MODE_32|CS_MODE_BIG_ENDIAN);cs.skipdata=True
 ins=[next(cs.disasm(im.read(at,4),at))for at in range(START,END,4)]
 branches={'b','beq','bne','blt','bgt','ble','bge','bso'};labels={int(i.op_str.split(',')[-1].strip(),0)for i in ins if i.mnemonic in branches}
 constants=set();known={};lines=['static int obj_react(ObjectWorkspace *w,uint32_t a,uint32_t b,uint32_t plane,unsigned passes){','uint32_t r[32]={0};double f[32]={0};unsigned cr[8]={0};r[1]=0x1400;r[3]=a;r[4]=b;r[5]=plane;r[6]=passes;']
 def r(x):return 'r['+x[1:]+']'
 def f(x):return 'f['+x[1:]+']'
 def num(x):return str(int(x,0))
 def address(x):
  m=re.fullmatch(r'(-?0x[0-9a-f]+|-?[0-9]+)\((r[0-9]+)\)',x)
  if not m:raise ValueError('Address '+x)
  base,offset=m[2],int(m[1],0)
  if base in known:
   ptr=(known[base]+offset)&0xffffffff
   if ptr>=0x80000000:constants.add(ptr)
  return f'({r(base)}+({offset}))'
 def bit(x):
  m=re.fullmatch(r'cr([0-7])(lt|gt|eq|un)',x);return int(m[1]),{'lt':8,'gt':4,'eq':2,'un':1}[m[2]]
 for i in ins:
  op=i.mnemonic;args=[x.strip()for x in i.op_str.split(',')];word=im.u32(i.address)
  if i.address in labels:lines.append(f'L_{i.address:08x}:;')
  if word>>26 in (56,60)or op in ('stmw','lmw','mflr','mtlr','mfcr','mtcrf','crclr'):continue
  if op=='stwu':code=f'{r(args[0])}={address(args[1])};'
  elif op in ('li','lis'):
   value=(int(args[1],0)<<(16 if op=='lis'else 0))&0xffffffff;known[args[0]]=value;code=f'{r(args[0])}=UINT32_C({value});'
  elif op in ('addi','add','addic.'):
   code=f'{r(args[0])}={r(args[1])}+({num(args[2])if op!="add"else r(args[2])});'
   if op=='addic.':code+=f'cr[0]=obj_icmp((int32_t){r(args[0])},0);'
   known.pop(args[0],None)
  elif op=='xoris':code=f'{r(args[0])}={r(args[1])}^((uint32_t){num(args[2])}<<16);';known.pop(args[0],None)
  elif op=='mr':code=f'{r(args[0])}={r(args[1])};';known.pop(args[0],None)
  elif op=='slwi':code=f'{r(args[0])}={r(args[1])}<<{num(args[2])};';known.pop(args[0],None)
  elif op in ('lwz','lfs','lfd'):
   at=address(args[1]);code=f'{r(args[0])if op=="lwz"else f(args[0])}='+{'lwz':'obj_read','lfs':'obj_float','lfd':'obj_double'}[op]+f'(w,{at});'
   if op=='lwz':known.pop(args[0],None)
   if op=='lfd':
    m=re.fullmatch(r'(-?0x[0-9a-f]+|-?[0-9]+)\((r[0-9]+)\)',args[1]);base,offset=m[2],int(m[1],0)
    if base in known and known[base]>=0x80000000:constants.add((known[base]+offset+4)&0xffffffff)
  elif op in ('lfsx','lwzx'):code=f'{f(args[0])if op=="lfsx"else r(args[0])}='+('obj_float'if op=='lfsx'else'obj_read')+f'(w,{r(args[1])}+{r(args[2])});'
  elif op in ('stw','stfs'):code=('obj_write'if op=='stw'else'obj_store')+f'(w,{address(args[1])},{r(args[0])if op=="stw"else "(float)"+f(args[0])});'
  elif op=='stfsx':code=f'obj_store(w,{r(args[1])}+{r(args[2])},(float){f(args[0])});'
  elif op in ('fmr','fneg','frsp'):code=f'{f(args[0])}='+{'fmr':'','fneg':'-','frsp':'(float)'}[op]+f(args[1])+';'
  elif op in ('fadds','fsubs','fmuls','fdivs','fsub'):
   operation={'fadds':'+','fsubs':'-','fmuls':'*','fdivs':'/','fsub':'-'}[op];code=f'{f(args[0])}='+(''if op=='fsub'else'(float)')+f'({f(args[1])}{operation}{f(args[2])});'
  elif op in ('fmadds','fmsubs'):code=f'{f(args[0])}=fmaf((float){f(args[1])},(float){f(args[2])},{"-"if op=="fmsubs"else""}(float){f(args[3])});'
  elif op in ('cmpwi','cmpw','fcmpu'):
   field=0
   if args[0].startswith('cr'):field=int(args.pop(0)[2:])
   code=f'cr[{field}]='+('obj_cmp('+f(args[0])+','+f(args[1])if op=='fcmpu'else'obj_icmp((int32_t)'+r(args[0])+','+('(int32_t)'+r(args[1])if op=='cmpw'else num(args[1])))+');'
  elif op=='cror':
   d,dm=bit(args[0]);a,am=bit(args[1]);b,bm=bit(args[2]);code=f'cr[{d}]=(cr[{d}]&~{dm}u)|(((cr[{a}]&{am}u)||(cr[{b}]&{bm}u))?{dm}u:0);'
  elif op=='b':code=f'goto L_{int(args[-1],0):08x};'
  elif op in branches:
   field=int(args[0][2:])if len(args)>1 else 0;mask={'beq':2,'bne':2,'blt':8,'bge':8,'bgt':4,'ble':4,'bso':1}[op]
   code=f'if({"!"if op in ("bne","bge","ble")else""}(cr[{field}]&{mask}u))goto L_{int(args[-1],0):08x};'
  elif op=='bl':code=f'obj_call(w,0x{int(args[0],0):08x},r,f);'
  elif op=='blr':code='return (int32_t)r[3];'
  else:raise ValueError((hex(i.address),op,args))
  lines.append(' '+code)
 data=PRE+'\nstatic uint32_t obj_read(ObjectWorkspace *w,uint32_t p){uint32_t v;if(p>=0x1000&&p<=0x1ffcu){memcpy(&v,w->data+p-0x1000,4);return v;}switch(p){\n'
 for a in sorted(constants):data+=f'case UINT32_C(0x{a:08x}):return UINT32_C(0x{im.u32(a):08x});\n'
 data+='default:w->bad=true;return 0;}}\n'
 data+=f'/* Original numeric window SHA256 {hashlib.sha256(im.read(START,END-START)).hexdigest()} */\n'+'\n'.join(lines)+'\n}\n'+POST
 out.write_text(data);print('Generated fixed native dual response;',len(constants),'numeric constant words')
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--dol',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();generate(a.dol,a.output)
