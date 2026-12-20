#ifndef ROCKPORT_SAVE_H
#define ROCKPORT_SAVE_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
typedef enum { ROCKPORT_STORY, ROCKPORT_PROFILE } RockportSaveKind;
/* The root ends in a slash. Caller publishes in-memory state only on success. */
bool rockport_save_publish(const char *root, uint32_t alias, RockportSaveKind kind,
                           const void *data, size_t bytes);
#endif
