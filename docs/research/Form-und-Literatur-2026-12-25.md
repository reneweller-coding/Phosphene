# Form, Bass und Klangvorrat im Psytrance: Literatur und Messung (25.12.2026)

Auftrag des Nutzers: den Stand der Literatur zur Song-Generierung studieren und Arrangement, Melodik, Harmonik und Rhythmik
daran anpassen, dazu deutlich mehr Presets.

## Was die Literatur sagt

| Thema | Befund | Quelle |
|---|---|---|
| Wiederholung | in Songs kommt eine Phrase in über der Hälfte der Fälle sofort wieder; neu sind 15 bis 35 % des Materials | Dai, Yu, Dannenberg 2022 |
| Spannung im Clubtrack | Spannung entsteht durch Hinzufügen; gelöst wird sie, wenn der ganze Grundgroove zurückkommt; der Weg dahin wechselt (Snare-Wirbel, Kick-Wirbel, Sweep, Pause) | Iler 2011 (22 transkribierte Stücke) |
| Höhepunkt | Wegnehmen und Zurückkehren von Bass und Kick löst die stärkste Reaktion aus | Solberg 2014; Solberg und Dibben 2019 |
| Groove | mittlere Synkopierung macht am meisten Lust auf Bewegung | Witek u. a. 2014 |
| Schichten | Tracks bauen sich aus wenigen Schleifen, die ein- und ausgeschaltet werden | López-Serrano u. a. 2016; Smith 2021 |
| Hierarchie | erst Form, dann Akkorde, dann Melodie hält ein Stück über seine ganze Länge zusammen | Whole-Song Hierarchical Generation, ICLR 2024 |
| Geschichte des Stils | Goa: viele melodische Schichten; später Reduktion auf Bass, Textur und Effekte | Cole und Hannan 1997 |

Eine Korpusstudie zum Arrangement von Psytrance habe ich nicht gefunden. Was Bass und Töne angeht, ist die Messung an den
MIDI-Packs des Nutzers die Grundlage (nur Statistik, keine Noten übernommen).

## Gemessen

| Bass | Packs (60 zu acht, 250 zu zwei Takten) | Phosphene vorher |
|---|---|---|
| Tonklassen | 3 bis 4 | 2 |
| Anteil der Tonika | 67 bis 75 % | 98 % |
| Ton folgt sich selbst | 30 bis 41 % | 91 % |
| Sprünge ab einer Quarte | 34 bis 39 % | unter 8 % Oktaven |
| Aufbau | zwei Takte im Wechsel (AB AB), gleicher Rhythmus | ein Takt |

## Was jetzt anders ist

- Der Bass spielt eine Linie über zwei Takte aus Rollen (Tonika, Oktave, erster und zweiter fremder Ton), je Stil anders
  gewichtet (`BassLine.h`). Die Gewichte der Stile sind ein Urteil, keine Messung.
- 136 neue Presetgruppen und zwölf gezeichnete Wavetables; der Komponist zieht aus allen Gruppen (vorher höchstens 16 je Synth).
- Im vierten Takt einer Phrase darf der Lead die erste Hälfte seiner Zelle zweimal sagen (`CellOpE::ECHO_HALF`).

## Nachtrag: die Literaturliste des Nutzers (26.12.2026)

| Quelle | Gelesen | Befund | Phosphene |
|---|---|---|---|
| Farrell, "Psychedelic style and embodiment in psytrance", Diss. Sussex 2019 (Figshare 2023) | nur Abstract und die Zusammenfassung des Nutzers; die Seite der Arbeit wies den Browser ab (403) | schnelle, wiederholte Bassmuster gegen Klanglandschaften aus Textur, Geräusch und Mediensample; Raum, Ort und verkörperte Erfahrung prägen den Stil | rollender Bass, Bett, Stimmen, Field Recordings und Filterbögen gab es. **Neu:** das Arp kreist um den Hörer (`orbitControls`) |
| Gilli, "Überwältigende Gestaltverläufe", SAMPLES 21, 2023 | nur Abstract (die Seiten der PDF sind Bilder) | zwei Gestalten: die einfache aus Aufbau und Drop und die komplexe aus geschichteten Synthesizer-Mustern, die für Psytrance typisch ist | Schichten kommen je acht Takte dazu (Form.h), das Arp läuft auch in 3/16 gegen den Takt; das Kreisen trennt eine Schicht zusätzlich von den anderen |
| Butler, "Unlocking the Groove", 2006; "Playing with Something That Runs", 2014 | Sekundärzitat | Hypermetrik in 8, 16 und 32 Takten, Schichten werden zu- und weggeschaltet | Bauprinzip der Form seit Phase 5 |
| Solberg 2014 | Abstract; der Nachfolger Solberg und Dibben 2019 ganz | Kick und Bass weg und wieder da, Riser, Wirbel, große Frequenzwege | seit Phase 5 Regeln mit Messung |
| Faraldo, Gómez, Jordà, Herrera 2016 | ja | in EDM liegen die zwölf Grundtöne fast gleich verteilt | bewusst nicht übernommen: Phosphene bevorzugt E bis A, weil der Grundton des Basses dort im Band der Kick liegt |

**Das Kreisen** (`Composer::orbitControls`): in sechs von zehn Tracks mit Arp wandert es in 4, 8 oder 16 Takten von Seite zu
Seite und, um ein Viertel versetzt, von nah nach fern (`poly.pan`, `poly.distance`). Wie weit, folgt `compose.sound_variation`;
bei 0 steht es still. Dass gerade das Arp kreist und wie oft, ist ein Urteil, keine Messung.

## Quellen

- Farrell 2019: https://sussex.figshare.com/articles/thesis/Psychedelic_style_and_embodiment_in_psytrance/23472695
- Gilli 2023: https://gfpm-samples.de/samples/article/view/305
- Faraldo u. a. 2016: https://repositori.upf.edu/items/7ed52987-edb2-48a6-90e6-674a34a54ed0
- Dai, Yu, Dannenberg 2022: https://arxiv.org/abs/2209.00182
- Iler 2011: https://digital.library.unt.edu/ark:/67531/metadc103332/
- Solberg 2014: https://dj.dancecult.net/index.php/dancecult/article/download/451/457
- Solberg und Dibben 2019: https://eprints.whiterose.ac.uk/145911/
- Witek u. a. 2014: https://doaj.org/article/743d9013fbde436999b78a244c718d37
- López-Serrano u. a. 2016: https://archives.ismir.net/ismir2016/paper/000065.pdf
- Smith 2021: https://mtosmt.org/issues/mto.21.27.2/mto.21.27.2.smith.html
- Whole-Song Hierarchical Generation, ICLR 2024: https://proceedings.iclr.cc/paper_files/paper/2024/file/39d239a30bb40536a5e4e78b5780ba82-Paper-Conference.pdf
- Cole und Hannan 1997: https://journal.equinoxpub.com/PB/article/view/16754
