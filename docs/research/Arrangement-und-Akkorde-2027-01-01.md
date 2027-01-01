# Arrangement und Akkorde in Psytrance und Goa (01.01.2027)

Anlass: eine eigene Untersuchung der Makro- und Mikrostruktur im Stil von Pleiadians, Astrix, 1200 Micrograms und Astral
Projection, und der Vergleich mit dem, was Phosphene wirklich komponiert. Quellen sind in Güteklassen geteilt: **A** gemessen
oder wissenschaftlich geprüft, **B** Aussage von Produzenten oder Fachpresse, **C** Ratgeber, Forum und Einzelmeinung; **D** ist
eigener Schluss.

## 1. Was Phosphene bis dahin komponierte

* jedes Stück in jedem Stil mit demselben Ablauf: Intro, Groove, Aufbau, Drop, Break, großer Aufbau, zweiter Drop, Outro;
* im großen Break in jedem Stil i–bVI–bVII–i, oder ein gehaltener Akkord, wo die Tonart das nicht hergibt. Harmonisch Moll,
  beide Hijaz-Modi und Dorisch hatten dort also gar keine Harmonie;
* ein einziges Lead-Thema je Stück;
* alle 256 Werks-Sets begannen in Fis phrygisch.

## 2. Was die Platten zeigen

Eigene Messung an 121 Stücken mit durchgehender Kick (A). Von den Pleiadians lag nur ein Stück vor; für sie stehen
Beschreibungen (C). Die Akkorderkennung an fertigen Mischungen ist grob, die Form ist sicherer.

| | 1200 Micrograms (25) | Astral Projection (55) | Astrix (10) | Infected Mushroom, früh (18) | Juno Reactor (13) |
|---|---|---|---|---|---|
| Länge | 7,7 min, 266 Takte | 8,1 min, 287 Takte | 7,7 min, 272 Takte | | |
| Kick ab Takt | 24 | 16 | 38 | 21 | 22 |
| Breaks ab vier Takten je Stück | 2,7 | 1,5 | 3,5 | 3,6 | |
| Stücke ohne Break | | 27 % | | | 46 % |
| längster Break | 16 Takte bei 59 % | 16 Takte bei 60 % | 28 Takte bei 58 % | 18 Takte bei 53 % | 7 Takte |
| ohne Kick | 19 % | 9 % | 31 % | 22 % | 6 % |
| Bass auf dem Grundton | 86 % | 91 % | 85 % | 80 % | 79 % |

## 3. Was die Literatur sagt

