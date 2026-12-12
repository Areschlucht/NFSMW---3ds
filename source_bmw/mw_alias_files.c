#include "mw_alias_files.h"
#include <errno.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>

static bool path(char out[512],const char *root,const char *name)
{
    if(!root)return false;
    int n=snprintf(out,512,"%s%s",root,name);return n>=0&&n<512;
}
/* Distinguish an absent file from an unreadable one; never erase either. */
static int exists(const char *name)
{
    FILE *f=fopen(name,"rb");if(!f)return errno==ENOENT?0:-1;
    return fclose(f)?-1:1;
}
bool mw_alias_files_reserve_ids(const char *root,MwAliasStore *store)
{
    unsigned char checked[MW_ALIAS_SAVE_BYTES];
    if(!root||!mw_alias_encode(store,checked,sizeof(checked)))return false;
    DIR *dir=opendir(root);if(!dir)return false;
    uint32_t highest=store->last_id;bool ok=true;
    for(;;){
        errno=0;struct dirent *entry=readdir(dir);
        if(!entry){if(errno)ok=false;break;}
        const char *name=entry->d_name;
        if(strlen(name)<16||strncmp(name,"career-",7)||name[15]!='.')continue;
        uint32_t id=0;bool valid=true;
        for(unsigned i=7;i<15;i++){
            unsigned c=(unsigned char)name[i],digit;
            if(c>='0'&&c<='9')digit=c-'0';
            else if(c>='a'&&c<='f')digit=c-'a'+10;
            else if(c>='A'&&c<='F')digit=c-'A'+10;
            else {valid=false;break;}
            id=(id<<4)|digit;
        }
        if(valid&&id>highest)highest=id;
    }
    if(closedir(dir))ok=false;
    if(ok)store->last_id=highest;
    return ok;
}
MwAliasFilesResult mw_alias_files_load(const char *root,MwAliasStore *out)
{
    if(!out)return MW_ALIAS_FILES_INVALID;
    const char *names[]={"aliases.sav","aliases.bak"};
    MwAliasFilesResult failure=MW_ALIAS_FILES_EMPTY;
    for(unsigned i=0;i<2;i++){
        char name[512];if(!path(name,root,names[i]))return MW_ALIAS_FILES_INVALID;
        FILE *f=fopen(name,"rb");
        if(!f){if(errno!=ENOENT)failure=MW_ALIAS_FILES_READ;continue;}
        unsigned char bytes[MW_ALIAS_SAVE_BYTES];
        size_t count=fread(bytes,1,sizeof(bytes),f);
        bool complete=count==sizeof(bytes)&&fgetc(f)==EOF&&!ferror(f);
        if(fclose(f))complete=false;
        MwAliasStore next;
        if(complete&&mw_alias_decode(&next,bytes,sizeof(bytes))){
            *out=next;return i?MW_ALIAS_FILES_RECOVERED:MW_ALIAS_FILES_OK;
        }
        failure=MW_ALIAS_FILES_INVALID;
    }
    if(failure==MW_ALIAS_FILES_EMPTY)memset(out,0,sizeof(*out));
    return failure;
}
MwAliasFilesResult mw_alias_files_save(const char *root,const MwAliasStore *next)
{
    unsigned char data[MW_ALIAS_SAVE_BYTES];char primary[512],backup[512],pending[512];
    if(!mw_alias_encode(next,data,sizeof(data))||!path(primary,root,"aliases.sav")||
       !path(backup,root,"aliases.bak")||!path(pending,root,"aliases.pending"))return MW_ALIAS_FILES_INVALID;
    FILE *f=fopen(pending,"wb");if(!f)return MW_ALIAS_FILES_WRITE;
    bool ok=fwrite(data,1,sizeof(data),f)==sizeof(data);
    if(fflush(f))ok=false;
    if(fclose(f))ok=false;
    if(!ok)return MW_ALIAS_FILES_WRITE;
    return mw_alias_files_publish(primary,pending,backup);
}
MwAliasFilesResult mw_alias_files_publish(const char *primary,const char *pending,const char *backup)
{
    if(!primary||!pending||!backup||!strcmp(primary,pending)||!strcmp(primary,backup)||!strcmp(pending,backup))return MW_ALIAS_FILES_INVALID;
    int previous=exists(primary);if(previous<0)return MW_ALIAS_FILES_READ;
    int older=exists(backup);if(older<0)return MW_ALIAS_FILES_READ;
    if(exists(pending)!=1)return MW_ALIAS_FILES_WRITE;
    char archive[512];
    bool rotated=false;
    if(previous&&older){
        unsigned serial;
        for(serial=1;serial<=9999;serial++){
            int length=snprintf(archive,sizeof(archive),"%s.archive-%04u",backup,serial);
            if(length<0||(size_t)length>=sizeof(archive))return MW_ALIAS_FILES_INVALID;
            int present=exists(archive);if(present<0)return MW_ALIAS_FILES_READ;
            if(!present)break;
        }
        if(serial>9999||rename(backup,archive))return MW_ALIAS_FILES_ROTATE;
        rotated=true;
    }
    if(previous&&rename(primary,backup)){
        int saved_errno=errno;
        if(rotated)(void)rename(archive,backup);
        errno=saved_errno;
        return MW_ALIAS_FILES_ROTATE;
    }
    if(rename(pending,primary)){
        int saved_errno=errno;
        /* All rollback destinations are absent. Keep every surviving copy if
           rollback itself fails; never unlink a save to make rename succeed. */
        if(previous&&rename(backup,primary)==0&&rotated)(void)rename(archive,backup);
        errno=saved_errno;
        return MW_ALIAS_FILES_PUBLISH;
    }
    return MW_ALIAS_FILES_OK;
}
