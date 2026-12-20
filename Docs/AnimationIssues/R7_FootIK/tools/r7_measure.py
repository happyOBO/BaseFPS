# R7 foot IK recorder. Run through unreal-mcp execute_python during PIE (Play As Client, 2 clients, L_Sandbox).
# Before exec set: MODE ('flat' | 'slope' | 'jog' | 'jump'), OUT = path of the JSON to write.
# Records player 1's pawn in UEDPIE_1 (local), UEDPIE_2 (remote view) and UEDPIE_0 (dedicated server).
# Bone heights are measured like R0 (line trace straight down under each bone).
import json, asyncio, math
import unreal

BONES = ('ball_l', 'ball_r', 'foot_l', 'foot_r')
FLAT = {'foot_l': 10.9, 'foot_r': 10.6, 'ball_l': 2.82, 'ball_r': 2.55}   # R0 flat idle heights, no foot IK
SLOPE_XY = (-600.0, -1743.0)                                               # R0 3.2: middle of the 20 degree ramp
FLAT_XY = None                                                             # spawn point
CLS = unreal.load_class(None, '/Game/BaseFPS/Characters/BP_PlayerCharacter.BP_PlayerCharacter_C')
LAYER = unreal.load_class(None, '/Game/BaseFPS/Weapons/ABP_WeaponLayers_Rifle.ABP_WeaponLayers_Rifle_C')


def world(i):
    return unreal.find_object(None, '/Game/BaseFPS/Maps/UEDPIE_%d_L_Sandbox.L_Sandbox' % i)


w0, w1, w2 = world(0), world(1), world(2)
local = unreal.GameplayStatics.get_player_pawn(w1, 0)
pc = unreal.GameplayStatics.get_player_controller(w1, 0)
pid = local.get_editor_property('player_state').get_editor_property('player_id')


def find(w):
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, CLS):
        ps = a.get_editor_property('player_state')
        if ps and ps.get_editor_property('player_id') == pid:
            return a


def body(p):
    for m in p.get_components_by_class(unreal.SkeletalMeshComponent):
        if m.get_name() == 'CharacterMesh0':
            return m


PAWNS = {'local': (w1, local), 'remote': (w2, find(w2)), 'server': (w0, find(w0))}
for _w, p in PAWNS.values():
    # Owner-no-see body: refresh bones too. NEVER notify, or the anim instance re-inits and drops the weapon layers.
    body(p).set_editor_property('visibility_based_anim_tick_option',
                                unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES,
                                unreal.PropertyAccessChangeNotifyMode.NEVER)


def floor_hit(w, p, x, y, z, up=60.0):
    hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z + up), unreal.Vector(x, y, z - 300.0),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [p],
                                                 unreal.DrawDebugTrace.NONE, True)
    return hit.to_tuple() if hit else None


def v3(v):
    return (round(v.x, 2), round(v.y, 2), round(v.z, 2))


def anim_values(a):
    d = {}
    for k in ('PelvisOffset', 'LeftFootOffset', 'RightFootOffset'):
        d[k] = round(a.get_editor_property(k).z, 2)
    for k in ('LeftFootRotation', 'RightFootRotation'):
        r = a.get_editor_property(k)
        d[k] = (round(r.pitch, 1), round(r.yaw, 1), round(r.roll, 1))
    for k in ('bIsStarting', 'bIsStopping', 'bIsFalling', 'RootYawOffset'):
        d[k] = a.get_editor_property(k)
    return d


def snap(view):
    w, p = PAWNS[view]
    b = body(p)
    d = {'t': unreal.GameplayStatics.get_time_seconds(w)}
    cap = p.get_component_by_class(unreal.CapsuleComponent)
    cl = cap.get_world_location()
    d['cap'] = v3(cl)
    d['yaw'] = round(p.get_actor_rotation().yaw, 2)
    d['mesh'] = v3(b.get_world_location())
    d['anim'] = anim_values(b.get_anim_instance())
    layer = b.get_linked_anim_layer_instance_by_class(LAYER)
    d['layer'] = anim_values(layer) if layer else None
    if view == 'server':
        return d
    for bone in BONES:
        v = b.get_socket_location(bone)
        h = floor_hit(w, p, v.x, v.y, v.z)
        d[bone] = (round(v.x, 2), round(v.y, 2), round(v.z, 2), round(h[4].z, 2) if h else None)
    for bone in ('pelvis', 'ik_foot_l', 'ik_foot_r'):
        d[bone] = v3(b.get_socket_location(bone))
    h = floor_hit(w, p, cl.x, cl.y, cl.z - 90.0)
    d['capfloor'] = round(h[4].z, 2) if h else None
    if view == 'local':
        d['cam'] = v3(p.get_component_by_class(unreal.CameraComponent).get_world_location())
    mover = p.get_component_by_class(unreal.MoverComponent)
    # Python returns the out-param HitResult only (the bool is dropped).
    fh = mover.try_get_floor_check_hit_result() if mover else None
    if fh:
        t = fh.to_tuple()
        d['moverfloor'] = {'impact': v3(t[5]), 'location': v3(t[4]), 'normal_z': round(t[7].z, 3), 'blocking': t[0]}
    return d


