# RADIATOR v2 — Izvještaj o validaciji (Faze 1–8)

Sva mjerenja su urađena automatskim testovima nad stvarnim procesorom i editorom (JUCE 8.0.4, Linux build), uz valgrind (memcheck). Testovi nisu dio isporuke, a ovdje su njihovi rezultati.

## 1. Status buildova

Build i validacija se rade automatski na GitHub Actions (`.github/workflows/build.yml`) pri svakom pushu, iz istog koda.

| Platforma / format | Kompajlirano | Testirano | Napomena |
|---|---|---|---|
| **Windows VST3 x64** | **DA** (MSVC 2022, 0 upozorenja u RADIATOR kodu) | **DA**: pluginval, strictness 10, **SUCCESS** | uključuje Steinberg VST3 validator |
| **Windows Standalone x64** | **DA** | ne (CI nema zvučnu karticu) | |
| **Linux VST3 x86_64** | **DA** (GCC, Ubuntu 22.04) | **DA**: pluginval, strictness 10, **SUCCESS** (pod Xvfb, sa editorom) + svi automatski testovi ovog izvještaja | |
| **Linux Standalone** | **DA** | ne (CI nema zvučnu karticu) | |
| macOS AU / VST3 / Standalone | ne | ne | nije traženo; kod i CMake (universal arm64 + x86_64) su spremni, a AU u Logic Pro nije provjeren |

pluginval (Tracktion) je pravi plug‑in host. Na oba sistema je prošao svih 25 grupa testova:
- skeniranje i otvaranje (hladno i toplo), VST3 validator, informacije o pluginu;
- obrada zvuka na 44.1, 48 i 96 kHz sa bufferima 64–1024, uključujući obradu bez release‑a;
- parametri: automatizacija, automatizacija iz editora, fuzz test, sigurnost iz više threadova;
- stanje: čuvanje, vraćanje, vraćanje iz pozadinskog threada;
- programi (preseti);
- busovi: svi rasporedi, isključivanje sporednih, vraćanje podrazumijevanog;
- editor, pa i otvaranje editora tokom obrade.

Ostaje da se provjeri u konkretnom DAW‑u (Reaper, Ableton, Cubase...) na tvom računaru.

## 2. DSP i kvalitet zvuka

| Provjera | Rezultat |
|---|---|
| Parametri / dupli ID | 45 / 0 |
| Vraćanje stanja (50 nasumičnih stanja × 45) | 2250/2250 tačno; MIDI mape, preset i zoom se vraćaju |
| Sample rate 44.1–192 kHz × buffer 16–4096 (i promjenljivi bufferi) | 30/30 bez NaN/Inf; najviše 9.5 % jednog jezgra (192 kHz, 2x OS) |
| Alokacije memorije u audio thread‑u (sa MIDI ulazom/izlazom) | **0** (mjereno presretanjem `malloc`/`new`) |
| Denormali (20 s tišine poslije signala) | 1.5 % CPU, bez skoka |
| MONO | L i R identični (razlika 1e‑15) |
| STEREO | potpuno nezavisni kanali (R ulaz → L izlaz = 0) |
| LO CUT 1 kHz / HI CUT 1 kHz | −26.5 dB ispod 150 Hz / −45.2 dB iznad 8 kHz (samo wet) |
| Feedback 95 % | stabilno, pik 1.10 |
| Vruć ulaz +12 dB | najveći pik 4.54 (X‑Mod), linearno sa ulazom, bez eksplozije |
| Promjena preseta tokom sviranja (25×) | bez NaN‑a, pik 1.14 |
| Učitavanje preseta | svaki parametar se javlja hostu tačno **jednom** |
| Memcheck | 0 grešaka u RADIATOR kodu, 0 curenja; ostaju samo poznati nalazi unutar JUCE‑ove biblioteke za tekst (SheenBidi) |

