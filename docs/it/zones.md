# Controllo a zone

[← CoperniTherm](../../README.it.md) · [English](../en/zones.md) · **Italiano**

Un termostato per stanza e una sola caldaia: ogni stanza ha la sua temperatura e il suo programma settimanale, e la caldaia funziona solo mentre almeno una stanza chiede calore. È adatto al riscaldamento a pavimento con testine elettrotermiche, alle valvole di zona e, in generale, a ogni impianto in cui ogni stanza ha la sua valvola on/off.

```
stanza A: termostato ──relè──► valvola A ─┐
stanza B: termostato ──relè──► valvola B  ├─ MQTT ──► termostato della caldaia ──relè / OpenTherm──► caldaia
stanza C: termostato ──relè──► valvola C ─┘
```

## Configurazione

1. **MQTT**: tutti i termostati sullo stesso broker. Se non c'è, accendi il [server MQTT integrato](mqtt.md#server-mqtt-integrato-multizona) sul termostato della caldaia: un dispositivo in meno che può guastarsi. Il *Topic prefix* deve essere lo stesso su tutti, come già è di default: vedi [Topic](#topic).
2. **Termostato della caldaia** (*Settings → Zones*): *Zone control* acceso. *Own room is a zone*, che compare con *Zone control*: acceso (default) se segue anche una stanza, spento se comanda solo la caldaia (in questo caso non serve un sensore). Nel profilo di regolazione accendi l'uscita collegata alla caldaia (*Relay* o *OpenTherm*) e imposta i tempi minimi di accensione e spegnimento, poi accendi *Thermostat* dalla Home.
3. **Ogni stanza** (*Settings → Zones*): *Heat request to boiler* acceso e un nome in *Zone name*. *Relay* acceso, collegato alla valvola di zona (*Inverted relay* per quelle normalmente aperte).
4. La scheda *Zones* del termostato della caldaia elenca le stanze man mano che compaiono.

![Scheda Zones](../img/zones.png)

## Come funziona

- La caldaia parte quando una zona chiede calore da più del *Valve opening time* (default 180 s; le testine elettrotermiche impiegano circa 3 minuti) e resta accesa finché una zona qualsiasi lo chiede.
- I tempi minimi di accensione e spegnimento del termostato della caldaia valgono come sempre.
- Con **OpenTherm** la temperatura di mandata segue la zona con l'uscita più alta, tra *Flow temperature minimum* (0 %) e *maximum* (100 %). Una stanza con l'isteresi conta come 100 % mentre chiede calore. *Relay threshold* vale solo per la stanza propria: una zona che chiede accende sempre il relè.
- Contano solo le zone nello stesso modo (riscaldamento o raffreddamento) del termostato della caldaia.
- Con *Thermostat* spento sul termostato della caldaia, la caldaia resta spenta per tutte le stanze.
- L'auto-tune non è disponibile sul termostato della caldaia mentre il controllo a zone è acceso.

| Guasto | Che cosa succede |
|---|---|
| Una zona non si fa più sentire | dopo 2 minuti non conta più; la Home indica quale |
| Guasto del sensore in una stanza | quella stanza smette di chiedere calore |
| Guasto del sensore nella stanza propria della caldaia | la Home lo segnala; le altre zone continuano |
| Server MQTT o rete fermi | dopo 2 minuti conta solo la stanza propria, se è una zona; altrimenti la caldaia si spegne |
| Il termostato della caldaia si riavvia | relè spento, poi segue di nuovo i messaggi delle zone |

Senza rete la caldaia resta spenta: la protezione antigelo è quella della caldaia.

## Consigli

- **Bypass**: serve un bypass idraulico, o un circuito senza valvola, perché la pompa non lavori mai contro valvole chiuse.
- **PID nelle stanze**: usa un *PID cycle time* di almeno 30 minuti e un *Minimum on time* più lungo del tempo di apertura delle valvole (per esempio 300 s); con impulsi più corti la caldaia potrebbe non partire mai. L'isteresi non ha questo limite.
- **Quante zone**: l'elenco ne contiene 32. Il server MQTT integrato accetta 32 client, quindi con il gateway Ecowitt e il termostato della caldaia c'è posto per 30 zone remote, [memoria](mqtt.md#server-mqtt-integrato-multizona) permettendo.

Provato al banco con tre termostati (M5 per la caldaia, Shelly 1 Gen3 e Gen4 per le stanze), spegnendo anche una stanza e il server MQTT; non ancora su un impianto.

## Topic

**Stesso *Topic prefix*, stesso impianto.** Ogni stanza invia il suo messaggio su `<Topic prefix>/<Topic name>/zone` e il termostato della caldaia ascolta tutti i nomi sotto il suo stesso prefisso. Il prefisso può avere quanti livelli si vuole; la scheda *Zones* mostra i topic in uso.

| *Topic prefix* di caldaia e stanze | La caldaia ascolta |
|---|---|
| vuoto (default) | `copernitherm/+/zone` |
| `casa` | `casa/+/zone` |
| `palazzo/interno1` | `palazzo/interno1/+/zone` |

- **Due caldaie sullo stesso broker**: dai a ogni gruppo il suo prefisso, per esempio `palazzo/interno1` e `palazzo/interno2`.
- **Termostati aggiornati e nuovi insieme**: quelli aggiornati dalla v1.13.5 o precedenti conservano i loro topic, quindi il loro prefisso può essere `thermostat` o uno scelto da te. Scrivi lo stesso prefisso su quelli nuovi.
- Una stanza con un altro prefisso non compare nell'elenco e la caldaia non si accende per lei.

## Il messaggio di una zona

Inviato a ogni cambiamento della richiesta e comunque ogni 30 s. Non è retained: un termostato che si spegne mentre chiede calore non deve lasciare nel broker una richiesta vecchia.

```json
{"name":"Living room","demand":"ON","output":42.0,"mode":"heat","temperature":20.40,"setpoint":21.0}
```

Qualsiasi altro dispositivo può essere una zona pubblicando lo stesso messaggio su uno dei topic ascoltati dalla caldaia; solo `demand` è obbligatorio. Un messaggio vuoto toglie la zona.
