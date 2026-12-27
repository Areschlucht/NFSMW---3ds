#include "mw_ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint16_t x,y,advance;uint8_t w,h;int8_t left;uint8_t top; } UiGlyph;
typedef struct { float turn;uint16_t color;int8_t x,y;uint8_t alpha; } RimPixel;
static void build_rim(MwUiAssets *assets,unsigned char *fallback,float progress);
struct MwUiAssets {
    RimPixel rim[4096];
    unsigned rim_count;
    const unsigned char *font,*title,*logo,*background;
    unsigned char menu_bg[MW_UI_BYTES];
    UiGlyph ascii[128],title_ascii[128];
};
typedef struct { unsigned char *fb;const MwUiAssets *assets;bool title; } UiCanvas;
static void menu_backdrop(unsigned char *fb,const unsigned char *art);
static uint32_t little32(const unsigned char *p)
{ return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
static unsigned little16(const unsigned char *p)
{ return p[0]|((unsigned)p[1]<<8); }
static uint32_t crc32(const unsigned char *p,size_t n)
{
    uint32_t crc=~0u;
    while (n--) {
        crc^=*p++;
        for (unsigned b=0;b<8;++b) crc=(crc>>1)^(0xedb88320u&(0u-(crc&1)));
    }
    return ~crc;
}
MwUiAssets *mw_ui_assets_decode(const void *data,size_t bytes)
{
    const unsigned char *p=data;
    if (!p || bytes<48 || bytes>400000 || memcmp(p,"NUI2",4) ||
        little32(p+4)!=2 || little32(p+8)!=bytes) return NULL;
    unsigned count=little32(p+16),tc=little32(p+20),font=little32(p+24),title=little32(p+28);
    unsigned logo=little32(p+32),bg=little32(p+36);
    if (!count || count>256 || tc!=37 || little32(p+40)!=256 || little32(p+44)!=160 ||
        font!=48+(count+tc)*12 || title!=font+65536 || logo!=title+40960 ||
        bg!=logo+65536 || bytes!=(size_t)bg+MW_UI_BYTES ||
        crc32(p+48,bytes-48)!=little32(p+12)) return NULL;
    unsigned char seen[8192]={0};
    for (unsigned bank=0;bank<2;++bank) {
        memset(seen,0,sizeof(seen));unsigned n=bank?tc:count,base=48+(bank?count*12:0);
        for (unsigned i=0;i<n;++i) {
            const unsigned char *g=p+base+i*12;unsigned code=little16(g),w=g[2],h=g[3];
            unsigned x=little16(g+4),y=little16(g+6),advance=little16(g+10),max_h=bank?160:256;
            if ((seen[code/8]&(1u<<(code%8))) || x>=256 || y>=max_h || w>48 || h>48 || x+w>256 || y+h>max_h ||
                !advance || advance>48 || g[9]>48 || (int8_t)g[8]<-16 || (int8_t)g[8]>16) return NULL;
            seen[code/8]|=(unsigned char)(1u<<(code%8));
        }
        /* Every character required by this bank must exist. */
        for (unsigned ch=32;ch<127;++ch) {
            bool required=!bank || ch==' ' || (ch>='A' && ch<='Z') || (ch>='0' && ch<='9');
            if (required && !(seen[ch/8]&(1u<<(ch%8)))) return NULL;
        }
    }
    MwUiAssets *a=calloc(1,sizeof(*a)+bytes-48);if (!a) return NULL;
    unsigned char *copy=(unsigned char *)(a+1);memcpy(copy,p+48,bytes-48);
    a->font=copy+font-48;a->title=copy+title-48;a->logo=copy+logo-48;a->background=copy+bg-48;
    for (unsigned i=0;i<count+tc;++i) {
        const unsigned char *g=copy+i*12;unsigned ch=little16(g);if (ch>=128) continue;
        UiGlyph *out=i<count?&a->ascii[ch]:&a->title_ascii[ch];
        *out=(UiGlyph){.x=(uint16_t)little16(g+4),.y=(uint16_t)little16(g+6),
            .advance=(uint16_t)little16(g+10),.w=g[2],.h=g[3],.left=(int8_t)g[8],.top=g[9]};
    }
    menu_backdrop(a->menu_bg,a->background);
    build_rim(a,NULL,0);
    return a;
}
void mw_ui_assets_free(MwUiAssets *assets) { free(assets); }

/* Original generic 5x7 UI font. These are not extracted game graphics. */
static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:./+-?";
static const unsigned char glyphs[][5]={
 {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
 {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
 {65,65,127,65,65},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
 {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
 {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
 {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
 {3,4,120,4,3},{97,81,73,69,67},
 {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
 {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
 {54,73,73,73,54},{6,73,73,41,30},
 {0,54,54,0,0},{0,96,96,0,0},{32,16,8,4,2},{8,8,62,8,8},
 {8,8,8,8,8},{2,1,81,9,6}
};
enum { BG=0x1082, PANEL=0x18c3, LINE=0x4208, TEXT=0xef7b,
       MUTED=0x9cf3, ACCENT=0xef5b, ALERT=0xfba8 };
static void pixel(unsigned char *fb,int x,int y,unsigned color)
{
    if ((unsigned)x>=MW_UI_WIDTH || (unsigned)y>=MW_UI_HEIGHT) return;
    unsigned i=((unsigned)x*240+239-(unsigned)y)*2;
    fb[i]=(unsigned char)color;fb[i+1]=(unsigned char)(color>>8);
}
static void rect(unsigned char *fb,int x,int y,int w,int h,unsigned color)
{
    /* Columns are contiguous in the rotated framebuffer. Clip once rather
       than checking bounds/recomputing a multiply for each filled pixel. */
    int right=x+w,bottom=y+h;
    if (x<0) x=0;
    if (y<0) y=0;
    if (right>MW_UI_WIDTH) right=MW_UI_WIDTH;
    if (bottom>MW_UI_HEIGHT) bottom=MW_UI_HEIGHT;
    if (x>=right || y>=bottom) return;
    for (int px=x;px<right;++px) {
        unsigned char *p=fb+((unsigned)px*240+240-(unsigned)bottom)*2;
        for (int py=y;py<bottom;++py,p+=2) {
            p[0]=(unsigned char)color;p[1]=(unsigned char)(color>>8);
        }
    }
}
static void blend(unsigned char *fb,int x,int y,unsigned color,unsigned alpha)
{
    if (!alpha || (unsigned)x>=320 || (unsigned)y>=240) return;
    unsigned i=((unsigned)x*240+239-(unsigned)y)*2;
    unsigned old=fb[i]|((unsigned)fb[i+1]<<8),inv=255-alpha;
    unsigned r=(((color>>11)*alpha+(old>>11)*inv+127)/255);
    unsigned g=((((color>>5)&63)*alpha+((old>>5)&63)*inv+127)/255);
    unsigned b=(((color&31)*alpha+(old&31)*inv+127)/255);
    pixel(fb,x,y,(r<<11)|(g<<5)|b);
}
static int text_width(const UiCanvas *c,const char *s,unsigned scale)
{
    int width=0;
    for (;*s;++s) {
        unsigned ch=(unsigned char)*s;
        const UiGlyph *g=c->assets && ch<128?(c->title?&c->assets->title_ascii[ch]:&c->assets->ascii[ch]):NULL;
        unsigned divisor=c->title?4:2;
        width+=g?(int)((g->advance*scale+divisor-1)/divisor):(int)(6*scale);
    }
    return width;
}
static void logo(UiCanvas *c,int x,int y,unsigned width)
{
    unsigned height=width/4;
    for (unsigned py=0;py<height;++py) for (unsigned px=0;px<width;++px) {
        const unsigned char *p=c->assets->logo+((py*64/height)*256+px*256/width)*4;
        unsigned color=((unsigned)(p[0]>>3)<<11)|((unsigned)(p[1]>>2)<<5)|(p[2]>>3);
        blend(c->fb,x+(int)px,y+(int)py,color,p[3]);
    }
}
static void angled(unsigned char *fb,int x,int y,int width,int height,unsigned color)
{
    for (int row=0;row<height;++row) {
        int shift=(height-1-row)/3;
        rect(fb,x+shift,y+row,width-height/3,1,color);
    }
}
static void text(UiCanvas *c,int x,int y,const char *s,unsigned scale,unsigned color)
{
    unsigned char *fb=c->fb;
    if (c->assets) {
        for (;*s;++s) {
            unsigned ch=(unsigned char)*s;if (ch>=128) ch='?';
            const UiGlyph *g=c->title?&c->assets->title_ascii[ch]:&c->assets->ascii[ch];
            if (!g->advance) { x+=(int)(6*scale);continue; }
            unsigned divisor=c->title?4:2;
            unsigned w=(g->w*scale+divisor-1)/divisor,h=(g->h*scale+divisor-1)/divisor;
            const unsigned char *font=c->title?c->assets->title:c->assets->font;
            for (unsigned py=0;py<h;++py) for (unsigned px=0;px<w;++px) {
                unsigned sx=px*divisor/scale,sy=py*divisor/scale;
                unsigned a=font[(g->y+sy)*256+g->x+sx];
                if (scale<divisor) {
                    unsigned sx1=sx+1<g->w?sx+1:sx,sy1=sy+1<g->h?sy+1:sy;
                    a=(a+font[(g->y+sy)*256+g->x+sx1]+
                        font[(g->y+sy1)*256+g->x+sx]+
                        font[(g->y+sy1)*256+g->x+sx1]+2)/4;
                }
                blend(fb,x+(int)px+g->left*(int)scale/(int)divisor,y+(int)py+(int)(g->top*scale/divisor),color,a);
            }
            x+=(int)((g->advance*scale+divisor-1)/divisor);
        }
        return;
    }
    for (;*s;++s,x+=(int)(6*scale)) {
        unsigned char ch=(unsigned char)*s;
        if(ch>='a'&&ch<='z')ch-=32;
        const char *g=strchr(alphabet,ch);
        if (!g) continue;
        const unsigned char *columns=glyphs[g-alphabet];
        for (unsigned a=0;a<5;++a) for (unsigned b=0;b<7;++b)
            if (columns[a]&(1u<<b)) rect(fb,x+(int)(a*scale),y+(int)(b*scale),(int)scale,(int)scale,color);
    }
}
/* White coverage mask from the same font as the driving HUD. */
void mw_ui_start_cue(const MwUiAssets *assets,unsigned value,unsigned char *canvas)
{
    static const char *labels[]={"GO!","1","2","3"};
    memset(canvas,0,MW_UI_BYTES);
    UiCanvas c={canvas,assets,false};
    if(value<4)text(&c,16,16,labels[value],4,0xffff);
}
static void title_text(UiCanvas *c,int x,int y,const char *s,unsigned scale,unsigned color)
{
    c->title=c->assets!=NULL;text(c,x,y,s,scale,color);c->title=false;
}
static bool valid(const MwUiModel *m)
{
    return m && (unsigned)m->mode<=MW_UI_MOVIE && m->frontend_count<=6 &&
        (unsigned)m->panel<=MW_UI_DIAGNOSTICS &&
        (unsigned)m->road_status<=MW_UI_MAP_LOADING;
}
static void button(UiCanvas *c,int x,int width,const char *label,bool active)
{
    if (c->assets) angled(c->fb,x,208,width,28,active?ACCENT:PANEL);
    else rect(c->fb,x,208,width,28,active?ACCENT:PANEL);
    text(c,x+(width-text_width(c,label,1))/2,216,label,1,active?BG:TEXT);
}
static void binding(UiCanvas *c,int x,int y,const char *key,const char *label)
{
    text(c,x,y,key,1,ACCENT);text(c,x+30,y,label,1,TEXT);
}
static void help(UiCanvas *c,int x,int y,bool classic)
{
    binding(c,x,y,classic?"A":"R","ACCELERATE");
    binding(c,x,y+16,classic?"B":"L",classic?"BRAKE":"BRAKE / REVERSE");
    binding(c,x,y+32,"Y",classic?"REVERSE":"LOOK BACK");
    binding(c,x,y+48,classic?"R":"A","HANDBRAKE");
    binding(c,x,y+64,"PAD","STEER");
    binding(c,x,y+80,"X","RESET CAR");
    binding(c,x,y+96,"UP","ENTER LOCATION");
    binding(c,x,y+112,classic?"L":"B","NITROUS");
    binding(c,x,y+128,"DN","NEXT TRACK");
    binding(c,x,y+144,"ZR","CAMERA / TAP SPEED");
}
static void stat(UiCanvas *c,int y,const char *label,float number)
{
    char s[32];
    if (!isfinite(number) || number<0 || number>9999) snprintf(s,sizeof(s),"%s --",label);
    else snprintf(s,sizeof(s),"%s %.1F MS",label,(double)number);
    /* Keep the whole reading within the panel with the proportional font. */
    text(c,118,y,s,text_width(c,s,2)>188?1:2,TEXT);
}
static void fitted_text(UiCanvas *c,int x,int y,const char *value,int width,unsigned color)
{
    char line[128];snprintf(line,sizeof(line),"%s",value?value:"");
    size_t n=strlen(line);
    if(text_width(c,line,1)>width){
        while(n&&text_width(c,line,1)>width-text_width(c,"...",1))line[--n]=0;
        memcpy(line+n,"...",4);
    }
    text(c,x,y,line,1,color);
}
static void rival_dossier(UiCanvas *c,const MwUiModel *m)
{
    unsigned char *fb=c->fb;char number[24];
    /* A continuous dossier, rather than selectable strips of biography text.
       Keep the extracted graffiti backdrop at the edges; dark paper supports
       the original body font at the bottom screen's native resolution. */
    rect(fb,8,27,304,176,BG);rect(fb,8,27,3,176,ACCENT);
    rect(fb,0,0,320,24,BG);
    title_text(c,12,2,"BLACKLIST",2,TEXT);
    snprintf(number,sizeof(number),"#%02u",m->rival_rank<=15?m->rival_rank:0);
    angled(fb,258,1,54,22,ACCENT);text(c,274,7,number,1,BG);
    const char *aka=m->frontend_title?m->frontend_title:"";
    text(c,20,33,aka,text_width(c,aka,2)<=280?2:1,TEXT);
    fitted_text(c,20,54,m->rival_name,280,MUTED);
    rect(fb,20,69,280,1,LINE);
    text(c,20,76,"CAR",1,MUTED);fitted_text(c,92,76,m->rival_car,208,TEXT);
    text(c,20,93,"STRENGTH",1,MUTED);fitted_text(c,92,93,m->rival_strength,208,TEXT);
    text(c,20,115,"BIO",1,ACCENT);
    snprintf(number,sizeof(number),"PAGE %u",m->rival_page+1);
    text(c,300-text_width(c,number,1),115,number,1,MUTED);
    rect(fb,20,128,280,1,LINE);
    for(unsigned i=0;i<m->frontend_count;i++)
        text(c,20,133+(int)i*11,m->frontend_rows[i]?m->frontend_rows[i]:"",1,TEXT);
    angled(fb,12,208,142,19,m->rival_page?PANEL:BG);
    text(c,23,213,"X  PREVIOUS",1,m->rival_page?TEXT:MUTED);
    angled(fb,166,208,142,19,ACCENT);
    text(c,178,213,m->rival_last_page?"A  CLOSE":"A  NEXT",1,BG);
    if(m->frontend_hint)fitted_text(c,12,231,m->frontend_hint,296,ALERT);
    else if(m->rival_can_back)text(c,12,231,"B  BACK",1,MUTED);
}
/* Five-pixel box filter. Copy each line before writing so the blur
   stays symmetric, including at the clamped edges of the rotated LCD. */
static void soften_line(unsigned char *start,int length,int stride)
{
    uint16_t line[MW_UI_WIDTH];
    for(int i=0;i<length;i++)line[i]=little16(start+i*stride);
    for(int i=0;i<length;i++){
        unsigned r=2,g=2,b=2;
        for(int j=i-2;j<=i+2;j++){
            unsigned c=line[j<0?0:j>=length?length-1:j];
            r+=c>>11;g+=(c>>5)&63;b+=c&31;
        }
        unsigned color=(r/5<<11)|(g/5<<5)|(b/5);
        start[i*stride]=(unsigned char)color;
        start[i*stride+1]=(unsigned char)(color>>8);
    }
}
/* Threshold the supplied splash into a two-tone print. Keep the gold
   ink at the edges so it cannot compete with the focus brackets. */
static void menu_backdrop(unsigned char *fb,const unsigned char *art)
{
    for(int x=0;x<320;x++){
        for(int y=0;y<240;y++){
            unsigned src=little16(art+2*(240*x+239-y));
            unsigned light=(src>>11)+((src>>5)&63)+(src&31);
            int edge=x+y/2;
            unsigned color=light<16?0x0841:light<28?0x10a3:0x2125;
            if(edge<88||edge>388){
                bool dim=y<26||y>164||edge>55;
                color=light<13?0x0841:light<22?0x39a2:dim?0x6243:0xbca7;
            }
            pixel(fb,x,y,color);
        }
    }
    /* Cache once at asset load. Animated menus only copy the finished art. */
    for(int x=0;x<320;x++)soften_line(fb+x*480,240,2);
    for(int y=0;y<240;y++)soften_line(fb+y*2,320,480);
    /* Broad overhead light behind the buttons, falling off at the edges. */
    for(int x=0;x<320;x++)for(int y=0;y<240;y++){
        int dx=x-150,dy=y-92;
        int radius=dx*dx+2*dy*dy;
        unsigned shade=radius>40000?128:256-radius/313;
        unsigned falloff=radius<36000?(36000-radius)/140:0;
        unsigned light=falloff*falloff/86;
        /* Stable ordered dithering prevents RGB565 contour bands. */
        static const unsigned char bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
        unsigned bias=bayer[(y%4)*4+x%4]*16+8;
        unsigned color=little16(fb+2*(240*x+239-y));
        unsigned r=((color>>11)*shade+bias+light)/256;
        unsigned g=(((color>>5)&63)*shade+bias+light*2)/256;
        unsigned b=((color&31)*shade+bias+light*4/5)/256;
        pixel(fb,x,y,(r<<11)|(g<<5)|b);
    }
}
/* Fit the reference HUD's dark bezel and ten translucent sectors to
   the 128px map. Fold each quadrant to measure the two interior seams
   against rays at 36 and 72 degrees, without per-pixel trigonometry. */
/* Geometry, antialias coverage and heat angles are independent of the car.
   Store the annulus once with the UI assets instead of computing atan2 per
   covered pixel during each navigation refresh. */
static void build_rim(MwUiAssets *assets,unsigned char *fallback,float progress)
{
    for(int x=-68;x<68;x++)for(int y=-68;y<68;y++){
        int u=abs(2*x+1),v=abs(2*y+1),r2=u*u+v*v;
        if(r2<116*116||r2>=136*136)continue;
        float radius=.5f*sqrtf((float)r2);
        unsigned coverage=(unsigned)(255*fminf(1,fminf(radius-58,68-radius)));
        bool gap=v<=2||abs(588*u-809*v)<1800||abs(951*u-309*v)<1800;
        unsigned gray=gap?0:(unsigned)(90*fminf(1,fmaxf(0,radius-63)));
        unsigned color=((gray>>3)<<11)|((gray>>2)<<5)|(gray>>3);
        float turn=7;
        if(!gap&&radius>=64){
            turn=atan2f(y+.5f,x+.5f)+2.35619449f;
            if(turn<0)turn+=6.28318531f;
        }
        unsigned alpha=coverage*(radius<63?248:195)/255;
        if(assets){
            if(assets->rim_count>=sizeof(assets->rim)/sizeof(*assets->rim)){assets->rim_count=0;return;}
            assets->rim[assets->rim_count++]=(RimPixel){turn,color,x,y,alpha};
        }else blend(fallback,211+x,100+y,turn<progress?0xfdcb:color,alpha);
    }
}
static void minimap_rim(unsigned char *fb,const MwUiAssets *assets,float progress)
{
    float angle=progress*6.28318531f;
    if(!assets||!assets->rim_count){build_rim(NULL,fb,angle);return;}
    for(unsigned i=0;i<assets->rim_count;i++){
        const RimPixel *p=assets->rim+i;
        blend(fb,211+p->x,100+p->y,p->turn<angle?0xfdcb:p->color,p->alpha);
    }
}
bool mw_ui_gauge_valid(const unsigned char *data,size_t size)
{
    return data && size==4+4*88*88*4+32*128 && !memcmp(data,"NGD1",4);
}

/* Both overlays are uploaded serially on the render thread. */
static unsigned char top_scratch[MW_UI_BYTES];
bool mw_ui_top_police(unsigned char *dst,size_t bytes,const unsigned char *pack,size_t size,
                      const MwPoliceHud *h)
{
    if(!dst||bytes<256*64*4||!pack||size<8||(memcmp(pack,"NPH1",4)&&memcmp(pack,"NPH2",4))||!h||
       !isfinite(h->arrest)||!isfinite(h->escape)||!isfinite(h->pressure)||!isfinite(h->elapsed)||h->elapsed<0)return false;
    const unsigned morton[8]={0,1,4,5,16,17,20,21};
    unsigned layers=little32(pack+4);
    if(!layers||layers>128)return false;
    size_t at=8;
    memset(dst,0,256*64*4);
    for(unsigned i=0;i<layers;i++){
        if(size-at<6)return false;
        const unsigned char *p=pack+at;
        unsigned mode=p[0],control=p[1],x=p[2],y=p[3],w=p[4],height=p[5];
        at+=6;
        unsigned tint[4]={255,255,255,255};
        if(mode&128){
            if(size-at<12||pack[3]!='2')return false;
            /* FEng pulse keys at 0, 100 and 200 ticks (1200 ticks/s). */
            bool pulse=(control==3||control==6)?h->arrest>0:h->escape>0;
            float t=1-fabsf(fmodf(h->elapsed,1.f/6.f)*12-1);
            for(unsigned k=0;k<4;k++){
                const unsigned char *key=pack+at+k;
                tint[k]=pulse?(unsigned)lroundf(key[4]+t*(key[8]-key[4])):key[0];
            }
            at+=12;
        }
        if(!w||!height||x+w>160||y+height>64||size-at<4*w*height)return false;
        const unsigned char *pixels=pack+at;
        at+=4*w*height;
        if(!(mode&(h->cooldown?2:1)))continue;
        if(control>=10&&control<20&&control!=10+h->units)continue;
        float fraction=1;
        switch(control){
        case 1:fraction=h->pressure;break;
        case 2:fraction=-h->pressure;break;
        case 3:fraction=h->arrest;break;
        case 4:case 5:fraction=h->escape;break;
        }
        unsigned span=(unsigned)lroundf(w*fminf(1,fmaxf(0,fraction)));
        unsigned start=(control==1||control==3)?w-span:0;
        unsigned count=control>=30?h->damaged:h->taken_out;
        if(count>999)count=999;
        unsigned digits=control<20?1:count>=100?3:count>=10?2:1;
        for(unsigned place=0;place<digits;place++,count/=10){
            if(control>=20 && control%10!=count%10)continue;
            int left=(int)x+(control>=30?(int)(digits-1-place)*6:-(int)place*6);
            if(left<0||left+(int)w>160)return false;
            for(unsigned v=0;v<height;v++)for(unsigned u=start;u<start+span;u++){
                const unsigned char *src=pixels+4*(v*w+u);
                unsigned alpha=src[3]*tint[3]/255;
                if(!alpha)continue;
                unsigned px=left+u,py=y+v;
                unsigned char *out=dst+4*((py/8*32+px/8)*64+morton[px&7]+2*morton[py&7]);
                unsigned back=out[0]*(255-alpha)/255;
                for(unsigned k=1;k<=3;k++)
                    out[k]=(src[3-k]*tint[3-k]/255*alpha+out[k]*back)/(alpha+back);
                out[0]=alpha+back;
            }
        }
    }
    return at==size;
}

bool mw_ui_top_gauge(unsigned char *texture,size_t bytes,const MwUiModel *m)
{
    if(!texture||bytes<128*128*4||!m||m->mode!=MW_UI_DRIVE)return false;
    unsigned char *pixels=top_scratch;
    UiCanvas canvas={.fb=pixels,.assets=m->assets};
    UiCanvas *c=&canvas;
    rect(pixels,10,30,88,88,0);
    float value=isfinite(m->speed_mps)?fabsf(m->speed_mps)*(m->imperial?2.2369363f:3.6f):0;
    char speed[4];
    snprintf(speed,sizeof speed,"%03u",value>=999?999:(unsigned)value);
    const unsigned char *face=NULL;
    if(m->gauge&&m->max_rpm>0&&isfinite(m->max_rpm)&&isfinite(m->rpm)){
        /* FEngHud::ChooseMaxRpmTextureNumber rounds strict thresholds upward. */
        unsigned dial=m->max_rpm<7000?0:m->max_rpm<8000?1:m->max_rpm<9000?2:3;
        const unsigned char *faces=m->gauge+4,*p=faces+dial*88*88*4;
        face=p;
        for(int y=0;y<88;y++)for(int x=0;x<88;x++,p+=4){
            unsigned rgb=((p[0]>>3)<<11)|((p[1]>>2)<<5)|(p[2]>>3);
            blend(c->fb,10+x,30+y,rgb,p[3]);
        }
        const unsigned char *needle=faces+4*88*88*4;
        float fraction=fminf(1,fmaxf(0,m->rpm/(7000+1000*dial)));
        /* The zero and maximum ticks on the stock dial span 232 degrees. */
        float angle=(116.f*fraction*2-116.f)*.01745329252f;
        float dx=sinf(angle),dy=-cosf(angle);
        unsigned color=m->redline>0&&m->rpm>=m->redline?0xf900:0xfda8;
        for(int y=-42;y<=42;y++)for(int x=-42;x<=42;x++){
            float side=x*dy-y*dx;
            if(fabsf(side)>3)continue;
            int v=(int)(64+(x*dx+y*dy)*1.5f);
            if((unsigned)v<128)blend(c->fb,54+x,74+y,color,needle[v*32+(int)(16+side*2)]);
        }
        char gear[4]="R";
        if(m->gear_slot==1)gear[0]='N';
        else if(m->gear_slot>1)snprintf(gear,sizeof gear,"%u",(m->gear_slot-1)%100);
        text(c,54-text_width(c,gear,1)/2,56,gear,1,0);
        text(c,54-text_width(c,speed,1)/2,84,speed,1,0);
        const char *unit=m->imperial?"MPH":"KM/H";
        text(c,54-text_width(c,unit,1)/2,97,unit,1,TEXT);
    }else{
        text(c,20,62,speed,3,TEXT);
        text(c,34,90,m->imperial?"MPH":"KM/H",1,TEXT);
    }
    static const unsigned morton[8]={0,1,4,5,16,17,20,21};
    for(unsigned y=0;y<88;y++)for(unsigned x=0;x<88;x++){
        unsigned rgb=little16(pixels+2*((10+x)*240+209-y));
        unsigned char *out=texture+4*((y/8*16+x/8)*64+morton[x&7]+2*morton[y&7]);
        out[0]=rgb?255:face?face[4*(y*88+x)+3]:0;
        out[1]=(rgb&31)*255/31;
        out[2]=((rgb>>5)&63)*255/63;
        out[3]=(rgb>>11)*255/31;
    }
    return true;
}

bool mw_ui_render(unsigned char *fb,size_t bytes,const MwUiModel *m,const unsigned char *map)
{
    if (!fb || bytes<MW_UI_BYTES || !valid(m)) return false;
    UiCanvas canvas={.fb=fb,.assets=m->assets};UiCanvas *c=&canvas;
    if(m->assets&&((m->mode==MW_UI_FRONTEND&&!m->rival_dossier)||m->mode==MW_UI_DRIVE||m->mode==MW_UI_CONTROLS))memcpy(fb,m->assets->menu_bg,MW_UI_BYTES);
    else if (m->assets) memcpy(fb,m->assets->background,MW_UI_BYTES);
    else rect(fb,0,0,320,240,BG);
    if(m->mode==MW_UI_TITLE) {
        /* Press Start uses its full-screen artwork, without a duplicate header. */
    } else if(m->mode==MW_UI_FRONTEND&&!m->rival_dossier){
        if(m->assets)logo(c,180,4,132);
        fitted_text(c,12,12,m->alias_name?m->alias_name:"NO ALIAS",160,TEXT);
    } else if (m->assets && m->mode==MW_UI_MENU) {
        logo(c,12,0,192);text(c,224,12,"3DS",1,TEXT);text(c,224,25,"PROTOTYPE",1,MUTED);
    } else {
        rect(fb,0,0,320,24,PANEL);rect(fb,0,23,320,1,ACCENT);
        if (m->assets) logo(c,6,0,96);
        else text(c,8,8,"NFS MOST WANTED",1,TEXT);
        if(m->mode==MW_UI_DRIVE)text(c,226,8,"ROCKPORT",1,TEXT);
        else if(m->mode==MW_UI_CONTROLS)text(c,214,8,m->classic_controls?"3DS":"GAMECUBE",1,TEXT);
        else if(m->mode!=MW_UI_FRONTEND)text(c,206,8,"3DS PROTOTYPE",1,MUTED);
    }
    if (m->mode==MW_UI_TITLE) {
        if(m->assets) logo(c,24,48,272);
        else title_text(c,25,72,"MOST WANTED",2,TEXT);
        title_text(c,55,162,"PRESS START",2,TEXT);
    } else if (m->mode==MW_UI_MOVIE) {
        if(m->assets)logo(c,24,48,272);
        title_text(c,18,144,"CAREER",2,TEXT);
        text(c,18,179,m->movie_muted?"VIDEO AUDIO UNAVAILABLE":"",1,MUTED);
        text(c,18,218,"START: SKIP MOVIE",1,TEXT);
    } else if (m->mode==MW_UI_FRONTEND) {
        if(m->rival_dossier){rival_dossier(c,m);return true;}
        const char *heading=m->frontend_title?m->frontend_title:"MAIN MENU";
        if(m->frontend_title_body)fitted_text(c,12,44,heading,296,TEXT);
        else {
            if(text_width(c,heading,2)<=296){
                int x=m->icon_menu?308-text_width(c,heading,2):12;
                text(c,x+1,43,heading,2,0);
                text(c,x,41,heading,2,TEXT);
            }else{
                fitted_text(c,13,47,heading,296,0);
                fitted_text(c,12,45,heading,296,TEXT);
            }
        }
        if(m->icon_menu&&m->menu_icons){
            const MwMenuLayout *menu=m->icon_menu;
            if(!mw_menu_icons_render(m->menu_icons,menu,fb,bytes))return false;
            const char *label=mw_menu_action_label(menu->actions[menu->selected]);
            unsigned scale=text_width(c,label,2)<=252?2:1;
            int x=(320-text_width(c,label,scale))/2;
            int lift=menu->entrance<=100?(int)menu->entrance*6/100:0;
            text(c,x+1,174+lift,label,scale,0);
            text(c,x,172+lift,label,scale,TEXT);
            const char *car=m->car_name?m->car_name:"";
            int car_x=(320-text_width(c,car,1))/2;
            fitted_text(c,car_x<34?34:car_x,197,car,252,MUTED);
        }else for(unsigned i=0;i<m->frontend_count;i++){
            int y=73+(int)i*22;
            bool active=i==m->selected;
            if(active)angled(fb,10,y,300,20,ACCENT);
            else for(int j=16;j<304;j++)blend(fb,j,y+20,TEXT,64);
            int x=active?32:20;
            const char *row=m->frontend_rows[i]?m->frontend_rows[i]:"";
            if(!active)fitted_text(c,x+1,y+4,row,280,0);
            fitted_text(c,x,y+3,row,300-x,active?BG:TEXT);
        }
        rect(fb,12,215,296,1,LINE);
        if(!m->frontend_hint||!strcmp(m->frontend_hint,"A: SELECT  B: BACK")){
            text(c,12,220,"B: BACK",1,TEXT);
            text(c,308-text_width(c,"A: SELECT",1),220,"A: SELECT",1,TEXT);
        }else fitted_text(c,12,220,m->frontend_hint,296,TEXT);
    } else if (m->mode==MW_UI_DRIVE) {
        rect(fb,6,30,96,140,PANEL);
        if(!map||m->panel!=MW_UI_NAVIGATION||m->road_status==MW_UI_MAP_PAUSED)
            rect(fb,108,30,206,140,PANEL);
        char s[40];
        text(c,14,40,m->race_running?"RACE":"DRIVE",1,MUTED);
        if(m->race_running&&m->road_status==MW_UI_ROAD_LOADED){
            unsigned cs=(unsigned)(m->race_elapsed_us/10000%6000000);
            snprintf(s,sizeof(s),"%02u:%02u.%02u",cs/6000,cs/100%60,cs%100);
            text(c,14,65,s,1,TEXT);
            if(m->race_position&&m->race_position<=m->race_field){
                snprintf(s,sizeof(s),"POS %u/%u",m->race_position,m->race_field);
                text(c,14,91,s,1,ACCENT);
            }
        }else{
            text(c,14,65,m->speed_mps<-.5f?"REVERSE":"FORWARD",1,TEXT);
            text(c,14,91,m->handbrake?"HANDBRAKE":"",1,ACCENT);
        }
        snprintf(s,sizeof(s),"FPS %u",m->fps>999?999:m->fps);text(c,14,151,s,1,MUTED);
        if(m->road_status==MW_UI_MAP_PAUSED&&m->map_failure_reason){
            text(c,118,39,"LOAD ERROR",1,ALERT);
            const char *reason=m->map_failure_reason;
            for(unsigned row=0;row<6&&*reason;row++){
                char line[29];unsigned count=0;
                while(count<28&&*reason)line[count++]=*reason++;
                line[count]=0;text(c,118,57+(int)row*16,line,1,TEXT);
            }
        }
        else if (m->panel==MW_UI_HELP) help(c,118,39,m->classic_controls);
        else if (m->panel==MW_UI_DIAGNOSTICS) {
            text(c,118,39,"PERFORMANCE",1,ACCENT);
            stat(c,59,"GPU",m->gpu_ms);stat(c,75,"DRAW",m->draw_ms);stat(c,91,"LOGIC",m->logic_ms);
            snprintf(s,sizeof(s),"WORLD TRIS %u",m->triangles);text(c,118,111,s,1,TEXT);
            snprintf(s,sizeof(s),"DRAW CALLS %u",m->draw_calls);text(c,118,127,s,1,TEXT);
            int slip=isfinite(m->slip_degrees)?(int)fminf(180,fmaxf(-180,m->slip_degrees)):0;
            snprintf(s,sizeof(s),"SLIP %+d DEG",slip);text(c,118,147,s,1,MUTED);
            if(m->stream_peak_ms>0)stat(c,159,"MAP PEAK",m->stream_peak_ms);
        } else if (map) {
            for (unsigned y=0;y<MW_UI_MAP_HEIGHT;++y) for (unsigned x=12;x<140;++x) {
                int dx=(int)x-76,dy=(int)y-64;
                unsigned alpha=m->map_mask?m->map_mask[y*128+x-12]:(dx*dx+dy*dy<63*63?255:0);
                if(!alpha)continue;
                const unsigned char *p=map+(y*MW_UI_MAP_WIDTH+x)*3;
                unsigned c=((unsigned)(p[0]>>3)<<11)|((unsigned)(p[1]>>2)<<5)|(p[2]>>3);
                if(alpha==255)pixel(fb,(int)x+135,(int)y+36,c);
                else blend(fb,(int)x+135,(int)y+36,c,alpha);
            }
            float heat=isfinite(m->heat)?fminf(10,fmaxf(1,m->heat)):1;
            minimap_rim(fb,m->assets,heat-floorf(heat));
            if(m->heat_icon){
                for(int y=0;y<16;y++)for(int x=0;x<16;x++){
                    const unsigned char *src=m->heat_icon+4*(y*16+x);
                    unsigned v=src[0];
                    unsigned color=((v>>3)<<11)|(((v*186/255)>>2)<<5)|((v*94/255)>>3);
                    blend(fb,139+x,31+y,color,src[3]);
                }
                char multiplier[8];snprintf(multiplier,sizeof(multiplier),"x%u",(unsigned)heat);
                text(c,156,32,multiplier,1,0);text(c,155,31,multiplier,1,0xfdcb);
            }
        } else text(c,140,94,"MAP UNAVAILABLE",1,MUTED);
        static const char *messages[]={"COLONIAL - LOADED ROAD","ROAD EDGE AHEAD","ROAD EDGE BEHIND","EDGE REACHED - REVERSE OR RESET","MAP LOAD FAILED - X RESET","LOADING ORIGINAL ROCKPORT"};
        const char *status=m->road_status==MW_UI_ROAD_LOADED&&m->streamed_map?(m->exploration?"ROCKPORT - UNLOCKED EXPLORATION":"ROCKPORT - ORIGINAL COLLISION"):messages[m->road_status];
        if(m->road_status==MW_UI_ROAD_LOADED&&m->interaction_prompt)status=m->interaction_prompt;
        if(m->destination_can_enter&&m->road_status==MW_UI_ROAD_LOADED)
            rect(fb,6,171,308,20,PANEL);
        text(c,8,179,status,1,m->destination_can_enter?ACCENT:m->road_status?ALERT:TEXT);
        text(c,8,194,m->audio_status?m->audio_status:"D-PAD LEFT: MAP ZOOM",1,MUTED);
        button(c,6,96,"MENU",false);button(c,108,100,"HELP",m->panel==MW_UI_HELP);
        button(c,214,100,"STATS",m->panel==MW_UI_DIAGNOSTICS);
    } else if (m->mode==MW_UI_MENU) {
        const char *items[]={"DRIVE COLONIAL","GARAGE","CONTROLS","DISPLAY","QUIT"};
        for (unsigned i=0;i<5;++i) {
            bool selected=i==m->selected;
            if (m->assets) angled(fb,12,54+(int)i*24,296,21,selected?ACCENT:PANEL);
            else rect(fb,12,54+(int)i*24,296,21,selected?ACCENT:PANEL);
            title_text(c,24,54+(int)i*24,i==0&&m->streamed_map?"DRIVE ROCKPORT":items[i],m->assets?2:1,selected?BG:TEXT);
        }
        text(c,12,178,m->streamed_map?"ORIGINAL ROCKPORT / COLONIAL START":"ORIGINAL ROCKPORT / COLONIAL SAMPLE",1,MUTED);
        text(c,12,194,m->streamed_map?"STREAMED MAP / PROTOTYPE PHYSICS":"PARTIAL MAP / PROTOTYPE PHYSICS",1,MUTED);
        text(c,12,218,"TOUCH OR PAD + A TO SELECT",1,TEXT);
    } else if (m->mode==MW_UI_CONTROLS) {
        text(c,12,29,"DRIVING CONTROLS",2,TEXT);help(c,12,53,m->classic_controls);
        binding(c,176,53,"SEL","LOOK BACK");
        binding(c,176,69,"LT","MAP ZOOM");
        binding(c,176,85,"RT","MESSAGES");
        binding(c,176,101,"A","SKIP SCENE");
        angled(fb,170,130,138,26,ACCENT);
        text(c,182,139,"SWITCH LAYOUT",1,BG);
        button(c,6,308,"BACK TO MENU",false);
    } else if (m->mode==MW_UI_DISPLAY) {
        title_text(c,12,36,"DISPLAY",2,TEXT);
        rect(fb,12,70,296,52,PANEL);
        text(c,24,89,"WORLD COLOUR",2,TEXT);
        text(c,248,89,"ON",2,ACCENT);
        text(c,16,140,"ORIGINAL-STYLE WARM COLOURS",1,TEXT);
        text(c,16,158,"COLOUR GRADE ALWAYS ENABLED",1,MUTED);
        text(c,16,180,"B / START: BACK TO MENU",1,MUTED);
        button(c,6,308,"BACK TO MENU",false);
    } else {
        const char *name=m->car_name?m->car_name:"BMW M3 GTR";
        if(strlen(name)<22)title_text(c,12,36,name,2,TEXT);else text(c,12,36,name,1,TEXT);
        binding(c,16,66,"A","ROLL WHEELS");binding(c,16,86,"PAD","STEER WHEELS");
        binding(c,16,106,"Y","CAMERA ORBIT");binding(c,16,126,"X","RESET VIEW");
        text(c,16,164,"PAINT AND SUSPENSION UNFINISHED",1,MUTED);
        button(c,6,308,"BACK TO MENU",false);
    }
    return true;
}
MwUiAction mw_ui_touch(const MwUiModel *m,unsigned x,unsigned y)
{
    if (!valid(m) || x>=320 || y>=240) return MW_UI_NONE;
    if(m->mode==MW_UI_DRIVE&&m->destination_can_enter&&m->road_status==MW_UI_ROAD_LOADED&&
       x>=6&&x<314&&y>=171&&y<191)return MW_UI_ENTER_DESTINATION;
    if (m->mode==MW_UI_MENU && x>=12 && x<308 && y>=54 && y<171) {
        static const MwUiAction actions[]={MW_UI_SELECT_DRIVE,MW_UI_SELECT_GARAGE,
            MW_UI_SELECT_CONTROLS,MW_UI_SELECT_DISPLAY,MW_UI_QUIT};
        unsigned row=(y-54)/24;
        if ((y-54)%24<21) return actions[row];
    }
    if (y<208 || y>=236) return MW_UI_NONE;
    if (m->mode!=MW_UI_DRIVE) return x>=6 && x<314 && m->mode!=MW_UI_MENU?MW_UI_OPEN_MENU:MW_UI_NONE;
    if (x>=6 && x<102) return MW_UI_OPEN_MENU;
    if (x>=108 && x<208) return MW_UI_TOGGLE_HELP;
    if (x>=214 && x<314) return MW_UI_TOGGLE_DIAGNOSTICS;
    return MW_UI_NONE;
}
