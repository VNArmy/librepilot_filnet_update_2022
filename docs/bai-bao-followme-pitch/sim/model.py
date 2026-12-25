"""Mo hinh tan so cua che do FollowMe Pitch (muc 4 cua bai bao), cho hai kenh:
axis = 'x': phuong vi, bam bang yaw;  axis = 'y': goc ngang, bam bang pitch."""
import numpy as np

H = 0.02        # chu ky goi handler, s
TAU_R = 0.15    # PITCH_RATE_TAU


def hold(w):
    return np.exp(-1j * w * H / 2) * np.sinc(w * H / 2 / np.pi)


def estimator(w, T, tau, Tf, delta=0.0):
    """Bo loc alpha-beta + ngoai suy, giong nhau o hai kenh. Tra ve (goc du doan, toc do) / goc that tai bay gio.
    delta = tre that - tre khai bao."""
    p = np.exp(-T / Tf) if Tf > 0 else 0.0
    zi = np.exp(-1j * w * T)
    if Tf > 0:
        a, b = 1 - p * p, (1 - p) ** 2
        den = 1 - 2 * p * zi + p * p * zi * zi
        X, V = (a + (b - a) * zi) / den, b / T * (1 - zi) / den
    else:
        X, V = np.ones_like(zi), np.zeros_like(zi)
    # trung binh tren mot chu ky khung: tuoi u cua anh chay tu tau den tau + T
    u = (tau + T * (np.arange(64) + 0.5) / 64)[:, None]
    e = np.exp(-1j * w * u)
    horizon = np.minimum(u - delta, 0.5)
    return (X * e + V * horizon * e).mean(0), (V * e).mean(0)


def yaw(w, Kp, Kd, taur=0.15):
    """(yaw / phuong vi dich, yaw / toc do phuong vi): lenh toc do, vong toc do yaw bac nhat, tich phan."""
    s = 1j * w
    G = hold(w) / (s * (taur * s + 1))
    return Kp * G / (1 + Kp * G), Kd * G / (1 + Kp * G)


def pitch(w, Kp, Kd, kpa=2.5, tauq=0.08):
    """(pitch / goc dich, pitch / toc do goc ngang): diem dat roi rac 50 Hz, giu mau, vong tu the."""
    z, s = np.exp(1j * w * H), 1j * w
    lag = (H / (TAU_R + H)) / (1 - (1 - H / (TAU_R + H)) / z)
    F = lag * H / (1 - 1 / z)
    c = F / (1 + Kp * F / z) * hold(w) * kpa / (tauq * s * s + s + kpa)
    return Kp * c, Kd * c


DEF = dict(x=dict(Kp=1.0, Kd=0.2), y=dict(Kp=1.0, Kd=0.5))


def forward(axis, w, T=0.125, tau=0.2, Tf=0.25, Kp=None, Kd=None, delta=0.0, **plant):
    Kp = DEF[axis]['Kp'] if Kp is None else Kp
    Kd = DEF[axis]['Kd'] if Kd is None else Kd
    x, v = estimator(w, T, tau, Tf, delta)
    a, b = (yaw if axis == 'x' else pitch)(w, Kp, Kd, **plant)
    return a * x + b * v


def closed(axis, w, g=1.0, delta=0.0, **kw):
    F = forward(axis, w, delta=delta, **kw)
    return g * F / (1 - F * (np.exp(1j * w * delta) - g))


def stable(axis, g, delta, T=0.125, **kw):
    """g: mot so hay mot day. F on dinh, nen vong kin on dinh khi 1 - L khong quay quanh goc toa do."""
    w = np.linspace(1e-3, np.pi / T, 2500)
    F = forward(axis, w, delta=delta, T=T, **kw)[None, :]
    c = 1 - F * (np.exp(1j * w * delta)[None, :] - np.atleast_1d(g)[:, None])
    ph = np.unwrap(np.angle(c), axis=1)
    r = (c[:, 0].real > 0) & (abs(ph[:, -1] - ph[:, 0]) < np.pi)
    return r if np.ndim(g) else bool(r[0])


def g_critical(axis, delta, gs=np.arange(1, 12, .02), **kw):
    """g nho nhat mat on dinh theo luoi quet."""
    bad = ~stable(axis, gs, delta, **kw)
    return float(gs[bad.argmax()]) if bad.any() else np.nan
