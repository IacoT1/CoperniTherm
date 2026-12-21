// =============================================================================
//  Custom CA certificate for the MQTT security mode "TLS (custom CA)".
//
//  Paste the PEM certificate of the CA that signed your broker certificate
//  between the two markers below (keep the BEGIN / END lines), then rebuild.
//  Example (Mosquitto with your own CA):  cat ca.crt
//
//  Not needed for:
//    * "TLS (CA bundle)"  -> brokers with a certificate from a public CA
//                            (Let's Encrypt, HiveMQ Cloud, EMQX Cloud, ...)
//    * "TLS (insecure)"   -> encryption without server verification
// =============================================================================
#pragma once

static const char TSTAT_MQTT_CUSTOM_CA[] = R"PEM(
)PEM";

// Example of the expected format:
// static const char TSTAT_MQTT_CUSTOM_CA[] = R"PEM(-----BEGIN CERTIFICATE-----
// MIIDazCCAlOgAwIBAgIU...
// ...
// -----END CERTIFICATE-----
// )PEM";
