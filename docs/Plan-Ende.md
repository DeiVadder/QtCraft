# Plan: Das Ende (Release 1.2.0)

Inhaltspaket für das Release **1.2.0**. Geplant im Gespräch mit dem Menschen am 2026-11-10, Stand des Codes 1.1.0 (`main` be0ee8d); noch nicht beauftragt. Etappen 90–94 waren beim Anlegen frei (88 und 89 tragen Qt 6.12, Linux und die Musik), die Entscheidungsnummern ab E-1160 ebenfalls; beim Beauftragen im Etappen-Plan und im Index neu prüfen.

## Festlegungen des Menschen (2026-11-10)

- **Release:** alles kommt zusammen als 1.2.0, keine Zwischen-Releases.
- **Umfang:** vollständig, gestaffelt wie der Nether: zuerst der Kern (Festung, Endauge, Endportal, Hauptinsel, Drache, Rückweg), dann äußere Inseln mit Endtransitportalen, Chorus, Purpur und Endstädten, dann Shulker und Elytren, dazu die Verweiltränke mit Drachenatem (offen seit 85.3).
- **Vorbild:** Mechanik, Rezepte und Zahlen wie im Vorbild; Wesen mit eigenem Namen und eigenem Aussehen, Werte und Verhalten vom Vorbild, je Wesen eine Liste alt/neu/Quelle (Regel der Wesen).
- **Festungen:** brauchen eine neue **Oberwelt-Generator-Version 4** (Version 3 ist mit 1.1.0 eingefroren). Neue Welten bekommen Festungen; alte Welten erst nach dem Generator-Umstieg aus Etappe 87 (`hard` oder `blend`), vorher führt aus ihnen kein Weg ins Ende. In Version 4 kommt auch der Fix der Flussdelta-Arme (Zeile 79.97).
- **Generator des Endes:** eigene Serie, Version 1, eingefroren mit 1.2.0.
- **Kein Start im Ende:** die Weltoption `startDimension` bietet das Ende nicht an.
- **Drache wie im Vorbild:** nach dem ersten Sieg mit vier Endkristallen auf dem Ausgangsportal wiederbelebbar; das Drachenei nur beim ersten Sieg; jeder Sieg öffnet ein Endtransitportal (höchstens 20).

## Was es schon gibt (Stand 1.1.0)

- **Dimensionen und Portale aus Daten** (Etappe 83): Himmel-Art `end`, Boden `void` mit Leere-Schaden, fester Ankunftspunkt mit erzeugter Plattform, Portal-Form „waagrechter Ring mit Einsätzen“, Verknüpfung `fixed`, Rückkehr `spawn`; die Testdimension „endartig“ in `test_dimensions` beweist die Formate.
- **Generator-Version je Dimension** (E-922 erweitert), Index der erzeugten Chunks (79.52), Generator-Umstieg `hard`/`blend` mit Vorab-Umwandlung (Etappe 87).
- **Schattenwandler** (`shadewalker`, Gegenstück des Vorbilds): Blick-Zorn, Teleport, weicht Geschossen aus, nimmt Wasserschaden, trägt Blöcke; **Schattenperle** (`shade_pearl`) als Wurf-Item mit Projektil.
- **Silberfischchen** und befallene Steinblöcke, Steinziegel-Familie (rissig, bemoost, gemeißelt): Bausteine der Festung.
- **Bossleiste** (86.1) allgemein, Flieger-Boss mit Schädel-Geschossen (Verkohlte Hydra), Spielregel `mobGriefing`.
- **Brauen** (85.2/85.3): Trank-Arten aus Daten, die Registry erzeugt Trink- und Wurftränke; getränkte Pfeile aus Wurftränken. Verweiltränke fehlen (warten auf Drachenatem).
- **Effekte** u. a. Sanfter Fall, Unsichtbarkeit; **Rucksack** (Etappe 68) mit Inhalt in den Item-Daten (Grundlage der Shulkerkiste).
- Zutaten: Lohenrute und -staub (`ember_rod`, `ember_dust`), Ghastträne (`wailer_tear`), Schwarzpulver, Papier, Glas, Obsidian, Grundgestein.
- **Erreichbarkeitsprüfung** `test_progression_reachability` (84.7a) mit Zielen als Daten.

## Was fehlt

- Festung im Oberwelt-Generator (Netz-Planer, Ringe), Endauge, Endportalrahmen und Endportal.
- Generator des Endes: Hauptinsel, Obsidiansäulen mit Kristallen, Ausgangsportal, äußere Inseln ab 1000 Blöcken mit eigenen Biomen.
- Drache als Boss mit Flugphasen, Kristall-Heilung, Atem und Wiederbelebung.
- Endtransitportal, Chorus-Pflanze, Purpur, Endstab, Endstein-Familie, Endstädte mit Schiffen.
- Shulker, Schwebe-Effekt, Shulkerkiste, Leere-Membran, Elytren mit Gleitflug, Feuerwerksrakete als Antrieb, Endertruhe.
- Musik, Klang, Partikel und Himmel des Endes; Abspann nach dem Sieg (eigener kurzer Text).

## Architektur

### Festung (Oberwelt-Version 4)

- Lage wie im Vorbild: 128 Festungen in 8 Ringen um den Ursprung (erster Ring 3 Festungen in 1280–2816 Blöcken), Winkel und Abstand aus dem Seed, auf Biome ohne Ozean verschoben. Erzeugung als eigener Generator neben Minenschacht und Netherfestung (`src/worldgen`), Netz-Planer nach deren Muster.
- Räume wie im Vorbild: Wendeltreppe am Einstieg, Korridore, Kreuzungen, Kerker, Brunnenraum, Bibliothek (ein- und zweistöckig), Lagerraum, Portalraum mit Lavabecken, Silberfischchen-Spawner und zwölf Endportalrahmen (je 10 % mit Auge). Befallene Blöcke in den Wänden.
- Version 4 ist eine ganze Oberwelt-Version: alle Änderungen an der Oberwelt für 1.2.0 (Festung, Delta-Fix 79.97, Endstab-Deko o. Ä.) gehören hinein, Prüfsummen offen bis zum Release.

### Endauge und Endportal

- Endauge: Schattenperle + Lohenstaub. Geworfen fliegt es zur nächsten Festung (Server sucht über die Lagen der Festungen, nicht über erzeugte Chunks), schwebt kurz, fällt mit 80 % zurück, zerbricht mit 20 %.
- Endportalrahmen als Block mit Blickrichtung und Zustand „Auge eingesetzt“; der Rahmen aus zwölf Blöcken mit Augen nach innen füllt die 3 × 3 Mitte mit Endportal-Blöcken. Portal-Daten: Form „waagrechter Ring mit Einsätzen“, Verknüpfung `fixed` zur Plattform des Endes, Rückkehr `spawn` durch das Ausgangsportal.

### Generator des Endes (Serie `end`, Version 1)

- Leere bis auf Inseln aus Endstein; Hauptinsel um den Ursprung (Radius rund 100 Blöcke), zehn Obsidiansäulen im Kreis (Radius 42, Höhen aus dem Seed), Endkristall auf jeder, zwei mit Eisengitter-Käfig.
- Ausgangsportal aus Grundgestein am Ursprung, inaktiv bis zum Sieg; Plattform aus Obsidian bei 100/49/0 für die Ankunft (Daten aus 83).
- Äußere Inseln ab 1000 Blöcken Abstand vom Ursprung (Rauschen wie im Vorbild, Leere-Ring dazwischen), Biome Hochland, Mittelland, Barren, kleine Inseln; Chorus-Pflanzen im Hochland; Endstädte.
- Himmel-Art `end` (dunkel, Sternenfeld, kein Tageslauf, kein Wetter), Grundlicht wie im Vorbild.

### Drache

