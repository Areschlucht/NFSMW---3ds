#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <tex3ds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include "nfs_scene.h"
#include "road_contact.h"
#include "wheel_motion.h"
#include "road_pose.h"
#include "road_map.h"
#include "world_visibility.h"
#include "chase_camera.h"
#include "world_vertex.h"
#include "world_index.h"
#include "rockport_bottom.h"
#include "rockport_countdown.h"
#include "mw_alias.h"
#include "mw_alias_files.h"
#include "rockport_save.h"
#include "rockport_options.h"
#include "rockport_controls.h"
#include "mw_race_session.h"
#include "mw_world_state.h"
#include "mw_frontend_top.h"
#include "mw_frontend_scene.h"
#include "mw_frontend_camera.h"
#include "mw_frontend_camera_pose.h"
#include "mw_feng.h"
#include "mw_frontend_original.h"
#include "mw_free_roam.h"
#include "mw_destination_icons.h"
#include "mw_trigger_sphere.h"
#include "mw_menu_layout.h"
#include "mw_menu_icons.h"
#include "mw_vehicle_catalog.h"
#include "mw_traffic.h"
#include "rockport_street.h"
#include "mw_police_contact.h"
#include "vehicle_index.h"
#include "mw_career.h"
#include "mw_career_progression.h"
#include "mw_career_profile.h"
#include "mw_shop_awards.h"
#include "mw_upgrade_parts.h"
#include "mw_playable_race.h"
#include "mw_cinema.h"
#include "mw_chase_source.h"
#include "mw_nis.h"
#include "mw_opening_cinema.h"
#include "mw_nis_vehicle_plan.h"
#include "mw_nis_vehicle_body.h"
#include "mw_opening_actors.h"
#include "mw_opponent_selection.h"
#include "mw_pursuit_progress.h"
#include "mw_pursuit_owner.h"
#include "mw_patrol_state.h"
#include "mw_patrol_cars.h"
#include "mw_ai_race_potentials.h"
#include "rockport_race.h"
#include "rockport_assets.h"
#include "rockport_lamps.h"
#include "rockport_audio.h"
#include "mw_story_services.h"
#include "mw_ui_texture.h"
#include "mw_color_grade.h"
#if defined(NFS_ORIGINAL_VISUAL_GPU) && !defined(NFS_VISUAL_GPU_CPU_COPY)
#define NFS_VISUAL_FAST 1
#endif
#if defined(NFS_ORIGINAL_VISUAL_REFERENCE) || defined(NFS_ORIGINAL_VISUAL_GPU)
#include "mw_visual_reference.h"
static MwVisualReference visual_reference;
static C3D_RenderTarget *visual_scene_target;
static float visual_scene_gpu_ms,visual_scene_cpu_ms;
#endif
#ifdef NFS_VISUAL_FAST
static C3D_Tex visual_scene_texture;
static bool visual_scene_texture_ready;
#endif
#if defined(NFS_ORIGINAL_VISUAL_REFERENCE) || defined(NFS_ORIGINAL_VISUAL_GPU)
#include "mw_visual_treatment.h"
static MwVisualTreatment visual_treatment;
#endif
#include "mw_driving_app.h"
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
#include "mw_player_shadow.h"
static MwPlayerShadow player_shadow;
#ifdef NFS_ORIGINAL_PROJECTED_SHADOW
#include "mw_player_projected_shadow.h"
static MwPlayerProjectedShadow player_projected_shadow;
#endif
#ifdef NFS_QA_SHADOW
unsigned mw_shadow_diagnostic_mode;
#endif
#endif
#ifdef NFS_STREAMED_WORLD
#include "rockport_stream.h"
#include "rockport_hood.h"
#include "streamed_drive.h"
#include "streamed_world_pack.h"
#endif
#include "rockport_vshader_shbin.h"
#include "world_vshader_shbin.h"
#define SAVE_ROOT "sdmc:/3ds/nfsmw-rockport/"
#define BUILD_VERSION "0.18"
#ifdef NFS_STREAMED_WORLD_PROBE
#ifndef NFS_STREAMED_WORLD
#error "Streamed probe requires NFS_STREAMED_WORLD"
#endif
#define DRIVE_FAR_WORLD 350.0f
#else
#define DRIVE_FAR_WORLD 700.0f
#endif
#define TRANSFER_FLAGS (GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(0)|GX_TRANSFER_RAW_COPY(0)|GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8)|GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))
typedef struct { NfsScene scene;NfsVertex *vertices;void *gpu_vertices;uint16_t *indices;WorldBounds *bounds;C3D_Tex textures[NFS_MAX_TEXTURES],lamps[LAMP_COUNT];unsigned lamp_mask,loaded;uint32_t asset_crc,gpu_vertex_count;C3D_BufInfo buffer;float source_center[3],source_extent,frontend_height,frontend_positions[12];bool source_origin,frontend_stance; } Mesh;
typedef enum { MENU,DRIVE,GARAGE,CONTROLS,QUIT,DISPLAY,MOVIE,NIS } Screen;
static Mesh world,body;
static Mesh sky_layers[2];
static MwDrivingApp *source_player;
static MwDrivingAppView source_player_view;
static uint32_t source_player_key;
static uint32_t source_player_recipe;
static bool source_player_performance;
static uint64_t source_player_engine_blown_seen;
static bool source_player_spawn_pending=true,source_player_pose_ready;
static bool player_camera_reset_pending=true;
static Mesh pending_body,traffic_body,frontend_platform;
static int frontend_platform_id=-1;
static float frontend_platform_scale;
static WheelRig traffic_rig;
static MwVehicleCatalog vehicle_catalog;
static unsigned char *vehicle_catalog_bytes,*traffic_world_bytes;
static uint16_t browser_indices[128];
static unsigned browser_count;
static MwTrafficWorld traffic_world;
static MwTrafficCar street_cars[STREET_COUNT];
static WheelMotion street_wheels[STREET_COUNT];
static unsigned street_next,street_attempt;
static float street_retry,street_wait[STREET_COUNT];
static float traffic_half_extent,traffic_ground_offset,traffic_accumulator;
static const char *active_car_id="BMWM3GTRE46";
typedef enum { FE_TITLE,FE_ALIASES,FE_MAIN,FE_CAREER,FE_QUICK,FE_CHALLENGE,FE_OPTIONS,FE_DELETE,FE_RACE_SETUP,FE_PAUSE,FE_SAFEHOUSE,FE_SHOP,FE_SHOP_SECTION,FE_CAR_CHOICE,FE_PURCHASE,FE_RACE_RESULT,FE_CAR_BROWSER,FE_OWNED_CARS,FE_REWARDS,FE_REWARD_CONFIRM,FE_RIVAL,FE_CAREER_FLOW,FE_INBOX,FE_SOURCE_TEXT,FE_CHAIN,FE_SHOP_PACKAGES,FE_ALIAS_MANAGER,FE_TRAX } FrontendPage;
static FrontendPage frontend_page=FE_TITLE;
static MwAliasStore aliases;
static unsigned frontend_selected;
static unsigned starter_row,preview_row=MW_CAREER_CARS;
static uint32_t alias_delete_id;
typedef enum { ALIAS_PICK_NORMAL,ALIAS_PICK_LOAD,ALIAS_PICK_DELETE } AliasPicker;
static AliasPicker alias_picker;
static unsigned alias_manager_selected;
static unsigned char *event_catalog_bytes;
static MwEventCatalog event_catalog;
static MwRaceSession race_session;
static MwPlayableRace playable_race;
static MwCareerPack career_pack;
static MwCareer career;
static MwCareerProgressionPack career_progression;
static unsigned char *career_progression_bytes;
static MwCareerSeriesPack career_series;
static unsigned char *career_series_bytes;
static bool profile_resume_requested;
static MwCareerRivalsPack career_rivals;
static unsigned char *career_rivals_bytes;
static unsigned source_text_bin,source_text_page;
static bool source_text_bio,source_text_last,source_text_presented,source_text_flow;
static char source_text_lines[6][40];
static MwCareerRewardsPack career_rewards;
static unsigned char *career_rewards_bytes;
static MwShopPrices shop_prices;
static MwShopBaseline shop_baseline;
static MwShopAwards shop_awards;
static MwUpgradeParts upgrade_parts;
static MwPerformanceBank performance_bank;
static unsigned char *shop_prices_bytes,*shop_baseline_bytes,*shop_awards_bytes,*upgrade_parts_bytes,*performance_bank_bytes;
static MwPerformanceProfile prepared_performance;
static MwCareerProfileSources career_sources;
static MwCareerProfile career_profile,career_trial,career_verify;
static unsigned challenge_bin_at(unsigned row)
{
    for(unsigned b=1;b<=15;b++)if(career_profile.challenge_inbox&(1u<<(b-1))){if(!row)return b;row--;}
    return 0;
}
static unsigned char career_profile_save_bytes[MW_CAREER_PROFILE_SAVE_BYTES];
static bool career_profile_loaded,career_profile_blocked,profile_racing,profile_result_recorded,profile_movie;
static uint64_t profile_run;
static MwCareerLedgerResult profile_result;
static unsigned career_current_bin(void)
{
    if(career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected)return career_profile.ledger.current_bin;
    return career.phase==MW_CAREER_FREE_ROAM?15:16;
}
static bool career_selected_recipe(MwCareerGarageCar *out)
{
    return career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&
        mw_career_garage_get(&career_profile.garage,career_profile.garage.selected,out);
}
static bool career_publish_source_progress(unsigned bin,uint32_t challenges,uint32_t total_bounty,int impound_event);

static uint64_t race_clock_us=250;
static unsigned char *career_pack_bytes,*race_state_bytes,*camera_asset_bytes;
static MwChaseAsset camera_asset;
static MwCinema cinema;
static MwOpeningCinema opening_cinema;
static float nis_player_source[16];
static float camera_up[3]={0,1,0};
static bool nis_camera_ready,nis_vehicles_admitted;
static float nis_near=.15f;
static const char *nis_pending_scene;
static MwNisVehiclePlan nis_vehicle_plan;
static unsigned char *nis_vehicle_plan_bytes;
static MwNisVehicleBodyProfile nis_body_profiles[MW_OPENING_NIS_ACTORS];
static unsigned nis_body_profile_count;
static MwNisVehicleConsumer nis_consumers[MW_OPENING_NIS_ACTORS];
static MwOriginalRigidBody nis_bodies[MW_OPENING_NIS_ACTORS];
static MwVehicleBodyInitialization nis_body_initialization[MW_OPENING_NIS_ACTORS];
static MwOpeningNisVehicleBinding nis_racer_bindings[8],nis_police_bindings[8];
static unsigned nis_racer_count;
static MwStoryEngine story_engine;
static float story_simulation_clock;
static MwOpeningActors opening_actors;
static MwRaceAIPack opponent_pack;
static MwOpponentPool opponent_pool;
static MwRaceAISelection opponent_selection;
static MwAIRacePotentialPack ai_potential_pack;
static MwRaceKnockoutPack race_knockout_pack;
static unsigned char *opponent_pool_bytes,*ai_potential_bytes,*race_knockout_bytes;
static uint32_t opponent_seed;
static bool opponent_seed_initialized;
static MwAIRacePotentials opponent_potentials[MW_RACE_AI_ACTORS];

static MwPursuitPack pursuit_pack;
static unsigned char *opponent_pack_bytes,*pursuit_pack_bytes;
typedef struct { Mesh mesh;WheelRig rig;WheelMotion wheels;float extent,ground; } ActorVisual;
static ActorVisual opponent_visuals[MW_RACE_AI_ACTORS],police_visual;
static ActorVisual nis_special_visuals[8];
static unsigned nis_special_count;
static unsigned nis_special_visual_count,nis_special_visual_slot[8];
static uint32_t nis_special_model_keys[8];
static WheelMotion police_wheels[MW_PURSUIT_COPS];

static bool career_playing,race_spawn_pending,career_phase_pending;
static uint32_t loaded_career_step=UINT32_MAX;
static MwCareerPhase presented_career_phase=MW_CAREER_INACTIVE;
static bool career_save_blocked;
static float original_bmw_extent;
static unsigned race_base_bin=1;
static char career_status[96];
static bool race_results_showing;
static unsigned race_finish_position;
static uint32_t quick_event_keys[512];
static size_t quick_event_count;
static MwFreeRoam free_roam;
static unsigned char *free_roam_bytes;
static MwDestinationIcons destination_icons;
static unsigned char *destination_icon_bytes;
static MwDestination near_destination;
static bool has_near_destination;
static bool race_active(void);
static bool destination_available(void *,const MwDestination *);
static Mesh destination_meshes[5];
static const unsigned destination_icon_types[5]={8,10,9,1,2};
static uint32_t frontend_event_key;
static const char *shop_section;
static unsigned shop_kind,shop_performance_type;
static bool shop_world_admitted;
static char shop_price_lines[6][64],shop_status[96];
static const char *shop_performance_names[]={"TIRES","BRAKES","SUSPENSION","TRANSMISSION","ENGINE","INDUCTION","NITROUS"};
static bool race_from_drive;
static FrontendPage career_back=FE_MAIN;
static MwMenuLayout menu_layout;
static MwMenuIcons menu_icons;
static unsigned char *menu_icon_bytes;
static MwMenuCamera menu_camera;
static MwFrontendScenePack frontend_scene;
static unsigned char *frontend_scene_bytes;
static MwFrontendCameraPack frontend_camera_pack;
static unsigned char *frontend_camera_bytes;
static MwFrontendCamera frontend_camera;
static MwFrontendSceneCamera frontend_camera_pose;
static bool frontend_camera_ready,frontend_camera_active;
static int frontend_camera_platform=-1;
static FrontendPage frontend_camera_page=FE_TITLE;
static Screen frontend_camera_screen;
static MwFrontendOriginal *original_title;
static bool original_title_enabled,original_title_available;
static MwFrontendOriginal *original_menu;
static bool original_menu_enabled,original_main_available,original_alias_available,original_list_available,original_card_available;
static const char *frontend_notice;
static FrontendPage original_menu_page=FE_MAIN;
static bool original_menu_active(Screen screen){return screen==MENU&&original_menu_enabled&&frontend_page==original_menu_page;}
static bool *original_menu_availability(FrontendPage page){return page==FE_ALIAS_MANAGER?&original_alias_available:page==FE_ALIASES?&original_list_available:page==FE_DELETE?&original_card_available:&original_main_available;}
static void play_original_menu_sounds(void){
    uint32_t sound;
    while(mw_frontend_original_take_sound(original_menu,&sound)){
        if(sound==0x7b6b89d7)rockport_audio_effect(0,.8f);
        else if(sound==0x48122792)rockport_audio_effect(4,.7f);
        else if(sound==0x480c9a58)rockport_audio_effect(1,.8f);
        /* Unbound original selectors remain silent; never substitute clips. */
    }
}
static void close_original_menu(void){if(original_menu){play_original_menu_sounds();C3D_FrameSync();mw_frontend_original_close(original_menu);original_menu=NULL;original_menu_enabled=false;}}
static void refresh_original_menu(Screen screen){
    bool wanted=screen==MENU&&(frontend_page==FE_MAIN||frontend_page==FE_ALIAS_MANAGER||frontend_page==FE_DELETE||
        (frontend_page==FE_ALIASES&&alias_picker!=ALIAS_PICK_NORMAL&&aliases.count&&!frontend_notice));
    if(original_menu&&(frontend_page!=original_menu_page||!wanted))close_original_menu();
    if(wanted&&!original_menu&&*original_menu_availability(frontend_page)){
        C3D_FrameSync();original_menu_page=frontend_page;
        if(frontend_page==FE_DELETE)original_menu=mw_frontend_original_open_delete(ROOT "frontend-original");
        else if(frontend_page==FE_ALIASES){
            const char *names[MW_ALIAS_CAPACITY];for(unsigned i=0;i<aliases.count;i++)names[i]=aliases.aliases[i].name;
            original_menu=mw_frontend_original_open_alias_list(ROOT "frontend-original",names,aliases.count,alias_picker==ALIAS_PICK_DELETE);
        }else original_menu=frontend_page==FE_MAIN?mw_frontend_original_open_main(ROOT "frontend-original",frontend_selected,aliases.selected?mw_alias_selected_name(&aliases):""):
            mw_frontend_original_open_profiles(ROOT "frontend-original",frontend_selected,aliases.selected?mw_alias_selected_name(&aliases):"");
        original_menu_enabled=original_menu!=NULL;*original_menu_availability(frontend_page)=original_menu_enabled;
        if(!original_menu){FILE *diagnostic=fopen(SAVE_ROOT "frontend-load-error.txt","wb");if(diagnostic){fprintf(diagnostic,"%s\n",mw_frontend_original_open_error());fclose(diagnostic);}}
    }
}
static const char *active_car_name="BMW M3 GTR";
static const char *shop_categories[]={"PARTS","PERFORMANCE","VISUAL"};
static bool alias_storage_blocked;
static const char *frontend_main_items[]={"CAREER","CHALLENGE SERIES","QUICK RACE","MY CARS","ALIAS MANAGER","OPTIONS"};
#ifdef NFS_STREAMED_WORLD
static StreamedWorld *stream_world;
static MwWorldState world_state;
static unsigned char *world_state_bytes;
static size_t world_state_bytes_size;
static MwScenePack scene_pack;
static bool stream_has_frame;
/* A failed stage retains the complete old view. Pause until explicit reset or
   menu navigation; never repeat blocking SD work every frame on a bad asset. */
static bool stream_blocked;
static bool stream_load_announced;
static WorldCollisionRuntime collision_world;
static unsigned char collision_arena[1024*1024];
static RockportStreamCache stream_cache;
static float stream_peak_ms;
static u64 stream_peak_tick;
#endif
static RoadWorld road;
static WheelRig wheel_rig;
static RoadMap navigation;
static LiveMap live_map;
static MwPursuitOwnerPack heat_profiles;
static float pursuit_heat=1;
static struct {
    MwPatrolCars cars;
    uint32_t damaged_generation[MW_PATROL_TOTAL];
    unsigned damaged,taken_out;
    MwPatrolState state;
    WheelMotion wheels[MW_PATROL_TOTAL];
    MwPursuitSight sight[MW_PATROL_TOTAL];
    bool visible[MW_PATROL_TOTAL],sampled[MW_PATROL_TOTAL],load_failed;
    float heat,elapsed,sample,grace,nearest,traffic_window;
    bool seen,hit_cop,hit_block,closing;
    char message[64];
} patrol;
static bool patrol_escaped, patrol_busted;
static bool patrol_active(void)
{
    return patrol.state.phase==MW_PATROL_CHASE||patrol.state.phase==MW_PATROL_COOLDOWN;
}
static void update_pursuit_heat(float seconds)
{
    const MwPursuit *p=&opening_actors.pursuit;
    static uint32_t previous_event;
    if(!opening_actors.running||!p->pursuit_active||p->event!=previous_event)pursuit_heat=1;
    previous_event=p->event;
    if(!opening_actors.running||!p->pursuit_active||!heat_profiles.data)return;
    MwPursuitOwnerLevel level;unsigned index,bin=career_current_bin();
    if(!mw_pursuit_owner_select(&heat_profiles,heat_profiles.escalation_key,pursuit_heat,true,false,&level,&index))return;
    /* Display only. The opening uses the first career time scale. Clamp
       to available profile rows until event-specific caps are bound. */
    unsigned slot=bin>0&&bin<=15?bin-1:14;
    (void)mw_pursuit_owner_heat(pursuit_heat,seconds,level.heat_divisor,level.source_heat_time[slot],
                                1,(float)heat_profiles.race_count,&pursuit_heat);
}
static unsigned char *live_map_bytes;
static unsigned navigation_scale=1;
static bool inbox_from_drive;
static ChaseCamera chase;
static unsigned driving_view=CHASE_FAR;
static RockportOptions options;

static void adjust_option(unsigned row, int direction)
{
    if (frontend_page==FE_TRAX) rockport_trax_adjust(&options,row,direction);
    else if (!rockport_options_adjust(&options, row, direction)) return;
    if (frontend_page!=FE_TRAX && row == OPT_CAMERA) {
        driving_view = options.camera;
        player_camera_reset_pending = true;
    }
    rockport_audio_trax(options.trax);
    rockport_audio_mix(options.speech, options.effects);
    rockport_audio_levels(options.music, options.engine);
    frontend_notice = rockport_options_save(&options, SAVE_ROOT) ? NULL : "OPTIONS NOT SAVED";
}
static unsigned world_triangles_drawn,world_draw_calls,measured_fps;
static float simulation_ms;
static MwUiAssets *ui_assets;
static unsigned char *gauge_data;
/* The old multiplicative yellow grade is not the original GC treatment.
   Keep its neutral state until the recovered scene compositor owns the look. */
static const bool piss_filter=false;
static unsigned char map_rgb[152*128*3];
/* Rasterize off-screen. The displayed bottom buffer must never be cleared or
   repainted during LCD scanout, even when HUD updates are throttled. */
