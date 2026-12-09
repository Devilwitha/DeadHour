# DEAD HOUR

**Tagsüber looten und PvP, abends Verteidigung bauen, um Mitternacht kommt die Horde.**

Ein Unreal Engine 5 Survival-Shooter in C++:
- **Gunplay wie CoD**: schnelles ADS, Hipfire-Bloom, Rückstoß mit teilweiser Erholung, Sprint-Out-Delay, Slide, Hitmarker (weiß / gelb = Kopf / rot = Kill), Headshot-Multiplikator, kurze Time-to-Kill.
- **Zielen über Kimme und Korn**: First-Person-Arme mit Animationen für Sprint, Schuss, Nachladen und Ziehen. Aus der Hüfte liegt die Waffe waagerecht rechts unten wie in den meisten Shootern. Beim ADS liegt die Visierlinie der Waffe (oder der Optik) genau auf der Bildmitte. Red Dot und Prism zeigen ihren Leuchtpunkt, das Sniper-Scope ein Zielfernrohr mit Atem anhalten. Dazu Mündungsfeuer, Hülsenauswurf und Einschläge (Niagara).
- **Menüs**: Hauptmenü (Solo, Server hosten, Server beitreten, Einstellungen), Pausemenü und Einstellungen für Empfindlichkeit, Sichtfeld, Lautstärke, invertierte Maus und Vollbild.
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
| Durchsuchen / Werkbank benutzen | F | Y |
| Nahkampf | V | R3 |
| Waffe 1 / 2 / wechseln | 1 / 2 / Mausrad | RB |
| Ersatzwaffe aus dem Inventar ausrüsten | T | D-Pad rechts |
| Baumodus / nächstes Teil / drehen | B / E / Q | D-Pad hoch / LB / D-Pad links |
| Taschenlampe | L | D-Pad runter |
| Essen / Trinken / Verband / Medkit / Antibiotika | 3 / 4 / 5 / 6 / 7 | – |
| Atem anhalten (beim Zielen mit Sniper-Scope) | Shift halten | L3 halten |
| Pausemenü | Esc / P | Start |

**Android:** Links ist ein virtueller Stick zum Laufen, rechts einer zum Umsehen, dazu Buttons für FIRE, ADS, R, JUMP, CROUCH, SWAP, MELEE, RUN, LOOT, HEAL, LIGHT und BUILD.
Auf dem PC kannst du die Touch-Buttons mit `DeadHour.exe -touch` testen.

## Zielen, Waffen und Menüs

**Arme und Waffe:** Die Arme sind `SKM_Manny` mit den FPP-Animationen aus dem FPS-Template (`/Game/FPS/Animations/FPP/<Set>`). Jede Waffe nennt in `FP Anim Prefix` ihr Set (AR, SMG, Shotgun, Pistol, Rifle). Die Waffe sitzt am Knochen `hand_r` mit genau dem Griff, den das Template selbst benutzt (`FP Grip Rotation` / `FP Grip Offset`). Ein eigenes Anim-Blueprint braucht es nicht: `DHFPAnimInstance` mischt die Animationen im Code.

**ADS:** Beim Zielen wird die ganze Waffe so verschoben, dass ihr Socket `aimSocket` (Kimme und Korn) mittig vor der Kamera liegt, im Abstand `Aim Eye Distance`. Mit Optik zählt deren `aimSocket`. Schuss- und Nachladeanimationen laufen auch beim Zielen weiter. Ohne Arme (Platzhalter-Waffe, Werkbank) wird die Waffe wie bisher frei vor der Kamera gehalten.

