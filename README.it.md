# CoperniTherm – il termostato smart per ESPHome

[English](README.md) · **Italiano**

**Una Shelly o una piccola scheda ESP32 diventa un termostato completo, con la sua pagina web.** Funziona da solo, senza cloud, senza app e senza account, e anche insieme a Home Assistant, Node-RED ed Ecowitt.

**[▶ Installalo dal browser](https://iacot1.github.io/CoperniTherm/)** · [Scarica](https://github.com/IacoT1/CoperniTherm/releases/latest) · [Documentazione](#documentazione)

![CoperniTherm sul computer e sul telefono](docs/img/hero.png)

## Che cosa fa

<table>
<tr>
<td width="50%"><img src="docs/img/schedule.png" alt="Programma settimanale"></td>
<td><b>Una temperatura per ogni ora della settimana.</b><br>Spunti le ore, scrivi la temperatura, copi la giornata sulle altre.</td>
</tr>
<tr>
<td><b>Impara la tua casa.</b><br>Semplice acceso/spento, oppure un PID che trova da solo i suoi valori con l'auto-tune. Tre profili: pompa di calore, caldaia, personalizzato. Riscaldamento e raffrescamento.</td>
<td><img src="docs/img/pid.png" alt="PID e auto-tune"></td>
</tr>
<tr>
<td><img src="docs/img/zones.png" alt="Zone"></td>
<td><b>Un termostato per stanza, una sola caldaia.</b><br>Ogni stanza ha la sua temperatura e il suo programma. La caldaia funziona solo mentre una stanza chiede calore. <a href="docs/it/zones.md">Zone</a></td>
</tr>
<tr>
<td><b>Regola la fiamma, non solo l'interruttore.</b><br>Con OpenTherm una caldaia modulante scalda l'acqua solo quanto serve. È incluso un simulatore di caldaia, per vederlo al lavoro sulla scrivania. <a href="docs/it/opentherm.md">OpenTherm</a></td>
<td><img src="docs/img/opentherm.png" alt="Caldaia OpenTherm"></td>
</tr>
<tr>
<td><img src="docs/img/mqtt_server.png" alt="Server MQTT integrato"></td>
<td><b>Non serve un Raspberry.</b><br>Il server MQTT è dentro il termostato: vi si collegano le altre stanze e il gateway Ecowitt. <a href="docs/it/mqtt.md">MQTT</a></td>
</tr>
<tr>
<td><b>Una valvola su ogni termosifone.</b><br>Fino a 6 Shelly BLU TRV via Bluetooth, senza gateway: si aprono quanto serve alla stanza. <a href="docs/it/valves.md">Valvole dei termosifoni</a></td>
<td><img src="docs/img/valves.png" alt="Valvole dei termosifoni"></td>
</tr>
<tr>
<td><img src="hardware/sensor-base-wn31/docs/render.png" alt="Il sensore Ecowitt sulla sua base da tavolo"></td>
<td><b>Scalda la stanza in cui sei.</b><br>La temperatura arriva da un sensore Ecowitt senza fili, non da una scatola sul muro. Guardi un film in sala, poi porti il sensore in camera: CoperniTherm ti segue. <a href="hardware/sensor-base-wn31/">Base da tavolo</a></td>
</tr>
</table>

E poi: relè per valvole normalmente aperte o chiuse, backup delle impostazioni, aggiornamenti e log dalla pagina web, login. Se il sensore smette di rispondere, il riscaldamento si spegne. [Tutte le funzioni](docs/it/features.md)

![Le stesse pagine sul telefono](docs/img/phones.png)

## Scegli la scheda

| Scheda | Relè | Temperatura della stanza da |
|---|---|---|
| **Shelly 1 Gen3**, **Shelly 1 Gen4** | a bordo | Ecowitt, MQTT, oppure ENV III con la [scheda adattatore](hardware/opentherm-adapter-shelly1/) |
| **M5Stack AtomS3 Lite** | modulo esterno | ENV III sul suo connettore, Ecowitt, MQTT |
| **ESP32-S3-Zero** (Waveshare) | modulo esterno | ENV III, Ecowitt, MQTT |

*ENV III* è il sensore M5Stack di temperatura, umidità e pressione. *Ecowitt* è un qualsiasi gateway con i suoi sensori senza fili, uno per stanza.

<p>
<img src="docs/img/m5_env3.jpg" height="230" alt="M5Stack AtomS3 Lite con il sensore ENV III">
<img src="hardware/opentherm-adapter-shelly1/v2.0/docs/photo_shelly1g3_g4.jpg" height="230" alt="Shelly 1 Gen3 e Gen4 con la scheda adattatore">
<img src="hardware/opentherm-adapter-shelly1/v2.0/docs/photo_shelly1g4_env3.jpg" height="230" alt="Shelly 1 Gen4 con la scheda adattatore e il sensore ENV III">
</p>

*L'AtomS3 Lite con il suo sensore, e la [scheda adattatore](hardware/opentherm-adapter-shelly1/) per la Shelly: OpenTherm e un connettore per l'ENV III. Ci sono i file KiCad e tutto ciò che serve per ordinarla già montata.*

## Si parte in cinque minuti

![Dal cavo alla temperatura della stanza: tempi veri con un AtomS3 Lite](docs/img/install_it.jpg)

1. **Installa**: apri la [pagina di installazione](https://iacot1.github.io/CoperniTherm/), collega la scheda, premi il pulsante. Per la Shelly vedi [il suo header](docs/it/hardware.md#versione-shelly-1-gen3).
2. **WiFi**: scegli la tua rete dal browser, oppure dall'hotspot che il termostato apre.
3. **Apri la sua pagina**: in *Settings* scegli il sensore e le uscite.

Basta questo per guardarsi intorno, anche prima di collegare un relè o un sensore. Preferisci compilarlo da te? [Installazione e configurazione](docs/it/install.md)

## Documentazione

- **Usarlo**: [Installazione](docs/it/install.md) · [Funzioni](docs/it/features.md) · [Regolazione e programma](docs/it/control.md) · [Sorgenti di temperatura](docs/it/sensors.md) · [Zone](docs/it/zones.md) · [Valvole dei termosifoni](docs/it/valves.md) · [MQTT](docs/it/mqtt.md) · [Risoluzione problemi](docs/it/troubleshooting.md)
- **OpenTherm**: [Collega la tua caldaia](docs/it/try-your-boiler.md) · [Come funziona](docs/it/opentherm.md) · [Le caldaie e le loro opzioni](docs/it/boilers.md)
- **Costruirlo**: [Schede e collegamenti](docs/it/hardware.md) · [Scheda adattatore per la Shelly](hardware/opentherm-adapter-shelly1/) · [Sviluppo e test](docs/it/development.md)

Domande, foto della tua installazione, idee: [issue](https://github.com/IacoT1/CoperniTherm/issues) e la [discussione sul forum di Home Assistant](https://community.home-assistant.io/t/1037234).

## Il nome

Il proprietario del progetto considera l'intelligenza artificiale una *rivoluzione copernicana*, e voleva mostrare che può costruire macchine che funzionano, per scopi utili e pacifici. Nella storia c'è anche un fuoco: tra i suoi predecessori Copernico cita Filolao, che aveva tolto la Terra dal centro del cosmo e vi aveva messo un fuoco, che chiamava il focolare. Un termostato ha cura del fuoco al centro di una casa.

Sviluppato con l'AI (Claude).

## Licenza e riconoscimenti

Copyright (C) 2026 IacoT1. Codice e documentazione: [GNU GPL v3 o successive](LICENSE). Scheda adattatore e base da tavolo: [CERN-OHL-S v2](hardware/opentherm-adapter-shelly1/LICENSE).

Costruito su [ESPHome](https://esphome.io). Il circuito dell'adattatore è quello dell'*OpenTherm Adapter* di [Ihor Melnyk](https://ihormelnyk.com/opentherm_adapter). Nomi e significati delle opzioni per le caldaie, e l'[elenco delle caldaie](https://github.com/Laxilef/OTGateway/wiki/Boilers), vengono dagli anni di lavoro degli sviluppatori e degli utenti di **[OTGateway](https://github.com/Laxilef/OTGateway)**: grazie. Il suo codice (GPL-3.0) qui non è usato.

OpenTherm è un marchio dell'OpenTherm Association; Ecowitt, Shelly e M5Stack sono marchi dei rispettivi proprietari. Il progetto non è affiliato a nessuno di loro. Immagini dell'interfaccia con valori simulati.
