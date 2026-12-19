# TEST32.68 — Trasporto Song, continuità F2/F3 e ottimizzazione 6510

## Tracker C64, VST3 e portable
- F1 SID Table conserva il suo modello; F2 Pattern conserva la griglia condivisa e deterministica. F3 contiene la Song finale.
- Alt+P in F1/F2 alterna Pattern Mode (default) e Song Mode. NVDA riceve il nome del modo. In Song Mode Space avvia/ferma la Song, Ctrl+Space mette in pausa/riprende e i comandi di trasporto operano sulla Song; muovere il cursore tra le celle non la sposta né provoca mini-anteprime. Passare da F1 a F2/F3 non cambia il modo; modificare il progetto può arrestare il trasporto. Alt+P è personalizzabile negli shortcut del tracker. In F3 Apply and play song attiva Song Mode.
- F3 accetta, per esempio, `0x2, 1x3, 0` (Pattern 0 due volte, Pattern 1 tre volte, Pattern 0 ancora). Loop position è 1-based; 0 = nessun loop, la Song termina all'ultimo elemento. Per la griglia fissa F2 non espone più i vecchi End/Off/Repeat globali: ordine, ripetizioni e fine sono compiti di F3. Un trigger Table e le automazioni per operatore rimangono in F2.
- Delete su Transpose ripristina zero (pitch originale della SID Table); Delete su Speed ripristina il valore di default. Anche la mini-anteprima F2 usa lo Speed della corsia effettiva; le tre voci sono indipendenti.
- La timeline F3 ora risolve tutte le occorrenze finite di Pattern tramite un solo clock, senza ricominciare a calcolare arrotondamenti o inizializzare le voci a ogni confine. Una Table ancora attiva può attraversare il confine e un trigger successivo la sostituisce; inviluppi, pitch, LFO e stato SID non sono azzerati sistematicamente. Le automazioni F2 iniziano secondo le impostazioni del nuovo Pattern. Le ripetizioni non aggiungono tick. Il loop di Song riusa la traccia compilata, con ripristino mirato del registro quando necessario.

## Export 6510
- Backend Fast: internamento delle orderlist uguali, riferimenti e contatori compatti quando convenienti, nuove WAIT brevi, ricerca dizionario/segmenti e costi misurati sui blocchi effettivamente distinti.
- Nove byte di BSS, zero Zero Page. Nessun duplicato della routine player per ripetizione. Verifica delle scritture SID ordinate su MOS6510, inclusi i confini, loop e re-init.
- Misure e analisi degli indizi tecnici in `Docs/C64_Migrazione_Log/TEST32.68_Audit_Luca.md`. Log sintetico della nuova suite in `Docs/C64_Migrazione_Log/TEST32.68_verifica.txt`.
- Compilatore a frasi: la ripetizione identica è economica; modulazioni e stato musicale differenti possono richiedere dati distinti. Non ancora un interprete generale nativo di tutte le SID Table/automazioni. Il Research 10 rimane disponibile per le tracce legacy compatibili.

## Limiti
- Griglia PAL/NTSC a un aggiornamento per frame; non aggiunti CIA/multispeed IRQ. Non tutti i BPM possono avere identica durata intera per ogni step, ma gli arrotondamenti non vengono riavviati ai confini F3.
- Loop infinito della Song: la traccia compilata ripete una fase finita, non simula un LFO a fase libera per un numero arbitrario di cicli.
- Fast verifica registri, valori, ordine e frame; le posizioni in cicli delle scritture possono differire. Il trasporto di anteprima usa il backend legacy sulla timeline risolta.
- Risoluzione fixed-grid limitata a 250000 frame per l'intera Song finita; i progetti eccedenti non vengono troncati silenziosamente.
- Il PSID esportato è ancora a un solo subtune; i test di re-init non sono una certificazione multi-subtune.
- Test core C++20, emulazione 6510 e reSIDfp in Linux. Compilazione completa JUCE/MSVC, NVDA e ascolto su C64 fisico non eseguiti. Nessun benchmark o progetto musicale privato incluso nel sorgente.
