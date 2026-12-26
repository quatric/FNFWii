# FNFWii

A port of [Friday Night Funkin'](https://github.com/FunkinCrew/Funkin) to the Wii, written in C on libogc,
with Wii U, Switch and 3DS builds of the same game.

It reads the game's own data (characters, stages, weeks, charts, note styles) and mirrors its
rules for timing, scoring, health, camera and character placement, so songs play the way they do
on the computer.

* Story mode, freeplay (with difficulties and the Erect/Pico mixes), options
* Every week from Tutorial to Weekend 1, including the pixel week
* Adobe Animate characters (BF, GF, Pico, Darnell...) baked into frames ahead of time
* Wii Remote (sideways), Wii Remote + Nunchuk, Classic Controller, GameCube controller
  (also through the Wii U adapter), Wii U Pro Controller and USB keyboards, through
  [libwiiinput](https://github.com/quatric/libwiiinput)
* Update notices and one-button updates through [libwiiupdate](https://github.com/quatric/libwiiupdate)
* 16:9 (anamorphic) or 4:3, following the console setting

## Controls

| | Sideways Wii Remote | Classic / GameCube / Pro | Keyboard |
|---|---|---|---|
| Notes | D-pad, or B A 1 2 | D-pad, or the face buttons | Arrows or W A S D |
| Confirm | 2 or A | A | Enter / Space |
| Back | 1 | B | Esc / Backspace |
| Pause | + | + / Start | Enter / Esc |
| Reset (die) | − | − | R |

## Building

You need devkitPPC and libogc2, plus the `ppc-libvorbisidec` and `ppc-libogg` portlibs.

```sh
git clone --recursive https://github.com/quatric/FNFWii.git
cd FNFWii
make
```

### Game data

Release builds come pre-packaged with all game assets.

If you are building from source, download and convert the assets from the
[Funkin assets repository](https://github.com/FunkinCrew/funkin.assets) (needs Python 3 and Pillow):

```sh
git clone --depth 1 https://github.com/FunkinCrew/funkin.assets.git
python3 tools/convert.py funkin.assets data_out
make dist
```

`make dist` puts everything in `dist/apps/FNFWii` (about 800 MB with every song). Copy the
`apps` folder to the root of an SD card or USB drive.

## Other consoles

The controls above are for the Wii. Elsewhere the notes are on the D-pad and face buttons, and
pause is + (START on 3DS).

| Console | Toolchain and portlibs | Build | Data | Status |
|---|---|---|---|---|
| Wii U | devkitPPC, wut, `wiiu-sdl2`, `ppc-libvorbisidec`, `ppc-libogg` | `make -f Makefile.wiiu dist` | `data_out` (same as Wii) | tested in Cemu |
| Switch | devkitA64, libnx, `switch-sdl2` | `make -f Makefile.switch dist` | `data_out` (same as Wii) | tested in Ryujinx 1.4.0 |
| 3DS | devkitARM, libctru, citro3d | `make -f Makefile.3ds dist` | `data_out-3ds` | tested in Azahar |

The 3DS takes smaller art and ADPCM audio, which also needs ffmpeg:

```sh
python3 tools/convert.py --platform 3ds funkin.assets data_out-3ds
```

Each `dist` target makes a folder (`dist-wiiu`, `dist-switch`, `dist-3ds`) whose contents go to the
root of the SD card.

## Testing

`scripts/autotest.sh` boots the Wii build in Dolphin with a scripted `autotest.txt` (scenes, button
presses, seeks, screenshots) and saves the screenshots as PNGs. The scripts in `test/` cover the
menus, a full song, story mode and game over:

```sh
make dist
scripts/autotest.sh test/out/bopeebo test/bopeebo.txt
```

The same scripts run with `scripts/azaharTest.sh` (3DS, Azahar), `scripts/cemuTest.sh` (Wii U, Cemu),
`scripts/ryujinxTest.sh` (Switch, Ryujinx) and `scripts/hosttest.sh` (a desktop SDL2 build made with
`make -f Makefile.host`). The Cemu and Ryujinx scripts are macOS only: they capture the emulator's
window.

## Credits

Friday Night Funkin' is by The Funkin' Crew Inc. This port is not affiliated with them.


---

## Contact

- Email: quatricsoftware@gmail.com
- Discord: https://discord.gg/GDsUqK498S

---

More open-source projects from [quatric software](https://quatricsoftware.com/).
