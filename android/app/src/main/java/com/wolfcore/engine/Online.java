package com.wolfcore.engine;

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * Online play through a WolfCore relay (see server/ in the project): join by code, the public list, and hosting.
 * All calls except host()/stop() block: use them from a worker thread.
 */
final class Online {
    static final int PORT = 27950, GAME_PORT = 27960;
    private static final java.nio.charset.Charset UTF = StandardCharsets.UTF_8;

    static final class Room { String name = "", address = ""; int players; }

    /** State of the game this phone shares: the code is empty until the relay answered. */
    static volatile String code = "", error = "", note = "";
    private static volatile DatagramSocket hosting;

    private Online() { }

    /** "host" or "host:port" of the relay. */
    private static InetSocketAddress relay(String s) throws Exception {
        String h = s.trim();
        int port = PORT, i = h.lastIndexOf(':');
        if (i > 0) { port = Integer.parseInt(h.substring(i + 1)); h = h.substring(0, i); }
        if (h.isEmpty()) throw new Exception("no relay server");
        try {
            return new InetSocketAddress(InetAddress.getByName(h), port);
        } catch (java.net.UnknownHostException e) { throw new Exception("The relay server was not found."); }
    }

    private static String ask(String server, String msg) throws Exception {
        InetSocketAddress to = relay(server);
        try (DatagramSocket s = new DatagramSocket()) {
            s.setSoTimeout(1500);
            byte[] out = msg.getBytes(UTF), in = new byte[2048];
            for (int attempt = 0; attempt < 3; attempt++) {
                s.send(new DatagramPacket(out, out.length, to));
                try {
                    DatagramPacket p = new DatagramPacket(in, in.length);
                    s.receive(p);
                    return new String(in, 0, p.getLength(), UTF);
                } catch (java.net.SocketTimeoutException ignored) { }
            }
        }
        throw new Exception(noAnswer(to));
    }

    /** Why nothing came back. A home-network address is the usual mistake: it cannot be reached from the internet. */
    private static String noAnswer(InetSocketAddress to) {
        InetAddress ip = to.getAddress();
        if (ip.isSiteLocalAddress())
            return "No relay at " + ip.getHostAddress() + ". That is a home-network address: online play needs a relay on a public server.";
        return "The relay server does not answer. Is it running, with UDP 27950-28150 open?";
    }

    /** The address to "connect" to for a code, or null when no game has this code. */
    static String join(String server, String code) throws Exception {
        String direct = Direct.decode(code);
        if (server.trim().isEmpty()) return direct;
        if (direct != null) {                    // a relay code can look like a direct one by chance: relay first
            try { String found = joinRelay(server, code); return found != null ? found : direct; }
            catch (Exception e) { return direct; }
        }
        return joinRelay(server, code);
    }

    private static String joinRelay(String server, String code) throws Exception {
        String a = ask(server, "WC1 JOIN " + code.trim().toUpperCase(java.util.Locale.US));
        if (!a.startsWith("WC1 AT ")) return null;
        return hostOf(server) + ":" + Integer.parseInt(a.substring(7).trim());
    }

    private static String hostOf(String server) {
        String h = server.trim();
        int i = h.lastIndexOf(':');
        return i > 0 ? h.substring(0, i) : h;
    }

    static List<Room> list(String server) throws Exception {
        char[] pad = new char[512];
        Arrays.fill(pad, ' ');
        String[] lines = ask(server, "WC1 LIST " + new String(pad)).split("\n");
        List<Room> out = new ArrayList<>();
        for (int i = 1; i < lines.length; i++) {
            String[] f = lines[i].split("\t", 3);
            if (f.length < 3) continue;
            try {
                Room r = new Room();
                r.address = hostOf(server) + ":" + Integer.parseInt(f[0]);
                r.players = Integer.parseInt(f[1]);
                r.name = f[2];
                out.add(r);
            } catch (NumberFormatException ignored) { }
        }
        return out;
    }

    static boolean isHosting() { return hosting != null; }

    static synchronized void stop() {
        if (hosting != null) hosting.close();
        hosting = null;
        code = "";
        note = "";
    }

    /** Shares the game running on this phone. */
    static synchronized void host(final String server, final String name, final boolean isPublic) {
        stop();
        error = "";
        try {
            final DatagramSocket s = new DatagramSocket();
            hosting = s;
            if (server.trim().isEmpty()) new Thread(() -> direct(s), "wc-direct").start();
            else new Thread(() -> bridge(s, server, name, isPublic), "wc-online").start();
        } catch (Exception e) { error = String.valueOf(e.getMessage()); }
    }

