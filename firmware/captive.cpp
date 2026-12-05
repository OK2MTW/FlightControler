#include "captive.h"
#include <Arduino.h>
#include <lwip/sockets.h>
#include <string.h>
#include <strings.h>
#include "web_assets.h"
#include "shared_state.h"

#define AP_IP_STR      "192.168.4.1"
// Vlastni jmeno (flightcontroler.lan) se nepouziva - v praxi nespolehlive
// (castecne nactene stranky na PC, na Androidu vubec); aplikace bezi na IP.
#define DNS_PORT       53
#define DNS_TTL_S      10      // kratke - po odchodu ze site modulu si telefon "google.com -> 192.168.4.1" dlouho nepamatuje
#define MAX_ACCEPTED   8       // pocet zarizeni, ktera uz portal videla (kruhovy buffer)

static int g_dnsSock = -1;
static uint8_t g_dnsBuf[512];   // staticky - neblokuje zasobnik web tasku

static uint32_t g_accepted[MAX_ACCEPTED] = {0};
static uint8_t g_acceptedNext = 0;

// ---------------------------------------------------------------------
// DNS
// ---------------------------------------------------------------------
// Na adresu modulu se preklada JEN nase jmeno a hostitele testu pripojeni.
// Ostatni jmena dostanou prazdnou odpoved: kdyby se prekladalo vse, aplikace
// v telefonu (Gmail, Google sluzby...) by zkousely HTTPS na modul - kazdy
// takovy pokus stoji TLS relaci (~45 kB) a blokuje jediny TLS slot
// (namereno: stovky odmitnutych handshaku -0x7780, heap min 32 kB).
static const char *const DNS_NAMES[] = {
    "connectivitycheck.gstatic.com", "connectivitycheck.android.com", // Android
    "clients1.google.com", "clients3.google.com", "www.gstatic.com",
    "play.googleapis.com",
    "connect.rom.miui.com", "connectivitycheck.platform.hicloud.com", // Xiaomi, Huawei
    "captive.apple.com", "www.apple.com", "www.appleiphonecell.com",  // iOS, macOS
    "www.msftconnecttest.com", "ipv6.msftconnecttest.com",            // Windows
    "www.msftncsi.com",
    "detectportal.firefox.com",                                       // Firefox
    "nmcheck.gnome.org", "network-test.debian.org",                   // Linux
};

// QNAME z dotazu (od offsetu 12) -> "a.b.c" malymi pismeny; false = nelze
static bool dnsQueryName(const uint8_t *buf, int n, char *out, size_t outLen) {
    int pos = 12;
    size_t o = 0;
    while (pos < n && buf[pos] != 0) {
        uint8_t l = buf[pos++];
        if ((l & 0xC0) != 0 || pos + l > n) return false;
        if (o != 0) { if (o + 1 >= outLen) return false; out[o++] = '.'; }
        for (uint8_t k = 0; k < l; k++) {
            if (o + 1 >= outLen) return false;
            char c = (char)buf[pos + k];
            out[o++] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
        }
        pos += l;
    }
    out[o] = 0;
    return true;
}

static bool dnsIsOurName(const char *name) {
    for (size_t i = 0; i < sizeof(DNS_NAMES) / sizeof(DNS_NAMES[0]); i++) {
        if (strcmp(name, DNS_NAMES[i]) == 0) return true;
    }
    return false;
}

void captiveBegin() {
    g_dnsSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_dnsSock < 0) {
        Serial.println("[dns] socket selhal");
        return;
    }
    struct sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(DNS_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(g_dnsSock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        Serial.println("[dns] bind na port 53 selhal");
        close(g_dnsSock);
        g_dnsSock = -1;
        return;
    }
    fcntl(g_dnsSock, F_SETFL, O_NONBLOCK);
    Serial.println("[dns] server bezi (vse -> " AP_IP_STR ")");
}