**Hüfte:** Die Arme halten in der Hüfte dieselbe Zielhaltung wie beim ADS. Die Waffe wird dafür nur nach rechts unten versetzt und leicht nach innen gedreht, wie in den meisten Shootern. Die Idle-Animationen des Templates nutzt das Spiel bewusst nicht: Sie halten die Waffen 9 bis 15 Grad nach oben gekippt und bei jeder Waffe anders hoch. Wo die Waffe liegt, stellst du global mit `First Person Hip Offset` / `First Person Hip Rotation` ein und pro Waffe mit `FP Hip Offset` / `FP Hip Rotation`, die dazu addiert werden. Die Pistole sitzt so etwas weiter rechts unten. Sprint, Nachladen und Ziehen spielen ihre Template-Animation mit der Template-Kamera ab.

**Sniper-Scope:** Ab etwa 90 % ADS erscheint das Zielfernrohr mit Absehen. Das Bild schwankt. Mit Shift (Gamepad L3) hältst du bis zu 4 Sekunden den Atem an, danach erholt sich die Luft in 3 Sekunden.

**Menüs:** Beim Start erscheint das Hauptmenü über der Stadt. *Server hosten* startet einen LAN-Server, *Server beitreten* fragt nach der IP und merkt sie sich. Esc öffnet das Pausemenü, im Solo-Spiel hält das das Spiel an. Die Einstellungen landen in `Saved/Config/<Plattform>/GameUserSettings.ini` unter `[DeadHour.Settings]`. Der Startparameter `-nomenu` überspringt das Hauptmenü.

**Testen (nur Development-Build):** Der Konsolenbefehl `DHTest <Spec>` oder der Startparameter `-DHTest=<Spec>` gibt dir eine Waffe mit Anbauteilen und Munition und hält Zombies fern. Die Spec ist eine Komma-Liste aus `rifle` / `smg` / `shotgun` / `pistol` / `sniper`, `reddot` / `prism` / `scope` / `supp` / `laser` sowie `ads` (zielt dauerhaft) und `fire` (schießt jede Sekunde), z. B. `-DHTest=sniper,scope,ads`.

## Waffen-Werkbank

In der Stadt stehen Werkbänke mit einer Arbeitslampe: eine am Militär-Checkpoint in der Mitte und weitere auf leeren Grundstücken („Garagen“). Mit **F** öffnest du den Waffen-Editor für die Waffe in deiner Hand. Die Waffe wird dann seitlich vor dir gezeigt, und jede Auswahl siehst du sofort als Vorschau daran.

| Teil | Optionen | Wirkung | Kosten |
|---|---|---|---|
| Optic | Red Dot, Prism 2.5x, Sniper Scope (nur M4 / R700) | Bessere ADS-Genauigkeit und mehr Zoom, größere Optiken zielen langsamer | 3 / 5 / 8 Schrott |
| Muzzle | Suppressor | Zombies hören dich nur aus einem Drittel der Entfernung, kein Mündungsfeuer, −8 % Schaden | 6 Schrott |
| Underbarrel | Laser | Hipfire-Streuung −40 % | 4 Schrott |
| Magazine | Extended Mag | +50 % Magazin, etwas langsameres Nachladen | 4 Schrott, 1 Holz |
| Paint | Gold, Rust Red, Blackout | Nur Optik | 1 Schrott |

Ausbauen kostet nichts. Rechts siehst du die Werte vorher und nachher, grün heißt besser, rot schlechter. Anbauteile gehören zur Waffe: Wirfst du sie weg (Tod, Tausch mit **T**), sind sie verloren. Im Editor bist du wehrlos, also pass auf Zombies auf.

| Aktion | PC | Gamepad | Touch |
|---|---|---|---|
| Teil wählen | W / S | Linker Stick ↑↓ | UP / DOWN |
| Option wählen | A / D | Linker Stick ←→ | `<` / `>` in der Zeile |
| Einbauen | F, LMB auf INSTALL | Y | INSTALL |
| Andere Waffe | 1 / 2 | RB | – |
| Schließen | Tab / Esc | B / Start | CLOSE |

Mit der Maus kannst du alles direkt anklicken. Kostenwerte und Effekte stehen in `Source/DeadHour/Private/DHTypes.cpp` (`GMods`, `ApplyMods`).

