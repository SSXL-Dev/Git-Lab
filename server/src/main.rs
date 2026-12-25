// WolfCore online relay: players join a game by code or from the public list, without opening router ports.
//
//   wolfcore-relay [control port, default 27950]
//   Open UDP ports 27950-28150 in the firewall of the machine it runs on.
//
// Control (text, UDP, control port):
//   WC1 HOST <token 32 hex> <public 0|1> <players> <name>  ->  WC1 OK <code> <port>     (repeated every 10 s)
//   WC1 JOIN <code>                                        ->  WC1 AT <port> | WC1 NO
//   WC1 LIST <padding up to 512 bytes>                     ->  WC1 LIST\n<port>\t<players>\t<name>\n...
// Room port: players send ordinary game packets. The host talks to it in frames:
//   host -> relay: "WCH1" token(32) peer(u16) payload      (peer 0: keeps the NAT mapping open)
//   relay -> host: "WCP1" peer(u16) payload
use std::{collections::{HashMap, HashSet}, fs::File, io::Read, net::{IpAddr, SocketAddr, UdpSocket},
          sync::{Arc, Mutex}, thread, time::{Duration, Instant}};

const ROOM_PORTS: std::ops::Range<u16> = 27951..28151;
const ROOM_TTL: Duration = Duration::from_secs(35);
const PEER_TTL: Duration = Duration::from_secs(60);
const MAX_PEERS: usize = 32;
const ROOMS_PER_IP: usize = 4;
const ALPHABET: &[u8; 32] = b"ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; // no 0/O, 1/I

struct Room {
    token: String,
    code: String,
    owner: IpAddr,
    public: bool,
    players: u32,
    name: String,
    seen: Instant,
    allowed: HashSet<IpAddr>, // private rooms: who gave the right code
}
type Rooms = Arc<Mutex<HashMap<u16, Room>>>;

/// 15 characters of 32 = 75 random bits from the system: not guessable, and checked to be unused.
fn new_code() -> std::io::Result<String> {
    let mut b = [0u8; 15];
    File::open("/dev/urandom")?.read_exact(&mut b)?;
    let c: String = b.iter().map(|&x| ALPHABET[(x & 31) as usize] as char).collect();
    Ok(format!("{}-{}-{}", &c[..5], &c[5..10], &c[10..]))
}

fn clean(name: &str) -> String {
    name.chars().filter(|c| !c.is_control() && *c != '\\').take(32).collect()
}

fn host(rooms: &Rooms, from: SocketAddr, args: &str) -> Option<String> {
    let mut it = args.splitn(4, ' ');
    let token = it.next()?.to_string();
    if token.len() != 32 || !token.bytes().all(|b| b.is_ascii_hexdigit()) { return None; }
    let public = it.next()? == "1";
    let players: u32 = it.next()?.parse().ok()?;
    let name = clean(it.next().unwrap_or("WolfCore"));
    let mut map = rooms.lock().unwrap();
    if let Some((port, r)) = map.iter_mut().find(|(_, r)| r.token == token) {
        (r.public, r.players, r.name, r.seen) = (public, players, name, Instant::now());
        return Some(format!("WC1 OK {} {}", r.code, port));
    }
    if map.values().filter(|r| r.owner == from.ip()).count() >= ROOMS_PER_IP { return None; }
    let (port, socket) = ROOM_PORTS.filter(|p| !map.contains_key(p))
        .find_map(|p| Some((p, UdpSocket::bind(("0.0.0.0", p)).ok()?)))?;
    let mut code = new_code().ok()?;
    while map.values().any(|r| r.code == code) { code = new_code().ok()?; }
    let reply = format!("WC1 OK {code} {port}");
    map.insert(port, Room { token, code, owner: from.ip(), public, players, name, seen: Instant::now(), allowed: HashSet::new() });
    let rooms = rooms.clone();
    thread::spawn(move || room(rooms, port, socket));
    Some(reply)
}

/// Moves the packets of one game between its players and its host.
fn room(rooms: Rooms, port: u16, socket: UdpSocket) {
    let _ = socket.set_read_timeout(Some(Duration::from_secs(1)));
    let mut host: Option<SocketAddr> = None;
    let mut peers: HashMap<SocketAddr, (u16, Instant)> = HashMap::new();
    let mut next: u16 = 1;
    let mut buf = [0u8; 32768];
    loop {
        {
            let map = rooms.lock().unwrap();
            if !map.contains_key(&port) { return; }
        }
        let Ok((n, from)) = socket.recv_from(&mut buf) else { continue };
        let data = &buf[..n];
        let (token, allowed) = {
            let map = rooms.lock().unwrap();
            let Some(r) = map.get(&port) else { return };
            (r.token.clone(), r.public || r.allowed.contains(&from.ip()))
        };
        if data.len() >= 38 && &data[..4] == b"WCH1" && &data[4..36] == token.as_bytes() {
            host = Some(from);
            let id = u16::from_be_bytes([data[36], data[37]]);
            if let Some((addr, _)) = peers.iter().find(|(_, p)| p.0 == id) {
                let _ = socket.send_to(&data[38..], addr);
            }
        } else if allowed {
            let Some(h) = host else { continue };
            peers.retain(|_, p| p.1.elapsed() < PEER_TTL);
            if !peers.contains_key(&from) {
                if peers.len() >= MAX_PEERS { continue; }
                while next == 0 || peers.values().any(|p| p.0 == next) { next = next.wrapping_add(1); }
                peers.insert(from, (next, Instant::now()));
                next = next.wrapping_add(1);
            }
            let p = peers.get_mut(&from).unwrap();
            p.1 = Instant::now();
            let mut out = Vec::with_capacity(n + 6);
            out.extend_from_slice(b"WCP1");
            out.extend_from_slice(&p.0.to_be_bytes());
            out.extend_from_slice(data);
            let _ = socket.send_to(&out, h);
        }
    }
}

