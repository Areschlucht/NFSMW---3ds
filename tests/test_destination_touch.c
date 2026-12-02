#include "mw_ui.h"
#include <assert.h>
int main(void){
 MwUiModel m={.mode=MW_UI_DRIVE,.panel=MW_UI_NAVIGATION,
  .road_status=MW_UI_ROAD_LOADED,.destination_can_enter=true};
 assert(mw_ui_touch(&m,6,171)==MW_UI_ENTER_DESTINATION);
 assert(mw_ui_touch(&m,313,190)==MW_UI_ENTER_DESTINATION);
 assert(mw_ui_touch(&m,5,179)==MW_UI_NONE);
 assert(mw_ui_touch(&m,314,179)==MW_UI_NONE);
 assert(mw_ui_touch(&m,100,170)==MW_UI_NONE);
 assert(mw_ui_touch(&m,100,191)==MW_UI_NONE);
 m.destination_can_enter=false;assert(mw_ui_touch(&m,100,179)==MW_UI_NONE);
 m.destination_can_enter=true;m.road_status=MW_UI_MAP_PAUSED;
 assert(mw_ui_touch(&m,100,179)==MW_UI_NONE);
 m.road_status=MW_UI_ROAD_LOADED;m.mode=MW_UI_GARAGE;
 assert(mw_ui_touch(&m,100,179)==MW_UI_NONE);
 m.mode=MW_UI_DRIVE;assert(mw_ui_touch(&m,10,220)==MW_UI_OPEN_MENU);
 assert(mw_ui_touch(&m,150,220)==MW_UI_TOGGLE_HELP);
 assert(mw_ui_touch(&m,250,220)==MW_UI_TOGGLE_DIAGNOSTICS);
 return 0;
}
