"""Finds RTCW servers on the local network, the same way as the Android app (ServerFinder.java).

A "getinfo" packet goes to the broadcast address and to every address of the subnet; servers answer with "infoResponse".
Standard library only, so it can be tested without a window.
"""
import ipaddress, re, socket, subprocess, threading, time

PORTS = (27960, 27961, 27962, 27963)
ASK = b"\xff\xff\xff\xffgetinfo wolfcore"


def parse(data, addr):
    """One reply packet -> dict(address, host, map, clients, max), or None if it is not an infoResponse."""
    if len(data) < 20 or data[:4] != b"\xff\xff\xff\xff":
        return None
    text = data[4:].decode("latin-1")
    if not text.startswith("infoResponse"):
        return None
    nl = text.find("\n")
    if nl < 0:
        return None
    kv = text[nl + 1:].split("\\")
    m = {}
    for i in range(1, len(kv) - 1, 2):
        m[kv[i].lower()] = kv[i + 1]

    def num(k):
        try:
            return int(m.get(k, "0").strip())
        except ValueError:
            return 0
    return {"address": "%s:%d" % (addr[0], addr[1]), "host": m.get("hostname", ""), "map": m.get("mapname", ""),
            "clients": num("clients"), "max": num("sv_maxclients") or num("maxclients")}


def local_networks():
    """IPv4 networks of this computer as (address, prefix, broadcast) tuples, without loopback."""
    out = []
    try:
        txt = subprocess.run(["ip", "-4", "-o", "addr", "show"], capture_output=True, text=True, timeout=3).stdout
        for m in re.finditer(r"inet (\d+\.\d+\.\d+\.\d+)/(\d+)(?: brd (\d+\.\d+\.\d+\.\d+))?", txt):
            if not m.group(1).startswith("127."):
                out.append((m.group(1), int(m.group(2)), m.group(3)))
    except Exception:
        pass
    if not out:      # no "ip" command: ask the system which address leads out of the machine, and assume a /24
        try:
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.connect(("192.0.2.1", 9))
            out.append((s.getsockname()[0], 24, None))
            s.close()
        except Exception:
            pass
    return out


def local_addresses():
    return [a for a, _p, _b in local_networks()]


def targets(extra=()):
    """(host, port) pairs to ask."""
    t = [("255.255.255.255", p) for p in PORTS]
    for addr, prefix, brd in local_networks():
        if brd:
            t += [(brd, p) for p in PORTS]
        prefix = max(prefix, 24)
        if prefix > 30:
            continue
        net = ipaddress.ip_network("%s/%d" % (addr, prefix), strict=False)
        for h in net.hosts():
            if str(h) != addr:
                t += [(str(h), PORTS[0]), (str(h), PORTS[1])]
    t += list(extra)
    return t


def scan(on_found, on_done, extra=(), wait=2.5):
    """Runs in a thread. on_found(dict) is called from that thread for each new server, then on_done()."""
    def work():
        seen = set()
        s = None
        try:
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            s.settimeout(0.25)
            for host, port in targets(extra):
                try:
                    s.sendto(ASK, (host, port))
                except OSError:
                    pass
            end = time.time() + wait
            while time.time() < end:
                try:
                    data, addr = s.recvfrom(2048)
                except socket.timeout:
                    continue
                except OSError:
                    break
                f = parse(data, addr)
                if f and f["address"] not in seen:
                    seen.add(f["address"])
                    on_found(f)
        except Exception:
            pass
        finally:
            if s is not None:
                s.close()
            on_done()
    th = threading.Thread(target=work, name="wc-scan", daemon=True)
    th.start()
    return th


def clean_address(raw):
    """What the player typed -> something safe to send to the engine, or '' if nothing usable is left."""
    return re.sub(r"[^A-Za-z0-9.:_\-\[\]]", "", raw.strip())
