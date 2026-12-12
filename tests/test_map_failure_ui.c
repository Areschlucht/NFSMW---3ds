#include "mw_ui.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
int main(void){
 unsigned char *a=malloc(MW_UI_BYTES+32),*b=malloc(MW_UI_BYTES);assert(a&&b);memset(a,0xa5,MW_UI_BYTES+32);
 MwUiModel m={.mode=MW_UI_DRIVE,.road_status=MW_UI_MAP_PAUSED};
 assert(mw_ui_render(b,MW_UI_BYTES,&m,NULL));
 m.map_failure_reason="Map load (2): Missing texture 12345678";
 assert(mw_ui_render(a+16,MW_UI_BYTES,&m,NULL));assert(memcmp(a+16,b,MW_UI_BYTES));
 char long_reason[4096];memset(long_reason,'W',sizeof(long_reason)-1);long_reason[4095]=0;
 m.map_failure_reason=long_reason;assert(mw_ui_render(a+16,MW_UI_BYTES,&m,NULL));memcpy(b,a+16,MW_UI_BYTES);
 long_reason[168]=0;assert(mw_ui_render(a+16,MW_UI_BYTES,&m,NULL));assert(!memcmp(a+16,b,MW_UI_BYTES));
 for(unsigned i=0;i<16;i++)assert(a[i]==0xa5&&a[MW_UI_BYTES+16+i]==0xa5);
 m.road_status=MW_UI_ROAD_LOADED;assert(mw_ui_render(b,MW_UI_BYTES,&m,NULL));m.map_failure_reason=NULL;
 assert(mw_ui_render(a+16,MW_UI_BYTES,&m,NULL));assert(!memcmp(a+16,b,MW_UI_BYTES));
 free(a);free(b);puts("Map failure reason visible, bounded, and absent during ordinary driving.");
}
