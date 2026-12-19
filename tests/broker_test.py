#!/usr/bin/env python3
"""Functional test of the built-in MQTT broker (tstat_broker.h) through the
host harness broker_host.cpp, with a minimal MQTT client written on raw
sockets (no external library): 3.1.1, 3.1 and 5.0 clients, retain flag ignored, will,
QoS 1/2 acknowledgements, wildcards, authentication, limits, takeover,
persistent sessions, fragmentation, slow consumers, clients that try to fill the
memory, firmware injection."""
import socket
import struct
import subprocess
import sys
import time

BIN = sys.argv[1] if len(sys.argv) > 1 else "/tmp/broker_host"
PORT = 18830
fails = 0
checks = 0


def check(cond, msg):
    global fails, checks
    checks += 1
    if not cond:
        fails += 1
        print("  FAIL:", msg)


def varint(n):
    out = b""
    while True:
        b = n & 0x7F
        n >>= 7
        out += bytes([b | (0x80 if n else 0)])
        if not n:
            return out


def s16(b):
    return struct.pack(">H", len(b)) + b


def packet(h, body):
    return bytes([h]) + varint(len(body)) + body


class Client:
    def __init__(self, cid="c", clean=True, ka=30, user=None, pw=None, will=None, level=4, port=None,
                 rcvbuf=None, connect=True, src=None):
        self.level = level
        self.s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        if rcvbuf:
            self.s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, rcvbuf)
        if src:
            self.s.bind((src, 0))
        self.s.connect(("127.0.0.1", port or PORT))
        self.s.settimeout(2.0)
        self.buf = b""
        self.sp = self.rc = None
        self.props = b""
        if connect:
            self.connect(cid, clean, ka, user, pw, will)

    def connect(self, cid, clean=True, ka=30, user=None, pw=None, will=None):
        flags = 0x02 if clean else 0
        name = b"MQIsdp" if self.level == 3 else b"MQTT"
        payload = s16(cid.encode())
        if will:
            topic, msg, retain = will
            flags |= 0x04 | (0x20 if retain else 0)
            if self.level == 5:
                payload += b"\x00"
            payload += s16(topic.encode()) + s16(msg.encode())
        if user is not None:
            flags |= 0x80
            payload += s16(user.encode())
        if pw is not None:
            flags |= 0x40
            payload += s16(pw.encode())
        vh = s16(name) + bytes([self.level, flags]) + struct.pack(">H", ka)
        if self.level == 5:
            vh += b"\x00"
        self.s.sendall(packet(0x10, vh + payload))
        t, f, body = self.read()
        assert t == 2, "expected CONNACK"
        self.sp, self.rc = body[0], body[1]
        self.props = body[2:]
        return self.rc

    def read(self, timeout=2.0):
        self.s.settimeout(timeout)
        while True:
            if len(self.buf) >= 2:
                n, mult, i = 0, 1, 1
                while i < len(self.buf):
                    b = self.buf[i]
                    n += (b & 0x7F) * mult
                    mult <<= 7
                    i += 1
                    if not b & 0x80:
                        break
                else:
                    i = None
                if i and len(self.buf) >= i + n and not (self.buf[i - 1] & 0x80):
                    h = self.buf[0]
                    body = self.buf[i:i + n]
                    self.buf = self.buf[i + n:]
                    return h >> 4, h & 15, body
            d = self.s.recv(65536)
            if not d:
                raise ConnectionError("closed")
            self.buf += d

    def pub(self, topic, payload, qos=0, retain=False, pid=1, props=b""):
        vh = s16(topic.encode())
        if qos:
            vh += struct.pack(">H", pid)
        if self.level == 5:
            vh += varint(len(props)) + props
        p = payload if isinstance(payload, bytes) else payload.encode()
        self.s.sendall(packet(0x30 | (qos << 1) | (1 if retain else 0), vh + p))

    def sub(self, *filters, pid=7, opt=0):
        body = struct.pack(">H", pid) + (b"\x00" if self.level == 5 else b"")
        for f in filters:
            body += s16(f.encode()) + bytes([opt])
        self.s.sendall(packet(0x82, body))
        t, f, b = self.read()
        assert t == 9 and b[:2] == struct.pack(">H", pid), "SUBACK"
        return list(b[3:] if self.level == 5 else b[2:])

    def unsub(self, *filters, pid=8):
        body = struct.pack(">H", pid) + (b"\x00" if self.level == 5 else b"")
        for f in filters:
            body += s16(f.encode())
        self.s.sendall(packet(0xA2, body))
        t, f, b = self.read()
        assert t == 11, "UNSUBACK"
        return b

    def msg(self, timeout=2.0):
        t, f, b = self.read(timeout)
        assert t == 3, "expected PUBLISH, got %d" % t
        tl = struct.unpack(">H", b[:2])[0]
        topic = b[2:2 + tl].decode()
        i = 2 + tl
        if (f >> 1) & 3:
            i += 2
        if self.level == 5:
            plen = b[i]
            i += 1 + plen
        return topic, b[i:].decode(errors="replace"), f & 1

    def nothing(self, timeout=0.4):
        try:
            self.read(timeout)
            return False
        except socket.timeout:
            return True

    def closed(self, timeout=3.0):
        try:
            while True:
                self.read(timeout)
        except ConnectionError:
            return True
        except socket.timeout:
            return False
        except OSError:
            return True

    def drain(self):
        while not self.nothing(0.2):
            pass

    def disconnect(self, reason=None):
        self.s.sendall(packet(0xE0, b"" if reason is None else bytes([reason, 0])))
        self.s.close()

    def kill(self):
        self.s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        self.s.close()


