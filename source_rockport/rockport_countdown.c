#include "rockport_countdown.h"
#include "mw_color_grade.h"
#include <math.h>
#include <string.h>

static C3D_Tex start_cues;
static bool cues_ready;
void rockport_countdown_close(void)
{
    if (cues_ready) C3D_TexDelete(&start_cues);
    cues_ready = false;
}

bool rockport_countdown_init(const MwUiAssets *ui_assets, unsigned char ui_pixels[MW_UI_BYTES])
{
    if (cues_ready) return true;
    if(!C3D_TexInit(&start_cues,128,256,GPU_RGBA8))return false;
    cues_ready=true;
    unsigned char *dst=start_cues.data;
    static const unsigned m[8]={0,1,4,5,16,17,20,21};
    memset(dst,0,start_cues.size);
    for(unsigned n=0;n<4;n++){
        mw_ui_start_cue(ui_assets,n,ui_pixels);
        int l=320,r=-1,t=240,b=-1;
        for(int x=0;x<320;x++)for(int y=0;y<240;y++){
            if(!ui_pixels[2*(x*240+239-y)])continue;
            if(x<l)l=x;
            if(x>r)r=x;
            if(y<t)t=y;
            if(y>b)b=y;
        }
        if(r<l||r-l>=126||b-t>=62){
            rockport_countdown_close();
            return false;
        }
        for(int x=l;x<=r;x++)for(int y=t;y<=b;y++){
            unsigned u=x-l+(127-r+l)/2,v=n*64+y-t+(63-b+t)/2;
            unsigned i=(((v/8)*16+u/8)*64+m[u&7]+2*m[v&7])*4;
            dst[i]=(ui_pixels[2*(x*240+239-y)]&31)*255/31;
            dst[i+1]=80;dst[i+2]=185;dst[i+3]=255;
        }
    }
    C3D_TexFlush(&start_cues);
    C3D_TexSetFilter(&start_cues,GPU_LINEAR,GPU_LINEAR);
    return true;
}
void rockport_countdown_draw(C3D_RenderTarget *display, const MwPlayableRace *race, uint64_t race_clock_us)
{
    int n = race->countdown.value;
    if(!cues_ready||!race->source_countdown||n<0||n>3)return;
    unsigned age=(uint32_t)(race_clock_us/250)-race->countdown.second_tick;
    if(n==0?(race->phase!=MW_PLAYABLE_RUNNING||age>=3200):race->phase!=MW_PLAYABLE_COUNTDOWN)return;
    float scale=1.f+.35f*fmaxf(0,1-age/850.f);
    Tex3DS_SubTexture sub={.width=128,.height=64,.left=0,.right=1,.top=1-n*.25f,.bottom=1-(n+1)*.25f};
    C2D_Image image={.tex=&start_cues,.subtex=&sub};
    C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);mw_color_grade_apply(false);
    C2D_Prepare();C2D_SceneBegin(display);
    C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
    C2D_ImageTint shadow;
    C2D_PlainImageTint(&shadow,C2D_Color32(0,0,0,210),1.f);
    C2D_DrawImageAt(image,203-64*scale,68-32*scale,0,&shadow,scale,scale);
    C2D_DrawImageAt(image,200-64*scale,65-32*scale,0,NULL,scale,scale);C2D_Flush();
}
