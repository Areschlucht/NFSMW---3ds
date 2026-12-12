#include "mw_alias_files.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int __real_rename(const char *,const char *);
static bool fail_publish;
/* Stress a strict no-replace contract. The SDK may itself emulate replace. */
int __wrap_rename(const char *from,const char *to)
{
    if(access(to,F_OK)==0){errno=EEXIST;return -1;}
    if(fail_publish&&strstr(from,"pending")){fail_publish=false;errno=EIO;return -1;}
    return __real_rename(from,to);
}
static void check_file(const char *root,const char *name,const MwAliasStore *expected)
{
    char path[512];assert(snprintf(path,sizeof(path),"%s%s",root,name)>0);
    FILE *f=fopen(path,"rb");assert(f);unsigned char raw[MW_ALIAS_SAVE_BYTES];
    assert(fread(raw,1,sizeof(raw),f)==sizeof(raw)&&fgetc(f)==EOF);fclose(f);
    MwAliasStore actual;assert(mw_alias_decode(&actual,raw,sizeof(raw)));
    assert(!memcmp(&actual,expected,sizeof(actual)));
}
int main(int argc,char **argv)
{
    assert(argc==2);const char *root=argv[1];MwAliasStore state={0},loaded={0};
    assert(mw_alias_files_load(root,&loaded)==MW_ALIAS_FILES_EMPTY);
    assert(mw_alias_create(&state,"PLAYER"));MwAliasStore first=state;
    assert(mw_alias_files_save(root,&state)==MW_ALIAS_FILES_OK);
    assert(mw_alias_create(&state,"SECOND"));MwAliasStore second=state;
    assert(mw_alias_files_save(root,&state)==MW_ALIAS_FILES_OK);
    assert(mw_alias_create(&state,"THIRD"));MwAliasStore third=state;
    assert(mw_alias_files_save(root,&state)==MW_ALIAS_FILES_OK);
    check_file(root,"aliases.sav",&third);check_file(root,"aliases.bak",&second);
    check_file(root,"aliases.bak.archive-0001",&first);
    assert(mw_alias_create(&state,"FOURTH"));fail_publish=true;
    assert(mw_alias_files_save(root,&state)==MW_ALIAS_FILES_PUBLISH);
    assert(errno==EIO);
    check_file(root,"aliases.sav",&third);check_file(root,"aliases.bak",&second);
    assert(mw_alias_files_save(root,&state)==MW_ALIAS_FILES_OK);
    check_file(root,"aliases.sav",&state);check_file(root,"aliases.bak",&third);
    assert(mw_alias_files_load(root,&loaded)==MW_ALIAS_FILES_OK&&!memcmp(&loaded,&state,sizeof(state)));
    char path[512];snprintf(path,sizeof(path),"%saliases.sav",root);
    FILE *f=fopen(path,"wb");assert(f);assert(fputs("invalid fixture",f)>=0);fclose(f);
    assert(mw_alias_files_load(root,&loaded)==MW_ALIAS_FILES_RECOVERED&&!memcmp(&loaded,&third,sizeof(third)));
    assert(mw_alias_create(&loaded,"RECOVERED"));
    assert(mw_alias_files_save(root,&loaded)==MW_ALIAS_FILES_OK);
    check_file(root,"aliases.sav",&loaded);
    /* No primary: keep the existing backup and permit a new primary. */
    assert(unlink(path)==0);assert(mw_alias_files_save(root,&loaded)==MW_ALIAS_FILES_OK);
    assert(mw_alias_files_load(root,&state)==MW_ALIAS_FILES_OK);
    snprintf(path,sizeof(path),"%scareer-0000004d.nps",root);
    f=fopen(path,"wb");assert(f);assert(fputs("preserve career",f)>=0);fclose(f);
    assert(mw_alias_files_reserve_ids(root,&state)&&state.last_id==77);
    assert(mw_alias_create(&state,"NEW PLAYER")&&state.selected==78);
    f=fopen(path,"rb");assert(f);char unchanged[32]={0};assert(fread(unchanged,1,15,f)==15);
    fclose(f);assert(!strcmp(unchanged,"preserve career"));
    puts("Strict no-replace saves, preserved backups, rollback, recovery and new primary pass.");
}
