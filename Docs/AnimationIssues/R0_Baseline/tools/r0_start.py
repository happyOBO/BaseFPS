async def start_test(yaw, hold, total, tag, input_world='/Game/BaseFPS/Maps/UEDPIE_1_L_Sandbox.L_Sandbox'):
    w, pawn, pc, body, cap, mover = ctx()
    refresh_bones(body)
    iw = unreal.find_object(None, input_world)
    ipc = unreal.GameplayStatics.get_player_controller(iw, 0)
    if yaw is not None:
        ipc.set_control_rotation(unreal.Rotator(pitch=0, yaw=yaw, roll=0))
    await record(1.2, w, pawn, body, cap)
    idle = await record(0.6, w, pawn, body, cap)
    refs = {b: sum(s[b][2] - s[b][3] for s in idle) / len(idle) for b in BONES}
    task = asyncio.ensure_future(call_tool('InputToolset.InputToolset.ApplyInput', request={
        'entries': [{'key': {'keyName': 'W'}, 'value': {'x': 1, 'y': 0, 'z': 0}}], 'durationSeconds': hold,
        'world': iw}))
    run = await record(total, w, pawn, body, cap)
    await task
    open(D + 'r0_' + tag + '_raw.json', 'w').write(json.dumps({'idle': idle, 'run': run}, default=str))
    sc = speed_curve(run)
    move_t = next((t for t, v in sc if v > 5), None)
    last_move = max(t for t, v in sc if v > 5)
    m = {'n': len(run), 'dt': round(run[-1]['t'] / len(run), 4), 'refs': {k: round(v, 2) for k, v in refs.items()},
         'move_t': move_t, 'last_move_t': last_move, 'cap_travel': round(hdist(run[-1]['cap'], run[0]['cap']), 1)}
    m['layer_linked'] = layer_linked(body)
    for b in ('ball_l', 'ball_r'):
        m[b] = {
            'start': [round(x, 2) for x in foot_slip(run, b, refs[b], 3.0, move_t - 0.05, move_t + 0.6)],
            'cycle': [round(x, 2) for x in foot_slip(run, b, refs[b], 3.0, move_t + 0.6, move_t + 1.6)],
            'stop': [round(x, 2) for x in foot_slip(run, b, refs[b], 3.0, last_move - 0.4, last_move + 0.6)],
            'max_lift': round(max(s[b][2] - s[b][3] for s in run if s[b][3] is not None) - refs[b], 1),
        }
    return m
