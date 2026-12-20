#ifndef ROCKPORT_COUNTDOWN_H
#define ROCKPORT_COUNTDOWN_H
#include <citro2d.h>
#include "mw_ui.h"
#include "mw_playable_race.h"

bool rockport_countdown_init(const MwUiAssets *, unsigned char scratch[MW_UI_BYTES]);
void rockport_countdown_draw(C3D_RenderTarget *, const MwPlayableRace *, uint64_t clock_us);
void rockport_countdown_close(void);
#endif
