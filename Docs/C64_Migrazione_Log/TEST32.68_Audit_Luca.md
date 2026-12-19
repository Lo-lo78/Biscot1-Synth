# TEST32.68 — Verifica tecnica dei quattro indizi

## 1. Clock / BPM / 50 Hz

**Confermato l'errore di fase ai confini; non confermato un overflow WAIT.**
Nel fixed grid 32.67 le sezioni erano risolte indipendentemente da tick
locale zero. Ai BPM frazionari non si conservava la fase di arrotondamento
quando si ripeteva o cambiava Pattern. La 32.68 usa il tick assoluto
dell'arrangiamento e converte le coordinate temporali in frame mediante
arrotondamento cumulativo. Il driver PSID rimane VBI (speed flag 0), senza CIA
timer o IRQ multispeed; la frequenza PAL reale è circa 50.12 Hz. Non ha senso
aggiungere un CIA frazionario se il requisito è già una griglia VBI.
Con un BPM frazionario l'alternanza delle durate intere è inevitabile;
l'errore è limitato a meno di un frame invece di ricominciare a ogni confine.

Le WAIT hanno semantica esplicita: n frame senza scritture, compresi quelli
contati dal decoder; le WAIT corte e i percorsi con carry di puntatore
sono verificati eseguendo il 6510, non assumendo che una codifica sia corretta.
Non è stato riscontrato un difetto autonomo a x2/x3 a livello byte RLE.

## 2. Confini Pattern / Song / re-init

**Confermato.** La risoluzione separata e l'inizializzazione dello stato a
inizio sezione non rappresentavano una singola esecuzione musicale. Adesso
gli eventi vengono risolti sulla timeline F3 globale, le SID Table attive
possono proseguire nel Pattern successivo e i nuovi trigger le interrompono
solo quando previsto. Il frame di hard restart iniziale non viene aggiunto
a ogni ripetizione. I contatori del player non introducono un frame vuoto
in corrispondenza del cambio di blocco. L'ordine eseguito è confrontato
frame per frame con la versione musicalmente equivalente in un solo
Pattern. Il loop e il re-init sono testati separatamente, anche sporcando
la memoria di stato. Un loop ripete la traccia compilata, non implementa
una modulazione a fase arbitraria all'infinito; un cambio di subtune
distinto non è testabile perché l'export attuale è mono-subtune.

## 3. Gate / Drum / Early exit / Direct write

**Non riprodotta l'omissione D418 in una Song solo percussiva.** La suite
verifica init, volume non nullo nella traccia Play e gli eventi Gate
0 -> 1. La verifica del compilatore include sequenza ordinata di registri
e valori per ogni frame, non solo il valore a fine frame. I passaggi di
hard restart sono testati all'inizio, fra sezioni e al wrap del loop.
Sono conservati anche quando Gate 0 e Gate 1 cadono nello stesso frame.
Il backend Fast può cambiare il ciclo esatto delle scritture dentro il
frame: questo non è una dimostrazione di identità audio PCM, né di
equivalenza analogica degli inviluppi su un SID fisico.

## 4. SMC / BSS / dimensione della Song

**Confermata possibilità di inefficienza, non confermato il caso specifico
3 KB -> 7 KB come duplicazione integrale.** Le orderlist identiche vengono
internate, i riferimenti 1-byte e i repeat compatti sono scelti solo quando
convenienti. I dizionari sono dimensionati sui blocchi distinti; WAIT
corte e nove byte BSS (prima dieci). Il BSS è RAM fuori dall'immagine
caricata; gli operandi SMC fanno parte del codice, non di una seconda
copia per ogni istanza. Zero Page verificata in lettura e scrittura.

### Diff esatto su progetto A (stesso ordine F3, 5 occorrenze)
Dimensioni in byte, header PSID incluso. Code include operandi SMC.
Le scritture non sono identiche tra le due versioni perché abbiamo corretto
la risoluzione musicale; ognuna è verificata contro la propria traccia.

