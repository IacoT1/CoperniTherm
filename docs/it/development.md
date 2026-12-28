# Sviluppo e test

[← CoperniTherm](../../README.it.md) · [English](../en/development.md) · **Italiano**

Struttura del progetto, come viene provato CoperniTherm e come contribuire.

## Struttura del progetto

```
├── smart-thermostat.yaml        progetto ESP32-S3
├── thermostat-m5.yaml           progetto M5Stack AtomS3 Lite
├── thermostat-shelly1g3.yaml    progetto Shelly 1 Gen3 (solo MQTT / Ecowitt)
├── thermostat-shelly1g4.yaml    progetto Shelly 1 Gen4 (solo MQTT / Ecowitt)
├── valves.yaml                  valvole dei termosifoni via Bluetooth, incluse dai quattro termostati (una riga)
├── opentherm-boiler-sim.yaml    simulatore di caldaia OpenTherm (banco di prova, M5Stack AtomS3 Lite)
├── secrets.yaml.example         modello di secrets.yaml (chiavi API, una per progetto)
├── components/tstat/            componente locale dei termostati (caricato da external_components)
│   ├── __init__.py              aggiunge al build il client MQTT di Espressif e le opzioni TLS
│   ├── tstat_core.h             logica di controllo (sorgenti, isteresi, PID, auto-tune, OpenTherm, LED)
│   ├── tstat_mqtt.h             bridge MQTT configurabile a runtime (esp-mqtt)
│   ├── tstat_http.h             ricevitore HTTP dei dati Ecowitt (server ESP-IDF su porta dedicata)
│   ├── tstat_broker.h           server MQTT integrato (broker MQTT 3.1 / 3.1.1 / 5 su socket lwIP)
│   ├── tstat_zones.h            controllo a zone: messaggi delle stanze, richiesta alla caldaia
│   ├── tstat_login.h            login della WebUI: password dell'installatore e dell'utente, sessioni
│   ├── tstat_webgate.h          controlla ogni richiesta della WebUI secondo il login
│   ├── tstat_net.h              termostati della rete: servizio mDNS ed elenco per Settings -> Network
│   ├── tstat_secrets.h          password: le entità le scrivono, da lì non si rileggono
│   ├── tstat_model.h            modello, lingua e versione, che la WebUI legge in un file di aggiornamento
│   ├── tstat_clock.h            orologio: SNTP con server configurabile, fuso orario, ora dal gateway Ecowitt
│   └── tstat_mqtt_ca.h          CA personalizzata per "TLS (custom CA)"
├── components/blutrv/           valvole Shelly BLU TRV: trv_core.h (abbinamento, posizioni, verifiche; senza ESPHome),
│                                blutrv.h (Bluetooth dell'ESP32, flash, pagina, MQTT)
├── components/otsim/            simulatore di caldaia: protocollo OpenTherm lato caldaia e modello termico
├── www/app.js, www/app.css      WebUI condivisa (incorporata nel firmware come /0.js e /0.css)
├── hardware/opentherm-adapter-shelly1/  scheda adattatore OpenTherm per Shelly 1 Gen3 / Gen4, v1.0 e v2.0 con Grove (KiCad, Gerber, file per JLCPCB)
├── docs/                        pagine della documentazione (en, it) e immagini
├── tests/                       simulazioni e test usati per la verifica (non servono per compilare)
├── site/                        pagina di installazione (GitHub Pages), completata da tools/install_page.py
├── tools/public_build.py        compila i file già pronti di una release, senza segreti
├── tools/make_ita.py            genera la versione italiana (testi in tools/i18n_it.py)
├── tools/set_github.py          inserisce account e nome del repository GitHub nei link
├── tools/shelly1g4-probe.yaml   firmware di prova usato per mappare i pin della Shelly 1 Gen4
├── .github/                     GitHub Actions (test, binari, pagina di installazione) e moduli per le issue
└── LICENSE                      GNU GPL v3 o successive (scheda adattatore: CERN-OHL-S v2, nella sua cartella)
```

