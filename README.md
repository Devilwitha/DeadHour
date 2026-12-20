# DEAD HOUR

**Tagsüber looten und PvP, abends Verteidigung bauen, um Mitternacht kommt die Horde.**

Ein Unreal Engine 5 Survival-Shooter in C++:
- **Gunplay wie CoD**: schnelles ADS, Hipfire-Bloom, Rückstoß mit teilweiser Erholung, Sprint-Out-Delay, Slide, Hitmarker (weiß / gelb = Kopf / rot = Kill), Schadenszahlen, Headshot-Multiplikator, kurze Time-to-Kill.
- **Zielen über Kimme und Korn**: First-Person-Arme mit Animationen für Sprint, Schuss, Nachladen und Ziehen. Aus der Hüfte liegt die Waffe waagerecht rechts unten wie in den meisten Shootern. Beim ADS liegt die Visierlinie der Waffe (oder der Optik) genau auf der Bildmitte. Red Dot und Prism zeigen ihren Leuchtpunkt, das Sniper-Scope ein Zielfernrohr mit Atem anhalten. Dazu Mündungsfeuer, Hülsenauswurf mit Klirren, Einschläge mit Einschusslöchern, Blutspritzer an Wänden und Blutlachen unter den Toten.
- **Menüs**: Ladebildschirm mit Tipps, während die Stadt entsteht. Hauptmenü mit Musik (Weiterspielen, Solo / Neues Spiel, Schwierigkeit, Hosten, Beitreten, Einstellungen, Statistik) und Pausemenü. In den Einstellungen findest du Steuerung, Ton (Lautstärke und Musik), Grafik (Qualitätsstufe, 3D-Auflösung, Sichtweite, Schatten, Effekte, Bildrate) und die HUD-Größe.
- **Android**: Touch-Steuerung wie in Handy-Shootern. Links ein Lauf-Stick, rechts wischst du zum Umsehen. Dazu kommen Feuer-Cluster, Item-Leiste, Auto-Sprint und Zielhilfe.
- **Survival wie DayZ**: Hunger, Durst, Ausdauer, Blutung, Infektion, Inventar, durchsuchbare Container. Beim Tod lässt du alles in einem Rucksack fallen.
- **Jedes Gebäude ist begehbar**: Hochhäuser, Krankenhaus, Polizeiwache, Supermarkt, Waffenladen, Lagerhallen, Baracken und Schuppen sind aus den Bauteilen des Survival Game Kit V2 zusammengesetzt, mit Türen, Fenstern, Zimmern, Möbeln und einem Treppenhaus bis aufs Dach.
- **Inventar, Karte und Minimap**: Ein Inventar-Bildschirm zum Ausrüsten, Benutzen und Ablegen, eine Stadtkarte mit Vierteln, Händlern und Abwurf und eine Minimap oben rechts, die sich mit dir dreht und Zombies in der Nähe zeigt.
- **Horden wie in Days Gone**: Hunderte Freaker strömen aus 1 bis 3 Richtungen durch die Straßen. Sie reißen deine Barrikaden ein. Jede Nacht wird die Horde größer und zäher, neue Zombie-Arten kommen dazu. Jede dritte Nacht kommt ein Boss, abwechselnd der Behemoth und die Matriarchin. Manche Nächte bringen ein Event wie Blutmond, Nebel, Schwarm oder Giftnacht.
- **Ein Lauf, der zählt**: Geld und XP für jeden Kill, Level-ups mit Perks, drei tägliche Aufträge, ein Händler, Waffen-Upgrades bis Mk IV, Granaten, Claymores, Geschütztürme, explosive Fässer und ein täglicher Versorgungsabwurf. Im Solo-Spiel ist der Tod endgültig, dein bester Lauf wird gespeichert. Über die Statistik schaltest du sechs weitere Startausrüstungen frei.

> Alles (Stadt, Licht, Waffen, Zombies, HUD) wird **im Code generiert**. Das Projekt braucht keine einzige `.uasset`-Datei und läuft auf der leeren Engine-Map. Das macht das Repo klein. Echte Modelle, Animationen und Sounds kannst du später einsetzen.

## Spielablauf (24h-Zyklus)

| Uhrzeit | Phase | Was passiert | Echtzeit (Standard) |
|---|---|---|---|
| 06:00–18:00 | **DAY** | Stadt plündern, PvP, Händler besuchen, Zombies streifen in kleinen Gruppen umher. Gegen Mittag landet ein Versorgungsabwurf | 12 min (Start um 09:00, also 9 min) |
| 18:00–24:00 | **DUSK** | Barrikaden, Metallwände, Stachelfallen und Sandsäcke bauen, Claymores und Geschütztürme aufstellen. Das Banner nennt die neuen Zombie-Arten, das Nacht-Event, falls eins kommt, und aus welchen Richtungen die Horde kommt | 4 min |
| 00:00–05:00 | **HORDE** | Die Horde greift an. Wer alle tötet, beendet die Nacht sofort | 5 min |
| 05:00–06:00 | **DAWN** | Übrige Zombies verbrennen in der Sonne. Jeder Überlebende bekommt $100 + $75 und 40 XP pro Nacht. Um 06:00 werden alle Container neu befüllt, die Fässer stehen wieder und es gibt neue Aufträge | 1 min |

**Hordenrichtung:** Bei Einbruch der Dämmerung steht fest, von welchen Seiten die Horde in die Stadt kommt (eine, ab Nacht 2 zwei, ab Nacht 4 drei, gleichmäßig verteilt). Das Dämmerungs-Banner nennt sie, oben steht bis Mitternacht z. B. *HORDE from S + NW + E in 3:20*. Auf der Karte blinkt an jeder Stelle ein roter Pfeil mit Ring und *HORDE*, der zur Stadtmitte zeigt, auf der Minimap ein kleiner roter Pfeil am Rand, der auf dich zeigt. Die Pfeile bleiben bis zum Morgen. Norden ist wie auf der Karte oben. Um Mitternacht ruft die Horde: Aus jeder ihrer Richtungen hörst du nacheinander zwei tiefe Schreie und zwei Knurrer, etwa 26 m entfernt (näher, wenn sie direkt bei dir hereinkommt). Bei schrägen Richtungen kommt die Horde in den Eckblöcken herein, sonst am Stadtrand.

**Nachtbericht:** Zwei Sekunden nach Sonnenaufgang erscheint unter dem Banner für 9 Sekunden eine Reihe Kacheln. Sie zeigen, was du seit Beginn der Horde geschafft hast: Kills, Kopfschüsse (mit Quote), besiegte Bosse (nur wenn einer dabei war), erlittenen Schaden, verdientes Geld (mit Belohnung und Räum-Bonus) und Punkte. Sind es mehr Kills als in jeder Nacht davor (ab 10), steht *NEW BEST* über den Kills. Den Bericht bekommt nur, wer die Sonne lebend sieht.

Mit **N** (Gamepad: View halten) meldest du dich bereit. Sind alle Spieler bereit, springt die Uhr zur nächsten Phase (Tag → Abend → Horde). Tagsüber und nachts dauert eine Spielstunde eine Minute, ein ganzer Zyklus 22 Minuten. Die Zeiten stellst du in `Config/DefaultGame.ini` unter `[/Script/DeadHour.DHGameMode]` ein.

**Spielstand:** Ein Solo-Lauf wird alle 30 Sekunden gespeichert, außerdem bei Sonnenaufgang, beim Wechsel ins Hauptmenü, beim Beenden und wenn das Spiel in den Hintergrund geht (Android beendet Apps im Hintergrund ohne Vorwarnung). Während der Horde wird nicht gespeichert. Um Mitternacht entsteht ein Checkpoint kurz vor der Horde, ein fortgesetzter Lauf kämpft die Nacht also von vorn. Gespeichert werden Stadt (Seed), Uhrzeit, Tag, Wetter, Nacht-Event, Richtungen der Horde, Versorgungsabwurf, geplünderte Container, deine Basis mit Lebenspunkten, Munition, Treibstoff, Beeten, Truhen, Bett und Werkbänken, dazu Position, Waffen mit Aufsätzen, Magazine, Inventar, Werte, Geld, XP, Perks und Aufträge. Im Hauptmenü setzt *Weiterspielen* den Lauf fort (darunter stehen Tag, Uhrzeit und Geld). *Neues Spiel* fragt einmal nach, bevor der alte Lauf überschrieben wird.

**Schwierigkeit:** Im Hauptmenü wählst du sie mit einem Tipp auf *Schwierigkeit* (sie gilt für ein neues Spiel und für einen Server, den du hostest). Ein gespeicherter Lauf behält seine eigene, sie steht im Hauptmenü hinter dem Spielstand und auf dem Endbildschirm.

| Stufe | Zombies (Tag und Horde) | Leben der Zombies | Ihr Schaden | Hunger und Durst | Punkte |
|---|---|---|---|---|---|
| Leicht | 70 % | 75 % | 60 % | 70 % | x0,5 |
| Normal | 100 % | 100 % | 100 % | 100 % | x1 |
| Schwer | 130 % | 120 % | 135 % | 120 % | x1,5 |
| Albtraum | 160 % | 145 % | 175 % | 140 % | x2 |

Test-Läufe spielen auf Normal, `-DHDiff=0` bis `3` wählt eine Stufe.

**Tageslauf:** *Tageslauf* im Hauptmenü (neben *Beenden*) startet die Stadt des Tages: jeder spielt an einem Tag dieselbe Stadt mit demselben Startpunkt und denselben ersten Würfen, immer auf Normal und mit der Startausrüstung *Überlebender*. Gibt es einen gespeicherten Lauf, fragt der erste Tipp *SICHER?*, denn der Tageslauf ersetzt ihn. Er wird gespeichert wie jeder Lauf (im Hauptmenü steht dann *Tageslauf 12.12.* vor dem Spielstand) und zählt auch für den Rekord. Daneben merkt sich das Spiel den besten Tageslauf des Tages: Er steht im Hauptmenü hinter dem Rekord (*Heute: Nacht 4*), der Endbildschirm meldet *BESTER TAGESLAUF AM 12.12.* oder nennt den bisher besten, und *TAGESLAUF NOCHMAL* startet die Stadt des Tages neu. Das Pausemenü zeigt *Tageslauf vom 12.12.*, in *Letzte Läufe* steht *Tageslauf* statt der Ausrüstung. Ein am nächsten Tag fortgesetzter Lauf zählt für seinen eigenen Tag. In Tests wählt `-DHDaily=20261212` einen Tag.

**Tod:** Im Solo-Spiel ist der Lauf vorbei und der Spielstand wird gelöscht. Der Bildschirm zeigt Nacht, Kills, Headshots, Boss-Kills, Level und Punkte, ein neuer Rekord wird gespeichert und im Hauptmenü angezeigt. *Nochmal spielen* startet sofort eine neue Stadt (mit mehr als einer freigeschalteten Startausrüstung erst nach deren Wahl). Im Multiplayer spawnst du neu und lässt deinen Rucksack fallen.

**Todesursache:** Der Endbildschirm nennt oben in Rot, woran du gestorben bist, und der Feed meldet es allen (*X was killed by a Brute*, *X bled out*). Zählt der letzte Treffer der letzten 4 Sekunden, heißt es *Getoetet von: BRUTE* (jeder Infizierte mit seinem Namen, die Säure eines Spitters zählt als Spitter), *BANDIT*, *LOOTER*, *STAG* oder der Name des Spielers, außerdem *Von einer Explosion zerfetzt*, *Von der eigenen Explosion erwischt* oder *Verbrannt* (Molotow-Feuer). Ist der letzte Treffer älter, war es das, was dich langsam umgebracht hat: *Verblutet*, *Verdurstet*, *Verhungert* oder *An der Infektion gestorben*, in dieser Reihenfolge geprüft.

**Hunger und Durst:** Fällt Essen oder Wasser unter 20, meldet der Feed *You are getting hungry* bzw. *thirsty*, und der Balken bekommt einen rot pulsierenden Rahmen. Ist er leer, kostet er Leben: der Rahmen pulsiert schneller, der Feed meldet *You are starving* bzw. *dehydrated*, und neben *BLEEDING* und *INFECTED* steht *STARVING* bzw. *DEHYDRATED* mit der Taste (am Handy in der Statuszeile unter den Balken). Jede Meldung kommt einmal je Absinken, wieder möglich ab 30.

## Letzte Stellung (Wellen-Modus)

*WELLEN SOLO* im Hauptmenü startet einen eigenen Modus, die Letzte Stellung: Statt des Tageszyklus kommen die Infizierten in Wellen, und du verteidigst einen ummauerten Bereich. Ein gespeicherter Lauf bleibt dabei unberührt. In Tests startet `-DHWaves` den Modus, die Karten-URL dazu ist `/Engine/Maps/Entry?nomenu?waves`.

**Karten:** *WELLEN SOLO* und *WELLEN HOSTEN* öffnen zuerst die Seite *KARTE WAEHLEN*. Die zuletzt gespielte Karte ist hervorgehoben (gespeichert als `LastArena`). Jede Karte wird im mittleren Block der Stadt gebaut, die Stadt dahinter bleibt als Kulisse. Die Fläche ist ein Raster aus 16 × 16 Feldern zu 3,5 m (56 m im Quadrat). Mauern, zwei Stockwerke hoch, entstehen überall dort, wo zwei Bereiche oder ein Bereich und draußen aneinanderstoßen. Über Breschen und Toren bleibt oben ein Sturz stehen.

| Karte | Aufbau | Start |
|---|---|---|
| *DER HOF* | Steinmauern um vier gleich große Höfe, je zwei Breschen in der Außenmauer. Tore 750 und 1000 | Südwest-Hof |
| *DIE FABRIK* | Laderampe, Lager, eine lange Maschinenhalle mit Maschinen und Dachträgern, Büros und Kesselhaus. Außen Stein, innen Blech. 10 Breschen, Tore 750 bis 1250. Büros und Kesselhaus verbindet ein offener Durchgang. Schmiede im Kesselhaus | Laderampe |
| *DIE ALTSTADT* | Gassen um einen großen Marktplatz mit Brunnen, Sonnenschirmen und Bäumen, im Norden ein Kirchhof mit Grabsteinen. Außen Stein, innen Holz. 12 Breschen, Tore 750 bis 1250. *Sprinter* steht frei am Brunnen | Südgasse |
| *DER BUNKER* | Ein Ring aus vier Gräben um einen Innenhof mit Kommandoposten, Sandsäcken und Suchscheinwerfer. Außen Stein, innen Blech. 8 Breschen, nur die Gräben haben welche. Tore 750 bis 2000, in den Innenhof kommst du nur durch Tore. Dort hängt das M249 LMG (3000) | Südgraben |

In Tests wählt `-DHArena=N` die Karte, die URL-Option dazu ist `?arena=N` (0 Hof, 1 Fabrik, 2 Altstadt, 3 Bunker). Beim Hosten spielen alle auf der Karte des Hosts, und *Nochmal* bleibt auf derselben Karte.

**Breschen:** Fünf Bretter sperren jede Bresche. Die Infizierten reißen sie ab (zwei Schläge eines Shamblers je Brett) und kommen dann durch. Vor einer Bresche nagelst du mit *[F]* (am Handy USE) ein Brett wieder an, für 10 Punkte je Brett. Durch die Lücke kommst nur du nicht hinaus, Schüsse gehen durch die Bretter.

**Punkte:** Du startest mit 500. Ein Treffer, der nicht tötet, bringt 10 (die Schrote eines Schusses zählen einmal). Ein Kill bringt 60, ein Kopfschuss 100, ein Messer-Kill 130. Zähe Infizierte geben mehr. Jede überstandene Welle bringt 25 × Welle.

**Kaufen mit *[F]*:**
| Station | Preis | Was sie tut |
|---|---|---|
| Waffe an der Wand | 500 bis 3000 | Pistolen im Start-Bereich, stärkere Waffen weiter hinten. Gekauft kommt sie in einen freien Platz, sonst ersetzt sie die Waffe in der Hand. Hast du sie schon, gibt es für den halben Preis Munition (sechs Magazine) |
| Tor | 750 bis 2000 | Öffnet den nächsten Bereich. Damit kommen auch dessen Breschen ins Spiel |
| Glückskiste | 950 | Würfelt 3 Sekunden lang eine zufällige Waffe, die du nicht hast. Danach liegt sie 9 Sekunden zum Nehmen bereit |
| Stärkung | 1500 bis 3000 | *Tough* (60 % Schaden), *Quick Hands* (halb so lange nachladen), *Sprinter* (15 % schneller), *Second Chance* (ein tödlicher Treffer lässt dich einmal mit voller Gesundheit stehen) |
| Schmiede | 5000 | Rüstet die Waffe in der Hand auf Stufe 3 auf: mehr Schaden, größeres Magazin, schneller |

**Wellen:** Nach 15 Sekunden kommt Welle 1, zwischen den Wellen sind 20 Sekunden Pause. Eine Welle hat 5 + 2,5 × W + 0,15 × W² Infizierte, mit mehr Spielern mehr, je nach Schwierigkeit. Sie kommen einzeln: in Welle 1 alle 2 Sekunden einer, jede Welle 5 % schneller (höchstens alle 0,35 s, mit jedem Spieler mehr ein Viertel schneller). Gleichzeitig unterwegs sind höchstens 24 (am Handy 20). Das Tempo steigt langsam: In Welle 1 und 2 gehen alle (1,05 bis 1,45 m/s). Ab Welle 3 trabt ein wachsender Teil (2 bis 2,5 m/s), ab Welle 6 rennen die ersten (3,5 bis 4,1 m/s). Ab Welle 15 rennen vier von fünf. Auch die Schnellsten sind langsamer als ein Überlebender im Gehen (4,3 m/s). Die Spezial-Infizierten kommen später als nachts dazu: Bloater ab Welle 5, Armored ab 7, Spitter ab 8, Screamer ab 9, Leaper ab 10, Brutes ab 12 (Leaper und Screamer sind hier ein Fünftel langsamer). Jede fünfte Welle bringt nur die Schnellen: In Welle 5 rennt die Hälfte, der Rest trabt, ab Welle 15 rennen alle, ab Welle 10 sind Leaper dabei. Jede zehnte bringt zusätzlich ein Rudel Brutes. Die Bosse passen nicht durch die Breschen. Die Infizierten werden jede Welle zäher, so wie sonst jede Nacht. Sie spawnen vor den Breschen offener Bereiche, je näher an dir, desto öfter. Dann laufen sie durch die Bresche und über offene Tore zu dir. Wer 20 Sekunden festhängt oder am Ende einer Welle trödelt, klettert anderswo neu herein.

**Power-ups:** Infizierte lassen keine Beute fallen. Stattdessen hinterlässt ein Infizierter, den ein Überlebender innerhalb der Mauern erledigt, mit 3 % Chance ein Power-up, spätestens nach 30 Kills ohne eins. Es gibt höchstens vier pro Welle und nie zweimal hintereinander dasselbe. Das Power-up schwebt leuchtend über dem Boden, sein Name steht darüber. Wer hineinläuft, nimmt es für alle. Nach 26 Sekunden ist es weg, in den letzten sechs blinkt es.
| Power-up | Wirkung |
|---|---|
| *AMMO CACHE* (grün) | Ersatzmunition beider Waffen voll und vier Granaten, für alle |
| *KILLSHOT* (rot) | 30 Sekunden lang tötet jeder Treffer |
| *DOUBLE SCORE* (gold) | 30 Sekunden lang zählen alle Punkte doppelt |
| *SHOCKWAVE* (blau) | Alle Infizierten fallen sofort um, jeder Spieler bekommt 400 Punkte (diese Kills bringen sonst nichts) |
| *BOARD UP* (holzfarben) | Alle Breschen sind wieder ganz zugenagelt, jeder Spieler bekommt 200 Punkte. Kommt nur, wenn irgendwo Bretter fehlen |