void captivePoll() {
    if (g_dnsSock < 0) return;
    for (int i = 0; i < 4; i++) { // max par dotazu na jedno volani
        struct sockaddr_in from = {};
        socklen_t fromLen = sizeof(from);
        int n = recvfrom(g_dnsSock, g_dnsBuf, sizeof(g_dnsBuf), 0, (struct sockaddr *)&from, &fromLen);
        if (n <= 0) return;
        if (n < 12) continue;
        // jen standardni dotaz (QR=0, OPCODE=0) s jednou otazkou
        if ((g_dnsBuf[2] & 0xF8) != 0) continue;
        uint16_t qdcount = (g_dnsBuf[4] << 8) | g_dnsBuf[5];
        if (qdcount != 1) continue;

        // konec QNAME
        int pos = 12;
        while (pos < n && g_dnsBuf[pos] != 0) {
            if ((g_dnsBuf[pos] & 0xC0) != 0) { pos = n; break; } // komprese v dotazu - neocekavana
            pos += g_dnsBuf[pos] + 1;
        }
        if (pos + 5 > n) continue;
        uint16_t qtype = (g_dnsBuf[pos + 1] << 8) | g_dnsBuf[pos + 2];
        uint16_t qclass = (g_dnsBuf[pos + 3] << 8) | g_dnsBuf[pos + 4];
        int qEnd = pos + 5;
        char qname[80];
        bool ours = dnsQueryName(g_dnsBuf, n, qname, sizeof(qname)) && dnsIsOurName(qname);

        // odpoved = hlavicka + otazka (+ odpoved pro typ A)
        g_dnsBuf[2] = 0x84 | (g_dnsBuf[2] & 0x01); // QR=1, AA=1, zachovat RD
        g_dnsBuf[3] = 0x80;                         // RA=1, RCODE=0
        g_dnsBuf[6] = 0; g_dnsBuf[7] = 0;           // ANCOUNT
        g_dnsBuf[8] = 0; g_dnsBuf[9] = 0;           // NSCOUNT
        g_dnsBuf[10] = 0; g_dnsBuf[11] = 0;         // ARCOUNT
        int len = qEnd;
        if (ours && qtype == 1 && qclass == 1 && qEnd + 16 <= (int)sizeof(g_dnsBuf)) {
            g_dnsBuf[7] = 1;
            const uint8_t ans[16] = {
                0xC0, 0x0C,                 // jmeno = ukazatel na otazku
                0x00, 0x01, 0x00, 0x01,     // typ A, trida IN
                0x00, 0x00, 0x00, DNS_TTL_S,
                0x00, 0x04,                 // delka dat
                192, 168, 4, 1
            };
            memcpy(g_dnsBuf + qEnd, ans, sizeof(ans));
            len += sizeof(ans);
        }
        // AAAA, ostatni typy a cizi jmena: prazdna odpoved (NOERROR bez
        // zaznamu) - klient to hned vzda / pouzije IPv4, neceka na timeout
        sendto(g_dnsSock, g_dnsBuf, len, 0, (struct sockaddr *)&from, fromLen);
    }
}

// ---------------------------------------------------------------------
// Captive portal
// ---------------------------------------------------------------------
static uint32_t clientIp(httpd_req_t *req) {
    int fd = httpd_req_to_sockfd(req);
    struct sockaddr_storage addr = {};
    socklen_t len = sizeof(addr);
    if (getpeername(fd, (struct sockaddr *)&addr, &len) != 0) return 0;
    if (addr.ss_family == AF_INET) {
        return ((struct sockaddr_in *)&addr)->sin_addr.s_addr;
    }
    if (addr.ss_family == AF_INET6) { // IPv4 namapovana do IPv6 (::ffff:a.b.c.d)
        const uint8_t *b = ((struct sockaddr_in6 *)&addr)->sin6_addr.s6_addr;
        uint32_t v;
        memcpy(&v, b + 12, 4);
        return v;
    }
    return 0;
}

static bool isAccepted(uint32_t ip) {
    if (ip == 0) return false;
    for (int i = 0; i < MAX_ACCEPTED; i++) if (g_accepted[i] == ip) return true;
    return false;
}

static void markAccepted(uint32_t ip) {
    if (ip == 0 || isAccepted(ip)) return;
    g_accepted[g_acceptedNext] = ip;
    g_acceptedNext = (g_acceptedNext + 1) % MAX_ACCEPTED;
}

bool captiveIsForeignHost(httpd_req_t *req) {
    char host[64] = "";
    if (httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) != ESP_OK) return false;
    char *colon = strchr(host, ':'); // bez portu
    if (colon) *colon = 0;
    return strcmp(host, AP_IP_STR) != 0;
}

esp_err_t captiveRedirectToPortal(httpd_req_t *req) {
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://" AP_IP_STR "/portal");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, nullptr, 0);
}

