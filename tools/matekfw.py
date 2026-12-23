#!/usr/bin/env python3
"""matekfw - Matek CRSF-PWM-6 se zavadecem FCBL v2 pres USB modulu ESP.

  python tools/matekfw.py --port COM5 info
  python tools/matekfw.py --port COM5 flash fcio-0.4.0.bin

ESP (FW 1.5.0+) na radek "#matek-bridge" zapne USB most: bajty mezi USB
a UARTem k Mateku (420000 Bd) jen predava, Mateku neposila kanaly
(Matek prejde do failsafe, motor vypnuty). Jen v DISARM a s vystupem pres
Matek. Bez dat z PC se most po 3 s sam ukonci.

Nahrani FW = radiovy rezim FCBL v2 (SPEC.md v repu OK2MTW/FCBL): prikaz
0x03 aplikaci, pak START / DATA / END. Preruseny prenos nechava desku v
zavadeci (prvni dvojslovo se zapisuje az po kontrole CRC), staci spustit
znovu. Funguje s FW, ktery prikazy FCBL podporuje (FC IO 0.3.0+,
CRSF-PWM Stabilizer 1.0.0+).

Pri otevreni portu se DTR/RTS nenastavuji, aby se ESP neresetovalo.
"""
import argparse, sys, time, zlib
import serial

CHUNK = 48              # max. data v jednom DATA ramci (FCBL v2)
WINDOW = 4              # kusu na ceste najednou (go-back-N)
APP_MAX = 51200
DEVICES = {0x49: 'FC IO', 0x53: 'CRSF-PWM Stabilizer'}
PREFIX = {'fcio': 0x49, 'mstab': 0x53}


def crc8(data, poly=0xD5, crc=0):
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = ((crc << 1) ^ poly) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def command_frame(sub, payload=b''):
    """CRSF 0x32 Command: dest C8, orig EA, ID 0xA5, sub, data, crc8 0xBA, crc8 0xD5."""
    inner = bytes([0x32, 0xC8, 0xEA, 0xA5, sub]) + payload
    body = inner + bytes([crc8(inner, poly=0xBA)])
    return bytes([0xC8, len(body) + 1]) + body + bytes([crc8(body)])


def be32(v):
    return v.to_bytes(4, 'big')


class Link:
    def __init__(self, port):
        s = serial.Serial()
        s.port, s.baudrate, s.timeout = port, 115200, 0.01
        s.dtr = s.rts = False           # nativni USB ESP32-C3: bez resetu
        s.open()
        self.s = s
        self.buf = bytearray()

    def bridge(self):
        """Zapne most v ESP, vrati None nebo duvod odmitnuti."""
        self.s.reset_input_buffer()
        self.s.write(b'\n#matek-bridge\n')
        end = time.time() + 2.0
        line = bytearray()
        while time.time() < end:
            for b in self.s.read(512):
                if b == 10:
                    t = line.decode('latin1').strip()
                    line.clear()
                    if t == '#bridge on':
                        return None
                    if t.startswith('#bridge refused:'):
                        return t.split(':', 1)[1].strip()
                elif len(line) < 300:
                    line.append(b)
        return 'ESP neodpovida (FW ESP 1.5.0+? spravny port?)'

    def send(self, sub, payload=b''):
        self.s.write(command_frame(sub, payload))

    def replies(self, timeout):
        """Prijate odpovedi 0x32/0xA5 jako (sub, data) do timeoutu."""
        end = time.time() + timeout
        out = []
        while True:
            self.buf += self.s.read(512)
            b = self.buf
            while len(b) >= 4:
                if b[0] not in (0xC8, 0xEA, 0xEE, 0xEC) or not 2 <= b[1] <= 62:
                    del b[0]
                    continue
                n = b[1]
                if len(b) < n + 2:
                    break
                fr = bytes(b[2:n + 2])
                if crc8(fr[:-1]) != fr[-1]:
                    del b[0]
                    continue
                del b[:n + 2]
                if fr[0] == 0x32 and len(fr) >= 7 and fr[3] == 0xA5:
                    out.append((fr[4], fr[5:-2]))
            if out or time.time() >= end:
                return out

    def ask(self, sub, payload=b'', want=None, timeout=1.0, repeat=0.2):
        """Posila prikaz, dokud neprijde odpoved s danym sub (vrati data)."""
        want = want if want is not None else sub | 0x80
        end = time.time() + timeout
        while time.time() < end:
            self.send(sub, payload)
            t = time.time() + repeat
            while time.time() < t:
                for s, d in self.replies(t - time.time()):
                    if s == want:
                        return d
        return None


def ping(link, timeout=1.0):
    d = link.ask(0x10, timeout=timeout, repeat=0.1)
    if d is None or len(d) < 2:
        return None
    if d[0] == 1:
        return {'state': 'bl', 'bl': d[1]}
    info = {'state': 'app', 'ver': '%d.%d.%d' % (d[1], d[2], d[3]) if len(d) >= 4 else '?',
            'bl': d[4] if len(d) >= 5 else 0, 'dev': d[5] if len(d) >= 6 else None}
    if len(d) >= 8:
        info['id'] = d[6] | d[7] << 8
    return info


def show_id(link):
    d = link.ask(0x30, want=0xB0, timeout=1.0)
    if not d or len(d) < 16:
        return
    mid = d[1] | d[2] << 8
    uid = '-'.join('%08X' % int.from_bytes(d[4 + 4 * i:8 + 4 * i], 'little') for i in range(3))
    print('cislo modulu: %s' % (mid if mid else 'nezapsane'))
    print('UID cipu    : %s' % uid)


