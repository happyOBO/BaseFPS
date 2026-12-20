import json, asyncio
import unreal

def W(i):
    return unreal.find_object(None, '/Game/BaseFPS/Maps/UEDPIE_%d_L_Sandbox.L_Sandbox' % i)

CLS = unreal.load_class(None, '/Game/BaseFPS/Characters/BP_PlayerCharacter.BP_PlayerCharacter_C')
w0, w1, w2 = W(0), W(1), W(2)
local = unreal.GameplayStatics.get_player_pawn(w1, 0)
pid = local.get_editor_property('player_state').get_editor_property('player_id')

def find(w):
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, CLS):
        ps = a.get_editor_property('player_state')
        if ps and ps.get_editor_property('player_id') == pid:
            return a
    return None

P = {0: find(w0), 1: local, 2: find(w2)}

def body(p):
    for m in p.get_components_by_class(unreal.SkeletalMeshComponent):
        if m.get_name() == 'CharacterMesh0':
            return m

for k in (1, 2):
    body(P[k]).set_editor_property('visibility_based_anim_tick_option',
        unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES, unreal.PropertyAccessChangeNotifyMode.NEVER)

def _tag(name):
    t = unreal.GameplayTag()
    t.import_text('(TagName="%s")' % name)
    return t

TA, TS = _tag('State.Aiming'), _tag('State.Sprinting')

def tags(p):
    ps = p.get_editor_property('player_state')
    asc = ps.get_component_by_class(unreal.AbilitySystemComponent) if ps else None
    if asc is None:
        return '?'
    return ('A' if asc.has_matching_gameplay_tag(TA) else '') + ('S' if asc.has_matching_gameplay_tag(TS) else '')

def spd(p):
    v = p.get_component_by_class(unreal.MoverComponent).get_velocity()
    return round((v.x * v.x + v.y * v.y) ** 0.5, 1)

def fov(p):
    return round(p.get_component_by_class(unreal.CameraComponent).field_of_view, 2)

def cs(p, bone):
    t = body(p).get_socket_transform(bone, unreal.RelativeTransformSpace.RTS_COMPONENT)
    l = t.translation
    return (round(l.x, 1), round(l.y, 1), round(l.z, 1))

def sample(t):
    return {'t': round(t, 3), 'tag0': tags(P[0]), 'tag1': tags(P[1]), 'tag2': tags(P[2]),
            'fov1': fov(P[1]), 'fov2': fov(P[2]), 'fov0': fov(P[0]),
            'spd0': spd(P[0]), 'spd1': spd(P[1]),
            'hr1': cs(P[1], 'hand_r'), 'hl1': cs(P[1], 'hand_l'), 'hr2': cs(P[2], 'hand_r'), 'hl2': cs(P[2], 'hand_l'),
            'fl1': cs(P[1], 'foot_l'), 'pel1': cs(P[1], 'pelvis')}

async def hold(keys, dur, delay=0.0):
    if delay > 0:
        await asyncio.sleep(delay)
    entries = [{'key': {'keyName': k}, 'value': {'x': 1, 'y': 0, 'z': 0}} for k in keys]
    await call_tool('InputToolset.InputToolset.ApplyInput', request={'entries': entries, 'durationSeconds': dur, 'world': w1})

async def record(secs, out, label):
    t0 = unreal.GameplayStatics.get_time_seconds(w1)
    last = -1
    while True:
        t = unreal.GameplayStatics.get_time_seconds(w1)
        if t - t0 >= secs:
            break
        if t != last:
            s = sample(t - t0)
            s['phase'] = label
            out.append(s)
            last = t
        await asyncio.sleep(0)

out = []
await record(0.8, out, 'idle')
# 1: aim in place 1.5s
tk = asyncio.ensure_future(hold(['RightMouseButton'], 1.5))
await record(2.2, out, 'aim_idle')
await tk
# 2: jog 3s, aim from 1.2 to 2.6
tk1 = asyncio.ensure_future(hold(['W'], 3.2))
tk2 = asyncio.ensure_future(hold(['RightMouseButton'], 1.4, 1.2))
await record(3.8, out, 'jog_aim')
await tk1
await tk2
# 3: sprint held 1.2s while aim held 2.4s -> aim should start after sprint ends
tk1 = asyncio.ensure_future(hold(['W'], 2.8))
tk2 = asyncio.ensure_future(hold(['LeftShift'], 1.2))
tk3 = asyncio.ensure_future(hold(['RightMouseButton'], 2.4, 0.3))
await record(3.4, out, 'sprint_then_aim')
await tk1
await tk2
await tk3
# 4: aim held, sprint pressed while aiming -> no sprint
tk1 = asyncio.ensure_future(hold(['W'], 2.2))
tk2 = asyncio.ensure_future(hold(['RightMouseButton'], 2.0))
tk3 = asyncio.ensure_future(hold(['LeftShift'], 1.0, 0.6))
await record(2.8, out, 'aim_then_sprint')
await tk1
await tk2
await tk3
open('C:/Users/oboun/AppData/Local/Temp/claude/s/527313173973/scratchpad/r4_raw.json', 'w').write(json.dumps(out))
RESULT = len(out)
