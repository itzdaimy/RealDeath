# Building and releasing

## Two builds

| | Release build | Test build |
| --- | --- | --- |
| Configure | `cmake -S . -B out/release -A x64` | `cmake -S . -B build -A x64 -DREALDEATH_DEV=ON` |
| Build | `cmake --build out/release --config Release --parallel` | `cmake --build build --config Release --parallel` |
| Result | `bin/release/RealDeath.asi` | `bin/RealDeath.asi` |
| Test menu on F6 | No | Yes |

The release build is the default, so a forgotten option never ships the tests. Everything for testing is in `src/trials`, and a release build doesn't compile that folder. Nothing outside it uses it, except `src/dev.hpp`.

`ctest` runs two checks: whether the plugin loads, and a few rescues in a fake game.

## Releasing

1. Set the version in `CMakeLists.txt`, and give it a section with the date in `CHANGELOG.md`.
2. Look at the release notes and the zip:

   ```powershell
   .\scripts\package.ps1
   .\scripts\release-notes.ps1
   ```

   Both end up in `bin/dist`.

3. Commit, tag and push:

   ```powershell
   git tag -a v0.2.0 -m "RealDeath 0.2.0"
   git push origin main v0.2.0
   ```

The [release workflow](../.github/workflows/release.yml) builds and tests the tag, publishes the zip on GitHub and updates the page on GTA 6 Mods.

## GTA 6 Mods

The upload is skipped until `.gta6mods/mod.yml` has the number of the mod. Make the page on the site once, link this repository there under **Publish from GitHub**, and fill in the number. After that every release replaces the page with what is in `.gta6mods`, the pictures in `assets` and the changes from the changelog.

For a new game build, change `REALDEATH_GAME_BUILD` in `CMakeLists.txt` and `game-version` in `mod.yml`. Packaging stops when they differ.
