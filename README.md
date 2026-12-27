<p align="center"><img src="docs/vita/vita.png" alt="AssaultCube on a PS Vita" width="720"></p>

# AssaultCube for PS Vita

An unofficial port of [AssaultCube](https://assault.cubers.net), the free first-person
shooter based on the Cube engine, to the PlayStation Vita. Free and non-commercial.

This is a **modified** version. It is not made, supported or endorsed by the
AssaultCube team. The original game is at <https://github.com/assaultcube/AC>.

## What it has

- Online play on a dedicated server, with bots filling the teams.
- Offline practice against bots, with four difficulty levels.
- Five modes: Deathmatch, Team Deathmatch, One Shot One Kill, Capture the Flag and Hunt the Flag.
- Eight maps: Arabian, Gothic, Industrial, Kazemat, Outpost, Rattrap, Snow and Terros.
- Aiming with the touch screen, optional aim assist, and remappable buttons.

## Install

1. You need a PS Vita that can run homebrew, with `ur0:data/libshacccg.suprx` installed
   and unsafe homebrew enabled in the HENkaku settings.
2. Download the `.vpk` from the Releases page and install it with VitaShell.
3. Open AssaultCube. In **Settings** you can choose your name, weapon and skins.

## Controls

| Button | Action |
|---|---|
| Drag on the screen | Aim |
| Right stick | Aim (off by default, turn it on in Settings) |
| Left stick | Move |
| R / L | Shoot / scope or secondary action |
| Cross / Circle | Jump / crouch |
| Square / Triangle | Reload / next weapon |
| D-pad | Move, or grenade, knife, previous weapon and voice (choose in Settings) |
| SELECT | Scores |
| SELECT + up / down | Vote yes / no |
| SELECT + left / right | Voice menu / chat |
| SELECT + Circle | Team chat |
| SELECT + Square | Drop the flag |
| SELECT + Triangle | Map overview |

## Build

See [source/vita/README.md](source/vita/README.md).

## Credits

- **AssaultCube**: Rabid Viper Productions and [contributors](https://github.com/assaultcube/AC).
- **Cube engine**: Wouter van Oortmerssen and others.
- **PS Vita port**: DDGL
- **vitaGL** and **vitaShaRK**: [Rinnegatamante](https://github.com/Rinnegatamante). **SceShaccCgExt**: [bythos14](https://github.com/bythos14/SceShaccCgExt).
- **OpenAL Soft**, **SDL**, **ENet**, **libogg**, **libvorbis**, **libwebp**, **libpng**, **libjpeg-turbo**, **zlib** and **math-neon**: their authors.
- **Maps**: jiba, R4zor, Sanzo, Brett, YesWeCamp, Halo, sunnyd, Ruthless, Mr.Floppy, RatBoy, daMfr0 and DaylixX.

The people who made the textures, models and sounds are listed in the game, in **About**.

## Licenses

The source code uses the [Cube engine license](source/README_CUBEENGINE.txt) (zlib, with one
additional clause). Game files have their own licenses, many of them non-commercial, kept next
to the files. All the texts are also in `licenses.txt`, inside the package. Some original
files were replaced by new ones made from scratch for this port; each folder says which.

If something here is yours and should be credited differently or removed, please open an issue.

PlayStation and PS Vita are trademarks of Sony Interactive Entertainment. This project is not
connected to Sony.
