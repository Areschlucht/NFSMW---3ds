# USA GameCube music metadata checkpoint

2026-11-03. This is validated input research, not an audio-enabled game build.
No runtime files were changed. Original engine profiles, speech/dispatch and
other sound banks are separate work; these music files do not supply them.

## Confirmed container and original consumer

All five newly supplied MPFs have `PFDx` magic, version/subversion bytes `05 01`
and big-endian numeric fields. In the supplied SHA-pinned USA DOL:

- `803755F8..80375608` loads and compares the `PFDx` magic.
- `8037560C..8037561C` masks the next word's upper half and requires `0501`.
- `80375698..80375740` resolves header offsets `14..34` against the file base.

These instructions support the actual target reader and relative-table scheme.
They do not recover the entire PathFinder interpreter, music selection logic,
node transition rules, or event ownership. DOL constant references and the
reader-window digest are reproducibly recorded by the inspector.

Table interpretations are additionally cross-checked against vgmstream's open
source EA MPF/SCHl readers. All ten observed section offsets are four-byte aligned,
ordered and within the file; the final offset equals its exact length. Each
16-bit node pointer is multiplied by four and bounds-checked. Each eight-byte
sample descriptor consists of an offset in 128-byte units and duration in ms.
The one track per file has no RAM subbank in these observations. Every sample
offset is increasing and inside the separately verified original MUS archive
entry size.

| MPF stem | Nodes | Sections | Events | Routers | Variables | Streamed descriptors |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| MW_MUSIC | 192 | 4 | 58 | 0 | 4 | 53 |
| MW_MUS_1 | 423 | 2 | 14 | 26 | 2 | 383 |
| MW_MUS_2 | 324 | 2 | 15 | 34 | 2 | 283 |
| MW_MUS_3 | 369 | 2 | 14 | 33 | 2 | 327 |
| MW_MUS_4 | 356 | 2 | 13 | 28 | 2 | 317 |

These are node/event/segment counts, not song counts or a recovered playlist.
Do not identify each descriptor as a full song, hardcode a linear playlist from
its order, or assign all event states meanings from their numeric counts.

## Existing archive sample now has a verified role

The already supplied `ZZDATA3-first64KiB.bin` starts at the directory range for
`SOUND\\PFData\\MW_Music.mus`. Its first word `b3f1409f` matches the checksum word
in the MPF's track record. This validates the pair's stored identifier; the
algorithm that generates that word is not recovered.

The first MPF descriptor stores offset `2`, hence byte `0x100`. That location
in the existing sample contains `SCHl`. Its 36-byte header has `GSTR` generic
platform identity, version patch 3, two channels, 24,000 Hz, and 720,384 samples.
That is 30.016 seconds, exactly matching the descriptor's 30,016 ms duration.
The blocks use little-endian lengths despite the MPF's big-endian tables.
Codec identity must not be inferred from GameCube platform alone.

The generic header has no explicit codec override; the generic EA-XA default
with version 3 is corroborated independently by installed FFprobe identifying
`adpcm_ea_r3`, stereo 24 kHz. The supplied prefix contains 14 complete EA blocks
and part of the next SCDl block at byte 62,572 (declared size 5,152; only 2,964
bytes remain). Excluding that incomplete block, FFmpeg successfully decoded
57,624 stereo PCM frames, or 2.401 seconds. The PCM has nonzero audio samples.
No subjective listening, full-song decode or 3DS playback was performed.

Private validation output and PCM remain under
`/workspace/port-research/music-metadata/`; original/decoded audio is not added
to Git. Complete-block PCM SHA256:
`44df2def8ce71a1bd4f6b60bb1a02204e7b5c330298146360afa8db6241c6beb`.

This one header does not establish the codecs or channel/sample rates of every
music segment, other music bank, engine sound, voice, video or sound effect.
FFprobe's duration estimate on a truncated prefix is not the original clip
length; retain the explicit SCHl/MPF declaration separately.

## Reproduction and checks

```
PYTHONPATH=tools python tools/music_metadata_inspect.py \
  --input-directory /workspace/port-research/whole-game-metadata-20261103 \
  --stream-prefix /workspace/attachments/9000cbfa-0457-401a-bbd0-c31ee2bdb51c/ZZDATA3-first64KiB.bin \
  --dol /workspace/attachments/b794d4be-69a9-4fd2-80cc-2be71047d056/Speed.dol \
  --check-rejections \
  --output /workspace/port-research/music-metadata/inspection.json
```