| Punkt | Befund | Güte, Quelle |
|---|---|---|
| Goa: Akte | zwei bis vier, durch Atempausen getrennt | C, [IFO](https://www.psynews.org/forums/topic/71889-pleiadians-ifo-identified-flying-object-3cd/), [Dancing Galaxy](https://www.psynews.org/forums/topic/34607-astral-projection-dancing-galaxy/) |
| Goa: Zeitpunkte | erster Lead bei 22 %, Hauptthema bei 42 bis 45 %, Atempause bei 49 %, Höhepunkt bei 79 % (Mediane aus 9 bis 15 Beschreibungen) | D aus C |
| Goa: Schluss | spiegelt den Aufbau und endet ohne Beat; alle acht Takte ändert sich etwas | A, [Goa School](https://www.psynews.org/forums/topic/47654-goa-school/) (nach Cole und Hannan 1997) |
| Goa: Snarewirbel und Drop als Hauptform | untypisch | B, [Myloops](https://www.myloops.net/producing-goa-trance-melodies-and-sequences) |
| Full-On: Hauptbreak | bei 45 %, oder bei etwa 66 %, wenn er melodisch ist; 32 Takte | B, [WTF](https://wtfplugins.com/en/learn/psytrance-track-structure/), [Bonedo](https://www.bonedo.de/artikel/crashkurs-psytrance-produzieren-4-vocals-arrangement-mixing/) |
| Full-On: kurzer Break | 16 Takte bei 78 %, vor dem letzten Teil | B, [WTF](https://wtfplugins.com/en/learn/psytrance-mini-break/) |
| Full-On: Teil B | braucht neue Basstöne | B, [WTF](https://wtfplugins.com/en/learn/psytrance-part-b/) |
| Progressive | kein großer Höhepunkt | B, [Daniel Lesden](https://azblog.me/text/126-what-is-progressive-daniel-lesden) |
| Harmonie | sehr einfach, oft im ganzen Stück ruhend | A, [Charles 2019](https://research-information.bris.ac.uk/ws/portalfiles/portal/189626890/Final_Copy_2019_01_31_Charles_C_PhD.pdf) |
| Akkorde: Ort und Dauer | in Intro und Break, vier oder acht Takte je Akkord; im Drop einer, der Bass bleibt auf dem Grundton | B, [WTF](https://wtfplugins.com/en/learn/psytrance-chords/) |
| Akkorde: wirksam | I–bII–iv, I–iv–bvii–iv, und bII–I als die prägende Wendung | B, [WTF](https://wtfplugins.com/en/learn/psytrance-chords/), [WTF](https://wtfplugins.com/en/learn/phrygian-dominant-scale/) |
| Wiederholung | gefällt als AABB–AABB oder ABCD–ABCD; gebrochene Muster fallen ab (Uplifting Trance) | A, [Agres et al. 2017](https://doi.org/10.3389/fpsyg.2016.01999) |
| Lage | enge Akkorde mit Grundtönen unter C3 klingen rau | A, [Eerola und Lahdelma](https://doi.org/10.3758/s13423-021-02033-5) |

## 4. Was daraus geworden ist

* **Elf Formen** (`Form.cpp`, `Templates`), je Stil gewichtet (`Style.cpp`). Die Zwei-Drop-Form nach der Vorgabe vom 19.09.2026
  bleibt für jeden Stil eine davon.

  | Stil | Formen und Gewichte |
  |---|---|
  | Goa | Akte .45, Aufstieg ohne Break .30, zwei Drops .25 |
  | Full-On | zwei Drops .35, zwei Breaks (Astrix) .30, drei Wellen (1200 Micrograms) .20, kurzer Break .15 |
  | Progressive | zwei Drops .60, eine Linie .40 |
  | Dark Forest | zwei Drops .50, zwei Läufe um einen Halt von acht Takten .50 |
  | Hi-Tech | zwei Drops .40, drei Wellen .35, zwei Läufe .25 |

* **Zweites Thema** (`Melody.cpp`, `secondTheme`): eigener Lead mit eigener Gegenstimme hinter der Wende; dazu eine zweite Basslinie.
  In Goas Akten sammelt der letzte Aufbau nur, ohne Snarewirbel und Riser.
* **Akkorde im Hauptbreak** (`MelodyHarmony.cpp`, `BreakLoops`): vierzehn Folgen mit Gewichten je Stil, vier oder acht Takte je
  Akkord; die dunklen Stile halten öfter einen. Fünf weitere Folgen für die Drops.
* **Der Bass bleibt öfter zu Hause** (`HomeChance`, `HoldBackChance`): das Pendel stand die Hälfte der Zeit auf seinem zweiten
  Akkord, jetzt meist drei Blöcke auf dem Grundton und nur den vierten auf dem anderen. Eine Mollschleife deutet die erste
  Hälfte des Stücks nur an, ganz läuft sie hinter der Wende. Der Bass geht dabei weiter mit dem Pad.
* **bII in den Pads**: nach der Regel vom 25.09.2026 spielen die Pads keine kleine None. Auf der bII steht darum weiter ein
  Ersatz (Grundton, kleine Sexte und Mollterz), nicht der Durdreiklang, den die Quellen meinen.
* **Filter** der Linien bewegen sich jetzt auch in den Grooves, die in den neuen Formen länger sind.
* **Tempo und Sets**: jedes Werks-Set beginnt in Tonart, Modus und Tempo seines Stils; ein Gast aus einem anderen Stil bleibt
  innerhalb von 8 BPM; Hi-Tech 165 ± 4 BPM. Die Tempofenster der übrigen Stile sind die vorgegebenen.
* **Schlagzeugmuster und -klänge** sind unverändert; wo Abschnitte andere Längen haben, liegen Fills an anderen Takten.

## 5. Nachmessung

Sechs Stücke je Stil, 256 Takte, vorher und nachher. Bei so wenigen Stücken sind kleine Unterschiede Zufall.

| | Goa | Full-On | Progressive | Dark Forest | Hi-Tech |
|---|---|---|---|---|---|
| Breaks je Stück | 3,0 → 2,7 | 2,5 → 2,8 | 3,2 → 2,8 | 1,3 → 1,8 | 5,0 → 5,0 |
| Bass auf dem Grundton, % | 71 → 71 | 66 → 70 | 63 → 73 | 88 → 87 | 87 → 88 |
| Höhepunkt über dem ersten Drop, LU | 1,09 → 1,04 | 1,07 → 1,04 | 0,98 → 1,12 | 1,18 → 1,33 | 1,06 → 1,11 |
| ... über 1,5 kHz, dB | 1,7 → 1,5 | 1,6 → 1,2 | 1,6 → 0,9 | 1,6 → 1,6 | 1,3 → 1,3 |

`harmonycheck` über 40 Stücke: 1,3 % der Zeit Reibung, im schlechtesten Stück 3,7 %; der Bass liegt zu 94 % im Akkord.

## 6. Was offen bleibt

* **Der Bass wandert noch etwas mehr als auf den Platten.** An den Partituren von 24 Stücken je Stil steht er im Median 70 % der
  Takte auf dem Grundton (Goa; Full-On und Progressive 71, Dark Forest 90, Hi-Tech 93), vor der Änderung an Pendel und
  Schleifen waren es 58, 56 und 52 (77 und 85). Die Platten von 1200 Micrograms, Astral Projection und Astrix haben 85 bis 91.
  Der Rest kommt aus der Basslinie selbst: in drei von zehn Loops der Sample-Pakete steht jeder zweite Takt auf einem anderen
  Ton, und das ist so gewollt.
* **Der Höhepunkt ist nicht stärker geworden**, und in Full-On und Progressive hebt er sich in den Höhen weniger vom ersten Drop
  ab als vorher. In Progressive passt das zu den Quellen, in Full-On nicht unbedingt. `testClimax` prüft seitdem fünf
  Stücke je Stil statt eines und hat weitere Grenzen als vorher.
* Der Goa-Schluss ohne Beat fehlt. Er passte nur ans Ende eines Sets, weil davor übergeblendet wird.
* Verzierungen wie Triller und Triolen in Goa-Leads, Akzente 3+3+3+3+4 und Linien aus zwölf Schritten gegen den Takt fehlen.
* Die Zeitpunkte in Goa beruhen auf Beschreibungen, nicht auf Messungen. Charles 2019 behandelt vor allem die dunkleren Stile.
