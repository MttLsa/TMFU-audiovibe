# Microvibe — glitch, texture, percussioni ed effetti, music effect AU (aumf)/VST3

Regole comuni: `../CLAUDE.md`. Lavora solo dentro questa cartella.

- Versione: 1.2.0 — aggiornala in `CMakeLists.txt` (o nel file di progetto), README e workflow insieme.
- Identità: PLUGIN_CODE Mcvb, MANUFACTURER Tmfu, BUNDLE_ID com.tmfuaudiovibe.microvibe.
- Build e installer: `.github/workflows/microvibe.yml` (parte solo per modifiche in `Microvibe/`).

## Dove sta cosa
- `Source/dsp/`: Engine, Glitch, Texture, ModalPerc, Fx, Shepard, Tuning, Lanes, Modulators
- `Source/PluginEditor.cpp`: modello del font (`ui::typeface`)
- `resources/presets.json` da `tools/gen_presets.py`; manuale da `tools/make_manual.py`
- `docs/PROGETTO.md`: progetto dettagliato (leggi solo la sezione che serve)
- `third_party/MTS-ESP/`: non modificare

## Stato (max 5 righe, sostituire a ogni sessione)
- v1.2.0 (2026-11-28): Undo/Redo; default trasparente (mix 100 %, tutto spento, Glitch off, preset "Init"); dry ritardato
  quanto la latenza di Wobble/Vinyl/Tape (niente flanger); silenzio totale a DAW ferma; tolti WIDTH e NORM; titolo in Urbanist Light.
- Test: `MicrovibeTest <dir> units` e `check` tutti OK su Linux. Manuale `docs/Microvibe_Manuale_v1.2.0.pdf` (Inter) e screenshot rigenerati (2026-11-29).
