# Biscot1 Synth 0.99.10 — TEST32.75
20 dicembre 2026 · sorgente comune VST3 e Biscot1 Player portable

## Export Fast: istruzioni native al posto di dati ripetuti

Questa versione integra la variante bilanciata del laboratorio TEST32.75.
Non cambia la musica risolta dal tracker, la griglia F1/F2/F3, il BPM,
la Engine Speed, i retrigger, i parametri, il formato progetto, il player
o i comandi NVDA. Mantiene tutti i candidati di TEST32.74.

- Due flussi cronologici condividono il dizionario: il prefisso delle
  scritture sulle voci e le scritture filtro/coda. Gli eventi intercalati
  o con registro discendente rimangono in coda, in ordine originale.
- WAIT lungo usa due byte; i token precedentemente riservati ai WAIT
  brevi vengono usati per più token di dizionario quando conviene.
  I pacchetti densi (soglia 14) possono diventare istruzioni 6510
  dirette, mantenendo eccezioni letterali e scritture ripetute.
- La ricerca offline estende il periodo massimo a 1024 tick per il
  candidato nuovo. La variante bilanciata supporta una sorgente
  triangolare Q8 esatta, una sorgente entro 4 bit (periodo massimo
  512), una sorgente delta a 2 bit con tre differenze frequenti e
  escape letterale. Il 6510 calcola/decodifica i valori a ogni tick;
  non emette nuovi eventi SID se nel resolver quel tick è vuoto.
- Il generatore funziona solo quando le tabelle periodiche sono
  rappresentabili esattamente; non è un interprete generale di tutte
  le modulazioni o una quantizzazione delle curve.
- Fase, contatori WAIT e puntatori sono separati dai dati condivisi.
  Fase avanza anche su WAIT; ogni sezione/ripetizione ripristina lo
  stato locale della rappresentazione, non l'inviluppo SID.
- Nessun uso della Zero Page da parte di Init e Play. Lo stub
  standard CIA e l'header PSID della TEST32.74 restano invariati per
  il multispeed. Nessuna modifica al tempo musicale.

## Selezione automatica

Il candidato è aggiuntivo, nel solo profilo Fast (SID/PRG). Questa prima
integrazione lo prova sui progetti a singolo SID, Engine Speed 2–4x,
con almeno 4096 byte di RAM nella miglior rappresentazione precedente
e tra 64 e 50000 tick memorizzati. Vince solo se:

1. Il core MOS6510 riproduce esattamente i registri, valori e ordine per
   ogni tick della timeline, anche in loop e al re-init.
2. Non accede alla Zero Page, rispetta memoria/BSS e il budget di Play.
3. Risparmia almeno il 10% della RAM rispetto al candidato precedente.
4. Picco <=24% del tick nominale, media <=12%.

In caso contrario si conserva il candidato precedente. Nessun fallback
a frequenza minore e nessuna degradazione automatica della risoluzione.
A 1x, Dual SID, Compact e Legacy restano disponibili i percorsi
precedenti. VST3 e portable mostrano "native modulation and independent
streams" nel report dell'export quando vince questo motore.

## Risultato sul riferimento privato 2x

| Misura | TEST32.75 |
|---|---:|
| File SID (header incluso) | 11992 byte |
| File PRG (indirizzo di caricamento incluso) | 11870 byte |
| BSS | 50 byte |
| Letture/scritture Zero Page | 0 / 0 |
| Tick attivi | 5221 |
| Chiamate Play incluse le 2 terminali | 5223 |
| Scritture SID ordinate verificate | 33675 |
| Cicli medi per tick | 934.754 |
| Cicli di picco per tick | 2004 |
| Budget tick nominale PAL 2x | 9828 cicli |
| CPU nominale media / picco | 9.51% / 20.39% |

Il riferimento esportato con TEST32.74 era 18535 byte, BSS 9,
468,967 cicli medi e 1787 di picco. Risparmio file 6543 byte (-35,30%),
con un aumento del carico CPU deliberatamente accettato. Tre riferimenti
privati PAL 1x (1877, 3057, 7027 byte) restano identici byte per byte alla
TEST32.74.

Questi risultati sono misure di un progetto specifico, non una garanzia
per ogni brano. Il confronto esatto riguarda evento, valore, ordine
e tick, non il singolo ciclo di scrittura dentro il tick; l'audio
fisico del SID può dipendere anche da questo. Il margine di CPU nominale
non comprende ogni possibile carico VIC-II, IRQ o periferica.

## Verifiche locali

Compilazione C++20/GCC del core completo MOS6510/CIA/VIC/reSIDfp, senza
JUCE: 16 test TrackerC64 passati, compresi NativeCompiler, NativeVerify,
ContinuousSong, FixedGrid, Modulation, FrameEditor, OrderGrid, Transport,
NativePlayback, Multispeed e LaneCompiler. Il nuovo test esegue immagini
sintetiche a 2–4x PAL/NTSC, con ripetizioni, loop e fine song, fasi oltre
256, Gate/TEST, eccezioni letterali, tick vuoti e scritture discendenti.
Verifica sia il trace indipendente sia il clock PSID/CIA nel player
reSIDfp e il boot del PRG nel modello C64; verifica inoltre lo stesso
audio dopo un checkpoint e la selezione automatica: a 2x vince il
candidato, a 4x con gli stessi eventi viene rifiutato per il picco CPU.
107 controlli statici passati. Il test nuovo è incluso nel workflow
Windows e nel preflight offline. Nessun progetto privato incluso.
Resta necessaria la compilazione VST3/portable Windows/MSVC e la
verifica d'ascolto su C64 fisico e NVDA.
