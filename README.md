# DEAD HOUR

**Tagsüber looten und PvP, abends Verteidigung bauen, um Mitternacht kommt die Horde.**

Ein Unreal Engine 5 Survival-Shooter in C++:
- **Gunplay wie CoD**: schnelles ADS, Hipfire-Bloom, Rückstoß mit teilweiser Erholung, Sprint-Out-Delay, Slide, Hitmarker (weiß / gelb = Kopf / rot = Kill), Headshot-Multiplikator, kurze Time-to-Kill.
- **Survival wie DayZ**: Hunger, Durst, Ausdauer, Blutung, Infektion, Inventar, durchsuchbare Container. Beim Tod lässt du alles in einem Rucksack fallen.
- **Horden wie in Days Gone**: Hunderte Freaker strömen aus 1 bis 3 Richtungen durch die Straßen, meist Runner, dazu ein paar Brutes. Sie reißen deine Barrikaden ein. Jede Nacht wird die Horde größer.

> Alles (Stadt, Licht, Waffen, Zombies, HUD) wird **im Code generiert**. Das Projekt braucht keine einzige `.uasset`-Datei und läuft auf der leeren Engine-Map. Das macht das Repo klein. Echte Modelle, Animationen und Sounds kannst du später einsetzen.

## Spielablauf (24h-Zyklus)

| Uhrzeit | Phase | Was passiert | Echtzeit (Standard) |
|---|---|---|---|
| 06:00–18:00 | **LOOT** | Stadt plündern, PvP gegen andere Spieler, ein paar Zombies streifen umher | 10 min |
| 18:00–24:00 | **FORTIFY** | Barrikaden, Metallwände, Stachelfallen und Sandsäcke bauen | 4 min |
| 00:00–05:00 | **HORDE** | Die Horde greift an | 6 min |
| 05:00–06:00 | **DAWN** | Übrige Zombies verbrennen in der Sonne, um 06:00 werden alle Container neu befüllt | 30 s |

Die Zeiten stellst du in `Config/DefaultGame.ini` unter `[/Script/DeadHour.DHGameMode]` ein.

**Die Stadt:** Ein 7×7-Block-Raster mit Gebäuden, Gassen, Autowracks, Betonsperren und Schutthaufen. In der **Mitte liegt ein Militär-Checkpoint** mit den besten Waffen (M4, R700). Dort ist der PvP-Hotspot. Bei jedem Match entsteht eine neue Stadt (Seed).

## Steuerung

| Aktion | PC | Gamepad |
|---|---|---|
| Bewegen / Umsehen | WASD / Maus | Linker / rechter Stick |
| Schießen / Zielen (ADS) | LMB / RMB | RT / LT |
| Sprinten / Ducken (beim Sprinten = Slide) | Shift / C oder Strg | L3 / B |
| Springen | Space | A |
| Nachladen | R | X |
| Durchsuchen | F | Y |
| Nahkampf | V | R3 |
| Waffe 1 / 2 / wechseln | 1 / 2 / Mausrad | RB |
| Ersatzwaffe aus dem Inventar ausrüsten | T | D-Pad rechts |
| Baumodus / nächstes Teil / drehen | B / E / Q | D-Pad hoch / LB / D-Pad links |
| Taschenlampe | L | D-Pad runter |
| Essen / Trinken / Verband / Medkit / Antibiotika | 3 / 4 / 5 / 6 / 7 | – |

**Android:** Links ist ein virtueller Stick zum Laufen, rechts einer zum Umsehen, dazu Buttons für FIRE, ADS, R, JUMP, CROUCH, SWAP, MELEE, RUN, LOOT, HEAL, LIGHT und BUILD.
Auf dem PC kannst du die Touch-Buttons mit `DeadHour.exe -touch` testen.

## Multiplayer (PvP)

LAN/IP über das Null-Subsystem:
```bash
DeadHour.exe /Engine/Maps/Entry?listen
```
```bash
DeadHour.exe 192.168.0.42
```
Der erste Befehl startet einen Host, der zweite verbindet sich mit der IP des Hosts. In Development-Builds gibt es zusätzlich die Konsolenbefehle `Host` und `Join <ip>`. Ein dedizierter Server geht mit `DeadHourServer.Target.cs`, dafür brauchst du eine Source-Engine.

