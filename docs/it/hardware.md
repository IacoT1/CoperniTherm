# Hardware

[← CoperniTherm](../../README.it.md) · [English](../en/hardware.md) · **Italiano**

Le versioni Shelly, l'ENV III sulla Shelly, la base da tavolo per il sensore Ecowitt, i LED, i consumi e l'usura della flash.

## Consumi e autoriscaldamento

Il firmware usa la CPU alla frequenza massima (default di ESPHome) e il WiFi sempre attivo (`power_save_mode: none`): la scheda dissipa circa 0,5 W. Per misure corrette:
- tenere l'ENV III fuori dal contenitore della scheda o comunque lontano da scheda, alimentatore e relè (la bobina del relè dissipa a sua volta);
- dopo almeno un'ora di funzionamento confrontare con un termometro di riferimento e correggere con *SHT3x temperature offset*.

Per ridurre consumi e calore si possono aggiungere `cpu_frequency: 160MHz` sotto `esp32:` e `power_save_mode: light` sotto `wifi:`.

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

**Alimentazione**: per usare questo header (adattatore OpenTherm, ENV III) la Shelly va alimentata da un alimentatore isolato in continua (SELV), con la rete scollegata: 12 V⎓ tra +12V e L (⊥), oppure 24–48 V⎓ tra N (+) e L (⊥), come stampato sul contenitore. La massa dell'elettronica è il morsetto L: su una Shelly alimentata dalla rete l'header, e tutto ciò che vi è collegato, è in tensione.

L'adattatore OpenTherm usa i pin 1 (uscita, GPIO6), 3 (ingresso, GPIO20), 4 (3,3 V) e 7 (GND); vedi [OpenTherm](opentherm.md#opentherm-caldaie-modulanti). Il pin 3 è anche la ricezione della seriale, quindi il firmware non scrive il log sulla seriale (`logger: baud_rate: 0`): i log si leggono dalla WebUI, da Home Assistant o con `esphome logs` via rete. Il flash dall'header resta possibile con l'adattatore **scollegato**: il pin di boot (6) a GND all'accensione avvia il bootloader del C3, che usa i pin 2 e 3 indipendentemente dal firmware.

### ENV III sulla Shelly (adattatore v2.0)

La versione 2.0 dell'[adattatore OpenTherm](../../hardware/opentherm-adapter-shelly1/) ha un **connettore Grove** collegato ai pin 2 (SDA), 6 (SCL), 4 (3,3 V) e 7 (GND) dell'header: l'ENV III di M5Stack si innesta con il suo cavo. Entrambi i firmware Shelly lo supportano (I²C su GPIO21 e GPIO9 sulla Gen3, GPIO16 e GPIO9 sulla Gen4), senza modifiche allo YAML.

- Appena il sensore fornisce dati, tra le opzioni di *Settings → Sensor* compare *ENV III (SHT30 + QMP6988)*, insieme ai suoi offset e all'interruttore *Sea-level pressure: ENV III*. Con MQTT o Ecowitt selezionati fa anche da sensore di riserva quando i dati remoti non arrivano più, come sulle altre versioni.
- Senza sensore collegato non cambia nulla: l'opzione resta nascosta, e nel log all'avvio compare che non è stato trovato nessun dispositivo I²C e che SHT3x e QMP6988 sono segnati come guasti. È innocuo.
- GPIO9 è il pin di boot: le resistenze di pull-up dell'ENV III lo tengono alto, come serve per un avvio normale. Un modulo Grove che tenesse SCL basso all'accensione impedirebbe l'avvio della Shelly.
- Altri moduli Grove I²C a 3,3 V si possono aggiungere allo YAML, sul bus `bus_i2c`.
- L'adattatore v1.0 non ha il connettore Grove (i pin 2 e 6 non sono collegati).

**Flash**: la prima volta dall'header seriale da 1,27 mm (3,3 V, GND, TX, RX e pin di boot da portare a GND all'accensione; piedinatura nel database dispositivi ESPHome e nella knowledge base Shelly), con la Shelly **scollegata dalla rete** e alimentata dai 3,3 V dell'adattatore USB-seriale; poi gli aggiornamenti si fanno via OTA. Conviene fare prima un backup del firmware originale (`esptool.py --chip esp32c3 read_flash 0 0x800000 shelly1g3-backup.bin`).

**Non rovinare l'header**: dentro la Shelly l'header è una presa femmina da 1,27 mm fatta per i pin quadrati da 0,4 mm di un normale pin header da 1,27 mm. Per il flash usare un header di questo tipo (o un cavetto da 1,27 mm già pronto), **mai fili rigidi o aghi**: i conduttori da 0,5 mm del cavo di rete, spesso consigliati per questo, allargano i contatti per sempre. Dopo un pin da 0,4 mm non tiene più, e l'adattatore OpenTherm o lo Shelly Add-on non fanno contatto in modo affidabile. È successo alle due Shelly usate per sviluppare questo progetto.

**Adattatore di programmazione**: una schedina di adattamento del passo da 1,27 a 2,54 mm (venduta come `XH2.54-1.27-2`), con un pin header dritto da 7 pin a 1,27 mm che entra nella presa della Shelly e un header da 8 pin a 2,54 mm per i cavetti: i pin 1–7 sono i pin 1–7 della Shelly, e un ponte di stagno unisce i pin 7 e 8 (GND su entrambi). Un jumper sui pin 6 e 7 tiene a GND il pin di boot.

