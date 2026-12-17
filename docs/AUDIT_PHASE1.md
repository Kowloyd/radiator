# RADIATOR — Faza 1: tehnički audit postojećeg koda

Sve izmjereno na stvarnom procesoru (Linux build, JUCE 8.0.4) automatskim test programom.

## Rezime

| Oblast | Rezultat |
|---|---|
| Parametri | 42, nema duplih ID-jeva |
| Svaki parametar stiže do DSP-a | DA, osim onih čija funkcija zavisi od MIDI-ja ili transporta (napomene u tabeli) |
| Vraćanje stanja (50 nasumičnih stanja × 42 param.) | 2100/2100 tačno, MIDI mape i veličina GUI-ja se vraćaju |
| Sample rate 44.1–192 kHz × buffer 16–4096 (i promjenljivi bufferi) | 30/30 bez NaN-a, CPU najviše 6.3 % jednog jezgra (192 kHz) |
| Mono→mono, mono→stereo, stereo→stereo | rade; L/R kanali su potpuno nezavisni (L ulaz → R izlaz = 0) |
| Denormali | 20 s tišine posle signala: 1 % CPU (nema skoka) |
| Feedback 95 % | stabilno, pik 1.09 |
| Memcheck (valgrind) | **pronađen i ispravljen bug** (vidi P1), sada 0 grešaka |
| Promjena preseta tokom sviranja (25×) | bez NaN-a, bez eksplozije nivoa |
| Alokacije u audio thread-u | **ima** kad stižu MIDI poruke (vidi P3) |

## Pronađeni problemi

| # | Težina | Problem | Uzrok | Rješenje |
|---|---|---|---|---|
| P1 | **kritično (ispravljeno)** | Povremeni pik do +29 dB u desnom kanalu kod feedbacka | Indeks feedback delay linije je zbog zaokruživanja mogao biti tačno jedno mjesto iza kraja buffera → čitanje tuđe memorije | `RadiatorDSP.h`: indeks se vraća u opseg; memcheck čist |
| P2 | visoko | Tekst se pojavljuje iznad knoba pri radu mišem (Faza 4) | Svaki knob ima `setTooltip(...)` + `TooltipWindow` sa 700 ms kašnjenja → tooltip iskače dok se drži/vuče knob | Ukloniti tooltipe sa kontrola (i TooltipWindow) |
| P3 | srednje | Alokacija memorije u audio thread-u (38 malloc-a u testu sa MIDI-jem) | Lokalni `MidiBuffer` u `processBlock` raste pri dodavanju događaja | Unaprijed alociran član-buffer (`ensureSize` u `prepareToPlay`) |
| P4 | srednje | Klik pri promjeni SHIFT 2X | Faza bočne trake skoči ×2 | Crossfade starog i novog moda (~20 ms) u engine-u |
| P5 | srednje | Klik pri promjeni WAVE (naročito ka/od X-MOD) | Nagli skok modulacionog signala; drugi X-MOD glas se uključuje bez rampe | Glačanje modulacije (2 ms) i gainova glasova (5 ms) |
| P6 | srednje | Klik/rupa pri promjeni OVERSAMPLING-a | Reset filtera i promjena latencije | Kratak fade-out → promjena → fade-in |
| P7 | nisko | Blagi klik pri promjeni RANGE / QUANT skok | Množilac carriera se primjenjuje posle glačanja | Glačanje konačne frekvencije carriera u log domenu |
| P8 | nisko | Učitavanje preseta šalje svaki parametar dva puta (prvo default, pa vrijednost) | `applyValues` prvo resetuje sve | Izračunati konačne vrijednosti pa svaki parametar postaviti jednom |
| P9 | info | Vršni nivo u RING položaju ~+3 dB iznad ulaza (RMS isti) | Equal-power normalizacija bočnih traka | Ostaviti (zvučni karakter); opciono meki limiter iznad 0 dBFS |
| P10 | info | MIDI CC postavlja parametre iz audio thread-a | `setValueNotifyingHost` u `processBlock` | Uobičajena praksa u JUCE; ostaviti, dokumentovati |

## Tabela parametar ↔ GUI ↔ DSP

