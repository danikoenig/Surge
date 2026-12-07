Free riser and downlifter generator for macOS (Apple Silicon), VST3, Audio Unit and CLAP. By Dani Koenig.

### v1.0.5
- **Manuals:** PDF manuals in English and German are part of the release
- **Display:** WIDTH and RESONANCE show percent, LEVEL shows dB

### v1.0.4
- **COLOR:** the DJ FILTER knob is now called COLOR (middle = off, left duller, right less bass, baked into the file)
- **Order:** WIDTH, COLOR, RESONANCE, then LEVEL last

### v1.0.2
- **Back to Rise and Fall:** Impact, Tail and Reverb are gone again. If you want a tail, put a reverb behind Surge
- **DJ filter:** the REVERB knob is replaced by a DJ FILTER. Middle = off, left = lowpass (duller), right = highpass (less bass). It is baked into the file you drag out, and RESONANCE works on it too
- **Kept:** LENGTH per field, the CURVE sliders, noise type, filter type, resonance and width
- **Window:** back to 800 x 450 (16:9, resizable)
- **MIDI:** keys below C3 play RISE, from C3 up play FALL

### v1.0.1
- **Impact:** a third field for impacts. **Boom** (sine drop with a short noise hit, the classic downbeat impact), **Hit** (a short, hard stinger) and **Crash** (filtered noise burst). The two dots set the pitch at the start and the end of the drop, GLIDE sets how fast it falls. **Reverse** plays it backwards so it ends on the hit
- **Tail:** every field has a TAIL (off, 1/2, 1, 2 or 4 beats). The reverb rings out behind the end of the sample and is baked into the WAV. The tail needs reverb, so it switches the reverb to at least 20 percent
- **Length per field:** RISE, FALL and IMPACT each have their own LENGTH. Projects saved with v1.0.0 go back to the default lengths once
- **MIDI:** keys below C3 play RISE, C3 to B3 play FALL, from C4 up play IMPACT
- **Window:** bigger (960 x 540, still 16:9, resizable)

### v1.0.0
- **First release.** Surge is an instrument that makes noise sweeps for transitions: RISE (quiet to loud) on the left, FALL (loud to quiet) on the right
- **Noise:** white, pink and brown, with lowpass, bandpass or highpass filter, resonance, stereo width and reverb
- **Shape:** drag the two dots in each field to set the filter cutoff at the start and at the end, CURVE bends the shape
- **Sync:** length from 1/4 bar to 8 bars in the tempo and time signature of the host
- **Play:** PLAY buttons or MIDI (keys below C3 = RISE, from C3 up = FALL, pitch does not matter)
- **Drag to arrangement:** drag the finished sweep as a 24-bit WAV onto an audio track. Files are saved in Music/Surge
- **Themes:** Init, Light Gray, Dark and Colorblind like the other plugins. Click the header to choose
