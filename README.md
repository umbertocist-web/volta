# Volta

Simulatore di ampli e pedali per chitarra, leggero e personale. Gira come app per Windows e macOS.

![Volta](docs/interfaccia.png)

- **2 ampli**: Velvet 65 (pulito) e Brit 800 (crunch). Ognuno può caricare un profilo **NAM** (`.nam`). Senza profilo usa un ampli interno.
- **3 cabinet**: ognuno può caricare un file **IR** (`.wav`). Senza IR usa una simulazione interna.
- **7 pedali**: Gate, Squeeze (compressore), Drive (tipo TS9), Fuzz, Chorus, Echo (delay), Hall (riverbero).
- **Pedaliera riordinabile**: trascina i pedali o il blocco ampli. Ciò che sta a sinistra dell'ampli è PRE, ciò che sta a destra è POST.
- **3 preset di fabbrica**, master, input e meter.

## Scaricare l'app già pronta (consigliato)

Ogni volta che il codice viene caricato su GitHub, GitHub compila l'app da solo.

1. Apri il repository su GitHub e vai nella scheda **Actions**.
2. Clicca sull'ultima build con la spunta verde.
3. In fondo alla pagina, sotto **Artifacts**, scarica `Volta-Windows` oppure `Volta-macOS`.

**Primo avvio su Mac**: l'app non è firmata da uno sviluppatore Apple, quindi macOS la blocca. Fai clic destro sull'app, scegli **Apri** e poi conferma **Apri**. Ti chiederà anche il permesso di usare l'ingresso audio: rispondi sì.

**Primo avvio su Windows**: SmartScreen potrebbe avvisarti. Clicca **Ulteriori informazioni** e poi **Esegui comunque**.

## Impostare l'audio

1. Collega la chitarra alla scheda audio.
2. In Volta clicca **Options → Audio/MIDI Settings** in alto a sinistra.
   - Su Windows scegli il driver **ASIO** della tua scheda: ha la latenza più bassa.
   - Come ingresso seleziona quello dove hai collegato la chitarra.
   - Imposta il buffer più basso che non dà scoppiettii: 64 o 128 campioni vanno bene.
   - Imposta la frequenza a **48000 Hz**: quasi tutti i profili NAM sono fatti a 48 kHz.
3. L'ingresso è attivo da subito. Se usi le casse interne del computer e senti fischi (larsen), abbassa il volume oppure attiva **Mute audio input** nelle stesse impostazioni. Con le cuffie o con delle casse esterne non c'è problema.

## Dove trovare profili e IR

- Profili NAM gratuiti: [tone3000.com](https://www.tone3000.com). Cerca il tuo ampli preferito e scarica il file `.nam`.
- IR di cabinet gratuiti: molti produttori li regalano, per esempio Celestion, York Audio e OwnHammer offrono pacchetti di prova.

Nell'app, **Carica profilo .nam** carica il profilo nell'ampli selezionato, e **Carica IR (.wav)** carica l'IR nel cabinet selezionato. I file restano memorizzati alla riapertura.

## Compilare da soli (facoltativo)

Servono CMake 3.24 o successivo e un compilatore: Visual Studio 2022 su Windows, Xcode su Mac.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Volta_Standalone
```

La prima volta scarica da solo JUCE e Neural Amp Modeler. L'app finisce in `build/Volta_artefacts/Release/Standalone/`.

C'è anche un test automatico che fa suonare tutti i pedali e controlla che non ci siano problemi:

```
cmake -S . -B build -DVOLTA_BUILD_TESTS=ON
cmake --build build --config Release --target VoltaRenderTest
```

## Struttura del codice

| Cartella / file | Contenuto |
|---|---|
| `Source/Parameters.h` | Elenco di pedali, ampli, manopole e preset: qui si aggiungono o rinominano |
| `Source/dsp/Pedals.h` | Il suono dei 7 pedali |
| `Source/dsp/AmpStage.*` | Ampli (NAM o interno), equalizzatore, cabinet (IR o simulazione) |
| `Source/PluginProcessor.*` | La catena audio nell'ordine scelto, salvataggio delle impostazioni |
| `Source/PluginEditor.*`, `Source/ui/` | L'interfaccia grafica |
| `.github/workflows/build.yml` | La compilazione automatica per Windows e Mac |

## Licenze

- JUCE: gratuito per uso personale. Prima di vendere l'app o una pedaliera che la contiene, controlla la licenza su [juce.com](https://juce.com/get-juce/).
- Neural Amp Modeler Core: licenza MIT.
