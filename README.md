# RADIATOR...

![RADIATOR](docs/screenshot.png)

**Ring modulator / frequency shifter, fiftyONE³.** VST3 (Windows, macOS, Linux), AU (macOS) i Standalone, iz jednog zajedničkog koda.

Modelovan po Red Panda Lab **Radius** pedali:
- kontinualni blend ring mod ↔ frequency shift („eight‑quadrant multiplier”);
- SHIFT 2X;
- pitch tracking ±100 %;
- tri opsega carriera;
- feedback;
- modulator sa 8 talasnih oblika (uključujući step sekvencer i beskonačni X‑MOD glissando);
- envelope trigger;
- push‑to‑tune;
- MIDI carrier.

Verzija 2 dodaje redizajn u stilu CHESTITKA!, MONO/STEREO, LO CUT i HI CUT, prošireni MIDI sistem i kompletno upravljanje presetima.

---

## Build

Potrebno je: **CMake ≥ 3.22** i C++17 kompajler. JUCE 8.0.4 se pri prvom buildu sam preuzima. Ako ga već imaš lokalno, dodaj `-DJUCE_DIR=/putanja/do/JUCE`.

### macOS (AU + VST3 + Standalone, universal: Apple Silicon + Intel)
```bash
cmake -B build -G Xcode
cmake --build build --config Release
# ili bez Xcode projekta:  cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j8
codesign --force --deep -s - build/RADIATOR_artefacts/Release/VST3/RADIATOR.vst3
codesign --force --deep -s - build/RADIATOR_artefacts/Release/AU/RADIATOR.component
cp -R build/RADIATOR_artefacts/Release/VST3/RADIATOR.vst3      ~/Library/Audio/Plug-Ins/VST3/
cp -R build/RADIATOR_artefacts/Release/AU/RADIATOR.component   ~/Library/Audio/Plug-Ins/Components/
```
Za Logic Pro: poslije kopiranja AU‑a pokreni `auval -v aumf Rdt1 Rdtr` da potvrdiš da je validan, pa Logic → Plug‑in Manager → Reset & Rescan.

### Windows (VST3 + Standalone, x64, Visual Studio 2022)
```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
Kopiraj `build\RADIATOR_artefacts\Release\VST3\RADIATOR.vst3` u `C:\Program Files\Common Files\VST3\`.

### Gotovi buildovi (Windows, Linux)
Svaki push automatski pravi Windows x64 i Linux VST3 + Standalone i testira VST3 u pluginval‑u. Preuzimaš ih na GitHub‑u: **Actions** → posljednji „Build and validate” → **Artifacts** (RADIATOR‑Windows, RADIATOR‑Linux).

### Linux (VST3 + Standalone)
```bash
sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev \
                 libfreetype6-dev libfontconfig1-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j8
