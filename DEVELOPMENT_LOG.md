# Ultimate Racing V2 – Development Log

Engine: Unreal Engine 5.8.4 (CL 58902052) · C++ module `UltimateRacingV2` · Chaos Vehicles
Project: `D:\Unreal Projects\UltimateRacingV2` (moved from Documents because Windows Controlled Folder Access blocks the build tools there)
Original template project `C:\UnrealProjects\MyProject` was left untouched.

---

## Status: Full Release (2026-12-10) – career, missions, 2 new modes, aero parts

### Full release features (2026-12-10)
| Area | What exists | Where |
|---|---|---|
| Career | 5 chapters × 5 events (Street Rookie → Hypercar Legends), 75 stars; chapters unlock at 0/8/18/28/40 stars; own car used if the class matches, otherwise a loaner; coins paid only for newly earned stars (40/70/100 % of the event reward) | `Core/URCareer.*`, `URProfileSubsystem::ApplyCareerResult` |
| Missions | 10 single-goal challenges in set cars (3 hot laps, top speed, drift, 2 off-road, beat the clock, camera hunter, last car standing), 30 stars | `Core/URCareer.cpp` (`BuildMissions`) |
| Speed Trap mode | Every gate is a speed camera; ranking by camera total | `Race/URRaceTypes.*`, `URRaceGameMode` |
| Checkpoint Rush mode | Solo against a clock; each gate adds time. Clock = gate spacing ÷ (track pace × 72/82/90/97 % by difficulty); track pace measured (Velocity Park 110, Harbour 160, Canyon 105 km/h) | `FURRaceRules::CheckpointPaceKmh/CheckpointBonusSeconds` |
| Aero parts | Front splitter / splitter + skirts / full aero kit (diffuser + fins), carbon instanced meshes fitted to the real body bounds; cosmetic, replicated | `UltimateRacingV2Pawn::ApplySpoiler`, Customize screen |
| Menus | Main menu CAREER x/75 ★, MISSIONS x/30 ★, QUICK RACE; event browser with chapter selector, star targets, rewards, car line | `UI/SURMainMenu.*` |
| HUD | Checkpoint clock (pulses under 5 s, "+x.x s"), speed camera popups, career result card with 3 stars / new best / chapter unlocked, RETRY EVENT | `UI/URHUD.*` |

### 2026-12-11: automatic gears only
- Manual transmission removed at the user's request: shift (E/Q, RB/B) and gearbox (M, D-pad up) bindings removed, Settings > Driving has no Transmission option, help and loading tips updated. Old saves that said manual are forced to automatic in ApplyDrivingSettings. Tests: 12/12 unit, menu test PASS, race PASS.

### 2026-12-11: stunts, nitro, stunt park, real crowd ("more arcade, more fun")
Backup before this work: `D:\Unreal Projects\Backups\UltimateRacingV2_PreStunts_20261211.zip`.

