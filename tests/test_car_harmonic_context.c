#include "mw_car_harmonic_context.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int main(int argc,char**argv){
 assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);unsigned char h[12];assert(fread(h,1,12,f)==12);assert(!memcmp(h,"NHC1",4));uint32_t count=word(h+4),stride=word(h+8);assert(count&&stride==376);unsigned char*row=malloc(stride);assert(row);
 for(uint32_t i=0;i<count;i++){
  assert(fread(row,1,stride,f)==stride);MwCarHarmonicContext world,result,expected;float model[16],camera[3];memcpy(&world,row,148);memcpy(model,row+148,64);memcpy(camera,row+212,12);memcpy(&expected,row+228,148);
  assert(mw_car_harmonic_local_context(&result,&world,model,camera,word(row+224)!=0));assert(!memcmp(&result,&expected,148));
  MwCarHarmonicContext in_place=world;assert(mw_car_harmonic_local_context(&in_place,&in_place,model,camera,word(row+224)!=0));assert(!memcmp(&in_place,&result,148));
  MwCarHarmonicContext saved=result;model[0]=NAN;assert(!mw_car_harmonic_local_context(&result,&world,model,camera,false));assert(!memcmp(&result,&saved,148));
  assert(!mw_car_harmonic_local_context(NULL,&world,model,camera,false));assert(!mw_car_harmonic_local_context(&result,NULL,model,camera,false));assert(!mw_car_harmonic_local_context(&result,&world,NULL,camera,false));assert(!mw_car_harmonic_local_context(&result,&world,model,NULL,false));
 }
 assert(fgetc(f)==EOF);fclose(f);free(row);printf("%u complete original clone calls replayed; invalid inputs/in-place output passed\n",count);return 0;
}