![Adattatore di programmazione: la schedina con il jumper, il collegamento a un adattatore USB-seriale, il jumper tolto dopo l'installazione](../img/shelly_programming_adapter.jpg)

| Adattatore (pin della Shelly) | Adattatore USB-seriale |
|---|---|
| 2 (U0TXD) | RX |
| 3 (U0RXD) | TX |
| 4 (3,3 V) | VCC, impostato a 3,3 V |
| 8 (GND) | GND |

L'adattatore USB-seriale dà i 3,3 V da un regolatore suo, con almeno 250 mA: con un DSD TECH SH-U09C5 (FT232RL) la Shelly si programma e poi funziona al banco con il WiFi acceso, senza altre alimentazioni.

1. Jumper sui pin 6–7, poi si collega la USB: la Shelly parte in modalità download.
2. [Pagina di installazione](https://iacot1.github.io/CoperniTherm/) → *Installa su Shelly 1 Gen3* (o *Gen4*), da un computer; la prima volta spuntare *Erase device*. Ci vogliono circa due minuti.
3. Si stacca la USB, si toglie il jumper, si ricollega: CoperniTherm parte e apre il suo hotspot.
4. [Prima configurazione](install.md#prima-configurazione): il WiFi dall'hotspot.

Da riga di comando: `esphome run thermostat-shelly1g3.yaml`, scegliendo la porta seriale. L'hotspot si chiama `thermostat-shelly1g3-xxxxxx`.

Differenze rispetto alle altre versioni:
- *Temperature source*: **MQTT (JSON)** ed **Ecowitt**, più l'**ENV III** quando è collegato all'[adattatore v2.0](#env-iii-sulla-shelly-adattatore-v20). Senza dati entro il timeout il relè va OFF, a meno che l'ENV III stia fornendo dati. Con il ricevitore HTTP bastano la Shelly e il gateway Ecowitt: nessun broker né server domotico.
- **Ingresso SW** (*Switch input mode*): *Disabled*, *On/off switch* (chiuso = termostato acceso, aperto = spento) oppure *Push button (toggle)* (ogni pressione accende/spegne). L'ingresso agisce sui cambi di stato, quindi WebUI e Home Assistant possono sempre modificare lo stato fino al cambio successivo. Lo stato letto è visibile in *Settings → Outputs → Input and protection → Switch input* anche con l'ingresso *Disabled*. L'interruttore va tra SW e il morsetto L (⊥), come stampato sul contenitore: in alternata è la fase, in continua la massa. Con alimentazione in alternata l'ingresso SW dà un impulso a ogni semionda: il filtro lo considera chiuso al primo impulso e aperto dopo 100 ms senza impulsi (in continua fa da antirimbalzo). Se l'ingresso risulta invertito, impostare `switch_input_inverted: "true"`.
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
- **OpenTherm**: pin 1 (uscita, GPIO18) e 3 (ingresso, GPIO17) dell'header; come sulla Gen3 il pin 3 è anche la ricezione della seriale, quindi il log si legge via rete. La [scheda adattatore](../../hardware/opentherm-adapter-shelly1/) di questo progetto va bene sia per la Gen3 sia per la Gen4; sulla v2.0 l'ENV III usa i pin 2 (GPIO16) e 6 (GPIO9), vedi [ENV III sulla Shelly](#env-iii-sulla-shelly-adattatore-v20).

## Base da tavolo per il sensore Ecowitt

Un supporto stampato in 3D per l'Ecowitt WN31 (WH31): il sensore della stanza sta su qualsiasi tavolo e viene con te da una stanza all'altra. File e note di stampa in [`hardware/sensor-base-wn31`](../../hardware/sensor-base-wn31/).

## Log e usura della flash

I log non vengono mai scritti nella flash: vanno solo alla porta USB, alla WebUI (*Settings → System → Logs*, conservati nel browser, ogni riga con l'ora di arrivo) e ai log di Home Assistant/ESPHome quando qualcuno li apre. Nella flash (partizione NVS) finiscono soltanto le impostazioni e le credenziali WiFi, e per farla durare:

- un'impostazione viene scritta solo quando il suo valore cambia, mai per una semplice ripetizione;
- le modifiche vengono raccolte e scritte al massimo una volta ogni **10 minuti** (`preferences: flash_write_interval: 10min`; il valore predefinito di ESPHome è 1 minuto): un valore cambiato più volte in quel tempo, per esempio il setpoint spostato con la ghiera, viene scritto una volta sola;
- un riavvio, un aggiornamento del firmware o il pulsante *Restart* scrivono subito le modifiche in sospeso, quindi solo un'interruzione di corrente entro 10 minuti da una modifica può farla perdere;
- il contatore dei riavvii falliti della modalità sicura (*safe mode*) sta nella memoria RTC (`safe_mode: storage: rtc`) invece di essere scritto nella flash a ogni avvio;
- la NVS distribuisce le scritture sui settori della sua partizione (wear levelling);
- letture dei sensori, stato del relè, LED, valori, contatori e avvisi OpenTherm e tutto ciò che viene pubblicato su MQTT restano in RAM.

I contatori del collegamento OpenTherm (*OpenTherm requests*, *OpenTherm missed answers*, *OpenTherm longest status gap*, *Boiler member ID*) vengono pubblicati al massimo una volta al minuto e solo quando cambiano; in Home Assistant sono **disattivati di serie**, così il suo registro non continua a scriverli sul disco (spesso una scheda SD) se non li attivi tu. La WebUI li mostra sempre.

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
