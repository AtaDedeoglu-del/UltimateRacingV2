# Ultimate Racing V2

An arcade racing game made with Unreal Engine 5.8 (C++).

## Features
- 100 original cars in six classes (Street, Sports, Supercar, Hypercar, Drift, Off-Road), each with its own tuning and character.
- Every race draws a random field of rivals: different cars, paint, rims and aero kits.
- Race modes: Circuit, Time Trial, Drift, Elimination, Sprint, Drag, Speed Trap, Checkpoint Rush, plus championships.
- Career with events and missions, coins, dealership, upgrades and paint shop.
- Nitro, air tricks (flips, spins, barrel rolls) and a Stunt Park in the free-roam city.
- Animated crowds, AI rivals with their own driving personalities, automatic gears.

## Controls
- W / S: throttle / brake, A / D: steer, Space: handbrake
- Shift, E or gamepad RB: nitro
- In the air: W/S flip, A/D spin, Space + steer barrel roll
- F1: show all controls

## Building
1. Install Unreal Engine 5.8.
2. Right-click `UltimateRacingV2.uproject` and choose "Generate Visual Studio project files", or just open the `.uproject` and let it compile.
3. Open the `MainMenu` map and press Play.

The car roster lives in `Config/DefaultGame.ini`. The generated part of it comes from `Tools/generate_roster.ps1`.

## Notes
- Car bodies and characters come from Epic's Unreal Engine templates (Vehicle template, Mannequins) and are covered by the Unreal Engine EULA. All car names and manufacturers are original.
- `DEVELOPMENT_LOG.md` records every change with test results.
