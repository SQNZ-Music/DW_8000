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

## An Aufnahmen eines echten Geräts gemessen

Referenz sind 18 Stereoaufnahmen der Werksprogramme aus Bank A zusammen mit den Programmdaten vom Werksband. Ausgewertet wurden einzeln gespielte Töne: Obertöne der Aufnahme gegen Obertöne der ROM-Welle.

| Bereich | Ergebnis |
|---|---|
| Filtertyp | 4-Pol-Tiefpass, Kurve bis etwa −50 dB bestätigt |
| Filterfrequenz | 24 000 Hz × 2^((CV − 256) / 24), CV = (Cutoff + 1) × 4 + Tracking. Unsicherheit etwa ±10 % |
| VCF-Hüllkurve | Faktor 0,8 auf den 8-Bit-Wert, höchstens rund 8,4 Oktaven. Unsicherheit etwa ±10 % |
| Resonanz | Rückkopplung k = 4,25 × (R / 31)^2,1. Bis etwa Wert 7 kaum hörbar, Eigenschwingung kurz vor 31 |
| Vibrato | etwa ±1,1 Halbtöne bei voller Tiefe |
| LFO-Frequenz | 5,55 Hz gemessen, 5,61 Hz berechnet |
| Delay-Ausgänge | links trocken minus Delay, rechts trocken plus Delay |
| Delay-Zeit | 4 ms × (2^TIME − 0,178) × Verhältnis. FACTOR 0 / 7 / 11 / 15 = 0,565 / 0,787 / 0,927 / 1,062 |
| Delay-Klang | ein Pol bei 4,9 kHz und 6. Ordnung bei 7,63 kHz, unabhängig vom Takt |
| Delay-Pegel | 1,1 dB unter dem trockenen Signal bei Stufe 15 |

Beim direkten Vergleich einzelner Töne bleibt eine mittlere Abweichung von etwa 4,5 dB je halber Oktave. Ein großer Teil davon sind Schwebungen der beiden Oszillatoren, deren Phase bei jedem Anschlag zufällig ist.

## Noch geschätzt

- Umschaltpunkte der acht Oktavtabellen.
- Verstärkung der 16 Anschlagsstufen: linear angenommen.
- Pegelverlust bei hoher Resonanz, Sättigung und Rauschpegel.
- Delay-Takt bei extremer Modulation.

## Wellen-ROM

Jeder Chip enthält vier Wellen zu 8192 Byte, 8 Bit ohne Vorzeichen, Mitte 127: zwei Tabellen mit 2048, zwei mit 1024 und vier mit 512 Samples. Jede Tabelle ist genau eine Periode, die Obertonzahl sinkt mit der Oktave.

## Nicht nachgebildet

Kassetten-Interface, Speicherschutz und die MIDI-Einstellungen für Kanal und Datenfilter. Das Plugin empfängt auf allen Kanälen. Die Parameterliste und das SysEx-Format sind mit dem Bedienungshandbuch abgeglichen.