static bool ui_gpu_ready;
static C3D_Tex frontend_texture;
static C3D_Tex frontend_logo_texture;
static bool frontend_logo_ready;
static MwFrontendTop frontend_art;
static unsigned char *frontend_art_bytes;
static unsigned char frontend_pixels[MW_FRONTEND_TOP_BYTES];
static bool frontend_pending,frontend_texture_ready;
static Tex3DS_SubTexture frontend_subtexture={.width=400,.height=240,.left=0,.top=1,.right=400.f/512,.bottom=1-240.f/256};
static C3D_RenderTarget *target;
static DVLB_s *shader,*world_shader;
static shaderProgram_s program,world_program;
static C3D_AttrInfo world_attributes,car_attributes;
static bool gpu_ready,program_ready,world_program_ready;
static int projection_loc,model_loc,lighting_loc,world_projection_loc,world_model_loc;
static C3D_Mtx world_projection;
static float car_ground_offset;
static char error[160];
static void load_aliases(void)
{
    MwAliasFilesResult result=mw_alias_files_load(SAVE_ROOT,&aliases);
    alias_storage_blocked=result!=MW_ALIAS_FILES_OK&&result!=MW_ALIAS_FILES_EMPTY&&result!=MW_ALIAS_FILES_RECOVERED;
    frontend_notice=alias_storage_blocked?"ALIAS SAVE COULD NOT BE READ":result==MW_ALIAS_FILES_RECOVERED?"RECOVERED SAVED ALIASES":NULL;
}
static bool save_aliases(const MwAliasStore *next)
{
    if(alias_storage_blocked){frontend_notice="ALIAS SAVE COULD NOT BE READ";return false;}
    errno=0;MwAliasFilesResult result=mw_alias_files_save(SAVE_ROOT,next);
    if(result!=MW_ALIAS_FILES_OK){
        static char message[64];snprintf(message,sizeof(message),"ALIAS SAVE FAILED (%u/%d)",(unsigned)result,errno);
        frontend_notice=message;return false;
    }
    aliases=*next;frontend_notice=NULL;return true;
}
static void edit_alias(bool rename_existing)
{
    if(alias_storage_blocked){frontend_notice="ALIAS SAVE COULD NOT BE READ";return;}
    if(!rename_existing&&aliases.count==MW_ALIAS_CAPACITY){frontend_notice="ALIAS LIST IS FULL";return;}
    SwkbdState keyboard;char name[MW_ALIAS_NAME_BYTES]={0};
    swkbdInit(&keyboard,SWKBD_TYPE_NORMAL,2,MW_ALIAS_NAME_BYTES-1);
    swkbdSetHintText(&keyboard,rename_existing?"Rename alias":"Create alias");
    swkbdSetValidation(&keyboard,SWKBD_NOTEMPTY_NOTBLANK,0,0);
    if(rename_existing&&frontend_selected>0&&frontend_selected<=aliases.count)
        swkbdSetInitialText(&keyboard,aliases.aliases[frontend_selected-1].name);
    C3D_FrameSync();
    if(swkbdInputText(&keyboard,name,sizeof(name))!=SWKBD_BUTTON_RIGHT)return;
    MwAliasStore next=aliases;
    if(!rename_existing&&!mw_alias_files_reserve_ids(SAVE_ROOT,&next)){
        frontend_notice="CANNOT INSPECT SAVED ALIASES";return;
    }
    bool valid=rename_existing?mw_alias_rename(&next,aliases.aliases[frontend_selected-1].id,name):mw_alias_create(&next,name);
    if(!valid){frontend_notice="INVALID OR DUPLICATE ALIAS";return;}
    if(save_aliases(&next)){frontend_page=FE_MAIN;frontend_selected=0;}
}
static bool source_player_physical(uint32_t *out);
static bool shop_vehicle_part(MwUpgradePart *part)
{
    uint32_t key;
    return source_player_physical(&key)&&mw_upgrade_parts_get(&upgrade_parts,key,shop_performance_type,part);
}
static bool shop_quote_at(unsigned row,MwShopPrice *out)
{
    uint32_t entity=mw_shop_performance_entity((int32_t)shop_performance_type);
    MwUpgradePart part;if(!shop_vehicle_part(&part))return false;
    if(!career_profile_loaded||!career_profile.performance_present)return false;
    for(int32_t level=1;level<=part.maximum_level;level++){
        MwCareerPerformanceQuote quote;
        if(!mw_career_profile_performance_quote(&career_profile,&career_sources,career_profile.garage.selected,shop_performance_type,(uint32_t)level,&quote))continue;
        if(!row){*out=(MwShopPrice){.entity=entity,.level=(uint32_t)level,.source_word_4=quote.global_unlock_level,.source_cost=(float)quote.cost,.cost=quote.cost};return true;}
        row--;
    }
    return false;
}
static unsigned shop_quote_count(void)
{
    unsigned count=0;MwShopPrice price;while(shop_quote_at(count,&price))count++;return count;
}
static bool shop_career_unlocked(const MwShopPrice *price,bool *unlocked)
{
    if(!career_profile_loaded||career_profile.ledger.alias_id!=aliases.selected)return false;
    MwCareerPerformanceQuote quote;
    if(!mw_career_profile_performance_quote(&career_profile,&career_sources,career_profile.garage.selected,shop_performance_type,price->level,&quote))return false;
    *unlocked=quote.unlocked;return true;
}
static unsigned frontend_rows(void)
{
    if(frontend_page==FE_TITLE)return 0;
    if(frontend_page==FE_CAR_BROWSER)return browser_count+1;
    if(frontend_page==FE_OWNED_CARS)return career_profile_loaded?career_profile.garage.count:0;
    if(frontend_page==FE_REWARDS)return 6;
    if(frontend_page==FE_REWARD_CONFIRM||frontend_page==FE_CHAIN)return 2;
    if(frontend_page==FE_RIVAL||frontend_page==FE_SHOP)return 3;
    if(frontend_page==FE_RACE_SETUP)return 1;
    if(frontend_page==FE_CAREER_FLOW)return 1;
    if(frontend_page==FE_SOURCE_TEXT)return 6;
    if(frontend_page==FE_SHOP_SECTION)return shop_kind==1?7:1;
    if(frontend_page==FE_SHOP_PACKAGES){unsigned n=shop_quote_count();return n?n:1;}
    if(frontend_page==FE_INBOX){unsigned n=0;for(unsigned i=0;i<15;i++)if(career_profile.challenge_inbox&(1u<<i))n++;return n?n:1;}
    if(frontend_page==FE_ALIASES)return aliases.count+(alias_picker==ALIAS_PICK_NORMAL);
    if(frontend_page==FE_ALIAS_MANAGER)return 4;
    if(frontend_page==FE_MAIN)return 6;
    if(frontend_page==FE_DELETE)return 2;
    if(frontend_page==FE_PAUSE)return 3;
    if(frontend_page==FE_SAFEHOUSE||frontend_page==FE_CAR_CHOICE)return 4;
    if(frontend_page==FE_CAREER||frontend_page==FE_PURCHASE)return 2;
    if(frontend_page==FE_RACE_RESULT)return 3;
    if(frontend_page==FE_QUICK)return quick_event_count?(unsigned)quick_event_count:1;
    if (frontend_page==FE_TRAX) return MW_TRAX_COUNT;
    return frontend_page==FE_OPTIONS?OPT_COUNT:1;
}
static bool frontend_icons(void)
{
    static const MwMenuAction main_actions[]={MW_MENU_CAREER,MW_MENU_CHALLENGE,MW_MENU_QUICK_RACE,MW_MENU_MY_CARS,MW_MENU_ALIAS,MW_MENU_OPTIONS};
    static const MwMenuAction safe_actions[]={MW_MENU_CAREER,MW_MENU_MY_CARS,MW_MENU_RESUME_FREE_ROAM,MW_MENU_MAIN_MENU};
    static const MwMenuAction shop_actions[]={MW_MENU_PARTS,MW_MENU_PERFORMANCE,MW_MENU_VISUAL};
    static const MwMenuAction pause_actions[]={MW_MENU_RESUME_FREE_ROAM,MW_MENU_JUMP_SAFEHOUSE,MW_MENU_MAIN_MENU};
    static const MwMenuAction career_actions[]={MW_MENU_NEW_CAREER,MW_MENU_RESUME_CAREER};
    const MwMenuAction *actions=NULL;unsigned count=0;
    if(frontend_page==FE_MAIN){actions=main_actions;count=6;}
    else if(frontend_page==FE_SAFEHOUSE){actions=safe_actions;count=4;}
    else if(frontend_page==FE_SHOP){actions=shop_actions;count=3;}
    else if(frontend_page==FE_PAUSE){actions=pause_actions;count=3;}
    else if(frontend_page==FE_CAREER){actions=career_actions;count=2;}
    return actions&&mw_menu_layout_init(&menu_layout,actions,count,frontend_selected);
}
static void frontend_model(MwUiModel *ui)
{
    ui->mode=frontend_page==FE_TITLE?MW_UI_TITLE:MW_UI_FRONTEND;
    ui->car_name=active_car_name;
    if(frontend_icons()){ui->icon_menu=&menu_layout;ui->menu_icons=&menu_icons;}
    ui->alias_name=mw_alias_selected_name(&aliases);
    if(frontend_page==FE_DELETE)for(unsigned i=0;i<aliases.count;i++)if(aliases.aliases[i].id==alias_delete_id)ui->alias_name=aliases.aliases[i].name;
    ui->frontend_title=(const char*[]){"MOST WANTED","ALIAS MANAGER","MAIN MENU","CAREER","QUICK RACE","CHALLENGE SERIES","OPTIONS","DELETE ALIAS?","RACE SETUP","PAUSED","SAFE HOUSE","PARTS SHOP","PARTS","CHOOSE YOUR CAR","PURCHASE CAR","RACE COMPLETE","CAR VIEWER","MY CARS","RIVAL REWARDS","CONFIRM MARKERS?","BLACKLIST","CAREER","MESSAGES","BLACKLIST","NEXT CAREER ACTIVITY","PERFORMANCE","ALIAS MANAGER","EA TRAX"}[frontend_page];
    if(frontend_page==FE_SOURCE_TEXT){
        MwCareerRival rival;
        if(mw_career_rivals_get(&career_rivals,source_text_bin,&rival)){
            ui->frontend_title=source_text_bio?rival.text[MW_RIVAL_AKA]:rival.text[MW_RIVAL_SMS_SUBJECT];ui->frontend_title_body=true;
            if(source_text_bio){
                ui->rival_dossier=true;ui->rival_rank=source_text_bin;ui->rival_page=source_text_page;
                ui->rival_can_back=!source_text_flow;
                ui->rival_name=rival.text[MW_RIVAL_NAME];ui->rival_car=rival.text[MW_RIVAL_CAR];
                ui->rival_strength=rival.text[MW_RIVAL_STRENGTH];
                source_text_presented=mw_career_rivals_text_page(rival.text[MW_RIVAL_BIO],source_text_page,source_text_lines,&source_text_last);
                ui->rival_last_page=source_text_last;
            }else if(!source_text_page){
                memset(source_text_lines,0,sizeof(source_text_lines));char field_lines[6][40];bool last;
                const unsigned bio_fields[]={MW_RIVAL_NAME,MW_RIVAL_AKA,MW_RIVAL_CAR,MW_RIVAL_STRENGTH};
                const unsigned sms_fields[]={MW_RIVAL_SMS_FROM,MW_RIVAL_SMS_SUBJECT};
                const unsigned *fields=source_text_bio?bio_fields:sms_fields;
                for(unsigned i=0;i<(source_text_bio?4u:2u);i++)if(mw_career_rivals_text_page(rival.text[fields[i]],0,field_lines,&last))memcpy(source_text_lines[i],field_lines[0],40);
                source_text_last=false;source_text_presented=true;
            }else source_text_presented=mw_career_rivals_text_page(rival.text[source_text_bio?MW_RIVAL_BIO:MW_RIVAL_SMS_BODY],source_text_page-1,source_text_lines,&source_text_last);
        }
    }
    unsigned rows=frontend_rows(),base=frontend_selected>=6?frontend_selected-5:0;
    ui->selected=frontend_selected-base;ui->frontend_count=rows-base>6?6:rows-base;
    for(unsigned i=0;i<ui->frontend_count;i++){
        unsigned row=base+i;
        ui->frontend_rows[i]=frontend_page==FE_ALIASES?(alias_picker==ALIAS_PICK_NORMAL?(row?aliases.aliases[row-1].name:"CREATE ALIAS"):aliases.aliases[row].name):
            frontend_page==FE_ALIAS_MANAGER?(const char*[]){"CREATE NEW","LOAD","SAVE","DELETE"}[row]:
            frontend_page==FE_MAIN?frontend_main_items[row]:
            frontend_page==FE_TRAX?rockport_trax_label(&options,row):
            frontend_page==FE_OPTIONS?rockport_option_label(&options,row):
            frontend_page==FE_DELETE?(row?"CANCEL":"DELETE"):
            frontend_page==FE_PAUSE?(const char*[]){"RESUME","JUMP TO SAFE HOUSE","MAIN MENU"}[row]:
            frontend_page==FE_SAFEHOUSE?(const char*[]){"CAREER","MY CARS","RESUME FREE ROAM","MAIN MENU"}[row]:
            frontend_page==FE_SHOP?shop_categories[row]:
            frontend_page==FE_SHOP_SECTION?(shop_kind==1?shop_performance_names[row]:"UPGRADES NOT AVAILABLE YET"):
            frontend_page==FE_CAREER?(row?"RESUME CAREER":"NEW CAREER"):
            frontend_page==FE_PURCHASE?(row?"CANCEL":"BUY THIS CAR"):
            frontend_page==FE_RACE_RESULT?(const char*[]){"CONTINUE","RETRY","MAIN MENU"}[row]:
            frontend_page==FE_RACE_SETUP?"START RACE":"NOT AVAILABLE IN THIS VERSION";
        if(frontend_page==FE_CAR_BROWSER){
            MwVehicleSpec spec;
            ui->frontend_rows[i]=row&&mw_vehicle_catalog_get(&vehicle_catalog,browser_indices[row-1],&spec)?spec.display_name:"BMW M3 GTR";
        }
        if(frontend_page==FE_OWNED_CARS){MwCareerGarageCar owned;MwVehicleSpec spec;
            uint32_t handle;
            if(mw_career_garage_nth(&career_profile.garage,row,&handle,&owned)&&mw_vehicle_catalog_find_frontend(&vehicle_catalog,owned.frontend_key,&spec)){
                unsigned strikes=mw_impound_strikes(&career_profile,handle);
                ui->frontend_rows[i]=spec.display_name;
                if(strikes){
                    snprintf(shop_price_lines[i],sizeof(shop_price_lines[i]),"%.32s  %u/3%s",spec.display_name,strikes,
                        mw_impound_locked(&career_profile,handle)?" IMPOUNDED":"");
                    ui->frontend_rows[i]=shop_price_lines[i];
                }
            }
        }
        if(frontend_page==FE_REWARDS){
            const MwCareerRewardCard *card=career_profile.rewards.cards+row;
            bool selected=!!(career_profile.rewards.selected_mask&(1u<<row));
            ui->frontend_rows[i]=!selected&&row<3?"?":card->type==MW_REWARD_PINK_SLIP?"PINK SLIP":card->type==MW_REWARD_CASH?"CASH":row==3?"VISUAL UPGRADE":row==4?"BODY UPGRADE":row==5?"PERFORMANCE UPGRADE":"BONUS MARKER";
        }
        if(frontend_page==FE_REWARD_CONFIRM)ui->frontend_rows[i]=row?"CANCEL":"CONFIRM SELECTION";
        if(frontend_page==FE_CHAIN)ui->frontend_rows[i]=row?"MAIN MENU":"RETRY ACTIVITY";
        if(frontend_page==FE_RIVAL)ui->frontend_rows[i]=row==0?(career_profile.ledger.phase==MW_LEDGER_RIVAL_DONE?"CONTINUE":(career_profile.ledger.rival_unlocked_mask&(1u<<(career_current_bin()-1)))?"CHALLENGE RIVAL":"RIVAL REQUIREMENTS"):row==1?"RIVAL DETAILS":"MESSAGES";
        if(frontend_page==FE_INBOX){unsigned bin=challenge_bin_at(row);MwCareerRival rival;ui->frontend_rows[i]=bin&&mw_career_rivals_get(&career_rivals,bin,&rival)?rival.text[MW_RIVAL_SMS_SUBJECT]:"NO MESSAGES";}
        if(frontend_page==FE_SOURCE_TEXT)ui->frontend_rows[i]=source_text_lines[row];
        if(frontend_page==FE_SHOP_PACKAGES){
            MwShopPrice price;
            if(!shop_quote_at(row,&price))ui->frontend_rows[i]="NO PACKAGES";
            else{
                bool unlocked=false,known=shop_career_unlocked(&price,&unlocked);
                MwCareerPerformanceQuote quote;bool installed=mw_career_profile_performance_quote(&career_profile,&career_sources,career_profile.garage.selected,shop_performance_type,price.level,&quote)&&quote.already_installed;
                snprintf(shop_price_lines[i],sizeof(shop_price_lines[i]),"LEVEL %lu  $%lu%s",(unsigned long)price.level,(unsigned long)price.cost,installed?"  INSTALLED":known&&!unlocked?"  LOCKED":"");
                ui->frontend_rows[i]=shop_price_lines[i];
            }
        }
        if(frontend_page==FE_CAREER_FLOW)ui->frontend_rows[i]="CONTINUE";
        if(frontend_page==FE_CAR_CHOICE){MwCareerCar car;MwVehicleSpec spec;if(mw_career_car(&career_pack,row,&car)&&mw_vehicle_catalog_find_frontend(&vehicle_catalog,car.key,&spec))ui->frontend_rows[i]=spec.display_name;}
        if(frontend_page==FE_QUICK&&quick_event_count){MwEventDefinition event;if(mw_event_catalog_find(&event_catalog,quick_event_keys[row],&event))ui->frontend_rows[i]=event.display_title;}
    }
    if(frontend_page==FE_RACE_SETUP){ui->frontend_title_body=true;MwEventDefinition event;if(mw_event_catalog_find(&event_catalog,frontend_event_key,&event))ui->frontend_title=event.display_title;}
    if(frontend_page==FE_SHOP_SECTION)ui->frontend_title=shop_section;
    if(frontend_page==FE_SHOP_PACKAGES)ui->frontend_title=shop_performance_names[shop_performance_type];
    ui->frontend_hint=frontend_notice?frontend_notice:frontend_page==FE_ALIASES?(alias_picker==ALIAS_PICK_NORMAL?"A: LOAD  X: RENAME  Y: DELETE":alias_picker==ALIAS_PICK_LOAD?"A: LOAD  B: BACK":"A: DELETE  B: BACK"):
        frontend_page==FE_MAIN?"A: SELECT  Y: EXPLORE ROCKPORT":"A: SELECT  B: BACK";
    if(frontend_page==FE_TRAX&&!frontend_notice){
        static char hint[96];
        snprintf(hint,sizeof hint,"%s  |  X: PLAY  A: CHANGE",rockport_trax_artist(frontend_selected));
        ui->frontend_hint=hint;
    }
    if(frontend_page==FE_OPTIONS&&!frontend_notice)ui->frontend_hint="LEFT/RIGHT: CHANGE  B: BACK";
    if(frontend_page==FE_CAR_BROWSER&&!frontend_notice)ui->frontend_hint="A: VIEW CAR  Y: EXPLORE  B: BACK";
    if(frontend_page==FE_CAR_CHOICE||frontend_page==FE_PURCHASE){
        MwCareerCar choice;uint32_t key=career.selected_car;
        if(mw_career_car(&career_pack,frontend_page==FE_PURCHASE?starter_row:frontend_selected,&choice))key=choice.key;
        for(unsigned i=0;i<MW_CAREER_CARS;i++)if(mw_career_car(&career_pack,i,&choice)&&choice.key==key){
            snprintf(career_status,sizeof(career_status),"CASH $%lu  PRICE $%lu",(unsigned long)career.cash,(unsigned long)choice.cost);
            if(!frontend_notice)ui->frontend_hint=career_status;
            break;
        }
    }
    if(frontend_page==FE_SOURCE_TEXT&&!frontend_notice)ui->frontend_hint=source_text_last?"A: CLOSE  X: PREVIOUS PAGE":"A: NEXT PAGE  X: PREVIOUS PAGE";
    if(ui->rival_dossier)ui->frontend_hint=frontend_notice;
    if(frontend_page==FE_SHOP_PACKAGES&&!frontend_notice){
        if(!career_profile_loaded||!career_profile.unlocks_present||!career_profile.performance_present)ui->frontend_hint="SHOP DATA UNAVAILABLE FOR THIS SAVE";
        else if(career_profile.unlock_initial_pending)ui->frontend_hint="VIEW YOUR FIRST BLACKLIST RIVAL";
        else {snprintf(shop_status,sizeof(shop_status),"CASH $%lu  A: BUY  B: BACK",(unsigned long)career_profile.ledger.cash);ui->frontend_hint=shop_status;}
    }
    if(frontend_page==FE_RIVAL&&!frontend_notice){
        MwCareerLedgerSummary summary;
        if(mw_career_ledger_summary(&career_profile.ledger,&career_progression,career_current_bin(),&summary)){
            snprintf(career_status,sizeof(career_status),"RACES %lu/%lu  MILESTONES %lu/%lu  BOUNTY %lu/%lu",(unsigned long)summary.unique_world_wins,(unsigned long)summary.required_wins,(unsigned long)summary.completed_challenges,(unsigned long)summary.required_challenges,(unsigned long)summary.total_bounty,(unsigned long)summary.required_bounty);ui->frontend_hint=career_status;
        }
        if(career_profile_loaded&&career_profile.unlock_initial_pending)ui->frontend_hint="OPEN RIVAL DETAILS TO BEGIN CAREER";
    }
    if(frontend_page==FE_REWARDS&&!frontend_notice)ui->frontend_hint=mw_career_rewards_ready_to_confirm(&career_profile.rewards)?"A: CONFIRM YOUR TWO MARKERS":"CHOOSE TWO MARKERS";
    if(frontend_page==FE_CAREER_FLOW){
        MwCareerLedgerPhase phase=career_profile.ledger.phase;
        ui->frontend_title=phase==MW_LEDGER_REGION_UNLOCK?"REGION UNLOCKED":phase==MW_LEDGER_AUTOSAVE?"SAVE CAREER":phase==MW_LEDGER_RIVAL_BIO?"BLACKLIST RIVAL":"CAREER";
        if(phase==MW_LEDGER_RIVAL_BIO&&!frontend_notice)ui->frontend_hint="RIVAL BIOGRAPHY NOT AVAILABLE YET";
    }
    if(frontend_page==FE_RACE_RESULT&&!frontend_notice){
        if(profile_racing&&profile_result_recorded){
            snprintf(career_status,sizeof(career_status),"POSITION %u  WON $%lu  CASH $%lu",race_finish_position,(unsigned long)profile_result.cash_awarded,(unsigned long)career_profile.ledger.cash);
        }
        else if(career_playing&&career.phase==MW_CAREER_POST_RACE){
            MwCareerStage stage;
            if(mw_career_stage(&career_pack,career.step,&stage))snprintf(career_status,sizeof(career_status),"1ST  WON $%lu  CASH $%lu",(unsigned long)stage.reward,(unsigned long)career.cash);
        }
        else if(race_finish_position)snprintf(career_status,sizeof(career_status),"POSITION %u  TIME %lu.%03lu",race_finish_position,(unsigned long)(race_session.progress.elapsed_us/1000000),(unsigned long)(race_session.progress.elapsed_us/1000%1000));
        else snprintf(career_status,sizeof(career_status),"TIME %lu.%03lu  PRACTICE",(unsigned long)(race_session.progress.elapsed_us/1000000),(unsigned long)(race_session.progress.elapsed_us/1000%1000));
        ui->frontend_hint=career_status;
    }
}
static bool load_mesh(Mesh *mesh,const char *name,const char *texture_dir)
{
    char path[192];snprintf(path,sizeof(path),ROOT "%s",name);
    size_t size;uint8_t *raw=read_file(path,&size);
    snprintf(error,sizeof(error),"Cannot read/validate %s",name);
    if (!raw) return false;
    bool ok=nfs_scene_decode(raw,size,&mesh->scene);
    if (ok) mesh->asset_crc=(uint32_t)raw[24]|(uint32_t)raw[25]<<8|(uint32_t)raw[26]<<16|(uint32_t)raw[27]<<24;
    free(raw);
    if (!ok) return false;
    mesh->bounds=calloc(mesh->scene.batch_count,sizeof(*mesh->bounds));
    if (!mesh->bounds) return false;
    for (unsigned i=0;i<mesh->scene.batch_count;++i) {
        NfsBatch *batch=&mesh->scene.batches[i];float low[3]={INFINITY,INFINITY,INFINITY},high[3]={-INFINITY,-INFINITY,-INFINITY};
        for (unsigned v=batch->first;v<batch->first+batch->count;++v) for (unsigned a=0;a<3;++a) {
            float p=mesh->scene.vertices[v].position[a];low[a]=fminf(low[a],p);high[a]=fmaxf(high[a],p);
        }
        for (unsigned a=0;a<3;++a) {
            mesh->bounds[i].center[a]=(low[a]+high[a])*.5f;
            mesh->bounds[i].extent[a]=(high[a]-low[a])*.5f;
        }
    }
    bool is_world=mesh==&world;
    size_t stride=is_world?sizeof(WorldVertex):sizeof(NfsVertex);
    size_t gpu_bytes=mesh->scene.vertex_count*stride;
    mesh->gpu_vertex_count=mesh->scene.vertex_count;bool packed_vehicle=false;
    if(!is_world){
        VehicleIndexedVertices indexed={0};
        if(vehicle_index_encode(mesh->scene.vertices,mesh->scene.vertex_count,&indexed)==VEHICLE_INDEX_OK){
            size_t vertex_bytes=indexed.vertex_count*stride,index_offset=(vertex_bytes+127)&~(size_t)127;
            size_t used=index_offset+indexed.index_count*2,total=(used+127)&~(size_t)127;
            mesh->gpu_vertices=linearAlloc(total);
            if(mesh->gpu_vertices){
                memset(mesh->gpu_vertices,0,total);memcpy(mesh->gpu_vertices,indexed.vertices,vertex_bytes);
                mesh->indices=(uint16_t*)((unsigned char*)mesh->gpu_vertices+index_offset);
                memcpy(mesh->indices,indexed.indices,indexed.index_count*2);mesh->gpu_vertex_count=indexed.vertex_count;
                gpu_bytes=total;packed_vehicle=true;
            }
        }
        vehicle_index_free(&indexed);
    }
    #ifndef NFS_DISABLE_WORLD_INDEX
    if (is_world) {
        WorldIndexedVertices indexed={0};
        if (world_index_encode(mesh->scene.vertices,mesh->scene.vertex_count,&indexed)==WORLD_INDEX_OK) {
            size_t vertex_bytes=indexed.vertex_count*stride,index_offset=(vertex_bytes+127)&~(size_t)127;
            size_t index_bytes=indexed.index_count*sizeof(*indexed.indices),used=index_offset+index_bytes;
            size_t total=(used+127)&~(size_t)127;
            mesh->gpu_vertices=linearAlloc(total);
            if (mesh->gpu_vertices) {
                memcpy(mesh->gpu_vertices,indexed.vertices,vertex_bytes);
                memset((uint8_t *)mesh->gpu_vertices+vertex_bytes,0,index_offset-vertex_bytes);
                mesh->indices=(uint16_t *)((uint8_t *)mesh->gpu_vertices+index_offset);
                memcpy(mesh->indices,indexed.indices,index_bytes);
                memset((uint8_t *)mesh->gpu_vertices+used,0,total-used);gpu_bytes=total;
            }
        }
        world_index_free(&indexed);
    }
    #endif
    if (!mesh->gpu_vertices) {
        mesh->gpu_vertices=linearAlloc(gpu_bytes);if (!mesh->gpu_vertices) return false;
        if (is_world) world_vertex_pack(mesh->gpu_vertices,mesh->scene.vertices,mesh->scene.vertex_count);
    }
    if (!is_world) {
        mesh->vertices=mesh->gpu_vertices;
        if(!packed_vehicle)memcpy(mesh->vertices,mesh->scene.vertices,mesh->scene.vertex_count*stride);
        for (uint32_t i=0;i<mesh->gpu_vertex_count;++i) mesh->vertices[i].uv[1]=1-mesh->vertices[i].uv[1];
    }
    free(mesh->scene.vertices);mesh->scene.vertices=NULL;
    GSPGPU_FlushDataCache(mesh->gpu_vertices,gpu_bytes);
    BufInfo_Init(&mesh->buffer);
    if (BufInfo_Add(&mesh->buffer,mesh->gpu_vertices,(int)stride,is_world?3:4,is_world?0x210:0x3210)<0) return false;
    for (unsigned i=0;i<mesh->scene.texture_count;++i) {
        NfsTexture *t=&mesh->scene.textures[i];
        snprintf(path,sizeof(path),ROOT "%s/%08lx.t3x",texture_dir,(unsigned long)t->key);
        snprintf(error,sizeof(error),"Cannot load %s/%08lx",texture_dir,(unsigned long)t->key);
        FILE *f=fopen(path,"rb");if (!f) return false;
        Tex3DS_Texture imported=Tex3DS_TextureImportStdio(f,&mesh->textures[i],NULL,false);fclose(f);
        if (!imported) return false;
        Tex3DS_TextureFree(imported);mesh->loaded++;
        if (mesh->textures[i].width!=t->width || mesh->textures[i].height!=t->height) return false;
        C3D_TexSetFilter(&mesh->textures[i],GPU_LINEAR,GPU_NEAREST);
        C3D_TexSetWrap(&mesh->textures[i],GPU_REPEAT,GPU_REPEAT);
    }
    error[0]=0;
    return true;
}
static void free_lamps(Mesh *mesh)
{
    for(unsigned i=0;i<LAMP_COUNT;i++)
        if(mesh->lamp_mask&(1u<<i))C3D_TexDelete(&mesh->lamps[i]);
    mesh->lamp_mask=0;
}

/* Older SD installations can still draw the base materials without a bank. */
static void load_lamps(Mesh *mesh,const char *id)
{
    char path[128];
    snprintf(path,sizeof(path),ROOT "lights/%s.nlt",id);
    size_t bytes=0;
    uint8_t *raw=read_file(path,&bytes);
    LampHeader header;
    if(lamp_header(&header,raw,bytes,mesh->asset_crc)){
        const uint8_t *pixels=raw+sizeof(header);
        for(unsigned i=0;i<LAMP_COUNT;i++){
            LampSize s=header.sizes[i];
            if(!s.width)continue;
            C3D_Tex *tex=&mesh->lamps[i];
            if(!C3D_TexInit(tex,s.width,s.height,GPU_RGBA8)){free_lamps(mesh);break;}
            mesh->lamp_mask|=1u<<i;
            size_t length=4u*s.width*s.height;
            memcpy(tex->data,pixels,length);
            pixels+=length;
            C3D_TexFlush(tex);
            C3D_TexSetFilter(tex,GPU_LINEAR,GPU_NEAREST);
            C3D_TexSetWrap(tex,GPU_REPEAT,GPU_REPEAT);
        }
    }
    free(raw);
}

static void free_mesh(Mesh *mesh)
{
    free_lamps(mesh);
    for (unsigned i=0;i<mesh->loaded;++i) C3D_TexDelete(&mesh->textures[i]);
    if (mesh->gpu_vertices) linearFree(mesh->gpu_vertices);
    free(mesh->bounds);
    nfs_scene_free(&mesh->scene);
    memset(mesh,0,sizeof(*mesh));
}
static uint32_t origin_crc(const unsigned char *p,size_t n)
{uint32_t c=~0u;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;}
static bool load_mesh_origin(Mesh *mesh,const char *path,float maximum_extent)
{
    size_t bytes;unsigned char *raw=read_file(path,&bytes);if(!raw)return false;
    uint32_t version=0,key=0,crc=0;
    if(bytes==32){memcpy(&version,raw+4,4);memcpy(&key,raw+8,4);memcpy(&crc,raw+28,4);}
    bool ok=bytes==32&&!memcmp(raw,"NVO1",4)&&version==1&&key==mesh->asset_crc&&crc==origin_crc(raw,28);
    if(ok){
        memcpy(&mesh->source_extent,raw+12,4);memcpy(mesh->source_center,raw+16,12);
        ok=isfinite(mesh->source_extent)&&mesh->source_extent>0&&mesh->source_extent<maximum_extent;
        for(unsigned a=0;a<3;a++)ok=ok&&isfinite(mesh->source_center[a]);
    }
    free(raw);mesh->source_origin=ok;return ok;
}
static bool load_vehicle_origin(Mesh *mesh,const char *path)
{return load_mesh_origin(mesh,path,16);}
static bool load_frontend_stance(Mesh *mesh,const char *directory,uint32_t ecar)
{
    char path[192];snprintf(path,sizeof(path),"%sbody.stance",directory);
    size_t bytes;unsigned char *raw=read_file(path,&bytes);if(!raw)return false;
    uint32_t key=0,crc=0;if(bytes==16){memcpy(&key,raw+8,4);memcpy(&crc,raw+12,4);}
    bool ok=bytes==16&&!memcmp(raw,"NFG1",4)&&key==ecar&&crc==origin_crc(raw,12);
    if(ok){memcpy(&mesh->frontend_height,raw+4,4);ok=isfinite(mesh->frontend_height)&&fabsf(mesh->frontend_height)<2;}
    free(raw);if(!ok)return false;
    snprintf(path,sizeof(path),"%swheels.frontend",directory);raw=read_file(path,&bytes);if(!raw)return false;
    uint32_t version=0;if(bytes==64){memcpy(&key,raw+4,4);memcpy(&version,raw+56,4);memcpy(&crc,raw+60,4);}
    ok=bytes==64&&!memcmp(raw,"NFW2",4)&&key==ecar&&version==2&&crc==origin_crc(raw,60);
    if(ok){memcpy(mesh->frontend_positions,raw+8,48);for(unsigned i=0;i<12;i++)ok=ok&&isfinite(mesh->frontend_positions[i])&&fabsf(mesh->frontend_positions[i])<10;}
    free(raw);mesh->frontend_stance=ok;return ok;
}
static bool load_catalog_vehicle(Mesh *mesh,WheelRig *rig,const MwVehicleSpec *spec)
{
    char path[160],textures[160];snprintf(path,sizeof(path),"cars/%s/body.nfm",spec->id);
    snprintf(textures,sizeof(textures),"cars/%s/textures",spec->id);
    if(!load_mesh(mesh,path,textures)||mesh->asset_crc!=spec->body_crc)return false;
    load_lamps(mesh,spec->id);
    snprintf(path,sizeof(path),ROOT "cars/%s/wheels.nwa",spec->id);
    size_t size;void *raw=read_file(path,&size);if(!raw)return false;
    bool ok=wheel_rig_decode(raw,size,mesh->scene.batch_count,mesh->asset_crc,rig);free(raw);
    snprintf(path,sizeof(path),ROOT "cars/%s/body.origin",spec->id);
    if(!ok||!load_vehicle_origin(mesh,path))return false;
    snprintf(path,sizeof(path),ROOT "cars/%s/",spec->id);
    return load_frontend_stance(mesh,path,spec->ecar_key);
}
static bool select_player_vehicle(const char *id)
{
    if(!strcmp(id,active_car_id))return true;
    bool bmw=!strcmp(id,"BMWM3GTRE46");
    MwVehicleSpec spec={.id="BMWM3GTRE46",.display_name="BMW M3 GTR",.half_extent=original_bmw_extent};
    if(!bmw&&!mw_vehicle_catalog_find_id(&vehicle_catalog,id,&spec))return false;
    C3D_FrameSync();WheelRig rig={0};
    bool loaded;
    if(bmw){
        loaded=load_mesh(&pending_body,"body.nfm","car-textures");
        if(loaded)load_lamps(&pending_body,"BMWM3GTRE46");
        size_t size=0;void *raw=loaded?read_file(ROOT "wheels.nwa",&size):NULL;
        loaded=raw&&wheel_rig_decode(raw,size,pending_body.scene.batch_count,pending_body.asset_crc,&rig);free(raw);
        loaded=loaded&&load_vehicle_origin(&pending_body,ROOT "body.origin")&&load_frontend_stance(&pending_body,ROOT,0x4e085fb3);
    }else loaded=load_catalog_vehicle(&pending_body,&rig,&spec);
    if(!loaded){
        free_mesh(&pending_body);wheel_rig_free(&rig);return false;
    }
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
    /* Unsupported visual scenes remain selectable. The shadow owner disables
       itself instead of drawing another car's bounds. */
    (void)mw_player_shadow_model(&player_shadow,id,pending_body.asset_crc);
#endif
    free_mesh(&body);wheel_rig_free(&wheel_rig);body=pending_body;memset(&pending_body,0,sizeof(pending_body));wheel_rig=rig;
    road.car_half_extent=spec.half_extent;car_ground_offset=0;
    for(uint32_t i=0;i<body.gpu_vertex_count;i++)car_ground_offset=fmaxf(car_ground_offset,-body.vertices[i].position[1]*road.car_half_extent);
    active_car_name=spec.display_name;active_car_id=spec.id;source_player_spawn_pending=true;source_player_pose_ready=false;player_camera_reset_pending=true;return true;
}
/* Preview only. The career selection and wallet change together on purchase. */
static bool preview_starter(unsigned row)
{
    MwCareerCar choice;
    MwVehicleSpec spec;
    return mw_career_car(&career_pack,row,&choice)&&
           mw_vehicle_catalog_find_frontend(&vehicle_catalog,choice.key,&spec)&&
           select_player_vehicle(spec.id);
}
/* Known original screen camera references from the frontend vault. The
 * prototype's other pages still share their existing garage context until
 * their original FEng package/controller is connected. */
static const char *frontend_camera_name(Screen screen)
{
    if(screen==GARAGE||frontend_page==FE_CAR_BROWSER||frontend_page==FE_OWNED_CARS)return "angle19";
    if(frontend_page==FE_CAREER)return "angle99";
    if(frontend_page==FE_CAR_CHOICE)return "angle_carlot_car_select";
    if(frontend_page==FE_PURCHASE)return "angle_carlot_showcase";
    if(frontend_platform_id==1)return "angle_final_career_safehouse";
    if(frontend_platform_id==2)return "angle_final_customization_shop";
    if(frontend_platform_id==3)return "angle_carlot_car_select";
    if(frontend_page==FE_CHALLENGE)return "angle_challengeseries";
    if(frontend_page==FE_QUICK||frontend_page==FE_OPTIONS||frontend_page==FE_ALIASES||frontend_page==FE_ALIAS_MANAGER||frontend_page==FE_DELETE)return "angle99";
    return "angle3";
}
static void update_frontend_camera(Screen screen,float seconds)
{
    frontend_camera_ready=false;
    if(screen==DRIVE||screen==NIS||screen==MOVIE||screen==QUIT||!frontend_platform.loaded||
       frontend_platform_id<0||frontend_platform_id>3||!frontend_camera_pack.data){
        frontend_camera_active=false;return;
    }
    MwFrontendCameraRecord goal;bool ok=true;
    if(!frontend_camera_active||frontend_camera_platform!=frontend_platform_id){
        /* GarageMainScreen::UpdateCurrentCameraView: authored entry -> final,
         * using the final record's own duration, damping and period count. */
        static const char *const entries[]={"angle_entry_main_fe","angle_entry_career_safehouse","angle_entry_customization_shop","angle_entry_car_lot"};
        static const char *const finals[]={"angle_final_main_fe","angle_final_career_safehouse","angle_final_customization_shop","angle_final_car_lot"};
        MwFrontendCameraRecord entry;
        ok=mw_frontend_camera_record(&frontend_camera_pack,entries[frontend_platform_id],&entry)&&
           mw_frontend_camera_record(&frontend_camera_pack,finals[frontend_platform_id],&goal)&&
           mw_frontend_camera_start(&frontend_camera,&entry)&&mw_frontend_camera_desire(&frontend_camera,&goal);
    }else if(frontend_camera_page!=frontend_page||frontend_camera_screen!=screen){
        ok=mw_frontend_camera_record(&frontend_camera_pack,frontend_camera_name(screen),&goal)&&
           mw_frontend_camera_desire(&frontend_camera,&goal);
    }
    if(ok)ok=mw_frontend_camera_step(&frontend_camera,seconds)&&
        mw_frontend_camera_pose(frontend_camera.current,frontend_camera_pose.eye,frontend_camera_pose.target,frontend_camera_pose.up);
    if(ok){frontend_camera_pose.fov_degrees=frontend_camera.current[4];frontend_camera_ready=true;}
    frontend_camera_active=ok;frontend_camera_platform=frontend_platform_id;
    frontend_camera_page=frontend_page;frontend_camera_screen=screen;
}
static bool refresh_frontend_platform(Screen screen)
{
    if(screen==DRIVE||screen==QUIT||screen==MOVIE||screen==NIS){
        if(frontend_platform.loaded){C3D_FrameSync();free_mesh(&frontend_platform);}frontend_platform_id=-1;return true;
    }
    int wanted=frontend_page==FE_SAFEHOUSE||frontend_page==FE_CAREER?1:frontend_page==FE_SHOP||frontend_page==FE_SHOP_SECTION||frontend_page==FE_SHOP_PACKAGES?2:frontend_page==FE_CAR_CHOICE||frontend_page==FE_PURCHASE?3:0;
    if(frontend_platform_id==wanted)return true;
    C3D_FrameSync();free_mesh(&frontend_platform);frontend_platform_id=-1;
#ifdef NFS_STREAMED_WORLD
    streamed_world_suspend(stream_world);stream_has_frame=false;stream_load_announced=false;
    stream_peak_ms=0;stream_peak_tick=0;
#endif
    static const char *names[]={"PLATFORMCRIB","CAREER_SAFEHOUSE","CUSTOMIZATION_SHOP","CAR_LOT"};
    char path[160],textures[160];snprintf(path,sizeof(path),ROOT "platforms/%s/placement.bin",names[wanted]);
    size_t bytes;unsigned char *raw=read_file(path,&bytes);
    if(!raw||bytes!=16||memcmp(raw,"NPS1\1\0\0\0",8)){free(raw);return false;}
    float scale;uint32_t crc;memcpy(&scale,raw+8,4);memcpy(&crc,raw+12,4);free(raw);
    if(!isfinite(scale)||scale<=0||scale>1000)return false;
    snprintf(path,sizeof(path),"platforms/%s/platform.nfm",names[wanted]);
    snprintf(textures,sizeof(textures),"platforms/%s/textures",names[wanted]);
    if(!load_mesh(&frontend_platform,path,textures)||frontend_platform.asset_crc!=crc){free_mesh(&frontend_platform);return false;}
    frontend_platform_scale=scale;frontend_platform_id=wanted;return true;
}
static void spawn_street_cars(const DriveState *player,float height)
{
    memset(street_cars,0,sizeof(street_cars));memset(street_wheels,0,sizeof(street_wheels));traffic_accumulator=0;
    if(!traffic_world.data||!traffic_body.loaded)return;
    street_next=street_attempt=0;street_retry=0;
    memset(street_wait,0,sizeof street_wait);
    for(unsigned i=0;i<STREET_COUNT;i++)
        (void)street_spawn(&traffic_world,street_cars,i,player,height,road.origin,0);
}
static MwPursuitCar street_body(const MwTrafficCar *c)
{
    return (MwPursuitCar){.active=c->active,.height=c->position[1]-road.origin[1],
        .motion={.x=c->position[2]-road.origin[0],.z=c->position[0]-road.origin[2],
                 .speed=c->speed,.heading=atan2f(c->forward[2],c->forward[0])}};
}

/* Reject the route step as a unit so the lane cursor stays with the mesh.
   Cars processed later yield to earlier accepted steps at intersections. */
