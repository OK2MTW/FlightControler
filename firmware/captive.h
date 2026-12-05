#pragma once
#include <stdint.h>
#include <esp_http_server.h>

// ---------------------------------------------------------------------
// DNS server + captive portal (viz docs/functional-spec.md "Připojení k
// WiFi a Web UI").
//
// DNS: malý vlastní server na UDP 53 (bez vlastního tasku - obsluhuje se
// neblokujícím čtením z web tasku, captivePoll()). Na dotaz typu A pro
// hostitele testů připojení (connectivitycheck.
// gstatic.com, captive.apple.com, msftconnecttest.com... - seznam
// DNS_NAMES v captive.cpp) odpoví 192.168.4.1 (TTL 10 s). Ostatní jména
// dostanou prázdnou odpověď - aplikace v telefonu pak nezkouší HTTPS na
// modul a nezabírají jediný TLS slot.
//
// Captive portal: na testy připojení (HTTP, port 80) modul napoprvé
// odpoví přesměrováním na úvodní stránku /portal - telefon sám otevře
// okno "Přihlásit se k síti". Jakmile zařízení /portal otevře, zapíše se
// jeho IP mezi "přijaté" a dál dostává odpověď "internet OK" (Android pak
// síť modulu nezahazuje, iOS se po zavření okna neodpojí).
// ---------------------------------------------------------------------

// Spustí DNS server (volat jednou z web tasku po startu AP).
void captiveBegin();
// Neblokující obsluha DNS dotazů - volat opakovaně z web tasku.
void captivePoll();
// Zaregistruje handlery testů připojení + /portal na HTTP server (port 80).
void captiveRegister(httpd_handle_t httpServer);
// HTTPS server: /portal -> přesměrování do aplikace (Chrome si http://
// adresu portálu sám přepne na https://, pokud HTTPS funguje).
void captiveRegisterHttps(httpd_handle_t httpsServer);
// true, pokud požadavek míří na cizí jméno (ne 192.168.4.1) - typicky test připojení nebo stránka, kterou si
// uživatel otevřel ze zvyku; takový požadavek se přesměruje na /portal.
bool captiveIsForeignHost(httpd_req_t *req);
// Odpoví přesměrováním (302) na úvodní stránku portálu.
esp_err_t captiveRedirectToPortal(httpd_req_t *req);
