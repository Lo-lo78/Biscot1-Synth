# Biscot1 Synth 0.99.10 — TEST32.73

Sorgente completo condiviso tra VST3 e portable, basato sulla TEST32.72.

## F1 — anteprima del singolo frame

- Ctrl+Alt+Invio entra nello step.
- Su/Giù e Page Up/Page Down selezionano il frame e ascoltano il solo frame selezionato. Anche le modifiche, copia/incolla, taglio, cancellazione e Undo/Redo che cambiano il suono attivano l'anteprima.
- Spazio ascolta l'intero step, come prima; se tale anteprima è ancora attiva, un secondo Spazio la ferma. Una micro anteprima non impedisce di avviare subito quella dell'intero step.
- Escape o Ctrl+Alt+Invio torna a F1.
- L'anteprima del frame dura al massimo un periodo video (circa 20 ms PAL o 16,7 ms NTSC); il punto di osservazione ha granularità di circa 16 campioni audio. Il codice suona la Table isolata, come l'anteprima dello step, e la fa avanzare fino al frame richiesto prima di aprire l'ascolto. Nessun Gate o TEST artificiale, nessuna reinizializzazione del Noise al singolo frame. Non si tratta di una porzione della Song completa.

## F3 — transport della Song

- Su/Giù, Page Up/Down e Home/End cambiano lo step dell'order list e il punto di partenza. Spazio da fermo parte da quel punto; durante Play, le frecce verticali spostano il transport mantenendo la riproduzione.
- Spazio ferma e mantiene l'ancora manuale; Ctrl+Spazio mette in pausa/riprende dalla posizione effettiva. Ctrl+Alt+Sinistra/Destra conserva il seek a secondi; Ctrl+Alt+Spazio torna all'inizio. Un seek manuale crea un'ancora temporale fino alla successiva selezione di uno step.
- Pattern ripetuti in righe F3 distinte mantengono posizioni distinte; un ciclo usa la prima occorrenza raggiungibile. Le ripetizioni, la velocità F3 e il preroll HR entrano nella mappa. Le righe dopo Song End o dopo un ciclo infinito non sono raggiungibili.
- Per F3 il programma compilato viene mantenuto e riutilizzato finché il progetto non cambia; gli spostamenti non ricompilano ogni volta. L'indice riprende il meccanismo C64SeekState del SID Player e include inoltre lo stato completo reSIDfp (oscillatori, ADSR, Noise, filtri, ricampionamento, dither e coda audio parziale). Si tratta di RAM dell'host, non di memoria del Commodore o audio precalcolato.
- Un worker in background genera checkpoint riutilizzabili, intervallo minimo un secondo e massimo 384 checkpoint. Le Song molto lunghe aumentano l'intervallo. Il seek riparte dal checkpoint precedente (oppure da un emulatore già pronto) e avanza senza uscita audio fino alla posizione richiesta. Il primo seek in una zona non ancora indicizzata può richiedere più tempo. Nessuna promessa di seek istantaneo, in particolare sulla prima riproduzione.

## Verifiche locali

- TrackerC64TransportTest: audio float identico campione per campione dopo il ripristino in una sessione nuova, dopo ripristini all'indietro e riutilizzati, e dopo il loop, in otto combinazioni PAL/NTSC, 6581/8580, Single/Dual SID con Noise, TEST, Sync, Ring, PWM, filtro e ADSR.
- TrackerC64NativePlaybackTest: otto combinazioni PAL/NTSC, Single/Dual SID, Fast/Compact; audio non silenzioso e posizione C64 valida.
- In tre progetti di regressione privati: dimensioni SID 1877, 3057, 7027 byte, medesimo numero di frame, picco e media di cicli, identico hash delle scritture SID ordinate rispetto alla TEST32.72.
- Misura locale su una Song reale, emulatore già inizializzato: seek a 40,2799 s da zero 2318 ms, ripristino del checkpoint a 40 s e avanzamento residuo 15,5 ms; i successivi 4096 campioni per canale sono identici. Il costo di creare l'indice non è incluso nella seconda cifra; Windows e altre CPU possono differire.
- 106 verifiche statiche Python superate. Il nuovo test entra nella build CI Windows.
- Nessun cambiamento intenzionale al bytecode dell'export SID/PRG o al formato progetto. Non sono stati inclusi progetti privati. Il test locale è sul motore C++ nativo, non è una compilazione GUI Windows; VST3, portable, NVDA e ascolto su C64 fisico restano da verificare.
