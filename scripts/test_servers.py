import socket, threading, sys, time
import os; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "linux"))
import servers
srv = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); srv.bind(("127.0.0.1", 0)); port = srv.getsockname()[1]
def serve():
    d, a = srv.recvfrom(2048)
    if d.startswith(servers.ASK[:4]) and b"getinfo" in d:
        srv.sendto(b"\xff\xff\xff\xffinfoResponse\n\\hostname\\My Server\\mapname\\mp_base\\clients\\3\\sv_maxclients\\16\\protocol\\50", a)
threading.Thread(target=serve, daemon=True).start()
found, done = [], threading.Event()
servers.scan(found.append, done.set, extra=[("127.0.0.1", port)], wait=1.0)
assert done.wait(40)
print(found)
assert found and found[0]["host"] == "My Server" and found[0]["map"] == "mp_base" and found[0]["clients"] == 3 and found[0]["max"] == 16
assert servers.parse(b"junk", ("1.1.1.1", 1)) is None
assert servers.clean_address(" 192.168.1.5:27960; quit ") == "192.168.1.5:27960quit"
print("targets", len(servers.targets()), servers.local_networks())
print("ok")
