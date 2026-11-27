#ifndef MW_ORIGINAL_ROAD_NAV_H
#define MW_ORIGINAL_ROAD_NAV_H
#include <stdbool.h>
#include <stdint.h>
enum {MW_ROAD_NAV_CENTRE=0,MW_ROAD_NAV_LEFT=1,MW_ROAD_NAV_RIGHT=2,
    MW_ROAD_NAV_COOKIES=32,MW_ROAD_NAV_PATH_SEGMENTS=510};
typedef struct {float start[3],end[3],start_control[3],end_control[3];} MwOriginalRoadBounds;
typedef struct {
    float parameter,curvature,position[3][3],forward[3];
    MwOriginalRoadBounds bounds[3];
    float splines[3][4][3];
    float lane_offset,from_lane_offset,to_lane_offset,change_distance,change_increment;
    bool cookie_trail;
} MwOriginalRoadGeometry;
typedef struct {
    const unsigned char *segment; /* exact original22-byte record */
    float node_position[2][3];
    const unsigned char *profile[2]; /* actual64-byte GetSegmentProfile outputs */
    uint32_t nav_type,lane_type;
    unsigned node_index;
    float vehicle_half_width;
} MwOriginalRoadBoundContext;
/* Entire numeric SetBoundPos80302910. Source lane bits, profile order,
 * drivable zones, vehicle margin, edge bounds and separate scale/add arithmetic
 * are retained. Caller supplies original referenced nodes/profiles, including
 * the actual invalid-profile record for negative source profile indices. */
bool mw_original_road_set_bound(MwOriginalRoadGeometry *,const MwOriginalRoadBoundContext *,
    float requested_offset,bool start);
/* Entire SetControlPos80302330. Original compressed handles are rescaled by
 * actual lane/original-node chord lengths with the source .01 minimum. */
bool mw_original_road_set_control(MwOriginalRoadGeometry *,const MwOriginalRoadBoundContext *,bool start);
/* Actual WRoadNav::RebuildSplines802FD644 and EvaluateSplines802FD6CC.
 * Source bounds/controls must already have been produced by SetBoundPos and
 * SetControlPos; no fitted lane width or guessed lateral offset is inserted. */
bool mw_original_road_rebuild(MwOriginalRoadGeometry *,uint16_t source_segment_flags);
bool mw_original_road_evaluate(MwOriginalRoadGeometry *,uint16_t source_segment_flags);
/* Complete original UpdateLaneChange803040F8. distance is the source travelled
 * distance for this navigation increment, not a render delta or native gain. */
bool mw_original_road_lane_change(MwOriginalRoadGeometry *,float distance,bool *changed);
#endif