| Area | What exists | Where |
|---|---|---|
| Nitro | Shift / E / RB. Tank drains 0.30/s, refills passively (0.03/s), much faster while drifting (0.22/s) and in the air (0.10/s), plus a bonus for every landed jump/trick. +650 cm/s² push, may exceed top speed by 18 %. Rear flame cones + orange light. HUD arc under the speedometer (NITRO / NITRO FULL / BOOST!). AI uses it on straights; Server RPC for clients | `UltimateRacingV2Pawn` (`UpdateBoost`), `URRacingDriverComponent`, `URHUD` |
| Air control and tricks | Airborne after 0.12 s without wheel contact (and moving). In the air: W/S flip, A/D spin, Space + steer barrel roll; arcade mode levels the car out when you let go. Landing scores air time, distance, height, flips (1000), rolls (800), spins (500), combo ×1.5/×2, clean landing ×1.25; crash landing scores 0 | `Core/URStunts.*`, `UltimateRacingV2Pawn::UpdateAirAndTricks/ApplyAirControl` |
| Trick HUD | Live AIR timer and rotation, punch-in popup ("DOUBLE FLIP + 360 SPIN – CLEAN LANDING"), +points / +coins; free roam session total and best | `URHUD::DrawStunts` |
| Arcade drift | Slides keep their speed with the throttle down (push along the velocity while drifting) | `ApplyArcadeAssists` |
| Stunt Park (free roam) | 400 × 380 m paved lot under a STUNT PARK arch: 3 kickers (1.4 / 2.3 / 3.6 m lips), mega gap jump (5 m launch, 22 m gap, landing ramp), facing quarter pipes, one-sided barrel-roll kicker, 7 rollercoaster humps, a hump road on the south access road, two grandstands of fans. Stunts pay Score/20 coins | `URFreeRoamWorld::BuildStuntPark`, `URAmbientLife::BuildStuntCrowd` |
| Real crowd | The 60 people nearest the camera (on screen first) become Epic's UE5 template mannequins (Manny/Quinn, copied from the engine's template resources into `Content/Characters/Mannequins`), tinted in their clothes colour: pedestrians walk (play rate matched to walking speed), fans idle and look around, jump when cars pass. Everyone further away stays an instanced shape. `-URNoRealPeople` switches it off for A/B measurements | `URAmbientLife` (`AssignRealPeople`) |
| Recovery | Cars lying on their side / beached without wheel contact now auto-reset (template flip check extended); AI stuck timer no longer restarts on every reverse attempt (a wedged car could loop forever) | `FlippedCheck`, `URRacingDriverComponent` |

Measured (this PC, 1280×720, Development editor build `-game`):
- Stunt test `FreeRoam -URAutoTest -URStuntTest`: 11/11 – nitro 64→116 km/h in 2 s; small/medium/big kicker 1.4 / 1.8 / 2.6 s air; mega jump 2.1 s, 62 m; scripted flip input → double flip, clean landing; roll input → barrel roll; quarter pipe, rollercoaster, hump road land. The first version of the ramps failed: support blocks stuck up through the ramp surface and the 8.5 m ramps bled the speed away (trace showed the car stalling at the lip at 20 km/h) – rebuilt with a curved entry, lower lips, walls below the lip.
- Real crowd cost, same build A/B: free roam tour 146.5–149.9 fps with / 140.9–149.8 without (noise); race 131.2–132.7 with / 134.3 without (~1–2 %). First run after adding the mannequins had a one-off 489 ms shader-compile hitch in the editor; none afterwards.
- 4 parallel stress races (7 AI, 2 laps): 4/4 PASS. Before the recovery fix one race stalled with two cars on their sides after a 70 m crash.
- Unit tests 13/13 (adds `Stunts.Scoring`). Menu self-test PASS.
- Career sweep with nitro (35 events, autopilot): hot laps 0.2–1.7 s quicker, drag 13.25 s (was 14.67), top speed 293 km/h (was 288), checkpoint time left +0.4…+4.4 s. Re-tuned so silver ≈ autopilot again: Quarter Mile Debut 14.2/13.5/13.0 s, Hot Lap Harbour 60.5/56.5/54.5 s, Top Speed 270/290/298 km/h, Beat the Clock 40/64 s – re-run: all four 2 stars. Other targets still fit. Quarter Mile Debut text no longer says "shift on time".
- Seen once, not reproduced (3 re-runs clean): in Off-road Rumble the player's truck logged a 262 m "jump" in 2.3 s (physics blow-up) and lost 1:40. The off-road trucks have a history of this (welded chassis collision); watch for it.

### Fixes in this update
- **Off-road trucks exploded at the start**: rebuilding the Chaos vehicle (`RecreatePhysicsState` after applying the spec) while the off-road body's welded "Chassis" collision mesh was active broke the simulation. Found by bisecting (spec off / recreate off passed; mass, grip, wheel setup not the cause). Attached static-mesh collision is now disabled during the rebuild and restored. Ridgeback 4x4 on Canyon Ridge: PASS, lap 1:20.6.
- Eliminated player was paid twice (pre-existing) → `FinishRace` skips eliminated players.
- Showroom kept an unbought paint/rim preview after leaving the paint shop → template materials are restored when a slot goes back to factory.
- Menu text clipped in the event lists / rewards line → wraps.

