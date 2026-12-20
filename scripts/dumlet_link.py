"""Dumlet Link client. No arbitrary destination paths or shell commands."""
import argparse
import ctypes as C
import ctypes.util
import hashlib
import ipaddress
import json
import os
from pathlib import Path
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
        if self.pull(self.rx,buf,None,C.byref(tag),read(self.sock,n+17),n+17,None,0) or tag.value!=expected:
            raise ValueError("Unauthenticated reply")
        return buf.raw

def payload(path):
    with zipfile.ZipFile(path) as z:
        names = ["game/wick/"+f for f in FILES]
        if sorted(z.namelist())!=sorted(names):
            raise ValueError("Unexpected game files. Rebuild wick-tide.zip.")
        if any(not 0 < i.file_size <= 8*1024*1024 for i in z.infolist()) or sum(i.file_size for i in z.infolist())>16*1024*1024:
            raise ValueError("Package size outside Link limits")
        parts = [z.read(n) for n in names]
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

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive",type=Path)
    parser.add_argument("--host",default=os.environ.get("CAANOO_IP"))
    parser.add_argument("--no-start",action="store_true")
    args=parser.parse_args()
    host=args.host or (CONFIG/"host").read_text().strip()
    deploy(host,payload(args.archive),KEY.read_bytes(),not args.no_start)

if __name__=="__main__":
    try:
        main()
    except (ValueError,OSError,RuntimeError,zipfile.BadZipFile) as e:
        sys.exit(f"Dumlet Link: {e}")
