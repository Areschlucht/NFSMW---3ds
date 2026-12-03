# Beginning audio integration, December 3

`mw_beginning_audio` binds the actual physics collection key to the validated
NGB1 pvehicle/engineaudio table. A model change first stops and joins the old
engine worker, then frees its cached GIN bank. Unsupported, duplicate or absent
keys fail silently rather than playing another car's engine. The selected
original acceleration bank is loaded once during model loading, calibrated with
its source MinRPM/MaxRPM, and rendered by the existing Ginsu core into three
512-frame mono buffers. Frame updates only publish actual engine RPM and applied
throttle and set the source-calibrated transport pitch. Invalid inputs clear the
queue. No file I/O or bank allocation occurs on those frame updates.

This is an acceleration-bank presentation adapter. It does not claim complete
HybridMotor parity: the original realtime audio-RPM smoothing/LFO, deceleration
selection/crossfade, shift layers, gain attenuation and Doppler remain separate
work. Applied throttle is retained by the existing renderer for diagnostics; it
does not invent a load-dependent second layer. The legacy planar chassis audio
provider is not needed by this wrapper.

`mw_story_audio_start_shared` uses channel10 while the existing music/engine/UI
owner retains channels0..9. It borrows an already-live NDSP device rather than
initializing, resetting or exiting music's device. The caller must stop speech
before stopping/restarting that owner, including at a music segment boundary.
Exclusive cutscenes still stop the game audio first. Speech pause/EOF/stop affect
only channel10. Unavailable NDSP refuses shared speech; this never manufactures
an issued-playback notification to advance the story.

Private staging needs `bindings.ngb` and all `*.ngi` from
`/workspace/port-research/game-audio/ginsu-native-v1` in the same directory.
The source binding table chooses exact hashed basenames. No private audio is a
Git input. Existing five UI NAGs, 53 music segments, cutscene audio and validated
SMS10 NVS remain their existing asset families. Sequential segment order remains
a native playlist policy, not the original interactive PathFinder score.

The full beginning sound requirement is not complete. Tyre/skid/surface loops,
impact stitch layers, horns, police siren/controller dispatch, cop radio and
remaining phone dialogue still require their source event policies and admitted
assets. The recovered decoded bank inventory is not proof of those controllers.
No guessed whole-clip loops or replacement sounds are introduced here.

Validation uses strict C11 with ASan/UBSan and actual private packets:

```
bash tools/test_beginning_audio.sh MUSIC.nag GINSU_DIRECTORY CELLCALL10.nvs
```

It checks the five starter physical keys, source RPM packet production, model
switch and unknown-key teardown, invalid-input silence, simultaneous original
phone/music/engine queues, independent speech EOF and unavailable-device refusal.
The existing game-audio test additionally checks independently paused shared
transport, no device reacquisition and no clearing of music on speech stop.
These are queue/memory/lifecycle checks, not a hardware listening test or proof of
complete original sound-mix parity.
