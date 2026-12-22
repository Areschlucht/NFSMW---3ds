#include "mw_beginning_audio.h"
#include "mw_story_audio.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(int argc,char **argv)
{
    assert(argc>=4);MwGameAudio game={0};MwBeginningAudio a={0};
    assert(mw_game_audio_start(&game,argv[1]));
    for(int clip=4;clip<argc;++clip){
        MwStoryAudio radio={0};
        assert(mw_radio_start(&radio,argv[clip],&game.stream));
        for(unsigned i=0;i<8000&&!mw_story_audio_finished(&radio);++i){
            mock_game_audio_advance(10,512);
            assert(mw_story_audio_update(&radio));
            mock_movie_audio_yield();
        }
        assert(mw_story_audio_issued_playback(&radio)&&mw_story_audio_finished(&radio));
        mw_story_audio_stop(&radio);
        assert(mock_game_audio_owners()==1);
    }
    const uint32_t keys[]={0x39dae0f8,0x5a784095,0x79054b53,0x5bff2fb0,0xa6ee7a11};
    for(unsigned car=0;car<5;car++){
        assert(mw_beginning_audio_bind(&a,&game,argv[2],keys[car]));
        assert(a.physical_key==keys[car]&&a.engine.loaded&&game.engine_stream.active);
        assert(!mw_beginning_audio_input(&a,NAN,1,true));
        assert(mw_beginning_audio_input(&a,3500,.75f,true));
        for(unsigned i=0;i<5000&&!mock_game_audio_queued(1);i++){assert(mw_game_audio_update(&game));mock_movie_audio_yield();}
        assert(mock_game_audio_queued(1)&&mock_game_audio_queued(1)<=3);
        assert(!mw_beginning_audio_input(&a,NAN,.75f,true)&&!mock_game_audio_queued(1));
        assert(mw_beginning_audio_input(&a,3500,.75f,true));
        for(unsigned i=0;i<5000&&!mock_game_audio_queued(1);i++){assert(mw_game_audio_update(&game));mock_movie_audio_yield();}
        Thread engine_worker = game.engine_stream.worker;
        assert(mw_game_audio_change_music(&game, argv[1]));
        assert(game.engine_stream.worker == engine_worker && mock_game_audio_queued(1));
        for(unsigned i=0;i<5000&&!mock_game_audio_queued(0);i++){
            assert(mw_game_audio_update(&game));mock_movie_audio_yield();
        }
        assert(mock_game_audio_queued(0) && mock_game_audio_owners()==1);
        if(!car){
            MwStoryAudio speech={0};assert(mw_story_audio_start_shared(&speech,argv[3],10,&game.stream));
            for(unsigned i=0;i<5000&&!mw_story_audio_issued_playback(&speech);i++){
                assert(mw_story_audio_update(&speech)&&mw_game_audio_update(&game));mock_movie_audio_yield();
            }
            assert(mw_story_audio_issued_playback(&speech)&&mock_game_audio_queued(10)&&mock_game_audio_queued(1)&&mock_game_audio_queued(0)&&mock_game_audio_owners()==1);
            for(unsigned i=0;i<8000&&!mw_story_audio_finished(&speech);i++){
                mock_game_audio_advance(10,512);assert(mw_story_audio_update(&speech));mock_movie_audio_yield();
            }
            assert(mw_story_audio_finished(&speech));mw_story_audio_stop(&speech);
            assert(!mock_game_audio_queued(10)&&mock_game_audio_queued(1)&&mock_game_audio_queued(0)&&mock_game_audio_owners()==1);
        }
        assert(mw_beginning_audio_input(&a,0,0,false)&&!mock_game_audio_queued(1));
    }
    assert(!mw_beginning_audio_bind(&a,&game,argv[2],0x12345678));
    assert(!a.active&&!a.engine.loaded&&!game.engine_stream.active&&!mock_game_audio_queued(1));
    assert(game.active&&mock_game_audio_owners()==1);
    mw_beginning_audio_close(&a);mw_game_audio_stop(&game);assert(!mock_game_audio_owners());
    mock_movie_audio_fail_init(true);assert(mw_game_audio_start(&game,argv[1])&&mw_game_audio_muted(&game));
    MwStoryAudio speech={0};assert(!mw_story_audio_start_shared(&speech,argv[3],10,&game.stream));
    assert(!speech.active&&!speech.speech.audio&&!mw_story_audio_issued_playback(&speech));
    assert(!mw_beginning_audio_bind(&a,&game,argv[2],keys[0]));mw_game_audio_stop(&game);mock_movie_audio_fail_init(false);
    puts("Beginning audio: all five physical-key engines, simultaneous original phone/music/engine, independent speech EOF, disable, model switch and missing-model silence passed.");
    return 0;
}