### Calibration (measured with the autopilot, 2026-12-10)
All 35 events run with `-URCareer=<Id> -URAutopilot`. Targets set so silver ≈ autopilot result and gold needs to beat it:
- Hot laps (Vantor GT): autopilot 1:08.5 / 0:57.2 / 1:14.9 → targets 74/69.5/67, 62/58/56, 81/76/73.5 s.
- Top speed (Zephyra HX): 288 km/h trap → 260/275/286. Camera Hunter: 2,067 → 1,800/2,000/2,200.
- Checkpoint (new clock): time left 51.6 / 35.8 / 37.9 / 55.6 s → silver ≈ 70 %, gold ≈ autopilot + 5 s. The old fixed-speed clock made Harbour trivial (119 s left) and the expert Velocity Park clock impossible.
- Drift targets are **estimates**: the autopilot drives with grip and scores 0, so they need a human play-test.
- Position events: autopilot gets 0–3 stars depending on field (e.g. C1_E1 P1, C5_E5 P5 against 11 expert hypercars).

### Test results (this update)
| Test | Result |
|---|---|
| Unit tests | 12/12 pass (adds Race.SpeedTrapAndCheckpoint, Career.EventsAndStars) |
| Menu self-test | PASS – incl. aero kit purchase (3 parts on the car), coins exact |
| Career sweep | 35 events: all finish/score except expected eliminations/losses; 1 run of C4_E5 stalled (player never completed a lap), re-run PASS – not reproduced |
| Quick race Speed Trap / Checkpoint / Off-road | PASS / PASS (44.2 s left) / PASS |
| Screenshots | Career + Missions screens: ★ glyphs render, no clipped text |

