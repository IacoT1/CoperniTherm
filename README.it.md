# CoperniTherm – termostato smart per ESPHome

Firmware ESPHome per un termostato smart, in quattro versioni che condividono WebUI e logica:

| Progetto | File | Scheda |
|---|---|---|
| **Smart Thermostat** | `smart-thermostat.yaml` | ESP32-S3FH4R2 (es. Waveshare ESP32-S3-Zero), 4 MB flash / 2 MB PSRAM, LED WS2812 |
| **Thermostat-M5** | `thermostat-m5.yaml` | M5Stack AtomS3 Lite C124 (ESP32-S3FN8), 8 MB flash, senza PSRAM, LED WS2812 |
| **Thermostat-Shelly1G3** | `thermostat-shelly1g3.yaml` | Shelly 1 Gen3 (ESP-Shelly-C38F = ESP32-C3, 8 MB flash), relè a contatto pulito, ingresso SW, NTC interno, LED rosso |
| **Thermostat-Shelly1G4** | `thermostat-shelly1g4.yaml` | Shelly 1 Gen4 (ESP-Shelly-C68F = ESP32-C6, 8 MB flash), relè a contatto pulito, ingresso SW, LED |

Le versioni ESP32-S3 e M5 usano come sensore locale il modulo **M5Stack ENV III (U001-C)**: SHT30 (0x44, temperatura e umidità) e QMP6988 (0x70, pressione atmosferica) su I²C. Sulle versioni Shelly l'ENV III è facoltativo: si collega al connettore Grove della [scheda adattatore OpenTherm](hardware/opentherm-adapter-shelly1/) v2.0 progettata per questo progetto, con la Shelly alimentata a 12 V DC SELV (vedi [ENV III sulla Shelly](#env-iii-sulla-shelly-adattatore-v20)). Tutte possono leggere i dati da MQTT, in JSON oppure direttamente da un gateway **Ecowitt**.

[English](README.md) · **Italiano**

![Pagina Home](docs/img/home.png)

<p><img src="docs/img/phone.png" width="250" alt="Home sul telefono"> <img src="docs/img/opentherm.png" width="420" alt="Scheda della caldaia OpenTherm"></p>

*Immagini dell'interfaccia web prese dal server di prova dei test (`tests/make_screenshots.py`), con valori simulati.*

## Come è nato questo progetto

Questo progetto è anche un esperimento: firmware, interfaccia web, test e documentazione sono stati scritti da **Claude**, un modello di intelligenza artificiale di Anthropic, nel corso di una serie di conversazioni con il proprietario del progetto. Lui ha definito i requisiti, scelto e cablato l'hardware, compilato e installato ogni versione, l'ha usata in casa e l'ha mostrata a un installatore termoidraulico, riportando ogni volta che cosa funzionava e che cosa no. L'AI ha scritto il codice e la documentazione e li ha verificati su un PC prima di ogni rilascio.

