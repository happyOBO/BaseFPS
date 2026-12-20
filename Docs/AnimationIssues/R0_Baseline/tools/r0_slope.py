FLAT = {'foot_l': 10.9, 'foot_r': 10.6, 'ball_l': 2.82, 'ball_r': 2.55}

async def slope_idle(yaw, settle=1.5, secs=1.0):
    w, pawn, pc, body, cap, mover = ctx()
    refresh_bones(body)
    pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=yaw, roll=0))
    await record(settle, w, pawn, body, cap)
    run = await record(secs, w, pawn, body, cap)
    res = {'yaw': yaw, 'actor_yaw': round(run[-1]['yaw'], 1), 'layer_linked': layer_linked(body)}
    for b in BONES:
        hs = [s[b][2] - s[b][3] for s in run if s[b][3] is not None]
        h = sum(hs) / len(hs)
        res[b] = {'above_surface': round(h, 1), 'vs_flat': round(h - FLAT[b], 1)}
    cz = run[-1]['cap'][2] - 96.0
    res['capsule_bottom_minus_floor_under_center'] = round(cz - run[-1]['capfloor'], 1) if run[-1]['capfloor'] is not None else None
    res['mesh_root_minus_floor'] = round(run[-1]['mesh'][2] - run[-1]['capfloor'], 1) if run[-1]['capfloor'] is not None else None
    res['pos'] = [round(x) for x in run[-1]['cap']]
    return res, run
