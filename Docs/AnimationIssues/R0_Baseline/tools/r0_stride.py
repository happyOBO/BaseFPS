import json, math, sys, statistics as st

def hd(a, b):
    return math.hypot(float(a[0]) - float(b[0]), float(a[1]) - float(b[1]))

def main(path):
    d = json.load(open(path))
    run = d['run']
    caps = [(run[i]['t'], hd(run[i]['cap'], run[i - 1]['cap']) / (run[i]['t'] - run[i - 1]['t'])) for i in range(1, len(run))]
    moving = [t for t, v in caps if v > 5]
    t0, t1 = moving[0], moving[-1]
    print(path, f'move {t0:.2f}..{t1:.2f}s  steady capsule speed median {st.median(v for t, v in caps if t0 + 0.6 < t < t1):.0f} cm/s')
    # acceleration: time to 95% of steady speed
    steady = st.median(v for t, v in caps if t0 + 0.6 < t < t1)
    t95 = next(t for t, v in caps if t >= t0 and v >= 0.95 * steady)
    print(f'  accel time to 95%: {t95 - t0:.2f}s')
    for b in ('ball_l', 'ball_r', 'foot_l', 'foot_r'):
        v = [(run[i]['t'], hd(run[i][b], run[i - 1][b]) / (run[i]['t'] - run[i - 1]['t'])) for i in range(1, len(run))]
        sm = [(v[i][0], (v[i - 1][1] + v[i][1] + v[i + 1][1]) / 3) for i in range(1, len(v) - 1)]
        wins = []
        t = t0
        while t + 0.4 <= t1 + 0.01:
            seg = [x for tt, x in sm if t <= tt < t + 0.4]
            capseg = [x for tt, x in caps if t <= tt < t + 0.4]
            if seg:
                wins.append((round(t - t0, 1), round(min(seg)), round(st.mean(capseg))))
            t += 0.4
        print(f'  {b}: per-0.4s window (t, min foot speed, mean capsule speed) {wins}')
    hs = {b: [(round(s['t'] - t1, 2), round(float(s[b][2]) - float(s[b][3]), 1)) for s in run if t1 - 0.3 <= s['t'] <= t1 + 0.6]
          for b in ('ball_l', 'ball_r')}
    print('  stop heights (t rel. last move):', {b: hs[b][::3] for b in hs})

for p in sys.argv[1:]:
    main(p)
