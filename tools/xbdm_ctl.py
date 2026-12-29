#!/usr/bin/env python3
"""Minimal dependency-free Xbox 360 XBDM (TCP:730) client for deploy and debugging.

Usage examples:
  python tools/xbdm_ctl.py --host 192.168.1.50 info
  python tools/xbdm_ctl.py --host 192.168.1.50 modules
  python tools/xbdm_ctl.py --host 192.168.1.50 upload default.xex "Hdd1:\\Apps\\MetroStore\\default.xex"
  python tools/xbdm_ctl.py --host 192.168.1.50 launch "Hdd1:\\Apps\\MetroStore\\default.xex"
  python tools/xbdm_ctl.py --host 192.168.1.50 getmem 0x92180000 0x40
  python tools/xbdm_ctl.py --host 192.168.1.50 setmem 0x92180000 60000000
  python tools/xbdm_ctl.py --host 192.168.1.50 logs --timeout 30
  python tools/xbdm_ctl.py --host 192.168.1.50 cmd "dbgname"
"""

import argparse
import os
import socket
import sys
import time


class XbdmClient:
    def __init__(self, host: str, port: int = 730, timeout: float = 10.0):
        self.host = host
        self.port = port
        self.timeout = timeout
        self.sock = None
        self.buf = b""

    def __enter__(self):
        self.sock = socket.create_connection((self.host, self.port), timeout=self.timeout)
        self.sock.settimeout(self.timeout)
        banner = self.readline()
        if not banner.startswith("201-"):
            raise RuntimeError(f"Unexpected XBDM banner: {banner!r}")
        return self

    def __exit__(self, exc_type, exc, tb):
        if self.sock:
            try:
                self.sock.sendall(b"bye\r\n")
            except OSError:
                pass
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None

    def readline(self) -> str:
        while b"\n" not in self.buf:
            chunk = self.sock.recv(4096)
            if not chunk:
                raise ConnectionError("Connection closed by Xbox 360")
            self.buf += chunk
        line, self.buf = self.buf.split(b"\n", 1)
        return line.rstrip(b"\r").decode("utf-8", errors="replace")

    def command(self, cmd: str) -> tuple[str, list[str]]:
        self.sock.sendall((cmd + "\r\n").encode("utf-8"))
        status = self.readline()
        lines: list[str] = []
        if status.startswith("202-"):
            while True:
                line = self.readline()
                if line == ".":
                    break
                lines.append(line)
        return status, lines

    def send_file(self, local_path: str, remote_path: str) -> str:
        size = os.path.getsize(local_path)
        self.sock.sendall(f'sendfile name="{remote_path}" length=0x{size:x}\r\n'.encode("utf-8"))
        status = self.readline()
        if not status.startswith("204-"):
            raise RuntimeError(f"sendfile rejected: {status}")
        sent = 0
        with open(local_path, "rb") as f:
            while True:
                chunk = f.read(65536)
                if not chunk:
                    break
                self.sock.sendall(chunk)
                sent += len(chunk)
        done = self.readline()
        if not done.startswith("200-"):
            raise RuntimeError(f"sendfile did not complete cleanly: {done}")
        return f"Sent {sent} bytes to {remote_path} ({done})"


def parse_hex_int(value: str) -> int:
    return int(value, 0)


def format_hexdump(base_addr: int, data: bytes) -> str:
    out = []
    for off in range(0, len(data), 16):
        row = data[off : off + 16]
        hex_part = " ".join(f"{b:02X}" for b in row)
        asc_part = "".join(chr(b) if 32 <= b < 127 else "." for b in row)
        out.append(f"0x{base_addr + off:08X}: {hex_part:<47}  {asc_part}")
    return "\n".join(out)


def remote_dir(remote_path: str) -> str:
    idx = remote_path.rfind("\\")
    return remote_path[:idx + 1] if idx >= 0 else remote_path


def cmd_info(client: XbdmClient, _args):
    for name, q in [
        ("dbgname", "dbgname"),
        ("dmversion", "dmversion"),
        ("consolefeatures", "consolefeatures"),
        ("xbeinfo", "xbeinfo running"),
        ("systeminfo", "systeminfo"),
    ]:
        status, lines = client.command(q)
        print(f"=== {name} ({status}) ===")
        for line in lines:
            print(line)


def cmd_modules(client: XbdmClient, _args):
    status, lines = client.command("modules")
    print(status)
    for line in lines:
        print(line)


def cmd_upload(client: XbdmClient, args):
    if not os.path.isfile(args.local_path):
        raise FileNotFoundError(f"Local file not found: {args.local_path}")
    print(client.send_file(args.local_path, args.remote_path))


def cmd_launch(client: XbdmClient, args):
    directory = args.directory or remote_dir(args.remote_xex)
    status, lines = client.command(f'magicboot title="{args.remote_xex}" directory="{directory}"')
    print(status)
    for line in lines:
        print(line)


def cmd_reboot(client: XbdmClient, args):
    mode = "cold" if args.cold else ""
    q = f"magicboot {mode}".strip()
    status, lines = client.command(q)
    print(status)
    for line in lines:
        print(line)


