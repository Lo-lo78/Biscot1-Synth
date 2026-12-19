# TEST32.70 — Griglia Song, accessibilità e codifica WAIT

Sorgente completo comune a VST3 e Player portable. La griglia deterministica
F2 e la risoluzione delle SID Table della 32.69 non sono state sostituite.

## Tracker
- F1 dice SID, Table, step, parametro e valore al cambio Table; niente
  prefisso OP nella corsia OP. In F1/F2 Left/Right nella stessa riga
  annuncia solamente parametro/valore. Alt+Left/Right imposta l'incremento
  (1/5/10/15/20) di Alt+Up/Down; Ctrl+Left/Right resta riordino parametri.
- Enter modifica il valore, Alt+Enter apre il picker, Ctrl+Enter sceglie
  Table/Pattern ed espone il nome del campo a NVDA. Nel picker Ctrl+Enter
  (e Ctrl+Shift+Enter, binding esposto) inserisce e resta. Le assegnazioni
  factory precedenti vengono migrate, i mapping personalizzati conservati
  salvo conflitti di combinazione.
- F3 ha Length (1–100) e righe con Pattern, Repeat, Transpose, Speed,
  Loop Target, Loop Count, Song End. Loop Target -1 è Off; target
  zero-based all'indietro o riga corrente; Loop Count 0 infinito, 1
  singola visita, 2 due visite totali. Song End prevale dopo Repeat.
  Speed globale si applica al tempo del Pattern, non altera le impostazioni
  F1/F2; oltre un passo per frame il compilatore rifiuta l'ordine.
  L modifica Length, Ctrl+Enter apre il Pattern in F2. Space in F3
  riproduce la Song; Alt+P/F1/F2 conservano i modi di riproduzione.
- La trasposizione F3 è risolta per-occurrence prima della generazione del
  flusso SID (non è una nuova istruzione di pitch dinamico del 6510);
  la nota fissa F1 mantiene il proprio comportamento. L'ordine salva e
  ricarica tutti i parametri; i vecchi '0x2, 1' vengono ancora letti.
- Explorer: passaggio del .sid come argomento, anche all'istanza già
  aperta. Si usa una nuova playlist se la corrente contiene elementi;
  gli altri tab sono conservati. L'importazione esistente avvia Play.
  Ripristino del focus all'attivazione portable e al focus root VST.

## Fast 6510
- Allocazione adattiva degli opcode WAIT in funzione del massimo numero
  di scritture letterali: 0 = WAIT lungo, 1..N = pacchetti letterali,
  N+1..126 = WAIT in un byte, 127 = fine blocco, 128..255 = dizionario.
  Quando N=25 sono disponibili fino a 101 frame di WAIT in un byte.
  N=126 lascia soltanto il WAIT lungo. Una pausa musicale non autorizza
  la rimozione dell'inizializzazione SID o dei cambi Gate.
- Eliminato SEC ridondante nei rami WAIT: CMP ha già impostato il carry
  e la routine readBlock non modifica il carry. Nessuna modifica alle
  scritture ordinate del SID. Nuove lunghezze esatte di frase fino a
  1024 token, entro il precedente limite di ricerca.
- Per Fast viene emessa e verificata anche la soluzione 32.69. Una
  variante adattiva sostituisce questa soluzione solo se occupa meno
  RAM e non aumenta né il picco né il medio misurato; se la variante
  combinata non supera il filtro, le due modifiche vengono provate
  separatamente. Compact/Legacy non cambiano. BSS 9 byte e Zero Page 0
  per il kernel a frasi. La ricerca offline può richiedere più tempo.

## Verifiche
105 controlli statici aggiornati e passati. Suite C++20 standalone
FixedGrid, ContinuousSong, NativeCompiler, nuova OrderGrid passate.
OrderGrid controlla la persistenza, le note 67/55/60 agli istanti 0/12/18,
loop finito/infinito, verifica CPU del flusso e WAIT di 100 frame in un
opcode. In un caso sintetico il SID passa da 545 a 543 byte.
Quattro/200 istanze identiche rimangono entrambe di 615 byte (617 nella
32.69). Il test continuo comprende drum-only, kick/hat x1/x2/x3 a tempo
intero/frazionario, confini, hard restart e loop.

Progetti privati A/B: confronto con le misure 32.69 documentate
nel changelog precedente, Fast, griglia fissa:
- A: 1890 -> 1877 byte; 1571 frame, 3153 scritture, picco 1787 invariato,
  media 196.469 -> 194.922 cicli.
- B: 3537 -> 3533 byte; 2076 frame, 4484 scritture, picco 1655 invariato,
  media 207.913 -> 207.638 cicli.

Tre SID privati: eseguito il codice originale con emulatore MOS6510 su
flat bus, ricostruite le sequenze di scritture/WAIT e le sezioni, riprodotta
la dimensione del planner 32.69; i candidati sono stati verificati con
il verificatore ordinato. Non è un re-export dei progetti originali
(che non sono stati forniti per questi tre SID).
- Esperimento 1, 694 Play: 1561 -> 1559, picco 1792 invariato,
  media 205.072 -> 204.633.
- Esperimento 2, 10774 Play: 1806 -> 1804, picco 1787 invariato,
  media 196.937 -> 196.564.
- Esperimento 3, 10779 Play: 1820 -> 1758, picco 1571 invariato,
  media 197.342 -> 197.090.
La variante più piccola dei primi due non supera il filtro CPU; non viene
selezionata. Il confronto tra 2 e 3 non isola il costo della pausa perché
le strategie di compressione selezionate sono diverse. La pausa resta
cinque frame e può occupare un opcode WAIT, ma il totale del file include
ordini, puntatori, inizializzazione, Gate, ecc.

Non è stata compilata l'applicazione JUCE/MSVC completa in questo ambiente;
scorciatoie, voce NVDA, focus e associazioni Explorer devono essere provati
su Windows. L'uguaglianza dei registri/valori/ordine per frame non implica
identità dei cicli intra-frame, audio PCM o prova su C64 fisico.
Nessun progetto o SID privato inserito nello zip.