Laufende Power-ups stehen mit ihren Sekunden unter der Wellen-Anzeige.

**Überleben:** Hunger, Durst, Blutung und Infektion gibt es hier nicht. Die Gesundheit füllt sich 4 Sekunden nach dem letzten Treffer wieder auf. Es bleibt später Nachmittag unter dem roten Himmel der Horde, und mit jeder Welle wird es etwas später. Bauen, Versorgungsabwürfe, Aufträge und Speichern sind aus. Du startest mit Pistole, 40 Schuss, Messer und zwei Granaten. Zu Beginn jeder Welle bekommt jeder zwei Granaten dazu, bis höchstens vier. Level und Perks gibt es wie sonst.

**Ende:** Fallen alle, ist die Stellung überrannt (*OVERRUN*). Der Endbildschirm zeigt die erreichte Welle, die überstandenen Wellen, Kills und Level. Der Rekord heißt *BestWave* und steht im Hauptmenü hinter dem Nacht-Rekord (*Welle 8*). *Nochmal spielen* startet wieder bei Welle 1.

**Zusammen spielen (LAN):** *WELLEN HOSTEN* neben *WELLEN SOLO* startet den Modus als Host (Karten-URL `/Engine/Maps/Entry?listen?nomenu?waves`). Unter der Wellen-Anzeige steht die Adresse des Hosts im Heimnetz (*Hosting on 192.168.x.x*), solange noch niemand da ist und in jeder Pause. Die anderen tippen im Hauptmenü auf *BEITRETEN* und geben diese Adresse ein, Port 7777. Welle 1 kommt beim Hosten erst nach 30 Sekunden. Wer später kommt, steigt mit Pistole und 500 Punkten ein. Jeder hat seine eigenen Punkte, eine Zeile unter der Wellen-Anzeige zeigt die aller Spieler (*DOWN* für Gefallene). Mit jedem Spieler mehr kommen 60 % mehr Infizierte. Wer fällt, kommt am Ende der Welle mit einer Pistole zurück, wenn noch jemand steht. Nach *OVERRUN* startet der Host mit *NOCHMAL MIT ALLEN* eine neue Stellung, und die anderen werden automatisch mitgenommen (bei ihnen steht *WARTE AUF DEN HOST*). Ein Windows-PC als Host muss das Spiel in der Windows-Firewall freigeben (die Abfrage beim ersten Hosten mit *Zulassen* beantworten).

## Kampagne (Koop von Schutzraum zu Schutzraum)

*KAMPAGNE* im Hauptmenü öffnet die Kampagnen-Seite. Eine Kampagne erzählt eine Geschichte in vier Kapiteln. Jedes Kapitel ist ein fester Weg durch eine eigene Stadt (jedes Kapitel hat seinen eigenen Seed): Du startest in einem Schutzraum und musst den nächsten erreichen. Die Seitenstraßen sind mit Blechwänden, Betonsperren und Reifen verbarrikadiert. Gespielt wird allein oder als Host im Heimnetz mit bis zu vier Spielern (*SPIELART: SOLO* / *SPIELART: HOSTEN* oben auf der Seite). Mitspieler kommen wie sonst über *BEITRETEN* dazu. Den Kampagnen-Namen tippen startet Kapitel 1, die Kapitel-Knöpfe starten direkt ein späteres Kapitel. Eine geschaffte Kampagne steht mit *(GESCHAFFT)* auf der Seite (gespeichert als `CampaignDone`).

| Kampagne | Kapitel | Rettung |
|---|---|---|
| *LETZTER FLUG* | 1 Die Vorstadt (bewölkter Nachmittag), 2 Die Einkaufsstraße (Regen am Abend), 3 Die Baustelle (Nebel am Morgen), 4 Der Stützpunkt (Gewitter) | Hubschrauber |
| *FUNKSTILLE* | 1 Die Tankstelle (Morgennebel), 2 Die Polizeiwache (Gewitter), 3 Der Park (klarer Abend), 4 Das Krankenhaus (Regen) | Panzerwagen |

**Ablauf eines Kapitels:** Du startest mit Pistole (60 Schuss) und Messer. Im Start-Schutzraum stehen zwei Waffentische (die M870 und je nach Kapitel eine SMG oder ein Gewehr), ein Munitionsstapel und eine Kiste mit vier Medikits. Unterwegs stehen am Straßenrand weitere Stationen: auf halbem Weg eine stärkere Waffe, Munition, Medikits und Wurfwaffen, an anderen Stellen Munition, Verbände und einzelne Gegenstände. Im End-Schutzraum warten Munition und Medikits. Alles ist kostenlos, ein Waffentisch füllt die Munition auf, wenn du die Waffe schon hast. Von jedem Gegenstand trägst du höchstens: 1 Medikit, 2 Verbände, je 2 Wurfwaffen. Solange die Tür zu ist, kommt nichts. Wer den Schutzraum verlässt, startet den Director. Auf halbem Weg versperrt in Kapitel 1 bis 3 ein Rolltor (*ALARMGESICHERT*) die Straße. Öffnest du es mit *[F]*, geht der Alarm los: Das Tor fährt 40 Sekunden lang hoch, und solange strömen die Infizierten von vorn und hinten heran. Im End-Schutzraum schließt du die Tür hinter dir (*[F]*). Sind alle, die noch stehen, drin und ist die Tür zu, ist das Kapitel geschafft (*KAPITEL GESCHAFFT*). Nach 7 Sekunden geht es mit dem nächsten Kapitel weiter. Wer im End-Schutzraum war, nimmt Waffen, Munition, Medikits, Verbände, Wurfwaffen und mindestens 40 Gesundheit mit. Wer draußen geblieben ist, startet neu mit der Pistole.

**Finale (Kapitel 4):** Am Ende des Wegs steht auf einer Kreuzung ein Funkgerät, daneben Munition, zwei Waffen (eine davon ein Scharfschützengewehr), Molotows und Medikits. Rufst du damit die Rettung (*[F]*), kommen 150 Sekunden lang Infizierte aus allen Straßen außer der, aus der ihr gekommen seid, nach 30 % und 70 % der Zeit dazu je ein Tank. Danach landet der Hubschrauber oder hält der Panzerwagen. Ein Kreis aus grünen Lichtern zeigt, wo alle hinmüssen. Steht jeder, der noch steht, im Kreis, seid ihr entkommen. Der Bildschirm *ENTKOMMEN* zeigt die Kills aller, nach 14 Sekunden geht es zurück ins Hauptmenü.

**Der Director:** Vor euch auf dem Weg streifen Infizierte umher (etwa 40 % der Höchstzahl), sie kommen auf euch zu, wenn sie euch bemerken. Die erste Horde kommt nach 70 bis 100 Sekunden, danach alle 90 bis 150 Sekunden eine mit 10 bis 16 Infizierten, meist von hinten. Alle 20 bis 38 Sekunden kommt ein Spezial-Infizierter, im Alarm und im Finale öfter. Welche es gibt, legt das Kapitel fest (in Kapitel 1 Leaper und Bloater, später auch Spitter, Screamer und Armored). Einmal pro Kapitel kommt ein Tank: in den ersten Kapiteln ein Brute, später der Behemoth, im Krankenhaus die Matriarchin. Gespawnt wird nie näher als 18 m an einem Überlebenden und nie dort, wo ihn jemand aus 35 m sehen kann. Gleichzeitig unterwegs sind höchstens 40 Infizierte (am Handy 26). Die Infizierten folgen dem Weg (`CampaignWaypoint`) und laufen nicht durch die Barrikaden.

**Am Boden und aufhelfen:** Fällt deine Gesundheit auf 0, gehst du zu Boden (*AM BODEN*), kannst dich nicht mehr bewegen und hast die Pistole in der Hand. Du verlierst 3 Punkte pro Sekunde von 300, Treffer ziehen mehr ab. Ein Mitspieler hilft dir in 4 Sekunden auf (*[F]* in höchstens 2 m, er muss in der Nähe bleiben). Danach stehst du mit 30 Gesundheit. Mit einem Medikit stehst du allein in 6 Sekunden auf, mit 40 Gesundheit. Wer zweimal am Boden war, stirbt beim dritten Mal (ein Medikit setzt das zurück). Die Mitspieler sehen über dir *HILFE*. Gefallene kommen nach 45 Sekunden neben den anderen zurück, nach dem Funkspruch im Finale nicht mehr. Liegen alle am Boden und hat keiner ein Medikit, beginnt das Kapitel nach 8 Sekunden von vorn (*ALLE GEFALLEN*). Eigenbeschuss gibt es in der Kampagne nicht.

**Überleben:** Hunger, Durst, Blutung und Infektion gibt es nicht, die Gesundheit füllt sich nicht von selbst auf. Ein Medikit heilt mindestens 60, sonst 80 % des Fehlenden. Die Uhr steht still, Bauen, Aufträge und Speichern sind aus. Level, XP und Perks gibt es wie sonst. Oben zeigt das HUD Kampagne, Kapitel, das Ziel, wie weit es noch ist, und die Gesundheit der Mitspieler. Im Start-Schutzraum steht dort beim Hosten die Adresse.

In Tests starten `-DHCampaign=C -DHChapter=N` ein Kapitel (0 *LETZTER FLUG*, 1 *FUNKSTILLE*, Kapitel 0 bis 3), die URL dazu ist `/Engine/Maps/Entry?nomenu?campaign=C?chapter=N` (beim Hosten mit `?listen`). Die Kommandozeile gilt nur für die erste Karte.

## Fortschritt: Geld, Level, Perks, Händler

**Geld und XP** gibt es für jeden Kill (Headshots zahlen mehr), für Kill-Serien (DOUBLE KILL bis UNSTOPPABLE) und für jede überlebte Nacht. Etwa jeder fünfte Zombie lässt etwas fallen, meist Munition (ein Dreiviertel-Magazin für deine Waffe), sonst Geld, Medizin oder eine Granate. Brutes, Armored und Screamer lassen jedes zweite Mal etwas fallen, Spitter und Bloater jedes dritte. Kisten, Kofferräume, Militärkisten und der Versorgungsabwurf enthalten ebenfalls mehr Munition, der Abwurf vier Magazine für deine Waffe und eine zweite Munitionssorte. Gepanzerte Zombies verlieren oft eine Rüstungsplatte.

**Level-ups** bringen je einen Perk-Punkt. Mit **U** wählst du aus drei zufälligen Perks:

| Perk | Stufen | Wirkung pro Stufe |
|---|---|---|
| Juggernaut | 3 | +25 maximale Gesundheit |
| Quick Hands | 2 | 20 % schneller nachladen |
| Deadeye | 2 | +25 % Kopfschuss-Schaden |
| Hollow Points | 3 | +12 % Waffenschaden |
| Steady Aim | 2 | 20 % weniger Rückstoß und Streuung |
| Marathon | 2 | 12 % schneller sprinten, Ausdauer hält länger |
| Vampire | 2 | 4 HP pro Kill |
| Scavenger | 2 | Zombies lassen 50 % öfter etwas fallen |
| Bounty Hunter | 2 | +25 % Geld für Kills |
| Demolition | 2 | +1 Granate jeden Morgen, +30 % Explosionsschaden |
| Thick Skin | 3 | 10 % weniger Schaden |
| Second Wind | 1 | Einmal pro Nacht überlebst du einen tödlichen Treffer mit 40 HP |
| Iron Fist | 1 | Nahkampf macht 2,5-fachen Schaden, Nahkampf-Kills zahlen doppelt |
| Engineer | 1 | Barrikaden und Geschütztürme haben 60 % mehr Gesundheit, Geschütztürme fassen 50 % mehr Munition |

**Händler** stehen neben jeder Werkbank (auf der Karte als Marker zu sehen). Mit **F** öffnest du den Shop: Munition, Granaten, eine Schutzweste (100 Rüstung, schluckt bis zu 60 % jedes Treffers), Medizin, Essen, Holz, Schrott und Waffen. Bessere Waffen schaltet der Händler erst nach einigen Nächten frei:

| Ab Nacht | Waffen |
|---|---|
| 1 | SMG-11 ($450), MP7 ($650), M870 ($750), Coach Gun ($800) |
| 2 | M45A1 ($550), M1982 ($950), SMG-90 ($1000), M4 Carbine ($1100), HC-50 Magnum ($1100) |
| 3 | Shot-12 Slug ($1250), KA-5C ($1300), M4A4 ($1450), Shot-12 ($1400), BR-3 Burst ($1500), M249 LMG ($1800) |
| 4 | KA Val ($1500), R700 ($1600), Mk11 DMR ($1700), KA-5C GL ($2000) |

Ab Nacht 2 verkauft der Händler außerdem **Claymores** (2 Stück für $300) und **Geschütztürme** ($1200), siehe unten.

**M4A4 und M1982** (aus dem Survival Game Kit): Die M4A4 ist das genaueste 5,56-Gewehr (31 Schaden, 800 Schuss pro Minute, wenig Rückstoß) und kommt mit Red Dot. Die M1982 ist eine Pump-Schrotflinte mit Pistolengriff, 7 Patronen und engerer Streuung als die M870. Bei beiden bewegt sich beim Schuss der Verschluss bzw. der Vorderschaft. Die M4A4 liegt in Militärkisten, Waffenschränken und im Abwurf, die M1982 in Kofferräumen und Waffenschränken.

**M249 LMG:** Ein leichtes MG mit 100 Schuss im Gurt, 750 Schuss pro Minute und 5,56-Munition. Es feuert stark und streut aus der Hüfte, dafür lädt es langsam nach (4,4 s). Es passt kein Schalldämpfer darauf. Manchmal liegt eins in Militärkisten oder im Versorgungsabwurf.

**KA-5C GL:** Die KA-5C mit einem 40-mm-Granatwerfer unter dem Lauf. Mit der Granatentaste (**G**, Gamepad **LB**) feuerst du statt einer Handgranate eine 40-mm-Granate. Sie fliegt fast gerade, zündet beim Aufprall und reißt alles im Umkreis von gut 4 m mit. Unter 3 m ist sie noch nicht scharf und trifft nur als Blindgänger. 40-mm-Granaten kauft der Händler ab Nacht 3 (3 Stück für $300), sie liegen auch in Militärkisten. Unter den Lauf passt kein Laser mehr.

**Durchschuss:** Mk11 DMR (halbautomatisch, mit Prism-Visier ab Werk), R700 und Shot-12 Slug schießen durch Körper. Die Kugel geht durch einen Zombie (beim Slug durch bis zu drei) und trifft den nächsten dahinter, mit 70 % Schaden je Körper. Wände, Autos und Barrikaden halten sie auf. Die **M45A1** ist eine schwere .45-Pistole mit 7 Schuss, die schon in Kisten und Kofferräumen liegen kann.

**Fünf weitere Waffen:** Sie nutzen die Modelle vorhandener Waffen, mit eigener Lackierung ab Werk (Gold, Rostrot oder Schwarz) und eigenem Verhalten.

| Waffe | Modell | Munition | Was sie besonders macht | Herkunft |
|---|---|---|---|---|
| Coach Gun (rostrot) | M870 | Schrot | Doppelflinte, 2 Schuss, 10 Schrote zu je 19 Schaden, sehr breite Streuung, harter Rückstoß. Kein Schalldämpfer, kein Prism, kein großes Magazin | Händler ab Nacht 1, Waffenständer, selten in Verstecken, Wand der Letzten Stellung (1000) |
| HC-50 Magnum (gold) | M45A1 | Pistole | 120 Schaden, 6 Schuss, geht durch bis zu zwei Körper | Händler ab Nacht 2, Waffenständer, Wand (1250) |
| BR-3 Burst (schwarz) | M4 Carbine | 5,56 | Jeder Abzug feuert einen Feuerstoß aus drei Schuss (38 Schaden, durch einen Körper) | Händler ab Nacht 3, Waffenständer, Abwurf, Wand (1600) |
| Shredder (rostrot) | M249 LMG | 5,56 | 150 Schuss im Gurt, 1400 Schuss pro Minute, streut stark, lädt 5,5 s nach. Kein Schalldämpfer | Versorgungsabwurf, Glückskiste |
| Arc Caster (gold, Red Dot) | SMG-90 | Arc Cells | Ein Blitz mit 600 Schaden springt vom Getroffenen auf bis zu sechs weitere Infizierte im Umkreis von 7 m, die er sehen kann, mit 70 % Schaden je Sprung. 8 Schuss, Donnergeräusch. Kein Schalldämpfer, kein großes Magazin | Versorgungsabwurf, Glückskiste |

**Granaten und Wurfwaffen:** **G** wirft, was gerade gewählt ist, **H** wechselt zur nächsten Sorte, die du dabeihast (im Inventar geht es auch mit *SELECT*). Das HUD zeigt die Sorte und wie viele du noch hast.

| Wurfwaffe | Wirkung | Herkunft |
|---|---|---|
| Splittergranate | Prallt ab und explodiert nach kurzer Zeit (5 m Radius) | Start, Händler, Kisten, Zombies |
| Molotow | Zerplatzt beim Aufprall und setzt 9 s lang eine Fläche von gut 3 m in Brand. Zombies darin fangen Feuer (22 Schaden pro Sekunde, 4 s lang), Spieler nehmen 6 Schaden je halbe Sekunde | Crafting (Stoff + Benzin), Händler, Kisten, Abwurf |
| Blendgranate | Zündet nach 1,6 s mit grellem Blitz. Jeder Zombie bis 15 m, der den Blitz sieht, ist 2,5 bis 5,5 s blind: er taumelt umher, läuft langsam und greift nicht an. Wer selbst hinsieht, wird kurz weiß geblendet | Crafting an der Werkbank (2 Schrott + Elektronik), Händler, Militärkisten, Abwurf |
| Rauchgranate | Zündet nach 1,4 s und baut eine Wolke von fast 5 m Radius auf, die 20 s hält. Zombies sehen nicht durch sie hindurch (nur auf unter 2,5 m) und laufen suchend in den Rauch | Crafting an der Werkbank (2 Schrott + Stoff), Händler, Militärkisten, Abwurf |

**Nahkampfwaffen:** **V** schlägt zu. Ohne Nahkampfwaffe ist es ein Kolbenstoß, mit einer ausgerüsteten Nahkampfwaffe holst du sie heraus und schlägst damit zu, danach kommt die Schusswaffe zurück. Ausrüsten geht im Inventar mit *EQUIP*, die Waffe bleibt im Inventar. Scharfe Waffen trennen Gliedmaßen leichter ab, der Vorschlaghammer schleudert Zombies zurück.

| Waffe | Schaden | Kopf | Reichweite | Takt | Besonderheit | Herkunft |
|---|---|---|---|---|---|---|
| Kolben | 55 | ×2,0 | 1,7 m | 0,7 s | – | immer |
| Messer | 75 | ×2,2 | 1,65 m | 0,45 s | schnell | 2 Schrott, Händler $150 |
| Feueraxt | 135 | ×1,8 | 2,0 m | 0,85 s | trennt Gliedmaßen am leichtesten ab | 2 Holz + 3 Schrott, Händler $350 |
| Spitzhacke | 120 | ×2,4 | 1,95 m | 0,9 s | stärkster Kopftreffer | 2 Holz + 4 Schrott, Händler ab Nacht 2 $400 |
| Vorschlaghammer | 170 | ×1,6 | 2,05 m | 1,1 s | schleudert Zombies weg | 2 Holz + 5 Schrott, Händler ab Nacht 2 $500 |

