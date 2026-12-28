# Italian strings for tools/make_ita.py.
#
# Only what a person reads is translated.  MQTT topics, JSON keys and values,
# set keys and log messages stay in English, so that Node-RED flows and
# scripts work with both versions.
#
# Entity names of writable entities (number, select, switch, text, button)
# avoid accented letters: they travel in the web UI URLs.

FRIENDLY = {
    "Smart Thermostat": "Termostato Smart",
    "Thermostat M5": "Termostato M5",
    "Thermostat Shelly1G3": "Termostato Shelly1G3",
    "Thermostat Shelly1G4": "Termostato Shelly1G4",
}

COMMENTS = {
    "Smart thermostat - ENV III / MQTT sensor, hysteresis / PID": "Termostato smart - sensore ENV III / MQTT, isteresi / PID",
    "Thermostat M5 (AtomS3 Lite) - ENV III / MQTT sensor, hysteresis / PID": "Termostato M5 (AtomS3 Lite) - sensore ENV III / MQTT, isteresi / PID",
    "Thermostat Shelly 1 Gen3 - MQTT / Ecowitt sensor, hysteresis / PID": "Termostato Shelly 1 Gen3 - sensore MQTT / Ecowitt, isteresi / PID",
    "Thermostat Shelly 1 Gen4 - MQTT / Ecowitt sensor, hysteresis / PID": "Termostato Shelly 1 Gen4 - sensore MQTT / Ecowitt, isteresi / PID",
}

# ---------------------------------------------------------------- entities --
NAMES = {
    # sensors (read only)
    "Temperature": "Temperatura",
    "Humidity": "Umidità",
    "Pressure": "Pressione",
    "SHT3x temperature": "Temperatura SHT3x",
    "SHT3x humidity": "Umidità SHT3x",
    "QMP6988 pressure": "Pressione QMP6988",
    "MQTT sensor temperature": "Temperatura sensore MQTT",
    "MQTT sensor humidity": "Umidità sensore MQTT",
    "MQTT sensor pressure": "Pressione sensore MQTT",
    "Ecowitt temperature": "Temperatura Ecowitt",
    "Ecowitt humidity": "Umidità Ecowitt",
    "Ecowitt pressure": "Pressione Ecowitt",
    "Schedule setpoint": "Setpoint programma",
    "PID output": "Uscita PID",
    "WiFi signal": "Segnale WiFi",
    "Uptime": "Tempo di attività",
    "Free memory": "Memoria libera",
    "Lowest free memory": "Memoria libera minima",
    "Device temperature": "Temperatura del dispositivo",
    "Flow setpoint": "Setpoint mandata",
    "Boiler flow temperature": "Temperatura mandata caldaia",
    "Boiler return temperature": "Temperatura ritorno caldaia",
    "Boiler modulation": "Modulazione caldaia",
    # zones and login of the web UI
    "Heat request to boiler": "Richiesta calore alla caldaia",
    "Zone name": "Nome zona",
    "Zone control": "Controllo a zone",
    "Own room is a zone": "Stanza propria come zona",
    "Valve opening time": "Tempo apertura valvole",
    "Zone control status": "Stato controllo a zone",
    "Zones": "Zone",
    "Web password": "Password WebUI",
    "User password": "Password utente",
    "Web login": "Login WebUI",
    # binary sensors
    "Relay": "Relè",
    "Output active": "Uscita attiva",
    "Sensor fault": "Guasto sensore",
    "MQTT connected": "MQTT connesso",
    "Reset button": "Pulsante reset",
    "Overheat": "Surriscaldamento",
    "Switch input": "Ingresso SW",
    "Boiler flame": "Fiamma caldaia",
    "Boiler heating": "Caldaia in riscaldamento",
    "Boiler hot water": "Caldaia in sanitario",
    "Boiler fault": "Guasto caldaia",
    # text sensors
    "Status": "Stato",
    "Active sensor": "Sensore attivo",
    "Pressure source": "Origine pressione",
    "Ecowitt HTTP status": "Stato HTTP Ecowitt",
    "Schedule status": "Stato programma",
    "Time status": "Stato orologio",
    "Device time": "Ora del dispositivo",
    "Autotune status": "Stato auto-tune",
    "OpenTherm status": "Stato OpenTherm",
    "OpenTherm notice": "Avviso OpenTherm",
    # OpenTherm guard: diagnostics and the boiler compatibility options (names as in OTGateway)
    "Boiler maximum flow setpoint": "Mandata massima caldaia",
    "OpenTherm requests": "Richieste OpenTherm",
    "OpenTherm missed answers": "Risposte OpenTherm mancate",
    "OpenTherm longest status gap": "Pausa massima stato OpenTherm",
    "Boiler member ID": "Member ID caldaia",
    "OpenTherm fix for Immergas boilers": "OpenTherm fix per caldaie Immergas",
    "OpenTherm summer winter mode": "OpenTherm modalita estate inverno",
    "OpenTherm heating state as summer winter mode": "OpenTherm stato riscaldamento come estate inverno",
    "OpenTherm DHW blocking": "OpenTherm bloccare ACS",
    "OpenTherm CH2 always enabled": "OpenTherm CH2 sempre abilitato",
    "OpenTherm duplicate heating to CH2": "OpenTherm riproduci riscaldamento su CH2",
    "OpenTherm sync max heating temp": "OpenTherm sincronizza temp max riscaldamento",
    "OpenTherm master member ID": "OpenTherm master member ID",
    "OpenTherm master flags": "OpenTherm master flags",
    "OpenTherm max modulation level": "OpenTherm max livello modulazione",
    "OpenTherm circuit disabling action": "OpenTherm azione di disattivazione circuito",
    "Firmware version": "Versione firmware",
    "Firmware model": "Modello firmware",
    "MQTT status": "Stato MQTT",
    "MQTT active prefix": "Prefisso MQTT attivo",
    "IP address": "Indirizzo IP",
    "WiFi SSID": "Rete WiFi",
    "MAC address": "Indirizzo MAC",
    "ESPHome version": "Versione ESPHome",
    # switches
    "Thermostat": "Termostato",
    "Status LED": "LED di stato",
    "Sea level pressure local": "Pressione livello mare locale",
    "Sea level pressure MQTT": "Pressione livello mare MQTT",
    "MQTT enabled": "MQTT abilitato",
    "MQTT verify hostname": "MQTT verifica hostname",
    "Ecowitt HTTP": "Ecowitt HTTP",
    "Relay output": "Uscita rele",
    "TRV output": "Uscita TRV",
    "Valves": "Valvole",
    "Valve command": "Comando valvole",
    "OpenTherm output": "Uscita OpenTherm",
    "Relay threshold": "Soglia di accensione",
    "OpenTherm heating enable": "Abilitazione riscaldamento OpenTherm",
    # numbers
    "Setpoint": "Setpoint",
    "Setpoint maximum": "Setpoint massimo",
    "Flow temperature minimum": "Temperatura mandata minima",
    "Flow temperature maximum": "Temperatura mandata massima",
    "Hysteresis": "Isteresi",
    "PID Kp": "PID Kp",
    "PID Ki": "PID Ki",
    "PID Kd": "PID Kd",
    "PID cycle time": "Tempo di ciclo PID",
    "Autotune noise band": "Banda auto-tune",
    "Autotune max rise time": "Auto-tune salita massima",
    "Autotune max fall time": "Auto-tune discesa massima",
    "Autotune cycles": "Cicli auto-tune",
    "Minimum on time": "Tempo minimo ON",
    "Minimum off time": "Tempo minimo OFF",
    "MQTT sensor timeout": "Timeout sensore remoto",
    "SHT3x temperature offset": "Offset temperatura SHT3x",
    "SHT3x humidity offset": "Offset UR SHT3x",
    "MQTT temperature offset": "Offset temperatura MQTT",
    "MQTT humidity offset": "Offset UR MQTT",
    "Altitude": "Altitudine",
    "Ecowitt HTTP port": "Porta HTTP Ecowitt",
    "MQTT port": "Porta MQTT",
    "MQTT publish interval": "Intervallo pubblicazione MQTT",
    # selects
    "Operating mode": "Modo di funzionamento",
    "Control algorithm": "Algoritmo di regolazione",
    "Control profile": "Profilo di regolazione",
    "Output": "Uscita",
    "Temperature source": "Sorgente temperatura",
    "Setpoint mode": "Modo setpoint",
    "Ecowitt sensor": "Sensore Ecowitt",
    "Ecowitt pressure type": "Tipo pressione Ecowitt",
    "Autotune rule": "Regola auto-tune",
    "MQTT security": "Sicurezza MQTT",
    "Switch input mode": "Modo ingresso SW",
    # texts
    "MQTT broker": "Broker MQTT",
    "MQTT username": "Utente MQTT",
    "MQTT password": "Password MQTT",
    "MQTT server": "Server MQTT",
    "MQTT server port": "Porta server MQTT",
    "MQTT server username": "Utente server MQTT",
    "MQTT server password": "Password server MQTT",
    "MQTT server status": "Stato server MQTT",
    "MQTT server clients": "Client server MQTT",
    "Relay inverted": "Rele invertito",
    "MQTT client ID": "Client ID MQTT",
    "MQTT topic prefix": "Prefisso topic MQTT",
    "MQTT topic name": "Nome topic MQTT",
    "MQTT sensor topic": "Topic sensore MQTT",
    "Ecowitt topic": "Topic Ecowitt",
    "NTP server": "Server NTP",
    "Time zone": "Fuso orario",
    "Schedule Monday": "Programma Lun",
    "Schedule Tuesday": "Programma Mar",
    "Schedule Wednesday": "Programma Mer",
    "Schedule Thursday": "Programma Gio",
    "Schedule Friday": "Programma Ven",
    "Schedule Saturday": "Programma Sab",
    "Schedule Sunday": "Programma Dom",
    # buttons
    "Restart": "Riavvia",
    "Factory reset": "Reset di fabbrica",
    "PID autotune start": "Avvia auto-tune PID",
    "PID autotune stop": "Ferma auto-tune PID",
    "MQTT reconnect": "Riconnetti MQTT",
    # stored control profiles (configuration, disabled by default in Home Assistant)
    "Profile data heat pump": "Dati profilo pompa di calore",
    "Profile data boiler": "Dati profilo caldaia",
    "Profile data custom": "Dati profilo personalizzato",
}
# internal entities (never shown): left in English
NAMES_KEEP = {"Status LED strip"}

# options of the selects (device and UI); same text where the status shows it too
OPTIONS = {
    "Heating": "Riscaldamento",
    "Cooling": "Raffreddamento",
    "Hysteresis": "Isteresi",
    "PID": "PID",
    "Heat pump": "Pompa di calore",
    "Boiler": "Caldaia",
    "Custom": "Personalizzato",
    "Relay": "Relè",
    "MQTT": "MQTT",
    "Relay + MQTT": "Relè + MQTT",
    "OpenTherm": "OpenTherm",
    "Manual": "Manuale",
    "Schedule": "Programma",
    "ENV III (SHT30 + QMP6988)": "ENV III (SHT30 + QMP6988)",
    "MQTT (JSON)": "MQTT (JSON)",
    "Ecowitt": "Ecowitt",
    "Gateway (tempinf)": "Gateway (tempinf)",
    "External CH1 (temp1f)": "Esterno CH1 (temp1f)",
    "External CH2 (temp2f)": "Esterno CH2 (temp2f)",
    "External CH3 (temp3f)": "Esterno CH3 (temp3f)",
    "External CH4 (temp4f)": "Esterno CH4 (temp4f)",
    "External CH5 (temp5f)": "Esterno CH5 (temp5f)",
    "External CH6 (temp6f)": "Esterno CH6 (temp6f)",
    "External CH7 (temp7f)": "Esterno CH7 (temp7f)",
    "External CH8 (temp8f)": "Esterno CH8 (temp8f)",
    "WN34 CH1 (tf_ch1)": "WN34 CH1 (tf_ch1)",
    "WN34 CH2 (tf_ch2)": "WN34 CH2 (tf_ch2)",
    "WN34 CH3 (tf_ch3)": "WN34 CH3 (tf_ch3)",
    "WN34 CH4 (tf_ch4)": "WN34 CH4 (tf_ch4)",
    "WN34 CH5 (tf_ch5)": "WN34 CH5 (tf_ch5)",
    "WN34 CH6 (tf_ch6)": "WN34 CH6 (tf_ch6)",
    "WN34 CH7 (tf_ch7)": "WN34 CH7 (tf_ch7)",
    "WN34 CH8 (tf_ch8)": "WN34 CH8 (tf_ch8)",
    "Outdoor array (tempf)": "Stazione esterna (tempf)",
    "Relative (baromrelin)": "Relativa (baromrelin)",
    "Absolute (baromabsin)": "Assoluta (baromabsin)",
    "Disabled": "Disattivato",
    "On/off switch": "Interruttore on/off",
    "Push button (toggle)": "Pulsante (commuta)",
    "Ziegler-Nichols": "Ziegler-Nichols",
    "Tyreus-Luyben": "Tyreus-Luyben",
    "No overshoot": "Senza sovraelongazione",
    "None": "Nessuna",
    "TLS (CA bundle)": "TLS (bundle CA)",
    "TLS (custom CA)": "TLS (CA personalizzata)",
    "TLS (insecure)": "TLS (non sicuro)",
    # "Circuit disabling action" (as in the Italian version of OTGateway)
    "Disable circuit only": "Disattiva solo il circuito",
    "Set the target temperature to 0": "Imposta la temperatura desiderata a 0",
    "Disable circuit and set the target temperature to 0": "Disattiva il circuito e imposta la temperatura desiderata a 0",
}