class Harness:
    def __init__(self, max_clients=32):
        self.p = subprocess.Popen([BIN, str(max_clients)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=open("/tmp/broker_host.log", "a"), text=True)

    def cmd(self, line):
        self.p.stdin.write(line + "\n")
        self.p.stdin.flush()
        return self.p.stdout.readline().strip()

    def config(self, en=1, port=PORT, user="-", pw="-"):
        assert self.cmd(f"config {en} {port} {user} {pw}") == "OK"
        time.sleep(0.6)  # the broker task applies new settings within one poll (200 ms)
        deadline = time.time() + 3
        while time.time() < deadline:
            st = self.status()
            if (st[0] == "1" and st[1] == str(port)) == bool(en):
                return
            time.sleep(0.05)
        raise RuntimeError("broker did not apply the settings: %s" % (st,))

    def status(self):
        line = self.cmd("status")
        head, text, clients = [x.strip() for x in line.split("|")]
        return head.split()[1:] + [text, clients]

    def quit(self):
        self.cmd("quit")
        self.p.wait(timeout=3)


def section(name):
    print("==", name)


h = Harness()
h.config()

section("connect, subscribe, publish, wildcards")
a = Client("a")
check(a.rc == 0 and a.sp == 0, "CONNACK accepted")
check(a.sub("t/#", "+/b", "x/+/z") == [0, 0, 0], "SUBACK granted QoS 0")
b = Client("b")
b.pub("t/x", "hello")
check(a.msg() == ("t/x", "hello", 0), "message delivered")
b.pub("t", "parent")
check(a.msg()[0] == "t", "'t/#' matches 't'")
b.pub("q/b", "1")
check(a.msg()[0] == "q/b", "'+/b' matches 'q/b'")
b.pub("x//z", "2")
check(a.msg()[0] == "x//z", "'+' matches an empty level")
b.pub("x/y/z/w", "3")
b.pub("$SYS/info", "4")
check(a.nothing(), "no match for 'x/y/z/w' and '$SYS/info'")
c = Client("c")
check(c.sub("#") == [0], "subscribe '#'")
b.pub("t/y", "once")
check(a.msg()[1] == "once", "first subscriber")
check(c.msg()[1] == "once", "second subscriber")
b.pub("t/b", "overlap")  # matches t/# and +/b of a: one copy
check(a.msg()[1] == "overlap" and a.nothing(), "overlapping subscriptions: one copy")
c.msg()
b.s.sendall(packet(0xC0, b""))
check(b.read()[0] == 13, "PINGRESP")
check(a.unsub("t/#") == struct.pack(">H", 8), "UNSUBACK")
b.pub("t/z", "gone")
check(a.nothing(), "no delivery after unsubscribe")
c.msg()
st = h.status()
# status texts: English or Italian version (tools/make_ita.py)
check(st[2] == "3" and ("a (local)" in st[4] or "a (locale)" in st[4]) and
      ("Running on port %d" % PORT in st[3] or "In funzione sulla porta %d" % PORT in st[3]), "status and client list: %s" % st)

section("retain flag ignored")
b.pub("r/a", "21.5", retain=True)
check(c.msg() == ("r/a", "21.5", 0), "delivered to who is connected, as an ordinary message")
time.sleep(0.2)
d = Client("d")
d.sub("r/+")
check(d.nothing(), "nothing stored for who connects later")
b.pub("r/a", "", retain=True)
check(d.msg() == ("r/a", "", 0), "an empty one is an ordinary message too")
e = Client("e")
for x in (c, d, e):
    x.disconnect()

section("QoS 1 and 2 acknowledgements")
a.drain()
a.sub("q/#")
b.pub("q/1", "one", qos=1, pid=0x1234)
check(b.read()[:3:2] == (4, struct.pack(">H", 0x1234)), "PUBACK with packet id")
check(a.msg() == ("q/1", "one", 0), "QoS 1 message delivered at QoS 0")
b.pub("q/2", "two", qos=2, pid=77)
check(b.read()[0] == 5, "PUBREC")
b.pub("q/2", "two", qos=2, pid=77)  # duplicate before PUBREL
check(b.read()[0] == 5, "PUBREC for the duplicate")
b.s.sendall(packet(0x62, struct.pack(">H", 77)))
check(b.read()[:3:2] == (7, struct.pack(">H", 77)), "PUBCOMP")
check(a.msg()[1] == "two" and a.nothing(), "QoS 2 delivered once")

section("last will")
a.sub("will/#")
w = Client("w", will=("will/w", "offline", True))
w.kill()
check(a.msg() == ("will/w", "offline", 0), "will published on connection loss")
w2 = Client("w2", will=("will/w2", "offline", False))
w2.disconnect()
check(a.nothing(), "no will after DISCONNECT")
time.sleep(0.2)
f = Client("f")
f.sub("will/+")
check(f.nothing(), "last will with the retain flag: delivered, not stored")
f.disconnect()
k = Client("k", ka=1, will=("will/k", "timeout", False))
t0 = time.time()
check(a.msg(timeout=4) == ("will/k", "timeout", 0), "keepalive timeout publishes the will")
check(1.3 < time.time() - t0 < 2.6, "timeout after 1.5 x keepalive (%.2f s)" % (time.time() - t0))
check(k.closed(), "connection closed on keepalive timeout")

section("protocol errors")
x = Client("x")
x.pub("bad/+", "w")
check(x.closed(), "publish to a wildcard topic closes the connection")
x = Client("x2")
check(x.sub("ok/#", "a/#/b", "c/d+") == [0, 0x80, 0x80], "invalid filters refused in SUBACK")
x.disconnect()
x = Client("x3", connect=False)
x.s.sendall(packet(0x30, s16(b"t/a") + b"no connect"))
check(x.closed(), "first packet not CONNECT closes")
x = Client("x4", connect=False)
x.s.sendall(packet(0x10, s16(b"MQTT") + bytes([6, 2]) + b"\x00\x1e" + s16(b"x4")))
t, fl, body = x.read()
check(t == 2 and body[1] == 1 and x.closed(), "unsupported protocol level: CONNACK 1 and close")
x = Client("x5", connect=False)
x.s.sendall(bytes([0x30, 0xFF, 0xFF, 0xFF, 0x7F]))
check(x.closed(), "oversized packet closes")
x = Client("", clean=True)
check(x.rc == 0, "empty client ID with clean session accepted")
check(any(n.startswith("auto-") for n in h.status()[4].split(", ")), "automatic client ID listed")
x.disconnect()
x = Client("", clean=False)
check(x.rc == 2, "empty client ID with persistent session refused (rc 2)")

section("fragmentation and large payloads")
big = "x" * 9000
data = packet(0x30, s16(b"t2/big") + big.encode())
a.sub("t2/#")
for i in range(0, len(data), 7):
    b.s.sendall(data[i:i + 7])
    if i < 200:
        time.sleep(0.01)
m = a.msg(timeout=4)
check(m[0] == "t2/big" and len(m[1]) == 9000, "byte-by-byte and 9000-byte payload")
two = packet(0x30, s16(b"t2/p") + b"1") + packet(0x30, s16(b"t2/p") + b"2")
b.s.sendall(two)
check(a.msg()[1] == "1" and a.msg()[1] == "2", "two packets in one segment")

section("firmware injection (Ecowitt HTTP relay)")
check(h.cmd("inject ecowitt/http tempinf=72.5&humidityin=40") == "OK", "inject accepted")
time.sleep(0.5)  # injected messages are routed asynchronously, at the next poll
a.sub("ecowitt/#")
check(h.cmd("inject ecowitt/http tempinf=73.0&humidityin=41") == "OK", "inject accepted")
m = a.msg()
check(m == ("ecowitt/http", "tempinf=73.0&humidityin=41", 0), "injected message delivered: %s" % (m,))
check(h.cmd("inject bad/# x") == "FAIL", "inject with wildcard refused")

section("takeover and persistent sessions")
p1 = Client("dup")
p2 = Client("dup")
check(p1.closed() and p2.rc == 0, "same client ID: the older connection is closed")
p2.disconnect()
s1 = Client("pers", clean=False)
check(s1.sp == 0, "new persistent session")
s1.sub("pers/#")
s1.disconnect()
time.sleep(0.2)
s2 = Client("pers", clean=False)
check(s2.sp == 1, "session present on reconnection")
b.pub("pers/1", "kept")
check(s2.msg()[1] == "kept", "subscriptions kept without subscribing again")
s2.disconnect()
time.sleep(0.2)
s3 = Client("pers", clean=True)
check(s3.sp == 0, "clean session discards it")
s3.disconnect()

section("MQTT 3.1 and 5 clients")
a.drain()
v3 = Client("v3", level=3)
check(v3.rc == 0, "MQTT 3.1 (MQIsdp) accepted")
v3.disconnect()
v5 = Client("v5", level=5)
check(v5.rc == 0 and v5.props[:1] != b"", "MQTT 5 CONNACK with properties")
check(v5.sub("five/#") == [0], "MQTT 5 SUBACK")
b.pub("five/a", "from v4")
check(v5.msg() == ("five/a", "from v4", 0), "v4 -> v5 delivery")
a.sub("five/#")
v5.pub("five/b", "from v5", props=b"\x01\x01")  # payload format indicator
check(a.msg() == ("five/b", "from v5", 0), "v5 publish with properties -> v4")
v5.msg()  # its own message (no-local not set)
v5n = Client("v5n", level=5)
v5n.sub("nl/#", opt=0x04)
v5n.pub("nl/x", "mine")
check(v5n.nothing(), "MQTT 5 no-local option")
v5e = Client("", level=5)
check(v5e.rc == 0 and b"\x12" in v5e.props and b"auto-" in v5e.props, "MQTT 5 assigned client identifier")
v5r = Client("v5r", level=5, will=("will/v5r", "off", True))
check(v5r.rc == 0, "MQTT 5 client with a retained last will accepted")
v5.sub("r/c")
v5r.pub("r/c", "5", retain=True)
check(v5.msg() == ("r/c", "5", 0), "MQTT 5: retain flag ignored")
v5r.disconnect()
v5w = Client("v5w", level=5, will=("will/v5", "bye", False))
v5w.disconnect(reason=0x04)
check(a.msg() == ("will/v5", "bye", 0), "MQTT 5 DISCONNECT 0x04 publishes the will")
for x in (v5, v5n, v5e):
    x.disconnect()

section("slow consumer")
slow = Client("slow", rcvbuf=4096)
slow.sub("flood/#")
fast = Client("fast")
fast.sub("flood/#")
import threading


def flood():
    for i in range(1500):
        b.pub("flood/x", "%04d" % i + "y" * 1000)


th = threading.Thread(target=flood)
th.start()
got = 0
try:
    while True:
        got += 1 if fast.msg(timeout=15)[0] == "flood/x" else 0
        if got == 1500:
            break
except socket.timeout:
    pass
except ConnectionError:
    print("  fast closed after %d messages, flood thread alive: %s" % (got, th.is_alive()))
    raise
th.join()
check(got == 1500, "fast subscriber got everything (%d)" % got)
check(slow.closed(timeout=12), "stalled subscriber disconnected")
b.pub("t2/alive", "ok")
check(a.msg()[1] == "ok", "broker still working")
fast.disconnect()

section("clients that try to fill the memory")
q1 = packet(0x32, s16(b"ack/x") + struct.pack(">H", 9) + b"1")
good = Client("good")
good.s.sendall(q1 * 3000)
n = 0
while n < 3000 and good.read(timeout=5)[0] == 4:
    n += 1
check(n == 3000, "3000 QoS 1 messages in a row: all acknowledged (%d)" % n)
good.s.sendall(q1 * 40 + packet(0xC0, b""))
types = [good.read()[0] for _ in range(41)]
check(types == [4] * 40 + [13], "answers in the order of the requests")
good.disconnect()
bad = Client("bad", rcvbuf=2048, src="127.0.0.2")  # never reads the acknowledgements
bad.s.settimeout(1)
sent, t0 = 0, time.time()
try:
    while time.time() - t0 < 15:
        try:
            bad.s.sendall(q1 * 500)
            sent += 500
        except socket.timeout:
            pass
except OSError:
    pass
check(time.time() - t0 < 14, "acknowledgements not read: no longer read, then disconnected (%d messages)" % sent)
b.pub("t2/alive", "ok")
check(a.msg()[1] == "ok", "the others go on")

long = Client("long", src="127.0.0.2")
check(long.sub(*["%02d/%s" % (i, "y" * 900) for i in range(8)]) == [0] * 6 + [0x80] * 2, "subscriptions: 6 KB at most")
check(long.sub("short/#") == [0], "... a short one still fits")
long.disconnect()
check(Client("i" * 257, src="127.0.0.2").rc == 2, "client ID too long refused")

parts = [Client("part%d" % i, src="127.0.0.2") for i in range(4)]
for x in parts:
    x.s.sendall(packet(0x30, s16(b"part/x") + b"z" * 10000)[:-1])
    time.sleep(0.3)
check(parts[0].closed(timeout=1) and parts[1].closed(timeout=1), "incomplete packets: the oldest ones are dropped")
a.sub("part/#")
parts[3].s.sendall(b"z")
check(len(a.msg()[1]) == 10000, "... and the last one is completed")
check(not parts[2].closed(timeout=0.3), "two at a time are allowed")
for x in parts[2:]:
    x.s.close()
raw = socket.create_connection(("127.0.0.1", PORT))
raw.sendall(packet(0x10, b"x" * 5000)[:100])
raw.settimeout(2)
check(raw.recv(10) == b"", "before the login: packets of 4 KB at most")
raw.close()

section("authentication")
h.config(user="srv", pw="secret")
check(a.closed(), "settings change closes the connections")
x = Client("noauth")
check(x.rc == 4, "no credentials refused (rc 4)")
x = Client("wrong", user="srv", pw="nope")
check(x.rc == 4, "wrong password refused")
x = Client("right", user="srv", pw="secret")
check(x.rc == 0, "right credentials accepted")
x.disconnect()

section("client limit")
h.quit()
h = Harness(max_clients=3)
h.config()
cs = [Client("m%d" % i) for i in range(3)]
check(all(x.rc == 0 for x in cs), "3 clients accepted")
x = Client("m3")
check(x.rc == 3, "4th client refused (rc 3)")
y = Client("m1")
check(y.rc == 0 and cs[1].closed(), "takeover allowed at the limit")
check(h.status()[2] == "3", "client count")
h.quit()
h = Harness(max_clients=99)
h.config()
cs = [Client("r%d" % i) for i in range(32)]
check(all(x.rc == 0 for x in cs), "32 clients accepted")
check(Client("r32").rc == 3, "33rd client refused: 32 is the highest limit")
for x in cs[4:]:
    x.disconnect()
time.sleep(0.3)

section("free memory")  # the clients come from 127.0.0.2: 127.0.0.1 is the thermostat itself
cs[0].sub("m/#")
h.cmd("memory 39000")
x = Client("new", src="127.0.0.2")
check(x.rc == 3, "little memory: new client refused")
check(h.status()[3].endswith(("no memory for more", "memoria insufficiente per altri")), "shown in the status: %s" % h.status()[3])
check(Client("local").rc == 0, "the thermostat itself is always accepted")
cs[1].pub("m/a", "1")
check(cs[0].msg() == ("m/a", "1", 0), "the connected clients go on")
h.cmd("memory 32000")
x = Client("m0b", src="127.0.0.1")
x.disconnect()
h.cmd("memory 41000")
x = Client("deaf", src="127.0.0.2")
h.cmd("memory 32000")
x.s.sendall(packet(0x82, b"\0\1" + s16(b"m/#") + b"\0"))
check(x.closed(timeout=1), "no memory for its subscriptions: disconnected, not left without messages")
h.cmd("memory 20000")
time.sleep(0.3)
t0 = time.time()
cs[1].pub("m/b", "2")
got, waited = cs[0].msg(timeout=4), time.time() - t0
check(got == ("m/b", "2", 0) and 0.5 < waited < 3, "very little memory: messages wait, but not for ever (%.1f s)" % waited)
h.cmd("memory 100000")
time.sleep(0.2)
cs[1].drain()
blocked = Client("blocked", rcvbuf=2048, src="127.0.0.2")
blocked.sub("m/#")
for i in range(12):
    cs[1].pub("m/big", "z" * 1500)
    cs[0].msg()
h.cmd("memory 20000")
cs[1].pub("m/d", "4")
check(cs[0].msg(timeout=4)[1] == "4", "very little memory and a client that does not read")
time.sleep(2.5)
check("blocked" not in h.status()[4] and "r0" in h.status()[4], "... which is disconnected: %s" % h.status()[4])
h.cmd("memory 100000")
time.sleep(0.2)
t0 = time.time()
cs[1].pub("m/c", "3")
check(cs[0].msg() == ("m/c", "3", 0) and time.time() - t0 < 0.5, "memory back: at once")
x = Client("new", src="127.0.0.2")
check(x.rc == 0 and "no memory" not in h.status()[3] and "insufficiente" not in h.status()[3], "memory back: accepted")

section("port change and disable")
h.config(port=PORT + 1)
z = Client("z", port=PORT + 1)
check(z.rc == 0, "new port")
try:
    Client("old", port=PORT)
    check(False, "old port closed")
except OSError:
    check(True, "")
h.config(en=0, port=PORT + 1)
check(h.status()[0] == "0" and h.status()[3] in ("Disabled", "Disattivato"), "disabled")
h.quit()

print("ALL CHECKS PASSED (%d)" % checks if fails == 0 else "%d of %d CHECKS FAILED" % (fails, checks))
sys.exit(1 if fails else 0)
