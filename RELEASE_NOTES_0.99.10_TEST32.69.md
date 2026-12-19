# TEST32.69 — Compressione Fast 6510, secondo passaggio

Solo il backend Fast a frasi cambia rispetto alla TEST32.68. La risoluzione
musicale F1/F2/F3, le SID Table, il trasporto, il clock assoluto e il
comportamento di Pattern/Song sono invariati; Legacy e Compact non sono
modificati.

## Ottimizzazioni
- Dizionario a template misti: la sequenza dei registri è condivisa e i
  valori costanti vengono salvati nella descrizione; solo gli operandi
  variabili occupano spazio nel flusso. Il template mantiene l'ordine e
  tutte le scritture, compresi registri duplicati e Gate/TEST/ADSR.
- Cluster di template: lo stesso shape può essere diviso per valori
  costanti (per esempio byte di frequenza/noti e modulazione PWM variabile),
  se il costo stimato complessivo diminuisce. Si mantengono le prove
  full-packet, shape-only e mixed per confrontare i costi.
- Ricerca di sottosequenze esatte a offset arbitrari, non solo blocchi di
  lunghezza fissa. Hash solo per la ricerca: ogni match viene confermato
  confrontando i token. Il player usa i medesimi puntatori e contatori.
- Condivisione di sottostringhe/suffissi tra record immutabili (pacchetti,
  frasi e orderlist), senza decompressione aggiuntiva durante Play.
- Il loop di scrittura dei pacchetti completi usa il confronto con Y invece
  di decrementare un contatore RAM a ogni scrittura; gestisce fino a 126
  scritture ordinate. Un salto condizionato all'indietro che attraversa una
  pagina viene sostituito da BEQ + JMP per non effettuare letture fittizie
  al di fuori della RAM dichiarata nelle immagini piccole.
- BSS 9 byte, Zero Page 0 byte. Il compilatore convalida il 6510 reale in
  emulazione prima di accettare il candidato. Nessuna quantizzazione dei
  valori o deduplicazione delle scritture musicali.

## Risultati
Stessa timeline e stessi eventi risolti della 32.68, SID inclusivo di header.
Progetto A: 2221 -> 1890 byte (-14,9%), PRG 2099 -> 1768 byte;
1571 frame, 3153 scritture, cicli medi/Play 222.721 -> 196.469, picco 1787 -> 1787.
Progetto B: 4797 -> 3537 byte (-26,3%), PRG 4675 -> 3415 byte;
2076 frame, 4484 scritture, medio 206.934 -> 207.913, picco 1660 -> 1655.
Progetto storico C: 6069 -> 5185 byte Fast (-14,6%), medie 561.051 -> 556.623,
picco 2181 -> 2208. Kernel matematico Research 10 invariato.

Il confronto indipendente dei due binari 32.68/32.69 (10.000 Play per
coppia) conferma uguaglianza dei registri, valori e ordine per frame e
identica durata dichiarata. Il ciclo preciso di molte scritture
intra-frame cambia; non si promette identità PCM. I render reSIDfp di
entrambi i progetti terminano con audio non silenzioso.

## Limiti
La ricerca offline è più articolata e può allungare l'export Fast.
La ricerca di frasi variabili è limitata a 24000 token e 4096 candidati;
la ricerca di cluster aggiuntiva è limitata sulle timeline molto grandi.
Non si garantisce una riduzione per ogni progetto: il compilatore
seleziona su costo e limiti di CPU, e le sequenze non ripetitive possono
richiedere dati distinti. Non è un interprete generale di modulazioni in
tempo reale sul 6510. I limiti musicali della 32.68 rimangono.
Non è stato compilato il prodotto JUCE/MSVC completo né testato NVDA o
hardware C64 fisico. Nessun progetto musicale o benchmark privato incluso.

## Verifiche finali
Preflight completo della migrazione, suite fixed grid e continuous arrangement,
nuovi test template misti, condivisione suffissi, Dual SID, trim e 126
scritture, 105 controlli statici e render PAL/NTSC single/dual reSIDfp passati.
Il test di 4 e 200 occorrenze produce in entrambi i casi 617 byte (32.68:
614 byte): i 3 byte aggiuntivi sono il salto sicuro di pagina, non dati
duplicati. Nessun aumento della dimensione al crescere delle ripetizioni.
I log sintetici sono in Docs/C64_Migrazione_Log/TEST32.69_verifica.txt.