# ------------------------------------------------------ C++ texts (exact) --
# Each key is the exact content of a C string literal.  Format specifiers
# must stay the same and in the same order (checked by make_ita.py).
CPP = {
    # zones and login of the web UI
    "Waiting for the zone valves": "In attesa delle valvole di zona",
    "not available with zone control": "non disponibile con il controllo a zone",
    "zone control switched on": "controllo a zone acceso",
    "No zones yet": "Ancora nessuna zona",
    "MQTT not connected: no data from the zones": "MQTT non connesso: nessun dato dalle zone",
    "Zones asking for heat: %d of %d": "Zone che chiedono calore: %d su %d",
    ", waiting for the valves": ", in attesa delle valvole",
    ", %d without data": ", %d senza dati",
    " (MQTT not connected)": " (MQTT non connesso)",
    "Off: use only letters, digits and common symbols": "Spento: usare solo lettere, cifre e simboli comuni",
    "On, installer only: the user password is the same as the installer one":
        "Acceso, solo installatore: la password utente \u00e8 la stessa dell'installatore",
    "On, installer only: the user password has characters that are not allowed":
        "Acceso, solo installatore: la password utente ha caratteri non ammessi",
    "On, installer and user": "Acceso, installatore e utente",
    "On, installer only": "Acceso, solo installatore",
    # pressure source
    "ENV III, absolute": "ENV III, assoluta",
    "ENV III, sea level (altitude)": "ENV III, livello del mare (altitudine)",
    "MQTT, as received": "MQTT, come ricevuta",
    "MQTT, sea level (altitude)": "MQTT, livello del mare (altitudine)",
    "Ecowitt, relative": "Ecowitt, relativa",
    "Ecowitt, absolute": "Ecowitt, assoluta",
    " (altitude)": " (altitudine)",
    " (altitude 0 m: not reduced)": " (altitudine 0 m: non ridotta)",
    # status
    "Starting": "Avvio",
    "Off": "Spento",
    "Idle": "A riposo",
    "Heating": "Riscaldamento",
    "Cooling": "Raffreddamento",
    "Waiting (anti short-cycle)": "In attesa (anti cicli brevi)",
    "Sensor fault": "Guasto sensore",
    "Autotuning": "Auto-tune in corso",
    "Overheat protection": "Protezione surriscaldamento",
    "Unknown": "Sconosciuto",
    # active sensor
    "ENV III (fallback)": "ENV III (riserva)",
    # auto-tune
    "Running: waiting for first cycle": "In corso: attesa del primo ciclo",
    "Failed: %s": "Fallito: %s",
    "Failed: temperature did not %s within %u h (relay %s)": "Fallito: la temperatura non è %s entro %u h (relè %s)",
    "rise above setpoint + band": "salita sopra setpoint + banda",
    "fall below setpoint - band": "scesa sotto setpoint - banda",
    "Running: approaching setpoint (%s)": "In corso: avvicinamento al setpoint (%s)",
    "relay ON": "relè ON",
    "relay OFF": "relè OFF",
    "Running: cycle %d of %d measured": "In corso: ciclo %d di %d misurato",
    "Running: cycle %d (waiting for stable oscillation)": "In corso: ciclo %d (attesa di oscillazione stabile)",
    "Done: Kp=%.4f Ki=%.6f Kd=%.2f (Ku=%.3f Pu=%.0fs)": "Completato: Kp=%.4f Ki=%.6f Kd=%.2f (Ku=%.3f Pu=%.0fs)",
    "Done: Kp=%.4f Ki=%.6f Kd=%.2f (Ku=%.3f Pu=%.0fs). Amplitude = noise band: Ku underestimated, gains on the safe side":
        "Completato: Kp=%.4f Ki=%.6f Kd=%.2f (Ku=%.3f Pu=%.0fs). Ampiezza = banda di rumore: Ku sottostimato, guadagni prudenti",
    "oscillation too small / too fast": "oscillazione troppo piccola / troppo rapida",
    "thermostat is off": "termostato spento",
    "no valid temperature": "nessuna temperatura valida",
    "already running": "già in corso",
    "cancelled by user": "annullato dall'utente",
    "operating mode changed": "modo di funzionamento cambiato",
    "control profile changed": "profilo di regolazione cambiato",
    "thermostat switched off": "termostato spento",
    "setpoint changed": "setpoint cambiato",
    "sensor fault": "guasto sensore",
    "overheat protection": "protezione surriscaldamento",
    # weekly program
    "Manual": "Manuale",
    "Clock not synchronized: setpoint kept": "Orologio non sincronizzato: setpoint invariato",
    "Paused during the PID auto-tune": "Sospeso durante l'auto-tune PID",
    " until %s %02d:00": " fino a %s %02d:00",
    "Override %.1f \\u00b0C%s (program %.1f \\u00b0C)": "Modifica manuale %.1f \\u00b0C%s (programma %.1f \\u00b0C)",
    "Program %.1f \\u00b0C%s": "Programma %.1f \\u00b0C%s",
    " (all week)": " (tutta la settimana)",
    # clock
    "NTP synchronized (": "Sincronizzato via NTP (",
    "Set from the Ecowitt gateway": "Impostato dal gateway Ecowitt",
    "Set from the Ecowitt gateway (waiting for NTP ": "Impostato dal gateway Ecowitt (in attesa di NTP ",
    "Waiting for network": "In attesa della rete",
    "No NTP server set": "Nessun server NTP impostato",
    "Waiting for NTP (": "In attesa di NTP (",
    # MQTT client
    "Not configured (no broker address)": "Non configurato (manca l'indirizzo del broker)",
    "Disabled": "Disattivato",
    "Error: certificate bundle not available in this firmware": "Errore: bundle di certificati non disponibile in questo firmware",
    "Error: no custom CA compiled in (see tstat_mqtt_ca.h)": "Errore: nessuna CA personalizzata compilata (vedi tstat_mqtt_ca.h)",
    "Error: insecure TLS not enabled in firmware (sdkconfig)": "Errore: TLS non sicuro non abilitato nel firmware (sdkconfig)",
    "Applying settings...": "Applicazione delle impostazioni...",
    "Stopping MQTT client...": "Arresto del client MQTT...",
    "Error: could not start MQTT client": "Errore: impossibile avviare il client MQTT",
    "Connecting to %s:%u": "Connessione a %s:%u",
    "Connected to %s:%u": "Connesso a %s:%u",
    "Disconnected - retrying": "Disconnesso - nuovo tentativo",
    "Error: connection failed": "Errore: connessione fallita",
    "Error: broker refused connection (%s)": "Errore: il broker ha rifiutato la connessione (%s)",
    "Error: TLS certificate verification failed (flags 0x%x)": "Errore: verifica del certificato TLS fallita (flag 0x%x)",
    "Error: network error (%s)": "Errore: errore di rete (%s)",
    "Error: transport/TLS error 0x%x": "Errore: errore di trasporto/TLS 0x%x",
    "Error": "Errore",
    # Ecowitt HTTP receiver
    "Receiving on port %u%s%s%s": "Ricezione sulla porta %u%s%s%s",
    "Error: cannot listen on port %u (%s)": "Errore: impossibile ascoltare sulla porta %u (%s)",
    "Listening on port %u (no data yet)": "In ascolto sulla porta %u (ancora nessun dato)",
    "used by the web UI": "usata dalla WebUI",
    "port in use or no free socket": "porta occupata o nessun socket libero",
    # built-in MQTT server
    "Running on port %u - %d of %d clients%s": "In funzione sulla porta %u - %d di %d client%s",
    ", no memory for more": ", memoria insufficiente per altri",
    "Stopped": "Fermo",
    "Error: could not start the server task": "Errore: impossibile avviare il task del server",
    "no free socket": "nessun socket libero",
    "port in use": "porta occupata",
    " (local)": " (locale)",
    # OpenTherm
    "Not used": "Non usato",
    "Boiler connected, not used by the control profile": "Caldaia collegata, non usata dal profilo di regolazione",
    "Waiting for the boiler": "In attesa della caldaia",
    "No response from the boiler": "Nessuna risposta dalla caldaia",
    "Boiler fault": "Guasto caldaia",
    "Connected, flame on": "Collegata, fiamma accesa",
    "Connected, flame off": "Collegata, fiamma spenta",
    # OpenTherm notice (tstat::ot_notice)
    "The boiler does not accept the flow setpoint 0 °C: the heating is disabled instead.":
        "La caldaia non accetta il setpoint di mandata 0 °C: al suo posto il riscaldamento viene disabilitato.",
    "The boiler rejects the flow setpoint %.1f °C.": "La caldaia rifiuta il setpoint di mandata %.1f °C.",
    "The boiler accepts %.1f °C instead of %.1f °C.": "La caldaia accetta %.1f °C invece di %.1f °C.",
    "Boiler maximum %.0f °C, below the flow temperature maximum (%.0f °C).":
        "Massimo della caldaia %.0f °C, sotto la temperatura mandata massima (%.0f °C).",
    "No answer to Data-ID %.40s: left out for 10 minutes.": "Nessuna risposta al Data-ID %.40s: escluso per 10 minuti.",
}

# exact code fragments of the C++ headers (context-dependent texts)
CPP_FRAGMENTS = {
    "tstat_core.h": [
        ('static const char *const k[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};\n  return (d >= 0 && d < 7) ? k[d] : "Mon";',
         'static const char *const k[] = {"Lun", "Mar", "Mer", "Gio", "Ven", "Sab", "Dom"};\n  return (d >= 0 && d < 7) ? k[d] : "Lun";'),
        ('    case ACTIVE_ECOWITT: return "Ecowitt";\n    default: return "None";',
         '    case ACTIVE_ECOWITT: return "Ecowitt";\n    default: return "Nessuno";'),
        ('    case PRES_ECOWITT_ABS: return "Ecowitt, absolute";\n    default: return "None";',
         '    case PRES_ECOWITT_ABS: return "Ecowitt, absolute";\n    default: return "Nessuna";'),
    ],
    "tstat_mqtt.h": [
        ('{"accepted", "unacceptable protocol", "client ID rejected",\n                                          "server unavailable", "bad username or password", "not authorized"};',
         '{"accettata", "protocollo non accettato", "client ID rifiutato",\n                                          "server non disponibile", "utente o password errati", "non autorizzato"};'),
        ('(rc >= 0 && rc <= 5) ? codes[rc] : "unknown");', '(rc >= 0 && rc <= 5) ? codes[rc] : "sconosciuto");'),
    ],
}

# device time: Italian day and month names (strftime uses the C locale)
DEVICE_TIME = (
    '            if (have_time) strftime(tb, sizeof(tb), "%a %d %b %Y %H:%M", &lt);',
    '            if (have_time) {\n'
    '              static const char *const gg[] = {"Dom", "Lun", "Mar", "Mer", "Gio", "Ven", "Sab"};\n'
    '              static const char *const mm[] = {"gen", "feb", "mar", "apr", "mag", "giu", "lug", "ago", "set", "ott", "nov", "dic"};\n'
    '              snprintf(tb, sizeof(tb), "%s %02d %s %04d %02d:%02d", gg[lt.tm_wday % 7], lt.tm_mday, mm[lt.tm_mon % 12],\n'
    '                       lt.tm_year + 1900, lt.tm_hour, lt.tm_min);\n'
    '            }',
)

