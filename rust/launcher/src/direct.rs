// Online play without any server: the invite code carries the host's public address, and the router is asked (UPnP)
// to open the game port. The same codes are made and read by the Android app (Direct.java).
use std::{io::{Read, Write}, net::{Ipv4Addr, SocketAddrV4, TcpStream, ToSocketAddrs, UdpSocket, SocketAddr}, time::Duration};

const ALPHABET: &[u8; 32] = b"ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

fn fnv(salt: u16, tag: u8, value: u64) -> u64 {
    let data = [&[tag][..], &salt.to_be_bytes(), &value.to_be_bytes()].concat();
    let h = data.iter().fold(0xcbf29ce484222325u64, |h, &b| (h ^ b as u64).wrapping_mul(0x100000001b3));
    h ^ (h >> 29)
}

/// 15 characters: an 11 bit random salt, then address, port and a check, mixed with the salt.
pub fn code(ip: Ipv4Addr, port: u16, salt: u16) -> String {
    let salt = salt & 0x7FF;
    let both = (u32::from(ip) as u64) << 16 | port as u64;
    let payload = (both << 16 | (fnv(salt, b'C', both) & 0xFFFF)) ^ fnv(salt, b'M', 0);
    let v = (salt as u128) << 64 | payload as u128;
    let mut s = String::new();
    for i in (0..15).rev() {
        s.push(ALPHABET[(v >> (5 * i)) as usize & 31] as char);
        if i == 10 || i == 5 { s.push('-'); }
    }
    s
}

/// "ip:port" of a direct code, or None when it is not one.
pub fn decode(code: &str) -> Option<String> {
    let (mut v, mut n) = (0u128, 0);
    for c in code.chars().filter(|&c| c != '-' && c != ' ') {
        let d = ALPHABET.iter().position(|&a| a as char == c.to_ascii_uppercase())?;
        v = v.checked_mul(32)? | d as u128;
        n += 1;
    }
    if n != 15 { return None; }
    let salt = (v >> 64) as u16 & 0x7FF;
    let plain = v as u64 ^ fnv(salt, b'M', 0);
    let both = plain >> 16;
    let port = both as u16;
    if plain & 0xFFFF != fnv(salt, b'C', both) & 0xFFFF || port == 0 { return None; }
    Some(format!("{}:{port}", Ipv4Addr::from((both >> 16) as u32)))
}

pub struct Open { pub code: String, pub note: String, port: u16, router: Option<Router> }

struct Router { control: String, service: String }

impl Drop for Open {
    /// Takes the port back from the router.
    fn drop(&mut self) {
        if let Some(r) = &self.router {
            let _ = r.soap("DeletePortMapping", &format!("<NewRemoteHost></NewRemoteHost><NewExternalPort>{}</NewExternalPort><NewProtocol>UDP</NewProtocol>", self.port));
        }
    }
}

pub fn open(port: u16) -> Result<Open, String> {
    let router = upnp(port);
    let router_ip = router.as_ref()
        .and_then(|r| r.soap("GetExternalIPAddress", ""))
        .and_then(|a| between(&a, "<NewExternalIPAddress>", "<")?.parse::<Ipv4Addr>().ok());
    let ip = stun().or(router_ip).filter(|&ip| is_public(ip)).ok_or("No internet address found. Check the connection.")?;
    let note = match (&router, router_ip) {
        (None, _) => format!("Router did not open the port: open UDP {port} yourself, or use a relay."),
        (_, Some(r)) if r == ip => "Port opened. Send the code to your friends.".into(),
        _ => "Your provider hides your address: friends may not reach you. Use a relay.".into(),
    };
    let mut salt = [0u8; 2];
    getrandom::getrandom(&mut salt).map_err(|e| e.to_string())?;
    Ok(Open { code: code(ip, port, u16::from_be_bytes(salt)), note, port, router })
}

fn is_public(ip: Ipv4Addr) -> bool {
    let [a, b, ..] = ip.octets();
    !(a == 0 || ip.is_private() || ip.is_loopback() || ip.is_link_local() || (a == 100 && (64..128).contains(&b)))
}

/// The address the internet sees, asked from a public STUN server (nothing else is sent to it).
fn stun() -> Option<Ipv4Addr> {
    ["stun.l.google.com:19302", "stun.cloudflare.com:3478"].iter().find_map(|server| {
        let to = server.to_socket_addrs().ok()?.find(SocketAddr::is_ipv4)?;
        let s = UdpSocket::bind("0.0.0.0:0").ok()?;
        s.set_read_timeout(Some(Duration::from_millis(1500))).ok()?;
        let mut q = [0u8; 20];
        getrandom::getrandom(&mut q[8..]).ok()?;
        q[1] = 1; // binding request, no attributes
        q[4..8].copy_from_slice(&[0x21, 0x12, 0xA4, 0x42]);
        s.send_to(&q, to).ok()?;
        let mut b = [0u8; 512];
        let (n, _) = s.recv_from(&mut b).ok()?;
        mapped_address(&b[..n])
    })
}