### Ispravljeno u odnosu na v1
| # | Problem | Ispravka |
|---|---|---|
| P1 | Čitanje iza kraja feedback buffera → povremeni pik do +29 dB | indeks se vraća u opseg (`RadiatorDSP.h`) |
| P2 | Tekst iznad knobova pri radu mišem | uzrok: tooltipovi + `TooltipWindow`; uklonjeni, bez pop‑up vrijednosti (Faza 4) |
| P3 | Alokacije u audio thread‑u kod MIDI‑ja | unaprijed rezervisan `MidiBuffer` član |
| P4 | Klik pri SHIFT 2X | crossfade starog i novog odnosa, 20 ms |
| P5/P7 | Klik pri WAVE / RANGE / MIDI noti | konačna frekvencija carriera klizi 2 ms u log domenu, gainovi X‑Mod glasova 5 ms |
| P6 | Klik pri promjeni oversamplinga | fade‑out → promjena → fade‑in (6 ms) |
| P8 | Preset je postavljao parametre dva puta | svaki parametar jednom, uz begin/end gesture |
| — | `isNoteOff()` je čitao nepostojeći bajt kod 2‑bajtnih poruka | provjera samo statusnog bajta |
| — | macOS universal binary se ne bi napravio | arhitekture postavljene prije `project()` |
| — | Prikaz „448.112 Hz” | `String (x, 0)` u JUCE‑u znači „sve decimale”; sada cijeli broj |

## 3. Nove funkcije (Faza 3), sve provjerene

| Funkcija | Test | Rezultat |
|---|---|---|
| MONO / STEREO | K | identičan L/R u MONO; nezavisni kanali u STEREO; crossfade 30 ms |
| MIDI LEARN dugme + desni klik | M | CC i nota uz kanal; drugi kanal se ignoriše; nota prebacuje prekidač; TUNE momentary; čuvanje u stanju |
| MIDI out | M | CC feedback (`Controller 21: 32 ch 2`), Thru on/off, Program Change out |
| Program Change in | M | PC 4 → preset „Shift Up” |
| Tempo sync | N | lociranje/petlja 9/9; promjena tempa 120→90 tokom sviranja 0 grešaka; zaustavljen transport nastavlja na tempu hosta (6 koraka za 2.1 s pri 90 BPM, tačno) |
| LO CUT / HI CUT | L | vidi gore |
| Preseti | O + ručno | 24 fabrička (zaštićena), USER banka: Save / Save As / Rename / Delete / folder, „EDITED” oznaka |
| Zoom 50–150 % | snimci | jedan panel skaliran kao cjelina: proporcije, tekst (vektorski) i pogoci miša ostaju tačni; pamti se u projektu i globalno |

## 4. Tabela parametar ↔ GUI ↔ DSP (Faza 2 i Faza 6)

„Stiže do DSP‑a”: pomjeranje parametra mijenja izlaz. „Klik”: odnos najvećeg skoka signala pri **trenutnoj** promjeni prema mirnom stanju (≈1 čisto, >3 rizik klika). Svaki parametar se može automatizovati, MIDI‑naučiti i vraća se iz stanja projekta.

