"""Dumlet Link client. No arbitrary destination paths or shell commands."""
import argparse
import ctypes as C
import ctypes.util
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import select
import socket
import struct
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
CONFIG = Path.home()/".config"/"dumlet-studio"
KEY = CONFIG/"link.key"
FILES = [json.loads(s.rstrip(",")) for s in (ROOT/"runtime/link/files.inc").read_text().splitlines()]
PORT, CHUNK, FINAL = 38270, 16384, 3

def sodium():
    local = ROOT/"build/link/host/usr/lib/i386-linux-gnu/libsodium.so.23"
    name = str(local) if C.sizeof(C.c_void_p)==4 and local.exists() else C.util.find_library("sodium")
    if not name:
        raise RuntimeError("Install libsodium23 on the development PC")
    lib = C.CDLL(name)
    if lib.sodium_init() < 0:
        raise RuntimeError("libsodium init")
    def bind(method, *args):
        fn = getattr(lib, "crypto_secretstream_xchacha20poly1305_"+method)
        fn.argtypes = args
        return fn
    ptr, size = C.c_void_p, C.c_ulonglong
    return (bind("statebytes")(), bind("init_push",ptr,ptr,ptr), bind("init_pull",ptr,ptr,ptr),
            bind("push",ptr,ptr,ptr,ptr,size,ptr,size,C.c_ubyte),
            bind("pull",ptr,ptr,ptr,ptr,ptr,size,ptr,size))

def read(sock, n):
    data = bytearray()
    while len(data) < n:
        chunk = sock.recv(n-len(data))
        if not chunk:
            raise ConnectionError("Link disconnected. Check SD space, pairing key and receiver version.")
        data.extend(chunk)
    return bytes(data)

class Channel:
    def __init__(self, sock, key):
        if len(key)!=32:
            raise ValueError("Invalid Link key")
        state, push_init, pull_init, self.push, self.pull = sodium()
        self.sock = sock
        self.tx, self.rx = C.create_string_buffer(state), C.create_string_buffer(state)
        self.peer = read(sock,24)
        header = C.create_string_buffer(24)
        if pull_init(self.rx,self.peer,key) or push_init(self.tx,header,key):
            raise ValueError("Stream init")
        self.header = header.raw
        sock.sendall(self.header)

    def send(self, msg, tag=0):
        out = C.create_string_buffer(len(msg)+17)
        if self.push(self.tx,out,None,msg,len(msg),None,0,tag):
            raise ValueError("Stream encryption")
        self.sock.sendall(out.raw)

    def receive(self,n,expected=0):
        buf = C.create_string_buffer(n)
        tag = C.c_ubyte()
        if self.pull(self.rx,buf,None,C.byref(tag),read(self.sock,n+17),n+17,None,0) or (expected is not None and tag.value!=expected):
            raise ValueError("Unauthenticated reply")
        return (buf.raw,tag.value) if expected is None else buf.raw

def payload(path):
    with zipfile.ZipFile(path) as z:
        # Accept both the original Wick layout and the portable Link package.
        prefix="" if "app.gpe" in z.namelist() else "game/wick/"
        names = [prefix+f for f in FILES]
        if not prefix:names[0]="app.gpe"
        count=len(z.namelist())-len(names)
        tracks=[f"{prefix}assets/track{i}.ogg" for i in range(count)] if 0<count<=8 else []
        if sorted(z.namelist())!=sorted(names+tracks):
            raise ValueError("Unexpected game files. Use the Wick Tide link.zip package.")
        if any(not 0 < i.file_size <= 8*1024*1024 for i in z.infolist()) or sum(i.file_size for i in z.infolist())>16*1024*1024:
            raise ValueError("Package size outside Link limits")
        parts = [z.read(n) for n in names]
        # Installed DLK1 receivers expect eleven slots. Bundle the Ogg streams
        # in the resource index in transit, keeping the original save location.
        if tracks:
            slot=FILES.index("assets/glyphs.bin")
            index=bytearray(parts[slot])
            if index[:4]!=b"DST1" or len(index)<224 or index[10]>>4!=count:
                raise ValueError("Music slots disagree with the resource index")
            index[11]|=4
            for name in tracks:
                data=z.read(name)
                if not data.startswith(b"OggS"):
                    raise ValueError("Invalid Ogg track")
                index.extend(struct.pack("<I",len(data)))
                index.extend(data)
            if len(index)>8*1024*1024:
                raise ValueError("Combined music index exceeds Link limits")
            parts[slot]=bytes(index)
    if parts[0][:6]!=b"\x7fELF\x01\x01" or parts[0][18:20]!=b"\x28\0":
        raise ValueError("Expected Caanoo ARM32 ELF")
    return parts

def request(ch,parts):
    manifest = b"DLK1"+ch.peer+b"".join(struct.pack("<I",len(p))+hashlib.sha256(p).digest() for p in parts)
    ch.send(manifest)
    response = ch.receive(28)
    mask, = struct.unpack("<I",response[24:])
    if response[:24]!=ch.header or mask>>len(FILES):
        raise ValueError("Unexpected receiver response")
    return mask

