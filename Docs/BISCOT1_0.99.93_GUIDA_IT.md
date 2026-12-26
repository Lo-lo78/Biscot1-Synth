# Biscot1 Synth e Player 0.99.93 — guida operativa

## Controlli comuni
- VST3: Alt+Q apre il Tracker, Alt+P il Player, Alt+S i SID Fragments, Alt+D Digi Tune. Portable: Alt+Shift+Q apre il Tracker.
- Alt+Shift+M apre tutti i menu. In precedenza Alt+Shift+F apriva solo File: non è più un comando fisso. Escape dal menu restituisce il focus e annuncia la posizione. Le voci dei menu mostrano gli shortcut configurati. File > Edit Shortcuts permette di modificarli e salvarli.
- Ctrl+Alt+K cambia tema Standard/Keyboard nelle griglie che lo supportano. About nel Portable contiene un campo multilinea in sola lettura; frecce, Home/End e Ctrl+Home/End permettono di consultarlo.
- Nel Portable il titolo indica la pagina e lo slot o lo step del Tracker. In VST3 l'ingresso è annunciato con “Tracker”.

## Tracker C64
Crea un progetto con Ctrl+Alt+Shift+I. Scegli Game - Raster (1x, per giochi) o Music - CIA (1x–4x, PRG musicale a schermo nero), PAL/NTSC, modello SID e BPM disponibile. Tipo e moltiplicatore sono fissi per tutta la vita del progetto. Ctrl+Alt+Shift+P modifica le proprietà consentite. Ctrl+Alt+Shift+Su/Giù cambia il BPM disponibile. Per verifiche audio usa un progetto creato con il motore attuale.

F1: SID Table, sequenza di eventi e automazioni del suono. F2: Pattern, avvia le Table indipendentemente nelle tre corsie sulla griglia musicale. Una cella vuota non arresta la Table. Un nuovo evento sostituisce il precedente indipendentemente dal release. F3: Song, ordine dei Pattern, ripetizioni, speed, intervalli, fine e mixer. Alt+P alterna Pattern/Song; F1/F2 selezionano Pattern, F3 Song. Space Play/Stop; Ctrl+Space Play/Pause. Ctrl+Alt+Sinistra/Destra scrubbing, Ctrl+Alt+Spazio rewind. Alt+Shift+M, File > Export > Export SID oppure Export PRG, esporta direttamente con il compilatore nativo verificato. File contiene, in ordine, Open SID, Load C64 project, Load Shortcuts, Open SID Fragments, Save C64 project (e Save as nel Portable), Save Shortcuts, Export ed Edit Shortcuts. Ctrl+T apre il monitor C64.

### Navigazione
- Ctrl+1: Length e impostazioni; Ctrl+2: Steps (regione principale); Ctrl+3: Repeat, Speed, Transpose delle ripetizioni in F1/F2. In F3 non c'è la terza regione.
- Ctrl+Su/Giù: Table precedente/successiva in F1, Pattern precedente/successivo in F2. La posizione del cursore rimane nelle rispettive pagine.
- Ctrl+Alt+Su/Giù: step non vuoto precedente/successivo. In F3 tutti gli step contengono i campi fissi. In F1 Ctrl+Pagina Su/Giù cerca il medesimo parametro.
- Su/Giù: step; Sinistra/Destra: parametro; Alt+Su/Giù: valore; Alt+Sinistra/Destra: incremento. Ctrl+Sinistra/Destra riordina parametri e gruppi F1/F2/F3.
- Ctrl+Invio: numero Table/Pattern o passaggio dal Pattern selezionato in F3 a F2. Ctrl+J: numero di step (anche F3). Shift+Su/Giù o Shift+Pagina Su/Giù seleziona gli step; Ctrl+C/X/V copia/taglia/incolla. Canc rimuove un gruppo opzionale F3; Ctrl+Canc azzera lo step. Una selezione di step può sempre essere azzerata con Canc.
- Invio: modifica valore; Alt+Invio: aggiunge parametro in F1/F2/F3; F3 ha un nucleo fisso e gruppi dinamici. L: Length; P: Repeat (anche R in F1/F2); in F3 solo P modifica Repeat; l'editor annuncia il nome e NVDA legge l'editazione. Escape annulla e torna alla posizione.
- Ctrl+Alt+Invio in F1: Frame Editor. Su/Giù ascolta un singolo tick (1x circa 20 ms, 2x circa 10 ms PAL); Space ascolta l'intero step. Gate Off viene applicato nel frame specificato: nei modi Gate normali agisce sul bit Gate e conserva il Release hardware; nei modi Waveform Gate disattiva la forma d'onda, lasciando il Gate hardware pre-caricato. Un nuovo trigger non aspetta la conclusione del Release. Escape ritorna alla Table.
- Portable: Project > MIDI note input. Scegli il dispositivo; le Note On entrano solo negli step F1 con focus sulla griglia. Non è un synth MIDI nel Player; non scrive F2/F3.

