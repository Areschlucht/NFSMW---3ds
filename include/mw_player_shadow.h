#ifndef MW_PLAYER_SHADOW_H
#define MW_PLAYER_SHADOW_H
#include "mw_ambient_shadow_render.h"
#include "mw_driving_app.h"
#include "mw_header_bounds.h"
typedef struct {
    MwAmbientShadowRender renderer;
    MwOriginalSun sun;MwOriginalSunProfile midday;
    MwHeaderBounds bounds;MwOriginalAmbientShadowState state;
    MwOriginalAmbientShadowGeometry geometry;
    MwOriginalAmbientShadowGeometry frontend_geometry;
    unsigned char *sun_bytes,*bounds_bytes;
    char root[192],model_id[16];
    const MwDrivingApp *last_app;uint64_t last_ticks;
    bool ready,model_ready,owner_seen,ground_admitted;
} MwPlayerShadow;
/* Initialize zero, load once. ROOT/sun.nsu and ROOT/shadow/carshadow.t3x.
 * Source MIDDAY only; automatic source sun/weather transitions remain separate. */
bool mw_player_shadow_open(MwPlayerShadow *,const char *asset_root);
/* Loading phase after the active renderer model changes. Supports exactly the
 * five current starter scenes and ROOT/shadow-bounds/MODEL.nhb. CRC/parse failure
 * or unsupported model disables drawing; never retain another model's bounds.
 * A packet is published only after complete validation against actual NFM CRC. */
bool mw_player_shadow_model(MwPlayerShadow *,const char *model_id,uint32_t scene_crc);
/* Call after actual source respawn/reset. Retains loaded art/metadata and
 * resets the persistent source WWorldPos offset to its actual .025 initial. */
void mw_player_shadow_reset(MwPlayerShadow *);
/* Normal visible player render argument0, source DrawCarShadow default1,
 * gameflow6. Caller supplies actual admitted app/view matching model().
 * Borrows only that actor's committed terrain for this synchronous draw.
 * First actual center ground hit is mandatory. No per-frame allocation/I/O.
 * CPU owner state/geometry publish only after successful complete GPU draw. */
bool mw_player_shadow_draw(MwPlayerShadow *,MwDrivingApp *,const MwDrivingAppView *,const MwAmbientShadowRenderConfig *);
/* Original gameflow3 branch: floor at sourceZ0, no physics/collider query.
 * Supply the actual unnormalized frontend car placement, before the NFM
 * center/extent adapter. Shares the single renderer: one path per frame. */
bool mw_player_shadow_draw_frontend(MwPlayerShadow *,const float render_source[16],const MwAmbientShadowRenderConfig *);
/* Caller fences GPU first; releases source files/cached texture/linear buffer. */
void mw_player_shadow_close(MwPlayerShadow *);
#endif