**Testen (nur Development-Build):** Der Konsolenbefehl `DHBench` oder der Startparameter `-DHBench` gibt dir 40 Schrott, 10 Holz und eine M4, stellt dich an die nächste Werkbank, entfernt Zombies in der Nähe und öffnet den Editor.

## Multiplayer (PvP)

LAN/IP über das Null-Subsystem. Am einfachsten geht das im Hauptmenü (*Server hosten* / *Server beitreten*). Ohne Menü per Startparameter:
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
   Die aktuell eingestellten Assets holt `Scripts\ImportEpicAssets.ps1` in einem Rutsch, zum Beispiel nach einem frischen Klon (`Content/` ist nicht im Repo):
   ```powershell
   powershell -ExecutionPolicy Bypass -File Scripts\ImportEpicAssets.ps1
   ```
   Das Skript kopiert Mannequin und Fahrzeuge aus den Engine-Templates, dazu die Fab-Packs aus dem Vault-Cache des Launchers. Danach führt es `Scripts/SetupAssets.py` aus, das die Zombie-Montage anlegt und die Material-Flags für instanzierte Gebäude setzt.
2. **Zuweisen:** *Bearbeiten → Projekteinstellungen → Game → **Dead Hour Assets***:

| Bereich | Feld | Was du auswählst |
|---|---|---|
| Player | `Player Mesh`, `Player Anim Class` | Skeletal Mesh und Animation Blueprint deines Charakters (z. B. Mannequin `ABP_Manny`) |
| Player | `Player Mesh Transform` | Standard Z −92 und Yaw −90 passen für Mannequin-Skelette |
| Player | `Hand Socket`, `Head Bone` | Knochen für die Waffe (`hand_r`) und für die Kopf-Hitbox (`head`) |
| Player | `First Person Arms`, `First Person Arms Transform`, `First Person Weapon Bone`, `First Person Hidden Bones` | Skelett für die Arme in der Ich-Perspektive, seine Lage zur Kamera, der Knochen, an dem die Waffe hängt, und Knochen, die ausgeblendet werden (Kopf, Beine) |
| Weapons | `Weapons` → `FP Anim Prefix`, `FP Grip Rotation`, `FP Grip Offset` | Animations-Set der Arme und Griff der Waffe am Knochen (leer = Waffe ohne Arme) |
| Weapons | `Weapons` → `Aim Socket`, `Aim Eye Distance` | Socket für Kimme und Korn und Abstand der Visierung zum Auge beim ADS |
| Player | `First Person Hip Offset`, `First Person Hip Rotation` | Hüfthaltung aller Waffen: Lage der Kimme gegenüber dem ADS (X vor, Y rechts, Z hoch, cm) und Drehung/Neigung der Waffe |
| Weapons | `Weapons` → `FP Hip Offset`, `FP Hip Rotation` | Feinkorrektur der Hüfthaltung für eine Waffe (wird zu den globalen Werten addiert) |
| Weapons | `Weapons` → `Muzzle Flash FX`, `Shell Eject FX` (+ Sockets) | Niagara-Effekte für Mündungsfeuer und Hülsenauswurf |
| Weapons | `Impact FX`, `Flesh Impact FX`, `Impact Sound` | Einschläge in Wände und in Körper |
| UI | `Menu Music`, `Menu Click Sound` | Musik im Hauptmenü und Klick-Sound der Buttons |
| Weapons | `Weapons` → Eintrag pro Waffe (Rifle, SMG, …) | Static oder Skeletal Mesh, Position in der Hand, `Muzzle Socket`, Schuss- und Nachlade-Sound |
| Weapons | `Hit Marker Sound`, `Kill Confirm Sound` | Hitmarker-„Tick“ und Kill-Sound |
| Zombies | `Zombie Meshes` (mehrere möglich), `Zombie Anim Class` | Zombie-Modelle und ihr Animation Blueprint, jeder Zombie bekommt zufällig eines davon |
| Weapons | `Mod Visuals`, `Weapon Skins`, `Craft Sound` | Modelle der Anbauteile (Mesh und Socket an der Waffe), Lackierungen 1–3 (ersetzen Material-Slot 0), Werkbank-Sound |
| Zombies | `Zombie Attack Montage`, `Zombie Growls`, `Zombie Attack Sound`, `Horde Start Sound` | Angriffsanimation und Sounds |
| Zombies | `Zombie Tint Parameter`, `Zombie Tints` | Farbe für menschliche Modelle, damit sie infiziert aussehen (Mannequin: `Paint Tint`) |
| World | `Building Meshes`, `Car Meshes` | Gebäude und Autowracks, sie werden automatisch auf die Grundstücke der Stadt skaliert |
| World | `Container Meshes`, `Build Piece Meshes` | Modelle für Kisten, Müllcontainer usw. und für Barrikaden, Wände, Spikes und Sandsäcke |
| World | `Workbench Mesh` | Modell der Werkbank (leer = Platzhalter-Tisch mit Schraubstock und Werkzeugwand) |

