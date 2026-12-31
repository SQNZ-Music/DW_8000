# DW8000

Software-Nachbau des achtstimmigen Hybrid-Synthesizers DW-8000 von 1985 als VST3 für Windows und macOS, auf dem Mac auch als AU. Dazu gibt es auf beiden Systemen eine Standalone-Version.

Hüllkurven, LFO, Auto Bend, Portamento, Anschlagsdynamik, Tonhöhenraster und Stimmenzuteilung folgen der Rechenweise der Original-Firmware. Filter, VCA und Delay sind Modelle. Was genau stimmt und was geschätzt ist, steht in [docs/TECHNIK.md](docs/TECHNIK.md).

## Installation

Die fertigen Pakete liegen unter **Releases**.

| System | Datei | Ziel |
|---|---|---|
| Windows | `DW8000.vst3` | `C:\Program Files\Common Files\VST3` |
| macOS | `DW8000.vst3` | `~/Library/Audio/Plug-Ins/VST3` |
| macOS | `DW8000.component` | `~/Library/Audio/Plug-Ins/Components` |

Die Mac-Version ist nicht notarisiert. Falls macOS sie blockiert, hilft im Terminal:

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/DW8000.vst3

## Wellen-ROMs laden

Die Original-Wellen sind **nicht** in diesem Repository. Ohne ROMs spielt das Plugin mit einfachen Ersatzwellen.

Im Plugin auf **LOAD WAVE ROMS** klicken und die Dateien oder ihren Ordner auswählen, oder sie auf das Fenster ziehen. Dateinamen sind egal, erkannt wird der Inhalt. Das Plugin merkt sich die ROMs dauerhaft.

- Standard, Wellen 1–16: HN613256P-T70, -T71, -CB4, -CB5
- Expansion, Wellen 1–16: EXP-1, EXP-3, EXP-2, EXP-4

## Bedienung

- **Parameter:** Im Raster ziehen, mit dem Mausrad drehen oder per Doppelklick zurücksetzen. Wie am Gerät geht auch PARAMETER, dann zwei Ziffern, dann der EDIT-Regler.
- **Programmer:** OPEN PROGRAMMER unten links klappt für jeden Parameter einen Fader auf. Mausrad ändert in Einzelschritten, Doppelklick holt den gespeicherten Wert zurück (blaue Marke).
- **Zufallsklänge:** SOUND TYPE wählt die Art (Bass, Lead, Pad, Keys, Pluck, Brass, Effect oder beliebig), RANDOM erzeugt einen neuen Klang, VARIATION wandelt den aktuellen ab, AMOUNT bestimmt wie stark. BACK geht bis zu 50 Schritte zurück. Ein Klick auf eine Gruppenüberschrift im Programmer sperrt die Gruppe gegen Änderungen durch den Zufall. Behalten: WRITE und eine Programmnummer.
- **Programme:** PROGRAM und zwei Ziffern (11 bis 88). Mit BANK HOLD reicht die zweite Ziffer.
- **Speichern:** WRITE, dann die Programmnummer. Die 64 Programme werden mit dem DAW-Projekt gesichert.
- **Wellenbilder:** Klick wählt die Welle für OSC 1, Rechtsklick die für OSC 2.
- **ANALOG:** Auf 0 gilt der Werksabgleich. Weiter oben unterscheiden sich die acht Stimmen in Filter, Resonanz, Lautstärke und Hüllkurvenzeit, und der Filter driftet langsam. Bei 100 % weicht der Filter einzelner Stimmen bis zu sechs Halbtöne ab, dazu kommt die Drift. Das ist eine Zugabe, die es am Original nicht gibt.
- **Joystick:** links/rechts Pitch Bend, oben LFO auf Tonhöhe, unten LFO auf Filter.
- **SysEx:** IMPORT SYX lädt Programm-Dumps des Originals. Ein einzelner Dump landet im Edit-Speicher, eine Bank ersetzt die Programme ab 11. EXPORT SYX schreibt das aktuelle Programm. SysEx enthält keine Programmnamen.

MIDI: Pitch Bend, CC1 (OSC-Modulation), CC2 (VCF-Modulation), CC7, CC64, CC65, Aftertouch, Program Change, SysEx-Dump (40H), Parameteränderung (41H), Dump-Anforderung (10H), Programm speichern (11H).

## Selbst bauen

Mac, lädt oder aktualisiert den Quelltext und legt ein Installationspaket auf den Schreibtisch (Xcode und CMake nötig):

    { [ -d ~/DW_8000 ] || git clone https://github.com/SQNZ-Music/DW_8000.git ~/DW_8000; } && cd ~/DW_8000 && git pull && ./build-mac.sh --pkg ~/Desktop/DW8000-macOS.pkg

`./build-mac.sh` ohne Option installiert VST3 und AU direkt, ohne Paket.

Allgemein:

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    cmake --build build --config Release --target dw_tests

Ein Tag wie `v0.1.0` erzeugt automatisch ein Release mit beiden Paketen.

## Rechtliches

Unabhängiges Projekt ohne Verbindung zu Korg. Das Plugin nutzt [JUCE 8](https://juce.com), das unter AGPLv3 oder einer kommerziellen Lizenz steht. Das gilt auch für die Weitergabe dieses Plugins.
