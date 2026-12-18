# TEST32.67 — Griglia F2 deterministica, Song F3 e 6510 phrase kernel

## Tracker C64, VST3 e portable
- F1 SID Table contiene gli eventi e la loro durata. F2 Pattern contiene le tre corsie (sei in Dual SID) e i trigger. F3 Song contiene un ordine di Pattern F2 con ripetizioni e loop. F2 conserva i vecchi slot Song da 0 a 99, ora usati come Pattern.
- La griglia F2 è a passi temporali fissi, condivisi fra le corsie. La velocità della Table non modifica la durata delle celle F2. La cella vuota non è uno stop; una Table continua fino alla fine o a un nuovo trigger della stessa voce. Gli offset espliciti rimangono intenzionali. Con PAL, 125 BPM = 6 frame video per step; 16 celle = 96 frame di griglia. Un kick di 4 step a 4x dura un solo step F2.
- Space in F1 ascolta la Table; Space in F2 ascolta il Pattern corrente in modalità fixed grid. F3 apre l'editor accessibile della Song finale: ad esempio `0x4, 1, 0x2` significa Pattern 0 quattro volte, Pattern 1 una volta, Pattern 0 due volte. Repeat per entry 1–256. Loop position è 1-based, 0 = nessun loop. Apply and play song ascolta la Song finale. L'ordine vuoto conserva i collegamenti Next Song già esistenti.
- Da F2 Shift+Enter si esporta la Song, si salva il progetto e si può scegliere Pattern timing. Fixed grid è il default, anche quando si apre un vecchio progetto senza flag; Legacy timing è mantenuto solo come confronto esplicito. I vecchi arrangiamenti possono cambiare suono e durata. F3, timing e loop sono salvati nel progetto. Nessun requisito di retrocompatibilità musicale con il vecchio modello.
- Il limite di un frame per evento rimane: non viene aggiunto il multispeed IRQ a 8x o 16x. Le modifiche sono condivise dai due prodotti; le modalità Synth e Player non sono state ridisegnate.

## Export 6510
Nuovo backend Fast a frasi riutilizzabili, con contatori per le ripetizioni di blocchi e sezioni, dizionario di pacchetti/forme, attese compresse e scritture SID dirette. Dieci byte BSS, nessuna lettura/scrittura Zero Page. Ricerca delle granularità e verifica effettiva del 6510, non solo simulazione di alto livello: ordine dei registri/valori, frame, loop, re-init e riserva RAM. La scelta automatica confronta i backend compatibili; il kernel matematico Research 10 e i backend precedenti restano disponibili, e Compact conserva le proprie garanzie di timing. Il PRG usa il player generato e il loader già esistente.

Misure private, progetto riprovamoce. SID con header incluso; CPU media/picco sono cicli per Play misurati sull'emulatore MOS6510, percentuali riferite a 19656 cicli per frame PAL, non a una raster IRQ completa con altri carichi.
| Export | Byte SID | Play | Scritture | Cicli medi | Picco |
|---|---:|---:|---:|---:|---:|
| Originale 32.66 fornito | 7826 | 2347 | 8874 | 421.692 | 4073 |
| 32.67 Fast, vecchio timing | 4087 | 2347 | 8874 | 258.075 | 1853 |
| 32.67 Fast, fixed grid | 3980 | 2076 | 4597 | 212.564 | 1858 |

A timing invariato: -47.8% dimensione, -38.8% cicli medi, -54.5% picco; stesse scritture ordinate del riferimento. La riga fixed grid è un arrangiamento temporalmente diverso e non è un confronto a parità di musica. Entrambi gli export 32.67 completano la riproduzione reSIDfp, audio finito e non silenzioso. Verifica Zero Page 0/0. I private benchmark e gli export non sono inclusi nel sorgente.

## Limiti e prossimi passi
- Il kernel a frasi comprime eventi SID già risolti offline, non è ancora l'interprete nativo di tutte le SID Table, modulazioni e operandi musicali. Per le modulazioni non ripetitive possono rimanere molti dati.
- L'ordine delle scritture e il frame corrispondono alla traccia risolta; il ciclo esatto delle scritture dentro il frame può cambiare in Fast. Non si dimostra identità PCM, né la fedeltà di ogni singolo effetto del tracker.
- Il compilatore di sezioni continua a preparare/restaurare lo stato a inizio sezione secondo l'implementazione precedente: il trasporto F3 ha ordine e contatori, ma non garantisce ancora la continuità assoluta di inviluppi, gate, hard restart e modulazioni a cavallo dei Pattern.
- Test separati C++20, emulatore MOS6510 e audio reSIDfp eseguiti localmente sotto Linux. Compilazione completa JUCE/MSVC, verifica NVDA e ascolto hardware C64 da effettuare.