**Versorgungsabwurf:** Jeden Tag zwischen 09:30 und 14:00 fällt eine Kiste mit blinkender Signalfackel in die Stadt. Ein Marker zeigt, wo sie liegt. Drin sind eine seltene Waffe mit drei Magazinen, 2 bis 3 Granaten, 1 bis 2 Claymores, ein Medkit, Schrott und Geld.

## Claymores, Geschütztürme und Fässer

Claymores und Geschütztürme kaufst du beim Händler. Aufgestellt werden sie wie Barrikaden im **Baumodus** (**B**, mit **E** zum Teil blättern, **Q** dreht), und zwar jederzeit. Das Teil zeigt in deine Blickrichtung. Statt Holz und Schrott kostet jedes Aufstellen ein Stück aus dem Inventar. Wie viele du noch hast, steht unten in der Inventarzeile.

- **Claymore:** Geht hoch, sobald ein Zombie vor ihr bis auf gut 3 m herankommt. Die Splitter fliegen nach vorne (5,4 m Radius, 260 Schaden, steigt mit jeder Nacht). Deine eigene Claymore trifft dich nur mit 10 % Schaden. Wird sie zerschossen, explodiert sie auch.
- **Geschützturm:** Ein MG auf einem Dreibein. Es dreht sich zum nächsten Zombie, den es sehen kann (bis 28 m), und feuert. Kopftreffer zählen doppelt, Kills gehen auf dein Konto. Im Gurt sind 300 Schuss. Ist er leer, stell dich davor und lade mit **F** nach: Eine 5,56-Patrone ergibt zwei Turmschüsse. Über dem Turm stehen Munition und Gesundheit. Steht er Zombies im Weg, reißen sie ihn ein wie eine Barrikade, und sein Lärm lockt weitere an.
- **Explosive Fässer:** Neben manchen Autowracks, an der Tankstelle und im Industriegebiet stehen rote Fässer. Ein Schuss reicht, nach einem kurzen Zischen explodieren sie (6 m Radius, 300 Schaden). Fässer, Claymores, Granaten und Bloater lösen sich gegenseitig aus, so entstehen Ketten. Am Morgen stehen alle Fässer wieder.

## Basis, Strom, Farm und Crafting

Gebaut wird jederzeit, nicht nur am Abend. Der Baumodus (**B**) hat fünf Kategorien: **Defense**, **Structure**, **Base**, **Power** und **Farm**. **X** (Gamepad: RB) wechselt die Kategorie, **E** oder das Mausrad blättert durch die Teile. Am Ende einer Kategorie geht es in der nächsten weiter. Die Leiste unten zeigt die Kategorien, das Teil und was es kostet (vorhanden / nötig). Wände, Türen, Fensterwände, Böden, Treppen und der Elektrozaun rasten im 175-cm-Raster ein (halbe Wandbreite) und drehen sich mit **Q** in 90°-Schritten. Alles andere rastet auf 25 cm und dreht sich in 45°-Schritten. Die Modelle stammen aus dem Survival Game Kit V2, dem Player Electricity System und dem Player Farming System.

**F** vor einem Teil benutzt es. Über dem Teil stehen, was **F** tut, sein Zustand (rot bei *NO POWER* oder *NEEDS WATER*) und seine Gesundheit.

**Unter Angriff:** Reißt die Horde nachts an einem Teil, das mehr als 12 m von dir entfernt ist, zeigt ein orange pulsierender Marker *UNDER ATTACK* mit Entfernung die Stelle (am Bildschirmrand, wenn sie hinter dir liegt). Es sind höchstens zwei Stellen, die zuletzt getroffenen zuerst, und der Marker bleibt 2,5 s nach dem letzten Treffer stehen. Dazu meldet das HUD höchstens alle 20 s *Your base is under attack!*. Claymores zählen nicht mit.

**Weg zur Basis:** In der Dämmerung und während der Horde zeigt ein hellblauer Marker *BASE* mit Entfernung, wo deine Basis liegt, sobald du mehr als 40 m entfernt bist (am Bildschirmrand, wenn sie hinter dir liegt). Als Basis gilt die Mitte der dichtesten Gruppe gebauter Teile (alles im Umkreis von 12 m um das Teil mit den meisten Nachbarn), ein Bett zieht sie zu sich. Drei Teile oder ein Bett reichen, Claymores zählen nicht.

| Kategorie | Teile |
|---|---|
| Defense | Stachelfalle, Sandsäcke, Claymore, Geschützturm, Flammenfalle, Elektrozaun |
| Structure | Holz-, Metall- und Steinwand, Tür, Fensterwand, Boden, Treppe (alle 350 × 280 cm wie die Stadtgebäude) |
| Base | Lagerfeuer, Truhe, Bett, Regentonne, Werkbank |
| Power | Generator, Solarzelle, Windrad, Batterie, Laterne |
| Farm | Kleines Beet, großes Beet (vier Pflanzen), Sprinkler |

**Basis:**
- **Tür:** **F** öffnet und schließt sie. Zu hält sie Spieler und Zombies auf, Zombies schlagen sie ein wie eine Barrikade.
- **Lagerfeuer:** Mit einem Holz anzünden, es brennt 4 Minuten, jedes weitere Holz verlängert. Brennt es, brät **F** bis zu fünf rohe Fleischstücke zu Essen.
- **Truhe:** **F** öffnet links deinen Rucksack und rechts die Truhe (24 Sorten). **A/D** wechselt die Seite, **F** verschiebt den ganzen Stapel. Gehst du weiter als 4,5 m weg, schließt sie sich.
- **Bett:** **F** macht es zu deinem Spawnpunkt. Im Multiplayer wachst du nach dem Tod dort auf.
- **Regentonne:** Füllt sich langsam von selbst (eine Flasche in 90 s), bei Regen viel schneller. Sie fasst 8 Flaschen.
- **Werkbank:** Wie die Werkbänke in der Stadt (Waffen-Editor). Außerdem schaltet sie die meisten Crafting-Rezepte frei.

**Strom:** Alle Strom-Teile, die höchstens 12 m auseinander stehen, bilden ein Netz. Jede Sekunde wird zusammengezählt, was die Erzeuger liefern und die Verbraucher brauchen. Überschuss lädt die Batterien (je 20 000 Ws), fehlt Strom, entladen sie sich. Sind sie leer, fallen alle Verbraucher des Netzes aus.
- **Generator:** 120 W. **F** füllt Benzin nach (ein Kanister reicht 2 Minuten, der Tank fasst zehn) und schaltet ihn ein oder aus. Er ist laut und lockt Zombies an.
- **Solarzelle:** bis 60 W, je nach Sonnenstand, bei Wolken und Regen weniger, nachts nichts.
- **Windrad:** 14–45 W, je nach Wind. Der Rotor dreht sich mit.
- **Verbraucher** (mit **F** ein- und ausschalten): Laterne 10 W (Licht im Umkreis von 17 m), Sprinkler 10 W, Elektrozaun 30 W, Flammenfalle 40 W.
- **Flammenfalle:** Spuckt Feuer auf Zombies bis 4,7 m vor ihr und setzt sie in Brand.
- **Elektrozaun:** Schockt Zombies, die ihn berühren. Unter Strom leuchten die Drähte blau.

**Farm:** **F** an einem leeren Beet pflanzt die Samen, von denen du am meisten hast. Ein Beet wächst nur, solange es gegossen ist: **F** mit einer Wasserflasche gießt es für 4 Minuten, ein eingeschalteter Sprinkler mit Strom gießt alle Beete im Umkreis von 5,6 m, und Regen gießt alles. Die Pflanze wächst in vier Stufen. Ist sie reif, erntet **F** Essen (Tomaten und Beeren geben auch Wasser) und zwei Samen.

| Pflanze | Wachstum | Ernte |
|---|---|---|
| Mais | 8 min | 3 Essen |
| Tomaten | 6 min | 2 Essen, 1 Wasser |
| Kartoffeln | 7 min | 3 Essen |
| Beeren | 4 min | 1 Essen, 1 Wasser |

Samen findest du in Kisten, Kofferräumen und Regalen. Der Händler verkauft sie auch, dazu Benzin, Elektronik und Stoff. Rohes Fleisch macht roh gegessen satt, kann aber infizieren (35 %). Am Lagerfeuer wird es zu sicherem Essen.

**Crafting** (**K**, oder der Reiter *CRAFT* im Inventar): Die Liste zeigt alle Rezepte und was dir dafür fehlt. **W/S** wählt, **F** stellt her. Die meisten Rezepte brauchen eine Werkbank in der Nähe.

| Rezept | Zutaten | Werkbank |
|---|---|---|
| 2 Verbände | 2 Stoff | nein |
| Medkit | 2 Stoff, 2 Verbände, 1 Schrott | ja |
| Munition (.45 ×24, 4.6 mm ×40, 12ga ×10, 5.56 ×40, .308 ×8) | Schrott | ja |
| Splittergranate | Schrott, Benzin | ja |
| Claymore | 3 Schrott, 1 Elektronik | ja |
| Geschützturm | 10 Schrott, 4 Elektronik | ja |
| 2 Schrott | 1 Elektronik | nein |

## Wetter

Alle paar Minuten würfelt der Server neues Wetter, und es zieht innerhalb etwa einer Minute auf: erst kommen die Wolken, dann der Regen.

| Wetter | Was passiert |
|---|---|
| **Klar** | Blauer Himmel mit einzelnen Wolken, wenig Wind |
| **Bewölkt** | Dichte Wolkendecke, die Sonne wird schwächer, Solarzellen liefern weniger |
| **Regen** | Grauer Tag, Regen mit Spritzern auf dem Boden. Regentonnen füllen sich schneller, Beete werden gegossen. Zombies, Banditen und Hirsche sehen dich 25 % später, Schüsse hört man weniger weit |
| **Sturm** | Starkregen, schräg im Wind, ziehende Nebelschwaden, Blitz und Donner (je näher der Einschlag, desto kürzer die Pause bis zum Knall). Windräder laufen auf Hochtouren |
| **Nebel** | Vor allem morgens. Dichte Luft, du siehst die Zombies erst spät, sie dich aber auch |

Unter Dächern regnet es nicht: Eine Tiefenaufnahme von oben zeigt den Regen-Materialien, wo etwas über den Tropfen ist. Auf dem Handy entfällt diese Aufnahme, dort hört der Regen unter einem Dach um dich herum auf. Drinnen klingen Regen und Wind gedämpft. Oben im HUD steht das aktuelle Wetter. Nach Sonnenuntergang hält sich das Licht bis 19:30 in einer Dämmerung, ab 04:30 kehrt es zurück. Nachts zeigt der Himmel Sterne und den Mond, der eine Stunde nach der Dämmerung aufgeht. Wolken verdecken beide. Ab 18:30 gehen die Straßenlaternen an, die noch funktionieren (etwa zwei von fünf, manche flackern). Sie werfen orange Lichtinseln, in denen du Zombies früher siehst. Echte Lichter bekommen nur die nächsten Laternen um dich herum, auf dem Handy 6, am PC 14. Regen, Wolken, Sternenhimmel, Donner, Wind und Regengeräusch stammen aus EasySky V2.

## Nacht-Events

Ab Nacht 2 bringt etwa jede zweite Nacht ein Event, die Giftnacht erst ab Nacht 3, die Belagerung ab Nacht 4. Zweimal hintereinander kommt nie dasselbe. Das Banner am Abend kündigt das Event an, oben im HUD steht sein Name, und der Himmel verändert sich schon in der Dämmerung.

| Event | Was passiert |
|---|---|
| **Blutmond** | Roter Mond und roter Nebel. Die Horde ist 50 % größer und 15 % schneller, jeder Horden-Kill zahlt doppelt |
| **Nebel** | Dichter Nebel, du siehst die Zombies erst spät. Hör auf ihr Knurren |
| **Schwarm** | Nur Runner und Leaper, dafür 80 % mehr. Kills zahlen 50 % mehr |
| **Giftnacht** | Grüner Nebel, viel mehr Spitter und Bloater. Bleib in Bewegung und raus aus der Säure |
| **Belagerung** | Staubiger, braun-oranger Dunst. Vor allem Brutes und Gepanzerte, dazu Bloater, die Mauern sprengen; die Horde ist 15 % kleiner, aber die Horde schlägt 50 % härter auf deine Bauteile ein. Kills zahlen 50 % mehr |

## Aufträge

Jeden Morgen bekommst du drei Aufträge, sie stehen links unter deinen Kills. Zum Beispiel: Infizierte töten, Kopfschuss-Kills, eine bestimmte Zombie-Art, Kills mit einer deiner Waffen, mit Explosionen oder im Nahkampf, oder Container durchsuchen. Ziele und Belohnungen wachsen mit jedem Tag. Ist ein Auftrag erfüllt, gibt es sofort Geld und XP. Was du bis zum nächsten Morgen nicht schaffst, verfällt.

## Tipps

Beim ersten Spielen erklären kurze Tipps das Wichtigste, jeder genau einmal und höchstens einer alle 25 Sekunden: Looten, Hunger und Durst, Bluten, Infektion, Bauen, Dämmerung und Horde, Händler, Perks, Munitionsmangel und die Taschenlampe in der Nacht. Auf dem Handy erklärt einer nach den ersten drei Kills, wie du beim Schießen zielst (FIRE halten und mit einem zweiten Finger zielen, oder Auto-Feuer). Sie erscheinen, wenn es passt (der Blutungs-Tipp beim ersten Bluten, der Infektions-Tipp bei der ersten Infektion, der Händler-Tipp in seiner Nähe), und nennen die Tasten des Geräts, mit dem du gerade spielst. Am PC stehen sie unter der Minimap, auf dem Handy links unter den Aufträgen. In den Einstellungen unter *Anzeige* schaltest du sie mit *Tipps anzeigen* ab. Schaltest du sie wieder ein, kommen alle noch einmal. Zum Testen machen die Specs `infected` (eine Infektion) und `killcount` (fünf Kills auf dem Zähler) die beiden Tipps fällig, dazu passt `-ini:GameUserSettings:[DeadHour.Settings]:TipsSeen=3071` bzw. `=2047` (alle anderen schon gesehen).

## Statistik und Erfolge

*Statistik* im Hauptmenü (und *Statistik & Erfolge* im Pausemenü) zählt über alle Spiele auf dem Gerät, solo und online: getötete Infizierte, Kopfschüsse (mit Quote), Kills im Nahkampf und mit Explosionen, besiegte Bosse, überlebte Nächte, den längsten Lauf, die meisten Kills in einer Nacht, den Rekord, Tode, durchsuchte Kisten, gebaute Teile, Hergestelltes und die Spielzeit (nur lebend und ohne offenes Menü). Unter *Letzte Läufe* stehen die letzten acht beendeten Solo-Läufe, der neueste oben: Nacht, Punkte, Kills, Startausrüstung, Schwierigkeit, Datum und rechts in Rot, woran er endete (*Brute*, *Verblutet*, *Eigene Explosion* ...). Darunter stehen 19 Erfolge mit Fortschritt, etwa *Erstes Blut* (erster Kill), *Kopfjäger* (250 Kopfschüsse), *Riesentöter* (ein Boss), *Eine Woche* (7 Nächte in einem Spiel), *Albtraum* (eine Nacht auf Albtraum), *Baumeister* (100 Teile), *Ausdauer* (5 Stunden) und *Massaker* (200 Kills in einer Nacht). Wird einer im Spiel geschafft, erscheint ein Banner mit Ton. Steht gerade ein anderes Banner (Nacht, Level, Boss), kommt nur die Meldung. Am Gamepad scrollt das Steuerkreuz die Liste.

Gezählt wird auf dem Gerät des Spielers. Der Server meldet Kills, Nächte, Tode, Plündern, Bauen und Craften per RPC. Die Zahlen stehen in `GameUserSettings.ini` unter `[DeadHour.Stats]`. Sie werden alle 30 Sekunden geschrieben, außerdem beim Game Over, beim Verlassen und wenn die App in den Hintergrund geht. Testläufe (`-DHTest`/`-DHSeq`) zählen nur mit `-DHStatsTest`. Der längste Lauf übernimmt beim ersten Start den alten Rekord.

## Startausrüstung

Jeder Lauf beginnt mit einer Startausrüstung. Am Anfang gibt es nur den *Überlebenden*, die anderen schaltet die Statistik frei. Sobald eine zweite frei ist, erscheint vor jedem neuen Lauf die Seite *Ausrüstung*: nach *Solo spielen* oder *Neues Spiel*, beim *Hosten* und nach *Nochmal spielen* auf dem Endbildschirm. Ein Tipp auf eine Karte startet den Lauf damit. Die zuletzt gewählte steht mit *ZULETZT* da, gesperrte zeigen grau, was sie freischaltet, mit Fortschritt. Beim *Beitreten* gilt die zuletzt gewählte (der Client schickt sie in der Adresse mit), im Multiplayer bekommst du sie auch nach jedem Tod wieder. Ist eine neue frei, meldet das HUD *New starting kit*, und nach dem Tod nennt der Endbildschirm alle, die der Lauf freigeschaltet hat. Ein fortgesetzter Lauf behält seine Ausrüstung.

| Ausrüstung | Inhalt (alle haben die Pistole mit 16 Schuss, Essen, Wasser und Verband) | Freischalten |
|---|---|---|
| Überlebender | Granate, 4 Holz, 2 Schrott | von Anfang an |
| Sanitäter | Medikit, 2 weitere Verbände, Antibiotika, ein weiteres Essen und Wasser | 3 überlebte Nächte (insgesamt) |
| Bastler | 14 Holz, 8 Schrott, 2 Elektronik, Claymore | 30 gebaute Teile |
| Schläger | Feueraxt (ausgerüstet), halbe Schutzweste (50), ein weiterer Verband | 30 Kills im Nahkampf |
| Jäger | R700 mit Zielfernrohr und 10 Schuss, Messer (ausgerüstet) | 150 Kopfschuss-Kills |
| Sprengmeister | 3 Granaten, 2 Molotows, 2 Claymores | 50 Kills mit Explosionen |
| Soldat | M4A4 mit Red Dot und 60 Schuss, halbe Schutzweste (50), Granate | ein besiegter Boss |

Testläufe starten mit dem Überlebenden, `-DHKit=0` bis `6` wählt eine Ausrüstung, auch eine gesperrte.

## Zombies

| Art | Ab Nacht | Verhalten |
|---|---|---|
| Shambler | 1 | Langsam, kommen in Massen |
| Runner | 1 | Schnell und zerbrechlich |
| Brute | 1 | Viel Gesundheit, reißt Barrikaden dreimal so schnell ein |
| Bloater | 2 | Langsam, glüht orange und explodiert. Die Explosion reißt Wände auf und trifft andere Zombies, Ketten sind möglich |
| Leaper | 2 | Schnell und leicht, läuft im Zickzack auf dich zu. Aus 3 bis 10 m springt er dich an, der Sprung trifft hart und lässt dich oft bluten |
| Spitter | 3 | Hält 8 bis 16 m Abstand und spuckt Säure |
| Behemoth | 3, 9, 15 … | Boss mit 3500 HP und eigener Lebensleiste. Stürmt los, überrennt dich und zertrümmert mit einem Bodenschlag Wände |
| Matriarchin | 6, 12 … | Boss mit 2800 HP und lila Lebensleiste. Hält Abstand und spuckt Säure in Dreier-Salven. Alle 15 s ruft sie einen Leaper und vier Runner. Kommst du ihr zu nahe, stößt sie dich mit einer Gallenwolke weg |
| Armored | 4 | Schutzausrüstung: nimmt nur 30 % Explosionsschaden. Ziel auf den Kopf |
| Screamer | 5 | Kreischt, sobald er dich sieht. Das lockt die Horde an und macht Zombies in der Nähe rasend. Läuft vor dir weg |

