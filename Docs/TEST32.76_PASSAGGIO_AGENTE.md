# Passaggio agente — Biscot1 TEST32.76

Base effettiva: Biscot1_Synth_0.99.10_TEST32.75_Source.zip. Versione 0.99.10, build TEST32.76. VST3 e portable condividono il codice; non includere il brano privato dell'utente negli ZIP pubblici. Lo-lo è nonvedente, usa NVDA/REAPER e verifica i binari Windows. Rispondere in italiano. Preservare tutti i comandi e il focus; non sacrificare correttezza musicale per ridurre RAM.

## Decisioni
- F1 SID Table, F2 Pattern a griglia temporale deterministica, F3 Song/orderlist. Trigger di un nuovo evento ha priorità su release/ADSR. Celle vuote non sono Stop. F1/F2 conservano cursore; F3 seleziona Song Mode. Alt+P resta manuale.
- Ctrl+Alt+Invio F1 apre i frame; frame/pitch/onda/PWM/curva rimangono esatti. Engine Speed aumenta i tick, non il BPM. Da 76 si sceglie all'inizio: Game Raster 1x, Music CIA 1/2/3/4x. F3 Engine Speed e Project Properties non lo possono più modificare. PRG musicale schermo nero; PSID init non modifica VIC-II. Vecchi progetti 1x -> Game, multispeed -> Music.
- Algoritmo Fast: il candidato TEST32.75 rimane disponibile; TEST32.76 aggiunge lane per OP, filtro e coda per ordine non canonico. Elementi immutabili esatti condivisi, non gli stati. Compilatore sceglie solo alternative verificate e più piccole. Non usare equality approssimata né spostare Gate/TEST. Il budget CPU si misura per tick a 1x/2x/3x/4x; non confondere con CPU host. Game obiettivo 10% picco/5% media, Music 40%/25% per le nuove alternative; nessuna garanzia assoluta sul profilo Compact.
- Player: Ctrl+Tab ciclico, parla numero/nome. Ctrl+Alt+L lock; Ctrl+Alt+S salva Multi Playlist; Shift aggiunto = Save As. Explorer SID è una sola tab cumulativa, salva una copia quando richiesto e memorizza la sessione finché non viene chiusa.
- Menu accessibili su Player, F1 e F2/F3; Alt+Shift+F File; Alt+Shift+M tutte le intestazioni, rispettando le assegnazioni personalizzate. Il Player conserva lista/griglia; Tracker conserva la tavola di lavoro. MIDI input minimale solo portable, F1, Note On; nessun trigger Pattern F2 del portable. VST3 non cambia questo flusso.

## File chiave
- Source/TrackerC64Program.h: Config, modalità, stub e header.
- Source/TrackerC64NativeCompiler.h: selezione candidati e CPU.
- Source/TrackerC64LaneCompiler.h: make, emit, emitOperatorStreams, emitOperatorPhases.
- Source/TrackerC64NativeVerify.h: verifier e misurazione. Source/TrackerC64Session.h: playback.
- Source/TrackerC64TempoDialog.h, PluginProcessor.cpp, PluginEditor.cpp, PortablePlayerMain.cpp: proprietà e persistenza.
- Source/CommandMenus.h, ShortcutPreferences.h, SidPlayerPanel.h, TrackerPatternPanel.cpp, TrackerSongPanel.cpp: UI.
- Tests/TrackerC64ProjectModeTest.cpp: test aggiunto a CMake/CI Windows. Prende facoltativamente un progetto privato per benchmark. Docs/TEST32.76_NATIVE_VERIFICATION.txt: risultati reali. 107 guardie statiche passate. Manca compilazione completa JUCE Windows e prova NVDA/MIDI.
- Storico dettagliato nelle release notes TEST32.67–75 e nel precedente zippone TEST32.73. Ricordare che ogni progetto può comprimersi diversamente: prima di selezionare un backend verificare tick per tick, picco e media.

## TEST32.76.1
Fix della compilazione VST3: i tre callback condivisi onShortcutEdit, onMenuAbout
e onShortcutFile erano erroneamente dentro #if BISCOT_PORTABLE_PLAYER.
Ora comuni; Audio Settings e History rimangono esclusivi del portable.
Motore 6510 e DSP intatti. Test delle dichiarazioni in entrambe le configurazioni
passato; build Windows completa ancora da eseguire.

## TEST32.76.2
Il log Windows 137010773735 ha confermato il link del VST3. Falliva dopo la
compilazione, al controllo numero righe di ShortcutSettingsTests.cpp:225.
Corrette le attese VST3 163 e Portable 164, un comando nuovo in entrambe.
Aggiunta guardia statica e anticipati i due test JUCE prima del build completo.
Il Portable non era ancora stato compilato dal workflow. Nessuna modifica
funzionale al sorgente: solo etichette del build e test/CI.