„Stiže do DSP-a” = relativna promjena izlaza kad se parametar pomjeri (0 = bez efekta). „Klik” = odnos najvećeg skoka signala pri trenutnoj promjeni parametra prema mirnom stanju (≈1 čisto, >3 čujan klik).

| Kontrola | ID | DSP odredište | Opseg | Default | Stiže do DSP-a | Klik | Status | Napomena |
|---|---|---|---|---|---|---|---|---|
| ON footswitch | `bypass` | izlazni crossfade dry/processed (host bypass) | 0..1 (bool) | Off | DA (1.774) | 1.0 | OK | host bypass, crossfade 15 ms |
| FREQ knob | `freq` | frekvencija carrier oscilatora | 0.65..4000 (float) | 440 Hz | DA (1.836) | 1.0 | OK |  |
| RANGE LOW/HIGH/QUANT | `range` | množilac carriera ×0.01 / ×1 / polutonovi | 0..2 (choice) | HIGH | DA (1.781) | 8.3 | POPRAVITI | blagi klik (carrier skoči ×100) → glačanje carriera u log domenu |
| RING MOD / FREQ SHIFT knob | `blend` | odnos gornje/donje bočne trake | -100..100 (float) | RING | DA (1.028) | 1.0 | OK |  |
| SHIFT 2X LOWER/OFF/UPPER | `shift2x` | dupli odnos faze za jednu bočnu traku | 0..2 (choice) | OFF | DA (1.390) | 81.4 | POPRAVITI | KLIK pri promjeni (skok faze bočne trake) → crossfade |
| TRACK knob | `track` | eksponent pitch-trackinga na carrier | -100..100 (float) | 0 % | DA (1.952) | 1.2 | OK |  |
| MIX knob | `mix` | equal-power dry/wet | 0..100 (float) | 100 % | DA (1.579) | 1.0 | OK |  |
| FEEDBACK knob | `feedback` | količina povratne sprege shiftera | 0..95 (float) | 0 % | DA (1.187) | 15.5 | POPRAVITI | nagli ulazak rezonance pri skoku 0→max; provjeriti duže glačanje |
| FB TIME knob | `fbTime` | dužina feedback delay linije | 0..250 (float) | 1 smp | DA (1.138) | 1.0 | OK |  |
| STEREO knob | `stereo` | fazni pomak carriera desnog kanala | 0..180 (float) | 0° | DA (1.339) | 1.0 | OK |  |
| RATE knob | `rate` | frekvencija LFO-a (free) | 0.1..55 (float) | 1.00 Hz | DA (1.832) | 1.0 | OK |  |
| SYNC dugme | `sync` | LFO prati BPM/ppq hosta | 0..1 (bool) | Off | nema promjene | 1.0 | OK | bez transporta radi slobodno na tempu hosta; u testu 120 BPM 1/4 = 2 Hz = isto kao RATE, pa nema razlike (očekivano) |
| podjela (combo) | `syncDiv` | muzička podjela za sync | 0..15 (choice) | 1/4 | DA (1.984) | 1.0 | OK |  |
| AMOUNT knob | `amount` | dubina modulacije carriera | 0..100 (float) | 0 % | DA (1.923) | 1.0 | OK |  |
| WAVE (8 dugmadi) | `wave` | talasni oblik modulatora | 0..7 (choice) | TRI | DA (1.987) | 135.8 | POPRAVITI | KLIK pri promjeni oblika (skok modulacije, X-Mod glas se uključi naglo) → glačanje |
| ENV TRIG dugme | `envTrig` | envelope okida modulator | 0..1 (bool) | Off | DA (1.985) | 1.0 | OK |  |
| ENV SENS knob | `envSens` | osjetljivost envelope followera | 0..100 (float) | 50 % | DA (1.936) | 1.0 | OK |  |
| STEPS knob | `numSteps` | dužina step sekvence | 1..8 (int) | 8 | DA (1.479) | 1.0 | OK |  |
| STEP 1 (sekvencer) | `step1` | vrijednost koraka 1 | -100..100 (float) | 0 % | DA (2.012) | 1.0 | OK |  |
| STEP 2 (sekvencer) | `step2` | vrijednost koraka 2 | -100..100 (float) | +50 % | DA (2.149) | 1.0 | OK |  |
| STEP 3 (sekvencer) | `step3` | vrijednost koraka 3 | -100..100 (float) | +25 % | DA (2.063) | 1.0 | OK |  |
| STEP 4 (sekvencer) | `step4` | vrijednost koraka 4 | -100..100 (float) | +100 % | DA (1.849) | 1.0 | OK |  |
| STEP 5 (sekvencer) | `step5` | vrijednost koraka 5 | -100..100 (float) | -25 % | DA (1.825) | 1.0 | OK |  |
| STEP 6 (sekvencer) | `step6` | vrijednost koraka 6 | -100..100 (float) | +50 % | DA (2.056) | 1.0 | OK |  |
| STEP 7 (sekvencer) | `step7` | vrijednost koraka 7 | -100..100 (float) | -50 % | DA (2.058) | 1.0 | OK |  |
| STEP 8 (sekvencer) | `step8` | vrijednost koraka 8 | -100..100 (float) | +75 % | DA (2.172) | 1.0 | OK |  |
| INPUT knob | `inGain` | ulazni gain wet puta | -24..24 (float) | 0.0 dB | DA (1.229) | 1.0 | OK |  |
| OUTPUT knob | `outGain` | izlazni gain | -24..24 (float) | 0.0 dB | DA (1.259) | 1.0 | OK |  |
| OS combo | `oversample` | oversampling 1x/2x/4x + latencija | 0..2 (choice) | 2x | DA (1.333) | 188.0 | POPRAVITI | KLIK pri promjeni (reset filtera, promjena latencije) → fade-out/fade-in |
| MIDI CARRIER dugme | `midiCarrier` | MIDI nota određuje carrier | 0..1 (bool) | Off | DA (1.974) | — | OK |  |
| GLIDE knob | `glide` | portamento MIDI carriera | 0..2000 (float) | 40 ms | DA (1.823) | 1.0 | OK |  |
| MIDI THRU dugme | `midiThru` | prosljeđivanje ulaznog MIDI-ja | 0..1 (bool) | On | nema promjene | — | OK | test nije slao MIDI na ulaz; funkcija provjerena ranije (thru prolazi) |
| PITCH > MIDI dugme | `pitchToMidi` | detektovana nota na MIDI out | 0..1 (bool) | Off | DA (MIDI out 0->5) | — | OK |  |
| TUNE footswitch | `tune` | push-to-tune postavlja FREQ | 0..1 (bool) | Off | — | — | OK | radi preko message thread timera; provjereno ranije (FREQ prati odsviranu notu) |
| EXPRESSION knob | `expr` | makro koji pomjera 7 parametara | 0..100 (float) | 0 % | DA (1.954) | 1.0 | OK |  |
| EXPRESSION → FREQ knob | `exFreq` | dubina expression-a na FREQ | -100..100 (float) | 0 % | DA (1.948) | 1.0 | OK |  |
| EXPRESSION → BLEND knob | `exBlend` | dubina expression-a na BLEND | -100..100 (float) | 0 % | DA (1.291) | 1.0 | OK |  |
| EXPRESSION → TRACK knob | `exTrack` | dubina expression-a na TRACK | -100..100 (float) | 0 % | DA (1.929) | 1.0 | OK |  |
| EXPRESSION → MIX knob | `exMix` | dubina expression-a na MIX | -100..100 (float) | 0 % | DA (1.702) | 1.0 | OK |  |
| EXPRESSION → RATE knob | `exRate` | dubina expression-a na RATE | -100..100 (float) | 0 % | DA (1.904) | 1.0 | OK |  |
| EXPRESSION → AMOUNT knob | `exAmount` | dubina expression-a na AMOUNT | -100..100 (float) | 0 % | DA (1.974) | 1.0 | OK |  |
| EXPRESSION → FEEDBACK knob | `exFeedback` | dubina expression-a na FEEDBACK | -100..100 (float) | 0 % | DA (0.242) | 1.0 | OK |  |