## Bauen: EXE und APK

### Voraussetzungen
1. **Unreal Engine 5.8** (Epic Games Launcher) mit **Visual Studio 2022** (Workload „Spieleentwicklung mit C++“).
2. Für Android: **Android Studio**, dann in UE *Plattformen → Android → SDK installieren* (Turnkey) oder `Engine\Extras\Android\SetupAndroid.bat`. Die Android-SDK-Lizenz einmal im Editor akzeptieren: *Projekteinstellungen → Android → Accept SDK License*.

### Im Editor
Rechtsklick auf `DeadHour.uproject` → *Generate Visual Studio project files*. Danach öffnen und kompilieren. Gepackt wird über *Plattformen → Windows / Android → Projekt packen*.

### Per Skript
```bat
Scripts\BuildWindows.bat "C:\Program Files\Epic Games\UE_5.8"
```
Das legt `Build\Windows\Windows\DeadHour.exe` an.
```bat
Scripts\BuildAndroid.bat "C:\Program Files\Epic Games\UE_5.8"
```
Das legt `Build\Android\...\DeadHour-arm64.apk` an. Die APK enthält alle Daten (`bPackageDataInsideApk`).
Auf Linux/macOS: `Scripts/build.sh /pfad/zur/Engine Android`.

### GitHub Actions
`.github/workflows/build.yml` baut die EXE und die APK auf einem **self-hosted Windows-Runner** mit dem Label `unreal`. GitHub-eigene Runner haben keine Unreal Engine. Setze die Repo-Variable `UE_ROOT`. Bei einem Tag `v*` landen beide Builds automatisch in einem GitHub-Release.

## Eigene 3D-Modelle (Fab / Epic-Account) einbinden

Du musst keinen Code ändern. Alles wird im Editor per Dropdown eingestellt.

1. **Assets ins Projekt holen:** Öffne das Projekt im Editor und dann *Fenster → Fab* (früher Marketplace / Epic Launcher → Bibliothek → „Zum Projekt hinzufügen“). Die Assets landen in `Content/`.
2. **Zuweisen:** *Bearbeiten → Projekteinstellungen → Game → **Dead Hour Assets***:

| Bereich | Feld | Was du auswählst |
|---|---|---|
| Player | `Player Mesh`, `Player Anim Class` | Skeletal Mesh und Animation Blueprint deines Charakters (z. B. Mannequin `ABP_Manny`) |
| Player | `Player Mesh Transform` | Standard Z −92 und Yaw −90 passen für Mannequin-Skelette |
| Player | `Hand Socket`, `Head Bone` | Knochen für die Waffe (`hand_r`) und für die Kopf-Hitbox (`head`) |
| Weapons | `Weapons` → Eintrag pro Waffe (Rifle, SMG, …) | Static oder Skeletal Mesh, Position in der Hand, `Muzzle Socket`, Schuss- und Nachlade-Sound |
| Weapons | `Hit Marker Sound`, `Kill Confirm Sound` | Hitmarker-„Tick“ und Kill-Sound |
| Zombies | `Zombie Meshes` (mehrere möglich), `Zombie Anim Class` | Zombie-Modelle und ihr Animation Blueprint, jeder Zombie bekommt zufällig eines davon |
| Zombies | `Zombie Attack Montage`, `Zombie Growls`, `Zombie Attack Sound`, `Horde Start Sound` | Angriffsanimation und Sounds |
| World | `Building Meshes`, `Car Meshes` | Gebäude und Autowracks, sie werden automatisch auf die Grundstücke der Stadt skaliert |
| World | `Container Meshes`, `Build Piece Meshes` | Modelle für Kisten, Müllcontainer usw. und für Barrikaden, Wände, Spikes und Sandsäcke |

**Aktuell eingestellt** (in `Config/DefaultGame.ini`). Fehlen die Assets, etwa nach einem frischen Klon, zeigt das Spiel einfach Platzhalter:

