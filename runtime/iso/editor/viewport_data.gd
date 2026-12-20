@tool
extends RefCounted

# DVP1 is a PC build artifact. The player owns materials, lighting and decor.
# Keep the base grid free of authored rectangles so edits need no VM restart.
const HEADER = 16
const FRAME = 320*240*3
const CELLS = 48*48
const TILE = 128*128*3
const LIGHT = 96*96*3
const DECOR = HEADER+FRAME+CELLS+4*TILE+LIGHT
var base_cells: PackedByteArray
var tiles: Array[Image] = []
var floor_texture: ImageTexture
var last_rects = null
var frame: Image
var focus: Vector3

static func path(id):
    return "res://build/viewports/%d.bin"%id

func read_stage(id):
    var data=FileAccess.get_file_as_bytes(path(id))
    if data.size()<DECOR or (data.size()-DECOR)%38 or data.slice(0,4).get_string_from_ascii()!="DVP1" or data.decode_u32(4)!=id:
        return null
    focus=Vector3(data.decode_s32(8),0,data.decode_s32(12))/16.0
    frame=Image.create_from_data(320,240,false,Image.FORMAT_RGB8,data.slice(HEADER,HEADER+FRAME))
    var offset=HEADER+FRAME
    base_cells=data.slice(offset,offset+CELLS)
    for v in base_cells:
        if v>3: return null
    offset+=CELLS
    for k in 4:
        tiles.append(Image.create_from_data(128,128,false,Image.FORMAT_RGB8,data.slice(offset,offset+TILE)))
        offset+=TILE
    var lights=Image.create_from_data(96,96,false,Image.FORMAT_RGB8,data.slice(offset,DECOR))
    var base=MeshInstance3D.new()
    var plane=PlaneMesh.new()
    plane.size=Vector2(48,48)
    var material=ShaderMaterial.new()
    var shader=Shader.new()
    shader.code="""shader_type spatial;
render_mode unshaded, cull_disabled;
uniform sampler2D ground : source_color, filter_nearest, repeat_disable;
uniform sampler2D light_map : source_color, filter_linear, repeat_disable;
void fragment() {
    ALBEDO = min(vec3(1.0), texture(ground,UV).rgb + texture(light_map,UV).rgb);
}"""
    material.shader=shader
    floor_texture=ImageTexture.create_from_image(Image.create(768,768,false,Image.FORMAT_RGB8))
    material.set_shader_parameter("ground",floor_texture)
    material.set_shader_parameter("light_map",ImageTexture.create_from_image(lights))
    plane.material=material
    base.mesh=plane
    if data.size()>DECOR:
        var geometry=SurfaceTool.new()
        geometry.begin(Mesh.PRIMITIVE_TRIANGLES)
        var mat=StandardMaterial3D.new()
        mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
        mat.cull_mode=BaseMaterial3D.CULL_DISABLED
        mat.vertex_color_use_as_albedo=true
        geometry.set_material(mat)
        for p in range(DECOR,data.size(),38):
            var c=data.decode_u16(p+36)
            geometry.set_color(Color((c>>11)/31.0,((c>>5)&63)/63.0,(c&31)/31.0))
            for j in [p,p+12,p+24]:
                geometry.add_vertex(Vector3(data.decode_float(j),data.decode_float(j+4),data.decode_float(j+8)))
        var decor=MeshInstance3D.new()
        decor.name="Scenery"
        decor.mesh=geometry.commit()
        base.add_child(decor)
    return base

func refresh(root):
    var rects=[]
    for m in root.get_children():
        if m.get("kind")!=1: continue
        # Same fixed-point rounding and half-open cell test as level_export.gd.
        var x=roundi(m.position.x*16)
        var z=roundi(m.position.z*16)
        var w=roundi(m.area.x*16)>>1
        var h=roundi(m.area.y*16)>>1
        rects.append([Rect2i(x-w,z-h,2*w,2*h),clampi(m.surface,0,3)])
    if last_rects==rects: return
    last_rects=rects
    var image=Image.create(768,768,false,Image.FORMAT_RGB8)
    for j in 48:
        for i in 48:
            var cell=Vector2i(i*16,j*16)
            var k=base_cells[j*48+i]
            for r in rects:
                if r[0].has_point(cell-Vector2i(376,376)): k=r[1]
            image.blit_rect(tiles[k],Rect2i(cell%128,Vector2i(16,16)),cell)
    floor_texture.update(image)
