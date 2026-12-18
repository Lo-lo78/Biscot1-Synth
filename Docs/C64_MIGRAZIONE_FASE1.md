> Nota storica: questo documento descrive la preparazione precedente a TEST32.61. Per lo stato attuale del sorgente consultare RELEASE_NOTES_0.99.10_TEST32.61.md.

# Biscot1 C64 — migrazione, fase 1 (preparazione del core)

Base esatta: Biscot1 Synth 0.99.10 TEST32.60. Questo archivio è uno snapshot
sorgente completo di lavoro, NON TEST32.61, NON una release da compilare
per l'utente. Nessun progetto musicale privato è incluso. Non pubblicare.
Il contributo di Luca alla ricerca (Zero Page, BSS, codice automodificante,
scritture dirette, tabelle condivise e organizzazione musicale) è il
riferimento tecnico per le fasi successive.

## 1. Esito dell'analisi

Il risolutore musicale è già comune a VST3 e Player. Entrambi compilano
Source/PluginProcessor.cpp, che costruisce le bank native e converte i SID
Fragment con l'automazione dei subslice. compileNativeTracker() usa
compileSong() (Pattern o anteprima limitata) o compileArrangement() (Song
intera). prepareNativeTrackerExport() congela banche e fragment prima del
thread; TrackerC64ExportJob.h orchestra cancellazione/progresso e i due
editor consumano lo stesso Program. Non serve un nuovo tracker o un
secondo editor.

TrackerC64Song.h contiene la logica musicale autorevole: risoluzione delle
lane e delle priorità dei proprietari di filtro/LFO, polifonia, curve,
legato, pitch, PWM, modulazione durante il Release, applicazione di HR,
preroll e fusione della preparazione con le ultime frame della sezione
precedente. Il backend di TEST32.60 in TrackerC64Program.h è invece un
emettitore per timeline ordinata, con ricerca di rappresentazioni
compresse. Il Legacy usa anche Zero Page $F7/$F8 e non va presentato come
Zero Page Free. La preview Session usa il 6510/reSIDfp e un contatore
tickAddress: un futuro backend usato in preview dovrà mantenere il
contratto di trasporto, non soltanto emettere i registri corretti.

I Research 01–06 isolano progressivamente pitch, modulazioni, scheduler
e tabelle native. R07 Compact comprime note/eventi e mantiene la
temporizzazione buffered, ma usa aree ZP fisse; 2197 byte non sono
confrontabili come RAM totale con R10. R08 elimina la coda intermedia
nelle varianti direct e sperimenta la protezione della ZP; R09 CurveFast
usa curve di transizione riutilizzabili, con correzioni esatte. R10
elimina la ZP con operandi automodificanti, stato ordinario RAM e BSS.

R10 NON è ancora universale. Il file zero/unified.cpp dipende da
ProjectInput.h (lettore del Lab, che non importa progetti con Fragment),
da run.py (modifica temporanea delle intestazioni e probe CSV), da
scheduling finito Single SID PAL con una sola Song ripetuta 2–4 volte,
da due voci glide OP1/OP3, curve di 6/7 tick, vibrato OP2 con mezzo
semitono e pochi gruppi, da un particolare coefficiente oscillatore,
alias delle destinazioni PWM, forme/route statiche e limiti del packing
di eventi/correzioni. Non basta rinominare unified.cpp in Fast.
Asm::stateFixes/stateOps/embedCandidates/embeddedState sono statici e
devono diventare stato per singola compilazione (due finestre/istanze
possono esportare in contemporanea). Preservare i limiti espliciti del
prototipo fino alla loro rimozione verificata.

## 2. Cosa contiene questa fase