I quattro YAML dei termostati differiscono solo per l'hardware (le Shelly in più hanno l'ingresso SW, un solo LED al posto di quello RGB, l'ENV III solo tramite l'adattatore OpenTherm v2.0, e una protezione termica sull'NTC della Gen3 o sulla temperatura del chip della Gen4): una modifica a `components/` o `www/` vale per tutti (ricompilare i firmware). La WebUI mostra solo i campi delle entità presenti sul dispositivo. La **versione italiana** si genera da questa con `python3 tools/make_ita.py` (crea `../thermostat-esphome-ita`): lo script traduce interfaccia, nomi delle entità, opzioni e testi di stato e segnala ogni testo inglese che non trova più, così le due versioni restano allineate.

## Verifica effettuata

**Sull'hardware reale** (ESPHome 2026.11 e 2026.12):
- le quattro versioni compilate, installate e in uso: ESP32-S3, M5Stack AtomS3 Lite, Shelly 1 Gen3 e Shelly 1 Gen4 (ingresso SW, tasto, relè e LED verificati, piedinatura dell'header misurata con firmware di prova); la Shelly 1 Gen4 con un gateway Ecowitt e un broker MQTT, dicembre 2026;
- il [controllo a zone](zones.md) e il login della WebUI al banco: una M5 per la caldaia, una Shelly 1 Gen3 e una Gen4 per le stanze; richieste di una e di due stanze, tempo di apertura delle valvole, una stanza senza alimentazione, server MQTT spento;
- un gateway Ecowitt come sorgente di temperatura, anche attraverso il server MQTT integrato acceso su una Shelly, a cui erano collegati il gateway, un M5 e una seconda Shelly;
- l'interfaccia e il programma settimanale mostrati a un installatore termoidraulico;
- l'uscita OpenTherm di un termostato M5 con il [simulatore di caldaia](opentherm.md#simulatore-di-caldaia-opentherm-banco-di-prova) su un secondo AtomS3 Lite, collegati GPIO–GPIO con resistenze da 1 kΩ: 1511 richieste e 1511 risposte in 12 minuti, nessun errore di ricezione; il termostato ha mostrato stato, setpoint di mandata, mandata e ritorno, modulazione e fiamma. I comandi del simulatore hanno dato sul termostato: *Boiler fault* → stato *Boiler fault*; *Hot water tap open* → *flame on · hot water*, modulazione 100 %; *No response* → *No response from the boiler*, con mandata, ritorno, modulazione, fiamma e guasto vuoti finché il simulatore non risponde di nuovo; *Optional readings missing* → ritorno e modulazione vuoti. Dopo circa 5600 richieste in 35 minuti, ancora nessun errore di ricezione;
- la valvola Shelly BLU TRV (V2, firmware 1.5.1) su una valvola R.B.M. M30 × 1,5 al banco, comandata via Bluetooth da un M5 con un firmware di prova che ha lo stesso protocollo e lo stesso modo di mandare e verificare una posizione: 195 posizioni in 32 ore (20 % ↔ 80 % ogni 10 minuti), nessuna persa e una mandata di nuovo; 3 collegamenti su circa 400 rifiutati dalla radio (stato 133) e ripresi al tentativo successivo; la stessa corsa del motore ogni volta (1276 passi per il 60 %); batteria ancora al 100 %; nuovo abbinamento dopo *Forget* con la valvola già sul termosifone; calibrazione; una posizione impostata a mano sulla valvola riletta;
- il [backup delle impostazioni](install.md#backup-delle-impostazioni): un backup di un M5 ripristinato sullo stesso M5 dopo un reset di fabbrica (password reinserite a mano) e su una Shelly 1 Gen3, dove le impostazioni che la Shelly non ha sono state ignorate.

OpenTherm, la [scheda adattatore](../../hardware/opentherm-adapter-shelly1/) (v1.0 e v2.0) e il [controllo a zone](zones.md) sono verificati al banco, con il simulatore al posto della caldaia e i termostati al posto delle stanze. Le [valvole dei termosifoni](valves.md) in CoperniTherm (più valvole, ciclo del PID, sezione *Valves*) sono verificate sul PC, con i quattro firmware compilati.

**Sul PC**, a ogni modifica (`sh tests/run_tests.sh`, `sh tests/run_ui_tests.sh`, GitHub Actions):
- la logica di controllo con una simulazione termica (isteresi, auto-tune e PID in riscaldamento e raffreddamento, fail-safe, fallback MQTT/Ecowitt → ENV III, protezione termica, colori LED e lampeggi del LED della Shelly);
- l'apertura delle valvole dei termosifoni: l'uscita del PID della propria stanza, chiuse con il termostato spento e senza temperatura, mai le richieste delle zone;
- le valvole dei termosifoni contro valvole simulate (`tests/trv_test.cpp`, circa 250.000 controlli): da una a sei valvole abbinate, la settima rifiutata, ogni combinazione di ciò che una valvola accetta e di come annuncia la modalità di abbinamento, un PIN chiesto, dato o sbagliato; posizioni con la soglia del 3 % e il ciclo del PID, chiusura e apertura totale subito, l'ultimo valore invece di una coda; una valvola spostata a mano, o con il suo termostato riacceso da un'app, rimessa a posto entro 30 minuti; ritorno al suo termostato; *Forget*, anche fuori portata; calibrazione mentre la valvola rifiuta o fa cadere il collegamento; una valvola fuori portata che non blocca le altre; riavvio con le valvole conosciute; radio spenta. Poi 150 prove di tre valvole con guasti casuali (collegamenti persi, stato 133, valvole che non si muovono o non rispondono, cifratura rifiutata): ogni lavoro finisce, e la posizione nota di una valvola è sempre quella che ha;
- l'uscita OpenTherm con un modello di caldaia: dopo l'assestamento la temperatura resta a 20,00 ± 0,01 °C con la caldaia sempre accesa e la mandata che modula tra 43,8 e 44,2 °C (nessuna accensione o spegnimento in 6 ore); mandata 0 con stanza calda, guasto del sensore e modo *Cooling*, in cui il relè e MQTT seguono la richiesta di freddo; la soglia del relè (6 scatti in 3 giorni simulati, con un sensore a passi di 0,1 °C); auto-tune alla mandata massima; stati della linea OpenTherm;
- il simulatore di caldaia contro un modello di come il componente `opentherm` di ESPHome scrive e legge la linea (bit da 500 µs; ricezione campionata ogni 200 µs con le stesse regole di decisione): 3000 messaggi in ogni direzione con fasi del timer casuali, ritardi d'interrupt fino a 150 µs e jitter in trasmissione fino a 60 µs; poi la caldaia simulata attraverso il protocollo (assestamento della mandata, cicli sotto la potenza minima, guasto, letture mancanti, acqua calda, ID sconosciuti, perdita del collegamento);
- tutte le lambda dei cinque YAML e gli header C++, compilati con g++ contro interfacce ESPHome/ESP-IDF ricostruite (l'ambiente in cui il codice è stato scritto non ha ESPHome);
- le password, su un ESP32-C3 emulato (QEMU) con la libreria Python di ESPHome come client: mai leggibili dall'API, ancora valide dopo l'aggiornamento dalla v1.15.0 e dopo un riavvio;
- il bridge MQTT con un client esp-mqtt simulato (sanitizer attivi), compreso il parsing del payload Ecowitt GW3000 e la cancellazione dei vecchi messaggi retained, controllata anche con Mosquitto: cancellati i 18 topic di una v1.14.0, intatti quelli di altri dispositivi;
- il ricevitore HTTP Ecowitt con un server ESP-IDF simulato (POST frammentato, payload nel percorso, richieste errate, cambio porta);
- il server MQTT integrato su socket reali con un client MQTT scritto apposta (96 controlli, anche con AddressSanitizer): client 3.1 / 3.1.1 / 5, wildcard, flag retain ignorato, last will, keepalive, QoS 1 e 2, autenticazione, limite di client, poca memoria libera, sostituzione per client ID, sessioni persistenti, pacchetti frammentati e grandi, client lenti, client che cercano di riempire la memoria, inoltro dei dati Ecowitt HTTP, cambio porta;
- lo stesso server su un ESP32-C3 emulato (QEMU, fuori dai test del repository), con termostati che pubblicano e i ritardi di una rete WiFi: 32 client occupano 32 KB di RAM, più 42 KB al massimo per un istante quando un messaggio va a tutti; con soli 55 KB liberi si ferma a 10 client, senza riavvii. Poi, con 110 KB liberi, nove modi di riempirgli la memoria per 20 s ciascuno (raffiche di messaggi, conferme mai lette, pacchetti mai completati, iscrizioni a non finire, fino a 29 client che non leggono): nessun riavvio, i due termostati sempre collegati, almeno 15 KB liberi;
- il controllo a zone con un orologio simulato: caldaia senza sensore, tempo di apertura delle valvole, passaggio da una zona all'altra, tempi minimi, zone silenziose, riavvio, guasto del proprio sensore, riscaldamento e raffreddamento, mandata OpenTherm, elenco pieno; e il login della WebUI (due password e i loro ruoli, sessioni, password errate, cambio della password dell'utente, spegnimento);
- l'elenco dei termostati della rete (`tests/net_test.cpp`): questo termostato per primo, lo stesso host che risponde due volte unito, ordine per stanza, al massimo 24 altri, testo JSON;
- il programma settimanale (lettura/scrittura dei giorni, override, cambi di fascia, pausa durante l'auto-tune, limite del setpoint massimo) e la conversione di `dateutc`;
- i profili di regolazione: valori di fabbrica, salvataggio come testo, passaggio da un profilo all'altro e ritorno, adozione delle impostazioni esistenti dopo l'aggiornamento, valori fuori scala, auto-tune interrotto al cambio di profilo;
- la WebUI in Chrome headless contro un server che imita l'API web_server v3 di ESPHome (desktop e mobile, URL per object_id e per nome, set di entità ESP32-S3/M5 e Shelly, pagina Schedule, le sezioni di Settings su computer e telefono, scheda OpenTherm, zone, valvole dei termosifoni con e senza nel firmware, backup e ripristino delle impostazioni sullo stesso termostato e su un altro, login con password dell'installatore e dell'utente, sessioni e comandi rifiutati, sezione *Network* con la ricerca avviata solo mentre è aperta).

GitHub Actions compila inoltre tutti i firmware, e il firmware di prova della Gen4, con ESPHome 2026.11.2 (ESP-IDF 5) e 2026.12.2 (ESP-IDF 6).

## Release

La pubblicazione di una release avvia due workflow: `binaries` compila i quattro firmware già pronti con `tools/public_build.py`, controlla che ogni file sia ciò che dice il suo nome e li allega alla release; poi `install page` pubblica la [pagina di installazione](https://iacot1.github.io/CoperniTherm/) con gli stessi file. Se il tag e la versione scritta negli YAML sono diversi, non viene allegato nulla.

## Come viene provato

- ogni affermazione della documentazione deve poter essere controllata: la sezione [Verifica effettuata](#verifica-effettuata) distingue ciò che è stato provato sull'hardware reale da ciò che è stato provato solo in simulazione;
- i test della cartella `tests/` sono il metodo di lavoro: simulazione termica del controllo, interfaccia web in un browser contro un server che imita ESPHome, server MQTT su socket reali, linea OpenTherm. Si rieseguono a ogni modifica con GitHub Actions, insieme alla compilazione di tutti i firmware con ESPHome;
- l'hardware reale ha trovato ciò che la simulazione non poteva trovare: la piedinatura dell'header della Shelly 1 Gen3 e della Gen4 è stata misurata con firmware di prova scritti apposta, e il filtro dell'ingresso SW è stato corretto dopo una prova sul dispositivo;
- dal confronto con un installatore termoidraulico sono nati il server MQTT integrato (molte case non hanno un broker), il relè invertito (valvole di zona normalmente aperte) e l'uscita OpenTherm.

## Contribuire

- **OpenTherm**: chi ha una caldaia OpenTherm può aprire una segnalazione con il modulo [*OpenTherm report*](https://github.com/IacoT1/CoperniTherm/issues/new/choose): marca e modello, adattatore, stato mostrato, letture disponibili, la riga *Link* di *Settings → Outputs → OpenTherm boiler* (richieste, risposte mancate, pausa più lunga), le opzioni di compatibilità che hai cambiato e qualche riga di log. È utile anche sapere che funziona con le impostazioni predefinite. Lo stesso modulo serve per le segnalazioni sulla [scheda adattatore](../../hardware/opentherm-adapter-shelly1/).
- **Problemi**: modulo *Problem report*, con scheda, versione del firmware e di ESPHome, log.
- **Modifiche al codice**: prima della pull request, `sh tests/run_tests.sh` e `sh tests/run_ui_tests.sh`; GitHub Actions li riesegue e compila tutti i firmware. I testi dell'interfaccia sono in inglese; la versione italiana si genera con `python3 tools/make_ita.py`, che segnala i testi nuovi da tradurre in `tools/i18n_it.py`.