    /** No relay: the code carries this network's address. "s" only marks that the game is still shared. */
    private static void direct(DatagramSocket s) {
        try {
            Direct.Open open = Direct.open(GAME_PORT);
            synchronized (Online.class) {
                if (!s.isClosed()) { note = open.note; code = open.code; }
            }
            while (!s.isClosed()) Thread.sleep(500);
            open.close();
        } catch (Exception e) {
            if (!s.isClosed()) error = String.valueOf(e.getMessage());
        }
    }

    /** Every remote player gets an own local socket, so the game server sees separate players. */
    private static void bridge(final DatagramSocket s, String server, String name, boolean isPublic) {
        final Map<Integer, DatagramSocket> peers = new HashMap<>();
        try {
            final InetSocketAddress control = relay(server);
            final InetAddress local = InetAddress.getByName("127.0.0.1");
            byte[] random = new byte[16];
            new SecureRandom().nextBytes(random);
            StringBuilder t = new StringBuilder();
            for (byte b : random) t.append(String.format(java.util.Locale.US, "%02x", b & 255));
            final byte[] token = t.toString().getBytes(UTF);
            InetSocketAddress room = null;
            long next = 0, asked = 0;
            byte[] buf = new byte[32768];
            s.setSoTimeout(500);
            while (!s.isClosed()) {
                long now = System.currentTimeMillis();
                if (now >= next) {
                    byte[] m = ("WC1 HOST " + t + " " + (isPublic ? 1 : 0) + " " + (peers.size() + 1) + " " + name).getBytes(UTF);
                    s.send(new DatagramPacket(m, m.length, control));
                    if (room != null) frame(s, room, token, 0, new byte[0], 0);
                    if (asked == 0) asked = now;
                    if (code.isEmpty() && now - asked > 8000) error = noAnswer(control);
                    next = now + (room == null ? 1500 : 10000);
                }
                DatagramPacket p = new DatagramPacket(buf, buf.length);
                try { s.receive(p); } catch (java.net.SocketTimeoutException e) { continue; }
                int n = p.getLength();
                if (n >= 6 && buf[0] == 'W' && buf[1] == 'C' && buf[2] == 'P' && buf[3] == '1') {
                    if (room == null) continue;
                    final int id = ((buf[4] & 255) << 8) | (buf[5] & 255);
                    DatagramSocket peer = peers.get(id);
                    if (peer == null || peer.isClosed()) {
                        peer = new DatagramSocket();
                        peer.setSoTimeout(60000);           // a player who left frees the socket
                        peers.put(id, peer);
                        final DatagramSocket ps = peer;
                        final InetSocketAddress to = room;
                        new Thread(() -> {
                            byte[] in = new byte[32768];
                            try {
                                while (!s.isClosed()) {
                                    DatagramPacket r = new DatagramPacket(in, in.length);
                                    ps.receive(r);
                                    frame(s, to, token, id, in, r.getLength());
                                }
                            } catch (Exception ignored) {
                            } finally { ps.close(); }
                        }, "wc-peer").start();
                    }
                    peer.send(new DatagramPacket(buf, 6, n - 6, local, GAME_PORT));
                } else {
                    String[] a = new String(buf, 0, n, UTF).split(" ");
                    if (a.length == 4 && "OK".equals(a[1]) && p.getAddress().equals(control.getAddress())) {
                        boolean first = room == null;
                        room = new InetSocketAddress(control.getAddress(), Integer.parseInt(a[3].trim()));
                        code = a[2];
                        error = "";
                        if (first) frame(s, room, token, 0, new byte[0], 0);
                    }
                }
            }
        } catch (Exception e) {
            if (!s.isClosed()) error = String.valueOf(e.getMessage());
        } finally {
            for (DatagramSocket p : peers.values()) p.close();
        }
    }

    private static void frame(DatagramSocket s, InetSocketAddress room, byte[] token, int id, byte[] data, int n)
            throws java.io.IOException {
        byte[] out = new byte[38 + n];
        out[0] = 'W'; out[1] = 'C'; out[2] = 'H'; out[3] = '1';
        System.arraycopy(token, 0, out, 4, 32);
        out[36] = (byte) (id >> 8);
        out[37] = (byte) id;
        System.arraycopy(data, 0, out, 38, n);
        s.send(new DatagramPacket(out, out.length, room));
    }
}
