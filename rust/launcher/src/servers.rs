// Finds RTCW servers on the local network, the same way as the Android app (ServerFinder.java).
// A "getinfo" packet goes to the broadcast address and to every address of the /24; servers answer "infoResponse".
use std::{collections::HashSet, net::{Ipv4Addr, SocketAddr, UdpSocket}, time::{Duration, Instant}};

const PORTS: [u16; 4] = [27960, 27961, 27962, 27963];
const ASK: &[u8] = b"\xff\xff\xff\xffgetinfo wolfcore";

#[derive(Debug, PartialEq)]
pub struct Found { pub address: String, pub host: String, pub map: String, pub clients: u32, pub max: u32 }

pub fn parse(data: &[u8], from: SocketAddr) -> Option<Found> {
    let body = data.strip_prefix(b"\xff\xff\xff\xffinfoResponse")?;
    let text = String::from_utf8_lossy(body);
    let kv: Vec<&str> = text.split_once('\n')?.1.split('\\').collect();
    let get = |key: &str| kv.iter().skip(1).step_by(2).zip(kv.iter().skip(2).step_by(2))
        .find(|(k, _)| k.eq_ignore_ascii_case(key)).map(|(_, v)| v.trim().to_string()).unwrap_or_default();
    let num = |key: &str| get(key).parse().unwrap_or(0);
    Some(Found { address: from.to_string(), host: get("hostname"), map: get("mapname"), clients: num("clients"), max: num("sv_maxclients") })
}

/// What the player typed, made safe to hand to the engine.
pub fn clean_address(raw: &str) -> String {
    raw.chars().filter(|c| c.is_ascii_alphanumeric() || ".:_-[]".contains(*c)).collect()
}

/// The address of this computer on its network (no packet is sent to find it).
pub fn local_address() -> Option<Ipv4Addr> {
    let s = UdpSocket::bind("0.0.0.0:0").ok()?;
    s.connect("192.0.2.1:9").ok()?;
    match s.local_addr().ok()? { SocketAddr::V4(a) if !a.ip().is_loopback() => Some(*a.ip()), _ => None }
}

/// Asks the network and waits for the answers. Run it on its own thread.
pub fn scan() -> Vec<Found> {
    let mut found = Vec::new();
    let Ok(socket) = UdpSocket::bind("0.0.0.0:0") else { return found };
    let _ = socket.set_broadcast(true);
    let _ = socket.set_read_timeout(Some(Duration::from_millis(250)));
    for port in PORTS { let _ = socket.send_to(ASK, (Ipv4Addr::BROADCAST, port)); }
    if let Some(me) = local_address() {
        let [a, b, c, _] = me.octets();
        for last in 1..255 {
            for port in &PORTS[..2] { let _ = socket.send_to(ASK, (Ipv4Addr::new(a, b, c, last), *port)); }
        }
    }
    let mut seen = HashSet::new();
    let end = Instant::now() + Duration::from_millis(2500);
    let mut buf = [0u8; 2048];
    while Instant::now() < end {
        // Windows reports unreachable ports as errors here, so an error does not end the search
        let Ok((n, from)) = socket.recv_from(&mut buf) else { continue };
        if let Some(f) = parse(&buf[..n], from) {
            if seen.insert(f.address.clone()) { found.push(f); }
        }
    }
    found
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn reads_a_reply() {
        let data = b"\xff\xff\xff\xffinfoResponse\n\\hostname\\Home\\mapname\\mp_beach\\clients\\2\\sv_maxclients\\16";
        let f = parse(data, "10.0.0.5:27960".parse().unwrap()).unwrap();
        assert_eq!((f.host.as_str(), f.map.as_str(), f.clients, f.max), ("Home", "mp_beach", 2, 16));
        assert!(parse(b"junk", "10.0.0.5:27960".parse().unwrap()).is_none());
    }

    #[test]
    fn address_cannot_carry_commands() {
        assert_eq!(clean_address(" 10.0.0.5:27960 "), "10.0.0.5:27960");
        assert_eq!(clean_address("host;quit +set"), "hostquitset");
    }
}
