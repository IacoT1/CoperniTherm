# MQTT

[← CoperniTherm](../../README.it.md) · [English](../en/mqtt.md) · **Italiano**

Configurazione in *Settings → MQTT → MQTT broker*: abilitazione, indirizzo (anche `host:porta` o `mqtt://host`; vuoto con il [server MQTT integrato](#server-mqtt-integrato-multizona) acceso su questo termostato = 127.0.0.1), porta, utente, password (solo scrittura), sicurezza, verifica hostname, client ID, prefisso e nome dei topic, intervallo di pubblicazione. Le modifiche vengono applicate automaticamente dopo 2 s, senza riavvio.

Sicurezza:
- **None**: TCP in chiaro (porta 1883).
- **TLS (CA bundle)**: broker con certificato di una CA pubblica (Let's Encrypt, HiveMQ Cloud, …), porta 8883.
- **TLS (custom CA)**: incollare il certificato PEM della propria CA in `components/tstat/tstat_mqtt_ca.h` e ricompilare.
- **TLS (insecure)**: cifrato ma senza verifica del server.

Ogni topic ha la forma `<Topic prefix>/<Topic name>/…`; qui sotto `<base>` sta per `<Topic prefix>/<Topic name>` (visibile nella WebUI e nell'entità *MQTT active prefix*).

- ***Topic prefix***: la radice, a uno o più livelli (`casa`, `palazzo/interno1`). È **la stessa su tutti i termostati dello stesso impianto**: il [controllo a zone](zones.md#topic) si basa su questo. Vuoto = `copernitherm`; `/` = nessun prefisso.
- ***Topic name***: questo termostato, su un solo livello. Vuoto = nome del dispositivo, diverso su ogni termostato.

| *Topic prefix* | *Topic name* | Topic di stato |
|---|---|---|
| vuoto | vuoto | `copernitherm/smart-thermostat-a1b2c3/state` |
| `palazzo/interno1` | vuoto | `palazzo/interno1/smart-thermostat-a1b2c3/state` |
| `casa` | `caldaia` | `casa/caldaia/state` |

**Aggiornando dalla v1.13.5 o precedenti** i topic non cambiano. Allora una sola impostazione conteneva prefisso e nome, e vuota significava `thermostat/<nome-dispositivo>`: al primo avvio l'aggiornamento la divide, per esempio `casa/caldaia` in `casa` e `caldaia`, oppure scrive `thermostat` se l'MQTT era in uso con il prefisso vuoto. Per passare al nuovo default, svuotare *Topic prefix* e cambiare i topic in Node-RED e negli altri dispositivi; per ciò che i vecchi topic hanno lasciato sul broker vedi [Messaggi retained](#messaggi-retained).

**Tutti i payload pubblicati sono oggetti JSON** (in Node-RED basta un nodo *json*, oppure *Output: a parsed JSON object* nel nodo *mqtt in*). I topic a valore singolo usano la stessa chiave e lo stesso tipo del campo corrispondente in `<base>/state`.

| Topic | Payload (esempio) |
|---|---|
| `<base>/status` | `{"status":"online"}` / `{"status":"offline"}` (last will) |
| `<base>/state` | tutti i valori live: `{"temperature":21.43,"humidity":45.2,"pressure":1013.2,"setpoint":21.0,"enabled":true,"mode":"heat","algorithm":"pid","relay":"ON","relay_output":"OFF","demand":"ON","profile":"heat_pump","output":"mqtt","relay_enabled":false,"opentherm_enabled":false,"trv_enabled":false,"status":"heating",...}` |
| `<base>/config` | tutti i parametri (password esclusa) |
| `<base>/temperature` | `{"temperature":21.43}` (`null` se non disponibile) |
| `<base>/humidity` | `{"humidity":45.2}` |
| `<base>/pressure` | `{"pressure":1017.9,"pressure_sea_level":true,"pressure_source":"ecowitt_relative"}` (hPa; sorgente: `local_absolute`, `local_sea_level`, `mqtt`, `mqtt_sea_level`, `ecowitt_relative`, `ecowitt_absolute`) |
| `<base>/setpoint` | `{"setpoint":21.0}` |
| `<base>/relay` | `{"relay":"ON"}`: richiesta di riscaldamento / raffreddamento, sempre pubblicata, vedi [Uscite](control.md#uscite) |
| `<base>/profile` | `{"profile":"heat_pump","output":"mqtt","relay_enabled":false,"opentherm_enabled":false,"trv_enabled":false}` (`heat_pump` / `boiler` / `custom`) |
| `<base>/opentherm` | `{"opentherm":"ok","flow_setpoint":44.5,"boiler_temperature":43.8,"boiler_return":35.2,"boiler_modulation":37,"boiler_flame":true,"boiler_fault":false}`, vedi [OpenTherm](opentherm.md#opentherm-caldaie-modulanti) |
| `<base>/enabled` | `{"enabled":true}` |
| `<base>/mode` | `{"mode":"heat"}` |
| `<base>/algorithm` | `{"algorithm":"pid"}` |
| `<base>/status_text` | `{"status":"heating","status_text":"Heating"}` |
| `<base>/source` | `{"source":"ecowitt","source_selected":"ecowitt","fallback":false}` (`sht3x` / `mqtt` / `ecowitt`) |
| `<base>/fault` | `{"fault":false}` |
| `<base>/pid_output` | `{"pid_output":35.2}` |
| `<base>/schedule` | programma settimanale: `{"monday":"17.0,17.0,…,20.0",…,"sunday":"…"}` (24 valori per giorno, ore 00…23) |
| `<base>/zone` | richiesta di calore di una stanza, ogni 30 s e a ogni cambiamento; solo con *Heat request to boiler* acceso. Vedi [Controllo a zone](zones.md#il-messaggio-di-una-zona) |
| `<base>/event` | eventi: `{"event":"relay","state":"ON","relay_output":"OFF","demand":"ON","output":"mqtt","profile":"heat_pump",...}` (`state` = richiesta), risultati auto-tune, protezione termica (Shelly), conferme `{"event":"set","key":"setpoint","ok":true}` |
| `<base>/set/<chiave>` oppure `<base>/<chiave>/set` | scrittura di un parametro: `21.5`, `"heat"`, `{"setpoint":21.5}` o `{"value":21.5}` |
| `<base>/set` | più parametri in un oggetto JSON |

`<base>/state`, `<base>/status` e i topic singoli (`/relay`, `/temperature`, `/setpoint`, …) si pubblicano **a ogni cambiamento** e si ripetono tutti al *Publish interval* (default 30 s); `/config` e `/schedule` a ogni cambiamento. Alla connessione al broker e con il comando `refresh` si ripubblica tutto. Un termostato muto da più dell'intervallo non sta funzionando: il suo messaggio `offline` arriva solo a chi era collegato in quel momento.

Le variazioni ravvicinate (ad esempio + / − premuti più volte o il quadrante trascinato) danno **una sola** pubblicazione, 1,5 s dopo l'ultima modifica; il relè invece si pubblica nell'istante in cui scatta. I messaggi partono subito e nell'ordine in cui sono generati, da un task dedicato. Se un topic di stato cambia di nuovo mentre il messaggio precedente è ancora in attesa, ad esempio con la rete lenta, viene inviato solo il valore più recente: su `<base>/relay` non arriva mai uno stato vecchio dopo quello nuovo. Gli eventi (`/event`) si inviano tutti, uno per uno. `<base>/relay` e `<base>/event` usano **QoS 1** (consegna confermata dal broker), lo stato online/offline pure; gli altri topic QoS 0. I topic di stato (`<base>/mode`, `<base>/relay`, …) sono **solo in lettura**: per i comandi si usa sempre `/set`, e ogni comando riceve una conferma su `<base>/event` (`"ok":true` oppure `false`).

Chiavi accettate da `set`: `setpoint`, `setpoint_max`, `enabled`, `mode` (heat/cool), `profile` (heat_pump/boiler/custom), `relay_enabled`, `opentherm_enabled`, `trv_enabled` (true/false), `relay_threshold` (0–100 %), `output` (relay/mqtt/both/opentherm: i due interruttori in una parola), `flow_min`, `flow_max` (°C, OpenTherm), `ot_disabling_action` (disable_and_zero/zero_setpoint/disable), `ot_immergas_fix`, `ot_summer_winter_mode`, `ot_heating_state_as_summer_winter`, `ot_dhw_blocking`, `ot_ch2_always_enabled`, `ot_duplicate_heating_to_ch2`, `ot_sync_max_temp` (true/false), `ot_member_id`, `ot_master_flags` (0–255), `ot_max_modulation` (0–100, compatibilità OpenTherm), `algorithm` (hysteresis/pid), `hysteresis`, `kp`, `ki`, `kd`, `pid_cycle_time`, `min_on_time`, `min_off_time`, `autotune` (start/stop), `autotune_rule`, `autotune_noise_band`, `autotune_max_rise`, `autotune_max_fall` (ore, 1–24), `autotune_cycles` (1–5), `sensor_source` (sht3x/mqtt/ecowitt), `sensor_topic`, `ecowitt_topic`, `ecowitt_sensor` (gateway/ch1…ch8/outdoor/tf_ch1…tf_ch8), `ecowitt_pressure` (relative/absolute), `ecowitt_http` (true/false), `ecowitt_http_port`, `sensor_timeout`, `sht_temp_offset`, `sht_hum_offset`, `mqtt_temp_offset`, `mqtt_hum_offset` (valgono anche per Ecowitt), `altitude` (m), `sea_level_local`, `sea_level_mqtt` (true/false), `publish_interval`, `status_led` (true/false, anche sulla Shelly), `input_mode` (solo Shelly: disabled/switch/button), `mqtt_enabled`, `mqtt_broker`, `mqtt_port`, `mqtt_username`, `mqtt_password`, `mqtt_client_id`, `topic_prefix`, `topic_name`, `mqtt_security` (none/tls_bundle/tls_ca/tls_insecure), `mqtt_verify_hostname`, `mqtt_server` (true/false), `mqtt_server_port`, `mqtt_server_username`, `mqtt_server_password`, `relay_inverted` (true/false), `zone_request`, `zone_control`, `zone_own_room` (true/false), `zone_name`, `zone_valve_time` (s), `setpoint_mode` (manual/schedule), `ntp_server`, `timezone`, `schedule_monday` … `schedule_sunday` (anche `schedule_mon` … `schedule_sun`: 24 valori separati da virgole), `refresh`, `restart`, `factory_reset` (valore `CONFIRM`). Lo stato contiene anche `setpoint_mode`, `schedule_setpoint`, `schedule_override`, `zone_control`, `zones` e `zones_calling` (zone in elenco e zone che chiedono calore). Con le [valvole dei termosifoni](valves.md) contiene anche `valves`, un oggetto per valvola: `{"name":"Window","address":"9C:64:A1:C0:3E:08","position":42,"battery":100,"temperature":24.8,"rssi":-54,"state":"ok"}`; `temperature` è misurata vicino al termosifone, `state` è `ok`, `move`, `cal`, `wait`, `lost` (non raggiungibile), `self` (la valvola si regola da sola) o `forget`.

```bash
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/set/setpoint -m '{"setpoint":21.5}'
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/mode/set -m '{"mode":"cool"}'
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/set -m '{"mode":"cool","algorithm":"pid"}'
# sensore esterno (topic impostato in "MQTT sensor topic")
mosquitto_pub -t casa/soggiorno/sensore -m '{"temperature": 21.37, "humidity": 48.2, "pressure": 1012.8}'
# programma del lunedì e modo Schedule
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/set -m '{"schedule_monday":"17,17,17,17,17,17,20,20,20,19,19,19,19,19,19,19,20.5,20.5,20.5,20.5,20.5,20.5,20,17","setpoint_mode":"schedule"}'
# Ecowitt: sensore esterno CH1, pressione relativa
mosquitto_pub -t copernitherm/smart-thermostat-a1b2c3/set -m '{"sensor_source":"ecowitt","ecowitt_topic":"ecowitt/gw3000","ecowitt_sensor":"ch1","ecowitt_pressure":"relative"}'
```

## Messaggi retained

CoperniTherm non li usa: un client che si collega riceve ogni valore entro il *Publish interval*. Fino alla v1.14.0 i topic di stato potevano essere retained, quindi un broker può conservare ancora valori vecchi. A ogni connessione il termostato li cerca **solo sui propri topic**, i 18 da `status` a `schedule` della tabella qui sopra, sotto la sua `<base>` e senza wildcard, e li cancella. I topic di altri dispositivi e i comandi non vengono toccati. Chi è collegato in quel momento riceve una volta un payload vuoto su quei topic, poi di nuovo tutti i valori.

Ciò che un termostato ha lasciato sotto un prefisso o un nome non più in uso va cancellato a mano, per esempio:

```bash
mosquitto_sub -h <broker> -t 'thermostat/<nome-dispositivo>/#' --retained-only --remove-retained -W 3
```

## Server MQTT integrato (multizona)

Molte case non hanno un broker MQTT, e aggiungere un Raspberry con Mosquitto solo per i termostati è una complicazione che nessuno vuole. Per questo il firmware contiene un piccolo **broker MQTT**: si accende su **un solo** termostato (*Settings → MQTT → MQTT server*), e tutti gli altri dispositivi si collegano a lui.

```
gateway Ecowitt ──MQTT──►  termostato A (MQTT server + client 127.0.0.1)
                              ▲            ▲
                termostato B ─┘            └─ termostato C … (fino a 32 client in tutto)
```

Configurazione:

1. **Termostato con il server**: *MQTT server* acceso, porta (default 1883), utente e password facoltativi (vuoti = accesso anonimo). In *MQTT broker*: *MQTT enabled* acceso e **indirizzo vuoto**: il termostato si collega a sé stesso (127.0.0.1), con la porta e le credenziali del server. Funziona anche scrivendo `127.0.0.1` o `localhost`.
2. **Altri termostati**: *MQTT broker* = IP del termostato con il server, stessa porta, utente e password del server se impostati. Ognuno ha il suo nome nei topic, quindi non si pestano i piedi.
3. **Gateway Ecowitt con MQTT** (GW1200, GW2000, GW3000 con firmware recente): nella sezione MQTT del gateway host = IP del termostato con il server, porta, topic (es. `ecowitt/gw3000`), intervallo più breve del *Remote sensor timeout*. Su tutti i termostati: sorgente **Ecowitt**, lo stesso *Ecowitt topic*, e ognuno il suo sensore (CH1…CH8). Se una sola caldaia serve tutte le stanze, vedi [Controllo a zone](zones.md).
4. **Gateway senza MQTT** (GW1000, GW1100): upload *Customized* HTTP verso il termostato con il server, come descritto in [Ecowitt](sensors.md#ecowitt). Il termostato usa i dati e li **ripubblica** sul broker sull'*Ecowitt topic* (con le wildcard sostituite da `http`: `ecowitt/#` → `ecowitt/http`), così arrivano anche agli altri termostati.

![Scheda MQTT server](../img/mqtt_server.png)

La WebUI mostra nella scheda *MQTT server* lo stato, l'elenco dei client collegati (entità *MQTT server status* e *MQTT server clients*) e i valori da impostare negli altri dispositivi. Anche Node-RED, Home Assistant o MQTT Explorer possono collegarsi al server.

Da sapere:

- **Indirizzo fisso**: gli altri termostati e il gateway trovano il server tramite il suo IP. Nel router va fatta una **prenotazione DHCP** per il termostato con il server, una volta sola in fase di installazione.
- **Un solo punto centrale**: se il termostato con il server si spegne o si riavvia, gli altri perdono i dati Ecowitt. Dopo il *Remote sensor timeout* fanno quello che fanno sempre: i termostati con un ENV III passano al sensore locale, gli altri tengono il relè spento (sensore in errore). Quando il server torna, tutti si ricollegano da soli. Conviene mettere il server sul termostato con l'alimentazione più sicura.
- **Client**: fino a 32 (`mqtt_server_max_clients` sotto `tstat:` nello YAML, da 1 a 32); il successivo riceve il rifiuto "server unavailable". Un client che si ricollega con lo stesso client ID prende il posto della connessione vecchia.
- **Memoria**: un client collegato occupa circa 1 KB di RAM. Con meno di 40 KB liberi il server non accetta nuovi client, e la scheda *MQTT server* lo segnala; con meno di 28 KB invia i messaggi più lentamente e scollega i client che non li leggono. *Settings → System* mostra la memoria libera, adesso e nel momento peggiore dall'avvio.
- **Protocollo**: MQTT 3.1, 3.1.1 e 5; wildcard `+` e `#`, last will, keepalive controllato (connessione chiusa e last will inviato dopo 1,5 volte il keepalive senza traffico). I messaggi vengono consegnati con **QoS 0**; le pubblicazioni QoS 1 e 2 vengono accettate e confermate. Sessioni persistenti (clean session = 0): il server ricorda le iscrizioni, non i messaggi. Non ci sono TLS, sottoscrizioni condivise né topic alias (MQTT 5).
- **Niente messaggi retained**: il flag retain viene ignorato e il messaggio va solo ai client collegati in quel momento, così nessuno può riempire la memoria del termostato con messaggi da conservare. Chi si collega dopo riceve ogni valore alla sua prossima pubblicazione. I dispositivi che hanno bisogno dei retained, come quelli con la discovery MQTT di Home Assistant, richiedono un broker normale (Mosquitto).
- **Limiti per client**: 32 iscrizioni e 6 KB per contenerle, pacchetti da 10 KB, client ID di 256 caratteri. Un client che non legge le risposte alle sue richieste non viene più letto a sua volta, finché non lo fa.
- **Client lenti**: se un client non legge i suoi messaggi, il server rallenta chi pubblica, invece di accumulare in memoria. Se dopo 8 s la coda di quel client non si è mossa, lo disconnette.
- **Sicurezza**: il server ascolta su tutta la rete locale. Senza utente chiunque sia nella LAN può leggere e inviare comandi ai termostati, come già succede con la WebUI senza password. Con utente e password ogni client deve autenticarsi.
- Cambiando porta, utente o password il server si riavvia e chiude tutte le connessioni, che si ristabiliscono da sole in pochi secondi.
