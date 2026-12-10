#ifndef MW_ALIAS_FILES_H
#define MW_ALIAS_FILES_H
#include "mw_alias.h"
typedef enum {
    MW_ALIAS_FILES_OK, MW_ALIAS_FILES_EMPTY, MW_ALIAS_FILES_RECOVERED,
    MW_ALIAS_FILES_INVALID, MW_ALIAS_FILES_READ, MW_ALIAS_FILES_WRITE,
    MW_ALIAS_FILES_ROTATE, MW_ALIAS_FILES_PUBLISH
} MwAliasFilesResult;
/* Root must include its trailing slash. Invalid loads leave the output alone.
   Successful saves preserve old backups under numbered archive names. */
MwAliasFilesResult mw_alias_files_load(const char *root,MwAliasStore *out);
MwAliasFilesResult mw_alias_files_save(const char *root,const MwAliasStore *next);
/* Avoid reusing IDs belonging to surviving career files if the alias list was
   manually removed. Does not read, edit or migrate any career payload. */
bool mw_alias_files_reserve_ids(const char *root,MwAliasStore *store);
/* Publish an already written/validated pending file using rename-to-absent
   destinations only. Shared by aliases and both career save envelopes. */
MwAliasFilesResult mw_alias_files_publish(const char *primary,const char *pending,const char *backup);
#endif
