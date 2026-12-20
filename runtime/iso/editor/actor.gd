@tool
extends RefCounted

# One public field per annotated line. Keep Inspector and exporter on the
# same schema. A stored override includes its type, even when both are ints.
static func schema(marker):
    for child in marker.get_children():
        if not child.get_script() or not child.get_script().resource_path.ends_with(".dum"): continue
        var script=child.get_script()
        var lines=script.source_code.split("\n")
        if not lines[0].begins_with("// @node3d "): return {}
        var klass=lines[0].trim_prefix("// @node3d ").strip_edges()
        var fields={}
        for line in lines:
            if not line.contains("// @field "): continue
            var parts=line.strip_edges().replace("\t"," ").split("// @field ")
            var decl=parts[0].strip_edges().trim_suffix(";").split(" ",false)
            var spec=parts[1].strip_edges().split(" ",false)
            if decl.size()!=2 or decl[0]!="int" or spec.size()!=2 or fields.has(decl[1]): return {}
            var tag=spec[0]
            var value=spec[1]
            var info={"name":"actor/"+decl[1],"type":TYPE_INT,"usage":PROPERTY_USAGE_EDITOR}
            if tag=="fixed":
                if not value.is_valid_float(): return {}
                info.merge({"hint":PROPERTY_HINT_RANGE,"hint_string":"-14,14,0.0625"})
                info.type=TYPE_FLOAT
                value=float(value)
            else:
                if not value.is_valid_int(): return {}
                value=int(value)
                if tag=="bool":
                    if value not in [0,1]: return {}
                    info.type=TYPE_BOOL
                    value=bool(value)
                elif tag.begins_with("enum="):
                    info.merge({"hint":PROPERTY_HINT_ENUM,"hint_string":tag.substr(5)})
                elif tag=="gate":
                    var options=["None:0"]
                    if marker.get_parent():
                        for n in marker.get_parent().get_children():
                            if n.get_script()==marker.get_script() and n.kind==2 and n.gate and n.actor_id:
                                options.append("%s:%d"%[n.name,n.actor_id])
                    info.merge({"hint":PROPERTY_HINT_ENUM,"hint_string":",".join(options)})
                elif tag!="int": return {}
            fields[decl[1]]={"info":info,"tag":tag,"default":value}
        return {"class":klass,"source":script.resource_path,"fields":fields}
    return {}
