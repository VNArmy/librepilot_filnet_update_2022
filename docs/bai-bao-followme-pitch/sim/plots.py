"""Ve hinh 3 den 9. Dung: python plots.py <data.pkl> <thu muc hinh>"""
import pickle, sys, os
import numpy as np
import matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter
import model
d = pickle.load(open(sys.argv[1], 'rb')); out = sys.argv[2]; R, M, T, gs = d['R'], d['M'], d['T'], d['gs']
plt.rcParams.update({'font.family': 'Times New Roman', 'mathtext.fontset': 'stix', 'font.size': 9, 'axes.grid': True, 'grid.alpha': .3, 'grid.linewidth': .5, 'axes.titlesize': 9,
                     'axes.linewidth': .6, 'lines.linewidth': 1.3, 'legend.fontsize': 8, 'legend.frameon': False, 'svg.fonttype': 'path', 'svg.hashsalt': 'fm'})
fm = FuncFormatter(lambda v, p: f'{v:g}'.replace('.', ',').replace('-', '\u2212'))
C = ['#1b4f8a', '#c0392b', '#2e7d32', '#b8860b', '#666666']
W = 3.45
NAME = dict(x='Kênh X (yaw)', y='Kênh Y (pitch)')
# cot cua chuoi thoi gian
t_, AZ, EL, YAW, PIT, ROLL, YCMD, PCMD, IX, IY, STATE, DIST = range(12)


def save(f, n):
    for a in f.axes:
        a.xaxis.set_major_formatter(fm); a.yaxis.set_major_formatter(fm); a.xaxis.set_minor_formatter('')
    f.savefig(os.path.join(out, n + '.svg'), metadata={'Date': None}); f.savefig(os.path.join(os.path.dirname(sys.argv[1]) or '.', n + '.png'), dpi=130); plt.close(f)


# hinh 3: tan so
f, ax = plt.subplots(3, 1, figsize=(W, 4.3), sharex=True, layout='constrained')
p = np.geomspace(2.8, 42, 120)
for k, c, mk in (('x', C[0], 'o'), ('y', C[1], 's')):
    m = model.closed(k, 2 * np.pi / p); F = [q for q in R['freq'] if q['axis'] == k]
    for a, y, n in zip(ax, (abs(m), np.degrees(np.unwrap(np.angle(m)[::-1])[::-1]), abs(1 - m)), ('amp', 'phase', 'err')):
        a.plot(p, y, '-', color=c, label=NAME[k]); a.plot([q['per'] for q in F], [q[n] for q in F], mk, ms=3.5, color=c, mfc='w')
for a, l in zip(ax, ('Biên độ', 'Pha (°)', 'Sai số tương đối')): a.set_ylabel(l)
ax[2].axhline(1, color='k', lw=.6, ls=':'); ax[0].legend(); ax[2].set_xscale('log'); ax[2].set_xticks([3, 4, 6, 8, 12, 20, 40]); ax[2].set_xlabel('Chu kỳ dao động của vật (s)'); save(f, 'h3-tan-so')

# hinh 4: buoc nhay hai kenh
f, ax = plt.subplots(2, 1, figsize=(W, 4.7), layout='constrained', height_ratios=[1, 1.15])
VS = [('day_du', 'Đầy đủ', '-'), ('khong_bu_tre', 'Không bù trễ', '--')]
for (k, l, s), c in zip(VS, C):
    z = T['step'][k]; a = ax[0]; a.plot(z[:, t_], z[:, YAW], s, color=c, label=l); a.plot(z[:, t_], z[:, PIT], s, color=c)
    z = z[z[:, t_] >= 0]; ax[1].plot(z[:, IX], z[:, IY], s, color=c, label=l); q = z[np.searchsorted(z[:, t_], [.5, 1, 1.5, 2])]; ax[1].plot(q[:, IX], q[:, IY], 'o', ms=3, color=c)
a = ax[0]
for y, n in ((15, 'yaw ψ'), (10, 'pitch θ')): a.axhline(y, color='k', lw=.6, ls=':'); a.text(7.9, y - .5, n, va='top', ha='right')
a.set(xlabel='Thời gian (s)', ylabel='Góc (°)', xlim=(0, 8), ylim=(0, 18), title='(a) Góc của quadrotor'); a.legend(loc='lower right')
a = ax[1]; a.plot([0], [0], '+', ms=11, color='k', mew=1); a.set(xlabel='x (nửa bề rộng ảnh)', ylabel='y (nửa chiều cao ảnh)', xlim=(-.1, .6), ylim=(.1, -.56), title='(b) Đường đi của vật trong ảnh'); a.legend(loc='lower right'); save(f, 'h4-buoc-nhay')

# hinh 5: bam vat chay theo elip, ve theo huong truc camera
f, a = plt.subplots(figsize=(W, 2.6), layout='constrained')
z = T['ell'][0]; z = z[z[:, t_] > 18]; a.plot(z[:, AZ], z[:, EL], ':', color='k', lw=1.2, label='Hướng tới vật')
for z, c, s, l in zip(T['ell'], C, ['-', '--'], ['Trục camera, mặc định', 'Trục camera, bộ A']):
    z = z[z[:, t_] > 18]; a.plot(z[:, YAW], z[:, PIT], s, color=c, label=l)
    q = z[np.searchsorted(z[:, t_], 18.5)]; a.plot([q[AZ], q[YAW]], [q[EL], q[PIT]], '-', color=c, lw=.7); a.plot([q[YAW]], [q[PIT]], 'o', ms=4, color=c); a.plot([q[AZ]], [q[EL]], 'o', ms=4, color='k')
a.set(xlabel='Phương vị (°)', ylabel='Góc ngẩng (°)', xlim=(-18, 18), ylim=(-11, 11)); f.legend(loc='outside lower center', ncol=2, columnspacing=1); save(f, 'h5-elip')

