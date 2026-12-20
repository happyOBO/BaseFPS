# R7 jog foot slip analysis: same metric as R0 r0_stride.py (min horizontal foot speed per 0.4 s window, 3-sample mean),
# also resampled to the R5 comparison interval of 0.045 s. Usage: python -I r7_stride.py raw/r7_jog_raw.json
import json, math, statistics as st, sys


def hd(a, b):
    return math.hypot(float(a[0]) - float(b[0]), float(a[1]) - float(b[1]))


def resample(run, dt):
    if not dt:
        return run
    out, nxt = [], run[0]['t']
    for s in run:
        if s['t'] >= nxt:
            out.append(s)
            nxt = s['t'] + dt
    return out


def windows(run):
    caps = [(run[i]['t'], hd(run[i]['cap'], run[i - 1]['cap']) / (run[i]['t'] - run[i - 1]['t'])) for i in range(1, len(run))]
    moving = [t for t, v in caps if v > 5]
    t0, t1 = moving[0], moving[-1]
    res = {}
    for b in ('ball_l', 'ball_r', 'foot_l', 'foot_r'):
        v = [(run[i]['t'], hd(run[i][b], run[i - 1][b]) / (run[i]['t'] - run[i - 1]['t'])) for i in range(1, len(run))]
        sm = [(v[i][0], (v[i - 1][1] + v[i][1] + v[i + 1][1]) / 3) for i in range(1, len(v) - 1)]
        wins, t = [], t0
        while t + 0.4 <= t1 + 0.01:
            seg = [x for tt, x in sm if t <= tt < t + 0.4]
            capseg = [x for tt, x in caps if t <= tt < t + 0.4]
            if seg:
                wins.append((round(t - t0, 1), round(min(seg)), round(st.mean(capseg))))
            t += 0.4
        res[b] = wins
    return res


d = json.load(open(sys.argv[1]))
for view in ('local', 'remote'):
    run = [dict(r[view], t=r['t']) for r in d['raw']]
    for dt in (None, 0.045):
        print(view, 'raw' if dt is None else 'dt=0.045', windows(resample(run, dt)))
