# Heart Rate — Geode Android project

This is the first source project for the requested Geometry Dash HUD.

## Implemented behavior
- A top-right HUD pill, deliberately offset beyond the right edge.
- Red heart and green BPM number.
- A new randomized curve is generated on level load and on `resetLevel()`.
- Smooth interpolation between randomized control points.
- The displayed value follows `PlayLayer::getCurrentPercent()`.

The BPM is a visual game effect, not a measurement of a real pulse.

## Android build
The included GitHub Actions workflow targets `Android64` and uploads a `.geode` artifact.

## Compatibility note
`mod.json` currently targets Geode SDK/loader `v5.0.0` and any Android GD version.
Before relying on the build, verify the exact Geode loader version installed in your launcher.
The user's previously mentioned "Geode Launcher 1.9.1" is the launcher version and may not be the same as the Geode loader/SDK version.
The user's reported nonstandard Geometry Dash build may also affect compatibility.

## First test checklist
1. Confirm the Geode loader version.
2. Build the project with GitHub Actions.
3. Install the generated `.geode` file into the Geode mods folder.
4. Test HUD position, heart glyph, and attempt reset behavior in a level.
5. Adjust panel texture/scale if `square02_001.png` differs in the installed game build.
