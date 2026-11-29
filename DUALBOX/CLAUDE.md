# DUALBOX (ex Twinbox) — groovebox ibrida, strumento AU/VST3/Standalone

Regole comuni: `../CLAUDE.md`. Lavora solo dentro questa cartella.

- Versione: 2.18.0 — aggiornala in `CMakeLists.txt` (o nel file di progetto), README e workflow insieme.
- Identità: PLUGIN_CODE Twbx, MANUFACTURER Twnb (non cambiare), BUNDLE_ID com.tmfuaudiovibe.dualbox.
- Build e installer: `.github/workflows/dualbox.yml` (parte solo per modifiche in `DUALBOX/`).

## Dove sta cosa
- `Source/PluginProcessor.*`, `Source/Params.*`, `Source/Presets.*`: processore, parametri, preset
- `Source/dsp/`: motori (MicroEngine = sezione A, LimeEngine/LimeFX = sezione B, ModMatrix, SampleLibrary)
- `Source/gui/`: pannelli (MicroSection, LimeSection, GlobalPanel, LfoPanel, PresetBrowser)
- `resources/presets_A.json`, `presets_B.json` generati da `tools/gen_presets.py`; manuale da `tools/make_manual.py`
- `third_party/` (signalsmith): non leggere né modificare

## Stato (max 5 righe, sostituire a ogni sessione)
- v2.18.0 (2026-11-28): Undo/Redo; filtro master spostato in un SECTION FILTER per sezione (`gui/SectionFilter.*`, parametri
  `a_mf_*`/`b_mf_*` in fondo al layout, HP/BP/LP uno alla volta, sessioni vecchie migrate); MULTI OUT con 3 bus (Main, Section B,
  Section A); titolo DUALBOX in Urbanist Light.
- Test `DualboxTest` tutti OK su Linux. Manuale `docs/DUALBOX_Manuale_v2.18.0.pdf` e screenshot in `docs/` rigenerati (2026-11-29).