- Source/TrackerC64CompilerInput.h: struttura posseduta NativeResolvedInput
  (config, frame ordinate non appiattite, section repeat, loop target,
  provenienza Song e offset locali, hint musicali, timestamp cursore e
  indicazione del tail). L'osservatore sincrono opzionale consegna voci
  effettive, parametri già risolti, note, origine/overlay/fragment,
  trigger, gate, release, stati/valori LFO, proprietari e filtro.
  Gli span dei parametri sono validi SOLO durante la callback; il
  futuro emettitore deve copiarli/compattarli quando necessario. Il
  campo tick dell'osservatore è locale, prima del preroll di HR; la
  timeline ordinata e le section sono la prova finale, non l'osservatore.
  Le osservazioni non sono ancora una IR musicale serializzata o un
  nuovo sequencer. In particolare i registri di un Fragment possono
  sovrascrivere pitch/modulazioni sintetiche: il flag fragment e la
  sequenza di scritture prevalgono sulla nota virtuale.

- Source/TrackerC64Song.h: punti espliciti di osservazione e funzione
  resolveNativeArrangement() per ottenere l'input senza eseguire
  alcun backend. Il percorso normale compileSong()/compileArrangement()
  resta quello di TEST32.60. Nessuna alterazione degli algoritmi DSP,
  curve, gate, ADSR, HR, release, MIDI o formati dei progetti.
  compileResolvedLegacy() è il percorso esplicito di confronto, non
  un fallback silenzioso per un futuro profilo nativo.

- Source/TrackerC64NativeVerify.h: verificatore generico offline per
  nuovi kernel unbanked Zero Page Free. Verifica effettive istruzioni
  con il MOS6510 incluso contro l'input musicale indipendente (non
  contro la tabella di diagnostica prodotta dal candidato). Controlla
  Init, Play per registro/valore/ordine, ripetizioni, loop, budget di
  cicli, memoria caricata, BSS, pagine riservate, ZP (inclusi $00/$01),
  letture e scritture fuori area, con BSS e ZP iniziali avvelenate.
  Misura i cicli nominali, scostamenti dal writer buffered a 28 cicli,
  intervalli Gate e Test. Se i risultati sono parziali, errori o budget
  superato, non accetta il candidato. Fascia iniziale deliberatamente
  conservativa: immagine+BSS contigui da almeno $0801 e sotto $A000,
  range esplicito di pagine libere dopo il BSS, stack ammesso e
  scritture ai soli registri SID dichiarati. Le dummy read degli STA
  indicizzati sul SID sono normali; il bus piatto non distingue dummy
  da lettura intenzionale. Non simula VIC-II/CIA/IRQ/NMI, ROM banking
  o analogica. Il rilevamento dei marker è un banco di prova del
  codice generato, non una sandbox per eseguire SID arbitrari ostili.
  Per i profili futuri il requisito di reinit e verifica temporale
  separata resta necessario. Il verificatore non è installato nella
  produzione o sul thread audio.

- Tests/run_c64_migration_preflight.py: esegue in directory temporanea
  test C++20 standalone, includendo il lettore Lab SOLTANTO nei test,
  regressione fragment già presente, confronto indipendente R10 e
  benchmark binario Dajece. Non usa CMake o JUCE. Con --baseline usa
  una copia intatta della TEST32.60 e confronta byte per byte gli
  output SID e PRG dei due percorsi. Con --benchmarks usa i dati
  privati esterni; non li copia in questo archivio.

Esecuzione locale (Linux, GCC; Windows non verificato):
    python3 Tests/run_c64_migration_preflight.py
    python3 Tests/run_c64_migration_preflight.py --baseline /path/TEST32.60 --benchmarks /path/Benchmark_privati

## 3. Obiettivi e politica di ammissione delle fasi successive

1. Fast: portare prima i componenti riutilizzabili di R10, evitando
   ogni dipendenza dal nome del brano, dal filesystem, dal probe CSV,
   dai globali statici e dai particolari rapporti musicali. Scheduler
   su section/pattern/ordine, memoria allocata a simboli per compilazione,
   routine condivise, specializzazione in base ai controlli attivi,
   rappresentazione di durate arbitrarie e voci indipendenti. Gli
   algoritmi adatti al caso R10 restano specializzazioni ammesse SOLO
   se il controllo strutturale e il confronto con l'input risolto
   sono completi. Nessuna sostituzione di un parametro non supportato.

