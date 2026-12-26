/* Private asset integration. Use the actual Rockport mixer and decoder workers,
   replacing only the hardware device. */
#include "rockport_audio.h"
#include <3ds.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void wait_channel(RockportAudioFrame frame, unsigned channel)
{
    for(unsigned n=0;n<8000 && !mock_game_audio_queued(channel);++n) {
        assert(rockport_audio_update(frame)!=AUDIO_CALL_FAILED);
        mock_movie_audio_yield();
    }
    assert(mock_game_audio_queued(channel) && mock_game_audio_owners()==1);
}

int main(void)
{
    RockportAudioFrame drive={.driving=true,.player_ready=true,.vehicle=0x39dae0f8,
        .speed_mps=35,.rpm=3500,.throttle=.75f,.race_event=0x42938ce2,
        .world_x=-4040,.world_y=240};
    rockport_audio_update((RockportAudioFrame){0});
    wait_channel(drive,0);
    wait_channel(drive,1);
    assert(mock_game_audio_queued(9));
    if (getenv("TEST_SHIFTS")) {
        drive.gear=2;
        drive.rpm=8000;
        rockport_audio_update(drive);
        assert(!mock_game_audio_queued(4));
        drive.gear=3;
        rockport_audio_update(drive);
        assert(mock_game_audio_queued(4) && mock_game_audio_gain(4,0)==22500.f/32767);
        mock_game_audio_advance(4,40000);
        rockport_audio_update(drive);
        assert(!mock_game_audio_queued(4));
        drive.gear=2;
        rockport_audio_update(drive);
        assert(mock_game_audio_queued(4) && mock_game_audio_gain(4,0)==18000.f/32767);
        rockport_audio_update((RockportAudioFrame){.driving_overlay=true});
        drive.gear=3;
        rockport_audio_update(drive);
        assert(!mock_game_audio_queued(4));
        drive.vehicle=0x5a784095;
        drive.gear=2;
        rockport_audio_update(drive);
        assert(!mock_game_audio_queued(4));
        drive.transmission_level=1;
        rockport_audio_update(drive);
        drive.gear=3;
        rockport_audio_update(drive);
        assert(mock_game_audio_queued(4) && mock_game_audio_gain(4,0)==18500.f/32767);
        drive.vehicle=0x39dae0f8;
        drive.transmission_level=0;
        rockport_audio_update(drive);
        assert(!mock_game_audio_queued(4));
    }
    drive.traffic_left=.2f;
    drive.traffic_right=.05f;
    rockport_audio_update(drive);
    assert(mock_game_audio_queued(5)==1 && mock_game_audio_gain(5,0)==.2f);
    drive.traffic_left=.01f;
    rockport_audio_update(drive);
    assert(mock_game_audio_queued(5)==1 && mock_game_audio_gain(5,1)==.05f);
    rockport_audio_update((RockportAudioFrame){.driving_overlay=true});
    assert(!mock_game_audio_queued(5));
    rockport_audio_effect(3,.5f);
    assert(mock_game_audio_queued(5));
    rockport_audio_update(drive);
    assert(mock_game_audio_queued(5)==1 && mock_game_audio_gain(5,0)==.01f);
    const float points[][2]={{3540,-420},{4260,140},{-1220,2460},{-320,2920},
        {240,-440},{-140,-420},{820,-860},{580,-860}};
    for(unsigned i=0;i<8;i++){
        drive.world_x=points[i][0];
        drive.world_y=points[i][1];
        rockport_audio_update(drive);
        wait_channel(drive,0);
        assert(!rockport_audio_status());
    }
    drive.phone_requested=true;
    wait_channel(drive,10);
    assert(rockport_audio_update(drive)==AUDIO_CALL_PLAYING);
    drive.phone_requested=false;
    assert(mock_game_audio_gain(0,0)==.35f);
    rockport_audio_update((RockportAudioFrame){.driving_overlay=true});
    assert(mock_game_audio_queued(10));
    for(unsigned n=0;n<8000 && mock_game_audio_gain(0,0)<1;++n){
        rockport_audio_update(drive);
        mock_game_audio_advance(10,512);
        mock_movie_audio_yield();
    }
    assert(mock_game_audio_gain(0,0)==1 && !mock_game_audio_queued(10));
    drive.race_event=0xd348f2cd;
    drive.pursuit=(MwScoreInput){.active=true,.distance_m=15,.speed_mps=35};
    drive.nitrous=true;
    drive.wheel_slip[2][1]=drive.wheel_slip[3][1]=-6;
    rockport_audio_update(drive);
    wait_channel(drive,10);
    wait_channel(drive,0);
    assert(!strcmp(rockport_audio_status(),"PURSUIT MUSIC"));
    for(unsigned i=7;i<=10;i++)assert(mock_game_audio_queued(i));
    rockport_audio_mix(3,0);
    rockport_audio_update(drive);
    assert(mock_game_audio_gain(10,0)==.3f && mock_game_audio_queued(10));
    assert(!mock_game_audio_queued(5));
    for(unsigned i=7;i<=9;i++)assert(!mock_game_audio_queued(i));
    rockport_audio_mix(10,10);
    rockport_audio_update(drive);
    assert(mock_game_audio_gain(10,0)==1 && mock_game_audio_queued(5));
    drive.pursuit.active=false;
    drive.escaped=true;
    rockport_audio_update(drive);
    drive.escaped=false;
    wait_channel(drive,10);
    assert(!mock_game_audio_queued(7) && !rockport_audio_status());
    rockport_audio_stop();
    assert(!mock_game_audio_owners());
    puts("Career mixer passed with original ambience, phone, engine, pursuit, radio and driving loops.");
}
