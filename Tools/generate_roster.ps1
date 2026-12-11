# Ultimate Racing V2 - generates the extended vehicle roster (original names) into Config/DefaultGame.ini.
# Idempotent: lines between the ROSTER-GENERATED markers are replaced on every run.
# Usage: powershell -File Tools\generate_roster.ps1

$ini = Join-Path $PSScriptRoot "..\Config\DefaultGame.ini"
$inv = [Globalization.CultureInfo]::InvariantCulture

# Id, DisplayName, Manufacturer, Class, Price, TopSpeed, Torque, Drivetrain, Mass, Turbo, Paint "r g b"
$cars = @(
 # --- Street ---
 @("VelloCity","Vello City","Vello","Street",6000,185,300,"FWD",1150,0,"0.85 0.85 0.82"),
 @("PaxtonSedan","Paxton Sedan GT","Paxton","Street",9000,200,360,"FWD",1400,0,"0.01 0.04 0.35"),
 @("NomadWagon","Nomad Wagon S","Nomad","Street",11000,205,430,"AWD",1600,1,"0.02 0.18 0.05"),
 @("BrioTurbo","Brio Turbo","Brio","Street",14000,215,400,"FWD",1200,1,"1.0 0.62 0.0"),
 @("CadenceCoupe","Cadence Coupe","Cadence","Street",16000,220,420,"RWD",1300,0,"0.70 0.01 0.01"),
 @("ArdenRoadster","Arden Roadster","Arden","Street",17000,215,380,"RWD",1100,0,"0.0 0.38 0.38"),
 @("LumenE2","Lumen E2","Lumen","Street",18000,190,520,"RWD",1500,0,"0.45 0.47 0.50"),
 @("TorvikHatch","Torvik Hatch R","Torvik","Street",20000,225,440,"AWD",1350,1,"0.35 0.80 0.02"),
 # --- Sports ---
 @("StrandR","Strand R","Strand","Sports",33000,255,560,"RWD",1350,0,"0.12 0.45 1.0"),
 @("HelixS","Helix S","Helix","Sports",38000,262,600,"AWD",1500,1,"0.08 0.09 0.10"),
 @("TerralineCoupe","Terraline Coupe","Terraline","Sports",41000,266,640,"RWD",1460,0,"0.42 0.18 0.05"),
 @("FalcoRS","Falco RS","Falco","Sports",45000,270,680,"RWD",1450,0,"1.0 0.06 0.35"),
 @("KaitoGTS","Kaito GT-S","Kaito","Sports",47000,275,650,"AWD",1540,1,"0.85 0.85 0.82"),
 @("MeridianGT4","Meridian GT4","Meridian","Sports",52000,278,720,"RWD",1480,0,"0.25 0.03 0.55"),
 @("BastionSport","Bastion Sport","Bastion","Sports",55000,280,760,"AWD",1650,1,"0.01 0.04 0.35"),
 @("VantorGTS","Vantor GTS","Vantor","Sports",58000,285,800,"RWD",1520,0,"1.0 0.62 0.0"),
 @("OrsiniCorsaR","Orsini Corsa R","Orsini","Sports",64000,288,690,"RWD",1340,0,"0.70 0.01 0.01"),
 # --- Supercar ---
 @("AurexV10","Aurex V10","Aurex","Super",145000,315,900,"AWD",1580,0,"0.0 0.38 0.38"),
 @("CorvanSX","Corvan SX","Corvan","Super",160000,320,950,"RWD",1520,0,"1.0 0.095 0.0"),
 @("ValkonV8","Valkon V8","Valkon","Super",175000,322,880,"RWD",1480,1,"0.012 0.012 0.014"),
 @("KaitoNX","Kaito NX","Kaito","Super",195000,318,870,"AWD",1650,1,"0.45 0.47 0.50"),
 @("NovaraR","Novara R","Novara","Super",210000,330,980,"RWD",1500,0,"0.32 0.0 0.02"),
 @("SableGTX","Sable GT-X","Sable Motorworks","Super",230000,335,1000,"AWD",1610,1,"0.12 0.45 1.0"),
 @("MeridianSV","Meridian SV","Meridian","Super",260000,338,1020,"RWD",1550,0,"0.35 0.80 0.02"),
 @("OrsiniStradale","Orsini Stradale","Orsini","Super",290000,342,960,"RWD",1420,0,"0.70 0.01 0.01"),
 # --- Hypercar ---
 @("SolanceX1","Solance X1","Solance","Hyper",850000,375,1450,"RWD",1400,1,"0.25 0.03 0.55"),
 @("AurexOmega","Aurex Omega","Aurex","Hyper",1100000,390,1600,"AWD",1480,0,"0.012 0.012 0.014"),
 @("VorticeE","Vortice E","Vortice","Hyper",1200000,365,1900,"AWD",1900,0,"0.85 0.85 0.82"),
 @("ZephyraHXR","Zephyra HX-R","Zephyra","Hyper",1400000,400,1650,"AWD",1420,1,"1.0 0.095 0.0"),
 @("NovaraApex","Novara Apex","Novara","Hyper",1800000,410,1700,"RWD",1380,1,"0.80 0.50 0.08"),
 # --- Drift ---
 @("Ronin180","Ronin 180","Ronin","Drift",36000,235,620,"RWD",1250,1,"1.0 0.62 0.0"),
 @("HayateTsuru","Hayate Tsuru","Hayate","Drift",42000,240,680,"RWD",1280,1,"0.85 0.85 0.82"),
 @("SableDS2","Sable DS-2","Sable Motorworks","Drift",55000,248,780,"RWD",1340,1,"0.12 0.45 1.0"),
 @("KitsuneD3","Kitsune D3","Kitsune Works","Drift",68000,250,900,"RWD",1320,1,"0.35 0.80 0.02"),
 @("BastionSlide","Bastion Slide V8","Bastion","Drift",75000,255,950,"RWD",1420,0,"0.012 0.012 0.014"),
 # --- Off-Road ---
 @("TundrakTrail","Tundrak Trail","Tundrak","OffRoad",26000,175,780,"AWD",2200,0,"0.02 0.18 0.05"),
 @("DunehawkDX","Dunehawk DX","Dunehawk","OffRoad",38000,200,850,"AWD",1800,1,"1.0 0.62 0.0"),
 @("RidgebackRaider","Ridgeback Raider","Ridgeback","OffRoad",45000,195,1000,"AWD",2100,1,"0.70 0.01 0.01"),
 @("GraniteHD","Granite HD","Granite","OffRoad",52000,170,1300,"AWD",2600,1,"0.45 0.47 0.50"),
 @("MesaRallyR","Mesa Rally R","Mesa","OffRoad",60000,215,700,"AWD",1500,1,"0.12 0.45 1.0"),
 @("CoyoteBaja","Coyote Baja","Coyote","OffRoad",85000,210,1100,"AWD",2050,1,"0.85 0.85 0.82"),
 # ===== 2026-12-11 expansion to 100 cars. Optional 12th field = character trait:
 #       light (less mass), grip (more grip, steadier steering), power (more torque, less grip),
 #       drifty (loose rear, more lock), stable (more downforce, a bit more drag)
 # --- Street ---
 @("PicoSpark","Pico Spark","Pico","Street",4500,175,230,"FWD",980,0,"0.95 0.75 0.05","light"),
 @("RivaGTLine","Riva GT Line","Riva","Street",8000,205,380,"FWD",1300,1,"0.55 0.0 0.0","grip"),
 @("OkapiCross","Okapi Cross","Okapi","Street",10000,195,410,"AWD",1550,1,"0.15 0.30 0.20","stable"),
 @("FennecR","Fennec R","Fennec","Street",13000,218,410,"FWD",1180,1,"0.9 0.9 0.9","power"),
 @("Corso90","Corso 90","Corso","Street",15000,212,360,"RWD",1120,0,"0.6 0.25 0.02","drifty"),
 @("VespinaCabrio","Vespina Cabrio","Vespina","Street",19000,220,430,"RWD",1250,0,"0.4 0.6 0.9","light"),
 @("HarlanExec","Harlan Executive","Harlan","Street",22000,230,520,"AWD",1700,1,"0.02 0.02 0.03","stable"),
 @("QuillESport","Quill E-Sport","Quill","Street",24000,210,600,"AWD",1600,0,"0.0 0.6 0.5","power"),
 # --- Sports ---
 @("StrandRS","Strand RS","Strand","Sports",36000,262,600,"RWD",1320,0,"0.95 0.95 0.1","light"),
 @("AlbaSpider","Alba Spider","Alba","Sports",40000,258,590,"RWD",1250,0,"0.8 0.0 0.05","drifty"),
 @("KoruGT","Koru GT","Koru","Sports",43000,268,660,"AWD",1560,1,"0.05 0.35 0.15","grip"),
 @("TempestS","Tempest S","Tempest","Sports",46000,272,700,"RWD",1480,1,"0.2 0.2 0.25","power"),
 @("HelixRS","Helix RS","Helix","Sports",49000,276,690,"AWD",1490,1,"0.9 0.35 0.0","stable"),
 @("IsoldeGT","Isolde GT","Isolde","Sports",51000,274,680,"RWD",1430,0,"0.5 0.75 0.95","grip"),
 @("PrimaVeloce","Prima Veloce","Prima","Sports",54000,282,740,"RWD",1460,0,"0.75 0.0 0.2","power"),
 @("CastellanS","Castellan S","Castellan","Sports",57000,279,770,"AWD",1620,1,"0.3 0.32 0.35","stable"),
 @("RookCS","Rook CS","Rook","Sports",60000,284,720,"RWD",1380,0,"0.02 0.15 0.6","light"),
 @("FalcoRSR","Falco RS-R","Falco","Sports",66000,290,760,"RWD",1400,1,"1.0 0.06 0.35","grip"),
 # --- Supercar ---
 @("ValkonV8S","Valkon V8 S","Valkon","Super",150000,316,860,"RWD",1460,1,"0.95 0.8 0.0","light"),
 @("IronclawGT","Ironclaw GT","Ironclaw","Super",165000,318,1000,"AWD",1720,1,"0.15 0.16 0.18","stable"),
 @("CorvanSXR","Corvan SX-R","Corvan","Super",185000,326,970,"RWD",1480,0,"1.0 0.095 0.0","grip"),
 @("LyraV12","Lyra V12","Lyra","Super",200000,334,1010,"RWD",1600,0,"0.6 0.65 0.7","power"),
 @("KaitoNXR","Kaito NX-R","Kaito","Super",220000,328,920,"AWD",1590,1,"0.9 0.9 0.92","grip"),
 @("AurexV10S","Aurex V10 S","Aurex","Super",240000,332,950,"AWD",1540,0,"0.0 0.5 0.1","stable"),
 @("ScaraboR","Scarabo R","Scarabo","Super",255000,336,990,"RWD",1450,1,"0.4 0.0 0.6","drifty"),
 @("NovaraRS","Novara RS","Novara","Super",275000,340,1030,"RWD",1470,0,"0.32 0.0 0.02","light"),
 @("TitanoGT","Titano GT","Titano","Super",310000,345,1080,"AWD",1650,1,"0.05 0.05 0.3","power"),
 # --- Hypercar ---
 @("SolanceX1R","Solance X1-R","Solance","Hyper",900000,380,1500,"RWD",1360,1,"0.25 0.03 0.55","light"),
 @("EclipsaZ","Eclipsa Z","Eclipsa","Hyper",950000,372,1550,"AWD",1500,0,"0.01 0.01 0.012","grip"),
 @("VorticeES","Vortice E-S","Vortice","Hyper",1000000,360,2000,"AWD",1950,0,"0.0 0.7 0.9","power"),
 @("AurexOmegaR","Aurex Omega R","Aurex","Hyper",1250000,395,1650,"AWD",1450,0,"0.85 0.85 0.82","stable"),
 @("KaitoZen","Kaito Zen","Kaito","Hyper",1300000,385,1580,"AWD",1470,1,"0.9 0.2 0.0","grip"),
 @("OrsiniUltima","Orsini Ultima","Orsini","Hyper",1500000,398,1620,"RWD",1390,0,"0.70 0.01 0.01","light"),
 @("MeridianAether","Meridian Aether","Meridian","Hyper",1650000,405,1720,"AWD",1520,1,"0.1 0.25 0.6","stable"),
 @("ZephyraOmniX","Zephyra Omni-X","Zephyra","Hyper",2000000,415,1800,"AWD",1450,1,"1.0 0.62 0.0","power"),
 # --- Drift ---
 @("Ronin200","Ronin 200","Ronin","Drift",30000,232,580,"RWD",1220,1,"0.9 0.9 0.9","light"),
 @("HayateKaze","Hayate Kaze","Hayate","Drift",39000,242,650,"RWD",1260,1,"0.0 0.4 0.8","drifty"),
 @("MarlowSlide","Marlow Slide","Marlow","Drift",44000,238,600,"RWD",1180,1,"1.0 0.3 0.6","drifty"),
 @("KitsuneD4","Kitsune D4","Kitsune Works","Drift",58000,252,850,"RWD",1300,1,"0.95 0.5 0.0","power"),
 @("TorvikSmoke","Torvik Smoke","Torvik","Drift",62000,246,820,"RWD",1350,1,"0.15 0.15 0.15","drifty"),
 @("SableDS3","Sable DS-3","Sable Motorworks","Drift",70000,254,880,"RWD",1330,1,"0.12 0.45 1.0","grip"),
 @("OniV8","Oni V8","Oni","Drift",78000,258,980,"RWD",1440,0,"0.6 0.0 0.0","power"),
 @("BastionSlideX","Bastion Slide X","Bastion","Drift",90000,262,1020,"RWD",1400,1,"0.35 0.80 0.02","drifty"),
 # --- Off-Road ---
 @("TundrakScout","Tundrak Scout","Tundrak","OffRoad",22000,165,700,"AWD",2000,0,"0.5 0.45 0.3","light"),
 @("BurroTrail","Burro Trail","Burro","OffRoad",32000,180,820,"AWD",2150,1,"0.75 0.6 0.4","stable"),
 @("DunehawkSX","Dunehawk SX","Dunehawk","OffRoad",48000,205,900,"AWD",1750,1,"0.95 0.95 0.95","power"),
 @("MesaRallyEvo","Mesa Rally Evo","Mesa","OffRoad",65000,220,760,"AWD",1480,1,"0.0 0.3 0.7","grip"),
 @("GraniteMax","Granite Max","Granite","OffRoad",72000,175,1400,"AWD",2700,1,"0.3 0.32 0.2","power"),
 @("CoyoteBajaR","Coyote Baja R","Coyote","OffRoad",95000,218,1200,"AWD",2000,1,"1.0 0.4 0.0","light"),
 @("RidgebackApex","Ridgeback Apex","Ridgeback","OffRoad",110000,212,1150,"AWD",2100,1,"0.02 0.02 0.03","stable")
)

