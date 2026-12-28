/*
 * CoperniTherm - custom web UI for the ESPHome web_server (v3 API).
 * Self-contained: no external resources, works without internet access.
 * Talks to the device through the standard ESPHome REST API and the
 * Server-Sent-Events stream (/events).
 */
(function () {
  'use strict';

  var DEG = '\u00b0';

  // ------------------------------------------------------------- entities
  var K = {
    temp: 'sensor/temperature', hum: 'sensor/humidity', pres: 'sensor/pressure',
    qmpP: 'sensor/qmp6988_pressure', mqP: 'sensor/mqtt_sensor_pressure',
    shtT: 'sensor/sht3x_temperature', shtH: 'sensor/sht3x_humidity',
    mqT: 'sensor/mqtt_sensor_temperature', mqH: 'sensor/mqtt_sensor_humidity',
    ecoT: 'sensor/ecowitt_temperature', ecoH: 'sensor/ecowitt_humidity', ecoP: 'sensor/ecowitt_pressure',
    ecoTopic: 'text/ecowitt_topic', ecoSensor: 'select/ecowitt_sensor', ecoPres: 'select/ecowitt_pressure_type',
    ecoHttp: 'switch/ecowitt_http', ecoHttpPort: 'number/ecowitt_http_port', ecoHttpStatus: 'text_sensor/ecowitt_http_status',
    devT: 'sensor/device_temperature', overheat: 'binary_sensor/overheat',
    spMode: 'select/setpoint_mode', schedStatus: 'text_sensor/schedule_status', schedSp: 'sensor/schedule_setpoint',
    timeStatus: 'text_sensor/time_status', devTime: 'text_sensor/device_time', ntp: 'text/ntp_server', tz: 'text/time_zone',
    swIn: 'binary_sensor/switch_input', swMode: 'select/switch_input_mode',
    pidOut: 'sensor/pid_output', rssi: 'sensor/wifi_signal', uptime: 'sensor/uptime', memFree: 'sensor/free_memory', memLow: 'sensor/lowest_free_memory',
    relay: 'binary_sensor/relay', outActive: 'binary_sensor/output_active', fault: 'binary_sensor/sensor_fault', mqConn: 'binary_sensor/mqtt_connected',
    status: 'text_sensor/status', active: 'text_sensor/active_sensor', tune: 'text_sensor/autotune_status',
    presSrc: 'text_sensor/pressure_source',
    mqStatus: 'text_sensor/mqtt_status', mqPrefix: 'text_sensor/mqtt_active_prefix',
    ip: 'text_sensor/ip_address', ssid: 'text_sensor/wifi_ssid', mac: 'text_sensor/mac_address',
    ver: 'text_sensor/esphome_version', fwVer: 'text_sensor/firmware_version', fwModel: 'text_sensor/firmware_model',
    enabled: 'switch/thermostat', mqEnabled: 'switch/mqtt_enabled', mqVerify: 'switch/mqtt_verify_hostname',
    srvOn: 'switch/mqtt_server', srvPort: 'number/mqtt_server_port', srvUser: 'text/mqtt_server_username',
    srvPass: 'text/mqtt_server_password', srvStatus: 'text_sensor/mqtt_server_status', srvClients: 'text_sensor/mqtt_server_clients',
    relayInv: 'switch/relay_inverted',
    zReq: 'switch/heat_request_to_boiler', zName: 'text/zone_name', zCtl: 'switch/zone_control', zOwn: 'switch/own_room_is_a_zone',
    zValve: 'number/valve_opening_time', zStatus: 'text_sensor/zone_control_status', zList: 'text_sensor/zones',
    webPass: 'text/web_password', webUserPass: 'text/user_password', webLogin: 'text_sensor/web_login',
    otSet: 'sensor/flow_setpoint', otTemp: 'sensor/boiler_flow_temperature', otRet: 'sensor/boiler_return_temperature',
    otMod: 'sensor/boiler_modulation', otFlame: 'binary_sensor/boiler_flame', otCh: 'binary_sensor/boiler_heating',
    otDhw: 'binary_sensor/boiler_hot_water', otFault: 'binary_sensor/boiler_fault', otStatus: 'text_sensor/opentherm_status',
    otNotice: 'text_sensor/opentherm_notice', otMaxCh: 'sensor/boiler_maximum_flow_setpoint',
    otReq: 'sensor/opentherm_requests', otMiss: 'sensor/opentherm_missed_answers', otGap: 'sensor/opentherm_longest_status_gap',
    otImmergas: 'switch/opentherm_fix_for_immergas_boilers', otSummer: 'switch/opentherm_summer_winter_mode',
    otSummerHeat: 'switch/opentherm_heating_state_as_summer_winter_mode', otDhwBlock: 'switch/opentherm_dhw_blocking',
    otCh2Always: 'switch/opentherm_ch2_always_enabled', otCh2Heat: 'switch/opentherm_duplicate_heating_to_ch2',
    otSyncMax: 'switch/opentherm_sync_max_heating_temp', otDisabling: 'select/opentherm_circuit_disabling_action',
    otMember: 'number/opentherm_master_member_id', otFlags: 'number/opentherm_master_flags',
    otMaxMod: 'number/opentherm_max_modulation_level', otBoilerMember: 'sensor/boiler_member_id',
    flowMin: 'number/flow_temperature_minimum', flowMax: 'number/flow_temperature_maximum',
    led: 'switch/status_led',
    pdHp: 'text/profile_data_heat_pump', pdBoiler: 'text/profile_data_boiler', pdCustom: 'text/profile_data_custom',
    alt: 'number/altitude', slLocal: 'switch/sea_level_pressure_local', slMqtt: 'switch/sea_level_pressure_mqtt',
    sp: 'number/setpoint', spMax: 'number/setpoint_maximum', hyst: 'number/hysteresis',
    kp: 'number/pid_kp', ki: 'number/pid_ki', kd: 'number/pid_kd', cycle: 'number/pid_cycle_time',
    nb: 'number/autotune_noise_band', minOn: 'number/minimum_on_time', minOff: 'number/minimum_off_time',
    tuneRise: 'number/autotune_max_rise_time', tuneFall: 'number/autotune_max_fall_time', tuneCyc: 'number/autotune_cycles',
    mqTimeout: 'number/mqtt_sensor_timeout',
    shtTOff: 'number/sht3x_temperature_offset', shtHOff: 'number/sht3x_humidity_offset',
    mqTOff: 'number/mqtt_temperature_offset', mqHOff: 'number/mqtt_humidity_offset',
    mqPort: 'number/mqtt_port', mqInterval: 'number/mqtt_publish_interval',
    mode: 'select/operating_mode', algo: 'select/control_algorithm', source: 'select/temperature_source',
    profile: 'select/control_profile',
    outRelay: 'switch/relay_output', outOt: 'switch/opentherm_output', relayThr: 'number/relay_threshold',
    outTrv: 'switch/trv_output', valves: 'text_sensor/valves', valveCmd: 'text/valve_command',
    rule: 'select/autotune_rule', security: 'select/mqtt_security',
    broker: 'text/mqtt_broker', user: 'text/mqtt_username', pass: 'text/mqtt_password',
    clientId: 'text/mqtt_client_id', prefix: 'text/mqtt_topic_prefix', topicName: 'text/mqtt_topic_name', sensTopic: 'text/mqtt_sensor_topic',
    restart: 'button/restart', factory: 'button/factory_reset',
    tuneStart: 'button/pid_autotune_start', tuneStop: 'button/pid_autotune_stop', mqReconnect: 'button/mqtt_reconnect'
  };

  // fallback metadata, used until the device has sent the full entity details
  var FB = {};
  function fb(k, min, max, step, uom) { FB[k] = { min: min, max: max, step: step, uom: uom }; }
  fb(K.sp, 5, 35, 0.1, DEG + 'C'); fb(K.spMax, 10, 90, 1, DEG + 'C'); fb(K.hyst, 0.1, 5, 0.1, DEG + 'C');
  fb(K.kp, 0, 100, 0.0001, ''); fb(K.ki, 0, 1, 0.000001, ''); fb(K.kd, 0, 10000, 0.01, '');
  fb(K.cycle, 1, 60, 1, 'min'); fb(K.nb, 0.05, 2, 0.05, DEG + 'C');
  fb(K.minOn, 0, 1800, 10, 's'); fb(K.minOff, 0, 1800, 10, 's'); fb(K.mqTimeout, 30, 3600, 10, 's');
  fb(K.shtTOff, -10, 10, 0.1, DEG + 'C'); fb(K.shtHOff, -30, 30, 0.1, '%');
  fb(K.mqTOff, -10, 10, 0.1, DEG + 'C'); fb(K.mqHOff, -30, 30, 0.1, '%');
  fb(K.mqPort, 1, 65535, 1, ''); fb(K.tuneRise, 1, 24, 1, 'h'); fb(K.tuneFall, 1, 24, 1, 'h'); fb(K.tuneCyc, 1, 5, 1, ''); fb(K.mqInterval, 5, 3600, 5, 's'); fb(K.ecoHttpPort, 1, 65535, 1, ''); fb(K.srvPort, 1, 65535, 1, ''); fb(K.zValve, 0, 600, 10, 's'); fb(K.relayThr, 0, 100, 1, '%'); fb(K.flowMin, 10, 80, 1, DEG + 'C'); fb(K.flowMax, 20, 90, 1, DEG + 'C');
  fb(K.otMember, 0, 255, 1, ''); fb(K.otFlags, 0, 255, 1, ''); fb(K.otMaxMod, 0, 100, 1, '%');
  var FB_OPTIONS = {};
  FB_OPTIONS[K.mode] = ['Heating', 'Cooling'];
  FB_OPTIONS[K.spMode] = ['Manual', 'Schedule'];
  FB_OPTIONS[K.otDisabling] = ['Disable circuit only', 'Set the target temperature to 0',
    'Disable circuit and set the target temperature to 0'];
  var DAYS = ['Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday', 'Sunday'];
  var SCHED = DAYS.map(function (d) { return 'text/schedule_' + d.toLowerCase(); });
  FB_OPTIONS[K.algo] = ['Hysteresis', 'PID'];
  FB_OPTIONS[K.profile] = ['Heat pump', 'Boiler', 'Custom'];
  FB_OPTIONS[K.source] = ['ENV III (SHT30 + QMP6988)', 'MQTT (JSON)', 'Ecowitt'];
  FB_OPTIONS[K.ecoSensor] = ['Gateway (tempinf)', 'External CH1 (temp1f)', 'External CH2 (temp2f)', 'External CH3 (temp3f)',
    'External CH4 (temp4f)', 'External CH5 (temp5f)', 'External CH6 (temp6f)', 'External CH7 (temp7f)',
    'External CH8 (temp8f)', 'Outdoor array (tempf)', 'WN34 CH1 (tf_ch1)', 'WN34 CH2 (tf_ch2)', 'WN34 CH3 (tf_ch3)',
    'WN34 CH4 (tf_ch4)', 'WN34 CH5 (tf_ch5)', 'WN34 CH6 (tf_ch6)', 'WN34 CH7 (tf_ch7)', 'WN34 CH8 (tf_ch8)'];
  FB_OPTIONS[K.ecoPres] = ['Relative (baromrelin)', 'Absolute (baromabsin)'];
  FB_OPTIONS[K.swMode] = ['Disabled', 'On/off switch', 'Push button (toggle)'];
  FB_OPTIONS[K.rule] = ['Ziegler-Nichols', 'Tyreus-Luyben', 'No overshoot'];
  FB_OPTIONS[K.security] = ['None', 'TLS (CA bundle)', 'TLS (custom CA)', 'TLS (insecure)'];

  // ---------------------------------------------------------------- icons
  var P = {
    plus: '<path d="M12 5v14M5 12h14"/>',
    minus: '<path d="M5 12h14"/>',
    power: '<path d="M12 3v9"/><path d="M6.3 6.3a8 8 0 1 0 11.4 0"/>',
    flame: '<path d="M12 3c1 3 5 5 5 10a5 5 0 0 1-10 0c0-2 1-3.5 2-4.5 0 2 1 3 2 3 0-3-1-5 1-8.5z"/>',
    snow: '<path d="M12 3v18M4.2 7.5l15.6 9M4.2 16.5l15.6-9"/><path d="M9.5 4.5 12 6l2.5-1.5M9.5 19.5 12 18l2.5 1.5"/>',
    drop: '<path d="M12 3s6 6.5 6 11a6 6 0 0 1-12 0c0-4.5 6-11 6-11z"/>',
    home: '<path d="M3 11.5 12 4l9 7.5"/><path d="M5.5 10v10h13V10"/>',
    calendar: '<rect x="3.5" y="5" width="17" height="15" rx="2.5"/><path d="M3.5 10h17M8 3v4M16 3v4"/><path d="M8 14h2M14 14h2M8 17h2"/>',
    hand: '<path d="M8 13V6.5a1.5 1.5 0 0 1 3 0V11"/><path d="M11 11V5a1.5 1.5 0 0 1 3 0v6"/><path d="M14 11V6.5a1.5 1.5 0 0 1 3 0V14a6 6 0 0 1-6 6h-.6a6 6 0 0 1-4.8-2.4L3.8 15a1.5 1.5 0 0 1 2.4-1.8L8 15"/>',
    left: '<path d="M15 5l-7 7 7 7"/>',
    right: '<path d="M9 5l7 7-7 7"/>',
    clock: '<circle cx="12" cy="12" r="8.5"/><path d="M12 7.5V12l3 2"/>',
    gear: '<path d="M9.89 5.11 L10.44 2.12 L13.56 2.12 L14.11 5.11 L15.38 5.64 L17.88 3.91 L20.09 6.12 L18.36 8.62 L18.89 9.89 L21.88 10.44 L21.88 13.56 L18.89 14.11 L18.36 15.38 L20.09 17.88 L17.88 20.09 L15.38 18.36 L14.11 18.89 L13.56 21.88 L10.44 21.88 L9.89 18.89 L8.62 18.36 L6.12 20.09 L3.91 17.88 L5.64 15.38 L5.11 14.11 L2.12 13.56 L2.12 10.44 L5.11 9.89 L5.64 8.62 L3.91 6.12 L6.12 3.91 L8.62 5.64Z"/><circle cx="12" cy="12" r="3"/>',
    thermo: '<path d="M14 14.8V5a2 2 0 0 0-4 0v9.8a4 4 0 1 0 4 0z"/><path d="M12 9v7"/>',
    radiator: '<rect x="4" y="5" width="3.6" height="14" rx="1.8"/><rect x="10.2" y="5" width="3.6" height="14" rx="1.8"/><rect x="16.4" y="5" width="3.6" height="14" rx="1.8"/><path d="M2 9h2M20 9h2M2 15h2"/>',
    bolt: '<path d="M13 3 5 13.5h6L10 21l8-10.5h-6z"/>',
    wifi: '<path d="M2.5 9a14 14 0 0 1 19 0M5.5 12.5a9.5 9.5 0 0 1 13 0M8.6 16a5 5 0 0 1 6.8 0"/><path d="M12 19.5h.01"/>',
    net: '<rect x="9" y="3" width="6" height="5" rx="1"/><rect x="3" y="16" width="6" height="5" rx="1"/><rect x="15" y="16" width="6" height="5" rx="1"/><path d="M12 8v4M6 16v-2h12v2"/>',
    chip: '<rect x="6" y="6" width="12" height="12" rx="2"/><path d="M9 2v4M15 2v4M9 18v4M15 18v4M2 9h4M2 15h4M18 9h4M18 15h4"/>',
    tune: '<path d="M4 6h9M17 6h3M4 12h3M11 12h9M4 18h11M19 18h1"/><circle cx="15" cy="6" r="2"/><circle cx="9" cy="12" r="2"/><circle cx="17" cy="18" r="2"/>',
    alert: '<path d="M12 3.5 2.5 20h19z"/><path d="M12 10v4.5M12 17.5v.01"/>',
    check: '<path d="m5 12.5 4.5 4.5L19 7.5"/>',
    x: '<path d="M6 6l12 12M18 6 6 18"/>',
    spin: '<path d="M12 3a9 9 0 1 0 9 9"/>',
    upload: '<path d="M12 16V4M7 9l5-5 5 5"/><path d="M4 16v4h16v-4"/>',
    download: '<path d="M12 4v12M7 11l5 5 5-5"/><path d="M4 16v4h16v-4"/>',
    restart: '<path d="M4 12a8 8 0 1 0 2.5-5.8"/><path d="M4 4v4.5h4.5"/>',
    term: '<rect x="3" y="4" width="18" height="16" rx="2"/><path d="m7 9 3 3-3 3M12 15h5"/>',
    gauge: '<path d="M4.5 17a8.5 8.5 0 1 1 15 0"/><path d="m12 13 4-4"/>',
    info: '<circle cx="12" cy="12" r="9"/><path d="M12 11v6M12 7.5v.01"/>',
    shield: '<path d="M12 3 4.5 6v6c0 4.5 3.2 8 7.5 9 4.3-1 7.5-4.5 7.5-9V6z"/>',
    sensor: '<circle cx="12" cy="12" r="2.5"/><path d="M7.8 7.8a6 6 0 0 0 0 8.4M16.2 7.8a6 6 0 0 1 0 8.4M5 5a10 10 0 0 0 0 14M19 5a10 10 0 0 1 0 14"/>',
    idle: '<circle cx="12" cy="12" r="8"/><path d="M9 12h6"/>',
    trash: '<path d="M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13"/>',
    pause: '<path d="M8 5v14M16 5v14"/>',
    play: '<path d="M7 5v14l12-7z"/>',
    logout: '<path d="M15 4h3a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2h-3M10 17l5-5-5-5M15 12H4"/>',
    key: '<circle cx="8" cy="15" r="4"/><path d="m11 12 9-9M17 6l3 3M14 9l2 2"/>'
  };
  function svg(name) {
    return '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" ' +
      'stroke-linejoin="round" aria-hidden="true">' + (P[name] || '') + '</svg>';
  }

  // ------------------------------------------------------------------ dom
  function h(tag, props) {
    var el = document.createElement(tag);
    if (props) {
      Object.keys(props).forEach(function (k) {
        var v = props[k];
        if (v == null || v === false) return;
        if (k === 'class') el.className = v;
        else if (k === 'html') el.innerHTML = v;
        else if (k === 'text') el.textContent = v;
        else if (k.slice(0, 2) === 'on') el.addEventListener(k.slice(2), v);
        else if (v === true) el.setAttribute(k, '');
        else el.setAttribute(k, v);
      });
    }
    for (var i = 2; i < arguments.length; i++) add(el, arguments[i]);
    return el;
  }
  function add(el, c) {
    if (c == null || c === false) return;
    if (Array.isArray(c)) { c.forEach(function (x) { add(el, x); }); return; }
    el.appendChild(c.nodeType ? c : document.createTextNode(String(c)));
  }
  function ic(name, cls) { return h('span', { class: 'ico ' + (cls || ''), html: svg(name), style: 'display:inline-flex' }); }

  // ---------------------------------------------------------------- store
  var ents = {}, alias = {}, watchers = [], dirty = {}, scheduled = false;
  function slug(name) { return String(name).toLowerCase().replace(/ /g, '_').replace(/[^a-z0-9_-]/g, '_'); }

  // Entity ids sent by the device:
  //   ESPHome >= 2026: "domain/Entity name"  or  "domain/Device/Entity name"
  //                    (domain + name only in the first, full-detail event)
  //   older releases:  "domain-object_id"
  // Every entity is stored under "domain/<object_id>" (object_id = slug of the name).
  function parseId(d) {
    var raw = String(d.id || ''), si = raw.indexOf('/'), di = raw.indexOf('-');
    var domain, segs, legacy = false;
    if (si > 0 && (di < 0 || si < di)) { domain = raw.slice(0, si); segs = raw.slice(si + 1).split('/'); }
    else if (di > 0) { domain = raw.slice(0, di); segs = [raw.slice(di + 1)]; legacy = true; }
    else return null;
    if (d.domain) domain = d.domain;
    var name = d.name || (legacy ? null : segs[segs.length - 1]);
    var key = domain + '/' + (name ? slug(name) : segs[0]);
    if (legacy) {
      var lk = domain + '/' + segs[0];
      if (d.name && lk !== key) alias[lk] = key;
      if (!d.name && alias[lk]) key = alias[lk];
    }
    return {
      domain: domain, key: key, name: name,
      path: '/' + domain + '/' + segs.map(encodeURIComponent).join('/')
    };
  }

  function onState(d) {
    if (!d || !d.id) return;
    var p = parseId(d);
    if (!p) return;
    var key = p.key;
    var e = ents[key] || (ents[key] = { key: key, domain: p.domain });
    e.path = p.path;
    if (p.name) e.name = p.name;
    if ('value' in d) e.value = d.value;
    if ('state' in d) e.state = d.state;
    if (Array.isArray(d.option)) e.options = d.option;
    if ('min_value' in d) e.min = parseFloat(d.min_value);
    if ('max_value' in d) e.max = parseFloat(d.max_value);
    if ('step' in d) e.step = parseFloat(d.step);
    if ('uom' in d) e.uom = d.uom;
    if ('max_length' in d) e.maxlen = parseInt(d.max_length, 10);
    markDirty(key);
  }
  function markDirty(k) {
    dirty[k] = true;
    if (!scheduled) { scheduled = true; (window.requestAnimationFrame || setTimeout)(flush); }
  }
  function flush() {
    scheduled = false;
    var d = dirty; dirty = {};
    watchers.forEach(function (w) {
      if (!w.keys || w.keys.some(function (k) { return d[k]; })) {
        try { w.fn(); } catch (err) { if (window.console) console.error(err); }
      }
    });
  }
  function watch(keys, fn) { watchers.push({ keys: keys, fn: fn }); try { fn(); } catch (e) { /* not ready */ } }

  function num(k) {
    var e = ents[k]; if (!e) return NaN;
    var v = e.value;
    if (v === null || v === undefined || v === '') return NaN;
    if (typeof v === 'number') return v;
    var f = parseFloat(v); return isNaN(f) ? NaN : f;
  }
  function bool(k) {
    var e = ents[k]; if (!e) return undefined;
    if (typeof e.value === 'boolean') return e.value;
    if (e.state === 'ON') return true;
    if (e.state === 'OFF') return false;
    return undefined;
  }
  function str(k) {
    var e = ents[k]; if (!e) return undefined;
    if (e.value !== undefined && e.value !== null && typeof e.value !== 'boolean') return String(e.value);
    if (e.state !== undefined && e.state !== null) return String(e.state);
    return undefined;
  }
  function meta(k) {
    var e = ents[k] || {}, f = FB[k] || {};
    return {
      min: isFinite(e.min) ? e.min : f.min, max: isFinite(e.max) ? e.max : f.max,
      step: isFinite(e.step) && e.step > 0 ? e.step : (f.step || 1),
      uom: e.uom != null ? e.uom : (f.uom || '')
    };
  }
  function options(k) {
    var e = ents[k], o = (e && e.options && e.options.length) ? e.options : (FB_OPTIONS[k] || []);
    if (k === K.source && has(K.shtT) && !envOn()) o = o.filter(function (x) { return x.indexOf('ENV III') !== 0; });
    return o;
  }
  function decimalsOf(step) {
    if (!step || step >= 1) return 0;
    var s = String(step);
    if (s.indexOf('e-') >= 0) return parseInt(s.split('e-')[1], 10);
    var p = s.split('.')[1]; return p ? p.length : 0;
  }
  function fmt(v, d) { return isNaN(v) || v === null ? '--' : Number(v).toFixed(d); }

  // ------------------------------------------------------------------ api
  function qs(p) {
    if (!p) return '';
    return '?' + Object.keys(p).map(function (k) { return k + '=' + encodeURIComponent(p[k]); }).join('&');
  }
  // URL of an entity: the path derived from the id the device sent; fall back to
  // the entity name (ESPHome >= 2026) and to the object_id (older releases).
  function call(key, action, params) {
    var e = ents[key] || {}, parts = key.split('/'), domain = e.domain || parts[0], cands = [];
    function addc(u) { if (u && cands.indexOf(u) < 0) cands.push(u); }
    addc(e.goodUrl); addc(e.path);
    if (e.name) addc('/' + domain + '/' + encodeURIComponent(e.name));
    addc('/' + domain + '/' + encodeURIComponent(parts[1]));
    var i = 0, lastErr = null;
    function attempt() {
      if (i >= cands.length) return Promise.reject(lastErr || new Error('request failed'));
      var base = cands[i++];
      return fetch(base + '/' + action + qs(params), { method: 'POST' }).then(function (r) {
        if (r.ok) { e.goodUrl = base; return true; }
        lastErr = new Error('HTTP ' + r.status);
        if (r.status === 401) { loginLost(); throw new Error('log in again'); }
        if (r.status === 403) throw new Error('only with the installer password');
        if (r.status === 404) return attempt();
        throw lastErr;
      });
    }
    return attempt();
  }
  function setNumber(k, v) { return call(k, 'set', { value: v }); }
  function setSelect(k, o) { return call(k, 'set', { option: o }); }
  function setText(k, v) { return call(k, 'set', { value: v }); }
  function setSwitch(k, b) { return call(k, b ? 'turn_on' : 'turn_off'); }
  function press(k) { return call(k, 'press'); }

  // ------------------------------------------------------- toasts / modal
  var toastBox;
  function toast(msg, kind) {
    var t = h('div', { class: 'toast ' + (kind || 'ok'), html: svg(kind === 'err' ? 'alert' : 'check') }, h('span', { text: msg }));
    toastBox.appendChild(t);
    setTimeout(function () { t.remove(); }, kind === 'err' ? 5000 : 2600);
  }
  function confirmModal(title, text, okLabel, danger) {
    return new Promise(function (resolve) {
      var bg;
      function close(v) { bg.remove(); resolve(v); }
      bg = h('div', { class: 'modal-bg', onclick: function (ev) { if (ev.target === bg) close(false); } },
        h('div', { class: 'modal', role: 'dialog' },
          h('h3', { text: title }), h('p', { text: text }),
          h('div', { class: 'btns' },
            h('button', { class: 'btn', onclick: function () { close(false); } }, 'Cancel'),
            h('button', { class: 'btn ' + (danger ? 'danger solid' : 'primary'), onclick: function () { close(true); } }, okLabel))));
      document.body.appendChild(bg);
    });
  }

  // --------------------------------------------------------- form fields
  function stateIcon() { return h('span', { class: 'state-ic' }); }
  function saving(icEl, promise) {
    icEl.className = 'state-ic saving'; icEl.innerHTML = svg('spin');
    return promise.then(function () {
      icEl.className = 'state-ic saved'; icEl.innerHTML = svg('check');
      setTimeout(function () { if (icEl.className.indexOf('saved') >= 0) icEl.className = 'state-ic'; }, 1800);
    }, function (err) {
      icEl.className = 'state-ic error'; icEl.innerHTML = svg('x');
      toast('Could not save: ' + err.message, 'err');
      throw err;
    });
  }
  function field(label, help, controls, wide) {
    var el = h('div', { class: 'field' + (wide ? ' wide' : '') },
      h('div', { class: 'fl', text: label }),
      h('div', { class: 'fc' }, controls),
      help ? h('div', { class: 'fh', html: help }) : null);
    if (help) el.firstChild.appendChild(helpButton(el, label));
    return el;
  }
  // the explanation of a setting is one click away, not on the page
  function helpButton(el, label) {
    var b = h('button', { class: 'hq', type: 'button', 'aria-expanded': 'false', 'aria-label': 'Help: ' + label, html: svg('info') });
    b.addEventListener('click', function () { b.setAttribute('aria-expanded', String(el.classList.toggle('open'))); });
    return b;
  }
  function helpCard(icon, title, desc) {
    var c = card(icon, title, desc);
    if (desc) { c.classList.add('tip'); c.firstChild.appendChild(helpButton(c, title)); }
    return c;
  }
  // settings that are rarely touched: closed until opened
  function more(title, fields) {
    return h('details', { class: 'more' }, h('summary', null, ic('right'), title), h('div', { class: 'fields' }, fields));
  }
  function numberField(key, label, help) {
    var inp = h('input', { class: 'inp num', type: 'number', inputmode: 'decimal', 'aria-label': label });
    var uom = h('span', { class: 'uom' }), st = stateIcon(), editing = false;
    function refresh() {
      var m = meta(key);
      inp.min = m.min != null ? m.min : ''; inp.max = m.max != null ? m.max : ''; inp.step = m.step;
      uom.textContent = m.uom || '';
      if (!editing) { var v = num(key); inp.value = isNaN(v) ? '' : v.toFixed(decimalsOf(m.step)); }
    }
    inp.addEventListener('focus', function () { editing = true; });
    inp.addEventListener('blur', function () { editing = false; setTimeout(refresh, 50); });
    inp.addEventListener('keydown', function (ev) { if (ev.key === 'Enter') inp.blur(); });
    inp.addEventListener('change', function () {
      var m = meta(key), v = parseFloat(String(inp.value).replace(',', '.'));
      if (isNaN(v)) { refresh(); return; }
      if (m.min != null) v = Math.max(m.min, v);
      if (m.max != null) v = Math.min(m.max, v);
      var d = decimalsOf(m.step), s = v.toFixed(d);
      inp.value = s;
      saving(st, setNumber(key, s)).catch(refresh);
    });
    watch([key], refresh);
    return field(label, help, [inp, uom, st]);
  }
  function selectField(key, label, help) {
    var sel = h('select', { class: 'inp', 'aria-label': label }), st = stateIcon(), last = '';
    function refresh() {
      var opts = options(key), sig = opts.join('|');
      if (sig !== last) {
        sel.innerHTML = '';
        opts.forEach(function (o) { sel.appendChild(h('option', { value: o, text: o })); });
        last = sig;
      }
      var v = str(key); if (v !== undefined) sel.value = v;
    }
    sel.addEventListener('change', function () { saving(st, setSelect(key, sel.value)).catch(refresh); });
    watch(key === K.source ? [key, K.shtT] : [key], refresh);
    return field(label, help, [sel, st]);
  }
  function toggle(key, label, onChange) {
    var inp = h('input', { type: 'checkbox', 'aria-label': label });
    var el = h('label', { class: 'toggle' }, inp, h('span'));
    watch([key], function () { var b = bool(key); inp.checked = !!b; });
    inp.addEventListener('change', function () { onChange(inp.checked).catch(function () { inp.checked = !inp.checked; }); });
    return el;
  }
  function trvSwitch() {  // can be switched on only with a valve paired, as in the firmware
    var f = switchField(K.outTrv, 'Radiator valves', 'Shelly BLU TRV valves over Bluetooth open as much as the PID asks. ' +
      'Off: they regulate themselves again. It switches on once a valve is paired in <a href="#settings/valves">Valves</a>.');
    var inp = f.querySelector('.toggle input');
    watch([K.outTrv, K.valves], function () { inp.disabled = !isTrv() && !parseValves().v.length; });
    return f;
  }
  function switchField(key, label, help) {
    var st = stateIcon();
    var t = toggle(key, label, function (b) { return saving(st, setSwitch(key, b)); });
    return field(label, help, [st, t]);
  }
  function textField(key, label, help, placeholder, check) {
    var inp = h('input', { class: 'inp txt', type: 'text', placeholder: placeholder || '', spellcheck: 'false',
      autocapitalize: 'off', autocomplete: 'off', 'aria-label': label });
    var st = stateIcon(), editing = false;
    function refresh() {
      var e = ents[key]; if (e && e.maxlen) inp.maxLength = e.maxlen;
      if (!editing) { var v = str(key); inp.value = v === undefined ? '' : v; }
    }
    inp.addEventListener('focus', function () { editing = true; });
    inp.addEventListener('blur', function () { editing = false; setTimeout(refresh, 50); });
    inp.addEventListener('keydown', function (ev) { if (ev.key === 'Enter') inp.blur(); });
    inp.addEventListener('change', function () {
      var bad = check && check(inp.value.trim());
      if (bad) { toast(bad, 'err'); return; }   // the field goes back to the stored value on blur
      saving(st, setText(key, inp.value.trim())).catch(refresh);
    });
    watch([key], refresh);
    return field(label, help, [inp, st], true);
  }
  function passwordField(key, label, help, opt) {
    opt = opt || {};
    var inp = h('input', { class: 'inp txt', type: 'password', placeholder: 'leave empty to keep',
      autocomplete: 'new-password', 'aria-label': label });
    var st = stateIcon();
    var clr = h('button', { class: 'btn', title: 'Clear password', html: svg('trash'), onclick: function () {
      confirmModal('Clear password', opt.clearText || 'Remove the stored MQTT password?', 'Clear', true).then(function (ok) {
        if (ok) saving(st, setText(key, '')).then(function () { if (opt.saved) opt.saved(false); });
      });
    } });
    inp.addEventListener('keydown', function (ev) { if (ev.key === 'Enter') inp.blur(); });
    inp.addEventListener('change', function () {
      if (!inp.value) return;
      var v = inp.value; inp.value = '';
      var bad = opt.check && opt.check(v);
      if (bad) { toast(bad, 'err'); return; }
      saving(st, setText(key, v)).then(function () { if (opt.saved) opt.saved(true); });
    });
    return field(label, help, [inp, clr, st], true);
  }
  function readout(keys, label, render, help) {
    var out = h('div', { class: 'readout' });
    watch(keys, function () { var r = render(); out.textContent = r == null ? '--' : r; });
    return field(label, help, [out]);
  }
  // hardware-dependent parts of the UI: shown only once the device has the entity
  function has(k) { return !!ents[k]; }
  // the boiler stopped answering: its last flame / fault states are not shown
  function otSilent() { return str(K.otStatus) === 'No response from the boiler'; }
  function onlyIf(el, keys, test) {
    keys = [].concat(keys);
    el.classList.add('hide');
    watch(keys, function () { el.classList.toggle('hide', !(test ? test() : keys.every(has))); });
    return el;
  }
  // The local ENV III counts when its entities exist and it has delivered data, or when it is
  // the selected source: on the Shelly it is optional (Grove of the OpenTherm adapter v2.0).
  var envSeen = false;
  function envOn() {
    if (!has(K.shtT)) return false;
    if (!envSeen && !isNaN(num(K.shtT))) envSeen = true;
    return envSeen || srcKind() === 'env';
  }
  function srcKind() {  // selected temperature source: 'env' / 'mqtt' / 'ecowitt'
    var s = (str(K.source) || '').toLowerCase();
    if (s.indexOf('ecowitt') === 0) return 'ecowitt';
    if (s.indexOf('mqtt') === 0) return 'mqtt';
    return s ? 'env' : '';
  }
  var MODELS = { 'smart-thermostat': 'ESP32-S3-Zero', 'thermostat-m5': 'M5Stack AtomS3 Lite',
    'thermostat-shelly1g3': 'Shelly 1 Gen3', 'thermostat-shelly1g4': 'Shelly 1 Gen4' };
  function modelName(id) { return MODELS[id] || id || ''; }
  function button(label, icon, cls, onclick) {
    return h('button', { class: 'btn ' + (cls || ''), onclick: onclick }, icon ? ic(icon) : null, label);
  }
  function card(icon, title, desc) {
    var c = h('section', { class: 'card' }, h('h2', { html: svg(icon) }, title));
    if (desc) c.appendChild(h('p', { class: 'desc', html: desc }));
    return c;
  }
  function fmtTemp(k) { var v = num(k); return isNaN(v) ? '--' : v.toFixed(2) + ' ' + DEG + 'C'; }
  function fmtHum(k) { var v = num(k); return isNaN(v) ? '--' : v.toFixed(1) + ' %'; }
  function fmtPres(k) { var v = num(k); return isNaN(v) ? '--' : v.toFixed(1) + ' hPa'; }
  function fmtUptime(s) {
    if (isNaN(s)) return '--';
    s = Math.floor(s);
    var d = Math.floor(s / 86400), hh = Math.floor(s % 86400 / 3600), mm = Math.floor(s % 3600 / 60);
    return (d ? d + 'd ' : '') + (d || hh ? hh + 'h ' : '') + mm + 'm';
  }

  // ------------------------------------------------------------- setpoint
  var spPending = null, spTimer = null, spClear = null;
  // the device accepts up to its "Setpoint maximum" (35 C for rooms, up to 90 C for water)
  function spLimit(max) { var l = num(K.spMax); return isNaN(l) ? max : Math.min(max, l); }
  function spMeta() { var m = meta(K.sp); return { min: m.min != null ? m.min : 5, max: spLimit(m.max != null ? m.max : 35), step: m.step || 0.1 }; }
  function spValue() { return spPending != null ? spPending : num(K.sp); }
  function queueSetpoint(v, immediate) {
    var m = spMeta();
    v = Math.min(m.max, Math.max(m.min, Math.round(v / m.step) * m.step));
    spPending = +v.toFixed(1);
    markDirty(K.sp);
    clearTimeout(spTimer);
    spTimer = setTimeout(sendSetpoint, immediate ? 0 : 700);
  }
  function sendSetpoint() {
    if (spPending == null) return;
    var v = spPending;
    setNumber(K.sp, v.toFixed(1)).then(function () {
      clearTimeout(spClear);
      spClear = setTimeout(function () { if (spPending === v) { spPending = null; markDirty(K.sp); } }, 4000);
    }, function (err) {
      spPending = null; markDirty(K.sp); toast('Setpoint not saved: ' + err.message, 'err');
    });
  }
  watch([K.sp], function () {
    if (spPending != null && Math.abs(num(K.sp) - spPending) < 0.05) { spPending = null; }
  });

  // zone control: list of the zones, as sent by the firmware (tstat::Zones::list)
  function zoneCtl() { return bool(K.zCtl) === true; }
  function ownRoom() { return !zoneCtl() || bool(K.zOwn) !== false; }
  function parseZones() {
    return (str(K.zList) || '').split(';').filter(Boolean).map(function (z) {
      var p = z.split('|');
      return { name: p[0], state: p[1], out: parseFloat(p[2]), temp: parseFloat(p[3]), sp: parseFloat(p[4]), age: parseInt(p[5], 10) };
    });
  }

  // at least one output of the active profile is working
  function outOn() { var o = bool(K.outActive); return o === undefined ? bool(K.relay) : o; }
  function useRelay() { return bool(K.outRelay) !== false; }
  function isOt() { return bool(K.outOt) === true; }
  function isTrv() { return bool(K.outTrv) === true; }
  function isMod() { return isOt() || isTrv(); }  // the PID output is used as it is
  function parseValves() { try { var d = JSON.parse(str(K.valves) || '{}'); d.v = d.v || []; return d; } catch (e) { return { v: [] }; } }
  function verLess(a, b) {  // firmware versions: '1.2.4' < '1.3.2'
    var x = String(a).split('.'), y = String(b).split('.');
    for (var i = 0; i < 3; i++) { var p = parseInt(x[i], 10) || 0, q = parseInt(y[i], 10) || 0; if (p !== q) return p < q; }
    return false;
  }
  // PID with time-proportioning of the relay (not OpenTherm): usable output in % of the cycle,
  // as in the firmware (cycle at least 10 s; pulse >= minimum on, pause >= minimum off)
  function pwmUsed() { return str(K.algo) === 'PID' && !isMod(); }
  function pwmRange() {
    var c = Math.max(num(K.cycle) * 60, 10), a = num(K.minOn), b = num(K.minOff);
    if (isNaN(c) || isNaN(a) || isNaN(b)) return null;
    return { lo: Math.max(0, 100 * a / c), hi: Math.min(100, 100 * (c - b) / c) };
  }

  // ------------------------------------------------------------------ dial
  var A0 = -135, A1 = 135, C = 150, R = 122;
  function pt(a, r) { var t = a * Math.PI / 180; return [C + r * Math.sin(t), C - r * Math.cos(t)]; }
  function arc(a0, a1, r) {
    if (a1 < a0) { var t = a0; a0 = a1; a1 = t; }
    if (a1 - a0 < 0.01) a1 = a0 + 0.01;
    var p0 = pt(a0, r), p1 = pt(a1, r);
    return 'M' + p0[0].toFixed(2) + ' ' + p0[1].toFixed(2) + ' A' + r + ' ' + r + ' 0 ' + (a1 - a0 > 180 ? 1 : 0) +
      ' 1 ' + p1[0].toFixed(2) + ' ' + p1[1].toFixed(2);
  }
  function v2a(v) { var m = spMeta(); return A0 + (A1 - A0) * (Math.min(m.max, Math.max(m.min, v)) - m.min) / (m.max - m.min); }
  function buildDial() {
    var NS = 'http://www.w3.org/2000/svg';
    function s(tag, attrs) { var el = document.createElementNS(NS, tag); for (var k in attrs) el.setAttribute(k, attrs[k]); return el; }
    var root = s('svg', { viewBox: '0 0 300 300', role: 'img', 'aria-label': 'Thermostat dial' });
    var ticks = s('g', { class: 'dial-ticks' });
    root.appendChild(ticks);
    var track = s('path', { class: 'dial-track', d: arc(A0, A1, R) });
    var active = s('path', { class: 'dial-active', d: '' });
    var cur = s('line', { class: 'dial-cur' });
    var knob = s('circle', { class: 'dial-knob', r: 13, cx: C, cy: C - R });
    // larger invisible grab area over the knob: the only place that starts a drag.
    // It is an HTML element because browsers ignore touch-action inside SVG.
    var hit = h('div', { class: 'dial-grab', role: 'slider', 'aria-label': 'Setpoint knob' });
    var lmin = s('text', { class: 'dial-label', 'text-anchor': 'middle' });
    var lmax = s('text', { class: 'dial-label', 'text-anchor': 'middle' });
    [track, active, cur, knob, lmin, lmax].forEach(function (e) { root.appendChild(e); });
    var lastRange = '';
    function render() {
      var m = spMeta(), range = m.min + '-' + m.max;
      if (range !== lastRange) {
        lastRange = range; ticks.innerHTML = '';
        for (var t = Math.ceil(m.min); t <= m.max; t++) {
          var a = v2a(t), major = t % 5 === 0, p0 = pt(a, R - 24), p1 = pt(a, R - (major ? 34 : 29));
          ticks.appendChild(s('line', { x1: p0[0], y1: p0[1], x2: p1[0], y2: p1[1], class: major ? 'major' : '' }));
        }
        var pm = pt(A0, R + 4), px = pt(A1, R + 4);
        lmin.setAttribute('x', pm[0] - 6); lmin.setAttribute('y', pm[1] + 22); lmin.textContent = m.min + DEG;
        lmax.setAttribute('x', px[0] + 6); lmax.setAttribute('y', px[1] + 22); lmax.textContent = m.max + DEG;
      }
      var sp = spValue(), t2 = num(K.temp);
      if (!isNaN(sp)) {
        var ka = v2a(sp), kp = pt(ka, R);
        knob.setAttribute('cx', kp[0]); knob.setAttribute('cy', kp[1]);
        hit.style.left = (kp[0] / 3) + '%'; hit.style.top = (kp[1] / 3) + '%';
        knob.style.display = hit.style.display = '';
      } else knob.style.display = hit.style.display = 'none';
      if (!isNaN(t2)) {
        var ta = v2a(t2), c0 = pt(ta, R - 12), c1 = pt(ta, R + 12);
        cur.setAttribute('x1', c0[0]); cur.setAttribute('y1', c0[1]); cur.setAttribute('x2', c1[0]); cur.setAttribute('y2', c1[1]);
        cur.style.display = '';
      } else cur.style.display = 'none';
      if (!isNaN(sp) && !isNaN(t2)) {
        active.setAttribute('d', arc(v2a(t2), v2a(sp), R));
        active.style.opacity = outOn() ? '1' : '0.45';
      } else active.setAttribute('d', '');
    }
    // drag the knob to change the setpoint; touches elsewhere on the dial scroll
    // the page as usual (touch-action: none only on the knob grab area)
    var dragging = false;
    function angleFromEvent(ev) {
      var r = root.getBoundingClientRect();
      var x = (ev.clientX - r.left) / r.width * 300 - C, y = (ev.clientY - r.top) / r.height * 300 - C;
      return { a: Math.atan2(x, -y) * 180 / Math.PI, d: Math.sqrt(x * x + y * y) };
    }
    function setFromAngle(a) {
      if (a > A1 || a < A0) a = a > 0 ? A1 : A0;
      var m = spMeta();
      queueSetpoint(m.min + (a - A0) / (A1 - A0) * (m.max - m.min), false);
    }
    hit.addEventListener('pointerdown', function (ev) {
      if (isNaN(spValue())) return;
      dragging = true;
      if (hit.setPointerCapture) hit.setPointerCapture(ev.pointerId);
      clearTimeout(spTimer);
      ev.preventDefault();
    });
    hit.addEventListener('pointermove', function (ev) {
      if (!dragging) return;
      setFromAngle(angleFromEvent(ev).a); clearTimeout(spTimer);
    });
    function end() { if (dragging) { dragging = false; clearTimeout(spTimer); spTimer = setTimeout(sendSetpoint, 150); } }
    hit.addEventListener('pointerup', end);
    hit.addEventListener('pointercancel', end);
    hit.addEventListener('lostpointercapture', end);
    watch([K.sp, K.spMax, K.temp, K.relay, K.outActive], render);
    return [root, hit];
  }

  // ----------------------------------------------------------- home page
  function holdButton(icon, label, delta) {
    var b = h('button', { class: 'sp-btn', 'aria-label': label, html: svg(icon) });
    var t1 = null, t2 = null, fired = false;
    function step() { var v = spValue(); if (isNaN(v)) return; queueSetpoint(v + delta, false); }
    function stop() { clearTimeout(t1); clearInterval(t2); t1 = t2 = null; }
    b.addEventListener('pointerdown', function (ev) {
      ev.preventDefault(); fired = true; step();
      t1 = setTimeout(function () { t2 = setInterval(step, 110); }, 450);
    });
    ['pointerup', 'pointerleave', 'pointercancel'].forEach(function (e) { b.addEventListener(e, stop); });
    b.addEventListener('click', function () { if (!fired) step(); fired = false; });
    return b;
  }
  function segmented(key, items) {
    var el = h('div', { class: 'seg', role: 'group' });
    var btns = items.map(function (it) {
      var b = h('button', { class: it.cls || '', onclick: function () {
        if (str(key) === it.value) return;
        setSelect(key, it.value).catch(function (e) { toast('Not saved: ' + e.message, 'err'); });
      } }, it.icon ? ic(it.icon) : null, it.label || it.value);
      el.appendChild(b);
      return b;
    });
    watch([key], function () {
      var v = str(key);
      btns.forEach(function (b, i) { b.classList.toggle('active', items[i].value === v); });
    });
    return el;
  }

  function statusKind(s) {
    s = (s || '').toLowerCase();
    if (s.indexOf('heating') === 0) return ['heating', 'flame'];
    if (s.indexOf('cooling') === 0) return ['cooling', 'snow'];
    if (s.indexOf('fault') >= 0 || s.indexOf('overheat') >= 0) return ['fault', 'alert'];
    if (s.indexOf('autotun') >= 0) return ['autotune', 'tune'];
    if (s === 'off') return ['', 'power'];
    if (s.indexOf('waiting for the zone') === 0) return ['', 'clock'];
    return ['', 'idle'];
  }

  var sseOk = false;
  function buildHome() {
    var page = h('div', { class: 'page', id: 'page-home' });
    var banners = h('div', { class: 'banners' });
    page.appendChild(banners);
    watch([K.fault, K.active, K.status, K.tune, K.mqStatus, K.mqEnabled, K.enabled, K.overheat, K.devT, K.shtT, K.source, K.srvOn, K.srvStatus,
      K.outOt, K.otStatus, K.otFault, K.otNotice, K.zCtl, K.zOwn, K.zList, K.outTrv, K.valves, '_conn'], function () {
      banners.innerHTML = '';
      function b(kind, icon, title, text) {
        banners.appendChild(h('div', { class: 'banner ' + kind, html: svg(icon) }, h('div', null, h('b', { text: title }), text)));
      }
      if (!sseOk) b('conn', 'wifi', 'Connection to the thermostat lost', 'Reconnecting\u2026 values shown may be out of date.');
      if (bool(K.overheat) || str(K.status) === 'Overheat protection') {
        var dt = num(K.devT);
        b('fault', 'thermo', 'Overheat protection', 'The internal temperature of the device is ' + (isNaN(dt) ? 'too high' : dt.toFixed(1) + ' ' + DEG + 'C') +
          ': the relay is kept OFF until it has cooled down.');
      }
      if (bool(K.fault) && zoneCtl()) b('warn', 'alert', 'No temperature data for the own room',
        'The zones go on, the own room is not counted. If this thermostat has no sensor, switch off \u201cOwn room is a zone\u201d in Settings.');
      else if (bool(K.fault)) b('fault', 'alert', 'No temperature data', envOn()
        ? 'Neither the selected source nor the local ENV III sensor is delivering data. The relay is kept OFF for safety.'
        : 'The selected MQTT / Ecowitt source is not delivering data. The relay is kept OFF for safety.');
      if ((str(K.active) || '').indexOf('fallback') >= 0) b('warn', 'sensor', 'Remote sensor timeout', 'No MQTT / Ecowitt data received in time: using the local ENV III sensor until the remote data comes back.');
      if (str(K.status) === 'Autotuning') b('info', 'tune', 'PID auto-tune running', str(K.tune) || '');
      var ms = str(K.mqStatus) || '';
      if (bool(K.mqEnabled) && ms.indexOf('Error') === 0) b('warn', 'net', 'MQTT problem', ms);
      var ss = str(K.srvStatus) || '';
      if (bool(K.srvOn) && ss.indexOf('Error') === 0) b('warn', 'net', 'MQTT server problem', ss);
      if (zoneCtl() && bool(K.enabled) === false) b('warn', 'power', 'Thermostat off: no heat for the zones',
        'This thermostat drives the boiler for every zone: while it is off, the boiler stays off.');
      if (zoneCtl() && !ownRoom() && bool(K.enabled)) b('info', 'home', 'Boiler thermostat',
        'It follows the requests of the zones: the setpoint and the schedule of this page have no effect (its own room is not a zone).');
      var lost = zoneCtl() ? parseZones().filter(function (z) { return z.state === 'lost'; }) : [];
      if (lost.length) b('warn', 'net', 'Zones without data', lost.map(function (z) { return z.name; }).join(', ') +
        ': no message for more than 2 minutes. Their requests are not counted.');
      if (isOt() && str(K.otStatus) === 'No response from the boiler') b('warn', 'flame', 'OpenTherm: no response',
        'The boiler does not answer on the OpenTherm line: check the adapter and its two wires to the boiler.');
      if (isOt() && bool(K.otFault) && !otSilent()) b('fault', 'flame', 'Boiler fault', 'The boiler reports a fault: see its display.');
      if (isOt() && str(K.otNotice)) b('info', 'flame', 'OpenTherm notice', str(K.otNotice));
      var vLost = isTrv() ? parseValves().v.filter(function (x) { return x.st === 'lost'; }) : [];
      if (vLost.length) b('warn', 'radiator', 'Valve not reachable', vLost.map(function (x) { return x.n; }).join(', ') +
        ': it keeps its last position. CoperniTherm tries again by itself.');
    });

    var hero = h('div', { class: 'hero' });
    // ---- dial card
    var tempEl = h('div', { class: 'dial-temp' });
    var humEl = h('span');
    var presEl = h('span'), presBox = h('span', { class: 'dial-pres', html: svg('gauge') }, presEl);
    var chip = h('div', { class: 'chip' });
    var center = h('div', { class: 'dial-center' },
      h('div', { class: 'dial-caption', text: 'Current' }), tempEl,
      h('div', { class: 'dial-hum', html: svg('drop') }, humEl, presBox), chip);
    var dialWrap = h('div', { class: 'dial-wrap' }, buildDial(), center);
    var spNum = h('input', { class: 'num', type: 'text', inputmode: 'decimal', 'aria-label': 'Setpoint' });
    var spEditing = false;
    spNum.addEventListener('focus', function () { spEditing = true; spNum.select(); });
    spNum.addEventListener('blur', function () {
      spEditing = false;
      var v = parseFloat(spNum.value.replace(',', '.'));
      if (!isNaN(v) && Math.abs(v - spValue()) > 0.001) queueSetpoint(v, true); else markDirty(K.sp);
    });
    spNum.addEventListener('keydown', function (ev) {
      if (ev.key === 'Enter') spNum.blur();
      if (ev.key === 'ArrowUp') { ev.preventDefault(); queueSetpoint(spValue() + 0.1); }
      if (ev.key === 'ArrowDown') { ev.preventDefault(); queueSetpoint(spValue() - 0.1); }
    });
    var spCtl = h('div', { class: 'sp-control' },
      holdButton('minus', 'Decrease setpoint', -0.1),
      h('div', { class: 'sp-value' }, h('div', { class: 'lbl', text: 'Setpoint' }),
        h('div', { class: 'numrow' }, spNum, h('span', { class: 'unit', text: DEG + 'C' }))),
      holdButton('plus', 'Increase setpoint', 0.1));
    watch([K.sp], function () {
      if (spEditing) return;
      var v = spValue(); spNum.value = fmt(v, 1);
      spNum.classList.toggle('pending', spPending != null);
    });
    watch([K.temp], function () {
      var v = num(K.temp);
      tempEl.innerHTML = '';
      tempEl.appendChild(document.createTextNode(isNaN(v) ? '--.-' : v.toFixed(1)));
      tempEl.appendChild(h('sup', { text: DEG + 'C' }));
    });
    watch([K.hum], function () { var v = num(K.hum); humEl.textContent = isNaN(v) ? '--' : v.toFixed(0) + ' %'; });
    watch([K.pres, K.presSrc], function () {
      var v = num(K.pres);
      presBox.classList.toggle('hide', isNaN(v));
      presEl.textContent = isNaN(v) ? '' : v.toFixed(0) + ' hPa';
      presBox.title = str(K.presSrc) || '';
    });
    watch([K.status], function () {
      var s = str(K.status) || '\u2026', k = statusKind(s);
      chip.className = 'chip ' + k[0];
      chip.innerHTML = svg(k[1]);
      chip.appendChild(document.createTextNode(s));
    });
    hero.appendChild(h('section', { class: 'card dial-card' }, dialWrap, spCtl));

    // ---- side column
    var power = h('button', { class: 'power', onclick: function () {
      var b = !bool(K.enabled);
      setSwitch(K.enabled, b).catch(function (e) { toast('Not saved: ' + e.message, 'err'); });
    } }, h('span', { class: 'pi', html: svg('power') }),
      h('span', { class: 'pt' }, h('div', { class: 't', text: 'Thermostat' }), h('div', { class: 's' })));
    watch([K.enabled], function () {
      var b = bool(K.enabled);
      power.classList.toggle('on', !!b);
      power.querySelector('.s').textContent = b ? 'On \u2014 tap to switch off' : 'Off \u2014 tap to switch on';
    });
    var modeRow = h('div', { class: 'row' }, h('div', null, h('div', { class: 't', text: 'Mode' }),
      h('div', { class: 's', text: 'Heating or cooling' })),
      segmented(K.mode, [{ value: 'Heating', icon: 'flame', cls: 'heat' }, { value: 'Cooling', icon: 'snow', cls: 'cool' }]));
    var schedSub = h('a', { class: 's link', href: '#schedule' });
    watch([K.spMode, K.schedStatus], function () {
      schedSub.textContent = str(K.spMode) === 'Schedule' ? (str(K.schedStatus) || 'Weekly program') : 'Setpoint set by hand \u00b7 edit the program';
    });
    var schedRow = onlyIf(h('div', { class: 'row' }, h('div', { style: 'min-width:0' }, h('div', { class: 't', text: 'Setpoint' }), schedSub),
      segmented(K.spMode, [{ value: 'Manual', icon: 'hand' }, { value: 'Schedule', icon: 'calendar' }])), K.spMode);
    var controls = h('section', { class: 'card controls-card' }, power, modeRow, schedRow);

    function tile(icon, label, keys, render) {
      var v = h('div', { class: 'v' }), sub = h('div', { class: 'sub' });
      var t = h('div', { class: 'tile' }, h('div', { class: 'k', html: svg(icon) }, label), v, sub);
      watch(keys, function () { render(v, sub); });
      return t;
    }
    var tiles = h('div', { class: 'tiles' },
      tile('bolt', 'Output', [K.relay, K.outActive, K.mode, K.outRelay, K.outOt, K.relayInv, K.otSet, K.otFlame, K.otStatus, K.outTrv, K.valves], function (v, sub) {
        var b = outOn(), cool = str(K.mode) === 'Cooling', inv = bool(K.relayInv) && useRelay() ? ' (inverted)' : '';
        v.textContent = b === undefined ? '--' : (b ? 'ON' : 'OFF');
        v.classList.toggle('on', !!b);
        if (isOt() && !cool) {  // OpenTherm: flow setpoint sent to the boiler; the relay has its threshold
          var f = num(K.otSet);
          sub.textContent = 'OpenTherm \u00b7 ' + (b && f > 0 ? 'flow ' + f.toFixed(1) + ' ' + DEG + 'C' : 'heating off') +
            (bool(K.otFlame) && !otSilent() ? ' \u00b7 flame on' : '') +
            (useRelay() ? ' \u00b7 ' + (bool(K.relay) ? 'relay on' : 'relay off') + inv : '');
          return;
        }
        if (isTrv()) {  // radiator valves: their opening; the relay has its threshold
          var vd = parseValves();
          sub.textContent = 'valves ' + (vd.v.length && vd.want >= 0 ? vd.want + ' %' : '--') +
            (useRelay() ? ' \u00b7 ' + (bool(K.relay) ? 'relay on' : 'relay off') + inv : '');
          return;
        }
        sub.textContent = (b ? (cool ? 'cooling active' : 'heating active') : 'output off') + ' \u00b7 ' +
          (useRelay() ? 'relay + MQTT' : 'MQTT only') + inv;
      }),
      tile('sensor', 'Sensor', [K.active, K.source, K.ecoSensor], function (v, sub) {
        var a = str(K.active) || '--';
        v.textContent = a.replace(' (fallback)', '').replace(' (MQTT fallback)', '');
        if (a.indexOf('fallback') >= 0) { sub.textContent = 'fallback (remote data timeout)'; return; }
        var k = srcKind(), es = (str(K.ecoSensor) || '').replace(/ \(.*\)$/, '');
        sub.textContent = 'selected: ' + (k === 'ecowitt' ? 'Ecowitt' + (es ? ' \u00b7 ' + es : '') :
          (k === 'mqtt' ? 'MQTT JSON' : (k === 'env' ? 'ENV III' : '--')));
      }),
      onlyIf(tile('home', 'Zones', [K.zList, K.zStatus, K.zCtl], function (v, sub) {
        var z = parseZones(), n = z.filter(function (x) { return x.state === 'on'; }).length;
        v.textContent = n + ' / ' + z.length;
        v.classList.toggle('on', n > 0);
        sub.textContent = str(K.zStatus) || '';
      }), [K.zCtl], zoneCtl),
      tile('tune', 'Control', [K.algo, K.pidOut, K.hyst, K.profile], function (v, sub) {
        var a = str(K.algo) || '--'; v.textContent = a;
        var u = num(K.pidOut), p = str(K.profile);
        sub.textContent = (p ? p + ' \u00b7 ' : '') +
          (a === 'PID' ? ('output ' + (isNaN(u) ? '--' : u.toFixed(0)) + ' %') : ('band ' + fmt(num(K.hyst), 1) + ' ' + DEG + 'C'));
      }),
      tile('net', 'MQTT', [K.mqConn, K.mqEnabled, K.mqStatus], function (v, sub) {
        var en = bool(K.mqEnabled), c = bool(K.mqConn);
        v.textContent = !en ? 'Off' : (c ? 'Online' : 'Offline');
        sub.textContent = str(K.mqStatus) || '';
      }),
      tile('wifi', 'WiFi', [K.rssi, K.ssid], function (v, sub) {
        var r = num(K.rssi); v.innerHTML = '';
        v.appendChild(document.createTextNode(isNaN(r) ? '--' : r.toFixed(0)));
        v.appendChild(h('small', { text: ' dBm' }));
        sub.textContent = str(K.ssid) || '';
      }),
      tile('gauge', 'Pressure', [K.pres, K.hum, K.presSrc], function (v, sub) {
        v.innerHTML = ''; var x = num(K.pres), hu = num(K.hum), ps = str(K.presSrc);
        v.appendChild(document.createTextNode(isNaN(x) ? '--' : x.toFixed(1)));
        v.appendChild(h('small', { text: ' hPa' }));
        // where the value comes from and whether it is absolute or sea level
        sub.textContent = ps && ps !== 'None' ? ps : 'humidity ' + (isNaN(hu) ? '--' : hu.toFixed(1) + ' %');
      }));
    hero.appendChild(h('div', { class: 'side' }, controls, h('section', { class: 'card' }, tiles)));
    page.appendChild(hero);
    page.appendChild(onlyIf(h('div', { class: 'account' }, button('Change password', 'key', '', changePassword)), ['_sess'], isUserRole));
    return page;
  }

  // -------------------------------------------------------- schedule page
  // One day at a time: tick the hours, type a temperature, OK.  The day is
  // stored on the device as text "17.0,17.0,...,20.0" (24 hourly values).
  function parseDay(s) {
    var v = (s || '').split(/[,; \t]+/).filter(function (x) { return x !== ''; }).map(parseFloat);
    return v.length === 24 && v.every(function (x) { return !isNaN(x); }) ? v : null;
  }
  function fmtDay(v) { return v.map(function (x) { return x.toFixed(1); }).join(','); }
  function tempColor(t) {  // 15 C blue -> 18.5 C neutral -> 22 C orange
    var a, b, k;
    if (t < 18.5) { a = [59, 130, 246]; b = [148, 163, 184]; k = (t - 15) / 3.5; } else { a = [148, 163, 184]; b = [249, 115, 22]; k = (t - 18.5) / 3.5; }
    k = Math.max(0, Math.min(1, k));
    return 'rgb(' + a.map(function (x, i) { return Math.round(x + (b[i] - x) * k); }).join(',') + ')';
  }
  function buildSchedule() {
    var page = h('div', { class: 'page', id: 'page-schedule' });
    var today = (new Date().getDay() + 6) % 7, day = today, sel = [], pending = {};
    function spRange() { var m = spMeta(); return [m.min, m.max]; }
    function dayValues(d) { return pending[d] || parseDay(str(SCHED[d])); }

    // ---- header: day selector + mode
    var dayName = h('div', { class: 'sch-day' }), dayHint = h('div', { class: 'sch-hint' });
    var prev = h('button', { class: 'btn icon', title: 'Previous day', html: svg('left'), onclick: function () { go(-1); } });
    var next = h('button', { class: 'btn icon', title: 'Next day', html: svg('right'), onclick: function () { go(1); } });
    function go(k) { day = (day + k + 7) % 7; sel = []; render(); }
    var c = card('calendar', 'Weekly schedule', 'Select the hours, type the temperature and press <b>OK</b>. ' +
      'Each hour runs from hh:00 to hh:59. The program is used when the setpoint mode is <b>Schedule</b>.');
    var modeRow = h('div', { class: 'sch-mode' },
      segmented(K.spMode, [{ value: 'Manual', icon: 'hand' }, { value: 'Schedule', icon: 'calendar' }]),
      h('div', { class: 'sch-status' }));
    watch([K.spMode, K.schedStatus, K.timeStatus, K.devTime], function () {
      var st = modeRow.querySelector('.sch-status'), on = str(K.spMode) === 'Schedule';
      var ts = str(K.timeStatus) || '', noClock = ts && ts.indexOf('NTP synchronized') < 0 && ts.indexOf('Ecowitt') < 0;
      st.innerHTML = '';
      st.appendChild(h('div', { text: on ? (str(K.schedStatus) || '') : 'Schedule off: the setpoint is set by hand' }));
      st.appendChild(h('div', { class: 'muted', html: svg('clock') + '<span>' + (str(K.devTime) || '--') + (ts ? ' · ' + ts : '') + '</span>' }));
      st.classList.toggle('warn', on && noClock);
    });
    c.appendChild(modeRow);
    c.appendChild(h('div', { class: 'sch-nav' }, prev, h('div', { class: 'sch-title' }, dayName, dayHint), next));

    // ---- editor bar
    var val = h('input', { class: 'inp num', type: 'text', inputmode: 'decimal', 'aria-label': 'Temperature for the selected hours', value: '20.0' });
    var okBtn = button('OK', 'check', 'primary', apply);
    val.addEventListener('keydown', function (ev) { if (ev.key === 'Enter') apply(); });
    var allBtn = button('All', null, '', function () { sel = []; for (var i = 0; i < 24; i++) sel.push(i); render(); });
    var noneBtn = button('None', null, '', function () { sel = []; render(); });
    var selInfo = h('span', { class: 'sch-sel' });
    c.appendChild(h('div', { class: 'sch-bar' },
      h('div', { class: 'sch-val' }, val, h('span', { class: 'unit', text: DEG + 'C' })), okBtn,
      h('div', { class: 'sch-selrow' }, selInfo, allBtn, noneBtn)));

    // ---- 24 hour cells
    var grid = h('div', { class: 'sch-grid' }), cells = [];
    for (var hr = 0; hr < 24; hr++) (function (i) {
      var cb = h('input', { type: 'checkbox', 'aria-label': (i < 10 ? '0' : '') + i + ':00' });
      var v = h('div', { class: 'v' });
      var cell = h('label', { class: 'sch-cell' }, cb, h('div', { class: 'hr', text: (i < 10 ? '0' : '') + i + ':00' }), v);
      cb.addEventListener('change', function () {
        var k = sel.indexOf(i);
        if (cb.checked && k < 0) sel.push(i);
        if (!cb.checked && k >= 0) sel.splice(k, 1);
        renderSel();
      });
      cells.push({ cell: cell, cb: cb, v: v });
      grid.appendChild(cell);
    })(hr);
    c.appendChild(grid);

    // ---- copy
    var copySel = h('select', { class: 'inp', 'aria-label': 'Copy to' });
    var copyBtn = button('Copy', 'upload', '', copyDay);
    c.appendChild(h('div', { class: 'sch-copy' }, h('span', { class: 'lbl', text: 'Copy this day to' }), copySel, copyBtn));

    // ---- week overview
    var week = h('div', { class: 'sch-week' });
    c.appendChild(h('div', { class: 'sub-title', text: 'Week overview' }));
    c.appendChild(week);
    c.appendChild(h('div', { class: 'sch-legend' }, h('span', { text: '15 ' + DEG + 'C' }), h('i'), h('span', { text: '22 ' + DEG + 'C' })));
    page.appendChild(c);

    function renderSel() {
      cells.forEach(function (o, i) { o.cb.checked = sel.indexOf(i) >= 0; o.cell.classList.toggle('sel', o.cb.checked); });
      selInfo.textContent = sel.length ? sel.length + (sel.length === 1 ? ' hour selected' : ' hours selected') : 'no hour selected';
      okBtn.disabled = !sel.length;
    }
    function render() {
      dayName.textContent = DAYS[day];
      dayHint.textContent = day === today ? 'today' : '';
      var v = dayValues(day), nowH = new Date().getHours();
      cells.forEach(function (o, i) {
        var t = v ? v[i] : NaN;
        o.v.textContent = isNaN(t) ? '--' : t.toFixed(1);
        o.cell.style.setProperty('--c', isNaN(t) ? 'transparent' : tempColor(t));
        o.cell.classList.toggle('now', day === today && i === nowH);
      });
      copySel.innerHTML = '';
      [['wd', 'Monday – Friday'], ['we', 'Saturday and Sunday'], ['all', 'All days']].concat(
        DAYS.map(function (d, i) { return [String(i), d]; }).filter(function (x) { return x[0] !== String(day); })).forEach(function (o) {
        copySel.appendChild(h('option', { value: o[0], text: o[1] }));
      });
      week.innerHTML = '';
      DAYS.forEach(function (d, di) {
        var dv = dayValues(di), row = h('button', { class: 'sch-wrow' + (di === day ? ' cur' : ''), title: d,
          onclick: function () { day = di; sel = []; render(); } }, h('span', { class: 'wd', text: d.slice(0, 3) }));
        var bar = h('span', { class: 'wbar' });
        for (var i = 0; i < 24; i++) bar.appendChild(h('i', { style: 'background:' + (dv ? tempColor(dv[i]) : 'var(--line)'), title: (dv ? dv[i].toFixed(1) + ' ' + DEG + 'C' : '') }));
        row.appendChild(bar);
        week.appendChild(row);
      });
      renderSel();
    }
    function send(d, v) {
      pending[d] = v;
      render();
      return setText(SCHED[d], fmtDay(v)).then(function () { delete pending[d]; render(); },
        function (e) { delete pending[d]; render(); throw e; });
    }
    function apply() {
      if (!sel.length) { toast('Select one or more hours first', 'err'); return; }
      var t = parseFloat(String(val.value).replace(',', '.')), r = spRange();
      if (isNaN(t)) { toast('Type a temperature', 'err'); return; }
      t = Math.round(Math.max(r[0], Math.min(r[1], t)) * 10) / 10;
      val.value = t.toFixed(1);
      var v = (dayValues(day) || []).slice();
      if (v.length !== 24) { toast('Program not loaded yet', 'err'); return; }
      sel.forEach(function (i) { v[i] = t; });
      var n = sel.length;
      sel = [];
      send(day, v).then(function () { toast(DAYS[day] + ': ' + n + (n === 1 ? ' hour' : ' hours') + ' set to ' + t.toFixed(1) + ' ' + DEG + 'C'); },
        function (e) { toast('Not saved: ' + e.message, 'err'); });
    }
    function copyDay() {
      var src = dayValues(day), k = copySel.value, targets = [];
      if (!src) return;
      if (k === 'wd') targets = [0, 1, 2, 3, 4]; else if (k === 'we') targets = [5, 6];
      else if (k === 'all') targets = [0, 1, 2, 3, 4, 5, 6]; else targets = [parseInt(k, 10)];
      targets = targets.filter(function (d) { return d !== day; });
      Promise.all(targets.map(function (d) { return send(d, src.slice()); })).then(function () {
        toast(DAYS[day] + ' copied to ' + targets.map(function (d) { return DAYS[d].slice(0, 3); }).join(', '));
      }, function (e) { toast('Not saved: ' + e.message, 'err'); });
    }
    watch(SCHED.concat([K.sp, K.spMax]), render);
    setInterval(function () { var t = (new Date().getDay() + 6) % 7; if (t !== today) today = t; render(); }, 60000);
    render();
    return page;
  }

  // -------------------------------------------------------- settings page
  function buildSettings() {
    var page = h('div', { class: 'page', id: 'page-settings' });
    // a menu with a live line for each section, and one section at a time (phone: the menu first, then the section)
    var nav = h('nav', { class: 'snav', 'aria-label': 'Settings' }), panes = h('div', { class: 'spanes' });
    var sett = h('div', { class: 'sett index' }, nav, panes), secs = {};
    page.appendChild(sett);
    function section(id, icon, title, keys, summary, two) {
      var line = h('span', { class: 'ss' });
      if (keys) watch(keys, function () { line.textContent = summary() || '--'; });
      var link = h('a', { class: 'sn', href: '#settings/' + id }, ic(icon), h('span', { class: 'st' }, h('span', { class: 'sh', text: title }), line), ic('right', 'chev'));
      var grid = h('div', { class: 'grid' + (two ? ' two' : '') });
      var pane = h('div', { class: 'spane', id: 'settings-' + id }, h('a', { class: 'sback', href: '#settings' }, ic('left'), h('span', { text: 'Settings' })), grid);
      nav.appendChild(link); panes.appendChild(pane);
      secs[id] = { link: link, pane: pane };
      return grid;
    }
    page.show = function (id) {
      if (id === 'logs') id = 'system';  // the logs are in System since v1.19.0
      if (!secs[id]) id = '';
      sett.classList.toggle('index', !id);
      Object.keys(secs).forEach(function (n) {
        secs[n].link.classList.toggle('active', n === id);
        secs[n].pane.classList.toggle('active', n === id);
      });
      if (id === 'network') netScan(); else netStop();
    };
    var gThermo = section('thermostat', 'thermo', 'Thermostat', [K.mode, K.algo, K.outOt, K.outTrv, K.profile], function () {
      return [str(K.mode), isMod() ? 'PID' : str(K.algo), str(K.profile)].filter(Boolean).join(' \u00b7 ');
    });
    var gOut = section('outputs', 'power', 'Outputs', [K.outRelay, K.outOt, K.outTrv], function () {
      return [bool(K.outRelay) ? 'Relay' : '', isOt() ? 'OpenTherm' : '', isTrv() ? 'Valves' : '', 'MQTT'].filter(Boolean).join(' \u00b7 ');
    });
    var gValves = section('valves', 'radiator', 'Valves', [K.valves, K.outTrv], function () {
      var d = parseValves(), n = d.v.length;
      if (!n) return 'No valves paired';
      return n + (n === 1 ? ' valve' : ' valves') + ' \u00b7 ' + (isTrv() ? (d.want >= 0 ? d.want + ' %' : '--') : 'output off');
    });
    var gSens = section('sensor', 'sensor', 'Sensor', [K.temp, K.active], function () {
      return fmtTemp(K.temp) + ' \u00b7 ' + (str(K.active) || '--');
    });
    var gClock = section('clock', 'calendar', 'Schedule and clock', [K.spMode, K.devTime], function () {
      return [str(K.spMode), str(K.devTime)].filter(Boolean).join(' \u00b7 ');
    });
    var gMqtt = section('mqtt', 'net', 'MQTT', [K.mqStatus, K.srvOn], function () {
      return (str(K.mqStatus) || '--') + (bool(K.srvOn) ? ' \u00b7 server on' : '');
    });
    var gZones = section('zones', 'home', 'Zones', [K.zReq, K.zCtl, K.zList], function () {
      return zoneCtl() ? parseZones().length + ' zones' : (bool(K.zReq) ? 'Heat request to boiler' : 'Off');
    });
    var gNet = section('network', 'wifi', 'Network', null, null);
    secs.network.link.querySelector('.ss').textContent = 'Thermostats on this network';
    var gSys = section('system', 'chip', 'System', [K.fwVer], function () { return 'Firmware ' + (str(K.fwVer) || '--'); }, true);
    watch([K.zCtl], function () { secs.zones.link.classList.toggle('hide', !has(K.zCtl)); });
    watch([K.valves], function () { secs.valves.link.classList.toggle('hide', !has(K.valves)); });

    // ---- thermostat
    var c1 = helpCard('thermo', 'Thermostat', 'Operating mode, control profile and algorithm.');
    c1.appendChild(h('div', { class: 'fields' },
      selectField(K.mode, 'Operating mode', '<b>Heating</b>: output ON when below the setpoint. <b>Cooling</b>: output ON when above the setpoint.'),
      selectField(K.profile, 'Control profile', 'Each profile keeps its own algorithm, hysteresis, minimum times, PID values, ' +
        'auto-tune options and outputs: choosing a profile loads them, and every change is saved in the active profile. ' +
        'Factory values: <b>Heat pump</b> long minimum times, relay off (the heat pump is driven over MQTT); <b>Boiler</b> and <b>Custom</b> relay on. ' +
        'Switching stops a running auto-tune.'),
      onlyIf(selectField(K.algo, 'Control algorithm', 'Hysteresis (on/off) or PID with time-proportioning of the relay.'), [K.algo, K.outOt, K.outTrv], function () { return !isMod(); }),
      onlyIf(readout([K.algo], 'Control algorithm', function () { return 'PID'; }, 'OpenTherm and the radiator valves always use the PID.'), [K.algo, K.outOt, K.outTrv], isMod),
      onlyIf(numberField(K.hyst, 'Hysteresis', 'Total switching band centred on the setpoint (heating: ON at setpoint \u2212 H/2, OFF at setpoint + H/2).'),
        [K.algo, K.outOt, K.outTrv], function () { return str(K.algo) !== 'PID' && !isMod(); })));
    c1.appendChild(more('Limits', [
      numberField(K.minOn, 'Minimum on time', 'Anti short-cycle protection: the output stays ON at least this long (not applied on faults).'),
      numberField(K.minOff, 'Minimum off time', 'The output stays OFF at least this long before switching on again (also after boot).'),
      numberField(K.spMax, 'Setpoint maximum', 'Upper limit of the setpoint and of the weekly program: 35 ' + DEG + 'C for rooms, ' +
        'up to 90 ' + DEG + 'C to control a water temperature (e.g. a buffer tank).')]));
    gThermo.appendChild(c1);

    // ---- outputs
    var c15 = helpCard('power', 'Outputs', 'Relay, OpenTherm and radiator valves are saved in the active control profile. With all of them off the thermostat only publishes its request on MQTT.');
    c15.appendChild(h('div', { class: 'fields' },
      switchField(K.outRelay, 'Relay', 'The relay follows the heating / cooling request. Relay on or off, the request is always published ' +
        'on MQTT too (<code>relay</code> topic).'),
      onlyIf(switchField(K.relayInv, 'Inverted relay', '<b>Off</b>: the contact closes when heating / cooling is requested. ' +
        '<b>On</b>: the contact opens on request, for normally-open zone valves (closed when powered) or a normally-closed wiring. ' +
        'Same for every profile; faults, boot and updates leave the output in its \u201cno request\u201d state. ' +
        'Output and Relay always show the request, not the contact.'), K.relayInv),
      onlyIf(numberField(K.relayThr, 'Relay threshold', 'PID output from which the relay switches on; it switches off 5 points below. ' +
        '0 = any request. It applies to the <code>relay</code> topic and to the heat request of a zone too.'), [K.outOt, K.outTrv, K.relayThr], function () { return isMod() && has(K.relayThr); }),
      onlyIf(switchField(K.outOt, 'OpenTherm', 'A modulating boiler gets the flow temperature computed by the PID (OpenTherm adapter required). ' +
        'In <b>Cooling</b> mode the boiler stays off; the relay and MQTT follow the request.'), K.outOt),
      onlyIf(numberField(K.flowMin, 'Flow temperature minimum', 'OpenTherm: flow temperature at 0 % PID output. ' +
        'Below this the boiler is not worth running.'), [K.outOt, K.flowMin], function () { return isOt() && has(K.flowMin); }),
      onlyIf(numberField(K.flowMax, 'Flow temperature maximum', 'OpenTherm: flow temperature at 100 % PID output and during the auto-tune. ' +
        'About 40 ' + DEG + 'C for floor heating, 60\u201370 ' + DEG + 'C for radiators.'), [K.outOt, K.flowMax], function () { return isOt() && has(K.flowMax); }),
      onlyIf(trvSwitch(), K.outTrv)));
    gOut.appendChild(c15);

    // ---- PID
    var c2 = helpCard('tune', 'PID', 'Used when the control algorithm is <b>PID</b>; values of the active control profile. Units: Kp 1/' + DEG + 'C, Ki 1/(' + DEG + 'C\u00b7s), Kd s/' + DEG + 'C; output 0\u2013100 % of the cycle time.');
    var tuneMsg = h('div', { class: 'readout' });
    watch([K.tune], function () { tuneMsg.textContent = str(K.tune) || '--'; });
    var startBtn = button('Start auto-tune', 'play', 'go', function () {
      var n = num(K.tuneCyc), r = num(K.tuneRise), f = num(K.tuneFall);
      var maxH = (isNaN(r) || isNaN(f)) ? null : r + f;
      confirmModal('Start PID auto-tune', 'The relay will be cycled around the current setpoint to measure the response of your system: ' +
        (isNaN(n) ? '' : (n + 1) + ' cycles, the first one discarded. ') +
        'This can take several hours' + (maxH ? ' (each cycle up to ' + maxH + ' h with the limits set)' : '') + '. ' +
        'Keep the setpoint close to the usual operating temperature and avoid changing it meanwhile.', 'Start', false)
        .then(function (ok) { if (ok) press(K.tuneStart).then(function () { toast('Auto-tune requested'); }, function (e) { toast(e.message, 'err'); }); });
    });
    var stopBtn = button('Stop', 'x', '', function () { press(K.tuneStop).catch(function (e) { toast(e.message, 'err'); }); });
    watch([K.status, K.enabled], function () {
      var running = str(K.status) === 'Autotuning';
      startBtn.disabled = running || bool(K.enabled) === false;
      stopBtn.disabled = !running;
    });
    // its values only with the PID; the auto-tune always, because it can start from the hysteresis
    c2.appendChild(onlyIf(h('div', { class: 'fields' },
      numberField(K.kp, 'Kp (proportional)'),
      numberField(K.ki, 'Ki (integral)'),
      numberField(K.kd, 'Kd (derivative)'),
      onlyIf(numberField(K.cycle, 'PID cycle time', 'Period of the relay time-proportioning (e.g. 50 % = ON for half of the cycle). ' +
        'Radiator valves: a new opening at most once per cycle, so that their batteries last; closed and fully open at once.'),
        [K.algo, K.outOt, K.outTrv], function () { return pwmUsed() || isTrv(); }),
      onlyIf(readout([K.cycle, K.minOn, K.minOff], 'Usable output', function () {
        var r = pwmRange();
        if (!r) return null;
        if (r.lo > r.hi + 0.05) return 'only 0 or 100 %';
        if (r.lo > r.hi - 0.05) return 'only 0, ' + r.lo.toFixed(0) + ' or 100 %';
        return r.lo.toFixed(0) + '\u2013' + r.hi.toFixed(0) + ' %';
      }, 'With the minimum on / off times of the Thermostat card: a pulse shorter than the minimum on time is skipped, ' +
        'a pause shorter than the minimum off time keeps the output on. Below this range the output stays off, above it stays on for the whole cycle.'),
        [K.algo, K.outOt, K.outTrv, K.cycle, K.minOn, K.minOff], pwmUsed),
      onlyIf(h('div', { class: 'note warn', html: svg('alert') + '<span>With these minimum times the PID can only switch the output on or off for the whole cycle. ' +
        'Use a cycle time of at least three times <i>minimum on + minimum off</i>, or shorter minimum times.</span>' }),
        [K.algo, K.outOt, K.outTrv, K.cycle, K.minOn, K.minOff], function () { var r = pwmRange(); return pwmUsed() && !!r && r.lo > r.hi - 0.05; }),
      readout([K.pidOut], 'PID output', function () { var u = num(K.pidOut); return isNaN(u) ? 'inactive' : u.toFixed(1) + ' %'; })),
      [K.algo, K.outOt, K.outTrv], function () { return isMod() || str(K.algo) === 'PID'; }));
    c2.appendChild(h('div', { class: 'sub-title', text: 'Auto-tune (relay method)' }));
    c2.appendChild(h('div', { class: 'fields' }, field('Status', null, [tuneMsg])));
    c2.appendChild(h('div', { class: 'btns' }, startBtn, stopBtn));
    c2.appendChild(more('Auto-tune options', [
      selectField(K.rule, 'Tuning rule', 'Tyreus-Luyben is conservative and suits room heating; Ziegler-Nichols is faster but overshoots.'),
      numberField(K.nb, 'Noise band', 'Relay switches at setpoint \u00b1 noise band; must be larger than the sensor noise.'),
      numberField(K.tuneCyc, 'Measured cycles', 'Oscillation cycles averaged for the result (1\u20135). One more cycle is run first and discarded. ' +
        'More cycles = more accurate, longer test.'),
      numberField(K.tuneRise, 'Max rise time', 'Longest wait for the temperature to rise above setpoint + band. The test fails if exceeded.'),
      numberField(K.tuneFall, 'Max fall time', 'Longest wait for the temperature to fall below setpoint \u2212 band. Slow, well insulated houses need more.')]));
    gThermo.appendChild(c2);

    // ---- temperature source
    var c3 = helpCard('sensor', 'Temperature source', 'Where the room temperature comes from: the local M5Stack ENV III (SHT30 + QMP6988 on I\u00b2C; ' +
      'on the Shelly on the Grove connector of the OpenTherm adapter v2.0), an external device publishing JSON <code>{"temperature": 21.5, "humidity": 45, "pressure": 1013.2}</code> ' +
      'on an MQTT topic (humidity and pressure optional), or an <b>Ecowitt</b> gateway, which sends its data directly to the thermostat ' +
      '(HTTP, no broker needed) or through MQTT. ' +
      'With a remote source selected, the local ENV III (if present) takes over when no data arrives within the timeout; ' +
      'without a local sensor the relay is switched off.');
    var remoteOnly = function () { var k = srcKind(); return k === 'mqtt' || k === 'ecowitt'; };
    c3.appendChild(h('div', { class: 'fields' },
      selectField(K.source, 'Temperature source'),
      onlyIf(textField(K.sensTopic, 'MQTT sensor topic', 'Topic of the external sensor (wildcards + and # allowed).', 'home/room/sensor'),
        [K.source], function () { return srcKind() === 'mqtt'; }),
      onlyIf(numberField(K.mqTimeout, 'Remote sensor timeout', 'Maximum age of the MQTT / Ecowitt data. Older data = not available ' +
        '(local ENV III used if present, otherwise relay OFF).'), [K.source], remoteOnly)));
    // what to type in the gateway (Weather Services -> Customized)
    var gwKv = h('div', { class: 'kv gw' });
    watch([K.ip, K.ecoHttpPort, K.mqTimeout], function () {
      var p = num(K.ecoHttpPort), to = num(K.mqTimeout);
      gwKv.innerHTML = '';
      [['Customized', 'Enable'], ['Protocol Type Same As', 'Ecowitt'], ['Server IP / Hostname', str(K.ip) || 'IP of this thermostat'],
        ['Path', '/data/report/ (any path works)'], ['Port', isNaN(p) ? '--' : p.toFixed(0)],
        ['Upload Interval', isNaN(to) ? 'shorter than the remote sensor timeout' : 'shorter than ' + to.toFixed(0) + ' seconds']].forEach(function (r) {
        gwKv.appendChild(h('div', { text: r[0] })); gwKv.appendChild(h('div', { text: r[1] }));
      });
    });
    var gwSetup = more('Gateway settings', [h('p', { class: 'hint', html: 'In the web UI of the gateway: <i>Weather Services \u2192 Customized</i> (or <i>DIY Upload Servers</i> in the WS View app). ' +
      'The upload interval must be shorter than the <b>Remote sensor timeout</b> set above, otherwise the data expire between two uploads.' }), gwKv]);
    var eco = h('div', null,
      h('div', { class: 'sub-title', text: 'Ecowitt gateway' }),
      h('div', { class: 'fields' },
        selectField(K.ecoSensor, 'Ecowitt temperature sensor', '<b>Gateway</b>: sensor built into the gateway (tempinf / humidityin). ' +
          '<b>CH1\u2026CH8</b>: external WN31 / WH31 sensors (temp1f\u2026temp8f). <b>Outdoor array</b>: weather station (tempf). ' +
          '<b>WN34</b>: temperature-only probes (tf_ch1\u2026tf_ch8), for example on the flow pipe or in a storage tank.'),
        selectField(K.ecoPres, 'Ecowitt pressure', '<b>Relative</b>: sea-level value as calibrated in the gateway (baromrelin). ' +
          '<b>Absolute</b>: station pressure (baromabsin).')),
      onlyIf(h('div', null,
        h('div', { class: 'sub-title', text: 'Ecowitt over HTTP (no broker needed)' }),
        h('div', { class: 'fields' },
          switchField(K.ecoHttp, 'HTTP receiver', 'The gateway sends its data straight to the thermostat (Ecowitt protocol, HTTP POST).'),
          numberField(K.ecoHttpPort, 'HTTP port', 'Port 80 is used by this web UI: use another one (default 8080).'),
          readout([K.ecoHttpStatus], 'Receiver status', function () { return str(K.ecoHttpStatus); })),
        gwSetup), K.ecoHttp),
      more('Ecowitt over MQTT (optional)', [
        textField(K.ecoTopic, 'Ecowitt topic', 'Topic set in the MQTT settings of the gateway (leave empty if the HTTP receiver is used). ' +
          'The payload <code>tempinf=74.66&amp;baromrelin=30.059&amp;\u2026</code> is in ' + DEG + 'F / inHg and is converted to ' + DEG + 'C / hPa.', 'ecowitt/gw3000')]));
    c3.appendChild(onlyIf(eco, [K.source, K.ecoTopic], function () { return has(K.ecoTopic) && srcKind() === 'ecowitt'; }));
    c3.appendChild(h('div', { class: 'sub-title', text: 'Live readings (raw, before offsets and corrections)' }));
    c3.appendChild(h('div', { class: 'fields' },
      readout([K.active], 'Active sensor', function () { return str(K.active); }),
      onlyIf(readout([K.pres, K.presSrc], 'Pressure in use', function () {
        return fmtPres(K.pres) + '  \u00b7  ' + (str(K.presSrc) || '--');
      }, 'Value shown on the Home page, after the sea-level settings. Without pressure from the remote source the ENV III value is used.'), K.presSrc),
      onlyIf(readout([K.shtT, K.shtH, K.qmpP], 'ENV III', function () { return fmtTemp(K.shtT) + '  \u00b7  ' + fmtHum(K.shtH) + '  \u00b7  ' + fmtPres(K.qmpP); }), [K.shtT, K.source], envOn),
      readout([K.mqT, K.mqH, K.mqP], 'MQTT JSON', function () { return fmtTemp(K.mqT) + '  \u00b7  ' + fmtHum(K.mqH) + '  \u00b7  ' + fmtPres(K.mqP); }),
      onlyIf(readout([K.ecoT, K.ecoH, K.ecoP, K.ecoPres], 'Ecowitt', function () {
        var hh = num(K.ecoH), pt = (str(K.ecoPres) || '').toLowerCase();
        return fmtTemp(K.ecoT) + '  \u00b7  ' + (isNaN(hh) ? '--' : hh.toFixed(0) + ' %') + '  \u00b7  ' + fmtPres(K.ecoP) +
          (pt ? (pt.indexOf('abs') === 0 ? ' (abs.)' : ' (rel.)') : '');
      }), K.ecoT)));
    c3.appendChild(more('Calibration offsets', [
      onlyIf(numberField(K.shtTOff, 'ENV III temperature offset'), [K.shtTOff, K.shtT, K.source], function () { return has(K.shtTOff) && envOn(); }),
      onlyIf(numberField(K.shtHOff, 'ENV III humidity offset'), [K.shtHOff, K.shtT, K.source], function () { return has(K.shtHOff) && envOn(); }),
      numberField(K.mqTOff, 'MQTT / Ecowitt temperature offset'),
      numberField(K.mqHOff, 'MQTT / Ecowitt humidity offset')]));
    c3.appendChild(more('Atmospheric pressure', [
      numberField(K.alt, 'Altitude', 'Height of the installation above sea level, used to reduce an absolute pressure to sea level (not applied to the Ecowitt data).'),
      onlyIf(h('div', { class: 'note warn', html: svg('alert') + '<span>Altitude is 0 m: the sea-level switches have no effect until the altitude is set.</span>' }),
        [K.alt, K.slLocal, K.slMqtt], function () { return num(K.alt) === 0 && (bool(K.slLocal) === true || bool(K.slMqtt) === true); }),
      onlyIf(switchField(K.slLocal, 'Sea-level pressure: ENV III', 'The QMP6988 measures the absolute (station) pressure. Enable to show it reduced to sea level, as in weather reports.'), [K.slLocal, K.shtT, K.source], function () { return has(K.slLocal) && envOn(); }),
      switchField(K.slMqtt, 'Sea-level pressure: MQTT JSON', 'Enable only if the external sensor sends the absolute pressure; leave off if it already sends the sea-level value. ' +
        'For an Ecowitt gateway use the <b>Ecowitt pressure</b> selection instead.')]));
    gSens.appendChild(c3);

    // ---- MQTT
    var c4 = helpCard('net', 'MQTT broker', 'Custom topics for readings, relay state and full configuration; every payload is a JSON object. Home Assistant keeps using the native ESPHome API. ' +
      'Changes are applied automatically a couple of seconds after editing.');
    var dotEl = h('span', { class: 'dot' }), stEl = h('span');
    watch([K.mqConn, K.mqStatus, K.mqEnabled], function () {
      dotEl.className = 'dot ' + (bool(K.mqConn) ? 'on' : (bool(K.mqEnabled) ? 'off' : ''));
      stEl.textContent = str(K.mqStatus) || '--';
    });
    c4.appendChild(h('div', { class: 'fields' },
      switchField(K.mqEnabled, 'MQTT enabled'),
      textField(K.broker, 'Broker address', 'Host name or IP address (a port can be appended: host:1883). ' +
        'Leave empty when the <b>MQTT server</b> below runs on this thermostat: it connects to itself (127.0.0.1).', '192.168.1.10'),
      numberField(K.mqPort, 'Port', 'Usually 1883 (plain) or 8883 (TLS).'),
      textField(K.user, 'Username', null, 'optional'),
      passwordField(K.pass, 'Password', 'Write-only: the stored password is never shown.'),
      textField(K.prefix, 'Topic prefix', 'Root of the topics, with one or more levels: the same on all the thermostats of one heating system. ' +
        'Empty = <code>copernitherm</code>.', 'copernitherm'),
      textField(K.topicName, 'Topic name', 'This thermostat, after the prefix. Empty = device name.', 'automatic'),
      field('Status', null, [h('div', { class: 'readout' }, dotEl, ' ', stEl)])));
    c4.appendChild(h('div', { class: 'btns' }, button('Reconnect', 'restart', '', function () {
      press(K.mqReconnect).then(function () { toast('Reconnecting'); }, function (e) { toast(e.message, 'err'); });
    })));
    c4.appendChild(more('Advanced', [
      selectField(K.security, 'Security', '<b>CA bundle</b>: brokers with a certificate from a public CA. <b>Custom CA</b>: certificate compiled into the firmware (tstat_mqtt_ca.h). <b>Insecure</b>: encrypted, server not verified.'),
      switchField(K.mqVerify, 'Verify hostname', 'Check that the broker certificate matches the address (TLS only).'),
      textField(K.clientId, 'Client ID', 'Empty = device name.', 'automatic'),
      numberField(K.mqInterval, 'Publish interval', '<code>/state</code>, <code>/status</code> and the single topics (<code>/relay</code>, <code>/temperature</code>, \u2026) ' +
        'are published at every change and repeated at this interval. No message is retained by the broker.')]));
    var topics = h('div', { class: 'topics' });
    watch([K.mqPrefix], function () {
      var p = str(K.mqPrefix) || 'copernitherm/<device>';
      topics.innerHTML = '';
      [['/status', '{"status":"online"|"offline"} (last will)'],
        ['/state', 'all live values'],
        ['/config', 'all parameters'],
        ['/temperature  /humidity  /pressure  /setpoint', '{"temperature":21.43} ...'],
        ['/relay  /enabled  /mode  /algorithm', '{"relay":"ON"} {"enabled":true} {"mode":"heat"} ...'],
        ['/status_text  /source  /fault  /pid_output', 'diagnostics'],
        ['/event', 'relay changes, auto-tune results, overheat, command acks'],
        ['/set/<key>  or  /<key>/set', 'write one parameter: 21.5 or {"setpoint":21.5}'],
        ['/set', 'several parameters: {"setpoint":21.5,"mode":"heat"}']].forEach(function (r) {
        topics.appendChild(h('div', null, h('code', { text: p + r[0] }), h('span', { text: r[1] })));
      });
    });
    c4.appendChild(more('Topics', [topics]));

    // ---- built-in MQTT server
    var c10 = helpCard('net', 'MQTT server', 'A small MQTT broker built into the thermostat, for houses without one: enable it on <b>one</b> ' +
      'thermostat only. The Ecowitt gateway and the other thermostats connect to it; this thermostat connects to itself. ' +
      'Messages are delivered at QoS 0, only to who is connected: the retain flag is ignored.');
    var sDot = h('span', { class: 'dot' }), sSt = h('span');
    watch([K.srvOn, K.srvStatus], function () {
      var st = str(K.srvStatus) || '';
      sDot.className = 'dot ' + (st.indexOf('Running') === 0 ? 'on' : (bool(K.srvOn) ? 'off' : ''));
      sSt.textContent = st || '--';
    });
    var srvKv = h('div', { class: 'kv gw' });
    watch([K.ip, K.srvPort, K.srvUser, K.ecoTopic, K.mqTimeout, K.ecoHttpPort], function () {
      var ip = str(K.ip) || 'IP of this thermostat', p = num(K.srvPort), port = isNaN(p) ? '1883' : p.toFixed(0);
      var cred = str(K.srvUser) ? 'username / password set here' : 'not needed', et = str(K.ecoTopic), to = num(K.mqTimeout);
      srvKv.innerHTML = '';
      [['This thermostat', 'MQTT enabled, broker address empty'],
        ['Other thermostats', 'broker ' + ip + ', port ' + port + ', credentials: ' + cred],
        ['Ecowitt gateway (MQTT)', 'host ' + ip + ', port ' + port + ', topic ' + (et || 'as in \u201cEcowitt topic\u201d') +
          (isNaN(to) ? '' : ', interval shorter than ' + to.toFixed(0) + ' s')],
        ['Gateways without MQTT', 'HTTP upload to ' + ip + ':' + (isNaN(num(K.ecoHttpPort)) ? '8080' : num(K.ecoHttpPort).toFixed(0)) +
          ', passed on to the others on the Ecowitt topic']].forEach(function (r) {
        srvKv.appendChild(h('div', { text: r[0] })); srvKv.appendChild(h('div', { text: r[1] }));
      });
    });
    var srvHow = more('How to connect', [h('p', { class: 'hint', html: 'Reserve the IP address of this thermostat in the router (DHCP reservation): ' +
      'the other thermostats and the gateway find the server by its address. All thermostats use the same <b>Ecowitt topic</b>, ' +
      'each one selects its own sensor (CH1\u2026CH8).' }), srvKv]);
    var srvRuns = function () { return bool(K.srvOn) === true; };
    c10.appendChild(h('div', { class: 'fields' },
      switchField(K.srvOn, 'MQTT server', 'Accepts MQTT 3.1, 3.1.1 and 5 clients on the LAN.'),
      onlyIf(field('Status', null, [h('div', { class: 'readout' }, sDot, ' ', sSt)]), [K.srvOn], srvRuns),
      (function () {
        var f = readout([K.srvClients], 'Connected clients', function () {
          var l = str(K.srvClients);
          return l ? l.split(', ').join('\n') : (bool(K.srvOn) ? 'none' : null);
        });
        f.classList.add('stack', 'clients');
        return onlyIf(f, [K.srvOn], srvRuns);
      })(),
      onlyIf(h('div', { class: 'note warn', html: svg('alert') + '<span>The MQTT client of this thermostat is off: ' +
        'switch on <b>MQTT enabled</b> (broker address empty) to let it use the server too.</span>' }),
        [K.srvOn, K.mqEnabled], function () { return bool(K.srvOn) === true && bool(K.mqEnabled) === false; })));
    c10.appendChild(onlyIf(srvHow, [K.srvOn], srvRuns));
    c10.appendChild(more('Port and login', [
      numberField(K.srvPort, 'Port', 'Default 1883. Not 80 (web UI) nor the Ecowitt HTTP port.'),
      textField(K.srvUser, 'Username', 'Empty = anonymous access. When set, every client must log in with it (this thermostat does it by itself).', 'optional'),
      passwordField(K.srvPass, 'Password', 'Write-only: the stored password is never shown.')]));
    gMqtt.appendChild(c4);
    gMqtt.appendChild(onlyIf(c10, K.srvOn));

    // ---- zones: one thermostat per room, one boiler
    var c13 = helpCard('home', 'Zones', 'One thermostat per room and one boiler. Each <b>room</b> thermostat opens its own zone valve and sends its ' +
      'request of heat; the thermostat wired to the <b>boiler</b> switches it on while at least one room asks. ' +
      'The messages travel on MQTT: all the thermostats must use the same broker, or the <b>MQTT server</b> of the one at the boiler, ' +
      'and the same <b>Topic prefix</b> (it is so by default).');
    var zTable = h('div', { class: 'zones' });
    watch([K.zList, K.zCtl], function () {
      zTable.innerHTML = '';
      var z = parseZones();
      if (!z.length) { zTable.appendChild(h('div', { class: 'empty', text: 'No zones yet: switch on \u201cHeat request to boiler\u201d on the thermostats of the rooms, and check that the topic prefix is the same.' })); return; }
      var label = { on: 'asks for heat', off: 'satisfied', lost: 'no data', mode: 'other mode' };
      z.forEach(function (r) {
        var t = (isNaN(r.temp) ? '--' : r.temp.toFixed(1)) + ' / ' + (isNaN(r.sp) ? '--' : r.sp.toFixed(1)) + ' ' + DEG + 'C';
        zTable.appendChild(h('div', { class: 'zone ' + r.state },
          h('span', { class: 'dot ' + (r.state === 'on' ? 'on' : (r.state === 'lost' ? 'off' : '')) }),
          h('span', { class: 'zn', text: r.name }),
          h('span', { class: 'zt', text: t }),
          h('span', { class: 'zs', text: (label[r.state] || r.state) + (r.state === 'on' && !isNaN(r.out) ? ' \u00b7 ' + r.out.toFixed(0) + ' %' : '') }),
          h('span', { class: 'za', text: isNaN(r.age) ? '' : (r.age < 120 ? r.age + ' s' : fmtUptime(r.age)) })));
      });
    });
    var zHow = field('Zones', 'Temperature / setpoint, request, time since the last message. A zone silent for 2 minutes is not counted; ' +
      'without messages the boiler stays off.', [zTable]);
    zHow.classList.add('stack');
    var isCtl = function () { return has(K.zCtl) && zoneCtl(); };
    function zPrefix() { return str(K.mqPrefix) || 'copernitherm/<device>'; }
    var zTopic = readout([K.mqPrefix], 'Topic of this zone', function () { return zPrefix() + '/zone'; });
    var zFilter = readout([K.mqPrefix], 'Topics of the zones', function () { return zPrefix().replace(/[^\/]*$/, '') + '+/zone'; });
    zTopic.classList.add('stack', 'clients');
    zFilter.classList.add('stack', 'clients');
    var zStat = readout([K.zStatus], 'Zone status', function () { return str(K.zStatus); });
    zStat.classList.add('stack', 'clients');
    c13.appendChild(onlyIf(h('div', null,
      h('div', { class: 'sub-title', text: 'This thermostat is in a room' }),
      h('div', { class: 'fields' },
        switchField(K.zReq, 'Heat request to boiler', 'Sends the request of this room (and its temperature) to the thermostat of the boiler, every 30 seconds and at every change. ' +
          'In the list of the zones it has the <b>Name</b> set in <a href="#settings/system">System</a>.'),
        zTopic)),
      [K.zReq, K.zCtl], function () { return has(K.zReq) && !zoneCtl(); }));
    c13.appendChild(h('div', { class: 'sub-title', text: 'This thermostat drives the boiler' }));
    c13.appendChild(h('div', { class: 'fields' },
      switchField(K.zCtl, 'Zone control', 'The outputs of this thermostat follow the requests of the zones. Its own room can be a zone too, with the switch <b>Own room is a zone</b> that appears here. ' +
        'Only on the thermostat of the boiler.'),
      onlyIf(switchField(K.zOwn, 'Own room is a zone', '<b>On</b>: its own room counts too, with its sensor and setpoint. <b>Off</b>: it only drives the boiler, and needs no sensor.'), [K.zOwn, K.zCtl], isCtl),
      onlyIf(numberField(K.zValve, 'Valve opening time', 'The boiler starts only after a zone has been asking for this long, so that its valve is open. ' +
        'Thermoelectric heads take about 3 minutes; 0 = no wait.'), [K.zValve, K.zCtl], isCtl),
      onlyIf(zFilter, [K.mqPrefix, K.zCtl], isCtl),
      onlyIf(zStat, [K.zStatus, K.zCtl], isCtl),
      onlyIf(zHow, [K.zList, K.zCtl], isCtl),
      onlyIf(h('div', { class: 'note warn', html: svg('alert') + '<span>MQTT is off: the messages of the zones cannot travel. Set up the <b>MQTT broker</b> in the <a href="#settings/mqtt">MQTT</a> section.</span>' }),
        [K.zReq, K.zCtl, K.mqEnabled], function () { return (zoneCtl() || bool(K.zReq) === true) && bool(K.mqEnabled) === false; })));
    gZones.appendChild(onlyIf(c13, K.zCtl));

    // ---- radiator valves (valves.yaml): Shelly BLU TRV over Bluetooth, up to 6, in the room of this thermostat
    function sendValve(cmd) { return setText(K.valveCmd, cmd).catch(function () { toast('Not sent to the thermostat', 'err'); }); }
    var c16 = helpCard('radiator', 'Radiator valves', 'Shelly BLU TRV over Bluetooth, without a gateway: up to 6, all in the room of this thermostat. ' +
      'With <b>Radiator valves</b> on in <a href="#settings/outputs">Outputs</a> they open as much as the PID asks; off, they regulate themselves again. ' +
      'A valve moved by hand gets its position back within 30 minutes. The temperature measured next to the radiator is shown to compare it with the room: it is never used to regulate.');
    var PAIR_TEXT = {
      search: 'Looking for valves\u2026',
      wait: 'Put the valve in Bluetooth pairing mode (see Shelly\u2019s instructions).',
      trying: 'Pairing\u2026',
      paired: 'Paired.',
      pin: 'The valve asks for its PIN.',
      refused: 'The valve refused the pairing. Reset it to factory settings following Shelly\u2019s instructions, then pair again.',
      timeout: 'No valve could be paired: put it in Bluetooth pairing mode, then press Pair again.',
      unheard: 'No valve heard: check its batteries and its distance.',
      full: 'Six valves are already paired: forget one first.'
    };
    var vMsg = h('div', { class: 'readout' });
    var vPin = h('input', { class: 'inp txt', type: 'text', inputmode: 'numeric', maxlength: '6', placeholder: '123456',
      autocomplete: 'off', 'aria-label': 'PIN' });
    var vPair = button('Pair', 'plus', 'primary', function () { sendValve('pair'); });
    var vPinGo = button('Pair', 'plus', 'primary', function () {
      var p = vPin.value.trim();
      if (!/^\d{1,6}$/.test(p)) { toast('PIN: up to 6 digits', 'err'); return; }
      vPin.value = '';
      sendValve('pair:' + p);
    });
    watch([K.valves], function () {
      var d = parseValves(), t = PAIR_TEXT[d.pair] || '';
      if (d.pair === 'trying' && d.pa) t = 'Pairing with ' + d.pa + '\u2026';
      if (d.pair === 'paired' && d.pa) d.v.forEach(function (x) { if (x.a === d.pa) t = 'Paired: ' + x.n + '.'; });
      vMsg.textContent = t;
      vPair.disabled = d.pair === 'search' || d.pair === 'wait' || d.pair === 'trying';
    });
    c16.appendChild(h('div', { class: 'fields' },
      field('Pair a valve', 'Put the valve in Bluetooth pairing mode (see Shelly\u2019s instructions), then press <b>Pair</b>.', [vPair]),
      onlyIf(field('Pairing', null, [vMsg]), [K.valves], function () { var p = parseValves().pair; return !!p && p !== 'idle'; }),
      onlyIf(field('PIN of the valve', 'The PIN set on the valve with the Shelly app.', [vPin, vPinGo], true), [K.valves],
        function () { return parseValves().pair === 'pin'; })));
    var VSTATE = { ok: 'in position', move: 'moving', cal: 'calibrating', wait: 'waiting', lost: 'not reachable', self: 'self-regulating', forget: 'forgetting' };
    var vList = h('div', { class: 'valves' }), vOpen = {}, vCal = {};
    // calibration: from the press until the valve has finished (the thermostat says "cal" while it is asked or running)
    function calibrating(x) {
      var c = vCal[x.a];
      if (x.st === 'cal') { if (c) c.seen = true; return true; }
      if (!c) return false;
      if (c.seen || Date.now() - c.t > 15000) { delete vCal[x.a]; return false; }
      return true;
    }
    function ago(s) { return s < 0 ? '--' : (s < 120 ? s + ' s ago' : fmtUptime(s) + ' ago'); }
    function valveRow(x, d) {
      var room = num(K.temp), heard = x.h >= 0 && x.h < 600, moving = x.st === 'move' && d.want >= 0;
      var info = [];
      if (x.b >= 0) info.push('battery ' + x.b + ' %');
      if (heard) info.push(x.s + ' dBm');
      if (heard && x.t !== null) {
        var t = 'valve ' + x.t.toFixed(1) + ' ' + DEG + 'C';
        if (!isNaN(room)) {
          var dl = x.t - room;
          t += ' \u00b7 room ' + room.toFixed(1) + ' ' + DEG + 'C \u00b7 \u0394 ' + (dl < 0 ? '\u2212' : '+') + Math.abs(dl).toFixed(1) + ' ' + DEG + 'C';
        }
        info.push(t);
      }
      var name = h('input', { class: 'inp txt', type: 'text', maxlength: '24', value: x.n, 'aria-label': 'Name', spellcheck: 'false' });
      name.addEventListener('keydown', function (ev) { if (ev.key === 'Enter') name.blur(); });
      name.addEventListener('change', function () { var n = name.value.trim(); if (n && n !== x.n) sendValve('name:' + x.a + ':' + n); });
      var det = h('details', { class: 'more' }, h('summary', null, ic('right'), 'Details'), h('div', { class: 'fields' },
        field('Name', 'Shown here and on MQTT.', [name], true),
        field('Address', null, [h('div', { class: 'readout', text: x.a })]),
        field('Model and firmware', null, [h('div', { class: 'readout', text: (x.m || '--') + ' \u00b7 ' + (x.f || '--') })]),
        x.e ? field('Errors', 'As the valve reports them.', [h('div', { class: 'readout', text: x.e })]) : null,
        field('Last answer', null, [h('div', { class: 'readout', text: ago(x.c) })]),
        x.x ? field('Last problem', null, [h('div', { class: 'readout', text: x.x })]) : null,
        h('div', { class: 'btns' },
          (function () {
            var busy = calibrating(x);
            var b = button(busy ? 'Calibrating\u2026' : 'Calibrate', busy ? 'spin' : 'tune', busy ? 'cal busy' : 'cal', function () {
              vCal[x.a] = { t: Date.now(), seen: false };
              b.disabled = true; b.classList.add('busy'); b.lastChild.textContent = 'Calibrating\u2026';
              setText(K.valveCmd, 'calibrate:' + x.a).catch(function () { delete vCal[x.a]; b.disabled = false; toast('Not sent to the thermostat', 'err'); });
            });
            b.disabled = busy;
            return b;
          })(),
          button('Forget', 'trash', 'danger', function () {
            confirmModal('Forget ' + x.n, 'It regulates itself again, if it can be reached, and leaves this list.', 'Forget', true)
              .then(function (ok) { if (ok) sendValve('forget:' + x.a); });
          }))));
      if (vOpen[x.a]) det.open = true;
      det.addEventListener('toggle', function () { vOpen[x.a] = det.open; });
      return h('div', { class: ['valve', x.st].join(' ') },  // not 'valve ': the Italian version translates that word
        h('div', { class: 'vrow' },
          h('span', { class: 'dot ' + (x.st === 'ok' ? 'on' : (x.st === 'lost' ? 'off' : '')) }),
          h('span', { class: 'vn', text: x.n }),
          h('span', { class: 'vp', text: (x.p >= 0 ? x.p + ' %' : '--') + (moving ? ' \u2192 ' + d.want + ' %' : '') }),
          h('span', { class: 'vs', text: VSTATE[x.st] || x.st })),
        info.length ? h('div', { class: 'vi', text: info.join(' \u00b7 ') }) : null,
        x.f && x.f !== '?' && verLess(x.f, '1.3.2') ? h('div', { class: 'note', html: svg('info') + '<span>Firmware ' + x.f +
          ': update it with the Shelly app, older firmware runs down the batteries in this mode.</span>' }) : null,
        det);
    }
    watch([K.valves, K.temp], function () {
      var ae = document.activeElement;
      if (ae && ae.tagName === 'INPUT' && vList.contains(ae)) return;  // a name being typed
      var d = parseValves();
      vList.innerHTML = '';
      if (!d.v.length) { vList.appendChild(h('div', { class: 'empty', text: 'No valves paired yet.' })); return; }
      d.v.forEach(function (x) { vList.appendChild(valveRow(x, d)); });
    });
    vList.addEventListener('focusout', function () { setTimeout(function () { markDirty(K.valves); }, 300); });
    var c17 = card('radiator', 'Valves of this room', null);
    c17.appendChild(vList);
    gValves.appendChild(onlyIf(c16, K.valves));
    gValves.appendChild(onlyIf(c17, K.valves));

    // ---- OpenTherm boiler
    var c11 = helpCard('flame', 'OpenTherm boiler', 'Used when the <b>Output</b> of the active control profile is <b>OpenTherm</b>: ' +
      'the PID output becomes the flow temperature sent to the boiler (0 % = minimum, 100 % = maximum, set in the Outputs card); ' +
      'without heating demand the setpoint is 0 and the boiler stops heating. Hot water stays with the boiler.');
    var oDot = h('span', { class: 'dot' }), oSt = h('span');
    watch([K.otStatus, K.otFault], function () {
      var st = str(K.otStatus) || '';
      oDot.className = 'dot ' + (bool(K.otFault) ? 'off' : (st.indexOf('Connected') === 0 ? 'on' : 'off'));
      oSt.textContent = st || '--';
    });
    var yesNo = function (k, on, off) { var b = bool(k); return b === undefined || otSilent() ? null : (b ? on : off); };
    c11.appendChild(h('div', { class: 'fields' },
      field('Status', null, [h('div', { class: 'readout' }, oDot, ' ', oSt)]),
      readout([K.otSet], 'Flow setpoint', function () { var f = num(K.otSet); return isNaN(f) ? null : (f > 0 ? f.toFixed(1) + ' ' + DEG + 'C' : 'heating off'); },
        'Sent to the boiler, computed by the PID.'),
      readout([K.otTemp, K.otRet], 'Flow / return', function () { return fmtTemp(K.otTemp) + '  \u00b7  ' + fmtTemp(K.otRet); },
        'Measured by the boiler. A value the boiler does not report stays empty.'),
      readout([K.otMod], 'Modulation', function () { var m = num(K.otMod); return isNaN(m) ? null : m.toFixed(0) + ' %'; }),
      readout([K.otFlame, K.otCh, K.otDhw, K.otStatus], 'Burner', function () {
        var f = yesNo(K.otFlame, 'flame on', 'flame off');
        if (f === null) return null;
        return f + (bool(K.otCh) ? ' \u00b7 heating' : '') + (bool(K.otDhw) ? ' \u00b7 hot water' : '');
      }),
      readout([K.otFault, K.otStatus], 'Boiler fault', function () { return yesNo(K.otFault, 'YES \u2014 see the boiler display', 'no'); }),
      onlyIf(readout([K.otMaxCh], 'Boiler maximum', function () { var m = num(K.otMaxCh); return isNaN(m) ? null : m.toFixed(0) + ' ' + DEG + 'C'; },
        'Maximum flow setpoint set on the boiler (OpenTherm ID 57): above it the boiler does not heat the water, whatever the thermostat asks.'),
        K.otMaxCh),
      onlyIf(readout([K.otNotice], 'Notice', function () { return str(K.otNotice) || null; },
        'What the boiler does differently from what the thermostat asks.'), [K.otNotice], function () { return !!str(K.otNotice); }),
      onlyIf(readout([K.otReq, K.otMiss, K.otGap], 'Link', function () {
        var r = num(K.otReq), m = num(K.otMiss), g = num(K.otGap);
        if (isNaN(r)) return null;
        return r.toFixed(0) + ' sent \u00b7 ' + (isNaN(m) ? '--' : m.toFixed(0)) + ' missed \u00b7 ' + (isNaN(g) ? '--' : g.toFixed(1) + ' s');
      }, 'Requests sent since the last restart, how many got no answer, and the longest gap between two status answers ' +
        'in the last minutes. A gap well above 1 s, or answers that keep missing, are worth a report.'), K.otReq)));
    // boiler compatibility: the options of the OTGateway project, same names and meanings, so that its
    // list of boilers can be followed as it is (README, "Boiler compatibility")
    var otOpt = function (k, label, help) { return onlyIf(switchField(k, label, help), k); };
    c11.appendChild(onlyIf(more('Boiler compatibility (OTGateway options)', [
      h('p', { class: 'desc', html: 'Same names and meanings as in the OTGateway project, so that the settings ' +
      'its users found for each boiler can be copied here; the README lists them by make and model. All off by default: ' +
      'change them only if the boiler needs it.' }),
      onlyIf(selectField(K.otDisabling, 'Circuit disabling action', 'What the boiler receives when the heating stops. ' +
        '<b>Disable circuit and set the target temperature to 0</b>: the usual way. <b>Set the target temperature to 0</b>: the ' +
        'heating stays enabled and the burner stops on the setpoint, for boilers that stop the pump at once when the heating ' +
        'is disabled (if the boiler refuses the 0, the heating is disabled anyway). <b>Disable circuit only</b>: the last flow ' +
        'setpoint stays.'), K.otDisabling),
      otOpt(K.otImmergas, 'Fix for Immergas boilers', '0xCA in the low byte of the status request, as some Immergas boilers want.'),
      otOpt(K.otSummer, 'Summer/winter mode', 'Summer/winter flag of the status request (bit 5) always on.'),
      otOpt(K.otSummerHeat, 'Heating state as summer/winter mode', 'The flag follows the heating: on while the heating is off ' +
        '(with <b>Summer/winter mode</b> also on: on while heating).'),
      otOpt(K.otDhwBlock, 'DHW blocking', 'Hot water blocking flag of the status request (bit 6).'),
      otOpt(K.otCh2Always, 'CH2 always enabled', 'Second heating circuit always enabled (bit 4 of the status request).'),
      otOpt(K.otCh2Heat, 'Duplicate heating to CH2', 'The second circuit gets the same heat request and flow setpoint ' +
        '(OpenTherm ID 8), for boilers that heat on it.'),
      otOpt(K.otSyncMax, 'Sync max heating temp with target temp', 'The maximum flow setpoint of the boiler (ID 57) is written ' +
        'equal to the flow setpoint. The boiler may keep it in its memory: only if it needs it.'),
      onlyIf(numberField(K.otMember, 'Master member ID', 'MemberID code sent to the boiler (OpenTherm ID 2). <b>0</b> = not sent.'),
        K.otMember),
      onlyIf(numberField(K.otFlags, 'Master flags', 'Flags sent with the Master member ID. <b>0</b> = those reported by the boiler.'),
        K.otFlags),
      onlyIf(readout([K.otBoilerMember], 'Boiler member ID', function () { var m = num(K.otBoilerMember); return isNaN(m) ? null : m.toFixed(0); },
        'Reported by the boiler (OpenTherm ID 3). OTGateway sends this code back when its Master member ID is 0.'), K.otBoilerMember),
      onlyIf(numberField(K.otMaxMod, 'Max modulation level', 'Highest burner power the boiler may use, in % (OpenTherm ID 14). ' +
        '<b>0</b> = not sent: the boiler keeps its own setting.'), K.otMaxMod)]), K.otImmergas));
    gOut.appendChild(onlyIf(c11, [K.outOt, K.otStatus], function () { return has(K.otStatus) && isOt(); }));

    // ---- schedule and clock
    var c9 = helpCard('calendar', 'Schedule and clock', '<b>Manual</b>: the setpoint is set by hand. <b>Schedule</b>: the setpoint follows the ' +
      'weekly program of the <a href="#schedule">Schedule</a> page; a change by hand lasts until the next change of the program. ' +
      'The program needs the time: from the NTP server or, without NTP, from an Ecowitt gateway.');
    c9.appendChild(h('div', { class: 'fields' },
      selectField(K.spMode, 'Setpoint mode'),
      readout([K.schedStatus], 'Schedule status', function () { return str(K.schedStatus); }),
      textField(K.ntp, 'NTP server', 'Host name or IP address, e.g. <code>pool.ntp.org</code>, <code>it.pool.ntp.org</code> or the IP of the local router.', 'pool.ntp.org'),
      textField(K.tz, 'Time zone', 'POSIX time zone with daylight saving rules. Italy / central Europe: <code>CET-1CEST,M3.5.0,M10.5.0/3</code>; ' +
        'UK: <code>GMT0BST,M3.5.0/1,M10.5.0</code>; US Eastern: <code>EST5EDT,M3.2.0,M11.1.0</code>.', 'CET-1CEST,M3.5.0,M10.5.0/3'),
      readout([K.devTime], 'Device time', function () { return str(K.devTime); }),
      readout([K.timeStatus], 'Time source', function () { return str(K.timeStatus); })));
    gClock.appendChild(onlyIf(c9, K.spMode));

    // ---- inputs & protection (devices with a switch input / internal NTC)
    var c8 = helpCard('shield', 'Input and protection', 'The <b>SW</b> terminal can switch the thermostat on and off. ' +
      'The internal NTC protects the device: above the trip temperature (75 ' + DEG + 'C by default) the relay is forced OFF ' +
      'until the temperature drops below the release value (65 ' + DEG + 'C).');
    c8.appendChild(h('div', { class: 'fields' },
      onlyIf(selectField(K.swMode, 'Switch input mode', '<b>On/off switch</b>: closed = thermostat on, open = off. ' +
        '<b>Push button</b>: each press toggles the thermostat. The web UI / Home Assistant can still override until the next change of the input.'), K.swMode),
      onlyIf(readout([K.swIn], 'Switch input', function () { var b = bool(K.swIn); return b === undefined ? null : (b ? 'ON (closed)' : 'OFF (open)'); }), K.swIn),
      onlyIf(readout([K.devT], 'Device temperature', function () { var v = num(K.devT); return isNaN(v) ? null : v.toFixed(1) + ' ' + DEG + 'C'; }), K.devT),
      onlyIf(readout([K.overheat], 'Overheat protection', function () { var b = bool(K.overheat); return b === undefined ? null : (b ? 'ACTIVE \u2014 relay forced OFF' : 'normal'); }), K.overheat)));
    gOut.appendChild(onlyIf(c8, [K.swMode, K.devT], function () { return has(K.swMode) || has(K.devT); }));

    // ---- network: the CoperniTherm thermostats of this network (mDNS), searched only while the page is open
    var cNet = helpCard('wifi', 'Thermostats on this network', 'Every CoperniTherm of this network, with the name of its room and its address. ' +
      'The search starts when this page opens and takes a few seconds. A thermostat that does not answer is off, on another network, ' +
      'or has a firmware older than 1.20.0.');
    var netList = h('div', { class: 'netlist' }), netInfo = h('div', { class: 'netinfo' });
    var netTimer = null, netUntil = 0, netGen = 0;
    cNet.appendChild(netList);
    cNet.appendChild(netInfo);
    cNet.appendChild(h('div', { class: 'btns' }, button('Search again', 'restart', '', function () { netScan(); })));
    gNet.appendChild(cNet);
    function netRow(t) {
      var name = t.name || t.host, addr = t.ip ? 'http://' + t.ip + '/' : '';
      var link = addr && !t.self ? h('a', { href: addr, target: '_blank', rel: 'noopener', text: t.ip }) : h('span', { text: t.ip || '--' });
      return h('div', { class: 'netrow' + (t.self ? ' self' : '') },
        h('div', { class: 'nn' }, h('b', { text: name }), t.self ? h('span', { class: 'chip', text: 'This thermostat' }) : null),
        h('div', { class: 'na' }, link),
        h('div', { class: 'nm', text: [t.name ? t.host : '', modelName(t.model), t.version].filter(Boolean).join(' \u00b7 ') }));
    }
    function netShow(d) {
      netList.innerHTML = '';
      (d.thermostats || []).forEach(function (t) { netList.appendChild(netRow(t)); });
      var n = (d.thermostats || []).length;
      netInfo.textContent = d.searching ? 'Searching\u2026' : (n <= 1 ? 'No other thermostat answered.' : (n - 1) + (n === 2 ? ' other thermostat' : ' other thermostats'));
      secs.network.link.querySelector('.ss').textContent = d.searching || n <= 1 ? 'Thermostats on this network' : n + ' thermostats';
    }
    // each search has its own number: answers of a search that is no longer the current one are dropped
    function netFail() { netStop(); netInfo.textContent = 'No answer from this thermostat.'; }
    function netPoll(g) {
      fetch('/network.json', { cache: 'no-store' }).then(function (r) { return r.ok ? r.json() : null; }).then(function (d) {
        if (g !== netGen) return;
        var late = Date.now() > netUntil;
        if (!d) { if (late) netFail(); return; }
        netShow(late ? { thermostats: d.thermostats, searching: false } : d);
        if (!d.searching || late) netStop();
      }).catch(function () { if (g === netGen && Date.now() > netUntil) netFail(); });
    }
    function netScan() {
      netStop();
      var g = netGen;
      netInfo.textContent = 'Searching\u2026';
      netUntil = Date.now() + 8000;
      fetch('/network.json?scan=1', { cache: 'no-store' }).then(function (r) { return r.ok ? r.json() : null; }).then(function (d) {
        if (g !== netGen) return;
        if (!d) { netFail(); return; }
        netShow(d);
        if (d.searching) netTimer = setInterval(function () { netPoll(g); }, 700);
      }).catch(function () { if (g === netGen) netFail(); });
    }
    function netStop() { netGen++; if (netTimer) { clearInterval(netTimer); netTimer = null; } }

    // ---- system
    var c5 = helpCard('chip', 'System');
    var kv = h('div', { class: 'kv' });
    function kvRow(label, keys, f) { var v = h('div'); kv.appendChild(h('div', { text: label })); kv.appendChild(v); watch(keys, function () { v.textContent = f() || '--'; }); }
    kvRow('Device', ['_title'], function () { return deviceTitle; });
    kvRow('IP address', [K.ip], function () { return str(K.ip); });
    kvRow('WiFi network', [K.ssid], function () { return str(K.ssid); });
    kvRow('Signal', [K.rssi], function () { var r = num(K.rssi); return isNaN(r) ? null : r.toFixed(0) + ' dBm'; });
    kvRow('MAC address', [K.mac], function () { return str(K.mac); });
    kvRow('Uptime', [K.uptime], function () { return fmtUptime(num(K.uptime)); });
    kvRow('Free memory', [K.memFree, K.memLow], function () {
      var f = num(K.memFree), l = num(K.memLow);
      return isNaN(f) ? '--' : f.toFixed(0) + ' kB' + (isNaN(l) ? '' : ' (minimum ' + l.toFixed(0) + ' kB)');
    });
    kvRow('Model', [K.fwModel], function () { return modelName(str(K.fwModel)); });
    kvRow('Firmware', [K.fwVer, K.ver], function () {  // project version, then the ESPHome version
      var p = str(K.fwVer), e = str(K.ver);
      return p ? p + (e ? ' \u00b7 ESPHome ' + e : '') : e;
    });
    c5.appendChild(h('div', { class: 'fields', style: 'margin-bottom:10px' },
      textField(K.zName, 'Name', 'Shown at the top of the page and in the list of the zones. Empty = name of the device.', 'Dining room')));
    c5.appendChild(kv);
    c5.appendChild(onlyIf(h('div', { class: 'fields', style: 'margin-top:10px' },
      switchField(K.led, 'Status LED', 'Off = the status LED stays completely dark. It is switched on again by a factory reset (WiFi setup).')), K.led));
    c5.appendChild(h('div', { class: 'btns' },
      button('Restart', 'restart', '', function () {
        confirmModal('Restart', 'Restart the thermostat now? The relay is switched off during the reboot.', 'Restart', false).then(function (ok) {
          if (ok) press(K.restart).then(function () { toast('Restarting\u2026'); }, function (e) { toast(e.message, 'err'); });
        });
      }),
      button('Factory reset', 'alert', 'danger', function () {
        confirmModal('Factory reset', 'All settings are restored to their initial values and the WiFi credentials are erased. ' +
          'The thermostat restarts with its setup hotspot' + (has(K.led) ? (has(K.devT) ? ' (LED blinking once per second)' : ' (LED red)') : '') +
          ': connect to it to configure the WiFi again.', 'Erase and restart', true)
          .then(function (ok) {
            if (ok) press(K.factory).then(function () { toast('Factory reset: the device is restarting in setup mode'); }, function (e) { toast(e.message, 'err'); });
          });
      })));
    gSys.appendChild(c5);

    // ---- login of this web UI: two passwords, the roles are checked by the thermostat
    var c14 = helpCard('shield', 'Web login', 'Two passwords for this web UI. <b>Installer</b>: the whole page, its commands and the firmware upload. ' +
      '<b>User</b>, optional: Home and Schedule only, and the thermostat refuses the rest. Without the installer password anybody on the network can use the page. ' +
      'The login does not encrypt the connection, and does not cover the MQTT server nor the Ecowitt HTTP receiver.');
    function badPass(v) { return /^[\x20-\x7e]+$/.test(v) ? '' : 'Password: only letters without accents, digits and common symbols'; }
    function sessAgain() { setTimeout(function () { getSession().then(function () { if (needLogin()) showLogin(); }); }, 1500); }
    c14.appendChild(h('div', { class: 'fields' },
      passwordField(K.webPass, 'Installer password', 'Write-only. Clear it to switch the login off. After a change the page asks for the new one. ' +
        'If you forget it: factory reset with the button on the device.', {
        clearText: 'Remove the installer password? Anybody on the network will be able to use this web UI.', check: badPass,
        saved: function (on) { toast(on ? 'Installer password saved' : 'Login switched off'); sessAgain(); }
      }),
      onlyIf(passwordField(K.webUserPass, 'User password', 'Optional: opens Home and Schedule only. Different from the installer one. ' +
        'The user can change it from the Home page.', {
        clearText: 'Remove the user password? Only the installer password will open the page.', check: badPass,
        saved: function (on) { toast(on ? 'User password saved' : 'User password removed'); sessAgain(); }
      }), [K.webUserPass, '_sess'], function () { return has(K.webUserPass) && sess.login; }),
      readout([K.webLogin], 'Status', function () { return str(K.webLogin); })));
    gSys.appendChild(onlyIf(c14, K.webPass));

    // ---- settings backup: every setting to a JSON file, and back. Keys are the
    // names of K (not entity ids) and selects are saved by position, so a backup
    // works across the English and Italian versions and from one thermostat to another.
    var BK_FORMAT = 'smart-thermostat-settings';
    var BK_PROFILES = ['heat_pump', 'boiler', 'custom'];         // order of the Control profile options
    var BK_TEXTS = [K.pdHp, K.pdBoiler, K.pdCustom];
    // per-profile values: written after choosing the profile (they go into it)
    var BK_PROFILE = [K.outRelay, K.outOt, K.outTrv, K.relayThr, K.algo, K.hyst, K.kp, K.ki, K.kd, K.cycle, K.minOn, K.minOff, K.rule, K.nb,
      K.tuneRise, K.tuneFall, K.tuneCyc];
    // everything else, in a safe order: limits before values, parameters before the switches that use them
    var BK_REGULAR = [K.spMax, K.sp].concat(SCHED, [K.spMode, K.ntp, K.tz, K.mode,
      K.source, K.mqTimeout, K.shtTOff, K.shtHOff, K.mqTOff, K.mqHOff, K.alt, K.slLocal, K.slMqtt, K.sensTopic,
      K.ecoTopic, K.ecoSensor, K.ecoPres, K.ecoHttpPort, K.ecoHttp,
      K.broker, K.mqPort, K.user, K.security, K.mqVerify, K.clientId, K.prefix, K.topicName, K.mqInterval, K.mqEnabled,
      K.srvPort, K.srvUser, K.srvOn, K.zName, K.zReq, K.zValve, K.zOwn, K.zCtl, K.relayInv, K.flowMin, K.flowMax, K.otDisabling, K.otImmergas, K.otSummer, K.otSummerHeat, K.otDhwBlock,
      K.otCh2Always, K.otCh2Heat, K.otSyncMax, K.otMember, K.otFlags, K.otMaxMod,
      K.swMode, K.led, K.enabled]);
    var BK_IDENTITY = [K.clientId, K.topicName, K.srvOn, K.zName, K.zCtl];   // restored only on the same thermostat
    var BK_GROWN = {};                                          // lists that got longer (new options last): old lengths still good
    BK_GROWN[K.ecoSensor] = [10];
    var bkNames = {};
    Object.keys(K).forEach(function (n) { bkNames[K[n]] = n; });
    SCHED.forEach(function (k, i) { bkNames[k] = 'schedule_' + (i + 1); });
    function bkFamily() { return has(K.devT) ? 'shelly' : 'esp32s3'; }
    function bkValue(k) {
      var d = (ents[k] && ents[k].domain) || k.split('/')[0];
      if (d === 'number') { var v = num(k); return isNaN(v) ? undefined : v; }
      if (d === 'switch') return bool(k);
      if (d === 'select') {
        var o = str(k), opts = options(k), i = opts.indexOf(o);
        return i < 0 ? undefined : { i: i, n: opts.length, o: o };
      }
      if (d === 'text') return str(k);
      return undefined;
    }
    function makeBackup() {
      var b = {
        format: BK_FORMAT, version: 1, created: new Date().toISOString(),
        device: { name: deviceTitle || null, mac: str(K.mac) || null, ip: str(K.ip) || null, family: bkFamily(),
          firmware: str(K.fwVer) || null, esphome: str(K.ver) || null },
        active_profile: bkValue(K.profile), settings: {}, profiles: {}
      };
      BK_REGULAR.concat(BK_PROFILE).forEach(function (k) {
        if (!has(k)) return;
        var v = bkValue(k);
        if (v !== undefined) b.settings[bkNames[k]] = v;
      });
      BK_TEXTS.forEach(function (k, i) { var t = str(k); if (has(k) && t) b.profiles[BK_PROFILES[i]] = t; });
      return b;
    }
    function bkSlug(s) { return String(s).toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, ''); }
    function bkBefore114(dev) {
      var m = /^(\d+)\.(\d+)/.exec((dev || {}).firmware || '');
      return !m || +m[1] < 1 || (+m[1] === 1 && +m[2] < 14);
    }
    function bkDownload() {
      var b = makeBackup(), d = new Date();
      function p2(n) { return (n < 10 ? '0' : '') + n; }
      var name = bkSlug(deviceTitle || 'thermostat') +
        '-settings-' + d.getFullYear() + p2(d.getMonth() + 1) + p2(d.getDate()) + '-' + p2(d.getHours()) + p2(d.getMinutes()) + '.json';
      var url = URL.createObjectURL(new Blob([JSON.stringify(b, null, 2)], { type: 'application/json' }));
      var a = h('a', { href: url, download: name });
      document.body.appendChild(a); a.click(); a.remove();
      setTimeout(function () { URL.revokeObjectURL(url); }, 5000);
      toast('Backup saved: ' + Object.keys(b.settings).length + ' settings, ' + Object.keys(b.profiles).length + ' profiles');
    }
    function wait(ms) { return new Promise(function (r) { setTimeout(r, ms); }); }
    // write one value; null = nothing to do, 'skip' = not applicable on this device
    function bkApply(k, v, force) {
      if (!has(k) || v === undefined || v === null) return null;
      var d = ents[k].domain || k.split('/')[0];
      if (d === 'number') {
        if (typeof v !== 'number' || !isFinite(v)) return 'skip';
        var m = meta(k);
        if (isFinite(m.min)) v = Math.max(m.min, v);
        if (isFinite(m.max)) v = Math.min(m.max, v);
        var c = num(k);
        if (!force && !isNaN(c) && Math.abs(c - v) < (m.step || 1e-9) / 2) return null;
        return setNumber(k, v);
      }
      if (d === 'switch') {
        if (typeof v !== 'boolean') return 'skip';
        return !force && bool(k) === v ? null : setSwitch(k, v);
      }
      if (d === 'select') {
        var opts = options(k);
        if (typeof v !== 'object' || typeof v.i !== 'number' || v.i < 0 || v.i >= opts.length ||
          (v.n !== opts.length && (BK_GROWN[k] || []).indexOf(v.n) < 0)) return 'skip';
        return !force && str(k) === opts[v.i] ? null : setSelect(k, opts[v.i]);
      }
      if (d === 'text') {
        if (typeof v !== 'string' || (ents[k].maxlen && v.length > ents[k].maxlen)) return 'skip';
        return !force && str(k) === v ? null : setText(k, v);
      }
      return 'skip';
    }
    // run the writes one after the other (one retry each), reporting progress
    function bkRun(steps, progress) {
      var done = 0, failed = [], skipped = [];
      function nm(s) { return (ents[s.k] && ents[s.k].name) || s.name; }   // the entity name, as in the UI
      return steps.reduce(function (p, s) {
        return p.then(function () {
          progress(++done, steps.length);
          if (s.pause) return wait(s.pause);
          var r = bkApply(s.k, s.v, s.force);
          if (r === 'skip') { skipped.push(nm(s)); return null; }
          if (!r) return null;
          return r.then(function () { return wait(60); }, function () {
            return wait(500).then(function () {
              var r2 = bkApply(s.k, s.v, true);
              return r2 && r2 !== 'skip' ? r2 : null;
            }).then(function () { return wait(60); }, function () { failed.push(nm(s)); });
          });
        });
      }, Promise.resolve()).then(function () { return { failed: failed, skipped: skipped }; });
    }
    function bkPlan(b, same) {
      var steps = [], st = b.settings || {};
      function add(k, force) {
        var n = bkNames[k];
        if (!(n in st)) return;
        if (!same && BK_IDENTITY.indexOf(k) >= 0) return;
        steps.push({ k: k, v: st[n], name: n, force: force });
      }
      if (!same && st.srvOn === true && !st.broker && b.device && b.device.ip) {
        // copied from the thermostat with the MQTT server: here the broker is that thermostat
        st = JSON.parse(JSON.stringify(st));
        st.broker = b.device.ip;
      }
      if (typeof st.prefix === 'string' && !('topicName' in st)) {
        // saved when one setting held prefix and name (empty = thermostat/<device name>): same topics as then
        st = JSON.parse(JSON.stringify(st));
        var pp = st.prefix.replace(/^[\s\/]+|[\s\/]+$/g, ''), ps = pp.lastIndexOf('/');
        st.prefix = !pp ? (st.mqEnabled && bkBefore114(b.device) ? 'thermostat' : '') : (ps < 0 ? '/' : pp.slice(0, ps));
        st.topicName = pp.slice(ps + 1);
      }
      if (st.output && typeof st.output.i === 'number' && !('outRelay' in st)) {
        // saved before v1.15.0, when one output was chosen from a list: relay, MQTT, both, OpenTherm
        st = JSON.parse(JSON.stringify(st));
        st.outRelay = st.output.i === 0 || st.output.i === 2;
        st.outOt = st.output.i === 3;
        st.relayThr = 0;
      }
      BK_REGULAR.forEach(function (k) { if (k !== K.enabled) add(k); });
      if (b.active_profile) {
        steps.push({ k: K.profile, v: b.active_profile, name: 'profile' });
        steps.push({ pause: 1500 });                              // the profile loads its values
      }
      BK_PROFILE.forEach(function (k) { add(k, true); });         // into the active profile
      var act = b.active_profile ? b.active_profile.i : -1;
      BK_PROFILES.forEach(function (p, i) {                       // the other two, as stored text
        var t = b.profiles && b.profiles[p];
        if (i !== act && typeof t === 'string') steps.push({ k: BK_TEXTS[i], v: t, name: 'profile_' + p, force: true });
      });
      add(K.enabled);                                             // last: control starts with everything in place
      return steps;
    }
    var c12 = helpCard('download', 'Settings backup', 'Save every setting to a file on this computer, and load it back here or on another ' +
      'thermostat: the three control profiles and the <b>weekly schedule</b> are included; passwords and WiFi are not. ' +
      'On another thermostat its MQTT client ID, topic name and MQTT server switch are kept.');
    var bkFile = h('input', { type: 'file', accept: '.json,application/json', class: 'inp', style: 'width:100%' });
    var bkBar = h('div'), bkProg = h('div', { class: 'progress hide' }, bkBar), bkMsg = h('div', { class: 'fh' });
    var bkRestore = button('Restore', 'upload', '', function () {
      var f = bkFile.files && bkFile.files[0];
      if (!f) { toast('Choose a backup file first', 'err'); return; }
      var rd = new FileReader();
      rd.onerror = function () { toast('The file cannot be read', 'err'); };
      rd.onload = function () {
        var b;
        try { b = JSON.parse(rd.result); } catch (e) { b = null; }
        if (!b || b.format !== BK_FORMAT || b.version !== 1 || typeof b.settings !== 'object') {
          toast('This is not a settings backup of the thermostat', 'err'); return;
        }
        var dev = b.device || {}, same = !!dev.mac && dev.mac === str(K.mac);
        var nSet = Object.keys(b.settings).length, nProf = Object.keys(b.profiles || {}).length;
        var text = 'Restore ' + nSet + ' settings and ' + nProf + ' control profiles saved from ' + (dev.name || 'a thermostat') +
          (dev.firmware ? ' (firmware ' + dev.firmware + ')' : '') + (b.created ? ' on ' + new Date(b.created).toLocaleString() : '') + '? ' +
          (same ? '' : 'It comes from another thermostat: the MQTT client ID, topic name and MQTT server switch of this one are kept; ' +
            'check the Ecowitt sensor and the MQTT broker afterwards. ') +
          (dev.family && dev.family !== bkFamily() ? 'It comes from another model: the settings this one does not have are skipped. ' : '') +
          'The thermostat restarts at the end.';
        confirmModal('Restore settings', text, 'Restore', false).then(function (ok) {
          if (!ok) return;
          bkRestore.disabled = true; bkFile.disabled = true;
          bkProg.classList.remove('hide'); bkBar.style.width = '0';
          bkRun(bkPlan(b, same), function (i, n) {
            bkBar.style.width = (i / n * 100).toFixed(0) + '%';
            bkMsg.textContent = 'Restoring\u2026 ' + i + ' / ' + n;
          }).then(function (res) {
            if (res.failed.length) {
              bkRestore.disabled = false; bkFile.disabled = false;
              bkMsg.textContent = 'Not restored: ' + res.failed.join(', ') + '. Try again.';
              toast(res.failed.length + ' settings could not be restored', 'err');
              return;
            }
            bkMsg.textContent = 'Settings restored' + (res.skipped.length ? ' (skipped here: ' + res.skipped.join(', ') + ')' : '') +
              '. Restarting\u2026 the page reloads by itself.';
            return wait(2500).then(function () { return press(K.restart); }).then(function () {
              var t0 = Date.now();
              (function poll() {
                setTimeout(function () {
                  fetch('/', { cache: 'no-store' }).then(function (r) {
                    if (r.ok && Date.now() - t0 > 6000) location.reload(); else poll();
                  }, poll);
                }, 2000);
              })();
            });
          });
        });
      };
      rd.readAsText(f);
    });
    c12.appendChild(h('div', { class: 'btns' }, button('Download backup', 'download', 'primary', bkDownload)));
    c12.appendChild(h('div', { class: 'fields' }, field('Restore from file', 'A .json file saved with Download backup.', [bkFile], true)));
    c12.appendChild(h('div', { class: 'btns' }, bkRestore));
    c12.appendChild(bkProg);
    c12.appendChild(bkMsg);
    gSys.appendChild(c12);

    // ---- firmware update
    var c6 = helpCard('upload', 'Firmware update', 'Download the file with the name of this thermostat and the word <b>UPDATE</b> from the ' +
      '<a href="https://github.com/IacoT1/CoperniTherm/releases/latest" target="_blank" rel="noopener">latest release</a>, and choose it here. ' +
      'A firmware built with ESPHome works too (<code>firmware.ota.bin</code>). The settings are kept.');
    // hidden only when the device reports that web OTA is not compiled in
    watch(['_ota'], function () { c6.classList.toggle('hide', deviceOta === false); });
    var file = h('input', { type: 'file', accept: '.bin', class: 'inp', style: 'width:100%' });
    var bar = h('div'), prog = h('div', { class: 'progress hide' }, bar), upMsg = h('div', { class: 'fh' });
    function waitBack() {  // reload as soon as the device answers again after the reboot
      var t0 = Date.now();
      upMsg.textContent = 'Restarting\u2026 the page reloads by itself.';
      (function poll() {
        setTimeout(function () {
          fetch('/', { cache: 'no-store' }).then(function (r) {
            if (r.ok && Date.now() - t0 > 6000) location.reload(); else poll();
          }, poll);
        }, 2000);
      })();
    }
    // What a firmware file is, read from the file itself: 'ota', 'factory' (first installation) or 'other'.
    // Our firmwares contain a text with their model, language and version (tstat_model.h).
    function readFirmware(f) {
      return new Promise(function (ok, no) {
        var rd = new FileReader();
        rd.onerror = function () { no(new Error('The file cannot be read')); };
        rd.onload = function () {
          var d = new DataView(rd.result), r = { kind: 'other' }, m;
          if (d.byteLength > 4096 && d.getUint8(0) === 0xE9) {
            r.kind = d.getUint32(32, true) === 0xABCD5432 ? 'ota' : 'factory';   // header of an ESP-IDF application
            m = /@CoperniTherm:([a-z0-9-]+):([a-z]+):([^@]{1,20})@/.exec(new TextDecoder('latin1').decode(rd.result));
            if (m) { r.model = m[1]; r.lang = m[2]; r.version = m[3]; }
          }
          ok(r);
        };
        rd.readAsArrayBuffer(f);
      });
    }
    var up = button('Upload', 'upload', 'primary', function () {
      var f = file.files && file.files[0];
      if (!f) { toast('Choose a firmware file first', 'err'); return; }
      function refuse(text) { upMsg.textContent = text; toast(text, 'err'); }
      upMsg.textContent = '';
      readFirmware(f).then(function (r) {
        var mine = str(K.fwModel), here = modelName(mine) || deviceTitle;
        if (r.kind === 'other') { refuse('This file is not a firmware.'); return; }
        if (r.kind === 'factory') { refuse('This file is for the first installation: for an update choose the one with UPDATE in its name.'); return; }
        if (r.model && mine && r.model !== mine) {
          refuse('Wrong model: this file is for ' + modelName(r.model) + ', this thermostat is ' + here + '.'); return;
        }
        confirmModal('Update firmware', (r.model ? 'CoperniTherm ' + r.version + ' for ' + modelName(r.model) + '. ' :
          'The file does not say which model it is for: check that it is for ' + here + '. ') +
          (r.lang && r.lang !== document.documentElement.lang ? 'It is in another language: the settings go back to their initial values, so download a backup first. ' : '') +
          'The relay is switched OFF during the update. Do not close this page until it has finished.', 'Update', false).then(upload);
      }).catch(function (e) { refuse(e.message); });
      function upload(ok) {
        if (!ok) return;
        var xhr = new XMLHttpRequest(), fd = new FormData(), sent = false;
        fd.append('update', f, f.name);
        prog.classList.remove('hide'); up.disabled = true; file.disabled = true;
        bar.style.width = '0'; upMsg.textContent = 'Uploading\u2026';
        xhr.upload.onprogress = function (e) {
          if (!e.lengthComputable) return;
          var pc = e.loaded / e.total * 100;
          bar.style.width = pc.toFixed(0) + '%';
          upMsg.textContent = pc < 100 ? 'Uploading\u2026 ' + pc.toFixed(0) + ' %' : 'Writing and verifying the firmware\u2026';
          if (pc >= 100) sent = true;
        };
        function failed(msg) { up.disabled = false; file.disabled = false; upMsg.textContent = ''; toast(msg, 'err'); }
        xhr.onload = function () {
          if (xhr.status === 200 && !/fail/i.test(xhr.responseText)) {
            toast('Update done, the device is restarting'); waitBack();
          } else failed('Update failed: ' + (xhr.responseText || ('HTTP ' + xhr.status)));
        };
        // the device may reboot before the answer reaches the browser
        xhr.onerror = function () {
          if (sent) { toast('Upload completed, the device is restarting'); waitBack(); } else failed('Upload error');
        };
        xhr.open('POST', '/update'); xhr.send(fd);
      }
    });
    c6.appendChild(file); c6.appendChild(h('div', { class: 'btns' }, up)); c6.appendChild(prog); c6.appendChild(upMsg);
    gSys.appendChild(c6);

    // ---- logs
    var c7 = helpCard('term', 'Logs', 'Messages of the thermostat, live: useful during an update or a restart.');
    c7.classList.add('span2');
    logBox = h('div', { class: 'logbox', 'aria-live': 'off' });
    var pauseBtn = button('Pause', 'pause', '', function () {
      logPaused = !logPaused;
      pauseBtn.lastChild.textContent = logPaused ? 'Resume' : 'Pause';
    });
    c7.appendChild(logBox);
    c7.appendChild(h('div', { class: 'btns' }, pauseBtn, button('Clear', 'trash', '', function () { logBox.innerHTML = ''; })));
    gSys.appendChild(c7);
    return page;
  }

  // ------------------------------------------------------------------ logs
  var logBox = null, logPaused = false;
  // hh:mm:ss of the browser clock when the line arrives (the ESPHome log has no time stamps)
  function clockTime(d) {
    function p(n) { return (n < 10 ? '0' : '') + n; }
    return p(d.getHours()) + ':' + p(d.getMinutes()) + ':' + p(d.getSeconds());
  }
  function addLog(line) {
    if (!logBox || logPaused) return;
    var clean = String(line).replace(/\u001b\[[0-9;]*m/g, '');
    var m = clean.match(/\[([A-Z]{1,2})\]/);
    var stick = logBox.scrollTop + logBox.clientHeight >= logBox.scrollHeight - 20;
    logBox.appendChild(h('div', { class: m ? m[1] : '' }, h('span', { class: 'ts', text: clockTime(new Date()) + '  ' }), h('span', { text: clean })));
    while (logBox.childNodes.length > 400) logBox.removeChild(logBox.firstChild);
    if (stick) logBox.scrollTop = logBox.scrollHeight;
  }

  // ----------------------------------------------------------------- login
  // GET /session: {"login": installer password set, "user": user password set, "role": "none" | "user" | "installer"}.
  // Without a login the whole page is open (role "installer"). The thermostat itself refuses what a role may not do.
  var sess = { login: false, user: false, role: 'installer' }, loginEl = null, sessChecked = 0;
  function setSession(d) {
    sess = { login: !!(d && d.login), user: !!(d && d.user), role: (d && d.role) || 'none' };
    markDirty('_sess');
  }
  function isUserRole() { return sess.login && sess.role === 'user'; }
  function needLogin() { return sess.login && sess.role === 'none'; }
  function getSession() {
    sessChecked = Date.now();
    return fetch('/session', { cache: 'no-store' }).then(function (r) { return r.ok ? r.json() : null; })
      .then(function (d) { if (d) setSession(d); return sess; }, function () { return sess; });
  }
  function sessionPost(path, headers) {
    return fetch(path, { method: 'POST', cache: 'no-store', headers: headers || {} }).then(function (r) {
      return r.json().catch(function () { return {}; }).then(function (d) { d.status = r.status; return d; });
    });
  }
  function pageName() { return str(K.zName) || brandTitle(deviceTitle); }
  // a request refused with 401: the session ended (restart of the thermostat, installer password changed)
  function loginLost() {
    if (loginEl || Date.now() - sessChecked < 4000) return;
    getSession().then(function () { if (needLogin()) showLogin(); });
  }
  function showLogin() {
    if (loginEl) return;
    if (es) { try { es.close(); } catch (e) { /* ignore */ } es = null; }
    setConn(false);
    var inp = h('input', { class: 'inp txt', type: 'password', autocomplete: 'current-password', 'aria-label': 'Password', placeholder: 'Password' });
    var msg = h('div', { class: 'login-msg', 'aria-live': 'polite' });
    var go = h('button', { class: 'btn primary solid', type: 'submit' }, 'Log in');
    var form = h('form', { class: 'login' }, h('div', { class: 'brand-logo', html: svg('thermo') }),
      h('div', { class: 'login-name', text: pageName() }), inp, msg, go);
    form.addEventListener('submit', function (ev) {
      ev.preventDefault();
      if (!inp.value) return;
      go.disabled = true; msg.textContent = '';
      sessionPost('/session/login', { 'X-Password': encodeURIComponent(inp.value) }).then(function (d) {
        go.disabled = false;
        if (d.status === 200) {
          inp.value = '';
          setSession({ login: true, user: sess.user, role: d.role });
          loginEl.remove(); loginEl = null;
          getSession();
          connect();
        } else {
          msg.textContent = d.status === 429 ? 'Too many wrong passwords: wait 30 seconds.' : 'Wrong password.';
          inp.select();
        }
      }, function () { go.disabled = false; msg.textContent = 'The thermostat does not answer.'; });
    });
    loginEl = h('div', { class: 'login-bg' }, form);
    document.body.appendChild(loginEl);
    setTimeout(function () { inp.focus(); }, 50);
  }
  function logout() {
    sessionPost('/session/logout').then(function () { setSession({ login: true, user: sess.user, role: 'none' }); showLogin(); },
      function () { toast('The thermostat does not answer', 'err'); });
  }
  // the user changes the user password, from the Home page
  function changePassword() {
    function pw(label, ac) {
      var i = h('input', { class: 'inp txt', type: 'password', autocomplete: ac, 'aria-label': label });
      return { inp: i, el: h('label', { class: 'pwrow' }, h('span', { text: label }), i) };
    }
    var cur = pw('Current password', 'current-password'), nw = pw('New password', 'new-password'), rep = pw('New password again', 'new-password');
    var msg = h('div', { class: 'login-msg', 'aria-live': 'polite' }), bg;
    function close() { bg.remove(); }
    var save = h('button', { class: 'btn primary', onclick: function () {
      msg.textContent = '';
      if (!cur.inp.value || !nw.inp.value) { msg.textContent = 'Fill in the fields.'; return; }
      if (nw.inp.value !== rep.inp.value) { msg.textContent = 'The two new passwords are different.'; return; }
      if (!/^[\x20-\x7e]{1,64}$/.test(nw.inp.value)) { msg.textContent = 'Only letters without accents, digits and common symbols, up to 64.'; return; }
      save.disabled = true;
      sessionPost('/session/password', { 'X-Password': encodeURIComponent(cur.inp.value), 'X-New-Password': encodeURIComponent(nw.inp.value) })
        .then(function (d) {
          save.disabled = false;
          if (d.status === 200) { close(); toast('Password changed'); } else if (d.status === 429) msg.textContent = 'Too many wrong passwords: wait 30 seconds.';
          else if (d.status === 401 || d.status === 403) { close(); loginLost(); } else msg.textContent = 'Current password wrong, or new password not allowed.';
        }, function () { save.disabled = false; msg.textContent = 'The thermostat does not answer.'; });
    } }, 'Save');
    bg = h('div', { class: 'modal-bg', onclick: function (ev) { if (ev.target === bg) close(); } },
      h('div', { class: 'modal', role: 'dialog' }, h('h3', { text: 'Change password' }),
        h('p', { text: 'The password of this page for Home and Schedule.' }), cur.el, nw.el, rep.el, msg,
        h('div', { class: 'btns' }, h('button', { class: 'btn', onclick: close }, 'Cancel'), save)));
    document.body.appendChild(bg);
    setTimeout(function () { cur.inp.focus(); }, 50);
  }

  // ------------------------------------------------------------ connection
  var deviceTitle = '', deviceOta = null, es = null, lastMsg = 0;
  // Header and browser tab: the project name in place of the generic one of the friendly name
  // ("Thermostat Shelly1G3 df832c" -> "CoperniTherm Shelly1G3 df832c"); the real name stays in System.
  function brandTitle(t) {
    if (!t) return 'CoperniTherm';
    if (/copernitherm/i.test(t)) return t;
    var rest = t.replace(/^(?:Smart Thermostat|Termostato Smart|Thermostat|Termostato)(?=\s|$)\s*/, '');
    return 'CoperniTherm' + (rest ? ' ' + rest : '');
  }
  function setConn(ok) { if (ok !== sseOk) { sseOk = ok; markDirty('_conn'); } }
  function connect() {
    if (es) { try { es.close(); } catch (e) { /* ignore */ } }
    if (needLogin()) { showLogin(); return; }
    es = new EventSource('/events');
    es.addEventListener('open', function () { lastMsg = Date.now(); setConn(true); });
    es.addEventListener('error', function () { setConn(false); if (sess.login) loginLost(); });
    es.addEventListener('ping', function (ev) {
      lastMsg = Date.now(); setConn(true);
      if (ev.data) {
        try {
          var d = JSON.parse(ev.data);
          if (d.title && d.title !== deviceTitle) { deviceTitle = d.title; markDirty('_title'); }
          if ('ota' in d && d.ota !== deviceOta) { deviceOta = d.ota; markDirty('_ota'); }
        } catch (e) { /* empty ping */ }
      }
    });
    es.addEventListener('state', function (ev) {
      lastMsg = Date.now(); setConn(true);
      try { onState(JSON.parse(ev.data)); } catch (e) { /* ignore malformed */ }
    });
    es.addEventListener('log', function (ev) { lastMsg = Date.now(); addLog(ev.data); });
  }
  setInterval(function () { if (!loginEl && Date.now() - lastMsg > 30000) { setConn(false); connect(); lastMsg = Date.now(); } }, 5000);

  // ----------------------------------------------------------------- shell
  function init() {
    if (!document.querySelector('meta[name=viewport]')) {
      document.head.appendChild(h('meta', { name: 'viewport', content: 'width=device-width, initial-scale=1, viewport-fit=cover' }));
    }
    document.documentElement.lang = 'en';
    var app = h('div', { class: 'app' });
    var nameEl = h('div', { class: 'brand-name', text: 'CoperniTherm' });
    var connDot = h('span', { class: 'dot' }), connTxt = h('span', { text: 'connecting\u2026' });
    watch(['_title', K.zName], function () { nameEl.textContent = pageName(); document.title = pageName(); });
    watch(['_conn', K.ip], function () {
      connDot.className = 'dot ' + (sseOk ? 'on' : 'off');
      connTxt.textContent = sseOk ? ('online' + (str(K.ip) ? ' \u00b7 ' + str(K.ip) : '')) : 'offline';
    });
    var tabHome = h('button', { class: 'tab', onclick: function () { location.hash = '#home'; } }, ic('home'), h('span', { text: 'Home' }));
    var tabSched = h('button', { class: 'tab', onclick: function () { location.hash = '#schedule'; } }, ic('calendar'), h('span', { text: 'Schedule' }));
    var tabSet = h('button', { class: 'tab', onclick: function () { location.hash = '#settings'; } }, ic('gear'), h('span', { text: 'Settings' }));
    var tabOut = h('button', { class: 'tab hide', title: 'Log out', 'aria-label': 'Log out', onclick: logout }, ic('logout'));
    watch(['_sess'], function () {
      var lock = isUserRole();
      tabSet.disabled = lock;
      tabSet.classList.toggle('locked', lock);
      tabSet.title = lock ? 'Only with the installer password' : '';
      tabOut.classList.toggle('hide', !sess.login || sess.role === 'none');
      if (lock && /^#settings/.test(location.hash)) location.replace('#home');
    });
    var header = h('header', { class: 'topbar' }, h('div', { class: 'topbar-in' },
      h('div', { class: 'brand' }, h('div', { class: 'brand-logo', html: svg('thermo') }),
        h('div', { style: 'min-width:0' }, nameEl, h('div', { class: 'brand-sub' }, connDot, connTxt))),
      h('nav', { class: 'tabs' }, tabHome, tabSched, tabSet, tabOut)));
    var home = buildHome(), sched = buildSchedule(), settings = buildSettings();
    app.appendChild(home); app.appendChild(sched); app.appendChild(settings);
    // name, link to the source code and license (GNU GPL v3 or later)
    app.appendChild(h('div', { class: 'footer' },
      h('a', { href: 'https://github.com/IacoT1/CoperniTherm', target: '_blank', rel: 'noopener' }, 'CoperniTherm'), ' \u00b7 GPL-3.0'));
    toastBox = h('div', { class: 'toasts' });
    document.body.appendChild(header);
    document.body.appendChild(app);
    document.body.appendChild(toastBox);

    function route() {
      var m = /^#settings(?:\/(\w*))?$/.exec(location.hash), p = m ? 's' : (location.hash === '#schedule' ? 'c' : 'h');
      if (p === 's' && isUserRole()) { location.replace('#home'); return; }
      home.classList.toggle('active', p === 'h'); sched.classList.toggle('active', p === 'c'); settings.classList.toggle('active', p === 's');
      tabHome.classList.toggle('active', p === 'h'); tabSched.classList.toggle('active', p === 'c'); tabSet.classList.toggle('active', p === 's');
      settings.show(m && m[1]);
      window.scrollTo(0, 0);
    }
    window.addEventListener('hashchange', route);
    route();

    watch([K.mode], function () {
      var cool = str(K.mode) === 'Cooling';
      document.body.classList.toggle('cool', cool);
      document.documentElement.style.setProperty('--accent', cool ? 'var(--cool)' : 'var(--heat)');
    });
    getSession().then(function () { if (needLogin()) showLogin(); else connect(); });
  }

  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', init);
  else init();
})();
