"""Run the ARM receiver on loopback. Never use the real Link key or SD."""
import os
import contextlib
import io
import zipfile
from unittest.mock import patch
from pathlib import Path
import secrets
import selectors
import socket
import struct
import subprocess
import sys
import tempfile
import shutil

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"scripts"))
import dumlet_link as link

qemu=os.getenv("QEMU_ARM") or shutil.which("qemu-arm") or str(root/"build/qemu-qa/usr/bin/qemu-arm")
sysroot=subprocess.check_output(['bash','-c','source env.sh; echo "$SYSROOT"'],cwd=root,text=True).strip()
arm=[qemu,"-cpu","arm926","-L",sysroot]
# Support a locally extracted Ubuntu qemu-user and its host dependencies.
local_lib=root/"build/qemu-qa/usr/lib/x86_64-linux-gnu"
if qemu==str(root/"build/qemu-qa/usr/bin/qemu-arm") and local_lib.is_dir():
    arm=["env","LD_LIBRARY_PATH="+str(local_lib)]+arm
host="127.0.0.1"

def start():
    p=subprocess.Popen(arm+[str(app/"DumletLink.gpe"),"--loopback-test"],stdout=subprocess.PIPE)
    with selectors.DefaultSelector() as s:
        s.register(p.stdout, selectors.EVENT_READ)
        if not s.select(12) or p.stdout.readline()!=b"Ready\n":
            p.kill();p.wait()
            raise RuntimeError("Receiver startup failed")
    return p

def stop(p):
    p.terminate();p.wait(timeout=10)

def upload(parts):
    return link.deploy(host,parts,key,False)

def check():
    for name,data in zip(link.FILES,parts):
        assert (game/name).read_bytes()==data, name
    for name in ('tide.sav','tide.sav.bak','wick.cfg'):
        assert (game/name).read_bytes()==b'preserve'

