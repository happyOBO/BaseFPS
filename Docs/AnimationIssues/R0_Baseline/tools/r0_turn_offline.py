import json, math, sys

def hd(a, b):
    return math.hypot(float(a[0]) - float(b[0]), float(a[1]) - float(b[1]))

def unwrap(prev, y):
    while y - prev > 180: y -= 360
    while y - prev < -180: y += 360
    return y

d = json.load(open(sys.argv[1]))
for view, runs in d.items():
    for kind, run in runs.items():
        y0 = run[0]['yaw']
        ys = [y0]
        for s in run[1:]:
            ys.append(unwrap(ys[-1], s['yaw']))
        total = ys[-1] - ys[0]
        t90 = next((s['t'] for s, y in zip(run, ys) if abs(y - ys[0]) >= 0.95 * abs(total)), None) if abs(total) > 1 else None
        # pivot: horizontal distance of each ball from capsule centre
        out = {}
        for b in ('ball_l', 'ball_r'):
            travel = sum(hd(run[i][b], run[i - 1][b]) for i in range(1, len(run)))
            lift = max(float(s[b][2]) - float(s[b][3]) for s in run) - (float(run[0][b][2]) - float(run[0][b][3]))
            out[b] = (round(travel, 1), round(lift, 1))
        print(f'{view:6s} {kind:5s} body yaw change {total:6.1f} deg, 95% at {t90}s, ball (travel cm, max lift cm): {out}, '
              f'capsule drift {hd(run[-1]["cap"], run[0]["cap"]):.1f} cm')