- Eigenes Wesen (eigener Name und Aussehen), mehrteilige Trefferbox (Kopf, Hals, Körper, Flügel, Schwanz), Leben 200, Schaden nach Vorbild.
- Zustandsautomat der Phasen wie im Vorbild: Kreisen um die Säulen, Anflug mit Feuerball (Drachenatem-Wolke am Boden), Sturzflug auf Spieler, Landen auf dem Ausgangsportal, Atem auf dem Portal, Abheben. Endkristalle heilen ihn mit einem Strahl; zerstörte Kristalle explodieren.
- Sieg: Todesanimation, Erfahrung 12000 beim ersten, 500 bei jedem weiteren Sieg, Drachenei beim ersten Sieg, Ausgangsportal aktiv, ein Endtransitportal je Sieg (20 feste Plätze auf einem Kreis von Radius 96).
- Zustand des Kampfs in den Weltdaten des Endes (erster Sieg, Kristalle, Transitportale), nicht im Wesen.
- Bossleiste aus 86.1, sichtbar für Spieler auf der Hauptinsel.

### Elytren

- Gleitflug nach den Gleichungen des Vorbilds (Auftrieb über Blickwinkel, Luftwiderstand, Sturzschaden an Wänden), Haltbarkeit 432, verbraucht 1 je Sekunde Flug.
- Feuerwerksrakete (Papier + Schwarzpulver, Flugdauer 1–3) als Schub im Flug und als Wurf-Feuerwerk ohne Stern zunächst.
- Server autoritativ wie die übrige Bewegung; der Client sagt den Flug voraus (Prediction wie beim Laufen), Kamera folgt dem Flug.

## Definition of Done je Paket

Wie beim Nether-Plan (`docs/Plan-Nether-Brauen.md`, Abschnitt „Definition of Done je Paket“): Inhalt als JSON, Texte in `en.json`/`de.json` und Handbuch, Fortschritte wie im Vorbild, Showcase-Station (ab 90.3 ein funktionierendes Endportal der Vorführwelt mit Stationen am Ankunftsort), prozedurale Texturen und Klänge, Tests, Entscheidungen als `## E-<Nummer>`. Zentrales TSan für Pakete mit Server-Host, Threads, Netz oder Meshing (90.3 neue Dimension, 93.2 Flug-Vorhersage); Headless-Messung `@server` für den Drachen und das Ende mit Endstädten.

## Etappen und Arbeitspakete

Größe je Paket: ein Agent, höchstens rund 400k Tokens. Größen S/M/L wie in `docs/FORTSCHRITT.md`.

### Etappe 90: Weg ins Ende

| Paket | Inhalt | Hängt ab von | Größe |
|-------|--------|--------------|-------|
| 90.1 | Oberwelt-Version 4: Festung (Lage in Ringen, Netz-Planer, Räume, Portalraum mit Rahmen, Silberfischchen-Spawner, Bibliothek mit Büchern, Truhen-Beute nach Vorbild); Delta-Fix 79.97 in Version 4; `/locate stronghold`; Kartenvorschau zeigt Festungen nicht (unterirdisch) | – | L |
| 90.2 | Endauge (Rezept, Flug zur nächsten Festung, Zerbrechen), Endportalrahmen-Block, Endportal-Block und Portal-Daten `end`, Rückweg über Ausgangsportal; Fortschritte „Augen auf“, „Festung“ | 90.1, 90.3 (Ziel) | M |
| 90.3 | Generator des Endes Version 1: Hauptinsel, Säulen mit Kristallen und Käfigen, Ausgangsportal inaktiv, Ankunftsplattform; Endstein; Himmel, Licht und Nebel des Endes; Schattenwandler spawnen dort in Mengen; Kartenvorschau-Umschalter um das Ende erweitern | – | L |

### Etappe 91: Drache

| Paket | Inhalt | Hängt ab von | Größe |
|-------|--------|--------------|-------|
| 91.1a | Drache als Wesen: Modell (Flügelschlag), Trefferbox aus Teilen (Kopf als Schwachstelle, Protokoll 104), Flug durch Blöcke und Phasen-Automat (Kreisen, Anflug mit Feuerball, Sturzflug, Landen, Sitzen mit Atem, Abheben), Schattenkristalle als Wesen mit Heilung und Explosion, Feuerball und Atem-Wolke (verweilendes Geschoss, Sofortschaden), Schadensregeln (nur Spieler und Explosionen, Teile ¼, Pfeile prallen beim Sitzen ab), Berührungsschaden, Bossleiste um die Hauptinsel; Werte nach Vorbild (E-1230–E-1236) | 90.3 | L |
| 91.1b | Kampf des Endes: Beginn (Drache und Kristalle auf den Säulen beim ersten Betreten), Zustand in den Weltdaten (erster Sieg, Kristalle, gespeichert; ein Neuladen setzt den Kampf fort), Sterben (Animation, Erfahrung 12000/500), Ei auf der Säule, Ausgangsportal füllen, Rückkehr zum Bett oder Seelenanker statt `back: spawn` (E-1204), eigener kurzer Abspann (überspringbar), Zerstörung unter `mobGriefing` (Endstein, Obsidian, Grundgestein, Eisengitter bleiben), Showcase mit dem Drachen als Schaustück ohne Kampf; Drachenkopf als Beute der Endstädte (Block, mit 92.3) | 91.1a | L |
| 91.2 | Wiederbelebung mit vier Endkristallen (Item zum Setzen der Wesen aus 91.1a) (Rezept Glas + Endauge + Ghastträne), Säulen und Kristalle neu aufbauen; Endtransitportale je Sieg (Block, Teleport zu den äußeren Inseln, Plattform am Ziel erzeugen); Drachenei (teleportiert beim Anklicken) | 91.1 | M |
| 91.3 | Verweiltränke: Drachenatem in Flaschen (aus der Atem-Wolke), Verweiltrank-Items für alle Trank-Arten aus der Registry, Wolke als Entität (Radius, Dauer, Wirkung je Kontakt), getränkte Pfeile aus Verweiltränken wie im Vorbild (ersetzt den Weg aus 85.3 oder ergänzt ihn) | 91.1 | M |

**Karte 91.1 (2026-11-11, vor 91.1a):**

- **Wesen und Trefferbox heute:** Ein Wesen (`QcCreature`) hat genau eine Box aus `width`/`height` um die Füße (`QcPhysics::boxAt`, `QcEntities::boxOf`); sie dient Kollision, Schieben (`QcMobCrowd`, `QcBodyPush`), Geschossen (`QcServerProjectiles::bodies` → `QcProjectileFlight::Body`), Nahkampf (`QcServerCombat::attack`: Abstand zur Mitte, Sicht auf die Box) und dem Fadenkreuz des Clients (`QcHandActions::targetBoxOf`). Modellteile (`QcMobPart`) sind nur Aussehen, mit Animationen `spin`, `lift`, `tentacle`, Beinen. Mehrteilige Trefferboxen gibt es nicht.
- **Geschosse, Schaden, Bossleiste:** Gehirne legen Schüsse in `Context::launches` (`QcProjectileManager::Launch`), `QcServerProjectiles` fliegt sie, `onHit`-Effekte (`QcHitEffects`), Schaden über `QcServerCombat::hurtCreature` → `QcMobManager::damage` (Regeln je Art wie `QcShellBrain::armoured`, `QcCreature::wouldTake` für die ladende Hydra). Die Hydra ist ein Schwebe-Gehirn (`QcHydraBrain` + Komponente `QcHydraState`, Server-Teil `QcServerHydras`), ihre Phasen sind Felder des Zustands (Laden, Rüstung). Die Bossleiste (`QcServerBossBars`) misst die Reichweite vom Wesen aus; sendet nur Änderungen.
- **Mehrteilige Trefferbox:** neue Daten `hitboxes` (Boxen relativ zu den Füßen, nach Norden, mit dem Gierwinkel gedreht, eine als Schwachstelle), im Content-Sync zum Client (Protokoll 104). Geschosse bekommen je Teil einen `Body` mit Teilnummer, der Nahkampf bestimmt den Teil aus dem Blick des Spielers, das Fadenkreuz prüft die Teile. Die Gesamtbox (`width`/`height`) bleibt für Schieben und Sicht. Kollision mit Blöcken entfällt: der Drache fliegt wie im Vorbild durch Blöcke.
- **Flug und Gehirn:** Der Drache passt nicht in `QcMobHover` (Höhe über Grund) und nicht in die Pfadsuche. Er bekommt ein eigenes Gehirn mit eigener Bewegung nach den Gleichungen des Vorbilds (Beschleunigung nach vorn, Drehrate, Dämpfung), ohne Kollision; `QcMobBehaviour` ruft es ohne Physik auf (wie die Fische). Die Wege laufen über die 24 Knoten des Vorbilds (Ringe 60/40/20 um den Ursprung); das Ausgangsportal liegt fest am Ursprung (`QcEndPodium`).
- **Schnitt:** wie im Auftrag. 91.1a startet den Kampf nur über `/summon` (Drache, Kristalle); der Beginn in neuen Enden gehört zum Kampf-Zustand (91.1b). Der Heilstrahl als Bild kommt mit den Partikeln in 94.1.