with tempfile.TemporaryDirectory() as d:
    app=Path(d)/"GAME/DumletLink"
    game=app.parent/"wick"
    app.mkdir(parents=True);game.mkdir()
    key=secrets.token_bytes(32)
    (app/"pair.key").write_bytes(key)
    shutil.copy(root/"build/link/DumletLink.gpe",app)
    for name in ('tide.sav','tide.sav.bak','wick.cfg'):
        (game/name).write_bytes(b'preserve')
    package=Path(os.getenv("WICK_ZIP",root.parent/"caanoo-projects/caanoo-diablo/dist/wick-tide.zip"))
    parts=link.payload(package) if package.exists() else [secrets.token_bytes(17000+i) for i in range(len(link.FILES))]
    archive=Path(d)/"probe.zip"
    for name in ("assets/a","../wick.gpe","/absolute","file.","app.GPE","bad\\path"):
        with zipfile.ZipFile(archive,"w") as z:
            z.writestr("app.gpe",b"\x7fELF\x01\x01"+bytes(12)+b"\x28\x00"+bytes(32))
            z.writestr(name,b"hello")
        try:
            sample=link.app_payload("test",archive)
        except ValueError:
            assert name!="assets/a"
        else:
            assert name=="assets/a" and sample[name]==b"hello"
    p=start()
    try:
        try:
            link.deploy(host,parts,secrets.token_bytes(32),False)
        except ConnectionError:
            pass
        else: raise AssertionError("Wrong key accepted")
        assert not (game/"wick.gpe").exists()
        assert upload(parts)==(1<<len(parts))-1
        check()
        assert upload(parts)==0
        changed=parts.copy()
        changed[1]=b"modified"
        assert upload(changed)==2 and upload(parts)==2
        # A dropped final message and a hash mismatch must both leave the game intact.
        for data in (b'modified',b'tampered'):
            with socket.create_connection((host,link.PORT),timeout=10) as sock:
                ch=link.Channel(sock,key)
                assert link.request(ch,changed)==2
                ch.send(data)
            assert upload(parts)==0
            check()
        if package.exists():
            config=Path(d)/".config/dumlet-studio"
            config.mkdir(parents=True)
            (config/"link.key").write_bytes(key)
            (config/"host").write_text(host)
            subprocess.run([sys.executable,str(root/"scripts/dumlet_link.py"),str(package),"--no-start"],
                           check=True,timeout=30,env=dict(os.environ,HOME=d,CAANOO_IP=""))
            subprocess.run(arm+[str(game/"wick.gpe"),"--smoke"],check=True,timeout=30,
                env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy",WICK_CPU="1"))
            check()
            print("ARM926 Wick Tide smoke passed")
        # DLK2 runs a separate app with bidirectional text pipes and exit reporting.
        def send_app(name,data,**kwargs):
            with socket.create_connection((host,link.PORT),timeout=10) as sock:
                return link.send_app(link.Channel(sock,key),name,data,**kwargs)
        probe={"app.gpe":b"#!/bin/sh\ntest -f assets/a && exit 23\nexit 9\n","assets/a":b"hello"}
        assert send_app("probe",probe,wait=True)==23
        assert send_app("other",probe,start=False)==0
        saved=app/"apps/probe/save.dat"
        saved.write_bytes(b"keep")
        probe["assets/a"]=b"changed"
        assert send_app("probe",probe,start=False)==0
        assert (app/"apps/other/assets/a").read_bytes()==b"hello"
        assert saved.read_bytes()==b"keep"
        for bad,path in (("../wick","a"),("probe","../wick.gpe"),("probe","/tmp/x"),("probe","a/../../x")):
            try:
                send_app(bad,{"app.gpe":b"x",path:b"x"},start=False)
            except ConnectionError:
                pass
            else:
                raise AssertionError("unsafe app path")
        probe["app.gpe"]=b'#!/bin/sh\necho ready >&2\nread value\necho "reply $value"\nexit 17\n'
        with tempfile.TemporaryFile() as commands,io.TextIOWrapper(io.BytesIO()) as console:
            commands.write(b"status\n");commands.seek(0)
            with patch.object(sys,"stdin",commands),contextlib.redirect_stdout(console):
                assert send_app("probe",probe,debug=True)==17
            output=console.buffer.getvalue()
            assert b"ready\n" in output and b"reply status\n" in output,output
        assert upload(parts)==0
        check()
        print("App isolation, path validation, debug stdin/stdout/stderr and exit OK")
        # QEMU user mode cannot execute an ARM child without host binfmt.
        # Exercise fork, working directory, exit and resume using a local fixture.
        fixture=parts.copy()
        fixture[0]=b"#!/bin/sh\ntest -f assets/tide.mesh && test -f game.vm\n"
        assert link.deploy(host,fixture,key,True)==1
        with selectors.DefaultSelector() as events:
            events.register(p.stdout, selectors.EVENT_READ)
            assert events.select(10) and p.stdout.readline()==b"Game exit 0\n"
        assert upload(parts)==1
        check()
    finally:
        stop(p)
    # Interrupted rename after backing up one file.
    (game/"game.vm").rename(app/"update-1.old")
    (game/"game.vm").write_bytes(b'partial')
    (app/"pending").write_bytes(struct.pack("<II",2,2))
    p=start()
    try:
        check()
        assert upload(parts)==0
    finally:
        stop(p)
    # Reboot after backing up an app resource. Restore it under the correct app.
    resource=app/"apps/probe/assets/a"
    resource.rename(app/"update-1.old")
    resource.write_bytes(b"partial")
    pending=struct.pack("<II25sB96s96s",2,2,b"probe",2,b"app.gpe",b"assets/a")
    (app/"pending").write_bytes(pending.ljust(8+28+32*96,b"\0"))
    p=start()
    try:
        assert resource.read_bytes()==b"changed"
        assert saved.read_bytes()==b"keep"
        assert upload(parts)==0
        check()
    finally:
        stop(p)
    print("Pairing, delta, disconnect, corruption, rollback, saves and settings OK")
