# Technik

Grundlage sind die Firmware 1.3 (HD6303X, 16 KB ab C000H) und die acht Wellen-ROMs. Die Firmware wurde disassembliert, ihre Rechenwege stecken in `src/Engine.h`. Die Firmware selbst ist nicht enthalten.

## Aus der Firmware übernommen

| Bereich | Befund |
|---|---|
| Steuertakt | 13 920 Zyklen bei 2 MHz = 6,96 ms für alle Hüllkurven und den MG |
| Tonhöhe | 64 Schritte pro Halbton, 16-Bit-Inkrement, Frequenz = Inkrement × 25 000 / 65 536 Hz. Tiefe Töne sind dadurch leicht gerastert |
| Detune | 0, 1, 3, 5, 8, 10, 16 Schritte (maximal 25 Cent) plus 1 Schritt im Inkrement |
| Hüllkurven | Attack und Slope linear, Decay und Release exponentiell mit 8-Bit-Pegel. Attack 31 dauert 11,7 s |
| Auto Bend | linear in Halbtönen, höchstens 24 Halbtöne |
| Portamento | konstante Geschwindigkeit, ein Schritt alle 13,92 ms |
| MG | Periode = 1024 / Tabellenwert Takte, also 7,1 s bis 28 ms. Die Verzögerung startet nur mit der ersten gehaltenen Taste neu |
| Key Assign | Poly 1 rotiert, Poly 2 nimmt die erste freie Stimme, Unison 1 triggert immer neu, Unison 2 nur bei der ersten Taste. In Unison sind die Stimmen um −3, −2, −1, 0, 1, 2, 3 und 0 Schritte verstimmt |
| Anschlag | 4-Bit-Stufen aus den Originaltabellen |
| Delay-Regler | Effect Level und Feedback mit 10-dB- und 2-dB-Stufen, 0 bis −50 dB und aus |
| SysEx | Reihenfolge und Wertebereiche der 51 Programmbytes |

## Aus dem Service-Manual

| Bereich | Wert |
|---|---|
| Filterabgleich | Eigenschwingung 523 Hz bei Cutoff 32 und 2093 Hz bei Cutoff 44. Daraus folgt 18 793 Hz × 2^((CV − 256) / 24) |
| Filterausgang | 24 dB pro Oktave (NJM2069, Pin „−24 dB OUT“) |
| VCF-Hüllkurve | gleicher Maßstab wie der Cutoff-Wert: 3,48 kΩ mit Faktor 1 gegen 1,74 kΩ mit Faktor 2 |
| Anschlag | lineares 4-Bit-Netzwerk als Referenz des Wandlers, Verstärkung = Stufe / 15 |
| Pegel | Oszillator 0,7 Vss, Eigenschwingung 0,9 Vss, Rauschen −15 dBm |
| Glättung | VCF-Steuerspannung 0,65 ms, VCA 1,34 ms |
| Ausgangsstufe | Absenkung um 3,7 dB oberhalb von rund 400 Hz (6,8 kΩ parallel zu 13 kΩ + 27 nF), danach Tiefpass 19 kHz mit Q 0,98. Auf der Delay-Platine folgen für das trockene Signal zwei Pole bei 26,8 kHz (27 kΩ / 220 pF) |
| Delay-Takt | 20,0 kHz bei FACTOR 15, 35 bis 40 kHz bei FACTOR 0 |
| Oszillatoren | 50 kHz Abtastrate, Tabellen mit 320, 160, 80, 40, 20, 10, 5 und 2 Obertönen |

Der Test `dw_tests` prüft Filterfrequenzen und Pegelverhältnis gegen diese Vorgaben.

## An Aufnahmen eines echten Geräts gemessen

Referenz sind 18 Stereoaufnahmen der Werksprogramme aus Bank A zusammen mit den Programmdaten vom Werksband.

| Bereich | Ergebnis |
|---|---|
| Filtertyp | 4-Pol-Tiefpass, Kurve bis etwa −50 dB bestätigt |
| Resonanz | Rückkopplung k = 4,25 × (R / 31)^2,1. Bis etwa Wert 7 kaum hörbar, Eigenschwingung kurz vor 31 |
| Vibrato | etwa ±1,1 Halbtöne bei voller Tiefe |
| LFO-Frequenz | 5,55 Hz gemessen, 5,61 Hz berechnet |
| Delay-Ausgänge | links trocken minus Delay, rechts trocken plus Delay |
| Delay-Zeit | 4 ms × (2^TIME − 0,178) × Verhältnis. FACTOR 0 / 7 / 11 / 15 = 0,565 / 0,787 / 0,927 / 1,062 |
| Delay-Klang | ein Pol bei 4,9 kHz und 6. Ordnung bei 7,63 kHz, unabhängig vom Takt |
| Delay-Pegel | 1,1 dB unter dem trockenen Signal bei Stufe 15 |

Die Oszillatoren starten mit zufälliger Phase, wie die frei laufenden Phasenregister des Originals. Gleichmäßig verteilte Startphasen löschen in Unison den Grundton aus.

Vergleich einzelner Töne je Oktave von 60 Hz bis 8 kHz, gemittelt über acht Zufallsphasen: 11 Brass Delay höchstens 1,7 dB, 66 Synth Bass 1 höchstens 2,1 dB, 17 Modular Lead höchstens 4,4 dB. 25 Clavinet weicht stärker ab. Die Anschlagstärken der Aufnahmen sind nicht bekannt und wurden je Ton passend gewählt.

Programme mit Akkorden wurden je Zeitfenster mit allen Noten gleichzeitig angepasst, die Filteröffnung blieb dabei frei. Beitrag der Filterhüllkurve in Reglerschritten (24 je Oktave, Mittelwert der Fenster):

| Programm | gemessen | Firmware nach 0,4 s und 1,5 s |
|---|---|---|
| 11 Brass Delay | 132 | 174 und 150 |
| 15 Strings 1 | 18 | 18 und 13 |
| 26 Jazz Organ 1 | 18 | 6 und 0, anfangs bis 63 |
| 35 Voice | 30 | 26 und 24 |

Die Firmware-Werte gelten für vollen Anschlag, bei schwächerem sind sie kleiner. 13 CX-3 und 34 Choir streuen in dieser Messung zu stark für eine Aussage. 16 Slap Bass liegt von 60 Hz bis 7,7 kHz auf etwa 3 dB genau im Bereich zwischen den Anschlagstärken 100 und 127 des Plugins. Nur der Ausklang ab etwa 0,26 s ist in der Aufnahme bei 1 bis 2 kHz 5 bis 8 dB heller. Darüber bestimmt das Rauschen der Aufnahme den Pegel.

## Noch geschätzt

- Umschaltpunkte der acht Oktavtabellen.
- Pegelverlust im Bass bei hoher Resonanz.
- Delay-Takt bei extremer Modulation und Nachklangdauer bei FEEDBACK 15.

## Wellen-ROM

Jeder Chip enthält vier Wellen zu 8192 Byte, 8 Bit ohne Vorzeichen, Mitte 127: zwei Tabellen mit 2048, zwei mit 1024 und vier mit 512 Samples. Jede Tabelle ist genau eine Periode, die Obertonzahl sinkt mit der Oktave.

## Nicht nachgebildet

Kassetten-Interface, Speicherschutz und die MIDI-Einstellungen für Kanal und Datenfilter. Das Plugin empfängt auf allen Kanälen. Die Parameterliste und das SysEx-Format sind mit dem Bedienungshandbuch abgeglichen.