def cmd_getmem(client: XbdmClient, args):
    addr = parse_hex_int(args.addr)
    length = parse_hex_int(args.length)
    status, lines = client.command(f"getmem addr=0x{addr:08x} length=0x{length:x}")
    if not status.startswith("202-"):
        print(status)
        return
    hex_str = "".join(line.strip() for line in lines)
    data = bytes.fromhex(hex_str)
    print(format_hexdump(addr, data))


def cmd_setmem(client: XbdmClient, args):
    addr = parse_hex_int(args.addr)
    hex_data = args.hex_bytes.replace(" ", "").replace("0x", "")
    # Validate hex payload
    raw = bytes.fromhex(hex_data)
    status, lines = client.command(f"setmem addr=0x{addr:08x} data={raw.hex().upper()}")
    print(status)
    for line in lines:
        print(line)


def cmd_logs(client: XbdmClient, args):
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("0.0.0.0", 0))
    srv.listen(1)
    listen_port = srv.getsockname()[1]
    srv.settimeout(args.timeout if args.timeout > 0 else 1.0)

    status, _ = client.command(f"notifyat port={listen_port} debug")
    print(f"Registered notifyat port={listen_port}: {status}", flush=True)
    if not status.startswith("200-"):
        srv.close()
        return

    deadline = time.monotonic() + args.timeout if args.timeout > 0 else None
    conn = None
    try:
        while True:
            if deadline is not None and time.monotonic() >= deadline:
                break
            try:
                conn, peer = srv.accept()
                print(f"XBDM notify stream connected from {peer[0]}:{peer[1]}", flush=True)
                conn.settimeout(1.0)
                buf = b""
                while True:
                    if deadline is not None and time.monotonic() >= deadline:
                        return
                    try:
                        chunk = conn.recv(4096)
                        if not chunk:
                            return
                        buf += chunk
                        while b"\n" in buf:
                            line, buf = buf.split(b"\n", 1)
                            print(line.rstrip(b"\r").decode("utf-8", errors="replace"), flush=True)
                    except socket.timeout:
                        continue
            except socket.timeout:
                continue
    except KeyboardInterrupt:
        pass
    finally:
        if conn:
            conn.close()
        srv.close()
        try:
            client.command(f"notifyat port={listen_port} drop")
        except OSError:
            pass


def cmd_raw(client: XbdmClient, args):
    status, lines = client.command(args.raw_command)
    print(status)
    for line in lines:
        print(line)


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description="Xbox 360 XBDM (TCP:730) deploy & debug client")
    p.add_argument("--host", required=True, help="Xbox 360 IP address on the LAN")
    p.add_argument("--port", type=int, default=730, help="XBDM TCP port (default: 730)")
    p.add_argument("--timeout", type=float, default=10.0, help="Socket timeout in seconds")

    sub = p.add_subparsers(dest="subcommand", required=True)

    sub.add_parser("info", help="Show console name, running title, and system info").set_defaults(func=cmd_info)
    sub.add_parser("modules", help="List loaded modules").set_defaults(func=cmd_modules)

    up = sub.add_parser("upload", help="Upload a local file to the console")
    up.add_argument("local_path")
    up.add_argument("remote_path", help=r'e.g. Hdd1:\Apps\MetroStore\default.xex')
    up.set_defaults(func=cmd_upload)

    ln = sub.add_parser("launch", help="Launch an XEX on the console via magicboot")
    ln.add_argument("remote_xex", help=r'e.g. Hdd1:\Apps\MetroStore\default.xex')
    ln.add_argument("--directory", help="Optional working directory override")
    ln.set_defaults(func=cmd_launch)

    rb = sub.add_parser("reboot", help="Reboot the console")
    rb.add_argument("--cold", action="store_true", help="Perform a cold reboot")
    rb.set_defaults(func=cmd_reboot)

    gm = sub.add_parser("getmem", help="Read and hexdump guest memory")
    gm.add_argument("addr", help="Hex address, e.g. 0x92180000")
    gm.add_argument("length", help="Byte length (dec or hex), e.g. 0x40")
    gm.set_defaults(func=cmd_getmem)

    sm = sub.add_parser("setmem", help="Write raw hex bytes to guest memory")
    sm.add_argument("addr", help="Hex address, e.g. 0x92180000")
    sm.add_argument("hex_bytes", help="Hex bytes, e.g. 60000000")
    sm.set_defaults(func=cmd_setmem)

    lg = sub.add_parser("logs", help="Stream live DbgPrint/exception notifications")
    lg.add_argument("--timeout", type=float, default=0.0, help="Stop after N seconds (0 = until Ctrl+C)")
    lg.set_defaults(func=cmd_logs)

    rw = sub.add_parser("cmd", help="Send a raw XBDM command")
    rw.add_argument("raw_command")
    rw.set_defaults(func=cmd_raw)

    return p


def main() -> int:
    parser = build_parser()
    args = parser.parse_args()
    with XbdmClient(args.host, port=args.port, timeout=args.timeout) as client:
        args.func(client, args)
    return 0


if __name__ == "__main__":
    sys.exit(main())
