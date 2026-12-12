#ifndef MW_FENG_PACKAGE_H
#define MW_FENG_PACKAGE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Borrowed immutable decoded original FNG bytes. No allocation, I/O, renderer,
 * script execution, callbacks or pointer fixups. Failed calls preserve output.
 * Keep source bytes alive and immutable for the lifetime of all views. */
typedef struct { const unsigned char *data; size_t bytes; } MwFengSpan;
typedef struct {
    MwFengSpan source, types, names, requests, objects;
    const char *name,*filename;
    uint32_t flags,resource_count,object_count,root_count,button_count;
    uint32_t opaque_root_chunks;
} MwFengPackage;
typedef struct {
    uint32_t id,type,flags,handle,user_param;
    const char *filename;
} MwFengResource;
typedef struct {
    MwFengSpan chunk,tags,static_data;
    uint32_t type,guid,parent_guid,name_hash,flags,resource_index,script_count;
    bool has_parent;
} MwFengObject;
typedef struct {
    MwFengSpan tags;
    uint32_t id,flags,track_count,chain_to_id;
    int32_t length_time_units;
    size_t object_data_bytes;
    bool has_chain;
} MwFengScriptView;
typedef struct {
    MwFengSpan keys;
    uint32_t offset_bytes,key_count;
    int32_t length_time_units;
    uint8_t parameter_type,parameter_size,interpolation,action;
} MwFengTrackView;
enum { MW_FENG_TIME_UNITS_PER_SECOND=1200 };
bool mw_feng_package_open(MwFengPackage *,const void *,size_t);
bool mw_feng_resource(const MwFengPackage *,uint32_t index,MwFengResource *);
bool mw_feng_object(const MwFengPackage *,uint32_t index,MwFengObject *);
bool mw_feng_object_script(const MwFengObject *,uint32_t index,MwFengScriptView *);
bool mw_feng_script_track(const MwFengScriptView *,uint32_t index,MwFengTrackView *);
bool mw_feng_track_key(const MwFengTrackView *,uint32_t index,int32_t *time_units,uint32_t words[4]);
/* Raw ObjD tags remain available for type-specific text/image consumers.
 * Tags are the two literal ASCII bytes, e.g. "St", "If", "SH". */
bool mw_feng_object_tag(const MwFengObject *,const char tag[2],MwFengSpan *);
#endif