static esp_err_t sendPlain(httpd_req_t *req, const char *status, const char *type, const char *body) {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, type);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, body, strlen(body));
}

// Testy pripojeni - user_ctx = ocekavana "uspesna" odpoved daneho systemu.
enum ProbeKind : uint8_t { PROBE_204, PROBE_APPLE, PROBE_MS_CONNECT, PROBE_MS_NCSI, PROBE_FIREFOX };

static esp_err_t handleProbe(httpd_req_t *req) {
    if (!isAccepted(clientIp(req))) return captiveRedirectToPortal(req);
    switch ((ProbeKind)(uintptr_t)req->user_ctx) {
    case PROBE_204:
        httpd_resp_set_status(req, "204 No Content");
        return httpd_resp_send(req, nullptr, 0);
    case PROBE_APPLE:
        return sendPlain(req, "200 OK", "text/html",
                         "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
    case PROBE_MS_CONNECT:
        return sendPlain(req, "200 OK", "text/plain", "Microsoft Connect Test");
    case PROBE_MS_NCSI:
        return sendPlain(req, "200 OK", "text/plain", "Microsoft NCSI");
    case PROBE_FIREFOX:
        return sendPlain(req, "200 OK", "text/plain", "success\n");
    }
    return captiveRedirectToPortal(req);
}

// Uvodni stranka portalu - jeji otevreni zaradi zarizeni mezi "prijate".
static esp_err_t handlePortal(httpd_req_t *req) {
    sharedNoteWebActivity();
    markAccepted(clientIp(req));
    const WebAsset *a = (const WebAsset *)req->user_ctx;
    httpd_resp_set_type(req, a->mime);
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, (const char *)a->gz, a->gzLen);
}

// /portal na HTTPS: Chrome sam prepina http:// -> https:// (HTTPS-Upgrades),
// kdyz HTTPS funguje. Certifikat je tedy v poradku - rovnou do aplikace.
static esp_err_t handlePortalHttps(httpd_req_t *req) {
    sharedNoteWebActivity();
    markAccepted(clientIp(req));
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "/");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, nullptr, 0);
}

// Neznama cesta na HTTP: cizi jmeno -> portal, nase jmeno -> 404.
static esp_err_t handleNotFound(httpd_req_t *req, httpd_err_code_t) {
    if (captiveIsForeignHost(req)) return captiveRedirectToPortal(req);
    return sendPlain(req, "404 Not Found", "text/plain", "404");
}

static void reg(httpd_handle_t h, const char *uri, esp_err_t (*fn)(httpd_req_t *), void *ctx) {
    httpd_uri_t u = {};
    u.uri = uri;
    u.method = HTTP_GET;
    u.handler = fn;
    u.user_ctx = ctx;
    if (httpd_register_uri_handler(h, &u) != ESP_OK) Serial.printf("[portal] registrace %s selhala\n", uri);
}

void captiveRegister(httpd_handle_t h) {
    if (!h) return;
    reg(h, "/generate_204", handleProbe, (void *)PROBE_204);          // Android, Chrome
    reg(h, "/gen_204", handleProbe, (void *)PROBE_204);
    reg(h, "/hotspot-detect.html", handleProbe, (void *)PROBE_APPLE);  // iOS, macOS
    reg(h, "/library/test/success.html", handleProbe, (void *)PROBE_APPLE);
    reg(h, "/connecttest.txt", handleProbe, (void *)PROBE_MS_CONNECT); // Windows 10/11
    reg(h, "/ncsi.txt", handleProbe, (void *)PROBE_MS_NCSI);
    reg(h, "/success.txt", handleProbe, (void *)PROBE_FIREFOX);        // Firefox
    reg(h, "/canonical.html", handleProbe, (void *)PROBE_FIREFOX);
    for (size_t i = 0; i < WEB_ASSETS_COUNT; i++) {
        if (strcmp(WEB_ASSETS[i].path, "/portal.html") == 0) reg(h, "/portal", handlePortal, (void *)&WEB_ASSETS[i]);
    }
    httpd_register_err_handler(h, HTTPD_404_NOT_FOUND, handleNotFound);
}

void captiveRegisterHttps(httpd_handle_t h) {
    if (h) reg(h, "/portal", handlePortalHttps, nullptr);
}
