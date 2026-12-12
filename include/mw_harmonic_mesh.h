#ifndef MW_HARMONIC_MESH_H
#define MW_HARMONIC_MESH_H
#include "mw_harmonic_raw.h"
#include "mw_car_harmonic_materials.h"
#include "mw_car_harmonic_context.h"
typedef enum {
    MW_HARMONIC_MESH_OK=0,MW_HARMONIC_MESH_INVALID,MW_HARMONIC_MESH_CAPACITY,
    MW_HARMONIC_MESH_UNRESOLVED_MATERIAL,MW_HARMONIC_MESH_MISSING_MATERIAL,MW_HARMONIC_MESH_ALIAS_CONFLICT
} MwHarmonicMeshResult;
typedef struct {uint16_t part;uint32_t key;MwCarHarmonicMaterialRow material;} MwHarmonicMeshBinding;
typedef struct {uint32_t corner;uint16_t binding;} MwHarmonicMeshSample;
typedef struct {uint32_t bindings,samples,corners;} MwHarmonicMeshRequirements;
typedef struct {
    MwHarmonicMeshBinding *bindings;size_t binding_capacity;
    MwHarmonicMeshSample *samples;size_t sample_capacity;
    uint16_t *corner_to_sample;size_t corner_capacity;
} MwHarmonicMeshStorage;
typedef struct {
    MwHarmonicRaw raw;MwHarmonicMeshStorage storage;
    uint32_t binding_count,sample_count;bool ready;
} MwHarmonicMesh;
/* Loading scratch only, may be released after build. Requires exactly this
 * many uint32 words or more. No frame path references this hash workspace. */
size_t mw_harmonic_mesh_work_words(const MwHarmonicRaw *);
MwHarmonicMeshResult mw_harmonic_mesh_requirements(const MwHarmonicRaw *,const MwCarHarmonicMaterials *,
    uint32_t *work,size_t work_words,MwHarmonicMeshRequirements *);
/* Material and corner/sample arrays are caller owned and must survive the
 * plan. Bank backing bytes survive because material names are borrowed.
 * Output view is published after successful build. Storage is loading scratch
 * until success; callers must not reuse live GPU storage for candidate builds. */
MwHarmonicMeshResult mw_harmonic_mesh_build(MwHarmonicMesh *,const MwHarmonicRaw *,const MwCarHarmonicMaterials *,
    uint32_t *work,size_t work_words,const MwHarmonicMeshStorage *);
/* Render preparation only: actual model-local source transform for EVERY raw
 * part, actual world light context/camera, and explicit source parameters.
 * No allocation/I/O. Prepared and sample-color arrays are caller-owned frame
 * candidates; discard them if false. Both channels are per verified original
 * cache alias; expand via corner_to_sample, never global NFM dedup indices.
 * This does not select source material-enable flags or environment textures. */
bool mw_harmonic_mesh_shade(const MwHarmonicMesh *,const MwCarHarmonicContext *,
    const float (*part_models_source)[16],size_t model_count,const float camera_source[3],bool frontend,
    const MwCarHarmonicParameters *,MwCarHarmonicPrepared *prepared,size_t prepared_capacity,
    MwCarHarmonicChannels *sample_colours,size_t colour_capacity);
#endif
