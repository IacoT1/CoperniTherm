# Collega la tua caldaia

[← CoperniTherm](../../README.it.md) · [English](../en/try-your-boiler.md) · **Italiano**

Due fili, un interruttore nelle impostazioni, in tutto mezz'ora. Il protocollo è stato verificato messaggio per messaggio con il [simulatore di caldaia](opentherm.md#simulatore-di-caldaia-opentherm-banco-di-prova); per le caldaie con abitudini particolari ci sono le [opzioni di compatibilità](boilers.md).

## Che cosa serve

- una caldaia OpenTherm: morsetti indicati come *OT* o *OpenTherm* nel manuale ([quali caldaie](opentherm.md#opentherm-caldaie-modulanti));
- un termostato CoperniTherm (ESP32-S3, M5, Shelly 1 Gen3 o Gen4) con l'[ultimo firmware](install.md#firmware-già-pronto);
- un adattatore OpenTherm: l'*OpenTherm Adapter* di Ihor Melnyk o uno compatibile, oppure la [scheda adattatore](../../hardware/opentherm-adapter-shelly1/) di questo progetto per la Shelly.

## Prima di collegare

- Collega l'adattatore **solo** ai morsetti OpenTherm indicati nel manuale della caldaia: su alcune caldaie, soprattutto vecchie, il morsetto del termostato ambiente è a 230 V.
- Una **Shelly** con l'adattatore si alimenta a 12 V DC ([alimentazione](hardware.md#versione-shelly-1-gen3)).

## Collegamento e impostazioni

1. Collega l'adattatore al termostato ([tabella dei collegamenti](opentherm.md#adattatore-e-collegamenti)) e i suoi due fili OT alla caldaia, con qualsiasi polarità.
2. In *Settings → Outputs* accendi **OpenTherm** nel profilo di regolazione attivo, e *Flow temperature minimum* / *maximum* adatte al tuo impianto (circa 40 °C di massimo per i pannelli radianti, 60–70 °C per i radiatori).
3. Lascia **spente** tutte le opzioni di *Boiler compatibility*: prima guarda come si comporta la caldaia con le impostazioni predefinite.

## Che cosa controllare

In *Settings → Outputs → OpenTherm boiler*:

| Che cosa | Buon segno |
|---|---|
| *Status* | `Connected, flame on` o `Connected, flame off` entro un minuto |
| *Flow / return*, *Modulation* | valori dalla caldaia (una lettura che la caldaia non fornisce resta vuota) |
| *Link* | poche risposte mancate (*missed*); pausa più lunga tra due risposte di stato intorno a 1 s |
| *OpenTherm notice* | vuoto |

Poi alza il setpoint di 2 °C sopra la temperatura della stanza e aspetta la fiamma; abbassalo sotto la temperatura della stanza e controlla che la caldaia si fermi.

## Se qualcosa non va

Se la caldaia risponde ma non riscalda, ferma subito la pompa o compare un avviso, [Prima di cambiare qualcosa](boilers.md#prima-di-cambiare-qualcosa) elenca che cosa provare, un'opzione alla volta, e le impostazioni trovate da altri utenti per la loro caldaia.

## Aggiungi la tua caldaia all'elenco

Apri il modulo [*OpenTherm report*](https://github.com/IacoT1/CoperniTherm/issues/new/choose): marca e modello della caldaia, la sua scheda e il firmware se li conosci, l'adattatore, lo stato, la riga *Link*, l'avviso, le opzioni cambiate ("nessuna" va benissimo) e qualche riga di log. Anche "funziona con le impostazioni predefinite" è una segnalazione preziosa.
