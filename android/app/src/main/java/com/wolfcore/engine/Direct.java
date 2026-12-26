package com.wolfcore.engine;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.math.BigInteger;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.URL;
import java.nio.charset.Charset;
import java.security.SecureRandom;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Online play without any server: the invite code carries the host's public address, and the router is asked (UPnP)
 * to open the game port. The same codes are made and read by the desktop launcher (direct.rs).
 */
final class Direct {
    private static final String ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    private static final Charset UTF = Charset.forName("UTF-8");

    private Direct() { }

    // ------------------------------------------------------------ the code
    private static long fnv(int salt, int tag, long value) {
        long h = 0xcbf29ce484222325L;
        byte[] data = new byte[11];
        data[0] = (byte) tag;
        data[1] = (byte) (salt >> 8);
        data[2] = (byte) salt;
        for (int i = 0; i < 8; i++) data[3 + i] = (byte) (value >>> (56 - 8 * i));
        for (byte b : data) h = (h ^ (b & 255)) * 0x100000001b3L;
        return h ^ (h >>> 29);
    }

    /** 15 characters: an 11 bit random salt, then address, port and a check, mixed with the salt. */
    static String code(byte[] ip, int port, int salt) {
        long address = 0;
        for (byte b : ip) address = address << 8 | (b & 255);
        long both = address << 16 | port;
        long payload = (both << 16 | (fnv(salt, 'C', both) & 0xFFFF)) ^ fnv(salt, 'M', 0);
        BigInteger v = BigInteger.valueOf(salt).shiftLeft(64).or(BigInteger.valueOf(payload).and(
                BigInteger.ONE.shiftLeft(64).subtract(BigInteger.ONE)));
        StringBuilder s = new StringBuilder();
        for (int i = 14; i >= 0; i--) {
            s.append(ALPHABET.charAt(v.shiftRight(5 * i).intValue() & 31));
            if (i == 10 || i == 5) s.append('-');
        }
        return s.toString();
    }

    /** "ip:port" of a direct code, or null when it is not one. */
    static String decode(String code) {
        BigInteger v = BigInteger.ZERO;
        int n = 0;
        for (char c : code.toUpperCase(java.util.Locale.US).toCharArray()) {
            if (c == '-' || c == ' ') continue;
            int d = ALPHABET.indexOf(c);
            if (d < 0) return null;
            v = v.shiftLeft(5).or(BigInteger.valueOf(d));
            n++;
        }
        if (n != 15) return null;
        int salt = v.shiftRight(64).intValue() & 0x7FF;
        long plain = v.longValue() ^ fnv(salt, 'M', 0);
        long both = plain >>> 16;
        if ((plain & 0xFFFF) != (fnv(salt, 'C', both) & 0xFFFF)) return null;
        long ip = both >>> 16;
        int port = (int) (both & 0xFFFF);
        if (port == 0) return null;
        return (ip >>> 24 & 255) + "." + (ip >>> 16 & 255) + "." + (ip >>> 8 & 255) + "." + (ip & 255) + ":" + port;
    }

    // ------------------------------------------------------------ opening the way in
    static final class Open {
        String code, note;
        private String control, service;
        private int port;

        /** Takes the port back from the router (blocks: call from a worker thread). */
        void close() {
            if (control == null) return;
            try {
                soap(control, service, "DeletePortMapping", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + port
                        + "</NewExternalPort><NewProtocol>UDP</NewProtocol>");
            } catch (Exception ignored) { }
        }
    }

    static Open open(int port) throws Exception {
        Open o = new Open();
        o.port = port;
        String routerIp = null;
        try {
            upnp(o);
            Matcher m = Pattern.compile("<NewExternalIPAddress>([0-9.]+)<").matcher(soap(o.control, o.service, "GetExternalIPAddress", ""));
            if (m.find()) routerIp = m.group(1);
        } catch (Exception e) { o.control = null; }
        String seen = stun();
        String ip = seen != null ? seen : routerIp;
        if (ip == null || !isPublic(ip)) throw new Exception("No internet address found. Check the connection.");
        if (o.control == null) o.note = "Router did not open the port: open UDP " + port + " yourself, or use a relay.";
        else if (routerIp == null || !routerIp.equals(ip)) o.note = "Your provider hides your address: friends may not reach you. Use a relay.";
        else o.note = "Port opened. Send the code to your friends.";
        o.code = code(InetAddress.getByName(ip).getAddress(), port, new SecureRandom().nextInt(2048));
        return o;
    }

    private static boolean isPublic(String ip) {
        String[] p = ip.split("\\.");
        if (p.length != 4) return false;
        int a = Integer.parseInt(p[0]), b = Integer.parseInt(p[1]);
        return !(a == 0 || a == 10 || a == 127 || a == 192 && b == 168 || a == 172 && b >= 16 && b < 32
                || a == 169 && b == 254 || a == 100 && b >= 64 && b < 128);
    }

