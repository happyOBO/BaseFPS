import math

def hdist(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])

def foot_slip(samples, bone, ref, tol=3.0, t0=0.0, t1=99.0):
    """Horizontal travel of a bone while it is within ref+tol of the floor below it (should be ~0 for a planted foot)."""
    slip = 0.0
    planted_time = 0.0
    prev = None
    for s in samples:
        if s['t'] < t0 or s['t'] > t1:
            prev = None
            continue
        p = s[bone]
        if p[3] is None:
            prev = None
            continue
        h = p[2] - p[3]
        if prev is not None and h <= ref + tol and prev[0] <= ref + tol:
            slip += hdist(p, prev[1])
            planted_time += s['t'] - prev[2]
        prev = (h, p, s['t'])
    return slip, planted_time

def speed_curve(samples):
    out = []
    for i in range(1, len(samples)):
        a, b = samples[i - 1], samples[i]
        dt = b['t'] - a['t']
        if dt > 0:
            out.append((round(b['t'], 3), round(hdist(b['cap'], a['cap']) / dt, 1)))
    return out

def heights(s):
    return {b: (round(s[b][2] - s[b][3], 2) if s[b][3] is not None else None) for b in ('foot_l', 'foot_r', 'ball_l', 'ball_r')}