static bool street_blocked(const MwTrafficCar *old,const MwTrafficCar *next,
                           const DriveState *player,float height)
{
    MwPursuitCar body=street_body(next),target={.active=true,.height=height,.motion=*player};
    DriveState start=street_body(old).motion;
    float x,z;
    if(mw_police_stop(&start,&body.motion,body.height,NULL,&target,&x,&z))return true;
    for(unsigned i=0;i<MW_PATROL_TOTAL;i++){
        const MwPursuitCar *cop=patrol.cars.actors+i;
        if(cop->active&&mw_police_stop(&start,&body.motion,body.height,NULL,cop,&x,&z))return true;
    }
    for(unsigned i=0;i<STREET_COUNT;i++){
        const MwTrafficCar *other=street_cars+i;
        if(other==old||!other->active)continue;
        if(fabsf(next->position[0]-other->position[0])>5&&
           fabsf(old->position[0]-other->position[0])>5&&
           (next->position[0]-other->position[0])*(old->position[0]-other->position[0])>0)continue;
        target=street_body(other);
        if(mw_police_stop(&start,&body.motion,body.height,NULL,&target,&x,&z))return true;
    }
    return false;
}
static void update_street_cars(const DriveState *player,float height,float seconds)
{
    if(!traffic_world.data||!traffic_body.loaded)return;
    traffic_accumulator+=seconds;if(traffic_accumulator<1.f/30)return;
    float dt=fminf(traffic_accumulator,.1f);traffic_accumulator=0;
    street_retry-=dt;
    if(street_retry<=0){
        street_retry=.2f;
        for(unsigned n=0;n<STREET_COUNT;n++){
            unsigned i=street_next++%STREET_COUNT;
            if(street_cars[i].active)continue;
            if(street_spawn(&traffic_world,street_cars,i,player,height,road.origin,++street_attempt)){
                wheel_motion_reset(street_wheels+i);
                street_wait[i]=0;
            }
            break;
        }
    }
    for(unsigned i=0;i<STREET_COUNT;i++){
        MwTrafficCar *c=street_cars+i;if(!c->active)continue;
        float dx=c->position[2]-road.origin[0]-player->x,dz=c->position[0]-road.origin[2]-player->z;
        float range=dx*dx+dz*dz;
        if(range>175*175||(range>65*65&&(street_wait[i]>4||
           dx*sinf(player->heading)+dz*cosf(player->heading)<-50))){
            c->active=false;continue;
        }
        float target=street_limit(c,player->x+road.origin[0],height+road.origin[1],player->z+road.origin[2],9+i%5);
        for(unsigned j=0;j<STREET_COUNT;j++){
            const MwTrafficCar *other=street_cars+j;
            if(i!=j&&other->active)target=street_limit(c,other->position[2],other->position[1],other->position[0],target);
        }
        for(unsigned j=0;j<MW_PATROL_TOTAL;j++){
            const MwPursuitCar *cop=patrol.cars.actors+j;
            if(cop->active)target=street_limit(c,cop->motion.x+road.origin[0],
                cop->height+road.origin[1],cop->motion.z+road.origin[2],target);
        }
        MwTrafficCar candidate=*c;MwTrafficWork work={0};
        candidate.speed=fminf(target,c->speed+3*dt);
        if(mw_traffic_step(&traffic_world,&candidate,dt,NULL,NULL,&work)!=1){c->active=false;continue;}
        street_lane(&candidate);
        street_wait[i]+=dt;
#ifdef NFS_STREAMED_WORLD
        WorldCollisionContact wall;
        float a[3]={c->position[0],c->position[1]+.8f,c->position[2]},b[3]={candidate.position[0],candidate.position[1]+.8f,candidate.position[2]};
        if(collision_world.ready&&world_collision_runtime_wall(&collision_world,a,b,0,&wall)!=0){c->speed=0;continue;}
#endif
        if(street_blocked(c,&candidate,player,height)){c->speed=0;continue;}
        if(candidate.speed>.5f)street_wait[i]=0;
        DriveState old={.x=c->position[2],.z=c->position[0]},next={.x=candidate.position[2],.z=candidate.position[0]};
        (void)wheel_motion_update(&traffic_rig,street_wheels+i,&old,&next);*c=candidate;
    }
}
static void free_actor_visual(ActorVisual *v)
{free_mesh(&v->mesh);wheel_rig_free(&v->rig);memset(v,0,sizeof(*v));}
static bool load_actor_visual(ActorVisual *v,const char *id)
{
    if(!strcmp(id,"BMWM3GTRE46")){
        size_t bytes;void *raw;
        bool ok=load_mesh(&v->mesh,"body.nfm","car-textures");
        if(ok)load_lamps(&v->mesh,id);
        raw=ok?read_file(ROOT "wheels.nwa",&bytes):NULL;
        ok=raw&&wheel_rig_decode(raw,bytes,v->mesh.scene.batch_count,v->mesh.asset_crc,&v->rig);free(raw);
        if(!ok){free_actor_visual(v);return false;}
        v->extent=original_bmw_extent;
        for(uint32_t i=0;i<v->mesh.gpu_vertex_count;i++)v->ground=fmaxf(v->ground,-v->mesh.vertices[i].position[1]*v->extent);
        return true;
    }
    MwVehicleSpec spec;if(!mw_vehicle_catalog_find_id(&vehicle_catalog,id,&spec))return false;
    if(!load_catalog_vehicle(&v->mesh,&v->rig,&spec)){free_actor_visual(v);return false;}
    v->extent=spec.half_extent;
    for(uint32_t i=0;i<v->mesh.gpu_vertex_count;i++)v->ground=fmaxf(v->ground,-v->mesh.vertices[i].position[1]*v->extent);
    return true;
}
static void reset_opening_actors(void)
{
    memset(&patrol,0,sizeof(patrol));
    mw_opening_actors_reset(&opening_actors);
    (void)mw_race_ai_bind_selection(&opponent_pack,NULL);
    memset(opponent_potentials,0,sizeof(opponent_potentials));rockport_race_reset();
    for(unsigned i=0;i<MW_RACE_AI_ACTORS;i++)free_actor_visual(opponent_visuals+i);
    free_actor_visual(&police_visual);memset(police_wheels,0,sizeof(police_wheels));
}
static bool source_physical_key(uint32_t model_key,uint32_t *out)
{
    MwOpponentCandidate found;
    if(mw_opponent_pool_find(&opponent_pool,model_key,&found)){*out=found.physical_key;return true;}
    uint32_t key=0;
    for(unsigned i=0;i<opponent_pool.count;i++){
        if(!mw_opponent_pool_get(&opponent_pool,i,&found))return false;
        if(found.model_key!=model_key)continue;
        if(key&&key!=found.physical_key)return false;
        key=found.physical_key;
    }
    if(!key)return false;
    *out=key;return true;
}
static bool source_player_physical(uint32_t *out)
{
    if(career_playing&&career.step<5&&!strcmp(active_car_id,"BMWM3GTRE46")){
        /* Exact NFC opening preset M3GTRCAREERSTART, not the visual BMW key. */
        MwOpponentCandidate profile;
        if(!mw_opponent_pool_find(&opponent_pool,0x39dae0f8u,&profile))return false;
        *out=profile.physical_key;return true;
    }
    if(career_playing&&career_profile_loaded){
        MwCareerGarageCar owned;
        if(!career_selected_recipe(&owned)||owned.kind!=MW_GARAGE_FACTORY||strcmp(owned.car.model,active_car_id))return false;
        /* Factory car.vehicle_key is a frontend identity in the saved recipe,
           not PVehicle's physical key. Resolve its actual ecar binding. */
        return source_physical_key(owned.ecar_key,out);
    }
    uint32_t model_key=0x4e085fb3u;
    if(strcmp(active_car_id,"BMWM3GTRE46")){
        MwVehicleSpec spec;if(!mw_vehicle_catalog_find_id(&vehicle_catalog,active_car_id,&spec))return false;
        model_key=spec.ecar_key;
    }
    return source_physical_key(model_key,out);
}
#ifdef NFS_STREAMED_WORLD
static MwDrivingAppProfile performance_profile_view(const MwPerformanceProfile *p)
{
    return (MwDrivingAppProfile){.runtime={p->runtime,sizeof(p->runtime)},.wheels={p->wheels,sizeof(p->wheels)},
        .mechanical={p->mechanical,sizeof(p->mechanical)},.body_spec={p->body,sizeof(p->body)},.owner={p->owner,sizeof(p->owner)}};
}
static uint32_t performance_recipe_signature(const MwCareerProfile *p)
{
    uint32_t bits=0;unsigned handle=p->garage.selected;
    if(handle>=MW_CAREER_GARAGE_CARS)return UINT32_MAX;
    for(unsigned i=0;i<MW_PERFORMANCE_TYPES;i++)bits|=(uint32_t)p->performance_levels[handle][i]<<(i*3);
    return bits;
}
static bool source_player_sync(DriveState *car,float *height,RoadPose *pose)
{
    uint32_t key;if(!source_player_physical(&key)){snprintf(error,sizeof(error),"Missing player vehicle profile");return false;}
    bool performance=career_playing&&career_profile_loaded&&career_profile.performance_present&&
        career_profile.garage.selected<MW_CAREER_GARAGE_CARS&&!!(career_profile.performance_car_mask&(1u<<career_profile.garage.selected));
    uint32_t recipe=performance?performance_recipe_signature(&career_profile):0;
    if(!source_player||source_player_key!=key||source_player_performance!=performance||source_player_recipe!=recipe){
        MwDrivingAppConfig config={.asset_root=ASSET_BASE,.physical_key=key,.entity_id=1,
            .collision=&collision_world,.activation=&world_state,.limits={16384,1024,4096,16384,256}};
        MwDrivingAppProfile memory_profile;
        if(performance){
            if(!mw_career_profile_performance(&career_profile,&career_sources,career_profile.garage.selected,&prepared_performance)||prepared_performance.physical_key!=key){snprintf(error,sizeof(error),"Player upgrade profile mismatch");return false;}
            memory_profile=performance_profile_view(&prepared_performance);config.vehicle_profile=&memory_profile;
        }
        memcpy(config.viewer_origin,road.origin,sizeof(config.viewer_origin));
        MwDrivingApp *loaded=NULL;
        if(mw_driving_app_open(&loaded,&config,error,sizeof(error)))return false;
        mw_driving_app_close(source_player);source_player=loaded;source_player_key=key;
        source_player_recipe=recipe;source_player_performance=performance;
        source_player_spawn_pending=true;source_player_pose_ready=false;
    }
    if(source_player_spawn_pending){
        float native[3]={car->z+road.origin[2],*height+road.origin[1],car->x+road.origin[0]};
        float forward[3]={cosf(car->heading),0,sinf(car->heading)};
        if(!mw_driving_app_spawn_native(source_player,native,forward,story_simulation_clock)){
            snprintf(error,sizeof(error),"Source spawn: %.140s",mw_driving_app_error(source_player));return false;
        }
        source_player_spawn_pending=false;source_player_engine_blown_seen=0;
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
        mw_player_shadow_reset(&player_shadow);
#endif
    }
    if(!mw_driving_app_view(source_player,&source_player_view)){snprintf(error,sizeof(error),"Player pose unavailable");return false;}
    story_engine=source_player_view.story;story_simulation_clock=source_player_view.source_time;
    if(source_player_view.engine_blown_events>source_player_engine_blown_seen){
        /* Actual EngineRacer deadline branch emitted this event during the
           committed source Physics task; never infer it from wall clock. */
        (void)mw_career_engine_blown(&career);
        source_player_engine_blown_seen=source_player_view.engine_blown_events;
    }
    *car=source_player_view.motion.drive;*height=source_player_view.motion.height;
    *pose=(RoadPose){.height=*height,.normal={source_player_view.motion.body_matrix_native[6],
        source_player_view.motion.body_matrix_native[5],source_player_view.motion.body_matrix_native[4]}};
    source_player_pose_ready=true;return true;
}
#endif
static bool begin_opening_actors(uint32_t event,uintptr_t actor,const float source[3])
{
    C3D_FrameSync();reset_opening_actors();
    uint32_t player_key;
    if(!source_player_physical(&player_key))return false;
    if(mw_race_ai_event_needs_selection(&opponent_pack,event)){
        if(!opponent_seed_initialized){opponent_seed=mw_opponent_seed_from_ticker((uint32_t)svcGetSystemTick());opponent_seed_initialized=true;}
        if(!mw_opponent_select_stock_race(&opponent_pool,&opponent_pack,event,player_key,&opponent_seed,&opponent_selection)||
           !mw_race_ai_bind_selection(&opponent_pack,&opponent_selection))return false;
    }
    if(!mw_opening_actors_begin(&opening_actors,&opponent_pack,&pursuit_pack,&event_catalog,&traffic_world,event,road.origin,actor,source))return false;
    for(unsigned i=0;i<opening_actors.race.count;i++)
        if(!load_actor_visual(opponent_visuals+i,opening_actors.race.actors[i].spec.model))return false;
    if(opening_actors.pursuit.has_event&&!load_actor_visual(&police_visual,"COPMIDSIZE"))return false;
    return true;
}
#ifdef NFS_STREAMED_WORLD
static int opening_actor_drive(void *context,DriveState *car,float *height,DriveInput input,float dt)
{
    /* The same admitted world collision/ground service as the player. Never
       substitute unchecked kinematic motion when a source section is absent. */
    return streamed_patrol_step(context,car,height,input,dt);
}
#endif
#ifdef NFS_STREAMED_WORLD
static MwScoreInput pursuit_audio_input(const DriveState *car, float height)
{
    MwScoreInput in = {0};
    if (patrol_active()) {
        in.active = true;
        in.distance_m = patrol.nearest;
        in.cooldown = patrol.state.phase == MW_PATROL_COOLDOWN;
        in.searching = !patrol.seen && !in.cooldown;
        in.hit_cop = patrol.hit_cop;
        in.boxed = patrol.state.busted_timer > 0;
    } else if (opening_actors.running && opening_actors.pursuit.pursuit_active) {
        in.active = true;
        in.distance_m = 65535;
        for (unsigned i = 0; i < MW_PURSUIT_COPS; ++i) {
            const MwPursuitCar *cop = &opening_actors.pursuit.actors[i];
            if (!cop->active || cop->released) continue;
            float dx = car->x - cop->motion.x, dz = car->z - cop->motion.z;
            float dy = height - cop->height;
            in.distance_m = fminf(in.distance_m, sqrtf(dx*dx + dz*dz + dy*dy));
        }
    }
    if (in.active) {
        in.speed_mps = hypotf(car->speed, car->lateral_speed);
        float top = source_player_view.maximum_speedometer;
        if (isfinite(top) && top > 0) in.top_speed_mps = top;
    }
    return in;
}
#endif

static RockportCall update_audio(Screen screen, u32 down, const DriveState *car, float height, float dt)
{
    RockportAudioFrame frame = {
        .silent = screen == MOVIE || screen == QUIT,
        .driving = screen == DRIVE,
        .trax_menu = screen==MENU && frontend_page==FE_TRAX,
        .preview = (down & KEY_X) ? frontend_selected+1 : 0,
        .cinematic = screen == NIS,
        .phone_requested = screen == DRIVE && career_playing && career.phase == MW_CAREER_RACING &&
            career.step == 0 && career.flags == MW_CAREER_CALL_REQUEST,
        .opening_scene = screen == NIS && career_playing && career.step < MW_CAREER_STAGES,
        .race_event = screen == DRIVE && race_active() ? frontend_event_key : 0,
        .driving_overlay = screen == MENU && (frontend_page == FE_PAUSE ||
            (inbox_from_drive && (frontend_page == FE_INBOX || frontend_page == FE_SOURCE_TEXT))),
        .skip = (screen == DRIVE && (down & KEY_DDOWN)) || (screen == MENU && (down & KEY_L)),
#ifdef NFS_STREAMED_WORLD
        .player_ready = source_player_pose_ready && !source_player_spawn_pending && !stream_blocked,
        .scene_ready = nis_vehicles_admitted && !stream_blocked && stream_has_frame && opening_cinema.playing,
        .vehicle = source_player_key,
        .gear = source_player_view.gear_slot,
        /* Transmission is performance category 3, three bits per category. */
        .transmission_level = source_player_performance ? (source_player_recipe>>9)&7u : 0,
        .rpm = source_player_view.rpm,
        .throttle = source_player_view.engine_throttle,
        .scene_time = opening_cinema.elapsed,
#endif
    };
#ifdef NFS_STREAMED_WORLD
    /* Drain every frame, including transitions, so an old impulse cannot
       replay when the next world or race becomes ready. */
    frame.escaped = patrol_escaped;
    frame.busted = patrol_busted;
    patrol_escaped = patrol_busted = false;
    MwImpactContact contact;
    bool struck=source_player && mw_driving_app_take_impact(source_player,&contact);
    if (frame.driving) {
        frame.pursuit = pursuit_audio_input(car, height);
        if (patrol_active()) {
            frame.engaging_block = patrol.hit_block;
            frame.patrol_closing = patrol.closing;
            float forward_x=sinf(car->heading), forward_z=cosf(car->heading);
            for (unsigned i = 0; i < MW_PATROL_TOTAL; ++i) {
                const MwPursuitCar *cop = &patrol.cars.actors[i];
                if (!cop->active || cop->released) continue;
                float dx = car->x - cop->motion.x, dz = car->z - cop->motion.z;
                float dy = height - cop->height;
                float d2 = dx*dx + dz*dz + dy*dy;
                float ahead = -dx*forward_x - dz*forward_z;
                if (i<MW_PATROL_UNITS) {
                    frame.patrol_visible |= patrol.visible[i] && d2<150*150;
                    frame.patrol_ahead |= ahead>0;
                } else if (fabsf(dy)<5) {
                    frame.roadblock |= ahead>=-3 && d2<150*150;
                    frame.passed_block |= ahead < -3 && d2<35*35;
                }
            }
        }
        memcpy(frame.wheel_slip,source_player_view.wheel_slip,sizeof frame.wheel_slip);
        /* Fold the four street cars into one stereo voice. The distance
           taper and pan law are native approximations, in world metres. */
        float right_x=cosf(car->heading), right_z=-sinf(car->heading);
        for (unsigned i=0;i<STREET_COUNT;i++) {
            const MwTrafficCar *actor=street_cars+i;
            if (!actor->active) continue;
            float dx=actor->position[2]-road.origin[0]-car->x;
            float dz=actor->position[0]-road.origin[2]-car->z;
            float dy=actor->position[1]-road.origin[1]-height;
            float d2=dx*dx+dy*dy+dz*dz;
            if (!(d2<80.f*80.f)) continue;
            float d=sqrtf(d2), falloff=1.f-d/80.f;
            float pan=(dx*right_x+dz*right_z)/fmaxf(d,3.f);
            frame.traffic_left+=.1f*falloff*falloff*(1-pan);
            frame.traffic_right+=.1f*falloff*falloff*(1+pan);
        }
        frame.world_x = car->x + road.origin[0];
        frame.world_y = -(car->z + road.origin[2]);
        frame.speed_mps = source_player_view.absolute_speed;
        frame.nitrous = source_player_view.nos_engaged;
        frame.airborne = !source_player_view.contacts;
        if (struck && frame.player_ready) {
            frame.impact = true;
            frame.impact_car = contact.car;
            frame.impact_side = contact.side;
            frame.impact_magnitude = contact.magnitude;
            frame.pursuit.crash = true;
        }
        frame.dt = frame.player_ready ? dt : 0;
        patrol.hit_cop = patrol.hit_block = false;
    }
#endif
    return rockport_audio_update(frame);
}
static bool scripted_opening(void)
{
    MwCareerStage stage;
    return career_playing&&career.phase==MW_CAREER_RACING&&mw_career_stage(&career_pack,career.step,&stage)&&stage.flags!=0;
}
static MwPursuitProgress patrol_score;
static bool patrol_scoring;
static unsigned char *police_data;
static size_t police_bytes;
static C3D_Tex police_texture;
static bool police_ready;
static C3D_Tex gauge_texture;
static bool gauge_ready;
static void draw_driving_hud(C3D_RenderTarget *display,float speed)
{
#ifdef NFS_STREAMED_WORLD
    if (stream_blocked || !stream_has_frame) return;
#endif
    MwUiModel hud={.mode=MW_UI_DRIVE,.speed_mps=speed,.imperial=options.imperial,.assets=ui_assets};
#ifdef NFS_STREAMED_WORLD
    if(source_player_pose_ready){
        hud.gauge=gauge_data;hud.rpm=source_player_view.rpm;hud.max_rpm=source_player_view.max_rpm;
        hud.redline=source_player_view.redline;hud.gear_slot=source_player_view.gear_slot;
    }
#endif
    if(gauge_ready&&mw_ui_top_gauge(gauge_texture.data,gauge_texture.size,&hud)){
        C3D_TexFlush(&gauge_texture);
        Tex3DS_SubTexture sub={.width=88,.height=88,.top=1,.right=88.f/128,.bottom=1-88.f/128};
        C2D_Image image={.tex=&gauge_texture,.subtex=&sub};
        C3D_LightEnvBind(NULL);C3D_TexEnvBufUpdate(C3D_Both,0);mw_color_grade_apply(false);
        C2D_Prepare();C2D_SceneBegin(display);
        C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_AlphaTest(false,GPU_ALWAYS,0);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
        C2D_DrawImageAt(image,306,146,0,NULL,1,1);C2D_Flush();
    }
    bool scripted=opening_actors.running&&opening_actors.pursuit.pursuit_active;
    if(police_ready&&(patrol_active()||scripted)){
        const MwPursuitOwner *owner=&patrol.state.owner;
        MwPoliceHud h={.elapsed=patrol.elapsed,.pressure=owner->pursuit_meter*2,
            .arrest=patrol.state.busted_timer*.2f,
            .cooldown=patrol.state.phase==MW_PATROL_COOLDOWN};
        if(!scripted){
            h.damaged=patrol.damaged;
            h.taken_out=patrol.taken_out;
        }
        h.escape=h.cooldown?1-owner->cooldown_remaining/fmaxf(1,owner->cooldown_required-7):
            patrol.seen?0:owner->time_since_seen/7;
        for(unsigned i=0;i<(scripted?MW_PURSUIT_COPS:MW_PATROL_TOTAL);i++){
            const MwPursuitCar *unit=scripted?opening_actors.pursuit.actors+i:patrol.cars.actors+i;
            if(unit->active)h.units++;
        }
        if(mw_ui_top_police(police_texture.data,police_texture.size,police_data,police_bytes,&h)){
            C3D_TexFlush(&police_texture);
            Tex3DS_SubTexture sub={.width=160,.height=64,.top=1,.right=160.f/256,.bottom=0};
            C2D_Image image={.tex=&police_texture,.subtex=&sub};
            /* HUD_SingleRace groups 83, 97 and 118 fade in over 300 ticks. */
            C2D_ImageTint fade;
            C2D_AlphaImageTint(&fade,scripted?1.f:fminf(1,patrol.elapsed*4));
            C2D_DrawImageAt(image,120,176,0,&fade,1,1);C2D_Flush();
        }
    }
    rockport_countdown_draw(display, &playable_race, race_clock_us);
}
static bool initialize(void)
{
    snprintf(error,sizeof(error),"GPU initialization failed");
    #ifdef NFS_STREAMED_WORLD
    /* Cinematic views can submit over four thousand source material runs.
       The former 1MiB buffer overflowed inside GPUCMD_AddInternal before the
       completed map could be presented. Keep the full frame bounded at 4MiB. */
    if (!C3D_Init(4*1024*1024)) return false;
#else
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)) return false;
#endif
    gpu_ready=true;
    target=C3D_RenderTargetCreate(240,400,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8);