| Kontrola | ID | DSP odredište | Opseg | Default | Stiže do DSP‑a | Klik | U presetu | Rezultat | Napomena |
|---|---|---|---|---|---|---|---|---|---|
| ON footswitch | `bypass` | crossfade obrađenog i originalnog signala (host bypass) | 0..1 | Off | DA | 1.0 | ne | OK | crossfade 15 ms |
| FREQ knob | `freq` | frekvencija carriera | 0.65..4000 | 440 Hz | DA | 1.0 | da | OK |  |
| LOW / HIGH / QUANT | `range` | množilac carriera ×0.01 / ×1 / polutonovi | 0..2 | HIGH | DA | 1.2 | da | OK |  |
| RING / SHIFT knob | `blend` | odnos gornje i donje bočne trake | -100..100 | RING | DA | 1.0 | da | OK |  |
| SHIFT 2X izbornik | `shift2x` | dupli odnos faze jedne bočne trake (crossfade) | 0..2 | OFF | DA | 1.3 | da | OK |  |
| TRACK knob | `track` | eksponent pitch‑trackinga | -100..100 | 0 % | DA | 1.2 | da | OK |  |
| MIX knob | `mix` | equal‑power dry/wet | 0..100 | 100 % | DA | 1.0 | da | OK |  |
| FEEDBACK knob | `feedback` | povratna sprega shiftera | 0..95 | 0 % | DA | 15.5 | da | OK | „klik” je zapravo novi, svjetliji zvuk: isti nivo odmah i 0.5 s kasnije (provjereno) |
| FB TIME knob | `fbTime` | dužina feedback delay‑a | 0..250 | 1 smp | DA | 1.0 | da | OK |  |
| SPREAD knob | `stereo` | fazni pomak carriera desnog kanala | 0..180 | 0° | DA | 1.0 | da | OK |  |
| RATE knob (FREE) | `rate` | brzina modulatora | 0.1..55 | 1.00 Hz | DA | 1.0 | da | OK |  |
| FREE / SYNC prekidač | `sync` | modulator prati tempo i takt hosta | 0..1 | Off | DA (vidi napomenu) | 1.0 | da | OK | u testu bez transporta 120 BPM 1/4 = 2 Hz = isto kao RATE; sync sa transportom provjeren posebno (test N) |
| RATE knob (SYNC) | `syncDiv` | muzička podjela takta | 0..15 | 1/4 | DA | 1.0 | da | OK |  |
| AMOUNT knob | `amount` | dubina modulacije carriera | 0..100 | 0 % | DA | 1.0 | da | OK |  |
| MODULATION WAVE (8) | `wave` | talasni oblik modulatora | 0..7 | TRIANGLE | DA | 1.3 | da | OK |  |
| ENV TRIG (displej) | `envTrig` | envelope okida modulator | 0..1 | Off | DA | 1.0 | da | OK |  |
| ENV SENS knob | `envSens` | osjetljivost envelope followera | 0..100 | 50 % | DA | 1.0 | da | OK |  |
| STEPS knob (displej) | `numSteps` | dužina step sekvence | 1..8 | 8 | DA | 1.0 | da | OK |  |
| korak 1 (displej MOD STEPS) | `step1` | vrijednost koraka 1 | -100..100 | 0 % | DA | 1.0 | da | OK |  |
| korak 2 (displej MOD STEPS) | `step2` | vrijednost koraka 2 | -100..100 | +50 % | DA | 1.0 | da | OK |  |
| korak 3 (displej MOD STEPS) | `step3` | vrijednost koraka 3 | -100..100 | +25 % | DA | 1.0 | da | OK |  |
| korak 4 (displej MOD STEPS) | `step4` | vrijednost koraka 4 | -100..100 | +100 % | DA | 1.0 | da | OK |  |
| korak 5 (displej MOD STEPS) | `step5` | vrijednost koraka 5 | -100..100 | -25 % | DA | 1.0 | da | OK |  |
| korak 6 (displej MOD STEPS) | `step6` | vrijednost koraka 6 | -100..100 | +50 % | DA | 1.0 | da | OK |  |
| korak 7 (displej MOD STEPS) | `step7` | vrijednost koraka 7 | -100..100 | -50 % | DA | 1.0 | da | OK |  |
| korak 8 (displej MOD STEPS) | `step8` | vrijednost koraka 8 | -100..100 | +75 % | DA | 1.0 | da | OK |  |
| INPUT knob (displej) | `inGain` | ulazni gain wet puta | -24..24 | 0.0 dB | DA | 1.0 | da | OK |  |
| OUTPUT knob (displej) | `outGain` | izlazni gain | -24..24 | 0.0 dB | DA | 1.0 | da | OK |  |
| OVERSAMPLING izbornik | `oversample` | 1x/2x/4x + latencija (fade pri promjeni) | 0..2 | 2x | DA | 1.2 | ne | OK | promjena preko fade‑out/fade‑in (6 ms) |
| MIDI CARRIER (displej) | `midiCarrier` | MIDI nota određuje carrier | 0..1 | Off | DA | — | da | OK |  |
| GLIDE knob (displej) | `glide` | portamento MIDI carriera | 0..2000 | 40 ms | DA | 1.0 | da | OK |  |
| MIDI THRU (displej, MIDI SETUP) | `midiThru` | prosljeđivanje MIDI ulaza | 0..1 | On | DA (vidi napomenu) | — | ne | OK | test B ne šalje MIDI; provjereno u testu M (0 / 1 događaj) |
| PITCH > MIDI OUT (displej) | `pitchToMidi` | detektovana nota na MIDI out | 0..1 | Off | DA (MIDI out) | — | ne | OK | šalje note na MIDI out (test B: 5 nota) |
| TUNE footswitch (momentary) | `tune` | push‑to‑tune postavlja FREQ | 0..1 | Off | DA (test M) | — | ne | OK | provjereno u testu M (nota drži / pušta TUNE) i preko timera (FREQ prati notu) |
| EXP PEDAL knob (displej) | `expr` | makro za 7 parametara | 0..100 | 0 % | DA | 1.0 | ne | OK |  |
| > FREQ knob (displej EXPRESSION) | `exFreq` | dubina expression‑a na FREQ | -100..100 | 0 % | DA | 1.0 | da | OK |  |
| > RING/SHIFT knob (displej EXPRESSION) | `exBlend` | dubina expression‑a na RING/SHIFT | -100..100 | 0 % | DA | 1.0 | da | OK |  |
| > TRACK knob (displej EXPRESSION) | `exTrack` | dubina expression‑a na TRACK | -100..100 | 0 % | DA | 1.0 | da | OK |  |
| > MIX knob (displej EXPRESSION) | `exMix` | dubina expression‑a na MIX | -100..100 | 0 % | DA | 1.0 | da | OK |  |
| > RATE knob (displej EXPRESSION) | `exRate` | dubina expression‑a na RATE | -100..100 | 0 % | DA | 1.0 | da | OK |  |
| > AMOUNT knob (displej EXPRESSION) | `exAmount` | dubina expression‑a na AMOUNT | -100..100 | 0 % | DA | 1.0 | da | OK |  |
| > FEEDBACK knob (displej EXPRESSION) | `exFeedback` | dubina expression‑a na FEEDBACK | -100..100 | 0 % | DA | 1.0 | da | OK |  |
| MONO / STEREO prekidač | `stereoMode` | sabiranje L+R (crossfade) ili nezavisni kanali | 0..1 | STEREO | DA (vidi napomenu) | 1.0 | ne | OK | test B koristi isti signal u L i R; provjereno u testu K |
| LO CUT knob | `loCut` | 12 dB/okt high‑pass na wet signalu | 20..1000 | OFF | DA | 1.0 | da | OK |  |
| HI CUT knob | `hiCut` | 12 dB/okt low‑pass na wet signalu | 1000..20000 | OFF | DA | 1.0 | da | OK |  |