cp -r build/RADIATOR_artefacts/Release/VST3/RADIATOR.vst3 ~/.vst3/
```

---

## Pedala

| Sekcija | Kontrola | Šta radi |
|---|---|---|
| Header | **MIDI LEARN** + LED IN/OUT | Uključuje MIDI Learn mod (vidi MIDI) |
| | **OVERSAMPLING** | OFF = 0 latencije; 2x / 4x = manje aliasinga, nekoliko sampleova latencije, automatski se prijavljuje DAW‑u. Promjena ide bez klika. |
| | Preset displej, **BANK  <  >  SAVE** | Vidi Preseti |
| | **MIDI SETUP**, **SIZE**, **RANDOM** | MIDI opcije, zoom 50–150 %, nasumične vrijednosti za sve funkcije pedale |
| MODULATION WAVE | TRIANGLE … ENVELOPE | Talasni oblik modulatora carriera |
| CARRIER | **FREQ**, **RING / SHIFT**, **TRACK**, **LOW / HIGH / QUANT** | Frekvencija carriera; centar = ring mod, lijevo shift dolje, desno shift gore; pitch tracking ±100 %; opseg |
| MODULATION | **RATE** (ili podjela takta kad je SYNC), **AMOUNT**, **ENV SENS**, **FREE / SYNC** | Brzina, dubina, osjetljivost envelopa, sinhronizacija sa DAW tempom |
| SHIFTER | **FEEDBACK**, **FB TIME**, **SHIFT 2X** | Povratna sprega shiftera (barberpole / spiralni eho), dupli odnos za jednu bočnu traku |
| FILTER | **LO CUT** (20 Hz–1 kHz), **HI CUT** (1–20 kHz) | 12 dB/okt filteri samo na obrađenom (wet) signalu |
| OUTPUT | **MIX**, **SPREAD**, **MONO / STEREO** | Dry/wet; fazni pomak carriera L/R; MONO sabira kanale i daje identičan L i R |
| Footswitch | **TUNE** | Momentary: drži, odsviraj notu, carrier se zaključa na nju |
| | **ON** | Bypass bez klika (host bypass parametar) |
| Displej: MOD STEPS | 8 koraka, **STEPS**, **ENV TRIG**, **TAP** | Crtaj korake mišem (SHIFT = fino), dužina sekvence, okidanje envelopom, tap tempo |
| Displej: EXPRESSION | **EXP PEDAL** + 7 depth knobova | Jedan makro pedal pomjera FREQ, RING/SHIFT, TRACK, MIX, RATE, AMOUNT, FEEDBACK |
| Displej: I/O · MIDI | **INPUT**, **OUTPUT**, **GLIDE**, **MIDI CARRIER**, **PITCH > MIDI OUT**, **MIDI THRU** | Gain, portamento MIDI carriera, sviranje carriera klavijaturom, detektovana nota na MIDI out |

Dupli klik na knob ga vraća na podrazumijevanu vrijednost. Desni klik na bilo koju kontrolu otvara MIDI meni.

## MIDI
- **MIDI Learn**: klikni **MIDI LEARN**, klikni kontrolu (ona pulsira), pa pomjeri knob ili pritisni taster na kontroleru. Može i desni klik na kontrolu → *MIDI Learn*.
  - Uči se **CC ili nota**, zajedno sa **kanalom**. Jedna MIDI poruka upravlja jednom kontrolom, a može se mapirati koliko god kontrola treba.
  - Nota prebacuje prekidač, a za TUNE radi kao momentary (drži dok je nota pritisnuta).
- Ukidanje mapiranja: desni klik → *Forget MIDI*, ili **MIDI SETUP → Clear all**.
- **MIDI SETUP** opcije:
  - MIDI Thru;
  - slanje CC‑a kad se naučena kontrola pomjeri (feedback za kontrolere sa LED‑ovima ili motorima);
  - Program Change bira preset;
  - slanje Program Change‑a pri učitavanju preseta;
  - kanal za Program Change;
  - spisak mapiranja.
- MIDI mape se čuvaju u projektu i kao globalna podrazumijevana podešavanja za nove instance.

## Preseti
- **24 fabrička preseta** (14 zvukova pedale i 10 RADIATOR originala). Zaštićeni su: SAVE na fabričkom presetu uvijek traži novo ime.
- **USER banka**: *Save*, *Save As*, *Rename*, *Delete*, otvaranje foldera. Klik na displej otvara meni, a **BANK** prebacuje između FACT i USER. „EDITED” označava izmijenjen preset.
- Fajlovi: `Documents/fiftyONE3/RADIATOR/Presets/*.radpreset` (XML). Preseti iz verzije 1 (`Documents/RADIATOR/Presets`) se automatski kopiraju.

## DAW integracija
- Svih 45 parametara se mogu automatizovati.
- Tempo sync prati BPM hosta, a dok transport radi zaključan je na poziciju u taktu. Radi i pri promjeni tempa, lociranju i petlji, a kad je transport zaustavljen, nastavlja na tempu hosta.
- Host programi = 24 fabrička preseta.
- Host bypass, prijava latencije, mono / mono→stereo / stereo.
- Kompletno vraćanje stanja: parametri, MIDI mape, preset i zoom.

## Kvalitet
- Hilbert par 8. reda bez latencije: ±0.7°, potiskivanje neželjene bočne trake oko 49 dB.
- Glačanje svih parametara. Carrier klizi 2 ms u log domenu, pa promjena RANGE‑a, WAVE‑a, preseta ili MIDI note ne pravi klik. Promjena SHIFT 2X i oversamplinga ide preko crossfade‑a.
- Nema alokacija memorije u audio thread‑u. CPU je oko 2–9 % jednog jezgra (44.1–192 kHz).

Detalji su u [`docs/VALIDATION_REPORT.md`](docs/VALIDATION_REPORT.md) i [`docs/AUDIT_PHASE1.md`](docs/AUDIT_PHASE1.md).

## Struktura
```
CMakeLists.txt              jedan build za macOS / Windows / Linux
Resources/                  logo, fontovi Montserrat i Inter (SIL OFL, licence uz fajlove)
Source/DSP/RadiatorDSP.h    DSP jezgro: Hilbert shifter, modulator, envelope, pitch detektor
Source/DSP/WetFilters.h     LO CUT / HI CUT
Source/Params.h             svi parametri
Source/Presets.*            fabrički i user preseti, RANDOM
Source/MidiControl.h        MIDI learn tabela i opcije
Source/PluginProcessor.*    audio, MIDI, sync, stanje
Source/PedalLookAndFeel.*   paleta (petrol #24545D, cashmere, taupe, latte) i knobovi
Source/PluginEditor.*       pedala (1100 × 760, zoom 50–150 %)
docs/                       izvještaji i screenshot
```