# per-class tuning templates
$cls = @{
 Street  = @{ Gears="(3.60,2.15,1.50,1.15,0.92)";             Final=3.9; Rpm=6600; Idle=850;  Shift=0.28; Drag=0.33; Down=0.05; GF=2.9; GR=3.2; Brake=2.5; Steer=40; HSS=0.40; HB=0.60; CD=600; CH=180; Pawn="SportsCar/BP_SportsCar_Pawn.BP_SportsCar_Pawn_C" }
 Sports  = @{ Gears="(3.80,2.40,1.70,1.30,1.05,0.88)";        Final=3.2; Rpm=7500; Idle=900;  Shift=0.20; Drag=0.31; Down=0.11; GF=3.1; GR=3.5; Brake=2.8; Steer=40; HSS=0.35; HB=0.55; CD=650; CH=190; Pawn="SportsCar/BP_SportsCar_Pawn.BP_SportsCar_Pawn_C" }
 Super   = @{ Gears="(3.40,2.30,1.70,1.35,1.12,0.95,0.80)";   Final=3.1; Rpm=8500; Idle=1000; Shift=0.12; Drag=0.30; Down=0.20; GF=3.3; GR=3.7; Brake=3.4; Steer=36; HSS=0.30; HB=0.60; CD=680; CH=185; Pawn="SportsCar/BP_SportsCar_Pawn.BP_SportsCar_Pawn_C" }
 Hyper   = @{ Gears="(3.30,2.25,1.70,1.35,1.12,0.95,0.82)";   Final=3.0; Rpm=9000; Idle=1100; Shift=0.08; Drag=0.28; Down=0.35; GF=3.6; GR=4.0; Brake=4.6; Steer=34; HSS=0.28; HB=0.65; CD=700; CH=180; Pawn="SportsCar/BP_SportsCar_Pawn.BP_SportsCar_Pawn_C" }
 Drift   = @{ Gears="(3.60,2.30,1.60,1.20,1.00)";             Final=3.6; Rpm=8000; Idle=950;  Shift=0.18; Drag=0.33; Down=0.05; GF=3.2; GR=2.7; Brake=3.0; Steer=55; HSS=0.45; HB=0.40; CD=650; CH=200; Pawn="SportsCar/BP_SportsCar_Pawn.BP_SportsCar_Pawn_C" }
 OffRoad = @{ Gears="(4.10,2.60,1.70,1.25,1.00)";             Final=3.7; Rpm=5500; Idle=800;  Shift=0.30; Drag=0.42; Down=0.0;  GF=3.0; GR=3.2; Brake=2.2; Steer=40; HSS=0.45; HB=0.60; CD=750; CH=240; Pawn="OffroadCar/BP_OffroadCar_Pawn.BP_OffroadCar_Pawn_C" }
}

