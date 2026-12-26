# WolfCore relay

Online play by code (`XXXXX-XXXXX-XXXXX`) and the public server list. Run it on a computer with a public IP
address (a small Linux VPS is enough):

```sh
cargo build --release
./target/release/wolfcore-relay          # UDP 27950
```

Open UDP ports **27950-28150**. Then write the address of that machine in the app: Servers, Online, "Relay server".

The relay passes game packets and stores nothing. The traffic is not encrypted, like the game itself.

## Why does the app say the relay does not answer?

- There is no public WolfCore relay: someone has to run one.
- An address like `192.168.1.10` is inside your home network. It works only for players on the same Wi-Fi,
  while `wolfcore-relay` is running on that computer and its firewall allows UDP 27950-28150.
- Without a server: players who share a virtual private network (Tailscale, ZeroTier) can use Host and Join
  in **Local** mode with the address that network gives.

## Playing without a relay

With the relay field empty, "Create code" puts your public address into the code (it is visible to whoever has
the code) and asks your router to open UDP 27960 (UPnP). This fails when the provider shares one address between
many homes (usual on mobile data): use a relay then.