**Aktuell eingestellt** (in `Config/DefaultGame.ini`). Fehlen die Assets, etwa nach einem frischen Klon, zeigt das Spiel einfach Platzhalter:

| Was | Asset | Herkunft |
|---|---|---|
| Spieler / Zombies | `SKM_Manny_Simple`, `SKM_Quinn_Simple` mit `ABP_Unarmed`; Zombies grün / blutrot / grau eingefärbt | UE-5.8-Mannequin (`/Game/Characters`, aus `Engine/Templates/TemplateResources`) |
| Zombie-Angriff | `AM_Zombie_Attack` (Montage aus `MM_Attack_01`) | `/Game/DeadHour/Anims` |
| First-Person-Arme | `SKM_Manny` mit den FPP-Sets AR, SMG, Shotgun, Pistol, Rifle | FPS Multiplayer Template 6 (`/Game/FPS/Demo`, `/Game/FPS/Animations/FPP`) |
| Effekte | Mündungsfeuer, Hülsen, `NS_ImpactConcrete`, `SC_BulletImpact_05`, Menümusik `Starter_Music01` | FPS Multiplayer Template 6 |
| Waffen | AssaultRifle, SMG, Shotgun, Pistol, Mk11 (Sniper) mit MetaSound-Schüssen und Magazin-Sounds | FPS Multiplayer Template 6 (`/Game/FPS`) |
| Gebäude | Warehouse, Tower, Tower_01, Tower_03, Background_Building_01 | FPS Multiplayer Template 6 |
| Container / Bauteile | LargeBox, Dumpster, Medkit, AmmoBox / Container (Metallwand), Jersey Barrier (Sandsäcke) | FPS Multiplayer Template 6 |
| Anbauteile / Lackierungen | RedDot, PrismScope, SniperScope, Suppressor, Laser / MI_Skin_01–03 | FPS Multiplayer Template 6 |
| Autowracks | `SM_SportsCar`, `SM_Offroad_Body` (Karosserie ohne Räder) | UE-Fahrzeug-Template (`/Game/Vehicles`) |
| Platzhalter | Werkbank, Holzbarrikade, Stachelfalle, Rucksack, Kofferraum | Formen aus der Engine, es gibt keine passenden Assets |

Ebenfalls im Projekt, aber noch nicht zugewiesen: **FPS Weapon Pack Vol 2** (`/Game/FPSWeaponPackVol2`: KA5c, KA Val, SMG11, SMG90, Shot12, 1911). Diese Modelle zeigen entlang X, brauchen also Yaw 0 statt −90.

Was leer bleibt, wird weiter als Platzhalter-Form gezeigt. Die Hitboxen bleiben unsichtbar erhalten, damit Headshots weiter funktionieren. Hat ein Modell ein Physics Asset, fällt es beim Tod als Ragdoll um.

