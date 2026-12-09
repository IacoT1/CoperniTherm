# Provalo con la tua caldaia

[← CoperniTherm](../../README.it.md) · [English](../en/try-your-boiler.md) · **Italiano**

CoperniTherm comanda le caldaie OpenTherm, ma finora è stato provato solo con un simulatore di caldaia. Una prova con la tua caldaia richiede circa mezz'ora, e la sua segnalazione è l'aiuto più utile per il progetto, anche quando tutto funziona e basta.

## Che cosa serve

- una caldaia OpenTherm: morsetti indicati come *OT* o *OpenTherm* nel manuale ([quali caldaie](opentherm.md#opentherm-caldaie-modulanti));
- un termostato CoperniTherm (ESP32-S3, M5, Shelly 1 Gen3 o Gen4) con il firmware 1.13.3 o successivo;
- un adattatore OpenTherm: l'*OpenTherm Adapter* di Ihor Melnyk o uno compatibile, oppure la [scheda adattatore](../../hardware/opentherm-adapter-shelly1/) di questo progetto per la Shelly.

## Prima la sicurezza

- Collega l'adattatore **solo** ai morsetti OpenTherm indicati nel manuale della caldaia: su alcune caldaie, soprattutto vecchie, il morsetto del termostato ambiente è a 230 V.
- **Shelly con l'adattatore**: va alimentata solo da un alimentatore in corrente continua isolato (SELV), mai dalla rete elettrica ([dettagli](opentherm.md#adattatore-e-collegamenti)). Il flash si fa con la rete scollegata e l'adattatore tolto.

## Collegamento e impostazioni

1. Collega l'adattatore al termostato ([tabella dei collegamenti](opentherm.md#adattatore-e-collegamenti)) e i suoi due fili OT alla caldaia, con qualsiasi polarità.
2. In *Settings → Thermostat* imposta **Output = OpenTherm** nel profilo di regolazione attivo, e *Flow temperature minimum* / *maximum* adatte al tuo impianto (circa 40 °C di massimo per i pannelli radianti, 60–70 °C per i radiatori).
3. Lascia **spente** tutte le opzioni di *Boiler compatibility*: prima guarda come si comporta la caldaia con le impostazioni predefinite.

## Che cosa controllare

In *Settings → OpenTherm boiler*:

| Che cosa | Buon segno |
|---|---|
| *Status* | `Connected, flame on` o `Connected, flame off` entro un minuto |
| *Flow / return*, *Modulation* | valori dalla caldaia (una lettura che la caldaia non fornisce resta vuota) |
| *Link* | poche risposte mancate (*missed*); pausa più lunga tra due risposte di stato intorno a 1 s |
| *OpenTherm notice* | vuoto |

Poi alza il setpoint di 2 °C sopra la temperatura della stanza e aspetta la fiamma; abbassalo sotto la temperatura della stanza e controlla che la caldaia si fermi.

## Se qualcosa non va

Se la caldaia risponde ma non riscalda, ferma subito la pompa o compare un avviso, [Prima di cambiare qualcosa](boilers.md#prima-di-cambiare-qualcosa) elenca che cosa provare, un'opzione alla volta, e le impostazioni trovate da altri utenti per la loro caldaia.

## Manda la segnalazione

Apri il modulo [*OpenTherm report*](https://github.com/IacoT1/CoperniTherm/issues/new/choose): marca e modello della caldaia, la sua scheda e il firmware se li conosci, l'adattatore, lo stato, la riga *Link*, l'avviso, le opzioni cambiate ("nessuna" va benissimo) e qualche riga di log. Anche "funziona con le impostazioni predefinite" è una segnalazione preziosa.