| Sezione | TEST32.67 | TEST32.68 | Delta |
|---|---:|---:|---:|
| Header PSID | 124 | 124 | 0 |
| Codice incl. SMC | 387 | 404 | +17 |
| Dizionario pacchetti + puntatori | 686 | 235 | -451 |
| Blocchi + puntatori | 804 | 1184 | +380 |
| Orderlist | 181 | 233 | +52 |
| Puntatori sezioni | 21 | 21 | 0 |
| Tag durata | 20 | 20 | 0 |
| Totale SID | 2223 | 2221 | -2 |
| BSS escluso dal file | 10 | 9 | -1 |

| Misura | 32.67 | 32.68 |
|---|---:|---:|
| Play | 1571 | 1571 |
| Scritture SID | 3181 | 3153 |
| Cicli medi/Play | 193.403 | 222.721 |
| Picco/Play | 1853 | 1787 |
| Due occorrenze | 2026 B | 1799 B |
| 48 occorrenze | 2278 B | 2274 B |

Il contatore delle ripetizioni riduce la crescita dell'ordine: nel caso
32.68, passare da 5 a 48 occorrenze aggiunge 53 byte, senza duplicare il
player. Un test sintetico con pattern identico produce 614 B sia per 4
che per 200 occorrenze.

Progetto B (fixed grid): 3980 -> 4797 byte, 2076 Play in entrambe le versioni,
4597 -> 4484 scritture, media 212.564 -> 206.934 cicli, picco 1858 -> 1660.
L'aumento di dimensione è reale; la nuova traccia non è equivalente a quella
precedente in quanto non impone lo stesso stato a ogni confine. Non è stato
raggiunto l'obiettivo di fare regredire la dimensione di tutti i brani.
In entrambi i progetti il render reSIDfp termina con energia audio non nulla.
Sono misure di Play in emulazione, non di occupazione completa di una IRQ.

### Coppia storica di circa 3/7 KB
Nel materiale privato è stata individuata una coppia candidata della
famiglia di esperimenti sul portamento. SID storico: 7228 byte, 124 di
header e 7104 di immagine. Research 10: 3068 byte, 124 di header e 2944 di
immagine, 73 byte BSS secondo la mappa del generatore. Entrambi dichiarano
un subtune, PAL e speed flag VBI. Research 10 usa calcolo matematico
specializzato, non solo compressione di un'identica orderlist.
Non è disponibile una mappa simboli del binario storico da 7228 byte:
non è possibile separare in modo affidabile codice, tabelle, operandi SMC
e BSS di quel binario, né attribuire la differenza alla sola copia di Song.
L'archivio non identifica univocamente la coppia esatta segnalata da Luca;
quindi questa è un'analisi di una coppia candidata, non il diff richiesto
dei due export associati alla sua osservazione. Il diff esatto riproducibile
sopra riguarda invece lo stesso progetto A nelle due versioni.

## Suite

- Drum-only, kick 4/4; kick e hi-hat agli ottavi; speed kick x1/x2/x3 e
  hi-hat su clock indipendente. PAL, BPM coerente con 7 frame/step e 123 BPM
  non coerente. 12 colpi di kick e 24 di hi-hat; confronto completo fra
  Pattern concatenati e Pattern appiattito. Log dei trigger nel file
  TEST32.68_verifica.txt.
- Cambio Pattern, repeat, nuova Table che sostituisce una Table attiva,
  Table che prosegue nella cella vuota e nel nuovo Pattern.
- Delete Transpose e Speed, Speed indipendente, loop, hard restart e
  reinizializzazione con memoria di stato sporcata.
- Copia dell'ordine con stesso Pattern, 4 e 200 occorrenze.
- Preflight di migrazione con i benchmark privati preesistenti: passato.
  Nessun benchmark o binario musicale privato è incluso nel sorgente.
- Nessun test Windows/NVDA, C64 fisico o vero cambio tra subtune PSID.
