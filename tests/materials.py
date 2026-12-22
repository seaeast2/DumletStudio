"""Build tiny self-contained glTF fixtures; exercise the real Godot importer."""
import base64
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

root=Path(__file__).resolve().parents[1]
godot=os.environ.get("GODOT","godot")
converter=Path(os.environ.get("CONVERTER",root/"runtime/iso/lod_glb.gd"))

def uri(data,kind="application/octet-stream"):
    return "data:"+kind+";base64,"+base64.b64encode(data).decode()

def chunk(name,data):
    return struct.pack(">I",len(data))+name+data+struct.pack(">I",zlib.crc32(name+data))

def fixture(path,material=None,colors=False,uv=False,texture=False,repeat=True):
    attributes={}
    accessors=[]
    views=[]
    buf=bytearray()
    def attribute(name,dimensions,values):
        idx=len(views)
        data=struct.pack("<%df"%len(values),*values)
        attributes[name]=idx
        views.append(dict(buffer=0,byteOffset=len(buf),byteLength=len(data)))
        buf.extend(data)
        accessors.append(dict(bufferView=idx,componentType=5126,count=3,type="VEC%d"%dimensions))
    attribute("POSITION",3,[0,0,0,1,0,0,0,1,0])
    accessors[0].update(min=[0,0,0],max=[1,1,0])
    if colors:attribute("COLOR_0",3,[1,0,0,0,1,0,0,0,1])
    if uv:attribute("TEXCOORD_0",2,[1.1,0]*3)
    mat={"name":"Paint","pbrMetallicRoughness":{"metallicFactor":0}}
    if material:mat.update(material)
    scene=dict(asset={"version":"2.0"},scene=0,scenes=[{"nodes":[0]}],nodes=[dict(mesh=0,name="Wall")],
               meshes=[dict(primitives=[dict(attributes=attributes,material=0)])],materials=[mat],
               buffers=[dict(uri=uri(buf),byteLength=len(buf))],accessors=accessors,bufferViews=views)
    if texture:
        png=(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">2I5B",2,1,8,2,0,0,0))+
             chunk(b"IDAT",zlib.compress(b"\0\xff\0\0\0\xff\0"))+chunk(b"IEND",b""))
        wrap=10497 if repeat else 33071
        scene.update(images=[dict(uri=uri(png,"image/png"))],textures=[dict(source=0,sampler=0)],
                     samplers=[dict(wrapS=wrap,wrapT=wrap)])
        mat["pbrMetallicRoughness"]["baseColorTexture"]={"index":0}
    path.write_text(json.dumps(scene))

with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp)
    src,dest=tmp/"wall.gltf",tmp/"out.mesh"
    def run(*args,reject=None):
        old=dest.read_bytes() if dest.exists() else None
        cmd=[godot,"--headless","--path",root/"godot","--script",converter,"--",src,dest,*args]
        p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=30)
        assert "SCRIPT ERROR" not in p.stdout,p.stdout
        assert not list(tmp.glob("*.tmp-*"))
        if reject:
            assert p.returncode and reject in p.stdout and "surface=0" in p.stdout,p.stdout
            assert dest.read_bytes()==old
            return
        assert not p.returncode and "GLB vertices=3 faces=1" in p.stdout,p.stdout
        return dest.read_bytes()
    fixture(src)
    # Original two-argument importer, before policy handling.
    prefix=bytes.fromhex("03000100c0ff00000000c0ff80000000400000000000000001000200")
    simple=run()
    assert simple==prefix+bytes.fromhex("96b5")
    assert run("strict")==simple==run("legacy")
    fixture(src,colors=True)
    colored=run()
    assert colored==prefix+bytes.fromhex("c739") and run("approx")==colored
    run("strict",reject="approximation disabled")
    fixture(src,uv=True,texture=True)
    red=run("approx")
    assert red==prefix+bytes.fromhex("00b0")
    assert red==run() and red!=simple
    run("strict",reject="approximation disabled")
    fixture(src,uv=True,texture=True,repeat=False)
    assert red!=run("approx")
    fixture(src,texture=True)
    run("approx",reject="missing UV")
    for mat,reason in [({"alphaMode":"BLEND"},"alpha"),({"doubleSided":True},"culling"),
                       ({"pbrMetallicRoughness":{"metallicFactor":1}},"metallic")]:
        fixture(src,mat)
        run("strict",reject=reason)
        assert run("strict","fallback=ff0000")==red
    script=tmp/"surface.gd"
    script.write_text('extends "' + str(converter) + '"\n' + """
func _initialize():
    policy="strict"
    var node=MeshInstance3D.new()
    var mesh=ArrayMesh.new()
    var arrays=[]
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX]=PackedVector3Array([Vector3.ZERO,Vector3.RIGHT,Vector3.UP])
    arrays[Mesh.ARRAY_COLOR]=PackedColorArray([Color.RED,Color.GREEN,Color.BLUE])
    mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
    node.mesh=mesh
    mesh.surface_set_material(0,ShaderMaterial.new())
    var mat=StandardMaterial3D.new()
    mat.vertex_color_use_as_albedo=false
    node.material_override=mat
    var valid=collect(node,Transform3D.IDENTITY) and colors==[Color.WHITE]
    mat.next_pass=StandardMaterial3D.new()
    valid=valid and unsupported(node,mat,null).has("next_pass")
    node.material_override=null
    valid=valid and unsupported(node,node.get_active_material(0),null).has("ShaderMaterial")
    node.free()
    print("surface policy verified" if valid else "invalid")
    quit(0 if valid else 2)
""")
    proc=subprocess.run([godot,"--headless","--path",root/"godot","--script",script],
                        capture_output=True,text=True,timeout=30)
    assert not proc.returncode and "surface policy verified" in proc.stdout,proc.stderr
    (tmp/"project.godot").touch()
    cmd=["make","-f",root/"runtime/iso/content.mk","material-mesh","STUDIO="+str(root),
         "GLB="+str(src)]
    assert subprocess.run(cmd,cwd=tmp,capture_output=True).returncode
    assert not (tmp/"build/import.mesh").exists()
    subprocess.run(cmd+["MATERIAL_FALLBACK=ff0000"],cwd=tmp,check=True)
    assert (tmp/"build/import.mesh").read_bytes()==red
    print("Material policies, UV wrap/clamp, RGB565 and atomic rejection OK")
