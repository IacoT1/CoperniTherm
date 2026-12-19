# OpenTherm (caldaie modulanti)

[← CoperniTherm](../../README.it.md) · [English](../en/opentherm.md) · **Italiano**

**OpenTherm** è un protocollo standard, gestito dall'OpenTherm Association e **indipendente dalla marca**: termostato (master) e caldaia (slave) si scambiano un messaggio circa ogni secondo su **due fili senza polarità**, gli stessi che alimentano il lato caldaia dell'adattatore. Con il relè la caldaia può solo accendersi e spegnersi, alla temperatura di mandata impostata sulla caldaia; con OpenTherm il termostato le chiede **la temperatura di mandata** che serve in quel momento e la caldaia modula la fiamma. Il risultato: meno accensioni, acqua più fredda in mandata e, con le caldaie a condensazione, un rendimento migliore. Per un impianto ON/OFF (pompa di calore con contatto, valvole di zona, caldaie senza OpenTherm) resta il relè.

**Compatibilità**: la caldaia deve avere l'interfaccia OpenTherm (morsetti indicati come *OT* o *OpenTherm* sul manuale). Non tutte le caldaie modulanti la hanno: diverse marche usano un bus proprio, ad esempio molti modelli Ariston, Chaffoteaux ed Elco (BridgeNet / BUS), Vaillant (eBUS), Bosch, Buderus e Junkers (EMS); con queste OpenTherm non funziona, oppure serve un'interfaccia OpenTherm venduta dalla casa. I messaggi di base (temperatura di mandata, abilitazione del riscaldamento, stato, fiamma, guasto) sono obbligatori per tutte le caldaie OpenTherm; le letture facoltative (temperatura di ritorno, modulazione) su alcune caldaie mancano e i campi relativi restano vuoti.

## Adattatore e collegamenti

Serve un adattatore OpenTherm, ad esempio l'*OpenTherm Adapter* di Ihor Melnyk (due optoisolatori PC817: il lato caldaia è alimentato dalla linea OpenTherm, il lato termostato dai 3,3 V della scheda) o un modello compatibile.

Per la **Shelly 1 Gen3 e Gen4** questo progetto ha una propria scheda adattatore con lo stesso circuito (v1.0 34 × 28,5 mm, v2.0 36,5 × 32 mm): si innesta direttamente sull'header a 7 pin e ha un morsetto a vite per i due fili OpenTherm. File KiCad, Gerber e file per un ordine già montato da JLCPCB sono in [`hardware/opentherm-adapter-shelly1`](../../hardware/opentherm-adapter-shelly1/). Entrambe le versioni funzionano al banco e non sono ancora state provate con una caldaia reale; la versione 2.0 aggiunge un connettore Grove per l'ENV III e altri moduli I²C.

| Adattatore | Termostato |
|---|---|
| VCC | 3,3 V |
| GND | GND |
| IN | uscita OpenTherm (`opentherm_out_pin`) |
| OUT | ingresso OpenTherm (`opentherm_in_pin`) |
| OT (2 fili) | morsetti OpenTherm della caldaia, polarità indifferente |

I collegamenti sono **incrociati**: OUT dell'adattatore all'ingresso del termostato, IN all'uscita. I pin di ogni scheda sono nella tabella dei [collegamenti](install.md#collegamenti-modificabili-in-substitutions); sulla Shelly sono i pin 1 (uscita), 3 (ingresso), 4 (3,3 V) e 7 (GND) dell'header.

