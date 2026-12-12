#ifndef MW_FRONTEND_ORIGINAL_H
#define MW_FRONTEND_ORIGINAL_H
#include <stdbool.h>
#include <citro3d.h>
typedef struct MwFrontendOriginal MwFrontendOriginal;
/* Optional original title-screen presentation, layered over the existing
 * application. All files are supplied/converted original assets. Open/close
 * occur outside a GPU frame; draw occurs inside one. The caller owns shaders. */
MwFrontendOriginal *mw_frontend_original_open(const char *directory);
void mw_frontend_original_close(MwFrontendOriginal *);
bool mw_frontend_original_step(MwFrontendOriginal *,float seconds);
bool mw_frontend_original_draw(MwFrontendOriginal *,shaderProgram_s *,int projection_location,int model_location);
bool mw_frontend_original_can_continue(const MwFrontendOriginal *);
const char *mw_frontend_original_error(const MwFrontendOriginal *);
#endif
