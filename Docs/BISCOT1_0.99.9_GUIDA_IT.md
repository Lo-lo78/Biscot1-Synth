# Biscot1 Synth 0.99.9 — Guida all'accessibilità

**30 novembre 2026 · VST3 Windows x64**

## Tema Keyboard

Ctrl+Alt+K alterna Standard e Keyboard nella sezione corrente. Le 12 sezioni ricordano il tema individualmente, indipendentemente da preset e progetti: Global / MIDI, Operator 1–3, Filter, LFO 1–3, Arpeggiators, Ring / Sync, OSC / ENV Cross e LFO Cross / Rate. Entrando in una sezione Keyboard viene annunciato Keyboard; per Standard non si aggiunge nulla. Il cambio tema conserva il parametro selezionato.

In Keyboard, Grid e Value utilizzano la stessa mappa diretta: 1–0, QWERTYUIOP, ASDFGHJKL, ZXCVBNM (36 parametri per blocco). Freccia Su/Giù modifica il valore, Sinistra/Destra modifica lo Step, Pagina Su/Giù regola di 40 step, Home/End imposta massimo/minimo, Alt+Su/Giù cambia blocco, Backspace ripristina il parametro. Le posizioni vuote e i bordi dei blocchi sono silenziosi. Alt+Shift+Su/Giù conserva la regolazione di 10 step. Standard mantiene la griglia e la ricerca incrementale originarie; Edit resta un campo numerico nativo.

## Edit Shortcuts

Tab percorre Grid, Value, Edit, Edit Shortcuts e torna a Grid; Shift+Tab percorre al contrario. Invio o Spazio apre Edit Shortcuts, senza scorciatoia dedicata. Su/Giù seleziona e annuncia il comando; Home/End e Pagina Su/Giù navigano nell'elenco. Invio acquisisce una nuova combinazione, Canc disabilita, Alt+S cerca premendo la scorciatoia, Escape annulla l'acquisizione o chiude senza salvare. Reset selected e Reset all ripristinano i valori predefiniti; OK applica e salva, Cancel annulla. Le combinazioni in conflitto vengono rifiutate. Le indicazioni di Grid ed Edit e le istruzioni della finestra principale seguono le assegnazioni effettive; i comandi disabilitati non mostrano la scorciatoia.

Sono personalizzabili 27 assegnazioni della finestra principale, comprese Ctrl+Alt+K, Ctrl+Shift+A (automazione REAPER), Alt+L (Grid), Alt+E (Edit numerico), Alt+I (inizializzazione), Alt+Q (tracker), Alt+B e Ctrl+O (browser preset), Alt+S (salvataggio), Alt+A (About), Alt+Shift+Sinistra/Destra e Ctrl+Shift+Tab/Ctrl+Tab (sezioni), Alt+frecce/Pagina/Home/End (valore e Step), Ctrl+Home/End e Backspace. I comandi alternativi per sezioni e browser sono assegnazioni indipendenti. Tab, editazione nativa, 36 tasti diretti e frecce semplici di navigazione/regolazione restano fissi. Le scorciatoie interne a Pattern, Song e ai browser non cambiano. Le modifiche valgono per la finestra principale dei parametri.

Le preferenze sono locali, nella cartella Lo-lo78/Biscot1 Synth dei dati applicazione dell'utente (`shortcuts.xml`, `keyboard-themes.xml`).

## Feedback NVDA

Nell’elenco Edit Shortcuts, NVDA+Freccia Su legge il comando corrente e la combinazione assegnata. Tab dal campo Edit conferma un valore valido senza ripetere parametro e valore prima dell’annuncio del pulsante Edit Shortcuts. Shift+Tab e gli errori di validazione mantengono il comportamento precedente.

## Funzioni precedenti e compatibilità

Restano invariati motore audio, tracker, AHDSR Trigger, Ping Pong Pan e automazione REAPER della 0.99.7: vedi [guida 0.99.7](BISCOT1_0.99.7_GUIDA_IT.md). Nessun ID VST3 o preset viene modificato. About (Alt+A predefinito) riporta versione e data. Verificare compilazione Windows e NVDA prima di pubblicare `v0.99.9` con `Biscot1-0.99.9-Windows-x64.zip` (ed eventuale alias identico `.vst3.zip` per il sito).

### Player SID nativo sperimentale (TEST03)

