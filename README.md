<p align="center">
  <img src="assets/branding/social.png" alt="RealDeath, an ambulance comes for you in GTA VI story mode" width="840">
</p>

<h1 align="center">RealDeath</h1>

<p align="center">
  When you die in offline GTA VI story mode, an ambulance or a helicopter comes to get you back on your feet.
</p>

You no longer wake up somewhere nearby right away. You stay on the ground, an ambulance drives to you with its siren on, and two medics get out to treat you. Out in the middle of nowhere, a helicopter lands next to you instead. They put you on a stretcher, push you to the door and take you along, and you wake up in the hospital. Don't feel like waiting? Hold one button and you get the normal respawn.

<p align="center">
  <a href="https://github.com/itzdaimy/RealDeath/actions/workflows/ci.yml"><img src="https://github.com/itzdaimy/RealDeath/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI status"></a>
  <a href="https://github.com/itzdaimy/RealDeath/releases/latest"><img src="https://img.shields.io/github/v/release/itzdaimy/RealDeath?sort=semver&label=release" alt="Latest release"></a>
  <a href="https://github.com/itzdaimy/RealDeath/releases"><img src="https://img.shields.io/github/downloads/itzdaimy/RealDeath/total" alt="Downloads"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue" alt="MIT license"></a>
</p>

<p align="center">
  <img src="assets/screenshots/medics_here.jpg" alt="Two medics next to you on the ground, with the skip button in the corner" width="840">
</p>

<p align="center">
  <img src="assets/screenshots/heli_landed.jpg" alt="The helicopter of Vice City Hospital in a field, with two medics helping you in the distance" width="840">
</p>

<p align="center">
  <img src="assets/screenshots/on_gurney.jpg" alt="Lucia on a stretcher, pushed by one medic while the other walks ahead" width="840">
</p>

<p align="center">
  <img src="assets/screenshots/hospital_bed.jpg" alt="Jason waking up in a hospital bed, seen from above" width="840">
</p>

## Features

- A real ambulance with a driver and a medic, with lights and siren, that also drives off the road to get to you
- A helicopter with a pilot and two medics when you are far from a road, or when the ambulance takes too long
- Both show up on your minimap, so you can see them coming
- Two medics who walk to you and treat you, then put you on a stretcher and push you to the ambulance or helicopter
- A short ride in the back, in first person, and then you wake up at the nearest hospital with half your health
- Seven hospitals all over the map. In Vice City Hospital you wake up in a bed, at the others in front of the entrance
- Would you rather get up where you died? Turn the hospital off in the [settings](#settings)
- Choose which hospitals you can wake up at, for example only the big one in Vice City
- Your stars are cleared, the police stop looking for you, and people who were fighting you walk away
- Everyone leaves you alone until 20 seconds after you wake up
- Uses the game's own text and button prompt
- Skip at any time, on keyboard and controller

## The normal respawn

The game still puts you somewhere near where you died when:

- you skip
- you are on a mission, because the game handles those itself
- you are in water
- there is no road near you and no open, flat ground for a helicopter to land
- neither the ambulance nor the helicopter can get to you

## Compatibility

| | Supported |
| --- | --- |
| Game | GTA VI 1.0.2.1, offline story mode |
| Plugin host | VISE 1.2.0 |
| System | Windows 10 or 11, x64 |

RealDeath checks the game build when it starts and does not load on anything else.

## Install

1. Install [VISE 1.2.0](https://github.com/letilav0/VISE/releases/tag/v1.2.0) if you don't have it yet.
2. Download `RealDeath-<version>-windows-x64.zip` from the [latest release](https://github.com/itzdaimy/RealDeath/releases/latest) and extract it.
3. Close the game and copy `RealDeath.asi` into your VISE `plugins` folder.

To update, replace the file. To remove the mod, delete it together with `RealDeath.ini`. RealDeath changes nothing in your save.

## Settings

The mod makes `RealDeath.ini` in your `plugins` folder the first time it starts. Changes work right away, without a restart.

| Setting | Default | What it does |
| --- | --- | --- |
| `hospital` | `1` | You ride along and wake up in the hospital. With `0` you get up where you died. |
| `stretcher` | `1` | The medics push you to the ambulance or helicopter on a stretcher. With `0` you're inside right away. |

Under `[Hospitals]` every hospital has its own line. Put the ones you don't want on `0`, and you wake up at the nearest one that is left. This way you always go to Vice City Hospital:

```ini
[Hospitals]
Vice City Hospital=1
Brooks Health Care=0
St. Vitus Medical Center=0
Belville Hospital=0
Ambrosia Hospital=0
Key Lento Medical Offices=0
Capri Regional Medical Center=0
```

With all of them on `0` you get up where you died.

## Controls

| Action | Keyboard | Controller |
| --- | --- | --- |
| Skip, hold for a second | Backspace | Circle, B |

## Not working?

Look for lines that start with `RealDeath:` in `vise.log`.

| Message | Meaning |
| --- | --- |
| `loaded, v…` | The mod is running. |
| `needs GTA VI build 1.0.2.1` | Your game build is not supported. |
| `rescue: normal respawn, …` | You got the normal respawn, with the reason. |
| `ambulance: no closer at …` | The ambulance was stuck, so it was put on a road closer to you or the medics walk the last part. |
| `helicopter: There's nowhere to land, …` | There is no open, flat ground close to you, so no helicopter can come. |
| `rescue: the ambulance takes too long, …` | A helicopter took over from the ambulance. |
| `stretcher: pushed for …, took too long, …` | The medics couldn't get to the door in 30 seconds, so you were put inside. |
| `hospital: didn't load, …` | The room didn't load in time, so you got up where you died. |
| `stopped, …` | Something went wrong and the mod turned itself off. Restart the game. |

Nothing happens when you die? Turn off god mode in other mods, and check that you are not on a mission. Other mods that change what happens when you die can get in the way.

Found a problem? Open an [issue](https://github.com/itzdaimy/RealDeath/issues) with every `RealDeath:` line from `vise.log`.

## Building

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

You need Visual Studio 2022 or newer with the C++ desktop workload and CMake 3.24 or newer. The VISE SDK is downloaded and verified automatically. See [building and releasing](documentation/building.md) for the test build.

## Credits

- [VISE](https://github.com/letilav0/VISE) by letilav0, the plugin host and SDK

## License

RealDeath is released under the [MIT License](LICENSE). See [third-party notices](THIRD_PARTY_NOTICES.md) for the VISE SDK.

RealDeath is a fan project. It is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. Grand Theft Auto is a trademark of Take-Two Interactive.