All five actual maps, 1,664 node pointers and 1,363 sample descriptors pass
structural/range checks. Twenty malformed input variations are rejected:
truncated headers, bad magic, inconsistent final offsets and out-of-range node
pointers for every map. Checks do not execute original music nodes. The tool
emits hashes/counts and bounded descriptors, not original song data.

The complete-block decode is a separate local FFmpeg validation, not something
the Python inspector performs. Private `prefix-decode-validation.json` records
frame count, PCM hash and explicit limits.

## Integration gates

1. Recover node/event/section/router semantics from their original consumers,
   including game-state producers, transitions, bar boundaries, licensed music
   choice, pursuit intensity, pause and Speedbreaker behaviour.
2. Check actual SCHl headers at descriptor locations in the remaining streams;
   acquire only the necessary slices/full banks as needed, keeping archive
   identity and checksum provenance. Do not request the same known header again.
3. Implement bounded async reads, validated segment seeking, codec state and
   transition buffering. Convert original audio offline when appropriate; do not
   load the 131,595,008-byte MW_Music.mus entry into 3DS RAM. Stereo 24 kHz PCM16
   consumes 96,000 bytes/second before buffering/mixing overhead.
4. Integrate voice limits, gain/ducking and priorities with effects, per-car
   engine layers and speech. Benchmark audio CPU use and streaming stalls on
   hardware before choosing buffer sizes and simultaneous voice counts.
5. Compare actual selection/transitions and timings with the original game,
   then verify sustained 3DS playback, scene changes and CPU/GPU timing together.

## External implementation references

Reviewed via the configured proxy; local copies are private reference material.
No external source code was copied into the authored inspector.