async def record(secs, views=('local', 'remote', 'server')):
    rows = []
    t0 = unreal.GameplayStatics.get_time_seconds(w1)
    last = -1.0
    while True:
        t = unreal.GameplayStatics.get_time_seconds(w1) - t0
        if t >= secs:
            break
        if t != last:
            row = {'t': round(t, 4)}
            for v in views:
                row[v] = snap(v)
            rows.append(row)
            last = t
        await asyncio.sleep(0)
    return rows


async def press(key, secs, value=None):
    await call_tool('InputToolset.InputToolset.ApplyInput', request={
        'entries': [{'key': {'keyName': key}, 'value': value or {'x': 1, 'y': 0, 'z': 0}}],
        'durationSeconds': secs, 'world': w1})


async def walk_to(x, y, tolerance=25.0):
    # Mover pawns ignore AActor teleports and Python cannot queue a teleport effect, so walk there with W.
    for _ in range(60):
        loc = local.get_actor_location()
        dx, dy = x - loc.x, y - loc.y
        dist = math.hypot(dx, dy)
        if dist <= tolerance:
            break
        pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=math.degrees(math.atan2(dy, dx)), roll=0))
        await press('W', max(0.05, min(dist / 600.0, 0.5)))
        await asyncio.sleep(0.3)
    loc = local.get_actor_location()
    return round(math.hypot(x - loc.x, y - loc.y), 1)


def heights(rows, view):
    res = {}
    for b in BONES:
        hs = [r[view][b][2] - r[view][b][3] for r in rows if r[view][b][3] is not None]
        h = sum(hs) / len(hs)
        res[b] = {'above_surface': round(h, 1), 'vs_R0_flat': round(h - FLAT[b], 1)}
    last = rows[-1][view]
    res['pelvis_offset'] = last['anim']['PelvisOffset']
    res['foot_offsets'] = (last['anim']['LeftFootOffset'], last['anim']['RightFootOffset'])
    if last['capfloor'] is not None:
        res['mesh_root_minus_floor_under_center'] = round(last['mesh'][2] - last['capfloor'], 1)
        res['capsule_bottom_minus_floor_under_center'] = round(last['cap'][2] - 96.0 - last['capfloor'], 1)
    if 'moverfloor' in last:
        res['moverfloor'] = last['moverfloor']
    return res


RESULT = {'mode': MODE}
if MODE == 'flat':
    await record(1.5)
    rows = await record(1.0)
    RESULT['local'] = heights(rows, 'local')
    RESULT['remote'] = heights(rows, 'remote')
    RESULT['server_pelvis'] = max(abs(r['server']['anim']['PelvisOffset']) for r in rows)
    RESULT['layer_feet'] = rows[-1]['local']['layer']
    RESULT['cam_minus_cap'] = round(rows[-1]['local']['cam'][2] - rows[-1]['local']['cap'][2], 2)
    RESULT['raw'] = rows
elif MODE == 'slope':
    RESULT['raw'] = {}
    for tag, yaw in (('uphill', -90.0), ('downhill', 90.0), ('across_left_up', 0.0), ('across_right_up', 180.0)):
        RESULT.setdefault('walk_error', []).append(await walk_to(SLOPE_XY[0], SLOPE_XY[1]))
        pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=yaw, roll=0))
        await record(2.0)
        rows = await record(1.0)
        RESULT[tag] = {'local': heights(rows, 'local'), 'remote': heights(rows, 'remote'),
                       'actor_yaw': rows[-1]['local']['yaw'],
                       'cam_minus_cap': round(rows[-1]['local']['cam'][2] - rows[-1]['local']['cap'][2], 2)}
        RESULT['raw'][tag] = rows
elif MODE == 'jog':
    RESULT['walk_error'] = await walk_to(-44.0, -123.0)   # back to the flat spawn area
    pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=0, roll=0))
    await record(1.5)
    await record(1.0)
    asyncio.ensure_future(press('W', 2.0))
    rows = await record(3.5)
    RESULT['raw'] = rows
    RESULT['layer_starting_seen'] = any(r['local']['layer']['bIsStarting'] for r in rows if r['local']['layer'])
    RESULT['body_starting_seen'] = any(r['local']['anim']['bIsStarting'] for r in rows)
elif MODE == 'jump':
    await record(1.0)
    asyncio.ensure_future(press('SpaceBar', 0.2))
    rows = await record(2.0)
    RESULT['raw'] = rows
    RESULT['series'] = [(r['t'], r['local']['anim']['bIsFalling'], r['local']['anim']['PelvisOffset'],
                         r['local']['anim']['LeftFootOffset']) for r in rows][::4]

open(OUT, 'w').write(json.dumps(RESULT))
{k: v for k, v in RESULT.items() if k != 'raw'}
