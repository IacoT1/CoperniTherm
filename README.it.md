# CoperniTherm – termostato smart per ESPHome

Firmware ESPHome per un termostato smart, in quattro versioni che condividono WebUI e logica:

| Progetto | File | Scheda |
|---|---|---|
| **Smart Thermostat** | `smart-thermostat.yaml` | ESP32-S3FH4R2 (es. Waveshare ESP32-S3-Zero), 4 MB flash / 2 MB PSRAM, LED WS2812 |
| **Thermostat-M5** | `thermostat-m5.yaml` | M5Stack AtomS3 Lite C124 (ESP32-S3FN8), 8 MB flash, senza PSRAM, LED WS2812 |
| **Thermostat-Shelly1G3** | `thermostat-shelly1g3.yaml` | Shelly 1 Gen3 (ESP-Shelly-C38F = ESP32-C3, 8 MB flash), relè a contatto pulito, ingresso SW, NTC interno, LED rosso; ENV III con l'[adattatore OpenTherm](hardware/opentherm-adapter-shelly1/) v2.0 |
| **Thermostat-Shelly1G4** | `thermostat-shelly1g4.yaml` | Shelly 1 Gen4 (ESP-Shelly-C68F = ESP32-C6, 8 MB flash), relè a contatto pulito, ingresso SW, LED; ENV III con l'[adattatore OpenTherm](hardware/opentherm-adapter-shelly1/) v2.0 |

Le versioni ESP32-S3 e M5 usano come sensore locale l'**ENV III** di M5Stack (U001-C); sulle Shelly è facoltativo, sul connettore Grove della [scheda adattatore OpenTherm](hardware/opentherm-adapter-shelly1/) v2.0. Tutte le versioni possono prendere la temperatura anche da MQTT o da un gateway **Ecowitt**.

[English](README.md) · **Italiano**

![Pagina Home](docs/img/home.png)

<p><img src="docs/img/phone.png" width="250" alt="Home sul telefono"> <img src="docs/img/opentherm.png" width="420" alt="Scheda della caldaia OpenTherm"></p>

*Immagini dell'interfaccia web prese dal server di prova dei test, con valori simulati.*

Sviluppato con l'AI (Claude).

## Funzioni

- **WebUI** nel firmware: pagine *Home*, *Schedule* e *Settings*, log in tempo reale, aggiornamento del firmware, login facoltativo.
- **Temperatura** dall'ENV III, da MQTT (JSON) o da un gateway Ecowitt, con ritorno automatico al sensore locale.
- **Regolazione**: isteresi o **PID** con auto-tune, riscaldamento o raffrescamento, tre **profili di regolazione** (pompa di calore, caldaia, personalizzato).
- **Uscite**: relè (anche invertito, per valvole di zona normalmente aperte) e **OpenTherm** per le caldaie modulanti, da soli o insieme; la richiesta è sempre su MQTT.
- **Programma settimanale**, un setpoint per ogni ora.
- **Controllo a zone**: un termostato per stanza, e la caldaia funziona solo mentre almeno una stanza chiede calore.
- **Server MQTT integrato** per le case senza broker (multizona).
- **Home Assistant** con l'API nativa di ESPHome; **backup delle impostazioni** su file.
- **Sicurezza**: relè spento con qualsiasi guasto dei sensori e, sulla Shelly, in caso di surriscaldamento.

Tutti i dettagli: [Funzioni](docs/it/features.md).

## Avvio rapido