    /** The address the internet sees, asked from a public STUN server (nothing else is sent to it). */
    private static String stun() {
        String[] servers = {"stun.l.google.com:19302", "stun.cloudflare.com:3478"};
        for (String server : servers) {
            try (DatagramSocket s = new DatagramSocket()) {
                String[] h = server.split(":");
                byte[] q = new byte[20];
                new SecureRandom().nextBytes(q);
                q[0] = 0; q[1] = 1; q[2] = 0; q[3] = 0;                        // binding request, no attributes
                q[4] = 0x21; q[5] = 0x12; q[6] = (byte) 0xA4; q[7] = 0x42;
                s.setSoTimeout(1500);
                s.send(new DatagramPacket(q, q.length, InetAddress.getByName(h[0]), Integer.parseInt(h[1])));
                byte[] in = new byte[512];
                DatagramPacket p = new DatagramPacket(in, in.length);
                s.receive(p);
                for (int i = 20; i + 4 <= p.getLength(); ) {
                    int type = (in[i] & 255) << 8 | (in[i + 1] & 255), len = (in[i + 2] & 255) << 8 | (in[i + 3] & 255);
                    if ((type == 0x0020 || type == 0x0001) && len >= 8 && in[i + 5] == 1) {
                        byte[] ip = new byte[4];
                        for (int k = 0; k < 4; k++) ip[k] = (byte) (in[i + 8 + k] ^ (type == 0x0020 ? q[4 + k] : 0));
                        return InetAddress.getByAddress(ip).getHostAddress();
                    }
                    i += 4 + (len + 3 & ~3);
                }
            } catch (Exception ignored) { }
        }
        return null;
    }

    /** Finds the router's control address and asks it to send the game port to this phone. */
    private static void upnp(Open o) throws Exception {
        String location = null;
        try (DatagramSocket s = new DatagramSocket()) {
            s.setSoTimeout(2000);
            byte[] q = ("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\n"
                    + "ST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n").getBytes(UTF);
            s.send(new DatagramPacket(q, q.length, new InetSocketAddress("239.255.255.250", 1900)));
            byte[] in = new byte[2048];
            DatagramPacket p = new DatagramPacket(in, in.length);
            s.receive(p);
            Matcher m = Pattern.compile("(?im)^location:\\s*(\\S+)").matcher(new String(in, 0, p.getLength(), UTF));
            if (m.find()) location = m.group(1);
        }
        URL url = new URL(location);
        String xml = http(url, "GET " + url.getFile() + " HTTP/1.0\r\nHost: " + url.getAuthority() + "\r\n\r\n");
        Matcher m = Pattern.compile("<serviceType>(urn:schemas-upnp-org:service:WAN(?:IP|PPP)Connection:\\d)</serviceType>"
                + "[\\s\\S]*?<controlURL>([^<]+)</controlURL>").matcher(xml);
        if (!m.find()) throw new Exception("no port mapping on this router");
        o.service = m.group(1);
        o.control = new URL(url, m.group(2).trim()).toString();
        String local;
        try (Socket s = new Socket()) {
            s.connect(new InetSocketAddress(url.getHost(), url.getPort()), 2000);
            local = s.getLocalAddress().getHostAddress();
        }
        String body = "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + o.port + "</NewExternalPort><NewProtocol>UDP</NewProtocol>"
                + "<NewInternalPort>" + o.port + "</NewInternalPort><NewInternalClient>" + local + "</NewInternalClient>"
                + "<NewEnabled>1</NewEnabled><NewPortMappingDescription>WolfCore</NewPortMappingDescription>";
        try {
            soap(o.control, o.service, "AddPortMapping", body + "<NewLeaseDuration>7200</NewLeaseDuration>");
        } catch (Exception e) {                                   // some routers only take "no end"
            soap(o.control, o.service, "AddPortMapping", body + "<NewLeaseDuration>0</NewLeaseDuration>");
        }
    }

    private static String soap(String control, String service, String action, String args) throws Exception {
        URL url = new URL(control);
        String body = "<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                + "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + action + " xmlns:u=\"" + service
                + "\">" + args + "</u:" + action + "></s:Body></s:Envelope>";
        return http(url, "POST " + url.getFile() + " HTTP/1.0\r\nHost: " + url.getAuthority()
                + "\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + service + "#" + action
                + "\"\r\nContent-Length: " + body.getBytes(UTF).length + "\r\n\r\n" + body);
    }

    /** A plain request to the router in the home network; anything but "200" is an error. */
    private static String http(URL url, String request) throws Exception {
        try (Socket s = new Socket()) {
            s.connect(new InetSocketAddress(url.getHost(), url.getPort() < 0 ? 80 : url.getPort()), 2000);
            s.setSoTimeout(3000);
            OutputStream out = s.getOutputStream();
            out.write(request.getBytes(UTF));
            out.flush();
            InputStream in = s.getInputStream();
            ByteArrayOutputStream all = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            try {
                while (all.size() < 262144 && (n = in.read(buf)) > 0) all.write(buf, 0, n);
            } catch (java.net.SocketTimeoutException ignored) { }          // router that keeps the line open
            String answer = new String(all.toByteArray(), UTF);
            if (!answer.startsWith("HTTP/") || !answer.split("\r\n", 2)[0].contains(" 200")) throw new Exception("router said no");
            return answer;
        }
    }
}
