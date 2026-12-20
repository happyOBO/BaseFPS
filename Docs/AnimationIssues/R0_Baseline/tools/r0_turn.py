async def turn_test(total_deg, dur, rec_secs, input_world='/Game/BaseFPS/Maps/UEDPIE_1_L_Sandbox.L_Sandbox'):
    w, pawn, _pc, body, cap, mover = ctx()
    refresh_bones(body)
    pc = unreal.GameplayStatics.get_player_controller(unreal.find_object(None, input_world), 0)
    base = pc.get_control_rotation().yaw
    pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=base, roll=0))
    await record(0.6, w, pawn, body, cap)

    def drive(t):
        a = min(t / dur, 1.0) if dur > 0 else 1.0
        pc.set_control_rotation(unreal.Rotator(pitch=0, yaw=base + total_deg * a, roll=0))

    run = await record(rec_secs, w, pawn, body, cap, drive)
    res = {'deg': total_deg, 'dur': dur}
    for b in ('ball_l', 'ball_r', 'foot_l', 'foot_r'):
        travel = 0.0
        for i in range(1, len(run)):
            travel += hdist(run[i][b], run[i - 1][b])
        maxd = max(hdist(s[b], run[0][b]) for s in run)
        res[b] = {'travel': round(travel, 1), 'max_from_start': round(maxd, 1),
                  'end_from_start': round(hdist(run[-1][b], run[0][b]), 1)}
    yaws = [(round(s['t'], 2), round(s['yaw'], 1)) for s in run]
    res['yaw_curve'] = yaws[::4]
    res['cap_move'] = round(hdist(run[-1]['cap'], run[0]['cap']), 2)
    return res, run