## 5. Sample rate × buffer (preset „Radiator Heat”, 2x OS, 2 s audio)

| SR | Buffer | Pik | NaN | CPU (1 jezgro) |
|---|---|---|---|---|
| 44100 | 16 | 1.02 | 0 | 1.4% |
| 44100 | 64 | 1.02 | 0 | 1.3% |
| 44100 | 256 | 1.02 | 0 | 1.4% |
| 44100 | 1024 | 1.02 | 0 | 1.6% |
| 44100 | 4096 | 1.02 | 0 | 1.7% |
| 48000 | 16 | 1.04 | 0 | 1.9% |
| 48000 | 64 | 1.04 | 0 | 1.8% |
| 48000 | 256 | 1.04 | 0 | 1.8% |
| 48000 | 1024 | 1.04 | 0 | 1.8% |
| 48000 | 4096 | 1.04 | 0 | 1.8% |
| 88200 | 16 | 1.06 | 0 | 3.5% |
| 88200 | 64 | 1.06 | 0 | 3.5% |
| 88200 | 256 | 1.06 | 0 | 3.1% |
| 88200 | 1024 | 1.06 | 0 | 2.5% |
| 88200 | 4096 | 1.06 | 0 | 2.5% |
| 96000 | 16 | 1.08 | 0 | 3.3% |
| 96000 | 64 | 1.08 | 0 | 3.7% |
| 96000 | 256 | 1.08 | 0 | 3.5% |
| 96000 | 1024 | 1.08 | 0 | 3.5% |
| 96000 | 4096 | 1.08 | 0 | 3.5% |
| 176400 | 16 | 1.06 | 0 | 7.2% |
| 176400 | 64 | 1.06 | 0 | 6.7% |
| 176400 | 256 | 1.06 | 0 | 5.4% |
| 176400 | 1024 | 1.06 | 0 | 7.1% |
| 176400 | 4096 | 1.06 | 0 | 6.9% |
| 192000 | 16 | 1.06 | 0 | 8.2% |
| 192000 | 64 | 1.06 | 0 | 7.1% |
| 192000 | 256 | 1.06 | 0 | 8.9% |
| 192000 | 1024 | 1.06 | 0 | 9.5% |
| 192000 | 4096 | 1.06 | 0 | 7.3% |