### Filtro SID e strumenti indipendenti (F1 / Frame Editor)
Ogni Table inizia dai propri parametri: ADSR, Hard Restart, forma d'onda e filtro non ereditano i valori della Table precedente. Gli step interni della medesima Table conservano invece lo stato. Filter Enable ha tre valori: Auto (usa il filtro quando la Table lo richiede), Off (strumento sempre dry), On (strumento filtrato). Filter Priority va da 0 a 15; 15 è la priorità più alta. Entrambi sono disponibili anche nel Frame Editor con Ctrl+Alt+Invio. Se due strumenti filtrati sono attivi, il vincitore controlla il cutoff e gli altri parametri condivisi del filtro del chip. A parità di priorità vale Filter Owner di F2; un nuovo strumento attivo può sostituire un filtro soltanto in release. L'inviluppo del filtro di ciascuno strumento continua ad avanzare indipendentemente finché suona. Il basso riprende il controllo quando il kick prioritario termina, se il basso è ancora attivo.

Filter Operators in F2 dà il permesso di usare il filtro a ciascun operatore: non forza la batteria dry nel filtro del basso. Per esempio imposta Filter Enable Off nelle Table di batteria che vuoi tenere dry, On nel basso, e consenti l'operatore in F2. Ogni SID fisico ha un solo filtro: due voci filtrate contemporaneamente condividono la risposta del filtro. Il cutoff della Table e quello dei frame accettano valori da −2047 a +2047 prima di sommare le modulazioni; il valore inviato al SID resta 0–2047. Questo permette all'inviluppo di scendere maggiormente senza alterare i registri hardware.

I vecchi progetti con dipendenze implicite fra Table possono cambiare suono: rendere esplicito il filtro e i valori dello strumento desiderati.

### Mixer della Song (F3)
Length imposta il numero di step di Song (0-based). I campi di ciascuno step sono Pattern, Pattern Start, Pattern End, Pattern Length, Repeat, Transpose Op1, Op2, Op3 e Global Transpose (semitoni da −96 a +96, risoluzione 0,01; il globale si somma ai singoli), Speed, Loop Target, Loop Count, Song End, Cutoff Offset, Master Volume e Curve 1 (Start, End, Length). In Dual SID gli offset si applicano allo stesso numero di operatore di entrambi i chip.

Cutoff Offset da −2047 a +2047 si somma al cutoff SID calcolato (compresi LFO, envelope e automazioni); 0 non modifica il Pattern. Il risultato è limitato a 0–2047. Il filtro resta condiviso sul singolo chip.
Master Volume da 0 a 15 scala il volume hardware del Pattern e preserva i bit di modalità filtro di $D418: 15 è neutro, 0 azzera. Curve da −100 a +100, 0 quadrata, interpola cutoff e master (solo i parametri collocati dopo Curve) dal valore corrente a quello del prossimo step di Song, attraverso tutte le ripetizioni del corrente. Il transpose è invece fisso per lo step. Per un fade-out imposta master 15 e Curve 100 sullo step che deve scendere, master 0 sul successivo. Per fade-in inverti 0 e 15. Il valore finale è mantenuto sullo step terminale. Nessuna interpolazione audio artificiale: il SID ha 16 valori di volume, quindi il fade rimane quantizzato.

