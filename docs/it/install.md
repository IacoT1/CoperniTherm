# Installazione e configurazione

[← CoperniTherm](../../README.it.md) · [English](../en/install.md) · **Italiano**

Dalla prima installazione a Home Assistant, al backup delle impostazioni e ai valori iniziali.

## Firmware già pronto

**Dal browser** (Chrome, Edge o Firefox dalla versione 151, su un computer): si apre la [pagina di installazione](https://iacot1.github.io/CoperniTherm/), si collega la scheda, la si sceglie e si preme *Installa*. Poi si continua con la [prima configurazione](#prima-configurazione).

![Installazione su un AtomS3 Lite, con i tempi veri](../img/install_it.jpg)

**Dai file** dell'[ultima release](https://github.com/IacoT1/CoperniTherm/releases/latest). Il nome dice la scheda e lo scopo:

| Scheda | File |
|---|---|
| M5Stack AtomS3 Lite | `CoperniTherm_M5Stack-AtomS3-Lite_v…` |
| ESP32-S3-Zero (ESP32-S3FH4R2) | `CoperniTherm_ESP32-S3-Zero_v…` |
| Shelly 1 Gen3 | `CoperniTherm_Shelly-1-Gen3_v…` |
| Shelly 1 Gen4 | `CoperniTherm_Shelly-1-Gen4_v…` |

- `…_FIRST-INSTALL.bin`: per una scheda senza CoperniTherm. Si scrive all'indirizzo 0, con la pagina di installazione o con `esptool.py write_flash 0x0 <file>`.
- `…_UPDATE.bin`: per un termostato che ha già CoperniTherm, in *Settings → System → Firmware update*. Le impostazioni restano. La pagina legge il file prima di caricarlo: un file di un'altra scheda, o uno della prima installazione, viene rifiutato.
- ESP32-S3-Zero: dalla v1.18.0 gli spazi per il firmware sono di 1,94 MB invece di 1,75 MB. Una scheda installata prima continua ad aggiornarsi con `…_UPDATE.bin` finché il firmware entra negli spazi vecchi; altrimenti l'aggiornamento viene rifiutato e la scheda tiene la sua versione. Gli spazi nuovi arrivano con `…_FIRST-INSTALL.bin` su una scheda cancellata (la pagina di installazione la cancella da sola; con esptool si esegue prima `erase_flash`), quindi prima si scarica il [backup delle impostazioni](#backup-delle-impostazioni).

Questi file sono uguali per tutti e non contengono segreti. Home Assistant si collega senza chiedere una chiave, e così può fare qualsiasi programma nella rete di casa: per avere una chiave propria, il firmware si compila.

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

Cavo Grove dell'ENV III: giallo = SDA, bianco = SCL, rosso = VCC, nero = GND. Sull'AtomS3 Lite basta il connettore Grove. Sulla scheda ESP32-S3 alimentare il modulo dal pin 3V3, così sulle linee I²C non arrivano mai 5 V. Sulla Shelly si collega al connettore Grove dell'adattatore OpenTherm v2.0 (vedi [ENV III sulla Shelly](hardware.md#env-iii-sulla-shelly-adattatore-v20)).

Se rosso e verde del LED risultano invertiti, cambiare `status_led_channel_colors` (default `GRB`, alternativa `RGB`).

## Compilarlo da sé

Serve ESPHome **2026.7 o successivo**.

1. Copiare l'intera cartella nella directory di configurazione di ESPHome (dashboard o CLI) e creare `secrets.yaml` copiando `secrets.yaml.example`, con una chiave nuova per ogni progetto (il comando per generarla è scritto nel file). `secrets.yaml` non va mai pubblicato: è escluso da `.gitignore`.
2. Primo flash via USB: `esphome run smart-thermostat.yaml` oppure `esphome run thermostat-m5.yaml` (per la Shelly vedi [Versione Shelly 1 Gen3](hardware.md#versione-shelly-1-gen3) e [Versione Shelly 1 Gen4](hardware.md#versione-shelly-1-gen4)). Sulla scheda ESP32-S3, se la porta non viene vista, tenere premuto BOOT mentre si collega il cavo; sull'AtomS3 Lite tenere premuto il tasto di reset laterale per circa 2 secondi (si accende un LED verde interno).
3. Aggiornamenti successivi: OTA dalla dashboard/CLI, cifrati con la stessa chiave dell'API del progetto (`ota: encryption:`). Senza quella chiave restano l'upload dalla WebUI (punto 4) e il flash via USB.
4. Oppure dalla WebUI: *Settings → System → Firmware update*. Il file è quello della [release](#firmware-già-pronto), oppure si ottiene dalla dashboard ESPHome con *Install → Manual download → OTA format* (`.ota.bin`); da riga di comando, `esphome upload <file>.yaml --ota-platform web_server`. Durante l'aggiornamento il relè è OFF; le impostazioni restano; a fine aggiornamento la pagina si ricarica da sola quando il dispositivo risponde di nuovo.
   La versione del firmware (ad esempio `1.20.0`) si legge con il modello in *Settings → System*, seguita dalla versione di ESPHome usata per compilarlo, nell'entità *Firmware version* di Home Assistant e nella chiave `firmware` di `<base>/config`.
   **Sicurezza**: l'upload via web non è coperto dalla cifratura dell'OTA nativo, quindi chiunque sulla LAN può caricare un firmware. Se la rete non è fidata, impostare un [login della WebUI](#login-della-webui) oppure eliminare `- platform: web_server` sotto `ota:`. Per lo stesso motivo in compilazione ESPHome può mostrare un avviso informativo.

Il nome del dispositivo riceve il suffisso MAC (`smart-thermostat-a1b2c3`, `thermostat-m5-d4e5f6`), utile con più termostati. In Home Assistant ogni progetto chiede la propria chiave: `api_encryption_key` per Smart Thermostat, `api_encryption_key_m5` per Thermostat-M5, `api_encryption_key_shelly` per Thermostat-Shelly1G3 e Thermostat-Shelly1G4 (se si usa un `secrets.yaml` proprio, aggiungere questa chiave).

## Prima configurazione

1. Su M5 ed ESP32-S3 la pagina di installazione può impostare il WiFi via USB: in quel caso si passa al punto 3. Altrimenti all'accensione il LED è **rosso** (sulla Shelly lampeggia una volta al secondo): il termostato espone un hotspot aperto `smart-thermostat-xxxxxx`.
2. Collegarsi all'hotspot: si apre il captive portal (altrimenti aprire `http://192.168.4.1`). Scegliere la rete e inserire la password.
3. A connessione riuscita l'hotspot si spegne e il LED diventa **verde** (PID) o **azzurro** (isteresi). La WebUI è su `http://smart-thermostat-xxxxxx.local` o sull'IP assegnato, che si legge anche in *Settings → Network* di un altro CoperniTherm.
4. Il termostato parte **spento** dopo un reset: accenderlo dal pulsante *Thermostat* della Home.

Se la rete salvata non è raggiungibile per 90 s, l'hotspot riappare (per poter cambiare rete) e il dispositivo continua a ritentare la connessione. Il controllo della temperatura continua a funzionare anche senza WiFi.

## Login della WebUI

Di serie chiunque sia nella rete locale può aprire la WebUI, cambiare le impostazioni e caricare un firmware. Il login ha due password, da impostare in *Settings → System → Web login*:

- **Installer password**: apre tutto, compresi *Settings* e il caricamento del firmware. Impostarla accende il login.
- **User password** (facoltativa, solo insieme a quella dell'installatore): apre *Home* e *Schedule*; *Settings* resta in grigio e il termostato rifiuta i suoi comandi. L'utente può cambiarla con *Change password* in fondo alla pagina *Home*.

La pagina chiede solo la password e da quella riconosce il ruolo. *Log out* è l'ultimo pulsante del menu in alto. La sessione dura 30 giorni in quel browser; dopo un riavvio del termostato la pagina chiede di nuovo la password. Dopo 5 password errate il termostato attende 30 s.

- **Per spegnerlo** si cancella la password dell'installatore. **Se la dimentichi**: reset di fabbrica con il pulsante sul dispositivo.
- La connessione **non è cifrata**: chi riesce ad ascoltare il traffico di rete può leggere la password al momento del login, la sessione e i dati. È una protezione per la rete di casa: il termostato non va esposto su internet.
- Non protegge il [server MQTT integrato](mqtt.md#server-mqtt-integrato-multizona), che ha un suo nome utente e una sua password, né il ricevitore HTTP Ecowitt. L'API di Home Assistant ha la sua chiave di cifratura, se il firmware è compilato da te.
- Come le altre password si possono solo scrivere: nessuna pagina e nessun programma può rileggerle. Non si possono cambiare via MQTT, e non sono nel [backup delle impostazioni](#backup-delle-impostazioni).
- Con il login acceso `esphome upload --ota-platform web_server` non funziona: usare l'aggiornamento cifrato di ESPHome, che non passa dal login della WebUI.

## Home Assistant

Il dispositivo viene rilevato dall'integrazione ESPHome. Con il [firmware già pronto](#firmware-già-pronto) non c'è una chiave da scrivere; con il proprio, inserire la chiave del progetto da `secrets.yaml` (`api_encryption_key`, `api_encryption_key_m5` o `api_encryption_key_shelly`). Tutte le entità (setpoint, modalità, parametri, diagnostica) sono disponibili tramite API nativa. Il componente `mqtt:` di ESPHome non è usato: nessuna discovery né topic automatici che possano interferire con i topic custom.

Le tre entità di testo *Profile data* (configurazione, disattivate per default) contengono i profili di regolazione non attivi, come una riga di numeri; le usa il [backup delle impostazioni](#backup-delle-impostazioni), e non serve toccarle.

## Valori iniziali (dopo reset di fabbrica)

Termostato OFF, Riscaldamento, profilo *Custom* con il relè acceso (profili *Heat pump* e *Boiler* come nella tabella dei [profili](control.md#profili-di-regolazione)), Isteresi 0,5 °C, setpoint 20,0 °C (massimo 35 °C), setpoint manuale (programma iniziale come sopra, NTP `pool.ntp.org`, fuso orario Italia), sorgente ENV III (Shelly: MQTT JSON), Ecowitt: sensore del gateway e pressione relativa, ricevitore HTTP Ecowitt acceso sulla porta 8080, ingresso SW disattivato (Shelly), timeout sorgente remota 120 s, offset 0, altitudine 0 m e pressione non ridotta al livello del mare, Kp 0,5 / Ki 0,0005 / Kd 0, ciclo PID 10 min, minimi ON/OFF 60 s, auto-tune Tyreus-Luyben con banda 0,2 °C, 3 cicli misurati e attese massime di 4 h in salita e in discesa, MQTT disabilitato (porta 1883, sicurezza None, prefisso dei topic `copernitherm`, pubblicazione ogni 30 s), server MQTT integrato spento (porta 1883, accesso anonimo), relè non invertito, login della WebUI spento, zone spente (stanza propria conteggiata, tempo di apertura delle valvole 180 s), OpenTherm spento, mandata da 30 a 60 °C, soglia del relè 0 %, LED di stato acceso (anche sulla Shelly).

## Backup delle impostazioni

I parametri sono tanti, quindi la WebUI può salvarli tutti in un file e ricaricarli: *Settings → System → Settings backup*.

- **Download backup** salva un file JSON (`<nome dispositivo>-settings-AAAAMMGG-HHMM.json`) sul computer o sul telefono che mostra la WebUI. Contiene tutte le impostazioni della pagina *Settings*, il **programma settimanale** (tutti i 7 giorni), i tre **profili di regolazione** con quello attivo, l'interruttore *Thermostat* acceso o spento e, per informazione, nome, indirizzo MAC, indirizzo IP e versione del firmware del termostato.
- **Non sono nel file**: la rete WiFi e la sua password, *MQTT password*, *MQTT server password* e il [login della WebUI](#login-della-webui) (da reinserire a mano dopo il ripristino su un termostato nuovo). Il file è testo semplice e contiene l'indirizzo del broker e il nome utente MQTT: va custodito come qualsiasi file di configurazione.
- **Restore** legge il file, mostra cosa contiene e chiede conferma, poi scrive i valori uno alla volta con una barra di avanzamento: prima le impostazioni normali, poi il profilo che era attivo e i suoi parametri, poi gli altri due profili, per ultimo l'interruttore *Thermostat*. I valori già uguali non vengono riscritti. Alla fine il termostato si riavvia e la pagina si ricarica da sola. Se qualche valore non si riesce a scrivere (dopo un nuovo tentativo), la pagina lo elenca e il termostato non si riavvia: basta premere di nuovo *Restore*.
- **Su un altro termostato** (indirizzo MAC diverso nel file) restano quelli di questo termostato per *MQTT client ID*, *MQTT topic name*, *Name*, l'interruttore *Zone control* e quello del [server MQTT integrato](mqtt.md#server-mqtt-integrato-multizona), così due termostati non si ritrovano mai con la stessa identità sul broker. Se il file viene dal termostato che fa da server integrato (broker lasciato vuoto), il broker di questo diventa l'indirizzo IP di quel termostato. Poi conviene controllare l'*Ecowitt sensor* (di solito ogni zona legge il suo canale) e il broker.
- **Tra modelli**: un file dell'ESP32-S3 o dell'M5 si può caricare sulla Shelly e viceversa; le impostazioni che questo modello non ha restano fuori, e un'impostazione con opzioni diverse viene saltata ed elencata alla fine.
- **Tra lingue**: il file usa chiavi proprie, non i nomi delle entità, e i menu per posizione; un backup della versione inglese si può ripristinare sulla versione italiana e viceversa.