In pratica:
- ogni affermazione di questo documento deve poter essere controllata: la sezione [Verifica effettuata](#verifica-effettuata) distingue ciò che è stato provato sull'hardware reale da ciò che è stato provato solo in simulazione;
- i test della cartella `tests/` sono il metodo di lavoro: simulazione termica del controllo, interfaccia web in un browser contro un server che imita ESPHome, server MQTT su socket reali, linea OpenTherm. Si rieseguono a ogni modifica con GitHub Actions, insieme alla compilazione di tutti i firmware con ESPHome;
- l'hardware reale ha trovato ciò che la simulazione non poteva trovare: la piedinatura dell'header della Shelly 1 Gen3 e della Gen4 è stata misurata con firmware di prova scritti apposta, e il filtro dell'ingresso SW è stato corretto dopo una prova sul dispositivo;
- dal confronto con l'installatore sono nati il server MQTT integrato (molte case non hanno un broker), il relè invertito (valvole di zona normalmente aperte) e l'uscita OpenTherm.

L'uscita OpenTherm non è ancora stata provata con una caldaia reale: le segnalazioni sono benvenute, vedi [Contribuire](#contribuire).

### Il nome

Il proprietario del progetto considera l'intelligenza artificiale una *rivoluzione copernicana*, e voleva mostrare che si può usare per costruire macchine che funzionano, per scopi utili e pacifici. *CoperniTherm* unisce quest'idea al termostato. Nella storia c'è anche un fuoco: nel *De revolutionibus* Copernico cita tra i suoi predecessori Filolao, un pitagorico della Magna Grecia che quasi duemila anni prima aveva tolto la Terra dal centro del cosmo e vi aveva messo un fuoco, che chiamava il focolare. Un termostato ha cura del fuoco al centro di una casa.

## Funzioni

- **WebUI moderna** integrata nel firmware (nessuna risorsa da internet): pagina *Home* con temperatura, umidità, pressione atmosferica, quadrante e setpoint a passi di 0,1 °C; pagina *Schedule* con il programma settimanale; pagina *Settings* con tutti i parametri, log in tempo reale, reset di fabbrica e **aggiornamento del firmware**.
- **Hotspot aperto + captive portal** per la configurazione WiFi; l'hotspot si spegne da solo appena la connessione riesce.
- **Reset di fabbrica** da WebUI (con conferma) o tenendo premuto il **pulsante fisico** per 5 s: cancella tutto (WiFi incluso) e riavvia in modalità hotspot.
- **Sorgente** (*Temperature source*), tre scelte:
  - **ENV III (SHT30 + QMP6988)** su I²C (sulla Shelly solo tramite l'[adattatore OpenTherm v2.0](#env-iii-sulla-shelly-adattatore-v20));
  - **MQTT (JSON)**: topic con `{"temperature": .., "humidity": .., "pressure": ..}` (umidità e pressione facoltative);
  - **Ecowitt**: i dati di un gateway Ecowitt, inviati **direttamente al termostato via HTTP** (nessun broker necessario) oppure tramite MQTT, con scelta del sensore di temperatura (gateway, esterni CH1…CH8, stazione esterna) e della pressione (relativa o assoluta), vedi [Ecowitt](#ecowitt).

  Con una sorgente remota, se non arrivano dati entro il timeout (default 120 s) si passa **automaticamente** all'ENV III e si torna alla sorgente remota quando i dati riprendono; senza sensore locale (una Shelly senza ENV III) il relè va OFF. Umidità e pressione seguono la sorgente attiva; se il messaggio remoto non le contiene si usano quelle dell'ENV III. Offset di calibrazione separati per sensore locale e remoto (MQTT ed Ecowitt usano gli stessi).
- **Pressione al livello del mare** (opzionale): con l'*Altitude* impostata, la pressione assoluta del QMP6988 e/o quella ricevuta via MQTT può essere ridotta al livello del mare, con due interruttori separati (*Settings → Temperature source → Atmospheric pressure*).
- **Programma settimanale (crono)**: un setpoint per ogni ora dei 7 giorni, con modo *Manual* / *Schedule*; ora da NTP (server scelto nella WebUI) o, in mancanza, dal gateway Ecowitt; vedi [Programma settimanale](#programma-settimanale).
- **Controllo**: isteresi (passo 0,1 °C) oppure **PID** con relè a modulazione temporale e **auto-tune** (metodo a relè, regole Ziegler-Nichols / Tyreus-Luyben / No overshoot).
- **OpenTherm** per le caldaie modulanti: con un adattatore OpenTherm il PID calcola la **temperatura di mandata** e la invia alla caldaia, invece di accenderla e spegnerla; la WebUI mostra mandata, ritorno, modulazione, fiamma e guasti letti dalla caldaia. Le opzioni di compatibilità hanno i nomi e i significati del progetto OTGateway, così le impostazioni trovate dai suoi utenti per molte caldaie si possono copiare ([Compatibilità delle caldaie](#compatibilità-delle-caldaie)). Per il funzionamento ON/OFF resta il relè. Vedi [OpenTherm](#opentherm-caldaie-modulanti).
- **Profili di regolazione** *Heat pump*, *Boiler* e *Custom*: ognuno ha i suoi parametri di regolazione e la sua **uscita** (relè, MQTT, entrambi oppure OpenTherm), vedi [Profili di regolazione](#profili-di-regolazione).
- **Riscaldamento o raffreddamento** selezionabile.
- **Fail-safe**: con qualsiasi guasto dei sensori di temperatura il relè viene forzato OFF (la pressione è solo informativa). Sulla Shelly anche in caso di surriscaldamento interno (NTC sulla Gen3, temperatura del chip sulla Gen4).
- **MQTT su topic custom** con broker, porta, credenziali, TLS e prefisso configurabili **a runtime** dalla WebUI.
- **Server MQTT integrato** per le case senza broker: acceso su **un** termostato, accetta il gateway Ecowitt e gli altri termostati (fino a 16 client), così un impianto multizona funziona senza Raspberry; vedi [Server MQTT integrato](#server-mqtt-integrato-multizona).
- **Relè invertito** (*Relay inverted*): il contatto si apre invece di chiudersi sulla richiesta, per le valvole di zona normalmente aperte; vedi [Relè invertito](#relè-invertito).
- **Backup delle impostazioni** in un file JSON e ripristino dalla WebUI, compresi il programma settimanale e i tre profili di regolazione; serve anche a copiare la configurazione su un termostato nuovo. Vedi [Backup delle impostazioni](#backup-delle-impostazioni).
- **Home Assistant** tramite API nativa ESPHome, indipendente dai topic MQTT custom.
- **Simulatore di caldaia OpenTherm** per il banco di prova: un secondo ESP32 risponde al termostato come una caldaia modulante, con guasti e letture mancanti a comando; vedi [Simulatore di caldaia OpenTherm](#simulatore-di-caldaia-opentherm-banco-di-prova).

## Struttura del progetto

```
├── smart-thermostat.yaml        progetto ESP32-S3
├── thermostat-m5.yaml           progetto M5Stack AtomS3 Lite
├── thermostat-shelly1g3.yaml    progetto Shelly 1 Gen3 (solo MQTT / Ecowitt)
├── thermostat-shelly1g4.yaml    progetto Shelly 1 Gen4 (solo MQTT / Ecowitt)
├── opentherm-boiler-sim.yaml    simulatore di caldaia OpenTherm (banco di prova, M5Stack AtomS3 Lite)
├── secrets.yaml.example         modello di secrets.yaml (chiavi API, una per progetto)
├── components/tstat/            componente locale dei termostati (caricato da external_components)
│   ├── __init__.py              abilita nel build il client MQTT di ESP-IDF e le opzioni TLS
│   ├── tstat_core.h             logica di controllo (sorgenti, isteresi, PID, auto-tune, OpenTherm, LED)
│   ├── tstat_mqtt.h             bridge MQTT configurabile a runtime (esp-mqtt)
│   ├── tstat_http.h             ricevitore HTTP dei dati Ecowitt (server ESP-IDF su porta dedicata)
│   ├── tstat_broker.h           server MQTT integrato (broker MQTT 3.1 / 3.1.1 / 5 su socket lwIP)
│   ├── tstat_clock.h            orologio: SNTP con server configurabile, fuso orario, ora dal gateway Ecowitt
│   └── tstat_mqtt_ca.h          CA personalizzata per "TLS (custom CA)"
├── components/otsim/            simulatore di caldaia: protocollo OpenTherm lato caldaia e modello termico
├── www/app.js, www/app.css      WebUI condivisa (incorporata nel firmware come /0.js e /0.css)
├── hardware/opentherm-adapter-shelly1/  scheda adattatore OpenTherm per Shelly 1 Gen3 / Gen4, v1.0 e v2.0 con Grove (KiCad, Gerber, file per JLCPCB)
├── docs/img/                    immagini di questo documento
├── tests/                       simulazioni e test usati per la verifica (non servono per compilare)
├── tools/make_ita.py            genera la versione italiana (testi in tools/i18n_it.py)
├── tools/set_github.py          inserisce account e nome del repository GitHub nei link
├── tools/shelly1g4-probe.yaml   firmware di prova usato per mappare i pin della Shelly 1 Gen4
├── .github/                     test automatici (GitHub Actions) e moduli per le segnalazioni
└── LICENSE                      licenza MIT
```

I quattro YAML dei termostati differiscono solo per l'hardware (le Shelly in più hanno l'ingresso SW, un solo LED al posto di quello RGB, l'ENV III solo tramite l'adattatore OpenTherm v2.0, e una protezione termica sull'NTC della Gen3 o sulla temperatura del chip della Gen4): una modifica a `components/` o `www/` vale per tutti (ricompilare i firmware). La WebUI mostra solo i campi delle entità presenti sul dispositivo. La **versione italiana** si genera da questa con `python3 tools/make_ita.py` (crea `../thermostat-esphome-ita`): lo script traduce interfaccia, nomi delle entità, opzioni e testi di stato e segnala ogni testo inglese che non trova più, così le due versioni restano allineate.

## Collegamenti (modificabili in `substitutions`)

| Funzione | Smart Thermostat (ESP32-S3) | Thermostat-M5 (AtomS3 Lite) | Thermostat-Shelly1G3 | Thermostat-Shelly1G4 | Note |
|---|---|---|---|---|---|
| ENV III SDA | GPIO1 | GPIO2 (Grove) | GPIO21 (pin 2 dell'header, adattatore v2.0) | GPIO16 (pin 2 dell'header, adattatore v2.0) | SHT30 0x44, QMP6988 0x70 |
| ENV III SCL | GPIO2 | GPIO1 (Grove) | GPIO9 (pin 6 dell'header, adattatore v2.0) | GPIO9 (pin 6 dell'header, adattatore v2.0) | |
| Relè | GPIO5 | GPIO39 | GPIO5 | GPIO5 | `relay_inverted: "true"` per moduli attivi bassi |
| Pulsante reset | GPIO4 | GPIO5 | GPIO4 (tasto della Shelly) | GPIO4 (tasto della Shelly) | pulsante verso GND, pull-up interno |
| LED di stato | GPIO21 (WS2812) | GPIO35 (WS2812) | GPIO19 (rosso, acceso a livello basso) | GPIO15 (acceso a livello basso) | già presente sulla scheda |
| Ingresso SW | — | — | GPIO10 | GPIO10 | morsetto SW |
| NTC interno | — | — | GPIO3 (ADC) | — (temperatura del chip) | temperatura della scheda |
| OpenTherm, ingresso (← OUT dell'adattatore) | GPIO7 | GPIO7 (header G7) | GPIO20 (header pin 3, U0RXD) | GPIO17 (header pin 3, U0RXD) | pull-up interno |
| OpenTherm, uscita (→ IN dell'adattatore) | GPIO6 | GPIO8 (header G8) | GPIO6 (header pin 1, ESP_DBG_UART) | GPIO18 (header pin 1) | |

Cavo Grove dell'ENV III: giallo = SDA, bianco = SCL, rosso = VCC, nero = GND. Sull'AtomS3 Lite basta il connettore Grove. Sulla scheda ESP32-S3 alimentare il modulo dal pin 3V3, così sulle linee I²C non arrivano mai 5 V. Sulla Shelly si collega al connettore Grove dell'adattatore OpenTherm v2.0 (vedi [ENV III sulla Shelly](#env-iii-sulla-shelly-adattatore-v20)).

Se rosso e verde del LED risultano invertiti, cambiare `status_led_channel_colors` (default `GRB`, alternativa `RGB`).

## Compilazione e primo flash

1. Copiare l'intera cartella nella directory di configurazione di ESPHome (dashboard o CLI) e creare `secrets.yaml` copiando `secrets.yaml.example`, con una chiave nuova per ogni progetto (il comando per generarla è scritto nel file). `secrets.yaml` non va mai pubblicato: è escluso da `.gitignore`.
2. Primo flash via USB: `esphome run smart-thermostat.yaml` oppure `esphome run thermostat-m5.yaml` (per la Shelly vedi [Versione Shelly 1 Gen3](#versione-shelly-1-gen3) e [Versione Shelly 1 Gen4](#versione-shelly-1-gen4)). Sulla scheda ESP32-S3, se la porta non viene vista, tenere premuto BOOT mentre si collega il cavo; sull'AtomS3 Lite tenere premuto il tasto di reset laterale per circa 2 secondi (si accende un LED verde interno).
3. Aggiornamenti successivi: OTA dalla dashboard/CLI, cifrati con la stessa chiave dell'API del progetto (`ota: encryption:`). Senza quella chiave restano l'upload dalla WebUI (punto 4) e il flash via USB.
4. Oppure dalla WebUI: *Settings → Firmware update*. Il file si ottiene dalla dashboard ESPHome con *Install → Manual download → OTA format* (`.ota.bin`, non l'immagine *factory*); da riga di comando, `esphome upload <file>.yaml --ota-platform web_server`. Durante l'aggiornamento il relè è OFF; le impostazioni restano; a fine aggiornamento la pagina si ricarica da sola quando il dispositivo risponde di nuovo.
   La versione del firmware (ad esempio `1.13.2`) si legge in *Settings → System → Firmware*, seguita dalla versione di ESPHome usata per compilarlo, nell'entità *Firmware version* di Home Assistant e nella chiave `firmware` di `<prefix>/config`.
   **Sicurezza**: l'upload via web non è coperto dalla cifratura dell'OTA nativo, quindi chiunque sulla LAN può caricare un firmware. Se la rete non è fidata, attivare `auth:` sotto `web_server:` (utente e password per tutta la WebUI) oppure eliminare `- platform: web_server` sotto `ota:`. Per lo stesso motivo in compilazione ESPHome può mostrare un avviso informativo.

Il nome del dispositivo riceve il suffisso MAC (`smart-thermostat-a1b2c3`, `thermostat-m5-d4e5f6`), utile con più termostati. In Home Assistant ogni progetto chiede la propria chiave: `api_encryption_key` per Smart Thermostat, `api_encryption_key_m5` per Thermostat-M5, `api_encryption_key_shelly` per Thermostat-Shelly1G3 e Thermostat-Shelly1G4 (se si usa un `secrets.yaml` proprio, aggiungere questa chiave).

## Prima configurazione

1. All'accensione il LED è **rosso** (sulla Shelly lampeggia una volta al secondo): il termostato espone un hotspot aperto `smart-thermostat-xxxxxx`.
2. Collegarsi all'hotspot: si apre il captive portal (altrimenti aprire `http://192.168.4.1`). Scegliere la rete e inserire la password.
3. A connessione riuscita l'hotspot si spegne e il LED diventa **verde** (PID) o **azzurro** (isteresi). La WebUI è su `http://smart-thermostat-xxxxxx.local` o sull'IP assegnato.
4. Il termostato parte **spento** dopo un reset: accenderlo dal pulsante *Thermostat* della Home.

Se la rete salvata non è raggiungibile per 90 s, l'hotspot riappare (per poter cambiare rete) e il dispositivo continua a ritentare la connessione. Il controllo della temperatura continua a funzionare anche senza WiFi.

## Consumi e autoriscaldamento

Il firmware usa la CPU alla frequenza massima (default di ESPHome) e il WiFi sempre attivo (`power_save_mode: none`): la scheda dissipa circa 0,5 W. Per misure corrette:
- tenere l'ENV III fuori dal contenitore della scheda o comunque lontano da scheda, alimentatore e relè (la bobina del relè dissipa a sua volta);
- dopo almeno un'ora di funzionamento confrontare con un termometro di riferimento e correggere con *SHT3x temperature offset*.

Per ridurre consumi e calore si possono aggiungere `cpu_frequency: 160MHz` sotto `esp32:` e `power_save_mode: light` sotto `wifi:`.

## Pressione atmosferica

Il QMP6988 misura la pressione **assoluta**, cioè quella reale alla quota di installazione. I bollettini meteo e molte stazioni (ad esempio il valore relativo dell'Ecowitt) indicano invece la pressione **ridotta al livello del mare**, più alta di circa 1 hPa ogni 8 m di quota. Per avere valori confrontabili:

1. impostare *Altitude* con la quota dell'installazione;
2. attivare *Sea-level pressure: ENV III* per ridurre la pressione del sensore locale;
3. attivare *Sea-level pressure: MQTT JSON* solo se il sensore esterno invia la pressione assoluta, lasciandolo spento se invia già quella al livello del mare.

Con la sorgente **Ecowitt** la riduzione non serve: il gateway invia entrambi i valori e si sceglie con *Ecowitt pressure* quale usare (*Relative* = `baromrelin`, già al livello del mare secondo la calibrazione del gateway; *Absolute* = `baromabsin`).

Il valore in uso e la sua provenienza sono indicati nel riquadro *Pressure* della Home e in *Settings → Live readings → Pressure in use* (entità *Pressure source*: ad esempio `Ecowitt, relative`, `MQTT, sea level (639 m)`, `ENV III, absolute`). Con un interruttore *Sea-level* acceso ma *Altitude* = 0 m la riduzione non cambia nulla: la WebUI lo segnala e *Pressure source* riporta `altitude 0 m: not reduced`. Se la sorgente remota non invia la pressione, si usa quella dell'ENV III, con il suo interruttore *Sea-level pressure: ENV III*. Il cambio *Relative / Absolute* dell'Ecowitt ha effetto subito, senza aspettare il messaggio successivo del gateway.

La riduzione usa l'atmosfera standard internazionale: p₀ = p · (1 − 0,0065·h / 288,15)^−5,25588. Dipende solo dalla quota, non dalla temperatura misurata, che in un termostato è quella interna. I valori diretti dei sensori (*Live readings*, entità *QMP6988 pressure* e *MQTT sensor pressure*) restano sempre quelli misurati, senza correzioni.

## Ecowitt

Il gateway invia i dati con il protocollo *Ecowitt* della sezione **Customized**: **non JSON**, ma una stringa `chiave=valore&chiave=valore…` in unità imperiali, via HTTP POST oppure, sui modelli recenti, su MQTT. Esempio (GW3000):

```
stationtype=GW3000A_V1.2.5&…&tempinf=74.66&humidityin=52&baromrelin=30.059&baromabsin=27.850&…&temp1f=45.86&humidity1=69&…&model=GW3000A&interval=0
```

Configurazione nel termostato (*Settings → Temperature source*):
1. *Temperature source* = **Ecowitt**;
2. *Ecowitt temperature sensor*: **Gateway** (`tempinf`/`humidityin`, sensore interno del gateway), **External CH1…CH8** (`temp1f`…`temp8f` / `humidity1`…`humidity8`, sensori WN31/WH31), **Outdoor array** (`tempf`/`humidity`, stazione esterna);
3. *Ecowitt pressure*: **Relative** (`baromrelin`) o **Absolute** (`baromabsin`);
4. come arrivano i dati, a scelta:
   - **HTTP, senza broker** (consigliato se non si ha già MQTT): *HTTP receiver* acceso (default) e *HTTP port* (default 8080; la porta 80 è della WebUI). Nella WebUI del gateway, *Weather Services → Customized* (nell'app WS View: *DIY Upload Servers → Customized*): **Enable**, *Protocol Type Same As* **Ecowitt**, *Server IP / Hostname* = IP del termostato, *Path* qualsiasi (es. `/data/report/`), *Port* = la porta del termostato, *Upload Interval* più breve del *Remote sensor timeout* (es. 60 s con il timeout di default di 120 s). La WebUI del termostato mostra questi valori pronti da copiare e lo stato del ricevitore (entità *Ecowitt HTTP status*). Aprendo `http://<IP termostato>:8080/` dal browser si vede una piccola pagina JSON con il numero di messaggi ricevuti;
   - **MQTT**: *Ecowitt topic* = topic impostato nelle impostazioni MQTT del gateway (wildcard `+` e `#` ammesse).

   Sul GW3000 (e sugli altri modelli recenti) HTTP Ecowitt, Wunderground e MQTT sono alternative della **stessa** sezione *Customized*: il gateway usa l'una **oppure** l'altra. Lo stesso slot è usato anche dall'integrazione Ecowitt di Home Assistant. Con più termostati che devono leggere lo stesso gateway serve quindi MQTT (un solo invio, tanti lettori); con un solo termostato basta HTTP. Se in casa non c'è un broker, lo fa uno dei termostati: vedi [Server MQTT integrato](#server-mqtt-integrato-multizona), che inoltra agli altri anche i dati dei gateway che inviano solo in HTTP.

L'*Upload Interval* del gateway deve essere più breve del *Remote sensor timeout* (default 120 s), altrimenti tra un invio e l'altro i dati risultano scaduti.

Conversioni: °C = (°F − 32) · 5/9; hPa = inHg · 33,8639 (la pressione Ecowitt è in **pollici di mercurio**, non in mmHg: 30,059 inHg = 1017,9 hPa). Con il payload d'esempio: gateway 23,70 °C, CH1 7,70 °C, relativa 1017,9 hPa, assoluta 943,1 hPa (la differenza corrisponde a circa 640 m di quota). I valori ricevuti sono visibili in *Live readings* e nelle entità diagnostiche *Ecowitt temperature / humidity / pressure*. Il canale scelto deve essere presente nel messaggio: se manca (sensore non associato o batteria scarica) il dato viene considerato assente e scatta il timeout; nel log compare un avviso ogni 5 minuti.

Il formato è comune a tutti i gateway e le console: è il protocollo Ecowitt, con le stesse chiavi e le stesse unità su ogni modello. Cambiano solo i campi presenti (sensori associati, `PASSKEY` all'inizio su alcuni firmware, campi diagnostici come `heap` o `runtime`), che vengono ignorati. L'MQTT **nativo** però non c'è su tutti i modelli: è presente sui gateway recenti (GW1200, GW2000, GW3000) con firmware aggiornato. I modelli più vecchi (es. GW1000, GW1100) possono inviare solo in HTTP, che il termostato ora riceve direttamente. Il parser accetta anche topic con payload JSON sullo stesso topic del sensore MQTT, quindi le due sorgenti possono convivere.

## Programma settimanale

*Settings → Schedule and clock → Setpoint mode*:
- **Manual**: il setpoint si imposta a mano (quadrante, Home Assistant, MQTT);
- **Schedule**: il setpoint segue il programma della pagina **Schedule**. Una modifica a mano vale fino al prossimo cambio di valore del programma (la Home mostra *Override … until …*), poi riprende il programma.

![Pagina Schedule](docs/img/schedule.png)

Pagina **Schedule**: le frecce in alto scelgono il giorno (si parte da oggi); si spuntano le ore, si scrive la temperatura e si preme **OK**, che la carica su tutte le ore spuntate. *All* / *None* spuntano o tolgono tutte le ore; *Copy this day to* copia il giorno su lun–ven, sabato e domenica, tutti i giorni o un giorno singolo. La *Week overview* mostra la settimana a colori; un clic su una riga apre quel giorno. Ogni ora vale da hh:00 a hh:59; i valori sono limitati all'intervallo del setpoint (5–35 °C). Programma iniziale: 17 °C di notte, 20 °C dalle 06 (sabato e domenica dalle 07) alle 23.

L'ora serve per seguire il programma:
- **NTP server**: `pool.ntp.org` di default; meglio il router di casa se fa da server NTP (es. OPNsense);
- **Time zone**: stringa POSIX con le regole dell'ora legale; per l'Italia `CET-1CEST,M3.5.0,M10.5.0/3` (default, modificabile anche in `substitutions: default_time_zone`);
- senza NTP, l'ora arriva dal campo `dateutc` che il gateway Ecowitt invia a ogni trasmissione (HTTP o MQTT).

Finché l'ora non è nota il setpoint resta quello impostato (*Clock not synchronized*). Durante l'auto-tune PID il programma è sospeso, perché un cambio di setpoint interromperebbe la prova; alla fine riprende. Entità per Home Assistant: *Setpoint mode*, *Schedule status*, *Schedule setpoint*, *Schedule Monday … Sunday* (testo di 24 valori, ore 00…23), *Time status*, *Device time*.

## Versione Shelly 1 Gen3

**Parametri verificati**: la Shelly 1 Gen3 usa il modulo **ESP-Shelly-C38F, cioè un ESP32-C3** (core RISC-V singolo a 160 MHz, 8 MB di flash), non un ESP32-C6: il C6 è usato dalla Gen4, che ha lo stesso header ma GPIO diversi e un file proprio, vedi [Versione Shelly 1 Gen4](#versione-shelly-1-gen4). Questa configurazione vale quindi solo per la Gen3. I pin indicati sono corretti: relè GPIO5, ingresso SW GPIO10, tasto GPIO4 (attivo basso). In più c'è l'NTC interno su GPIO3 (10 kΩ, B 3350), usato per la protezione termica. Il LED rosso è sul GPIO19, acceso a livello basso: mostra lo stato con i lampeggi descritti in [LED di stato (Shelly)](#led-di-stato-shelly).

Header a 7 pin sul retro (verificato con firmware di prova, pilotando e leggendo ogni pin):

| Pin | Etichetta | GPIO |
|---|---|---|
| 1 | ESP_DBG_UART | GPIO6 |
| 2 | U0TXD | GPIO21 (SDA del Grove sull'adattatore v2.0) |
| 3 | U0RXD | GPIO20 |
| 4 | +3.3_ESP | alimentazione 3,3 V |
| 5 | RESET | EN |
| 6 | GPIO0 | GPIO9 (pin di boot del C3: a GND all'accensione = download mode; SCL del Grove sull'adattatore v2.0) |
| 7 | GND | massa |

L'header **non è isolato dalla rete**: la massa dell'elettronica è il morsetto L (⊥), che con l'alimentazione in alternata è la fase. Va usato solo con lo Shelly alimentato in continua da un alimentatore isolato (SELV) e la rete scollegata: 12 V⎓ tra +12V e L (⊥), oppure 24–48 V⎓ tra N (+) e L (⊥), come stampato sul contenitore.

L'adattatore OpenTherm usa i pin 1 (uscita, GPIO6), 3 (ingresso, GPIO20), 4 (3,3 V) e 7 (GND); vedi [OpenTherm](#opentherm-caldaie-modulanti). Il pin 3 è anche la ricezione della seriale, quindi il firmware non scrive il log sulla seriale (`logger: baud_rate: 0`): i log si leggono dalla WebUI, da Home Assistant o con `esphome logs` via rete. Il flash dall'header resta possibile con l'adattatore **scollegato**: il pin di boot (6) a GND all'accensione avvia il bootloader del C3, che usa i pin 2 e 3 indipendentemente dal firmware.

### ENV III sulla Shelly (adattatore v2.0)

La versione 2.0 dell'[adattatore OpenTherm](hardware/opentherm-adapter-shelly1/) ha un **connettore Grove** collegato ai pin 2 (SDA), 6 (SCL), 4 (3,3 V) e 7 (GND) dell'header: l'ENV III di M5Stack si innesta con il suo cavo. Entrambi i firmware Shelly lo supportano (I²C su GPIO21 e GPIO9 sulla Gen3, GPIO16 e GPIO9 sulla Gen4), senza modifiche allo YAML.

- Appena il sensore fornisce dati, tra le opzioni di *Settings → Temperature source* compare *ENV III (SHT30 + QMP6988)*, insieme ai suoi offset e all'interruttore *Sea-level pressure: ENV III*. Con MQTT o Ecowitt selezionati fa anche da sensore di riserva quando i dati remoti non arrivano più, come sulle altre versioni.
- **Solo con la Shelly alimentata a 12 V DC SELV.** Connettore Grove, cavo e sensore sono al potenziale dell'header, che con l'alimentazione di rete è in tensione: non usarli mai su una Shelly alimentata dalla rete.
- Senza sensore collegato non cambia nulla: l'opzione resta nascosta, e nel log all'avvio compare che non è stato trovato nessun dispositivo I²C e che SHT3x e QMP6988 sono segnati come guasti. È innocuo.
- GPIO9 è il pin di boot: le resistenze di pull-up dell'ENV III lo tengono alto, come serve per un avvio normale. Un modulo Grove che tenesse SCL basso all'accensione impedirebbe l'avvio della Shelly.
- Altri moduli Grove I²C a 3,3 V si possono aggiungere allo YAML, sul bus `bus_i2c`.
- L'adattatore v1.0 non ha il connettore Grove (i pin 2 e 6 non sono collegati).

**Sicurezza**: la Shelly è alimentata direttamente dalla rete e la sua elettronica (header compreso) **non è isolata dai 230 V**. Per questo l'ENV III non va mai collegato a una Shelly alimentata dalla rete: si può usare solo sul connettore Grove dell'adattatore OpenTherm v2.0, con la Shelly alimentata a 12 V DC SELV (vedi [ENV III sulla Shelly](#env-iii-sulla-shelly-adattatore-v20)). Il flash si fa **solo** dall'header seriale da 1,27 mm (3,3 V, GND, TX, RX e pin di boot da portare a GND all'accensione; piedinatura nel database dispositivi ESPHome e nella knowledge base Shelly) con l'apparecchio **scollegato dalla rete** e alimentato dall'adattatore USB-seriale a 3,3 V. Non collegare mai PC o adattatore con la rete cablata su L e N; dopo il primo flash gli aggiornamenti si fanno via OTA. Conviene fare prima un backup del firmware originale (`esptool.py --chip esp32c3 read_flash 0 0x800000 shelly1g3-backup.bin`).

**Non rovinare l'header**: dentro la Shelly l'header è una presa femmina da 1,27 mm fatta per i pin quadrati da 0,4 mm di un normale pin header da 1,27 mm. Per il flash usare un header di questo tipo (o un cavetto da 1,27 mm già pronto), **mai fili rigidi o aghi**: i conduttori da 0,5 mm del cavo di rete, spesso consigliati per questo, allargano i contatti per sempre. Dopo un pin da 0,4 mm non tiene più, e l'adattatore OpenTherm o lo Shelly Add-on non fanno contatto in modo affidabile. È successo alle due Shelly usate per sviluppare questo progetto.

Primo flash: `esphome run thermostat-shelly1g3.yaml`, scegliendo la porta seriale. L'hotspot si chiama `thermostat-shelly1g3-xxxxxx`.

Differenze rispetto alle altre versioni:
- *Temperature source*: **MQTT (JSON)** ed **Ecowitt**, più l'**ENV III** quando è collegato all'[adattatore v2.0](#env-iii-sulla-shelly-adattatore-v20). Senza dati entro il timeout il relè va OFF, a meno che l'ENV III stia fornendo dati. Con il ricevitore HTTP bastano la Shelly e il gateway Ecowitt: nessun broker né server domotico.
- **Ingresso SW** (*Switch input mode*): *Disabled*, *On/off switch* (chiuso = termostato acceso, aperto = spento) oppure *Push button (toggle)* (ogni pressione accende/spegne). L'ingresso agisce sui cambi di stato, quindi WebUI e Home Assistant possono sempre modificare lo stato fino al cambio successivo. Lo stato letto è visibile in *Settings → Input and protection → Switch input* anche con l'ingresso *Disabled*. L'interruttore va tra SW e il morsetto L (⊥), come stampato sul contenitore: in alternata è la fase, in continua la massa. Con alimentazione in alternata l'ingresso SW dà un impulso a ogni semionda: il filtro lo considera chiuso al primo impulso e aperto dopo 100 ms senza impulsi (in continua fa da antirimbalzo). Se l'ingresso risulta invertito, impostare `switch_input_inverted: "true"`.
- **Protezione termica**: entità *Device temperature* (NTC interno) e *Overheat*. Sopra 75 °C il relè viene forzato OFF (stato *Overheat protection*, banner nella WebUI, evento MQTT `{"event":"overheat","state":"ON",...}`); torna normale sotto 65 °C. Le soglie si cambiano in `overheat_trip_c` / `overheat_reset_c`. La calibrazione dell'NTC è approssimativa (valori del database ESPHome).
- **LED rosso** con lampeggi diversi per ogni stato, vedi [LED di stato (Shelly)](#led-di-stato-shelly); si può spegnere con *Status LED*.
- Il relè della Shelly 1 Gen3 è a **contatto pulito** (morsetti O e I): adatto al contatto "termostato ambiente" di caldaie e pompe di calore. Rispettare la portata indicata sull'apparecchio.

## Versione Shelly 1 Gen4

La Shelly 1 Gen4 usa il modulo **ESP-Shelly-C68F, cioè un ESP32-C6** (core RISC-V singolo a 160 MHz, 8 MB di flash) e ha un file proprio, `thermostat-shelly1g4.yaml`. Vale tutto quanto scritto in [Versione Shelly 1 Gen3](#versione-shelly-1-gen3), tranne il chip, i pin e la protezione termica. I pin sono stati misurati sul dispositivo con un firmware di prova scritto apposta (`shelly1g4-probe.yaml`, nel repository GitHub: apre un proprio hotspot e accetta nuovi firmware dalla sua pagina web, quindi i fili sull'header servono solo per il primo flash): relè GPIO5, ingresso SW GPIO10, tasto GPIO4 (attivo basso), LED GPIO15 (acceso a livello basso). GPIO4, GPIO5 e GPIO15 sono pin di strapping del C6; il progetto Shelly li usa, quindi nel file gli avvisi di ESPHome su questi pin sono disattivati.

Header a 7 pin sul retro, stessa disposizione fisica della Gen3 (verificato con il firmware di prova, leggendo ogni pin):

| Pin | Funzione | GPIO |
|---|---|---|
| 1 | uscita OpenTherm (→ IN dell'adattatore) | GPIO18 |
| 2 | U0TXD, SDA del Grove (adattatore v2.0) | GPIO16 |
| 3 | U0RXD, ingresso OpenTherm (← OUT dell'adattatore) | GPIO17 |
| 4 | alimentazione +3,3 V | — |
| 5 | RESET | EN |
| 6 | pin di boot, SCL del Grove (adattatore v2.0) | GPIO9 (a GND all'accensione = download mode) |
| 7 | GND | massa |

Differenze rispetto alla Gen3:
- **Protezione termica** sul sensore di temperatura interno dell'ESP32-C6 invece che su un NTC: entità *Device temperature*. Il chip lavora circa 20 °C sopra l'aria che lo circonda (circa 42 °C sul banco a riposo), quindi le soglie sono più alte: relè forzato OFF a 85 °C, ritorno normale sotto 75 °C (`overheat_trip_c` / `overheat_reset_c`).
- **Flash**: stesse regole e stessa sicurezza della Gen3 (header non isolato dalla rete, flash solo con la rete scollegata). Backup del firmware originale: `esptool.py --chip esp32c6 read_flash 0 0x800000 shelly1g4-backup.bin`. Primo flash: `esphome run thermostat-shelly1g4.yaml`, oppure l'immagine *Factory format* dalla dashboard di ESPHome; l'hotspot si chiama `thermostat-shelly1g4-xxxxxx`. La chiave API è `api_encryption_key_shelly`, la stessa della Gen3.
- **OpenTherm**: pin 1 (uscita, GPIO18) e 3 (ingresso, GPIO17) dell'header; come sulla Gen3 il pin 3 è anche la ricezione della seriale, quindi il log si legge via rete. La [scheda adattatore](hardware/opentherm-adapter-shelly1/) di questo progetto va bene sia per la Gen3 sia per la Gen4; sulla v2.0 l'ENV III usa i pin 2 (GPIO16) e 6 (GPIO9), vedi [ENV III sulla Shelly](#env-iii-sulla-shelly-adattatore-v20).

## Log e usura della flash

I log non vengono mai scritti nella flash: vanno solo alla porta USB, alla WebUI (*Settings → Logs*, conservati nel browser) e ai log di Home Assistant/ESPHome quando qualcuno li apre. Nella flash (partizione NVS) finiscono soltanto le impostazioni e le credenziali WiFi, e per farla durare:

- un'impostazione viene scritta solo quando il suo valore cambia, mai per una semplice ripetizione;
- le modifiche vengono raccolte e scritte al massimo una volta ogni **10 minuti** (`preferences: flash_write_interval: 10min`; il valore predefinito di ESPHome è 1 minuto): un valore cambiato più volte in quel tempo, per esempio il setpoint spostato con la ghiera, viene scritto una volta sola;
- un riavvio, un aggiornamento del firmware o il pulsante *Restart* scrivono subito le modifiche in sospeso, quindi solo un'interruzione di corrente entro 10 minuti da una modifica può farla perdere;
- il contatore dei riavvii falliti della modalità sicura (*safe mode*) sta nella memoria RTC (`safe_mode: storage: rtc`) invece di essere scritto nella flash a ogni avvio;
- la NVS distribuisce le scritture sui settori della sua partizione (wear levelling);
- letture dei sensori, stato del relè, LED, valori, contatori e avvisi OpenTherm e tutto ciò che viene pubblicato su MQTT restano in RAM.

I contatori del collegamento OpenTherm (*OpenTherm requests*, *OpenTherm missed answers*, *OpenTherm longest status gap*, *Boiler member ID*) vengono pubblicati al massimo una volta al minuto e solo quando cambiano; in Home Assistant sono **disattivati di serie**, così il suo registro non continua a scriverli sul disco (spesso una scheda SD) se non li attivi tu. La WebUI li mostra sempre.

## Logica di controllo

- **Isteresi** (banda totale H centrata sul setpoint): in riscaldamento relè ON a `setpoint − H/2`, OFF a `setpoint + H/2`; in raffreddamento il contrario.
- **PID**: uscita 0–100 % applicata come frazione del *PID cycle time* (default 10 min). Unità come il PID climate di ESPHome: Kp [1/°C], Ki [1/(°C·s)], Kd [s/°C]. Derivata sulla misura con filtro, anti-windup.
- **Auto-tune**: dalla pagina Settings → *Start auto-tune*. Il relè viene commutato attorno al setpoint corrente finché l'oscillazione è stabile, poi Kp/Ki/Kd vengono salvati e l'algoritmo passa a PID. Su un ambiente tipico richiede alcune ore; si interrompe se cambiano setpoint, modalità o profilo, se il termostato viene spento o in caso di guasto sensori.
  Opzioni (Settings → PID → *Auto-tune*, entità *Autotune …* in Home Assistant):
  - *Measured cycles* (1–5, predefinito 3): cicli di oscillazione mediati per il risultato; prima ne viene eseguito uno in più, che serve a stabilizzare e viene scartato. Più cicli danno un risultato più preciso ma una prova più lunga. Se l'oscillazione resta irregolare, il risultato viene accettato comunque dopo 2 × cicli + 4 cicli.
  - *Max rise time* / *Max fall time* (1–24 h, predefinito 4 h): attesa massima perché la temperatura salga sopra setpoint + banda (in riscaldamento: relè ON) o scenda sotto setpoint − banda (relè OFF). Se un limite viene superato la prova fallisce e il messaggio indica quale. Non c'è un limite complessivo: la durata è data dai cicli e dai tempi reali del sistema. Gli impianti molto lenti (accumulo, pannelli radianti, case ben isolate) richiedono limiti più lunghi; meglio aumentare un po' la banda piuttosto che usare 1 solo ciclo.
- **Minimum on / off time** (default 60 s): protezione dai cicli brevi (caldaie, compressori). Si applica anche al primo avvio; non trattiene il relè in caso di guasto.
- **Fail-safe**: senza temperatura valida (né dalla sorgente remota né dall'ENV III) il relè e l'uscita MQTT sono OFF, il LED è viola e l'entità *Sensor fault* è attiva. Il relè è OFF anche durante OTA, reset e, sulla Shelly, in protezione termica.

## Profili di regolazione

Lo stesso termostato può comandare sorgenti molto diverse, ad esempio una pompa di calore via MQTT e una caldaia con il relè. *Settings → Thermostat → Control profile* (entità *Control profile*, chiave MQTT `profile`) sceglie fra tre profili; ognuno conserva:

- algoritmo, isteresi, minimi ON/OFF;
- Kp, Ki, Kd e ciclo PID;
- opzioni dell'auto-tune (regola, banda, cicli, attese massime);
- **uscita** (*Output*): **Relay** (solo il contatto del relè), **MQTT** (solo il topic `<prefix>/relay`, il relè resta aperto), **Relay + MQTT** oppure **OpenTherm** (temperatura di mandata a una caldaia modulante, il relè resta aperto; vedi [OpenTherm](#opentherm-caldaie-modulanti)).

I campi della WebUI e le entità di Home Assistant mostrano sempre il profilo attivo. Scegliendo un profilo se ne caricano i valori; ogni modifica, compreso il risultato dell'auto-tune, viene salvata nel profilo attivo. Il cambio di profilo azzera il PID e interrompe un auto-tune in corso. Setpoint, programma settimanale, sorgente di temperatura e tutto il resto sono comuni ai tre profili. Per preparare un profilo senza comandare l'impianto, sceglierlo con il termostato spento.

Valori di fabbrica:

| | Heat pump | Boiler | Custom |
|---|---|---|---|
| Uscita | MQTT | Relay | Relay + MQTT |
| Algoritmo, isteresi | isteresi 0,3 °C | isteresi 0,5 °C | isteresi 0,5 °C |
| Minimi ON / OFF | 15 min / 15 min | 60 s / 60 s | 60 s / 60 s |
| Ciclo PID | 30 min | 10 min | 10 min |
| Auto-tune | 2 cicli, attese 8 h / 8 h | 3 cicli, attese 4 h / 4 h | 3 cicli, attese 4 h / 4 h |

Kp 0,5 / Ki 0,0005 / Kd 0 e regola Tyreus-Luyben con banda 0,2 °C per tutti. **Dopo l'aggiornamento da una versione precedente** il profilo attivo è *Custom*, con le impostazioni già presenti e l'uscita relè + MQTT: il termostato funziona esattamente come prima, finché non si sceglie un altro profilo.

Con l'uscita *Relay* il topic `<prefix>/relay` resta `OFF`: il campo `relay` (topic, `state` ed evento) indica sempre l'uscita MQTT, cioè il comando per Node-RED. In `<prefix>/state` ci sono anche `relay_output` (contatto del relè), `demand` (richiesta del regolatore, qualunque sia l'uscita), `profile` e `output`; `<prefix>/profile` li pubblica a ogni cambio. In Home Assistant *Relay* è il contatto, *Output active* la richiesta del regolatore.

Da Node-RED basta `{"profile":"boiler"}` su `<prefix>/set`. In un messaggio con più chiavi `profile` e `setpoint_max` vengono applicati per primi: gli altri valori dello stesso messaggio finiscono quindi nel profilo indicato, ad esempio `{"profile":"heat_pump","hysteresis":0.4}`.

## Relè invertito

*Settings → Thermostat → Inverted relay* (entità *Relay inverted*, chiave MQTT `relay_inverted`) inverte la logica del contatto:

- **spento** (default): il contatto si chiude quando c'è la richiesta di riscaldamento / raffreddamento;
- **acceso**: il contatto si apre sulla richiesta e resta chiuso senza richiesta. Serve per le valvole di zona **normalmente aperte** (si chiudono quando sono alimentate) o per un cablaggio sul contatto normalmente chiuso.

L'impostazione vale per tutti i profili e per ogni spegnimento del firmware: guasto del sensore, avvio, aggiornamento OTA e riavvio lasciano l'uscita nello stato "nessuna richiesta" (con il relè invertito, bobina alimentata). Solo la mancanza di corrente diseccita sempre il relè; sulla Shelly anche la protezione termica rilascia comunque la bobina. *Relay*, *Output active*, il topic `relay` e la WebUI indicano sempre la **richiesta**, non la posizione del contatto. La sostituzione `relay_inverted` nello YAML è un'altra cosa: serve per i moduli relè attivi bassi e si sceglie in compilazione; le due inversioni si sommano.

**Setpoint maximum** (*Settings → Thermostat*, chiave `setpoint_max`, predefinito 35 °C, fino a 90 °C) è il limite superiore del setpoint e del programma settimanale: i valori del programma più alti vengono limitati. Alzandolo, il termostato può regolare una temperatura dell'acqua, ad esempio quella di un accumulo letta da MQTT. In casa si possono usare più termostati, ognuno con la sua sorgente e il suo profilo; il modo *Cooling* accende l'uscita sopra il setpoint, utile ad esempio per un circolatore che deve partire quando l'acqua è calda.

## OpenTherm (caldaie modulanti)

**OpenTherm** è un protocollo standard, gestito dall'OpenTherm Association e **indipendente dalla marca**: termostato (master) e caldaia (slave) si scambiano un messaggio circa ogni secondo su **due fili senza polarità**, gli stessi che alimentano il lato caldaia dell'adattatore. Con il relè la caldaia può solo accendersi e spegnersi, alla temperatura di mandata impostata sulla caldaia; con OpenTherm il termostato le chiede **la temperatura di mandata** che serve in quel momento e la caldaia modula la fiamma. Il risultato: meno accensioni, acqua più fredda in mandata e, con le caldaie a condensazione, un rendimento migliore. Per un impianto ON/OFF (pompa di calore con contatto, valvole di zona, caldaie senza OpenTherm) resta il relè.

**Compatibilità**: la caldaia deve avere l'interfaccia OpenTherm (morsetti indicati come *OT* o *OpenTherm* sul manuale). Non tutte le caldaie modulanti la hanno: diverse marche usano un bus proprio, ad esempio molti modelli Ariston, Chaffoteaux ed Elco (BridgeNet / BUS), Vaillant (eBUS), Bosch, Buderus e Junkers (EMS); con queste OpenTherm non funziona, oppure serve un'interfaccia OpenTherm venduta dalla casa. I messaggi di base (temperatura di mandata, abilitazione del riscaldamento, stato, fiamma, guasto) sono obbligatori per tutte le caldaie OpenTherm; le letture facoltative (temperatura di ritorno, modulazione) su alcune caldaie mancano e i campi relativi restano vuoti.

### Adattatore e collegamenti

Serve un adattatore OpenTherm, ad esempio l'*OpenTherm Adapter* di Ihor Melnyk (due optoisolatori PC817: il lato caldaia è alimentato dalla linea OpenTherm, il lato termostato dai 3,3 V della scheda) o un modello compatibile.

Per la **Shelly 1 Gen3 e Gen4** questo progetto ha una propria scheda adattatore con lo stesso circuito (v1.0 34 × 28,5 mm, v2.0 36,5 × 32 mm): si innesta direttamente sull'header a 7 pin e ha un morsetto a vite per i due fili OpenTherm. File KiCad, Gerber e file per un ordine già montato da JLCPCB sono in [`hardware/opentherm-adapter-shelly1`](hardware/opentherm-adapter-shelly1/). La versione 1.0 funziona al banco e non è ancora stata provata con una caldaia reale; la versione 2.0 aggiunge un connettore Grove per l'ENV III e altri moduli I²C (schede in produzione, dicembre 2026).

| Adattatore | Termostato |
|---|---|
| VCC | 3,3 V |
| GND | GND |
| IN | uscita OpenTherm (`opentherm_out_pin`) |
| OUT | ingresso OpenTherm (`opentherm_in_pin`) |
| OT (2 fili) | morsetti OpenTherm della caldaia, polarità indifferente |

I collegamenti sono **incrociati**: OUT dell'adattatore all'ingresso del termostato, IN all'uscita. I pin di ogni scheda sono nella tabella dei [collegamenti](#collegamenti-modificabili-in-substitutions); sulla Shelly sono i pin 1 (uscita), 3 (ingresso), 4 (3,3 V) e 7 (GND) dell'header.

**Sicurezza**:
- i morsetti OpenTherm della caldaia sono a bassa tensione, ma su alcune caldaie (soprattutto vecchie) il morsetto del termostato ambiente è a 230 V: collegare l'adattatore **solo** ai morsetti OpenTherm indicati dal manuale;
- **Shelly**: con l'alimentazione in alternata l'header è alla tensione di rete (vedi [Versione Shelly 1 Gen3](#versione-shelly-1-gen3)). Con l'adattatore OpenTherm la Shelly va alimentata **solo in continua**, da un alimentatore isolato (SELV): 12 V⎓ tra +12V e L (⊥), oppure 24–48 V⎓ tra N (+) e L (⊥). Gli optoisolatori e il circuito stampato dell'adattatore non sono una barriera progettata per la rete, e i fili verso la caldaia non devono mai trovarsi alla tensione di fase.

### Funzionamento

1. *Settings → Thermostat → Output* = **OpenTherm** nel profilo che comanda la caldaia (ad esempio *Boiler*). L'algoritmo passa a **PID** e ci resta finché l'uscita è OpenTherm (se si sceglie *Hysteresis*, il selettore torna su PID entro un secondo).
2. *Flow temperature minimum* / *maximum* (*Settings → Thermostat*, chiavi `flow_min` / `flow_max`, default 30 / 60 °C, comuni ai tre profili): uscita PID 0 % = minimo, 100 % = massimo, a passi di 0,1 °C. Come riferimento: circa 40 °C di massimo per i pannelli radianti (comunque entro il limite del massetto), 60–70 °C per i radiatori. Vale anche il limite impostato sulla caldaia.
3. Senza richiesta di calore (uscita PID sotto lo 0,2 %; riparte sopra l'1 %) il termostato invia mandata **0** e disabilita il riscaldamento: la caldaia si ferma (altri modi di fermarla: *Circuit disabling action* in [Compatibilità delle caldaie](#compatibilità-delle-caldaie)). Lo stesso con il termostato spento, guasto del sensore, aggiornamento firmware, reset, protezione termica (Shelly) e in modo *Cooling*: OpenTherm comanda solo il **riscaldamento** (la WebUI lo segnala con un avviso).
4. I *Minimum on / off time* del profilo valgono anche qui, sull'abilitazione del riscaldamento; il *PID cycle time* non si usa.
5. **Auto-tune**: la prova a relè accende la caldaia alla mandata massima e la spegne, poi calcola Kp / Ki / Kd. I parametri dipendono dall'intervallo minimo–massimo: se lo si cambia di molto, conviene ripetere l'auto-tune.
6. **Acqua calda sanitaria**: resta gestita dalla caldaia con le sue impostazioni (il termostato la lascia sempre abilitata).
7. Il relè resta aperto e il topic `<prefix>/relay` resta `OFF`; *Output active* e `demand` indicano la richiesta di calore.

Senza adattatore, o con un'altra uscita, il componente continua a interrogare la linea senza ricevere risposta: nessun effetto sul resto del termostato, e il log del componente è limitato agli errori (`logs: opentherm: ERROR`). Una lettura che la caldaia non supporta (risposta *Unknown-DataId* o *Data-Invalid*, oppure una mandata di 0 °C) non viene pubblicata, quindi il suo campo resta vuoto invece di mostrare un valore senza senso; una lettura a cui la caldaia non risponde affatto viene esclusa dopo qualche tentativo, così non può fermare gli altri messaggi (vedi [Compatibilità delle caldaie](#compatibilità-delle-caldaie)). Se la caldaia non risponde per 30 s, mandata, ritorno, modulazione, fiamma e guasto diventano sconosciuti (vuoti nella WebUI, `unknown` in Home Assistant, `null` su MQTT) finché non risponde di nuovo, così i valori vecchi non vengono mai mostrati come attuali.

### Stato e letture

*Settings → OpenTherm boiler* (visibile con l'uscita OpenTherm) e le entità di Home Assistant:

| Entità | Contenuto |
|---|---|
| *OpenTherm status* | `Not used`, `Boiler connected, not used by the control profile`, `Waiting for the boiler` (primo minuto dopo l'avvio), `No response from the boiler` (nessuna risposta da 30 s), `Boiler fault`, `Connected, flame on` / `Connected, flame off` |
| *Flow setpoint* | mandata richiesta dal termostato (0 = riscaldamento spento) |
| *Boiler flow temperature* / *Boiler return temperature* | mandata e ritorno misurati dalla caldaia |
| *Boiler modulation* | livello di modulazione della fiamma (%) |
| *Boiler flame*, *Boiler heating*, *Boiler hot water*, *Boiler fault* | stato del bruciatore, riscaldamento e acqua calda in corso, guasto segnalato dalla caldaia |
| *Boiler maximum flow setpoint* | mandata massima impostata sulla caldaia (OpenTherm ID 57), vuota se la caldaia non la comunica |
| *OpenTherm notice* | cosa fa la caldaia di diverso da quello che le viene chiesto: un setpoint di mandata che rifiuta o cambia, un massimo sotto *Flow temperature maximum*, una lettura a cui non risponde mai (vuoto = niente da segnalare); compare anche come avviso nella Home |
| *OpenTherm requests*, *OpenTherm missed answers*, *OpenTherm longest status gap* | contatori del collegamento dall'ultimo riavvio: richieste inviate, richieste senza risposta, pausa più lunga tra due risposte di stato negli ultimi minuti (normalmente circa 1 s, vuota finché la caldaia non risponde); disattivati di serie in Home Assistant |
| *Boiler member ID* | codice MemberID comunicato dalla caldaia (OpenTherm ID 3); disattivato di serie in Home Assistant |

La Home mostra la mandata nel riquadro *Output* (`OpenTherm · flow 44.5 °C · flame on`) e un avviso se la caldaia non risponde o segnala un guasto; con un guasto della caldaia il LED della Shelly lampeggia veloce.

MQTT: in `<prefix>/state` i campi `opentherm` (`unused` / `connected_unused` / `waiting` / `no_response` / `fault` / `ok`), `flow_setpoint`, `boiler_temperature`, `boiler_return`, `boiler_modulation`, `boiler_flame`, `boiler_fault`, `boiler_max_setpoint`, `opentherm_notice`; gli stessi su `<prefix>/opentherm` a ogni variazione; `flow_setpoint` anche nell'evento `relay`. Comandi: `{"output":"opentherm"}`, `{"flow_min":30,"flow_max":55}` e le opzioni di compatibilità qui sotto (`{"ot_immergas_fix":true}`, …).

### Compatibilità delle caldaie

OpenTherm è uno standard, ma non tutte le caldaie lo leggono allo stesso modo. Il progetto **OTGateway** ([github.com/Laxilef/OTGateway](https://github.com/Laxilef/OTGateway)), un gateway OpenTherm usato da anni con molte caldaie, ha raccolto quello che hanno scoperto i suoi utenti e tiene un [elenco di caldaie](https://github.com/Laxilef/OTGateway/wiki/Boilers) con le impostazioni che ognuna ha richiesto. CoperniTherm ne ha tratto due cose: alcune misure sempre attive nel firmware, e opzioni di compatibilità con **gli stessi nomi e significati di OTGateway**, così un'impostazione segnalata lì si può copiare qui. Il codice è scritto da zero: OTGateway è distribuito con licenza GPL-3.0, CoperniTherm con licenza MIT, e nessuna riga di OTGateway è usata.

#### Misure sempre attive

| Problema | Cosa fa il firmware |
|---|---|
| Una caldaia che non risponde mai a un messaggio (invece di rispondere *Unknown-DataId*) fermerebbe tutti gli altri: il componente OpenTherm di ESPHome rimanda lo stesso messaggio finché non riceve risposta, quindi stato e setpoint di mandata non arriverebbero più alla caldaia | dopo due tentativi senza risposta il termostato invia al suo posto una richiesta di stato, così il ciclo prosegue; una lettura saltata tre volte di fila, mentre la caldaia risponde alle richieste di stato, viene esclusa per 10 minuti e il suo campo resta vuoto; stato e setpoint di mandata non vengono mai esclusi; quando non risponde niente (adattatore scollegato, caldaia spenta) non viene esclusa nessuna lettura, e quando la caldaia torna a rispondere dopo una pausa tutte le letture vengono richieste subito |
| Un setpoint di mandata che la caldaia rifiuta o cambia in un altro valore (fuori dal suo campo) | la risposta della caldaia viene controllata a ogni messaggio: *OpenTherm notice* dice che cosa accetta al suo posto |
| Una mandata massima impostata sulla caldaia (o sulla sua manopola) più bassa di *Flow temperature maximum*: la parte alta del campo del PID non serve a nulla | il massimo viene letto (ID 57) e confrontato: *OpenTherm notice* chiede di alzare il limite della caldaia o di abbassare *Flow temperature maximum* |
| Una caldaia che continua a comunicare l'ultima modulazione a fiamma spenta, o 0 °C per un sensore che non ha | modulazione 0 a fiamma spenta; una mandata di 0 °C o meno non viene mostrata |
| Problemi che si presentano solo ogni tanto | contatori del collegamento (*OpenTherm requests*, *missed answers*, *longest status gap*): utili in una segnalazione |
| Il componente OpenTherm di ESPHome può smettere per sempre di inviare richieste (si ferma il suo timer; visto con niente collegato all'ingresso OpenTherm) | se per 2 minuti non parte nessuna richiesta e la caldaia ha risposto dall'avvio, il termostato si riavvia da solo, così la caldaia torna a essere comandata; con niente collegato scrive solo un avviso nel log, per non riavviarsi in continuazione |

Su alcune caldaie **la manopola della temperatura di riscaldamento della caldaia è un limite rigido** (segnalato per la Ideal Logic Heat2): portala almeno a *Flow temperature maximum*, altrimenti la caldaia si ferma lì qualunque cosa chieda il termostato.

#### Opzioni di compatibilità

*Settings → OpenTherm boiler → Boiler compatibility (OTGateway options)*, visibili con l'uscita OpenTherm; i nomi sono quelli di OTGateway, nella versione italiana quelli della sua traduzione italiana. Sono tutte spente di serie: le richieste sono allora quelle della specifica OpenTherm.

| Opzione (come in OTGateway) | Nella versione italiana | Che cosa cambia | Chiave MQTT `set` |
|---|---|---|---|
| *Circuit disabling action* | *Azione di disattivazione dei circuiti* | che cosa riceve la caldaia quando il riscaldamento si ferma: *Disable circuit and set the target temperature to 0* (predefinito), *Set the target temperature to 0* (riscaldamento lasciato abilitato, il bruciatore si ferma sul setpoint: per le caldaie che fermano subito la pompa quando il riscaldamento viene disabilitato; se la caldaia rifiuta lo 0 il riscaldamento viene comunque disabilitato e *OpenTherm notice* lo segnala), *Disable circuit only* (resta l'ultimo setpoint di mandata) | `ot_disabling_action`: `disable_and_zero` / `zero_setpoint` / `disable` |
| *Fix for Immergas boilers* | *Fix per caldaie Immergas* | 0xCA nel byte basso della richiesta di stato | `ot_immergas_fix` |
| *Summer/winter mode* | *Modalità estate/inverno* | flag estate/inverno della richiesta di stato (bit 5) acceso | `ot_summer_winter_mode` |
| *Heating state as summer/winter mode* | *Stato di riscaldamento come modalità estate/inverno* | il flag segue il riscaldamento: acceso mentre il riscaldamento è spento (con anche *Summer/winter mode*: acceso mentre riscalda) | `ot_heating_state_as_summer_winter` |
| *DHW blocking* | *Bloccare ACS* | flag di blocco dell'acqua calda della richiesta di stato (bit 6) acceso | `ot_dhw_blocking` |
| *CH2 always enabled* | *CH2 sempre abilitato* | secondo circuito di riscaldamento sempre abilitato (bit 4) | `ot_ch2_always_enabled` |
| *Duplicate heating to CH2* | *Riproduci riscaldamento su CH2* | il secondo circuito riceve la stessa richiesta di calore e lo stesso setpoint di mandata (ID 8) | `ot_duplicate_heating_to_ch2` |
| *Sync max heating temp with target temp* | *Sincronizza la temperatura massima di riscaldamento con la temperatura target* | la mandata massima della caldaia (ID 57) viene scritta uguale al setpoint di mandata; la caldaia può conservarla nella sua memoria, quindi solo se la caldaia ne ha bisogno | `ot_sync_max_temp` |
| *Master member ID* | *Master member ID* | codice MemberID inviato alla caldaia (ID 2); 0 = non inviato | `ot_member_id` (0–255) |
| *Master flags* | *Master flags* | flag inviati con il Master member ID; 0 = quelli comunicati dalla caldaia | `ot_master_flags` (0–255) |
| *Max modulation level* | *Max livello modulazione* | potenza massima del bruciatore che la caldaia può usare, in % (ID 14); 0 = non inviato, la caldaia mantiene la propria | `ot_max_modulation` (0–100) |

#### Prima di cambiare qualcosa

Le impostazioni dell'elenco qui sotto sono state trovate da utenti di OTGateway, alcune anni fa, su caldaie con una certa scheda di controllo e un certo firmware: il produttore può averli cambiati entrambi, e lo stesso modello oggi può funzionare con le richieste standard. Quindi:

1. parti con **tutte le opzioni spente** (il valore predefinito) e controlla che la caldaia riscaldi, si fermi e moduli;
2. cambia qualcosa **solo se la caldaia mostra un problema**, e solo l'impostazione indicata per il tuo modello;
3. un'impostazione alla volta, controllando *OpenTherm status*, *OpenTherm notice* e i contatori del collegamento dopo ogni modifica;
4. se la modifica non aiuta, rimettila com'era: un'impostazione che non serve può far funzionare peggio un'altra caldaia.

| Che cosa fa la caldaia | Che cosa provare (solo se succede) |
|---|---|
| Risponde (stato *Connected*) ma non riscalda, anche se *Flow setpoint* è sopra 0 | le impostazioni del tuo modello nell'elenco; se non c'è: *Summer/winter mode*, oppure *Heating state as summer/winter mode*; poi *CH2 always enabled* o *Duplicate heating to CH2* |
| Caldaia Immergas che non risponde o ignora le richieste | *Fix for Immergas boilers* |
| Quando il riscaldamento si ferma, la pompa si ferma subito (niente post-circolazione) | *Circuit disabling action* = *Set the target temperature to 0* |
| La caldaia è nell'elenco con un member ID | *Master member ID* con quel numero |
| Problemi con l'acqua calda su una caldaia dell'elenco che cita *DHW blocking* | *DHW blocking* come indicato per il modello |
| *OpenTherm notice*: la caldaia accetta un altro setpoint di mandata | porta *Flow temperature minimum* / *maximum* dentro il campo della caldaia |
| *OpenTherm notice*: massimo della caldaia sotto *Flow temperature maximum* | alza il massimo sulla caldaia (pannello o manopola), oppure abbassa *Flow temperature maximum*; *Sync max heating temp with target temp* solo se la caldaia non si può impostare in altro modo |
| *OpenTherm notice*: nessuna risposta a un Data-ID | niente da fare: quella lettura resta vuota; una segnalazione è benvenuta |

#### Caldaie segnalate dagli utenti di OTGateway

Dall'[elenco di OTGateway](https://github.com/Laxilef/OTGateway/wiki/Boilers) (dicembre 2026), tradotto nelle impostazioni di CoperniTherm. Sono segnalazioni di utenti di OTGateway, **non prove fatte con CoperniTherm**, e le impostazioni valgono **solo se la tua caldaia mostra il problema** (vedi sopra). "Non comunicate" elenca le letture che la caldaia non forniva: i loro campi restano vuoti, niente da impostare.

| Marca | Modello | Da impostare in CoperniTherm, solo se serve | Note |
|---|---|---|---|
| Baxi | LUNA Duo-tec E 24 | *CH2 always enabled* (solo con il parametro di caldaia P67 = 02), *Heating state as summer/winter mode* | |
| Baxi | Luna Duo-Tec 1.24 | *CH2 always enabled* (con i parametri di caldaia P67 = 0 e P10 = 0) | |
| Baxi | AMPERA, AMPERA Pro | *Master member ID* = 4 | OTGateway richiede anche *Ignore diag state*: qui non serve (CoperniTherm non usa il flag diagnostico). Non comunicate: pressione, temperatura fumi e ritorno |
| Baxi | Slim 1.620 IN | Scheda Bertelli: *Heating state as summer/winter mode*. Qualsiasi scheda senza bollitore ad accumulo indiretto: *DHW blocking* (con il bollitore resta spento) | Scheda Siemens: nessuna opzione. Pressione e flusso ACS non comunicati. Problema segnalato: su alcune schede Bertelli (2023–2024) la caldaia si blocca quando parte il ciclo settimanale antilegionella |
| Baxi | LUNA-3 COMFORT | nessuna disponibile | gli utenti di OTGateway attivano *Duplicate DHW to CH2*, che riguarda la temperatura dell'acqua calda: CoperniTherm lascia l'acqua calda alla caldaia |
| Baxi | ECO Four 24 F | nessuna | modulazione solo durante l'acqua calda; pressione e flusso ACS non comunicati |
| Baxi | ECO-4s | nessuna; lascia *Max modulation level* a 0 | ID 14 non supportato; flusso ACS non comunicato |
| Beretta | MyNute X 20 R.S.I., MyNute X 30 R.S.I. | nessuna: *Summer/winter mode* deve restare spento | velocità ventilatore, flusso ACS, CO2 fumi non comunicati |
| De Dietrich | PMC-M 24/28MI PLUS | *Master member ID* = 11, *Summer/winter mode*; *CH2 always enabled* spento | pressione, flusso ACS, temperatura fumi non comunicati |
| De Dietrich | MS 24 FF | nessuna | il flag diagnostico è sempre acceso (qui nessun effetto); codice di guasto non comunicato |
| Ferroli | DOMIcompact C 24 (scheda MF08FA) | *Master member ID* = 211 | pressione non comunicata |
| Ferroli | Divatech D C24 | *Summer/winter mode* | modulazione non comunicata |
| Ideal | Logic Heat2 H18 | nessuna | il regolatore di temperatura della caldaia è un limite rigido: portalo almeno a *Flow temperature maximum* |
| Ideal | Logic C30 | nessuna; lascia *Max modulation level* a 0 | ID 14, temperatura fumi e pressione non supportati |
| Immergas | Nike Mythos 24, Victrix Zeus 25 | *Fix for Immergas boilers* | Victrix Zeus: flusso ACS non comunicato |
| Immergas | Eolo Mythos 24 4 R | *Fix for Immergas boilers*, *CH2 always enabled* | |
| Intergas | Xtreme 36 | *Master member ID* = 173 | |
| Italtherm | Time Max 30F | *Summer/winter mode* | pressione non comunicata |
| ATAG | E325EC | *Master member ID* = 48, *Summer/winter mode* | |
| Viessmann | Vitodens 100-W B1KC150 | *Summer/winter mode*, *Duplicate heating to CH2* | |
| Viessmann | Vitodens 100-W B1HC042 | nessuna disponibile | gli utenti di OTGateway attivano *Duplicate DHW to CH2* (temperatura dell'acqua calda, qui lasciata alla caldaia) |
| Warmhaus | Enerwa Plus | *Heating state as summer/winter mode* | |
| Rinnai | M060SN | nessuna | gli utenti di OTGateway spengono *Get min/max temp from boiler*: CoperniTherm non legge quei limiti |
| Termet | Gold Plus 2 | nessuna | problema segnalato: l'acqua calda non si può spegnere (CoperniTherm non la spegne mai) |

Segnalate come funzionanti **con le impostazioni predefinite di OTGateway**: Baxi ECO Nova, NUVOLA Duo-tec HT 16, LUNA-3, Duo-tec Compact 24, ECO Life 1.24 F, Eco 5 Compact; Beretta MySmart 20 R.S.I.; Ferroli Kalis 24C, Atlas D Unit 30, Bluehelix Hitech RRT 28C / 24C, Fortuna F24, Bluehelix 25K50; Ideal Vogue Max 32; Intergas Kombi Kompakt; Remeha Calenta Ace 40C, Avanta Plus 28C; Viessmann Vitodens 0-50w; AEG GBA124; Termet Ecocondens Silver 35kW, RED by Termet; Radiant R2KA; Baltur Tesis 24; Navien NCB700; Buderus Logamax U072; Bosch GAZ 6000 W; Mizudo M24TH / M15TH; Vaillant hrSOLIDE VHR NL 18-22C; Nova Florida Delfis CTFS 24; Hoval Topgas Combi; EVAN EXPERT PLUS. Diverse non comunicano alcune letture (pressione, temperatura di ritorno o dei fumi, flusso ACS): quei campi restano vuoti.

#### Differenze dalle impostazioni predefinite di OTGateway

Le impostazioni predefinite di CoperniTherm seguono la specifica OpenTherm; quelle di OTGateway, con cui sono state provate le caldaie qui sopra, sono diverse in cinque punti. Se una caldaia segnalata come funzionante "con le impostazioni predefinite" qui non funziona, imposta questi punti come OTGateway, uno alla volta:

| Impostazione | CoperniTherm | OTGateway |
|---|---|---|
| *CH2 always enabled* | spento | acceso |
| *Max modulation level* | non inviato (0) | 100 %, sempre inviato |
| *Sync max heating temp with target temp* | spento | acceso |
| *Master member ID* 0 | ID 2 non inviato | rimanda il codice della caldaia: inserisci il valore mostrato in *Boiler member ID* |
| *Get min/max temp from boiler* | non disponibile: il massimo (ID 57) viene solo letto e confrontato (*OpenTherm notice*) | i limiti della caldaia adattano il campo della temperatura di mandata |

Opzioni di OTGateway non disponibili in CoperniTherm, perché il termostato comanda solo il riscaldamento e lascia l'acqua calda alla caldaia: *Duplicate DHW to CH2*, *DHW state as DHW blocking* (nessun effetto con l'acqua calda sempre abilitata), *Ignore diag state* (il flag diagnostico non viene usato), modalità OTC nativa, data e ora sulla caldaia, sblocco dei guasti dal termostato.

## Simulatore di caldaia OpenTherm (banco di prova)

Per provare l'uscita OpenTherm senza una caldaia, `opentherm-boiler-sim.yaml` trasforma un secondo ESP32 in una **caldaia OpenTherm simulata**: risponde al termostato come una caldaia modulante e mostra ogni richiesta nella sua pagina web e nel log. È preparato per un **M5Stack AtomS3 Lite**; con un'altra scheda ESP32 basta cambiare i pin in `substitutions` e la scheda sotto `esp32:`. Non usa `secrets.yaml`: il WiFi si imposta dal suo hotspot, come per i termostati.

Collegamento diretto GPIO–GPIO, **senza adattatori** (le due schede lavorano a 3,3 V), con una resistenza da 1 kΩ in serie su ogni filo:

| Termostato | | Simulatore |
|---|---|---|
| uscita OpenTherm (`opentherm_out_pin`) | → 1 kΩ → | G7 (`in_pin`) |
| ingresso OpenTherm (`opentherm_in_pin`) | ← 1 kΩ ← | G8 (`out_pin`) |
| GND | — | GND |

Con due AtomS3 Lite: G8 del termostato su G7 del simulatore, G7 del termostato su G8 del simulatore. Le resistenze proteggono le uscite se due pin si trovassero a pilotare lo stesso filo, ad esempio durante l'avvio o con un pin configurato male. Sul termostato si sceglie l'uscita **OpenTherm** (*Settings → Thermostat → Output*); con un'altra uscita il termostato interroga comunque la caldaia, con il riscaldamento disabilitato.

**Shelly**: pin 1 (uscita) e 3 (ingresso) dell'header, GND sul pin 7. La massa della Shelly è il morsetto L e qui viene unita alla massa USB del simulatore, cioè al PC: la Shelly va alimentata **solo in continua** (12 V⎓ oppure 24–48 V⎓) da un alimentatore isolato, **mai dalla rete**.

Livelli logici: il termostato porta la sua uscita a livello basso per lo stato "attivo" della linea e la lascia alta a riposo; il suo ingresso invece legge alto = attivo, basso = riposo. È ciò che presenta l'adattatore OpenTherm, e il simulatore fa lo stesso (`inverted: true` sul suo ingresso).

Che cosa simula:
- le risposte a stato (ID 0), setpoint di mandata (1), configurazioni (2, 3), guasti (5), modulazione massima (14), modulazione (17), pressione (18), mandata (25), acqua calda (26), ritorno (28), limiti (48, 49), setpoint dell'acqua calda e massimo (56, 57) e versioni (124–127); agli altri ID risponde *Unknown-DataId*, come una caldaia vera;
- una caldaia modulante: la mandata segue il setpoint con una certa inerzia, il ritorno resta qualche grado sotto, la fiamma modula tra il 10 e il 100 %. Sotto la potenza minima (setpoint sotto circa 41 °C) il bruciatore si accende e si spegne, con una pausa di 60 s, come succede davvero. Senza messaggi per 10 s la caldaia smette di scaldare.

Comandi della pagina web del simulatore:

| Comando | Effetto |
|---|---|
| *Boiler fault* (anche il tasto frontale) | blocco: bit di guasto, bruciatore spento, codice di guasto nell'ID 5. Sul termostato: avviso *Boiler fault*; sulla Shelly il LED lampeggia 2 volte al secondo |
| *No response* | la caldaia non risponde più: il termostato ripete la stessa richiesta ogni secondo e dopo 30 s mostra *No response from the boiler* |
| *Optional readings missing* | *Unknown-DataId* per ritorno, modulazione, pressione e acqua calda: i relativi campi del termostato si svuotano |
| *Hot water tap open* | prelievo di acqua calda: la caldaia dà la priorità al sanitario e il termostato mostra *Boiler hot water* |
| *Response delay* | ritardo della risposta, 20–750 ms (default 100 ms; OpenTherm ammette fino a 800 ms) |
| *Water temperature at rest* | temperatura dell'acqua a impianto freddo |

La pagina mostra anche mandata, ritorno, modulazione, fiamma, setpoint ricevuto, le abilitazioni inviate dal termostato, l'ultima richiesta e l'ultima risposta, i contatori dei messaggi e degli errori. LED: blu lampeggiante = nessun messaggio dal termostato; rosso lampeggiante = guasto; magenta = *No response*; arancione = fiamma accesa in riscaldamento, giallo in sanitario; verde = riscaldamento richiesto con la fiamma spenta; bianco tenue = in comunicazione, nessuna richiesta.

Se il simulatore indica *Only broken frames: check wiring and polarity*, arrivano fronti ma nessun messaggio valido: controllare i fili incrociati e che il termostato usi i pin OpenTherm del suo YAML.

Il simulatore non riscalda la stanza: se la stanza è sotto il setpoint, l'uscita del PID sale al 100 % e il setpoint di mandata va al massimo (60 °C di default). Per vedere modulare il setpoint di mandata, impostare il setpoint del termostato vicino alla temperatura della stanza; sotto di essa il setpoint di mandata va a 0 e il bruciatore si spegne.

Il simulatore verifica protocollo e logica, non l'adattatore: un adattatore nuovo va comunque provato sulla linea di una caldaia vera.

## MQTT

Configurazione in *Settings → MQTT broker*: abilitazione, indirizzo (anche `host:porta` o `mqtt://host`; vuoto con il [server MQTT integrato](#server-mqtt-integrato-multizona) acceso su questo termostato = 127.0.0.1), porta, utente, password (solo scrittura), sicurezza, verifica hostname, client ID, prefisso topic, intervallo di pubblicazione, messaggi *retained* sì/no. Le modifiche vengono applicate automaticamente dopo 2 s, senza riavvio.

Sicurezza:
- **None**: TCP in chiaro (porta 1883).
- **TLS (CA bundle)**: broker con certificato di una CA pubblica (Let's Encrypt, HiveMQ Cloud, …), porta 8883.
- **TLS (custom CA)**: incollare il certificato PEM della propria CA in `components/tstat/tstat_mqtt_ca.h` e ricompilare.
- **TLS (insecure)**: cifrato ma senza verifica del server.

Prefisso di default: `thermostat/<nome-dispositivo>` (visibile nella WebUI e nell'entità *MQTT active prefix*).

**Tutti i payload pubblicati sono oggetti JSON** (in Node-RED basta un nodo *json*, oppure *Output: a parsed JSON object* nel nodo *mqtt in*). I topic a valore singolo usano la stessa chiave e lo stesso tipo del campo corrispondente in `<prefix>/state`.

| Topic | Payload (esempio) |
|---|---|
| `<prefix>/status` | `{"status":"online"}` / `{"status":"offline"}` (last will), retained se *Retained messages* è acceso |
| `<prefix>/state` | tutti i valori live: `{"temperature":21.43,"humidity":45.2,"pressure":1013.2,"setpoint":21.0,"enabled":true,"mode":"heat","algorithm":"pid","relay":"ON","relay_output":"OFF","demand":"ON","profile":"heat_pump","output":"mqtt","status":"heating",...}` |
| `<prefix>/config` | tutti i parametri (password esclusa) |
| `<prefix>/temperature` | `{"temperature":21.43}` (`null` se non disponibile) |
| `<prefix>/humidity` | `{"humidity":45.2}` |
| `<prefix>/pressure` | `{"pressure":1017.9,"pressure_sea_level":true,"pressure_source":"ecowitt_relative"}` (hPa; sorgente: `local_absolute`, `local_sea_level`, `mqtt`, `mqtt_sea_level`, `ecowitt_relative`, `ecowitt_absolute`) |
| `<prefix>/setpoint` | `{"setpoint":21.0}` |
| `<prefix>/relay` | `{"relay":"ON"}`: uscita MQTT (resta `OFF` se l'uscita del profilo è *Relay*) |
| `<prefix>/profile` | `{"profile":"heat_pump","output":"mqtt"}` (`heat_pump` / `boiler` / `custom`; `relay` / `mqtt` / `both` / `opentherm`) |
| `<prefix>/opentherm` | `{"opentherm":"ok","flow_setpoint":44.5,"boiler_temperature":43.8,"boiler_return":35.2,"boiler_modulation":37,"boiler_flame":true,"boiler_fault":false}`, vedi [OpenTherm](#opentherm-caldaie-modulanti) |
| `<prefix>/enabled` | `{"enabled":true}` |
| `<prefix>/mode` | `{"mode":"heat"}` |
| `<prefix>/algorithm` | `{"algorithm":"pid"}` |
| `<prefix>/status_text` | `{"status":"heating","status_text":"Heating"}` |
| `<prefix>/source` | `{"source":"ecowitt","source_selected":"ecowitt","fallback":false}` (`sht3x` / `mqtt` / `ecowitt`) |
| `<prefix>/fault` | `{"fault":false}` |
| `<prefix>/pid_output` | `{"pid_output":35.2}` |
| `<prefix>/schedule` | programma settimanale: `{"monday":"17.0,17.0,…,20.0",…,"sunday":"…"}` (24 valori per giorno, ore 00…23) |
| `<prefix>/event` | eventi (non retained): `{"event":"relay","state":"ON","relay_output":"OFF","demand":"ON","output":"mqtt","profile":"heat_pump",...}` (`state` = uscita MQTT), risultati auto-tune, protezione termica (Shelly), conferme `{"event":"set","key":"setpoint","ok":true}` |
| `<prefix>/set/<chiave>` oppure `<prefix>/<chiave>/set` | scrittura di un parametro: `21.5`, `"heat"`, `{"setpoint":21.5}` o `{"value":21.5}` |
| `<prefix>/set` | più parametri in un oggetto JSON |

Con *Retained messages* acceso (default) tutti i topic tranne `event` sono retained, last will compreso. Spento, nessun messaggio è retained: alla riconnessione che segue lo spegnimento il termostato cancella dal broker i valori ancora conservati, inviando un messaggio retained vuoto su ogni topic (i client iscritti ricevono quindi una volta un payload vuoto). `<prefix>/state` si pubblica a ogni variazione e periodicamente (*Publish interval*, default 30 s). Le variazioni ravvicinate (ad esempio + / − premuti più volte o il quadrante trascinato) danno **una sola** pubblicazione, 1,5 s dopo l'ultima modifica; il relè invece si pubblica nell'istante in cui scatta. I topic singoli (`/relay`, `/temperature`, `/setpoint`, …, `/config`, `/schedule`) si pubblicano **una volta per ogni cambio di valore**: un solo messaggio `/relay` per ogni scatto. Alla connessione al broker e con il comando `refresh` si ripubblica tutto. I messaggi partono subito e nell'ordine in cui sono generati, da un task dedicato. Se un topic di stato cambia di nuovo mentre il messaggio precedente è ancora in attesa, ad esempio con la rete lenta, viene inviato solo il valore più recente: su `<prefix>/relay` non arriva mai uno stato vecchio dopo quello nuovo. Gli eventi (`/event`) si inviano tutti, uno per uno. `<prefix>/relay` e `<prefix>/event` usano **QoS 1** (consegna confermata dal broker), lo stato online/offline pure; gli altri topic QoS 0. I topic di stato (`<prefix>/mode`, `<prefix>/relay`, …) sono **solo in lettura**: per i comandi si usa sempre `/set`, e ogni comando riceve una conferma su `<prefix>/event` (`"ok":true` oppure `false`).

Chiavi accettate da `set`: `setpoint`, `setpoint_max`, `enabled`, `mode` (heat/cool), `profile` (heat_pump/boiler/custom), `output` (relay/mqtt/both/opentherm), `flow_min`, `flow_max` (°C, OpenTherm), `ot_disabling_action` (disable_and_zero/zero_setpoint/disable), `ot_immergas_fix`, `ot_summer_winter_mode`, `ot_heating_state_as_summer_winter`, `ot_dhw_blocking`, `ot_ch2_always_enabled`, `ot_duplicate_heating_to_ch2`, `ot_sync_max_temp` (true/false), `ot_member_id`, `ot_master_flags` (0–255), `ot_max_modulation` (0–100, compatibilità OpenTherm), `algorithm` (hysteresis/pid), `hysteresis`, `kp`, `ki`, `kd`, `pid_cycle_time`, `min_on_time`, `min_off_time`, `autotune` (start/stop), `autotune_rule`, `autotune_noise_band`, `autotune_max_rise`, `autotune_max_fall` (ore, 1–24), `autotune_cycles` (1–5), `sensor_source` (sht3x/mqtt/ecowitt), `sensor_topic`, `ecowitt_topic`, `ecowitt_sensor` (gateway/ch1…ch8/outdoor), `ecowitt_pressure` (relative/absolute), `ecowitt_http` (true/false), `ecowitt_http_port`, `sensor_timeout`, `sht_temp_offset`, `sht_hum_offset`, `mqtt_temp_offset`, `mqtt_hum_offset` (valgono anche per Ecowitt), `altitude` (m), `sea_level_local`, `sea_level_mqtt` (true/false), `publish_interval`, `status_led` (true/false, anche sulla Shelly), `input_mode` (solo Shelly: disabled/switch/button), `mqtt_enabled`, `mqtt_broker`, `mqtt_port`, `mqtt_username`, `mqtt_password`, `mqtt_client_id`, `topic_prefix`, `mqtt_security` (none/tls_bundle/tls_ca/tls_insecure), `mqtt_verify_hostname`, `mqtt_retain` (true/false), `mqtt_server` (true/false), `mqtt_server_port`, `mqtt_server_username`, `mqtt_server_password`, `relay_inverted` (true/false), `setpoint_mode` (manual/schedule), `ntp_server`, `timezone`, `schedule_monday` … `schedule_sunday` (anche `schedule_mon` … `schedule_sun`: 24 valori separati da virgole), `refresh`, `restart`, `factory_reset` (valore `CONFIRM`). Lo stato contiene anche `setpoint_mode`, `schedule_setpoint` e `schedule_override`.

```bash
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/set/setpoint -m '{"setpoint":21.5}'
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/mode/set -m '{"mode":"cool"}'
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/set -m '{"mode":"cool","algorithm":"pid"}'
# sensore esterno (topic impostato in "MQTT sensor topic")
mosquitto_pub -t casa/soggiorno/sensore -m '{"temperature": 21.37, "humidity": 48.2, "pressure": 1012.8}'
# programma del lunedì e modo Schedule
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/set -m '{"schedule_monday":"17,17,17,17,17,17,20,20,20,19,19,19,19,19,19,19,20.5,20.5,20.5,20.5,20.5,20.5,20,17","setpoint_mode":"schedule"}'
# Ecowitt: sensore esterno CH1, pressione relativa
mosquitto_pub -t thermostat/smart-thermostat-a1b2c3/set -m '{"sensor_source":"ecowitt","ecowitt_topic":"ecowitt/gw3000","ecowitt_sensor":"ch1","ecowitt_pressure":"relative"}'
```

## Server MQTT integrato (multizona)

Molte case non hanno un broker MQTT, e aggiungere un Raspberry con Mosquitto solo per i termostati è una complicazione che nessuno vuole. Per questo il firmware contiene un piccolo **broker MQTT**: si accende su **un solo** termostato (*Settings → MQTT server*), e tutti gli altri dispositivi si collegano a lui.

```
gateway Ecowitt ──MQTT──►  termostato A (MQTT server + client 127.0.0.1)
                              ▲            ▲
                termostato B ─┘            └─ termostato C … (fino a 16 client in tutto)
```

Configurazione:

1. **Termostato con il server**: *MQTT server* acceso, porta (default 1883), utente e password facoltativi (vuoti = accesso anonimo). In *MQTT broker*: *MQTT enabled* acceso e **indirizzo vuoto**: il termostato si collega a sé stesso (127.0.0.1), con la porta e le credenziali del server. Funziona anche scrivendo `127.0.0.1` o `localhost`.
2. **Altri termostati**: *MQTT broker* = IP del termostato con il server, stessa porta, utente e password del server se impostati. Ognuno ha il suo prefisso automatico `thermostat/<nome-dispositivo>`, quindi non si pestano i piedi.
3. **Gateway Ecowitt con MQTT** (GW1200, GW2000, GW3000 con firmware recente): nella sezione MQTT del gateway host = IP del termostato con il server, porta, topic (es. `ecowitt/gw3000`), intervallo più breve del *Remote sensor timeout*. Su tutti i termostati: sorgente **Ecowitt**, lo stesso *Ecowitt topic*, e ognuno il suo sensore (CH1…CH8).
4. **Gateway senza MQTT** (GW1000, GW1100): upload *Customized* HTTP verso il termostato con il server, come descritto in [Ecowitt](#ecowitt). Il termostato usa i dati e li **ripubblica** sul broker sull'*Ecowitt topic* (con le wildcard sostituite da `http`: `ecowitt/#` → `ecowitt/http`), così arrivano anche agli altri termostati.

![Scheda MQTT server](docs/img/mqtt_server.png)

La WebUI mostra nella scheda *MQTT server* lo stato, l'elenco dei client collegati (entità *MQTT server status* e *MQTT server clients*) e i valori da impostare negli altri dispositivi. Anche Node-RED, Home Assistant o MQTT Explorer possono collegarsi al server.

Da sapere:

- **Indirizzo fisso**: gli altri termostati e il gateway trovano il server tramite il suo IP. Nel router va fatta una **prenotazione DHCP** per il termostato con il server, una volta sola in fase di installazione.
- **Un solo punto centrale**: se il termostato con il server si spegne o si riavvia, gli altri perdono i dati Ecowitt. Dopo il *Remote sensor timeout* fanno quello che fanno sempre: i termostati con un ENV III passano al sensore locale, gli altri tengono il relè spento (sensore in errore). Quando il server torna, tutti si ricollegano da soli. Conviene mettere il server sul termostato con l'alimentazione più sicura.
- **Client**: fino a 16 (`mqtt_server_max_clients` sotto `tstat:` nello YAML, da 1 a 16); il 17° riceve il rifiuto "server unavailable". Un client che si ricollega con lo stesso client ID prende il posto della connessione vecchia.
- **Protocollo**: MQTT 3.1, 3.1.1 e 5; wildcard `+` e `#`, last will, messaggi retained, keepalive controllato (connessione chiusa e last will inviato dopo 1,5 volte il keepalive senza traffico). I messaggi vengono consegnati con **QoS 0**; le pubblicazioni QoS 1 e 2 vengono accettate e confermate. Sessioni persistenti (clean session = 0): il server ricorda le iscrizioni, non i messaggi. Non ci sono TLS, sottoscrizioni condivise né topic alias (MQTT 5).
- **Messaggi retained**: tenuti in RAM, fino a 128 topic e 24 KB; si perdono al riavvio del server, ma ogni termostato ripubblica tutto quando si riconnette.
- **Client lenti**: se un client non legge i suoi messaggi, il server rallenta chi pubblica, invece di accumulare in memoria. Se dopo 8 s la coda di quel client non si è mossa, lo disconnette.
- **Sicurezza**: il server ascolta su tutta la rete locale. Senza utente chiunque sia nella LAN può leggere e inviare comandi ai termostati, come già succede con la WebUI senza password. Con utente e password ogni client deve autenticarsi.
- Cambiando porta, utente o password il server si riavvia e chiude tutte le connessioni, che si ristabiliscono da sole in pochi secondi.

## Home Assistant

Il dispositivo viene rilevato dall'integrazione ESPHome; inserire la chiave del progetto da `secrets.yaml` (`api_encryption_key`, `api_encryption_key_m5` o `api_encryption_key_shelly`). Tutte le entità (setpoint, modalità, parametri, diagnostica) sono disponibili tramite API nativa. Il componente `mqtt:` di ESPHome non è usato: nessuna discovery né topic automatici che possano interferire con i topic custom.

Le tre entità di testo *Profile data* (configurazione, disattivate per default) contengono i profili di regolazione non attivi, come una riga di numeri; le usa il [backup delle impostazioni](#backup-delle-impostazioni), e non serve toccarle.

## LED di diagnostica (ESP32-S3 e M5)

Il LED si può spegnere del tutto con l'interruttore *Status LED* (Settings → System, oppure da Home Assistant o con `set/status_led`). Un reset di fabbrica lo riaccende, così l'hotspot di configurazione resta riconoscibile.

| Colore | Significato |
|---|---|
| Rosso fisso | hotspot / captive portal attivo (configurazione WiFi) |
| Rosso alternato viola | hotspot attivo e sensori guasti |
| Blu lampeggiante | WiFi in connessione o rete persa |
| Verde | funzionamento PID (pieno = relè ON, attenuato = relè OFF) |
| Azzurro | funzionamento isteresi (pieno = relè ON, attenuato = relè OFF) |
| Viola | nessun dato di temperatura né dalla sorgente remota né dall'ENV III, relè OFF |
| Lampo arancione ogni 3 s | MQTT / Ecowitt selezionato ma in timeout: in uso l'ENV III |
| Lampo giallo ogni 3 s | broker MQTT configurato ma non raggiungibile |
| Verde / giallo alternati | auto-tune PID in corso |
| Bianco tenue | termostato spento (standby) |
| Blu / bianco veloce | aggiornamento firmware in corso |
| Bianco lampeggiante → fisso | pulsante reset tenuto premuto → reset di fabbrica |

## LED di stato (Shelly)

La Shelly ha un solo LED (rosso sulla Gen3): gli stati si distinguono dal ritmo. Dall'alto verso il basso, vale il primo che si verifica.

| LED | Significato |
|---|---|
| Acceso fisso, mentre il dispositivo si riavvia | reset di fabbrica in corso |
| Lampeggio velocissimo (8 al secondo) | tasto della Shelly tenuto premuto: dopo 5 s parte il reset di fabbrica |
| Lampeggio veloce (4 al secondo) | aggiornamento firmware in corso |
| Lampeggio rapido (2 al secondo) | guasto: nessun dato di temperatura (sorgente remota in timeout) o surriscaldamento interno (NTC sulla Gen3, temperatura del chip sulla Gen4), con l'uscita forzata OFF; oppure, con l'uscita OpenTherm, guasto segnalato dalla caldaia |
| Lampeggio lento (1 al secondo) | hotspot / captive portal attivo (configurazione WiFi) |
| Un lampo breve ogni 2 s | WiFi in connessione o rete persa (il controllo continua) |
| Spento | termostato spento, nessuna richiesta di calore, oppure attesa dei primi dati dopo l'avvio |
| Acceso fisso | richiesta di calore / freddo: relè chiuso o, con OpenTherm, caldaia abilitata |
| 3 impulsi ogni 3 s | auto-tune PID in corso |
| 2 impulsi ogni 3 s | broker MQTT configurato ma non raggiungibile |

Gli impulsi delle ultime due righe sono lampi brevi con il LED spento e brevi spegnimenti con il LED acceso, quindi si vedono in entrambi i casi. L'interruttore *Status LED* (Settings → System, Home Assistant o `set/status_led`) spegne il LED del tutto; un reset di fabbrica lo riaccende, così l'hotspot di configurazione resta riconoscibile.

## Valori iniziali (dopo reset di fabbrica)

Termostato OFF, Riscaldamento, profilo *Custom* con uscita relè + MQTT (profili *Heat pump* e *Boiler* come nella tabella dei [profili](#profili-di-regolazione)), Isteresi 0,5 °C, setpoint 20,0 °C (massimo 35 °C), setpoint manuale (programma iniziale come sopra, NTP `pool.ntp.org`, fuso orario Italia), sorgente ENV III (Shelly: MQTT JSON), Ecowitt: sensore del gateway e pressione relativa, ricevitore HTTP Ecowitt acceso sulla porta 8080, ingresso SW disattivato (Shelly), timeout sorgente remota 120 s, offset 0, altitudine 0 m e pressione non ridotta al livello del mare, Kp 0,5 / Ki 0,0005 / Kd 0, ciclo PID 10 min, minimi ON/OFF 60 s, auto-tune Tyreus-Luyben con banda 0,2 °C, 3 cicli misurati e attese massime di 4 h in salita e in discesa, MQTT disabilitato (porta 1883, sicurezza None, prefisso automatico, pubblicazione ogni 30 s), server MQTT integrato spento (porta 1883, accesso anonimo), relè non invertito, OpenTherm: mandata da 30 a 60 °C, LED di stato acceso (anche sulla Shelly).

## Backup delle impostazioni

I parametri sono tanti, quindi la WebUI può salvarli tutti in un file e ricaricarli: *Settings → Settings backup*.

- **Download backup** salva un file JSON (`<nome dispositivo>-settings-AAAAMMGG-HHMM.json`) sul computer o sul telefono che mostra la WebUI. Contiene tutte le impostazioni della pagina *Settings*, il **programma settimanale** (tutti i 7 giorni), i tre **profili di regolazione** con quello attivo, l'interruttore *Thermostat* acceso o spento e, per informazione, nome, indirizzo MAC, indirizzo IP e versione del firmware del termostato.
- **Non sono nel file**: la rete WiFi e la sua password, *MQTT password* e *MQTT server password* (da reinserire a mano dopo il ripristino su un termostato nuovo). Il file è testo semplice e contiene l'indirizzo del broker e il nome utente MQTT: va custodito come qualsiasi file di configurazione.
- **Restore** legge il file, mostra cosa contiene e chiede conferma, poi scrive i valori uno alla volta con una barra di avanzamento: prima le impostazioni normali, poi il profilo che era attivo e i suoi parametri, poi gli altri due profili, per ultimo l'interruttore *Thermostat*. I valori già uguali non vengono riscritti. Alla fine il termostato si riavvia e la pagina si ricarica da sola. Se qualche valore non si riesce a scrivere (dopo un nuovo tentativo), la pagina lo elenca e il termostato non si riavvia: basta premere di nuovo *Restore*.
- **Su un altro termostato** (indirizzo MAC diverso nel file) restano quelli di questo termostato per *MQTT client ID*, *MQTT topic prefix* e l'interruttore del [server MQTT integrato](#server-mqtt-integrato-multizona), così due termostati non si ritrovano mai con la stessa identità sul broker. Se il file viene dal termostato che fa da server integrato (broker lasciato vuoto), il broker di questo diventa l'indirizzo IP di quel termostato. Poi conviene controllare l'*Ecowitt sensor* (di solito ogni zona legge il suo canale) e il broker.
- **Tra modelli**: un file dell'ESP32-S3 o dell'M5 si può caricare sulla Shelly e viceversa; le impostazioni che questo modello non ha restano fuori, e un'impostazione con opzioni diverse viene saltata ed elencata alla fine.
- **Tra lingue**: il file usa chiavi proprie, non i nomi delle entità, e i menu per posizione; un backup della versione inglese si può ripristinare sulla versione italiana e viceversa.

## Verifica effettuata

**Sull'hardware reale**, dal proprietario del progetto (ESPHome 2026.11):
- le quattro versioni compilate, installate e in uso: ESP32-S3, M5Stack AtomS3 Lite, Shelly 1 Gen3 e Shelly 1 Gen4 (ingresso SW, tasto, relè e LED verificati, piedinatura dell'header misurata con firmware di prova); la Shelly 1 Gen4 con un gateway Ecowitt e un broker MQTT, dicembre 2026;
- un gateway Ecowitt come sorgente di temperatura, anche attraverso il server MQTT integrato acceso su una Shelly, a cui erano collegati il gateway, un M5 e una seconda Shelly;
- l'interfaccia e il programma settimanale mostrati a un installatore termoidraulico;
- l'uscita OpenTherm di un termostato M5 con il [simulatore di caldaia](#simulatore-di-caldaia-opentherm-banco-di-prova) su un secondo AtomS3 Lite, collegati GPIO–GPIO con resistenze da 1 kΩ: 1511 richieste e 1511 risposte in 12 minuti, nessun errore di ricezione; il termostato ha mostrato stato, setpoint di mandata, mandata e ritorno, modulazione e fiamma. I comandi del simulatore hanno dato sul termostato: *Boiler fault* → stato *Boiler fault*; *Hot water tap open* → *flame on · hot water*, modulazione 100 %; *No response* → *No response from the boiler*, con mandata, ritorno, modulazione, fiamma e guasto vuoti finché il simulatore non risponde di nuovo; *Optional readings missing* → ritorno e modulazione vuoti. Dopo circa 5600 richieste in 35 minuti, ancora nessun errore di ricezione;
- il [backup delle impostazioni](#backup-delle-impostazioni): un backup di un M5 ripristinato sullo stesso M5 dopo un reset di fabbrica (password reinserite a mano) e su una Shelly 1 Gen3, dove le impostazioni che la Shelly non ha sono state ignorate.

**Non ancora provati sull'hardware**: l'uscita OpenTherm con una caldaia reale, e quindi un adattatore OpenTherm su una linea vera; la [scheda adattatore](hardware/opentherm-adapter-shelly1/) di questo progetto (versione 1.0: funziona al banco, non ancora provata su una caldaia; versione 2.0 con connettore Grove: schede in produzione).

**Sul PC**, a ogni modifica (`sh tests/run_tests.sh`, `sh tests/run_ui_tests.sh`, GitHub Actions):
- la logica di controllo con una simulazione termica (isteresi, auto-tune e PID in riscaldamento e raffreddamento, fail-safe, fallback MQTT/Ecowitt → ENV III, protezione termica, colori LED e lampeggi del LED della Shelly);
- l'uscita OpenTherm con un modello di caldaia: dopo l'assestamento la temperatura resta a 20,00 ± 0,01 °C con la caldaia sempre accesa e la mandata che modula tra 43,8 e 44,2 °C (nessuna accensione o spegnimento in 6 ore); mandata 0 con stanza calda, guasto del sensore e modo *Cooling*; auto-tune alla mandata massima; stati della linea OpenTherm;
- il simulatore di caldaia contro un modello di come il componente `opentherm` di ESPHome scrive e legge la linea (bit da 500 µs; ricezione campionata ogni 200 µs con le stesse regole di decisione): 3000 messaggi in ogni direzione con fasi del timer casuali, ritardi d'interrupt fino a 150 µs e jitter in trasmissione fino a 60 µs; poi la caldaia simulata attraverso il protocollo (assestamento della mandata, cicli sotto la potenza minima, guasto, letture mancanti, acqua calda, ID sconosciuti, perdita del collegamento);
- tutte le lambda dei cinque YAML e gli header C++, compilati con g++ contro interfacce ESPHome/ESP-IDF ricostruite (l'ambiente in cui il codice è stato scritto non ha ESPHome);
- il bridge MQTT con un client esp-mqtt simulato (sanitizer attivi), compreso il parsing del payload Ecowitt GW3000 e il flag retained;
- il ricevitore HTTP Ecowitt con un server ESP-IDF simulato (POST frammentato, payload nel percorso, richieste errate, cambio porta);
- il server MQTT integrato su socket reali con un client MQTT scritto apposta (73 controlli, anche con AddressSanitizer): client 3.1 / 3.1.1 / 5, wildcard, retained, last will, keepalive, QoS 1 e 2, autenticazione, limite di client, sostituzione per client ID, sessioni persistenti, pacchetti frammentati e grandi, client lenti, inoltro dei dati Ecowitt HTTP, cambio porta;
- il programma settimanale (lettura/scrittura dei giorni, override, cambi di fascia, pausa durante l'auto-tune, limite del setpoint massimo) e la conversione di `dateutc`;
- i profili di regolazione: valori di fabbrica, salvataggio come testo, passaggio da un profilo all'altro e ritorno, adozione delle impostazioni esistenti dopo l'aggiornamento, valori fuori scala, auto-tune interrotto al cambio di profilo;
- la WebUI in Chrome headless contro un server che imita l'API web_server v3 di ESPHome (desktop e mobile, URL per object_id e per nome, set di entità ESP32-S3/M5 e Shelly, pagina Schedule, scheda OpenTherm, backup e ripristino delle impostazioni sullo stesso termostato e su un altro).

GitHub Actions compila inoltre tutti i firmware, e il firmware di prova della Gen4, con ESPHome 2026.11.2.

## Risoluzione problemi

- **`the ESP-IDF 'mqtt' component is not part of this build`**: la versione di ESPHome esclude il componente MQTT di ESP-IDF e `__init__.py` non è riuscito a riattivarlo. Aggiungere sotto `esp32: framework:` il componente gestito `espressif/mqtt` (sintassi `components:` della propria versione di ESPHome) e segnalare la versione usata.
- **ENV III non trovato**: controllare cablaggio e pin (sulla Shelly: adattatore v2.0 inserito a fondo, cavo Grove collegato); nello scan `i2c` all'avvio devono comparire 0x44 (SHT30) e 0x70 (QMP6988).
- **Ecowitt: nessun dato**: verificare con MQTT Explorer il topic esatto e che il payload contenga il canale scelto (es. `temp1f` per CH1). Il log mostra `Ecowitt data on '…' has no value for sensor '…'` se il canale manca.
- **Shelly: "Device temperature" irrealistica**: sulla Gen3 l'NTC non è calibrato; confrontarlo a freddo con la temperatura ambiente. Se la lettura fosse molto sbagliata le soglie di protezione vanno adeguate. Sulla Gen4 è la temperatura del chip, normalmente circa 20 °C sopra quella della stanza.
- **OpenTherm "No response from the boiler"**: controllare l'alimentazione a 3,3 V dell'adattatore, i collegamenti incrociati (OUT → ingresso, IN → uscita) e i due fili verso i morsetti OpenTherm della caldaia; verificare sul manuale che la caldaia abbia davvero OpenTherm. Con i pin invertiti, o un adattatore diverso, il componente non riceve risposte valide: nel log compaiono gli errori di `opentherm`. Il [simulatore di caldaia](#simulatore-di-caldaia-opentherm-banco-di-prova) separa un problema di collegamento del termostato da un problema dell'adattatore o della caldaia.
- **OpenTherm: la caldaia risponde ma non riscalda** (stato *Connected*, *Flow setpoint* sopra 0): vedi [Compatibilità delle caldaie](#compatibilità-delle-caldaie), partendo dalle impostazioni del tuo modello, una alla volta.
- **OpenTherm notice**: *La caldaia accetta … invece di …* o *Massimo della caldaia … sotto la temperatura mandata massima*: porta *Flow temperature minimum* / *maximum* dentro il campo della caldaia, oppure alza il suo massimo (pannello o manopola). *Nessuna risposta al Data-ID …*: quella lettura resta vuota, niente da fare.
- **MQTT server "Error: cannot listen on port …"**: la porta è già usata (80 dalla WebUI, 8080 dal ricevitore Ecowitt): sceglierne un'altra. Il server riprova da solo ogni 30 s.
- **Il termostato con il server non si collega a sé stesso**: *MQTT enabled* deve essere acceso e l'indirizzo del broker vuoto (oppure `127.0.0.1`); con utente e password impostati nel server e un utente diverso in *MQTT broker*, vale quello di *MQTT broker*.
- **MQTT "Error: broker refused connection"**: credenziali o permessi sul broker. **"TLS certificate verification failed"**: provare *TLS (CA bundle)* o disattivare *Verify hostname* se si usa un IP.

## Contribuire

- **OpenTherm**: chi ha una caldaia OpenTherm può aprire una segnalazione con il modulo [*OpenTherm report*](https://github.com/IacoT1/CoperniTherm/issues/new/choose): marca e modello, adattatore, stato mostrato, letture disponibili, la riga *Link* di *Settings → OpenTherm boiler* (richieste, risposte mancate, pausa più lunga), le opzioni di compatibilità che hai cambiato e qualche riga di log. È utile anche sapere che funziona con le impostazioni predefinite. Lo stesso modulo serve per le segnalazioni sulla [scheda adattatore](hardware/opentherm-adapter-shelly1/).
- **Problemi**: modulo *Problem report*, con scheda, versione del firmware e di ESPHome, log.
- **Modifiche al codice**: prima della pull request, `sh tests/run_tests.sh` e `sh tests/run_ui_tests.sh`; GitHub Actions li riesegue e compila tutti i firmware. I testi dell'interfaccia sono in inglese; la versione italiana si genera con `python3 tools/make_ita.py`, che segnala i testi nuovi da tradurre in `tools/i18n_it.py`.

## Licenza e riconoscimenti

Codice, documentazione e la scheda adattatore in `hardware/` sono distribuiti con licenza [MIT](LICENSE).

Il progetto usa [ESPHome](https://esphome.io) e il suo componente `opentherm`; l'adattatore di riferimento è l'*OpenTherm Adapter* di [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter), il cui circuito è usato anche dalla scheda adattatore di questo progetto.

Grazie agli sviluppatori e agli utenti di **[OTGateway](https://github.com/Laxilef/OTGateway)**: i loro anni di lavoro con caldaie vere, e l'[elenco di caldaie](https://github.com/Laxilef/OTGateway/wiki/Boilers) con le impostazioni che ognuna ha richiesto, sono la base della [compatibilità delle caldaie](#compatibilità-delle-caldaie) di CoperniTherm. Le sue opzioni mantengono i nomi e i significati di OTGateway, così gli utenti dei due progetti le riconoscono. Il codice è scritto da zero: OTGateway è distribuito con licenza GPL-3.0 e, per rispettarla, in CoperniTherm non è usata nessuna parte del suo codice.

OpenTherm è un marchio dell'OpenTherm Association; Ecowitt, Shelly e M5Stack sono marchi dei rispettivi proprietari. Il progetto non è affiliato a nessuno di loro.
