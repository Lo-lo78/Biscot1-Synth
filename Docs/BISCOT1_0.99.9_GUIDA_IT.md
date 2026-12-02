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
