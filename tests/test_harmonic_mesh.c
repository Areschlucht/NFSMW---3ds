#include "mw_harmonic_mesh.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(unsigned char *p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(x>>(i*8));}
static uint32_t crc32(const unsigned char *p,size_t n)
{uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=c>>1^(0xedb88320u&(0u-(c&1u)));}return ~c;}
static unsigned char *read_file(const char *path,size_t *bytes)
{FILE *f=fopen(path,"rb");assert(f&&!fseek(f,0,SEEK_END));long n=ftell(f);assert(n>0&&!fseek(f,0,SEEK_SET));unsigned char *p=malloc((size_t)n);assert(p&&fread(p,1,(size_t)n,f)==(size_t)n&&!fclose(f));*bytes=(size_t)n;return p;}
int main(int argc,char **argv)
{
    assert(argc==6);size_t raw_bytes,body_bytes,rig_bytes,bank_bytes;
    unsigned char *raw=read_file(argv[1],&raw_bytes),*body=read_file(argv[2],&body_bytes),*rig=read_file(argv[3],&rig_bytes),*bank_data=read_file(argv[4],&bank_bytes);
    bool unresolved=atoi(argv[5])!=0;MwHarmonicRaw admitted={0};MwCarHarmonicMaterials bank;
    assert(mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));
    assert(admitted.version==u32(raw+4));
    uint32_t known_flags=0,environment_flags=0;
    for(uint32_t i=0;i<admitted.corner_count;i++){
        MwHarmonicRawCorner c;assert(mw_harmonic_raw_corner(&admitted,i,&c));
        const unsigned char *v=raw+admitted.corner_offset+(size_t)i*32;
        assert(c.flags_known==(admitted.version==2));
        assert(c.source_strip_flags==(c.flags_known?(uint16_t)(v[9]|(unsigned)v[11]<<8):0));
        known_flags+=c.flags_known;environment_flags+=c.flags_known&&!!(c.source_strip_flags&0x100);
    }
    if(admitted.version==2)assert(known_flags==admitted.corner_count&&environment_flags>0&&environment_flags<known_flags);
    raw[3]^=3;assert(!mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));raw[3]^=3;
    assert(mw_car_harmonic_materials_open(&bank,bank_data,bank_bytes));
    MwHarmonicRaw saved_raw=admitted;
    body[body_bytes-1]^=1;assert(!mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));body[body_bytes-1]^=1;
    rig[rig_bytes-1]^=1;assert(!mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));rig[rig_bytes-1]^=1;
    for(size_t n=0;n<160;n++)assert(!mw_harmonic_raw_open(&admitted,raw,n,body,body_bytes,rig,rig_bytes));
    raw[96]^=1;put32(raw+12,crc32(raw+16,raw_bytes-16));assert(!mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));raw[96]^=1;put32(raw+12,crc32(raw+16,raw_bytes-16));
    raw[admitted.corner_offset]^=1;put32(raw+12,crc32(raw+16,raw_bytes-16));
    assert(!mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));
    raw[admitted.corner_offset]^=1;put32(raw+12,crc32(raw+16,raw_bytes-16));
    for(uint32_t i=0;i<admitted.part_count;i++){
        MwHarmonicRawPart part;assert(mw_harmonic_raw_part(&admitted,i,&part));
        if(part.wheel_group){
            unsigned char *field=raw+admitted.part_offset+(size_t)i*256+56;unsigned old=field[0];field[0]=(unsigned char)(old%4+1);
            put32(raw+12,crc32(raw+16,raw_bytes-16));assert(!mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));
            field[0]=(unsigned char)old;put32(raw+12,crc32(raw+16,raw_bytes-16));break;
        }
    }
    assert(admitted.data==saved_raw.data&&admitted.corner_count==saved_raw.corner_count);
    size_t words=mw_harmonic_mesh_work_words(&admitted);uint32_t *work=malloc(words*sizeof(*work));assert(work);
    MwHarmonicMeshRequirements need={.bindings=99};
    assert(mw_harmonic_mesh_requirements(&admitted,&bank,work,words-1,&need)==MW_HARMONIC_MESH_CAPACITY&&need.bindings==99);
    if(unresolved){
        assert(mw_harmonic_mesh_requirements(&admitted,&bank,work,words,&need)==MW_HARMONIC_MESH_UNRESOLVED_MATERIAL&&need.bindings==99);
        printf("NHR %u corners fully bind current NFM/rig; unresolved source CARSKIN rejected\n",admitted.corner_count);
        free(work);free(raw);free(body);free(rig);free(bank_data);return 0;
    }
    assert(mw_harmonic_mesh_requirements(&admitted,&bank,work,words,&need)==MW_HARMONIC_MESH_OK);
    assert(need.bindings==52&&need.samples==7835&&need.corners==23112);
    MwHarmonicMeshStorage storage={.binding_capacity=need.bindings,.sample_capacity=need.samples,.corner_capacity=need.corners};
    storage.bindings=calloc(need.bindings,sizeof(*storage.bindings));storage.samples=calloc(need.samples,sizeof(*storage.samples));storage.corner_to_sample=calloc(need.corners,sizeof(*storage.corner_to_sample));
    assert(storage.bindings&&storage.samples&&storage.corner_to_sample);MwHarmonicMesh plan={0};
    storage.sample_capacity--;assert(mw_harmonic_mesh_build(&plan,&admitted,&bank,work,words,&storage)==MW_HARMONIC_MESH_CAPACITY&&!plan.ready);storage.sample_capacity++;
    assert(mw_harmonic_mesh_build(&plan,&admitted,&bank,work,words,&storage)==MW_HARMONIC_MESH_OK&&plan.ready);
    free(work);work=NULL; /* No frame path may use loading hash scratch. */
    float (*models)[16]=calloc(admitted.part_count,sizeof(*models));assert(models);
    for(uint32_t i=0;i<admitted.part_count;i++){
        MwHarmonicRawPart part;assert(mw_harmonic_raw_part(&admitted,i,&part));
        for(unsigned j=0;j<16;j++)models[i][j]=(float)part.current_adapter[j];
    }
    MwCarHarmonicPrepared *prepared=calloc(need.bindings,sizeof(*prepared));MwCarHarmonicChannels *colours=calloc(need.samples,sizeof(*colours));assert(prepared&&colours);
    MwCarHarmonicContext world={.type=0};
    for(unsigned i=0;i<3;i++){world.colour[i*4]=.4f;world.colour[i*4+1]=.5f;world.colour[i*4+2]=.6f;world.direction[i*4+i]=1;}
    const float camera[3]={6,-7,4};unsigned compared=0;
    for(unsigned frame=0;frame<2;frame++){
        bool frontend=frame==0;MwCarHarmonicParameters parameters;mw_car_harmonic_parameters(&parameters,!frontend);
        assert(mw_harmonic_mesh_shade(&plan,&world,(const float (*)[16])models,admitted.part_count,camera,frontend,&parameters,prepared,need.bindings,colours,need.samples));
        for(uint32_t i=0;i<need.corners;i++){
            uint16_t sample=storage.corner_to_sample[i];assert(sample<need.samples);
            MwHarmonicRawCorner corner;assert(mw_harmonic_raw_corner(&admitted,i,&corner));
            const MwHarmonicMeshBinding *binding=storage.bindings+storage.samples[sample].binding;
            assert(binding->part==corner.part&&binding->key==corner.material_key);
            MwCarHarmonicContext local;MwCarHarmonicPrepared one;MwCarHarmonicChannels direct;
            assert(mw_car_harmonic_local_context(&local,&world,models[corner.part],camera,frontend));
            assert(mw_car_harmonic_prepare(&one,&binding->material.material,&local,&parameters));
            assert(mw_car_harmonic_vertex(&one,&corner.vertex,&direct));
            assert(!memcmp(&direct,colours+sample,sizeof(direct)));compared++;
        }
        assert(!mw_harmonic_mesh_shade(&plan,&world,(const float (*)[16])models,admitted.part_count,camera,!frontend,&parameters,prepared,need.bindings,colours,need.samples));
        assert(!mw_harmonic_mesh_shade(&plan,&world,(const float (*)[16])models,admitted.part_count-1,camera,frontend,&parameters,prepared,need.bindings,colours,need.samples));
    }
    MwCarHarmonicParameters checked;mw_car_harmonic_parameters(&checked,false);world.type=1;
    assert(!mw_harmonic_mesh_shade(&plan,&world,(const float (*)[16])models,admitted.part_count,camera,true,&checked,prepared,need.bindings,colours,need.samples));world.type=0;
    float old_model=models[0][0];models[0][0]=NAN;
    assert(!mw_harmonic_mesh_shade(&plan,&world,(const float (*)[16])models,admitted.part_count,camera,true,&checked,prepared,need.bindings,colours,need.samples));models[0][0]=old_model;
    /* A source cache alias may not silently change its original array indices. */
    uint32_t duplicate=0;
    for(uint32_t i=1;i<need.corners;i++)if(storage.samples[storage.corner_to_sample[i]].corner!=i){duplicate=i;break;}
    assert(duplicate);unsigned char *v=raw+admitted.corner_offset+(size_t)duplicate*32;work=malloc(words*sizeof(*work));assert(work);
    uint32_t material=plan.storage.bindings[plan.storage.samples[plan.storage.corner_to_sample[duplicate]].binding].key;
    put32(v+12,0x12345678);put32(raw+12,crc32(raw+16,raw_bytes-16));
    assert(mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));
    assert(mw_harmonic_mesh_requirements(&admitted,&bank,work,words,&need)==MW_HARMONIC_MESH_MISSING_MATERIAL);
    put32(v+12,material);v[20]^=1;put32(raw+12,crc32(raw+16,raw_bytes-16));
    assert(mw_harmonic_raw_open(&admitted,raw,raw_bytes,body,body_bytes,rig,rig_bytes));
    assert(mw_harmonic_mesh_requirements(&admitted,&bank,work,words,&need)==MW_HARMONIC_MESH_ALIAS_CONFLICT);
    printf("BMW runtime: %u expanded source-channel comparisons, %u unique samples, %u bindings; malformed/alias guards PASS\n",compared,plan.sample_count,plan.binding_count);
    free(work);free(models);free(prepared);free(colours);free(storage.bindings);free(storage.samples);free(storage.corner_to_sample);free(raw);free(body);free(rig);free(bank_data);return 0;
}