#if defined(NFS_ORIGINAL_VISUAL_REFERENCE) || defined(NFS_ORIGINAL_VISUAL_GPU)
#ifdef NFS_VISUAL_FAST
    if(!C3D_TexInitVRAM(&visual_scene_texture,256,512,GPU_RGBA8))return false;
    visual_scene_texture_ready=true;
    C3D_TexSetFilter(&visual_scene_texture,GPU_NEAREST,GPU_NEAREST);
    C3D_TexSetWrap(&visual_scene_texture,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    visual_scene_target=C3D_RenderTargetCreateFromTex(&visual_scene_texture,GPU_TEXFACE_2D,0,GPU_RB_DEPTH24_STENCIL8);
    if(!mw_visual_reference_open_profile(&visual_reference,ROOT "visual-looks.nvl"))return false;
#else
    visual_scene_target=C3D_RenderTargetCreate(240,400,GPU_RB_RGBA8,GPU_RB_DEPTH24_STENCIL8);
    if(!mw_visual_reference_open(&visual_reference,ROOT "visual-looks.nvl"))return false;
#endif
    if(!visual_scene_target)return false;
    if(!mw_visual_treatment_open(&visual_treatment,&visual_reference.constants,visual_reference.black,visual_reference.colour))return false;
#endif
    if (!target) return false;
    C3D_RenderTargetSetOutput(target,GFX_TOP,GFX_LEFT,TRANSFER_FLAGS);
    shader=DVLB_ParseFile((u32*)rockport_vshader_shbin,rockport_vshader_shbin_size);
    if (!shader || !shader->numDVLE || R_FAILED(shaderProgramInit(&program))) return false;
    program_ready=true;
    if (R_FAILED(shaderProgramSetVsh(&program,&shader->DVLE[0]))) return false;
    C3D_BindProgram(&program);
    projection_loc=shaderInstanceGetUniformLocation(program.vertexShader,"projection");
    model_loc=shaderInstanceGetUniformLocation(program.vertexShader,"modelView");
    lighting_loc=shaderInstanceGetUniformLocation(program.vertexShader,"lighting");
    if (projection_loc<0 || model_loc<0 || lighting_loc<0) return false;
    world_shader=DVLB_ParseFile((u32*)world_vshader_shbin,world_vshader_shbin_size);
    if (!world_shader || !world_shader->numDVLE || R_FAILED(shaderProgramInit(&world_program))) return false;
    world_program_ready=true;
    if (R_FAILED(shaderProgramSetVsh(&world_program,&world_shader->DVLE[0]))) return false;
    world_projection_loc=shaderInstanceGetUniformLocation(world_program.vertexShader,"projection");
    world_model_loc=shaderInstanceGetUniformLocation(world_program.vertexShader,"modelView");
    if (world_projection_loc<0 || world_model_loc<0) return false;
    AttrInfo_Init(&car_attributes);
    AttrInfo_AddLoader(&car_attributes,0,GPU_FLOAT,3);AttrInfo_AddLoader(&car_attributes,1,GPU_FLOAT,3);AttrInfo_AddLoader(&car_attributes,2,GPU_FLOAT,2);AttrInfo_AddLoader(&car_attributes,3,GPU_FLOAT,4);
    AttrInfo_Init(&world_attributes);
    AttrInfo_AddLoader(&world_attributes,0,GPU_FLOAT,3);AttrInfo_AddLoader(&world_attributes,1,GPU_FLOAT,2);AttrInfo_AddLoader(&world_attributes,2,GPU_FLOAT,4);
    #ifdef NFS_STREAMED_WORLD
    if (!load_mesh(&body,"body.nfm","car-textures")) return false;
#else
    if (!load_mesh(&world,"world.nfm","world-textures") || !load_mesh(&body,"body.nfm","car-textures")) return false;
#endif
    load_lamps(&body,"BMWM3GTRE46");
    snprintf(error,sizeof(error),"Cannot read/validate road.nrd");
    size_t size;uint8_t *raw=read_file(ROOT "road.nrd",&size);
    if (!raw) return false;
    bool ok=road_decode(raw,size,&road);free(raw);if (!ok) return false;
    static const char *sky_names[]={"sky/sky-blue.nfm","sky/sky-clouds.nfm"};
    static const char *sky_origins[]={ROOT "sky/sky-blue.origin",ROOT "sky/sky-clouds.origin"};
    for(unsigned layer=0;layer<2;layer++){
        if(!load_mesh(sky_layers+layer,sky_names[layer],"sky/textures")||
           !load_mesh_origin(sky_layers+layer,sky_origins[layer],100000))return false;
    }
    original_bmw_extent=road.car_half_extent;
    if(!load_vehicle_origin(&body,ROOT "body.origin")||!load_frontend_stance(&body,ROOT,0x4e085fb3)){snprintf(error,sizeof(error),"Invalid original vehicle origin");return false;}
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
    if(!mw_player_shadow_open(&player_shadow,ROOT)||!mw_player_shadow_model(&player_shadow,"BMWM3GTRE46",body.asset_crc)){
        snprintf(error,sizeof(error),"Cannot load original player shadow assets");return false;
    }
#ifdef NFS_ORIGINAL_PROJECTED_SHADOW
    if(!mw_player_projected_shadow_open(&player_projected_shadow,ROOT)){
        snprintf(error,sizeof(error),"Cannot load original projected shadow assets");return false;
    }
#endif
#endif
    snprintf(error,sizeof(error),"Cannot read/validate wheels.nwa");
    raw=read_file(ROOT "wheels.nwa",&size);if (!raw) return false;
    ok=wheel_rig_decode(raw,size,body.scene.batch_count,body.asset_crc,&wheel_rig);free(raw);
    if (!ok) return false;
    snprintf(error,sizeof(error),"Cannot initialize road map");
    if (!road_map_init(&road,&navigation)) return false;
    /* Optional during development; present but unreadable/corrupt is an error. */
    struct stat art_info;
    if (!stat(ROOT "ui.nui",&art_info)) {
        raw=read_file(ROOT "ui.nui",&size);
        if (raw) { ui_assets=mw_ui_assets_decode(raw,size);free(raw); }
        if (!ui_assets) { snprintf(error,sizeof(error),"Invalid/unreadable ui.nui artwork pack");return false; }
    } else if (errno!=ENOENT) {
        snprintf(error,sizeof(error),"Cannot inspect ui.nui artwork pack");return false;
    }
    police_data=read_file(ROOT "police.nph",&police_bytes);
    gauge_data=read_file(ROOT "gauge.ngd",&size);
    if(gauge_data&&!mw_ui_gauge_valid(gauge_data,size)){free(gauge_data);gauge_data=NULL;}
    struct stat event_info;
    if(!stat(ROOT "events.nre",&event_info)){
        event_catalog_bytes=read_file(ROOT "events.nre",&size);
        if(!event_catalog_bytes||!mw_event_catalog_open(&event_catalog,event_catalog_bytes,size)||
           !mw_race_session_courses(&event_catalog,true,quick_event_keys,512,&quick_event_count)){
            snprintf(error,sizeof(error),"Invalid/unreadable events.nre");return false;
        }
    }else if(errno!=ENOENT){snprintf(error,sizeof(error),"Cannot inspect events.nre");return false;}
    free_roam_bytes=read_file(ROOT "free-roam.nfd",&size);
    if(!free_roam_bytes||!mw_free_roam_open(&free_roam,free_roam_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate free-roam.nfd");return false;}
    live_map_bytes=read_file(ROOT "minimap.nmm",&size);
    if(live_map_bytes&&!live_map_open(&live_map,live_map_bytes,size)){
        free(live_map_bytes);live_map_bytes=NULL;
    }
    if(live_map.heat_profile)(void)mw_pursuit_owner_pack_open(&heat_profiles,live_map.heat_profile,2896);
    destination_icon_bytes=read_file(ROOT "destination-icons.nfi",&size);
    if(!destination_icon_bytes||!mw_destination_icons_open(&destination_icons,destination_icon_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate destination-icons.nfi");return false;}
    for(unsigned i=0;i<5;i++){
        char mesh_path[96],texture_path[96],origin_path[160];
        snprintf(mesh_path,sizeof(mesh_path),"destination-markers/ICON_%02u/platform.nfm",destination_icon_types[i]);
        snprintf(texture_path,sizeof(texture_path),"destination-markers/ICON_%02u/textures",destination_icon_types[i]);
        snprintf(origin_path,sizeof(origin_path),ROOT "destination-markers/ICON_%02u/marker.origin",destination_icon_types[i]);
        if(!load_mesh(destination_meshes+i,mesh_path,texture_path)||!load_vehicle_origin(destination_meshes+i,origin_path))return false;
    }
    menu_icon_bytes=read_file(ROOT "menu-icons.nmi",&size);
    if(!menu_icon_bytes||!mw_menu_icons_open(&menu_icons,menu_icon_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate menu-icons.nmi");return false;}
    vehicle_catalog_bytes=read_file(ROOT "cars/catalog.nvc",&size);
    if(!vehicle_catalog_bytes||!mw_vehicle_catalog_open(&vehicle_catalog,vehicle_catalog_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate cars/catalog.nvc");return false;}
    for(uint32_t i=0;i<vehicle_catalog.count;i++){
        MwVehicleSpec spec;
        if(mw_vehicle_catalog_get(&vehicle_catalog,i,&spec)&&(spec.frontend_key||spec.player_usable)&&strcmp(spec.id,"BMWM3GTRE46"))browser_indices[browser_count++]=(uint16_t)i;
    }
    career_pack_bytes=read_file(ROOT "opening-career.nfc",&size);
    if(!career_pack_bytes||!mw_career_pack_open(&career_pack,career_pack_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate opening-career.nfc");return false;}
    career_progression_bytes=read_file(ROOT "career-progression.ncp",&size);
    if(!career_progression_bytes||!mw_career_progression_open(&career_progression,career_progression_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate career-progression.ncp");return false;}
    career_rewards_bytes=read_file(ROOT "career-rewards.nrp",&size);
    if(!career_rewards_bytes||!mw_career_rewards_pack_open(&career_rewards,career_rewards_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate career-rewards.nrp");return false;}
    career_rivals_bytes=read_file(ROOT "career-rivals.ncb",&size);
    if(!career_rivals_bytes||!mw_career_rivals_open(&career_rivals,career_rivals_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate career-rivals.ncb");return false;}
    career_series_bytes=read_file(ROOT "career-series.nch",&size);
    if(!career_series_bytes||!mw_career_series_open(&career_series,career_series_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate career-series.nch");return false;}
    shop_prices_bytes=read_file(ROOT "shop-prices.nsp",&size);
    if(!shop_prices_bytes||!mw_shop_prices_open(&shop_prices,shop_prices_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate shop-prices.nsp");return false;}
    shop_baseline_bytes=read_file(ROOT "shop-baseline.nsb",&size);
    if(!shop_baseline_bytes||!mw_shop_baseline_open(&shop_baseline,shop_baseline_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate shop-baseline.nsb");return false;}
    shop_awards_bytes=read_file(ROOT "shop-awards.nsa",&size);
    if(!shop_awards_bytes||!mw_shop_awards_open(&shop_awards,shop_awards_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate shop-awards.nsa");return false;}
    upgrade_parts_bytes=read_file(ROOT "upgrade-parts.nup",&size);
    if(!upgrade_parts_bytes||!mw_upgrade_parts_open(&upgrade_parts,upgrade_parts_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate upgrade-parts.nup");return false;}
    performance_bank_bytes=read_file(ROOT "performance-bank.npb",&size);
    if(!performance_bank_bytes||!mw_performance_bank_open(&performance_bank,performance_bank_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate performance-bank.npb");return false;}
    career_sources=(MwCareerProfileSources){.garage={&career_pack,&vehicle_catalog,&career_rewards},.progression=&career_progression,.series=&career_series,.rivals=&career_rivals,.baseline=&shop_baseline,.awards=&shop_awards,.prices=&shop_prices,.upgrade_parts=&upgrade_parts,.performance=&performance_bank};
    frontend_scene_bytes=read_file(ROOT "frontend-scene.nfp",&size);
    if(!frontend_scene_bytes||!mw_frontend_scene_open(&frontend_scene,frontend_scene_bytes,size)){snprintf(error,sizeof(error),"Invalid frontend-scene.nfp");return false;}
    /* Optional for existing installations: the source static cameras remain
     * available without this newly converted attribute pack. Invalid present
     * data must be reported rather than used as a camera state. */
    frontend_camera_bytes=read_file(ROOT "frontend-camera.nfa",&size);
    if(frontend_camera_bytes&&!mw_frontend_camera_open(&frontend_camera_pack,frontend_camera_bytes,size)){
        snprintf(error,sizeof(error),"Invalid frontend-camera.nfa");return false;
    }
    camera_asset_bytes=read_file(ROOT "camera.ncp",&size);
    if(!camera_asset_bytes||!mw_chase_asset_open(&camera_asset,camera_asset_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate camera.ncp");return false;}
    if(!mw_opening_cinema_open(&opening_cinema,ROOT "opening-nis.nni",ROOT "opening-nis-actors.nna",ROOT "opening-nis-actions.nac")){
        snprintf(error,sizeof(error),"Cannot validate opening NIS packs");return false;
    }
    nis_vehicle_plan_bytes=read_file(ROOT "opening-nis-vehicles.nvb",&size);
    if(!nis_vehicle_plan_bytes||!mw_nis_vehicle_plan_open(&nis_vehicle_plan,nis_vehicle_plan_bytes,size)){
        snprintf(error,sizeof(error),"Cannot validate opening-nis-vehicles.nvb");return false;
    }
    opponent_pack_bytes=read_file(ROOT "opponents.nro",&size);
    if(!opponent_pack_bytes||!mw_race_ai_pack_open(&opponent_pack,opponent_pack_bytes,size)){snprintf(error,sizeof(error),"Cannot validate opponents.nro");return false;}
    opponent_pool_bytes=read_file(ROOT "opponent-performance.nrs",&size);
    if(!opponent_pool_bytes||!mw_opponent_pool_open(&opponent_pool,opponent_pool_bytes,size)){snprintf(error,sizeof(error),"Cannot validate opponent-performance.nrs");return false;}
    ai_potential_bytes=read_file(ROOT "ai-race-potentials.nap",&size);
    if(!ai_potential_bytes||!mw_ai_race_potential_pack_open(&ai_potential_pack,ai_potential_bytes,size)){snprintf(error,sizeof(error),"Cannot validate ai-race-potentials.nap");return false;}
    race_knockout_bytes=read_file(ROOT "knockout.nkp",&size);
    if(!race_knockout_bytes||!mw_race_knockout_pack_open(&race_knockout_pack,race_knockout_bytes,size)){snprintf(error,sizeof(error),"Cannot validate race-knockout.nkp");return false;}
    pursuit_pack_bytes=read_file(ROOT "pursuit.npp",&size);
    if(!pursuit_pack_bytes||!mw_pursuit_pack_open(&pursuit_pack,pursuit_pack_bytes,size)){snprintf(error,sizeof(error),"Cannot validate pursuit.npp");return false;}
    traffic_world_bytes=read_file(ROOT "road-network.mwt",&size);
    if(!traffic_world_bytes||!mw_traffic_open(&traffic_world,traffic_world_bytes,size)){snprintf(error,sizeof(error),"Cannot read/validate road-network.mwt");return false;}
    MwVehicleSpec traffic_spec;
    if(!mw_vehicle_catalog_find_id(&vehicle_catalog,"TRAFHA",&traffic_spec)||!load_catalog_vehicle(&traffic_body,&traffic_rig,&traffic_spec))return false;
    traffic_half_extent=traffic_spec.half_extent;
    for(uint32_t i=0;i<traffic_body.gpu_vertex_count;i++)traffic_ground_offset=fmaxf(traffic_ground_offset,-traffic_body.vertices[i].position[1]*traffic_half_extent);
    for (uint32_t i=0;i<body.gpu_vertex_count;++i)
        car_ground_offset=fmaxf(car_ground_offset,-body.vertices[i].position[1]*road.car_half_extent);
#ifdef NFS_STREAMED_WORLD
    snprintf(error,sizeof(error),"Cannot read/validate exploration.nws");
    world_state_bytes=read_file(ROOT "exploration.nws",&size);
    world_state_bytes_size=size;
    if(!world_state_bytes||!mw_world_state_open(&world_state,world_state_bytes,size)||world_state.bin!=1)return false;
    if(memcmp(free_roam.data+32,world_state.data+96,32)||(event_catalog.data&&memcmp(event_catalog.data+64,world_state.data+96,32))){snprintf(error,sizeof(error),"Free-roam gameplay source differs");return false;}
    snprintf(error,sizeof(error),"Cannot read/validate world.mwp archive");
    if (mw_scene_pack_open(&scene_pack,ROOT "world.mwp",2*1024*1024)!=MW_SCENE_PACK_OK) return false;
    StreamedWorldConfig stream_config={.read_asset=streamed_world_pack_read,.read_context=&scene_pack,
        .metadata_path=ROOT "world-streaming.bin",.normal_bytes=12*1024*1024,
        .linear_bytes=20*1024*1024,.scratch_bytes=4*1024*1024,.cache_entries=2048,
        .object_capacity=4096,.run_capacity=32768,.render_scale=road.scale,
        .lod_mode=STREAMED_WORLD_SOURCE_LOD_COMPONENTS,.alpha_reference=40,
        .comparison_zero_transparent_rgb=false,
        .boot_global_provider_bank=true,.original_missing_texture_hash=0x66994f4a,
        .instance_state=mw_world_state_instance,.instance_state_context=&world_state};
    StreamedWorldResult stream_result=streamed_world_create(&stream_config,&stream_world);
    if (stream_result!=STREAMED_WORLD_OK) {
        snprintf(error,sizeof(error),"Cannot initialize streamed map (%d)",(int)stream_result);return false;
    }
    snprintf(error,sizeof(error),"Cannot read/validate original world.nwc collision");
    if (world_collision_runtime_open(&collision_world,ROOT "world.nwc",collision_arena,sizeof(collision_arena))) return false;
    if(!mw_world_state_source_matches(&world_state,collision_world.source_sha256)||
       world_collision_runtime_bind_groups(&collision_world,mw_world_state_group,&world_state)){snprintf(error,sizeof(error),"Collision activation source differs");return false;}
    raw=read_file(ROOT "world-streaming.bin",&size);
    bool same_source=raw && size>=96 && !memcmp(raw+64,collision_world.source_sha256,32) &&
        !memcmp(raw+64,scene_pack.source_sha256,32);
    free(raw);
    if (!same_source) { snprintf(error,sizeof(error),"Map/collision source identity mismatch");return false; }
#endif
    snprintf(error,sizeof(error),"Cannot initialize bottom-screen presentation");
    if (!C2D_Init(16)) return false;
    ui_gpu_ready=true;
    police_ready=C3D_TexInit(&police_texture,256,64,GPU_RGBA8);
    if(!police_ready)return false;
    C3D_TexSetFilter(&police_texture,GPU_NEAREST,GPU_NEAREST);
    gauge_ready=C3D_TexInit(&gauge_texture,128,128,GPU_RGBA8);
    if(!gauge_ready)return false;
    C3D_TexSetFilter(&gauge_texture,GPU_NEAREST,GPU_NEAREST);
    (void)rockport_countdown_init(ui_assets, rockport_bottom_scratch());

    snprintf(error,sizeof(error),"Cannot load frontend-top.nut");
    frontend_art_bytes=read_file(ROOT "frontend-top.nut",&size);
    if(!frontend_art_bytes||!mw_frontend_top_open(&frontend_art,frontend_art_bytes,size)||!C3D_TexInit(&frontend_texture,512,256,GPU_RGBA8))return false;
    frontend_texture_ready=true;C3D_TexSetFilter(&frontend_texture,GPU_NEAREST,GPU_NEAREST);C3D_TexSetWrap(&frontend_texture,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    if(!C3D_TexInit(&frontend_logo_texture,256,64,GPU_RGBA8))return false;
    frontend_logo_ready=true;
    static const unsigned morton[8]={0,1,4,5,16,17,20,21};unsigned char *logo=frontend_logo_texture.data;
    for(unsigned y=0;y<64;y++)for(unsigned x=0;x<256;x++){
        const unsigned char *source=frontend_art.logo+(y*256+x)*4;
        unsigned at=(((y/8)*32+x/8)*64+morton[x&7]+2*morton[y&7])*4;
        logo[at]=source[3];logo[at+1]=source[2];logo[at+2]=source[1];logo[at+3]=source[0];
    }
    C3D_TexFlush(&frontend_logo_texture);C3D_TexSetFilter(&frontend_logo_texture,GPU_LINEAR,GPU_LINEAR);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaTest(true,GPU_GREATER,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
    C3D_TexEnv *env=C3D_GetTexEnv(0);C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR,0);C3D_TexEnvFunc(env,C3D_Both,GPU_MODULATE);
    original_title=mw_frontend_original_open(ROOT "frontend-original");
    original_title_enabled=original_title!=NULL;
    original_title_available=original_title_enabled;
    original_main_available=original_title_available;original_alias_available=original_title_available;original_list_available=original_title_available;original_card_available=original_title_available;
    error[0]=0;return true;
}
#ifndef NFS_STREAMED_WORLD
static void draw_world_run(Mesh *mesh,unsigned first,unsigned count,unsigned texture,int *last_additive,unsigned *last_texture)
{
    int additive=!!(mesh->scene.textures[texture].flags&4);
    if (additive!=*last_additive) {
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,additive?GPU_ONE:GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
        *last_additive=additive;
    }
    if (texture!=*last_texture) { C3D_TexBind(0,&mesh->textures[texture]);*last_texture=texture; }
    if (mesh->indices) C3D_DrawElements(GPU_TRIANGLES,(int)count,C3D_UNSIGNED_SHORT,mesh->indices+first);
    else C3D_DrawArrays(GPU_TRIANGLES,first,count);
    world_triangles_drawn+=count/3;++world_draw_calls;
}
static void draw_mesh(Mesh *mesh,const C3D_Mtx *model,const WorldFrustum *frustum)
{
    C3D_BindProgram(&world_program);C3D_SetAttrInfo(&world_attributes);
    int last_additive=-1;
    unsigned last_texture=NFS_MAX_TEXTURES;world_triangles_drawn=0;world_draw_calls=0;
    C3D_SetBufInfo(&mesh->buffer);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,world_projection_loc,&world_projection);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,world_model_loc,model);
    for (unsigned pass=0;pass<2;++pass) {
        C3D_DepthTest(true,GPU_GREATER,pass?GPU_WRITE_COLOR:GPU_WRITE_ALL);
        unsigned first=0,count=0,texture=0;
        for (uint32_t i=0;i<mesh->scene.batch_count;++i) {
            NfsBatch *b=&mesh->scene.batches[i];
            bool transparent=mesh->scene.textures[b->texture].flags&1;
            if (transparent!=(bool)pass) continue;
            if (frustum && !world_visible(frustum,&mesh->bounds[i])) continue;
            if (count && (texture!=b->texture || first+count!=b->first)) {
                draw_world_run(mesh,first,count,texture,&last_additive,&last_texture);count=0;
            }
            if (!count) { first=b->first;texture=b->texture; }
            count+=b->count;
        }
        if (count) draw_world_run(mesh,first,count,texture,&last_additive,&last_texture);
    }
}
#endif
static void draw_vehicle(Mesh *mesh,const WheelRig *rig,const C3D_Mtx *parent,const WheelMotion *motion,float steering,const float *frontend_positions)
{
    C3D_BindProgram(&program);C3D_SetAttrInfo(&car_attributes);
    C3D_AlphaTest(true,GPU_GREATER,0);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
    C3D_Mtx models[5];models[0]=*parent;
    for (unsigned i=0;i<4;++i) {
        const Wheel *wheel=&rig->wheels[i];const float *p=wheel->pivot;
        C3D_Mtx local;Mtx_Identity(&local);
        float target[3]={p[0],p[1],p[2]};
        if(frontend_positions){
            /* Older fitted rigs iterate side then axle; the original ecar
               providers iterate axle then side. Bind by real front/side,
               then translate FROM the rig's actual existing art pivot. */
            unsigned slot=wheel->front?0:2;
            float source_y=-(p[2]*mesh->source_extent+mesh->source_center[2]);
            if(fabsf(frontend_positions[slot*3+1]-source_y)>fabsf(frontend_positions[(slot+1)*3+1]-source_y))slot++;
            target[0]=(frontend_positions[slot*3]-mesh->source_center[0])/mesh->source_extent;
            target[1]=(frontend_positions[slot*3+2]-mesh->source_center[1])/mesh->source_extent;
            target[2]=(-frontend_positions[slot*3+1]-mesh->source_center[2])/mesh->source_extent;
        }
        Mtx_Translate(&local,target[0],target[1],target[2],true);
        if (wheel->front) Mtx_RotateY(&local,steering,true);
        Mtx_RotateZ(&local,motion->angle[i],true);
        Mtx_Translate(&local,-p[0],-p[1],-p[2],true);
        Mtx_Multiply(&models[i+1],parent,&local);
    }
    bool wheel_cutout=false;
    unsigned lighting_mode=0;
    C3D_SetBufInfo(&mesh->buffer);
    for (unsigned pass=0;pass<2;++pass) {
        C3D_DepthTest(true,GPU_GREATER,pass?GPU_WRITE_COLOR:GPU_WRITE_ALL);
        unsigned current=5;
        for (uint32_t i=0;i<mesh->scene.batch_count;++i) {
            NfsBatch *b=&mesh->scene.batches[i];
            unsigned group=rig->groups[i];
            /* Rim alpha masks the openings between spokes. Keep the solid
               pixels in the depth buffer before drawing rotors and glass. */
            bool masked=mesh->scene.textures[b->texture].flags&1;
            if ((masked && !group)!=(bool)pass) continue;
            bool cutout=group && masked;
            if(cutout!=wheel_cutout){
                C3D_AlphaTest(true,GPU_GREATER,cutout?127:0);
                wheel_cutout=cutout;
            }
            if (group!=current) { C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,model_loc,&models[group]);current=group; }
            unsigned slot=lamp_slot(mesh->scene.textures[b->texture].key,motion->braking);
            bool active=(mesh->lamp_mask&(1u<<slot))!=0;
            /* The 911 GT2 and COPGHOST share identical on/off pixels. */
            unsigned mode=lamp_lighting(slot,active);
            if(mode!=lighting_mode){
                float ambient=mode==LAMP_BRIGHT?1.f:mode==LAMP_DIM?.65f:.5f;
                C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,ambient,mode?0.f:.5f,0,0);
                lighting_mode=mode;
            }
            C3D_TexBind(0,active?&mesh->lamps[slot]:&mesh->textures[b->texture]);
            if(mesh->indices)C3D_DrawElements(GPU_TRIANGLES,(int)b->count,C3D_UNSIGNED_SHORT,mesh->indices+b->first);
            else C3D_DrawArrays(GPU_TRIANGLES,b->first,b->count);
        }
    }
    if(wheel_cutout)C3D_AlphaTest(true,GPU_GREATER,0);
    if(lighting_mode)C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,.5f,.5f,0,0);
}
static void draw_car(const C3D_Mtx *parent,const WheelMotion *motion,float steering,bool frontend)
{draw_vehicle(&body,&wheel_rig,parent,motion,steering,frontend?body.frontend_positions:NULL);}

static void draw_destination_markers(const C3D_Mtx *view)
{
    if(race_active())return;
    C3D_BindProgram(&program);C3D_SetAttrInfo(&car_attributes);
    C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,1,0,0,0);
    C3D_AlphaTest(true,GPU_GREATER,0);
    for(uint32_t i=0;i<free_roam.count;i++){
        MwDestination d;if(!mw_free_roam_get(&free_roam,i,&d)||!destination_available(NULL,&d))continue;
        unsigned slot;
        if(d.kind>=MW_DEST_SAFEHOUSE&&d.kind<=MW_DEST_CARLOT)slot=d.kind-1;
        else {MwEventDefinition event;if(!mw_event_catalog_find(&event_catalog,d.event,&event)||event.original_type<0||event.original_type>1)continue;slot=3+(unsigned)event.original_type;}
        Mesh *mesh=destination_meshes+slot;
        if(!mesh->source_origin)continue;
        float x=d.position[0]-road.origin[0],y=d.position[2]-road.origin[1],z=-d.position[1]-road.origin[2];
        float dx=x-chase.eye[0],dy=y-chase.eye[1],dz=z-chase.eye[2];
        float far=DRIVE_FAR_WORLD+mesh->source_extent;
        if(dx*dx+dy*dy+dz*dz>far*far)continue;
        /* GTrigger supplies GIcon angle0; SetPosition constructs identity,
           yaw and source translation. Restore the exact centred art bounds.
           Particle emitters and material-scroll animation remain separate. */
        C3D_Mtx model,combined;Mtx_Identity(&model);
        Mtx_Translate(&model,(x+mesh->source_center[0])*road.scale,
            (y+mesh->source_center[1])*road.scale,(z+mesh->source_center[2])*road.scale,true);
        float extent=mesh->source_extent*road.scale;Mtx_Scale(&model,extent,extent,extent);
        Mtx_Multiply(&combined,view,&model);C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,model_loc,&combined);
        C3D_SetBufInfo(&mesh->buffer);
        for(unsigned pass=0;pass<2;pass++){
            C3D_DepthTest(true,GPU_GREATER,pass?GPU_WRITE_COLOR:GPU_WRITE_ALL);
            for(uint32_t b=0;b<mesh->scene.batch_count;b++){
                NfsBatch *batch=mesh->scene.batches+b;unsigned flags=mesh->scene.textures[batch->texture].flags;
                if(!!(flags&1)!=!!pass)continue;
                C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,(flags&4)?GPU_ONE:GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ZERO);
                C3D_TexBind(0,&mesh->textures[batch->texture]);
                if(mesh->indices)C3D_DrawElements(GPU_TRIANGLES,(int)batch->count,C3D_UNSIGNED_SHORT,mesh->indices+batch->first);
                else C3D_DrawArrays(GPU_TRIANGLES,batch->first,batch->count);
            }
        }
    }
}

static void draw_actor(ActorVisual *visual,const DriveState *car,float height,const WheelMotion *wheels,const C3D_Mtx *view)
{
    if(!visual->mesh.loaded)return;
    float dx=car->x-chase.eye[0],dz=car->z-chase.eye[2];
    float fx=chase.target[0]-chase.eye[0],fz=chase.target[2]-chase.eye[2];
    if(dx*dx+dz*dz>180.f*180.f||dx*fx+dz*fz < -8.f)return;
    C3D_Mtx model,combined;float scale=road.scale;
    Mtx_Identity(&model);Mtx_Translate(&model,car->x*scale,(height+visual->ground)*scale,car->z*scale,true);
    Mtx_RotateY(&model,car->heading-1.5707963f,true);
    Mtx_Scale(&model,visual->extent*scale,visual->extent*scale,visual->extent*scale);
    Mtx_Multiply(&combined,view,&model);draw_vehicle(&visual->mesh,&visual->rig,&combined,wheels,car->steering,NULL);
}
static bool draw_nis_actor(Mesh *mesh,const WheelRig *rig,const WheelMotion *wheels,uintptr_t actor,const C3D_Mtx *view)
{
    unsigned slot=0;while(slot<MW_OPENING_NIS_ACTORS&&opening_cinema.vehicles[slot].actor!=actor)slot++;
    if(slot>=MW_OPENING_NIS_ACTORS||!opening_cinema.resolved_vehicles[slot].present||!mesh->source_origin)return false;
    const float *m=opening_cinema.resolved_vehicles[slot].model_source;
    /* Geometry is normalized viewerXYZ; source row-vector transform is
       conjugated by viewer=(sourceX,sourceZ,-sourceY). Restore the real art
       bbox center before applying the actual body/model-origin transform. */
    static const unsigned axis[3]={0,2,1};static const float sign[3]={1,1,-1};
    C3D_Mtx model,combined;Mtx_Identity(&model);
    for(unsigned row=0;row<3;row++){
        float translation=sign[row]*m[12+axis[row]];
        for(unsigned col=0;col<3;col++){
            float rotation=sign[row]*sign[col]*m[axis[col]*4+axis[row]];
            model.r[row].c[3-col]=rotation*mesh->source_extent*road.scale;
            translation+=rotation*mesh->source_center[col];
        }
        model.r[row].w=(translation-road.origin[row])*road.scale;
    }
    Mtx_Multiply(&combined,view,&model);draw_vehicle(mesh,rig,&combined,wheels,0,NULL);return true;
}
static bool source_player_model(C3D_Mtx *model)
{
    if(!source_player_pose_ready||!body.source_origin)return false;
    const float *m=source_player_view.render_matrix_original;
    static const unsigned axis[3]={0,2,1};static const float sign[3]={1,1,-1};
    Mtx_Identity(model);
    for(unsigned row=0;row<3;row++){
        float translation=sign[row]*m[12+axis[row]];
        for(unsigned col=0;col<3;col++){
            float rotation=sign[row]*sign[col]*m[axis[col]*4+axis[row]];
            model->r[row].c[3-col]=rotation*body.source_extent*road.scale;
            translation+=rotation*body.source_center[col];
        }
        model->r[row].w=(translation-road.origin[row])*road.scale;
    }
    return true;
}
static void draw_sky(const C3D_Mtx *view,float fov)
{
    /* Original StuffSkyLayer follows the camera. Cancel only its translation;
       retain pitch, roll and yaw, then restore the actual exported art bounds.
       Sky never writes world depth and needs no per-frame assets or allocation. */
    C3D_Mtx rotation=*view;for(unsigned axis=0;axis<3;axis++)rotation.r[axis].w=0;
    C3D_BindProgram(&program);C3D_SetAttrInfo(&car_attributes);
    C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,1,0,0,0);
    C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
    C3D_AlphaTest(true,GPU_GREATER,0);
    for(unsigned layer=0;layer<2;layer++){
        Mesh *mesh=sky_layers+layer;if(!mesh->source_origin)continue;
        float factor=layer?1.f:1.1f,scale=road.scale*factor;
        float radius=fabsf(mesh->source_center[0])+fabsf(mesh->source_center[1])+fabsf(mesh->source_center[2])+1.732051f*mesh->source_extent;
        C3D_Mtx projection,model,combined;
        Mtx_PerspTilt(&projection,fov,C3D_AspectRatioTop,.15f*road.scale,(radius+1)*scale,false);
        Mtx_Identity(&model);
        Mtx_Translate(&model,mesh->source_center[0]*scale,mesh->source_center[1]*scale,mesh->source_center[2]*scale,true);
        Mtx_Scale(&model,mesh->source_extent*scale,mesh->source_extent*scale,mesh->source_extent*scale);
        Mtx_Multiply(&combined,&rotation,&model);
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,projection_loc,&projection);
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,model_loc,&combined);
        C3D_SetBufInfo(&mesh->buffer);
        for(uint32_t i=0;i<mesh->scene.batch_count;){
            NfsBatch *b=mesh->scene.batches+i;unsigned count=b->count;
            /* Merge only adjacent descriptors with the identical material.
               Keep the original primitive order: two draws per layer. */
            while(++i<mesh->scene.batch_count){
                NfsBatch *next=mesh->scene.batches+i;
                if(next->texture!=b->texture||next->first!=b->first+count)break;
                count+=next->count;
            }
            unsigned flags=mesh->scene.textures[b->texture].flags;
            C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,(flags&4)?GPU_ONE:GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
            C3D_TexBind(0,&mesh->textures[b->texture]);
            if(mesh->indices)C3D_DrawElements(GPU_TRIANGLES,(int)count,C3D_UNSIGNED_SHORT,mesh->indices+b->first);
            else C3D_DrawArrays(GPU_TRIANGLES,b->first,count);
        }
    }
    C3D_DepthTest(true,GPU_GREATER,GPU_WRITE_ALL);
}
static void render(Screen screen,const DriveState *car,float height,float rotation,
                   const WheelMotion *motion,float garage_steering,const RoadPose *pose)
{
    if(screen==MOVIE){mw_cinema_draw(&cinema,target);return;}
    C3D_RenderTargetClear(target,C3D_CLEAR_ALL,mw_color_grade_clear(screen==DRIVE||screen==NIS?0x718699ff:0x141414ff,piss_filter),0);
    C3D_FrameDrawOn(target);
#ifdef NFS_VISUAL_FAST
    if(target==visual_scene_target)C3D_SetViewport(0,0,240,400);
#endif
    if(screen!=DRIVE&&screen!=NIS&&frontend_texture_ready&&!frontend_platform.loaded){
        C2D_Prepare();C2D_SceneBegin(target);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_AlphaTest(false,GPU_ALWAYS,0);
        C2D_Image backdrop={.tex=&frontend_texture,.subtex=&frontend_subtexture};C2D_DrawImageAt(backdrop,0,0,0,NULL,1,1);C2D_Flush();
    }
    mw_color_grade_apply(piss_filter);C3D_CullFace(GPU_CULL_NONE);C3D_Mtx projection,model;
    C3D_BindProgram(&program);
    C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,.5f,.5f,0,0);
    if (screen==DRIVE||screen==NIS) {
        (void)height;float scale=road.scale;
        float camera_eye[3],camera_at[3];
        for (unsigned a=0;a<3;++a) { camera_eye[a]=chase.eye[a]*scale;camera_at[a]=chase.target[a]*scale; }
        C3D_FVec eye=FVec3_New(camera_eye[0],camera_eye[1],camera_eye[2]);
        C3D_FVec at=FVec3_New(camera_at[0],camera_at[1],camera_at[2]);
        C3D_FVec up=FVec3_New(camera_up[0],camera_up[1],camera_up[2]);
        C3D_Mtx view;Mtx_LookAt(&view,eye,at,up,false);
        float fov=C3D_AngleFromDegrees(chase.fov);
        float near_clip=screen==NIS&&nis_camera_ready?nis_near:.15f;
        Mtx_PerspTilt(&projection,fov,C3D_AspectRatioTop,near_clip*scale,DRIVE_FAR_WORLD*scale,false);
        world_projection=projection;
        draw_sky(&view,fov);
        /* World RGB already carries baked lighting. Keep inspection lighting
           for the car, whose legacy scene has white vertex colours. */
        C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,1,0,0,0);
#ifdef NFS_STREAMED_WORLD
        streamed_world_draw(stream_world,&world_program,world_projection_loc,world_model_loc,&projection);
        StreamedWorldStats stats={0};streamed_world_stats(stream_world,&stats);
        world_triangles_drawn=stats.triangles;world_draw_calls=stats.draw_runs;
#else
        WorldFrustum frustum;bool valid_view=world_frustum(&frustum,camera_eye,camera_at,fov,C3D_AspectRatioTop,near_clip*scale,DRIVE_FAR_WORLD*scale);
#ifdef NFS_DISABLE_WORLD_CULLING
        valid_view=false; /* Offline pixel-reference build only. */
#endif
        draw_mesh(&world,&view,valid_view?&frustum:NULL);
#endif
        C3D_BindProgram(&program);
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,projection_loc,&projection);
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
        if(screen==DRIVE&&source_player_pose_ready&&!source_player_spawn_pending){
#ifdef NFS_QA_SHADOW
            if(!(mw_shadow_diagnostic_mode&1u)){
#endif
            MwAmbientShadowRenderConfig config={.program=&program,.attributes=&car_attributes,
                .projection_location=projection_loc,.model_location=model_loc,.lighting_location=lighting_loc,
                .projection=&projection,.view=&view,.world_scale=road.scale};
            memcpy(config.viewer_origin,road.origin,sizeof(config.viewer_origin));
            config.eye_source[0]=chase.eye[0]+road.origin[0];
            config.eye_source[1]=-(chase.eye[2]+road.origin[2]);
            config.eye_source[2]=chase.eye[1]+road.origin[1];
            if(mw_player_shadow_draw(&player_shadow,source_player,&source_player_view,&config)){
#ifdef NFS_ORIGINAL_PROJECTED_SHADOW
                bool draw_projected=true;
#ifdef NFS_QA_SHADOW
                draw_projected=!(mw_shadow_diagnostic_mode&16u);
#endif
                if(draw_projected){
                    /* The admitted five starter scenes use KIT00 LOD_B, matching
                       the normal player RideInfo/CarRenderInfo default1. These
                       source CarTypeInfo records all have usage0. */
                    const MwPlayerProjectedShadowContext context={.lod=1,.part_lod=1,.usage=0};
                    (void)mw_player_projected_shadow_draw(&player_projected_shadow,&player_shadow,source_player,&source_player_view,&context,&config);
                }
#endif
            }
#ifdef NFS_QA_SHADOW
            }
#endif
        }
#endif
        C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,.5f,.5f,0,0);
        if(screen!=DRIVE||!source_player_model(&model)){
            Mtx_Identity(&model);
            Mtx_Translate(&model,(car->x+pose->normal[0]*car_ground_offset)*scale,
                          (pose->height+pose->normal[1]*car_ground_offset)*scale,
                          (car->z+pose->normal[2]*car_ground_offset)*scale,true);
            Mtx_RotateY(&model,car->heading-1.5707963f,true);
            Mtx_RotateZ(&model,pose->pitch,true);Mtx_RotateX(&model,pose->roll,true);
            Mtx_Scale(&model,road.car_half_extent*scale,road.car_half_extent*scale,road.car_half_extent*scale);
        }
        C3D_Mtx combined;Mtx_Multiply(&combined,&view,&model);
#ifdef NFS_QA_SHADOW
        if(!(mw_shadow_diagnostic_mode&2u))
#endif
        if(!(screen==DRIVE&&chase.source_bound&&chase.source.mode==CHASE_BUMPER)&&
           (screen!=NIS||!draw_nis_actor(&body,&wheel_rig,motion,(uintptr_t)car,&view)))
            draw_car(&combined,motion,car->steering,false);
        if(opening_actors.prepared){
            for(unsigned i=0;i<opening_actors.race.count;i++){
                const MwRaceAIActor *actor=opening_actors.race.actors+i;
                if(screen!=NIS||!draw_nis_actor(&opponent_visuals[i].mesh,&opponent_visuals[i].rig,&opponent_visuals[i].wheels,(uintptr_t)actor,&view))draw_actor(opponent_visuals+i,&actor->motion,actor->height,&opponent_visuals[i].wheels,&view);
            }
            for(unsigned i=0;i<MW_PURSUIT_COPS;i++){
                const MwPursuitCar *actor=opening_actors.pursuit.actors+i;
                if(screen==NIS)continue;
                if(actor->active)draw_actor(&police_visual,&actor->motion,actor->height,police_wheels+i,&view);
            }
        }
        if(screen==NIS)for(unsigned i=0;i<nis_special_count;i++){
            ActorVisual *v=nis_special_visuals+nis_special_visual_slot[i];
            (void)draw_nis_actor(&v->mesh,&v->rig,&v->wheels,(uintptr_t)(nis_bodies+8+i),&view);
        }
        if(screen==DRIVE)for(unsigned i=0;i<MW_PATROL_TOTAL;i++){
            const MwPursuitCar *cop=patrol.cars.actors+i;
            if(cop->active)draw_actor(&police_visual,&cop->motion,cop->height,patrol.wheels+i,&view);
        }
        /* One cached900-triangle source traffic mesh, shared by at most eight
           actors. Cull before model/uniform work; no per-actor asset loads. */
        for(unsigned i=0;i<STREET_COUNT;i++){
            const MwTrafficCar *actor=street_cars+i;if(!actor->active)continue;
            float x=actor->position[2]-road.origin[0],z=actor->position[0]-road.origin[2],y=actor->position[1]-road.origin[1];
            float dx=x-chase.eye[0],dz=z-chase.eye[2],fx=chase.target[0]-chase.eye[0],fz=chase.target[2]-chase.eye[2];
            if(dx*dx+dz*dz>140.f*140.f||dx*fx+dz*fz<0)continue;
            Mtx_Identity(&model);Mtx_Translate(&model,x*scale,(y+traffic_ground_offset)*scale,z*scale,true);
            Mtx_RotateY(&model,atan2f(actor->forward[2],actor->forward[0])-1.5707963f,true);
            Mtx_Scale(&model,traffic_half_extent*scale,traffic_half_extent*scale,traffic_half_extent*scale);
            Mtx_Multiply(&combined,&view,&model);draw_vehicle(&traffic_body,&traffic_rig,&combined,street_wheels+i,0,NULL);
        }
        if(screen==DRIVE)draw_destination_markers(&view);
    } else {
        C3D_Mtx environment;
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
        C3D_Mtx frontend_view,frontend_car_world;
#endif
        MwFrontendSceneCamera original_camera;MwFrontendScenePlacement placement;
        const char *camera_name=frontend_camera_name(screen);
        const unsigned garage_types[]={1,2,3,5};
        bool source_view=frontend_platform.loaded&&frontend_platform_id>=0&&frontend_platform_id<4&&
            mw_frontend_scene_camera(&frontend_scene,camera_name,&original_camera)&&
            mw_frontend_scene_placement(&frontend_scene,garage_types[frontend_platform_id],&placement);
        if(source_view){
            if(frontend_camera_ready)original_camera=frontend_camera_pose;
            C3D_FVec eye=FVec3_New(original_camera.eye[0],original_camera.eye[2],-original_camera.eye[1]);
            C3D_FVec at=FVec3_New(original_camera.target[0],original_camera.target[2],-original_camera.target[1]);
            C3D_FVec up=FVec3_New(original_camera.up[0],original_camera.up[2],-original_camera.up[1]);
            C3D_Mtx view,local;Mtx_LookAt(&view,eye,at,up,false);
            float scene_fov=C3D_AngleFromDegrees(original_camera.fov_degrees);
            draw_sky(&view,scene_fov);
            Mtx_PerspTilt(&projection,scene_fov,C3D_AspectRatioTop,.05f,DRIVE_FAR_WORLD,false);
            Mtx_Identity(&local);Mtx_Translate(&local,placement.geometry_position[0],placement.geometry_position[2],-placement.geometry_position[1],true);
            Mtx_RotateY(&local,C3D_AngleFromDegrees(placement.geometry_z_degrees),true);
            Mtx_Scale(&local,frontend_platform_scale,frontend_platform_scale,frontend_platform_scale);
            Mtx_Multiply(&environment,&view,&local);
            /* Original RenderingCar providers: source tire offsets/radii and
               FECompressions determine body height and each wheel translation. */
            float height=body.frontend_height;
            Mtx_Identity(&local);Mtx_Translate(&local,0,height,0,true);
            Mtx_RotateY(&local,C3D_AngleFromDegrees(placement.car_rotation_degrees[2])+(screen==GARAGE?rotation:0),true);
            Mtx_RotateZ(&local,-C3D_AngleFromDegrees(placement.car_rotation_degrees[1]),true);
            Mtx_RotateX(&local,C3D_AngleFromDegrees(placement.car_rotation_degrees[0]),true);
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
            frontend_view=view;frontend_car_world=local;
#endif
            Mtx_Translate(&local,body.source_center[0],body.source_center[1],body.source_center[2],true);
            Mtx_Scale(&local,road.car_half_extent,road.car_half_extent,road.car_half_extent);
            Mtx_Multiply(&model,&view,&local);
        }else{
            MwMenuCameraPose camera=menu_camera.current;
            Mtx_PerspTilt(&projection,C3D_AngleFromDegrees(camera.fov),C3D_AspectRatioTop,.1f,20,false);
            Mtx_Identity(&model);Mtx_Translate(&model,camera.x,camera.y,-camera.distance,true);Mtx_RotateX(&model,camera.pitch,true);Mtx_RotateY(&model,camera.yaw+(screen==GARAGE?rotation:0),true);Mtx_RotateZ(&model,camera.roll,true);
            environment=model;Mtx_Translate(&environment,0,-car_ground_offset/road.car_half_extent,0,true);
            float scale=frontend_platform_scale/road.car_half_extent;Mtx_Scale(&environment,scale,scale,scale);
        }
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,projection_loc,&projection);
        if(frontend_platform.loaded){
            C3D_SetAttrInfo(&car_attributes);C3D_SetBufInfo(&frontend_platform.buffer);
            C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,model_loc,&environment);C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,1,0,0,0);
            C3D_AlphaTest(true,GPU_GREATER,40);
            for(unsigned pass=0;pass<2;pass++){
                C3D_DepthTest(true,GPU_GREATER,pass?GPU_WRITE_COLOR:GPU_WRITE_ALL);
                C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,pass?GPU_SRC_ALPHA:GPU_ONE,pass?GPU_ONE_MINUS_SRC_ALPHA:GPU_ZERO,GPU_ONE,GPU_ZERO);
                for(uint32_t i=0;i<frontend_platform.scene.batch_count;i++){
                    NfsBatch *b=frontend_platform.scene.batches+i;
                    if((bool)(frontend_platform.scene.textures[b->texture].flags&1)!=(bool)pass)continue;
                    C3D_TexBind(0,&frontend_platform.textures[b->texture]);
                    if(frontend_platform.indices)C3D_DrawElements(GPU_TRIANGLES,(int)b->count,C3D_UNSIGNED_SHORT,frontend_platform.indices+b->first);
                    else C3D_DrawArrays(GPU_TRIANGLES,b->first,b->count);
                }
            }
            C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,.5f,.5f,0,0);
        }
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
        if(source_view){
            bool draw_shadow=true;
#ifdef NFS_QA_SHADOW
            draw_shadow=!(mw_shadow_diagnostic_mode&1u);
#endif
            if(draw_shadow){
                static const unsigned axis[3]={0,2,1};static const float sign[3]={1,1,-1};
                float original[16]={0};original[15]=1;
                for(unsigned row=0;row<3;row++){
                    original[12+axis[row]]=sign[row]*frontend_car_world.r[row].w;
                    for(unsigned col=0;col<3;col++)original[axis[col]*4+axis[row]]=sign[row]*sign[col]*frontend_car_world.r[row].c[3-col];
                }
                MwAmbientShadowRenderConfig config={.program=&program,.attributes=&car_attributes,
                    .projection_location=projection_loc,.model_location=model_loc,.lighting_location=lighting_loc,
                    .projection=&projection,.view=&frontend_view,.world_scale=1};
                memcpy(config.eye_source,original_camera.eye,sizeof(config.eye_source));
                (void)mw_player_shadow_draw_frontend(&player_shadow,original,&config);
                C3D_FVUnifSet(GPU_VERTEX_SHADER,lighting_loc,.5f,.5f,0,0);
            }
        }
#endif
#ifdef NFS_QA_SHADOW
        if(!(mw_shadow_diagnostic_mode&2u))
#endif
        draw_car(&model,motion,garage_steering,true);
        if(frontend_platform.loaded&&frontend_logo_ready&&!(original_title_enabled&&frontend_page==FE_TITLE)&&!(original_menu_active(screen))){
            static const Tex3DS_SubTexture sub={.width=256,.height=64,.left=0,.top=1,.right=1,.bottom=0};
            C2D_Prepare();C2D_SceneBegin(target);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_AlphaTest(false,GPU_ALWAYS,0);
            C2D_Image image={.tex=&frontend_logo_texture,.subtex=&sub};C2D_DrawImageAt(image,208,6,0,NULL,.7f,.7f);C2D_Flush();
        }
    }
    MwFrontendOriginal *original_scene=screen==MENU&&frontend_page==FE_TITLE&&original_title_enabled?original_title:
        original_menu_active(screen)?original_menu:NULL;
    if(original_scene){
        if(!mw_frontend_original_draw(original_scene,&world_program,world_projection_loc,world_model_loc)){
            if(original_scene==original_title){original_title_enabled=false;original_title_available=false;}
            else {original_menu_enabled=false;*original_menu_availability(original_menu_page)=false;}
            FILE *diagnostic=fopen(SAVE_ROOT "frontend-load-error.txt","wb");
            if(diagnostic){fprintf(diagnostic,"%s\n",mw_frontend_original_error(original_scene));fclose(diagnostic);}
        }
    }
}
#ifdef NFS_STREAMED_WORLD
static bool refresh_world_consumers(void)
{
    mw_opening_cinema_invalidate_ground(&opening_cinema);
    if (!source_player || (source_player_spawn_pending && !opening_cinema.vehicles_bound))
        return true;
    return mw_driving_app_refresh_world(source_player);
}
static StreamedWorldResult prepare_streamed_world(const DriveState *car,bool cinematic)
{
    StreamedWorldView view={.up_viewer={camera_up[0],camera_up[1],camera_up[2]},
        .vertical_fov_radians=C3D_AngleFromDegrees(chase.fov),.aspect=C3D_AspectRatioTop,
        .near_world=cinematic&&nis_camera_ready?nis_near:.15f,
        .far_world=cinematic?DRIVE_FAR_WORLD:205.f,.handheld_lod=!cinematic,
        .original_fov_turn=(uint16_t)lroundf(chase.fov*(65536.0f/360.0f)),
        .original_context_flags=world_state.context};
    float length=0;
    for (unsigned a=0;a<3;++a) {
        view.camera_viewer[a]=(double)chase.eye[a]+road.origin[a];
        view.forward_viewer[a]=chase.target[a]-chase.eye[a];
        length+=view.forward_viewer[a]*view.forward_viewer[a];
    }
    length=sqrtf(length);if (!(length>0)) return STREAMED_WORLD_INVALID;
    for (unsigned a=0;a<3;++a) view.forward_viewer[a]/=length;
#ifdef NFS_STREAMED_WORLD_PROBE
    (void)car;
    float focus_x = 360, focus_y = 2410;
#else
    /* Authored cinematic shots can be far from the playable race start. */
    float focus_x = cinematic ? view.camera_viewer[0] : car->x + road.origin[0];
    float focus_y = cinematic ? -view.camera_viewer[2] : -(car->z + road.origin[2]);
#endif
    u64 prepare_start=svcGetSystemTick();
    StreamedWorldResult result = rockport_stream_prepare(&stream_cache, stream_world,
        &collision_world, focus_x, focus_y, &view, refresh_world_consumers);
    /* Hold short stalls long enough to read between HUD refreshes. */
    u64 end=svcGetSystemTick();
    float elapsed=(float)(end-prepare_start)*(1000.0f/SYSCLOCK_ARM11);
    if(elapsed>stream_peak_ms || end-stream_peak_tick>=5ULL*SYSCLOCK_ARM11){
        stream_peak_ms=elapsed;stream_peak_tick=end;
    }
    if (result != STREAMED_WORLD_OK) stream_has_frame = false;
    return result;
}
#endif
static RockportPedals drive_buttons(u32 held)
{
    return rockport_controls(options.classic, held & KEY_A, held & KEY_B,
        held & KEY_Y, held & KEY_L, held & KEY_R, held & (KEY_SELECT | KEY_ZL));
}

static MwUiModel ui_model(Screen screen,unsigned selected,const DriveState *car,
                          float height,bool edge,MwUiPanel panel,u32 held)
{
    MwUiModel ui={.mode=screen==MENU?MW_UI_MENU:screen==MOVIE?MW_UI_MOVIE:screen==DRIVE||screen==NIS?MW_UI_DRIVE:
        screen==GARAGE?MW_UI_GARAGE:screen==DISPLAY?MW_UI_DISPLAY:MW_UI_CONTROLS,.panel=panel,.selected=selected,
        .speed_mps=car->speed,.imperial=options.imperial,.classic_controls=options.classic,
        .handbrake=screen==DRIVE && drive_buttons(held).handbrake,
        .road_status=edge?MW_UI_EDGE_REACHED:MW_UI_ROAD_LOADED,
        .assets=ui_assets,.piss_filter=piss_filter,.fps=measured_fps,.triangles=world_triangles_drawn,.draw_calls=world_draw_calls,
        .gpu_ms=C3D_GetDrawingTime(),.draw_ms=C3D_GetProcessingTime(),.logic_ms=simulation_ms,
        .slip_degrees=atan2f(car->lateral_speed,fmaxf(fabsf(car->speed),.01f))*57.29578f};
#if defined(NFS_ORIGINAL_VISUAL_REFERENCE) || defined(NFS_ORIGINAL_VISUAL_GPU)
    if(screen==DRIVE||screen==NIS){
        ui.gpu_ms+=visual_scene_gpu_ms;
        ui.draw_ms+=visual_scene_cpu_ms+visual_reference.milliseconds;
    }
#endif
#ifdef NFS_STREAMED_WORLD
    ui.stream_peak_ms=stream_peak_ms;
    (void)height;
    ui.streamed_map=true;ui.exploration=world_state.bin==1;
    if (screen==DRIVE && stream_blocked) {ui.road_status=MW_UI_MAP_PAUSED;ui.map_failure_reason=error;}
    else if (screen==DRIVE && !stream_has_frame) ui.road_status=MW_UI_MAP_LOADING;
#else
    if (screen==DRIVE && !edge && road_edge_ahead(&road,car,height))
        ui.road_status=car->speed<0?MW_UI_EDGE_BEHIND:MW_UI_EDGE_AHEAD;
#endif
    ui.car_name=active_car_name;ui.map_mask=live_map.mask;ui.heat_icon=live_map.flame;ui.heat=patrol_active()?patrol.heat:pursuit_heat;
    if(screen==MENU)frontend_model(&ui);
    if(screen==DRIVE)ui.audio_status=rockport_audio_status();
    if(screen==MOVIE)ui.movie_muted=cinema.audio.muted_fallback;
    ui.destination_can_enter=screen==DRIVE&&has_near_destination&&!race_active()&&!patrol_active();
    if(screen==DRIVE&&patrol.message[0])ui.interaction_prompt=patrol.message;
    if(ui.destination_can_enter)ui.interaction_prompt=near_destination.kind==MW_DEST_SAFEHOUSE?"UP / TAP: ENTER SAFE HOUSE":near_destination.kind==MW_DEST_SHOP?"UP / TAP: ENTER PARTS SHOP":near_destination.kind==MW_DEST_CARLOT?"UP / TAP: ENTER CAR LOT":"UP / TAP: ENTER RACE";
    if(screen==DRIVE&&playable_race.phase==MW_PLAYABLE_COUNTDOWN){
        int number=playable_race.countdown.value;
        snprintf(career_status,sizeof(career_status),"%d",number==4?3:number);ui.interaction_prompt=career_status;
    }else if(screen==DRIVE&&playable_race.phase==MW_PLAYABLE_RUNNING){
        ui.race_running=true;
        ui.race_elapsed_us=race_session.progress.elapsed_us;
        float source[3]={car->x+road.origin[0],-(car->z+road.origin[2]),height+road.origin[1]};
        if(mw_opening_actors_rank(&opening_actors,&race_session.progress,source,&ui.race_position)){
            ui.race_field=1;
            for(unsigned i=0;i<opening_actors.race.count;i++)
                if(!opening_actors.race.actors[i].knocked_out)ui.race_field++;
        }
        if(playable_race.source_countdown&&playable_race.countdown.value==0&&(uint32_t)(race_clock_us/250)-playable_race.countdown.second_tick<3200)ui.interaction_prompt="GO!";
        else {snprintf(career_status,sizeof(career_status),"CHECKPOINT %u/%u  LAP %u/%u",(unsigned)race_session.progress.next,(unsigned)race_session.route.count,race_session.progress.lap,race_session.route.laps);ui.interaction_prompt=career_status;}
    }else if(screen==NIS)ui.interaction_prompt=nis_camera_ready?"START: SKIP CINEMATIC":"CINEMATIC BINDING UNAVAILABLE - START: SKIP";
    return ui;
}
static bool destination_available(void *context,const MwDestination *d)
{
    (void)context;
#ifdef NFS_STREAMED_WORLD
    if(d->kind==MW_DEST_RACE&&world_state.bin!=1)
        return career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&world_state.bin==career_current_bin()&&
            mw_career_ledger_event_available(&career_profile.ledger,&career_progression,d->event);
#else
    (void)d;
#endif
    return true;
}
static bool near_player_destination(const float source_position[3],MwDestination *out)
{
    if(!source_player_pose_ready)return mw_free_roam_near_allowed(&free_roam,source_position,destination_available,NULL,out);
    MwTriggerSphereObservation body={.body_radius=source_player_view.body_radius};
    memcpy(body.body_position,source_player_view.motion.body_matrix_native+12,12);
    memcpy(body.body_velocity,source_player_view.native_velocity,12);
    if(!mw_trigger_body_speed(body.body_velocity,&body.source_speed))return false;
    bool found=false;double best=0;MwDestination nearest;
    for(uint32_t i=0;i<free_roam.count;i++){
        MwDestination d;if(!mw_free_roam_get(&free_roam,i,&d)||!destination_available(NULL,&d))continue;
        double distance=0;for(unsigned k=0;k<3;k++){double delta=(double)source_position[k]-d.position[k];distance+=delta*delta;}
        bool inside=false;
        if(d.kind==MW_DEST_RACE)inside=distance<=(double)d.radius*d.radius;
        else {
            body.trigger_center[0]=-d.position[1];body.trigger_center[1]=d.position[2];body.trigger_center[2]=d.position[0];
            body.trigger_radius=d.radius;
            /* Instantaneous interaction preview uses the original type3
               body-volume predicate. Full trigger-manager tick/latch and
               pursuit gating are separate; no guessed radius expansion. */
            if(!mw_trigger_cylinder_body(&body,d.radius*4,&inside))return false;
        }
        if(inside&&(!found||distance<best)){nearest=d;best=distance;found=true;}
    }
    if(found)*out=nearest;
    return found;
}
static void draw_ui(const MwUiModel *ui,const DriveState *car)
{
    const unsigned char *map=NULL;
    LiveMapView view;
    bool navigation_visible=ui->mode==MW_UI_DRIVE&&ui->panel==MW_UI_NAVIGATION;
    bool original=navigation_visible&&live_map_render(&live_map,&road,car,navigation_scale,&view,map_rgb,sizeof(map_rgb));
    if(original||(navigation_visible&&road_map_render_scaled(&navigation,&road,car,map_rgb,152,128,navigation_scale))){
        for(uint32_t i=0;i<free_roam.count;i++){
            MwDestination d;if(!mw_free_roam_get(&free_roam,i,&d)||!destination_available(NULL,&d))continue;
            float x=(car->x-(d.position[0]-road.origin[0]))/(navigation.step*navigation_scale)+76;
            float y=(car->z-(-d.position[1]-road.origin[2]))/(navigation.step*navigation_scale)+64;
            unsigned opacity=original?live_map_point(&view,d.position[0],d.position[1],&x,&y):255;
            if(!opacity)continue;
            if(x < -16 || y < -16 || x > 168 || y > 144)continue;
            int32_t type=-1;
            if(d.kind==MW_DEST_RACE){MwEventDefinition event;if(mw_event_catalog_find(&event_catalog,d.event,&event))type=event.original_type;}
            (void)mw_destination_icon_fade(&destination_icons,d.kind,type,map_rgb,sizeof(map_rgb),152,128,(int)lroundf(x),(int)lroundf(y),opacity);
        }
        if(original){
            if(opening_actors.prepared&&opening_actors.running){
                for(unsigned i=0;i<opening_actors.race.count;i++)
                    live_map_actor(&live_map,&view,&road,&opening_actors.race.actors[i].motion,
                                   car->heading,LIVE_RIVAL,map_rgb,sizeof(map_rgb));
                for(unsigned i=0;i<MW_PURSUIT_COPS;i++){
                    const MwPursuitCar *cop=opening_actors.pursuit.actors+i;
                    if(cop->active)live_map_actor(&live_map,&view,&road,&cop->motion,
                                                car->heading,LIVE_POLICE,map_rgb,sizeof(map_rgb));
                }
            }
            for(unsigned i=0;i<MW_PATROL_TOTAL;i++){
                const MwPursuitCar *cop=patrol.cars.actors+i;
                if(cop->active)live_map_actor(&live_map,&view,&road,&cop->motion,car->heading,LIVE_POLICE,map_rgb,sizeof(map_rgb));
            }
            live_map_actor(&live_map,&view,&road,car,car->heading,LIVE_PLAYER,map_rgb,sizeof(map_rgb));
        }else (void)road_map_player_overlay(car,map_rgb,152,128);
        map=map_rgb;
    }
    rockport_bottom_render(ui, map);
    if(ui->mode!=MW_UI_DRIVE&&ui->mode!=MW_UI_MOVIE&&!frontend_platform.loaded&&frontend_art.data){
        const char *selection=ui->mode==MW_UI_GARAGE?active_car_name:ui->mode==MW_UI_TITLE?"PRESS START":ui->selected<ui->frontend_count?ui->frontend_rows[ui->selected]:"";
        MwFrontendTopModel top={.page=ui->mode==MW_UI_GARAGE?"MY CARS":ui->frontend_title,.alias=mw_alias_selected_name(&aliases),.selection=selection,.detail=ui->frontend_hint};
        if(mw_frontend_top_render(&frontend_art,frontend_pixels,sizeof(frontend_pixels),&top))frontend_pending=true;
    }
}
static void upload_ui(void)
{
    if (!frontend_pending) return;
    C3D_FrameSync();
    if(frontend_pending&&frontend_texture_ready&&mw_frontend_top_pack(frontend_texture.data,frontend_texture.size,frontend_pixels,sizeof(frontend_pixels))){C3D_TexFlush(&frontend_texture);frontend_pending=false;}
}
/* A pending scene needs a streamed world before it can bind its actors.
 * Keep actual loading failures visible and skippable. */
static bool cinematic_loading(Screen screen)
{
#ifdef NFS_STREAMED_WORLD
    return screen==NIS&&!stream_blocked&&(nis_pending_scene||!stream_has_frame);
#else
    (void)screen;
    return false;
#endif
}
static bool cinematic_fullscreen(Screen screen)
{
    if(screen==MOVIE)return true;
#ifdef NFS_STREAMED_WORLD
    if(stream_blocked)return false;
#endif
    return screen==NIS&&(nis_camera_ready||cinematic_loading(screen));
}
static void present_ui(Screen screen)
{
    bool hide=false;
    if(cinematic_fullscreen(screen)||(screen==MENU&&
       ((frontend_page==FE_TITLE&&original_title_enabled)||(frontend_page!=FE_MAIN&&original_menu_active(screen))))){
        hide=true;
    }
    rockport_bottom_present(hide);
}
static void reset_player_camera(const DriveState *car,float height)
{
    (void)chase_reset(&chase,car,height);uint32_t ecar=0x4e085fb3;
    MwVehicleSpec spec;if(mw_vehicle_catalog_find_id(&vehicle_catalog,active_car_id,&spec))ecar=spec.ecar_key;
    (void)chase_bind_source(&chase,&camera_asset,ecar,driving_view,0);
    memcpy(camera_up,chase.up,sizeof(camera_up));player_camera_reset_pending=false;
}
#ifdef NFS_STREAMED_WORLD
static void update_player_camera(float seconds, bool look_back)
{
    /* Ground, transmission and speed come from the committed physics pose. */
    ChaseSourceProviders providers = {
        .top_speed = source_player_view.maximum_speedometer,
        .touching_ground = source_player_view.camera_grounded,
        .nos_engaged = source_player_view.nos_engaged,
        .gear_changing = source_player_view.gear_changing,
        .look_back = look_back
    };
    if (mw_drive_camera_world_timer(source_player_view.source_time, &providers.world_timer) &&
        chase_step_source_body_live(&chase, source_player_view.motion.body_matrix_native,
            source_player_view.native_velocity, road.origin, seconds, &providers)){
        memcpy(camera_up, chase.up, sizeof camera_up);
        rockport_hood_frame(chase.source.ecar_key,chase.source.mode==CHASE_HOOD,look_back,
                            chase.fov,chase.eye,chase.target,camera_up);
    }
}
#endif
static bool save_career_state(const MwCareer *state)
{
    if(career_save_blocked||!state||!state->alias_id)return false;
    unsigned char data[MW_CAREER_SAVE_BYTES];
    if(!mw_career_save(state,&career_pack,data,sizeof(data)))return false;
    return rockport_save_publish(SAVE_ROOT, state->alias_id, ROCKPORT_STORY, data, sizeof data);
}
static bool save_career(void){return save_career_state(&career);}
static bool load_career(void)
{
    memset(&career,0,sizeof(career));career_save_blocked=false;
    if(!aliases.selected)return false;
    char path[160];snprintf(path,sizeof(path),SAVE_ROOT "career-%08lx.ncs",(unsigned long)aliases.selected);
    struct stat st;if(stat(path,&st)){if(errno!=ENOENT)career_save_blocked=true;return false;}
    size_t bytes;void *raw=read_file(path,&bytes);
    bool ok=raw&&mw_career_load(&career,&career_pack,aliases.selected,raw,bytes);free(raw);
    if(!ok){
        career_save_blocked=true;frontend_notice="CAREER SAVE COULD NOT BE READ";
        snprintf(path,sizeof(path),SAVE_ROOT "career-%08lx.bak",(unsigned long)aliases.selected);
        raw=read_file(path,&bytes);ok=raw&&mw_career_load(&career,&career_pack,aliases.selected,raw,bytes);free(raw);
    }
    return ok;
}
/* Complete NPS transaction: never publish wallet/ownership before the same
   checked envelope has reached its final filename. Legacy NCS is untouched. */
static bool career_commit_profile(const MwCareerProfile *next)
{
    if(career_profile_blocked||career_save_blocked||!next||next->ledger.alias_id!=aliases.selected||
       !mw_career_profile_save(next,&career_sources,career_profile_save_bytes,sizeof(career_profile_save_bytes)))return false;
    if (!mw_career_profile_load(&career_verify, &career_sources, aliases.selected,
                                career_profile_save_bytes, sizeof career_profile_save_bytes) ||
        !rockport_save_publish(SAVE_ROOT, aliases.selected, ROCKPORT_PROFILE,
                               career_profile_save_bytes, sizeof career_profile_save_bytes)) return false;
    career_profile=*next;career_profile_loaded=true;return true;
}
#ifdef NFS_STREAMED_WORLD
static bool install_shop_package(const MwShopPrice *price)
{
    /* A real admitted shop and live world are mandatory. Preparing a logical
       trial never debits the published wallet or replaces the current actor. */
    if(!shop_world_admitted||!career_playing||!source_player||source_player_spawn_pending||!source_player_pose_ready||
       !collision_world.ready||!mw_career_profile_buy_performance(&career_profile,&career_sources,career_profile.garage.selected,
            shop_performance_type,price->level,&career_trial,&prepared_performance))return false;
    uint32_t key;if(!source_player_physical(&key)||key!=prepared_performance.physical_key)return false;
    MwDrivingAppProfile memory_profile=performance_profile_view(&prepared_performance);
    MwDrivingAppConfig config={.asset_root=ASSET_BASE,.physical_key=key,.entity_id=1,.collision=&collision_world,
        .activation=&world_state,.limits={16384,1024,4096,16384,256},.vehicle_profile=&memory_profile};
    memcpy(config.viewer_origin,road.origin,sizeof(config.viewer_origin));
    MwDrivingApp *candidate=NULL;
    if(mw_driving_app_open(&candidate,&config,error,sizeof(error)))return false;
    const float *matrix=source_player_view.motion.body_matrix_native;
    bool admitted=mw_driving_app_spawn_native(candidate,matrix+12,matrix+8,source_player_view.source_time);
    MwDrivingAppView candidate_view;
    if(!admitted||!mw_driving_app_view(candidate,&candidate_view)||!career_commit_profile(&career_trial)){
        mw_driving_app_close(candidate);return false;
    }
    MwDrivingApp *previous=source_player;source_player=candidate;source_player_view=candidate_view;
    source_player_key=key;source_player_recipe=performance_recipe_signature(&career_profile);source_player_performance=true;
    source_player_spawn_pending=false;source_player_pose_ready=true;
    source_player_engine_blown_seen=candidate_view.engine_blown_events;
    story_engine=candidate_view.story;story_simulation_clock=candidate_view.source_time;
    mw_driving_app_close(previous);return true;
}
#endif
static bool career_load_profile(void)
{
    career_profile_loaded=false;career_profile_blocked=false;profile_run=0;profile_racing=false;profile_movie=false;profile_resume_requested=false;
    if(!aliases.selected||career.phase!=MW_CAREER_FREE_ROAM||career.alias_id!=aliases.selected)return false;
    const char *suffixes[]={".nps",".nps.bak",".nps.pending"};bool found=false;
    for(unsigned i=0;i<3;i++){
        char path[160];snprintf(path,sizeof(path),SAVE_ROOT "career-%08lx%s",(unsigned long)aliases.selected,suffixes[i]);
        struct stat st;if(stat(path,&st)){if(errno!=ENOENT)career_profile_blocked=true;continue;}
        found=true;size_t bytes;void *raw=read_file(path,&bytes);
        bool valid=raw&&mw_career_profile_load(&career_verify,&career_sources,aliases.selected,raw,bytes);free(raw);
        if(valid){
            career_profile=career_verify;career_profile_loaded=true;
            /* Recovery copies remain read-only until explicit recovery: never
               overwrite the only backup or hide a corrupt/newer live file. */
            if(i)career_profile_blocked=true;
            /* Active runs and queued source activities survive reload. A new
               native grid can resume the same unconsumed nonce; a committed
               result returns to results, never pays again or silently cancels. */
            if(career_profile.pending_event||career_profile.ledger.active_run)profile_resume_requested=true;
            return true;
        }
        career_profile_blocked=true;
    }
    if(found||career_profile_blocked){frontend_notice="PROFILE NEEDS SAVE RECOVERY";return false;}
    /* Do not turn an existing independent progress/reward/garage sidecar into
       a fresh first-car balance. Preserve it until explicit migration exists. */
    const char *legacy[]={".ncl",".nrw",".ngr"};
    for(unsigned i=0;i<3;i++){
        char path[160];struct stat st;snprintf(path,sizeof(path),SAVE_ROOT "career-%08lx%s",(unsigned long)aliases.selected,legacy[i]);
        if(!stat(path,&st)||errno!=ENOENT){career_profile_blocked=true;frontend_notice="LEGACY PROFILE NEEDS MIGRATION";return false;}
    }
    /* Original StartNewCareer sets flag1. Opening does not set rap30-once0x10.
       bDefaultSeed initializer is0x12345678, not a libc random replacement. */
    if(!mw_career_profile_start(&career_trial,&career_sources,&career,1u,0x12345678u)||!career_commit_profile(&career_trial))return false;
    return true;
}
static bool career_publish_source_progress(unsigned bin,uint32_t challenges,uint32_t total_bounty,int impound_event)
{
    return career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&
        mw_career_profile_source_progress(&career_profile,&career_sources,bin,challenges,total_bounty,&career_trial)&&
        mw_impound_event(&career_trial,impound_event)&&career_commit_profile(&career_trial);
}
static bool career_admit_profile_race(void)
{
    if(!profile_racing)return true;
    if(profile_run)return career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&career_profile.ledger.active_run==profile_run&&career_profile.ledger.active_event==frontend_event_key&&!career_profile.ledger.result_finished;
    uint64_t run;
    if(!career_profile_loaded||!mw_career_profile_begin_race(&career_profile,&career_sources,frontend_event_key,&career_trial,&run)||!career_commit_profile(&career_trial))return false;
    profile_run=run;profile_result_recorded=false;memset(&profile_result,0,sizeof(profile_result));return true;
}
static bool career_record_profile_result(void)
{
    if(!profile_racing||profile_result_recorded)return true;
    MwCareerLedgerResult result;
    if(!race_finish_position||!profile_run||!mw_career_profile_finish_race(&career_profile,&career_sources,profile_run,frontend_event_key,race_finish_position,0,2,&career_trial,&result)||!career_commit_profile(&career_trial))return false;
    profile_result=result;profile_result_recorded=true;return true;
}
static bool career_cancel_profile_race(void)
{
    if(career_profile_loaded&&career_profile.pending_event)return false;
    if(career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&career_profile.ledger.active_run){
        if(!mw_career_profile_cancel_race(&career_profile,&career_sources,&career_trial)||!career_commit_profile(&career_trial))return false;
    }
    profile_run=0;profile_racing=false;profile_result_recorded=false;return true;
}

static bool switch_world_snapshot(const char *path,uint32_t event,unsigned bin)
{
#ifdef NFS_STREAMED_WORLD
    size_t bytes;unsigned char *raw=read_file(path,&bytes);MwWorldState next;
    if(!raw||!mw_world_state_open(&next,raw,bytes)||next.event!=event||next.bin!=bin||
       !mw_world_state_source_matches(&next,collision_world.source_sha256)||
       memcmp(next.data+96,world_state.data+96,32)){free(raw);return false;}
    world_state=next;free(race_state_bytes);race_state_bytes=raw;
    rockport_stream_changed(&stream_cache,stream_world);stream_has_frame=false;stream_blocked=false;stream_load_announced=false;return true;
#else
    (void)path;(void)event;(void)bin;return false;
#endif
}
static bool switch_career_world(unsigned bin)
{
    char path[192];if(bin<1||bin>16)return false;
    snprintf(path,sizeof(path),ROOT "career-worlds/career-bin%u.nws",bin);
    return switch_world_snapshot(path,0,bin);
}
static bool restore_exploration(void)
{
#ifdef NFS_STREAMED_WORLD
    if(!mw_world_state_open(&world_state,world_state_bytes,world_state_bytes_size))return false;
    rockport_stream_changed(&stream_cache,stream_world);stream_has_frame=false;stream_blocked=false;stream_load_announced=false;
    free(race_state_bytes);race_state_bytes=NULL;return true;
#else
    return false;
#endif
}
#ifdef NFS_STREAMED_WORLD

#endif
static bool restore_race_base(void);
static bool prepare_race_setup(uint32_t event,uintptr_t actor)
{
    MwEventDefinition course;
    if(!mw_event_catalog_find(&event_catalog,event,&course))return false;
    if(course.original_type==3){
        MwRaceKnockoutParameters parameters;
        return mw_race_knockout_parameters(&race_knockout_pack,event,&parameters)&&
            mw_race_session_prepare_knockout(&race_session,&event_catalog,&parameters,&aliases,actor);
    }
    return mw_race_session_prepare(&race_session,&event_catalog,event,&aliases,actor);
}
static bool start_native_race(uint32_t event,bool opening,uintptr_t actor)
{
    if(playable_race.phase!=MW_PLAYABLE_EMPTY&&playable_race.phase!=MW_PLAYABLE_CANCELLED&&playable_race.phase!=MW_PLAYABLE_FINISHED)
        (void)mw_playable_race_cancel(&playable_race);
    (void)mw_race_session_cancel(&race_session);memset(&playable_race,0,sizeof(playable_race));
    MwEventDefinition course;if(!mw_event_catalog_find(&event_catalog,event,&course))return false;
    if(course.original_type==3){
        MwRaceKnockoutParameters params;
        if(!mw_race_knockout_parameters(&race_knockout_pack,event,&params)||
           !mw_playable_race_prepare_knockout(&playable_race,&race_session,&event_catalog,&params,&aliases,actor,1))return false;
    }else if(!mw_playable_race_prepare(&playable_race,&race_session,&event_catalog,event,&aliases,actor,1))return false;
    rockport_race_reset();
    /* Every race uses its open-city event layout. Keep race_base_bin
       for Career progression and restoring free roam after the event. */
    char path[192];
    snprintf(path,sizeof(path),ROOT "race-state/bin1/%08lx.nws",(unsigned long)event);
    if(!switch_world_snapshot(path,event,1)){(void)mw_playable_race_cancel(&playable_race);return false;}
    if(opening||mw_race_ai_has_event(&opponent_pack,event)){
        float source[3],yaw;
        if(!mw_playable_race_start_pose(&playable_race,source,&yaw)||!begin_opening_actors(event,actor,source)){
            (void)mw_playable_race_cancel(&playable_race);
            C3D_FrameSync();reset_opening_actors();race_spawn_pending=false;
            /* A rejected grid must not leave race-only arrow/collision groups
               active when the player returns to free roam. */
            if(!restore_race_base()){
#ifdef NFS_STREAMED_WORLD
                snprintf(error,sizeof(error),"Race world restore failed");
                stream_blocked=true;stream_has_frame=false;stream_load_announced=false;
#endif
            }
            return false;
        }
    }else {C3D_FrameSync();reset_opening_actors();}
    if(course.original_type==3){
        if(!opening_actors.prepared||opening_actors.race.count!=race_session.knockout.opponent_count){(void)mw_playable_race_cancel(&playable_race);return false;}
        opening_actors.race.external_progress=true;
    }
    rockport_call_stop();mw_story_engine_reset(&story_engine);story_simulation_clock=0;
    frontend_event_key=event;race_spawn_pending=true;race_finish_position=0;race_clock_us=250;return true;
}
static bool place_race_player(DriveState *car,float *height,RoadPose *pose,WheelMotion *motion,bool recover)
{
    float source[3],yaw;
    bool ok=recover?mw_playable_race_recovery_pose(&playable_race,source,&yaw):mw_playable_race_start_pose(&playable_race,source,&yaw);
    if(!ok)return false;
    drive_reset(car,source[0]-road.origin[0],-source[1]-road.origin[2],yaw);*height=source[2]-road.origin[1];
    *pose=(RoadPose){.height=*height,.normal={0,1,0}};wheel_motion_reset(motion);reset_player_camera(car,*height);
    if(recover){(void)mw_playable_race_relocate(&playable_race,(uintptr_t)car,source);(void)mw_opening_actors_relocate(&opening_actors,source);}
    source_player_spawn_pending=true;source_player_pose_ready=false;
    spawn_street_cars(car,*height);return true;
}
static bool finish_career_media(void)
{
    if(profile_movie){
        if(!mw_career_profile_flow_finished(&career_profile,&career_sources,true,&career_trial)||!career_commit_profile(&career_trial))return false;
        profile_movie=false;career_phase_pending=true;return true;
    }
    MwCareer next=career;
    if(!mw_career_media_finished(&next,&career_pack)||!save_career_state(&next))return false;
    career=next;career_phase_pending=true;return true;
}
static uint16_t source_heading(float heading)
{
    float turns=fmodf(heading*(65536.f/6.283185307179586f),65536.f);
    if(turns<0)turns+=65536.f;
    return (uint16_t)turns;
}
#ifndef NFS_STREAMED_WORLD
static void player_source_matrix(const DriveState *car,float height,float matrix[16])
{
    float position[3]={car->x+road.origin[0],-(car->z+road.origin[2]),height+road.origin[1]};
    (void)mw_nis_director_scene_frame(matrix,position,source_heading(car->heading),0);
}
#endif
static bool nis_ground(void *context,const float source[3],float *height)
{
    (void)context;
#ifdef NFS_STREAMED_WORLD
    if(!collision_world.ready)return false;
    float native[3]={-source[1],source[2],source[0]};bool hit=false;
    return source_player&&mw_driving_app_ground_native(source_player,native,true,&hit,height)&&hit;
#else
    (void)source;(void)height;return false;
#endif
}
/* NIS horizontal motion comes from the original controller. Until vertical
 * suspension runs here, preserve each reset pose's clearance over the road. */
static struct {bool ready;float base,offset;} nis_elevation[MW_OPENING_NIS_ACTORS];
static void close_nis_vehicles(void)
{
    rockport_scene_audio_close();
    memset(nis_elevation,0,sizeof nis_elevation);
    for(unsigned i=0;i<8;i++)free_actor_visual(nis_special_visuals+i);
    nis_special_count=nis_special_visual_count=nis_racer_count=nis_body_profile_count=0;
    memset(nis_special_model_keys,0,sizeof(nis_special_model_keys));
    opening_cinema.vehicles_bound=false;
    nis_vehicles_admitted=false;
    memset(opening_cinema.resolved_vehicles,0,sizeof(opening_cinema.resolved_vehicles));
}
#ifdef NFS_STREAMED_WORLD
static bool nis_rigorous_ground(void *context,const float point[3],bool *hit,float *height)
{
    (void)context;return source_player&&mw_driving_app_ground_native(source_player,point,true,hit,height);
}
typedef struct {MwVehicleGroundPlacementHooks actual;unsigned queries,hits;bool failed;float failure_point[3];} NisPlacementTrace;
static bool nis_placement_height(void *context,const float point[3],bool rigorous,bool source_bool,bool *hit,float *height)
{
    NisPlacementTrace *trace=context;unsigned index=trace->queries++;
    bool ran=trace->actual.height(trace->actual.context,point,rigorous,source_bool,hit,height);
    if(ran&&*hit)trace->hits|=1u<<index;
    if((!ran||!*hit)&&!trace->failed){trace->failed=true;memcpy(trace->failure_point,point,12);}
    return ran;
}
static int nis_reset_body(void *context,const float point[3],const float forward[3],MwOriginalRigidBody *body_state,MwVehicleBodyInitialization *initialization)
{
    MwNisVehicleBodyProfile *profile=context;NisPlacementTrace trace={0};
    if(!source_player||!profile||!mw_driving_app_placement_hooks(source_player,profile->body.halfextent[1],&trace.actual)){
        snprintf(error,sizeof(error),"NIS reset query-owner rejected");return -1;
    }
    MwVehicleGroundPlacementHooks hooks={nis_placement_height,&trace};
    bool ready=false;
    bool ok=mw_nis_vehicle_body_reset_result(profile,&hooks,point,forward,body_state,initialization,&ready);
    if(!ok)snprintf(error,sizeof(error),"NIS reset %08lx q%u hits%02x p %.2f %.2f %.2f",(unsigned long)profile->physical_key,trace.queries,trace.hits,trace.failure_point[0],trace.failure_point[1],trace.failure_point[2]);
    return ok?(ready?1:0):-1;
}
static bool apply_nis_vehicles(float dt)
{
    error[0]=0;
    bool ok=mw_opening_cinema_apply_vehicles(&opening_cinema,dt,nis_rigorous_ground,NULL);
    if(ok)for(unsigned i=0;i<MW_OPENING_NIS_ACTORS;i++){
        MwOpeningNisVehiclePose *pose=opening_cinema.resolved_vehicles+i;
        if(!pose->present)continue;
        if(pose->ground_hit){
            if(!nis_elevation[i].ready){
                nis_elevation[i].base=pose->ground_height;
                nis_elevation[i].ready=true;
            }
            nis_elevation[i].offset=pose->ground_height-nis_elevation[i].base;
        }
        /* Both transforms are regenerated every frame. Hold the last
         * correction on a miss, without feeding it into body simulation. */
        pose->model_source[14]+=nis_elevation[i].offset;
        pose->body_source[14]+=nis_elevation[i].offset;
    }
    if(!ok&&!*error)snprintf(error,sizeof(error),"NIS slot%lu stage%lu p %.2f %.2f %.2f",(unsigned long)opening_cinema.vehicle_failure_slot,(unsigned long)opening_cinema.vehicle_failure_stage,opening_cinema.vehicle_failure_point[0],opening_cinema.vehicle_failure_point[1],opening_cinema.vehicle_failure_point[2]);
    return ok;
}
static MwNisVehicleBodyProfile *nis_body_profile(uint32_t key)
{
    for(unsigned i=0;i<nis_body_profile_count;i++)if(nis_body_profiles[i].physical_key==key)return nis_body_profiles+i;
    if(nis_body_profile_count==MW_OPENING_NIS_ACTORS)return NULL;
    MwNisVehicleBodyProfile *out=nis_body_profiles+nis_body_profile_count;
    if(!mw_nis_vehicle_body_load(out,ASSET_BASE,key,error,sizeof(error)))return NULL;
    nis_body_profile_count++;return out;
}
static bool nis_bind_actor(MwOpeningNisVehicleBinding *binding,unsigned slot,uintptr_t actor,uint32_t key)
{
    MwNisVehicleBodyProfile *profile=nis_body_profile(key);
    if(!profile||!actor||slot>=MW_OPENING_NIS_ACTORS||!mw_nis_vehicle_consumer_init(nis_consumers+slot,60))return false;
    memset(nis_bodies+slot,0,sizeof(nis_bodies[slot]));memset(nis_body_initialization+slot,0,sizeof(nis_body_initialization[slot]));
    *binding=(MwOpeningNisVehicleBinding){.actor=actor,.consumer=nis_consumers+slot,.body=nis_bodies+slot,
        .initialization=nis_body_initialization+slot,.reset={nis_reset_body,profile}};
    memcpy(binding->model_offset,profile->model_offset,sizeof(binding->model_offset));return true;
}
static bool prepare_nis_vehicles(const char *name,DriveState *car,float height,float subject[16])
{
    uint32_t player_key;if(!source_player_physical(&player_key))return false;
    if(!source_player||source_player_key!=player_key){
        MwDrivingAppConfig config={.asset_root=ASSET_BASE,.physical_key=player_key,.entity_id=1,
            .collision=&collision_world,.activation=&world_state,.limits={16384,1024,4096,16384,256}};
        memcpy(config.viewer_origin,road.origin,sizeof(config.viewer_origin));MwDrivingApp *loaded=NULL;
        if(mw_driving_app_open(&loaded,&config,error,sizeof(error)))return false;
        mw_driving_app_close(source_player);source_player=loaded;source_player_key=player_key;
        source_player_spawn_pending=true;source_player_pose_ready=false;
    }
    C3D_FrameSync();close_nis_vehicles();
    MwNisScene scene;int32_t special_mode;unsigned special_count;
    if(!mw_nis_find(&opening_cinema.cameras,name,&scene)||
       !mw_nis_vehicle_plan_scene(&nis_vehicle_plan,scene.hash,&special_mode,&special_count))return false;
    (void)special_mode;
    /* Explicit native registered creation order: actual controlled vehicle,
       followed by each actually constructed source opponent. The cinematic
       consumer resolves LOCALplayer by identity rather than a slot constant. */
    if(!nis_bind_actor(nis_racer_bindings,0,(uintptr_t)car,player_key))return false;
    nis_racer_count=1;
    for(unsigned i=0;i<opening_actors.race.count;i++){
        MwRaceAIActor *actor=opening_actors.race.actors+i;uint32_t key=actor->spec.physical_key;
        if((!key&&!source_physical_key(actor->spec.model_key,&key))||
           !nis_bind_actor(nis_racer_bindings+nis_racer_count,nis_racer_count,(uintptr_t)actor,key))return false;
        nis_racer_count++;
    }
    for(unsigned i=0;i<special_count;i++){
        MwNisVehiclePlanActor actor;
        if(!mw_nis_vehicle_plan_actor(&nis_vehicle_plan,scene.hash,i,&actor)||
           !nis_bind_actor(nis_police_bindings+i,8+i,(uintptr_t)(nis_bodies+8+i),actor.physical_key))return false;
        unsigned visual=0;while(visual<nis_special_visual_count&&nis_special_model_keys[visual]!=actor.model_key)visual++;
        if(visual==nis_special_visual_count){
            if(!load_actor_visual(nis_special_visuals+visual,actor.model))return false;
            nis_special_model_keys[visual]=actor.model_key;nis_special_visual_count++;
        }
        nis_special_visual_slot[i]=visual;
        nis_special_count++;
    }
    float native[3]={car->z+road.origin[2],height+road.origin[1],car->x+road.origin[0]},forward[3]={cosf(car->heading),0,sinf(car->heading)};
    if(nis_reset_body(nis_racer_bindings[0].reset.context,native,forward,nis_bodies,nis_body_initialization)<0||
       !mw_nis_vehicle_render(nis_bodies,(float[3]){0},NULL,subject))return false;
    return true;
}
static bool admit_pending_nis(DriveState *car,float height)
{
    error[0]=0;
    const char *name=nis_pending_scene;
    if(!name||!prepare_nis_vehicles(name,car,height,nis_player_source))return false;
    float origin[3]={nis_player_source[12],nis_player_source[13],nis_player_source[14]},ground;
    if(nis_ground(NULL,origin,&ground))origin[2]=ground;
    if(!mw_opening_cinema_begin(&opening_cinema,name,nis_player_source,origin,source_heading(car->heading),nis_ground,NULL,NULL,NULL)||
       !mw_opening_cinema_bind_vehicles(&opening_cinema,nis_racer_bindings,nis_racer_count,nis_police_bindings,nis_special_count,(uintptr_t)car))return false;
    rockport_scene_audio_load(name);
    nis_pending_scene=NULL;return true;
}
static bool nis_local_player(void *context,uintptr_t actor,float source[16])
{
    (void)context;
    for(unsigned i=0;i<MW_OPENING_NIS_ACTORS;i++)if(opening_cinema.resolved_vehicles[i].present&&opening_cinema.resolved_vehicles[i].actor==actor){
        memcpy(source,opening_cinema.resolved_vehicles[i].body_source,64);memcpy(nis_player_source,source,64);return true;
    }
    return false;
}
#endif
/* Source basicrace.done commands: checked original finalization lookup,
   disable race-only groups/enable bin groups, then exact Activity.Run or roam.
   Queue was committed before reversible world commands; only actual admission
   commits its clear together with the next race nonce. */
static bool career_dispatch_pending(Screen *screen,DriveState *car)
{
    MwCareerSeriesTransition plan;MwEventDefinition previous;
    if(!mw_career_profile_pending_transition(&career_profile,&career_sources,&plan)||
       plan.count!=4||plan.commands[0].action!=MW_SERIES_SPECIAL_FINALIZATION||
       !mw_event_catalog_find(&event_catalog,plan.commands[0].argument,&previous)||
       plan.commands[1].action!=MW_SERIES_DISABLE_RACE_BARRIERS||plan.commands[2].action!=MW_SERIES_ENABLE_BIN_BARRIERS)return false;
    if(!switch_career_world(career_current_bin()))return false;
    (void)mw_playable_race_cancel(&playable_race);(void)mw_race_session_cancel(&race_session);
    C3D_FrameSync();reset_opening_actors();rockport_call_stop();mw_story_engine_reset(&story_engine);
    race_base_bin=career_current_bin();race_results_showing=false;profile_racing=false;profile_run=0;profile_result_recorded=false;
    if(plan.commands[3].action==MW_SERIES_RUN_ACTIVITY){
        /* start_native_race rejects unowned original modes/missing original
           route/grid assets. Keep the saved source target on any failure. */
        if(!start_native_race(plan.commands[3].argument,false,(uintptr_t)car))return false;
        profile_racing=true;career_playing=true;*screen=DRIVE;return true;
    }
    if(plan.commands[3].action!=MW_SERIES_SET_ROAMING||
       !mw_career_profile_acknowledge_roam(&career_profile,&career_sources,&career_trial)||!career_commit_profile(&career_trial))return false;
    career_playing=true;career_phase_pending=false;presented_career_phase=MW_CAREER_FREE_ROAM;*screen=DRIVE;return true;
}
static bool career_queue_result_done(bool abandoned)
{
    return mw_career_profile_queue_done(&career_profile,&career_sources,true,abandoned,false,&career_trial)&&career_commit_profile(&career_trial);
}
static bool present_career_phase(Screen *screen,DriveState *car,float *height,RoadPose *pose,WheelMotion *motion)
{
    if(!career_playing||race_results_showing)return true;
    if(career.phase==MW_CAREER_FREE_ROAM&&career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&profile_resume_requested){
        profile_resume_requested=false;
        if(career_profile.pending_event){
            if(!career_dispatch_pending(screen,car)){*screen=MENU;frontend_page=FE_CHAIN;frontend_selected=0;frontend_notice="CAREER ACTIVITY COULD NOT BE LOADED";}
            return true;
        }
        if(career_profile.ledger.active_run){
            frontend_event_key=career_profile.ledger.active_event;profile_run=career_profile.ledger.active_run;profile_racing=true;
            if(career_profile.ledger.result_finished){
                if(!career_profile.finished_placing){frontend_notice="OLDER RESULT NEEDS RECOVERY";*screen=MENU;frontend_page=FE_CHAIN;return true;}
                race_finish_position=career_profile.finished_placing;profile_result_recorded=true;memset(&profile_result,0,sizeof(profile_result));
                race_results_showing=true;*screen=MENU;frontend_page=FE_RACE_RESULT;frontend_selected=0;return true;
            }
            race_base_bin=career_current_bin();
            if(!start_native_race(frontend_event_key,false,(uintptr_t)car)){*screen=MENU;frontend_page=FE_CHAIN;frontend_selected=0;frontend_notice="SAVED RACE COULD NOT BE LOADED";}
            else *screen=DRIVE;
            return true;
        }
    }
    if(career.phase==MW_CAREER_FREE_ROAM&&career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&career_profile.ledger.phase!=MW_LEDGER_ROAM){
        MwCareerLedgerPhase phase=career_profile.ledger.phase;
        if(phase==MW_LEDGER_MARKERS){*screen=MENU;if(frontend_page!=FE_REWARD_CONFIRM)frontend_page=FE_REWARDS;return true;}
        if(phase==MW_LEDGER_RIVAL_DONE){
            *screen=MENU;
            if(!(frontend_page==FE_SOURCE_TEXT&&source_text_bio&&!source_text_flow&&source_text_bin==career_current_bin()))frontend_page=FE_RIVAL;
            return true;
        }
        if(phase==MW_LEDGER_BLACKLIST_MOVIE||phase==MW_LEDGER_RAPSHEET_MOVIE){
            if(profile_movie)return true;
            char name[64],path[192];const char *asset=mw_career_ledger_flow_asset(&career_profile.ledger,name,sizeof(name));
            if(!asset)return false;
            snprintf(path,sizeof(path),ROOT "movies/%s.nvm",asset);mw_cinema_stop(&cinema);
            if(!mw_cinema_start(&cinema,path))return false;
            profile_movie=true;*screen=MOVIE;return true;
        }
        if(phase==MW_LEDGER_RIVAL_BIO){
            source_text_flow=true;
            if(frontend_page!=FE_SOURCE_TEXT||!source_text_bio||source_text_bin!=career_current_bin()){source_text_page=0;source_text_bin=career_current_bin();source_text_bio=true;source_text_presented=false;}
            *screen=MENU;frontend_page=FE_SOURCE_TEXT;return true;
        }
        *screen=MENU;frontend_page=FE_CAREER_FLOW;return true;
    }
    if(career.phase==MW_CAREER_FREE_ROAM&&career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&career_profile.ledger.phase==MW_LEDGER_ROAM&&!career_profile.ledger.active_run){
        MwCareerLedgerSummary summary;
        if(mw_career_ledger_summary(&career_profile.ledger,&career_progression,career_current_bin(),&summary)&&summary.rival_ready&&!summary.rival_unlocked){
            if(!mw_career_profile_deliver_challenge(&career_profile,&career_sources,&career_trial)||!career_commit_profile(&career_trial))return false;
        }
    }
    if(!career_phase_pending&&presented_career_phase==career.phase)return true;
    if(career.phase==MW_CAREER_POST_RACE){
        MwCareerStage stage;if(!mw_career_stage(&career_pack,career.step,&stage))return false;
        frontend_event_key=stage.event;race_finish_position=1;
        race_results_showing=true;career_phase_pending=false;presented_career_phase=career.phase;
        *screen=MENU;frontend_page=FE_RACE_RESULT;frontend_selected=0;return true;
    }
    if(career.step<MW_CAREER_STAGES&&loaded_career_step!=career.step){
        MwCareerStage stage;if(!mw_career_stage(&career_pack,career.step,&stage)||
            !select_player_vehicle("BMWM3GTRE46")||!start_native_race(stage.event,true,(uintptr_t)car)||
            !place_race_player(car,height,pose,motion,false))return false;
        race_spawn_pending=false;loaded_career_step=career.step;
    }
    career_phase_pending=false;presented_career_phase=career.phase;
    if(career.phase==MW_CAREER_INTRO_MOVIE||career.phase==MW_CAREER_OUTRO_MOVIE){
        const char *name=mw_career_media(&career,&career_pack);if(!name||!*name)return false;
        for(const char *s=name;*s;s++)if(!((*s>='a'&&*s<='z')||(*s>='0'&&*s<='9')||*s=='_'))return false;
        char path[192];snprintf(path,sizeof(path),ROOT "movies/%s.nvm",name);
        rockport_audio_stop();mw_cinema_stop(&cinema);
        if(!mw_cinema_start(&cinema,path))return false;
        *screen=MOVIE;return true;
    }
    if(career.phase==MW_CAREER_INTRO_NIS||career.phase==MW_CAREER_OUTRO_NIS){
        const char *name=mw_career_media(&career,&career_pack);
#ifdef NFS_STREAMED_WORLD
        if(!name)return false;
        C3D_FrameSync();close_nis_vehicles();opening_cinema.playing=false;
        nis_pending_scene=name;
#else
        player_source_matrix(car,*height,nis_player_source);
        float origin[3]={nis_player_source[12],nis_player_source[13],nis_player_source[14]},ground;
        if(nis_ground(NULL,origin,&ground))origin[2]=ground;
        if(!name||!mw_opening_cinema_begin(&opening_cinema,name,nis_player_source,origin,source_heading(car->heading),nis_ground,NULL,NULL,NULL))return false;
#endif
        nis_camera_ready=false;*screen=NIS;return true;
    }
    if(career.phase==MW_CAREER_RACING){
#ifdef NFS_STREAMED_WORLD
        /* The cinematic may end several sectors away from the starting grid. */
        stream_has_frame=false;stream_blocked=false;stream_load_announced=false;
#endif
        race_spawn_pending=true;*screen=DRIVE;return true;
    }
    if(career.phase==MW_CAREER_CAR_CHOICE){
        (void)mw_playable_race_cancel(&playable_race);*screen=MENU;frontend_page=FE_CAR_CHOICE;frontend_selected=0;return true;
    }
    if(career.phase==MW_CAREER_FREE_ROAM){
        if((!career_profile_loaded||career_profile.ledger.alias_id!=aliases.selected)&&!career_load_profile())return false;
        MwCareerGarageCar owned;MwVehicleSpec spec;
        if(!career_selected_recipe(&owned)||owned.kind!=MW_GARAGE_FACTORY||!mw_vehicle_catalog_find_frontend(&vehicle_catalog,owned.frontend_key,&spec)||!select_player_vehicle(spec.id))return false;
        (void)mw_playable_race_cancel(&playable_race);
        if(!switch_career_world(career_current_bin()))return false;
        race_base_bin=career_current_bin();
        *screen=MENU;frontend_page=FE_SAFEHOUSE;frontend_selected=2;return true;
    }
    return false;
}
static bool start_or_resume_career(bool resume)
{
    bool exists=load_career();if(career_save_blocked){frontend_notice="CAREER SAVE IS READ ONLY";return false;}
    if(resume){
        if(!exists){frontend_notice="NO SAVED CAREER FOR THIS ALIAS";return false;}
        if(career.phase==MW_CAREER_RACING&&!mw_career_retry(&career,&career_pack))return false;
    }else{
        if(exists){frontend_notice="LOAD THIS CAREER OR CREATE A NEW ALIAS";return false;}
        if(!mw_career_start(&career,&career_pack,aliases.selected)||!save_career())return false;
    }
    loaded_career_step=UINT32_MAX;career_phase_pending=true;presented_career_phase=MW_CAREER_INACTIVE;
    career_playing=true;race_results_showing=false;
    if(career.phase==MW_CAREER_FREE_ROAM&&career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&(career_profile.pending_event||career_profile.ledger.active_run))profile_resume_requested=true;
    return true;
}
static bool race_active(void)
{
    return scripted_opening()||(playable_race.phase!=MW_PLAYABLE_EMPTY&&playable_race.phase!=MW_PLAYABLE_CANCELLED&&playable_race.phase!=MW_PLAYABLE_FINISHED);
}
static void open_pause_menu(Screen *screen)
{
    if(*screen==DRIVE){
        if(playable_race.phase==MW_PLAYABLE_RUNNING||playable_race.phase==MW_PLAYABLE_COUNTDOWN)
            (void)mw_playable_race_pause(&playable_race);
        frontend_page=FE_PAUSE;frontend_selected=0;
    }
    *screen=MENU;
}
static void enter_near_destination(Screen *screen,DriveState *car)
{
    if(!screen||!car||*screen!=DRIVE||!has_near_destination||race_active()||patrol_active())return;
    *screen=MENU;frontend_selected=0;frontend_notice=NULL;
    if(near_destination.kind==MW_DEST_SAFEHOUSE)frontend_page=FE_SAFEHOUSE;
    else if(near_destination.kind==MW_DEST_SHOP){frontend_page=FE_SHOP;shop_world_admitted=true;}
    else if(near_destination.kind==MW_DEST_CARLOT){frontend_page=FE_PAUSE;*screen=GARAGE;}
    else {
        if(career_playing&&career_profile_loaded&&career_profile.unlock_initial_pending){
            frontend_page=FE_RIVAL;frontend_selected=1;return;
        }
        frontend_event_key=near_destination.event;race_from_drive=true;
#ifdef NFS_STREAMED_WORLD
        race_base_bin=world_state.bin;
#endif
        if(prepare_race_setup(frontend_event_key,(uintptr_t)car))frontend_page=FE_RACE_SETUP;
        else {frontend_page=FE_PAUSE;frontend_notice="RACE RULES NOT AVAILABLE YET";}
    }
}
#ifdef NFS_STREAMED_WORLD
#include "mw_pursuit_runtime.inc"
static bool street_contact(const DriveState *before,DriveState *car,float *height,RoadPose *pose)
{
    if(!source_player_pose_ready)return false;
    bool struck=false;
    for(unsigned i=0;i<STREET_COUNT;i++){
        MwTrafficCar *c=street_cars+i;
        if(!c->active)continue;
        float x=c->position[2]-road.origin[0],z=c->position[0]-road.origin[2];
        if(fabsf(x-car->x)>15||fabsf(z-car->z)>15)continue;
        MwPursuitCar traffic=street_body(c);
        float correction_x,correction_z;
        if(!mw_police_stop(before,car,*height,NULL,&traffic,&correction_x,&correction_z))continue;
        if(mw_driving_app_correct_contact(source_player,correction_x,correction_z)){
            /* The correction points away from the traffic car. Exclude
               stationary overlaps and traffic striking a parked player. */
            float f=sinf(car->heading),cdir=cosf(car->heading);
            float vx=car->speed*f+car->lateral_speed*cdir;
            float vz=car->speed*cdir-car->lateral_speed*f;
            float push=vx*correction_x+vz*correction_z;
            float other=c->speed*(c->forward[2]*correction_x+c->forward[0]*correction_z);
            if(push<0&&push<other)struck=true;
            (void)mw_driving_app_patrol_contact(source_player,-correction_x,-correction_z,
                c->speed*c->forward[2],c->speed*c->forward[0],false);
            (void)source_player_sync(car,height,pose);
        }
    }
    return struck;
}
#include "mw_patrol_runtime.inc"
#endif
static bool restore_race_base(void)
{
    if(race_base_bin>=2&&race_base_bin<=16)return switch_career_world(race_base_bin);
    return restore_exploration();
}
static char release_prompt[64];
static void release_impounded_car(uint32_t handle)
{
    static uint32_t alias,slot;
    static uint64_t generation;
    MwReleaseQuote quote;
    if(!mw_impound_quote(&career_profile,handle,&quote)){
        frontend_notice="WIN EVENTS OR USE A RELEASE MARKER";return;
    }
    if(frontend_notice!=release_prompt||slot!=handle||alias!=aliases.selected||generation!=career_profile.generation){
        alias=aliases.selected;slot=handle;generation=career_profile.generation;
        if(quote.marker)snprintf(release_prompt,sizeof(release_prompt),"A AGAIN TO USE RELEASE MARKER");
        else snprintf(release_prompt,sizeof(release_prompt),"A AGAIN TO RELEASE FOR $%lu",(unsigned long)quote.fee);
        frontend_notice=release_prompt;return;
    }
    frontend_notice=mw_impound_release(&career_profile,&career_sources,handle,&career_trial)&&
        career_commit_profile(&career_trial)?"RELEASED - SELECT CAR":"RELEASE FAILED";
}
static bool cancel_race(void)
{
    bool pending=career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&career_profile.pending_event;
    bool owns_run=career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&career_profile.ledger.active_run;
    if(owns_run&&!pending){
        /* Quit is an actual Abandoned context, not a successful completion.
           Persist the source commands before restoring any world groups. */
        if(!career_queue_result_done(true)){frontend_notice="PROFILE COULD NOT BE SAVED";return false;}
        pending=true;
    }
    if(pending){
        MwCareerSeriesTransition plan;MwEventDefinition original;
        if(!mw_career_profile_pending_transition(&career_profile,&career_sources,&plan)||!mw_event_catalog_find(&event_catalog,plan.commands[0].argument,&original))return false;
    }
    (void)mw_playable_race_cancel(&playable_race);(void)mw_race_session_cancel(&race_session);
    rockport_call_stop();mw_story_engine_reset(&story_engine);
    C3D_FrameSync();reset_opening_actors();
    if(!(pending?switch_career_world(career_current_bin()):restore_race_base()))return false;
    if(pending&&!career_profile.pending_activity){
        if(!mw_career_profile_acknowledge_roam(&career_profile,&career_sources,&career_trial)||!career_commit_profile(&career_trial)){frontend_notice="PROFILE COULD NOT BE SAVED";return false;}
    }
    /* Leaving a queued Activity.Run keeps its target/old result durable. Resume
       must admit that exact activity; changing menus never fabricates its end. */
    profile_run=0;profile_racing=false;profile_result_recorded=false;
    career_playing=false;career_phase_pending=false;race_results_showing=false;return true;
}
int main(void)
{
    /* Request libctru's supported New 3DS performance mode. The immediate
     * playable-frame-rate target assumes New 3DS speedup is enabled. */
    osSetSpeedupEnable(true);
    gfxInitDefault();gfxSet3D(false);consoleInit(GFX_BOTTOM,NULL);gfxSetDoubleBuffering(GFX_BOTTOM,false);
#ifdef NFS_ROMFS
    if(R_FAILED(romfsInit())){
        printf("Cannot mount installed game data.\nPress START to exit.");
        while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;gspWaitForVBlank();}
        gfxExit();return 1;
    }
    mkdir("sdmc:/3ds",0777);
    mkdir(SAVE_ROOT,0777);
    /* NDSP borrows the component across music and cinematic restarts. */
    struct stat firmware;
    uint8_t *component=NULL;
    if(stat("sdmc:/3ds/dspfirm.cdc",&firmware)!=0||firmware.st_size==0){
        size_t bytes=0;
        component=read_file(ROOT "opendsp.cdc",&bytes);
        if(component&&bytes==222528)ndspUseComponent(component,(u32)bytes,0xff,0xff);
    }
#endif
    srand((unsigned)osGetTime());
    rockport_audio_seed((unsigned)rand());
    rockport_options_load(&options, SAVE_ROOT);
    driving_view = options.camera;
    rockport_audio_trax(options.trax);
    rockport_audio_mix(options.speech, options.effects);
    rockport_audio_levels(options.music, options.engine);
    bool ok=initialize();load_aliases();Screen screen=MENU;unsigned selected=0;
    (void)mw_menu_camera_focus(&menu_camera,MW_MENU_CAREER,true);
    DriveState car;drive_reset(&car,road.spawn[0],road.spawn[2],road.heading);float height=road.spawn[1];bool edge=false;
    RoadPose pose={.height=height,.normal={0,1,0}};
    MwUiPanel panel=MW_UI_NAVIGATION;
    if (ok) {
        gfxSetScreenFormat(GFX_BOTTOM,GSP_RGB565_OES);
        gfxSetDoubleBuffering(GFX_BOTTOM,true);
        MwUiModel ui=ui_model(screen,selected,&car,height,edge,panel,0);draw_ui(&ui,&car);
    }
    else printf("NFS MW Rockport v%s\n\n%s\n\nExtract the complete ZIP\nto the SD card root.\n\nSTART: exit\n",BUILD_VERSION,error);
    WheelMotion motion={0},garage_motion={0},stationary={0};float garage_steering=0;bool orbit=true;
    u64 previous=osGetTime(),last_status=previous,fps_start=previous;unsigned fps_frames=0;float rotation=.65f;
#ifdef NFS_QA_CINEMATIC
    if(ok)(void)start_or_resume_career(true); /* Isolated QA profile only. */
#endif
    u64 menu_motion_start=0;
    bool menu_moving=false;
    while (aptMainLoop()) {
        FrontendPage old_page=frontend_page;
        unsigned old_selection=frontend_selected;
        u64 cpu_begin=svcGetSystemTick();
        if(screen==MENU&&frontend_page==FE_TITLE&&!original_title&&original_title_available){
            C3D_FrameSync();original_title=mw_frontend_original_open(ROOT "frontend-original");
            original_title_enabled=original_title!=NULL;original_title_available=original_title_enabled;
        }
        refresh_original_menu(screen);
        hidScanInput();u32 down=hidKeysDown(),held=hidKeysHeld();Screen before=screen;bool ui_changed=false,resume_drive=false;
        if (!ok) { if (down&KEY_START) break;gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();continue; }
        float source_player_position[3]={car.x+road.origin[0],-(car.z+road.origin[2]),height+road.origin[1]};
        bool old_near=has_near_destination;uint32_t old_key=near_destination.key;
        has_near_destination=screen==DRIVE&&near_player_destination(source_player_position,&near_destination);
        ui_changed=old_near!=has_near_destination||(has_near_destination&&old_key!=near_destination.key);
        if (screen==MENU) {
            bool accept=!!(down&KEY_A);
            bool original_menu_input=original_menu_active(screen);
            if((down&KEY_TOUCH)&&(!original_menu_input||frontend_page==FE_MAIN)&&!(frontend_page==FE_TITLE&&original_title_enabled)&&
               !(down&(KEY_A|KEY_B|KEY_START|KEY_SELECT|KEY_UP|KEY_DOWN|KEY_CPAD_UP|KEY_CPAD_DOWN|KEY_X|KEY_Y))){
                touchPosition touch;hidTouchRead(&touch);
                if(frontend_page==FE_TITLE)accept=true;
                else if(frontend_page==FE_SOURCE_TEXT&&source_text_bio){
                    if(touch.py>=208&&touch.py<227){
                        if(touch.px>=12&&touch.px<154&&source_text_page){source_text_page--;source_text_presented=false;frontend_selected=0;}
                        else if(touch.px>=166&&touch.px<308)accept=true;
                    }
                }
                else if(frontend_icons()){
                    MwMenuAction action;MwMenuTouch intent=mw_menu_layout_touch(&menu_layout,touch.px,touch.py,&action);
                    if(intent!=MW_MENU_TOUCH_NONE)frontend_selected=menu_layout.selected;
                    accept=intent==MW_MENU_TOUCH_ACTIVATE;
                }
                else if(touch.px>=12&&touch.px<308&&touch.py>=73&&touch.py<205){
                    unsigned base=frontend_selected>=6?frontend_selected-5:0;
                    unsigned row=base+(touch.py-73)/22;
                    if(row<frontend_rows()){frontend_selected=row;accept=true;}
                }
            }
            if(!original_menu_input){
                if(down&(KEY_UP|KEY_CPAD_UP))rockport_audio_effect(2,.7f);
                else if(down&(KEY_LEFT|KEY_CPAD_LEFT))rockport_audio_effect(4,.7f);
            }
            if ((frontend_page == FE_OPTIONS || frontend_page == FE_TRAX) && !accept && !(down & KEY_B)) {
                if (down & KEY_DLEFT) adjust_option(frontend_selected, -1);
                else if (down & KEY_DRIGHT) adjust_option(frontend_selected, 1);
            }
            unsigned rows=frontend_rows();
            if(frontend_notice==release_prompt&&(down&~KEY_A))frontend_notice=NULL;
            bool reading_bio=frontend_page==FE_SOURCE_TEXT&&source_text_bio;
            if(rows&&!reading_bio&&!original_menu_input&&(down&(KEY_UP|KEY_CPAD_UP)))frontend_selected=(frontend_selected+rows-1)%rows;
            if(rows&&!reading_bio&&!original_menu_input&&(down&(KEY_DOWN|KEY_CPAD_DOWN)))frontend_selected=(frontend_selected+1)%rows;
            if(frontend_icons()&&rows&&!original_menu_input){
                if(down&(KEY_LEFT|KEY_CPAD_LEFT))frontend_selected=(frontend_selected+rows-1)%rows;
                if(down&(KEY_RIGHT|KEY_CPAD_RIGHT))frontend_selected=(frontend_selected+1)%rows;
            }
            if(original_menu_input){
                (void)mw_frontend_original_select(original_menu,frontend_selected);
                u32 previous_key=(frontend_page==FE_ALIASES||frontend_page==FE_DELETE)?(KEY_UP|KEY_CPAD_UP):(KEY_LEFT|KEY_CPAD_LEFT);
                u32 next_key=(frontend_page==FE_ALIASES||frontend_page==FE_DELETE)?(KEY_DOWN|KEY_CPAD_DOWN):(KEY_RIGHT|KEY_CPAD_RIGHT);
                if(down&previous_key)(void)mw_frontend_original_move(original_menu,-1);
                if(down&next_key)(void)mw_frontend_original_move(original_menu,1);
                frontend_selected=mw_frontend_original_selected(original_menu);
                if((down&KEY_B)&&(frontend_page==FE_ALIAS_MANAGER||frontend_page==FE_ALIASES))(void)mw_frontend_original_back(original_menu);
                else if(accept)(void)mw_frontend_original_accept(original_menu);
                accept=mw_frontend_original_take_action(original_menu,&frontend_selected);
                if(accept){
                    ui_changed=true;
                    if(frontend_selected==UINT32_MAX){
                        if(frontend_page==FE_ALIASES){frontend_page=FE_ALIAS_MANAGER;frontend_selected=alias_manager_selected;}
                        else {frontend_page=FE_MAIN;frontend_selected=4;}
                        accept=false;frontend_notice=NULL;
                    }
                }
            }
            if(frontend_page==FE_TITLE&&(accept||(down&KEY_START))&&
               (!original_title_enabled||mw_frontend_original_can_continue(original_title))){frontend_page=aliases.count?FE_MAIN:FE_ALIASES;alias_picker=ALIAS_PICK_NORMAL;frontend_selected=0;}
            else if(frontend_page==FE_MAIN&&(down&KEY_Y)){
                if(cancel_race()){race_base_bin=1;(void)restore_exploration();screen=DRIVE;}
            }
            else if(frontend_page==FE_CAR_BROWSER&&(down&KEY_Y)){
                MwVehicleSpec spec;const char *id="BMWM3GTRE46";
                if(frontend_selected&&mw_vehicle_catalog_get(&vehicle_catalog,browser_indices[frontend_selected-1],&spec))id=spec.id;
                if(select_player_vehicle(id)&&cancel_race()){race_base_bin=1;(void)restore_exploration();screen=DRIVE;frontend_notice=NULL;}
                else frontend_notice="CAR DATA COULD NOT BE LOADED";
            }
            else if(frontend_page==FE_SOURCE_TEXT&&(down&KEY_X)){if(source_text_page){source_text_page--;source_text_presented=false;}frontend_selected=0;}
            else if(frontend_page==FE_ALIASES&&alias_picker==ALIAS_PICK_NORMAL&&(down&KEY_X)&&frontend_selected)edit_alias(true);
            else if(frontend_page==FE_ALIASES&&alias_picker==ALIAS_PICK_NORMAL&&(down&KEY_Y)&&frontend_selected){alias_delete_id=aliases.aliases[frontend_selected-1].id;frontend_page=FE_DELETE;frontend_selected=1;}
            else if((down&KEY_B)&&!(frontend_page==FE_TITLE&&original_title_enabled)&&!original_menu_input){
                FrontendPage back_page=frontend_page;
                rockport_audio_effect(1,.8f);
                if(frontend_page==FE_RACE_SETUP){
                    (void)mw_race_session_cancel(&race_session);
                    if(race_from_drive){screen=DRIVE;resume_drive=true;}else frontend_page=FE_QUICK;
                }else if(frontend_page==FE_ALIASES&&alias_picker!=ALIAS_PICK_NORMAL){frontend_page=FE_ALIAS_MANAGER;frontend_selected=alias_picker==ALIAS_PICK_LOAD?1:3;}
                else if(frontend_page==FE_ALIAS_MANAGER){frontend_page=FE_MAIN;frontend_selected=4;}
                else if(frontend_page==FE_DELETE)frontend_page=FE_ALIASES;
                else if(frontend_page==FE_CAREER)frontend_page=career_back;
                else if(frontend_page==FE_PAUSE){
                    if(playable_race.phase==MW_PLAYABLE_PAUSED)(void)mw_playable_race_resume(&playable_race);
                    screen=DRIVE;resume_drive=true;
                }
                else if(frontend_page==FE_CAR_CHOICE||frontend_page==FE_PURCHASE)frontend_page=FE_CAR_CHOICE;
                else if(frontend_page==FE_CHAIN){career_playing=false;frontend_page=FE_MAIN;}
                else if(frontend_page==FE_SOURCE_TEXT){if(!source_text_flow)frontend_page=source_text_bio?FE_RIVAL:FE_INBOX;}
                else if(frontend_page==FE_INBOX){
                    if(inbox_from_drive){inbox_from_drive=false;screen=DRIVE;resume_drive=true;}
                    else frontend_page=FE_RIVAL;
                }
                else if(frontend_page==FE_REWARD_CONFIRM)frontend_page=FE_REWARDS;
                else if(frontend_page==FE_REWARDS||frontend_page==FE_CAREER_FLOW)frontend_notice="FINISH THE CAREER REWARD FLOW";
                else if(frontend_page==FE_OWNED_CARS||frontend_page==FE_RIVAL)frontend_page=FE_SAFEHOUSE;
                else if(frontend_page==FE_SHOP_SECTION)frontend_page=FE_SHOP;
                else if(frontend_page==FE_SHOP_PACKAGES)frontend_page=FE_SHOP_SECTION;
                else if(frontend_page==FE_SHOP||frontend_page==FE_SAFEHOUSE)frontend_page=FE_PAUSE;
                else frontend_page=aliases.count?FE_MAIN:FE_TITLE;
                frontend_selected=0;frontend_notice=NULL;
                if(back_page==FE_PURCHASE||back_page==FE_CAR_CHOICE)frontend_selected=starter_row;
                else if(back_page==FE_SHOP_PACKAGES)frontend_selected=shop_performance_type;
                else if(back_page==FE_SHOP_SECTION)frontend_selected=shop_kind;
                else if(back_page==FE_ALIAS_MANAGER)frontend_selected=4;
                else if(back_page==FE_TRAX){frontend_page=FE_OPTIONS;frontend_selected=OPT_TRAX;}
                else if(back_page==FE_OPTIONS&&frontend_page==FE_MAIN)frontend_selected=5;
                else if(back_page==FE_ALIASES&&alias_picker!=ALIAS_PICK_NORMAL)frontend_selected=alias_manager_selected;
            }
            else if(accept){
                if(!original_menu_input)rockport_audio_effect(0,.8f);
                if(frontend_page==FE_ALIAS_MANAGER){
                    unsigned action=frontend_selected;alias_manager_selected=action;
                    /* Immediate original actions may invoke the keyboard or
                     * replace profile data. Release the GPU-owned page first. */
                    close_original_menu();frontend_notice=NULL;
                    if(action==0){
                        edit_alias(false);
                        if(frontend_page==FE_MAIN)frontend_page=FE_ALIAS_MANAGER;
                        frontend_selected=0;
                        if(frontend_notice){alias_picker=ALIAS_PICK_LOAD;frontend_page=FE_ALIASES;}
                    }else if(action==2){
                        bool saved=aliases.selected&&save_aliases(&aliases);
                        if(saved&&career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&!career_commit_profile(&career_profile)){
                            saved=false;frontend_notice="CAREER PROFILE COULD NOT BE SAVED";
                        }
                        if(saved){frontend_page=FE_ALIAS_MANAGER;frontend_selected=2;}
                        else {if(!aliases.selected)frontend_notice="NO ACTIVE ALIAS";alias_picker=ALIAS_PICK_LOAD;frontend_page=FE_ALIASES;frontend_selected=0;}
                    }else{
                        alias_picker=action==3?ALIAS_PICK_DELETE:ALIAS_PICK_LOAD;
                        frontend_page=FE_ALIASES;frontend_selected=0;
                        if(!aliases.count)frontend_notice="NO SAVED ALIASES";
                    }
                }else if(frontend_page==FE_ALIASES){
                    if(alias_picker!=ALIAS_PICK_NORMAL){
                        if(frontend_selected<aliases.count){
                            if(alias_picker==ALIAS_PICK_DELETE){alias_delete_id=aliases.aliases[frontend_selected].id;frontend_page=FE_DELETE;frontend_selected=1;}
                            else {MwAliasStore next=aliases;if(mw_alias_select(&next,next.aliases[frontend_selected].id)&&save_aliases(&next)){frontend_page=FE_ALIAS_MANAGER;frontend_selected=alias_manager_selected;}}
                        }
                    }else if(!frontend_selected)edit_alias(false);
                    else {MwAliasStore next=aliases;if(mw_alias_select(&next,next.aliases[frontend_selected-1].id)&&save_aliases(&next)){frontend_page=FE_MAIN;frontend_selected=0;}}
                }else if(frontend_page==FE_MAIN){
                    if(frontend_selected==3){frontend_page=career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected?FE_OWNED_CARS:FE_CAR_BROWSER;frontend_selected=0;}
                    else {career_back=FE_MAIN;frontend_page=(FrontendPage[]){FE_CAREER,FE_CHALLENGE,FE_QUICK,FE_MAIN,FE_ALIAS_MANAGER,FE_OPTIONS}[frontend_selected];frontend_selected=0;}
                }else if(frontend_page==FE_OWNED_CARS){
                    MwCareerGarageCar owned;MwVehicleSpec spec;uint32_t handle;
                    if(!mw_career_garage_nth(&career_profile.garage,frontend_selected,&handle,&owned))frontend_notice="OWNED CAR COULD NOT BE READ";
                    else if(mw_impound_locked(&career_profile,handle))release_impounded_car(handle);
                    else if(owned.kind!=MW_GARAGE_FACTORY)frontend_notice="FULL PRESET RENDER/PHYSICS NOT READY";
                    else if(!mw_vehicle_catalog_find_frontend(&vehicle_catalog,owned.frontend_key,&spec)||!select_player_vehicle(spec.id))frontend_notice="CAR DATA COULD NOT BE LOADED";
                    else if(!mw_career_profile_select_car(&career_profile,&career_sources,handle,&career_trial)||!career_commit_profile(&career_trial))frontend_notice="PROFILE COULD NOT BE SAVED";
                    else {frontend_notice=NULL;frontend_page=FE_SAFEHOUSE;frontend_selected=1;}
                }else if(frontend_page==FE_REWARDS){
                    if(mw_career_rewards_ready_to_confirm(&career_profile.rewards)){frontend_page=FE_REWARD_CONFIRM;frontend_selected=1;}
                    else {MwCareerRewardCommand command;
                        if(mw_career_profile_claim_reward(&career_profile,&career_sources,frontend_selected,&career_trial,&command)&&career_commit_profile(&career_trial))frontend_notice=NULL;
                        else frontend_notice="MARKER NOT AVAILABLE / SAVE FAILED";
                    }
                }else if(frontend_page==FE_REWARD_CONFIRM){
                    if(frontend_selected){frontend_page=FE_REWARDS;frontend_selected=0;}
                    else if(mw_career_profile_confirm_rewards(&career_profile,&career_sources,true,&career_trial)&&career_commit_profile(&career_trial)){frontend_notice=NULL;frontend_selected=0;}
                    else frontend_notice="REWARD CONFIRMATION COULD NOT BE SAVED";
                }else if(frontend_page==FE_CHAIN){
                    if(frontend_selected){career_playing=false;profile_racing=false;profile_run=0;race_results_showing=false;frontend_page=FE_MAIN;frontend_selected=0;}
                    else {career_playing=true;profile_resume_requested=true;career_phase_pending=false;frontend_notice=NULL;}
                }else if(frontend_page==FE_SOURCE_TEXT){
                    if(!source_text_presented)ui_changed=true;
                    else if(!source_text_last){source_text_page++;source_text_presented=false;frontend_selected=0;}
                    else if(source_text_bio&&!source_text_flow){frontend_page=FE_RIVAL;frontend_selected=0;frontend_notice=NULL;
                    }else if(source_text_bio){
                        if(mw_career_profile_flow_finished(&career_profile,&career_sources,true,&career_trial)&&career_commit_profile(&career_trial)){career_phase_pending=true;frontend_page=FE_CAREER_FLOW;frontend_selected=0;frontend_notice=NULL;}
                        else frontend_notice="CAREER COULD NOT BE SAVED";
                    }else if(mw_career_profile_read_challenge(&career_profile,&career_sources,source_text_bin,&career_trial)&&career_commit_profile(&career_trial)){frontend_page=FE_INBOX;frontend_selected=0;frontend_notice=NULL;}
                    else frontend_notice="MESSAGE COULD NOT BE SAVED";
                }else if(frontend_page==FE_INBOX){
                    unsigned bin=challenge_bin_at(frontend_selected);
                    if(!bin){
                        if(inbox_from_drive){inbox_from_drive=false;screen=DRIVE;resume_drive=true;}
                        else frontend_page=FE_RIVAL;
                        frontend_notice=NULL;frontend_selected=0;
                    }
                    else {source_text_bin=bin;source_text_page=0;source_text_bio=false;source_text_flow=false;source_text_presented=false;frontend_page=FE_SOURCE_TEXT;frontend_selected=0;}
                }else if(frontend_page==FE_RIVAL){
                    if(frontend_selected==1){
                        if(career_profile_loaded&&career_profile.unlock_initial_pending&&
                           (!mw_career_profile_enter_initial_bin(&career_profile,&career_sources,&career_trial)||!career_commit_profile(&career_trial)))frontend_notice="BLACKLIST PROGRESS COULD NOT BE SAVED";
                        else {
                            source_text_bin=career_current_bin();source_text_page=0;source_text_bio=true;source_text_flow=false;source_text_presented=false;
                            frontend_page=FE_SOURCE_TEXT;frontend_selected=0;frontend_notice=NULL;
                        }
                    }else if(frontend_selected==2){inbox_from_drive=false;frontend_page=FE_INBOX;frontend_selected=0;}
                    else if(frontend_selected==3){frontend_page=FE_SAFEHOUSE;frontend_selected=0;}
                    else if(career_profile.ledger.phase==MW_LEDGER_RIVAL_DONE){
                        if(mw_career_profile_accept_rival_done(&career_profile,&career_sources,&career_trial)&&switch_career_world(career_trial.ledger.current_bin)&&career_commit_profile(&career_trial)){race_base_bin=career_current_bin();frontend_notice=NULL;frontend_selected=0;}
                        else {(void)switch_career_world(career_current_bin());frontend_notice="NEXT CAREER BIN NOT ADMITTED";}
                    }else if(career_profile.ledger.rival_unlocked_mask&(1u<<(career_current_bin()-1))){
                        MwCareerProgressionRace rival;
                        if(mw_career_progression_race(&career_progression,career_current_bin(),MW_CAREER_RACES_BOSS,0,&rival)&&mw_race_session_prepare(&race_session,&event_catalog,rival.key,&aliases,(uintptr_t)&car)){
                            frontend_event_key=rival.key;race_from_drive=true;race_base_bin=career_current_bin();frontend_page=FE_RACE_SETUP;frontend_selected=0;frontend_notice=NULL;
                        }else frontend_notice="RIVAL RACE DATA NOT AVAILABLE";
                    }else frontend_notice="COMPLETE RACE AND PURSUIT REQUIREMENTS";
                }else if(frontend_page==FE_CAREER_FLOW){
                    if(career_profile.ledger.phase==MW_LEDGER_RIVAL_BIO)frontend_notice="RIVAL BIOGRAPHY NOT AVAILABLE YET";
                    else if(mw_career_profile_flow_finished(&career_profile,&career_sources,true,&career_trial)&&career_commit_profile(&career_trial)){frontend_notice=NULL;frontend_selected=0;career_phase_pending=true;}
                    else frontend_notice="CAREER FLOW COULD NOT BE SAVED";
                }else if(frontend_page==FE_CAR_BROWSER){
                    MwVehicleSpec spec;const char *id="BMWM3GTRE46";
                    if(frontend_selected&&mw_vehicle_catalog_get(&vehicle_catalog,browser_indices[frontend_selected-1],&spec))id=spec.id;
                    if(select_player_vehicle(id)){screen=GARAGE;frontend_notice=NULL;wheel_motion_reset(&garage_motion);}
                    else frontend_notice="CAR DATA COULD NOT BE LOADED";
                }else if(frontend_page==FE_QUICK&&quick_event_count){
                    if(prepare_race_setup(quick_event_keys[frontend_selected],(uintptr_t)&car)){
                        frontend_event_key=quick_event_keys[frontend_selected];race_from_drive=false;
                        frontend_page=FE_RACE_SETUP;frontend_selected=0;frontend_notice=NULL;
                    }else frontend_notice="SELECT AN ALIAS FIRST";
                }else if(frontend_page==FE_RACE_SETUP){
                    if(!frontend_selected){
                        bool native_career=race_from_drive&&race_base_bin!=1&&career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected;
                        if(native_career&&!mw_career_ledger_event_available(&career_profile.ledger,&career_progression,frontend_event_key)){frontend_notice="CAREER RACE IS LOCKED";}
                        else if(start_native_race(frontend_event_key,false,(uintptr_t)&car)){career_playing=native_career;profile_racing=native_career;profile_run=0;profile_result_recorded=false;screen=DRIVE;resume_drive=true;}
                        else frontend_notice="RACE DATA COULD NOT BE LOADED";
                    }else{
                        (void)mw_race_session_cancel(&race_session);
                        if(race_from_drive){screen=DRIVE;resume_drive=true;}else frontend_page=FE_QUICK;frontend_selected=0;
                    }
                }else if(frontend_page==FE_PAUSE){
                    if(frontend_selected==0){
                        if(playable_race.phase==MW_PLAYABLE_PAUSED)(void)mw_playable_race_resume(&playable_race);
                        screen=DRIVE;resume_drive=true;
                    }else if(frontend_selected==1){
                        if(race_active()){if(cancel_race())frontend_page=FE_MAIN;}
                        else if(patrol_active())frontend_notice="EVADE POLICE FIRST";
                        else frontend_page=FE_SAFEHOUSE;
                    }else {if(cancel_race())frontend_page=FE_MAIN;}
                    frontend_selected=0;
                }else if(frontend_page==FE_SAFEHOUSE){
                    if(frontend_selected==0){career_back=FE_SAFEHOUSE;frontend_page=career_profile_loaded?FE_RIVAL:FE_CAREER;}
                    else if(frontend_selected==1){if(career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected)frontend_page=FE_OWNED_CARS;else frontend_notice="RESUME CAREER TO LOAD OWNED CARS";}
                    else if(frontend_selected==2){screen=DRIVE;resume_drive=true;}
                    else frontend_page=FE_MAIN;
                    frontend_selected=frontend_page==FE_RIVAL&&career_profile.unlock_initial_pending?1:0;
                }else if(frontend_page==FE_SHOP){
                    shop_kind=frontend_selected;shop_section=shop_categories[shop_kind];frontend_page=FE_SHOP_SECTION;
                    frontend_selected=0;
                }else if(frontend_page==FE_CAREER){
                    if(start_or_resume_career(frontend_selected==1)){frontend_notice=NULL;ui_changed=true;}
                }else if(frontend_page==FE_CAR_CHOICE){
                    starter_row=frontend_selected;
                    preview_row=starter_row;
                    if(preview_starter(starter_row)){
                        frontend_page=FE_PURCHASE;frontend_selected=1;frontend_notice=NULL;
                    }else frontend_notice="CAR DATA COULD NOT BE LOADED";
                }else if(frontend_page==FE_PURCHASE){
                    if(frontend_selected){frontend_page=FE_CAR_CHOICE;frontend_selected=starter_row;frontend_notice=NULL;}
                    else{
                        MwCareer next=career;MwCareerCar choice;
                        if(!mw_career_car(&career_pack,starter_row,&choice)||
                           !mw_career_select_car(&next,&career_pack,choice.key))frontend_notice="INVALID STARTER CAR";
                        else if(!mw_career_purchase(&next,&career_pack))frontend_notice="NOT ENOUGH CASH";
                        else if(!save_career_state(&next))frontend_notice="CAREER COULD NOT BE SAVED";
                        else {career=next;career_playing=true;career_phase_pending=true;frontend_notice=NULL;}
                    }
                }else if(frontend_page==FE_RACE_RESULT){
                    if(!frontend_selected){
                        race_results_showing=false;
                        if(profile_racing){
                            if(!career_record_profile_result()){race_results_showing=true;frontend_notice="CAREER RESULT COULD NOT BE SAVED";}
                            else if(!career_queue_result_done(race_finish_position!=1)){race_results_showing=true;frontend_notice="CAREER TRANSITION COULD NOT BE SAVED";}
                            else if(!career_dispatch_pending(&screen,&car)){frontend_page=FE_CHAIN;frontend_selected=0;frontend_notice="CAREER ACTIVITY COULD NOT BE LOADED";}
                            else resume_drive=screen==DRIVE;
                        }else if(career_playing&&race_finish_position==1){
                            MwCareer next=career;
                            bool recorded=next.phase==MW_CAREER_POST_RACE||mw_career_race_result(&next,&career_pack,frontend_event_key,true);
                            if(recorded&&mw_career_outro_ready(&next,&career_pack)&&save_career_state(&next)){
                                career=next;career_phase_pending=true;
                            }else {race_results_showing=true;frontend_notice="CAREER RESULT COULD NOT BE SAVED";}
                        }else if(career_playing){race_results_showing=true;frontend_notice="WIN THIS RACE TO CONTINUE CAREER";}
                        else {(void)restore_race_base();screen=DRIVE;resume_drive=true;}
                    }else if(frontend_selected==1){
                        if(profile_racing){
                            if(career_profile.ledger.phase!=MW_LEDGER_ROAM)frontend_notice="CONTINUE TO THE BLACKLIST";
                            else if(!career_record_profile_result())frontend_notice="CAREER RESULT COULD NOT BE SAVED";
                            else {
                                unsigned previous_position=race_finish_position;
                                if(!start_native_race(frontend_event_key,false,(uintptr_t)&car)){race_finish_position=previous_position;frontend_notice="RACE DATA COULD NOT BE LOADED";}
                                else if(!career_cancel_profile_race()){
                                    (void)mw_playable_race_cancel(&playable_race);race_spawn_pending=false;race_finish_position=previous_position;frontend_notice="CAREER RESULT COULD NOT BE SAVED";
                                }else {profile_racing=true;career_playing=true;race_results_showing=false;screen=DRIVE;resume_drive=true;}
                            }
                        }else if(career_playing&&career.phase==MW_CAREER_POST_RACE){
                            frontend_notice="RACE WON - CONTINUE TO THE STORY";
                        }else if(career_playing){
                            race_results_showing=false;
                            (void)mw_career_retry(&career,&career_pack);loaded_career_step=UINT32_MAX;career_phase_pending=true;
                        }else if(start_native_race(frontend_event_key,false,(uintptr_t)&car)){race_results_showing=false;screen=DRIVE;resume_drive=true;}
                    }else {if(cancel_race()){frontend_page=FE_MAIN;frontend_selected=0;}}
                }else if(frontend_page==FE_SHOP_SECTION){
                    if(shop_kind==1&&frontend_selected<7){shop_performance_type=frontend_selected;frontend_page=FE_SHOP_PACKAGES;}
                    else frontend_page=FE_SHOP;
                    frontend_selected=0;frontend_notice=NULL;
                }else if(frontend_page==FE_SHOP_PACKAGES){
                    MwShopPrice price;bool unlocked;
                    if(!shop_quote_at(frontend_selected,&price)){frontend_page=FE_SHOP_SECTION;frontend_selected=shop_performance_type;frontend_notice=NULL;}
                    else if(!shop_career_unlocked(&price,&unlocked))frontend_notice="SHOP DATA IS NOT READY FOR THIS SAVE";
                    else if(!unlocked)frontend_notice="THIS PACKAGE IS LOCKED";
                    else {
                        MwCareerPerformanceQuote quote;
                        if(!mw_career_profile_performance_quote(&career_profile,&career_sources,career_profile.garage.selected,shop_performance_type,price.level,&quote))frontend_notice="PACKAGE COULD NOT BE QUOTED";
                        else if(quote.already_installed)frontend_notice="THIS PACKAGE IS ALREADY INSTALLED";
                        else if(career_profile.ledger.cash<quote.cost)frontend_notice="NOT ENOUGH CASH";
#ifdef NFS_STREAMED_WORLD
                        else if(install_shop_package(&price)){
                            snprintf(shop_status,sizeof(shop_status),"INSTALLED  CASH $%lu",(unsigned long)career_profile.ledger.cash);frontend_notice=shop_status;
                        }else frontend_notice="PACKAGE COULD NOT BE INSTALLED OR SAVED";
#else
                        else frontend_notice="PACKAGE INSTALLATION NEEDS THE STREAMED WORLD";
#endif
                    }
                }else if(frontend_page==FE_DELETE){
                    if(!frontend_selected){MwAliasStore next=aliases;if(mw_alias_remove(&next,alias_delete_id))save_aliases(&next);}
                    frontend_page=FE_ALIASES;frontend_selected=0;
                }else if(frontend_page==FE_TRAX){
                    adjust_option(frontend_selected,1);
                }else if(frontend_page==FE_OPTIONS){
                    if (frontend_selected == OPT_CONTROLS) screen = CONTROLS;
                    else if (frontend_selected == OPT_TRAX) {frontend_page=FE_TRAX;frontend_selected=0;}
                    else if (frontend_selected == OPT_EXIT) screen = QUIT;
                    else adjust_option(frontend_selected, 1);
                }else {frontend_page=FE_MAIN;frontend_selected=0;}
            }
        } else if (screen==DRIVE) {
            if(down&KEY_START){
                open_pause_menu(&screen);
            }
            else if(down&KEY_DUP)enter_near_destination(&screen,&car);
            else if(down&KEY_DLEFT){
                navigation_scale=panel==MW_UI_NAVIGATION&&navigation_scale==1?ROAD_MAP_WIDE:1;
                panel=MW_UI_NAVIGATION;ui_changed=true;
            }else if((down&KEY_DRIGHT)&&!patrol_active()&&career_playing&&career_profile_loaded&&!race_active()){
                inbox_from_drive=true;frontend_page=FE_INBOX;frontend_selected=0;
                frontend_notice=career_profile.challenge_inbox?NULL:"NO CHALLENGE MESSAGES";
                screen=MENU;ui_changed=true;
            }
        } else if(screen==MOVIE){
            int status=mw_cinema_update(&cinema);
            if(status==1||((down&(KEY_A|KEY_START))&&cinema.frame!=UINT32_MAX)){
                if(finish_career_media()){mw_cinema_stop(&cinema);screen=MENU;ui_changed=true;}
                else frontend_notice="CAREER COULD NOT BE SAVED";
            }else if(status<0){
                mw_cinema_stop(&cinema);career_playing=false;career_phase_pending=true;
                screen=MENU;frontend_page=FE_CAREER;frontend_selected=1;frontend_notice="MOVIE COULD NOT BE PLAYED";
            }
        }else if(screen==NIS){
            if((down&(KEY_A|KEY_START))&&finish_career_media()){
                C3D_FrameSync();close_nis_vehicles();nis_pending_scene=NULL;
                screen=MENU;ui_changed=true;
            }
        }else if (screen == CONTROLS && (down & (KEY_DLEFT | KEY_DRIGHT))) {
            adjust_option(OPT_CONTROLS, 1);
            ui_changed = true;
        }else if (down&(KEY_B|KEY_START) || (screen==CONTROLS && (down&KEY_A))) screen=MENU;
        /* A controller-driven screen transition takes precedence over touch. */
        if (before!=MENU && (down&KEY_TOUCH) && screen==before && !(down&(KEY_A|KEY_B|KEY_START|KEY_SELECT))) {
            touchPosition touch;hidTouchRead(&touch);
            MwUiModel ui=ui_model(screen,selected,&car,height,edge,panel,held);
            if (screen == CONTROLS && touch.px >= 170 && touch.px < 308 &&
                touch.py >= 130 && touch.py < 156) {
                adjust_option(OPT_CONTROLS, 1);
                ui_changed = true;
            }
            MwUiAction action=mw_ui_touch(&ui,touch.px,touch.py);
            switch (action) {
            case MW_UI_ENTER_DESTINATION:enter_near_destination(&screen,&car);break;
            case MW_UI_OPEN_MENU:if (screen == DRIVE) open_pause_menu(&screen); else screen = MENU; break;
            case MW_UI_SELECT_DRIVE:selected=0;screen=DRIVE;break;
            case MW_UI_SELECT_GARAGE:selected=1;screen=GARAGE;break;
            case MW_UI_SELECT_CONTROLS:selected=2;screen=CONTROLS;break;
            case MW_UI_SELECT_DISPLAY:selected=3;screen=DISPLAY;break;
            case MW_UI_TOGGLE_PISS_FILTER:break;
            case MW_UI_QUIT:selected=4;screen=QUIT;break;
            case MW_UI_TOGGLE_HELP:panel=panel==MW_UI_HELP?MW_UI_NAVIGATION:MW_UI_HELP;break;
            case MW_UI_TOGGLE_DIAGNOSTICS:panel=panel==MW_UI_DIAGNOSTICS?MW_UI_NAVIGATION:MW_UI_DIAGNOSTICS;break;
            default:break;
            }
            ui_changed=ui_changed || action!=MW_UI_NONE;
        }
        if(frontend_page!=FE_SHOP&&frontend_page!=FE_SHOP_SECTION&&frontend_page!=FE_SHOP_PACKAGES)shop_world_admitted=false;
        if (screen==QUIT) break;
        if(!present_career_phase(&screen,&car,&height,&pose,&motion)){
            career_playing=false;screen=MENU;frontend_page=FE_CAREER;frontend_selected=1;
            frontend_notice="CAREER ASSET COULD NOT BE LOADED";ui_changed=true;
        }
        if(screen==MENU&&frontend_page==FE_CAR_CHOICE){
            starter_row=frontend_selected;
            /* Avoid repeated SD or RomFS reads after a failed preview. A retries. */
            if(preview_row!=starter_row){
                preview_row=starter_row;
                frontend_notice=preview_starter(starter_row)?NULL:"CAR DATA COULD NOT BE LOADED";
                ui_changed=true;
            }
        }else if(frontend_page!=FE_PURCHASE)preview_row=MW_CAREER_CARS;
#ifdef NFS_STREAMED_WORLD
        if(screen==DRIVE&&patrol_active()&&!stream_blocked)down&=~KEY_X;
#endif
        if(screen==DRIVE&&career_playing&&career_profile_loaded&&career_profile.ledger.alias_id==aliases.selected&&
           career.phase==MW_CAREER_FREE_ROAM&&mw_impound_locked(&career_profile,career_profile.garage.selected)){
            screen=MENU;frontend_page=FE_OWNED_CARS;frontend_selected=0;
            frontend_notice="IMPOUNDED - SELECT TO RELEASE";ui_changed=true;
        }
        RockportPlacement placement=screen==DRIVE ?
            rockport_placement(before!=DRIVE,resume_drive,race_active(),race_spawn_pending,down&KEY_X) :
            ROCKPORT_KEEP_POSE;
        if (placement==ROCKPORT_ROAM_SPAWN) {
#ifdef NFS_STREAMED_WORLD
            stream_has_frame=false;stream_blocked=false;stream_load_announced=false;
#endif
            if(!patrol_active())memset(&patrol,0,sizeof(patrol));
            drive_reset(&car,road.spawn[0],road.spawn[2],road.heading);height=road.spawn[1];edge=false;
            source_player_spawn_pending=true;source_player_pose_ready=false;
#ifdef NFS_DESTINATION_PROBE_KEY
            /* Emulator admission probe only: use the actual frontend-return
               spawn. A trigger center is not necessarily a legal body spawn.
               Never enabled in the packaged application. */
            for(uint32_t i=0;i<free_roam.count;i++){
                MwDestination d;if(!mw_free_roam_get(&free_roam,i,&d)||d.key!=NFS_DESTINATION_PROBE_KEY)continue;
                drive_reset(&car,d.respawn_position[0]-road.origin[0],-d.respawn_position[1]-road.origin[2],
                    (90+d.respawn_rotation)*.01745329251994329577f);
                height=d.respawn_position[2]-road.origin[1];break;
            }
#endif
            wheel_motion_reset(&motion);
            pose=(RoadPose){.height=height,.normal={0,1,0}};
            (void)road_pose_sample(&road,&wheel_rig,&car,height,&pose);
            reset_player_camera(&car,height);
            spawn_street_cars(&car,height);
        }
        if(placement==ROCKPORT_RACE_GRID){
            if(!place_race_player(&car,&height,&pose,&motion,false)){
                screen=MENU;frontend_page=FE_CAREER;frontend_notice="RACE START COULD NOT BE PLACED";
            }
            race_spawn_pending=false;ui_changed=true;
        }else if(placement==ROCKPORT_RECOVER_GATE){
            if(place_race_player(&car,&height,&pose,&motion,true)){
                edge=false;
#ifdef NFS_STREAMED_WORLD
                stream_has_frame=false;stream_blocked=false;stream_load_announced=false;
#endif
            }else{
                /* A rejected recovery must not freeze a playable race or
                   overwrite an earlier streaming failure diagnostic. */
                static const char message[]="Checkpoint unavailable - position kept";
                svcOutputDebugString(message,sizeof(message)-1);
            }
            ui_changed=true;
        }
        /* A cold career resume deliberately preserves its pose. It still
           needs a valid first view before streaming can admit the world;
           physics/camera stepping cannot initialize it while loading. */
        if(screen==DRIVE&&(!chase.initialized||player_camera_reset_pending)){
            reset_player_camera(&car,height);
#ifdef NFS_STREAMED_WORLD
            stream_has_frame=false;stream_blocked=false;stream_load_announced=false;
#endif
        }
        if(original_title&&frontend_page!=FE_TITLE){
            C3D_FrameSync();mw_frontend_original_close(original_title);original_title=NULL;original_title_enabled=false;
        }
        refresh_original_menu(screen);
        if(!refresh_frontend_platform(screen))frontend_notice="GARAGE SCENE COULD NOT BE LOADED";
        u64 now=osGetTime();float dt=(now-previous)*.001f;previous=now;if (dt>.1f) dt=.1f;
        if(original_title_enabled&&screen==MENU&&frontend_page==FE_TITLE&&
           !mw_frontend_original_step(original_title,dt)){
            original_title_enabled=false;original_title_available=false;
            FILE *diagnostic=fopen(SAVE_ROOT "frontend-load-error.txt","wb");
            if(diagnostic){fprintf(diagnostic,"%s\n",mw_frontend_original_error(original_title));fclose(diagnostic);}
        }
        if(original_menu_active(screen)){
            if(!mw_frontend_original_step(original_menu,dt)){
                original_menu_enabled=false;*original_menu_availability(original_menu_page)=false;
                FILE *diagnostic=fopen(SAVE_ROOT "frontend-load-error.txt","wb");
                if(diagnostic){fprintf(diagnostic,"%s\n",mw_frontend_original_error(original_menu));fclose(diagnostic);}
            }
            play_original_menu_sounds();
        }
        if(screen==NIS){
            MwNisCamera camera;
#ifdef NFS_STREAMED_WORLD
            if(nis_pending_scene&&stream_has_frame&&!stream_blocked&&!admit_pending_nis(&car,height)){
                frontend_notice="CINEMATIC SOURCE ACTORS COULD NOT BE ADMITTED";snprintf(error,sizeof(error),"%s",frontend_notice);stream_blocked=true;ui_changed=true;
                if(!*error)snprintf(error,sizeof(error),"NIS source body/registry admission rejected");
            }
            /* Bootstrap streaming from the admitted player/chase pose. A NIS
               camera needs its first actual actor/ground update; sampling it
               before that update can make the initial view unadmittable and
               prevent the very world load that the cinematic is waiting on. */
            if(!nis_pending_scene&&stream_has_frame&&!stream_blocked&&!nis_vehicles_admitted)
                nis_vehicles_admitted=apply_nis_vehicles(0);
            bool stepped=!nis_pending_scene&&nis_vehicles_admitted&&stream_has_frame&&!stream_blocked&&mw_opening_cinema_step(&opening_cinema,dt,NULL,NULL);
#else
            bool stepped=mw_opening_cinema_step(&opening_cinema,dt,NULL,NULL);
#endif
#ifdef NFS_STREAMED_WORLD
            bool applied=stepped&&apply_nis_vehicles(dt);
            nis_camera_ready=applied&&mw_opening_cinema_bound_camera(&opening_cinema,nis_local_player,NULL,&camera);
#else
            nis_camera_ready=stepped&&mw_opening_cinema_camera(&opening_cinema,nis_player_source,&camera);
#endif
            if(nis_camera_ready){
                nis_near=camera.near_clip;
#ifdef NFS_STREAMED_WORLD
                float ground=0;
                bool road_hit=camera.constrain_world&&nis_ground(NULL,camera.eye,&ground);
#ifdef NFS_QA_NIS_EYE
                FILE *trace_eye=fopen(SAVE_ROOT "qa-eye.csv","a");
                if(trace_eye){
                    fprintf(trace_eye,"%.4f,%u,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%.3f\n",
                        opening_cinema.elapsed,(unsigned)camera.key_index,
                        camera.eye[0],camera.eye[1],camera.eye[2],
                        camera.target[0],camera.target[1],camera.target[2],
                        road_hit?ground:-999.f,camera.roll_source,camera.fov_turn);
                    fclose(trace_eye);
                }
#endif
                if(road_hit&&ground-camera.eye[2]<=2.f)
                    camera.eye[2]=fmaxf(camera.eye[2],ground+nis_near);
#endif
                for(unsigned a=0;a<3;a++){
                    float eye=a==0?camera.eye[0]:a==1?camera.eye[2]:-camera.eye[1];
                    float at=a==0?camera.target[0]:a==1?camera.target[2]:-camera.target[1];
                    chase.eye[a]=eye-road.origin[a];chase.target[a]=at-road.origin[a];
                }
                chase.fov=camera.fov_turn*(360.f/65536);
                float f[3],length=0;for(unsigned a=0;a<3;a++){f[a]=chase.target[a]-chase.eye[a];length+=f[a]*f[a];}
                length=sqrtf(length);if(length>0){
                    for(unsigned a=0;a<3;a++)f[a]/=length;
                    float roll=camera.roll_source*6.283185307179586f,co=cosf(roll),si=sinf(roll);
                    camera_up[0]=-f[2]*si+f[0]*f[1]*(1-co);
                    camera_up[1]=co+f[1]*f[1]*(1-co);
                    camera_up[2]=f[0]*si+f[2]*f[1]*(1-co);
                }
            }
            if(stepped&&opening_cinema.finished&&finish_career_media()){
                C3D_FrameSync();close_nis_vehicles();nis_pending_scene=NULL;
                screen=MENU;ui_changed=true;
            }
        }else {camera_up[0]=camera_up[2]=0;camera_up[1]=1;}
#ifdef NFS_STREAMED_WORLD
        DriveState saved_car=car;float saved_height=height;
        WheelMotion saved_motion=motion;RoadPose saved_pose=pose;ChaseCamera saved_chase=chase;
        float saved_camera_up[3];memcpy(saved_camera_up,camera_up,sizeof(saved_camera_up));
#endif
        bool knockout_motion_ready=false;
        bool advance_drive=screen==DRIVE && before==DRIVE && dt>0 && !(down&KEY_X)&&
            (!race_active()||playable_race.phase==MW_PLAYABLE_RUNNING||(scripted_opening()&&playable_race.phase==MW_PLAYABLE_FINISHED));
#ifdef NFS_STREAMED_WORLD
        advance_drive=advance_drive && !stream_blocked && stream_has_frame;
#endif
        if (advance_drive) {
            bool cycle_view=(down&KEY_ZR)!=0;
            if(down&KEY_TOUCH){
                touchPosition tap;hidTouchRead(&tap);
                cycle_view|=tap.px>=6&&tap.px<102&&tap.py>=30&&tap.py<170;
            }
            if(cycle_view&&chase_cycle_view(&chase,&camera_asset))driving_view=chase.source.mode;
            circlePosition pad;hidCircleRead(&pad);
            /* KEY_LEFT/RIGHT include digital Circle Pad events. Counting
               those too would force full lock halfway through pad travel. */
            float steering = rockport_steering(options.classic, drive_pad_axis(pad.dx));
            RockportPedals buttons = drive_buttons(held);
            motion.braking=buttons.brake || (buttons.reverse && car.speed>0);
            DriveInput input = {.throttle=buttons.throttle-buttons.reverse,
                .brake=buttons.brake, .steering=-steering, .handbrake=buttons.handbrake};
#ifndef NFS_STREAMED_WORLD
            if(story_engine.blown)input.throttle=0;
#endif
            DriveState previous_car=car;float previous_height=height;
#ifdef NFS_STREAMED_WORLD
            StreamedDriveSurface surface={&collision_world,&road};
            int advanced=-1;
            if(source_player_sync(&car,&height,&pose)){
                MwVehicleRuntimeInput raw={.throttle=fmaxf(input.throttle,0),
                    .brake=input.throttle<0?1:input.brake,.handbrake=input.handbrake?1:0,
                    .steering=steering,.nos_requested=buttons.nitrous};
                MwDrivingAdvance result=mw_driving_app_advance(source_player,&raw,dt,MW_DRIVING_MAX_TICKS);
                if(result.status==MW_DRIVING_OK&&source_player_sync(&car,&height,&pose)){
                    advanced=1;
                    memcpy(motion.angle,source_player_view.wheel_rotation_radians,sizeof(motion.angle));
                }else snprintf(error,sizeof(error),"Source drive: %.140s",mw_driving_app_error(source_player));
            }
            edge=advanced!=1;
            if (advanced<0) { stream_blocked=true;stream_has_frame=false;ui_changed=true; }
#else
            edge=!road_drive_step(&road,&car,&height,input,dt);
#endif
#ifndef NFS_STREAMED_WORLD
            WheelMotion previous_motion=motion;
            if (!wheel_motion_update(&wheel_rig,&motion,&previous_car,&car)) wheel_motion_reset(&motion);
            else if (input.handbrake) (void)wheel_motion_lock_rear(&wheel_rig,&previous_motion,&motion);
#endif
            if (!source_player_pose_ready&&(car.x!=previous_car.x || car.z!=previous_car.z || car.heading!=previous_car.heading || height!=previous_height)) {
                pose=(RoadPose){.height=height,.normal={0,1,0}};
#ifdef NFS_STREAMED_WORLD
                (void)road_pose_sample_with_surface(&road,&wheel_rig,&car,height,&pose,streamed_drive_surface,&surface);
#else
                (void)road_pose_sample(&road,&wheel_rig,&car,height,&pose);
#endif
            }
        }
        if(advance_drive){
#ifdef NFS_STREAMED_WORLD
            if(source_player_pose_ready){
                update_player_camera(dt, drive_buttons(held).look_back);
            }else (void)chase_step(&chase,&car,height,dt);
#else
            (void)chase_step(&chase,&car,height,dt);
#endif
        }
        if(advance_drive)update_street_cars(&car,height,dt);
#ifdef NFS_STREAMED_WORLD
        if(advance_drive&&opening_actors.running){
            StreamedDriveSurface surface={&collision_world,&road};
            DriveState old_racers[MW_RACE_AI_ACTORS],old_police[MW_PURSUIT_COPS];
            for(unsigned i=0;i<opening_actors.race.count;i++)old_racers[i]=opening_actors.race.actors[i].motion;
            for(unsigned i=0;i<MW_PURSUIT_COPS;i++)old_police[i]=opening_actors.pursuit.actors[i].motion;
            knockout_motion_ready = rockport_race_motion(&opening_actors, &car, height,
                &saved_car, saved_height, road.origin, (uint64_t)lroundf(dt*1000000),
                opening_actor_drive, &surface);
            for(unsigned i=0;i<opening_actors.race.count;i++){
                opponent_visuals[i].wheels.braking=lamp_decelerating(old_racers[i].speed,opening_actors.race.actors[i].motion.speed,dt);
                (void)wheel_motion_update(&opponent_visuals[i].rig,&opponent_visuals[i].wheels,old_racers+i,&opening_actors.race.actors[i].motion);
            }
            for(unsigned i=0;i<MW_PURSUIT_COPS;i++)if(opening_actors.pursuit.actors[i].active){
                police_wheels[i].braking=lamp_decelerating(old_police[i].speed,opening_actors.pursuit.actors[i].motion.speed,dt);
                (void)wheel_motion_update(&police_visual.rig,police_wheels+i,old_police+i,&opening_actors.pursuit.actors[i].motion);
            }
        }
#endif
        RockportCall call = update_audio(screen, down, &car, height, dt);
        if (call == AUDIO_CALL_FAILED) frontend_notice = "PHONE AUDIO COULD NOT BE PLAYED";
        /* Preserve the original 8s takeover and 3s exit even if the device
           cannot play the call. A late failure cannot restart the timer. */
        if (call == AUDIO_CALL_PLAYING || call == AUDIO_CALL_FAILED)
            (void)mw_career_call_started(&career);
#ifndef NFS_STREAMED_WORLD
        if(advance_drive){
            story_simulation_clock+=dt;
            if(mw_story_engine_tick(&story_engine,story_simulation_clock))(void)mw_career_engine_blown(&career);
        }
#endif
        if (screen==GARAGE && before==GARAGE) {
            if (down&KEY_Y) orbit=!orbit;
            circlePosition pad;hidCircleRead(&pad);
            garage_steering=-.55f*drive_pad_axis(pad.dx);
            if (held&KEY_A) {
                DriveState a={0},b={.z=dt*.75f};
                if (!wheel_motion_update(&wheel_rig,&garage_motion,&a,&b)) wheel_motion_reset(&garage_motion);
            }
            if (down&KEY_X) { wheel_motion_reset(&garage_motion);garage_steering=0;rotation=.65f; }
        }
        if (screen!=DRIVE && (screen!=GARAGE || orbit)) rotation=fmodf(rotation+dt*.3f,6.2831853f);
        MwMenuAction camera_action=screen==GARAGE?MW_MENU_MY_CARS:frontend_page==FE_RACE_SETUP||frontend_page==FE_QUICK?MW_MENU_QUICK_RACE:frontend_page==FE_CAREER||frontend_page==FE_SAFEHOUSE?MW_MENU_CAREER:MW_MENU_OPTIONS;
        if(screen==MENU&&frontend_icons())camera_action=menu_layout.actions[menu_layout.selected];
        (void)mw_menu_camera_focus(&menu_camera,camera_action,false);
        (void)mw_menu_camera_step(&menu_camera,dt);
        update_frontend_camera(screen,dt);
#ifdef NFS_STREAMED_WORLD_PROBE
        if (screen==DRIVE) {
            const float eye[3]={360,180,-2410};
            for (unsigned a=0;a<3;++a) { chase.eye[a]=eye[a]-road.origin[a];chase.target[a]=chase.eye[a]; }
            chase.target[2]+=10;chase.fov=57.2957795f;
        }
#endif
#ifdef NFS_STREAMED_WORLD
        if ((screen==DRIVE||screen==NIS) && !stream_blocked) {
            /* Present a complete loading frame before any blocking asset IO. */
            bool announce=!stream_has_frame && !stream_load_announced;
            if (announce) { stream_load_announced=true;ui_changed=true; }
            StreamedWorldResult result=announce?STREAMED_WORLD_OK:prepare_streamed_world(&car,screen==NIS);
            if (result==STREAMED_WORLD_OK && !announce) {
                if (!stream_has_frame) ui_changed=true;
                stream_has_frame=true;
            }
            else if (result!=STREAMED_WORLD_OK) {
                StreamedWorldStats stats={0};streamed_world_stats(stream_world,&stats);
                if (stream_cache.collision_error) snprintf(error,sizeof(error),"Collision load (%d)",stream_cache.collision_error);
                else snprintf(error,sizeof(error),"Map load (%d): %.110s",(int)result,stats.detail);
                svcOutputDebugString(error,(s32)strlen(error));
                car=saved_car;height=saved_height;motion=saved_motion;pose=saved_pose;
                chase=saved_chase;if(chase.source_bound)driving_view=chase.source.mode;
                memcpy(camera_up,saved_camera_up,sizeof(camera_up));stream_blocked=true;ui_changed=true;
            }
        }
#endif
        if(screen==DRIVE&&playable_race.phase==MW_PLAYABLE_LOADING){
#ifdef NFS_STREAMED_WORLD
            bool admitted=!stream_blocked&&stream_has_frame&&collision_world.ready&&world_state.event==frontend_event_key;
            if(admitted&&opening_actors.prepared){
                for(unsigned i=0;i<opening_actors.race.count;i++)(void)mw_opening_actors_admit_racer(&opening_actors,i,opponent_visuals[i].mesh.loaded!=0);
                (void)mw_opening_actors_admit_police(&opening_actors,!opening_actors.pursuit.has_event||police_visual.mesh.loaded!=0);
                if(race_session.original_type==3){
                    admitted = rockport_race_admit(&race_session, &opening_actors, &car);
                }
            }
            if(admitted){
                error[0]=0;
                admitted=source_player_sync(&car,&height,&pose);
                /* Initialize the selected source view on the starting grid.
                   The countdown holds physics, so no regular drive step runs. */
                if (admitted) update_player_camera(1.0f/60, false);
                if(!admitted&&!*error)snprintf(error,sizeof(error),"Race player setup failed");
            }else if(stream_has_frame&&!stream_blocked)
                snprintf(error,sizeof(error),"Race grid: world %08lx event %08lx collision %d",(unsigned long)world_state.event,(unsigned long)frontend_event_key,collision_world.ready);
            if(admitted&&screen==DRIVE&&mw_playable_race_admit(&playable_race,true,true,true)){
                if(!career_admit_profile_race()){
                    (void)mw_playable_race_cancel(&playable_race);frontend_notice="CAREER RACE COULD NOT BE SAVED";
                    screen=MENU;frontend_page=career_profile.pending_event?FE_CHAIN:FE_SAFEHOUSE;frontend_selected=0;
                }
            }else if(stream_has_frame&&!stream_blocked){
                if(admitted)snprintf(error,sizeof(error),"Race session refused grid");
                stream_blocked=true;ui_changed=true;
            }
#endif
        }
#ifdef NFS_STREAMED_WORLD
        /* A failed countdown can retry after X without starting another
           career transaction or consuming a second entry fee. */
        if(screen==DRIVE&&playable_race.phase==MW_PLAYABLE_READY&&stream_has_frame&&!stream_blocked){
            float p[3]={car.x+road.origin[0],-(car.z+road.origin[2]),height+road.origin[1]};
            MwRaceCountdownCommands commands;
            if(!mw_playable_race_source_countdown(&playable_race,(uint32_t)(race_clock_us/250),p,&commands)){
                snprintf(error,sizeof(error),"Countdown initialization failed");
                stream_blocked=true;
            }
            ui_changed=true;
        }
        if(advance_drive&&stream_has_frame&&!stream_blocked&&collision_world.ready){
            if(career_playing&&!patrol_active())pursuit_runtime_motion(&saved_car,saved_height,&car,height);
            bool traffic_hit=street_contact(&saved_car,&car,&height,&pose);
            patrol_update(&screen,&saved_car,&car,&height,&pose,dt,traffic_hit);
            if(screen==MENU)ui_changed=true;
        }
#endif
        bool race_clock_ready=screen==DRIVE;
#ifdef NFS_STREAMED_WORLD
        race_clock_ready=race_clock_ready&&stream_has_frame&&!stream_blocked&&collision_world.ready;
#endif
        if(race_clock_ready&&(playable_race.phase==MW_PLAYABLE_RUNNING||playable_race.phase==MW_PLAYABLE_COUNTDOWN)){
            float p[3]={car.x+road.origin[0],-(car.z+road.origin[2]),height+road.origin[1]};MwPlayableRaceUpdate update={0};
            uint64_t elapsed=(uint64_t)lroundf(dt*1000000);
            /* Native pause-aware clock supplies the recovered 4000Hz boundary.
               Loading and frontend pause never consume countdown/race time. */
            race_clock_us+=elapsed;
            bool progressed=false,knocked_out=false;
            if(race_session.original_type==3&&playable_race.phase==MW_PLAYABLE_RUNNING){
                MwRaceFrameResult result={0};
                if (knockout_motion_ready)
                    progressed = rockport_knockout_step(&playable_race, &opening_actors, &car, elapsed, &result);
                if(progressed){
                    update.finished=result.player_finished;knocked_out=result.player_knocked_out;
                }else if(advance_drive){frontend_notice="RACE PROGRESS COULD NOT BE ADMITTED";snprintf(error,sizeof(error),"%s",frontend_notice);stream_blocked=true;ui_changed=true;}
            }else progressed=mw_playable_race_source_update(&playable_race,(uintptr_t)&car,p,elapsed,(uint32_t)(race_clock_us/250),true,&update);
            if(progressed&&(update.started||update.countdown.number_present))ui_changed=true;
            if(progressed&&(update.finished||knocked_out)&&!scripted_opening()){
                frontend_notice=NULL;
                race_finish_position = rockport_finish_rank(&opening_actors, &race_session.progress, p, knocked_out);
                if(profile_racing){
                    if(!career_record_profile_result())frontend_notice="CAREER RESULT COULD NOT BE SAVED";
                }else if(career_playing&&race_finish_position==1){
                    MwCareer next=career;
                    if(mw_career_race_result(&next,&career_pack,frontend_event_key,true)&&save_career_state(&next))career=next;
                    else frontend_notice="CAREER RESULT COULD NOT BE SAVED";
                }
                race_results_showing=true;screen=MENU;frontend_page=FE_RACE_RESULT;frontend_selected=0;ui_changed=true;
            }
            if(update.started&&opening_actors.prepared&&!mw_opening_actors_start(&opening_actors)){
                frontend_notice="RACE ACTORS COULD NOT BE ADMITTED";snprintf(error,sizeof(error),"%s",frontend_notice);stream_blocked=true;ui_changed=true;
            }
        }
        if(screen==DRIVE&&career_playing&&career.phase==MW_CAREER_RACING&&advance_drive){
            float p[3]={car.x+road.origin[0],-(car.z+road.origin[2]),height+road.origin[1]};
            {
                MwCareerStage stage;MwCareerTrigger trigger;
                if(mw_career_stage(&career_pack,career.step,&stage)&&stage.trigger&&
                   mw_career_trigger_get(&career_pack,stage.trigger,&trigger)){
                    MwEventNode node={.key=trigger.key,.present=trigger.present,.rotation=trigger.rotation,.radius=trigger.radius};
                    memcpy(node.position,trigger.position,sizeof(node.position));memcpy(node.dimensions,trigger.dimensions,sizeof(node.dimensions));
                    double entry;bool entered=trigger.present&16u?
                        mw_playable_race_width_sweep(&node,trigger.width,source_player_position,p,1,&entry):mw_playable_race_sweep(&node,source_player_position,p,1,&entry);
                    if(entered&&mw_career_trigger_enter(&career,&career_pack,trigger.key)){
                        if(career.flags&MW_CAREER_SABOTAGE){
#ifdef NFS_STREAMED_WORLD
                            MwDrivingStoryCommand command={MW_DRIVING_STORY_SABOTAGE,5};MwDrivingStoryReceipt receipt;
                            if(!source_player||!mw_driving_app_story_command(source_player,&command,&receipt)){
                                frontend_notice="ENGINE EVENT COULD NOT BE DELIVERED";snprintf(error,sizeof(error),"%s",frontend_notice);stream_blocked=true;ui_changed=true;
                            }else story_engine.deadline=receipt.deadline;
#else
                            (void)mw_story_engine_sabotage(&story_engine,story_simulation_clock,5);
#endif
                        }
                        ui_changed=true;
                    }
                }
                MwCareer next=career;
                if(mw_career_tick(&next,&career_pack,(uint64_t)lroundf(dt*1000000))){
                    if(next.phase==career.phase)career=next;
                    else if(save_career_state(&next)){
                        career=next;(void)mw_playable_race_cancel(&playable_race);
                        race_results_showing=false;career_phase_pending=true;screen=MENU;ui_changed=true;
                    }else frontend_notice="CAREER COULD NOT BE SAVED";
                }
            }
        }
#if defined(NFS_QA_TRACE) && defined(NFS_STREAMED_WORLD)
        static u64 qa_last_trace;
        u64 qa_now=osGetTime();
        if(qa_now-qa_last_trace>=500){
            qa_last_trace=qa_now;StreamedWorldStats stats={0};streamed_world_stats(stream_world,&stats);
#ifdef NFS_QA_SHADOW
            FILE *control=fopen(SAVE_ROOT "qa-shadow-mode.txt","r");
            if(control){unsigned mode;if(fscanf(control,"%u",&mode)==1&&mode<32)mw_shadow_diagnostic_mode=mode;fclose(control);}
#endif
            float visual_ms=0;
#if defined(NFS_ORIGINAL_VISUAL_REFERENCE) || defined(NFS_ORIGINAL_VISUAL_GPU)
            visual_ms=visual_reference.milliseconds;
#endif
            FILE *trace=fopen(SAVE_ROOT "qa-cinematic.log","a");
            if(trace){
                fprintf(trace,"%llu screen=%d phase=%d frame=%d blocked=%d nis=%d result=%d objects=%lu runs=%lu tris=%lu car=%.3f,%.3f,%.3f eye=%.3f,%.3f,%.3f at=%.3f,%.3f,%.3f up=%.3f,%.3f,%.3f fov=%.3f visual_ms=%.3f detail=%s error=%s\n",
                    qa_now,(int)screen,(int)career.phase,stream_has_frame,stream_blocked,nis_camera_ready,(int)stats.result,
                    (unsigned long)stats.visible_instances,(unsigned long)stats.draw_runs,(unsigned long)stats.triangles,
                    car.x,height,car.z,chase.eye[0],chase.eye[1],chase.eye[2],chase.target[0],chase.target[1],chase.target[2],
                    camera_up[0],camera_up[1],camera_up[2],chase.fov,visual_ms,stats.detail,error);
                fclose(trace);
            }
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
            trace=fopen(SAVE_ROOT "qa-shadow.log","a");
            if(trace){
                fprintf(trace,"%llu ready=%d model=%s admitted=%d strips=%u queries=%u rgba=%08lx height=%.6f altitude=%.6f\n",
                    qa_now,player_shadow.model_ready,player_shadow.model_id,player_shadow.ground_admitted,
                    (unsigned)player_shadow.geometry.strip_mask,(unsigned)player_shadow.geometry.queries,
                    (unsigned long)player_shadow.geometry.rgba,player_shadow.state.cached_height,player_shadow.state.altitude);
                fclose(trace);
            }
#ifdef NFS_ORIGINAL_PROJECTED_SHADOW
            trace=fopen(SAVE_ROOT "qa-projected-shadow.log","a");
            if(trace){
                const MwOriginalProjectedShadowGeometry *g=player_projected_shadow.geometry+player_projected_shadow.current;
                fprintf(trace,"%llu ready=%d visible=%d tick=%llu app_tick=%llu strips=%u vertices=%u hull=%u queries=%u rgba=%08lx\n",
                    qa_now,player_projected_shadow.ready,player_projected_shadow.visible,
                    (unsigned long long)player_projected_shadow.last_ticks,(unsigned long long)source_player_view.ticks,
                    (unsigned)g->strip_count,(unsigned)g->vertex_count,(unsigned)g->hull_count,(unsigned)g->queries,(unsigned long)g->rgba);
                fclose(trace);
            }
#endif
#endif
        }
#endif
#ifdef NFS_STREAMED_WORLD
        /* Record once per failed admission, outside the GPU frame. Failure to
           write diagnostics must not hide the visible reason or alter saves. */
        static bool map_failure_logged;
        if(!stream_blocked)map_failure_logged=false;
        else if(!map_failure_logged){
            map_failure_logged=true;
            FILE *log=fopen(SAVE_ROOT "map-load-error.txt","w");
            if(log){
                StreamedWorldStats stats={0};streamed_world_stats(stream_world,&stats);
                fprintf(log,"v0.18 map diagnostics 20261210\nreason=%s\nscreen=%d bin=%u event=%08lx\n"
                    "world_result=%d detail=%s\nnormal=%lu/%lu linear=%lu/%lu linear_free=%lu\n"
                    "sections=%lu models=%lu textures=%lu collision=%d\n",
                    error,(int)screen,(unsigned)world_state.bin,(unsigned long)world_state.event,
                    (int)stats.result,stats.detail,(unsigned long)stats.normal_used,(unsigned long)stats.normal_budget,
                    (unsigned long)stats.linear_used,(unsigned long)stats.linear_budget,(unsigned long)linearSpaceFree(),
                    (unsigned long)stats.source_sections,(unsigned long)stats.resident_models,
                    (unsigned long)stats.resident_textures,stream_cache.collision_error);
                if(source_player)fprintf(log,"physics=%s\n",mw_driving_app_error(source_player));
                fclose(log);
            }
        }
#endif
        /* Only refresh the lower LCD while an icon transition is active.
           Keep the last redraw even if a slow frame skips the entire tween. */
        if(screen!=MENU||(frontend_page!=FE_MAIN&&original_menu_active(screen)))menu_moving=false;
        else if(before!=MENU||old_page!=frontend_page||old_selection!=frontend_selected){
            menu_moving=frontend_icons();
            menu_motion_start=now;
        }
        if(advance_drive
#ifdef NFS_STREAMED_WORLD
           &&stream_has_frame&&!stream_blocked
#endif
        )update_pursuit_heat(dt);
        if (!cinematic_fullscreen(screen)&&(menu_moving || before!=screen || ui_changed || (screen==MENU && down) ||
            ((screen==DRIVE||screen==NIS) && (now-last_status>=200 || (down&KEY_X))))) {
            MwUiModel ui=ui_model(screen,selected,&car,height,edge,panel,held);
            if(menu_moving){
                u64 elapsed=now-menu_motion_start;
                if(!ui.icon_menu||elapsed>=180)menu_moving=false;
                else {
                    unsigned left=180-(unsigned)elapsed;
                    menu_layout.entrance=left*left*100/(180*180);
                }
            }
            draw_ui(&ui,&car);last_status=now;
        }
        const WheelMotion *display_motion=screen==DRIVE?&motion:screen==GARAGE?&garage_motion:&stationary;
        float logic_ms=(float)(svcGetSystemTick()-cpu_begin)*(1000.0f/SYSCLOCK_ARM11);
        simulation_ms+=(logic_ms-simulation_ms)*.1f;
        Screen render_screen=screen;
#ifdef NFS_STREAMED_WORLD
        bool awaiting_world=(screen==DRIVE||screen==NIS)&&!stream_has_frame;
#else
        bool awaiting_world=false;
#endif
        if(awaiting_world||cinematic_loading(screen)){
            upload_ui();
            if(C3D_FrameBegin(C3D_FRAME_SYNCDRAW)){
                C3D_RenderTargetClear(target,C3D_CLEAR_ALL,0x000000ff,0);
                C3D_FrameDrawOn(target);
                present_ui(screen);
                C3D_FrameEnd(0);
            }
            continue;
        }
        upload_ui();
#ifdef NFS_VISUAL_FAST
        if(render_screen==DRIVE||render_screen==NIS){
            if(C3D_FrameBegin(C3D_FRAME_SYNCDRAW)){
                C3D_RenderTarget *display=target;target=visual_scene_target;
                render(render_screen,&car,height,rotation,display_motion,0,&pose);target=display;
                bool shown=mw_visual_treatment_apply(&visual_treatment,&visual_scene_texture,display);
                if(!shown)snprintf(error,sizeof(error),"Original visual treatment could not process frame");
                if(shown&&render_screen==DRIVE)draw_driving_hud(display,car.speed);
                present_ui(screen);C3D_FrameEnd(0);if(shown)++fps_frames;
            }
        }else
#elif defined(NFS_ORIGINAL_VISUAL_REFERENCE) || defined(NFS_ORIGINAL_VISUAL_GPU)
        if(render_screen==DRIVE||render_screen==NIS){
            /* A synchronous transfer queues asynchronously inside a C3D frame.
               Finish an UNLINKED scene first; no untreated top-screen image is
               presented while CPU copy preparation reads the completed pixels. */
            C3D_RenderTarget *display=target;
            bool prepared=false;
            if(C3D_FrameBegin(C3D_FRAME_SYNCDRAW)){
                target=visual_scene_target;
                render(render_screen,&car,height,rotation,display_motion,0,&pose);
                target=display;C3D_FrameEnd(0);C3D_FrameSync();
                visual_scene_gpu_ms=C3D_GetDrawingTime();visual_scene_cpu_ms=C3D_GetProcessingTime();
#ifdef NFS_ORIGINAL_VISUAL_GPU
                prepared=mw_visual_reference_capture(&visual_reference,visual_scene_target);
#else
#ifdef NFS_VISUAL_REFERENCE_ROUNDTRIP
                bool round_trip=true;
#else
                bool round_trip=false;
#endif
                prepared=mw_visual_reference_apply(&visual_reference,visual_scene_target,round_trip);
#endif
            }
            if(C3D_FrameBegin(C3D_FRAME_SYNCDRAW)){
                bool shown=false;
                if(prepared){
#ifdef NFS_ORIGINAL_VISUAL_GPU
                    shown=mw_visual_treatment_draw(&visual_treatment,display,visual_reference.transfer,visual_reference.intensity);
#else
                    shown=mw_visual_treatment_draw_copy(&visual_treatment,display,visual_reference.transfer);
#endif
                }
                if(!shown)snprintf(error,sizeof(error),"Original visual treatment could not process frame");
                if(shown&&render_screen==DRIVE)draw_driving_hud(display,car.speed);
                present_ui(screen);C3D_FrameEnd(0);if(shown)++fps_frames;
            }
        }else
#endif
        if(C3D_FrameBegin(C3D_FRAME_SYNCDRAW)){
            render(render_screen,&car,height,rotation,display_motion,screen==GARAGE?garage_steering:0,&pose);
            if (render_screen == DRIVE) draw_driving_hud(target,car.speed);
            present_ui(screen);C3D_FrameEnd(0);++fps_frames;
        }
        u64 fps_now=osGetTime();
        if (fps_now-fps_start>=1000) { measured_fps=(unsigned)((fps_frames*1000ULL+(fps_now-fps_start)/2)/(fps_now-fps_start));fps_start=fps_now;fps_frames=0; }
    }
#ifdef NFS_STREAMED_WORLD
    mw_driving_app_close(source_player);source_player=NULL;
    world_collision_runtime_close(&collision_world);
    streamed_world_destroy(stream_world);
    free(world_state_bytes);
    mw_scene_pack_close(&scene_pack);
#endif
    if(gpu_ready)C3D_FrameSync();
#ifdef NFS_ORIGINAL_AMBIENT_SHADOW
#ifdef NFS_ORIGINAL_PROJECTED_SHADOW
    mw_player_projected_shadow_close(&player_projected_shadow);
#endif
    mw_player_shadow_close(&player_shadow);
#endif
#if defined(NFS_ORIGINAL_VISUAL_REFERENCE) || defined(NFS_ORIGINAL_VISUAL_GPU)
    mw_visual_treatment_close(&visual_treatment);
    if(visual_scene_target)C3D_RenderTargetDelete(visual_scene_target);
#ifdef NFS_VISUAL_FAST
    if(visual_scene_texture_ready)C3D_TexDelete(&visual_scene_texture);
#endif
    mw_visual_reference_close(&visual_reference);
#endif
    rockport_audio_stop();mw_cinema_stop(&cinema);
    if(gpu_ready)C3D_FrameSync();
    mw_frontend_original_close(original_title);
    mw_frontend_original_close(original_menu);
    reset_opening_actors();free_mesh(&frontend_platform);free_mesh(&traffic_body);
    for(unsigned layer=0;layer<2;layer++)free_mesh(sky_layers+layer);
    for(unsigned i=0;i<5;i++)free_mesh(destination_meshes+i);
    free_mesh(&pending_body);free_mesh(&world);free_mesh(&body);
    wheel_rig_free(&traffic_rig);wheel_rig_free(&wheel_rig);
    if(gpu_ready){

        if(frontend_texture_ready)C3D_TexDelete(&frontend_texture);
        rockport_countdown_close();
        if(frontend_logo_ready)C3D_TexDelete(&frontend_logo_texture);
        if(police_ready)C3D_TexDelete(&police_texture);
        if(gauge_ready)C3D_TexDelete(&gauge_texture);
        if(ui_gpu_ready)C2D_Fini();
        C3D_Fini();
    }
    free(opponent_pack_bytes);free(opponent_pool_bytes);free(ai_potential_bytes);free(race_knockout_bytes);free(pursuit_pack_bytes);free(career_pack_bytes);free(career_progression_bytes);free(career_rewards_bytes);free(career_rivals_bytes);free(career_series_bytes);
    free(shop_prices_bytes);free(shop_baseline_bytes);free(shop_awards_bytes);free(upgrade_parts_bytes);free(performance_bank_bytes);
    free(frontend_camera_bytes);free(frontend_scene_bytes);free(camera_asset_bytes);close_nis_vehicles();mw_opening_cinema_close(&opening_cinema);free(nis_vehicle_plan_bytes);free(race_state_bytes);
    free(traffic_world_bytes);free(vehicle_catalog_bytes);free(menu_icon_bytes);
    free(live_map_bytes);free(destination_icon_bytes);free(free_roam_bytes);free(frontend_art_bytes);free(event_catalog_bytes);
    road_free(&road);road_map_free(&navigation);
    if (program_ready) shaderProgramFree(&program);
    if (world_program_ready) shaderProgramFree(&world_program);
    if (shader) DVLB_Free(shader);
    if (world_shader) DVLB_Free(world_shader);
    free(police_data);
    free(gauge_data);
    mw_ui_assets_free(ui_assets);
#ifdef NFS_ROMFS
    ndspUseComponent(NULL,0,0,0);
    free(component);
    romfsExit();
#endif
    gfxExit();return 0;
}