**Schlanke Infizierte:** Ein Teil der Zombies sind tote Überlebende statt Big Zombies: das Smart-AI-Mannequin oder Quinn mit den Zombie-Animationen aus Smart AI (zwei Idles, Schlurfen, Joggen und Sprinten je nach Tempo, zwei Schläge, Treffer-Reaktionen bei schweren Treffern). Manche tragen noch Überlebenden-Ausrüstung (Riot- oder Papphelm, Rucksack, Papp-Rüstung), die Gepanzerten die volle Riot- und Papp-Montur. Die gewöhnlichen bekommen eine von sechs kranken Hautfarben, die besonderen die Farbe ihrer Art. Der Anteil steht pro Art in `InfectedChance` (Runner 70 %, Leaper 85 %, Shambler 35 %, ...). Brute, Bloater und die Bosse bleiben Big Zombies. Schlanke Infizierte werden nicht zerlegt, sondern fallen als Ragdoll.

**Zerlegen:** Die übrigen Zombies sind der Big Zombie (vier Hautfarben, vier Hosen, etwa jeder zweite mit Shirt, Größe je nach Art). Treffer zählen pro Körperteil. Hat ein Arm, eine Hand oder ein Fuß genug abbekommen, fliegt das Teil ab und alles darunter mit. Ohne Arm schlägt ein Zombie 30 % schwächer zu, ohne Fuß humpelt er langsamer. Der tödliche Treffer reißt das getroffene Teil ab, auch Bein oder Kopf (ein schwerer Kopftreffer köpft fast immer). Explosionen zerfetzen Zombies in mehrere Teile. Abgerissene Teile fliegen als Physik-Stücke davon, aus dem Stumpf spritzt Blut. Über Arme und Kopf liegen eigene Trefferzonen, die den Knochen folgen.

Bosse kommen jede dritte Nacht mit der zweiten Hälfte der Horde, abwechselnd Behemoth und Matriarchin. Ab Nacht 9 kommen beide zusammen. Ist ein Boss mehr als 20 m entfernt, zeigt ein pulsierender Marker mit Namen und Entfernung, wo er ist, auch durch Wände und am Bildschirmrand, wenn er hinter dir ist. Jede Nacht haben Zombies 12 % mehr Gesundheit und 6 % mehr Schaden. Tagsüber streifen pro Spieler 14 Zombies in Gruppen von ein bis drei durch die Stadt, jede Nacht einer mehr (bis +6). Die Horde beginnt in der ersten Nacht mit 60 Zombies und wächst jede Nacht um 40 (höchstens 600, davon bis zu 240 gleichzeitig). Tagsüber bemerkt dich ein Zombie erst, wenn er dich sieht (bis 22 m) oder du ihm sehr nahe kommst (9 m). Geduckt fällst du weniger auf. Weiter weg schlurfen die Streuner grob in deine Richtung, nie geradewegs auf dich zu, damit du ihnen in der Stadt auch begegnest. Die Wachen am Versorgungsabwurf bleiben bei der Kiste. Schüsse locken Zombies aus der Umgebung an, ein Schalldämpfer verringert das.

**Die Stadt:** Ein 7×7-Block-Raster, jeder Block ist ein eigenes Viertel. In der **Mitte liegt eine Militärbasis** mit Sandsackring, vier Baracken, einem dreistöckigen Wachturm mit Dach zum Schießen, Containern und den besten Waffen (M4, R700). Dort ist der PvP-Hotspot. Drumherum stehen die Hochhäuser der Innenstadt (3 bis 7 Etagen, Büros, Wohnungen, Läden, Praxen) mit einem Stadtpark. Weiter außen kommen:

- **Wohnviertel** mit begehbaren Häusern (Erdgeschoss, Treppe, Obergeschoss oder Dachterrasse). In den Häusern liegen Kisten, im Garten stehen Auto, Hecke, Holzschuppen und Mülltonnen.
- **Krankenhaus**: drei Etagen mit Stationen, Betten und Sanitätskisten, dazu Sanitätszelte und Krankenwagen.
- **Polizeiwache**: zwei Etagen mit Büros und Spinden (Pistolen, Schrotflinten, Munition), eine Garage, Streifenwagen und ein Checkpoint davor.
- **Einkaufsstraße**: Supermarkt mit Regalreihen voller Essen und Wasser, Apotheke, ein zweistöckiger Waffenladen mit Waffenständern und ein Parkplatz.
- **Tankstelle** mit Zapfsäulen unter dem Dach, begehbarem Shop, explosiven Fässern und einer Werkbank.
- **Industriegebiet** an einem Stadtrand: begehbare Lagerhalle (manchmal mit Büroetage), Containerreihen mit Lücken, Paletten, Fässer.
- **Baustellen** mit einem Rohbau aus Betondecken, Stützen und Treppen, dazu Kran, Gerüste, Kabeltrommeln und Betonsperren.
- **Parks** mit Bäumen, Wegen, Bänken, einem Denkmal und manchmal einem Kiosk.

**Gebäude:** Alle Häuser sind aus den modularen Bauteilen des Survival Game Kit V2 gebaut (Stein, Holz, Metall; ein Feld ist 3,5 m breit, eine Etage 2,8 m hoch). Jede Etage hat Außenwände mit Fenstern, eine Innenwand mit Türen und Möbel je nach Gebäude (Betten, Sofas, Regale, Stühle, Truhen, Kühlboxen, Munitionskisten). Mehrstöckige Gebäude haben in einer Ecke ein Treppenhaus mit zwei Läufen pro Etage. Bei Hochhäusern führt es bis aufs Dach, dort gibt es eine Brüstung, Klimageräte und manchmal ein Versteck mit Militärkiste. Was in den Containern liegt, hängt vom Gebäude ab: Regale (Essen, Wasser) in Läden und Wohnungen, Spinde (Pistolen, Schrotflinten, Munition) bei der Polizei, Waffenständer (immer eine Waffe mit Munition) im Waffenladen und in der Militärbasis, Sanitätskisten in Krankenhaus und Apotheke. Tagsüber gewöhnen sich die Augen an dunkle Räume, nachts brauchst du die Taschenlampe.

**Fassaden:** Über den Türen und Schaufenstern im Erdgeschoss hängen Stoff-Vordächer (in Einkaufsstraßen und Teilen der Innenstadt bei mehr als der Hälfte der Läden), dazu Ladenschilder an der Wand, Fallrohre an den Ecken und Lüftungsgitter in den oberen Etagen. Auf den Dächern stehen Lüftungsanlagen oder Gestelle, vor den Häusern liegen Müll und Pappkartons. In Büros und auf der Polizeiwache stehen Schreibtische mit Computer und Aktenschränke.

Auf den Straßen stehen Laternen (manche umgeknickt), Mülleimer, Stromkästen, Autowracks (auch umgekippte und Massenkarambolagen, sechs davon brennen), Zebrastreifen rund um die Innenstadt und Straßensperren. Zwischen den Laternen belebter Viertel hängen durchhängende Stromkabel quer über die Straße. Jede Sperre lässt eine Lücke, die Zufahrten zur Militärbasis sind Checkpoints mit Durchlass in der Mitte und einer **Munitionskiste**. An manchen Blockecken liegt ein **Versteck** (Rucksack oder Beutel).

**Das Umland:** Die vier mittleren Straßen laufen als Highways 800 m weit aus der Stadt hinaus. Am Stadtrand steht auf jedem eine Straßensperre mit Wachturm, Sandsäcken, Munitionskiste und Militärkiste. Dahinter staut sich der Verkehr auf drei Spuren: Limousinen, SUVs und Transporter, in manchen Kofferräumen liegt noch etwas, ein Wrack brennt. Zwischen den Highways liegen zwei **Lager von Überlebenden**: ein Ring aus Wellblechhütten um ein Lagerfeuer, mit Verstecken vor den Hütten, einer Kiste, Sofa, Reifen und Bretterzäunen, offen zur Stadt hin. Dort wohnen die **Plünderer** (siehe unten). Rundherum wachsen Espenwälder und Büsche, es liegen Felsen herum. In einer Richtung sieht man die Skyline einer zerstörten Großstadt, und ein Ring aus verschneiten Bergen schließt die Karte ab. Die Horde kommt weiter aus 25 m hinter dem Stadtrand, dieser Streifen bleibt frei.

**Kisten:** Jede Kistenart hat mehrere Modelle, welches eine Kiste bekommt, wird beim Spawnen ausgewürfelt. Kisten sind große und kleine Holzkisten, Truhen (offen, sobald sie durchsucht sind) und Kühlboxen. Militärkisten sind Munitionskisten und RPG-Kisten. **Verstecke** (Rucksäcke und Beutel) enthalten gemischte Überlebens-Beute. **Munitionskisten** an Checkpoints und Straßensperren enthalten zwei bis drei Munitionssorten in großer Menge und oft Granaten, Blend- und Rauchgranaten, Claymores oder 40-mm-Granaten. Du startest an einer Kreuzung am Stadtrand und hast 20 Sekunden Ruhe, bevor herumstreifende Zombies in deiner Nähe auftauchen. Bei jedem Match entsteht eine neue Stadt (Seed). Mit dem Startparameter `-CitySeed=1234` baust du eine bestimmte Stadt nach.

## Wildtiere, Banditen und Plünderer

**Hirsche** ziehen tagsüber in Herden von ein bis drei Tieren durch die Stadt (4 plus 2 pro Spieler, höchstens 7, während der Horde keine). Sie grasen, wandern und fliehen in vollem Galopp, sobald ein Spieler oder Zombie zu nahe kommt. Wer rennt, wird schon auf 26 m bemerkt, geduckt erst auf 7 m. Schüsse in der Nähe schrecken sie auf. Etwa jede dritte Herde führt ein **Hirschbulle** mit Geweih an: Er hat mehr Leben und greift an, wenn du ihn verletzt oder ihm zu nahe kommst (22 Schaden, wirft dich zurück). Erlegte Tiere lassen einen Rucksack mit **rohem Fleisch** (Hirsch 2–3, Bulle 3–5) und manchmal Stoff zurück. Dazu gibt es $15 und 12 XP, für den Bullen $30 und 25 XP.

**Banditen** kommen ab Tag 2, tagsüber alle 90 bis 160 Sekunden eine Gruppe von zwei bis drei (ab Tag 5 bis vier, höchstens zwei Gruppen zugleich). Sie tragen ein M4A4 und zufällige Ausrüstung aus dem Survival Game Kit: Riot- oder Papphelm, kleinen oder großen Rucksack, Papp-Panzer an Brust, Armen, Beinen und Füßen. Jeder hat eine eigene Kleidungsfarbe. Sie laufen auf Spieler zu, entdecken dich auf 45 m (geduckt 28 m) und rufen, bevor sie schießen. Danach feuern sie Salven, wechseln seitlich die Position und laden nach 30 Schuss nach. Die ersten Sekunden treffen sie schlecht, dann besser, auf Entfernung, gegen rennende und geduckte Ziele seltener. Zombies in der Nähe erschießen sie zuerst. Haben sie dich aus den Augen verloren, suchen sie 10 Sekunden lang dort, wo sie dich zuletzt gesehen haben, und gehen danach Schüssen nach. Ein Bandit bringt $70 und 45 XP (Kopfschuss $100 und 55 XP). Er lässt Gewehrmunition, Geld und manchmal Verbände, ein Medikit, Essen, einen Molotow, eine Granate oder sein M4A4 zurück.

**Plünderer** leben in den beiden Lagern vor der Stadt, je drei (auf dem Handy zwei), jeden Morgen wird aufgefüllt. Sie tragen Axt oder Spitzhacke, einen großen oder kleinen Rucksack und manchmal Papp-Panzer, mal als Mann, mal als Frau, jeder in eigener Kleidungsfarbe. Tagsüber ziehen sie los und räumen Behälter im Freien aus, bis 200 m vom Lager: Kisten, Müllcontainer, Kofferräume, Verstecke, Munitionskisten und auch den Versorgungsabwurf. In Gebäude gehen sie nicht. Nach zwei bis drei Behältern bringen sie die Beute heim in die Verstecke ihres Lagers, wer ein Lager überfällt, findet dort also mehr. In der Dämmerung kehren sie um und hocken nachts am Feuer, wo sie ihre Wunden heilen. Wer ihnen näher als 15 m kommt (geduckt 7 m, nach Schüssen in der Nähe weiter), den greifen sie an. Ein Hieb kostet 15 Leben. Zombies in ihrer Nähe erschlagen sie, gegen drei oder mehr Zombies oder mit weniger als 40 Leben laufen sie weg. Ein toter Plünderer lässt alles fallen, was er getragen hat, dazu etwas Geld, manchmal Essen, Verband, Schrott oder seine Axt bzw. Spitzhacke. Dafür gibt es $35 und 30 XP, mit Kopftreffer $50 und 40 XP.

Zombies, die keinen Spieler sehen, greifen Hirsche, Banditen und Plünderer in ihrer Nähe an. Ein roter Pfeil um das Fadenkreuz zeigt, aus welcher Richtung du getroffen wurdest. Getötete Tiere, Banditen und Plünderer fallen als Ragdoll um.

## Blut und Geräusche

Ein Treffer in einen Körper spritzt Blut statt Funken. Hinter dem Getroffenen landet ein Spritzer auf der Wand oder dem Boden, oft tropft auch etwas vor seine Füße. Wer stirbt, schlägt hörbar auf, kurz darauf breitet sich unter ihm eine Blutlache aus (unter Bossen eine doppelt so große). Reißt ein Körperteil ab, schießt Blut aus dem Stumpf, es schmatzt, und darunter bleibt eine kleine Lache. Nahkampftreffer und der Geschützturm hinterlassen ebenfalls Blut. Splittergranaten schwärzen den Boden, ein explodierter Bloater hinterlässt eine Lache. Spritzer, Lachen und Brandflecken verblassen nach 45 bis 120 Sekunden. Auf dem Handy liegen höchstens 28 davon gleichzeitig, am PC 80, die ältesten verschwinden zuerst. Kugeln hinterlassen Einschusslöcher in Wänden, Böden und Requisiten, auch die des Geschützturms. Sie verblassen nach 40 Sekunden und haben ein eigenes Budget (Handy 32, PC 96), damit eine Salve in die Wand kein Blut verdrängt.

Schritte hörst du bei dir und bei allen anderen Spielern: im Sprint laut und in schneller Folge, beim Gehen leiser, geduckt fast gar nicht. Nach jedem Schuss fallen Hülsen klirrend zu Boden, bei Schrotflinten die Patrone nach dem Repetieren. Ein Kopfschuss klingt für den Schützen mit einem eigenen Treffergeräusch.

Jeder Zombie hat eine eigene Stimme. Wer herumschlurft, stöhnt alle paar Sekunden. Wer auf dich zurennt, knurrt kurz und hart, das erste Mal gleich, wenn er losläuft. Dazu kommen ein Fauchen bei jedem Hieb (der Spitter würgt seine Säure hoch), ein Aufschrei bei Treffern (höchstens etwa einer pro Sekunde, nicht für jedes Schrotkorn) und ein letzter Laut beim Sterben. Ohne Kopf bleibt der Zombie still, ein platzender Bloater auch. Der Screamer kreischt, der Behemoth brüllt, die Matriarchin schreit schrill, und das hörst du bis zu 90 m (bei Bossen 120 m) weit aus der richtigen Richtung. Die Tonhöhe hängt am Typ: Brutes, Bloater und Bosse klingen tiefer, Runner, Leaper und Screamer höher. Jeder einzelne Zombie weicht noch etwas davon ab, so klingen keine zwei gleich. Damit eine Horde nicht zur Geräuschwand wird, starten höchstens 8 Stimmen in 1,2 Sekunden (Treffer und Tod etwas mehr). Zombies in deiner Nähe (16 m) hörst du laufen, Brutes und Bosse mit schweren Schritten. Ein Runner hinter dir verrät sich so.

Dein Überlebender stöhnt, wenn er getroffen wird. Unter 30 % Leben hörst du dein Herz schlagen, schneller und lauter, je näher der Tod ist. Ohne Ausdauer keuchst du. Essen, Trinken, Verbinden, eine fallen gelassene Tasche, ein Anbauteil an der Werkbank, die Ernte, eine Landung nach Sprung oder Sturz, das Klicken des leeren Magazins, das Ziehen einer Waffe und das Heben und Senken der Visierung haben jeweils ein eigenes Geräusch. Die Mitternachtshorde kündigt sich mit einer Sirene an.

Unter dem Wetter liegt die Geräuschkulisse der Stadt: Tagsüber zwitschern Vögel (nicht im Regen, und während der Horde verstummen sie und kehren erst langsam zurück), bei wenig Wind weht eine leise Brise, nachts pfeift ein hohler Wind. Ab und zu klappert irgendwo 20 bis 40 m entfernt ein Blech, nachts stöhnt manchmal ein Zombie weit weg (nie während der Horde). Drinnen klingt alles gedämpft.

## Steuerung

| Aktion | PC | Gamepad |
|---|---|---|
| Bewegen / Umsehen | WASD / Maus | Linker / rechter Stick |
| Schießen / Zielen (ADS) | LMB / RMB | RT / LT |
| Sprinten / Ducken (beim Sprinten = Slide) | Shift / C oder Strg | L3 / B |
| Springen | Space | A |
| Nachladen | R | X |
| Durchsuchen / Werkbank / Händler benutzen | F | Y |
| Granate werfen / nächste Wurfwaffe | G / H | LB (außerhalb des Baumodus) |
| Bereit (Phase überspringen) | N | View halten |
| Inventar / Karte | I oder Tab / M | View antippen |
| Perk wählen | U | Y (wenn nichts zum Benutzen vor dir ist) |
| Nahkampf | V | R3 |
| Waffe 1 / 2 / wechseln | 1 / 2 / Mausrad | RB |
| Ersatzwaffe aus dem Inventar ausrüsten | T | D-Pad rechts |
| Baumodus / nächstes Teil / drehen | B / E oder Mausrad / Q | D-Pad hoch / LB / D-Pad links |
| Baukategorie wechseln | X | RB (im Baumodus) |
| Crafting | K | Reiter im Inventar |
| Taschenlampe | L | D-Pad runter |
| Essen / Trinken / Verband / Medkit / Antibiotika | 3 / 4 / 5 / 6 / 7 | D-Pad links (nimmt, was gerade am dringendsten ist) |
| Atem anhalten (beim Zielen mit Sniper-Scope) | Shift halten | L3 halten |
| Pausemenü | Esc / P | Start |

**Controller:** Sobald du einen Knopf am Gamepad drückst, zeigt das HUD die Gamepad-Tasten (z. B. `[X] RELOAD`). Mit Maus oder Tastatur wechselt es zurück. Auf dem Handy verschwinden die Touch-Buttons, solange du mit dem Controller spielst, und kommen bei der nächsten Berührung wieder. Alle Menüs gehen mit Steuerkreuz oder linkem Stick: A wählt, B geht zurück, links und rechts verstellen Regler und Auswahlfelder. Der markierte Eintrag hat einen hellen Rahmen. Der rechte Stick reagiert in der Mitte fein und wird zum Rand schneller. Hältst du ihn ganz zur Seite, dreht er nach kurzer Zeit noch schneller. Die Zielhilfe (wie bei Touch) und die Controller-Empfindlichkeit stellst du in den Einstellungen unter *Controller* ein. Schüsse, Explosionen und Treffer lassen das Gamepad vibrieren.

## Inventar und Karte