2. Compact: portare il principio di compressione R07 e il packing
   di R10, ma usare lo stesso allocatore RAM e non ZP.
   Dati e routine comuni, scegliere rappresentazioni confrontando i
   byte COMPLESSIVI, incluso BSS e stato dei decoder. Il riferimento
   di timing preferibile per le scritture sensibili è buffered
   (R07/R08 protected buffered). Una versione che conserva l'ordine
   ma cambia i cicli NON può essere descritta come PCM identica.

3. Legacy: continuare a usare esattamente il compilatore TEST32.60
   con le stesse opzioni; non disabilitare deep optimization.
   Si propone Legacy come selezione iniziale fino alla verifica
   musicale/hardware degli altri profili. Se una configurazione
   non è supportata da Compact o Fast, errore esplicito con ragione;
   nessun cambio di profilo automatico. Eventi letterali esatti in
   un native kernel, quando previsto dal profilo e verificato,
   non sono fallback all'emettitore Legacy.

4. Verifica: confrontare scritture Init/Play, ripetizioni, loop,
   CPU, memoria e reinit; aggiungere controlli dei tempi relativi
   di Gate, Test, AD/SR, HR e Release; test con più fasi/envelope
   e verifica audio su reSIDfp, poi ascolto dell'autore e prova
   fisica C64 (PAL e NTSC, SID 6581/8580, diverse condizioni IRQ).
   R10 passa l'ordine ma cambia la cadenza. Non imporre i numeri
   di Portamentio a configurazioni più complesse. Una rappresentazione
   non deve perdere funzioni per raggiungere 3 KiB. La policy di
   budget deve misurare tutte le sezioni, inclusi idle/loop e picchi.

5. Memoria/packaging: Program::image, Monitor::used e sidFileSize()
   attualmente assumono sostanzialmente l'immagine caricata. Non
   nascondere BSS o metterlo nei byte del trailer di durata. Distinguere
   metadata RAM caricata, BSS, RAM motore, ZP e intervallo/stack host.
   Impostare esplicitamente le pagine PSID libere dopo il BSS:
   secondo readSID startPage=0 significa che il player può inferire
   le pagine libere dalla SOLA immagine, quindi non va usato con
   BSS esterno. R10 dichiara $14..$9F, coerente con fine BSS $13CA
   esclusiva. Non è garanzia di un host arbitrario e non riserva
   automaticamente BSS in un PRG. Per il PRG occorre un bootstrap
   appropriato (avvio BASIC/SYS, setup memoria/tempo, inizializzazione
   BSS e I/O) da validare senza invadere il player. R10 è PSID-only.
   Conservare la durata privata, la metadata standard PSID e il
   ramo PRG Legacy; verificare il caricamento reale. Specifica:
   https://github.com/libsidplayfp/readSID/blob/main/SID_file_format.txt
   (campi $78/$79, letti durante questa fase).

6. Interfaccia (soltanto dopo un backend generalizzato e verificato):
   un selettore accessibile Compact/Fast/Legacy nello stesso workflow
   di export, stesso comportamento dei due prodotti, shortcut esistenti,
   progressivo/cancellazione condiviso. Il worker usa copie congelate.
   Estendere il report Ctrl+T con una struttura dati risultante dal
   backend e cache con stamp di revisione + profilo (e configurazione);
   un report di preview veloce deve essere marcato stima, non spacciato
   come report dell'esportato. Mostrare file SID, RAM caricata, BSS,
   RAM totale motore, ZP, CPU media e massima nominali, distinguendo
   dati non ancora verificati. Non cambiare silenziosamente shortcut,
   focus, bordi silenziosi o la posizione di anteprima; salvare
   preferenze con compatibilità dei progetti esistenti. Per la fedeltà
   sonora, usare il backend realmente esportato nella modalità di
   ascolto/verifica della Song quando pronto; micro-anteprima e scrub
   hanno requisiti differenti, preservare il contatore tickAddress
   e i timestamp di trasporto. Nessun cambiamento al Synth esteso,
   al normale SID Player o a Digi Tune.

