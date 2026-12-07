# Surge

Sweep- und Transition-Generator als Instrument-Plugin, by Dani Koenig.

Surge erzeugt Riser und Downlifter aus Rauschen (White, Pink, Brown) mit Filter-Sweep, synchron zum Host-Tempo. Der Sound wird bei jeder Aenderung vorgerendert. Was du hoerst, ist exakt das, was du exportierst: per Drag-and-Drop landet es als WAV direkt im Arrangement.

## Bedienung

- Zwei Felder: links **Rise** (leise nach laut), rechts **Fall** (laut nach leise).
- Die zwei Punkte in jedem Feld ziehen den Cutoff am Anfang und am Ende. Doppelklick setzt zurueck. Der **Curve**-Slider biegt den Verlauf.
- **Length** pro Feld, bezogen auf Host-Tempo und Taktart.
- **Color**: Mitte aus, links Lowpass (dumpfer), rechts Highpass (weniger Bass). Die **Resonance** wirkt auch darauf. Der Filter wird ins File gerechnet.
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

## Manual

PDF manuals (English and German) are in `docs/` and attached to every release. They are built with `python3 tools/manual/make_manual.py <version> tools/manual/screenshot.jpg docs`.