**Karte 91.1b (2026-11-11, vor 91.1b):**

- **Tick:** `QcServerCreatures::tick` ruft je Dimension `QcServerDragons::burst` vor dem Denken und `QcServerDragons::tick` am Ende; dort hängt der Kampf (`QcServerDragonFight`: Beginn, Sterben, Sieg, Zerbrechen). Ein tödlicher Schlag lief bisher über `QcMobManager::damage`/`woundAt` → entfernt (`Departure::Died`); der Drache geht dort jetzt in die Phase `Dying` (`QcCreature::beginDeath`).
- **Speichern:** je Dimension eine JSON-Datei wie `portals.json` (`QcServerPersistence::dimensionFiles`, `restorePortals`), neu `fight.json` (`QcDragonFight` in `QcServerDimension`). Drache und Kristalle bleiben dauerhafte Wesen ihrer Chunks.
- **Arena:** `QcEndGenerator` kennt Säulen (`QcEndPillars::crystals`) und Podest (`QcEndPodium::blocks` mit Portal, `eggCell`); nach außen über `QcWorldGenerator::bossArena` (durch `QcVersionedGenerator` gereicht).
- **Heimweg:** `QcServerPortals::carry` und `QcPortalLinks`; Wiedereinstieg über `QcServerAnchors` (Anker, sonst Spawn; Betten setzen keinen). Neu `Back::Respawn` und `credits` im Portal, `seenCredits` in der Spielerdatei (Version 15), `QcMsg::Credits` (Protokoll 106).
- **Client:** `QcClientSession::creditsShown` → `QcSessionWiring` → `QcPlayerController` und `QcScreenState` (wie der Tod: Maus frei, Welt-Eingabe aus) → `CreditsScreen.qml` als `OverlayScreen` in `Screens.qml`.
- **Schnitt:** ein Paket; der Drachenkopf wartet auf 92.3.

### Etappe 92: Äußere Inseln

| Paket | Inhalt | Hängt ab von | Größe |
|-------|--------|--------------|-------|
| 92.1 | Äußere Inseln im Generator des Endes (Rauschen ab 1000 Blöcken, Biome Hochland, Mittelland, Barren, kleine Inseln), Kartenvorschau des Endes | 90.3, 91.2 (Weg dorthin) | M |
| 92.2 | Chorus-Pflanze (Wachstum nach Vorbild, nur auf Endstein), Chorusfrucht (zufälliger Teleport), geplatzte Chorusfrucht, Purpur-Familie (Block, Säule, Stufe, Treppe), Endstab (Licht), Endstein-Ziegel-Familie | 92.1 | M |
| 92.3 | Endstädte: Türme in Teilen nach Vorbild, Endschiffe mit einem Paar Elytren im Rahmen und Drachenkopf, Truhen-Beute (Diamant, Eisen, Gold, verzauberte Ausrüstung, Sattel), Shulker in den Türmen (mit 93.1) | 92.2, 93.1 | L |

### Etappe 93: Shulker, Elytren, Endertruhe

| Paket | Inhalt | Hängt ab von | Größe |
|-------|--------|--------------|-------|
| 93.1 | Shulker (eigener Name und Aussehen; Schale, öffnet sich, Geschoss mit Schwebe-Effekt, teleportiert bei Schaden, Schale als Beute), Effekt Schweben; Milbe (5 % je Perlenwurf, Beute Leerstaub); Leere-Membran (Chorus + Leerstaub, Brau-Zutat für den Trank Sanfter Fall); Shulkerkiste nicht in Kiste oder Rucksack; Shulkerkiste (Rezept, behält Inhalt beim Abbauen in den Item-Daten, Färben, 16 Farben) | 90.3 | M |
| 93.2 | Elytren: Gleitflug (Server und Vorhersage), Haltbarkeit, Reparatur am Amboss mit Leere-Membran, Sturzschaden, Feuerwerksrakete als Schub; Kamera; Fortschritte „Höhenflug“; Steuerung mit Gamepad | 92.3 (Fundort) | L |
| 93.3 | Endertruhe (Obsidian + Endauge): ein Inventar je Spieler über alle Endertruhen und Dimensionen, in der Spielerdatei | 90.2 | S |

### Etappe 94: Atmosphäre und Release

| Paket | Inhalt | Hängt ab von | Größe |
|-------|--------|--------------|-------|
| 94.1 | Atmosphäre des Endes: erzeugte Musik (nach 88.3) für das Ende und den Drachenkampf, Umgebungsgeräusche, Partikel (Portal, Kristallstrahl, Atem), Klänge der neuen Blöcke und Wesen nachziehen | 91.1, 92.2 | M |
| 94.1b | Aussehen der Portale (Mensch 2026-11-14: das grüne Labyrinth gefällt nicht): Endportal und Endtransitportal mit einem eigenen Shader nach dem Vorbild, fast schwarz, mehrere Lagen Sterne in Türkis und Blau mit Parallaxe zum Blick, langsames Driften, dunkle Ränder; Bilder zur Abnahme. **Umgesetzt** auf `feature/94.1b-portal-shader` (E-1545–E-1549, Bilder `docs/screenshots/94-1b-*.jpg`, Abnahme offen) | 91.2, 94.1 | S |
| 94.2 | Erreichbarkeit „von Null bis zum Drachen“ in `test_progression_reachability` (Festung, Augen, Portal, Sieg, Elytren); Fortschritts-Baum „Das Ende“ vervollständigen; Showcase; Texturpaket HD und realistischer Modus für alle neuen Blöcke gesammelt | alle | M |
| 94.2a | Teil von 94.2 ohne Texturen. **Umgesetzt** auf `feature/94.2a-end-progression` (E-1565–E-1568): Erreichbarkeit bis zum Drachen und dahinter (ferne Zählungen: Netherfestung, Festung, Hauptinsel, Endstädte hinter dem Transitportal), jedes Item erreichbar oder als Kreativ-Item bzw. jenseits des Graphen begründet, Fortschritte `next_brood`, `view_from_above`, `cutest_hunter`, `bright_words`, `cave_explorer`, `crystal_clear`, Station `end_keepsakes_station` | alle | M |
| 94.2b | Texturpaket HD und realistischer Modus für alle neuen Blöcke gesammelt | alle | M |
| 94.4 | Fortschritte in Reitern (Oberwelt, Nether, Ende …): Reiter als Datenfeld, Standard-Reiter für Mods ohne Feld, eigene Reiter für Mods, Oberfläche mit Reitern (Bildabnahme), Namen stabil. **Umgesetzt** auf `feature/94.4-advancement-tabs` (E-1585–E-1589, Protokoll 131): Ordner `advancement_tabs/` (Name, Symbol, Titel, Reihenfolge), Feld `tab` am Fortschritt (sonst der des Elternteils, Wurzel ohne Feld bzw. unbekannter Reiter: Standard-Reiter `qtcraft:other` mit Warnung), Reiter Oberwelt, Nether, Das Ende, Abenteuer, Landwirtschaft; Seitenleiste mit Symbol und Zähler im Fortschrittsbildschirm (Strg+Tab, LB/RB); Bilder `docs/screenshots/94-4-*.jpg` zur Abnahme | 94.2 | M |
| 94.3 | Release 1.2.0: Benchmark gegen 1.1.0, voller Verify `--release`, Prüfsummen Oberwelt 4 und Ende 1 auf den VMs, `lastFrozen` setzen, Release-Notizen | alle | M |