Alt+P apre il player dalla finestra principale. Restano le 27 assegnazioni originali, più il ventottesimo comando personalizzabile Open SID player. Se Alt+P è già assegnato, scegliere un altro tasto in Edit Shortcuts. Open SID, selezionare Subsong, poi Play. Tab naviga trasporto, volume master e volume/mute delle tre voci. Escape chiude e ripristina il focus. Supporto iniziale per SID a chip singolo, preferibilmente PSID. Alcuni RSID richiedono ROM esterne non supportate. libsidplayfp 2.16.1 esegue il codice C64; tutto l’audio viene generato da Biscot1, senza MIDI o audio reSID. Riproduzione esclusiva rispetto a MIDI e tracker; salvataggio nel progetto non ancora disponibile.

### SID Player TEST07 (sperimentale)

Alt+P apre il player, con Grid / Value / Edit come nel sintetizzatore. F1 SID Trigger; F2/F3/F4 Operator 1/2/3 (Op1/Op2/Op3); F5 Digi; F6 filtro; F7 delay; F8 master. Ctrl+Tab / Ctrl+Shift+Tab cambiano sezione con bordi silenziosi. Frecce navigano, Alt+Su/Giù modifica il valore, Alt+Shift+Su/Giù varia di dieci step, Alt+Sinistra/Destra modifica lo step, Home/End estremi colonna e Ctrl+Home/End estremi sezione. Backspace ripristina. Invio passa a Value, Alt+E a Edit. Ctrl+Alt+A o Ctrl+Shift+A (oppure la scorciatoia Automation personalizzata) attiva/disattiva l'automazione.

Tab ciclico: Grid, Value, Edit, Open SID, Subsong (se disponibile), SID List, Song Length Mode, Play/Stop, Pause, Stop, Open Songlengths, Open Playlist, Save Playlist As, Close SID Player. Ctrl+O apre la selezione multipla dei file .sid e li aggiunge senza sostituire i precedenti. Il dialogo ricorda l'ultima cartella accettata e restituisce il focus al controllo di partenza. Ctrl+G focalizza Subsong; frecce Su/Giù scelgono il sottobrano. Nell'elenco SID List Su/Giù seleziona il file, Canc rimuove soltanto il collegamento, non il file. Spazio Play/Stop dal SID corrente, Ctrl+Spazio Pause, Alt+Spazio Stop. Escape o Close SID Player ferma la riproduzione, torna al synth e conserva la lista e il SID selezionato. Riaprire Alt+P per attivare nuovamente la modalità SID; il trigger può funzionare anche a GUI chiusa se si lascia attiva tale modalità.

I file vengono copiati in Documents/Biscot1-Synth/SIDPlayer/SID, senza sovrascrivere file differenti. Le playlist vengono salvate automaticamente in Documents/Biscot1-Synth/SIDPlayer/Playlists e possono essere salvate con nome o riaperte tramite i pulsanti dedicati. Il progetto memorizza i riferimenti relativi, sottobrano, selezione, modalità SID e i 47 parametri, non i byte del SID. I vecchi progetti con SID incorporato vengono migrati se la copia riesce. Open Songlengths conserva il database HVSC come sorgente e importa le durate dei SID della playlist, per ogni sottobrano, in Songlengths_User.tsv nella cartella SIDPlayer. Le nuove importazioni di SID consultano la sorgente automaticamente. Le durate personali non vengono sovrascritte. Song Length Mode: Database usa le durate importate, Manual usa la durata personale se presente (altrimenti quella importata), Infinite ignora le durate. In modalità Manual, Invio su SID List o Subsong apre Song length: digitare ad esempio 5.23 (5 minuti e 23 secondi) oppure 5:23; Invio salva, Escape annulla e restituisce il focus. La durata appare dopo il titolo del SID e il numero del sottobrano. Le frazioni di secondo importate sono conservate. Il rilevamento dinamico dei loop non è ancora implementato. Il fingerprint MD5 del file intero determina la durata del sottobrano in millisecondi, indipendentemente dal nome. Alla fine del brano in riproduzione in tempo reale si passa al successivo della lista; l'ultimo si ferma. Se la durata non è disponibile, il SID continua fino a Stop. Un file equivale a una voce di playlist con il suo sottobrano scelto, non a tutti i sottobrani consecutivi. Il caricamento del successivo usa il thread messaggi, quindi può esserci una breve pausa; nell'export offline si ferma al termine del SID corrente.

F5 Digi Volume ora raggiunge 10000% (default 100%), con Mute, Solo, Pan e 8580 Digi Boost; il limite DSP interno è stato ampliato solo per il digi. Valori estremi possono superare 0 dBFS; abbassare il master. La nuova scala può alterare vecchie automazioni normalizzate del Digi Volume. Il filtro, le forme d'onda, il delay e il gain degli operatori non sono cambiati. La sintesi resta Biscot1. SID Trigger Off/On/Off avvia e ferma il SID alla risoluzione dei blocchi audio, con la modalità SID attiva.

