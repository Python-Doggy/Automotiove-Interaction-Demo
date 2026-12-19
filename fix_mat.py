import unreal

p = "/Game/Showcase/M_Studio"
mat = unreal.EditorAssetLibrary.load_asset(p)
if not mat:
    unreal.log_error("MAT NOT FOUND " + p)
else:
    cands = [x for x in dir(mat) if "instan" in x.lower()]
    unreal.log("MATCAND " + ",".join(cands))
    ok = False
    for name in ("used_with_instanced_static_meshes", "b_used_with_instanced_static_meshes"):
        try:
            mat.set_editor_property(name, True)
            unreal.log("MATSET OK " + name)
            ok = True
            break
        except Exception as e:
            unreal.log("MATSET FAIL " + name + " : " + str(e))
    if ok:
        unreal.EditorAssetLibrary.save_asset(p, only_if_is_dirty=False)
        unreal.log("MATSAVED " + p)
