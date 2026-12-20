# Biscot1 Synth 0.99.10 — TEST32.74

Sorgente completo VST3 e portable, sulla TEST32.73 collaudata.

## Engine Speed globale

- Nuovo progetto e Project Properties (Ctrl+Alt+Shift+P): Engine Speed 1x, 2x, 3x, 4x. In F3, Ctrl+Su porta a Length; Destra seleziona Engine Speed. Invio apre il campo numerico, Alt+Su/Giù cambia il valore di 1. Ctrl+Giù torna allo step. L rimane la scorciatoia Length.
- Il valore è unico per progetto, incluso il Dual SID; vale per Table, Pattern, Song, micro anteprime, transport ed export. Viene salvato nella proprietà `c64TrackerEngineSpeed`; assente = 1x.
- Il BPM, la lunghezza musicale degli step e la mappa F2/F3 non cambiano. Un tempo PAL di 125,31 BPM ha 6 frame video per step e rispettivamente 6, 12, 18, 24 tick del motore. I moltiplicatori Speed già presenti rimangono separati: una Table a Speed 2x ha metà durata della Table a 1x, non cambia il clock del motore.
- F1 Ctrl+Alt+Invio: i Frame Editor espongono i tick effettivi. Le celle già programmate conservano l'indice, non vengono riscalate: un evento scritto nel tick 1 accade prima a 4x rispetto a 1x. Nessuna interpolazione artificiale delle celle. La capacità sparsa è estesa a 1024 tick per step per non troncare le Table lente. Il micro ascolto dura un tick; Spazio conserva l'ascolto dell'intero step. I comandi fuori dalla durata rimangono memorizzati.
- LFO/glide e release hardware conservano la scala temporale; Hard Restart mantiene la durata del lead in frame video, mentre i comandi espliciti del Frame Editor hanno risoluzione di engine tick. I nuovi trigger continuano a prevalere sulla release.
- PAL nominale circa 50,12/100,25/150,37/200,50 Hz. NTSC circa 59,83/119,65/179,48/239,30 Hz; il divisore CIA è intero, per cui a 2–4x esiste un errore minimo di arrotondamento del periodo, non un cambio intenzionale di BPM.

## Riproduzione e navigazione

- Entrando in F1 o F2 si seleziona automaticamente Pattern Mode. Entrando in F3 si seleziona Song Mode. Alt+P resta manuale; anche F3 rispetta la selezione manuale fino al cambio di ambiente. Ctrl+Invio su una riga F3 torna al Pattern indicato.
- F1/F2 conservano ciascuno step, parametro, sezione/corsia e slot corrente quando si cambia ambiente. Non sincronizzare più i cursori tramite la regione generica; si mantiene il comportamento precedente nel tracker Synth e nel vecchio modo C64 non a griglia fissa. Il salto deliberato a un altro Pattern continua a selezionarlo.
- Le modifiche a Engine Speed invalidano programma compilato e checkpoint. Non vengono memorizzate tracce audio.

## SID e PRG reali

A 1x il driver VBI e le istruzioni generate sono identici alla versione precedente. A 2–4x, il PSID dichiara CIA Timer A (speed bit 0) e il suo Init imposta il latch dopo l'inizializzazione musicale. Nel PRG, il loader usa il flag di underflow CIA1 e non un wait sul raster; il display è disattivato. La sequenza CIA è verificata dal bus indipendente, anche al re-init. Play continua a scrivere lo stesso flusso ordinato SID del resolver, senza accessi CIA durante Play e senza ZP nei profili Fast/Compact. Il vecchio kernel matematico sperimentale di TEST32.62 è limitato a 1x; i profili generali, inclusa la compressione per modulazione verificata, restano disponibili a 2–4x.

Il budget nominale è ridotto alla durata del tick. Per PAL 4x sono 4914 cicli prima del margine; il compilatore riserva il 10% + 128 cicli per overhead IRQ e tipica DMA VIC-II. Non è una garanzia per sprite o altri programmi concorrenti. Se la preview Legacy non rientra a 2–4x, prova il Fast verificato sugli stessi eventi, senza saltare tick né abbassare il clock. In assenza di una rappresentazione valida segnala errore. I limiti dei contatori/timeline restano espressi in tick: ad alta risoluzione un brano estremamente lungo può raggiungerli prima.

## Misure

- A 1x, tre progetti di regressione privati: 1877, 3057, 7027 byte Fast, identico hash dell'intero SID, numero di tick e picco di cicli rispetto alla TEST32.73.
- Misura offline Fast (byte file / picco nominale): sul progetto da 1877 byte, a 4x 1939 byte / 36,37%; sul progetto da 3057 byte, 4995 byte / 43,10%; sul progetto con modulazioni fitte da 7027 byte, 22184 byte / 36,87%. I tick supplementari possono produrre più dati di pitch/PWM/filtro, anche a BPM invariato. Sono misure di quei progetti, non una previsione universale.
- TrackerC64MultispeedTest: PAL/NTSC 1–4x, Fast/Compact, tick osservati nel player reSIDfp, stessa griglia e posizione F3, checkpoint audio esatto, boot effettivo del PRG tramite modello CIA/VIC/6510 a 2–4x, anche Legacy. Verifica delle celle sparse, del limite delle Table lente, della durata di una micro anteprima e Dual SID a 4x. Registri ordinati e budget verificati; i dati nuovi non richiedono cambiamenti al formato BTP2.
- I tre progetti privati sono esclusi dallo ZIP. Test locali sulla parte C++ nativa; non compilazione GUI Windows/MSVC, non prova fisica su Commodore 64, non prova NVDA. La CI Windows include il nuovo test.
- Regressioni eseguite localmente: TrackerC64FrameEditorTest, TrackerC64FixedGridTest, TrackerC64OrderGridTest, TrackerC64TempoTest, TrackerC64NativeVerifyTest, TrackerC64TransportTest; 107 controlli statici.
- Osservazione separata: il vecchio stub PRG raster a 1x, in una prova diagnostica con reset hook e inizializzazione simulata BASIC, ha prodotto a NTSC circa 72 chiamate/s anziché 60. Il comportamento è identico nella TEST32.73; non si manifesta nei nuovi PRG CIA 2–4x. La causa non è ancora stabilita su hardware reale. Non è stato alterato il codice 1x in questa versione per preservare la regressione byte-per-byte.
