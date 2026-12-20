# Rockport options and input

Open Options from the main menu. Use D-pad left or right to adjust the
highlighted value. Press A on Controls to see the bindings, then tap Switch
Layout or press left or right. Use B to return. Exit is below Back and can
be reached by scrolling down.

Music and engine levels are separate, in 10% increments. They affect
driving and menu music on channel 0 and the vehicle engine on channel 1.
Movies, phone calls and menu effects retain their own gains. Switching songs
keeps the engine worker, music buffers and loaded menu samples when the new
file can be opened and admitted. Phone playback defers playlist changes.

Speed units affect the numerical HUD. They do not change simulation units.
Camera sets the default for new driving sessions. In-drive changes remain
temporary. Two alternating settings records live under
`sdmc:/3ds/nfsmw-rockport/options-{0,1}.bin` and are independent of aliases.
If neither is usable the defaults are GameCube controls, full music and
engine volume, km/h and the far chase camera.

## Driving controls

| Action | GameCube layout | Previous 3DS layout |
| --- | --- | --- |
| Steer | Circle Pad | Circle Pad |
| Accelerate | R | A |
| Brake / reverse input | L | B, Y for reverse |
| Handbrake | A | R |
| Nitrous request | B | L |
| Look back | Y, Select or ZL | Select or ZL |
| Reset | X | X |
| Cycle view | ZR or tap speed | ZR or tap speed |
| Enter location | D-pad up | D-pad up |
| Map zoom | D-pad left | D-pad left |
| Career inbox when available | D-pad right | D-pad right |
| Next song | D-pad down | D-pad down |
| Pause | Start | Start |
| Skip movie or scripted scene | A or Start | A or Start |

The source preset choice is an adaptation. The USA game includes alternate
presets. The GameCube mapping here uses the first non-wheel records from
`drive_analog` and `hud`. Digital shoulders replace analog triggers. X covers
Z reset, and Y offers a rear view in automatic mode. The 30% steering dead
zone comes from the two ALX records. The remaining Circle Pad travel is
linearly rescaled, an implementation choice. Manual shifting and Speedbreaker
are not implemented here. The D-pad shortcuts are port-specific.

## Verification

Run the following from the project directory with private data available.

```sh
bash tools/test_rockport_modules.sh
python3 tests/check_gamecube_controls.py ../attachments/*/ATTRIBUTES.BIN
python3 tests/test_music_playlist.py ../port-research/driving-engine/bin-fixed.bin ../port-research/full-music/MW_MUSIC.MPF
d=dist/career-integration-install/3ds/nfsmw-rockport
bash tools/test_beginning_audio.sh "$d/music/mw_music_000.nag" "$d/audio/ginsu" "$d/speech/cellcall10.nvs"
bash tools/test_opening_actors.sh "$d/opponents.nro" "$d/pursuit.npp" "$d/events.nre" "$d/road-network.mwt"
python3 tools/verify_handbrake_motion.py --root "$d" --activation "$d/exploration.nws" --output /tmp/drive-check --profiles cobaltss gti is300 m3gtre46careerstart punto
```

The host tests use mock display and audio devices. They cannot establish
hardware frame rates, screen flicker, analog feel or exact song timing.
