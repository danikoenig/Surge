try:
    from lib import install_text
except ImportError:
    pass

THEME_IMAGES = [("themes/init.jpg", "Init"), ("themes/lightgray.jpg", "Light Gray"),
                ("themes/dark.jpg", "Dark"), ("themes/colorblind.jpg", "Colorblind")]

CONTENT = {
"title": "SURGE", "file": "Surge", "repo": "Surge",
"accent": "#4d8dff", "accent2": "#ffc933",
"en": {
 "subtitle": "Riser and downlifter generator",
 "kind": "Instrument for macOS (Apple Silicon)  \xb7  VST3, Audio Unit, CLAP and Standalone",
 "by": "by Dani Koenig",
 "intro": ("Surge makes noise sweeps for transitions. The left field is a <b>RISE</b> (quiet to loud), the right field is a <b>FALL</b> (loud to quiet). "
           "Drag the two dots to set the filter cutoff at the start and at the end, shape the volume with CURVE, press play to listen and drag the result as a WAV straight into your arrangement. "
           "The length is counted in bars and follows the tempo of your project, so a 2 bar riser always ends exactly on the downbeat."),
 "note": "Surge is an instrument: put it on its own MIDI track, or play it from any MIDI keyboard. The sound you hear is the same file you drag out.",
 "blocks": [],
 "quick_title": "Quick start",
 "quick": [
   ("1. Insert", "Load Surge as an instrument on a new track. Set the project tempo."),
   ("2. Shape", "Drag the two dots in RISE or FALL. Pick LENGTH, NOISE and FILTER."),
   ("3. Listen", "Press <b>PLAY RISE</b> or <b>PLAY FALL</b>, or play a MIDI key (below C3 = rise, C3 and up = fall)."),
   ("4. Drag", "Grab the <b>DRAG</b> bar and drop it on an audio track in your arrangement. The WAV is also saved in the folder Music/Surge."),
 ],
 "first": "The file is rendered again whenever you change a setting or the project tempo, so what you hear is always what you drag.",
 "sections": [
  ("#4d8dff", "RISE AND FALL", [
    ("Field", "A plot of the filter cutoff over time (20 Hz to 20 kHz, log scale). The shaded area is the volume. The white line during playback shows where you are."),
    ("Dots", "Left dot = cutoff at the start, right dot = cutoff at the end. Drag them freely. Double-click a field to reset it."),
    ("PLAY", "Plays the sweep from the start. Press again to restart."),
    ("DRAG", "Shows the length and tempo of the file (for example 2 bars, 120 bpm). Click and drag it into the DAW. It is a 24 bit stereo WAV."),
    ("LENGTH", "1/4, 1/2, 1, 2, 4 or 8 bars. Each field has its own length."),
    ("CURVE", "Shapes how fast the volume and the cutoff move. Middle = straight line. Right = little happens at first, then it rushes toward the end. Left = it moves fast at first, then slows down."),
  ]),
  ("#ffc933", "SOUND (both fields)", [
    ("NOISE", "White (bright and hissy), Pink (balanced) or Brown (dark and rumbling)."),
    ("FILTER", "Lowpass, Bandpass or Highpass. The dots set where the cutoff starts and ends."),
    ("WIDTH", "Stereo width, 0 to 100 %. At 0 % the sweep is mono."),
    ("COLOR", "A DJ style filter on the whole sweep. Middle = off. Turn left for a duller sound (lowpass), right for less bass (highpass). RESONANCE works on it too. The display shows OFF, LP or HP with the amount."),
    ("RESONANCE", "Resonance of the sweep filter and of COLOR. 0 to 100 %."),
    ("LEVEL", "Peak level of the file, -24 to 0 dB. The file is normalised to this value."),
  ]),
 ],
 "extras": [
  {"title": "Themes",
   "text": "Click the header (the SURGE title) to choose the look. The choice is saved with the project.",
   "rows": [
     ("Init", "The original look with the orange frame."),
     ("Light Gray", "All greys, display areas darker, buttons lighter."),
     ("Dark", "Black and cold, steel frame."),
     ("Colorblind", "Blue and orange instead of blue and yellow, easy to tell apart."),
   ],
   "images": THEME_IMAGES},
 ],
 "recipes": [
   ("Classic riser", "Rise, 4 bars, White noise, Lowpass. Start dot low (200 Hz), end dot high (12 kHz). CURVE a bit to the right so it rushes at the end."),
   ("Dark build", "Rise, 8 bars, Brown noise, Lowpass, RESONANCE around 50 %. Turn COLOR slightly left so it stays below the vocal."),
   ("Downlifter", "Fall, 2 bars, Pink noise. Start dot high, end dot low. Place it right after the drop."),
   ("Thin riser", "Rise, Highpass, COLOR to the right. Sits above a bass line without muddying it."),
 ],
 "tips": [
   "Length is counted in bars of the project. If the project tempo changes, the file is rendered again.",
   "The dragged file is named like <i>Surge Rise 2 bars 120bpm 001.wav</i> and saved in the folder Music/Surge.",
   "MIDI: every key below C3 plays the rise, every key from C3 up plays the fall.",
   "Double-click a knob to return it to its default value.",
 ],
 "install": None,
},
"de": {
 "subtitle": "Riser- und Downlifter-Generator",
 "kind": "Instrument f\xfcr macOS (Apple Silicon)  \xb7  VST3, Audio Unit, CLAP und Standalone",
 "by": "von Dani Koenig",
 "intro": ("Surge erzeugt Rauschen-Sweeps f\xfcr \xdcberg\xe4nge. Das linke Feld ist ein <b>RISE</b> (leise nach laut), das rechte Feld ein <b>FALL</b> (laut nach leise). "
           "Ziehe die beiden Punkte, um die Filterfrequenz am Anfang und am Ende zu setzen, forme die Lautst\xe4rke mit CURVE, h\xf6re mit Play rein und ziehe das Ergebnis als WAV direkt ins Arrangement. "
           "Die L\xe4nge wird in Takten gez\xe4hlt und folgt dem Tempo deines Projekts, ein 2-Takt-Riser endet also immer genau auf der Eins."),
 "note": "Surge ist ein Instrument: lege es auf eine eigene MIDI-Spur oder spiele es von einem MIDI-Keyboard. Was du h\xf6rst, ist dieselbe Datei, die du rausziehst.",
 "blocks": [],
 "quick_title": "Schnellstart",
 "quick": [
   ("1. Laden", "Surge als Instrument auf eine neue Spur legen. Projekttempo einstellen."),
   ("2. Formen", "Die zwei Punkte in RISE oder FALL ziehen. LENGTH, NOISE und FILTER w\xe4hlen."),
   ("3. H\xf6ren", "<b>PLAY RISE</b> oder <b>PLAY FALL</b> dr\xfccken, oder eine MIDI-Taste spielen (unter C3 = Rise, ab C3 = Fall)."),
   ("4. Ziehen", "Den <b>DRAG</b>-Balken packen und auf eine Audiospur im Arrangement fallen lassen. Die WAV liegt auch im Ordner Music/Surge."),
 ],
 "first": "Die Datei wird bei jeder \xc4nderung und bei jedem Tempowechsel neu gerechnet. Was du h\xf6rst, ist immer das, was du rausziehst.",
 "sections": [
  ("#4d8dff", "RISE UND FALL", [
    ("Feld", "Zeigt die Filterfrequenz \xfcber die Zeit (20 Hz bis 20 kHz, logarithmisch). Die F\xe4rbung ist die Lautst\xe4rke. Die wei\xdfe Linie beim Abspielen zeigt die Position."),
    ("Punkte", "Linker Punkt = Frequenz am Anfang, rechter Punkt = Frequenz am Ende. Frei ziehbar. Doppelklick auf ein Feld setzt es zur\xfcck."),
    ("PLAY", "Spielt den Sweep von vorne. Nochmal dr\xfccken startet neu."),
    ("DRAG", "Zeigt L\xe4nge und Tempo der Datei (zum Beispiel 2 bars, 120 bpm). Anklicken und in die DAW ziehen. Es ist eine 24-Bit-Stereo-WAV."),
    ("LENGTH", "1/4, 1/2, 1, 2, 4 oder 8 Takte. Jedes Feld hat seine eigene L\xe4nge."),
    ("CURVE", "Formt, wie schnell sich Lautst\xe4rke und Filterfrequenz bewegen. Mitte = gerade Linie. Rechts = zuerst passiert wenig, dann st\xfcrmt es zum Ende. Links = zuerst schnell, dann langsamer."),
  ]),
  ("#ffc933", "KLANG (beide Felder)", [
    ("NOISE", "White (hell und zischend), Pink (ausgewogen) oder Brown (dunkel und grummelnd)."),
    ("FILTER", "Lowpass, Bandpass oder Highpass. Die Punkte bestimmen, wo die Frequenz startet und endet."),
    ("WIDTH", "Stereobreite, 0 bis 100 %. Bei 0 % ist der Sweep mono."),
    ("COLOR", "Ein DJ-Filter auf den ganzen Sweep. Mitte = aus. Nach links wird es dumpfer (Lowpass), nach rechts gibt es weniger Bass (Highpass). RESONANCE wirkt auch darauf. Die Anzeige zeigt OFF, LP oder HP mit der St\xe4rke."),
    ("RESONANCE", "Resonanz des Sweep-Filters und von COLOR. 0 bis 100 %."),
    ("LEVEL", "Spitzenpegel der Datei, -24 bis 0 dB. Die Datei wird auf diesen Wert normalisiert."),
  ]),
 ],
 "extras": [
  {"title": "Themes",
   "text": "Klicke auf die Kopfzeile (den Titel SURGE), um das Aussehen zu w\xe4hlen. Die Wahl wird mit dem Projekt gespeichert.",
   "rows": [
     ("Init", "Das urspr\xfcngliche Aussehen mit dem orangen Rahmen."),
     ("Light Gray", "Alles in Grau, Anzeigefl\xe4chen dunkler, Tasten heller."),
     ("Dark", "Schwarz und k\xfchl, Stahlrahmen."),
     ("Colorblind", "Blau und Orange statt Blau und Gelb, gut zu unterscheiden."),
   ],
   "images": THEME_IMAGES},
 ],
 "recipes": [
   ("Klassischer Riser", "Rise, 4 Takte, White Noise, Lowpass. Startpunkt tief (200 Hz), Endpunkt hoch (12 kHz). CURVE etwas nach rechts, dann st\xfcrmt er am Ende."),
   ("Dunkler Aufbau", "Rise, 8 Takte, Brown Noise, Lowpass, RESONANCE um 50 %. COLOR leicht nach links, dann bleibt er unter dem Gesang."),
   ("Downlifter", "Fall, 2 Takte, Pink Noise. Startpunkt hoch, Endpunkt tief. Direkt nach dem Drop platzieren."),
   ("D\xfcnner Riser", "Rise, Highpass, COLOR nach rechts. Liegt \xfcber der Bassline, ohne sie zu verschmieren."),
 ],
 "tips": [
   "Die L\xe4nge wird in Takten des Projekts gez\xe4hlt. \xc4ndert sich das Projekttempo, wird die Datei neu gerechnet.",
   "Die gezogene Datei hei\xdft zum Beispiel <i>Surge Rise 2 bars 120bpm 001.wav</i> und liegt im Ordner Music/Surge.",
   "MIDI: jede Taste unter C3 spielt den Rise, jede Taste ab C3 spielt den Fall.",
   "Doppelklick auf einen Regler setzt ihn auf den Standardwert zur\xfcck.",
 ],
 "install": None,
},
}
for _l, _w in (("en", "Surge"), ("de", "Surge")):
    CONTENT[_l]["install"] = install_text(_l, "Surge", "Surge", _w)
