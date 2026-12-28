# Sorgenti di temperatura

[← CoperniTherm](../../README.it.md) · [English](../en/sensors.md) · **Italiano**

La pressione atmosferica e il gateway Ecowitt come sorgente di temperatura.

## Pressione atmosferica

Il QMP6988 misura la pressione **assoluta**, cioè quella reale alla quota di installazione. I bollettini meteo e molte stazioni (ad esempio il valore relativo dell'Ecowitt) indicano invece la pressione **ridotta al livello del mare**, più alta di circa 1 hPa ogni 8 m di quota. Per avere valori confrontabili:

1. impostare *Altitude* con la quota dell'installazione;
2. attivare *Sea-level pressure: ENV III* per ridurre la pressione del sensore locale;
3. attivare *Sea-level pressure: MQTT JSON* solo se il sensore esterno invia la pressione assoluta, lasciandolo spento se invia già quella al livello del mare.

Con la sorgente **Ecowitt** la riduzione non serve: il gateway invia entrambi i valori e si sceglie con *Ecowitt pressure* quale usare (*Relative* = `baromrelin`, già al livello del mare secondo la calibrazione del gateway; *Absolute* = `baromabsin`).

Il valore in uso e la sua provenienza sono indicati nel riquadro *Pressure* della Home e in *Settings → Sensor → Live readings → Pressure in use* (entità *Pressure source*: ad esempio `Ecowitt, relative`, `MQTT, sea level (639 m)`, `ENV III, absolute`). Con un interruttore *Sea-level* acceso ma *Altitude* = 0 m la riduzione non cambia nulla: la WebUI lo segnala e *Pressure source* riporta `altitude 0 m: not reduced`. Se la sorgente remota non invia la pressione, si usa quella dell'ENV III, con il suo interruttore *Sea-level pressure: ENV III*. Il cambio *Relative / Absolute* dell'Ecowitt ha effetto subito, senza aspettare il messaggio successivo del gateway.

La riduzione usa l'atmosfera standard internazionale: p₀ = p · (1 − 0,0065·h / 288,15)^−5,25588. Dipende solo dalla quota, non dalla temperatura misurata, che in un termostato è quella interna. I valori diretti dei sensori (*Live readings*, entità *QMP6988 pressure* e *MQTT sensor pressure*) restano sempre quelli misurati, senza correzioni.

## Ecowitt

Il gateway invia i dati con il protocollo *Ecowitt* della sezione **Customized**: **non JSON**, ma una stringa `chiave=valore&chiave=valore…` in unità imperiali, via HTTP POST oppure, sui modelli recenti, su MQTT. Esempio (GW3000):

```
stationtype=GW3000A_V1.2.5&…&tempinf=74.66&humidityin=52&baromrelin=30.059&baromabsin=27.850&…&temp1f=45.86&humidity1=69&…&model=GW3000A&interval=0
```

Configurazione nel termostato (*Settings → Sensor*):
1. *Temperature source* = **Ecowitt**;
2. *Ecowitt temperature sensor*: **Gateway** (`tempinf`/`humidityin`, sensore interno del gateway), **External CH1…CH8** (`temp1f`…`temp8f` / `humidity1`…`humidity8`, sensori WN31/WH31), **Outdoor array** (`tempf`/`humidity`, stazione esterna), **WN34 CH1…CH8** (`tf_ch1`…`tf_ch8`, sonde di sola temperatura, per esempio sul tubo di mandata o in un accumulo; senza umidità);
3. *Ecowitt pressure*: **Relative** (`baromrelin`) o **Absolute** (`baromabsin`);
4. come arrivano i dati, a scelta:
   - **HTTP, senza broker** (consigliato se non si ha già MQTT): *HTTP receiver* acceso (default) e *HTTP port* (default 8080; la porta 80 è della WebUI). Nella WebUI del gateway, *Weather Services → Customized* (nell'app WS View: *DIY Upload Servers → Customized*): **Enable**, *Protocol Type Same As* **Ecowitt**, *Server IP / Hostname* = IP del termostato, *Path* qualsiasi (es. `/data/report/`), *Port* = la porta del termostato, *Upload Interval* più breve del *Remote sensor timeout* (es. 60 s con il timeout di default di 120 s). La WebUI del termostato mostra questi valori pronti da copiare e lo stato del ricevitore (entità *Ecowitt HTTP status*). Aprendo `http://<IP termostato>:8080/` dal browser si vede una piccola pagina JSON con il numero di messaggi ricevuti;
   - **MQTT**: *Ecowitt topic* = topic impostato nelle impostazioni MQTT del gateway (wildcard `+` e `#` ammesse).

   Sul GW3000 (e sugli altri modelli recenti) HTTP Ecowitt, Wunderground e MQTT sono alternative della **stessa** sezione *Customized*: il gateway usa l'una **oppure** l'altra. Lo stesso slot è usato anche dall'integrazione Ecowitt di Home Assistant. Con più termostati che devono leggere lo stesso gateway serve quindi MQTT (un solo invio, tanti lettori); con un solo termostato basta HTTP. Se in casa non c'è un broker, lo fa uno dei termostati: vedi [Server MQTT integrato](mqtt.md#server-mqtt-integrato-multizona), che inoltra agli altri anche i dati dei gateway che inviano solo in HTTP.

L'*Upload Interval* del gateway deve essere più breve del *Remote sensor timeout* (default 120 s), altrimenti tra un invio e l'altro i dati risultano scaduti.

Un WN31/WH31 sul tavolo misura la stanza in cui sei e viene con te quando cambi stanza: una base da stampare in 3D è in [`hardware/sensor-base-wn31`](../../hardware/sensor-base-wn31/).

Conversioni: °C = (°F − 32) · 5/9; hPa = inHg · 33,8639 (la pressione Ecowitt è in **pollici di mercurio**, non in mmHg: 30,059 inHg = 1017,9 hPa). Con il payload d'esempio: gateway 23,70 °C, CH1 7,70 °C, relativa 1017,9 hPa, assoluta 943,1 hPa (la differenza corrisponde a circa 640 m di quota). I valori ricevuti sono visibili in *Live readings* e nelle entità diagnostiche *Ecowitt temperature / humidity / pressure*. Il canale scelto deve essere presente nel messaggio: se manca (sensore non associato o batteria scarica) il dato viene considerato assente e scatta il timeout; nel log compare un avviso ogni 5 minuti.

Il formato è comune a tutti i gateway e le console: è il protocollo Ecowitt, con le stesse chiavi e le stesse unità su ogni modello. Cambiano solo i campi presenti (sensori associati, `PASSKEY` all'inizio su alcuni firmware, campi diagnostici come `heap` o `runtime`), che vengono ignorati. L'MQTT **nativo** però non c'è su tutti i modelli: è presente sui gateway recenti (GW1200, GW2000, GW3000) con firmware aggiornato. I modelli più vecchi (es. GW1000, GW1100) possono inviare solo in HTTP, che il termostato ora riceve direttamente. Il parser accetta anche topic con payload JSON sullo stesso topic del sensore MQTT, quindi le due sorgenti possono convivere.
