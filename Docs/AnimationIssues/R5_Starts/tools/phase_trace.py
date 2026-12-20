# Records locomotion phase on client 1's pawn: local (PIE_1), server (PIE_0) and remote view (PIE_2), while W held 2 s.
import json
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
P = {0: find(w0), 1: local, 2: find(w2)}
def body(p):
    for m in p.get_components_by_class(unreal.SkeletalMeshComponent):
        if m.get_name() == 'CharacterMesh0':
            return m
def ai(p):
    return body(p).get_anim_instance()
def st(p):
    a = ai(p)
    g = lambda k: a.get_editor_property(k)
    s, e = g('start_sequence'), g('stop_sequence')
    return {'st': g('b_is_starting') if False else None}
def snap(p):
    a = ai(p)
    out = {}
    for k in ('bIsStarting', 'bIsStopping', 'StartTime', 'StopTime', 'GroundSpeed', 'Direction'):
        try:
            v = a.get_editor_property(k)
        except Exception as ex:
            v = 'ERR'
        out[k] = round(v, 3) if isinstance(v, float) else v
    for k in ('StartSequence', 'StopSequence'):
        try:
            v = a.get_editor_property(k)
            out[k] = v.get_name() if v else None
        except Exception:
            out[k] = 'ERR'
    return out
rows = []
async def rec(secs):
    t0 = unreal.GameplayStatics.get_time_seconds(w1)
    last = -1
    while True:
        t = unreal.GameplayStatics.get_time_seconds(w1)
        if t - t0 >= secs:
            break
        if t != last:
            rows.append({'t': round(t - t0, 3), 'c1': snap(P[1]), 's': snap(P[0]), 'c2': snap(P[2])})
            last = t
        await asyncio.sleep(0)
await rec(0.3)
task = asyncio.ensure_future(call_tool('InputToolset.InputToolset.ApplyInput', request={
    'entries': [{'key': {'keyName': KEY}, 'value': {'x': 1, 'y': 0, 'z': 0}}], 'durationSeconds': 1.5, 'world': w1}))
await rec(3.0)
await task
open(OUT, 'w').write(json.dumps(rows))