# hinh 6: ban do on dinh, tau = 0,35 s
f, ax = plt.subplots(2, 1, figsize=(W, 4.5), sharex=True, layout='constrained')
for a, k in zip(ax, 'xy'):
    q = M[k + '0.35']; X, Y = np.meshgrid(q['ds'], gs); s = q['e'] < .1
    a.plot(X[s], Y[s], 'o', ms=2.4, color=C[2], label='Mô phỏng: ổn định'); a.plot(X[~s], Y[~s], 'x', ms=3.2, color=C[1], label='Mô phỏng: dao động')
    dd = np.linspace(q['ds'][0], q['ds'][-1], 45); a.plot(dd, [model.g_critical(k, z, tau=.35) for z in dd], '-', color=C[0], label='Biên theo mô hình')
    a.axhline(1.544, color='k', lw=.7, ls=':'); a.plot([0], [1], '*', ms=8, color='k', label='Danh định', ls='')
    a.set(ylabel='Hệ số sai FOV g', title=NAME[k], ylim=(.4, 3.6))
ax[1].set_xlabel('Sai số khai báo trễ δ (s)'); f.legend(*ax[0].get_legend_handles_labels(), loc='outside lower center', ncol=2); save(f, 'h6-on-dinh')

# hinh 7: danh doi
f, ax = plt.subplots(2, 1, figsize=(W, 4.2), layout='constrained')
for a, k, dk, ak, tk in ((ax[0], 'x', .2, .5, [1, 2, 5, 10, 20]), (ax[1], 'y', .5, 1, [.2, .5, 1, 2, 5])):
    P = [q for q in R['pareto'] if q['axis'] == k]
    sc = a.scatter([q['acc'] for q in P], [q['rms'] for q in P], c=[min(q['over'], 6) for q in P], s=[{.15: 12, .25: 24, .4: 40}[q['ft']] for q in P], cmap='viridis_r', lw=.3, edgecolors='k', vmin=0, vmax=6)
    for kd, ft, t, off in ((dk, .25, 'Mặc định', (9, 7)), (ak, .15, 'A', (8, 4))):
        q = next(q for q in P if q['kp'] == 1 and q['kd'] == kd and q['ft'] == ft); a.plot(q['acc'], q['rms'], 'o', ms=9, mfc='none', mec=C[1], mew=1.3); a.annotate(t, (q['acc'], q['rms']), xytext=off, textcoords='offset points', color=C[1], fontsize=9)
    a.set_xscale('log'); a.set_xticks(tk); a.set(ylabel='Sai số bám (°, RMS)', title=NAME[k])
ax[1].set_xlabel('Gia tốc của lệnh khi vật đứng yên (°/s², RMS)'); f.colorbar(sc, ax=ax, shrink=.7).set_label('Vọt lố trường hợp xấu (°)'); save(f, 'h7-danh-doi')

# hinh 8: tan so khung va che khuat
f, ax = plt.subplots(2, 1, figsize=(W, 3.6), layout='constrained')
q = R['fps']; a = ax[0]
for k, c, mk, l in (('rmsx', C[0], 'o', 'X'), ('rmsy', C[1], 's', 'Y'), ('off', C[4], '^', 'Tổng')):
    a.errorbar([z['fps'] for z in q], [z[k][0] for z in q], [z[k][1] for z in q], fmt=mk + '-', ms=3.5, color=c, capsize=2, label=l)
a.axvspan(1.8, 3.6, color=C[3], alpha=.15, lw=0); a.text(1.88, .5, 'chu kỳ ảnh\n> ngưỡng mất vật', fontsize=7.5, color='#7a5a00'); a.set_xscale('log'); a.set_xticks([2, 3, 4, 6, 8, 12, 20, 30])
a.set(xlabel='Tần số ảnh (Hz)', ylabel='Sai số bám (°, RMS)', title='(a)', xlim=(1.8, 34), ylim=(0, 13)); a.legend(ncol=3, loc='upper right')
a = ax[1]; z = T['occ'][1]; a.plot(z[:, t_], z[:, AZ], ':', color=C[0], lw=1); a.plot(z[:, t_], z[:, EL], ':', color=C[1], lw=1)
a.plot(z[:, t_], z[:, YAW], '-', color=C[0], label='yaw ψ'); a.plot(z[:, t_], z[:, PIT], '-', color=C[1], label='pitch θ')
z = T['occ'][2]; a.plot(z[:, t_], z[:, PIT], '--', color=C[1], lw=1, label='θ, không giữ')
a.axvspan(11, 12.5, color='k', alpha=.08, lw=0); a.set(xlabel='Thời gian (s)', ylabel='Góc (°)', xlim=(9, 20), ylim=(-17, 23), title='(b)'); a.legend(ncol=2, loc='upper right'); save(f, 'h8-khung-hinh')

# hinh 9: bay tu do
f, a = plt.subplots(figsize=(W, 2.25), layout='constrained')
for z, l, c, s in zip(T['free'], ('vật cao hơn 1 m', 'cao hơn 0,3 m', 'cùng độ cao', 'thấp hơn 0,3 m', 'thấp hơn 1 m', 'cùng độ cao, ra xa 0,5 m/s'), [C[1], C[3], C[4], C[2], C[0], 'k'], ['-', '--', '-', '--', '-', ':']):
    z = z['trace']; a.plot(z[:, t_], z[:, DIST], s, color=c, label=l)
a.set(xlabel='Thời gian (s)', ylabel='Khoảng cách ngang (m)', xlim=(0, 6), ylim=(0, 12)); a.legend(fontsize=7.3, loc='upper left', labelspacing=.25); save(f, 'h9-bay-tu-do')