### Arrangiamento modulare F3
Pattern Start e End sono posizioni inclusive a partire da zero nella griglia F2, comprese le ripetizioni delle corsie. End -1 (Auto) segue la fine del Pattern; Pattern Length modifica End. Ctrl+Sinistra/Destra sposta tutto il nucleo. Repeat ripete l'intervallo. Non viene creato un trigger retroattivo prima di Start. Loop Target -1 (Off) prosegue alla riga successiva; 0 e oltre indicano uno step di Song precedente o corrente. Loop Count 0 è infinito; 1 non ripete; 2–256 sono i passaggi totali. Song End On termina. Se un loop o Song End rende irraggiungibile una riga, selezionarla permette di ascoltare da quella riga in un arrangiamento temporaneo; l'export conserva i loop/fini originali. Ctrl+Alt+Spazio torna al principio.
- Alt+Invio apre la griglia ricercabile dei gruppi disponibili nella riga. Invio inserisce/seleziona; Ctrl+Shift+Invio inserisce e resta. Frecce, Pagina Su/Giù, Home/End, Ctrl+Home/End e ricerca per lettere come F1/F2. Ctrl+Sinistra/Destra sposta un nucleo intero.
- Operator 1/2/3 Start, End, Length (per SID): intervallo inclusivo nelle posizioni originali dell'operatore, ripetizioni F2 comprese. Non modifica il tempo degli altri operatori; le posizioni escluse sono silenziose. End -1 Auto, Length 0 o End -2 spegne l'operatore per la riga. Repeat F3 ripete anche gli intervalli. Canc sul gruppo lo rimuove e ripristina l'intero operatore.
- SID Table N Enable / Replace: il picker elenca soltanto gli ID realmente richiamati dal Pattern corrente, separati per SID. Enable Off elimina il trigger della Table, come una cella vuota (un evento precedente può continuare). Replace -1 Originale o numero di una Table esistente; Alt+Su/Giù scorre le Table esistenti. I richiami sono sostituiti contemporaneamente, non a cascata. Gli intervalli della Table sono conservati se parziali e adattati alla lunghezza della sostituta; il richiamo dell'intera Table usa l'intera sostituta. Se la sostituta viene eliminata, torna l'originale. F1 e F2 restano intatti. Canc sul nucleo elimina l'override.
- Curve 1 ha Shape (−100…100), Start, End, Length. La curva predefinita copre l'intero intervallo F3 comprese le ripetizioni; Start/End sono relativi all'intervallo effettivamente riprodotto e partono da 0. Per più segmenti accorcia End, poi Alt+Invio aggiungi Curve 2, 3 ecc. Ogni nuova curva inizia dopo l'End della precedente, se restano almeno due step. I segmenti attivi distribuiscono la transizione verso i valori della riga successiva in proporzione alla durata; negli spazi il livello resta fermo. Shape 0 non interpola; Length 0 interrompe la catena. Le curve si applicano a cutoff e volume soltanto se collocate prima del rispettivo parametro. Canc su Curve 2 o successiva rimuove quella curva e le successive.
- 1/2/3 seleziona l'operatore; Alt+H seleziona il SID. S solo e M mute valgono esclusivamente per l'ascolto F2/F3. R non registra più in F3. Per un'esclusione esportabile usare Length 0 dell'operatore o Enable Off della Table. I vecchi stati R vengono convertiti in intervalli di lunghezza zero. Shift+M modifica MIDI Note, Shift+S modifica Speed (rimane D).
Frame Editor: Home/End raggiungono il primo/ultimo frame; Ctrl+C/X/V copia, taglia, incolla il parametro; Ctrl+Shift+C/X/V l'intero frame. Alt+Invio apre la griglia ricercabile come in F1 (Ctrl+Home/End estremi assoluti, Home/End estremi della colonna, Pagina Su/Giù, frecce e ricerca per lettere). Ctrl+Shift+Invio inserisce e resta nella griglia.