1. Copia la cartella nella directory di configurazione di ESPHome e crea `secrets.yaml` da `secrets.yaml.example` (non pubblicarlo mai).
2. Primo flash via USB, per esempio `esphome run smart-thermostat.yaml` (le Shelly richiedono qualche attenzione: [Hardware](docs/it/hardware.md)). Gli aggiornamenti successivi passano dal WiFi.
3. Collegati all'hotspot aperto del termostato (per esempio `smart-thermostat-xxxxxx`) e scegli la tua rete WiFi nella pagina che si apre.
4. Apri la WebUI (`http://smart-thermostat-xxxxxx.local` o l'indirizzo IP): scegli la sorgente di temperatura e, nel profilo di regolazione, le uscite.
5. Accendi il termostato con il pulsante *Thermostat* della pagina Home.

Passo per passo: [Installazione e configurazione](docs/it/install.md).

## Provalo con la tua caldaia

L'uscita OpenTherm finora è stata provata solo con un simulatore di caldaia. Se hai una caldaia OpenTherm, [Provalo con la tua caldaia](docs/it/try-your-boiler.md) spiega che cosa serve, che cosa controllare e come mandare la segnalazione. Ogni segnalazione aiuta, anche "funziona".

## Documentazione

| Pagina | Contenuto |
|---|---|
| [Provalo con la tua caldaia](docs/it/try-your-boiler.md) | una prova OpenTherm in pochi passi, e la segnalazione |
| [Installazione e configurazione](docs/it/install.md) | collegamenti, compilazione, primo flash, WiFi, login della WebUI, Home Assistant, backup, valori iniziali |
| [Funzioni](docs/it/features.md) | tutte le funzioni nel dettaglio |
| [Hardware](docs/it/hardware.md) | Shelly 1 Gen3 e Gen4, ENV III sulla Shelly, LED, consumi, usura della flash |
| [Sorgenti di temperatura](docs/it/sensors.md) | pressione atmosferica, Ecowitt |
| [Regolazione](docs/it/control.md) | programma settimanale, logica di controllo, profili di regolazione, relè invertito |
| [Controllo a zone](docs/it/zones.md) | un termostato per stanza e una sola caldaia |
| [OpenTherm](docs/it/opentherm.md) | adattatore, funzionamento, letture, simulatore di caldaia |
| [Compatibilità delle caldaie](docs/it/boilers.md) | opzioni di compatibilità, caldaie segnalate dagli utenti di OTGateway |
| [MQTT](docs/it/mqtt.md) | topic e comandi, server MQTT integrato |
| [Risoluzione problemi](docs/it/troubleshooting.md) | i problemi più comuni |
| [Sviluppo e test](docs/it/development.md) | struttura del progetto, verifica, come contribuire |
| [Scheda adattatore OpenTherm](hardware/opentherm-adapter-shelly1/) | scheda per la Shelly: KiCad, Gerber, file per JLCPCB |

## Compatibilità delle caldaie

Opzioni di compatibilità con i nomi del progetto OTGateway, tutte spente di serie, e le caldaie segnalate dai suoi utenti: [Compatibilità delle caldaie](docs/it/boilers.md).

## Simulatore di caldaia OpenTherm (banco di prova)

Un secondo ESP32 risponde al termostato come una caldaia modulante, per provare OpenTherm al banco: [Simulatore di caldaia OpenTherm](docs/it/opentherm.md#simulatore-di-caldaia-opentherm-banco-di-prova).

## Il nome

Il proprietario del progetto considera l'intelligenza artificiale una *rivoluzione copernicana*, e voleva mostrare che si può usare per costruire macchine che funzionano, per scopi utili e pacifici. *CoperniTherm* unisce quest'idea al termostato. Nella storia c'è anche un fuoco: nel *De revolutionibus* Copernico cita tra i suoi predecessori Filolao, un pitagorico della Magna Grecia che quasi duemila anni prima aveva tolto la Terra dal centro del cosmo e vi aveva messo un fuoco, che chiamava il focolare. Un termostato ha cura del fuoco al centro di una casa.

## Licenza e riconoscimenti

Codice, documentazione e la scheda adattatore in `hardware/` sono distribuiti con licenza [MIT](LICENSE).

Il progetto usa [ESPHome](https://esphome.io) e il suo componente `opentherm`; l'adattatore di riferimento è l'*OpenTherm Adapter* di [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter), il cui circuito è usato anche dalla scheda adattatore di questo progetto.

Grazie agli sviluppatori e agli utenti di **[OTGateway](https://github.com/Laxilef/OTGateway)**: i loro anni di lavoro con caldaie vere, e l'[elenco di caldaie](https://github.com/Laxilef/OTGateway/wiki/Boilers) con le impostazioni che ognuna ha richiesto, sono la base della [compatibilità delle caldaie](docs/it/boilers.md) di CoperniTherm. Le sue opzioni mantengono i nomi e i significati di OTGateway, così gli utenti dei due progetti le riconoscono. Il codice è scritto da zero: OTGateway è distribuito con licenza GPL-3.0 e, per rispettarla, in CoperniTherm non è usata nessuna parte del suo codice.

OpenTherm è un marchio dell'OpenTherm Association; Ecowitt, Shelly e M5Stack sono marchi dei rispettivi proprietari. Il progetto non è affiliato a nessuno di loro.
