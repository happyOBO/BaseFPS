import math, json, asyncio
import unreal

BONES = ['foot_l', 'foot_r', 'ball_l', 'ball_r']

def gw():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()

WORLD = None   # e.g. '/Game/BaseFPS/Maps/UEDPIE_1_L_Sandbox.L_Sandbox'
TARGET = 'local'  # 'local' = this world's player pawn, 'remote' = first other BP_PlayerCharacter (sim proxy)

def gw_path(path):
    return unreal.find_object(None, path)

def ctx():
    w = gw_path(WORLD) if WORLD else gw()
    pc = unreal.GameplayStatics.get_player_controller(w, 0)
    local = unreal.GameplayStatics.get_player_pawn(w, 0)
    pawn = local
    if TARGET == 'remote':
        cls = unreal.load_class(None, '/Game/BaseFPS/Characters/BP_PlayerCharacter.BP_PlayerCharacter_C')
        others = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, cls) if a != local]
        pawn = others[0]
    meshes = pawn.get_components_by_class(unreal.SkeletalMeshComponent)
    body = None
    for m in meshes:
        if m.get_name() in ('CharacterMesh0', 'Mesh'):
            body = m
    if body is None:
        for m in meshes:
            if 'First' not in m.get_name():
                body = m
    cap = pawn.get_component_by_class(unreal.CapsuleComponent)
    mover = pawn.get_component_by_class(unreal.MoverComponent)
    return w, pawn, pc, body, cap, mover

def floor_z(w, pawn, x, y, ztop, depth=300.0):
    s = unreal.Vector(x, y, ztop + 60.0)
    e = unreal.Vector(x, y, ztop - depth)
    hit = unreal.SystemLibrary.line_trace_single(w, s, e, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [pawn],
                                                 unreal.DrawDebugTrace.NONE, True)
    if not hit:
        return None
    t = hit.to_tuple()
    return t[4].z

def sample(w, pawn, body, cap):
    d = {'t': unreal.GameplayStatics.get_time_seconds(w)}
    cl = cap.get_world_location()
    d['cap'] = (cl.x, cl.y, cl.z)
    d['yaw'] = pawn.get_actor_rotation().yaw
    ml = body.get_world_location()
    d['mesh'] = (ml.x, ml.y, ml.z)
    for b in BONES:
        p = body.get_socket_location(b)
        fz = floor_z(w, pawn, p.x, p.y, p.z)
        d[b] = (p.x, p.y, p.z, fz)
    fz = floor_z(w, pawn, cl.x, cl.y, cl.z - 90.0)
    d['capfloor'] = fz
    return d

async def record(seconds, w, pawn, body, cap, per_frame=None):
    out = []
    t0 = unreal.GameplayStatics.get_time_seconds(w)
    last = -1.0
    while True:
        t = unreal.GameplayStatics.get_time_seconds(w)
        if t - t0 >= seconds:
            break
        if t != last:
            if per_frame:
                per_frame(t - t0)
            s = sample(w, pawn, body, cap)
            s['t'] = t - t0
            out.append(s)
            last = t
        await asyncio.sleep(0)
    return out

def refresh_bones(body):
    """Owner-no-see bodies only tick pose; refresh bones too so socket reads are current.
    notify NEVER: PostEditChange would re-init the anim instance and drop linked layers."""
    body.set_editor_property('visibility_based_anim_tick_option',
                             unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES,
                             unreal.PropertyAccessChangeNotifyMode.NEVER)

def layer_linked(body):
    cls = unreal.load_class(None, '/Game/BaseFPS/Weapons/ABP_WeaponLayers_Rifle.ABP_WeaponLayers_Rifle_C')
    return body.get_linked_anim_layer_instance_by_class(cls) is not None