## Player e Portable
Tab alterna elenco e griglia quando attiva. Alt+L apre la griglia. Ctrl+O apre SID (i nuovi file sono protetti), Ctrl+Alt+L cambia il lucchetto. Ctrl+Tab cicla le playlist, Ctrl+N crea una playlist, Ctrl+F4 la chiude. Ctrl+S salva la lista, Ctrl+Shift+S salva con nome, Ctrl+Alt+S salva la multiplaylist; Ctrl+Alt+Shift+S salva con nome. I SID aperti da Esplora file si accumulano nella lista dedicata. Space Play/Stop, Ctrl+Space Play/Pause. Alt+Shift+M elenca i comandi correnti, ad esempio Audio Settings, MIDI input device, Export Audio e About. Il Player non riceve note MIDI per riprodurre i SID.
Il resto delle funzioni del synth, Digi Tune, effetti e slice è descritto nella [guida storica estesa](BISCOT1_0.99.10_GUIDA_IT.md); per Tracker, menu, trasporto e playlist fa fede questa guida.

## YM3812 / FM-YAM (0.99.91)
- Apri un PSID o RSID v5 con flag FM-YAM come un normale SID. Info segnala YM3812.
- Sblocca il brano con Ctrl+Alt+L, Alt+L apre la griglia. F1: Sound Chip è il primo parametro; scegliere SID 1...N o YM3812. Alt+H fuori da F2 apre il selettore chip. In F1 trovi anche trasporto e, per SID, Digi e Filter.
- F2: un operatore SID o una voce FM; Alt+H successiva, Alt+Shift+H precedente, ciclicamente. Ogni voce FM ha due operatori, ciascuno con multiplier, total level, ADSR, waveform, KSL, KSR, sustain mode, vibrato e tremolo. Sono disponibili livello, pan, mute, solo, transpose, algoritmo, feedback e profondità FM. Original (-1) segue il valore scritto dal C64. F3 contiene gli effetti esistenti, F4 il master e il master FM. F9 confronta l'intero mix con Original (SID e FM insieme). L'export stereo include entrambi; FM esce su Main, non su nove stem separati. YM3812 Delay Send controlla il delay interno FM. Le mandate VST3 per sorgente SID non controllano la FM; gli effetti in insert elaborano il mix.
- VST3 Synth: Alt+H passa da SID 1 a SID 2 se attivo, poi YM3812. F1 YM3812 Synth = On (default Off). F2 voce 1–9, Alt+H / Alt+Shift+H per scorrere; F3 Mode e Voices per i gruppi MIDI; F4 master FM. Per tornare al SID vai in F1 e Alt+H. I canali 7–15 vengono riservati alla FM solo quando è On; 1–6 restano disponibili al SID e alle funzioni esistenti. Gruppi 9, 5+4, 3+3+3, 2+2+2+2+1, 1×9 o Custom. Custom assegna in ordine da MIDI 7, fino al budget fisico di 9 voci; i valori Voices si applicano solo a Custom. Poly: note indipendenti e patch del primo slot del gruppo; Unison: stessa nota/patch su tutte le voci; Layer: stessa nota, timbri indipendenti. Pan/transpose restano individuali; sustain e bend ±2 semitoni. Rhythm usa le ultime tre voci come percussioni accoppiate.
- Compatibilità: motore FM musicale in virgola mobile, non emulazione Yamaha ciclo per ciclo. Inviluppi, feedback e rhythm sono approssimati. Seek con checkpoint FM, eventuale prima attesa; loop FM usa il seek nativo, non la cache di trace SID. La creazione/copia di slice a registro e SID Fragments da FM-YAM sono bloccate con un messaggio esplicito, non perdono la FM in silenzio. Il tracker C64 e il suo export non sono stati modificati. Il Portable riproduce FM-YAM; la sintesi MIDI FM appartiene al VST3.

## Pubblicazione
Versione 0.99.93, tag v0.99.93 dopo compilazione e verifica Windows. VST3 e Portable condividono il sorgente.

## Transport Song indicizzato (0.99.87)

