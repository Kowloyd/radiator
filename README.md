# RADIATOR

![RADIATOR](docs/screenshot.png)

**Ring modulator / frequency shifter. VST3 (Windows, macOS, Linux) + AU (macOS) + Standalone.**
Modelovan po Red Panda Lab **Radius** pedali: kontinualni blend ring mod ↔ frequency shift („eight‑quadrant multiplier”), SHIFT 2X, pitch tracking ±100 %, tri opsega carriera, feedback, napredni LFO sa step modulatorom, envelope trigger, push‑to‑tune i MIDI carrier.

---

## Build

Potrebno je: **CMake ≥ 3.22**, internet pri prvom build‑u (JUCE 8.0.4 se skida automatski) i C++17 kompajler.

### Windows (Visual Studio 2022)
```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
Plugin: `build\RADIATOR_artefacts\Release\VST3\RADIATOR.vst3`, kopiraj ga u `C:\Program Files\Common Files\VST3\`

### macOS (Xcode Command Line Tools)
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j8
codesign --force --deep -s - build/RADIATOR_artefacts/Release/VST3/RADIATOR.vst3
codesign --force --deep -s - build/RADIATOR_artefacts/Release/AU/RADIATOR.component
cp -R build/RADIATOR_artefacts/Release/VST3/RADIATOR.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R build/RADIATOR_artefacts/Release/AU/RADIATOR.component ~/Library/Audio/Plug-Ins/Components/
```
Universal binary (Apple Silicon + Intel).

### Linux
```bash
sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libfreetype6-dev libfontconfig1-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j8
cp -r build/RADIATOR_artefacts/Release/VST3/RADIATOR.vst3 ~/.vst3/
```

### Bez kompajliranja: GitHub Actions
Postavi projekat na GitHub. Workflow `.github/workflows/build.yml` automatski pravi Windows, macOS i Linux verziju. Gotove plugine preuzimaš u tabu **Actions → Artifacts**.

Ako već imaš JUCE lokalno: `cmake -B build -DJUCE_DIR=/putanja/do/JUCE`

---

## Kontrole

| Sekcija | Kontrola | Opis |
|---|---|---|
| CARRIER | **FREQ** | Frekvencija carrier oscilatora, 0.65 Hz – 4 kHz |
| | **RING MOD / FREQ SHIFT** | Centar = čisti ring mod (obje bočne trake). Lijevo = shift DOWN (donja traka), desno = shift UP (gornja traka). Između je kontinualni blend. |
| | **TRACK** | Pitch tracking −100 % … +100 % (referenca je srednje C). +100 % drži isti odnos visina preko cijelog vrata gitare, a −100 % obrće odnos. |
| | **MIX** | Dry/wet (equal‑power) |
| | **RANGE** | LOW (÷100: tremolo, phasing), HIGH, QUANT (FREQ skače po polutonovima) |
| | **SHIFT 2X** | LOWER / OFF / UPPER: dupli odnos frekvencija za donju ili gornju traku |
| FEEDBACK | **FEEDBACK**, **FB TIME** | Shifter sa povratnom spregom (0 – 250 ms). Sa malo vremena daje barberpole phasing, sa više spiralni eho. |
| | **STEREO** | Fazni pomak carriera između L/R kanala (0–180°) |
| MODULATION | **RATE** | 0.1 – 55 Hz; **SYNC** = sinhronizacija sa tempom DAW‑a (4/1 … 1/32, dotted, triplet), fazno zaključano na poziciju u taktu |
| | **AMOUNT** | Dubina modulacije carriera (do ±2 oktave, X‑Mod do 3) |
| | **WAVE** | TRI, SQR, RND (sample & hold), SMART (inteligentni random po muzičkim intervalima, sa glide‑om), STEP (8 koraka), X‑MOD+ / X‑MOD− (beskonačni glissando gore/dolje), ENV (envelope follower) |
| | **ENV TRIG** | Envelope‑triggered modovi: TRI = one‑shot ramp, SQR = puls, RND/SMART = nova vrijednost na svaki udarac, STEP = sljedeći korak na svaki udarac |
| | **ENV SENS** | Osjetljivost envelope followera / trigera |
| | **TAP** | Tap tempo za RATE |
| STEP MODULATOR | 8 stubića + **STEPS** | Crtaj mišem (koraci od 1/8; SHIFT = fino). STEPS = dužina sekvence 1–8 |
| MIDI | **MIDI CARRIER** | Carrier sviraš sa klavijature (last‑note priority, pitch bend ±2, **GLIDE**) |
| | **MIDI THRU** | Prosljeđuje ulazni MIDI na izlaz |
| | **PITCH > MIDI** | Detektovanu visinu gitare šalje kao MIDI note na MIDI out |
| EXPRESSION | **EXPRESSION** + 7 depth knobova | Jedan „pedal” (automatizuj ga ili mapiraj na MIDI CC 11/expression pedal). Svaki depth (−100…+100 %) određuje koliko pedal pomjera FREQ, BLEND, TRACK, MIX, RATE, AMOUNT, FEEDBACK. |
| I/O | **INPUT / OUTPUT**, **OS** | Gain ±24 dB. Oversampling: OFF = **0 latencije**; 2x = 4 samplea; 4x = 6 sampleova. Latencija se automatski prijavljuje DAW‑u (PDC). |
| Footswitch | **TUNE** | Push‑to‑tune: drži, odsviraj notu i carrier se zaključa na nju |
| | **ON** | Bypass bez klika (crossfade); to je host bypass parametar |