fn mapped_address(answer: &[u8]) -> Option<Ipv4Addr> {
    let mut i = 20;
    while i + 4 <= answer.len() {
        let kind = u16::from_be_bytes([answer[i], answer[i + 1]]);
        let len = u16::from_be_bytes([answer[i + 2], answer[i + 3]]) as usize;
        if (kind == 0x0020 || kind == 0x0001) && len >= 8 && i + 12 <= answer.len() && answer[i + 5] == 1 {
            let mut ip = [answer[i + 8], answer[i + 9], answer[i + 10], answer[i + 11]];
            if kind == 0x0020 { for (b, m) in ip.iter_mut().zip([0x21, 0x12, 0xA4, 0x42]) { *b ^= m; } }
            return Some(ip.into());
        }
        i += 4 + (len + 3) / 4 * 4;
    }
    None
}

fn between<'a>(text: &'a str, from: &str, to: &str) -> Option<&'a str> {
    let rest = &text[text.find(from)? + from.len()..];
    Some(&rest[..rest.find(to)?])
}

/// "http://host:port/path" as (host:port, path).
fn split_url(url: &str) -> Option<(String, String)> {
    let rest = url.strip_prefix("http://")?;
    let (host, path) = rest.split_once('/').unwrap_or((rest, ""));
    let host = if host.contains(':') { host.into() } else { format!("{host}:80") };
    Some((host, format!("/{path}")))
}

/// A plain request to the router in the home network; anything but "200" is an error.
fn http(host: &str, request: &str) -> Option<(String, Ipv4Addr)> {
    let address = host.to_socket_addrs().ok()?.find(SocketAddr::is_ipv4)?;
    let mut s = TcpStream::connect_timeout(&address, Duration::from_secs(2)).ok()?;
    s.set_read_timeout(Some(Duration::from_secs(3))).ok()?;
    let SocketAddr::V4(local): SocketAddr = s.local_addr().ok()? else { return None };
    s.write_all(request.as_bytes()).ok()?;
    let mut all = Vec::new();
    let _ = s.take(262144).read_to_end(&mut all); // a router that keeps the line open ends in the time limit
    let answer = String::from_utf8_lossy(&all).into_owned();
    answer.lines().next()?.contains(" 200").then(|| (answer, *SocketAddrV4::ip(&local)))
}

impl Router {
    fn soap(&self, action: &str, args: &str) -> Option<String> {
        let (host, path) = split_url(&self.control)?;
        let service = &self.service;
        let body = format!("<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" \
            s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:{action} xmlns:u=\"{service}\">{args}</u:{action}></s:Body></s:Envelope>");
        http(&host, &format!("POST {path} HTTP/1.0\r\nHost: {host}\r\nContent-Type: text/xml; charset=\"utf-8\"\r\n\
            SOAPAction: \"{service}#{action}\"\r\nContent-Length: {}\r\n\r\n{body}", body.len())).map(|a| a.0)
    }
}

/// Finds the router's control address and asks it to send the game port to this computer.
fn upnp(port: u16) -> Option<Router> {
    let s = UdpSocket::bind("0.0.0.0:0").ok()?;
    s.set_read_timeout(Some(Duration::from_secs(2))).ok()?;
    s.send_to(b"M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\n\
        ST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n", "239.255.255.250:1900").ok()?;
    let mut b = [0u8; 2048];
    let (n, _) = s.recv_from(&mut b).ok()?;
    let answer = String::from_utf8_lossy(&b[..n]).into_owned();
    let location = answer.lines().find_map(|l| {
        let (name, value) = l.split_once(':')?;
        name.eq_ignore_ascii_case("location").then(|| value.trim().to_string())
    })?;
    let (host, path) = split_url(&location)?;
    let (xml, local) = http(&host, &format!("GET {path} HTTP/1.0\r\nHost: {host}\r\n\r\n"))?;
    let at = xml.find("urn:schemas-upnp-org:service:WANIPConnection:").or_else(|| xml.find("urn:schemas-upnp-org:service:WANPPPConnection:"))?;
    let service = xml[at..].split('<').next()?.to_string();
    let control = between(&xml[at..], "<controlURL>", "</controlURL>")?.trim();
    let control = if control.starts_with("http://") { control.into() } else { format!("http://{host}/{}", control.trim_start_matches('/')) };
    let router = Router { control, service };
    let body = format!("<NewRemoteHost></NewRemoteHost><NewExternalPort>{port}</NewExternalPort><NewProtocol>UDP</NewProtocol>\
        <NewInternalPort>{port}</NewInternalPort><NewInternalClient>{local}</NewInternalClient><NewEnabled>1</NewEnabled>\
        <NewPortMappingDescription>WolfCore</NewPortMappingDescription>");
    // some routers only take "no end"
    router.soap("AddPortMapping", &format!("{body}<NewLeaseDuration>7200</NewLeaseDuration>"))
        .or_else(|| router.soap("AddPortMapping", &format!("{body}<NewLeaseDuration>0</NewLeaseDuration>")))?;
    Some(router)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn code_carries_the_address() {
        let c = code(Ipv4Addr::new(105, 101, 12, 7), 27960, 1234);
        assert_eq!(c.len(), 17);
        assert_eq!(decode(&c.to_lowercase()).as_deref(), Some("105.101.12.7:27960"));
        assert_eq!(decode("AAAAA-AAAAA-AAAAA"), None);
        assert_eq!(decode("hello"), None);
    }
}
