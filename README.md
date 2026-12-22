# PULSO-8

Synth percussivo semi-modulare a 8 step. Progetto personale.

- `engine/`  motore audio in C++ (senza dipendenze)
- `web/`     interfaccia e versione browser (`python3 build.py` -> `dist/PULSO-8.html`)
- `plugin/`  plugin JUCE 9 (VST3, AU, standalone) con la stessa interfaccia
- `tests/`   prove del motore e dell'interfaccia

## Scaricare il plugin
Scheda **Actions** -> ultima esecuzione -> **Artifacts** (macOS o Windows).

macOS (firma locale, non notarizzata): copia `PULSO-8.vst3` in `~/Library/Audio/Plug-Ins/VST3/`
(e `PULSO-8.component` in `~/Library/Audio/Plug-Ins/Components/`), poi da Terminale:

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/PULSO-8.vst3
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/PULSO-8.component

Windows: copia la cartella `PULSO-8.vst3` in `C:\Program Files\Common Files\VST3\`.

Dopo aggiornamenti dell'interfaccia: `python3 build.py` e commit di `dist/PULSO-8.html`.
