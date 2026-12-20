#ifndef ROAD_MAP_H
#define ROAD_MAP_H
#include "road_contact.h"
typedef struct {
    const unsigned char *mask,*palette,*atlas,*flame,*heat_profile;
    float west,south,width;
} LiveMap;
typedef struct { float x,y,right,forward; } LiveMapView;
bool live_map_open(LiveMap *,const unsigned char *,size_t);
bool live_map_render(const LiveMap *,const RoadWorld *,const DriveState *,unsigned,LiveMapView *,unsigned char *,size_t);
enum { LIVE_PLAYER, LIVE_RIVAL, LIVE_POLICE };
void live_map_actor(const LiveMap *,const LiveMapView *,const RoadWorld *,const DriveState *,
                    float player_heading,unsigned role,unsigned char *,size_t);
unsigned live_map_point(const LiveMapView *,float,float,float *,float *);
typedef struct { unsigned char *pixels;float center_x,center_z,step; } RoadMap;
bool road_map_init(const RoadWorld *world,RoadMap *out);
void road_map_free(RoadMap *map);
enum { ROAD_MAP_WIDE=4 };
bool road_map_render_scaled(const RoadMap *,const RoadWorld *,const DriveState *,unsigned char *,unsigned,unsigned,unsigned);
bool road_map_render(const RoadMap *map,const RoadWorld *world,const DriveState *car,
                     unsigned char *rgb,unsigned width,unsigned height);
/* Redraw player above destination glyphs using the same north-up projection. */
bool road_map_player_overlay(const DriveState *,unsigned char *rgb,unsigned width,unsigned height);
/* Straight-line warning only; does not alter driving or generate ground. */
bool road_edge_ahead(const RoadWorld *world,const DriveState *car,float height);
/* Bottom console: rotated 320x240 RGB565 framebuffer, not RGB8. */
bool road_map_blit565(const unsigned char *rgb,unsigned width,unsigned height,
                      unsigned char *framebuffer,size_t bytes,unsigned left,unsigned top);
#endif
