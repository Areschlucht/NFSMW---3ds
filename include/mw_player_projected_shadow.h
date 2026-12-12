#ifndef MW_PLAYER_PROJECTED_SHADOW_H
#define MW_PLAYER_PROJECTED_SHADOW_H
#include "mw_player_shadow.h"
#include "mw_projected_shadow_render.h"
typedef struct {
    MwProjectedShadowRender renderer;
    MwOriginalProjectedShadowProfile profile;
    MwOriginalProjectedShadowGeometry geometry[2];
    unsigned current;
    uint64_t last_ticks;
    bool ready,visible;
} MwPlayerProjectedShadow;
/* Actual current renderer's selected car and part LOD, and CarTypeInfo usage
 * (+0x94), which is distinct from the CarRenderUsage constructor argument.
 * This bridge does not invent the original dynamic RideInfo/LOD selector. */
typedef struct {int32_t lod,part_lod;uint32_t usage;} MwPlayerProjectedShadowContext;
bool mw_player_projected_shadow_open(MwPlayerProjectedShadow *,const char *root);
/* Must immediately follow a successful ambient call for this app/tick/model.
 * Shares its source WWorldPos state, borrowing the same committed terrain.
 * No allocation/I/O; publishes source state/geometry only after valid draw. */
bool mw_player_projected_shadow_draw(MwPlayerProjectedShadow *,MwPlayerShadow *,MwDrivingApp *,
    const MwDrivingAppView *,const MwPlayerProjectedShadowContext *,const MwAmbientShadowRenderConfig *);
/* Caller fences GPU first. */
void mw_player_projected_shadow_close(MwPlayerProjectedShadow *);
#endif