Die Einstellungen werden in `Config/DefaultGame.ini` gespeichert, die du committen kannst. Die Assets sind nur per Config verknüpft, deshalb kocht der Packer genau die Ordner, die dort unter `DirectoriesToAlwaysCook` stehen (Abschnitt `ProjectPackagingSettings`). **Wenn du Assets aus einem neuen Ordner zuweist, trag den Ordner dort ein**, sonst fehlen sie im gepackten Spiel. Nimm keine Ordner mit den Template-Blueprints auf (`/Game/FPS/Blueprints`, die Anim-Blueprints in `/Game/FPS/Animations/FPP`): Die lassen sich in UE 5.8 nicht mehr kompilieren und bringen das Packen zum Scheitern.

> ⚠️ **Lizenz:** Fab-/Marketplace-Assets dürfen im fertigen Spiel enthalten sein, aber **nicht roh in einem öffentlichen Repo** liegen. Deshalb steht `Content/` in `.gitignore`. Wenn du die Assets mitversionieren willst, stell das Repo auf **privat** und entferne die Zeile (große Dateien laufen dann über Git LFS).

## Code-Übersicht (`Source/DeadHour`)

| Datei | Inhalt |
|---|---|
| `DHGameMode` | 24h-Zyklus, Phasen, Respawn, Spawn-Schutz, Kill-Feed |
| `DHCharacter` | FPS-Controller, Gunplay, Slide, Looten, Bauen, Tod mit Rucksack-Drop |
| `DHTypes` | Waffen-Tabelle (Schaden, RPM, Rückstoß, Spread …), Anbauteile (`GMods`, `ApplyMods`), Items, Bauteile |
| `DHSurvivalComponent` | Gesundheit, Hunger, Durst, Ausdauer, Blutung, Infektion |
| `DHInventoryComponent` | Inventar mit Stapeln |
| `DHLootContainer` | Kisten, Container, Kofferräume, Medizin- und Militärkisten mit Loot-Tabellen |
| `DHBuildable` | Barrikaden mit HP, Stachelfallen |
| `DHZombie` | Shambler / Runner / Brute, Steering-KI ohne Navmesh, zerstört Barrikaden |
| `DHHordeDirector` | Umherstreifende Zombies am Tag, die Mitternachtshorde, Lärm-System (Schüsse locken an) |
| `DHCityGenerator` | Prozedurale Stadt aus instanzierten Meshes |
| `DHEnvironment` | Sonne und Mond, Himmel, Nebel (bei der Horde rot) |
| `DHHUD` | Canvas-HUD, Touch-Buttons und das Waffen-Editor-Panel |
| `DHWorkbench` | Werkbank (Platzhalter-Tisch oder eigenes Modell) |
| `DHAssetSettings` | Projekteinstellung „Dead Hour Assets“ für eigene Modelle, Animationen und Sounds |
| `DHFPAnimInstance` | Anim-Instanz der First-Person-Arme: mischt Idle, Laufen, Sprint, ADS, Schuss, Nachladen und Ziehen ohne Anim-Blueprint |
| `DHPlayerController` | Eingaben, Haupt- und Pausemenü, Host / Join, Test-Befehle (`DHBench`, `DHTest`) |
| `DHMenu` | Slate-Menüs (Haupt, Pause, Einstellungen, Beitreten) und gespeicherte Spieler-Einstellungen |

Die Waffenwerte änderst du in `Source/DeadHour/Private/DHTypes.cpp` (`GWeapons`).

## Nächste Schritte
- Third-Person-Animationen mit Waffe für die anderen Spieler
- Blut-Effekte und Trefferreaktionen bei Zombies
- Betretbare Gebäude (Modular-Kit), Fahrzeuge, Crafting
- Dedizierter Server und Matchmaking (EOS)
