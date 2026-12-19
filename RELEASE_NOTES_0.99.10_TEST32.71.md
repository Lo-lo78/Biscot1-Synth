# TEST32.71 — Fasi condivise 6510, Transpose F2, Explorer

Sorgente completo comune a Biscot1 Synth VST3 e Biscot1 Player portable.
La griglia e il risolutore musicale della TEST32.70 restano invariati
quando i nuovi Transpose F2 sono a zero.

## Export Fast SID/PRG

- Il compilatore cerca per ogni sezione una fase di 1–256 frame e vota
  il valore più frequente a ciascuna posizione per i registri PWM e cutoff.
  Nessuna quantizzazione dei valori SID: vengono sostituite soltanto le
  scritture che coincidono esattamente; tutte le eccezioni restano letterali.
  I frame vuoti rimangono vuoti. Gate, TEST, frequenze e ADSR non vengono
  eliminati né riordinati.
- Due operatori che condividono la stessa tabella possono usare un unico
  valore letto dal 6510. Le tabelle immutabili sono condivise anche con
  la codifica esistente delle frasi quando i byte coincidono.
- Il contatore di fase è un byte; 0 come limite rappresenta 256. Si
  aggiorna anche durante WAIT e si azzera nel preciso cambio/ripetizione
  di sezione, senza ripristinare lo stato musicale o aggiungere frame.
  La mappa dei valori generati usa esclusivamente BSS e SMC, Zero Page 0.
- Il candidato viene accettato soltanto dopo esecuzione indipendente
  MOS6510, verifica delle scritture ordinate, inclusi loop/re-init,
  risparmio di almeno il 10% della RAM rispetto alla scelta 32.70,
  e rispetto del budget Fast (12% picco e 9% medio nominali, oppure
  non superamento di un riferimento già sopra il budget). Nessuna
  sostituzione obbligatoria. Compact e Legacy restano invariati.
- È una rappresentazione ciclica esatta dei valori SID già risolti,
  non un interprete generale che calcola LFO, curva ed envelope
  direttamente dalle impostazioni F1/F2. Una curva che non si ripete
  o un effetto non riconosciuto resta nel flusso ordinario.
- Il monitor e il messaggio di export possono indicare
  "shared modulation phases".

### Misure sul progetto privato fornito dall'utente, Fast PAL

| | TEST32.70 | TEST32.71 |
|---|---:|---:|
| SID file | 9131 | 7027 |
| PRG file | 9009 | 6905 |
| Dati caricati (senza header) | 9007 | 6903 |
| BSS | 9 | 24 |
| RAM totale | 9016 | 6927 |
| Picco cicli | 1787 | 2115 |
| Media cicli | 480.586 | 513.774 |
| Zero Page | 0 | 0 |

SID: -2104 byte (-23.04%). Picco 10.76% del budget nominale PAL
(19656 cicli); media 2.61%. Le modulazioni selezionate hanno 9767
scritture riconducibili a tre sorgenti condivise (due PWM low comuni,
cutoff low e high). 2588 frame, 17849 scritture; zero divergenze
rispetto alla risoluzione e al SID precedente. Verifica anche del nuovo
programma, inclusa reinizializzazione e accessi Zero Page. I valori
e il loro ordine nel frame sono identici; l'esatta posizione in cicli
dentro il frame non è garantita, e non è una prova PCM/C64 fisico.
Altri due progetti privati hanno mantenuto il compilatore precedente,
1877 e 3057 byte, verificati senza letture/scritture Zero Page.

## F2 Pattern

Nei controlli dopo Repeat, le celle sono Speed 1, Transpose 1,
Speed 2, Transpose 2, ecc., cinque coppie per riga come F1.
In modalità C64 il nome di Speed resta Table Speed, perché non
modifica la griglia temporale globale. Transpose è per operatore
e ripetizione, in semitoni (-96..96), default 0. Si somma al
Transpose della SID Table, allo step F2 e all'ordine F3, senza
modificare la SID Table originale. Entrata numerica, incremento,
Home/End e reset coerenti con gli altri valori. Le nuove
impostazioni sono salvate nei progetti e nei pacchetti dei Pattern;
il formato precedente viene ancora letto con default zero.

## Player portable: Explorer SID

- La prima apertura da Esplora risorse crea (o usa un tab vuoto
  senza nome per) una playlist "Explorer SID". Tutte le aperture
  successive, anche con un'altra playlist attiva, ritornano al
  medesimo tab e accodano i SID. Il primo nuovo elemento suona.
- Più argomenti o notifiche in rapida successione sono accodati,
  non sovrascritti. Attesa se un'importazione/dialogo è in corso.
- Il marcatore della playlist di Explorer resta nella sessione,
  anche dopo Save/Save As. Il file di playlist esportato è normale,
  non contiene il marcatore. Le playlist personali non vengono
  sovrascritte automaticamente. Se chiudi il tab dedicato, la
  successiva apertura Explorer ne crea uno nuovo.
- Importazione ordinaria Ctrl+O invariata (inserimento dopo la
  selezione). Il comportamento resta quello di un player a singola
  istanza.

## Verifiche e limiti

106 script statici (incluso controllo delle connessioni UI).
C++20 standalone: FixedGrid, ContinuousSong, NativeCompiler, OrderGrid
e nuova Modulation. Il test nuovo genera PWM condivise, cutoff,
eccezioni, duplicati Gate, WAIT, ripetizioni, loop e verifica CPU:
caso sintetico 3801 -> 1547 byte, 7971 scritture rappresentate da
4 sorgenti. Verifica inoltre tre ripetizioni F2 con trasposizioni
7, -5, 0 e trasposizione di step 2: 9, -3, 2, eventi a 0, 6, 12
frame, durate 6, 3, 6. Le impostazioni di velocità non spostano la
griglia. Nessun input privato incluso nello ZIP dei sorgenti.

Non è stata compilata l'applicazione JUCE/MSVC completa in questo
ambiente. Verificare su Windows: build VST3 e portable, NVDA su
Speed/Transpose F2, salvataggio/riapertura progetto, associazione SID,
selezione di più file da Explorer, append in tab già salvato e
ripristino del tab dopo riavvio. Verificare l'ascolto e, se possibile,
il PRG su un vero C64.
