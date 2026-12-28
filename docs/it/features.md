# Funzioni

[← CoperniTherm](../../README.it.md) · [English](../en/features.md) · **Italiano**

Tutte le funzioni nel dettaglio.

- **WebUI moderna** integrata nel firmware (nessuna risorsa da internet): pagina *Home* con il nome della stanza, temperatura, umidità, pressione atmosferica, quadrante e setpoint a passi di 0,1 °C; pagina *Schedule* con il programma settimanale; pagina *Settings* divisa in sezioni (termostato, uscite, valvole, sensore, orologio, MQTT, zone, rete, sistema), ognuna con il suo stato nel menu, spiegazioni a richiesta e valori usati di rado chiusi; log in tempo reale, reset di fabbrica e **aggiornamento del firmware**, che controlla che il file sia per questa scheda.
- **Login della WebUI** (facoltativo): una password dell'installatore per tutta la WebUI, i suoi comandi e il caricamento del firmware, e una password dell'utente solo per *Home* e *Schedule*, impostate dalla WebUI; vedi [Login della WebUI](install.md#login-della-webui).
- **Hotspot aperto + captive portal** per la configurazione WiFi; l'hotspot si spegne da solo appena la connessione riesce.
- **Termostati della rete**: *Settings → Network* elenca ogni CoperniTherm della rete con il nome della sua stanza e il suo indirizzo (mDNS), senza cercarli nel router.
- **Reset di fabbrica** da WebUI (con conferma) o tenendo premuto il **pulsante fisico** per 5 s: cancella tutto (WiFi incluso) e riavvia in modalità hotspot.
- **Sorgente** (*Temperature source*), tre scelte:
  - **ENV III (SHT30 + QMP6988)** su I²C (sulla Shelly solo tramite l'[adattatore OpenTherm v2.0](hardware.md#env-iii-sulla-shelly-adattatore-v20));
  - **MQTT (JSON)**: topic con `{"temperature": .., "humidity": .., "pressure": ..}` (umidità e pressione facoltative);
  - **Ecowitt**: i dati di un gateway Ecowitt, inviati **direttamente al termostato via HTTP** (nessun broker necessario) oppure tramite MQTT, con scelta del sensore di temperatura (gateway, esterni CH1…CH8, stazione esterna, sonde di temperatura WN34 CH1…CH8) e della pressione (relativa o assoluta), vedi [Ecowitt](sensors.md#ecowitt).

  Con una sorgente remota, se non arrivano dati entro il timeout (default 120 s) si passa **automaticamente** all'ENV III e si torna alla sorgente remota quando i dati riprendono; senza sensore locale (una Shelly senza ENV III) il relè va OFF. Umidità e pressione seguono la sorgente attiva; se il messaggio remoto non le contiene si usano quelle dell'ENV III. Offset di calibrazione separati per sensore locale e remoto (MQTT ed Ecowitt usano gli stessi).
- **Pressione al livello del mare** (opzionale): con l'*Altitude* impostata, la pressione assoluta del QMP6988 e/o quella ricevuta via MQTT può essere ridotta al livello del mare, con due interruttori separati (*Settings → Sensor → Atmospheric pressure*).
- **Programma settimanale (crono)**: un setpoint per ogni ora dei 7 giorni, con modo *Manual* / *Schedule*; ora da NTP (server scelto nella WebUI) o, in mancanza, dal gateway Ecowitt; vedi [Programma settimanale](control.md#programma-settimanale).
- **Controllo**: isteresi (passo 0,1 °C) oppure **PID** con relè a modulazione temporale e **auto-tune** (metodo a relè, regole Ziegler-Nichols / Tyreus-Luyben / No overshoot).
- **OpenTherm** per le caldaie modulanti: con un adattatore OpenTherm il PID calcola la **temperatura di mandata** e la invia alla caldaia, invece di accenderla e spegnerla; la WebUI mostra mandata, ritorno, modulazione, fiamma e guasti letti dalla caldaia. Le opzioni di compatibilità hanno i nomi e i significati del progetto OTGateway, così le impostazioni trovate dai suoi utenti per molte caldaie si possono copiare ([Compatibilità delle caldaie](boilers.md#compatibilità-delle-caldaie)). Per il funzionamento ON/OFF resta il relè. Vedi [OpenTherm](opentherm.md#opentherm-caldaie-modulanti).
- **Profili di regolazione** *Heat pump*, *Boiler* e *Custom*: ognuno ha i suoi parametri di regolazione e le sue **uscite**: relè, OpenTherm e valvole dei termosifoni, da sole o insieme, con la richiesta sempre su MQTT; vedi [Uscite](control.md#uscite).
- **Riscaldamento o raffreddamento** selezionabile.
- **Fail-safe**: con qualsiasi guasto dei sensori di temperatura il relè viene forzato OFF (la pressione è solo informativa). Sulla Shelly anche in caso di surriscaldamento interno (NTC sulla Gen3, temperatura del chip sulla Gen4).
- **MQTT su topic custom** con broker, porta, credenziali, TLS e prefisso configurabili **a runtime** dalla WebUI.
- **Valvole dei termosifoni**: fino a 6 Shelly BLU TRV per termostato via Bluetooth, senza gateway, si aprono quanto chiede il PID; la pagina mostra posizione, batteria e la temperatura vicino al termosifone confrontata con la stanza; vedi [Valvole dei termosifoni](valves.md).
- **Controllo a zone**: un termostato per stanza, ognuno con la sua valvola e il suo programma; il termostato collegato alla caldaia la accende solo mentre almeno una stanza chiede calore, dopo che la sua valvola si è aperta, e con OpenTherm regola la mandata sulla stanza che ne ha più bisogno; vedi [Controllo a zone](zones.md).
- **Server MQTT integrato** per le case senza broker: acceso su **un** termostato, accetta il gateway Ecowitt e gli altri termostati (fino a 32 client), così un impianto multizona funziona senza Raspberry; vedi [Server MQTT integrato](mqtt.md#server-mqtt-integrato-multizona).
- **Relè invertito** (*Relay inverted*): il contatto si apre invece di chiudersi sulla richiesta, per le valvole di zona normalmente aperte; vedi [Relè invertito](control.md#relè-invertito).
- **Backup delle impostazioni** in un file JSON e ripristino dalla WebUI, compresi il programma settimanale e i tre profili di regolazione; serve anche a copiare la configurazione su un termostato nuovo. Vedi [Backup delle impostazioni](install.md#backup-delle-impostazioni).
- **Home Assistant** tramite API nativa ESPHome, indipendente dai topic MQTT custom.
- **Simulatore di caldaia OpenTherm** per il banco di prova: un secondo ESP32 risponde al termostato come una caldaia modulante, con guasti e letture mancanti a comando; vedi [Simulatore di caldaia OpenTherm](opentherm.md#simulatore-di-caldaia-opentherm-banco-di-prova).