## 4. Benchmark

Portamentio: il progetto "prima prova.biscot-c64project" è stato letto,
quattro ripetizioni solo in memoria. 3335 chiamate musicali della
timeline (66,555 s con metadato di durata), 32764 scritture. Il report
R10 indipendente riproduce 3068 B PSID, 2944 B caricati, 73 B BSS,
3017 B motore, 1740,86 cicli medi attivi / 2320 picco = 8,86% /
11,80% nominale PAL. Zero Page letta/scritta: zero. Tutte le scritture
coincidono per ordine/registro/valore con il progetto risolto e R05.
Tutte le posizioni temporali di scrittura differiscono dal riferimento
buffered; delta nominale -152..1842 cicli. Gate minimo 198 contro 308
cicli, 773 intervalli, di cui 7 nella stessa frame; nessun intervallo di
Test in questo benchmark. Reinit a call 5000 verificato dal comparatore
indipendente, non è ancora una prova hardware. Il precedente rendering
libsidplayfp/reSIDfp non era PCM identico; non rieseguito qui.

Bassoloso2: progetto fornito. 929 frame, 7991 scritture ordinate, SID
Legacy quick 3956 B. R07 Compact 1879 B è un precedente esperimento
specifico, non una prova zero-page-free. Non è ancora stato generato
un R10 generalizzato per Bassoloso2.

Dajece: nello ZIP non c'è il progetto .biscot-c64project, solo
dajece.sid e dajece_TEST32.58.sid. Il confronto binario flat-bus
su 10000 Play è riproducibile: 14044 scritture, stesse posizioni
nominali e stesso ordine tra le due versioni. 9153/5643 B file,
9029/5519 B caricati, durata incorporata 34554 ms. Finestra di misura
derivata dal metadato (1733 chiamate): 1062,02/2349,50 cicli medi,
2497/4712 di picco. I dati non misurano il nuovo backend. Serve il
progetto originale per la verifica del futuro Fast/Compact.

## 5. Limiti della consegna

Questo è codice di preparazione, con test autonomi. Non è stato
generato un nuovo motore 6510 generalizzato né alcuna nuova
esportazione Compact/Fast. Legacy e produzione rimangono invariati
nei punti di chiamata; NON si chiede all'utente di compilare una nuova
versione Windows. Nessuna modifica ad About, Guide, interfaccia o
numerazione prima che i profili siano effettivamente pronti.
Non sono stati eseguiti un build MSVC/JUCE del VST3 o del Player
portable, CI Windows, NVDA, nuova prova PCM, o test C64 fisico.
CMake non è disponibile nell'ambiente locale di questo passaggio;
i test standalone usano GCC e il sorgente MOS6510 incluso. I log
sono nella cartella Docs/C64_Migrazione_Log. Il precedente checkpoint
e i suoi benchmark sono rimasti intatti.

### Esito finale preflight eseguito

PASS: 26 configurazioni (24 sintetiche: 6 scenari per Single/Dual SID
PAL/NTSC, più Portamentio e Bassoloso2). Confrontati 52 PSID/PRG
byte per byte contro l'albero TEST32.60 intatto. Verificati anche la
ricostruzione dalla nuova interfaccia (stessi byte, frame, loop,
timestamp cursore e release), l'osservatore opzionale indipendente,
la copertura dei descrittori e della provenienza. PASS: la regressione
originale TrackerC64FragmentControlsTest, verifica reale 6510 su
fixture sintetica Dual NTSC con scritture ripetute Gate/Test, rifiuto
di valore alterato, BSS in conflitto con le pagine del driver, accessi
ZP e budget incompleto. PASS: R10 vs progetto, R10 vs R05 e reinit,
Dajece confronto binario. Il log completo è PREFLIGHT_GCC.log.