**Sicurezza**:
- i morsetti OpenTherm della caldaia sono a bassa tensione, ma su alcune caldaie (soprattutto vecchie) il morsetto del termostato ambiente è a 230 V: collegare l'adattatore **solo** ai morsetti OpenTherm indicati dal manuale;
- **Shelly**: con l'alimentazione in alternata l'header è alla tensione di rete (vedi [Versione Shelly 1 Gen3](hardware.md#versione-shelly-1-gen3)). Con l'adattatore OpenTherm la Shelly va alimentata **solo in continua**, da un alimentatore isolato (SELV): 12 V⎓ tra +12V e L (⊥), oppure 24–48 V⎓ tra N (+) e L (⊥). Gli optoisolatori e il circuito stampato dell'adattatore non sono una barriera progettata per la rete, e i fili verso la caldaia non devono mai trovarsi alla tensione di fase.

## Funzionamento

1. *Settings → Thermostat → OpenTherm* acceso, nel profilo che comanda la caldaia (ad esempio *Boiler*). L'algoritmo passa a **PID** e ci resta finché OpenTherm è acceso; spegnendolo resta il PID.
2. *Flow temperature minimum* / *maximum* (*Settings → Thermostat*, chiavi `flow_min` / `flow_max`, default 30 / 60 °C, comuni ai tre profili): uscita PID 0 % = minimo, 100 % = massimo, a passi di 0,1 °C. Come riferimento: circa 40 °C di massimo per i pannelli radianti (comunque entro il limite del massetto), 60–70 °C per i radiatori. Vale anche il limite impostato sulla caldaia.
3. Senza richiesta di calore (uscita PID sotto lo 0,2 %; riparte sopra l'1 %) il termostato invia mandata **0** e disabilita il riscaldamento: la caldaia si ferma (altri modi di fermarla: *Circuit disabling action* in [Compatibilità delle caldaie](boilers.md#compatibilità-delle-caldaie)). Lo stesso con il termostato spento, guasto del sensore, aggiornamento firmware, reset, protezione termica (Shelly) e in modo *Cooling*: in questo caso OpenTherm dice solo alla caldaia di non scaldare, mentre il relè e MQTT seguono la richiesta di freddo, ad esempio per una pompa di calore e per delle ventole.
4. I *Minimum on / off time* del profilo valgono anche qui, sull'abilitazione del riscaldamento; il *PID cycle time* non si usa.
5. **Auto-tune**: la prova a relè accende la caldaia alla mandata massima e la spegne, poi calcola Kp / Ki / Kd. I parametri dipendono dall'intervallo minimo–massimo: se lo si cambia di molto, conviene ripetere l'auto-tune.
6. **Acqua calda sanitaria**: resta gestita dalla caldaia con le sue impostazioni (il termostato la lascia sempre abilitata).
7. **Relè**: se è acceso anche lui, si chiude da *Relay threshold* in su, e con lui `<base>/relay`; vedi [Uscite](control.md#uscite). *Output active* e `demand` indicano che si chiede calore alla caldaia, anche sotto la soglia. Non collegare il relè e OpenTherm agli stessi morsetti della caldaia.

Senza adattatore, o con OpenTherm spento, il componente continua a interrogare la linea senza ricevere risposta: nessun effetto sul resto del termostato, e il log del componente è limitato agli errori (`logs: opentherm: ERROR`). Una lettura che la caldaia non supporta (risposta *Unknown-DataId* o *Data-Invalid*, oppure una mandata di 0 °C) non viene pubblicata, quindi il suo campo resta vuoto invece di mostrare un valore senza senso; una lettura a cui la caldaia non risponde affatto viene esclusa dopo qualche tentativo, così non può fermare gli altri messaggi (vedi [Compatibilità delle caldaie](boilers.md#compatibilità-delle-caldaie)). Se la caldaia non risponde per 30 s, mandata, ritorno, modulazione, fiamma e guasto diventano sconosciuti (vuoti nella WebUI, `unknown` in Home Assistant, `null` su MQTT) finché non risponde di nuovo, così i valori vecchi non vengono mai mostrati come attuali.

## Stato e letture

*Settings → OpenTherm boiler* (visibile con OpenTherm acceso) e le entità di Home Assistant:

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

La Home mostra la mandata nel riquadro *Output* (`OpenTherm · flow 44.5 °C · flame on · relay off`) e un avviso se la caldaia non risponde o segnala un guasto; con un guasto della caldaia il LED della Shelly lampeggia veloce.

MQTT: in `<base>/state` i campi `opentherm` (`unused` / `connected_unused` / `waiting` / `no_response` / `fault` / `ok`), `flow_setpoint`, `boiler_temperature`, `boiler_return`, `boiler_modulation`, `boiler_flame`, `boiler_fault`, `boiler_max_setpoint`, `opentherm_notice`; gli stessi su `<base>/opentherm` a ogni variazione; `flow_setpoint` anche nell'evento `relay`. Comandi: `{"opentherm_enabled":true}`, `{"flow_min":30,"flow_max":55}` e le opzioni di compatibilità qui sotto (`{"ot_immergas_fix":true}`, …).

## Simulatore di caldaia OpenTherm (banco di prova)

Per provare l'uscita OpenTherm senza una caldaia, `opentherm-boiler-sim.yaml` trasforma un secondo ESP32 in una **caldaia OpenTherm simulata**: risponde al termostato come una caldaia modulante e mostra ogni richiesta nella sua pagina web e nel log. È preparato per un **M5Stack AtomS3 Lite**; con un'altra scheda ESP32 basta cambiare i pin in `substitutions` e la scheda sotto `esp32:`. Non usa `secrets.yaml`: il WiFi si imposta dal suo hotspot, come per i termostati.

Collegamento diretto GPIO–GPIO, **senza adattatori** (le due schede lavorano a 3,3 V), con una resistenza da 1 kΩ in serie su ogni filo:

| Termostato | | Simulatore |
|---|---|---|
| uscita OpenTherm (`opentherm_out_pin`) | → 1 kΩ → | G7 (`in_pin`) |
| ingresso OpenTherm (`opentherm_in_pin`) | ← 1 kΩ ← | G8 (`out_pin`) |
| GND | — | GND |

Con due AtomS3 Lite: G8 del termostato su G7 del simulatore, G7 del termostato su G8 del simulatore. Le resistenze proteggono le uscite se due pin si trovassero a pilotare lo stesso filo, ad esempio durante l'avvio o con un pin configurato male. Sul termostato si accende **OpenTherm** (*Settings → Thermostat*); con OpenTherm spento il termostato interroga comunque la caldaia, con il riscaldamento disabilitato.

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
