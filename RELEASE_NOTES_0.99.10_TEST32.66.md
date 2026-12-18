# TEST32.66 — Nuovo progetto Tracker C64, VST3 e Player portable

- Ctrl+Alt+Shift+I nella griglia F1 Pattern o F2 Song apre sempre la richiesta Save / Don’t save / Cancel. ESC e Cancel non modificano il progetto. Anche l’annullamento del selettore file lascia intatto il progetto.
- Save sovrascrive il progetto C64 già nominato o apre Save As quando il progetto non ha ancora un nome. Fallimenti di salvataggio impediscono l’inizializzazione.
- Dopo Save o Don’t save vengono azzerati Pattern, Song, metadati, configurazione dei SID, riferimenti ai SID Fragment e il pool dei Fragment del progetto; viene riaperta la finestra Single/Dual SID, PAL/NTSC, modello, Title, Author, Released e BPM nativo.
- VST3: il reset riguarda il progetto C64; synth, playlist del Player e preset DAW non vengono reinizializzati. L’annullamento del setup lascia il Tracker senza progetto, pronto alla successiva apertura.
- Portable: la memoria del progetto precedente non viene caricata di nuovo dopo il reset; viene rimosso soltanto il file di recupero automatico LastC64Project.xml. I file .biscot-c64project salvati dall’utente non vengono eliminati.
- Non modifica il compilatore 6510, la griglia BPM, l’export né il motore audio.