| Was | Asset | Herkunft |
|---|---|---|
| Spieler / Zombies | `SKM_Manny_Simple`, `SKM_Quinn_Simple` mit `ABP_Unarmed` | UE-5.8-Mannequin (`/Game/Characters`, aus `Engine/Templates/TemplateResources`) |
| Zombie-Angriff | `AM_Zombie_Attack` (Montage aus `MM_Attack_01`) | `/Game/DeadHour/Anims` |
| Waffen | AssaultRifle, SMG, Shotgun, Pistol, Mk11 (Sniper) mit MetaSound-Schüssen und Magazin-Sounds | FPS Multiplayer Template 6 (`/Game/FPS`) |
| Gebäude | Warehouse, Tower, Tower_01, Tower_03, Background_Building_01 | FPS Multiplayer Template 6 |
| Container / Bauteile | LargeBox, Dumpster, Medkit, AmmoBox / Container (Metallwand), Jersey Barrier (Sandsäcke) | FPS Multiplayer Template 6 |

Ebenfalls im Projekt, aber noch nicht zugewiesen: **FPS Weapon Pack Vol 2** (`/Game/FPSWeaponPackVol2`: KA5c, KA Val, SMG11, SMG90, Shot12, 1911). Diese Modelle zeigen entlang X, brauchen also Yaw 0 statt −90.

Was leer bleibt, wird weiter als Platzhalter-Form gezeigt. Die Hitboxen bleiben unsichtbar erhalten, damit Headshots weiter funktionieren. Hat ein Modell ein Physics Asset, fällt es beim Tod als Ragdoll um.

Die Einstellungen werden in `Config/DefaultGame.ini` gespeichert, die du committen kannst. Beim Packen wird der ganze `Content/`-Ordner mitgekocht. Lösch deshalb Asset-Packs, die du nicht nutzt, sonst wird die APK unnötig groß.

> ⚠️ **Lizenz:** Fab-/Marketplace-Assets dürfen im fertigen Spiel enthalten sein, aber **nicht roh in einem öffentlichen Repo** liegen. Deshalb steht `Content/` in `.gitignore`. Wenn du die Assets mitversionieren willst, stell das Repo auf **privat** und entferne die Zeile (große Dateien laufen dann über Git LFS).

## Code-Übersicht (`Source/DeadHour`)

| Datei | Inhalt |
|---|---|
| `DHGameMode` | 24h-Zyklus, Phasen, Respawn, Spawn-Schutz, Kill-Feed |
| `DHCharacter` | FPS-Controller, Gunplay, Slide, Looten, Bauen, Tod mit Rucksack-Drop |
| `DHTypes` | Waffen-Tabelle (Schaden, RPM, Rückstoß, Spread …), Items, Bauteile |
| `DHSurvivalComponent` | Gesundheit, Hunger, Durst, Ausdauer, Blutung, Infektion |
| `DHInventoryComponent` | Inventar mit Stapeln |
| `DHLootContainer` | Kisten, Container, Kofferräume, Medizin- und Militärkisten mit Loot-Tabellen |
| `DHBuildable` | Barrikaden mit HP, Stachelfallen |
| `DHZombie` | Shambler / Runner / Brute, Steering-KI ohne Navmesh, zerstört Barrikaden |
| `DHHordeDirector` | Umherstreifende Zombies am Tag, die Mitternachtshorde, Lärm-System (Schüsse locken an) |
| `DHCityGenerator` | Prozedurale Stadt aus instanzierten Meshes |
| `DHEnvironment` | Sonne und Mond, Himmel, Nebel (bei der Horde rot) |
| `DHHUD` | Canvas-HUD und Touch-Buttons |
| `DHAssetSettings` | Projekteinstellung „Dead Hour Assets“ für eigene Modelle, Animationen und Sounds |

Die Waffenwerte änderst du in `Source/DeadHour/Private/DHTypes.cpp` (`GWeapons`).

## Nächste Schritte
- Partikel (Mündungsfeuer, Blut, Einschläge)
- First-Person-Arme mit Nachlade-Animationen
- Betretbare Gebäude (Modular-Kit), Fahrzeuge, Crafting
- Dedizierter Server und Matchmaking (EOS)