fn answer(rooms: &Rooms, from: SocketAddr, packet: &[u8]) -> Option<String> {
    let text = std::str::from_utf8(packet).ok()?.strip_prefix("WC1 ")?;
    let (cmd, args) = text.split_once(' ').unwrap_or((text, ""));
    match cmd {
        "HOST" => host(rooms, from, args.trim_end()),
        "JOIN" => {
            let code = args.trim().to_ascii_uppercase();
            let mut map = rooms.lock().unwrap();
            match map.iter_mut().find(|(_, r)| r.code == code) {
                Some((port, r)) => { r.allowed.insert(from.ip()); Some(format!("WC1 AT {port}")) }
                None => Some("WC1 NO".into()),
            }
        }
        // the padding keeps the answer from being much larger than the question (no traffic amplification)
        "LIST" if packet.len() >= 512 => {
            let mut out = String::from("WC1 LIST\n");
            for (port, r) in rooms.lock().unwrap().iter().filter(|(_, r)| r.public) {
                let line = format!("{port}\t{}\t{}\n", r.players, r.name);
                if out.len() + line.len() > 1400 { break; }
                out.push_str(&line);
            }
            Some(out)
        }
        _ => None,
    }
}

fn serve(socket: UdpSocket) {
    let rooms: Rooms = Arc::default();
    let _ = socket.set_read_timeout(Some(Duration::from_secs(1)));
    let mut buf = [0u8; 2048];
    loop {
        rooms.lock().unwrap().retain(|_, r| r.seen.elapsed() < ROOM_TTL);
        let Ok((n, from)) = socket.recv_from(&mut buf) else { continue };
        if let Some(reply) = answer(&rooms, from, &buf[..n]) {
            let _ = socket.send_to(reply.as_bytes(), from);
        }
    }
}

fn main() -> std::io::Result<()> {
    let port: u16 = std::env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(27950);
    let socket = UdpSocket::bind(("0.0.0.0", port))?;
    println!("WolfCore relay on UDP {port}, games on {}-{}", ROOM_PORTS.start, ROOM_PORTS.end - 1);
    serve(socket);
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn ask(s: &UdpSocket, to: SocketAddr, msg: &[u8]) -> Vec<u8> {
        s.send_to(msg, to).unwrap();
        let mut b = [0u8; 2048];
        let (n, _) = s.recv_from(&mut b).unwrap();
        b[..n].to_vec()
    }

    #[test]
    fn host_join_by_code_and_pass_packets_both_ways() {
        let server = UdpSocket::bind("127.0.0.1:0").unwrap();
        let control = server.local_addr().unwrap();
        thread::spawn(move || serve(server));
        let client = || { let s = UdpSocket::bind("127.0.0.1:0").unwrap(); s.set_read_timeout(Some(Duration::from_secs(5))).unwrap(); s };
        let (host, player) = (client(), client());
        let token = "0123456789abcdef0123456789abcdef";

        let ok = String::from_utf8(ask(&host, control, format!("WC1 HOST {token} 0 1 My game").as_bytes())).unwrap();
        let parts: Vec<&str> = ok.split(' ').collect();
        assert_eq!((parts[1], parts[2].len()), ("OK", 17));
        let room: SocketAddr = format!("127.0.0.1:{}", parts[3]).parse().unwrap();
        assert_eq!(ask(&player, control, b"WC1 JOIN AAAAA-AAAAA-AAAAA"), b"WC1 NO");
        assert_eq!(ask(&player, control, format!("WC1 JOIN {}", parts[2]).as_bytes()), format!("WC1 AT {}", parts[3]).into_bytes());
        // a private game is not listed
        let mut list = b"WC1 LIST ".to_vec();
        list.resize(512, b' ');
        assert_eq!(ask(&player, control, &list), b"WC1 LIST\n");

        let mut hello = format!("WCH1{token}").into_bytes();
        hello.extend([0, 0]);
        host.send_to(&hello, room).unwrap();
        thread::sleep(Duration::from_millis(100));
        player.send_to(b"getinfo", room).unwrap();
        let mut b = [0u8; 100];
        let (n, _) = host.recv_from(&mut b).unwrap();
        assert_eq!(&b[..n], b"WCP1\x00\x01getinfo");
        let mut back = format!("WCH1{token}").into_bytes();
        back.extend([0, 1]);
        back.extend(b"infoResponse");
        host.send_to(&back, room).unwrap();
        let (n, _) = player.recv_from(&mut b).unwrap();
        assert_eq!(&b[..n], b"infoResponse");
    }
}