### Header
- **< >**, lista preseta, **SAVE** (snima tvoj preset), **DEL** (briše user preset), **…** (otvara folder sa presetima)
- **RANDOM**: nasumično mijenja sve funkcije pedale. Ne dira input/output gain, oversampling, MIDI podešavanja ni expression.
- **SIZE**: veličina GUI‑ja od −50 % do +50 %. Pamti se u projektu.

---

## MIDI

- **MIDI Learn**: desni klik na bilo koji knob, dugme, switch ili korak sekvencera → *MIDI Learn* → pomjeri kontroler. U istom meniju su *Clear*, *Reset to default* i *Clear ALL*.
- **MIDI out**: naučeni parametri šalju svoj CC nazad kad ih pomjeriš mišem ili automatizacijom (feedback za motorizovane i LED kontrolere), uz MIDI thru i Pitch>MIDI.
- **Program Change** 0–23 učitava fabričke presete, a viši brojevi user presete.
- MIDI mape se čuvaju u projektu DAW‑a.

## DAW integracija
Svi parametri (42) su automatizovani, sa begin/end gesture‑ima. Tu su i tempo sync sa transport pozicijom, host programi (24 fabrička preseta), host bypass, prijava latencije, stereo, mono i mono→stereo, te potpuno vraćanje stanja (parametri + MIDI mape + veličina GUI‑ja + ime preseta).

## Preseti
User preseti: `Documents/RADIATOR/Presets/*.radpreset` (XML, lako se dijele).

**Classic (zvuci pedale):** 01 Classic Ring · 02 Quantized Bells · 03 Soft Tremolo · 04 Bubbly Phaser · 05 Shift Up · 06 Shift Down · 07 Upper 2X Ratio · 08 Tracking Octave · 09 Inverse Track · 10 Step Sequence · 11 X‑Mod Glissando · 12 Envelope Sweep · 13 Triggered Ramp · 14 MIDI Keys Carrier

**Radiator (originali):** 15 Dalek Command · 16 Spiral Staircase · 17 Barberpole Echo · 18 Endless Descent · 19 Smart Robot · 20 Sample & Hold SciFi · 21 Stereo Swirl · 22 Square Chopper · 23 Metallic Bass · 24 Radiator Heat

## Kvalitet zvuka / latencija
- Hilbert par sa 8. redom IIR allpass filtera, **bez latencije**. Fazna greška je ±0.7° (20 Hz – 20 kHz), a potiskivanje neželjene bočne trake je oko 49 dB (izmjereno).
- 64‑bitna interna obrada carriera i filtera, DC blokeri, saturacija u feedback petlji (stabilno i na 95 %).
- Opcioni polyphase IIR oversampling 2x/4x protiv aliasinga.
- Pitch detektor (YIN na decimiranom signalu) ne dodaje latenciju audio putu.
- CPU: oko 2 % jednog jezgra (OS off), oko 4 % sa 4x OS + tracking + X‑Mod.

## Struktura
```
Source/DSP/RadiatorDSP.h    DSP jezgro: Hilbert, shifter, LFO/step/X-Mod, envelope, pitch detektor
Source/Params.h             svi parametri
Source/PresetManager.*      fabrički + user preseti, RANDOM
Source/PluginProcessor.*    audio, MIDI learn/in/out, sync, state
Source/PluginEditor.*       GUI, LookAndFeel.h = boje (antracit / pearl cashmere / bijela kafa)
Resources/logo.png          logo (transparentan PNG, ugrađen u plugin)
```
