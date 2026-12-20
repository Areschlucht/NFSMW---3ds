#ifndef MW_FRONTEND_ORIGINAL_H
#define MW_FRONTEND_ORIGINAL_H
#include <stdbool.h>
#include <citro3d.h>
typedef struct MwFrontendOriginal MwFrontendOriginal;
/* Optional original frontend presentation, layered over the existing
 * application. All files are supplied/converted original assets. Open/close
 * occur outside a GPU frame; draw occurs inside one. The caller owns shaders. */
MwFrontendOriginal *mw_frontend_original_open(const char *directory);
/* Original MainMenu package/controller presentation. Existing game-mode
 * owners still execute the selected action after its original exit event. */
MwFrontendOriginal *mw_frontend_original_open_main(const char *directory,unsigned selected,const char *alias);
MwFrontendOriginal *mw_frontend_original_open_profiles(const char *directory,unsigned selected,const char *alias);
/* Names are copied; count1..16 is the native SD alias capacity. */
MwFrontendOriginal *mw_frontend_original_open_alias_list(const char *directory,const char *const *names,unsigned count,bool deletion);
/* Delete prompt uses original GC locale choices: first safely cancels,
 * second confirms. Public selection/action retains native0=delete/1=cancel. */
MwFrontendOriginal *mw_frontend_original_open_delete(const char *directory);
/* Profile Back follows its authored delay. take_action returns UINT32_MAX
 * for that completed Back notification; normal actions return option indices. */
bool mw_frontend_original_back(MwFrontendOriginal *);
bool mw_frontend_original_move(MwFrontendOriginal *,int direction);
bool mw_frontend_original_select(MwFrontendOriginal *,unsigned selected);
unsigned mw_frontend_original_selected(const MwFrontendOriginal *);
bool mw_frontend_original_accept(MwFrontendOriginal *);
bool mw_frontend_original_take_action(MwFrontendOriginal *,unsigned *selected);
bool mw_frontend_original_take_sound(MwFrontendOriginal *,uint32_t *hash);
void mw_frontend_original_close(MwFrontendOriginal *);
bool mw_frontend_original_step(MwFrontendOriginal *,float seconds);
bool mw_frontend_original_draw(MwFrontendOriginal *,shaderProgram_s *,int projection_location,int model_location);
bool mw_frontend_original_can_continue(const MwFrontendOriginal *);
const char *mw_frontend_original_error(const MwFrontendOriginal *);
const char *mw_frontend_original_open_error(void);
#endif
