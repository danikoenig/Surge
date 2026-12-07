# Surge

Sweep- und Transition-Generator als Instrument-Plugin, by Dani Koenig.

Surge erzeugt Riser und Downlifter aus Rauschen (White, Pink, Brown) mit Filter-Sweep, synchron zum Host-Tempo. Der Sound wird bei jeder Aenderung vorgerendert. Was du hoerst, ist exakt das, was du exportierst: per Drag-and-Drop landet es als WAV direkt im Arrangement.

## Bedienung

- Zwei Felder: links **Rise** (leise nach laut), rechts **Fall** (laut nach leise).
- Die zwei Punkte in jedem Feld ziehen den Cutoff am Anfang und am Ende. Doppelklick setzt zurueck.
- **Curve** biegt den Verlauf von Cutoff und Lautstaerke.
- **Length**: 1/4 bis 8 Takte, bezogen auf Host-Tempo und Taktart.
- MIDI: Noten unter C3 (60) spielen Rise, ab C3 spielen Fall. Alternativ die Play-Knoepfe.
- **Drag to arrangement** auf eine Audiospur ziehen. Die Datei wird als 24-bit-WAV in `~/Music/Surge` gespeichert.

## Build

macOS Apple Silicon, CMake und Xcode-Tools:

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Formate: VST3, AU, CLAP, Standalone. GitHub Actions baut bei jedem Push und legt ein Zip als Artefakt ab.

## Geplant

- Eigene Samples als Quelle
- Tonale Riser (Saw/Pitch)
- Impacts und Reverse-Reverb-Stinger