### Pre-Release 3 features
| Area | What exists | Where |
|---|---|---|
| Performance upgrades | Engine, Transmission, Brakes, Chassis, Tyres – Stock/Street/Sport/Race; change the real Chaos spec (torque, top speed, rpm, shift time, final drive, brake torque, grip, mass, downforce); price scales with car value; performance index | `Core/URUpgrades.*` |
| Visual customization | 16 paints × Gloss/Metallic/Matte, 8 rim colours, factory livery free; applied with material instances to the template body/rim materials | `UltimateRacingV2Pawn::ApplyVisualCustomization`, `UI/SURMainMenu` Customize screen |
| Multiplayer setup | VehicleId + customization replicated (fixes clients not seeing other players' car choice); joiner's tune travels in `?URMod=` | `UltimateRacingV2Pawn`, `URGameFlow`, `URRaceGameMode` |
| Roster | 50 cars (Street 10, Sports 12, Super 9, Hyper 6, Drift 6, Off-road 7), each with its own spec and factory colour | `Config/DefaultGame.ini`, `Tools/generate_roster.ps1` |
| Circuits | Velocity Park, Harbour Loop (2.59 km), Canyon Ridge (2.13 km) – preset layouts of the spline track | `Race/URRaceTrack.*` |
| Race modes | Circuit, Time Trial (solo), Drift (score = speed × angle, chain multiplier ×1–×5, reward = score/25), Elimination (last car out each lap) | `Race/URRaceTypes.*`, `URRaceGameMode`, `URHUD` |
| Championship | 3 rounds across the 3 circuits, F1 points 25-18-15…, standings on the results screen, bonus 25k/12k/6k for top 3 | `Core/URChampionshipSubsystem.*` |
| Menu | Race screen: event + circuit selectors, CHAMPIONSHIP button; Garage → CUSTOMIZE / UPGRADE | `UI/SURMainMenu.*` |

### 2026-12-10: controls fix, "alive and vivid" update
| Area | Change | Where |
|---|---|---|
| Controls bug | Coming from the main menu the viewport stayed in "UI only" mode (`SetIgnoreInput(true)` survives level travel) so no driving input worked → driving controller resets to Game-only on BeginPlay. Verified with `-URMenuRace -URInputTest` (fix: viewport accepts input, focus on SViewport; without fix: input ignored) | `UltimateRacingV2PlayerController.cpp` |
| Look | Colour grade (saturation 1.15, contrast 1.1, warm highlights / cool shadows, filmic toe), exposure −0.85 EV (was bleaching everything), much thinner haze, stronger AO, lighter motion blur | `Environment/URSkyEnvironment.cpp` |
| Free-roam city | 10-colour building palette, window bands every floor, roof parapets, coloured shop awnings, street trees, park trees + flower beds | `World/URFreeRoamWorld.cpp` (`BuildDecor`) |
| Countryside | Mixed conifer/broadleaf trees incl. autumn colours, 160 coloured crop/flower fields, green mountains with snow caps, green foothills | `URFreeRoamWorld::BuildCountryside` |
| Ambient life | 441 walking pedestrians (free roam); race tracks get extra grandstands (1–4 depending on room) and 500–1100 spectators that jump and wave when cars pass, 15–19 waving flags, trackside boards; hot-air balloons and bird flocks everywhere | `World/URAmbientLife.*` |
| Traffic | 12 AI cars cruising the ring highway at 75–115 km/h, keep lane and brake for cars ahead | `URFreeRoamGameMode::SpawnTraffic`, driver `bTraffic` |
| Bots | Personalities: aggression (later braking ±2%, tighter passes, defends its line from faster cars) and consistency (occasional small mistakes: running wide 1–2 m or braking early) | `AI/URRacingDriverComponent.*` |
| HUD | Name + position tags above rival cars (fade with distance) | `URHUD::DrawNameplates` |
| Tests | Menu / input test flags now always use a throw-away profile (earlier manual test runs without `-URAutoTest` had modified the real save) | `URProfileSubsystem::Initialize` |

Measured: 3 circuits × 7 AI × 2 laps all PASS with 0 AI resets; free roam PASS (57 coins, as before); 8/8 unit tests; menu test PASS; rendered free-roam tour 1080p avg 163.7 fps, p99 7.6 ms, GPU 5.4 ms (5 hitches = first-time shader compiles after teleports).

### PR3 test results (measured 2026-12-09)
| Test | Result |
|---|---|
| Unit tests (8) | 8/8 pass – adds Vehicles.Upgrades (spec effects, costs, option-string round trip) and Race.DriftAndChampionship; Catalog asserts 50 cars |
| Menu self-test | PASS – 8 screens; upgrade (2,800) + paint + rims charged exactly (29,000 → 23,700); showroom car torque 320 → 346 Nm; paint on the car |
| Race regression (VantorGT, 3 AI) | PASS, 0 AI resets |
| Harbour Loop / Canyon Ridge / Elimination | PASS (player P2 / P3 / won after 2 knock-outs), 0 AI resets |
| Drift event | PASS (finishes, results); live score was 0 because the autopilot drives with grip – scoring maths covered by unit test, not yet verified by a human sliding the car |
| Championship `-URChampionship` | PASS – 3 rounds on 3 circuits travelled automatically; final P3 with 55 pts, 6,000 bonus paid |
| Screenshot check | Customize screen: blue metallic paint + gold rims visible on the showroom car |

### Pre-Release 2 features
| Area | What exists | Where |
|---|---|---|
| Main menu | Slate front end (no UMG assets needed): Play / Free Roam / Multiplayer / Garage / Dealership / Settings / Quit, keyboard + gamepad + mouse navigation, Esc/B back, coin balance, controls hint | `UI/SURMainMenu.*`, `UI/URUIStyle.h` |
| Showroom | Turntable platform + orbiting camera showing the selected / previewed car beside the menu | `FrontEnd/URShowroom.*`, `FrontEnd/URFrontEnd.*` |
| Race setup | Laps 1–10, opponents 0–11, difficulty, change car, start | `SURMainMenu` → `Core/URGameFlow.*` |
| Multiplayer (direct connect) | Host (listen server with options) / Join by IP; joining player's selected car travels in the URL | `Core/URGameFlow.*`, `Race/URRaceGameMode.*` |
| Economy + profile | Coins (start 15,000), owned cars, selected car, per-track records, stats, distance, challenges; saved in slot `URProfile`; race rewards by laps × difficulty × field + podium + lap record + win milestones | `Core/UREconomy.h`, `Core/URProfileSubsystem.*` |
| Garage / Dealership | Owned list + stats + "drive this car"; class filter, prices, buy with confirmation dialog, "need N more coins" | `SURMainMenu` |
| Pause menu | Resume, restart race, reset car, settings, quit to menu (Esc / P / Start) | `UI/SURPauseMenu.*`, `UltimateRacingV2PlayerController.*` |
| Settings | Graphics presets Low/Medium/High/Ultra/Cinematic (+ Custom), resolution, window mode, frame limit, VSync, resolution scale; audio volumes (master/engine/effects/UI/ambience); driving; profile reset | `UI/SURSettingsPanel.*`, `Core/URSettingsSubsystem.*` |
| Loading screen | MoviePlayer screen with map title, tip, throbber (packaged / standalone game only) | `UI/URLoadingScreenSubsystem.*` |
| Free roam | Procedural city (7×7 blocks, parks, buildings, street lights), access roads, 900 m ring highway, countryside with trees and mountains, 57 collectible coins, milestones, day/night with moon | `World/URFreeRoamWorld.*`, `World/URFreeRoamGameMode.*`, `World/URCoinPickup.*` |
| HUD | Coin balance + "+N" popup; results screen shows the reward breakdown | `UI/URHUD.*` |
| Maps | `MainMenu` (startup / default map), `FreeRoam`, `TestCircuit` | `Tools/create_maps.py` |

### Pre-Release 1 features (still in place)
Data-driven vehicles (9 original cars), Arcade/Simulation handling with ABS/TC/gearbox, 5 camera modes, full race HUD, Velocity Park test circuit, server-authoritative race rules, AI opponents, sky/time of day. See `Core/URTypes.h`, `Vehicles/`, `Camera/`, `Race/`, `AI/`, `Environment/`.

### Controls
W/S or RT/LT throttle/brake · A/D or left stick steer · Space/LB handbrake · C/Tab/Y/View camera · gears are automatic only (2026-12-11) · Shift/E/RB nitro · in the air W/S flip, A/D spin, Space + steer barrel roll · G or D-pad down Arcade/Sim · B ABS · T TC · [ ] or D-pad left/right FOV · Backspace reset car · Esc/P/Start pause menu · L headlights · Enter/R3 race again · F1 help.

---

## Test results (all measured on this PC, 2026-12-09)

| Test | Command | Result |
|---|---|---|
| Build | `Build.bat UltimateRacingV2Editor Win64 Development` | Succeeded |
| Unit tests (6) | `-ExecCmds="Automation RunTests UltimateRacing;Quit"` | 6/6 pass: GateCrossing, LapCounting, Positions, FormatTime, Catalog, Economy.RaceReward |
| Menu self-test | `MainMenu -game -nullrhi -URAutoTest -URMenuTest` | PASS – widget created, all 7 screens visited, bought MarlowHatch 12,000 (15,000 → 3,000), selected, showroom updated |
| Free roam | `FreeRoam -game -nullrhi -URAutoTest` | PASS – car settled on road (z=23), coin collected (57 → 56), balance 15,000 → 15,250 |
| Race regression + reward | `TestCircuit -game -nullrhi -URAutoTest -URAutopilot -URLaps=2 -URAI=5 -URVehicle=VantorGT` | PASS – all 6 finished, 0 AI resets; player P3 paid 1,120 coins (800 race + 320 podium) |
| Rendered free roam, 4K | `FreeRoam -game -windowed -ResX=3840 -ResY=2160 -URAutoTest -URPerfTour` (High scalability, 5 viewpoints: city, downtown, city edge, highway, countryside) | 4198 frames: **avg 112.2 fps**, median 8.89 ms, p99 11.03 ms, **1% low 85.4 fps**, worst 13.6 ms, 0 hitches, GPU 8.46 ms |
| Rendered free roam, 1080p | same at 1920×1080, after shader changes | avg 172.1 fps, p99 7.35 ms, 5 hitches > 50 ms (worst 432 ms) – first-time shader compilation right after teleports; not seen on the 4K run with warm shader cache |
| Visual check | `-URShots` saves screenshots to `Saved/URShots` (menu screens, free roam stops) | Reviewed: menu framing, dealership, chase camera at every stop |
| PR1 rendered race, 4K | Epic, 6 cars on TestCircuit | avg 122.3 fps, 1% low 99.6 fps (PR1 measurement) |

### Fixes made during PR2 testing
- Showroom camera was framed for a 90° lens but used 55°, so the car filled half the screen and was cut off → camera pulled back (15.5 m), 50° lens, offset computed from the real FOV.
- Chase camera glided across the map after a teleport / car reset → pawn now counts teleports and the camera snaps.
- "Multiple directional lights competing" on-screen warning (sun + moon) → forward shading priority set (sun 1, moon 0).

---

## Known issues
- AI still sometimes runs wide (max measured 14.6 m from centre on one corner); occasional mild weaving.
- All road cars share the template sports body and off-road cars the template off-road body; differences are physics/specs only until original meshes exist.
- No engine audio tied to specs yet (template sounds only); audio volume settings control the master volume.
- Showroom floor/platform colours: the basic-shape material ignores the "Color" parameter, so they show the default grey checker.
- Race rewards and car ownership are applied on each player's own machine; the host cannot verify a joining player's ownership (needs a backend for fair online economy).
- Online: direct IP connect only, no session browser / lobbies yet.
- Loading screen does not appear in the editor (by design of MoviePlayer); test in Standalone or a packaged build.
- Procedural world/track geometry uses engine BasicShapes – verify they cook in the first packaging test.

---

- 50 cars use 2 template bodies (sports / off-road) recoloured per car; distinct models need original or licensed 3D art (cannot be generated in code).
- Aero parts exist (2026-12-10); window tint, turbo/nitrous are not implemented.
- Drift scoring and drift event star targets not yet play-tested by a human.
- One autopilot run of C4_E5 (10 cars, expert) stalled without the player completing a lap; not reproduced on re-run.
- A race does not end on its own while the player is still driving (no DNF timer after the winner).

## Not done yet (honest list for after release)
1. Original car meshes, spoilers/body kits (needs art).
2. Sprint / drag modes; weather; ambient traffic.
3. Spec-based engine audio; key rebinding UI; controller vibration.
4. Online sessions / lobbies / server browser (OnlineSubsystem) – currently direct IP.

---

## How to run
- Editor: open `UltimateRacingV2.uproject` → MainMenu opens → **Play**.
- Regenerate maps: `UnrealEditor-Cmd <uproject> -ExecutePythonScript="Tools/create_maps.py" -unattended -nullrhi` (skips existing maps).
- Command-line options: `-URLaps=N -URAI=N -URVehicle=<Id> -URDifficulty=Easy|Medium|Hard|Expert -URAutopilot -URAutoTest -URTelemetry -URMenuTest -URPerfTour -URShots -URMode=Circuit|TimeTrial|Drift|Elimination|Sprint|Drag|SpeedTrap|Checkpoint -URTrack=0|1|2 -URChampionship -URCareer=<EventId>`.
- Backups: `D:\Unreal Projects\Backups\UltimateRacingV2_PR*.zip` (Git is not installed).

## 2026-12-10 Web streaming (Pixel Streaming 2)
- UE5 has no HTML5 export, so the real game is put on the web with Pixel Streaming: the game runs on this PC and streams video to a browser; input goes back.
- Backup: Backups\UltimateRacingV2_PrePixelStreaming_20261210.zip.
- Change: enabled the PixelStreaming2 engine plugin in UltimateRacingV2.uproject. No gameplay code changed.
- Packaged Win64 Development build: D:\Unreal Projects\UltimateRacingV2_Packaged (BuildCookRun succeeded, 1m43s).
- Signalling server: Epic PixelStreamingInfrastructure UE5.7-0.1.2 (default for 5.8), built with portable Node 22.14 in D:\Unreal Projects\PixelStreaming. Config urv2_config.json (player port 8080, streamer 8888, Google STUN). peer_options must be a JSON object in the config file, not a string, or the browser fails to create the RTCPeerConnection.
- Public link: Cloudflare quick tunnel (cloudflared). URL changes on every start.
- Verified: game joins the signalling server; through the public trycloudflare URL, headless Edge received 1280x720 video with time advancing. Not yet verified: keyboard input from a real browser, viewers on other networks (STUN only, no TURN).
- Start everything: D:\Unreal Projects\PixelStreaming\Start_Web_Stream.ps1.

## 2026-12-11 100 cars, random rivals
- Backup: Backups\UltimateRacingV2_Pre100Cars_20261211.zip (Source, Config, Tools, log).
- Roster 50 -> 100: 50 new original cars added to Tools\generate_roster.ps1 (then run it; it rewrites the ROSTER-GENERATED block in Config\DefaultGame.ini). Per class now: Street 18, Sports 22, Super 18, Hyper 14, Drift 14, Off-Road 14. The 50 old lines are byte-identical (diffed).
- New cars carry a character trait so they drive differently: light (-8% mass), grip (+7% grip), power (+8% torque, less grip), drifty (looser rear, +6 deg lock), stable (+0.08 downforce, +0.02 drag).
- Races: rivals are a fresh random draw every race (Fisher-Yates shuffle of the player's class, player's own model excluded, no repeats); driver names shuffled, list grown to 20 so a full grid of 11 has no repeated names.
- FURUpgrades::MakeRandomLivery: random paint (shop colours, greys, any hue), finish, rims, aero kit; cosmetic only. Rivals never share a paint colour (redraw if within 0.12 of one already used). Free-roam traffic also gets random paint (no aero).
- -URSeed=N makes the rival draw repeatable.
- Tests: unit 13/13 (catalog test now checks 100 cars, 12+ per class, 200 random liveries legal and never black). Race with 11 AI: PASS x3 (AI resets 5/6/5 with a full 12-car grid), 11 distinct cars and paints, rendered 155.9 fps avg at 1280x720. Menu test PASS (bought the new Pico Spark). Free-roam test PASS.

## 2026-12-11 Touch controls (iPad via web stream)
- On-screen buttons drawn by the HUD, read from raw multi-touch state in the player controller (several fingers at once): steer left / right and drift bottom-left; gas (tall), brake and nitro bottom-right; pause top centre. They switch on with the first touch; the speedometer moves to the bottom centre and the driving-status panel hides. Inputs are pushed only when a button changes, so keyboard / controller still work alongside.
- Test hook -URTouchTest sends real touches through Slate's platform path (FSlateApplication::OnTouchStarted, the path Pixel Streaming uses): PASS x2 (122 / 78 km/h, steering 0.93 / 0.99, nitro 0.65 -> 0.05). Added ApplicationCore to the module dependencies for the input device mapper.
- Repackaged D:\Unreal Projects\UltimateRacingV2_Packaged (Development) and started the stream. Start_Web_Stream.ps1 stops everything at once when started without a console (its Read-Host returns immediately); start the three processes directly in that case.
- Not yet verified on a real iPad.

## 2026-12-11 iPad (iOS) preparation
- Goal: App Store release, built on a Mac (Apple requires Xcode). Nothing has been built or run on iOS yet.
- DefaultEngine.ini: [IOSRuntimeSettings] app name "Ultimate Racing V2", bundle id com.atadedeoglu.ultimateracingv2 (change it if the Apple account wants another), landscape only, iPad + iPhone, Metal mobile renderer (bSupportsMetalMRT=False), automatic signing.
- uproject: PixelStreaming2 limited to Win64 (it does not exist on iOS).
- Code: touch buttons on by default on iOS/Android; template mobile widget disabled (our HUD draws the buttons); 24 animated people instead of 60 and 8 traffic cars instead of 12 on mobile.
- Windows regression: unit 13/13, touch test PASS, free-roam test PASS.