**I** oder **Tab** öffnet das Inventar, **M** die Karte. Am Gamepad tippst du **View** kurz an (gedrückt halten meldet dich bereit), auf dem Handy öffnet **BAG** das Inventar und ein Tipp auf die Minimap die Karte. Oben wechselst du zwischen den beiden Seiten. Solange eine Seite offen ist, läuft das Spiel weiter.

**Inventar:** Links stehen deine beiden Waffen mit Magazin und Vorrat, darunter Granaten, Rüstung und Geld sowie Balken für Gesundheit, Essen und Wasser (Blutung und Infektion stehen darunter). In der Mitte liegt alles, was du dabeihast, als Kacheln, nach Art eingefärbt (Waffen, Munition, Medizin, Essen und Wasser, Sprengstoff, Material). Rechts steht, was das markierte Item kann: Schaden und Magazin einer Waffe, für welche Waffen eine Munition passt, was Medizin und Essen bewirken, wofür Holz und Schrott gut sind.

- **Ausrüsten** (Waffen): Die Waffe kommt in einen freien Slot oder ersetzt die Waffe in deiner Hand. Die alte Waffe und ihre geladenen Patronen gehen zurück ins Inventar. Die neue Waffe ist leer, lade sie nach.
- **Benutzen** (Medizin, Essen, Trinken) und **Aufstellen** (Claymore, Geschützturm: schließt das Inventar und wechselt mit diesem Teil in den Baumodus).
- **Ablegen**: Der ganze Stapel kommt in einen Rucksack vor deinen Füßen oder in einen Rucksack, der schon dort liegt. Jeder kann ihn durchsuchen, nach 15 Minuten verschwindet er.

| Aktion | PC | Gamepad | Touch |
|---|---|---|---|
| Item wählen | Anklicken oder WASD | Steuerkreuz / linker Stick | Antippen |
| Benutzen / Ausrüsten | F oder Space (oder zweimal anklicken) | A | Zweimal antippen oder Button rechts |
| Ablegen | R | X | DROP |
| Inventar ⇄ Karte | I / M | LB / RB | Reiter oben |
| Schließen | Tab, C oder Esc | B | CLOSE oben rechts |

**Karte:** Die ganze Stadt von oben mit dem Raster A–G / 1–7. Jedes Viertel hat seine Farbe, Häuser, Hochhäuser, Lagerhallen und Parks sind eingezeichnet. Dazu kommen dein Pfeil, die Händler, der Versorgungsabwurf, abgelegte Rucksäcke und andere Spieler, aber nur bis 35 m (tagsüber herrscht PvP). Die Legende rechts erklärt, was es in welchem Viertel gibt.

**Minimap:** Oben rechts (auf dem Handy unter der Waffenanzeige) zeigt sie 45 m um dich herum und dreht sich mit deiner Blickrichtung, **N** markiert Norden. Rote Punkte sind Zombies. Der nächste Händler und der Abwurf bleiben am Rand stehen, wenn sie weiter weg sind. Darunter steht, in welchem Feld und Viertel du gerade bist. Im Sniper-Scope wird sie ausgeblendet.

**Android (Touch):**
- **Laufen:** Der Daumen irgendwo links unten greift den Lauf-Stick. Schiebst du ihn ganz nach vorne, sprintest du automatisch. FIRE, NADE und MELEE unterbrechen den Sprint, er setzt kurz nach dem Kampf wieder ein. Ducken, Slide und ADS halten ihn an, solange sie dauern. Beendest du den Sprint mit **RUN** oder geht dir die Puste aus, sprintest du erst wieder, wenn du den Stick kurz zurücknimmst. **RUN** schaltet den Sprint auch von Hand um, im Sniper-Scope hältst du damit den Atem an.
- **Umsehen:** Wische irgendwo auf der rechten Bildschirmhälfte. Auch die Finger auf **FIRE** und **ADS** drehen die Kamera, wenn du sie ziehst. Mehrere Finger zählen gleichzeitig: Du kannst FIRE gedrückt halten und mit einem zweiten Finger zielen, ihre Bewegungen addieren sich. Die Spec `duallook` (mit `-touch`) testet das mit zwei simulierten Fingern und schreibt Drehung und Schüsse ins Log.
- **Rechter Daumen:** FIRE (im Baumodus PLACE), ADS (umschalten), RELOAD, JUMP, CROUCH (beim Sprinten SLIDE), MELEE, NADE, SWAP und USE (leuchtet, wenn du vor einer Kiste, dem Händler, der Werkbank oder einem Turm stehst). Im Baumodus kommen NEXT und ROT dazu. Ein kurzer Tipp auf FIRE gibt immer einen Schuss ab, auch aus dem Sprint und wenn das Handy Drücken und Loslassen im selben Frame meldet. Ein Daumen knapp neben einem runden Button (bis ein Viertel größer als gezeichnet) trifft den nächstgelegenen, statt die Kamera zu drehen.
- **Item-Leiste unten:** HEAL, EAT, DRINK, CURE (bei Infektion), LIGHT, BUILD, SPARE (Ersatzwaffe), BAG (Inventar), READY und PERK, jeweils mit der Anzahl, die du noch hast. Ein Button leuchtet, wenn er gerade gebraucht wird (Blutung, Hunger, leeres Magazin).
- **Pause:** Der Button **II** oben rechts oder die Zurück-Taste von Android.
- **Rand rechts:** Android nimmt Berührungen, die in einem schmalen Streifen am Seitenrand beginnen, für die Zurück-Geste (etwa 30 dp). Deshalb sitzen der rechte Button-Block, **II**, die Waffenbox, die Minimap, das Waffen-Editor-Panel und die Inventar-, Karten- und Kisten-Fenster um 45 HUD-Einheiten (1080 hoch) vom rechten Rand weg. Hältst du das Handy andersherum und die Kamera-Aussparung liegt rechts, kommt ihre Breite noch dazu.
- **Marker am Rand** (Händler, Basis, Abwurf, Boss, *UNDER ATTACK*): Würden der Pfeil oder sein Text unter einem Button liegen, rückt der Marker entlang seiner Richtung nach innen, bis er frei ist. Er zeigt also weiter in die richtige Richtung. Das gilt auch für Buttons, die du selbst verschoben hast.
- **Zielhilfe** (abschaltbar): Über einem Zombie wird das Fadenkreuz langsamer. Beim Zielen über Kimme und Korn springt es auf den Kopf, beim Schießen folgt es dem Ziel leicht.
- **Auto-Feuer** (unter *Touch*, ab Werk aus): Die Waffe schießt von selbst, solange das Fadenkreuz auf einem Infizierten liegt, der höchstens 50 m entfernt und nicht hinter einer Wand ist. So brauchst du keinen Finger für FIRE und kannst mit dem rechten Daumen frei zielen. Liegt ein Ziel im Fadenkreuz, färbt es sich rot. Rutscht das Ziel aus dem Fadenkreuz oder fällt es, hört das Feuer auf. Menschen, Tiere und andere Spieler lösen es nie aus. Im Sprint, im Baumodus, beim Nachladen und in offenen Fenstern bleibt es still. Wer FIRE selbst drückt, übernimmt den Abzug. Die Spec `autotrig` schaltet es ab 0,5 s für einen Lauf ein und schreibt die verbrauchten Patronen der nächsten 3 s ins Log. Mit `zoo,near,turn7,tilt4,autotrig` steht ein Infizierter im Fadenkreuz. Mit `mag0` ist das Magazin der Testwaffe leer, dann bleibt das rote Fadenkreuz für den Screenshot stehen, ohne dass ein Schuss fällt.
- In den Einstellungen gibt es unter *Touch* die Empfindlichkeit, Größe und Deckkraft der Buttons, Auto-Sprint, Auto-Feuer und Zielhilfe.
- **Buttons anordnen** (unter *Touch*): Das Menü tritt zur Seite, und alle runden Buttons, der Lauf-Stick (MOVE) und RUN liegen auf dem abgedunkelten Spielbild. Zieh einen Button mit dem Finger an seinen Platz. Der zuletzt berührte ist markiert, **-** und **+** ändern seine Größe in Zehnerschritten von 60 bis 160 %. *Standard* stellt alles zurück, *Fertig* (oder die Zurück-Taste) speichert. Überlappen sich zwei Buttons, bekommen sie einen roten Rand. Die Item-Leiste und **II** bleiben fest, sie sind blass eingezeichnet. Das blaue Feld um den Stick zeigt, wo ein Daumen ihn greift. Es wird kleiner, sobald ein Button hineinragt, damit dieser erreichbar bleibt. Die Positionen werden relativ zum Platz ab Werk gespeichert, in HUD-Einheiten. Auf Außen- und Innendisplay des Fold sieht die Anordnung deshalb gleich aus, und kein Button rutscht aus dem Bild. Gespeichert wird in `GameUserSettings.ini` unter `TouchLayout`.
- **Vibration** (abschaltbar unter *Touch*): Das Handy vibriert, wenn dich etwas trifft, bei Explosionen in der Nähe, beim Granatwerfer und bei schweren Waffen (Schrotflinten, Sniper, DMR). Je härter der Treffer, desto stärker und länger, aber sanfter als am Gamepad. Normale Schüsse vibrieren nicht.

Auf dem PC zeigt `DeadHour.exe -touch` die Touch-Oberfläche. Mit `-touch -faketouches` steuert die Maus die Finger, dann erscheint auch der Lauf-Stick.

**Grafik:** Die *Qualität* stellt alle Stufen auf einmal ein, darunter lassen sie sich einzeln ändern. Die *3D-Auflösung* (50–100 %) rendert die Welt kleiner, das HUD bleibt scharf. Das *FPS-Limit* reicht von 30 bis Unbegrenzt, auf dem Handy ist 60 voreingestellt. Auf dem Handy wählt Unreal die Anfangsstufen nach dem Gerät (Device Profile). Erst was du selbst änderst, wird gespeichert und bei jedem Start wieder angewendet. VSync und Vollbild gibt es nur auf dem PC. Unter *Anzeige* stellst du die HUD-Größe ein (auf Touch-Geräten 140 % voreingestellt) und kannst einen FPS-Zähler einblenden.

**Schadenszahlen** (an, abschaltbar unter *Anzeige*): Über allem, was du triffst, steigt der Schaden als Zahl auf und verblasst in knapp einer Sekunde. Weiß ist ein Körpertreffer, gelb der Kopf und rot der tödliche Treffer. Die Zahl zeigt, was das Ziel wirklich abbekommt, bei gepanzerten Zombies also weniger. Alle Schrotkörner eines Schusses ergeben eine Zahl. Bei einer Salve auf denselben Körper zählt eine Zahl hoch, bis du eine Viertelsekunde absetzt. Nahkampftreffer bekommen auch eine.

**Foldables (z. B. Galaxy Z Fold):** Das Spiel läuft auf dem Außen- und dem Innendisplay im Vollbild. Klappst du das Handy auf oder zu, startet es nicht neu und bekommt keine schwarzen Balken. Das Bild passt sich an, und das Solo-Spiel pausiert, bis du weiterspielst. Auch Split-Screen und Pop-up-Fenster gehen. Das Touch-Layout richtet sich nach dem Seitenverhältnis: Auf dem fast quadratischen Innendisplay (4:3) und in schmalen Fenstern werden Buttons, Item-Leiste, Lauf-Stick und Minimap im selben Verhältnis kleiner. So bleiben sie in einer Reihe und überdecken sich nicht. Auf breiten Bildschirmen (16:10 und breiter) bleibt alles so groß wie bisher. Handys mit Adreno-8xx-GPU (etwa der Fold mit Snapdragon) rendern 1080 statt 720 Zeilen. Welt, HUD und Schrift sind dadurch deutlich schärfer, die Menüs behalten ihre Größe. Wer mehr Bilder pro Sekunde will, senkt die *3D-Auflösung*. Das *FPS-Limit* geht bis 120 und nutzt dann die 120 Hz der Displays.

## Zielen, Waffen und Menüs

**Arme und Waffe:** Die Arme sind `SKM_Manny` mit den FPP-Animationen aus dem FPS-Template (`/Game/FPS/Animations/FPP/<Set>`). Jede Waffe nennt in `FP Anim Prefix` ihr Set (AR, SMG, Shotgun, Pistol, Rifle). Die Waffe sitzt am Knochen `hand_r` mit genau dem Griff, den das Template selbst benutzt (`FP Grip Rotation` / `FP Grip Offset`). Ein eigenes Anim-Blueprint braucht es nicht: `DHFPAnimInstance` mischt die Animationen im Code.

**ADS:** Beim Zielen wird die ganze Waffe so verschoben, dass ihr Socket `aimSocket` (Kimme und Korn) mittig vor der Kamera liegt, im Abstand `Aim Eye Distance`. Mit Optik zählt deren `aimSocket`. Schuss- und Nachladeanimationen laufen auch beim Zielen weiter. Ohne Arme (Platzhalter-Waffe, Werkbank) wird die Waffe wie bisher frei vor der Kamera gehalten.

**Hüfte:** Die Arme halten in der Hüfte dieselbe Zielhaltung wie beim ADS. Die Waffe wird dafür nur nach rechts unten versetzt und leicht nach innen gedreht, wie in den meisten Shootern. Die Idle-Animationen des Templates nutzt das Spiel bewusst nicht: Sie halten die Waffen 9 bis 15 Grad nach oben gekippt und bei jeder Waffe anders hoch. Wo die Waffe liegt, stellst du global mit `First Person Hip Offset` / `First Person Hip Rotation` ein und pro Waffe mit `FP Hip Offset` / `FP Hip Rotation`, die dazu addiert werden. Die Pistole sitzt so etwas weiter rechts unten. Sprint, Nachladen und Ziehen spielen ihre Template-Animation mit der Template-Kamera ab.

**Sniper-Scope:** Ab etwa 90 % ADS erscheint das Zielfernrohr mit Absehen. Das Bild schwankt. Mit Shift (Gamepad L3) hältst du bis zu 4 Sekunden den Atem an, danach erholt sich die Luft in 3 Sekunden.

**Menüs:** Beim Start erscheint das Hauptmenü über der Stadt. *Server hosten* startet einen LAN-Server, *Server beitreten* fragt nach der IP und merkt sie sich. Esc öffnet das Pausemenü, im Solo-Spiel hält das das Spiel an. Die Einstellungen landen in `Saved/Config/<Plattform>/GameUserSettings.ini` unter `[DeadHour.Settings]`. Der Startparameter `-nomenu` überspringt das Hauptmenü.

**Testen (nur Development-Build):** Der Konsolenbefehl `DHTest <Spec>` oder der Startparameter `-DHTest=<Spec>` gibt dir eine Waffe mit Anbauteilen, Munition und 5 Granaten und hält Zombies fern. Die Spec ist eine Komma-Liste:

| Token | Wirkung |
|---|---|
| `rifle` (Standard), `smg`, `shotgun`, `pistol`, `sniper`, `ak`, `val`, `p90`, `mac`, `shot12`, `lmg`, `gl`, `m45`, `dmr`, `slug`, `m4a4`, `m1982`, `coach`, `hc50`, `br3`, `shredder`, `arc` | Waffe (dazu 6 40-mm-Granaten). Sind in einer Serie schon beide Plätze belegt, ersetzt die genannte Waffe die zweite |
| `reddot`, `prism`, `scope`, `supp`, `laser`, `tier1` bis `tier3` | Anbauteile und Upgrade-Stufe |
| `ads`, `fire` | Zielt dauerhaft / schießt jede Sekunde |
| `cash`, `levelup`, `perks`, `shop` | +$5000 / zwei Level / Perk-Auswahl öffnen / zum nächsten Händler und Shop öffnen |
| `zoo`, `live` | Jede Zombie-Art 10 m vor dir, eingefroren (mit `live` laufen sie los). `live` allein lässt die Zombies in Ruhe. Mit `near` nur die Arten, die schlanke Infizierte sein können, 4 m vor dir. Der Startparameter `-DHSlim=1` macht jeden möglichen Zombie zum schlanken Infizierten, `-DHSlim=0` keinen |
| `god` | Du nimmst keinen Schaden mehr (Statuseffekte wie Blutung laufen weiter) |
| `deer`, `stag`, `bandits`, `looters`, `pose` | Zwei Hirsche, ein Hirschbulle, drei Banditen, drei Plünderer vor dir. Ohne `pose` stehen sie weiter weg und verhalten sich normal (Banditen kommen aus 28 m auf dich zu, Plünderer greifen aus 11 bis 14 m an), mit `pose` stehen sie nah und still. Mit `looters,pose` und dem Startparameter `-DHHeld=P,Y,R,X,Y,Z\|...` hält jeder Plünderer seine Waffe anders (eine Variante pro Plünderer von links nach rechts), um den Griff einzustellen |
| `seelooter` | Schwebt 20 m neben einem Plünderer (bevorzugt einem auf Beutezug) und schaut ihn an. Mehrmals hintereinander folgt die Kamera ihm. Das Log zeigt, wohin er will und was er trägt |
| `brawl` | Drei Banditen 20 m vor dir, fünf Zombies 7 m dahinter: sie kämpfen gegeneinander |
| `killhorde` | Eine Minute lang sterben zweimal pro Sekunde alle Infizierten durch deine Hand. Mit `night` davor ist die Horde schnell geräumt, der Morgen kommt früher und der Nachtbericht erscheint |
| `aimnpc`, `killnpcs` | Blick immer auf das nächste lebende NPC (mit `fire`: jagen) / nach 1,5 s sterben alle NPCs im Umkreis von 40 m durch deine Hand (Ragdolls, Rucksäcke, Belohnung) |
| `aimzed` | Blick immer auf die Brust des nächsten lebenden Zombies (mit `zoo,fire`: Treffer-Test). Jeder Schuss schreibt `DHTest shot: ... hit <Actor> (<Komponente>)` ins Log |
| `gore`, `gorefly`, `dummies`, `near`, `close` | Sechs Zombies in einer Reihe: ganz, ohne Unterarm, ohne Arm, ohne Kopf, ohne Hand und Fuß, von einer Explosion zerfetzt. `gore` zerlegt sie nach 1 s, `gorefly` kurz vor dem Bild (Teile in der Luft), `dummies` lässt sie ganz (zum Beschießen mit `fire`). `near` stellt die Reihe näher, `close` in Schlagweite (1,5 m) |
| `night`, `airdrop`, `nade`, `banner`, `gameover` | Sofort zur Horde / Abwurf vor dir / Granate werfen / Banner testen / Game-Over-Bildschirm |
| `starve` | Essen leer, Wasser auf 12 (Warnungen im Feed und an den Balken) |
| `dying`, `diebrute` | 3 Leben und eine Blutung (du verblutest nach etwa 3 s) / mit `live`: 5 Leben und ein Brute 2,5 m vor dir. Zum Testen der Todesursache im Feed und auf dem Endbildschirm |
| `wallhit` | Eine Steinmauer 20 m hinter dir, die alle 0,4 s 4 Schaden nimmt (mit `night` zum Testen des *UNDER ATTACK*-Markers) |
| `dusk` | Einmal bereit: Tag → Dämmerung (die Horde wird angekündigt), noch einmal: Dämmerung → Horde. `day5,dusk` kündigt die Horde von Nacht 5 an (Optionen mit Komma) |
| `throwables`, `throwmolotov`, `throwflash`, `throwsmoke` | Je 3 Molotows, Blend- und Rauchgranaten / wählt die Sorte und wirft sie sofort. Mit Zeit (`throwmolotov54`) fliegt sie erst 5,4 s nach Beginn des Schritts los, so ist sie auf dem Screenshot (bei 5,5 s) noch in der Luft |
| `knife`, `axe`, `sledge`, `pickaxe`, `melee` | Diese Nahkampfwaffe ins Inventar und ausgerüstet / alle vier |
| `swing51`, `meleehold3` (beliebige Zahl) | Schlägt 5,1 s nach Beginn des Schritts zu / hält den Schlag 0,3 s nach Beginn an (zum Ausrichten des Griffs) |
| `settings`, `scroll400` | Öffnet die Einstellungen, auf Wunsch um 400 Einheiten nach unten gescrollt |
| `kitpage` | Öffnet die Seite *Ausrüstung* (wie vor einem neuen Lauf) |
| `statspage` | Öffnet die Statistik-Seite, mit `,scroll400` um 400 Einheiten gescrollt (der Scroll-Wert braucht ein Komma davor) |
| `btnedit` / `btndrag` / `btndone` | Touch-Layout-Editor: öffnen, FIRE und den Stick mit einem simulierten Finger verschieben und FIRE zwei Stufen kleiner machen, mit *Fertig* schließen (speichert in `GameUserSettings.ini`) |
| `res2448x1848` (beliebige Größe) | Stellt das Fenster auf diese Größe, z. B. Innendisplay (2448x1848), Außendisplay (1972x1248) oder Split-Screen (1224x1848). `-ResX`/`-ResY` beim Start werden im Offscreen-Modus auf 888x500 begrenzt |
| `touchsim` | Simuliert Finger über den normalen Touch-Weg: wischt nach rechts, hält dann eine Sekunde FIRE und meldet Drehung und Schüsse |
| `tapsim` | Schiebt den Lauf-Stick nach vorne (Auto-Sprint) und tippt dann FIRE, zweimal CROUCH, knapp neben JUMP und zuletzt auf den rechten Teil von **II**, jeweils Drücken und Loslassen im selben Frame. Loggt Magazin, Sprint, Ducken, Sprung und ob das Pausemenü aufgeht (`DHTest tapsim`), dann schließt es das Menü wieder |
| `deploy` | 3 Claymores und 2 Geschütztürme ins Inventar, dazu ein Turm, eine Claymore und zwei Fässer vor dir |
| `day6` (beliebige Zahl) | Setzt die Nacht, z. B. für Boss-Nächte |
| `pitch10` (beliebige Zahl) | Neigt die Kamera um so viele Grad nach unten |
| `eventblood`, `eventfog`, `eventswarm`, `eventtoxic`, `eventsiege` | Erzwingt das Event der nächsten Nacht |
| `seemil`, `seedown`, `seeres`, `seeind`, `seecon`, `seepark`, `seehosp`, `seegas`, `seepol`, `seeshop`, `seehouse`, `seemap` | Schwebt über dem ersten Block dieses Viertels (Militär, Innenstadt, Wohnviertel, Industrie, Baustelle, Park, Krankenhaus, Tankstelle, Polizei, Einkaufsstraße), über dem ersten Haus oder hoch über der ganzen Stadt |
| `seeshoplow`, `seedownlow` … (jedes Viertel mit `low` dahinter) | Steht an der Ecke des Blocks auf der Straße und schaut an den Fassaden entlang |
| `seecamp0`, `seecamp1` / `seeedge0` bis `seeedge3` | Schwebt über einem Lager im Umland / steht am Stadtrand auf einem Highway und schaut hinaus |
| `inhouse`, `seeloot` | Stellt dich ins erste Haus / zeigt die höchste Kiste darin |
| `lootrow` | Jede Kistenart mit Modellen in einer Reihe vor dir, alle Modelle nebeneinander (links voll, rechts durchsucht) |
| `gallery0`, `gallery1` … | Stellt die Static Meshes dieser Gruppe aus `-DHGallery=/Game/a/SM_A+/Game/b/SM_B\|/Game/c/SM_C` in einer Reihe vor dich (die vorige Gruppe verschwindet), um Modelle anzusehen, bevor sie in die Stadt kommen |
| `walk20`, `stairs20`, `roof20`, `look20` (beliebige Nummer) | Stellt dich ins Erdgeschoss des 20. begehbaren Gebäudes / vor die Tür seines Treppenhauses / auf sein Dach / schwebt draußen und schaut es an. Die Liste der Gebäude steht mit `-LogCmds="LogTemp Verbose"` im Log |
| `roamers` | Lässt die Zombies wie `live` in Ruhe und schreibt jede Sekunde ins Log, wie viele Streuner unterwegs sind, wie nah der nächste ist, wie viele dir näher als 22 m sind und wie viele auf dich zulaufen. Mit `god` stirbst du dabei nicht |
| `wave0`, `wave7`, `wavelog`, `autokill` | Letzte Stellung (`-DHWaves`): `wave0` hält die Wellen an und räumt die Arena leer (für Bilder), `wave7` startet sofort Welle 7. `wavelog` schreibt jede Sekunde Welle, Rest, Pause, Infizierte drinnen und draußen, Bretter je Bresche, Punkte und Gesundheit ins Log. `autokill` erledigt zweimal pro Sekunde den nächsten Infizierten im Umkreis von 9 m mit einem Treffer und einem Kill. In diesem Modus bleiben die Zombies immer da |
| `stand-1400_-1400_45`, `cam-4600_-4600_3000_0_0_0` | Stellt dich auf X, Y mit Blick in Richtung Yaw / lässt dich bei X, Y, Z schweben, den Blick auf den zweiten Punkt |
| `powerup0` … `powerup4` | Letzte Stellung: das Power-up (0 Ammo Cache, 1 Killshot, 2 Double Score, 3 Shockwave, 4 Board Up) 2,5 m vor dir auf den Boden, mit `fwd250` danach läufst du hinein. `wavelog` zeigt dazu das mittlere Tempo der Infizierten (`pace`, cm/s) und die Restzeit von Killshot und Double Score |
| `killothers`, `killall`, `again` | Letzte Stellung zu zweit: Die anderen Spieler fallen / alle fallen (Überrannt) / der Knopf *Nochmal* auf dem Endbildschirm (der Host nimmt alle mit, ein Client wartet). Nach dem Neustart läuft `-DHSeq` beim nächsten Schritt weiter. Test mit Host (`/Engine/Maps/Entry?listen?nomenu?waves`) und Client (`127.0.0.1`) auf einem PC |
| `gunarc`, `guncoach`, `gunhc50`, `gunbr3`, `gunshredder`, `gunm870`, `gunm45`, `gunlmg` | Letzte Stellung: gibt dir die Waffe, als hättest du sie an der Wand gekauft (in die Hand, Munition voll), das Log nennt das Magazin |
| `shoot`, `shoot3`, `shootd54` (beliebige Zahl), `aimnear` | Ein Schuss / drei Schuss im Sekundenabstand / ein Schuss nach 5,4 s (Zehntelsekunden, für ein Bild mitten im Schuss), das Log nennt den Rest im Magazin. `aimnear` zielt auf die Brust des nächsten Infizierten; da es vor dem Spawn von `zoo` läuft, gehört es in den Schritt danach (z. B. `gunarc,zoo,near>a;aimnear,shootd54>b`) |
| `mappage` | Öffnet im Hauptmenü die Seite *KARTE WAEHLEN* |
| `camppage` | Öffnet im Hauptmenü die Kampagnen-Seite |
| `cover`, `cfront`, `croute40`, `cgate`, `cend`, `cradio` | Kampagne: hoch über dem Weg mit Blick nach unten / 6 m vor dem Start-Schutzraum mit Blick auf die Tür / auf dem Weg bei 40 % / vor dem Alarmtor / im End-Schutzraum mit Blick auf die Tür / vor dem Funkgerät |
| `cuse`, `cusedoor`, `clog` | Kampagne: benutzt die nächste Station (Tür, Tor, Funkgerät, Kiste) / die nächste Schutzraum-Tür / schreibt jede Sekunde Abschnitt, Weg, Infizierte und Gesundheit ins Log (`DHTest camp:`) |
| `cnext`, `cwipe`, `cskip`, `cmob`, `cnoend`, `czap` | Kampagne: Kapitel geschafft / alle gefallen / Alarm oder Warten auf die Rettung sofort vorbei / eine Horde / nichts beendet das Kapitel (für Bilder) / alle Infizierten weg, der Director hört auf |
| `downme`, `crevive`, `crescue`, `cwatch` | Kampagne: du gehst zu Boden / du hilfst dem nächsten Mitspieler am Boden auf / alle in den Kreis der Rettung / 15 m davor mit Blick auf die Landestelle. Zu zweit testen: Host mit `/Engine/Maps/Entry?listen?nomenu?campaign=0?chapter=0`, Client mit `127.0.0.1` |
| `opengates`, `opengate0`, `use`, `repair`, `boardsoff` | Öffnet alle Tore der Arena / nur das erste / benutzt die nächste Station (kauft, wenn die Punkte reichen; `cash` gibt 5000) / reißt an der nächsten Bresche ein Brett ab und nagelt es wieder an / reißt alle Bretter ab |
| `turn90`, `tilt-20`, `fwd300`, `lift280`, `run25` | Nach dem Teleport: dreht die Kamera um 90°, neigt sie, versetzt dich 3 m nach vorne oder 2,8 m nach oben, läuft 2,5 s geradeaus (z. B. eine Treppe hoch) |
| `kit`, `invscreen`, `mapscreen` | Viele Items aller Arten ins Inventar / öffnet das Inventar / öffnet die Karte |
| `base`, `basetest`, `open` | Baut eine ganze Basis vor dir (Wände, Tür, Fenster, Treppe, Bett, Truhe, Lagerfeuer, Werkbank, Generator mit Benzin, Solar, Windrad, Batterie, Laternen, Beete in allen Stufen, Sprinkler, Fallen). `basetest` stellt dazu eingefrorene Zombies vor die Fallen und schreibt Türtest, Stromnetz, Beete und Opfer ins Log. `open` öffnet die Tür |
| `craftscreen`, `chestscreen`, `closescreen` | Öffnet das Crafting / die nächste Truhe / schließt die Seite |
| `hour13`, `rain80`, `right140` (beliebige Zahl) | Stellt die Uhrzeit / den Regen in Prozent / versetzt dich 1,4 m nach rechts |
| `wclear`, `wcloudy`, `wrain`, `wstorm`, `wfog` | Stellt das Wetter sofort um. In Testläufen bleibt es sonst klar. Mit `-ExecCmds="dh.RainMask 0"` fällt der Regen auch unter Dächern (zum Vergleich) |

Beispiel: `-DHTest=sniper,scope,ads`, `-DHTest=ak,reddot,night,live` oder `-DHTest=lmg,deploy,night,eventblood,day6`.

**Screenshot-Serien:** `-DHSeq="stairs20>treppe;roof20,turn180>dach"` führt die Specs nacheinander aus (je 7 s), speichert nach jeder ein Bild unter `Saved/Screenshots/<Name>.png` und beendet das Spiel. Mit `-RenderOffScreen` läuft das ohne Fenster, also ohne Maus und Fokus zu belegen. Testläufe speichern keinen Spielstand. Mit `-DHSaveTest` speichert die Spec `savenow` doch (`lootnear` plündert vorher die fünf nächsten Container). Ein zweiter Lauf mit der Map `/Engine/Maps/Entry?nomenu?continue` lädt den Spielstand. `mainmenu` öffnet das Hauptmenü, ohne das Spiel anzuhalten, `pausemenu` das Pausemenü, `loadingscreen` zeigt den Ladebildschirm im Spiel.

Ohne Controller testest du die Gamepad-Steuerung mit zwei Startparametern. `-gamepad` bleibt fest im Gamepad-Modus (HUD-Tasten, Fokusrahmen). Mit `-padkeys` (nur Development) spielt der Nummernblock Gamepad: 8/2/4/6 Steuerkreuz, 5 A, 0 B, 1 X, 3 Y, 7 LB, 9 RB, + RT, − LT, * Start, / View.

## Waffen-Werkbank

In der Stadt stehen Werkbänke mit einer Arbeitslampe: eine in der Militärbasis in der Mitte, eine an der Tankstelle und weitere im Industriegebiet, auf Baustellen und vereinzelt in Hinterhöfen. Mit **F** öffnest du den Waffen-Editor für die Waffe in deiner Hand. Die Waffe wird dann seitlich vor dir gezeigt, und jede Auswahl siehst du sofort als Vorschau daran.

| Teil | Optionen | Wirkung | Kosten |
|---|---|---|---|
| Upgrade | Mk II, Mk III, Mk IV | Je Stufe +20 % Schaden, ab Mk III +20 % Magazin, Mk IV +10 % Feuerrate. Nicht rückgängig zu machen | 6 Schrott + 1 Holz / 18 + 3 / 38 + 7 |
| Optic | Red Dot, Prism 2.5x (nicht auf Pistolen und der SMG-11), Sniper Scope (nur M4, R700, KA-5C, KA-5C GL, KA Val, Mk11 DMR) | Bessere ADS-Genauigkeit und mehr Zoom, größere Optiken zielen langsamer | 3 / 5 / 8 Schrott |
| Muzzle | Suppressor | Zombies hören dich nur aus einem Drittel der Entfernung, kein Mündungsfeuer, −8 % Schaden | 6 Schrott |
| Underbarrel | Laser | Hipfire-Streuung −40 % | 4 Schrott |
| Magazine | Extended Mag | +50 % Magazin, etwas langsameres Nachladen | 4 Schrott, 1 Holz |
| Paint | Gold, Rust Red, Blackout | Nur Optik | 1 Schrott |

Ausbauen kostet nichts (außer beim Upgrade: Das bleibt). Beim Wechsel auf ein höheres Upgrade zahlst du nur die Differenz. Rechts siehst du die Werte vorher und nachher, grün heißt besser, rot schlechter. Anbauteile gehören zur Waffe: Wirfst du sie weg (Tod, Tausch mit **T**), sind sie verloren. Im Editor bist du wehrlos, also pass auf Zombies auf.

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

Die anderen Spieler siehst du mit ihrer Waffe in der Hand: Sie stehen, zielen, joggen in alle vier Richtungen, schießen und laden nach, mit den Gewehr-Animationen der Banditen. Jede Waffe wird beim Wechseln so gedreht, dass ihr Lauf wie beim Banditen-Gewehr nach vorn zeigt (gemessen an ihrem Mündungs-Socket). Jeder Spieler trägt eine eigene Kleidungsfarbe aus `Player Tints` (nach Spieler-ID, also für alle gleich), die Banditen bleiben erdfarben.

## Bauen: EXE und APK

### Voraussetzungen
1. **Unreal Engine 5.8** (Epic Games Launcher) mit **Visual Studio 2022** (Workload „Spieleentwicklung mit C++“).
2. Für Android:
   - Im **Epic Games Launcher** bei UE 5.8 unter *Optionen → Zielplattformen* **Android** installieren. Ohne diese Option fehlt `Engine\Binaries\Android` und der Build bricht ab.
   - **Android Studio** mit SDK (Plattform android-36, Build-Tools 36.1.0), dazu **NDK 27.2.12479018**, **CMake 3.22.1** und JDK 17. Am einfachsten geht das mit `Engine\Extras\Android\SetupAndroid.bat`. Das braucht die *Android SDK Command-line Tools* aus dem SDK Manager von Android Studio. Es setzt `ANDROID_HOME`, `NDKROOT` und `NDK_ROOT`.
   - Die Android-SDK-Lizenz einmal akzeptieren, im Editor unter *Projekteinstellungen → Android → Accept SDK License*.

### Im Editor
Rechtsklick auf `DeadHour.uproject` → *Generate Visual Studio project files*. Danach öffnen und kompilieren. Gepackt wird über *Plattformen → Windows / Android → Projekt packen*.

### Per Skript
```bat
Scripts\BuildWindows.bat "C:\Program Files\Epic Games\UE_5.8"
```
Das legt `Build\Packaged\Windows\DeadHour.exe` an (rund 1,8 GB mit allen Daten).
```bat
Scripts\BuildAndroid.bat "C:\Program Files\Epic Games\UE_5.8"
```
Das legt `Build\Packaged\Android\DeadHour-Android-Shipping-arm64.apk` an, dazu `Install_DeadHour-Android-Shipping-arm64.bat` zum Installieren per adb. Die APK enthält alle Daten (`bPackageDataInsideApk`, rund 340 MB) und läuft ab Android 8 (API 26) mit Vulkan oder OpenGL ES 3.1. Installieren kannst du sie per USB oder WLAN-Debugging mit `adb install -r Build\Packaged\Android\DeadHour-Android-Shipping-arm64.apk`. Das AndroidFileServer-Plugin ist abgeschaltet: Die Daten stecken in der APK, und sein Hilfsprojekt bricht in der Launcher-Version von 5.8 den Shipping-Build ab. Auf dem Handy sind Menüs und HUD größer (`Config/Android/AndroidEngine.ini`, `ApplicationScale`), und es sind weniger Zombies unterwegs (höchstens 60 gleichzeitig, tagsüber 9 pro Spieler). Die Fab-Packs liefern 4K-Texturen. Für Android schneidet der Cook alles über 1024 px ab (den Himmel über 2048, siehe `Config/DefaultDeviceProfiles.ini`). Das spart APK-Größe und Grafikspeicher. Das Engine-Plugin NNEDenoiser ist abgeschaltet: Es brachte 98 MB KI-Modelle für den Pathtracer mit, die das Spiel nicht nutzt.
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
   Das Skript kopiert Mannequin und Fahrzeuge aus den Engine-Templates, dazu die Fab-Packs aus dem Vault-Cache des Launchers. Danach erzeugt es mit `Scripts/GenerateSounds.py` die Stimmen (braucht ein normales Python mit numpy) und führt `Scripts/SetupAssets.py` aus, das die Zombie-Montagen anlegt, die Stimmen importiert und die Material-Flags für instanzierte Gebäude setzt.
2. **Zuweisen:** *Bearbeiten → Projekteinstellungen → Game → **Dead Hour Assets***:

| Bereich | Feld | Was du auswählst |
|---|---|---|
| Player | `Player Mesh`, `Player Anim Class` | Skeletal Mesh und Animation Blueprint deines Charakters (z. B. Mannequin `ABP_Manny`) |
| Player | `Player Rifle Anims`, `Player Tints` | Andere Spieler mit den Gewehr-Animationen der Banditen statt `Player Anim Class` (der Körper braucht das Banditen-Skelett, die Waffe sitzt an `Hand Socket`), Kleidungsfarben der Spieler |
| Player | `Player Mesh Transform` | Standard Z −92 und Yaw −90 passen für Mannequin-Skelette |
| Player | `Hand Socket`, `Head Bone` | Knochen für die Waffe (`hand_r`) und für die Kopf-Hitbox (`head`) |
| Player | `First Person Arms`, `First Person Arms Transform`, `First Person Weapon Bone`, `First Person Hidden Bones` | Skelett für die Arme in der Ich-Perspektive, seine Lage zur Kamera, der Knochen, an dem die Waffe hängt, und Knochen, die ausgeblendet werden (Kopf, Beine) |
| Weapons | `Weapons` → `FP Anim Prefix`, `FP Grip Rotation`, `FP Grip Offset` | Animations-Set der Arme und Griff der Waffe am Knochen (leer = Waffe ohne Arme) |
| Weapons | `Weapons` → `Aim Socket`, `Aim Eye Distance` | Socket für Kimme und Korn und Abstand der Visierung zum Auge beim ADS |
| Player | `First Person Hip Offset`, `First Person Hip Rotation` | Hüfthaltung aller Waffen: Lage der Kimme gegenüber dem ADS (X vor, Y rechts, Z hoch, cm) und Drehung/Neigung der Waffe |
| Weapons | `Weapons` → `FP Hip Offset`, `FP Hip Rotation` | Feinkorrektur der Hüfthaltung für eine Waffe (wird zu den globalen Werten addiert) |
| Weapons | `Weapons` → `Muzzle Flash FX`, `Shell Eject FX` (+ Sockets) | Niagara-Effekte für Mündungsfeuer und Hülsenauswurf |
| Weapons | `Impact FX`, `Flesh Impact FX`, `Impact Sound` | Einschläge in Wände und in Körper |
| Blood | `Blood Hit FX`, `Blood Splat Decals`, `Blood Pool Decals`, `Scorch Decal`, `Bullet Hole Decals` | Blutspritzer bei Körpertreffern (Cascade, hat Vorrang vor `Flesh Impact FX`), Spritzer an Wand und Boden, Lachen unter Leichen und Stümpfen, Brandfleck nach Granaten, Einschusslöcher |
| Blood | `Flesh Hit Sound`, `Headshot Sound`, `Body Fall Sounds`, `Gib Sounds` | Treffer in Fleisch, Kopfschuss (nur für den Schützen), Aufprall einer Leiche, abgerissene Körperteile. Aus Listen wird zufällig gewählt |
| Sounds | `Footstep Sounds`, `Shell Sound`, `Shotgun Shell Sound` | Schritte (zufällig aus der Liste), fallende Hülsen und Schrotpatronen |
| Sounds | `Day Ambience`, `Breeze Ambience`, `Night Ambience`, `Ambient One Shots` | Schleifen für Tag (Vögel), leichte Brise und Nacht, dazu Einzelgeräusche in der Umgebung (nachts kommen ferne `Zombie Growls` dazu) |
| UI | `Menu Music`, `Menu Click Sound` | Musik im Hauptmenü und Klick-Sound der Buttons |
| Weapons | `Weapons` → Eintrag pro Waffe (Rifle, SMG, …) | Static oder Skeletal Mesh, Position in der Hand, `Muzzle Socket`, Schuss- und Nachlade-Sound |
| Weapons | `Weapons` → `Gun Fire Anim` | Animation auf dem Skelett der Waffe bei jedem Schuss (Verschluss, Pumpe) |
| Throwables | `Molotov Mesh`, `Flashbang Mesh`, `Smoke Grenade Mesh`, die drei Sounds, `Smoke FX` | Modelle der Wurfwaffen, Glas, Blitz und Zischen, Partikel der Rauchwolke |
| Melee | `Melee Weapons` → Eintrag pro Waffe (Knife, FireAxe, …) | Static Mesh, `Grip Rotation` und `Grip Offset` an `First Person Weapon Bone`, `Scale` |
| Melee | `Melee Swing Anim`, `Melee Idle Anim`, `Melee Swing Start` / `End`, `Melee Swing Sound`, `Melee Hit Sound` | Additiver Schlag über einer Grundpose, welcher Teil davon läuft, Schwung- und Treffer-Sound |
| Weapons | `Hit Marker Sound`, `Kill Confirm Sound` | Hitmarker-„Tick“ und Kill-Sound |
| Weather | `Rain FX`, `Heavy Rain FX`, `Storm Rain FX` | Regen nah mit Spritzern (Parameter `SplashDensity`), Regenvorhang weiter weg (`RainDensity`, `RainVelocity`, `RainColor`), Nebelschwaden (`MistDensity`, `MistVelocity`) |
| Weather | `Rain Depth Target`, `Rain Parameters` | Render Target und Parameter-Collection der Regen-Maske (Aufbau wie in EasySky V2) |
| Weather | `Sky Dome`, `Sky Dome Material` | Himmelskugel mit Sternen und Mond (`SkySphere` mit `SkyAtmosphere_Mat`) |
| Weather | `Cloud Material`, `Rain Sound`, `Wind Sound`, `Thunder Sounds`, `Distant Thunder Sound` | Volumenwolken (nicht auf Handys und bei niedrigen Effekten), Regen- und Wind-Schleife, nahe und ferne Donner |
| Looters | `Looter`, `Looter Bodies`, `Looter Attacks`, `Looter Weapons`, `Looter Search`, `Looter Search High`, `Looter Hit Sound` | Plünderer wie die NPCs unten (Idle und Combat: Haltung mit Waffe, IdleAlt: Hocken am Feuer), Körper zur Auswahl, Hiebe, Waffen in der Hand (Mesh, Socket, Versatz und das Item, das manchmal liegen bleibt), Durchsuchen am Boden und im Stehen, Treffer-Sound |
| NPC | `Deer`, `Bandit` | Modell und Platz in der Kapsel, `Gear` (Slots mit Auswahl und Chance), `Tints` (Farbe über den Material-Parameter `Tint`), `Gun` an `Hand Socket`, `Horns` an `Horns Socket` (Hirschbulle), Animationen für Stehen, Grasen, Zielen, Gehen, Laufen, Sprint, Seitwärts, Angriff, Nachladen und Treffer mit den Geschwindigkeiten, bei denen die Füße nicht rutschen, Schuss- und Ruf-Sound, Mündungsfeuer |
| Zombies | `Zombie Meshes` (mehrere möglich), `Zombie Anim Class` | Zombie-Modelle und ihr Animation Blueprint, jeder Zombie bekommt zufällig eines davon |
| Weapons | `Mod Visuals`, `Weapon Skins`, `Craft Sound` | Modelle der Anbauteile (Mesh und Socket an der Waffe), Lackierungen 1–3 (ersetzen Material-Slot 0), Werkbank-Sound |
| Zombies | `Zombie Attack Montage`, `Horde Start Sound` | Angriffsanimation, Sirene zur Horde |
| Zombies | `Zombie Growls`, `Zombie Chase Growls`, `Zombie Attack Voices`, `Zombie Pain Sounds`, `Zombie Death Sounds` | Stimmen (Listen, zufällig gewählt, die Tonhöhe setzt das Spiel je Typ): Stöhnen, Knurren auf der Jagd, Angriff, Treffer, Tod |
| Zombies | `Zombie Screams`, `Boss Roars`, `Matriarch Shrieks`, `Spitter Sounds`, `Zombie Attack Sound`, `Zombie Step Sounds` | Ruf von Screamer, Behemoth und Matriarchin, Würgen des Spitters, Luftzug eines Hiebs, Schritte (ohne Eintrag die `Footstep Sounds`) |
| Sounds | `Player Hurt Sounds`, `Heartbeat Sound`, `Breath Sounds` | Dein Überlebender: Schmerz, Herzschlag bei wenig Leben, Keuchen ohne Ausdauer |
| Sounds | `Eat Sound`, `Drink Sound`, `Medical Sound`, `Drop Sound`, `Attach Sound`, `Detach Sound`, `Harvest Sound`, `Land Sound`, `Dry Fire Sound`, `Equip Sound`, `Aim In Sound`, `Aim Out Sound` | Essen, Trinken, Verbinden, Tasche ablegen, Anbauteil an- und abbauen, Ernten, Landen, leeres Magazin, Waffe ziehen, Visier heben und senken |
| Zombies | `Zombie Tint Parameter`, `Zombie Tints` | Farbe für menschliche Modelle, damit sie infiziert aussehen (Mannequin: `Paint Tint`) |
| Gore Zombie | `Gore Zombie Mesh`, `Gore Zombie Shirt`, `Gore Zombie Anim Class`, `Gore Zombie Transform` | Zombie, der sich zerlegen lässt. Ist er gesetzt, tragen ihn alle Zombies statt `Zombie Meshes`. Das Shirt trägt etwa jeder zweite |
| Gore Zombie | `Gore Zombie Torso`, `Gore Zombie Limbs` | Rumpf und 13 Körperteile auf demselben Skelett (Kopf; linker Oberarm, Unterarm, Hand; rechter Oberarm, Unterarm, Hand; linker Oberschenkel, Unterschenkel, Fuß; rechts genauso). Bis zum ersten Treffer, der etwas abreißt, ist der Zombie ein einziges Mesh |
| Gore Zombie | `Gore Zombie Skins`, `Gore Zombie Clothes`, `Gore Zombie Skin Slot`, `Gore Zombie Clothes Slot` | Material-Varianten, je Zombie eine pro Slot |
| Gore Zombie | `Gore Zombie Attack Montage`, `Gore Zombie Scream Montage`, `Gore Zombie Anim Speed`, `Gore FX` | Angriff, Schrei des Screamers, Höchstgeschwindigkeit der Lauf-Animation (schnellere und größere Zombies spielen sie schneller oder langsamer ab), Blut am Stumpf |
| World | `Building Meshes`, `Car Meshes` | Hochhaus-Modelle (ungenutzt, seit alle Gebäude begehbar sind) und Autowracks als einzelne Meshes (nur ohne `Car Blueprints`, ab Werk leer) |
| World | `Prop Meshes` | Requisiten in Originalgröße pro Typ (Lagerhalle, Container, Kran, Gerüst, Laternenkopf, Mülleimer, Busch, Fässer …). Fehlt ein Eintrag, steht dort ein eingefärbter Quader |
| World | `Prop Variants` | Weitere Modelle pro Requisiten-Typ, jedes Exemplar nimmt eines davon (nach seinem Ort). Die Deko-Typen (Ladenschild, Vordach, Lüftung, Fallrohr, Kabel, Müll, Zaun, Hütte, Wachturm, Hochhaus, Berg …) gibt es nur mit Modell, ohne Eintrag fehlen sie einfach |
| World | `Container Models` | Modelle pro Kistenart, beim Spawnen wird eines ausgewürfelt: `Mesh`, `Empty` (offen, wenn durchsucht; leer = das Modell sinkt ein Stück ein) und `Footprint` (Grundfläche in cm, die Kollision passt sich an). Haben Vorrang vor `Container Meshes` |
| World | `House Blueprints` | Begehbare Häuser: Blueprints aus Static-Mesh-Teilen, Box-Komponenten gelten als Treppenrampen. Die Stadt zeichnet die Teile instanziert, Türblätter lässt sie weg. Leer = Häuser aus den Bauteilen |
| World | `Building Styles` | Bauteile der begehbaren Gebäude pro Stil (0 Stein, 1 Holz, 2 Metall, 3 Rohbau): Wand, Fensterrahmen, Türrahmen, Brüstung, Bodenplatte, je 350 cm breit und 280 cm hoch, Pivot in der Mitte. Fehlt ein Teil, steht dort ein eingefärbter Quader |
| World | `Car Blueprints` | Autowracks aus Fahrzeug-Blueprints (Static-Mesh-Teile, auch von Eltern-Blueprints und überschriebenen Komponenten). Haben Vorrang vor `Car Meshes` |
| World | `Container Meshes`, `Build Piece Meshes` | Modelle für Kisten, Müllcontainer usw. und für Barrikaden, Wände, Spikes und Sandsäcke |
| World | `Workbench Mesh` | Modell der Werkbank (leer = Platzhalter-Tisch mit Schraubstock und Werkzeugwand) |
| World | `Turret Gun Mesh`, `Turret Ammo Mesh`, `Turret Fire Sound`, `Deploy Sound`, `Explosive Barrel Mesh` | MG und Munitionskiste des Geschützturms, sein Schuss-Sound, Sound beim Aufstellen, Modell der explosiven Fässer |
| Base | `Door Leaf Mesh`, `Turbine Blades Mesh`, `Sprinkler Head Mesh`, `Lamp Head Mesh` | Bewegliche Teile: Türblatt (dreht sich um die Angel), Rotor des Windrads, Kopf des Sprinklers, Laternenkopf |
| Base | `Crop Meshes` | Pro Pflanze vier Modelle für die Wachstumsstufen (Keimling bis reif) |
| Base | `Fire Material`, `Generator Sound`, `Fire Sound`, `Build Sound`, `Shock FX` | Flammen von Lagerfeuer, Flammenfalle und brennenden Zombies, Geräusche von Generator, Feuer und Bauen, Funken des Elektrozauns |

**Aktuell eingestellt** (in `Config/DefaultGame.ini`). Fehlen die Assets, etwa nach einem frischen Klon, zeigt das Spiel einfach Platzhalter:

| Was | Asset | Herkunft |
|---|---|---|
| Spieler | `SKM_Manny_Simple`, `SKM_Quinn_Simple` mit `ABP_Unarmed` | UE-5.8-Mannequin (`/Game/Characters`, aus `Engine/Templates/TemplateResources`) |
| Zombies | `SK_BigZombie` mit `ABP_BigZombie`, Shirt, Körperteile aus `Mesh/BodyParts`, je vier Haut- und Kleidungsmaterialien | Big Zombie (`/Game/BigZombie`) |
| Schlanke Infizierte | `SKM_Manny` (als `SKM_Bandit_DH`) und `SKM_Quinn_Simple`, Zombie-Idles, `A_Walk_Fwd_Zombie_01`, `A_Jog_Fwd_Hands`, `A_Sprint_Fwd_Hands`, `A_Zombie_Attack_01/02`, `A_Hit_React_1/2`, Ausrüstung der Banditen | Smart AI, UE-Mannequin, Survival Game Kit V2 (`/Game/DeadHour/Infected`, angelegt von `Scripts/SetupAssets.py`) |
| Zombie-Angriff | `AM_BigZombie_Attack` (aus `Zombie_Attack_TwoArms_01`), `AM_BigZombie_Scream` (aus `Zombie_Scream`) | `/Game/DeadHour/Anims`, angelegt von `Scripts/SetupAssets.py` |
| First-Person-Arme | `SKM_Manny` mit den FPP-Sets AR, SMG, Shotgun, Pistol, Rifle | FPS Multiplayer Template 6 (`/Game/FPS/Demo`, `/Game/FPS/Animations/FPP`), die Arme von `Scripts/SetupAssets.py` (Schritt 9d) nach `/Game/DeadHour/Player` kopiert |
| Effekte | Mündungsfeuer, Hülsen, `NS_ImpactConcrete`, `SC_BulletImpact_05`, Menümusik `Starter_Music01` | FPS Multiplayer Template 6 |
| Waffen | AssaultRifle, SMG, Shotgun, Pistol, Mk11 (Sniper) mit MetaSound-Schüssen und Magazin-Sounds | FPS Multiplayer Template 6 (`/Game/FPS`) |
| Waffen | KA5c (KA-5C), KA5c_G203 (KA-5C GL), KA Val, SMG90 (SMG-90, mit eingebautem Red Dot), SMG11, Shot12 (Shot-12), Shot12_Folded (Shot-12 Slug), 1911 (M45A1) | FPS Weapon Pack Vol 2 (`/Game/FPSWeaponPackVol2/Weapons`) |
| Granaten / Effekte | `SM_FragGrenade`, `NS_Grenade_Explosion`, Wurf-, Abprall- und Explosions-Sounds, `SC_PickUp_Cue` | FPS Multiplayer Template 6 |
| Molotow, Blend- und Rauchgranate | Meshes, Glas-, Blitz- und Zisch-Sounds, `NS_Smoke` | Bomb Pack (`/Game/BombPack`), die Meshes von `Scripts/SetupAssets.py` (Schritt 9c) nach `/Game/DeadHour/Throw` kopiert, der Molotow dabei von 140 000 auf rund 11 000 Dreiecke reduziert |
| Nahkampfwaffen | `SM_Knife`, `SM_Axe` / `SM_Pickaxe_01`, `SM_Forge_Hammer_01` | Survival Game Kit V2 |
| Nahkampf-Animation | `A_FPP_Knife_Idle` als Grundpose, `A_FPP_Knife_Melee` additiv darüber, `SC_Melee` | FPS Multiplayer Template 6 (`/Game/FPS/Animations/FPP/Knife`) |
| Gebäude | `SM_Wall_*`, `SM_WindowFrame_*`, `SM_DoorFrame_*`, `SM_ShortWall_*`, `SM_Floor_*` in Stein, Holz und Metall | Survival Game Kit V2 (`/Game/SurvivalGameKitV2/Meshes/Static/*BuildParts`), von `Scripts/SetupAssets.py` (Schritt 9b) nach `/Game/DeadHour/Kit` kopiert |
| Möbel | Bett, Truhe, Kühlbox, Werkbank / Stuhl, Wandregal (zu Regalen gestapelt) / Klimagerät, Sonnenschirm / RPG-Kiste | Survival Game Kit V2 / FPS Multiplayer Template 6 / Procedural Building Generator / Ammo and Bullets Pack |
| Häuser | `BP_Building_01` bis `_03` (begehbar, zwei Etagen) | FPS Multiplayer Template 6 (`/Game/FPS/Environment/Meshes/Building_0x`) |
| Requisiten | Warehouse, Container_3, Jersey_Barrier_1, Crane, Scaffold_03, ConcreteMixer, CableRoll, PalletPile, Planks, WatterTank, Antenna, ElectircBox, TrashCan, Tyre, Bush, Lights_04, FlagStand, BigBox, Box, Barrel, PlasticBarrel, DestroyedBarrel, Couch, JerryCan, Missile | FPS Multiplayer Template 6 |
| Container / Bauteile | LargeBox, Dumpster, Medkit, AmmoBox / Container (Metallwand), Jersey Barrier (Sandsäcke), Claymore | FPS Multiplayer Template 6 |
| Geschützturm / Fässer | `SKM_MachineGun_03` auf einem Dreibein mit `SM_Ammo_Box`, `SM_ExplosiveBarrel`, Claymore-Sound | FPS Multiplayer Template 6 |
| M249 LMG | MachineGun mit FPP-Set MG | FPS Multiplayer Template 6 (`/Game/FPS/Animations/FPP/MG`) |
| M4A4, M1982 | `SK_M4A4`, `SK_M1982` mit `A_Fire_M4A4` / `A_Fire_M1982` (Verschluss, Pumpe), Nachlade-Sound `SC_M1982Reload`, Arme mit den FPP-Sets AR und Shotgun | Survival Game Kit V2, von `Scripts/SetupAssets.py` nach `/Game/DeadHour/Weapons` kopiert (mit Sockets), damit nur diese zwei Waffen gekocht werden |
| Anbauteile / Lackierungen | RedDot, PrismScope, SniperScope, Suppressor, Laser / MI_Skin_01–03 | FPS Multiplayer Template 6 |
| Hirsche | `SKM_Deer`, `SM_Deer_Horns_01`, Idle, Grasen, Gehen, Trab, Galopp, Angriff, Treffer (Wurzel festgehalten) | Smart AI, von `Scripts/SetupAssets.py` nach `/Game/DeadHour/NPC` kopiert, die 4K-Texturen auf 1024 begrenzt |
| Banditen | `SKM_Manny` mit Gewehr-Animationen (Idle, Zielen, Joggen in vier Richtungen, Schuss, Nachladen, zwei Treffer) / Riot-Helm, G4- und Mega-Rucksack, Papp-Rüstung (Helm, Brust, Arme, Beine, Füße) | Smart AI / Survival Game Kit V2, kopiert nach `/Game/DeadHour/NPC`. Gesteuert werden sie von der eigenen C++-KI, weil die Behavior Trees des Packs ein Navmesh brauchen, das die generierte Stadt nicht hat |
| Rucksack (Beute) | `SM_G4Backpack_01` | Survival Game Kit V2 |
| Plünderer | `SKM_Manny` (als `SKM_Bandit_DH`), `SKM_Quinn_Simple`, `A_axe_Idle`, `A_axe_swing_1`–`3`, `A_walking_F_H`, `A_Running_F/B/L/R_H`, `A_Crouched_Idle_Held`, `A_grab_ground`, `A_grab_standing` / `SM_Axe`, `SM_Pickaxe_01`, Rucksäcke und Papp-Panzer der Banditen / `SC_Melee`, `SW_FoleyFlesh_Gib02` | Smart AI, UE-Mannequin, Basic Survival Anim (von `Scripts/SetupAssets.py` nach `/Game/DeadHour/NPC` kopiert, spielen über die Knochennamen auf den anderen UE5-Mannequins) / Survival Game Kit V2 / FPS Multiplayer Template 6 |
| Wetter | `PS_Rain`, `PS_HeavyRain`, `PS_RainWind` mit `Rain_Mat` und der Tiefenmaske, `VolumetricCloud_Inst`, `SkySphere` mit `SkyAtmosphere_Mat` (Sterne auf 2048 begrenzt), `RainLoop`, `WinterWind`, `Thunder01`–`06`, `ThunderLight01` | EasySky V2. Das Plugin bleibt aus, weil sein C++-Modul nur für Win64 gebaut ist. `Scripts/SetupAssets.py` kopiert die Dateien aus dem installierten Plugin (Fab → *Install to Engine*) nach `/Game/DeadHour/Weather/ESky`, ein CoreRedirect in `Config/DefaultEngine.ini` biegt die alten `/EasySkyV2/`-Pfade dorthin um, und jede Kopie wird neu gespeichert |
| Autowracks | `BP_BusinessSedan`, `BP_SUV`, `BP_BoxVan` (Karosserie, Räder, Scheiben) | Prop Vehicle Pack (`/Game/PropVehiclePack`) |
| Basis-Bauteile | Wände, Tür- und Fensterrahmen, Boden, Treppe, Türblatt, Lagerfeuer, Truhe, Bett, Laterne, Bau- und Feuer-Sounds | Survival Game Kit V2 |
| Strom | Generator (mit Sound), Solarzelle, Windrad mit Rotor, Batterie, Flammenfalle | Player Electricity System (`/Game/PlayerElectricitySystem`) |
| Farm | Kleines und großes Beet, Sprinkler, je vier Stufen für Mais, Tomaten, Kartoffeln, Beeren | Player Farming System (`/Game/PlayerFarmingSystem`) |
| Feuer | `M_DH_Fire` (zwei verschobene Lagen von `T_Fire_Tiled_D`, additiv) | angelegt von `Scripts/SetupAssets.py` in `/Game/DeadHour/FX` |
| Stadtoberflächen | `M_DH_Surface` mit `MI_DH_Ground`, `Park`, `Asphalt`, `Patch`, `Sidewalk`, `Concrete`, `Brick`, `Plaster`, `Hospital`, `Facade`, `Military`, `PaintRed`, `Floor` aus Gras-, Erd-, Beton-, Putz-, Ziegel-, Fliesen- und Gehwegplatten-Texturen | Brushify, Procedural Building Generator, Prop Vehicle Pack; angelegt von `Scripts/SetupAssets.py` (Schritt 11) in `/Game/DeadHour/Surfaces`, die Texturen auf 1024 begrenzt |
| Blut | `P_DH_BloodHit` (aus `P_blood_splash_02`), `M_DH_Decal` mit `MI_DH_BloodSplat`, `BloodSpray`, `BloodPool`, `Scorch` aus `T_DIS_Blood01`/`03` und `T_ExplosionDecal`, Einschussloch `M_DH_BulletHole` (aus `M_Decal_BulletHole`, abgedunkelt, damit es auf Asphalt nicht als heller Punkt erscheint) | FPS Multiplayer Template 6, EnGore Dismemberment System; angelegt von `Scripts/SetupAssets.py` (Schritt 12) in `/Game/DeadHour/FX`. Das EnGore-Plugin bleibt aus, das Skript kopiert die zwei Blut-Masken aus dem installierten Plugin (Fab → *Install to Engine*), alle Masken auf 1024 begrenzt |
| Blut-Sounds | `SC_BodyImpact_05`, `SC_HeadShot_Hit`, `SW_FoleyBody_Fall01`–`04`, `SW_FoleyFlesh_Gib01`–`06` | FPS Multiplayer Template 6 |
| Schritte und Hülsen | `SW_Footstep_Generic01`–`12`, `SC_AK_Bullet_Case_01`, `SC_Shotgun_Bullet_Shell` | FPS Multiplayer Template 6 |
| Stimmen und Signale | `Zombie_Moan_01`–`08`, `Zombie_Growl_01`–`06`, `Zombie_Attack_01`–`06`, `Zombie_Pain_01`–`06`, `Zombie_Death_01`–`06`, `Zombie_Scream_01`–`03`, `Boss_Roar_01`–`03`, `Matriarch_Shriek_01`–`03`, `Spitter_Hack_01`–`03`, `Horde_Siren`, `Player_Hurt_01`–`04`, `Player_Heartbeat`, `Player_Breath_01`–`02`, `UI_LevelUp`, `UI_KillConfirm` | Selbst erzeugt: `Scripts/GenerateSounds.py` synthetisiert sie (Stimmband-Impulse durch Formant-Filter, mit Rauheit, Gurgeln und Hall) nach `Saved/GeneratedAudio`, Schritt 14 von `Scripts/SetupAssets.py` importiert sie nach `/Game/DeadHour/Audio/Generated`. Echte Aufnahmen ersetzen sie über die Listen in den Einstellungen |
| Foley | `SC_Eat`, `SC_Drink`, `SC_DropItem`, `SC_Attachment`, `SC_Detach`, `SC_Harvest` / `SC_FoleyBody_BodyMove`, `SC_FoleyBody_HandSwipe_Cue`, `SC_Land_02`, `SW_AR_Dry_Fire_01`, `SW_AR_Equip`, `SC_ZoomIn_03`, `SC_ZoomOut_02` | Survival Game Kit V2 / FPS Multiplayer Template 6 |
| Geräuschkulisse | `Starter_Birds01` / `Wind_Breeze05`, `WindExterior02`, `MetalPanel_ThinRattle_01`–`06`, `MetalPanel_VibrateRattle_01`–`03` | FPS Multiplayer Template 6 / Procedural Building Generator, von `Scripts/SetupAssets.py` (Schritt 13) nach `/Game/DeadHour/Audio` kopiert |
| Stadt-Deko | Ladenschilder, Stoff-Vordächer, Kabel, Lüftungen, Fallrohr, Müll, Bretterwand, Dachgestell, Wellblechhütten (`SM_Slums_*`), Espe | Procedural Building Generator, von `Scripts/SetupAssets.py` nach `/Game/DeadHour/City` kopiert |
| Umland | Berge `S_Arctic_01`–`04`, Felsen `S_Cliff_Large_02`, Büsche `S_GenericBush_*` / Wachturm `SM_Tower`, Skyline `SM_Background_Building_01`, `SM_BackgroungBuilding_03`/`04` / Lagerfeuer, Pappkartons, kleine Felsen | Brushify (nach `/Game/DeadHour/City` kopiert, die Texturen auf 1024 begrenzt) / FPS Multiplayer Template 6 / Survival Game Kit V2 |
| Kisten-Modelle | `SM_LargeBox`, `SM_Box`, `SM_Chest_Closed`/`Open`, `SM_Cooler`, `SM_AmmoBox`, `SM_RPGBox_01`, `SM_Ammo_Box`, `SM_GrenadeBox1_01`, `SM_MegaBackpack_01`, `SM_G4Backpack_01`, `SM_TreasureBags02` | Survival Game Kit V2, FPS Multiplayer Template 6, Ammo and Bullets Pack (Granatenkiste nach `/Game/DeadHour/City` kopiert) |
| Büromöbel | `SM_Computer_`, `SM_Furniture_01` | FPS Multiplayer Template 6 |
| Platzhalter | Holzbarrikade, Stachelfalle, Rucksack, Kofferraum, Regentonne (Fass), Elektrozaun | Formen aus der Engine, es gibt keine passenden Assets |

