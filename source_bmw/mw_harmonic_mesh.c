#include "mw_harmonic_mesh.h"
#include <string.h>
static uint32_t mix(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
size_t mw_harmonic_mesh_work_words(const MwHarmonicRaw *raw)
{
    if(!raw||!raw->data||!raw->corner_count||raw->corner_count>MW_HARMONIC_RAW_MAX_CORNERS)return 0;
    size_t n=1;while(n<(size_t)raw->corner_count*2)n*=2;return n;
}
static uint32_t hash(const MwHarmonicRawCorner *v,bool sample)
{return sample?mix(v->original_material_key^mix(v->part)^mix(v->colour0_index)):mix(v->material_key^mix(v->part));}
static bool same(const MwHarmonicRawCorner *a,const MwHarmonicRawCorner *b,bool sample)
{return a->part==b->part&&(sample?(a->original_material_key==b->original_material_key&&a->colour0_index==b->colour0_index):a->material_key==b->material_key);}
static bool alias(const MwHarmonicRawCorner *a,const MwHarmonicRawCorner *b)
{
    return a->material_key==b->material_key&&a->position_index==b->position_index&&a->normal_index==b->normal_index&&
        a->colour1_index==b->colour1_index&&!memcmp(a->vertex.position,b->vertex.position,sizeof(a->vertex.position))&&
        !memcmp(a->vertex.normal,b->vertex.normal,sizeof(a->vertex.normal));
}
static MwHarmonicMeshResult count(const MwHarmonicRaw *r,const MwCarHarmonicMaterials *bank,uint32_t *work,size_t words,bool sample,uint32_t *out)
{
    memset(work,0,words*sizeof(*work));uint32_t found=0;
    for(uint32_t i=0;i<r->corner_count;i++){
        MwHarmonicRawCorner v;if(!mw_harmonic_raw_corner(r,i,&v))return MW_HARMONIC_MESH_INVALID;
        if(!v.material_key)return MW_HARMONIC_MESH_UNRESOLVED_MATERIAL;
        MwCarHarmonicMaterialRow material;if(!mw_car_harmonic_materials_find(bank,v.material_key,&material))return MW_HARMONIC_MESH_MISSING_MATERIAL;
        size_t slot=hash(&v,sample)&(words-1);
        while(work[slot]){
            MwHarmonicRawCorner old;if(!mw_harmonic_raw_corner(r,work[slot]-1,&old))return MW_HARMONIC_MESH_INVALID;
            if(same(&old,&v,sample)){
                if(sample&&!alias(&old,&v))return MW_HARMONIC_MESH_ALIAS_CONFLICT;
                break;
            }
            slot=(slot+1)&(words-1);
        }
        if(!work[slot]){work[slot]=i+1;found++;}
    }
    *out=found;return MW_HARMONIC_MESH_OK;
}
MwHarmonicMeshResult mw_harmonic_mesh_requirements(const MwHarmonicRaw *r,const MwCarHarmonicMaterials *bank,uint32_t *work,size_t capacity,MwHarmonicMeshRequirements *out)
{
    size_t words=mw_harmonic_mesh_work_words(r);
    if(!words||!bank||!bank->data||!work||!out)return MW_HARMONIC_MESH_INVALID;
    if(capacity<words)return MW_HARMONIC_MESH_CAPACITY;
    MwHarmonicMeshRequirements q={.corners=r->corner_count};MwHarmonicMeshResult result=count(r,bank,work,words,false,&q.bindings);
    if(result==MW_HARMONIC_MESH_OK)result=count(r,bank,work,words,true,&q.samples);
    if(result==MW_HARMONIC_MESH_OK)*out=q;
    return result;
}
MwHarmonicMeshResult mw_harmonic_mesh_build(MwHarmonicMesh *out,const MwHarmonicRaw *r,const MwCarHarmonicMaterials *bank,uint32_t *work,size_t capacity,const MwHarmonicMeshStorage *storage)
{
    if(!out||!storage||!storage->bindings||!storage->samples||!storage->corner_to_sample)return MW_HARMONIC_MESH_INVALID;
    MwHarmonicMeshRequirements q;MwHarmonicMeshResult result=mw_harmonic_mesh_requirements(r,bank,work,capacity,&q);
    if(result!=MW_HARMONIC_MESH_OK)return result;
    if(storage->binding_capacity<q.bindings||storage->sample_capacity<q.samples||storage->corner_capacity<q.corners||q.bindings>65535)return MW_HARMONIC_MESH_CAPACITY;
    size_t words=mw_harmonic_mesh_work_words(r);memset(work,0,words*sizeof(*work));uint32_t bindings=0,samples=0;
    for(uint32_t i=0;i<q.corners;i++){
        MwHarmonicRawCorner v;if(!mw_harmonic_raw_corner(r,i,&v))return MW_HARMONIC_MESH_INVALID;
        size_t slot=hash(&v,true)&(words-1);
        while(work[slot]){
            MwHarmonicRawCorner old;
            if(!mw_harmonic_raw_corner(r,storage->samples[work[slot]-1].corner,&old))return MW_HARMONIC_MESH_INVALID;
            if(same(&old,&v,true))break;
            slot=(slot+1)&(words-1);
        }
        if(!work[slot]){
            uint32_t binding=0;
            while(binding<bindings&&(storage->bindings[binding].part!=v.part||storage->bindings[binding].key!=v.material_key))binding++;
            if(binding==bindings){
                MwHarmonicMeshBinding b={.part=v.part,.key=v.material_key};
                if(!mw_car_harmonic_materials_find(bank,v.material_key,&b.material))return MW_HARMONIC_MESH_MISSING_MATERIAL;
                storage->bindings[bindings++]=b;
            }
            storage->samples[samples]=(MwHarmonicMeshSample){.corner=i,.binding=(uint16_t)binding};work[slot]=++samples;
        }
        storage->corner_to_sample[i]=(uint16_t)(work[slot]-1);
    }
    if(bindings!=q.bindings||samples!=q.samples)return MW_HARMONIC_MESH_INVALID;
    *out=(MwHarmonicMesh){.raw=*r,.storage=*storage,.binding_count=bindings,.sample_count=samples,.ready=true};return MW_HARMONIC_MESH_OK;
}
bool mw_harmonic_mesh_shade(const MwHarmonicMesh *m,const MwCarHarmonicContext *world,const float (*models)[16],size_t model_count,
    const float camera[3],bool frontend,const MwCarHarmonicParameters *parameters,MwCarHarmonicPrepared *prepared,size_t prepared_capacity,
    MwCarHarmonicChannels *colours,size_t colour_capacity)
{
    if(!m||!m->ready||!world||!models||model_count!=m->raw.part_count||!camera||!parameters||parameters->in_game==frontend||
       !prepared||prepared_capacity<m->binding_count||!colours||colour_capacity<m->sample_count)return false;
    for(uint32_t i=0;i<m->binding_count;i++){
        const MwHarmonicMeshBinding *b=m->storage.bindings+i;MwCarHarmonicContext local;
        if(b->part>=model_count||!mw_car_harmonic_local_context(&local,world,models[b->part],camera,frontend)||
           !mw_car_harmonic_prepare(prepared+i,&b->material.material,&local,parameters))return false;
    }
    for(uint32_t i=0;i<m->sample_count;i++){
        const MwHarmonicMeshSample *sample=m->storage.samples+i;MwHarmonicRawCorner corner;
        if(sample->binding>=m->binding_count||!mw_harmonic_raw_corner(&m->raw,sample->corner,&corner)||
           !mw_car_harmonic_vertex(prepared+sample->binding,&corner.vertex,colours+i))return false;
    }
    return true;
}