### Etappe 95: Verzauberungen wie im Vorbild

Mensch 2026-11-11: „Führe noch eine Etappe ein, enchantment parity mit vanilla, silk touch, etc.“, in 1.2.0 vor dem Release. Heute gibt es fünf Verzauberungen (`efficiency`, `feather_falling`, `protection`, `sharpness`, `unbreaking`), den Amboss, das verzauberte Buch und Erfahrung; Schleifstein, Armbrust und Dreizack fehlen. Werte, Stufen, Gewichte am Zaubertisch, Konflikte und Kosten nach Vorbild; Namen sind die gewohnten Wörter.

| Paket | Inhalt | Hängt ab von | Größe |
|-------|--------|--------------|-------|
| 95.1 | Regelwerk: Hauptgegenstände (`tableItems`), Schatz-Verzauberungen (nie am Tisch), Flüche, Item-Tags; Auswahl am Zaubertisch wie im Vorbild (ein Buch verliert eine); verzauberte Bücher als Beute (Festung, Tempel, Verlies, Mine); Amboss mit Kosten nach Vorbild (nicht passend kostenlos, je Widerspruch 1); Flüche Bindung und Verschwinden; `/enchant`; Protokoll 102 (E-1240–E-1242) | – | M |
| 95.1b | Schleifstein (Block, Rezept, Textur, Bildschirm mit eigenen Nachrichten, entfernt Verzauberungen außer Flüchen, gibt Erfahrung nach Vorbild, repariert zwei gleiche Items); Flüche rot im Tooltip; abgespalten aus 95.1 (E-1242) | 95.1 | M |
| 95.1c | Glanz verzauberter Gegenstände: Schimmer auf verzauberten Items in Inventar, Schnellleiste, Hand (1. und 3. Person), fallengelassenen Items, getragener Rüstung und verzauberten Büchern wie im Vorbild; überwiegend Shader, keine Protokolländerung erwartet; Bildabnahme durch den Menschen | 95.1 | S–M |
| 95.1d | Bibliothekar: Beruf mit Lesepult als Arbeitsblock (Block, Rezept, Textur), Handel mit verzauberten Büchern wie im Vorbild (Auswahl, Stufen und Preise in Smaragden nach Vorbild), Bücherregal, Papier und Bücher; aus 95.1 offen (E-1241). **Stand:** fertig auf `feature/95.1d-librarian` (E-1465–E-1469): 13 Angebote nach `VillagerTrades.LIBRARIAN`, Buchpreis 2 + 3 × Stufe + rand(5 + 10 × Stufe), Schätze doppelt, höchstens 64, Feld `tradeable`, Lesepult im großen Ebenen-Haus ab Version 4, Seelenläufer und Huschen nicht handelbar, Protokoll 123; Neuwahl wie im Vorbild: ohne Handel bringt ein neuer Arbeitsplatz neue Angebote (`offerGeneration`, Villager-Komponente 4, alle Berufe, E-1469); offen: Buch auf dem Pult, Buch und Feder (E-1469) | 95.1 | M |
| 95.1e | Glanz in fremder Hand (Mensch 2026-11-11): Items, die andere Spieler, Wesen und Rüstungsständer halten, glänzen wie im Vorbild, wenn sie verzaubert sind; dafür überträgt das Protokoll zur Item-Id ein Bit „verzaubert“ (neue Protokollnummer), der Entity-Mesher legt den Glanz aus 95.1c darüber | 95.1c | S |
| 95.2 | Werkzeuge und Beute: Behutsamkeit (Beute-Tabellen: Erze, Glas, Eis, Bücherregal, Schattentruhe als sie selbst statt 8 Obsidian, E-1220), Glück (Erze, Pflanzen), Plünderung, Reparatur (Erfahrung repariert getragene Gegenstände), Glück des Meeres und Köder (Angel) | 95.1 | M |
| 95.3 | Nahkampf und Rüstung: Bann, Nemesis der Gliederfüßer, Rückstoß, Verbrennung, Schwungkraft; Feuer-, Explosions- und Schussschutz, Dornen, Atmung, Wasseraffinität, Wasserläufer, Eisläufer, Seelenläufer, Huschen; Seelenläufer und Huschen brauchen ein Feld `randomLoot: false`, damit sie nicht in zufälliger Beute (`"enchant": "random"`) landen. **Stand 2026-11-14: fertig auf `feature/95.3-combat-armour-enchantments`** (E-1470–E-1474, Protokoll 122 als „next free“; neu dazu: Schwung des Schwerts, Abbau unter Wasser fünffach langsamer, Schadensarten Feuer und Explosion, Beute mit `"options"`); offen: Gefrieren durch Eisläufer, Quelle für Huschen (antike Stadt), Dornen gegen Pfeile, Partikel von Schwung und Seelenläufer | 95.1 | M |
| 95.4 | Bogen: Stärke, Schlag, Flamme, Unendlichkeit; Handbuch-Kapitel „Verzaubern“ mit Tabelle aller Verzauberungen; Fortschritte nachziehen. **Stand 2026-11-14: fertig auf `feature/95.4-enchantments`** (E-1475–E-1477, Protokoll 123 als „next free“; neu dazu: brennende Pfeile entzünden Lagerfeuer und Sprengstoff und zeigen Flammen, Kapitel-Feld `tables` mit der aus den Daten erzeugten Tabelle, Fortschritte „Zielübung“ und „Scharfschützenduell“ mit Auslöser `player_hurt_entity` und Bedingung `minDistance`); offen: Wasser löscht brennende Pfeile nicht, „Volltreffer“ (Zielblock), Pfeil-Tags in Fortschritts-Bedingungen | 95.1 | S |
| 95.5 | **Auf Go des Menschen:** Armbrust (Mehrfachschuss, Durchschuss, Schnellladen) und Dreizack (Treue, Sog, Harpune, Entladung) als neue Waffen samt Herkunft; ohne sie fehlen diese sieben Verzauberungen | 95.4 | L |

### Etappe 100: Flüsse und Gebirge (Oberwelt-Version 4)

Wunsch des Menschen (2026-11-14): Flüsse liegen oft der Länge nach mitten in Gebirgsketten. Ursache (Analyse 2026-11-14, `ENTSCHEIDUNGEN/2026-11-14_fluesse-in-gebirgen.md`): Flussfeld und Zerklüftung sind unabhängige Rauschfelder, darum liegt ein Viertel der Flusslänge im Gebirge, ein Drittel davon fast parallel zur Kette. Die Schlucht aus E-840 war für Flüsse gedacht, die eine Kette **senkrecht** queren.

Festlegungen des Menschen (2026-11-14):

