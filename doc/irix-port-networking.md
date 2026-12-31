# Testing network games with IRIX

How to test a multiplayer game of Red Alert (`rasdl`) and Tiberian Dawn (`tdsdl`) in three set-ups:

| Set-up | Connection | Needs |
|---|---|---|
| [A: PC and IRIX in the iris emulator](#a-pc-and-iris-emulator) | virtual Ethernet on the PC | Linux PC |
| [B: PC and a real O2](#b-pc-and-o2) | the local network | O2 and PC in one subnet |
| [C: iris emulator and a real O2](#c-iris-emulator-and-o2) | the local network, through a relay on the PC | both of the above |

Start with A: it finds most faults and needs no SGI machine. The steps in the game are the same everywhere, see [The test](#the-test). What was tested so far is in [Results](#results).

## How the games find each other

- Both games use UDP, port **1234**, on all machines. There is no server: the players send each other their packets directly.
- The lobby finds other players and games by broadcast to 255.255.255.255. All machines must therefore be in **one subnet**; a router does not pass the broadcasts on.
- A player is known by the source address of the packets. NAT that changes the source port or shares one address among more players does not work. This rules out the NAT of the iris emulator.
- Only one game can run per IP address, because the port is taken.
- The packets have the same (little-endian) format on all machines, so IRIX and x86 play together.
- All machines calculate the whole game themselves and compare checksums. A difference ends the game with a message that the games are **out of sync**. This message, or a crash of one side only, is what the test looks for.

## Preparation

1. **Build the same version of the source for both sides.** Different versions may calculate differently.

   ```sh
   # PC
   cmake -Bbuild && cmake --build build -j8
   # IRIX; the comment in cmake/toolchains/irix-n32.cmake explains the toolchain and the libraries
   cmake -Bbuild.irix -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/irix-n32.cmake \
         -DCMAKE_BUILD_TYPE=Release -DHAL_BACKEND=sdl3 -DCMAKE_PREFIX_PATH=$PWD/build.sdl3-irix
   cmake --build build.irix -j8
   ```

   Tiberian Dawn with the data of the DOS version needs `-DLORES=ON` in both builds (use other directories, e.g. `build.lores` and `build.irix-lores`).

2. **Make a directory for each player** with the program and the same game data. Links to the data are fine.
   - Red Alert: `REDALERT.MIX`, `EXPAND.MIX`, `EXPAND2.MIX` and `MAIN.MIX` (or `MAIN1.MIX`)
   - Tiberian Dawn: all `.MIX` files of the installation

3. **Give the players different names**, or the lobby refuses the second one. In `REDALERT.INI` or `CONQUER.INI` in the directory of the program:

   ```ini
   [Intro]
   PlayIntro=no

   [MultiPlayer]
   Handle=O2
   Color=1
   ```

   The name can also be changed in the lobby.

4. **Copy the files to IRIX.** `scp` works for the programs; new versions of OpenSSH need the old protocol: `scp -O build.irix/RA/rasdl <o2>:/usr/tmp/cnc/ra/`. For the data (`MAIN1.MIX` has 434 MB) `ttcp` is faster:

   ```sh
   # on IRIX, first
   cd /usr/tmp/cnc/ra; /usr/etc/ttcp -r -p5010 > MAIN1.MIX
   # on the PC, a few seconds later
   nc -N <address of the IRIX machine> 5010 < MAIN1.MIX
   stat -Lc %s MAIN1.MIX; cksum < MAIN1.MIX
   # on IRIX again: ttcp writes its statistics to the end of the file; cut it to the size on the PC and compare
   perl -e 'truncate("MAIN1.MIX", <size>)'; cksum < MAIN1.MIX
   ```

   The file is empty if the PC sent before `ttcp` listened.

5. **Log in on the screen of the IRIX machine.** Before that, X programs cannot connect to the display. With somebody logged in, a game can also be started from a remote shell: `env DISPLAY=:0 ./rasdl`.

## The test

The same for all set-ups. "Host" is the player who makes the game.

**Red Alert**

1. Both: *Multiplayer Game*, *Network*. Each player must appear in the list of players of the other one within a few seconds.
2. Host: *New*. The other player sees "*name*'s Game" in the list of games and gets a message.
3. Other player: select the game, *Join*. The host now sees both names.
4. Host: set *AI Players* to 1 or 2 (computer players keep the game busy without anybody doing something), *OK*.

**Tiberian Dawn**

1. Both: *Multiplayer Game*, *Network*.
2. Host: *New*. Other player: choose the side (GDI or Nod), select the game, *Join*.
3. Host: switch *AI Players* on, *OK*.

**In the game**, on both sides:

1. Click on the construction vehicle and click again to unfold it. If the pointer shows that this is not possible, move the units next to it away.
2. Build a power plant, a refinery and barracks; train some infantry.
3. Send units across the map, into the base of a computer player and to the other player.
4. Play at least 5 to 10 minutes.

**Passed** if

- nobody gets a message about a lost connection or about games out of sync,
- both sides show the same: compare the table of kills (in TD in the place of the radar; both players must see the same numbers), and look at one place of the map where both have units,
- the game keeps its speed. The slowest machine sets the speed for all.

**Lost connection:** end the program of one player (`kill`). The other one shows "Reconnecting to *name*" with a countdown (30 seconds in Red Alert, 50 in Tiberian Dawn), then "Connection to *name* lost!" and goes on with the computer in the place of the player.

Repeat the test with the other machine as the host. The host sends the settings and the random seed, so the two directions use different code.

`-SEED<n>` on the command line of the host fixes the random seed. Use it to repeat a game that went wrong.

## A: PC and iris emulator

The hub [scripts/irix-net-hub.py](../scripts/irix-net-hub.py) makes a private network on the PC and joins the Ethernet of the emulator with it. It needs Linux and Python 3, but no root and no changes of the PC's network. The version of iris must have the network backend `stream:tcp` (see `NETWORKING.md` of iris).

| | Address |
|---|---|
| PC (in the private network) | 192.168.0.1 |
| IRIX | 192.168.0.2, netmask 255.255.255.0, default route 192.168.0.1 |

These are the addresses of the emulator's own NAT, so an IRIX that was set up for it needs no change. The hub answers no DHCP; IRIX needs a fixed address. `--address` chooses another one for the PC.

1. Start the hub and leave it running:

   ```sh
   scripts/irix-net-hub.py
   ```

   If it reports that it cannot make a private network: Ubuntu 23.10 and newer do not let ordinary programs do that. Allow it until the next start of the PC with `sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0`.

2. In the configuration of iris, connect the Ethernet to the hub:

   ```toml
   [[devices]]
   type = "net"
   at = "ethernet"
   backend = "stream:tcp:127.0.0.1:7000"
   ```

   `[nfs]` and `[[port_forward]]` do not work with this backend. Remove them, and copy files as below.

3. Start the emulator as usual. The hub prints "machine connected". Programs of the PC that shall reach IRIX must run in the private network. Make a function for it, and check the connection when IRIX is up:

   ```sh
   innet() { nsenter -t $(cat /tmp/irix-net-hub.pid) -U -n --preserve-credentials "$@"; }
   innet ping 192.168.0.2
   innet telnet 192.168.0.2
   ```

4. Copy the game to IRIX with `ttcp` (see [Preparation](#preparation)), on the PC with `innet nc -N 192.168.0.2 5010 < file`.

5. Log in on the screen of IRIX and start the game there. Start the game on the PC in the private network:

   ```sh
   cd <directory of the PC's player>; innet ./rasdl
   ```

6. [The test](#the-test).

7. Shut IRIX down with `/etc/shutdown -y -g0 -p` and wait until iris ends by itself; the file system of the disk image may be damaged otherwise. End the hub with Ctrl-C.

The emulator tells nothing about the speed on a real machine.

If parts of an enlarged window (`-SCALE2`) show every second line of another part of the picture, start the game with `HAL_VIDEO=gl` in the environment. This happens only in the emulated Indy with `HAL_VIDEO=surface`, which the game may choose by itself; a real O2 draws the same window correctly. The branch `vdma-fixes` of [kulichbulich/iris_kulich](https://github.com/kulichbulich/iris_kulich) has a fix for the emulator.

## B: PC and O2

1. Both machines must be in one subnet: compare `ip -4 addr` on the PC with `/usr/etc/ifconfig ec0` on the O2. Use a cable on the PC if possible; some wireless access points drop broadcasts.
2. A firewall on the PC must let UDP port 1234 in, for example with ufw: `sudo ufw allow from 192.168.1.0/24 to any port 1234 proto udp` (with your subnet).
3. Nothing else on the PC may use the port: stop the hub if it runs with `--lan`.
4. Copy the game to a directory of its own on the O2, e.g. `/usr/tmp/cnc`, and log in on its screen.
5. Start `./rasdl` on both machines. Then [the test](#the-test).
6. Clean up: end the game on the O2 and remove the directory.

On a PC with more than one network, the broadcast goes only to the network of the default route. If the O2 is in another one, the O2 sees no games of the PC.

If the players do not see each other, look at the packets on the PC. `sudo tcpdump -n udp port 1234` must show packets from both addresses as soon as both are in the network menu.

## C: iris emulator and O2

The emulated machine stays in the private network of set-up A, and the hub carries the packets of the game to the real network and back:

```
IRIX in iris 192.168.0.2  --  hub on the PC 192.168.1.10  --  O2 192.168.1.20
```

For the O2 the emulated machine has the address of the PC. Therefore only **one** emulated machine can take part, and no game can run on the PC itself at the same time.

1. The network and the firewall are as in B.
2. Start the hub with the relay. `-v` prints every packet of the game:

   ```sh
   scripts/irix-net-hub.py --lan -v
   ```

   For a PC with more than one network, add the broadcast address of the O2's network, e.g. `--broadcast 192.168.1.255`.
3. Start iris, copy the game and log in as in A. IRIX must have the default route 192.168.0.1 (`/usr/etc/netstat -rn`).
4. Copy the game to the O2 and log in as in B.
5. Start the game on both and open the network menu. The hub prints `-> all` for the broadcasts of the emulated machine and `<-` with the address of the O2 for its answers.
6. [The test](#the-test).
7. Clean up as in A and B.

To change between A and C, end the hub and start it with or without `--lan`. The emulator can go on running, it connects again by itself.

## Results

2026-12-31. O2: R5000 200 MHz, IRIX 6.5.22, 100 Mbit/s Ethernet, 8-bit desktop. Emulator: Indy, R4400, IRIX 6.5.22. PC: Linux x86-64, SDL2. Tiberian Dawn in 320x200 with the data of the DOS version. Two players, in most games also two computer players. All games stayed in step until they were ended.

| Set-up | Game | Host | Minutes |
|---|---|---|---|
| A: PC and emulator | Red Alert | IRIX | 17 |
| | Red Alert | PC | 4 |
| | Tiberian Dawn | PC | 7 |
| | Tiberian Dawn | IRIX | 6 |
| B: PC and O2 | Red Alert | PC | 6 |
| | Tiberian Dawn | O2 | 4 |
| C: emulator and O2 | Red Alert | O2 | 4 |
| | Tiberian Dawn | emulator | 6 |

The loss of a player was tried in A and C: the other side counted down and went on with the computer in its place. On the O2, Red Alert needed 33 to 39 % of the processor in such a game and Tiberian Dawn 28 %.

Not tried: more than two players, two real SGI machines, Tiberian Dawn in 640x400, wireless networks, other platforms.

## Without playing by hand

**Without IRIX.** The `null` backend plays a script without a display and can connect two processes over the loopback interface, also an x86 and a big-endian MIPS one (under qemu). This finds errors in the byte order and in the calculation faster than a real machine. See "Null backend" in [CLAUDE.md](../CLAUDE.md) and `HAL_NET` in [hal/null/null_net.c](../hal/null/null_net.c).

**Remote control of the real games.** A small program with the XTest extension (`XTestFakeMotionEvent`, `XTestFakeButtonEvent`, `XTestFakeKeyEvent`) can click in the game on IRIX and on the PC; `/usr/bin/X11/xwininfo -name 'Red Alert'` gives the position of the window (`'Command & Conquer'` for TD), and `xwd -name 'Red Alert'` a picture of it. The menu buttons are at these positions of the picture:

| | Red Alert (640x400) | Tiberian Dawn (320x200) |
|---|---|---|
| Multiplayer Game | 320, 279 | 160, 84 |
| Network | 322, 276 | 160, 56 |
| New | 532, 373 | 256, 139 |
| first game in the list | 40, 91 | 50, 69 |
| Join | 105, 373 | 65, 139 |
| OK (host) | 118, 376 | 107, 125 |

The position of the window changes from start to start. `usleep()` of IRIX waits less than one second at most; longer times return at once.

If nobody can log in on the screen of the O2, root can replace the login screen by an own X session: `/etc/init.d/xdm stop`, then `xinit <script that starts 4Dwm and waits> -- /usr/bin/X11/X :0`. End that session afterwards and bring the login screen back with `/etc/init.d/xdm start`.

## Troubleshooting

| Symptom | Cause |
|---|---|
| The players do not see each other | other subnet, firewall, wireless network that drops broadcasts, PC with more networks (see B), hub without `--lan` in set-up C |
| Only one side sees the other one | firewall of the side that sees nothing |
| *Network* does nothing or reports an error | another program has UDP port 1234: a second game, or the hub with `--lan` |
| The host does not let the player in | the same name, a different version of the game or of the data |
| "Out of sync" | the fault to look for: note the versions, the seed (`-SEED`), the map and the options, and repeat it with the `null` backend |
| IRIX: cannot open the display | nobody is logged in on the screen, or `DISPLAY` is not set |
| IRIX: a message about missing data and exit code 1 | `.MIX` files are missing or empty after the copy |

