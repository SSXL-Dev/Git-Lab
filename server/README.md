# WolfCore relay

Online play by code (`XXXXX-XXXXX-XXXXX`) and the public server list. Run it on a computer with a public IP
address (a small Linux VPS is enough):

```sh
cargo build --release
./target/release/wolfcore-relay          # UDP 27950
```

Open UDP ports **27950-28150**. Then write the address of that machine in the app: Servers, Online, "Relay server".

The relay passes game packets and stores nothing. The traffic is not encrypted, like the game itself.