- **Flüsse weichen Gebirgen** (Ansatz B): Das Flussfeld wird von den Ketten weggebogen, Längsflüsse liegen am Fuß der Kette, senkrechte Querungen behalten die Schlucht. Keine trockenen Täler; Längstäler in Ketten entfallen.
- **Gebirgsbiome wie im Vorbild**, nach dem Querprofil der Kette (Rand, Hang, Kamm) und der Temperatur, mit eigenen Namen: Bergwiese, windige Hügel, Hain, Schneehang, Zacken-, Eis- und Steingipfel; dazu der **Kirschhain**. Der Gebirgsanteil darf dafür sinken (echte Gipfel kleiner, der Rest Wiese und Hänge).
- **Pulverschnee und Ziege** gehören mit in den Plan.
- Alles in **1.2.0**, also in der offenen Oberwelt-Version 4. Die Welthöhe bleibt 0–255.

Verhalten und Werte folgen dem Vorbild (Java 1.21); Namen und Aussehen sind eigene, zu jedem Wert werden alter Wert, neuer Wert und Quelle aufgelistet.

| Paket | Inhalt | Braucht | Größe |
|-------|--------|---------|-------|
| 100.1 | Gebirge weichen Flüssen, die längs einer Kette laufen (Variante A' an gebauten Flüssen, Wahl des Menschen 2026-11-14; Prototyp B gemessen und verworfen, E-1440): Zerklüftung × (1 − w · Tal) mit Tal 16–80 Blöcke um die Flusslinie, Winkelgewicht w voll bis 30°, keins ab 60° zur Kettenachse, nur wo der Fluss gebaut wird (feucht, Ringe, offenes Stück E-851), Schärfe 5; Querungen behalten die Schlucht (E-840); Flussstücke und Deltas lesen das Land ohne Tal; Zweig auf `version()` (1–3 unverändert); Test `riversAvoidChainAxes` (feste Seeds plus Zufalls-Seed, E-846); Prüfsummen Version 4 neu, `test_village_plan_hash`, `test_rivers`; Kosten headless | – | M |
| 100.2 | Gebirgsbiome: Bänder nach der Zerklüftung (Rand, Hang, Kamm) und Temperatur, Biome Bergwiese, windige Hügel (auch Kies- und Waldvariante), Hain, Schneehang, Zacken-, Eis- und Steingipfel; Calcit (Block, Textur); Höhen, Oberflächen, Bäume und Pflanzen je Biom; `test_biome_distribution` neu abgestimmt; Kartenfarben, Handbuch, Showcase-Station; Bilder zur Abnahme. **Umgesetzt** auf `feature/100.2-mountain-biomes` (2026-11-14, E-1460–1464): Biome je Generator-Version (`firstVersion`/`lastVersion`), Schärfe 7, Gebirgsanteil 0,259 (vorher 0,274), Flecken auf dem Land (Kies, Stein, Packeis, Calcit-Bänder), Station `mountain_station`, Bilder `docs/screenshots/100-2-*.jpg` | 100.1 | L |
| 100.3 | Kirschhain: Kirschbaum (Form nach Vorbild), Holz-Set (Stamm, Bretter, Treppen, Stufen, Zaun, Tor, Tür, Falltür, Knopf, Druckplatte, Schild, Boot), Blütenblätter (stapelbar, Knochenmehl), Blätter-Partikel, Platz im Gebirgsband; Bilder zur Abnahme. **Umgesetzt** auf `feature/100.3-cherry-grove` (2026-11-30, E-1490–1494): Baum nach `CherryTrunkPlacer`/`CherryFoliagePlacer`, breite Bäume je Zelle (`QcGiantTreePlacer::Kind::Wide`, nur Version 4), Holz-Satz mit Boot, Teilchen `cherry_leaves` (Protokoll 125), Blütenblätter mit `amount` und `randomState`, Station `cherry_station`, Bilder `docs/screenshots/100-3-*.jpg` | 100.2 | M |
| 100.4 | Pulverschnee (Einsinken, Frieren mit Schaden, Lederstiefel laufen darüber, Eimer, Kessel füllt sich bei Schnee) in Hain und Schneehängen; Ziege (Springen, Rammen, Ziegenhorn als Beute, Milch, Züchten, schreiende Variante) in Hängen und Gipfeln. **Umgesetzt** auf `feature/100.4-powder-snow-goat` (2026-11-30, E-1505–1509): Einsinken über `QcSinkingDefinition`/`QcTreadingWorld`, Frost `QcFrost`/`QcFreezing` mit `PlayerFrost` (Protokoll 126) und `FrostOverlay.qml`, Ziegenhirn `QcRammerBrain` mit Sprüngen `QcGoatLeap`, Varianten `QcMobVariants`, Hörner als Komponente, Ziegenhorn (`horn`), Pulverschneeeimer und -kessel, Biomfeld `patchDepth`, Station `powder_snow_station`, Bilder `docs/screenshots/100-4-*.jpg` | 100.2 | M |

### Etappe 101: Höhlen

Wunsch des Menschen (2026-11-14): die Höhlen-Dekorationen aus „Caves & Cliffs“ des Vorbilds (1.17/1.18) als eigene Etappe. Die Welthöhe bleibt 0–255 (keine Erweiterung auf −64 bis 320); Deep Dark, Skulk, Antike Stadt und Wächter kommen später, nicht in 1.2.0. Alles in Oberwelt-Version 4.

Es gibt schon: Kupfer, Spaghetti-Tunnel und Hallen mit Säulen, Lavaseen und Höhlenbecken, Ton, bemooster Bruchstein, Verliese, Minenschächte.

| Paket | Inhalt | Braucht | Größe |
|-------|--------|---------|-------|
| 101.1 | Höhlenformen und Gestein: Nudelhöhlen, Käsehöhlen, Grundwasser-Ebenen mit eigenen Wasser- und Lavaspiegeln, Erzadern (Kupfer, Eisen, mit Rohblöcken), Tiefenschiefer-Schicht in den untersten Blöcken (Erzvarianten, Bausatz: behauen, poliert, Ziegel, Fliesen, Treppen, Stufen, Mauern), Tuff; Erzverteilung angepasst; Kosten headless **Auf Branch `feature/101.1-caves-rock` (2026-11-30, E-1480–E-1489: dazu Minenschächte in Höhlen nur im selbst gegrabenen Raum, Gold unten, großer Diamant, Erde, Kies und befallener Stein nach Vorbild, Schwelle der Käsehöhlen geprüft; offen: Gold der Tafelberge ohne Tafelberg-Biom, Prüfsummen v4 für `darwin-arm64`)** | 100.1 | L |
| 101.2 | Üppige Höhle als Höhlenbiom: Moosblock, Moosteppich, Azalee und blühende Azalee (Busch und Baum mit Wurzelerde und hängenden Wurzeln darunter), Höhlenranken mit Leuchtbeeren, Sporenblüte, großes und kleines Tropfblatt (kippt), Tonbecken; Axolotl (Eimer, Totstellen, Farben, hilft gegen Ertrunkene). **Umgesetzt** auf `feature/101.2-lush-caves` (2026-11-30, E-1495–E-1500): Höhlenbiome nach Feuchte und Tiefe (`QcCaveBiomes`, `QcCaveDecorator`, nur Oberwelt-Version 4), Moos, Moosteppich, Azaleen als Busch und Baum mit Wurzelerde und hängenden Wurzeln bis zur Höhle (`QcAzaleaRoots`), Höhlenranken mit Leuchtbeeren, Sporenblüte mit Teilchen (Protokoll 127), großes Tropfblatt kippt mit Klang, kleines wächst mit Knochenmehl, Tonbecken; Axolotl als Wassertier mit Eimer und Zucht (Farben, Totstellen, Jagd und Hilfe gegen Ertrunkene offen); Station `lush_cave_station`, Bilder `docs/screenshots/101-2-*.jpg` | 101.1 | L |
| 101.3 | Tropfsteinhöhle als Höhlenbiom: Tropfsteinblock, spitzer Tropfstein (Wachstum, Tropfen von Wasser und Lava in den Kessel, fallende Stalaktiten, Stalagmit erhöht Fallschaden). **Umgesetzt 2026-11-30** auf `feature/101.3-dripstone` (E-1515–E-1519, Protokoll 128, Station 129; Höhlenbiom `dripstone_caves` nach E-1495 mit `continentalness`; Bilder `docs/screenshots/101-3-*.jpg`; nicht gemergt) | 101.1 | M |
| 101.4 | Amethyst-Geoden: Schale aus glattem Basalt und Calcit, knospender Amethyst, vier Knospenstufen bis zum Cluster, Klang; Fernrohr (Zoom), getöntes Glas. **Umgesetzt** auf `feature/101.4-amethyst-geodes` (2026-11-30, E-1525–E-1532): `QcGeodes` (GeodeFeature des Vorbilds, 1 je 24 Chunks, Höhe 3–46, nur Version 4), `budding` mit vier Stufen auf Zufallsticks, Drop-Feld `withTool`, `projectileSound`, Fernrohr nur auf dem Client (Protokoll 129), getöntes Glas, Station 130; auf 101.2 aufgesetzt (Protokoll 128 für 101.3 frei); Prüfsummen v4 und Textur-Hash nur `winnt-x86_64` neu, `darwin-arm64` veraltet | 101.1, 100.2 (Calcit) | M |
| 101.5 | Leuchtflechte, Leucht-Tintenfisch (Leuchttinte: leuchtende Schilder, Leucht-Rahmen), Kerzen in 16 Farben und Kerzenkuchen (Wabe aus 98), Blitzableiter. **Umgesetzt** auf `feature/101.5-glow-lichen-candles` (2026-12-01, E-1535–E-1544): Blöcke der Seiten (`"support": "faces"`, `QcMultifaceRules`) mit Ausbreitung durch Knochenmehl, Leuchtflechte in den Höhlen der Oberwelt-Version 4 (`QcGlowLichen`, `"lichen"` in terrain.json), Licht je Zustand (`"flame"`, `QcBlockState::light`), Kerzen in 17 Farben (stapeln bis 4, Licht 3 je Kerze) und Kuchen mit Kerze (`QcServerCandles`), Leuchttintenfisch, leuchtende Schilder (Protokoll 130, Schildeinträge Version 3), Leuchtrahmen, Blitzableiter mit Umleitung im Umkreis 128 und Signal (`QcSignalKind::Rod`); Station `glow_candle_station`, Bilder `docs/screenshots/101-5-*.jpg` | 101.1, 98.2 | M |

### Etappe 96: Aufräumen des Codes vor dem Release

Mensch 2026-11-11: „Wir brauchen am Ende eine Etappe, wo ein Agent explizit durch den Code geht, Duplikate von Funktionen, Klassen und Structs findet und behebt und eventuell Dateien in Unterordnern neu ordnet, wenn es Sinn macht.“ Nach allen Inhaltspaketen der 1.2.0, vor dem Release 94.3. Die Prüfungen (`check-duplicates.py`, `check-duplicate-structs.py`, E-942/E-975) finden nur wörtliche Klone ab 10 Zeilen und Structs mit gleichen Feldern; diese Etappe sucht von Hand nach dem, was sie nicht sehen: Funktionen mit gleicher Aufgabe unter anderem Namen, parallele Klassen für dieselbe Sache (je Dimension, je Wesen, je Bildschirm), fast gleiche Helfer in mehreren Bibliotheken, die nach `common` gehören, und Strukturen, die einen vorhandenen Typ nachbauen.

Regeln für alle Pakete: kein geändertes Verhalten (Protokoll, Speicherformate und Generator-Prüfsummen bleiben gleich, `test_generator_versions` grün); Schichten nach E-419 (ein gemeinsamer Helfer wandert nur in eine Bibliothek, die alle Nutzer einbinden dürfen); die Ratschen in `scripts/check-baseline.json` werden nach jedem Abbau gesenkt; jedes Paket listet je Fund alt/neu/Grund; Server-Leistung mit `scripts/bench-headless.sh` vorher und nachher (keine Verschlechterung über 3 %). Je Paket eine Bibliothek, damit drei Agenten parallel arbeiten können, ohne dieselben Dateien zu berühren; Funde über Bibliotheksgrenzen notiert das Paket und gibt sie an 96.6.

| Paket | Inhalt | Hängt ab von | Größe |
|-------|--------|--------------|-------|
| 96.1 | `src/common` und `src/worldgen`: doppelte Funktionen, Klassen, Structs und Konstanten finden und zusammenführen | alle Inhaltspakete der 1.2.0 | M |
| 96.2 | `src/server` und `src/worlds` (Tick-Phasen, Wesen, Maschinen, Bildschirme, Befehle) | wie 96.1 | M–L |
| 96.3 | `src/clientcore`, `src/network`, `src/audio` (Meshing, Licht, Texturen, Sitzung) | wie 96.1 | M |
| 96.4 | `src/app` C++ und QML (Controller, Modelle, Bildschirme, wiederkehrende QML-Blöcke als Komponenten) | wie 96.1 | M–L |
| 96.5 | `tests/` und `scripts/`: doppelte Fixtures und Hilfsfunktionen in `tests/fixtures`, doppelte Skript-Teile | wie 96.1 | M |
| 96.6 | Funde über Bibliotheksgrenzen aus 96.1–96.5; Ordner neu ordnen, wo es Sinn macht (Ordner mit etwa 5–25 Klassen nach E-938, neue Unterordner nur für benennbare Gruppen; Verschiebung mit `scripts/move-classes.py` nach einer Liste), Tabelle „Source layout“ in `docs/Architektur.md` neu, Code-Karte neu | 96.1–96.5 | M |

### Etappe 97: Kameraflug und Spiel-Benchmark

Wunsch des Menschen (2026-11-11): ein fester Flug durch die Welt, echt gerendert und echt generiert. Er läuft im Hintergrund des Abspanns (91.1b) und dient im Spiel als Benchmark. Für den Benchmark gibt es auch vorbereitete Welten, etwa eine mit 1000 Zombies oder ein Wettflug gegen Flugmaschinen aus Schleimblöcken.

**Festlegungen:**

- **Flugstrecke als Inhalt:**
  - JSON unter `content/qtcraft/flights/`, so dass Mods eigene Strecken mitbringen.
  - Wegpunkte mit Zeit, Position, Blick und Sichtfeld, geglättet als Spline.
  - Dazu Welt (Generator, Version, Seed oder vorbereitete Welt), Dimension, Tageszeit, Wetter und Sichtweite.
- **Deterministisch:**
  - Für den Generator gilt eine feste, eingefrorene Version (E-922), damit Ergebnisse über Releases vergleichbar bleiben.
  - Der Server tickt mit festen 20 TPS, Wesen bekommen einen festen Seed.
  - Die Kamera hängt an der Strecke, nicht an der Bildrate.
  - Chunks entlang der Strecke werden wie im Spiel nachgeladen; das Laden gehört zur Messung.
- **Messwerk:**
  - Das Messwerk der Szenarien wird mitbenutzt: Bildzeit Ø, p1 und p99, GPU, Render- und GUI-CPU, Tick, Spitzenspeicher, gesendete Chunks.
  - `scripts/bench*.sh` können eine Strecke als Szenario abspielen.
  - So läuft dieselbe Messung auch auf Windows und Linux; das bisherige `bench.sh` läuft auf dem PC nicht unverändert.
- **Dritte Person (Mensch 2026-11-11):**
  - Die Kamera folgt der eigenen Spielfigur des Spielers, damit er seine Anpassungen im Flug sieht: Aussehen, Umhang, Emblem, Rüstung mit Glanz und Elytren.
  - Die Figur fliegt die Strecke; die Kamera hält einen eigenen Abstand und Winkel je Wegpunkt.
  - Erste Person bleibt wählbar.
  - Im Benchmark ist die Figur dabei, damit auch ihr Zeichnen mitgemessen wird.
- **Vorbereitete Welten:**
  - Sie werden beim Start erzeugt, wie die Showcase-Welt: aus Code und Daten, keine mitgelieferten Speicherstände.
  - Sie sind damit klein und unabhängig vom Speicherformat.

| Paket | Inhalt | Braucht | Größe |
|-------|--------|---------|-------|
| 97.1 | Kameraflug: Streckenformat, Spline, Abspielen in erster und dritter Person (die eigene Figur des Spielers fliegt die Strecke, die Kamera folgt mit Abstand und Winkel je Wegpunkt) (Server, Client, Startoption `--flight <name>`), Vorladen entlang der Strecke, eine erste Strecke durch generierte Oberwelt (Ebene, Wald, Gebirge, Dorf, Küste), Test-Hook für Bilder an festen Zeitpunkten | – | M |
| 97.2 | Spiel-Benchmark: Seite unter Einstellungen (oder Hauptmenü → Extras) mit Streckenwahl, Ergebnisseite (Bildzeit, Perzentile, GPU, CPU, Speicher, Hardware, Version), Ergebnisse speichern und gegen frühere vergleichen; `bench.sh`/`bench-ab.sh` spielen Strecken ab. Umgesetzt als Kategorie „Benchmark“ der Einstellungen, Startoption `--benchmark`, Szenario `track-<name>` (E-1310–E-1314) | 97.1 | M |
| 97.3 | Vorbereitete Benchmark-Welten (nach 98.2, weil Flugmaschinen Honig- und Schleimblöcke brauchen): „Horde“ (1000 Zombies in einer Arena, Server und Wesen-Rendering), „Maschinen“ (Wettflug neben Flugmaschinen aus Schleimblöcken, Kolben und Beobachtern: Signal, bewegte Blöcke, Neuvernetzung), „Weite“ (32 Chunks Sicht über Gebirge und Meer: Generierung und Meshing), „Nether“ und „Ende“ (Nebel, Lava, Leere, Inseln) | 97.1; Ende nach 92 | M–L |
| 97.4 | Flug im Abspann und im Hauptmenü: der Abspann aus 91.1b läuft über einer Strecke, die eigene Figur des Spielers gleitet mit Elytren in dritter Person; auch als Hintergrund des Hauptmenüs (Mensch 2026-11-11: ja; abschaltbar, mit Grenze für die Bildrate). Umgesetzt mit `"scenery"` an der Strecke, Abspann-Strecke `credits` in der Welt des Spielers (`"current"`), Menü-Welt hinter dem Menü (`QcSceneryFlight`), E-1666–E-1669 | 97.1, 91.1b, 93.2 | M |

**Offen:**

- **Flugmaschinen:** Gehen mit den Kolben von heute (97.3 geprüft, E-1330, `test_flying_machine`); kein Vorpaket nötig.
- **Hauptmenü:** entschieden, der Flug läuft auch als Hintergrund des Hauptmenüs (Mensch 2026-11-11). Er ist abschaltbar, hat eine Grenze für die Bildrate und pausiert, wenn das Fenster nicht sichtbar ist.

### Etappe 98: Bienen und Honig

Wunsch des Menschen (2026-11-11): Honigblöcke, Bienen und Bienenstöcke wie im Vorbild. Honigblöcke braucht auch der Wettflug gegen Flugmaschinen aus 97.3: Honig- und Schleimblöcke kleben nicht aneinander, und erst damit lassen sich zwei Hälften einer Maschine trennen.

Verhalten und Werte folgen dem Vorbild (Java 1.21). Namen und Aussehen sind eigene, und zu jedem Wert werden alter Wert, neuer Wert und Quelle aufgelistet.

| Paket | Inhalt | Braucht | Größe |
|-------|--------|---------|-------|
| 98.1 | **Bienen und Nester:** Biene als Wesen (Flug, Bestäuben von Blumen, Rückkehr zum Stock, Wachstum von Feldfrüchten durch Bestäubung, Zorn des Schwarms, Stich mit Gift, danach stirbt sie; Regen und Nacht im Stock); Bienennest in der Weltgenerierung (Oberwelt-Version 4, noch offen: Prüfsummen neu aufnehmen) an Birken und Eichen in Ebene, Blumental, Wald und Birkenwald wie im Vorbild, dazu Setzlinge, die neben Blumen wachsen; Bienenstock als Block mit Rezept; Honigstand 0–5; Ernte mit Schere (Waben) und Glasflasche (Honigflasche); Lagerfeuer darunter beruhigt; Behutsamkeit nimmt Bienen mit (95.2); Werfer mit Schere und Flasche; Bienen folgen Blumen in der Hand und vermehren sich | – | L |
| 98.2 | **Honig:** Honigflasche (Nahrung, heilt Gift, gibt Zucker), Wabe, Wabenblock, Honigblock (bremst Gehen und Springen, mindert Fallschaden, rutscht an Wänden herab, wird wie Schleim von Kolben mitgenommen, klebt aber nicht an Schleim), Rezepte; Fortschritte wie im Vorbild; Handbuch-Kapitel; Showcase-Station (Stock mit Bienen, Blumen, Lagerfeuer und eine kleine Flugmaschine aus Schleim und Honig) | 98.1 | M |

**Offen:**

- **Kerzen** (aus Wabe und Faden, in 16 Farben, auf Kuchen) brauchen die Wabe. Sie wären ein eigenes kleines Paket, nur wenn der Mensch es will.
- **Wachsen von Kupfer** mit Wabe entfällt, solange Kupfer nicht oxidiert.

### Etappe 102: Rückmeldungen aus dem Spiel

Fehler und Lücken, die der Mensch nach den Nether-Etappen (83–87) und beim Spielen im Ende im Spiel gefunden hat (2026-11-14).

| Paket | Inhalt | Braucht | Größe |
|-------|--------|---------|-------|
| 102.1 | Basaltsäulen wie im Vorbild (E-1420): Gruppen kleiner (Reichweite 1, Höhe 1–4) und großer Säulen (Reichweite 2–3, Höhe 5–10) auf jedem Boden, um einen Punkt gewachsen, zwei freie Zellen unter jeder Decke, nur auf Boden; Pfosten nur noch in Version 1 (`lastVersion`); Tests zu Decke, dünnen Wänden, Höhen und Bedeckung; Kosten; Bilder | – | M |
| 102.2 | **Netherportal flackert** (vor allem realistisch): Leuchtschwelle der Materialkarten je Animation über alle Bilder (E-1425), Materialkarten im Shader mit dem Bild überblendet; gilt auch für Endportal und Seelenfeuer; `test_animation_brightness`; Bilder `docs/screenshots/102-2-*.jpg` | – | S |
| 102.3 | **Feldfrüchte als „#“ und Netherwarze:** neue Form-Primitive `planes` (einzelne senkrechte Ebenen, beidseitig, Regeln der Kreuze; im Strom flach unter den Kreuzen); `crop`, `root_crop`, `nether_wart` als vier Ebenen bei 4/16 und 12/16 mit den bisherigen Höhen; Netherwarzen-Stufen als 16 × 16-Zeichnungen (Stängel mit Knollen); Test `test_mesher_planes`; Bilder `docs/screenshots/102-3-*.jpg` (E-1430). Offen: Protokoll-Erhöhung nach Rückfrage | – | S |
| 102.4 | Spawner zeigen, wann sie arbeiten: nur mit Spieler in 16 Blöcken dreht sich das Wesen (1000 / (Verzögerung + 200) je Tick, schneller vor dem nächsten Zyklus), Rauch und Flammen je Tick, Spawn-Wolke je Wesen; Verzögerung und Wesen eines Zyklus in `SpawnerDisplay`, Partikelart `flame`; Protokoll 121; Bilder zur Abnahme (E-1451–E-1453) | – | S |
| 102.5 | Eigene Symbole statt des Klumpens (`lump`): alle 48 Texturen, die ihn nutzten (Fleisch, Fisch, Kartoffeln, Ei, Beute von Wesen, 16 Farbstoffe, Feuerstein, Holzkohle, Sattel, Pilzrute, Schwimmer); elf neue Muster mit Umriss (`steak`, `chop`, `drumstick`, `fish`, `tuber`, `egg`, `orb`, `eye`, `powder`, `shard`, `strip`), Sattel, Pilzrute und Schwimmer als Pixelbild (E-1455 bis E-1457, `test_item_icon_patterns`, Bild `docs/screenshots/102-5-item-icons.jpg`) | – | M |
| 102.6 | Regen und Schnee halten mit schnellem Flug mit (Kreativflug, Flügel um 30 m/s): Teilchen, die die Kiste um das Auge seitlich verlassen, kommen auf der Gegenseite in gleicher Höhe wieder herein, beim Steigen oder Sinken in derselben Säule am anderen Ende der Höhe; ist die neue Säule bedeckt, startet ein neues Teilchen irgendwo in der Kiste (E-1445, `test_precipitation_flight`) | – | S |
| 102.7 | **Schattenauge:** Symbol als runde Perle (Kugel mit Licht von links oben, dunklem Rand, Glanzpunkt, türkisgrünem Körper wie die Schattenperle) mit Auge (Iris-Ring, schmale senkrechte Schlitzpupille) statt flachem Medaillon („mehr Tablette als Perle“); fällt auch im Kreativmodus mit `keepChance` (80 %) als Item wie im Vorbild, Klang `shatter` nur beim Zerspringen (E-1200 angepasst); Tests über 200 Würfe mit festem Seed in beiden Modi; Bilder `docs/screenshots/102-7-*.jpg` | – | S |
| 102.8 | Schlag in die Luft: Linksklick ohne Ziel schwingt Arm und gehaltenes Item, die anderen sehen den Schwung (neue Nachricht `SwingArm`, Protokoll 120), Angriffs-Abklingzeit beginnt neu wie im Vorbild; Halten schwingt nicht weiter (wie im Vorbild); `test_air_swing` (E-1449, E-1450) | – | S |

## Reihenfolge und Parallelität

Höchstens drei Agenten zugleich (Regel des Menschen).

1. **Start:** 90.1 (Oberwelt) und 90.3 (Ende) parallel, getrennte Generatoren.
2. 90.2 nach beiden; parallel 93.1 (braucht nur das Ende) und 93.3.
3. 91.1, dann 91.2 und 91.3 parallel.
4. 92.1, 92.2, dann 92.3 (mit 93.1).
5. 93.2, 94.1, 94.2.
   Etappe 95 läuft neben 91 und 92 (eigene Dateien): 95.1 zuerst, dann 95.2, 95.3, 95.4 parallel; alles vor 94.2 (Handbuch, Fortschritte, Showcase gesammelt).
   Etappe 100: 100.1 (A' an gebauten Flüssen), dann 100.2, dann 100.3 und 100.4 parallel. Etappe 101 nach 100.1: 101.1 zuerst, dann 101.2, 101.3, 101.4 (nach 100.2) und 101.5 (nach 98.2) bis zu drei parallel. Beide Etappen ändern Oberwelt-Version 4 und müssen vor 94.2 und 94.3 fertig sein, weil Version 4 mit 1.2.0 eingefroren wird.
6. Etappe 96 (Aufräumen) nach allen Inhaltspaketen und 94.2: 96.1–96.5 bis zu drei parallel, dann 96.6.
7. Meilenstein 94.3: Release 1.2.0. Pakete landen in `dev`, `main` bekommt erst 1.2.0.

Riskant sind 91.1 (Boss mit mehrteiliger Trefferbox und Flugphasen) und 93.2 (Flug mit Vorhersage über Netz): beide beginnen mit einer kurzen Karte der berührten Stellen (Trefferbox und Kollision bei 91.1, Bewegung und Vorhersage bei 93.2) und teilen bei Bedarf weiter.

## Entscheidungen des Menschen (2026-11-10, zweite Runde)

1. **Kein Phantom.** Elytren repariert eine Ersatz-Zutat aus dem Ende: die **Leere-Membran** (neues Item, Rezept: geplatzte Chorusfrucht + Leerstaub, ergibt 2; Leerstaub siehe 10). Sie repariert Elytren am Amboss wie die Phantomhaut im Vorbild und ist die Brau-Zutat für den Trank „Sanfter Fall“ (fehlt bisher als Trank). Shulker lassen nur ihre Schale fallen.
2. **Eigener kurzer Abspann** nach dem Drachensieg: eigener Text, dann die Namen des Projekts und der Musik (Scott Buckley), überspringbar; danach Rückkehr zum Spawn wie im Vorbild.
3. **Zerstörung durch den Drachen unter `mobGriefing`** wie die Hydra; Endstein, Obsidian, Grundgestein und Eisengitter bleiben immer.
4. **Ein Paar Elytren je Endschiff**, auch im Mehrspieler (wer zuerst kommt).
5. **Texturen gesammelt in 94.2** (HD-Paket und realistischer Modus), wie beim Nether.
6. **Feuerwerk:** 93.2 bringt nur die Rakete (Papier + Schwarzpulver, Flugdauer 1–3) mit einfachem Effekt; Feuerwerkssterne (Farbe, Form, Spur, Funkeln) als eigenes kleines Paket nach 1.2.0.
7. **Flugtempo wie im Vorbild** (rund 30 Blöcke/s mit Raketen). 93.2 misst headless und im Fenster, ob Chunk-Laden und Meshing mitkommen; reicht es nicht, folgt ein eigenes Leistungspaket (Laden in Flugrichtung bevorzugt), das Spieltempo bleibt.
8. **Fortschritte in Reitern** (Oberwelt, Nether, Ende, eventuell Abenteuer und Landwirtschaft) ab 1.2.0, eigenes Paket 94.4; für 1.1.0 hängt 79.98 den Nether-Zweig in den einen Baum. **Mod-Kompatibilität:** der Reiter ist ein Datenfeld des Fortschritts (bzw. der Wurzel); Mods ohne das Feld landen in einem Standard-Reiter, Mods können eigene Reiter anlegen; die Namen der Fortschritte bleiben stabil (gespeicherter Fortschritt).
9. **Reihenfolge:** zuerst die Speicher-Pakete aus 79.96 (Klangbank int16, Menü-Registry, Partikel-Abschnitte), dann das Ende; QDoc 72.x und das Aufräumen 79.47/79.49 verschränkt nebenher.
10. **Milbe** (Gegenstück der Endermilbe, eigener Name und Aussehen): entsteht mit 5 % beim Werfen einer Schattenperle, Werte nach Vorbild, Schattenwandler greifen sie an; Beute **Leerstaub** (Zutat der Leere-Membran). Chorus lässt sich nach dem ersten Besuch zu Hause pflanzen, danach geht die Reparatur ohne weitere Reisen ins Ende.
11. **Nichts ineinander:** keine Shulkerkiste in einer Shulkerkiste, kein Rucksack in einer Shulkerkiste und keine Shulkerkiste im Rucksack.
12. **Vorführwelt mit Endportal:** fertiges Portal, Ankunft mit Stationen (Drache als Schaustück ohne Kampf, Shulker, Chorus, Endstadt-Ausschnitt); im Kreativmodus zusätzlich `/tp … in end`.
13. **Endertruhe je Spieler je Welt**, in der Spielerdatei der Welt.
14. **Kleinere Punkte wie im Vorbild** (Mensch 2026-11-10: „passt so, mach wie im Vorbild“): geworfene Perlen reisen durch Endtransitportale; der Drache hat feste Werte unabhängig von der Spielerzahl, die Bossleiste sehen alle auf der Hauptinsel; Welten aus 1.1.0 bekommen das Ende nach dem Umstieg ganz neu erzeugt; die Kartenvorschau des Endes ist eine Draufsicht auf die Inseln.