# ------------------------------------------------------ web UI (app.js) --
# Each key is the exact content of a single-quoted literal in www/app.js, as
# written in the source (escapes included).  Apostrophes in the values are
# escaped automatically.
UI = {
    # days (schedule page)
    "Monday": "Lunedì", "Tuesday": "Martedì", "Wednesday": "Mercoledì", "Thursday": "Giovedì",
    "Friday": "Venerdì", "Saturday": "Sabato", "Sunday": "Domenica",
    # generic
    "request failed": "richiesta non riuscita",
    "Cancel": "Annulla",
    "Could not save: ": "Salvataggio non riuscito: ",
    "Help: ": "Spiegazione: ",
    "Limits": "Limiti",
    "Advanced": "Avanzate",
    "Auto-tune options": "Opzioni dell'auto-tune",
    "Port and login": "Porta e accesso",
    "Outputs": "Uscite",
    "Sensor": "Sensore",
    " \\u00b7 server on": " \\u00b7 server acceso",
    " zones": " zone",
    "Relay, OpenTherm and radiator valves are saved in the active control profile. With all of them off the thermostat only publishes its request on MQTT.":
        "Relè, OpenTherm e valvole dei termosifoni sono salvati nel profilo di regolazione attivo. Con tutti spenti il termostato pubblica solo la sua richiesta su MQTT.",
    "leave empty to keep": "lasciare vuoto per non cambiarla",
    "Clear password": "Cancella password",
    "Remove the stored MQTT password?": "Cancellare la password MQTT salvata?",
    "Clear": "Cancella",
    "d ": "g ",
    "Setpoint not saved: ": "Setpoint non salvato: ",
    "MQTT only": "solo MQTT",
    "relay on": "relè acceso",
    "relay off": "relè spento",
    "relay + MQTT": "relè + MQTT",
    "Thermostat dial": "Quadrante del termostato",
    # OpenTherm
    "OpenTherm \\u00b7 ": "OpenTherm \\u00b7 ",
    "flow ": "mandata ",
    "heating off": "riscaldamento spento",
    " \\u00b7 flame on": " \\u00b7 fiamma accesa",
    "OpenTherm: no response": "OpenTherm: nessuna risposta",
    "The boiler does not answer on the OpenTherm line: check the adapter and its two wires to the boiler.":
        "La caldaia non risponde sulla linea OpenTherm: controllare l'adattatore e i suoi due fili verso la caldaia.",
    "Boiler fault": "Guasto caldaia",
    "The boiler reports a fault: see its display.": "La caldaia segnala un guasto: vedere il suo display.",
    "OpenTherm boiler": "Caldaia OpenTherm",
    "Used when the <b>Output</b> of the active control profile is <b>OpenTherm</b>: ":
        "Si usa quando l'<b>Uscita</b> del profilo di regolazione attivo è <b>OpenTherm</b>: ",
    "the PID output becomes the flow temperature sent to the boiler (0 % = minimum, 100 % = maximum, set in the Outputs card); ":
        "l'uscita del PID diventa la temperatura di mandata inviata alla caldaia (0 % = minima, 100 % = massima, impostate nella scheda Uscite); ",
    "without heating demand the setpoint is 0 and the boiler stops heating. Hot water stays with the boiler.":
        "senza richiesta di calore il setpoint è 0 e la caldaia smette di riscaldare. L'acqua calda sanitaria resta gestita dalla caldaia.",
    "Connected": "Collegata",
    "No response from the boiler": "Nessuna risposta dalla caldaia",
    "Flow setpoint": "Setpoint mandata",
    "Sent to the boiler, computed by the PID.": "Inviato alla caldaia, calcolato dal PID.",
    "Flow / return": "Mandata / ritorno",
    "Measured by the boiler. A value the boiler does not report stays empty.":
        "Misurate dalla caldaia. Un valore che la caldaia non fornisce resta vuoto.",
    "Modulation": "Modulazione",
    "Burner": "Bruciatore",
    "flame on": "fiamma accesa",
    "flame off": "fiamma spenta",
    " \\u00b7 heating": " \\u00b7 riscaldamento",
    " \\u00b7 hot water": " \\u00b7 sanitario",
    "YES \\u2014 see the boiler display": "S\\u00cc \\u2014 vedere il display della caldaia",
    "Flow temperature minimum": "Temperatura mandata minima",
    "Flow temperature maximum": "Temperatura mandata massima",
    "Setpoint knob": "Manopola del setpoint",
    "Not saved: ": "Non salvato: ",
    # banners
    "Connection to the thermostat lost": "Connessione con il termostato persa",
    "Reconnecting\\u2026 values shown may be out of date.": "Riconnessione in corso\\u2026 i valori mostrati potrebbero non essere aggiornati.",
    "Overheat protection": "Protezione surriscaldamento",
    "The internal temperature of the device is ": "La temperatura interna del dispositivo è ",
    "too high": "troppo alta",
    ": the relay is kept OFF until it has cooled down.": ": il relè resta OFF finché non si è raffreddato.",
    "No temperature data": "Nessun dato di temperatura",
    "Neither the selected source nor the local ENV III sensor is delivering data. The relay is kept OFF for safety.":
        "Né la sorgente selezionata né il sensore locale ENV III forniscono dati. Per sicurezza l'uscita resta OFF.",
    "The selected MQTT / Ecowitt source is not delivering data. The relay is kept OFF for safety.":
        "La sorgente MQTT / Ecowitt selezionata non fornisce dati. Per sicurezza l'uscita resta OFF.",
    "Remote sensor timeout": "Timeout sensore remoto",
    "No MQTT / Ecowitt data received in time: using the local ENV III sensor until the remote data comes back.":
        "Nessun dato MQTT / Ecowitt ricevuto in tempo: si usa il sensore locale ENV III finché i dati remoti non riprendono.",
    "Autotuning": "Auto-tune in corso",
    "PID auto-tune running": "Auto-tune PID in corso",
    "Error": "Errore",
    "MQTT problem": "Problema MQTT",
    # home
    "Current": "Attuale",
    "Decrease setpoint": "Diminuisci setpoint",
    "Increase setpoint": "Aumenta setpoint",
    "Thermostat": "Termostato",
    "On \\u2014 tap to switch off": "Acceso \\u2014 tocca per spegnere",
    "Off \\u2014 tap to switch on": "Spento \\u2014 tocca per accendere",
    "Mode": "Modo",
    "Heating or cooling": "Riscaldamento o raffreddamento",
    "Weekly program": "Programma settimanale",
    "Setpoint set by hand \\u00b7 edit the program": "A mano \\u00b7 modifica il programma",
    "Output": "Uscita",
    "cooling active": "raffreddamento",
    "heating active": "riscaldamento",
    "output off": "spenta",
    "Sensor": "Sensore",
    " (fallback)": " (riserva)",
    " (MQTT fallback)": " (riserva MQTT)",
    "fallback": "riserva",
    "fallback (remote data timeout)": "riserva (timeout dati remoti)",
    "selected: ": "selezionato: ",
    "Control": "Regolazione",
    "output ": "uscita ",
    "band ": "banda ",
    "Off": "Spento",
    "Pressure": "Pressione",
    "humidity ": "umidità ",
    # schedule page
    "Previous day": "Giorno precedente",
    "Next day": "Giorno successivo",
    "Weekly schedule": "Programma settimanale",
    "Select the hours, type the temperature and press <b>OK</b>. ":
        "Seleziona le ore, scrivi la temperatura e premi <b>OK</b>. ",
    "Each hour runs from hh:00 to hh:59. The program is used when the setpoint mode is <b>Schedule</b>.":
        "Ogni ora va da hh:00 a hh:59. Il programma si usa quando il modo setpoint è <b>Programma</b>.",
    "NTP synchronized": "Sincronizzato via NTP",
    "Schedule off: the setpoint is set by hand": "Programma spento: il setpoint si imposta a mano",
    "Temperature for the selected hours": "Temperatura per le ore selezionate",
    "All": "Tutte",
    "Copy to": "Copia su",
    "Copy": "Copia",
    "Copy this day to": "Copia questo giorno su",
    "Week overview": "Riepilogo della settimana",
    " hour selected": " ora selezionata",
    " hours selected": " ore selezionate",
    "no hour selected": "nessuna ora selezionata",
    "Monday – Friday": "Lunedì – venerdì",
    "Saturday and Sunday": "Sabato e domenica",
    "All days": "Tutti i giorni",
    "Select one or more hours first": "Seleziona prima una o più ore",
    "Type a temperature": "Scrivi una temperatura",
    "Program not loaded yet": "Programma non ancora caricato",
    " hour": " ora",
    " hours": " ore",
    " set to ": " impostate a ",
    " copied to ": " copiato su ",
    # settings: thermostat
    "Operating mode, control profile and algorithm.": "Modo di funzionamento, profilo e algoritmo di regolazione.",
    "Control profile": "Profilo di regolazione",
    "Each profile keeps its own algorithm, hysteresis, minimum times, PID values, ":
        "Ogni profilo ha il suo algoritmo, isteresi, tempi minimi, valori PID, ",
    "auto-tune options and outputs: choosing a profile loads them, and every change is saved in the active profile. ":
        "opzioni dell'auto-tune e uscite: scegliendo un profilo si caricano i suoi valori, e ogni modifica si salva nel profilo attivo. ",
    "Factory values: <b>Heat pump</b> long minimum times, relay off (the heat pump is driven over MQTT); <b>Boiler</b> and <b>Custom</b> relay on. ":
        "Valori di fabbrica: <b>Pompa di calore</b> tempi minimi lunghi, relè spento (la pompa di calore si comanda via MQTT); <b>Caldaia</b> e <b>Personalizzato</b> relè acceso. ",
    "Switching stops a running auto-tune.": "Il cambio di profilo interrompe un auto-tune in corso.",
    "The relay follows the heating / cooling request. Relay on or off, the request is always published ":
        "Il relè segue la richiesta di riscaldamento / raffreddamento. Con il relè acceso o spento, la richiesta si pubblica sempre ",
    "on MQTT too (<code>relay</code> topic).": "anche su MQTT (topic <code>relay</code>).",
    "A modulating boiler gets the flow temperature computed by the PID (OpenTherm adapter required). ":
        "Una caldaia modulante riceve la temperatura di mandata calcolata dal PID (serve un adattatore OpenTherm). ",
    "In <b>Cooling</b> mode the boiler stays off; the relay and MQTT follow the request.":
        "In <b>Raffreddamento</b> la caldaia resta spenta; il relè e MQTT seguono la richiesta.",
    "Relay threshold": "Soglia di accensione",
    "PID output from which the relay switches on; it switches off 5 points below. ":
        "Uscita del PID a partire dalla quale il relè si accende; si spegne 5 punti più in basso. ",
    "0 = any request. It applies to the <code>relay</code> topic and to the heat request of a zone too.":
        "0 = qualsiasi richiesta. Vale anche per il topic <code>relay</code> e per la richiesta di calore di una zona.",
    "OpenTherm: flow temperature at 0 % PID output. ": "OpenTherm: temperatura di mandata con uscita PID 0 %. ",
    "Below this the boiler is not worth running.": "Più in basso non conviene far funzionare la caldaia.",
    "OpenTherm: flow temperature at 100 % PID output and during the auto-tune. ":
        "OpenTherm: temperatura di mandata con uscita PID 100 % e durante l'auto-tune. ",
    "About 40 ": "Circa 40 ",
    "C for floor heating, 60\\u201370 ": "C per i pannelli radianti, 60\\u201370 ",
    "C for radiators.": "C per i radiatori.",
    "Operating mode": "Modo di funzionamento",
    "<b>Heating</b>: output ON when below the setpoint. <b>Cooling</b>: output ON when above the setpoint.":
        "<b>Riscaldamento</b>: uscita ON sotto il setpoint. <b>Raffreddamento</b>: uscita ON sopra il setpoint.",
    "Control algorithm": "Algoritmo di regolazione",
    "Hysteresis (on/off) or PID with time-proportioning of the relay.": "Isteresi (on/off) oppure PID con modulazione a tempo dell'uscita.",
    "OpenTherm and the radiator valves always use the PID.": "OpenTherm e le valvole dei termosifoni usano sempre il PID.",
    "Total switching band centred on the setpoint (heating: ON at setpoint \\u2212 H/2, OFF at setpoint + H/2).":
        "Banda totale di commutazione centrata sul setpoint (riscaldamento: ON a setpoint \\u2212 H/2, OFF a setpoint + H/2).",
    "Minimum on time": "Tempo minimo ON",
    "Anti short-cycle protection: the output stays ON at least this long (not applied on faults).":
        "Protezione dai cicli brevi: l'uscita resta ON almeno per questo tempo (non vale in caso di guasto).",
    "Minimum off time": "Tempo minimo OFF",
    "The output stays OFF at least this long before switching on again (also after boot).":
        "L'uscita resta OFF almeno per questo tempo prima di riaccendersi (anche dopo l'avvio).",
    "Setpoint maximum": "Setpoint massimo",
    "Upper limit of the setpoint and of the weekly program: 35 ": "Limite superiore del setpoint e del programma settimanale: 35 ",
    "C for rooms, ": "C per gli ambienti, ",
    "up to 90 ": "fino a 90 ",
    "C to control a water temperature (e.g. a buffer tank).": "C per regolare una temperatura dell'acqua (ad esempio un accumulo).",
    # settings: PID
    "Used when the control algorithm is <b>PID</b>; values of the active control profile. Units: Kp 1/":
        "Si usa quando l'algoritmo è <b>PID</b>; valori del profilo di regolazione attivo. Unità: Kp 1/",
    "C; output 0\\u2013100 % of the cycle time.": "C; uscita 0\\u2013100 % del tempo di ciclo.",
    "Start auto-tune": "Avvia auto-tune",
    "Start PID auto-tune": "Avvia l'auto-tune PID",
    "The relay will be cycled around the current setpoint to measure the response of your system: ":
        "L'uscita verrà accesa e spenta attorno al setpoint attuale per misurare la risposta dell'impianto: ",
    " cycles, the first one discarded. ": " cicli, il primo scartato. ",
    "This can take several hours": "Può richiedere diverse ore",
    " (each cycle up to ": " (ogni ciclo fino a ",
    " h with the limits set)": " h con i limiti impostati)",
    "Keep the setpoint close to the usual operating temperature and avoid changing it meanwhile.":
        "Tieni il setpoint vicino alla temperatura abituale ed evita di cambiarlo durante la prova.",
    "Start": "Avvia",
    "Auto-tune requested": "Auto-tune richiesto",
    "Stop": "Ferma",
    "Kp (proportional)": "Kp (proporzionale)",
    "Ki (integral)": "Ki (integrale)",
    "Kd (derivative)": "Kd (derivativo)",
    "PID cycle time": "Tempo di ciclo PID",
    "Usable output": "Uscita utilizzabile",
    "only 0 or 100 %": "solo 0 o 100 %",
    "only 0, ": "solo 0, ",
    " or 100 %": " o 100 %",
    "With the minimum on / off times of the Thermostat card: a pulse shorter than the minimum on time is skipped, ":
        "Con i tempi minimi ON / OFF della scheda Termostato: un impulso più breve del tempo minimo ON viene saltato, ",
    "a pause shorter than the minimum off time keeps the output on. Below this range the output stays off, above it stays on for the whole cycle.":
        "una pausa più breve del tempo minimo OFF lascia l'uscita accesa. Sotto questo intervallo l'uscita resta spenta, sopra resta accesa per tutto il ciclo.",
    "<span>With these minimum times the PID can only switch the output on or off for the whole cycle. ":
        "<span>Con questi tempi minimi il PID può solo accendere o spegnere l'uscita per tutto il ciclo. ",
    "Use a cycle time of at least three times <i>minimum on + minimum off</i>, or shorter minimum times.</span>":
        "Usa un tempo di ciclo di almeno tre volte <i>tempo minimo ON + tempo minimo OFF</i>, oppure tempi minimi più brevi.</span>",
    "Period of the relay time-proportioning (e.g. 50 % = ON for half of the cycle). ":
        "Periodo della modulazione a tempo (ad esempio 50 % = ON per metà del ciclo). ",
    "Radiator valves: a new opening at most once per cycle, so that their batteries last; closed and fully open at once.":
        "Valvole dei termosifoni: una nuova apertura al massimo una volta per ciclo, perché le batterie durino; chiusura e apertura totale subito.",
    # radiator valves (valves.yaml)
    " valve": " valvola",
    " valves": " valvole",
    " \\u00b7 room ": " \\u00b7 stanza ",
    " ago": " fa",
    " s ago": " s fa",
    ": it keeps its last position. CoperniTherm tries again by itself.": ": resta nell\u2019ultima posizione. CoperniTherm riprova da solo.",
    ": update it with the Shelly app, older firmware runs down the batteries in this mode.</span>":
        ": aggiornala con l\u2019app Shelly, i firmware precedenti scaricano le batterie in questa modalità.</span>",
    "A valve moved by hand gets its position back within 30 minutes. The temperature measured next to the radiator is shown to compare it with the room: it is never used to regulate.":
        "Una valvola spostata a mano torna nella sua posizione entro 30 minuti. La temperatura misurata vicino al termosifone è mostrata per confrontarla con la stanza: non serve mai a regolare.",
    "Address": "Indirizzo",
    "As the valve reports them.": "Come li riporta la valvola.",
    "Calibrate": "Calibra",
    "Details": "Dettagli",
    "Errors": "Errori",
    "Forget ": "Dimentica ",
    "Forget": "Dimentica",
    "It regulates itself again, if it can be reached, and leaves this list.": "Torna a regolarsi da sola, se è raggiungibile, ed esce da questo elenco.",
    "Last answer": "Ultima risposta",
    "Last problem": "Ultimo problema",
    "Looking for valves\\u2026": "Cerco le valvole\\u2026",
    "Model and firmware": "Modello e firmware",
    "Name": "Nome",
    "No valve could be paired: put it in Bluetooth pairing mode, then press Pair again.":
        "Nessuna valvola abbinata: mettila in modalità di abbinamento Bluetooth, poi premi di nuovo Abbina.",
    "No valve heard: check its batteries and its distance.": "Nessuna valvola ricevuta: controlla le batterie e la distanza.",
    "No valves paired yet.": "Ancora nessuna valvola abbinata.",
    "No valves paired": "Nessuna valvola abbinata",
    "Not sent to the thermostat": "Non inviato al termostato",
    "Off: they regulate themselves again. It switches on once a valve is paired in <a href=\"#settings/valves\">Valves</a>.":
        "Spento: tornano a regolarsi da sole. Si accende dopo aver abbinato una valvola in <a href=\"#settings/valves\">Valvole</a>.",
    "PIN of the valve": "PIN della valvola",
    "PIN: up to 6 digits": "PIN: al massimo 6 cifre",
    "Pair a valve": "Abbina una valvola",
    "Pair": "Abbina",
    "Paired.": "Abbinata.",
    "Paired: ": "Abbinata: ",
    "Pairing with ": "Abbinamento con ",
    "Pairing": "Abbinamento",
    "Pairing\\u2026": "Abbinamento\\u2026",
    "Put the valve in Bluetooth pairing mode (see Shelly\\u2019s instructions), then press <b>Pair</b>.":
        "Metti la valvola in modalità di abbinamento Bluetooth (vedi le istruzioni Shelly), poi premi <b>Abbina</b>.",
    "Put the valve in Bluetooth pairing mode (see Shelly\\u2019s instructions).":
        "Metti la valvola in modalità di abbinamento Bluetooth (vedi le istruzioni Shelly).",
    "Radiator valves": "Valvole dei termosifoni",
    "Shelly BLU TRV over Bluetooth, without a gateway: up to 6, all in the room of this thermostat. ":
        "Shelly BLU TRV via Bluetooth, senza gateway: fino a 6, tutte nella stanza di questo termostato. ",
    "Shelly BLU TRV valves over Bluetooth open as much as the PID asks. ":
        "Le valvole Shelly BLU TRV via Bluetooth si aprono quanto chiede il PID. ",
    "Shown here and on MQTT.": "Mostrato qui e su MQTT.",
    "Six valves are already paired: forget one first.": "Sei valvole sono già abbinate: prima dimenticane una.",
    "output off": "uscita spenta",
    "The PIN set on the valve with the Shelly app.": "Il PIN impostato sulla valvola con l\u2019app Shelly.",
    "The valve asks for its PIN.": "La valvola chiede il suo PIN.",
    "The valve refused the pairing. Reset it to factory settings following Shelly\\u2019s instructions, then pair again.":
        "La valvola ha rifiutato l\u2019abbinamento. Riportala alle impostazioni di fabbrica seguendo le istruzioni Shelly, poi abbinala di nuovo.",
    "Valve not reachable": "Valvola non raggiungibile",
    "Valves of this room": "Valvole di questa stanza",
    "Valves": "Valvole",
    "With <b>Radiator valves</b> on in <a href=\"#settings/outputs\">Outputs</a> they open as much as the PID asks; off, they regulate themselves again. ":
        "Con <b>Valvole dei termosifoni</b> acceso in <a href=\"#settings/outputs\">Uscite</a> si aprono quanto chiede il PID; spento, tornano a regolarsi da sole. ",
    "battery ": "batteria ",
    "in position": "in posizione",
    "moving": "in movimento",
    "calibrating": "in calibrazione",
    "waiting": "in attesa",
    "forgetting": "in uscita",
    "not reachable": "non raggiungibile",
    "self-regulating": "si regola da sola",
    "valve ": "valvola ",
    "valves ": "valvole ",
    "PID output": "Uscita PID",
    "Auto-tune (relay method)": "Auto-tune (metodo a relè)",
    "Tuning rule": "Regola di taratura",
    "Tyreus-Luyben is conservative and suits room heating; Ziegler-Nichols is faster but overshoots.":
        "Tyreus-Luyben è prudente e adatta al riscaldamento degli ambienti; Ziegler-Nichols è più rapida ma supera il setpoint.",
    "Noise band": "Banda di rumore",
    "Relay switches at setpoint \\u00b1 noise band; must be larger than the sensor noise.":
        "L'uscita commuta a setpoint \\u00b1 banda; deve essere più ampia del rumore del sensore.",
    "Measured cycles": "Cicli misurati",
    "Oscillation cycles averaged for the result (1\\u20135). One more cycle is run first and discarded. ":
        "Cicli di oscillazione mediati per il risultato (1\\u20135). Prima se ne esegue uno in più, che viene scartato. ",
    "More cycles = more accurate, longer test.": "Più cicli = risultato più preciso, prova più lunga.",
    "Max rise time": "Salita massima",
    "Longest wait for the temperature to rise above setpoint + band. The test fails if exceeded.":
        "Attesa massima perché la temperatura salga sopra setpoint + banda. Se viene superata la prova fallisce.",
    "Max fall time": "Discesa massima",
    "Longest wait for the temperature to fall below setpoint \\u2212 band. Slow, well insulated houses need more.":
        "Attesa massima perché la temperatura scenda sotto setpoint \\u2212 banda. Le case lente e ben isolate richiedono di più.",
    "Status": "Stato",
    # settings: temperature source
    "Temperature source": "Sorgente temperatura",
    "Where the room temperature comes from: the local M5Stack ENV III (SHT30 + QMP6988 on I\\u00b2C; ":
        "Da dove arriva la temperatura ambiente: il sensore locale M5Stack ENV III (SHT30 + QMP6988 su I\\u00b2C; ",
    "on the Shelly on the Grove connector of the OpenTherm adapter v2.0), an external device publishing JSON <code>{\"temperature\": 21.5, \"humidity\": 45, \"pressure\": 1013.2}</code> ":
        "sulla Shelly sul connettore Grove dell'adattatore OpenTherm v2.0), un dispositivo esterno che pubblica JSON <code>{\"temperature\": 21.5, \"humidity\": 45, \"pressure\": 1013.2}</code> ",
    "on an MQTT topic (humidity and pressure optional), or an <b>Ecowitt</b> gateway, which sends its data directly to the thermostat ":
        "su un topic MQTT (umidità e pressione facoltative), oppure un gateway <b>Ecowitt</b>, che invia i dati direttamente al termostato ",
    "(HTTP, no broker needed) or through MQTT. ": "(HTTP, senza broker) o tramite MQTT. ",
    "With a remote source selected, the local ENV III (if present) takes over when no data arrives within the timeout; ":
        "Con una sorgente remota, se non arrivano dati entro il timeout subentra l'ENV III locale (se presente); ",
    "without a local sensor the relay is switched off.": "senza sensore locale l'uscita viene spenta.",
    "MQTT sensor topic": "Topic sensore MQTT",
    "Topic of the external sensor (wildcards + and # allowed).": "Topic del sensore esterno (ammessi i caratteri jolly + e #).",
    "Maximum age of the MQTT / Ecowitt data. Older data = not available ":
        "Età massima dei dati MQTT / Ecowitt. Dati più vecchi = non disponibili ",
    "(local ENV III used if present, otherwise relay OFF).": "(si usa l'ENV III locale se presente, altrimenti uscita OFF).",
    "IP of this thermostat": "IP di questo termostato",
    "/data/report/ (any path works)": "/data/report/ (va bene qualsiasi percorso)",
    "shorter than the remote sensor timeout": "minore del timeout del sensore remoto",
    "shorter than ": "minore di ",
    " seconds": " secondi",
    "Gateway settings": "Impostazioni del gateway",
    "In the web UI of the gateway: <i>Weather Services \\u2192 Customized</i> (or <i>DIY Upload Servers</i> in the WS View app). ":
        "Nell'interfaccia web del gateway: <i>Weather Services \\u2192 Customized</i> (oppure <i>DIY Upload Servers</i> nell'app WS View). ",
    "The upload interval must be shorter than the <b>Remote sensor timeout</b> set above, otherwise the data expire between two uploads.":
        "L'intervallo di invio deve essere minore del <b>Timeout sensore remoto</b> impostato sopra, altrimenti i dati scadono tra un invio e l'altro.",
    "Ecowitt gateway": "Gateway Ecowitt",
    "Ecowitt temperature sensor": "Sensore di temperatura Ecowitt",
    "<b>Gateway</b>: sensor built into the gateway (tempinf / humidityin). ":
        "<b>Gateway</b>: sensore interno del gateway (tempinf / humidityin). ",
    "<b>CH1\\u2026CH8</b>: external WN31 / WH31 sensors (temp1f\\u2026temp8f). <b>Outdoor array</b>: weather station (tempf). ":
        "<b>CH1\\u2026CH8</b>: sensori esterni WN31 / WH31 (temp1f\\u2026temp8f). <b>Stazione esterna</b>: stazione meteo (tempf). ",
    "<b>WN34</b>: temperature-only probes (tf_ch1\\u2026tf_ch8), for example on the flow pipe or in a storage tank.":
        "<b>WN34</b>: sonde di sola temperatura (tf_ch1\\u2026tf_ch8), per esempio sul tubo di mandata o in un accumulo.",
    # ---- zones
    "Thermostat off: no heat for the zones": "Termostato spento: niente calore per le zone",
    "This thermostat drives the boiler for every zone: while it is off, the boiler stays off.":
        "Questo termostato comanda la caldaia per tutte le zone: finch\u00e9 \u00e8 spento, la caldaia resta spenta.",
    "Boiler thermostat": "Termostato della caldaia",
    "It follows the requests of the zones: the setpoint and the schedule of this page have no effect (its own room is not a zone).":
        "Segue le richieste delle zone: il setpoint e il programma di questa pagina non hanno effetto (la sua stanza non \u00e8 una zona).",
    "No temperature data for the own room": "Nessun dato di temperatura per la propria stanza",
    "The zones go on, the own room is not counted. If this thermostat has no sensor, switch off \\u201cOwn room is a zone\\u201d in Settings.":
        "Le zone continuano, la propria stanza non conta. Se questo termostato non ha un sensore, spegni \\u201cStanza propria come zona\\u201d nelle impostazioni.",
    "Zones without data": "Zone senza dati",
    ": no message for more than 2 minutes. Their requests are not counted.": ": nessun messaggio da pi\u00f9 di 2 minuti. Le loro richieste non contano.",
    "Zones": "Zone",
    "One thermostat per room and one boiler. Each <b>room</b> thermostat opens its own zone valve and sends its ":
        "Un termostato per stanza e una sola caldaia. Ogni termostato di <b>stanza</b> apre la sua valvola di zona e invia la sua ",
    "request of heat; the thermostat wired to the <b>boiler</b> switches it on while at least one room asks. ":
        "richiesta di calore; il termostato collegato alla <b>caldaia</b> la tiene accesa finch\u00e9 almeno una stanza lo chiede. ",
    "The messages travel on MQTT: all the thermostats must use the same broker, or the <b>MQTT server</b> of the one at the boiler, ":
        "I messaggi viaggiano su MQTT: tutti i termostati devono usare lo stesso broker, oppure il <b>server MQTT</b> di quello della caldaia, ",
    "and the same <b>Topic prefix</b> (it is so by default).": "e lo stesso <b>Prefisso topic</b> (di default \u00e8 gi\u00e0 cos\u00ec).",
    "No zones yet: switch on \\u201cHeat request to boiler\\u201d on the thermostats of the rooms, and check that the topic prefix is the same.":
        "Ancora nessuna zona: accendi \\u201cRichiesta calore alla caldaia\\u201d sui termostati delle stanze e controlla che il prefisso topic sia lo stesso.",
    "Topic of this zone": "Topic di questa zona",
    "Topics of the zones": "Topic delle zone",
    "asks for heat": "chiede calore",
    "satisfied": "a temperatura",
    "no data": "nessun dato",
    "other mode": "altro modo",
    "Temperature / setpoint, request, time since the last message. A zone silent for 2 minutes is not counted; ":
        "Temperatura / setpoint, richiesta, tempo dall'ultimo messaggio. Una zona silenziosa da 2 minuti non conta; ",
    "without messages the boiler stays off.": "senza messaggi la caldaia resta spenta.",
    "Zone status": "Stato delle zone",
    "This thermostat is in a room": "Questo termostato \u00e8 in una stanza",
    "Heat request to boiler": "Richiesta calore alla caldaia",
    "Sends the request of this room (and its temperature) to the thermostat of the boiler, every 30 seconds and at every change. ":
        "Invia la richiesta di questa stanza (e la sua temperatura) al termostato della caldaia, ogni 30 secondi e a ogni cambiamento. ",
    "In the list of the zones it has the <b>Name</b> set in <a href=\"#settings/system\">System</a>.":
        "Nell'elenco delle zone ha il <b>Nome</b> impostato in <a href=\"#settings/system\">Sistema</a>.",
    "This thermostat drives the boiler": "Questo termostato comanda la caldaia",
    "Zone control": "Controllo a zone",
    "The outputs of this thermostat follow the requests of the zones. Its own room can be a zone too, with the switch <b>Own room is a zone</b> that appears here. ":
        "Le uscite di questo termostato seguono le richieste delle zone. Anche la sua stanza pu\u00f2 essere una zona, con l'interruttore <b>Stanza propria come zona</b> che compare qui. ",
    "Only on the thermostat of the boiler.": "Solo sul termostato della caldaia.",
    "Own room is a zone": "Stanza propria come zona",
    "<b>On</b>: its own room counts too, with its sensor and setpoint. <b>Off</b>: it only drives the boiler, and needs no sensor.":
        "<b>Acceso</b>: conta anche la sua stanza, con il suo sensore e il suo setpoint. <b>Spento</b>: comanda solo la caldaia e non ha bisogno di un sensore.",
    "Valve opening time": "Tempo apertura valvole",
    "The boiler starts only after a zone has been asking for this long, so that its valve is open. ":
        "La caldaia parte solo dopo che una zona chiede calore da questo tempo, cos\u00ec la sua valvola \u00e8 aperta. ",
    "Thermoelectric heads take about 3 minutes; 0 = no wait.": "Le testine elettrotermiche impiegano circa 3 minuti; 0 = nessuna attesa.",
    "<span>MQTT is off: the messages of the zones cannot travel. Set up the <b>MQTT broker</b> in the <a href=\"#settings/mqtt\">MQTT</a> section.</span>":
        "<span>MQTT \u00e8 spento: i messaggi delle zone non possono viaggiare. Configura il <b>Broker MQTT</b> nella sezione <a href=\"#settings/mqtt\">MQTT</a>.</span>",
    # ---- login of the web UI
    "Web login": "Login WebUI",
    "Two passwords for this web UI. <b>Installer</b>: the whole page, its commands and the firmware upload. ":
        "Due password per questa WebUI. <b>Installatore</b>: tutta la pagina, i suoi comandi e il caricamento del firmware. ",
    "<b>User</b>, optional: Home and Schedule only, and the thermostat refuses the rest. Without the installer password anybody on the network can use the page. ":
        "<b>Utente</b>, facoltativa: solo Home e Programma, il resto viene rifiutato dal termostato. Senza la password installatore chiunque nella rete pu\u00f2 usare la pagina. ",
    "The login does not encrypt the connection, and does not cover the MQTT server nor the Ecowitt HTTP receiver.":
        "Il login non cifra la connessione e non protegge il server MQTT n\u00e9 il ricevitore HTTP Ecowitt.",
    "Password: only letters without accents, digits and common symbols": "Password: solo lettere senza accenti, cifre e simboli comuni",
    "Installer password": "Password installatore",
    "Write-only. Clear it to switch the login off. After a change the page asks for the new one. ":
        "Solo scrittura. Cancellala per spegnere il login. Dopo una modifica la pagina chiede quella nuova. ",
    "If you forget it: factory reset with the button on the device.":
        "Se la dimentichi: reset di fabbrica con il pulsante sul dispositivo.",
    "Remove the installer password? Anybody on the network will be able to use this web UI.":
        "Togliere la password installatore? Chiunque nella rete potr\u00e0 usare questa WebUI.",
    "Installer password saved": "Password installatore salvata",
    "Login switched off": "Login spento",
    "User password": "Password utente",
    "Optional: opens Home and Schedule only. Different from the installer one. ":
        "Facoltativa: apre solo Home e Programma. Diversa da quella dell'installatore. ",
    "The user can change it from the Home page.": "L'utente pu\u00f2 cambiarla dalla pagina Home.",
    "Remove the user password? Only the installer password will open the page.":
        "Togliere la password utente? Solo la password installatore aprir\u00e0 la pagina.",
    "User password saved": "Password utente salvata",
    "User password removed": "Password utente tolta",
    # login of the page, user role, change of the user password
    "Log in": "Accedi",
    "Log out": "Esci",
    "Wrong password.": "Password errata.",
    "Too many wrong passwords: wait 30 seconds.": "Troppe password errate: attendi 30 secondi.",
    "The thermostat does not answer.": "Il termostato non risponde.",
    "The thermostat does not answer": "Il termostato non risponde",
    "log in again": "accedi di nuovo",
    "only with the installer password": "solo con la password installatore",
    "Only with the installer password": "Solo con la password installatore",
    "Change password": "Cambia password",
    "The password of this page for Home and Schedule.": "La password di questa pagina per Home e Programma.",
    "Current password": "Password attuale",
    "New password": "Nuova password",
    "New password again": "Ripeti la nuova password",
    "Save": "Salva",
    "Fill in the fields.": "Compila i campi.",
    "The two new passwords are different.": "Le due nuove password sono diverse.",
    "Only letters without accents, digits and common symbols, up to 64.": "Solo lettere senza accenti, cifre e simboli comuni, fino a 64.",
    "Current password wrong, or new password not allowed.": "Password attuale errata, o nuova password non ammessa.",
    "Password changed": "Password cambiata",
    # name of the thermostat (System), logs inside System, calibration of a valve
    "Shown at the top of the page and in the list of the zones. Empty = name of the device.":
        "Mostrato in cima alla pagina e nell'elenco delle zone. Vuoto = nome del dispositivo.",
    "Dining room": "Sala da pranzo",
    "Messages of the thermostat, live: useful during an update or a restart.":
        "Messaggi del termostato, in diretta: utili durante un aggiornamento o un riavvio.",
    "Calibrating\\u2026": "Calibrazione\\u2026",
    "Ecowitt pressure": "Pressione Ecowitt",
    "<b>Relative</b>: sea-level value as calibrated in the gateway (baromrelin). ":
        "<b>Relativa</b>: valore al livello del mare, come calibrato nel gateway (baromrelin). ",
    "<b>Absolute</b>: station pressure (baromabsin).": "<b>Assoluta</b>: pressione della stazione (baromabsin).",
    "Ecowitt over HTTP (no broker needed)": "Ecowitt via HTTP (senza broker)",
    "HTTP receiver": "Ricevitore HTTP",
    "The gateway sends its data straight to the thermostat (Ecowitt protocol, HTTP POST).":
        "Il gateway invia i dati direttamente al termostato (protocollo Ecowitt, HTTP POST).",
    "HTTP port": "Porta HTTP",
    "Port 80 is used by this web UI: use another one (default 8080).": "La porta 80 è usata da questa interfaccia: usarne un'altra (predefinita 8080).",
    "Receiver status": "Stato del ricevitore",
    "Ecowitt over MQTT (optional)": "Ecowitt via MQTT (facoltativo)",
    "Ecowitt topic": "Topic Ecowitt",
    "Topic set in the MQTT settings of the gateway (leave empty if the HTTP receiver is used). ":
        "Topic impostato nelle impostazioni MQTT del gateway (lasciare vuoto se si usa il ricevitore HTTP). ",
    "The payload <code>tempinf=74.66&amp;baromrelin=30.059&amp;\\u2026</code> is in ":
        "Il payload <code>tempinf=74.66&amp;baromrelin=30.059&amp;\\u2026</code> è in ",
    "F / inHg and is converted to ": "F / inHg e viene convertito in ",
    "C / hPa.": "C / hPa.",
    "Calibration offsets": "Offset di calibrazione",
    "ENV III temperature offset": "Offset temperatura ENV III",
    "ENV III humidity offset": "Offset umidità ENV III",
    "MQTT / Ecowitt temperature offset": "Offset temperatura MQTT / Ecowitt",
    "MQTT / Ecowitt humidity offset": "Offset umidità MQTT / Ecowitt",
    "Atmospheric pressure": "Pressione atmosferica",
    "Altitude": "Altitudine",
    "Height of the installation above sea level, used to reduce an absolute pressure to sea level (not applied to the Ecowitt data).":
        "Quota dell'installazione sul livello del mare, per ridurre al livello del mare una pressione assoluta (non si applica ai dati Ecowitt).",
    "<span>Altitude is 0 m: the sea-level switches have no effect until the altitude is set.</span>":
        "<span>L'altitudine è 0 m: gli interruttori del livello del mare non hanno effetto finché non si imposta l'altitudine.</span>",
    "Sea-level pressure: ENV III": "Pressione al livello del mare: ENV III",
    "The QMP6988 measures the absolute (station) pressure. Enable to show it reduced to sea level, as in weather reports.":
        "Il QMP6988 misura la pressione assoluta (della stazione). Attivare per mostrarla ridotta al livello del mare, come nei bollettini meteo.",
    "Sea-level pressure: MQTT JSON": "Pressione al livello del mare: MQTT JSON",
    "Enable only if the external sensor sends the absolute pressure; leave off if it already sends the sea-level value. ":
        "Attivare solo se il sensore esterno invia la pressione assoluta; lasciare spento se invia già il valore al livello del mare. ",
    "For an Ecowitt gateway use the <b>Ecowitt pressure</b> selection instead.":
        "Per un gateway Ecowitt usare invece la scelta <b>Pressione Ecowitt</b>.",
    "Live readings (raw, before offsets and corrections)": "Letture in tempo reale (grezze, prima di offset e correzioni)",
    "Active sensor": "Sensore attivo",
    "Pressure in use": "Pressione in uso",
    "Value shown on the Home page, after the sea-level settings. Without pressure from the remote source the ENV III value is used.":
        "Valore mostrato nella pagina Home, dopo le impostazioni del livello del mare. Senza pressione dalla sorgente remota si usa quella dell'ENV III.",
    " (abs.)": " (ass.)",
    # settings: MQTT
    "MQTT broker": "Broker MQTT",
    "Custom topics for readings, relay state and full configuration; every payload is a JSON object. Home Assistant keeps using the native ESPHome API. ":
        "Topic personalizzati per letture, stato dell'uscita e configurazione completa; ogni payload è un oggetto JSON. Home Assistant continua a usare l'API nativa di ESPHome. ",
    "Changes are applied automatically a couple of seconds after editing.": "Le modifiche si applicano da sole un paio di secondi dopo.",
    "MQTT enabled": "MQTT abilitato",
    "Broker address": "Indirizzo del broker",
    "Host name or IP address (a port can be appended: host:1883). ": "Nome host o indirizzo IP (si può aggiungere la porta: host:1883). ",
    "Leave empty when the <b>MQTT server</b> below runs on this thermostat: it connects to itself (127.0.0.1).":
        "Lasciare vuoto quando il <b>Server MQTT</b> qui sotto è acceso su questo termostato: si collega a sé stesso (127.0.0.1).",
    # inverted relay
    "Inverted relay": "Relè invertito",
    " (inverted)": " (invertito)",
    "<b>Off</b>: the contact closes when heating / cooling is requested. ":
        "<b>Spento</b>: il contatto si chiude quando c'è richiesta di riscaldamento / raffreddamento. ",
    "<b>On</b>: the contact opens on request, for normally-open zone valves (closed when powered) or a normally-closed wiring. ":
        "<b>Acceso</b>: il contatto si apre sulla richiesta, per le valvole di zona normalmente aperte (chiuse quando alimentate) o un cablaggio sul contatto normalmente chiuso. ",
    "Same for every profile; faults, boot and updates leave the output in its \\u201cno request\\u201d state. ":
        "Vale per tutti i profili; guasti, avvio e aggiornamenti lasciano l'uscita nello stato \\u201cnessuna richiesta\\u201d. ",
    "Output and Relay always show the request, not the contact.": "Uscita e Relè mostrano sempre la richiesta, non il contatto.",
    # built-in MQTT server
    "MQTT server": "Server MQTT",
    "MQTT server problem": "Problema del server MQTT",
    "A small MQTT broker built into the thermostat, for houses without one: enable it on <b>one</b> ":
        "Un piccolo broker MQTT dentro il termostato, per le case che non ne hanno uno: va acceso su <b>un solo</b> ",
    "thermostat only. The Ecowitt gateway and the other thermostats connect to it; this thermostat connects to itself. ":
        "termostato. Il gateway Ecowitt e gli altri termostati si collegano a lui; questo termostato si collega a sé stesso. ",
    "Messages are delivered at QoS 0, only to who is connected: the retain flag is ignored.":
        "I messaggi sono consegnati con QoS 0, solo a chi è collegato: il flag retain viene ignorato.",
    "Running": "In funzione",
    "none": "nessuno",
    "not needed": "non servono",
    "username / password set here": "utente e password impostati qui",
    "This thermostat": "Questo termostato",
    "MQTT enabled, broker address empty": "MQTT abilitato, indirizzo del broker vuoto",
    "Other thermostats": "Altri termostati",
    ", port ": ", porta ",
    ", credentials: ": ", credenziali: ",
    "Ecowitt gateway (MQTT)": "Gateway Ecowitt (MQTT)",
    "as in \\u201cEcowitt topic\\u201d": "come in \\u201cTopic Ecowitt\\u201d",
    ", interval shorter than ": ", intervallo minore di ",
    "Gateways without MQTT": "Gateway senza MQTT",
    "HTTP upload to ": "invio HTTP a ",
    ", passed on to the others on the Ecowitt topic": ", inoltrato agli altri sul topic Ecowitt",
    "How to connect": "Come collegarsi",
    "Reserve the IP address of this thermostat in the router (DHCP reservation): ":
        "Riservare nel router l'indirizzo IP di questo termostato (prenotazione DHCP): ",
    "the other thermostats and the gateway find the server by its address. All thermostats use the same <b>Ecowitt topic</b>, ":
        "gli altri termostati e il gateway trovano il server tramite il suo indirizzo. Tutti i termostati usano lo stesso <b>Topic Ecowitt</b>, ",
    "each one selects its own sensor (CH1\\u2026CH8).": "ognuno sceglie il proprio sensore (CH1\\u2026CH8).",
    "Accepts MQTT 3.1, 3.1.1 and 5 clients on the LAN.": "Accetta client MQTT 3.1, 3.1.1 e 5 sulla rete locale.",
    "Default 1883. Not 80 (web UI) nor the Ecowitt HTTP port.": "Predefinita 1883. Non la 80 (WebUI) né la porta HTTP Ecowitt.",
    "Empty = anonymous access. When set, every client must log in with it (this thermostat does it by itself).":
        "Vuoto = accesso anonimo. Se impostato, ogni client deve autenticarsi (questo termostato lo fa da solo).",
    "Connected clients": "Client collegati",
    "<span>The MQTT client of this thermostat is off: ": "<span>Il client MQTT di questo termostato è spento: ",
    "switch on <b>MQTT enabled</b> (broker address empty) to let it use the server too.</span>":
        "accendere <b>MQTT abilitato</b> (indirizzo del broker vuoto) perché usi anche lui il server.</span>",
    "Usually 1883 (plain) or 8883 (TLS).": "Di solito 1883 (in chiaro) o 8883 (TLS).",
    "Username": "Utente",
    "Write-only: the stored password is never shown.": "Solo scrittura: la password salvata non viene mai mostrata.",
    "Security": "Sicurezza",
    "<b>CA bundle</b>: brokers with a certificate from a public CA. <b>Custom CA</b>: certificate compiled into the firmware (tstat_mqtt_ca.h). <b>Insecure</b>: encrypted, server not verified.":
        "<b>Bundle CA</b>: broker con certificato di una CA pubblica. <b>CA personalizzata</b>: certificato compilato nel firmware (tstat_mqtt_ca.h). <b>Non sicuro</b>: cifrato, server non verificato.",
    "Verify hostname": "Verifica hostname",
    "Check that the broker certificate matches the address (TLS only).": "Controlla che il certificato del broker corrisponda all'indirizzo (solo TLS).",
    "Empty = device name.": "Vuoto = nome del dispositivo.",
    "Topic prefix": "Prefisso topic",
    "Root of the topics, with one or more levels: the same on all the thermostats of one heating system. ":
        "Radice dei topic, a uno o pi\u00f9 livelli: la stessa su tutti i termostati dello stesso impianto. ",
    "Empty = <code>copernitherm</code>.": "Vuoto = <code>copernitherm</code>.",
    "Topic name": "Nome topic",
    "This thermostat, after the prefix. Empty = device name.": "Questo termostato, dopo il prefisso. Vuoto = nome del dispositivo.",
    "Publish interval": "Intervallo di pubblicazione",
    "<code>/state</code>, <code>/status</code> and the single topics (<code>/relay</code>, <code>/temperature</code>, \\u2026) ":
        "<code>/state</code>, <code>/status</code> e i topic singoli (<code>/relay</code>, <code>/temperature</code>, \\u2026) ",
    "are published at every change and repeated at this interval. No message is retained by the broker.":
        "si pubblicano a ogni cambiamento e si ripetono a questo intervallo. Nessun messaggio resta conservato (retained) nel broker.",
    "Reconnect": "Riconnetti",
    "Reconnecting": "Riconnessione",
    "Topics": "Topic",
    "all live values": "tutti i valori in tempo reale",
    "all parameters": "tutti i parametri",
    "relay changes, auto-tune results, overheat, command acks": "cambi dell'uscita, risultati auto-tune, surriscaldamento, conferme dei comandi",
    "write one parameter: 21.5 or {\"setpoint\":21.5}": "scrive un parametro: 21.5 oppure {\"setpoint\":21.5}",
    "several parameters: {\"setpoint\":21.5,\"mode\":\"heat\"}": "più parametri: {\"setpoint\":21.5,\"mode\":\"heat\"}",
    "/set/<key>  or  /<key>/set": "/set/<key>  oppure  /<key>/set",
    # settings: schedule and clock
    "Schedule and clock": "Programma e orologio",
    "<b>Manual</b>: the setpoint is set by hand. <b>Schedule</b>: the setpoint follows the ":
        "<b>Manuale</b>: il setpoint si imposta a mano. <b>Programma</b>: il setpoint segue il ",
    "weekly program of the <a href=\"#schedule\">Schedule</a> page; a change by hand lasts until the next change of the program. ":
        "programma settimanale della pagina <a href=\"#schedule\">Programma</a>; una modifica a mano dura fino al cambio successivo del programma. ",
    "The program needs the time: from the NTP server or, without NTP, from an Ecowitt gateway.":
        "Il programma ha bisogno dell'ora: dal server NTP oppure, senza NTP, da un gateway Ecowitt.",
    "Setpoint mode": "Modo setpoint",
    "Schedule status": "Stato programma",
    "NTP server": "Server NTP",
    "Host name or IP address, e.g. <code>pool.ntp.org</code>, <code>it.pool.ntp.org</code> or the IP of the local router.":
        "Nome host o indirizzo IP, ad esempio <code>pool.ntp.org</code>, <code>it.pool.ntp.org</code> o l'IP del router di casa.",
    "Time zone": "Fuso orario",
    "POSIX time zone with daylight saving rules. Italy / central Europe: <code>CET-1CEST,M3.5.0,M10.5.0/3</code>; ":
        "Fuso orario POSIX con le regole dell'ora legale. Italia / Europa centrale: <code>CET-1CEST,M3.5.0,M10.5.0/3</code>; ",
    "UK: <code>GMT0BST,M3.5.0/1,M10.5.0</code>; US Eastern: <code>EST5EDT,M3.2.0,M11.1.0</code>.":
        "Regno Unito: <code>GMT0BST,M3.5.0/1,M10.5.0</code>; USA costa est: <code>EST5EDT,M3.2.0,M11.1.0</code>.",
    "Device time": "Ora del dispositivo",
    "Time source": "Origine dell'ora",
    # settings: Shelly input and protection
    "Input and protection": "Ingresso e protezione",
    "The <b>SW</b> terminal can switch the thermostat on and off. ": "Il morsetto <b>SW</b> può accendere e spegnere il termostato. ",
    "The internal NTC protects the device: above the trip temperature (75 ": "L'NTC interno protegge il dispositivo: sopra la soglia di intervento (75 ",
    "C by default) the relay is forced OFF ": "C di default) il relè viene forzato OFF ",
    "until the temperature drops below the release value (65 ": "finché la temperatura non scende sotto il valore di rilascio (65 ",
    "C).": "C).",
    "Switch input mode": "Modo ingresso SW",
    "<b>On/off switch</b>: closed = thermostat on, open = off. ": "<b>Interruttore on/off</b>: chiuso = termostato acceso, aperto = spento. ",
    "<b>Push button</b>: each press toggles the thermostat. The web UI / Home Assistant can still override until the next change of the input.":
        "<b>Pulsante</b>: ogni pressione accende o spegne il termostato. Interfaccia web e Home Assistant possono comunque cambiarlo fino alla variazione successiva dell'ingresso.",
    "Switch input": "Ingresso SW",
    "ON (closed)": "ON (chiuso)",
    "OFF (open)": "OFF (aperto)",
    "Device temperature": "Temperatura del dispositivo",
    "ACTIVE \\u2014 relay forced OFF": "ATTIVA \\u2014 relè forzato OFF",
    # settings: system
    "System": "Sistema",
    "Device": "Dispositivo",
    "IP address": "Indirizzo IP",
    "WiFi network": "Rete WiFi",
    "Signal": "Segnale",
    "MAC address": "Indirizzo MAC",
    "Uptime": "Tempo di attività",
    "Free memory": "Memoria libera",
    " (minimum ": " (minimo ",
    "Status LED": "LED di stato",
    "Off = the status LED stays completely dark. It is switched on again by a factory reset (WiFi setup).":
        "Spento = il LED di stato resta completamente buio. Si riaccende con un reset di fabbrica (configurazione WiFi).",
    "Restart": "Riavvia",
    "Restart the thermostat now? The relay is switched off during the reboot.": "Riavviare ora il termostato? Durante il riavvio il relè è spento.",
    "Restarting\\u2026": "Riavvio in corso\\u2026",
    "Factory reset": "Reset di fabbrica",
    "All settings are restored to their initial values and the WiFi credentials are erased. ":
        "Tutte le impostazioni tornano ai valori iniziali e le credenziali WiFi vengono cancellate. ",
    "The thermostat restarts with its setup hotspot": "Il termostato si riavvia con il suo hotspot di configurazione",
    " (LED red)": " (LED rosso)",
    " (LED blinking once per second)": " (LED che lampeggia una volta al secondo)",
    ": connect to it to configure the WiFi again.": ": collegarsi per configurare di nuovo il WiFi.",
    "Erase and restart": "Cancella e riavvia",
    "Factory reset: the device is restarting in setup mode": "Reset di fabbrica: il dispositivo si riavvia in modalità configurazione",
    "Firmware update": "Aggiornamento firmware",
    "Download the file with the name of this thermostat and the word <b>UPDATE</b> from the ":
        "Carica un firmware in italiano compilato con ESPHome (<code>firmware.ota.bin</code>): ",
    "<a href=\"https://github.com/IacoT1/CoperniTherm/releases/latest\" target=\"_blank\" rel=\"noopener\">latest release</a>, and choose it here. ":
        "le impostazioni restano. ",
    "A firmware built with ESPHome works too (<code>firmware.ota.bin</code>). The settings are kept.":
        "I file già pronti della <a href=\"https://github.com/IacoT1/CoperniTherm/releases/latest\" target=\"_blank\" rel=\"noopener\">release</a> sono in inglese.",
    "This file is not a firmware.": "Questo file non è un firmware.",
    "This file is for the first installation: for an update choose the one with UPDATE in its name.":
        "Questo file è per la prima installazione: per aggiornare scegli quello con UPDATE nel nome.",
    "Wrong model: this file is for ": "Modello sbagliato: questo file è per ",
    ", this thermostat is ": ", questo termostato è ",
    " for ": " per ",
    "The file does not say which model it is for: check that it is for ": "Il file non dice per quale modello è: controlla che sia per ",
    "It is in another language: the settings go back to their initial values, so download a backup first. ":
        "È in un'altra lingua: le impostazioni tornano ai valori iniziali, quindi prima scarica un backup. ",
    "Model": "Modello",
    "Restarting\\u2026 the page reloads by itself.": "Riavvio in corso\\u2026 la pagina si ricarica da sola.",
    "Upload": "Carica",
    "Choose a firmware file first": "Scegli prima un file firmware",
    # settings backup
    "Settings backup": "Backup delle impostazioni",
    "Save every setting to a file on this computer, and load it back here or on another ":
        "Salva tutte le impostazioni in un file su questo computer, per ricaricarle qui o su un altro ",
    "thermostat: the three control profiles and the <b>weekly schedule</b> are included; passwords and WiFi are not. ":
        "termostato: sono compresi i tre profili di regolazione e il <b>programma settimanale</b>; le password e il WiFi no. ",
    "On another thermostat its MQTT client ID, topic name and MQTT server switch are kept.":
        "Su un altro termostato restano il suo client ID MQTT, il nome topic e l'interruttore del server MQTT.",
    "Download backup": "Scarica backup",
    "Restore": "Ripristina",
    "Restore from file": "Ripristina da file",
    "A .json file saved with Download backup.": "Un file .json salvato con Scarica backup.",
    "Choose a backup file first": "Scegli prima un file di backup",
    "The file cannot be read": "Impossibile leggere il file",
    "This is not a settings backup of the thermostat": "Questo file non \u00e8 un backup delle impostazioni del termostato",
    "Restore ": "Ripristinare ",
    " settings and ": " impostazioni e ",
    " control profiles saved from ": " profili di regolazione salvati da ",
    "a thermostat": "un termostato",
    " on ": " il ",
    "It comes from another thermostat: the MQTT client ID, topic name and MQTT server switch of this one are kept; ":
        "Proviene da un altro termostato: di questo restano il client ID MQTT, il nome topic e l'interruttore del server MQTT; ",
    "check the Ecowitt sensor and the MQTT broker afterwards. ": "dopo, controlla il sensore Ecowitt e il broker MQTT. ",
    "It comes from another model: the settings this one does not have are skipped. ":
        "Proviene da un altro modello: le impostazioni che questo non ha vengono saltate. ",
    "The thermostat restarts at the end.": "Alla fine il termostato si riavvia.",
    "Restore settings": "Ripristino delle impostazioni",
    "Restoring\\u2026 ": "Ripristino\\u2026 ",
    "Not restored: ": "Non ripristinate: ",
    ". Try again.": ". Riprova.",
    " settings could not be restored": " impostazioni non ripristinate",
    "Settings restored": "Impostazioni ripristinate",
    " (skipped here: ": " (saltate qui: ",
    ". Restarting\\u2026 the page reloads by itself.": ". Riavvio in corso\\u2026 la pagina si ricarica da sola.",
    "Backup saved: ": "Backup salvato: ",
    " settings, ": " impostazioni, ",
    " profiles": " profili",
    "Update firmware": "Aggiorna il firmware",
    "The relay is switched OFF during the update. Do not close this page until it has finished.":
        "Durante l'aggiornamento il relè è OFF. Non chiudere questa pagina fino alla fine.",
    "Update": "Aggiorna",
    "Uploading\\u2026": "Caricamento\\u2026",
    "Uploading\\u2026 ": "Caricamento\\u2026 ",
    "Writing and verifying the firmware\\u2026": "Scrittura e verifica del firmware\\u2026",
    "Update done, the device is restarting": "Aggiornamento completato, il dispositivo si riavvia",
    "Update failed: ": "Aggiornamento non riuscito: ",
    "Upload completed, the device is restarting": "Caricamento completato, il dispositivo si riavvia",
    "Upload error": "Errore di caricamento",
    "Logs": "Log",
    "Pause": "Pausa",
    "Resume": "Riprendi",
    "connecting\\u2026": "connessione\\u2026",
    "Settings": "Impostazioni",
    "Thermostat": "Termostato",
    # OpenTherm guard: notice, link counters, boiler compatibility (labels as in OTGateway)
    "OpenTherm notice": "Avviso OpenTherm",
    "Boiler maximum": "Massimo caldaia",
    "Maximum flow setpoint set on the boiler (OpenTherm ID 57): above it the boiler does not heat the water, whatever the thermostat asks.":
        "Mandata massima impostata sulla caldaia (OpenTherm ID 57): oltre questa la caldaia non scalda l'acqua, qualunque cosa chieda il termostato.",
    "Notice": "Avviso",
    "What the boiler does differently from what the thermostat asks.": "Cosa fa la caldaia di diverso da quello che chiede il termostato.",
    "Link": "Collegamento",
    " sent \\u00b7 ": " inviate \\u00b7 ",
    " missed \\u00b7 ": " mancate \\u00b7 ",
    "Requests sent since the last restart, how many got no answer, and the longest gap between two status answers ":
        "Richieste inviate dall'ultimo riavvio, quante sono rimaste senza risposta e la pausa pi\u00f9 lunga tra due risposte di stato ",
    "in the last minutes. A gap well above 1 s, or answers that keep missing, are worth a report.":
        "negli ultimi minuti. Una pausa ben oltre 1 s, o risposte che continuano a mancare, meritano una segnalazione.",
    "Boiler compatibility (OTGateway options)": "Compatibilit\u00e0 caldaia (opzioni OTGateway)",
    "Same names and meanings as in the OTGateway project, so that the settings ":
        "Stessi nomi e significati del progetto OTGateway, cos\u00ec le impostazioni ",
    "its users found for each boiler can be copied here; the README lists them by make and model. All off by default: ":
        "trovate dai suoi utenti per ogni caldaia si possono copiare qui; il README le elenca per marca e modello. Tutte spente di serie: ",
    "change them only if the boiler needs it.": "cambiale solo se la caldaia ne ha bisogno.",
    "Circuit disabling action": "Azione di disattivazione dei circuiti",
    "What the boiler receives when the heating stops. ": "Cosa riceve la caldaia quando il riscaldamento si ferma. ",
    "<b>Disable circuit and set the target temperature to 0</b>: the usual way. <b>Set the target temperature to 0</b>: the ":
        "<b>Disattiva il circuito e imposta la temperatura desiderata a 0</b>: il modo abituale. <b>Imposta la temperatura desiderata a 0</b>: il ",
    "heating stays enabled and the burner stops on the setpoint, for boilers that stop the pump at once when the heating ":
        "riscaldamento resta abilitato e il bruciatore si ferma sul setpoint, per le caldaie che fermano subito la pompa quando il riscaldamento ",
    "is disabled (if the boiler refuses the 0, the heating is disabled anyway). <b>Disable circuit only</b>: the last flow ":
        "viene disabilitato (se la caldaia rifiuta lo 0, il riscaldamento viene comunque disabilitato). <b>Disattiva solo il circuito</b>: resta l'ultimo ",
    "setpoint stays.": "setpoint di mandata.",
    "Fix for Immergas boilers": "Fix per caldaie Immergas",
    "0xCA in the low byte of the status request, as some Immergas boilers want.":
        "0xCA nel byte basso della richiesta di stato, come vogliono alcune caldaie Immergas.",
    "Summer/winter mode": "Modalit\u00e0 estate/inverno",
    "Summer/winter flag of the status request (bit 5) always on.": "Flag estate/inverno della richiesta di stato (bit 5) sempre acceso.",
    "Heating state as summer/winter mode": "Stato di riscaldamento come modalit\u00e0 estate/inverno",
    "The flag follows the heating: on while the heating is off ": "Il flag segue il riscaldamento: acceso mentre il riscaldamento \u00e8 spento ",
    "(with <b>Summer/winter mode</b> also on: on while heating).": "(con anche <b>Modalit\u00e0 estate/inverno</b>: acceso mentre riscalda).",
    "DHW blocking": "Bloccare ACS",
    "Hot water blocking flag of the status request (bit 6).": "Flag di blocco dell'acqua calda della richiesta di stato (bit 6).",
    "CH2 always enabled": "CH2 sempre abilitato",
    "Second heating circuit always enabled (bit 4 of the status request).":
        "Secondo circuito di riscaldamento sempre abilitato (bit 4 della richiesta di stato).",
    "Duplicate heating to CH2": "Riproduci riscaldamento su CH2",
    "The second circuit gets the same heat request and flow setpoint ":
        "Il secondo circuito riceve la stessa richiesta di calore e lo stesso setpoint di mandata ",
    "(OpenTherm ID 8), for boilers that heat on it.": "(OpenTherm ID 8), per le caldaie che riscaldano su quel circuito.",
    "Sync max heating temp with target temp": "Sincronizza la temperatura massima di riscaldamento con la temperatura target",
    "The maximum flow setpoint of the boiler (ID 57) is written ": "La mandata massima della caldaia (ID 57) viene scritta ",
    "equal to the flow setpoint. The boiler may keep it in its memory: only if it needs it.":
        "uguale al setpoint di mandata. La caldaia pu\u00f2 conservarla nella sua memoria: solo se ne ha bisogno.",
    "Master member ID": "Master member ID",
    "MemberID code sent to the boiler (OpenTherm ID 2). <b>0</b> = not sent.":
        "Codice MemberID inviato alla caldaia (OpenTherm ID 2). <b>0</b> = non inviato.",
    "Master flags": "Master flags",
    "Flags sent with the Master member ID. <b>0</b> = those reported by the boiler.":
        "Flag inviati con il Master member ID. <b>0</b> = quelli comunicati dalla caldaia.",
    "Boiler member ID": "Member ID caldaia",
    "Reported by the boiler (OpenTherm ID 3). OTGateway sends this code back when its Master member ID is 0.":
        "Comunicato dalla caldaia (OpenTherm ID 3). OTGateway rimanda questo codice quando il suo Master member ID \u00e8 0.",
    "Max modulation level": "Max livello modulazione",
    "Highest burner power the boiler may use, in % (OpenTherm ID 14). ":
        "Potenza massima del bruciatore che la caldaia pu\u00f2 usare, in % (OpenTherm ID 14). ",
    "<b>0</b> = not sent: the boiler keeps its own setting.": "<b>0</b> = non inviato: la caldaia mantiene la propria impostazione.",
    # Settings -> Network
    "Network": "Rete",
    "Thermostats on this network": "Termostati in questa rete",
    "Every CoperniTherm of this network, with the name of its room and its address. ":
        "Ogni CoperniTherm di questa rete, con il nome della sua stanza e il suo indirizzo. ",
    "The search starts when this page opens and takes a few seconds. A thermostat that does not answer is off, on another network, ":
        "La ricerca parte quando si apre questa pagina e dura pochi secondi. Un termostato che non risponde è spento, su un'altra rete, ",
    "or has a firmware older than 1.20.0.": "oppure ha un firmware precedente alla 1.20.0.",
    "Search again": "Cerca di nuovo",
    "Searching\\u2026": "Ricerca in corso\\u2026",
    "No other thermostat answered.": "Nessun altro termostato ha risposto.",
    " other thermostat": " altro termostato",
    " other thermostats": " altri termostati",
    " thermostats": " termostati",
    "No answer from this thermostat.": "Nessuna risposta da questo termostato.",
}

