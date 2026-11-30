#ifndef MW_ORIGINAL_ROAD_NAV_H
#define MW_ORIGINAL_ROAD_NAV_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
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
typedef struct {
    const unsigned char *nodes,*segments,*profiles,*roads;
    uint32_t node_count,segment_count,profile_count,road_count,segment_stride;
    const unsigned char *invalid_profile;
} MwOriginalRoadNetwork;
/* NRN1 borrows unchanged raw source arrays, including RNrd absent from MWT1.
 * Caller retains file storage; no synthetic lanes/lengths/road flags added. */
bool mw_original_road_network_open(MwOriginalRoadNetwork *,const void *,size_t);
typedef struct {
    uint32_t nav_type,path_type,lane_type;
    uint16_t segment;
    uint8_t node_index;
    bool valid,race_filter,traffic_filter,cop_filter;
    float lane_offset,vehicle_half_width,shortcut_skill;
    const uint16_t *path_segments;
    uint32_t path_count;
} MwOriginalRoadRoute;
typedef struct {
    bool random_direction_enabled,race_parameters_present;
    uint32_t random_seed;
    /* Actual GRaceParameters::GetShortcut + source attrib getters. A missing
       attribute's original default-area value must also be supplied. */
    bool (*shortcut_attributes)(void *,unsigned,float *minimum,float *maximum);
    void *context;
} MwOriginalRoadRouteWorld;
typedef struct {uint16_t segment;uint8_t node_index;bool continuous;float lane_offset;} MwOriginalRoadChoice;
typedef struct {
    MwOriginalRoadGeometry geometry;MwOriginalRoadRoute route;
    bool dead_end;
    uint8_t lane_index,from_lane_index,to_lane_index;
} MwOriginalRoadNav;
typedef struct {
    float left[2],right[2],forward[2],length,curvature,left_offset,right_offset;
    uint32_t flags,padding;
    float centre[3];
    uint16_t segment_parameter,segment_node;
} MwOriginalRoadCookie;
typedef struct {
    uint32_t count,navigation_index;
    int32_t cursor;
    MwOriginalRoadCookie current,records[MW_ROAD_NAV_COOKIES];
    bool present;
} MwOriginalRoadCookies;
/* Source constructor/Reset with no AIVehicle owner: None path, width1, no
 * allocated trail. Uninitialized unused source bytes are explicitly zeroed. */
bool mw_original_road_construct(MwOriginalRoadNav *,MwOriginalRoadCookies *);
/* InitFromOtherNav803012FC copies only source-selected fields, rebuilds using
 * destination filters/lane/width and resets destination trail. Not memcpy. */
bool mw_original_road_init_from(const MwOriginalRoadNetwork *,MwOriginalRoadNav *,
    MwOriginalRoadCookies *,const MwOriginalRoadNav *,bool reverse);
/* ChangeLanes803030A0: source planned-target history and distinct immediate
 * junction end-only update are retained. distance is the source lane distance. */
bool mw_original_road_change_lanes(const MwOriginalRoadNetwork *,MwOriginalRoadNav *,
    float offset,float distance);
/* Full GetNextOffset802FB258 route/20-segment scoring and source lane snap.
 * Source world RNG is owned/updated transactionally, never replaced by rand(). */
bool mw_original_road_next_offset(const MwOriginalRoadNetwork *,MwOriginalRoadRoute *,
    MwOriginalRoadRouteWorld *,const float direction[3],MwOriginalRoadChoice *);
/* PrivateIncNavPosition802FDDD0 for actual Direction/Path owners. Traffic's
 * distinct GetNextTraffic implementation is not silently replaced. */
bool mw_original_road_private_advance(const MwOriginalRoadNetwork *,MwOriginalRoadNav *,
    MwOriginalRoadRouteWorld *,float distance,const float direction[3]);
/* UpdateCookieTrail802FD870; uninitialized original Padding bytes are zeroed
 * explicitly and have no semantic consumer. Remaining fields/ring exact. */
bool mw_original_road_cookie_update(const MwOriginalRoadNav *,MwOriginalRoadCookies *,float spacing);
/* Entire IncNavPosition802FDC90 for Direction/Path owners. spacing_source is
 * the original second float argument, not a render or simulation time step. */
bool mw_original_road_advance(const MwOriginalRoadNetwork *,MwOriginalRoadNav *,
    MwOriginalRoadCookies *,MwOriginalRoadRouteWorld *,float distance,
    const float direction[3],float spacing_source);
/* Entire numeric SetBoundPos80302910. Source lane bits, profile order,
 * drivable zones, vehicle margin, edge bounds and separate scale/add arithmetic
 * are retained. Caller supplies original referenced nodes/profiles, including
 * the actual invalid-profile record for negative source profile indices. */
bool mw_original_road_set_bound(MwOriginalRoadGeometry *,const MwOriginalRoadBoundContext *,
    float requested_offset,bool start);
/* Entire SetControlPos80302330. Original compressed handles are rescaled by
 * actual lane/original-node chord lengths with the source .01 minimum. */
bool mw_original_road_set_control(MwOriginalRoadGeometry *,const MwOriginalRoadBoundContext *,bool start);
/* Entire SnapToSelectableLane802FB9AC with original nearest-side preference,
 * class-specific opposite-side admission and drivable-component edge margin. */
bool mw_original_road_snap_lane(const MwOriginalRoadBoundContext *,float requested_offset,float *);
/* Actual WRoadNav::RebuildSplines802FD644 and EvaluateSplines802FD6CC.
 * Source bounds/controls must already have been produced by SetBoundPos and
 * SetControlPos; no fitted lane width or guessed lateral offset is inserted. */
bool mw_original_road_rebuild(MwOriginalRoadGeometry *,uint16_t source_segment_flags);
bool mw_original_road_evaluate(MwOriginalRoadGeometry *,uint16_t source_segment_flags);
/* Complete original UpdateLaneChange803040F8. distance is the source travelled
 * distance for this navigation increment, not a render delta or native gain. */
bool mw_original_road_lane_change(MwOriginalRoadGeometry *,float distance,bool *changed);
#endif