def deploy(host,parts,key,start=True):
    with socket.create_connection((str(ipaddress.IPv4Address(host)),PORT),timeout=8) as sock:
        sock.settimeout(40)
        ch = Channel(sock,key)
        mask = request(ch,parts)
        total = 0
        for i,part in enumerate(parts):
            if mask&(1<<i):
                print("Sending",FILES[i],len(part),"bytes",flush=True)
                for pos in range(0,len(part),CHUNK):
                    ch.send(part[pos:pos+CHUNK])
                total += len(part)
        ch.send(bytes([int(start)]),FINAL)
        if ch.receive(2,FINAL)!=b"OK":
            raise ValueError("Install not confirmed")
        print(f"Installed {mask.bit_count()}/{len(parts)} files, {total} bytes.",
              "Launch requested." if start else "Press A on Caanoo to play.")
        return mask


def app_payload(app, path):
    import re
    import stat
    if not re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,23}", app):
        raise ValueError("Use a lowercase app ID (1-24 letters, digits, - or _)")
    def valid(name):
        return len(name)<96 and all(re.fullmatch(r"[a-zA-Z0-9_][a-zA-Z0-9_.-]*",x)
                                     and not x.endswith(".") for x in name.split("/"))
    if path.suffix.lower()==".gpe":
        if not 0<path.stat().st_size<=8*1024**2:
            raise ValueError("Invalid executable size")
        parts={"app.gpe":path.read_bytes()}
    else:
        with zipfile.ZipFile(path) as z:
            entries=[i for i in z.infolist() if not i.is_dir()]
            names=[i.filename for i in entries]
            if not 1<=len(names)<=32 or len(set(n.lower() for n in names))!=len(names) or "app.gpe" not in names:
                raise ValueError("Expected app.gpe at ZIP root and up to 31 resources, no duplicates")
            if any(not valid(i.filename) or stat.S_ISLNK(i.external_attr>>16) or
                   not 0<i.file_size<=8*1024**2 for i in entries) or sum(i.file_size for i in entries)>16*1024**2:
                raise ValueError("Invalid app path, type or size")
            parts={n:z.read(n) for n in ["app.gpe"]+sorted(set(names)-{"app.gpe"})}
    elf=parts["app.gpe"]
    if len(elf)<52 or elf[:6]!=b"\x7fELF\x01\x01" or elf[18:20]!=b"\x28\0":
        raise ValueError("Expected ARM32 little-endian ELF")
    return parts

def debug_console(ch):
    # Keep the two stream states on one thread, including when stdin is piped.
    readers=[ch.sock,sys.stdin]
    while True:
        ready,_,_=select.select(readers,[],[])
        if ch.sock in ready:
            msg,tag=ch.receive(256,None)
            if tag==FINAL and not msg[0]:
                print("App exit",msg[1],flush=True)
                return msg[1]
            if tag or not msg[0]:
                raise ValueError("Unexpected debug record")
            sys.stdout.buffer.write(msg[1:1+msg[0]])
            sys.stdout.buffer.flush()
        if sys.stdin in ready:
            data=os.read(sys.stdin.fileno(),255)
            if data:
                ch.send((bytes([len(data)])+data).ljust(256,b"\0"))
            else:
                readers.remove(sys.stdin)

def send_app(ch,app,parts,start=True,wait=False,debug=False):
    wait=wait or debug
    # Match the DLK1 first record length. Old receivers reject DLK2 before writing.
    ch.send((b"DLK2"+ch.peer+struct.pack("<25sB",app.encode("ascii"),len(parts))).ljust(28+36*len(FILES),b"\0"))
    ch.send(b"".join(struct.pack("<96sI32s",n.encode("ascii"),len(p),hashlib.sha256(p).digest())
                     for n,p in parts.items()))
    response=ch.receive(28)
    mask,=struct.unpack("<I",response[24:])
    if response[:24]!=ch.header or mask>>len(parts):
        raise ValueError("Unexpected app response")
    for i,(name,data) in enumerate(parts.items()):
        if mask&(1<<i):
            print("Sending",name,len(data),flush=True)
            for pos in range(0,len(data),CHUNK):
                ch.send(data[pos:pos+CHUNK])
    ch.send(bytes([3 if debug else 2 if wait else int(start)]),FINAL)
    if ch.receive(2,0 if wait else FINAL)!=b"OK":
        raise ValueError("App installation not confirmed")
    print("Installed",app,flush=True)
    if debug:
        return debug_console(ch)
    if wait:
        result=ch.receive(1,FINAL)[0]
        print("App exit",result)
        return result
    return 0

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive",type=Path)
    parser.add_argument("--host",default=os.environ.get("CAANOO_IP"))
    parser.add_argument("--no-start",action="store_true")
    parser.add_argument("--app",help="DLK2 app ID for a standalone .gpe or ZIP containing app.gpe")
    parser.add_argument("--wait",action="store_true",help="Wait for app exit (up to 120 seconds)")
    parser.add_argument("--debug",action="store_true",help="Connect stdin and stdout/stderr to a paired app")
    args=parser.parse_args()
    if args.debug:
        args.wait=True
    if args.wait and (not args.app or args.no_start):
        parser.error("--wait requires --app and automatic start")
    host=args.host or (CONFIG/"host").read_text().strip()
    if args.app is not None:
        parts=app_payload(args.app,args.archive)
        with socket.create_connection((str(ipaddress.IPv4Address(host)),PORT),timeout=8) as sock:
            sock.settimeout(120 if args.wait else 40)
            sys.exit(send_app(Channel(sock,KEY.read_bytes()),args.app,parts,not args.no_start,args.wait,args.debug))
    deploy(host,payload(args.archive),KEY.read_bytes(),not args.no_start)

if __name__=="__main__":
    try:
        main()
    except (ValueError,OSError,RuntimeError,zipfile.BadZipFile) as e:
        sys.exit(f"Dumlet Link: {e}")