# exact code fragments of www/app.js (texts that depend on the context)
UI_FRAGMENTS = [
    ("document.documentElement.lang = 'en';", "document.documentElement.lang = 'it';"),
    # home page: short labels on the heating / cooling buttons (the options keep the full names)
    ("segmented(K.mode, [{ value: 'Heating', icon: 'flame', cls: 'heat' }, { value: 'Cooling', icon: 'snow', cls: 'cool' }])",
     "segmented(K.mode, [{ value: 'Heating', label: 'Caldo', icon: 'flame', cls: 'heat' }, { value: 'Cooling', label: 'Freddo', icon: 'snow', cls: 'cool' }])"),
    ("numberField(K.mqPort, 'Port', ", "numberField(K.mqPort, 'Porta', "),
    ("textField(K.clientId, 'Client ID', 'Empty = device name.', 'automatic'),", "textField(K.clientId, 'Client ID', 'Empty = device name.', 'automatico'),"),
    ("'This thermostat, after the prefix. Empty = device name.', 'automatic'),", "'This thermostat, after the prefix. Empty = device name.', 'automatico'),"),
    ("textField(K.user, 'Username', null, 'optional'),", "textField(K.user, 'Username', null, 'facoltativo'),"),
    ("numberField(K.srvPort, 'Port', ", "numberField(K.srvPort, 'Porta', "),
    ("(this thermostat does it by itself).', 'optional'),", "(this thermostat does it by itself).', 'facoltativo'),"),
    ("return isNaN(u) ? 'inactive' : u.toFixed(1) + ' %';", "return isNaN(u) ? 'inattiva' : u.toFixed(1) + ' %';"),
    ("dayHint.textContent = day === today ? 'today' : '';", "dayHint.textContent = day === today ? 'oggi' : '';"),
    (": 'normal')", ": 'normale')"),
    ("    if (s.indexOf('heating') === 0) return ['heating', 'flame'];\n    if (s.indexOf('cooling') === 0) return ['cooling', 'snow'];\n"
     "    if (s.indexOf('fault') >= 0 || s.indexOf('overheat') >= 0) return ['fault', 'alert'];\n    if (s.indexOf('autotun') >= 0) return ['autotune', 'tune'];\n"
     "    if (s === 'off') return ['', 'power'];",
     "    if (s.indexOf('riscald') === 0) return ['heating', 'flame'];\n    if (s.indexOf('raffredd') === 0) return ['cooling', 'snow'];\n"
     "    if (s.indexOf('guasto') >= 0 || s.indexOf('surriscald') >= 0) return ['fault', 'alert'];\n    if (s.indexOf('auto-tune') >= 0) return ['autotune', 'tune'];\n"
     "    if (s === 'spento') return ['', 'power'];"),
    ("if (s.indexOf('waiting for the zone') === 0)", "if (s.indexOf('in attesa delle valvole') === 0)"),
    ("(pt ? (pt.indexOf('abs') === 0 ? ' (abs.)' : ' (rel.)') : '')", "(pt ? (pt.indexOf('ass') === 0 ? ' (abs.)' : ' (rel.)') : '')"),
]

