"""Generate a personal SD installer. The enclosed key must stay private."""
import argparse
import ipaddress
import os
import secrets
import zipfile
from pathlib import Path
from dumlet_link import ROOT, KEY, CONFIG, FILES, payload

os.umask(0o077)
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--host",type=ipaddress.IPv4Address,default=os.getenv("CAANOO_IP") or None)
parser.add_argument("--game",default=os.getenv("WICK_ZIP") or None)
args=parser.parse_args()
parts=payload(args.game) if args.game else []
CONFIG.mkdir(mode=0o700,parents=True,exist_ok=True)
if not KEY.exists():
    with KEY.open("xb") as f:
        f.write(secrets.token_bytes(32))
if KEY.stat().st_size!=32 or KEY.stat().st_mode&0o077:
    raise SystemExit(f"Check size and permissions on {KEY}")
if args.host:
    (CONFIG/"host").write_text(str(args.host)+"\n")
out=ROOT/"build/link/private"
out.mkdir(mode=0o700,exist_ok=True)
path=out/"DumletLink-SD.zip"
ini='''[info]
name="Dumlet Link"
path="/DumletLink/Link.gpe"
icon="/DumletLink/icon.png"
title="/DumletLink/title.png"
group="GAME"
'''.replace("\n","\r\n")
with zipfile.ZipFile(path.with_suffix(".part"),"w",zipfile.ZIP_DEFLATED) as z:
    z.writestr("GAME/DumletLink.ini",ini)
    for name in ("Link.gpe","icon.png","title.png"):
        z.write(ROOT/"runtime/link"/name,"GAME/DumletLink/"+name)
    z.write(ROOT/"build/link/DumletLink.gpe","GAME/DumletLink/DumletLink.gpe")
    z.write(ROOT/"build/link/libsodium-1.0.22/LICENSE","GAME/DumletLink/libsodium-LICENSE.txt")
    if parts:
        src=ROOT/"runtime/link"
        z.writestr("GAME/wick.ini",(src/"wick.ini").read_text().replace("\n","\r\n"))
        z.write(src/"Play.gpe","GAME/wick/Play.gpe")
        for name in ("icon.png","title.png"):
            z.write(src/("wick-"+name),"GAME/wick/"+name)
        for lib in ("libglport.so.0","libopengles_lite.so"):
            z.write(Path(os.environ["SYSROOT"])/"usr/lib"/lib,"GAME/wick/lib/"+lib)
    for name,data in zip(FILES,parts):
        z.writestr("GAME/wick/"+name,data)
    z.write(KEY,"GAME/DumletLink/pair.key")
with zipfile.ZipFile(path.with_suffix(".part")) as z:
    if z.testzip() or z.read("GAME/DumletLink/pair.key")!=KEY.read_bytes():
        raise SystemExit("Bad SD archive")
path.with_suffix(".part").replace(path)
print("Private SD installer (do not share)",path)
