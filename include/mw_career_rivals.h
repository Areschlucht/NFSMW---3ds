#ifndef MW_CAREER_RIVALS_H
#define MW_CAREER_RIVALS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum { MW_RIVAL_NAME,MW_RIVAL_AKA,MW_RIVAL_BIO,MW_RIVAL_CAR,MW_RIVAL_STRENGTH,MW_RIVAL_SMS_SUBJECT,MW_RIVAL_SMS_FROM,MW_RIVAL_SMS_BODY,MW_RIVAL_TEXTS };
typedef struct {const unsigned char *data;size_t bytes;uint32_t crc;} MwCareerRivalsPack;
typedef struct {unsigned bin;uint32_t bin_key,sms_id,language_keys[8];const char *text[8];} MwCareerRival;
bool mw_career_rivals_open(MwCareerRivalsPack *,const void *,size_t);
bool mw_career_rivals_get(const MwCareerRivalsPack *,unsigned bin,MwCareerRival *);
/* A bounded readable view of original text. '^' is a source paragraph break;
   source quote/control glyphs are mapped for the native ASCII font only.
   Original packet bytes remain unchanged. No text is summarized/reworded. */
bool mw_career_rivals_text_page(const char *,unsigned page,char lines[6][40],bool *last);
#endif