# ------------------------------------------------ mock device and tests --
# texts of the mock device and of the UI tests (exact contents of string literals)
MOCK = {
    "Connected to 192.168.1.10:1883": "Connesso a 192.168.1.10:1883",
    "NTP synchronized (pool.ntp.org)": "Sincronizzato via NTP (pool.ntp.org)",
    "Receiving on port 8080 (GW3000A_V1.2.5)": "Ricezione sulla porta 8080 (GW3000A_V1.2.5)",
    "Sun 22 Nov 2026 12:30": "Dom 22 nov 2026 12:30",
    "Smart Thermostat a1b2c3": "Termostato Smart a1b2c3",
    "only 0, 50 or 100 %": "solo 0, 50 o 100 %",
    "can only switch the output on or off": "può solo accendere o spegnere l'uscita",
    "shorter than 120 seconds": "minore di 120 secondi",
    "shorter than 300 seconds": "minore di 300 secondi",
    "heating active \\u00b7 relay + MQTT": "riscaldamento \\u00b7 rel\u00e8 + MQTT",
    "heating active \\u00b7 MQTT only": "riscaldamento \\u00b7 solo MQTT",
    "Custom \\u00b7 band": "Personalizzato \\u00b7 banda",
    "Heat pump|Boiler|Custom": "Pompa di calore|Caldaia|Personalizzato",
    "maximum": "massimo",
    "max_rise": "salita_massima",
    "cycles": "cicli",
    "1017.9 hPa (abs.)": "1017.9 hPa (ass.)",
    "ltitude": "ltitudine",
    "Altitude is 0 m": "L'altitudine \u00e8 0 m",
    "3 cycles, the first one discarded": "3 cicli, il primo scartato",
    "each cycle up to 16 h": "ogni ciclo fino a 16 h",
    "today": "oggi",
    "3 hours selected": "3 ore selezionate",
    "24 hours selected": "24 ore selezionate",
    "Restarting": "Riavvio in corso",
    "MQTT / Ecowitt source is not delivering": "MQTT / Ecowitt selezionata non fornisce dati",
    "Running on port 1883 - 4 of 32 clients": "In funzione sulla porta 1883 - 4 di 32 client",
    "smart-thermostat-a1b2c3 (local), GW3000A (192.168.1.40), ": "smart-thermostat-a1b2c3 (locale), GW3000A (192.168.1.40), ",
    "broker 192.168.1.57, port 1883": "broker 192.168.1.57, porta 1883",
    "Error: cannot listen on port 80 (used by the web UI)": "Errore: impossibile ascoltare sulla porta 80 (usata dalla WebUI)",
    "(inverted)": "(invertito)",
    "118 kB (minimum 96 kB)": "118 kB (minimo 96 kB)",
    "flame on \\u00b7 relay on": "fiamma accesa \\u00b7 rel\u00e8 acceso",
    "flame on \\u00b7 relay off": "fiamma accesa \\u00b7 rel\u00e8 spento",
    "relay o": "rel\u00e8 ",
    "cooling active \\u00b7 relay + MQTT": "raffreddamento \\u00b7 rel\u00e8 + MQTT",
    "flow 44.5": "mandata 44.5",
    "LED red": "LED rosso",
    "LED blinking once per second": "LED che lampeggia una volta al secondo",
    "1234 sent": "1234 inviate",
    "3 missed": "3 mancate",
    "The boiler accepts 50.0 °C instead of 60.0 °C.": "La caldaia accetta 50.0 °C invece di 60.0 °C.",
    "accepts 50.0": "accetta 50.0",
    "Zones asking for heat: 1 of 4, 1 without data": "Zone che chiedono calore: 1 su 4, 1 senza dati",
    "Zones asking for heat: 1 of 4": "Zone che chiedono calore: 1 su 4",
    "Zones asking for heat: 2 of 4": "Zone che chiedono calore: 2 su 4",
    "no heat for the zones": "niente calore per le zone",
    "The zones go on": "Le zone continuano",
    "relay is kept OFF": "rel\u00e8 resta spento",
}
# texts of the C++ tests
CPP_TEST = {
    "Zones asking for heat: 2 of 5, waiting for the valves, 1 without data": "Zone che chiedono calore: 2 su 5, in attesa delle valvole, 1 senza dati",
    "Off: ": "Spento: ",
    "MQTT, sea level (300 m)": "MQTT, livello del mare (300 m)",
    "MQTT, sea level (altitude 0 m: not reduced)": "MQTT, livello del mare (altitudine 0 m: non ridotta)",
    "of %d measured": "di %d misurato",
    "did not rise above setpoint + band within 2 h": "non \u00e8 salita sopra setpoint + banda entro 2 h",
    "did not fall below setpoint - band within 3 h (relay OFF)": "non \u00e8 scesa sotto setpoint - banda entro 3 h (rel\u00e8 OFF)",
    "within 24 h": "entro 24 h",
    "noise band": "banda di rumore",
    "Clock not synchronized": "Orologio non sincronizzato",
    "Program 17.0": "Programma 17.0",
    "Program 40.0": "Programma 40.0",
    "until Mon 06:00": "fino a Lun 06:00",
    "Override 19.0": "Modifica manuale 19.0",
    "Paused": "Sospeso",
    "Program 19.0 \u00b0C (all week)": "Programma 19.0 \u00b0C (tutta la settimana)",
    "Program 19.0 °C (all week)": "Programma 19.0 °C (tutta la settimana)",
    "Connected": "Connesso",
    "Error: no custom CA": "Errore: nessuna CA personalizzata",
    "Listening on port 8080": "In ascolto sulla porta 8080",
    "Receiving on port 8080 (GW3000A_V1.2.5)": "Ricezione sulla porta 8080 (GW3000A_V1.2.5)",
}
TEST_PY_FRAGMENTS = {
    "tests/ui_test_zones.py": [
        ('check("wrong" in page.inner_text(".modal .login-msg")', 'check("errata" in page.inner_text(".modal .login-msg")'),
        ('check("different" in page.inner_text(".modal .login-msg")', 'check("diverse" in page.inner_text(".modal .login-msg")'),
    ],
    "tests/ui_test_valves.py": [
        ('"2 valves" in menu.inner_text() and "output off"', '"2 valvole" in menu.inner_text() and "uscita spenta"'),
        ('"in position" in r0', '"in posizione" in r0'),
        ('"battery 100 %" in r0', '"batteria 100 %" in r0'),
        ('"valve 23.6" in r0 and "room " in r0', '"valvola 23.6" in r0 and "stanza " in r0'),
        ('"update it with the Shelly app" in rows.nth(1)', '"aggiornala con l\u2019app Shelly" in rows.nth(1)'),
        ('"update it with the Shelly app" not in rows.nth(0)', '"aggiornala con l\u2019app Shelly" not in rows.nth(0)'),
        ('check("calibrating" in', 'check("in calibrazione" in'),
        ('"regulates itself again" in', '"a regolarsi da sola" in'),
        ('"Bluetooth pairing mode" in msg.inner_text()', '"abbinamento Bluetooth" in msg.inner_text()'),
        ('"Paired: TRV" in msg.inner_text()', '"Abbinata: TRV" in msg.inner_text()'),
        ('"asks for its PIN" in msg.inner_text()', '"chiede il suo PIN" in msg.inner_text()'),
        ('("refused", "Reset it to factory settings following Shelly"), ("unheard", "check its batteries"),',
         '("refused", "Riportala alle impostazioni di fabbrica seguendo le istruzioni Shelly"), ("unheard", "controlla le batterie"),'),
        ('("full", "Six valves"), ("timeout", "put it in Bluetooth pairing mode")',
         '("full", "Sei valvole"), ("timeout", "mettila in modalità di abbinamento Bluetooth")'),
        ('for bad in ("button", "30 s", "knob", "unscrew", "4 steps"):', 'for bad in ("pulsante", "30 s", "manopola", "svita", "4 scatti"):'),
        ('"valves 57 %" in tile.inner_text()', '"valvole 57 %" in tile.inner_text()'),
        ('"not reachable" in h and "battery 80 %" in h and "dBm" not in h and "valve " not in h',
         '"non raggiungibile" in h and "batteria 80 %" in h and "dBm" not in h and "valvola " not in h'),
        ('check("valves" not in page.locator', 'check("valvole" not in page.locator'),
        ('"radiator valves" in algo.locator', '"valvole dei termosifoni" in algo.locator'),
    ],
    "tests/mock_esphome.py": [
        ('[f"External CH{i} (temp{i}f)" for i in range(1, 9)]', '[f"Esterno CH{i} (temp{i}f)" for i in range(1, 9)]'),
        ('for _i, _d in enumerate(["Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"]):',
         'for _i, _d in enumerate(["Lun", "Mar", "Mer", "Gio", "Ven", "Sab", "Dom"]):'),
        ('txt("Schedule " + _d,', 'txt("Programma " + _d,'),
    ],
    "tests/ui_test.py": [
        ('any("hysteresis" in l["path"].lower()', 'any("isteresi" in l["path"].lower()'),
        ('check("output" in tiles.lower() and', 'check("uscita" in tiles.lower() and'),
        ("""page.click(".seg button:has-text('Cooling')")""", """page.click(".seg button:has-text('Freddo')")"""),
        ('"status" in urllib.parse.unquote(l["path"]).lower() and "led"', '"stato" in urllib.parse.unquote(l["path"]).lower() and "led"'),
        ('"factory_reset" in l["path"].lower()', '"reset_di_fabbrica" in l["path"].lower()'),
        ('check(any("autotune" in l["path"].lower() and l["matched"] for l in server_log()), "autotune start POST")',
         'check(any("auto-tune" in l["path"].lower() and l["matched"] for l in server_log()), "autotune start POST")'),
        ('startswith("/text/schedule") and days[d1].lower() in', 'startswith("/text/programma") and days[d1].lower()[:3] in'),
        ('any(days[d].lower() in p for p in newl)', 'any(days[d].lower()[:3] in p for p in newl)'),
        ('check("GW3000A (192.168.1.40)" in st and "(local)" in st,', 'check("GW3000A (192.168.1.40)" in st and "(locale)" in st,'),
        ('check(any("inverted" in urllib.parse.unquote(l["path"]).lower()', 'check(any("invertito" in urllib.parse.unquote(l["path"]).lower()'),
        ("""sport = srv.locator(".field:has(.fl:text-is('Port')) input")""", """sport = srv.locator(".field:has(.fl:text-is('Porta')) input")"""),
        ('check(any("maximum" in urllib.parse.unquote(l["path"]).lower() and "flow" in urllib.parse.unquote(l["path"]).lower()',
         'check(any("massima" in urllib.parse.unquote(l["path"]).lower() and "mandata" in urllib.parse.unquote(l["path"]).lower()'),
        ('check("flame on" in ot and "heating" in ot,', 'check("flame on" in ot and "riscaldamento" in ot,'),
        ('check(any("heating_state" in urllib.parse.unquote(l["path"]).lower()', 'check(any("stato_riscaldamento" in urllib.parse.unquote(l["path"]).lower()'),
        ('check(any("modulation" in urllib.parse.unquote(l["path"]).lower()', 'check(any("modulazione" in urllib.parse.unquote(l["path"]).lower()'),
    ],
}
TEST_CPP_FRAGMENTS = {
    # the login test looks for parts of the status texts (tstat_login.h, translated above)
    "tests/zones_test.cpp": [
        ('w.status().find("same")', 'w.status().find("stessa")'),
        ('w.status().find("not allowed")', 'w.status().find("non ammessi")'),
    ],
    # the guard test looks for parts of the OpenTherm notice (tstat::ot_notice, translated above)
    "tests/otguard_test.cpp": [
        ('"No answer to Data-ID 28"', '"Nessuna risposta al Data-ID 28"'),
        ('"does not accept the flow setpoint 0"', '"non accetta il setpoint di mandata 0"'),
        ('"accepts 50.0 \u00b0C instead of 60.0 \u00b0C"', '"accetta 50.0 \u00b0C invece di 60.0 \u00b0C"'),
        ('"Boiler maximum 50 \u00b0C, below the flow temperature maximum (60 \u00b0C)"',
         '"Massimo della caldaia 50 \u00b0C, sotto la temperatura mandata massima (60 \u00b0C)"'),
    ],
}
