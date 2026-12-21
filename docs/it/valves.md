# Valvole dei termosifoni

[← CoperniTherm](../../README.it.md) · [English](../en/valves.md) · **Italiano**

Un termostato comanda fino a **6 valvole Shelly BLU TRV** via Bluetooth, senza gateway e senza cloud: le valvole della stanza di cui legge la temperatura. Si aprono quanto chiede il PID, così ogni termosifone dà il calore che serve alla stanza.

![Le valvole di una stanza](../img/valves.png)

## Configurazione

1. *Settings → Valves*: metti la valvola in modalità di abbinamento Bluetooth (vedi le istruzioni Shelly), poi premi **Pair**. Si può abbinare anche una valvola già montata sul termosifone.
2. Dai un nome a ogni valvola: con più valvole nella stessa stanza serve a distinguerle.
3. *Settings → Outputs*: accendi **Radiator valves**, che resta spento finché non c'è una valvola abbinata. L'algoritmo diventa il PID, come con OpenTherm.

Se sulla valvola è stato impostato un PIN con l'app Shelly, la pagina lo chiede. Se la valvola rifiuta l'abbinamento, riportala alle impostazioni di fabbrica seguendo le istruzioni Shelly, poi abbinala di nuovo.

## Come si muovono

- L'apertura è l'uscita del PID di questa stanza, 0–100 %.
- Una nuova apertura parte **al massimo una volta per *PID cycle time*** (10 minuti di default), e le variazioni sotto il 3 % non si mandano: il motore va a batterie. Chiusura e apertura totale partono subito.
- Ogni comando si verifica rileggendo la valvola. Una valvola spostata a mano torna nella sua posizione entro 30 minuti.
- Termostato spento, o nessuna temperatura della stanza: le valvole si chiudono.
- *Radiator valves* spento: le valvole tornano a regolarsi da sole. **Forget** fa lo stesso prima di togliere una valvola.
- Con il [controllo delle zone](zones.md) le valvole seguono la stanza del loro termostato, mai le richieste delle altre zone.

Il relè può lavorare insieme alle valvole dalla sua *Relay threshold*, per esempio per la pompa o la caldaia; vedi [Uscite](control.md#uscite).

## La pagina

Per ogni valvola: posizione, batteria, segnale, e la temperatura che misura vicino al termosifone, con quella della stanza e la differenza. Vicino a un termosifone caldo la valvola legge più della stanza, per questo la sua temperatura non serve mai a regolare. *Calibrate* avvia la calibrazione della valvola; il pulsante resta occupato fino alla fine. Una valvola che non risponde compare come *not reachable*, anche nella pagina Home; CoperniTherm riprova da solo, sempre meno spesso.

## Note

- Il Bluetooth resta acceso solo finché ci sono valvole da comandare o da abbinare.
- **Shelly 1 Gen3**: tieni le valvole e il [server MQTT integrato](mqtt.md#server-mqtt-integrato-multizona) su termostati diversi; la memoria della Gen3 non basta per tutti e due. La Gen4 ha spazio per entrambi.
- Un firmware senza Bluetooth: togli dallo YAML la riga `valves: !include valves.yaml` e compila.
- Una valvola con firmware precedente alla 1.3.2 conviene aggiornarla con l'app Shelly prima di abbinarla: in questa modalità scaricherebbe le batterie.
- MQTT: `<base>/state` contiene `trv_enabled` e `valves`, e `set` accetta `trv_enabled`; vedi [MQTT](mqtt.md).
- Come è stato provato: [Verifica](development.md#verifica-effettuata).
