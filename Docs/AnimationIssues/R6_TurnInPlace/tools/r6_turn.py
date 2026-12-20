# R6 turn in place recorder. Run through unreal-mcp execute_python during PIE (Play As Client, 2 clients, L_Sandbox).
# Before exec set: TESTS = [(tag, total_deg, turn_seconds, record_seconds), ...], OUT = path of the JSON to write.
# Optional: MOVE_AT = seconds after the turn starts to press W for 0.6 s (V4), else None.
# Drives player 1's control rotation in UEDPIE_1 and records player 1's pawn in UEDPIE_1 (local) and UEDPIE_2 (remote view).
import json, asyncio
import unreal

BONES = ('ball_l', 'ball_r', 'foot_l', 'foot_r')
CLS = unreal.load_class(None, '/Game/BaseFPS/Characters/BP_PlayerCharacter.BP_PlayerCharacter_C')


def world(i):
    return unreal.find_object(None, '/Game/BaseFPS/Maps/UEDPIE_%d_L_Sandbox.L_Sandbox' % i)


w1, w2 = world(1), world(2)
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


def camera(p):
    return p.get_component_by_class(unreal.CameraComponent)


PAWNS = {'local': (w1, local), 'remote': (w2, find(w2))}
for _w, p in PAWNS.values():
    # Owner-no-see body: refresh bones too. NEVER notify, or the anim instance re-inits and drops the weapon layers.
    body(p).set_editor_property('visibility_based_anim_tick_option',
                                unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES,
                                unreal.PropertyAccessChangeNotifyMode.NEVER)


def floor_z(w, p, x, y, z):
    hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, z + 60.0), unreal.Vector(x, y, z - 300.0),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [p],
                                                 unreal.DrawDebugTrace.NONE, True)
    return hit.to_tuple()[4].z if hit else None


def snap(view):
    w, p = PAWNS[view]
    b = body(p)
    a = b.get_anim_instance()
    loc = p.get_actor_location()
    d = {'yaw': p.get_actor_rotation().yaw, 'loc': (loc.x, loc.y, loc.z)}
    for k in ('RootYawOffset', 'TurnTime', 'TurnRecoveryTime'):
        d[k] = round(a.get_editor_property(k), 3)
    for k in ('bIsTurningInPlace', 'bIsTurnRecovering', 'bIsStarting'):
        d[k] = a.get_editor_property(k)
    s = a.get_editor_property('TurnSequence')
    d['TurnSequence'] = s.get_name() if s else None
    for bone in BONES:
        v = b.get_socket_location(bone)
        d[bone] = (v.x, v.y, v.z, floor_z(w, p, v.x, v.y, v.z))
    for bone in ('pelvis', 'spine_03', 'head', 'hand_r'):
        v = b.get_socket_location(bone)
        d[bone] = (v.x, v.y, v.z)
    if view == 'local':
        c = camera(p)
        v = c.get_world_location()
        d['cam'] = (v.x, v.y, v.z)
    return d


async def run(tag, deg, dur, secs):
    base = pc.get_control_rotation().yaw
    pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=base, roll=0))
    rows = []
    t0 = unreal.GameplayStatics.get_time_seconds(w1)
    last = -1.0
    moved = False
    while True:
        t = unreal.GameplayStatics.get_time_seconds(w1) - t0
        if t >= secs:
            break
        if t != last:
            # 0.5 s of standing still first, then the turn.
            tt = t - 0.5
            a = 0.0 if tt <= 0 else (min(tt / dur, 1.0) if dur > 0 else 1.0)
            pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=base + deg * a, roll=0))
            if MOVE_AT is not None and not moved and tt >= MOVE_AT:
                moved = True
                asyncio.ensure_future(call_tool('InputToolset.InputToolset.ApplyInput', request={
                    'entries': [{'key': {'keyName': 'W'}, 'value': {'x': 1, 'y': 0, 'z': 0}}],
                    'durationSeconds': 0.6, 'world': w1}))
            rows.append({'t': round(t, 4), 'local': snap('local'), 'remote': snap('remote')})
            last = t
        await asyncio.sleep(0)
    return rows


RESULT = {}
for tag, deg, dur, secs in TESTS:
    RESULT[tag] = await run(tag, deg, dur, secs)
    await asyncio.sleep(0.5)
open(OUT, 'w').write(json.dumps(RESULT))
{k: len(v) for k, v in RESULT.items()}
