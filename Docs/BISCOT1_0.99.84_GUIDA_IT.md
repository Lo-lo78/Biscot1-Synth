# Biscot1 Synth e Player 0.99.84 — guida operativa

## Controlli comuni
- VST3: Alt+Q apre il Tracker, Alt+P il Player, Alt+S i SID Fragments, Alt+D Digi Tune. Portable: Alt+Shift+Q apre il Tracker.
- Alt+Shift+M apre tutti i menu. In precedenza Alt+Shift+F apriva solo File: non è più un comando fisso. Escape dal menu restituisce il focus e annuncia la posizione. Le voci dei menu mostrano gli shortcut configurati. File > Edit Shortcuts permette di modificarli e salvarli.
- Ctrl+Alt+K cambia tema Standard/Keyboard nelle griglie che lo supportano. About nel Portable contiene un campo multilinea in sola lettura; frecce, Home/End e Ctrl+Home/End permettono di consultarlo.
- Nel Portable il titolo indica la pagina e lo slot o lo step del Tracker. In VST3 l'ingresso è annunciato con “Tracker”.

## Tracker C64
Crea un progetto con Ctrl+Alt+Shift+I. Scegli Game - Raster (1x, per giochi) o Music - CIA (1x–4x, PRG musicale a schermo nero), PAL/NTSC, modello SID e BPM disponibile. Tipo e moltiplicatore sono fissi per tutta la vita del progetto. Ctrl+Alt+Shift+P modifica le proprietà consentite. Ctrl+Alt+Shift+Su/Giù cambia il BPM disponibile. Per verifiche audio usa un progetto creato con il motore attuale.

F1: SID Table, sequenza di eventi e automazioni del suono. F2: Pattern, avvia le Table indipendentemente nelle tre corsie sulla griglia musicale. Una cella vuota non arresta la Table. Un nuovo evento sostituisce il precedente indipendentemente dal release. F3: Song, ordine dei Pattern, ripetizioni, speed, loop, fine e mixer. Alt+P alterna Pattern/Song; F1/F2 selezionano Pattern, F3 Song. Space Play/Stop; Ctrl+Space Play/Pause. Ctrl+Alt+Sinistra/Destra scrubbing, Ctrl+Alt+Spazio rewind. Alt+Shift+M, File > Export SID / PRG, apre l'esportazione. Ctrl+T apre il monitor C64.

### Navigazione
- Ctrl+1: Length e impostazioni; Ctrl+2: Steps (regione principale); Ctrl+3: Repeat, Speed, Transpose delle ripetizioni in F1/F2. In F3 non c'è la terza regione.
- Ctrl+Su/Giù: Table precedente/successiva in F1, Pattern precedente/successivo in F2. La posizione del cursore rimane nelle rispettive pagine.
- Ctrl+Alt+Su/Giù: step non vuoto precedente/successivo. In F3 tutti gli step contengono i campi fissi. In F1 Ctrl+Pagina Su/Giù cerca il medesimo parametro.
- Su/Giù: step; Sinistra/Destra: parametro; Alt+Su/Giù: valore; Alt+Sinistra/Destra: incremento. Ctrl+Sinistra/Destra riordina parametri F1/F2.
- Ctrl+Invio: numero Table/Pattern o passaggio dal Pattern selezionato in F3 a F2. Ctrl+J: numero di step (anche F3). Shift+Su/Giù o Shift+Pagina Su/Giù seleziona gli step; Ctrl+C/X/V copia/taglia/incolla. Canc azzera gli step selezionati F3.
- Invio: modifica valore; Alt+Invio: aggiunge parametro F1/F2; F3 ha campi fissi. L: Length; R: Repeat; l'editor annuncia il nome e NVDA legge l'editazione. Escape annulla e torna alla posizione.
- Ctrl+Alt+Invio in F1: Frame Editor. Su/Giù ascolta un singolo tick (1x circa 20 ms, 2x circa 10 ms PAL); Space ascolta l'intero step. Gate Off cambia il bit Gate nel frame specificato, non annulla il Release analogico SID. Se vuoi un taglio netto usa una forma d'onda Off o un Release appropriato. Escape ritorna alla Table.
- Portable: File > MIDI input device (Tracker), o Project > MIDI note input. Scegli il dispositivo; le Note On entrano solo negli step F1 con focus sulla griglia. Non è un synth MIDI nel Player; non scrive F2/F3.

### Mixer della Song (F3)
Length imposta il numero di step di Song (0-based). I campi di ciascuno step sono Pattern, Repeat, Transpose Op1, Op2, Op3 (semitoni, −96/+96), Speed, Loop Target, Loop Count, Song End, Cutoff Offset, Master Volume e Curve. In Dual SID gli offset si applicano allo stesso numero di operatore di entrambi i chip.

Cutoff Offset da −2047 a +2047 si somma al cutoff SID calcolato (compresi LFO, envelope e automazioni); 0 non modifica il Pattern. Il risultato è limitato a 0–2047. Il filtro resta condiviso sul singolo chip.
Master Volume da 0 a 15 scala il volume hardware del Pattern e preserva i bit di modalità filtro di $D418: 15 è neutro, 0 azzera. Curve da −100 a +100, 0 quadrata, interpola cutoff e master dal valore corrente a quello del prossimo step di Song, attraverso tutte le ripetizioni del corrente. Il transpose è invece fisso per lo step. Per un fade-out imposta master 15 e Curve 100 sullo step che deve scendere, master 0 sul successivo. Per fade-in inverti 0 e 15. Il valore finale è mantenuto sullo step terminale. Nessuna interpolazione audio artificiale: il SID ha 16 valori di volume, quindi il fade rimane quantizzato.

## Player e Portable
Tab alterna elenco e griglia quando attiva. Alt+L apre la griglia. Ctrl+O apre SID (i nuovi file sono protetti), Ctrl+Alt+L cambia il lucchetto. Ctrl+Tab cicla le playlist, Ctrl+N crea una playlist, Ctrl+F4 la chiude. Ctrl+S salva la lista, Ctrl+Shift+S salva con nome, Ctrl+Alt+S salva la multiplaylist; Ctrl+Alt+Shift+S salva con nome. I SID aperti da Esplora file si accumulano nella lista dedicata. Space Play/Stop, Ctrl+Space Play/Pause. Alt+Shift+M elenca i comandi correnti, ad esempio Audio Settings, MIDI input device, Export Audio e About. Il Player non riceve note MIDI per riprodurre i SID.
Il resto delle funzioni del synth, Digi Tune, effetti e slice è descritto nella [guida storica estesa](BISCOT1_0.99.10_GUIDA_IT.md); per Tracker, menu, trasporto e playlist fa fede questa guida.

## Pubblicazione
Versione 0.99.84, tag v0.99.84 dopo compilazione e verifica Windows. VST3 e Portable condividono il sorgente.
