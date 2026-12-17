# Regolazione

[← CoperniTherm](../../README.it.md) · [English](../en/control.md) · **Italiano**

Il programma settimanale, la logica di controllo, i profili di regolazione e il relè invertito.

## Programma settimanale

*Settings → Schedule and clock → Setpoint mode*:
- **Manual**: il setpoint si imposta a mano (quadrante, Home Assistant, MQTT);
- **Schedule**: il setpoint segue il programma della pagina **Schedule**. Una modifica a mano vale fino al prossimo cambio di valore del programma (la Home mostra *Override … until …*), poi riprende il programma.

![Pagina Schedule](../img/schedule.png)

Pagina **Schedule**: le frecce in alto scelgono il giorno (si parte da oggi); si spuntano le ore, si scrive la temperatura e si preme **OK**, che la carica su tutte le ore spuntate. *All* / *None* spuntano o tolgono tutte le ore; *Copy this day to* copia il giorno su lun–ven, sabato e domenica, tutti i giorni o un giorno singolo. La *Week overview* mostra la settimana a colori; un clic su una riga apre quel giorno. Ogni ora vale da hh:00 a hh:59; i valori sono limitati all'intervallo del setpoint (5–35 °C). Programma iniziale: 17 °C di notte, 20 °C dalle 06 (sabato e domenica dalle 07) alle 23.

L'ora serve per seguire il programma:
- **NTP server**: `pool.ntp.org` di default; meglio il router di casa se fa da server NTP (es. OPNsense);
- **Time zone**: stringa POSIX con le regole dell'ora legale; per l'Italia `CET-1CEST,M3.5.0,M10.5.0/3` (default, modificabile anche in `substitutions: default_time_zone`);
- senza NTP, l'ora arriva dal campo `dateutc` che il gateway Ecowitt invia a ogni trasmissione (HTTP o MQTT).

Finché l'ora non è nota il setpoint resta quello impostato (*Clock not synchronized*). Durante l'auto-tune PID il programma è sospeso, perché un cambio di setpoint interromperebbe la prova; alla fine riprende. Entità per Home Assistant: *Setpoint mode*, *Schedule status*, *Schedule setpoint*, *Schedule Monday … Sunday* (testo di 24 valori, ore 00…23), *Time status*, *Device time*.

## Logica di controllo

- **Isteresi** (banda totale H centrata sul setpoint): in riscaldamento relè ON a `setpoint − H/2`, OFF a `setpoint + H/2`; in raffreddamento il contrario.
- **PID**: uscita 0–100 % applicata come frazione del *PID cycle time* (default 10 min). Unità come il PID climate di ESPHome: Kp [1/°C], Ki [1/(°C·s)], Kd [s/°C]. Derivata sulla misura con filtro, anti-windup.
- **Auto-tune**: dalla pagina Settings → *Start auto-tune*. Il relè viene commutato attorno al setpoint corrente finché l'oscillazione è stabile, poi Kp/Ki/Kd vengono salvati e l'algoritmo passa a PID. Su un ambiente tipico richiede alcune ore; si interrompe se cambiano setpoint, modalità o profilo, se il termostato viene spento o in caso di guasto sensori.
  Opzioni (Settings → PID → *Auto-tune*, entità *Autotune …* in Home Assistant):
  - *Measured cycles* (1–5, predefinito 3): cicli di oscillazione mediati per il risultato; prima ne viene eseguito uno in più, che serve a stabilizzare e viene scartato. Più cicli danno un risultato più preciso ma una prova più lunga. Se l'oscillazione resta irregolare, il risultato viene accettato comunque dopo 2 × cicli + 4 cicli.
  - *Max rise time* / *Max fall time* (1–24 h, predefinito 4 h): attesa massima perché la temperatura salga sopra setpoint + banda (in riscaldamento: relè ON) o scenda sotto setpoint − banda (relè OFF). Se un limite viene superato la prova fallisce e il messaggio indica quale. Non c'è un limite complessivo: la durata è data dai cicli e dai tempi reali del sistema. Gli impianti molto lenti (accumulo, pannelli radianti, case ben isolate) richiedono limiti più lunghi; meglio aumentare un po' la banda piuttosto che usare 1 solo ciclo.
  - Se la temperatura non supera mai setpoint ± banda di più di un passo del sensore (tipico con letture a passi di 0,1 °C), il risultato termina con *Amplitude = noise band*: l'ampiezza misurata è la banda stessa, Ku risulta troppo basso e i guadagni sono prudenti. Un sensore a passi più fini (ENV III) dà una misura reale.
