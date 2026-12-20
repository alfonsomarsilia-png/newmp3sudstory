# mp3 sud story: che mi hai convertito a fare in wav se non mi vuoi più bene

Saturatore "simil analogico" + distruttore lo-fi in formato **VST3** (Windows / macOS), per Ableton Live.
Nel browser dei plugin di Ableton compare come **mp3 sud story** (il VST3 limita i nomi a 63 caratteri:
il titolo completo è scritto nell'interfaccia).

## Catena del segnale
Low Cut -> Drive -> saturazione asimmetrica (tanh, 4x oversampling) -> DC blocker -> Wobble (wow + flutter + drift)
-> Downsample -> Bit Depth -> Hiss + Crackle -> High Cut 24 dB/oct -> Output -> Mix

## Parametri
| Knob | Cosa fa |
|---|---|
| Drive | spinta in saturazione, 0-24 dB (volume compensato in automatico) |
| Warmth | asimmetria della curva: più armoniche pari, suono più "caldo" da valvola/nastro |
| Wobble | instabilità di intonazione da nastro/cassetta (wow lento + flutter + deriva casuale) |
| Bit Depth | 16 = off, scendi verso 4 per distruggere la risoluzione |
| Downsample | riduzione del sample rate con aliasing voluto (0 = off) |
| Low Cut / High Cut | filtri; l'High Cut a 24 dB/oct dà il suono "mp3 stretto" |
| Hiss | fruscio da nastro |
| Crackle | scoppiettii da vinile |
| Output | volume finale |
| Mix | dry/wet (parallel processing) |

Il plugin riporta ad Ableton ~6 ms di latenza (compensata automaticamente).

## Come ottenere il file .vst3
### Opzione A, senza installare nulla (consigliata)
1. Crea un repository su GitHub e carica tutto il contenuto di questa cartella (compresa `.github`).
2. Tab **Actions** -> "Build VST3" -> **Run workflow**.
3. A fine build scarica gli **Artifacts** (uno per Windows, uno per macOS universal).

### Opzione B, in locale
Servono CMake e un compilatore (Visual Studio 2022 su Windows, Xcode su macOS):
```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCOPY_AFTER_BUILD=ON
cmake --build build --config Release
```
Il file esce in `build/Mp3SudStory_artefacts/Release/VST3/`.

## Installazione
- **Windows:** copia `mp3 sud story.vst3` in `C:\Program Files\Common Files\VST3`
- **macOS:** copia in `~/Library/Audio/Plug-Ins/VST3`, poi da Terminale:
  `xattr -cr ~/Library/Audio/Plug-Ins/VST3/"mp3 sud story.vst3"` (il plugin non è firmato)
- **Ableton:** Preferences -> Plug-ins -> attiva i VST3 (su Windows anche "Use VST3 System Folders") e fai Rescan.
