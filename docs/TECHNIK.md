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
| Key Assign | Poly 1 rotiert, Poly 2 nimmt die erste freie Stimme, Unison 1 triggert immer neu, Unison 2 nur bei der ersten Taste |
| Anschlag | 4-Bit-Stufen aus den Originaltabellen |
| Delay-Regler | Effect Level und Feedback mit 10-dB- und 2-dB-Stufen, 0 bis −50 dB und aus |
| SysEx | Reihenfolge und Wertebereiche der 51 Programmbytes |

## An Aufnahmen eines echten Geräts gemessen

Die Stereoaufnahmen trennen trockenen Klang (Mitte) und Delay (Seite) sauber.

- Ausgänge: links trocken minus Delay, rechts trocken plus Delay.
- Frequenzgang des Delays: unabhängig von der Verzögerungszeit, ein Pol bei 4,9 kHz und 6. Ordnung bei 7,63 kHz, Abweichung höchstens 0,4 dB bis 10 kHz.
- Pegel: 1,1 dB unter dem trockenen Signal bei höchster gemessener Stufe, die 2-dB-Stufen aus der Firmware passen.

## Modelliert oder geschätzt

Diese Werte entstehen in Analogtechnik oder Spezialchips und stehen nicht in der Firmware. Sie sollten mit einem echten Gerät abgeglichen werden.

- Filter: 4-Pol-Tiefpass mit Sättigung. Die Skalierung mit 24 Schritten pro Oktave folgt aus dem Keyboard Tracking und passt zum Service-Abgleich, bei dem Cutoff 32 und 44 zwei Oktaven auseinanderliegen. Absolute Frequenz, Resonanzverlauf und Reichweite der VCF-Hüllkurve (10 Oktaven bei Intensität 31) sind geschätzt.
- Umschaltpunkte der acht Oktavtabellen: an die Obertonzahl der ROM-Tabellen angelehnt.
- Vibrato-Hub: ±4 Halbtöne bei maximaler Modulation.
- Verstärkung der 16 Anschlagsstufen: linear angenommen.
- Delay: 4 bis 512 ms mit variablem Takt, 12 Bit. Die genaue Kurve von FACTOR ist geschätzt.
- Arpeggiator-Tempobereich: 1 bis 20 Schritte pro Sekunde.

## Geplanter Abgleich

Referenz sind Aufnahmen der Werksprogramme eines echten Geräts zusammen mit den passenden SysEx-Daten. Damit lassen sich Grundfrequenz und Resonanz des Filters, Hub der VCF-Hüllkurve, Anschlagsstufen, Vibrato-Hub sowie Bandbreite und Pegel des Delays anpassen.

## Wellen-ROM

Jeder Chip enthält vier Wellen zu 8192 Byte, 8 Bit ohne Vorzeichen, Mitte 127: zwei Tabellen mit 2048, zwei mit 1024 und vier mit 512 Samples. Jede Tabelle ist genau eine Periode, die Obertonzahl sinkt mit der Oktave.

## Nicht nachgebildet

Kassetten-Interface, Speicherschutz und die MIDI-Einstellungen für Kanal und Datenfilter. Das Plugin empfängt auf allen Kanälen. Das vollständige Handbuch war beim Bau nicht abrufbar. Die Parameterliste stammt aus der Firmware und aus Auszügen von Bedienungs- und Serviceanleitung.