function F([double]$v, [string]$fmt = "0.###") { return $v.ToString($fmt, $inv) }

$lines = New-Object System.Collections.Generic.List[string]
$lines.Add("; ROSTER-GENERATED-BEGIN (Tools/generate_roster.ps1 - do not edit by hand)")
$i = 0
foreach ($c in $cars) {
  $id,$name,$maker,$class,$price,$top,$torque,$drive,$mass,$turbo,$paint,$trait = $c
  $t = $cls[$class]
  # small deterministic variation so cars in a class feel different
  $v = (($i * 37) % 11 - 5) / 100.0
  $rgb = $paint.Split(" ")
  $split = if ($drive -eq "AWD") { 0.6 } else { 0.5 }
  # character trait (expansion cars only; the original 40 have none, so their numbers are unchanged)
  $gf = $t.GF * (1 + $v); $gr = $t.GR * (1 + $v); $steer = $t.Steer; $hss = $t.HSS; $hb = $t.HB; $down = $t.Down; $drag = $t.Drag
  switch ($trait) {
    "light"  { $mass = [math]::Round($mass * 0.92); $gf *= 1.02; $gr *= 1.02 }
    "grip"   { $gf *= 1.07; $gr *= 1.07; $hss += 0.04 }
    "power"  { $torque = [math]::Round($torque * 1.08); $gf *= 0.97; $gr *= 0.95 }
    "drifty" { $gr *= 0.9; $steer += 6; $hb -= 0.08 }
    "stable" { $down += 0.08; $drag += 0.02; $hss -= 0.03; $gr *= 1.04 }
  }
  $line = "+Vehicles=(Id=`"$id`",DisplayName=`"$name`",Manufacturer=`"$maker`",VehicleClass=$class,PawnClass=`"/Game/VehicleTemplate/Blueprints/$($t.Pawn)`",Price=$price,TopSpeedKmh=$top,MaxTorqueNm=$torque," +
    "MaxRPM=$(F ($t.Rpm * (1 + $v) ) '0'),IdleRPM=$($t.Idle),EngineBrakeEffect=0.2,EngineRevUpMOI=$(F (5.0 - $t.Rpm / 3000.0) '0.0'),EngineRevDownRate=$(F ($t.Rpm / 11.0) '0'),bTurbo=$(if ($turbo) {'True'} else {'False'})," +
    "GearRatios=$($t.Gears),ReverseRatio=3.6,FinalDrive=$(F ($t.Final * (1 - $v / 2))),ShiftTime=$(F $t.Shift),Drivetrain=$drive,FrontRearSplit=$split,MassKg=$mass," +
    "DragCoefficient=$(F $drag),DownforceCoefficient=$(F $down),FrontGrip=$(F $gf),RearGrip=$(F $gr),BrakeTorque=$(F ($mass * $t.Brake) '0'),HandbrakeTorque=$(if ($class -eq 'Drift') {8000} else {6000})," +
    "MaxSteerAngle=$steer,HighSpeedSteerFactor=$(F $hss),HandbrakeRearGripScale=$(F $hb),ChaseDistance=$($t.CD),ChaseHeight=$($t.CH),DefaultPaint=(R=$($rgb[0]),G=$($rgb[1]),B=$($rgb[2]),A=1.0))"
  $lines.Add($line)
  $i++
}
$lines.Add("; ROSTER-GENERATED-END")

$text = [IO.File]::ReadAllText($ini)
$block = ($lines -join "`r`n")
if ($text -match "(?s); ROSTER-GENERATED-BEGIN.*?; ROSTER-GENERATED-END") {
  $text = [regex]::Replace($text, "(?s); ROSTER-GENERATED-BEGIN.*?; ROSTER-GENERATED-END", [System.Text.RegularExpressions.MatchEvaluator]{ param($m) $block })
} else {
  # insert right after the last hand-written catalog entry
  $idx = $text.LastIndexOf("+Vehicles=(Id=`"Ridgeback4x4`"")
  $end = $text.IndexOf("`n", $idx) + 1
  $text = $text.Substring(0, $end) + $block + "`r`n" + $text.Substring($end)
}
[IO.File]::WriteAllText($ini, $text)
"Generated $($cars.Count) vehicles"
