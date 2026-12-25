"""Chay moi thi nghiem cua bai bao. Dung: python experiments.py <duong dan toi sim> [thu muc hinh]"""
import json, os, pickle, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import model
sim, out = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'hinh')
POOL = ThreadPoolExecutor(4)
W8 = np.array([2 * np.pi / 8])


def chunk(cases):
    txt = '\n'.join(' '.join(f'{k}={v}' for k, v in c.items()) for c in cases) + '\n'
    res, cur = [], []
    for l in subprocess.run([sim], input=txt, capture_output=True, text=True, check=True).stdout.splitlines():
        if l.startswith('#'):
            cur.append([float(x) for x in l[1:].split()])
        else:
            d = json.loads(l)
            if cur: d['trace'] = np.array(cur)
            cur = []; res.append(d)
    assert len(res) == len(cases)
    return res


def run(cases):
    """Cac kich ban doc lap nen chia cho 4 tien trinh; thu tu ket qua giu nguyen."""
    n = max(4, len(cases) // 16)
    return sum(POOL.map(chunk, [cases[i:i + n] for i in range(0, len(cases), n)]), [])


def mc(case, n=30):
    r = run([dict(case, seed=s + 1) for s in range(n)])
    return {k: (float(np.mean([x[k] for x in r])), float(np.std([x[k] for x in r], ddof=1))) for k in r[0]}


def pick(d, *ks): return {k: d[k] for k in ks}


R = {'geometry': json.loads(subprocess.run([sim, 'geometry'], capture_output=True, text=True).stdout)}
VAR = {'day_du': {}, 'khong_bu_tre': dict(age=0, delay=0), 'khong_loc': dict(ft=0), 'khong_D': dict(ykd=0, kd=0), 'P_thuan': dict(age=0, delay=0, ft=0, ykd=0, kd=0)}
NEW = dict(ykd=.5, kd=1, ft=.15)                                  # bo A
STEP = dict(az=15, el=10)                                          # vat xuat hien lech ca hai chieu
ELL = dict(ampx=15, perx=8, phx=90, ampy=8, pery=8)                # vat chay theo elip
REAL = dict(px=1.5, latj=0.02, lat=0.2)
BAD = dict(lat=.35, g=1.54, tauq=.25, taur=.4)                     # truong hop xau: camera khai bao sai, quad cham

# --- E1: buoc nhay hai kenh
lats = (.1, .2, .35, .5)
R['step'] = {v: [pick(r, 'overx', 'settlex', 'overy', 'settley') for r in run([dict(STEP, jit=0, lat=l, **p) for l in lats])] for v, p in VAR.items()}
# vat dang duoc bam thi nhay (bo loc khong khoi dong lai)
R['jump'] = {v: pick(run([dict(jit=0, tstep=10, warm=9.9, dstepx=15, dstepy=10, **p)])[0], 'overx', 'settlex', 'overy', 'settley') for v, p in VAR.items()}
# --- E1b: co nhieu, 30 lan
R['ablation'] = {v: dict(still=mc(dict(az=5, el=5, **REAL, **p)), ell=mc(dict(ELL, **REAL, **p)), bad=mc(dict(STEP, px=4, latj=.02, **{**BAD, 'g': 1.3}, **p))) for v, p in VAR.items()}
R['new'] = dict(still=mc(dict(az=5, el=5, **REAL, **NEW)), ell=mc(dict(ELL, **REAL, **NEW)), bad=mc(dict(STEP, px=4, latj=.02, **{**BAD, 'g': 1.3}, **NEW)))
# --- E2: dap ung tan so, hai kenh cung luc
pers = [3, 4, 5, 6, 8, 10, 12, 16, 20, 30, 40]
f = run([dict(ampx=3, perx=p, phx=90, ampy=3, pery=p, jit=0, T=30 + 6 * p, warm=30) for p in pers])
R['freq'] = [dict(axis=a, per=p, amp=r['amp' + a] / 3, phase=r['ph' + a], err=r['rms' + a] / (3 / 2 ** .5), mamp=float(abs(m)), mphase=float(np.degrees(np.angle(m))), merr=float(abs(1 - m)))
             for a in 'xy' for p, r in zip(pers, f) for m in [model.closed(a, np.array([2 * np.pi / p]))[0]]]
P = np.linspace(3, 14, 5501)
R['cross1'] = {a: float(P[np.argmin(abs(abs(1 - model.closed(a, 2 * np.pi / P)) - 1))]) for a in 'xy'}
x, v = model.estimator(W8, .125, .2, .25)
deg = lambda z: float(np.degrees(np.angle(z))[0])
kp, kd = model.pitch(W8, 1, .5); kp0, kd0 = model.pitch(W8, 1, .5, kpa=1e6, tauq=1e-9)
yp, yd = model.yaw(W8, 1, .2)
R['phase8'] = dict(uoc_luong=deg(x), x_vong_yaw=deg((yp * x + yd * v) / x), y_luat=deg((kp0 * x + kd0 * v) / x), y_tu_the=deg((kp * x + kd * v) / (kp0 * x + kd0 * v)))
# --- vat chay deu
R['ramp'] = dict(x={str(k): run([dict(rampx=5, az=-20, T=14, warm=10, ykd=k)])[0]['rmsx'] for k in (0, .2, .5, 1)},
                 y={str(k): run([dict(rampy=2, el=-15, T=14, warm=9, kd=k)])[0]['rmsy'] for k in (0, .5, 1)})
sp = list(range(8, 46))
R['vmax'] = {n: max([s for s, r in zip(sp, run([dict(rampx=s, T=15, warm=8, lat=l, **p) for s in sp])) if r['vis'] == 1], default=0)
             for n, l, p in (('mac_dinh_0.2', .2, {}), ('mac_dinh_0.35', .35, {}), ('A_0.2', .2, NEW), ('A_0.35', .35, NEW))}
# --- E3: ban do on dinh, hai kenh cung chay
gs = np.round(np.arange(.5, 3.51, .1), 2); ds = np.round(np.arange(-.3, .81, .05), 3)
M = {}
for name, lat in (('0.2', .2), ('0.35', .35)):
    D = ds[ds < lat - .004]
    r = run([dict(az=2, el=2, jit=0, lat=lat, g=g, ageerr=-d, T=60, warm=45) for g in gs for d in D])
    for a in 'xy':
        e = np.array([q['max' + a] for q in r]).reshape(len(gs), len(D)); s = e < .1
        th = np.array([model.stable(a, gs, d, tau=lat) for d in D]).T
        M[a + name] = dict(ds=D, e=e, th=th)
        R[f'stab_{a}{name}'] = dict(dong_y=float((s == th).mean()), n=int(s.size), khac=[(float(gs[i]), float(D[j]), bool(s[i, j])) for i, j in zip(*np.where(s != th))],
                                    g_nho_nhat_dao_dong=float(gs[np.where(~s)[0].min()]) if (~s).any() else None)
R['gcrit'] = {a: {str(t): model.g_critical(a, 0, tau=t) for t in (.1, .2, .35, .5)} for a in 'xy'}
R['gcrit_A'] = {a: model.g_critical(a, 0, tau=.35, Tf=NEW['ft'], Kd=NEW['ykd' if a == 'x' else 'kd']) for a in 'xy'}
R['nocomp_crit'] = {a: {str(gg): float(next((t for t in np.arange(.02, 3, .02) if not model.stable(a, gg, t, tau=t)), 99)) for gg in (1., 1.54)} for a in 'xy'}
# kiem bang mo phong: bien do o hai cua so 15 s, som va muon; ti so < 1 la tat dan
def decay(c): r = run([dict(c, T=60, warm=45), dict(c, T=135, warm=120)]); return {a: [r[0]['max' + a], r[1]['max' + a]] for a in 'xy'}
R['nocomp_sim'] = {str(g): {str(l): decay(dict(az=2, el=2, jit=0, lat=l, g=g, age=0, delay=0)) for l in L} for g, L in ((1, (.9, .95, 1, 1.05, 1.1)), (1.54, (.45, .5, .55, .6, .65)))}
R['over_g'] = {str(g): [pick(r, 'overx', 'overy') for r in run([dict(STEP, jit=0, lat=.35, g=g, ageerr=-d) for d in (0, .1, .17)])] for g in (.8, 1, 1.2, 1.54)}
# --- tuong tac hai kenh: mot kenh nhay, do nhieu loan o kenh kia
# vat dang chay theo elip; so voi cung quy dao nhung khong nhay. Nhay luc vat o cao nhat va chay ngang nhanh nhat
def couple(**k):
    c = dict(ELL, tstep=26, T=36, trace=1, jit=0, **k)
    o, a, b = [r['trace'] for r in run([c, dict(c, dstepx=10), dict(c, dstepy=5)])]
    return dict(y_khi_x_nhay=float(abs(a[:, 4] - o[:, 4]).max()), x_khi_y_nhay=float(abs(b[:, 3] - o[:, 3]).max()), roll=float(abs(a[:, 5]).max()),
                x_nhay=float(abs(a[:, 3] - o[:, 3]).max()), y_nhay=float(abs(b[:, 4] - o[:, 4]).max()))
R['couple'] = {'khoa_roll': couple(), 'roll_tu_do': couple(roll=1), 'g1.54': couple(g=1.54), 'tilt_sai_10': couple(tilt=10), 'khong_bu_tre': couple(age=0, delay=0)}
# roll tu do, vat chay ngang deu omega o goc ngang el: phi = omega tan(theta) / Kphi, sai so pitch = omega sin(phi) / Ktheta
R['roll_ramp'] = [dict(el=e, roll=r['rollmax'], ey=r['rmsy'], phi=float(phi), ey_lt=float(10 * np.sin(np.radians(phi)) / 2.5))
                  for e, r in zip((5, 10, 14), run([dict(rampx=10, el=e, roll=1, jit=0, T=30, warm=25) for e in (5, 10, 14)])) for phi in [10 * np.tan(np.radians(e)) / 2.5]]
R['ell_roll'] = [pick(r, 'rmsx', 'rmsy', 'off', 'rollmax') for r in run([dict(ELL, jit=0, roll=k) for k in (0, 1)])]
# chay rieng tung kenh so voi chay cung luc
R['separate'] = [pick(r, 'rmsx', 'rmsy') for r in run([dict(ELL, jit=0), dict(ELL, jit=0, ampy=0), dict(ELL, jit=0, ampx=0)])]
# --- do nhay theo gia dinh ve quad
R['plant'] = [dict(tauq=q, taur=t, kpa=k, **{n + a: r[n + a] for r, n in ((o, 'over'), (m, 'rms')) for a in 'xy'}, over_ncx=u['overx'], over_ncy=u['overy'])
              for q, t, k in ((.04, .08, 2.5), (.08, .15, 2.5), (.15, .25, 2.5), (.25, .4, 2.5), (.08, .15, 4.))
              for o, u, m in [run([dict(STEP, jit=0, lat=.35, tauq=q, taur=t, kpa=k), dict(STEP, jit=0, lat=.35, tauq=q, taur=t, kpa=k, age=0, delay=0), dict(ELL, jit=0, T=78, warm=30, tauq=q, taur=t, kpa=k)])]]
# --- E4: danh doi. Hai kenh doc lap nen quet cung luc
PAR = []
for ft in (.15, .25, .4):
    for kp_ in (.5, 1, 1.5, 2, 3):
        for kd_ in (0, .2, .5, .75, 1):
            c = dict(ykp=kp_, ykd=kd_, kp=kp_, kd=kd_, ft=ft)
            m, s = mc(dict(ELL, **REAL, **c), 6), mc(dict(az=5, el=5, **REAL, **c), 6); b = run([dict(STEP, jit=0, **BAD, **c)])[0]
            PAR += [dict(axis=a, kp=kp_, kd=kd_, ft=ft, rms=m['rms' + a][0], acc=s['acc' + a][0], over=b['over' + a]) for a in 'xy']
R['pareto'] = PAR
# --- E5: tan so khung, mat khung
KE = ('rmsx', 'rmsy', 'off', 'accx', 'accy', 'trk')
R['fps'] = [dict(fps=q, **pick(mc(dict(ELL, **REAL, fps=q), 20), *KE)) for q in (2, 3, 4, 5, 6, 8, 12, 20, 30)]
R['drop'] = [dict(drop=q, **pick(mc(dict(ELL, **REAL, drop=q), 20), *KE)) for q in (0, .1, .2, .3, .5, .7)]
tr = lambda **k: run([dict(trace=1, **k)])[0]
# giu goc pitch khi mat vat trong thoi gian ngan: vat bi che tu 12 s trong d giay, giu h giay (0: ve ngang ngay)
HOLDS, LOSS = (0, 1, 2), (.5, 1, 1.5, 2, 3)
def loss(c, d, h, t0=12): return dict(c, jit=0, trace=1, occ0=t0, occ1=t0 + d, T=t0 + d + 4, hold=h)
q = iter(run([loss(dict(el=10), d, h) for d in LOSS for h in HOLDS]))                          # vat dung yen: than lac bao nhieu
R['hold_still'] = [dict(mat=d, giu=h, lac=float(np.ptp(z[z[:, 0] >= 12, 4]))) for d in LOSS for h in HOLDS for z in [next(q)['trace']]]
PH = [12 + 8 * i / 16 for i in range(16)]                                                     # vat chay elip: 16 pha, sai so kenh Y tu luc mat toi 2 s sau khi thay lai
q = iter(run([loss(ELL, d, h, t) for d in LOSS for h in HOLDS for t in PH]))
R['hold_ell'] = [dict(mat=d, giu=h, rmsy=float(np.sqrt(np.mean(np.concatenate([(z[k, 2] - z[k, 4]) ** 2 for t in PH for z in [next(q)['trace']] for k in [(z[:, 0] >= t) & (z[:, 0] <= t + d + 2)]]))))) for d in LOSS for h in HOLDS]
FREE = [dict(dh=1), dict(dh=.3), dict(dh=0), dict(dh=-.3), dict(dh=-1), dict(dh=0, vox=.5), dict(dh=0, voy=.5)]
T = dict(step={v: tr(**STEP, jit=0, lat=.35, T=10, **p)['trace'] for v, p in VAR.items()},
         ell=[tr(**ELL, jit=0, T=26, **p)['trace'] for p in ({}, NEW)], occ=[tr(**ELL, jit=0, occ0=11, occ1=11 + d, T=22, **k)['trace'] for d, k in ((.25, {}), (1.5, {}), (1.5, dict(hold=0)))],
         free=[tr(free=1, roll=1, az=10, dist=3, T=6, warm=2, jit=0, **c) for c in FREE])
R['free'] = [dict(c, **pick(r, 'tend', 'd', 'v', 'rmsx', 'rollmax')) for c, r in zip(FREE, T['free'])]
json.dump(R, open(os.path.join(out, 'ket-qua.json'), 'w'), indent=1, default=float)
pickle.dump(dict(R=R, M=M, T=T, gs=gs), open(os.path.join(os.path.dirname(sim) or '.', 'data.pkl'), 'wb'))