- **Minimum on / off time** (default 60 s): protezione dai cicli brevi (caldaie, compressori). Si applica anche al primo avvio; non trattiene il relè in caso di guasto. Con il PID un impulso più breve del minimo ON viene saltato e una pausa più breve del minimo OFF lascia il relè acceso, quindi l'uscita utilizzabile va da *minimo ON / ciclo* a *1 − minimo OFF / ciclo* (Settings → PID → *Usable output*). Il ciclo dovrebbe essere almeno tre volte *minimo ON + minimo OFF*: con 5 + 5 min in un ciclo di 10 min il PID può dare solo 0, 50 o 100 %, e la pagina mostra un avviso.
- **Fail-safe**: senza temperatura valida (né dalla sorgente remota né dall'ENV III) il relè e l'uscita MQTT sono OFF, il LED è viola e l'entità *Sensor fault* è attiva. Il relè è OFF anche durante OTA, reset e, sulla Shelly, in protezione termica.

## Profili di regolazione

Lo stesso termostato può comandare sorgenti molto diverse, ad esempio una pompa di calore via MQTT e una caldaia con il relè. *Settings → Thermostat → Control profile* (entità *Control profile*, chiave MQTT `profile`) sceglie fra tre profili; ognuno conserva:

- algoritmo, isteresi, minimi ON/OFF;
- Kp, Ki, Kd e ciclo PID;
- opzioni dell'auto-tune (regola, banda, cicli, attese massime);
- **uscita** (*Output*): **Relay** (solo il contatto del relè), **MQTT** (solo il topic `<base>/relay`, il relè resta aperto), **Relay + MQTT** oppure **OpenTherm** (temperatura di mandata a una caldaia modulante, il relè resta aperto; vedi [OpenTherm](opentherm.md#opentherm-caldaie-modulanti)).

I campi della WebUI e le entità di Home Assistant mostrano sempre il profilo attivo. Scegliendo un profilo se ne caricano i valori; ogni modifica, compreso il risultato dell'auto-tune, viene salvata nel profilo attivo. Il cambio di profilo azzera il PID e interrompe un auto-tune in corso. Setpoint, programma settimanale, sorgente di temperatura e tutto il resto sono comuni ai tre profili. Per preparare un profilo senza comandare l'impianto, sceglierlo con il termostato spento.

Valori di fabbrica:

| | Heat pump | Boiler | Custom |
|---|---|---|---|
| Uscita | MQTT | Relay | Relay + MQTT |
| Algoritmo, isteresi | isteresi 0,3 °C | isteresi 0,5 °C | isteresi 0,5 °C |
| Minimi ON / OFF | 15 min / 15 min | 60 s / 60 s | 60 s / 60 s |
| Ciclo PID | 60 min | 10 min | 10 min |
| Auto-tune | 2 cicli, attese 8 h / 8 h | 3 cicli, attese 4 h / 4 h | 3 cicli, attese 4 h / 4 h |

Kp 0,5 / Ki 0,0005 / Kd 0 e regola Tyreus-Luyben con banda 0,2 °C per tutti. **Dopo l'aggiornamento da una versione precedente** il profilo attivo è *Custom*, con le impostazioni già presenti e l'uscita relè + MQTT: il termostato funziona esattamente come prima, finché non si sceglie un altro profilo.

Con l'uscita *Relay* il topic `<base>/relay` resta `OFF`: il campo `relay` (topic, `state` ed evento) indica sempre l'uscita MQTT, cioè il comando per Node-RED. In `<base>/state` ci sono anche `relay_output` (contatto del relè), `demand` (richiesta del regolatore, qualunque sia l'uscita), `profile` e `output`; `<base>/profile` li pubblica a ogni cambio. In Home Assistant *Relay* è il contatto, *Output active* la richiesta del regolatore.

Da Node-RED basta `{"profile":"boiler"}` su `<base>/set`. In un messaggio con più chiavi `profile` e `setpoint_max` vengono applicati per primi: gli altri valori dello stesso messaggio finiscono quindi nel profilo indicato, ad esempio `{"profile":"heat_pump","hysteresis":0.4}`.

Con più stanze e una sola caldaia, l'uscita del termostato della caldaia può seguire le richieste degli altri: vedi [Controllo a zone](zones.md).

## Relè invertito

*Settings → Thermostat → Inverted relay* (entità *Relay inverted*, chiave MQTT `relay_inverted`) inverte la logica del contatto:

- **spento** (default): il contatto si chiude quando c'è la richiesta di riscaldamento / raffreddamento;
- **acceso**: il contatto si apre sulla richiesta e resta chiuso senza richiesta. Serve per le valvole di zona **normalmente aperte** (si chiudono quando sono alimentate) o per un cablaggio sul contatto normalmente chiuso.

L'impostazione vale per tutti i profili e per ogni spegnimento del firmware: guasto del sensore, avvio, aggiornamento OTA e riavvio lasciano l'uscita nello stato "nessuna richiesta" (con il relè invertito, bobina alimentata). Solo la mancanza di corrente diseccita sempre il relè; sulla Shelly anche la protezione termica rilascia comunque la bobina. *Relay*, *Output active*, il topic `relay` e la WebUI indicano sempre la **richiesta**, non la posizione del contatto. La sostituzione `relay_inverted` nello YAML è un'altra cosa: serve per i moduli relè attivi bassi e si sceglie in compilazione; le due inversioni si sommano.

**Setpoint maximum** (*Settings → Thermostat*, chiave `setpoint_max`, predefinito 35 °C, fino a 90 °C) è il limite superiore del setpoint e del programma settimanale: i valori del programma più alti vengono limitati. Alzandolo, il termostato può regolare una temperatura dell'acqua, ad esempio quella di un accumulo letta da MQTT. In casa si possono usare più termostati, ognuno con la sua sorgente e il suo profilo; il modo *Cooling* accende l'uscita sopra il setpoint, utile ad esempio per un circolatore che deve partire quando l'acqua è calda.
