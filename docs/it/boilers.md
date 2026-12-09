# Compatibilità delle caldaie

[← CoperniTherm](../../README.it.md) · [English](../en/boilers.md) · **Italiano**

OpenTherm è uno standard, ma non tutte le caldaie lo leggono allo stesso modo. Il progetto **OTGateway** ([github.com/Laxilef/OTGateway](https://github.com/Laxilef/OTGateway)), un gateway OpenTherm usato da anni con molte caldaie, ha raccolto quello che hanno scoperto i suoi utenti e tiene un [elenco di caldaie](https://github.com/Laxilef/OTGateway/wiki/Boilers) con le impostazioni che ognuna ha richiesto. CoperniTherm ne ha tratto due cose: alcune misure sempre attive nel firmware, e opzioni di compatibilità con **gli stessi nomi e significati di OTGateway**, così un'impostazione segnalata lì si può copiare qui. Il codice è scritto da zero: OTGateway è distribuito con licenza GPL-3.0, CoperniTherm con licenza MIT, e nessuna riga di OTGateway è usata.

## Misure sempre attive

| Problema | Cosa fa il firmware |
|---|---|
| Una caldaia che non risponde mai a un messaggio (invece di rispondere *Unknown-DataId*) fermerebbe tutti gli altri: il componente OpenTherm di ESPHome rimanda lo stesso messaggio finché non riceve risposta, quindi stato e setpoint di mandata non arriverebbero più alla caldaia | dopo due tentativi senza risposta il termostato invia al suo posto una richiesta di stato, così il ciclo prosegue; una lettura saltata tre volte di fila, mentre la caldaia risponde alle richieste di stato, viene esclusa per 10 minuti e il suo campo resta vuoto; stato e setpoint di mandata non vengono mai esclusi; quando non risponde niente (adattatore scollegato, caldaia spenta) non viene esclusa nessuna lettura, e quando la caldaia torna a rispondere dopo una pausa tutte le letture vengono richieste subito |
| Un setpoint di mandata che la caldaia rifiuta o cambia in un altro valore (fuori dal suo campo) | la risposta della caldaia viene controllata a ogni messaggio: *OpenTherm notice* dice che cosa accetta al suo posto |
| Una mandata massima impostata sulla caldaia (o sulla sua manopola) più bassa di *Flow temperature maximum*: la parte alta del campo del PID non serve a nulla | il massimo viene letto (ID 57) e confrontato: *OpenTherm notice* chiede di alzare il limite della caldaia o di abbassare *Flow temperature maximum* |
| Una caldaia che continua a comunicare l'ultima modulazione a fiamma spenta, o 0 °C per un sensore che non ha | modulazione 0 a fiamma spenta; una mandata di 0 °C o meno non viene mostrata |
| Problemi che si presentano solo ogni tanto | contatori del collegamento (*OpenTherm requests*, *missed answers*, *longest status gap*): utili in una segnalazione |
| Dopo un raro errore interno il componente OpenTherm di ESPHome si ferma per sempre | se per 2 minuti non parte nessuna richiesta e la caldaia ha risposto dall'avvio, il termostato si riavvia da solo, così la caldaia torna a essere comandata; con niente collegato un riavvio non servirebbe, quindi scrive solo un avviso nel log |

Su alcune caldaie **la manopola della temperatura di riscaldamento della caldaia è un limite rigido** (segnalato per la Ideal Logic Heat2): portala almeno a *Flow temperature maximum*, altrimenti la caldaia si ferma lì qualunque cosa chieda il termostato.

## Opzioni di compatibilità

*Settings → OpenTherm boiler → Boiler compatibility (OTGateway options)*, visibili con l'uscita OpenTherm; i nomi sono quelli di OTGateway, nella versione italiana quelli della sua traduzione italiana. Sono tutte spente di serie: le richieste sono allora quelle della specifica OpenTherm.

| Opzione (come in OTGateway) | Nella versione italiana | Che cosa cambia | Chiave MQTT `set` |
|---|---|---|---|
| *Circuit disabling action* | *Azione di disattivazione dei circuiti* | che cosa riceve la caldaia quando il riscaldamento si ferma: *Disable circuit and set the target temperature to 0* (predefinito), *Set the target temperature to 0* (riscaldamento lasciato abilitato, il bruciatore si ferma sul setpoint: per le caldaie che fermano subito la pompa quando il riscaldamento viene disabilitato; se la caldaia rifiuta lo 0 il riscaldamento viene comunque disabilitato e *OpenTherm notice* lo segnala), *Disable circuit only* (resta l'ultimo setpoint di mandata) | `ot_disabling_action`: `disable_and_zero` / `zero_setpoint` / `disable` |
| *Fix for Immergas boilers* | *Fix per caldaie Immergas* | 0xCA nel byte basso della richiesta di stato | `ot_immergas_fix` |
| *Summer/winter mode* | *Modalità estate/inverno* | flag estate/inverno della richiesta di stato (bit 5) acceso | `ot_summer_winter_mode` |
| *Heating state as summer/winter mode* | *Stato di riscaldamento come modalità estate/inverno* | il flag segue il riscaldamento: acceso mentre il riscaldamento è spento (con anche *Summer/winter mode*: acceso mentre riscalda) | `ot_heating_state_as_summer_winter` |
| *DHW blocking* | *Bloccare ACS* | flag di blocco dell'acqua calda della richiesta di stato (bit 6) acceso | `ot_dhw_blocking` |
| *CH2 always enabled* | *CH2 sempre abilitato* | secondo circuito di riscaldamento sempre abilitato (bit 4) | `ot_ch2_always_enabled` |
| *Duplicate heating to CH2* | *Riproduci riscaldamento su CH2* | il secondo circuito riceve la stessa richiesta di calore e lo stesso setpoint di mandata (ID 8) | `ot_duplicate_heating_to_ch2` |
| *Sync max heating temp with target temp* | *Sincronizza la temperatura massima di riscaldamento con la temperatura target* | la mandata massima della caldaia (ID 57) viene scritta uguale al setpoint di mandata; la caldaia può conservarla nella sua memoria, quindi solo se la caldaia ne ha bisogno | `ot_sync_max_temp` |
| *Master member ID* | *Master member ID* | codice MemberID inviato alla caldaia (ID 2); 0 = non inviato | `ot_member_id` (0–255) |
| *Master flags* | *Master flags* | flag inviati con il Master member ID; 0 = quelli comunicati dalla caldaia | `ot_master_flags` (0–255) |
| *Max modulation level* | *Max livello modulazione* | potenza massima del bruciatore che la caldaia può usare, in % (ID 14); 0 = non inviato, la caldaia mantiene la propria | `ot_max_modulation` (0–100) |

## Prima di cambiare qualcosa

Le impostazioni dell'elenco qui sotto sono state trovate da utenti di OTGateway, alcune anni fa, su caldaie con una certa scheda di controllo e un certo firmware: il produttore può averli cambiati entrambi, e lo stesso modello oggi può funzionare con le richieste standard. Quindi:

1. parti con **tutte le opzioni spente** (il valore predefinito) e controlla che la caldaia riscaldi, si fermi e moduli;
2. cambia qualcosa **solo se la caldaia mostra un problema**, e solo l'impostazione indicata per il tuo modello;
3. un'impostazione alla volta, controllando *OpenTherm status*, *OpenTherm notice* e i contatori del collegamento dopo ogni modifica;
4. se la modifica non aiuta, rimettila com'era: un'impostazione che non serve può far funzionare peggio un'altra caldaia.

| Che cosa fa la caldaia | Che cosa provare (solo se succede) |
|---|---|
| Risponde (stato *Connected*) ma non riscalda, anche se *Flow setpoint* è sopra 0 | le impostazioni del tuo modello nell'elenco; se non c'è: *Summer/winter mode*, oppure *Heating state as summer/winter mode*; poi *CH2 always enabled* o *Duplicate heating to CH2* |
| Caldaia Immergas che non risponde o ignora le richieste | *Fix for Immergas boilers* |
| Quando il riscaldamento si ferma, la pompa si ferma subito (niente post-circolazione) | *Circuit disabling action* = *Set the target temperature to 0* |
| La caldaia è nell'elenco con un member ID | *Master member ID* con quel numero |
| Problemi con l'acqua calda su una caldaia dell'elenco che cita *DHW blocking* | *DHW blocking* come indicato per il modello |
| *OpenTherm notice*: la caldaia accetta un altro setpoint di mandata | porta *Flow temperature minimum* / *maximum* dentro il campo della caldaia |
| *OpenTherm notice*: massimo della caldaia sotto *Flow temperature maximum* | alza il massimo sulla caldaia (pannello o manopola), oppure abbassa *Flow temperature maximum*; *Sync max heating temp with target temp* solo se la caldaia non si può impostare in altro modo |
| *OpenTherm notice*: nessuna risposta a un Data-ID | niente da fare: quella lettura resta vuota; una segnalazione è benvenuta |

## Caldaie segnalate dagli utenti di OTGateway

Dall'[elenco di OTGateway](https://github.com/Laxilef/OTGateway/wiki/Boilers) (dicembre 2026), tradotto nelle impostazioni di CoperniTherm. Sono segnalazioni di utenti di OTGateway, **non prove fatte con CoperniTherm**, e le impostazioni valgono **solo se la tua caldaia mostra il problema** (vedi sopra). "Non comunicate" elenca le letture che la caldaia non forniva: i loro campi restano vuoti, niente da impostare.

| Marca | Modello | Da impostare in CoperniTherm, solo se serve | Note |
|---|---|---|---|
| Baxi | LUNA Duo-tec E 24 | *CH2 always enabled* (solo con il parametro di caldaia P67 = 02), *Heating state as summer/winter mode* | |
| Baxi | Luna Duo-Tec 1.24 | *CH2 always enabled* (con i parametri di caldaia P67 = 0 e P10 = 0) | |
| Baxi | AMPERA, AMPERA Pro | *Master member ID* = 4 | OTGateway richiede anche *Ignore diag state*: qui non serve (CoperniTherm non usa il flag diagnostico). Non comunicate: pressione, temperatura fumi e ritorno |
| Baxi | Slim 1.620 IN | Scheda Bertelli: *Heating state as summer/winter mode*. Qualsiasi scheda senza bollitore ad accumulo indiretto: *DHW blocking* (con il bollitore resta spento) | Scheda Siemens: nessuna opzione. Pressione e flusso ACS non comunicati. Problema segnalato: su alcune schede Bertelli (2023–2024) la caldaia si blocca quando parte il ciclo settimanale antilegionella |
| Baxi | LUNA-3 COMFORT | nessuna disponibile | gli utenti di OTGateway attivano *Duplicate DHW to CH2*, che riguarda la temperatura dell'acqua calda: CoperniTherm lascia l'acqua calda alla caldaia |
| Baxi | ECO Four 24 F | nessuna | modulazione solo durante l'acqua calda; pressione e flusso ACS non comunicati |
| Baxi | ECO-4s | nessuna; lascia *Max modulation level* a 0 | ID 14 non supportato; flusso ACS non comunicato |
| Beretta | MyNute X 20 R.S.I., MyNute X 30 R.S.I. | nessuna: *Summer/winter mode* deve restare spento | velocità ventilatore, flusso ACS, CO2 fumi non comunicati |
| De Dietrich | PMC-M 24/28MI PLUS | *Master member ID* = 11, *Summer/winter mode*; *CH2 always enabled* spento | pressione, flusso ACS, temperatura fumi non comunicati |
| De Dietrich | MS 24 FF | nessuna | il flag diagnostico è sempre acceso (qui nessun effetto); codice di guasto non comunicato |
| Ferroli | DOMIcompact C 24 (scheda MF08FA) | *Master member ID* = 211 | pressione non comunicata |
| Ferroli | Divatech D C24 | *Summer/winter mode* | modulazione non comunicata |
| Ideal | Logic Heat2 H18 | nessuna | il regolatore di temperatura della caldaia è un limite rigido: portalo almeno a *Flow temperature maximum* |
| Ideal | Logic C30 | nessuna; lascia *Max modulation level* a 0 | ID 14, temperatura fumi e pressione non supportati |
| Immergas | Nike Mythos 24, Victrix Zeus 25 | *Fix for Immergas boilers* | Victrix Zeus: flusso ACS non comunicato |
| Immergas | Eolo Mythos 24 4 R | *Fix for Immergas boilers*, *CH2 always enabled* | |
| Intergas | Xtreme 36 | *Master member ID* = 173 | |
| Italtherm | Time Max 30F | *Summer/winter mode* | pressione non comunicata |
| ATAG | E325EC | *Master member ID* = 48, *Summer/winter mode* | |
| Viessmann | Vitodens 100-W B1KC150 | *Summer/winter mode*, *Duplicate heating to CH2* | |
| Viessmann | Vitodens 100-W B1HC042 | nessuna disponibile | gli utenti di OTGateway attivano *Duplicate DHW to CH2* (temperatura dell'acqua calda, qui lasciata alla caldaia) |
| Warmhaus | Enerwa Plus | *Heating state as summer/winter mode* | |
| Rinnai | M060SN | nessuna | gli utenti di OTGateway spengono *Get min/max temp from boiler*: CoperniTherm non legge quei limiti |
| Termet | Gold Plus 2 | nessuna | problema segnalato: l'acqua calda non si può spegnere (CoperniTherm non la spegne mai) |

Segnalate come funzionanti **con le impostazioni predefinite di OTGateway**: Baxi ECO Nova, NUVOLA Duo-tec HT 16, LUNA-3, Duo-tec Compact 24, ECO Life 1.24 F, Eco 5 Compact; Beretta MySmart 20 R.S.I.; Ferroli Kalis 24C, Atlas D Unit 30, Bluehelix Hitech RRT 28C / 24C, Fortuna F24, Bluehelix 25K50; Ideal Vogue Max 32; Intergas Kombi Kompakt; Remeha Calenta Ace 40C, Avanta Plus 28C; Viessmann Vitodens 0-50w; AEG GBA124; Termet Ecocondens Silver 35kW, RED by Termet; Radiant R2KA; Baltur Tesis 24; Navien NCB700; Buderus Logamax U072; Bosch GAZ 6000 W; Mizudo M24TH / M15TH; Vaillant hrSOLIDE VHR NL 18-22C; Nova Florida Delfis CTFS 24; Hoval Topgas Combi; EVAN EXPERT PLUS. Diverse non comunicano alcune letture (pressione, temperatura di ritorno o dei fumi, flusso ACS): quei campi restano vuoti.

## Differenze dalle impostazioni predefinite di OTGateway

Le impostazioni predefinite di CoperniTherm seguono la specifica OpenTherm; quelle di OTGateway, con cui sono state provate le caldaie qui sopra, sono diverse in cinque punti. Se una caldaia segnalata come funzionante "con le impostazioni predefinite" qui non funziona, imposta questi punti come OTGateway, uno alla volta:

| Impostazione | CoperniTherm | OTGateway |
|---|---|---|
| *CH2 always enabled* | spento | acceso |
| *Max modulation level* | non inviato (0) | 100 %, sempre inviato |
| *Sync max heating temp with target temp* | spento | acceso |
| *Master member ID* 0 | ID 2 non inviato | rimanda il codice della caldaia: inserisci il valore mostrato in *Boiler member ID* |
| *Get min/max temp from boiler* | non disponibile: il massimo (ID 57) viene solo letto e confrontato (*OpenTherm notice*) | i limiti della caldaia adattano il campo della temperatura di mandata |

Opzioni di OTGateway non disponibili in CoperniTherm, perché il termostato comanda solo il riscaldamento e lascia l'acqua calda alla caldaia: *Duplicate DHW to CH2*, *DHW state as DHW blocking* (nessun effetto con l'acqua calda sempre abilitata), *Ignore diag state* (il flag diagnostico non viene usato), modalità OTC nativa, data e ora sulla caldaia, sblocco dei guasti dal termostato.
