package com.wolfcore.engine;

import android.os.Handler;
import android.os.Looper;

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.InterfaceAddress;
import java.net.NetworkInterface;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Enumeration;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * Finds RTCW servers on the local network (same Wi-Fi or hotspot) the way the game's own "local servers" does:
 * a "getinfo" packet is sent to the broadcast address and to every address of the subnet, servers answer with "infoResponse".
 */
final class ServerFinder {
    static final int[] PORTS = {27960, 27961, 27962, 27963};

    static final class Found {
        String address, host = "", map = "";
        int clients, max;
    }

    interface Listener { void onFound(Found f); void onDone(); }

    private ServerFinder() { }

    /** The IPv4 addresses of this phone (for "your address"), without loopback. */
    static List<String> localAddresses() {
        List<String> out = new ArrayList<>();
        try {
            for (Enumeration<NetworkInterface> e = NetworkInterface.getNetworkInterfaces(); e != null && e.hasMoreElements(); ) {
                NetworkInterface ni = e.nextElement();
                if (!ni.isUp() || ni.isLoopback()) continue;
                for (InterfaceAddress ia : ni.getInterfaceAddresses())
                    if (ia.getAddress() instanceof Inet4Address) out.add(ia.getAddress().getHostAddress());
            }
        } catch (Throwable ignored) { }
        return out;
    }

    static void scan(final Listener l) {
        final Handler ui = new Handler(Looper.getMainLooper());
        new Thread(() -> {
            Set<String> seen = new HashSet<>();
            DatagramSocket s = null;
            try {
                s = new DatagramSocket();
                s.setBroadcast(true);
                s.setSoTimeout(250);
                byte[] ask = "\u00ff\u00ff\u00ff\u00ffgetinfo wolfcore".getBytes(StandardCharsets.ISO_8859_1);
                List<InetAddress> targets = new ArrayList<>();
                targets.add(InetAddress.getByName("255.255.255.255"));
                for (Enumeration<NetworkInterface> e = NetworkInterface.getNetworkInterfaces(); e != null && e.hasMoreElements(); ) {
                    NetworkInterface ni = e.nextElement();
                    if (!ni.isUp() || ni.isLoopback()) continue;
                    for (InterfaceAddress ia : ni.getInterfaceAddresses()) {
                        if (!(ia.getAddress() instanceof Inet4Address)) continue;
                        if (ia.getBroadcast() != null) targets.add(ia.getBroadcast());
                        // some Wi-Fi and hotspot setups drop broadcasts: ask every address of the subnet as well
                        byte[] ip = ia.getAddress().getAddress();
                        int prefix = ia.getNetworkPrefixLength();
                        if (prefix < 24) prefix = 24;
                        if (prefix > 30) continue;
                        int base = ((ip[0] & 255) << 24) | ((ip[1] & 255) << 16) | ((ip[2] & 255) << 8) | (ip[3] & 255);
                        int mask = -1 << (32 - prefix);
                        int net = base & mask, count = 1 << (32 - prefix);
                        for (int h = 1; h < count - 1; h++) {
                            int a = net | h;
                            if (a == base) continue;
                            targets.add(InetAddress.getByAddress(new byte[]{(byte) (a >>> 24), (byte) (a >>> 16), (byte) (a >>> 8), (byte) a}));
                        }
                    }
                }
                for (InetAddress t : targets) {
                    boolean broadcast = t.getHostAddress().endsWith(".255");
                    for (int p : (broadcast ? PORTS : new int[]{PORTS[0], PORTS[1]})) {
                        try { s.send(new DatagramPacket(ask, ask.length, t, p)); } catch (Throwable ignored) { }
                    }
                }
                long end = System.currentTimeMillis() + 2500;
                byte[] buf = new byte[2048];
                while (System.currentTimeMillis() < end) {
                    DatagramPacket pk = new DatagramPacket(buf, buf.length);
                    try { s.receive(pk); } catch (java.net.SocketTimeoutException t) { continue; }
                    final Found f = parse(pk);
                    if (f != null && seen.add(f.address)) ui.post(() -> l.onFound(f));
                }
            } catch (Throwable ignored) {
            } finally {
                if (s != null) s.close();
                ui.post(l::onDone);
            }
        }, "wc-scan").start();
    }

    private static Found parse(DatagramPacket pk) {
        byte[] d = pk.getData();
        int n = pk.getLength();
        if (n < 20 || (d[0] & 255) != 255 || (d[1] & 255) != 255 || (d[2] & 255) != 255 || (d[3] & 255) != 255) return null;
        String s = new String(d, 4, n - 4, StandardCharsets.ISO_8859_1);
        if (!s.startsWith("infoResponse")) return null;
        int nl = s.indexOf('\n');
        if (nl < 0) return null;
        String[] kv = s.substring(nl + 1).split("\\\\");
        Map<String, String> m = new HashMap<>();
        for (int i = 1; i + 1 < kv.length; i += 2) m.put(kv[i].toLowerCase(java.util.Locale.US), kv[i + 1]);
        Found f = new Found();
        f.address = pk.getAddress().getHostAddress() + ":" + pk.getPort();
        f.host = m.containsKey("hostname") ? m.get("hostname") : "";
        f.map = m.containsKey("mapname") ? m.get("mapname") : "";
        f.clients = toInt(m.get("clients"));
        f.max = toInt(m.containsKey("sv_maxclients") ? m.get("sv_maxclients") : m.get("maxclients"));
        return f;
    }

    private static int toInt(String s) {
        try { return s == null ? 0 : Integer.parseInt(s.trim()); } catch (NumberFormatException e) { return 0; }
    }
}
