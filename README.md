# Surge

Sweep- und Transition-Generator als Instrument-Plugin, by Dani Koenig.

Surge erzeugt Riser und Downlifter aus Rauschen (White, Pink, Brown) mit Filter-Sweep, synchron zum Host-Tempo. Der Sound wird bei jeder Aenderung vorgerendert. Was du hoerst, ist exakt das, was du exportierst: per Drag-and-Drop landet es als WAV direkt im Arrangement.

## Bedienung

- Drei Felder: **Rise** (leise nach laut), **Fall** (laut nach leise) und **Impact** (Boom, Hit, Crash).
- Die zwei Punkte in jedem Feld ziehen den Cutoff (Rise, Fall) bzw. die Tonhoehe (Impact) am Anfang und am Ende. Doppelklick setzt zurueck.
- **Curve** biegt den Verlauf, beim Impact bestimmt **Glide** die Geschwindigkeit des Pitch-Drops. **Reverse** spielt den Impact rueckwaerts.
- **Length** und **Tail** pro Feld, bezogen auf Host-Tempo und Taktart. Der Tail ist Hall hinter dem Ende und wird ins File gerendert.
- MIDI: Noten unter C3 (60) spielen Rise, C3 bis B3 spielen Fall, ab C4 spielen Impact. Alternativ die Play-Knoepfe.
- **Drag to arrangement** auf eine Audiospur ziehen. Die Datei wird als 24-bit-WAV in `~/Music/Surge` gespeichert.

## Build

macOS Apple Silicon, CMake und Xcode-Tools:

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Formate: VST3, AU, CLAP, Standalone. GitHub Actions baut bei jedem Push und legt ein Zip als Artefakt ab.

## Geplant

- Eigene Samples als Quelle
- Tonale Riser (Saw/Pitch)
