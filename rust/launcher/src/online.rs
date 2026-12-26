// Online play through a WolfCore relay (server/), the same protocol as the Android app (Online.java).
use std::{collections::HashMap, net::{SocketAddr, ToSocketAddrs, UdpSocket},
          sync::{Arc, Mutex, atomic::{AtomicBool, Ordering}}, thread, time::{Duration, Instant}};

const PORT: u16 = 27950;
const GAME: &str = "127.0.0.1:27960";

pub struct Room { pub name: String, pub players: u32, pub address: String }

/// "host" or "host:port" of the relay, as (host name, control address).
fn relay(server: &str) -> Result<(String, SocketAddr), String> {
    let s = server.trim();
    let (host, port) = match s.rsplit_once(':') { Some((h, p)) => (h, p.parse().map_err(|_| "Bad relay address.")?), None => (s, PORT) };
    if host.is_empty() { return Err("Write the relay server address first.".into()); }
    let address = (host, port).to_socket_addrs().ok().and_then(|mut a| a.find(|a| a.is_ipv4()))
        .ok_or("The relay server was not found.")?;
    Ok((host.into(), address))
}

fn ask(to: SocketAddr, message: &str) -> Result<String, String> {
    let s = UdpSocket::bind("0.0.0.0:0").map_err(|e| e.to_string())?;
    let _ = s.set_read_timeout(Some(Duration::from_millis(1500)));
    let mut buf = [0u8; 2048];
    for _ in 0..3 {
        s.send_to(message.as_bytes(), to).map_err(|e| e.to_string())?;
        if let Ok((n, from)) = s.recv_from(&mut buf) {
            if from == to { return Ok(String::from_utf8_lossy(&buf[..n]).into_owned()); }
        }
    }
    Err(no_answer(to))
}

/// Why nothing came back. A home-network address is the usual mistake: it cannot be reached from the internet.
fn no_answer(to: SocketAddr) -> String {
    match to.ip() {
        std::net::IpAddr::V4(ip) if ip.is_private() =>
            format!("No relay at {ip}. That is a home-network address: online play needs a relay on a public server."),
        _ => "The relay server does not answer. Is it running, with UDP 27950-28150 open?".into(),
    }
}

/// The address to connect to for a code, or None when no game has it.
pub fn join(server: &str, code: &str) -> Result<Option<String>, String> {
    let direct = crate::direct::decode(code);
    if server.trim().is_empty() { return Ok(direct); }
    // a relay code can look like a direct one by chance: the relay is asked first
    match (join_relay(server, code), direct) {
        (Ok(Some(found)), _) => Ok(Some(found)),
        (_, Some(direct)) => Ok(Some(direct)),
        (answer, None) => answer,
    }
}

fn join_relay(server: &str, code: &str) -> Result<Option<String>, String> {
    let (host, to) = relay(server)?;
    let answer = ask(to, &format!("WC1 JOIN {}", code.trim().to_uppercase()))?;
    Ok(answer.strip_prefix("WC1 AT ").and_then(|p| p.trim().parse::<u16>().ok()).map(|p| format!("{host}:{p}")))
}

pub fn list(server: &str) -> Result<Vec<Room>, String> {
    let (host, to) = relay(server)?;
    let answer = ask(to, &format!("WC1 LIST {}", " ".repeat(512)))?;
    Ok(answer.lines().skip(1).filter_map(|line| {
        let mut f = line.splitn(3, '\t');
        let port: u16 = f.next()?.parse().ok()?;
        let players = f.next()?.parse().ok()?;
        Some(Room { players, name: f.next()?.into(), address: format!("{host}:{port}") })
    }).collect())
}

/// The game of this computer, shared until this is dropped.
pub struct Host { stop: Arc<AtomicBool>, state: Arc<Mutex<(String, String)>> }

impl Drop for Host {
    fn drop(&mut self) { self.stop.store(true, Ordering::Relaxed); }
}

impl Host {
    pub fn start(server: String, name: String, public: bool) -> Host {
        let host = Host { stop: Arc::default(), state: Arc::default() };
        let (stop, state) = (host.stop.clone(), host.state.clone());
        thread::spawn(move || {
            if server.trim().is_empty() { return direct(&stop, &state); }
            if let Err(e) = bridge(&server, &name, public, &stop, &state) { state.lock().unwrap().1 = e; }
        });
        host
    }
    /// (code, error)
    pub fn state(&self) -> (String, String) { self.state.lock().unwrap().clone() }
}

