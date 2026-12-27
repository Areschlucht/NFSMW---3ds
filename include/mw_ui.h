#ifndef MW_UI_H
#define MW_UI_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "mw_menu_icons.h"

/* Portable bottom-screen renderer: no allocation, SDK calls or GPU state changes.
   The caller owns a rotated 320x240 RGB565 little-endian framebuffer. */
enum { MW_UI_WIDTH=320, MW_UI_HEIGHT=240, MW_UI_BYTES=320*240*2,
       MW_UI_MAP_WIDTH=152, MW_UI_MAP_HEIGHT=128 };
typedef enum { MW_UI_MENU, MW_UI_DRIVE, MW_UI_GARAGE, MW_UI_CONTROLS,
               MW_UI_DISPLAY, MW_UI_TITLE, MW_UI_FRONTEND, MW_UI_MOVIE } MwUiMode;
typedef enum { MW_UI_NAVIGATION, MW_UI_HELP, MW_UI_DIAGNOSTICS } MwUiPanel;
typedef enum { MW_UI_NONE, MW_UI_OPEN_MENU, MW_UI_SELECT_DRIVE,
    MW_UI_SELECT_GARAGE, MW_UI_SELECT_CONTROLS, MW_UI_QUIT,
    MW_UI_TOGGLE_HELP, MW_UI_TOGGLE_DIAGNOSTICS, MW_UI_SELECT_DISPLAY,
    MW_UI_TOGGLE_PISS_FILTER, MW_UI_ENTER_DESTINATION } MwUiAction;
typedef enum { MW_UI_ROAD_LOADED, MW_UI_EDGE_AHEAD, MW_UI_EDGE_BEHIND,
               MW_UI_EDGE_REACHED, MW_UI_MAP_PAUSED, MW_UI_MAP_LOADING } MwUiRoadStatus;
typedef struct MwUiAssets MwUiAssets;
/* NUI2 converted-art pack; malformed input returns NULL. Source may be freed
   after decode. Assets own one bounded allocation; NULL uses built-in fallback. */
MwUiAssets *mw_ui_assets_decode(const void *data,size_t bytes);
void mw_ui_start_cue(const MwUiAssets *assets,unsigned value,unsigned char *canvas);
bool mw_ui_gauge_valid(const unsigned char *data,size_t size);
void mw_ui_assets_free(MwUiAssets *assets);
typedef struct {
    MwUiMode mode;
    MwUiPanel panel;
    MwUiRoadStatus road_status;
    unsigned selected, fps, triangles, draw_calls;
    const unsigned char *gauge;
    float rpm,max_rpm,redline;
    unsigned gear_slot;
    float speed_mps, slip_degrees, gpu_ms, draw_ms, logic_ms, stream_peak_ms;
    bool classic_controls, imperial, handbrake, piss_filter, streamed_map,exploration;
    const MwUiAssets *assets;
    const char *frontend_title,*alias_name,*frontend_hint;
    const char *frontend_rows[6];
    unsigned frontend_count;
    bool frontend_title_body; /* Localized route names need the full body atlas. */
    bool rival_dossier,rival_can_back,rival_last_page;
    unsigned rival_rank,rival_page;
    const char *rival_name,*rival_car,*rival_strength;
    const char *interaction_prompt,*audio_status;
    const unsigned char *heat_icon;
    float heat;
    const unsigned char *map_mask; /* Borrowed 128x128 alpha */
    const char *map_failure_reason; /* Borrowed diagnostic; only on failed load. */
    const MwMenuLayout *icon_menu;
    const MwMenuIcons *menu_icons;
    const char *car_name;
    bool movie_muted;
    bool destination_can_enter;
    bool race_running;
    unsigned race_position,race_field;
    uint64_t race_elapsed_us;
} MwUiModel;
/* 128-square tiled RGBA8 texture, visible area 88 by 88. */
typedef struct {
    unsigned heat,units,elapsed,remaining,bounty;
    float arrest,escape;
    bool cooldown,roadblock,scripted,escaped,scored;
} MwPoliceHud;
bool mw_ui_top_police(unsigned char *,size_t,const MwUiAssets *,const MwPoliceHud *);
bool mw_ui_top_gauge(unsigned char *texture,size_t bytes,const MwUiModel *model);

/* Optional map is tightly packed RGB8 at exactly MAP_WIDTH x MAP_HEIGHT.
   Reject invalid framebuffer/model without writing. Null map is supported. */
bool mw_ui_render(unsigned char *framebuffer,size_t bytes,const MwUiModel *model,
                  const unsigned char *map_rgb);
/* Call once on KEY_TOUCH down, using calibrated hidTouchRead coordinates.
   This reports an intent; simulation/pause/menu policy stays with the caller. */
MwUiAction mw_ui_touch(const MwUiModel *model,unsigned x,unsigned y);
#endif