Lavorando in F3, il Tracker prepara in background i checkpoint dell'emulatore C64 e SID, con una posizione esatta per ogni riga raggiungibile della Song. Spostare il cursore a riproduzione ferma non fa più ripercorrere il brano. Spazio e i tasti di scrub usano il checkpoint più vicino; la selezione corrente ha la precedenza nella preparazione. Passare a F1 o F2 e tornare a F3 non svuota l'indice finché il progetto è invariato. Dopo cambiamenti musicali reali il nuovo indice deve essere ricostruito; la prima riproduzione lontana può attendere ancora la preparazione. Le righe oltre un End/Loop rimangono ascoltabili tramite un indice di anteprima separato. Gli stati sono soltanto nella RAM del computer, mai nel progetto, nel SID o nel PRG.

## Compilatore SID/PRG (0.99.90)

L'export nativo Fast Single SID Music CIA confronta più rappresentazioni
compatte. ID da un byte per i blocchi, contatori di ripetizione, WAIT brevi
da un byte, sottosequenze riutilizzabili con contatore e indirizzi SID
relativi per condividere dati fra operatori. Il compilatore può anche
condividere valori identici nello stesso pacchetto o codificare due valori
da 4 bit in un byte. Viene scelto soltanto un candidato più piccolo sia su
disco sia in RAM, verificato dal 6510 emulato, con scritture SID ordinate,
tick e valori identici. I cicli interni al tick possono differire.
CPU entro il budget già stabilito. Il risultato 0.99.89 resta l'alternativa
se nessun candidato è migliore. L'export può richiedere più tempo.
Game Raster, Dual SID, Compact, anteprima e transport restano invariati.

## AdLib DOS (0.99.92)
Ctrl+O apre SID e AdLib nella stessa playlist. F1 seleziona YM3812 automaticamente per un file AdLib puro; F2/F3/F4 e F9 rimangono gli stessi. Il file viene convertito in un flusso di registri `.bopl` nella libreria del Player, non in un SID C64. Il render WAV stereo usa la sintesi Biscot; il file di accompagnamento esportato è BOPL, non il modulo DOS originale. Come FM-YAM, non cattura SID Fragments. Il loop originale dei formati non viene conservato; una passata, poi fine del brano.

Decoder inclusi senza dipendenze aggiuntive: `.imf`, `.wlf`, `.adlib` (solo flussi IMF, rate fisso 560 Hz tranne WLF 700 Hz; i file IMF non indicano sempre il clock), `.dro` (DOSBox 2.0 non compresso, un OPL2), `.raw` (RdosPlay RAWADATA con un OPL2), `.vgm` e `.vgz` (VGM puro YM3812, comandi write/wait/end), `.bopl` (interno). VGM OPL3, dual OPL2 o con altri chip e comandi non gestiti vengono rifiutati. VGZ viene decompresso con JUCE, limite 32 MiB.

Decoder aggiuntivi opzionali AdPlug: `.d00`, `.rad`, `.amd`, `.hsc`, `.cmf`, `.rol`, `.a2m` e altri formati elencati in `Source/AdlibImport.h`. Richiedono AdPlug/libbinio installati e configurazione CMake `-DBISCOT_ADPLUG=ON`; non sono inclusi nella build standard né verificati in questa sessione. ROL può richiedere il banco strumenti BNK. Il motore rimane un solo YM3812, non OPL3. I sottobrani decodificati da AdPlug diventano elementi BOPL separati.

Playlist automatiche: Explorer (file esterni) e Tracker (Open SID dal Tracker) sono due liste distinte; riutilizzate, aggiunta in fondo e riproduzione del nuovo brano. Salvare con nome crea una normale copia senza il ruolo automatico; chiudere la lista automatica la elimina, alla prossima apertura verrà ricreata. Le vecchie liste manuali non vengono unite o cancellate.

## Taratura YM3812 (0.99.93)

Il livello di riferimento OPL2 è aumentato di 10,46 dB (coefficiente 0,30 invece di 0,09), condiviso da Player, FM-YAM e synth MIDI. Volume Master e singole voci restano al 100% di riferimento. Compare/Original usa la stessa taratura. I mix OPL già compensati manualmente potrebbero richiedere una riduzione del Master YM3812 al 30% del valore precedente. Non è una normalizzazione per brano: i picchi possono superare 0 dBFS nel mix interno; regolare i livelli se necessario.