/// No relay: the code carries this network's address.
fn direct(stop: &AtomicBool, state: &Mutex<(String, String)>) {
    match crate::direct::open(27960) {
        Ok(open) => {
            *state.lock().unwrap() = (open.code.clone(), open.note.clone());
            while !stop.load(Ordering::Relaxed) { thread::sleep(Duration::from_millis(300)); }
        }
        Err(e) => state.lock().unwrap().1 = e,
    }
}

fn frame(s: &UdpSocket, room: SocketAddr, token: &str, peer: u16, data: &[u8]) {
    let mut out = Vec::with_capacity(38 + data.len());
    out.extend_from_slice(b"WCH1");
    out.extend_from_slice(token.as_bytes());
    out.extend_from_slice(&peer.to_be_bytes());
    out.extend_from_slice(data);
    let _ = s.send_to(&out, room);
}

/// Every remote player gets an own local socket, so the game server sees separate players.
fn bridge(server: &str, name: &str, public: bool, stop: &Arc<AtomicBool>, state: &Mutex<(String, String)>) -> Result<(), String> {
    let (_, control) = relay(server)?;
    let s = Arc::new(UdpSocket::bind("0.0.0.0:0").map_err(|e| e.to_string())?);
    let _ = s.set_read_timeout(Some(Duration::from_millis(500)));
    let mut random = [0u8; 16];
    getrandom::getrandom(&mut random).map_err(|e| e.to_string())?;
    let token: String = random.iter().map(|b| format!("{b:02x}")).collect();
    let name: String = name.chars().filter(|c| !c.is_control() && *c != '\\').take(32).collect();
    let mut peers: HashMap<u16, (Arc<UdpSocket>, Arc<AtomicBool>)> = HashMap::new();
    let mut room: Option<SocketAddr> = None;
    let started = Instant::now();
    let mut next = Instant::now();
    let mut buf = [0u8; 32768];
    while !stop.load(Ordering::Relaxed) {
        if Instant::now() >= next {
            peers.retain(|_, p| p.1.load(Ordering::Relaxed)); // players who left
            let hello = format!("WC1 HOST {token} {} {} {name}", public as u8, peers.len() + 1);
            let _ = s.send_to(hello.as_bytes(), control);
            if let Some(r) = room { frame(&s, r, &token, 0, &[]); }
            else if started.elapsed() > Duration::from_secs(8) { state.lock().unwrap().1 = no_answer(control); }
            next = Instant::now() + if room.is_some() { Duration::from_secs(10) } else { Duration::from_millis(1500) };
        }
        let Ok((n, from)) = s.recv_from(&mut buf) else { continue };
        let data = &buf[..n];
        if from == control {
            let text = String::from_utf8_lossy(data);
            let mut parts = text.split_whitespace().skip(1);
            if let (Some("OK"), Some(code), Some(Ok(port))) = (parts.next(), parts.next(), parts.next().map(str::parse::<u16>)) {
                let first = room.is_none();
                let r = SocketAddr::new(control.ip(), port);
                room = Some(r);
                *state.lock().unwrap() = (code.into(), String::new());
                if first { frame(&s, r, &token, 0, &[]); }
            }
        } else if let (Some(r), true) = (room, Some(from) == room) {
            if n < 6 || &data[..4] != b"WCP1" { continue; }
            let id = u16::from_be_bytes([data[4], data[5]]);
            if peers.get(&id).is_none_or(|p| !p.1.load(Ordering::Relaxed)) {
                let Ok(local) = UdpSocket::bind("127.0.0.1:0") else { continue };
                let _ = local.set_read_timeout(Some(Duration::from_secs(1)));
                let (local, alive) = (Arc::new(local), Arc::new(AtomicBool::new(true)));
                peers.insert(id, (local.clone(), alive.clone()));
                let (out, stop, token) = (s.clone(), stop.clone(), token.clone());
                thread::spawn(move || {
                    let mut back = [0u8; 32768];
                    let mut heard = Instant::now();
                    while !stop.load(Ordering::Relaxed) && heard.elapsed() < Duration::from_secs(60) {
                        if let Ok((n, _)) = local.recv_from(&mut back) {
                            heard = Instant::now();
                            frame(&out, r, &token, id, &back[..n]);
                        }
                    }
                    alive.store(false, Ordering::Relaxed);
                });
            }
            let _ = peers[&id].0.send_to(&data[6..], GAME);
        }
    }
    Ok(())
}