Boden, Straßen, Gehwege, Parks und die Wände der Kastenhäuser tragen die Oberflächen aus `/Game/DeadHour/Surfaces`. Das Material projiziert seine Texturen in Weltkoordinaten (von oben auf Böden, von der Seite auf Wände), deshalb behalten auch gestreckte Würfel die echte Texturgröße. Eine zweite Textur wird über ein großes Rauschen eingemischt, eine Makro-Variation bricht sichtbare Wiederholungen. Welcher Stadtteil welche Oberfläche bekommt, steht unter `CitySurfaces` in `Config/DefaultGame.ini` (Teile ohne Eintrag behalten ihre einfarbige Tönung). `MaterialSwaps` tauscht das graue Prototyp-Gitter des FPS-Templates an Häusern, Türmen und der Skyline gegen Beton und Putz, die weißen Fassadenflächen der Skyline gegen Glas. Die Werte der Oberflächen (Kachelgröße, Mischung, Farbe, Rauheit) stehen in Schritt 11 von `Scripts/SetupAssets.py`. Ein erneuter Lauf übernimmt geänderte Werte in die bestehenden Instanzen.

Blutspritzer, Lachen und Brandflecken sind Decals mit einem gemeinsamen Material `M_DH_Decal`. Es schneidet die Form aus einer Graustufen-Maske (`Cutoff`, `Sharpness`) und färbt sie (`Color`, `Roughness`, `Specular`). Die Werte pro Decal stehen in Schritt 12 von `Scripts/SetupAssets.py`, auch hier übernimmt ein erneuter Lauf Änderungen. Der Blutspritzer des Templates läuft in einer Schleife, das Spiel stoppt ihn nach einer Viertelsekunde (am Stumpf nach 1,2 Sekunden).

Die Stadt zeichnet Gebäude, Requisiten und Hausteile als instanzierte Meshes. Deren Materialien brauchen dafür das Usage-Flag *Instanced Static Meshes*, das `Scripts/SetupAssets.py` in Schritt 2 für alle Modelle in `/Game/FPS/Environment/Meshes`, den Bauteilen und Möbeln des Survival Game Kit V2, dem Prop Vehicle Pack und den übrigen genutzten Ordnern setzt, nach Schritt 9 auch für die Kopien in `/Game/DeadHour/City` und `/Kit`. Fehlt das Flag, zeigt das gepackte Spiel das graue Standardmaterial (das Log meldet dann *missing usage flag InstancedStaticMeshes*). Engine-Materialien bleiben unangetastet: Hängt ein Kit-Modell an einem (Werkbank, Rucksäcke, Messer), bekommt seine Kopie eine eigene Kopie des Materials mit Flag.

Die Vol-2-Waffen haben keine Sockets für Visier, Mündung und Anbauteile. `Scripts/SetupAssets.py` legt sie in Schritt 3 an (über `UDHEditorLibrary::SetMeshSocket`, das Werte im Mesh-Raum in den gedrehten Wurzelknochen `b_gun_Root` umrechnet). Die Modelle zeigen entlang +Y.

Was leer bleibt, wird weiter als Platzhalter-Form gezeigt. Die Hitboxen bleiben unsichtbar erhalten, damit Headshots weiter funktionieren. Hat ein Modell ein Physics Asset, fällt es beim Tod als Ragdoll um.

Die Einstellungen werden in `Config/DefaultGame.ini` gespeichert, die du committen kannst. Die Assets sind nur per Config verknüpft, und Config-Pfaden folgt der Packer nicht. Deshalb trägt `Scripts/SetupAssets.py` (Schritt 14) jeden Asset-Pfad aus den Config-Dateien in die Liste `/Game/DeadHour/DH_CookList` ein. Sie liegt im immer gepackten Ordner `/Game/DeadHour`, und der Packer nimmt alles mit, worauf sie zeigt, samt Abhängigkeiten. Ganze Pack-Ordner kommen so nicht mehr in die APK. **Wenn du eine Einstellung auf ein Asset aus einem neuen Ort zeigst, lass das Skript danach noch einmal laufen**, sonst fehlt es im gepackten Spiel. Unter `DirectoriesToAlwaysCook` (Abschnitt `ProjectPackagingSettings`) stehen nur noch `/Game/DeadHour` und die FPP-Animationen, die das Spiel über Präfix und Namen lädt. Aus großen Packs, von denen nur wenige Modelle gebraucht werden, kopiert `Scripts/SetupAssets.py` diese Modelle nach `/Game/DeadHour` und die Config zeigt auf die Kopien (Survival Game Kit V2 nach `/Kit`, die Stadt-Deko nach `/City`, die Wurfwaffen des Bomb Packs nach `/Throw`, die Arme des FPS-Templates nach `/Player`). So landen die übrigen Modelle und ihre Texturen nicht in der APK. Nimm keine Ordner mit den Template-Blueprints auf (`/Game/FPS/Blueprints`, die Anim-Blueprints in `/Game/FPS/Animations/FPP`): Die lassen sich in UE 5.8 nicht mehr kompilieren und bringen das Packen zum Scheitern.

> ⚠️ **Lizenz:** Fab-/Marketplace-Assets dürfen im fertigen Spiel enthalten sein, aber **nicht roh in einem öffentlichen Repo** liegen. Deshalb steht `Content/` in `.gitignore`. Wenn du die Assets mitversionieren willst, stell das Repo auf **privat** und entferne die Zeile (große Dateien laufen dann über Git LFS).

## Code-Übersicht (`Source/DeadHour`)

| Datei | Inhalt |
|---|---|
| `DHGameMode` | 24h-Zyklus, Phasen, Wetter (Würfeln und Überblenden), Respawn, Spawn-Schutz, Kill-Feed |
| `DHCharacter` | FPS-Controller, Gunplay, Slide, Looten, Bauen, Tod mit Rucksack-Drop |
| `DHTypes` | Waffen-Tabelle (Schaden, RPM, Rückstoß, Spread …), Anbauteile (`GMods`, `ApplyMods`), Items, Bauteile |
| `DHSurvivalComponent` | Gesundheit, Hunger, Durst, Ausdauer, Blutung, Infektion |
| `DHSaveGame` | Spielstand des Solo-Laufs (Stadt, Uhr, Basis, Überlebender, Fortschritt), Weiterspielen im Hauptmenü |
| `DHInventoryComponent` | Inventar mit Stapeln |
| `DHLootContainer` | Kisten, Container, Kofferräume, Medizin- und Militärkisten mit Loot-Tabellen |
| `DHBuildable` | Barrikaden mit HP, Stachelfallen, Claymores und Geschütztürme. In `DHBuildableBase.cpp` stehen die Basis-Teile: Türen, Fenster, Treppen, Lagerfeuer, Truhe, Bett, das Stromnetz, Fallen und Beete |
| `DHFire` | Flammen aus gekreuzten Karten mit Flackern und Licht (Lagerfeuer, Flammenfalle, brennende Zombies) |
| `DHBarrel` | Explosive Fässer in der Stadt |
| `DHZombie` | Zehn Zombie-Arten mit Spezialfähigkeiten, Steering-KI ohne Navmesh, zerstört Barrikaden, Loot-Drops, Zerlegen (Trefferzonen pro Körperteil, Umbau auf Rumpf und Teile) |
| `DHNPC` | Hirsche, Hirschbullen, Banditen und Plünderer: Steering-KI ohne Navmesh, eigene Anim-Instanz (mischt Gangarten, Seitwärts-Laufen und Aktionen ohne Anim-Blueprint), Ragdoll, Beute |
| `DHEffects` | Blut (Spritzer, Decals, Lachen unter Leichen), Einschusslöcher, Brandflecken, zufällige Sounds aus Listen, Decal-Budget pro Plattform |
| `DHGib` | Abgerissene Körperteile: eingefrorene Pose, eine Physik-Box, höchstens 24 gleichzeitig |
| `DHHordeDirector` | Umherstreifende Zombies am Tag, die Mitternachtshorde mit Boss-Nächten und Nacht-Events, Lärm-System (Schüsse locken an), Hirschherden und Banditengruppen. In Letzte Stellung die Wellen und der Weg durch Breschen und offene Tore (`ArenaWaypoint`) |
| `DHPlayerState` | Geld, XP, Level, Perks, tägliche Aufträge, Punkte und Statistiken |
| `DHTrader` | Händler-Automat neben den Werkbänken und der tägliche Versorgungsabwurf (`ADHAirdrop`) |
| `DHProjectile`, `DHExplosion` | Granaten, Molotows, Blend- und Rauchgranaten, Säure-Spucke, Explosionen mit Flächenschaden und Kamerawackeln |
| `DHThrowables` | Was Wurfwaffen hinterlassen: Feuerfläche (`ADHFireArea`), Rauchwolke mit Sichtprüfung (`ADHSmokeCloud::BlocksSight`), Blitz (`ADHFlashBurst`) |
| `DHPickup` | Beute, die Zombies fallen lassen |
| `DHDamageTypes` | Schadensarten für Nahkampf und Explosionen |
| `DHEditorLibrary` | Editor-Helfer für Skripte, z. B. Sockets an Skeletal Meshes setzen |
| `DHCityGenerator` | Prozedurale Stadt aus instanzierten Meshes, für Letzte Stellung mit der Arena im mittleren Block (`BuildArena` wählt die Karte, `BuildArenaYard` / `Factory` / `OldTown` / `Bunker` legen Bereiche auf ein 16 × 16-Raster, `ArenaWalls` zieht die Mauern an den Grenzen, dazu Breschen, Tore und Stationen) |
| `DHArena` | Letzte Stellung: Stationen zum Kaufen (`ADHArenaStation`: Wandwaffe, Tor, Glückskiste, Stärkung, Schmiede) und die Breschen mit Brettern (`ADHArenaBreach`). In der Kampagne dieselbe Klasse als Waffentisch, Munitionsstapel, Kiste, Schutzraum-Tür, Alarmtor und Funkgerät |
| `DHCityCampaign.cpp` | Kampagne im Stadt-Generator: der Weg über die Kreuzungen (`BuildCampaign`), Schutzräume, Barrikaden, Alarmtor und Plätze der Stationen (`FCampaignLayout`) |
| `DHCampaignActors` | Das Fahrzeug der Rettung im Finale (`ADHRescueVehicle`: Hubschrauber oder Panzerwagen, mit dem Lichtkreis) |
| `DHEnvironment` | Sonne und Mond, Himmel, Nebel (bei der Horde rot), Stimmung der Nacht-Events, Wetter: Wolken, Regen mit Dach-Maske, Nebelschwaden, Blitz und Donner, Regen- und Wind-Geräusch |
| `DHHUD` | Canvas-HUD, Touch-Layout (Feuer-Cluster, Item-Leiste) und das Waffen-Editor-Panel. In `DHHUDScreens.cpp` stehen Inventar, Karte und Minimap |
| `DHWorkbench` | Werkbank (Platzhalter-Tisch oder eigenes Modell) |
| `DHAssetSettings` | Projekteinstellung „Dead Hour Assets“ für eigene Modelle, Animationen und Sounds |
| `DHFPAnimInstance` | Anim-Instanz der First-Person-Arme: mischt Idle, Laufen, Sprint, ADS, Schuss, Nachladen und Ziehen ohne Anim-Blueprint |
| `DHPlayerController` | Eingaben, Haupt- und Pausemenü, Host / Join, Test-Befehle (`DHBench`, `DHTest`) |
| `DHMenu` | Slate-Menüs (Haupt, Pause, Einstellungen, Beitreten, Perks, Händler, Game Over, Statistik), gespeicherte Einstellungen inklusive Grafik und Touch, Rekord |
| `DHStats` | Statistik über alle Spiele, die 19 Erfolge (Ziele, Fortschritt, Speichern) und die Startausrüstungen (Inhalt laut Menü, Freischalten) |

Die Werte für Waffen, Perks, Zombies und den Händler änderst du in `Source/DeadHour/Private/DHTypes.cpp` (`GWeapons`, `GPerks`, `GZombies`, `GShop`).

## Nächste Schritte
- Dedizierter Server und Matchmaking (EOS)
