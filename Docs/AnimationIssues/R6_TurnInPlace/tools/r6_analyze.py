# Summarises r6_turn.py output: python r6_analyze.py <raw.json>
import json, math, sys


def hd(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def d3(a, b):
    return math.sqrt(sum((a[i] - b[i]) ** 2 for i in range(3)))


data = json.load(open(sys.argv[1]))
for tag, rows in data.items():
    for view in ('local', 'remote'):
        run = [r[view] for r in rows]
        ts = [r['t'] for r in rows]
        first_turn = next((i for i, s in enumerate(run) if s['bIsTurningInPlace']), None)
        seqs = sorted({s['TurnSequence'] for s in run if s['bIsTurningInPlace'] and s['TurnSequence']})
        max_off = max(abs(s['RootYawOffset']) for s in run)
        out = {'turn_at': ts[first_turn] if first_turn is not None else None, 'clips': seqs,
               'max_offset': round(max_off, 1), 'end_offset': round(run[-1]['RootYawOffset'], 1)}
        for b in ('ball_l', 'ball_r'):
            # Travel before the turn clip starts (should be ~0: feet planted) and over the whole run.
            stop = first_turn if first_turn is not None else len(run)
            pre = sum(hd(run[i][b], run[i - 1][b]) for i in range(1, stop))
            out.setdefault('pre_turn_max_disp', {})[b] = round(max(hd(run[i][b], run[0][b]) for i in range(stop)), 1)
            total = sum(hd(run[i][b], run[i - 1][b]) for i in range(1, len(run)))
            h0 = run[0][b][2] - run[0][b][3]
            lift = max((s[b][2] - s[b][3]) for s in run if s[b][3] is not None) - h0
            out[b] = {'pre_turn_travel': round(pre, 1), 'travel': round(total, 1), 'lift': round(lift, 1)}
        def local_xy(s, key):
            # Position relative to the capsule, in the capsule's frame: what the capsule's own turn does not explain.
            if 'loc' not in s:
                return None
            dx, dy = s[key][0] - s['loc'][0], s[key][1] - s['loc'][1]
            r = math.radians(-s['yaw'])
            return (dx * math.cos(r) - dy * math.sin(r), dx * math.sin(r) + dy * math.cos(r), s[key][2] - s['loc'][2])

        if 'loc' in run[0]:
            out['head_shift_in_capsule'] = round(max(d3(local_xy(s, 'head'), local_xy(run[0], 'head')) for s in run), 1)
            if view == 'local':
                out['cam_shift_in_capsule'] = round(max(d3(local_xy(s, 'cam'), local_xy(run[0], 'cam')) for s in run), 1)
                out['hand_shift_in_capsule'] = round(max(d3(local_xy(s, 'hand_r'), local_xy(run[0], 'hand_r')) for s in run), 1)
        print(f'{tag:10s} {view:6s} {json.dumps(out)}')