- [vgmstream EA MPF/MUS reader](https://github.com/vgmstream/vgmstream/blob/master/src/meta/ea_schl_map_mpf_mus.c),
  consulted file SHA256 `fd3df08712049452de3cb34209d7d5fc46b5ef754e37340cd0db50865a4220e1`.
- [vgmstream EA SCHl reader](https://github.com/vgmstream/vgmstream/blob/master/src/meta/ea_schl.c),
  consulted file SHA256 `21374532f3eb6c16b35f9a7a0377e15d37cc791f3a7133f63aabc0ac0f282094`.

Master links can change; digests identify the inspected copies. External codec
format knowledge supplements, rather than replaces, original-consumer recovery.

## Interactive music event directory

The USA PFDx 5.1 maps contain 58 events in MW_MUSIC and 14, 15, 14 and
13 in MW_MUS_1 through MW_MUS_4. Each interactive bank lists the 24-bit
key 6e7282 with two actions. The playlist bank lacks this key.

In SFXObj_Pathfinder.cpp, TestToPursuit (lines 506–521) uses 0x026e7282
under pursuit and interactive music conditions. Other branches (802, 818)
also use it. Treat this as a shared cue until the actions and state-dependent
segment selection are decoded. The event key alone cannot select a track.

## Tracing 6e7282

Run `python3 tools/trace_music_control.py MW_MUS_1.MPF 0 63 101 127`
with its paired MUS alongside. Each argument requests one graph step.
MusicFlow.cpp (Reacquire and Update) sets intensity to 0.5, 0.8 or 1.0
depending on state and pursuit distance, then truncates intensity times
127 for the control message. SFXObj_Pathfinder.cpp forwards changes to
PATH_control. These examples exercise distinct branches. They do not
establish when the playback engine evaluates them.

All four entry commands target node zero. Its signed lower and upper
bounds are -1/20, 20/65, 65/110 and 110/127. The tracer checks the
one-based sample reference against the zero-based descriptor table and
reads the SCHl signature at the paired stream offset.

## Branch selection and state changes

The supplied GOWE69 Speed.dol resolves the ambiguous bounds. Addresses
below are virtual addresses. The matching symbol names are from the
GOWE69 symbols.txt file in the nfsmw decompilation project.

* PATHI_nextnode at 0x8037C72C reads the branch count from bits 15..19
  of the big-endian word at node offset 4. The normal control loop at
  0x8037C7F0 accepts the first inclusive range containing the control.
  Both endpoints are signed bytes.
* If no interval contains the control, PATHI_pickclosestbranch at
  0x8037C6B0 chooses the smallest absolute distance to either endpoint.
  A strict improvement replaces the current best, preserving file order
  on ties. In bank 2, the sequence 0, 63, 101, 127 reaches node 79.
  The next control of 101 selects node 80 via the interval 110..127.
* The generated tables use the normal control value. The original
  player can override that value for a limited number of steps. Those
  overrides and the original event condition and beat scheduling logic
  remain outside the scope of this graph.

MusicFlow::ChangeStateTo and SFXCTL_Pathfinder5 PFXMAP identify the
following event destinations in the four paired MPF files. The branch
opcode 0x8c000 identifies the root node encoded in the argument's high
16 bits. The roots are silent. Each step reports the sample of the
destination node, converted to a zero-based index for native audio.

| State | Event | Key | Bank 1 | Bank 2 | Bank 3 | Bank 4 |
|---|---:|---|---:|---:|---:|---:|
| Neutral | 10 | c0dc6f | 0 | 0 | 0 | 0 |
| Lose | 11 | e9222f | 106 | 108 | 73 | 66 |
| Win | 12 | 518c15 | 213 | 186 | 134 | 166 |
| Elude | 13 | b39639 | 306 | 236 | 236 | 272 |
| Shared start | 17 | 6e7282 | 0 | 0 | 0 | 0 |

Run `python3 tools/build_score_graph.py DIR` with the four paired banks
to regenerate the C header. The tool checks all 1,252 reachable sample
headers across 1,280 reachable nodes and compresses adjacent controls
that choose the same destination. Run `python3 tests/test_score_graph.py DIR`
to compare compiled C output for all 163,840 node/control pairs against
the source ranges. Run `python3 tests/test_music_control.py DIR` to check
the shared cue, boundary cases and multi-step traces.

## Playing the interactive banks on 3DS

For a private build, supply the validated four MPF/MUS pairs and
validation.json from extract_music_streams.py. From the project root run
the following with MUSIC pointing to that directory, DECODER pointing to
vgmstream-cli and WORK pointing to a private scratch directory.

```sh
python3 tools/build_interactive_music.py --source "$MUSIC" --decoder "$DECODER" \
    --output "$WORK/score" --manifest "$WORK/score.json"
python3 tests/test_score_graph.py "$MUSIC"
bash tools/test_score_queue.sh "$WORK/score"
NFSMW_SCORE="$WORK/score" NFSMW_SCORE_MANIFEST="$WORK/score.json" \
    bash tools/build_rockport_cia.sh
```

The existing CIA prerequisites still apply, including NFSMW_RSF.
The packager verifies the 1,310 files before adding them to RomFS.
For SD builds the same files go in the existing music directory.
The score player uses channel zero, retains queued samples across clip
boundaries, and restores the current driving song from its beginning
after a pursuit. If admission fails it falls back to the playlist for
that chase. The test compares each NDSP submission with a synchronous
read from the corresponding converted file. It cannot measure hardware
underruns or actual speaker output.

Patrol and opening-race inputs include closest officer distance, speed
and vehicle top speed. Patrol adds loss of sight, cooldown, contact and
arrest pressure. Intensity updates at 10 Hz. Bank rotation is sequential
per chase. State requests take effect when the next clip is queued.
Original bank selection, conditional transitions, callbacks, timed
overrides and exact beat synchronization remain unverified. The current
adapter does not feed separate crash, strategy or high-pressure pulses.

## EA Trax controls

Options → EA Trax lists 26 songs by their resolved MW_MUSIC clip number.
The selected artist appears under the list. A or left/right changes a song
between Off, Menu, Drive and Both. X previews the selected song, including
disabled entries. Leaving the list restarts the previous menu selection.
The Play Order and Pursuit Music switches are in Options.

MWO2 saves two 26-bit masks, shuffle and interactive music preferences
alongside the previous controls, volume, units and camera settings. The
two alternating slots still accept MWO1 and choose the newest valid
sequence. Legacy files use the USA default playlist on first load. Options
are shared across aliases. A blank playlist silences channel zero while
keeping the shared device available to engines, effects and calls.

SFXObj_Pathfinder.cpp InitializeEATrax and GenNextMusicTrackID maintain
independent enabled and unplayed sets. The port uses that approach with
a locally seeded random generator. Initial interactive bank selection
is randomized and later chases rotate through banks. Exact original
random sequences, project swap timing and profile-specific playlist
storage remain unverified.

Recreate the catalog with the fixed USA attribute image and MW_MUSIC.MPF.

```sh
python3 tools/build_trax_catalog.py "$FIXED" "$MUSIC/MW_MUSIC.MPF" > include/mw_trax_catalog.inc
python3 tests/test_music_playlist.py "$FIXED" "$MUSIC/MW_MUSIC.MPF"
bash tools/test_rockport_modules.sh
```