def cmd_info(link):
    p = ping(link)
    if not p:
        sys.exit('Matek neodpovida (FW s prikazy FCBL? zapojeni UART?)')
    if p['state'] == 'bl':
        print('Matek je v zavadeci FCBL v%d (nahrani FW nedobehlo - spust flash znovu)' % p['bl'])
        return
    print('FW          : %s %s' % (DEVICES.get(p['dev'], 'neznamy (%s)' % p['dev']), p['ver']))
    print('zavadec     : FCBL v%d' % p['bl'])
    show_id(link)


def load_image(path):
    data = open(path, 'rb').read()
    if len(data) < 8 or len(data) > APP_MAX:
        sys.exit('spatna velikost souboru (%d B)' % len(data))
    sp = int.from_bytes(data[0:4], 'little')
    pc = int.from_bytes(data[4:8], 'little')
    if not (0x20000000 < sp <= 0x20002000 and 0x08003000 < pc < 0x0800F800 and pc & 1):
        sys.exit('soubor neni FW pro Matek se zavadecem FCBL (spatna hlavicka)')
    pad = (-len(data)) % 8
    data += b'\xFF' * pad
    if len(data) < 64:
        data += b'\xFF' * (64 - len(data))
    return data


def cmd_flash(link, path, force):
    img = load_image(path)
    crc = zlib.crc32(img) & 0xFFFFFFFF
    name = path.replace('\\', '/').split('/')[-1].lower()
    want_dev = next((v for k, v in PREFIX.items() if name.startswith(k)), None)
    print('soubor      : %s, %d B, CRC32 %08X' % (name, len(img), crc))

    p = ping(link)
    if not p:
        sys.exit('Matek neodpovida (FW s prikazy FCBL? zapojeni UART?)')
    if p['state'] == 'app':
        print('v modulu    : %s %s, FCBL v%d' % (DEVICES.get(p['dev'], '?'), p['ver'], p['bl']))
        if p['bl'] < 2:
            sys.exit('zavadec FCBL v1 nema radiovy rezim - nahraj FW kabelem (iobl.py) nebo FCBL v2 ST-Linkem')
        if not force and (want_dev is None or p['dev'] != want_dev):
            sys.exit('soubor neodpovida FW v modulu - pri jistote zopakuj s --force')
        d = link.ask(0x03, timeout=2.0)
        if d is None:
            sys.exit('modul nereaguje na prechod do zavadece')
        if d[0] == 1:
            sys.exit('odmitnuto: modul neni na zemi (plyn dolu)')
        if d[0] != 0:
            sys.exit('odmitnuto: zavadec FCBL je prilis stary')
        t = time.time() + 3.0
        while time.time() < t:
            p = ping(link, 0.3)
            if p and p['state'] == 'bl':
                break
        else:
            sys.exit('zavadec neodpovida')
    print('zavadec     : FCBL v%d, mazu...' % p['bl'])

    d = link.ask(0x11, be32(len(img)) + be32(crc), timeout=8.0, repeat=2.0)   # opakovany START maze znovu
    if d is None or d[0] != 0:
        sys.exit('START: %s' % ('bez odpovedi' if d is None else 'chyba %d' % d[0]))

    acked = sent = 0
    t0 = t_prog = time.time()
    last_draw = 0
    while acked < len(img):
        while sent < len(img) and sent - acked < WINDOW * CHUNK:
            link.send(0x12, be32(sent) + img[sent:sent + CHUNK])
            sent += CHUNK
        for s, d in link.replies(0.05):
            if s != 0x92 or len(d) < 5:
                continue
            nx = int.from_bytes(d[1:5], 'big')
            if d[0] not in (0, 5):
                sys.exit('\nDATA: chyba %d' % d[0])
            if nx > acked:
                acked = nx
                t_prog = time.time()
            if d[0] == 5:
                sent = nx                       # ztraceny kus: znovu od nx
        if time.time() - t_prog > 0.5:
            sent = acked                         # bez postupu: znovu od posledniho potvrzeneho
            t_prog = time.time()
            if time.time() - t0 > 120:
                sys.exit('\nprenos se zasekl')
        if time.time() - last_draw > 0.2 or acked >= len(img):
            last_draw = time.time()
            el = time.time() - t0
            print('\rnahravam    : %3d %%  %5.1f/%.1f kB  %4.0f B/s' % (
                acked * 100 // len(img), acked / 1024, len(img) / 1024, acked / el if el else 0), end='', flush=True)
    print()

    d = link.ask(0x13, timeout=3.0, repeat=0.5)
    if d is None:
        print('END bez odpovedi - zkousim, jestli bezi novy FW')
    elif d[0] == 4:
        sys.exit('kontrolni soucet nesedi - spust flash znovu')
    elif d[0] != 0:
        sys.exit('END: chyba %d' % d[0])
    time.sleep(0.3)
    p = ping(link, 3.0)
    if p and p['state'] == 'app':
        print('hotovo      : bezi %s %s' % (DEVICES.get(p['dev'], '?'), p['ver']))
    else:
        sys.exit('novy FW neodpovida - zkontroluj (info)')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--port', required=True, help='USB port modulu ESP (napr. COM5)')
    ap.add_argument('--force', action='store_true', help='nahrat i FW jineho typu, nez bezi v modulu')
    ap.add_argument('action', choices=['info', 'flash'])
    ap.add_argument('file', nargs='?')
    a = ap.parse_args()
    if a.action == 'flash' and not a.file:
        sys.exit('flash potrebuje soubor .bin')
    link = Link(a.port)
    why = link.bridge()
    if why:
        sys.exit('ESP most odmitlo: %s' % why)
    if a.action == 'info':
        cmd_info(link)
    else:
        cmd_flash(link, a.file, a.force)


if __name__ == '__main__':
    main()
