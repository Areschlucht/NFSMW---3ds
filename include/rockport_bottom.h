#ifndef ROCKPORT_BOTTOM_H
#define ROCKPORT_BOTTOM_H
#include "mw_ui.h"

/* Reuse the LCD buffer for countdown texture conversion before the first frame. */
unsigned char *rockport_bottom_scratch(void);
void rockport_bottom_render(const MwUiModel *ui, const unsigned char *map);
void rockport_bottom_present(bool hide);
#endif
