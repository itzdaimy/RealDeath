# Changelog

All notable changes to RealDeath are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and RealDeath uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.5.0] - 2026-12-28

### Added

- The medics put you on a stretcher and push you to the ambulance or helicopter, before the ride to the hospital.
- `stretcher` in `RealDeath.ini`. Set it to `0` to skip the stretcher.

### Changed

- RealDeath is now built for VISE 1.2.0.

### Fixed

- Lucia lay the wrong way around in the bed of Vice City Hospital.

## [0.4.1] - 2026-12-27

### Added

- Choose which hospitals you can wake up at. Every hospital has its own line in `RealDeath.ini`, and you go to the nearest one that is on. They are all on by default.

## [0.4.0] - 2026-12-27

### Added

- The ambulance or helicopter takes you along. After a short ride in first person you wake up at the nearest of seven hospitals, in a bed in Vice City Hospital or in front of the entrance of the others.
- `RealDeath.ini` in the `plugins` folder. Set `hospital=0` to get up where you died, like before.
- Everyone leaves you alone for 20 seconds after you wake up in the hospital.

### Changed

- The helicopter is now a Buckingham Swift in the colors of Vice City Hospital.
- People who are fighting you walk away when you go down.

### Fixed

- The police kept looking for you when you died with stars.
- Waiting times ran on while the game was paused.

## [0.3.0] - 2026-12-27

### Added

- A helicopter with two medics that lands near you when you die more than 100 m from a road.
- The helicopter takes over when the ambulance takes longer than 40 seconds or drives away from you.

### Fixed

- Dying while something keeps hurting you could give you the normal respawn.

## [0.2.1] - 2026-12-26

### Fixed

- Small stutters after the ambulance drove off.

## [0.2.0] - 2026-12-26

The first version.

### Added

- An ambulance that comes for you when you die, with its siren on and a mark on your minimap.
- Two medics who walk to you and treat you. You get up on the spot with half your health.
- Your stars are cleared, and everyone leaves you alone until you are up.
- Hold Backspace, B or circle to skip and get the normal respawn at the hospital.
- The normal respawn on missions, in water, far from a road, or when the ambulance can't get to you.

[Unreleased]: https://github.com/itzdaimy/RealDeath/compare/v0.5.0...HEAD
[0.5.0]: https://github.com/itzdaimy/RealDeath/compare/v0.4.1...v0.5.0
[0.4.1]: https://github.com/itzdaimy/RealDeath/compare/v0.4.0...v0.4.1
[0.4.0]: https://github.com/itzdaimy/RealDeath/compare/v0.3.0...v0.4.0
[0.3.0]: https://github.com/itzdaimy/RealDeath/compare/v0.2.1...v0.3.0
[0.2.1]: https://github.com/itzdaimy/RealDeath/compare/v0.2.0...v0.2.1
[0.2.0]: https://github.com/itzdaimy/RealDeath/releases/tag/v0.2.0
