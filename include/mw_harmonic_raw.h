#ifndef MW_HARMONIC_RAW_H
#define MW_HARMONIC_RAW_H
#include "mw_original_car_harmonic.h"
enum {MW_HARMONIC_RAW_MAX_PARTS=128,MW_HARMONIC_RAW_MAX_CORNERS=65535};
/* Borrowed immutable NHR1/NHR2 packet, admitted against actual NFM/NWA bytes.
 * SHA fields retain provenance; source geometry is not needed at runtime. */
typedef struct {
    const unsigned char *data;size_t bytes;
    uint32_t version,corner_count,part_count,part_offset,corner_offset,scene_crc;
    const unsigned char *geometry_sha256,*nfm_sha256,*rig_sha256;
    double center_viewer[3],half_extent;
} MwHarmonicRaw;
typedef struct {
    const char *name;uint32_t source_offset,source_bytes,wheel_group,adapter_flags;
    float source_header[16];double current_adapter[16];
} MwHarmonicRawPart;
typedef struct {
    MwCarHarmonicVertex vertex;
    uint16_t part,position_index,normal_index,colour0_index,colour1_index,uv_index,descriptor;
    uint32_t material_key,original_material_key;
    /* NHR2: original eStripEntry.Flags before object/global masks. NHR1:
       flags_known=false; never infer material enable from descriptor format. */
    uint16_t source_strip_flags;bool flags_known;
} MwHarmonicRawCorner;
/* Loading phase only: hashes actual file bytes and validates the whole packet.
 * Body/rig buffers need not survive admission; NHR backing bytes must survive.
 * No allocation or file I/O. Output is unchanged on failure. */
bool mw_harmonic_raw_open(MwHarmonicRaw *,const void *nhr,size_t nhr_bytes,
    const void *nfm,size_t nfm_bytes,const void *rig,size_t rig_bytes);
bool mw_harmonic_raw_part(const MwHarmonicRaw *,uint32_t,MwHarmonicRawPart *);
bool mw_harmonic_raw_corner(const MwHarmonicRaw *,uint32_t,MwHarmonicRawCorner *);
#endif
