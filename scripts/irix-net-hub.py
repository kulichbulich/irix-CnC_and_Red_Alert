#!/usr/bin/env python3
"""Network for IRIX in the iris emulator, for testing multiplayer games. Linux only, needs no root.

    scripts/irix-net-hub.py [--lan]

It makes a private network with the device tap0 (192.168.0.1/24) and joins it with all emulators
that use the backend "stream:tcp:127.0.0.1:7000". The emulators run as usual; programs of the PC
that shall reach them, like the game, run in the private network with

    nsenter -t $(cat /tmp/irix-net-hub.pid) -U -n --preserve-credentials <command>

With --lan the hub also carries the packets of the game (UDP port 1234) between ONE emulated
machine and the real network: a real machine sees the emulated one under the address of this PC.
No game may run on the PC itself then, as the hub occupies its port.

doc/irix-port-networking.md describes the tests.
"""
import argparse, ctypes, fcntl, os, select, socket, struct, subprocess, sys

CLONE_NEWUSER, CLONE_NEWNET = 0x10000000, 0x40000000
TUNSETIFF, IFF_TAP, IFF_NO_PI = 0x400454ca, 0x0002, 0x1000
ROUTER_MAC = bytes.fromhex('020000000001')

arg = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
arg.add_argument('--lan', action='store_true', help='connect one emulated machine with the real network')
arg.add_argument('--broadcast', default='255.255.255.255', help='where to send broadcasts to, for a PC with more networks (e.g. 192.168.1.255)')
arg.add_argument('--game-port', type=int, default=1234, help='UDP port of the game (default 1234)')
arg.add_argument('--port', type=int, default=7000, help='TCP port for the emulators (default 7000)')
arg.add_argument('--address', default='192.168.0.1/24', help='address of the PC in the private network')
arg.add_argument('--pid-file', default='/tmp/irix-net-hub.pid')
arg.add_argument('-v', action='store_true', help='print the packets that go to and from the real network')
opt = arg.parse_args()

# A socket belongs to the network in which it was made, so those for the emulators and for the
# real network must exist before the process moves to the private one.
try:
    server = socket.create_server(('127.0.0.1', opt.port))
except OSError as e:
    sys.exit(f'TCP port {opt.port}: {e} (does another hub run?)')
lan, own = None, set()
if opt.lan:
    lan = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    lan.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    try:
        lan.bind(('', opt.game_port))
    except OSError as e:
        sys.exit(f'UDP port {opt.game_port}: {e} (does a game or another hub run on this PC?)')
    lan.setblocking(False)
    out = subprocess.run(['ip', '-4', '-o', 'addr'], capture_output=True, text=True, check=True).stdout
    own = {line.split()[3].split('/')[0] for line in out.splitlines()}

uid, gid = os.getuid(), os.getgid()
try:
    if ctypes.CDLL(None, use_errno=True).unshare(CLONE_NEWUSER | CLONE_NEWNET) != 0:
        raise OSError(ctypes.get_errno(), 'unshare')
    for name, text in (('setgroups', 'deny'), ('uid_map', f'0 {uid} 1'), ('gid_map', f'0 {gid} 1')):
        with open('/proc/self/' + name, 'w') as f:
            f.write(text)
except OSError as e:
    sys.exit(f'cannot make a private network: {e}\n'
             'This system does not let ordinary users make namespaces. Ubuntu since 23.10 allows it with\n'
             '  sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0      (until the next start)')

tap = os.open('/dev/net/tun', os.O_RDWR)
fcntl.ioctl(tap, TUNSETIFF, struct.pack('16sH', b'tap0', IFF_TAP | IFF_NO_PI))
for cmd in ('link set lo up', f'addr add {opt.address} dev tap0', 'link set tap0 up', 'route add default dev tap0'):
    subprocess.run(['ip'] + cmd.split(), check=True)

machines = {}           # connection -> data that is not a whole frame yet
guest = None            # MAC and IP address of the emulated machine that plays with the real network
private = tuple(opt.address.split('.')[:3])
with open(opt.pid_file, 'w') as f:
    f.write(str(os.getpid()))
print(f'ready, namespace of process {os.getpid()}' + (f', UDP {opt.game_port} goes to the real network' if lan else ''), flush=True)


def drop(machine):
    machines.pop(machine, None)
    print('machine gone', flush=True)


def to_machine(machine, frame):
    try:
        machine.sendall(struct.pack('>I', len(frame)) + frame)
    except OSError:
        drop(machine)


def switch(frame, source):
    """Give a frame to everybody but its sender."""
    if source is not tap:
        try:
            os.write(tap, frame)
        except OSError:
            pass
    for machine in list(machines):
        if machine is not source:
            to_machine(machine, frame)


def to_lan(frame):
    """Send a frame of the game to the real network. Returns True if it is for that network only."""
    global guest
    if len(frame) < 42 or frame[12:14] != b'\x08\x00' or frame[23] != socket.IPPROTO_UDP:
        return False
    udp = 14 + (frame[14] & 15) * 4
    dport, length = struct.unpack('>HH', frame[udp + 2:udp + 6])
    if dport != opt.game_port:
        return False
    dst = socket.inet_ntoa(frame[30:34])
    everybody = frame[0:6] == b'\xff' * 6
    if not everybody and tuple(dst.split('.')[:3]) == private:
        return False
    guest = (frame[6:12], frame[26:30])
    data = frame[udp + 8:udp + length]
    try:
        lan.sendto(data, (opt.broadcast if everybody else dst, opt.game_port))
    except OSError as e:
        print('to the real network:', e, flush=True)
    if opt.v:
        print(f'-> {"all" if everybody else dst} {len(data)}', flush=True)
    return not everybody


def from_lan():
    data, (host, port) = lan.recvfrom(2048)
    if host in own or guest is None:
        return              # a broadcast of our own, or there is nobody yet
    if opt.v:
        print(f'<- {host} {len(data)}', flush=True)
    mac, ip = guest
    head = struct.pack('>BBHHHBBH4s4s', 0x45, 0, 28 + len(data), 0, 0, 64, socket.IPPROTO_UDP, 0, socket.inet_aton(host), ip)
    total = sum(struct.unpack('>10H', head))
    total = (total & 0xffff) + (total >> 16)
    total = ~((total & 0xffff) + (total >> 16)) & 0xffff
    frame = mac + ROUTER_MAC + b'\x08\x00' + head[:10] + struct.pack('>H', total) + head[12:] \
        + struct.pack('>HHHH', port, opt.game_port, 8 + len(data), 0) + data
    for machine in list(machines):
        to_machine(machine, frame.ljust(60, b'\0'))


try:
    while True:
        for ready in select.select([server, tap] + list(machines) + ([lan] if lan else []), [], [])[0]:
            if ready is server:
                machine, _ = server.accept()
                machine.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                machines[machine] = b''
                print('machine connected', flush=True)
            elif ready is tap:
                switch(os.read(tap, 2048), tap)
            elif ready is lan:
                from_lan()
            elif ready in machines:
                try:
                    data = ready.recv(65536)
                except OSError:
                    data = b''
                if not data:
                    drop(ready)
                    continue
                data = machines[ready] + data
                while len(data) >= 4 and len(data) >= 4 + struct.unpack('>I', data[:4])[0]:
                    end = 4 + struct.unpack('>I', data[:4])[0]
                    frame, data = data[4:end], data[end:]
                    if lan is None or not to_lan(frame):
                        switch(frame, ready)
                if ready in machines:
                    machines[ready] = data
except KeyboardInterrupt:
    pass
