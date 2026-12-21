/* Compare every PCM buffer submitted by the asynchronous player to a
   synchronous read, including the last partial block of every segment. */
#include "mw_game_audio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static MwMovie reference;
static unsigned block;
static uint64_t frames;
static unsigned char expected[MW_MOVIE_AUDIO_BLOCK_BYTES];
void __real_ndspChnWaveBufAdd(int, ndspWaveBuf *);
void __wrap_ndspChnWaveBufAdd(int channel, ndspWaveBuf *wave)
{
    uint32_t samples = 0;
    assert(channel == 0 && block < reference.audio_blocks);
    assert(mw_movie_audio_block(&reference, block++, expected, sizeof expected, &samples));
    assert(wave->nsamples == samples);
    assert(!memcmp(expected, wave->data_vaddr, samples * 4));
    frames += samples;
    __real_ndspChnWaveBufAdd(channel, wave);
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    const unsigned counts[] = {383, 283, 327, 317};
    MwGameAudio audio = {0};
    Thread worker = NULL;
    unsigned files = 0;
    for (unsigned bank = 1; bank <= 4; ++bank) {
        for (unsigned i = 0; i < counts[bank-1]; ++i) {
            char path[1024];
            int len = snprintf(path, sizeof path, "%s/mw_mus_%u_%03u.nag", argv[1], bank, i);
            assert(len > 0 && (size_t)len < sizeof path);
            MwAudioStreamInfo info;
            block = 0;
            assert(mw_audio_stream_open(&reference, &info, path));
            if (!files) {
                assert(mw_game_audio_start(&audio, path));
                worker = audio.stream.worker;
            } else {
                unsigned queued = mock_game_audio_queued(0);
                assert(queued && mw_game_audio_chain_music(&audio, path));
                assert(mock_game_audio_queued(0) == queued && audio.stream.worker == worker);
            }
            for (unsigned tick = 0; block < reference.audio_blocks; ++tick) {
                assert(tick < 5000 && mw_game_audio_update(&audio));
                if (block < reference.audio_blocks) {
                    mock_movie_audio_advance(4096);
                    mock_movie_audio_yield();
                }
            }
            mw_movie_close(&reference);
            ++files;
        }
        printf("Bank %u complete, %u files, %llu frames verified\n",
               bank, files, (unsigned long long)frames);
        fflush(stdout);
    }
    mock_movie_audio_advance(4096*MW_MOVIE_AUDIO_QUEUES);
    assert(mw_game_audio_update(&audio) && mw_game_audio_finished(&audio));
    assert(files == 1310 && frames == 97227111);
    mw_game_audio_stop(&audio);
    assert(!mock_game_audio_owners());
}