## 6. GUI (Faze 2, 4, 5, 6)
- 1100 × 760 px, petrol aluminijum `#24545D`, naslov **RADIATOR...** u bijeloj boji (Montserrat ExtraBold), podnaslov „Ring modulator” crni (Montserrat Regular), crni knobovi sa metalnim prstenom, metalni bat‑switchevi (FREE/SYNC, MONO/STEREO), preset displej u kućištu, tanke cashmere/taupe/crne linije između sekcija, crni logo i fiftyONE³ dolje u sredini.
- Svaka vidljiva kontrola je vezana za pravi parametar ili funkciju (preset, MIDI, zoom, RANDOM, TAP, stranice displeja). Nema dekorativnih kontrola.
- Vrijednost ispod knoba je uvijek na istom mjestu. Nema pop‑up oznaka, tooltipova ni lebdećih vrijednosti.
- Zoom: 50, 60, 70, 80, 90, 100, 110, 120, 130, 140 i 150 %. Prozor ima tačno te veličine (ne može se slobodno razvlačiti).

## 6b. Test rada mišem (Faza 4 i Faza 6)

Simulirani su stvarni mouse događaji (pritisak, vučenje, puštanje, dupli klik) nad pravim editorom, na **svih 11 zoom nivoa (50–150 %)**: **23 760 provjera, 0 neuspjelih.**

| Šta je provjereno (na svakom zoom nivou) | Rezultat |
|---|---|
| Pogodak: klik u tački na ekranu gdje kontrola stoji pogađa baš tu kontrolu (24 knoba, knob za podjelu takta, 11 segmenata, 7 prekidača i pill dugmadi, TUNE, 24 tačke u step sekvenceru, 3 taba displeja, preset strelice, RANDOM, MIDI LEARN) | sve tačno; kontrola: tačka FREQ‑a ne pogađa susjedni knob, a koordinata raste tačno sa zoomom (FREQ: 41 / 82 / 123 px pri 50 / 100 / 150 %) |
| Vučenje svakog knoba gore i dolje | parametar se pomjera u pravom smjeru, **nijedan drugi parametar se ne mijenja** |
| Prikazana vrijednost ispod knoba | identična stvarnoj vrijednosti parametra poslije svakog pokreta |
| Dupli klik | knob se vraća na podrazumijevanu vrijednost |
| Svaki segment (WAVE 8, RANGE 3) | bira tačno tu vrijednost, bez sporednih promjena |
| FREE/SYNC, MONO/STEREO, ON, ENV TRIG, MIDI CARRIER, PITCH > MIDI, MIDI THRU | svaki klik mijenja samo svoj parametar |
| TUNE footswitch | uključen samo dok se drži |
| Step sekvencer | klik gore / sredina / dolje daje +100 / 0 / −100 za svaki korak; vučenje crta |
| SYNC uključen | na mjestu RATE knoba se pojavljuje knob za podjelu takta i radi |
| Preset strelice, BANK, RANDOM, TAP | < > idu kroz banku i kruže; BANK sa praznom USER bankom objašnjava; RANDOM mijenja ≥ 8 funkcija pedale, a ne dira I/O, MIDI ni expression; TAP svakih ~270 ms daje ~3.7 Hz i isključuje SYNC |
| MIDI LEARN mišem | dugme uključuje learn mod, klik na FEEDBACK ga čeka (a ne mijenja mu vrijednost), CC 74 ga zatim pomjera |
| Preklapanje | nijedna kontrola se ne preklapa sa drugom i sve su unutar pedale (na sve 3 stranice displeja) |
| Stres: 300 nasumičnih vučenja uz promjenu preseta svakih 25 | 0 sporednih promjena, 0 pogrešnih prikaza |

Nije simulirano: izbor stavke u padajućim menijima (SHIFT 2X, OVERSAMPLING, preset meni, MIDI SETUP, SIZE) i dijalozi Save / Rename / Delete. Za njih bi trebao pravi prozor na ekranu. Kod koji obrađuje izbor je provjeren pregledom, a sama funkcija (preseti, zoom, MIDI opcije) automatskim testovima.

## 7. Otvorena pitanja
1. macOS nije kompajliran (nije traženo), a AU nije provjeren u Logic Pro.
2. Windows i Linux VST3 su prošli pluginval (pravi host, strictness 10), ali nisu isprobani u konkretnom DAW‑u kao što su Reaper, Ableton ili Cubase. Transport i MIDI kontroler u DAW‑u treba isprobati ručno.
3. U RING položaju vršni nivo je oko +3 dB iznad ulaza (RMS je isti). To je dio karaktera pa je ostavljeno, bez limitera.
4. Specifikacija traži 20 fabričkih preseta. Po tvojoj odluci ih je 24.
