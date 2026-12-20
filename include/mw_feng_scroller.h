#ifndef MW_FENG_SCROLLER_H
#define MW_FENG_SCROLLER_H
#include "mw_original_camera_cubic.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { MW_FENG_SCROLLER_MAX_SLOTS=64, MW_FENG_SCROLLER_BOOKENDS=4 };
typedef struct { float relative_x,width,height;bool grey; } MwFengScrollerSlot;
typedef struct {
    MwOriginalCameraCubic offset;
    float center_x,center_y,width,spacing,fade,fade_max;
    uint32_t idle_color,fade_color,choice_count,selected;
    bool changed,fading_in,fading_out,allow_color,delay;
    MwFengScrollerSlot slots[MW_FENG_SCROLLER_MAX_SLOTS];
} MwFengScroller;
typedef struct {
    float center_x,center_y,width,height,top_left_y,scale;
    uint32_t color_argb;
    bool visible,color_valid;
} MwFengScrollerPose;
/* Widths/heights include two original leading and two trailing bookend slots.
 * Choice index0 maps to original option_3 (slot2); six-choice main menu uses
 * option_1..option_10. Center comes from live OPTION_MASTER state after
 * original initialization. Original controller constants: width350,spacing-5,
 * cubic duration0.2,fade9updates; no replacement layout/tuning is authored. */
bool mw_feng_scroller_init(MwFengScroller *,float center_x,float center_y,
    const float *widths,const float *heights,uint32_t choices,uint32_t selected);
/* Original nonwrapping Scroll skips grey entries but stops at real list ends.
 * Returns true only after a changed selection; boundary/invalid leaves state.
 * Caller handles original focus/unfocus messages for old/new slot objects. */
bool mw_feng_scroller_move(MwFengScroller *,int direction);
bool mw_feng_scroller_select(MwFengScroller *,uint32_t choice);
bool mw_feng_scroller_set_grey(MwFengScroller *,uint32_t choice,bool grey);
bool mw_feng_scroller_fade(MwFengScroller *,bool fade_in);
/* PositionOption/Scale/UpdateFade numeric result for a single source slot. */
bool mw_feng_scroller_pose(const MwFengScroller *,uint32_t slot,MwFengScrollerPose *);
/* Original Update ordering: positions first, then fade counter, then cubic.
 * With delay=true, output poses and state remain unchanged. Caller applies
 * poses to actual source slots using the original object setter semantics. */
bool mw_feng_scroller_frame(MwFengScroller *,float seconds,MwFengScrollerPose *,size_t pose_capacity);
#endif
