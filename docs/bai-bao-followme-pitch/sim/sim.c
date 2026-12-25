/*
 * Mo phong che do FollowMe "Pitch" tren may tinh: kenh X bam bang yaw, kenh Y bam bang pitch.
 *
 * followmehandler.c cua firmware duoc bien dich NGUYEN BAN va goi moi 20 ms.
 * Gia tri mac dinh lay tu FollowMeSettingsSetDefaults() do uavobjgenerator sinh ra.
 * File nay chi thay the: kho UAVObject, dong ho, camera + companion, va dong hoc cua quad.
 *
 * Doc tung kich ban tu stdin, moi dong la cac cap ten=gia_tri; in mot dong JSON chi so cho moi kich ban.
 * trace=1: in them chuoi thoi gian (dong bat dau bang "#").
 */
#include "stub.h"
#include <stdio.h>
#include <stdlib.h>
#include <stabilizationdesired.h>
#include <attitudestate.h>
#include <positionstate.h>
#include <altitudeholdsettings.h>
#include <manualcontrolcommand.h>
#include <trackingdata.h>
#include <followmesettings.h>
#include <followmestatus.h>

static StabilizationDesiredData sd;
static AttitudeStateData att;
static PositionStateData pos;
static AltitudeHoldSettingsData ah;
static TrackingDataData tr;
static FollowMeSettingsData fs;
static FollowMeStatusData st;
static uint32_t tick;

typedef struct { void *p; size_t n; } obj_t;
portTickType xTaskGetTickCount(void) { return tick; }
#define OBJ(N, v) UAVObjHandle N##Handle() { static obj_t h; h.p = &v; h.n = sizeof v; return &h; } int32_t N##Initialize() { return 0; }
OBJ(StabilizationDesired, sd) OBJ(AttitudeState, att) OBJ(PositionState, pos) OBJ(AltitudeHoldSettings, ah)
OBJ(TrackingData, tr) OBJ(FollowMeSettings, fs) OBJ(FollowMeStatus, st)
int32_t UAVObjGetData(UAVObjHandle h, void *o) { obj_t *x = h; memcpy(o, x->p, x->n); return 0; }
int32_t UAVObjSetData(UAVObjHandle h, const void *o) { obj_t *x = h; memcpy(x->p, o, x->n); return 0; }
void PositionStateDownGet(float *d) { *d = pos.Down; }
void ManualControlCommandThrustGet(float *t) { *t = 0.5f; }

void followMeHandler(bool newinit);
void loadDefaults(FollowMeSettingsData *d); /* defaults.c */

#define PI 3.14159265358979
#define R(x) ((x) * PI / 180.0)

/* bo sinh ngau nhien rieng de ket qua khong phu thuoc thu vien C */
static uint64_t rs;
static double uni(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return ((rs >> 11) + 0.5) / 9007199254740992.0; }
static double gauss(void) { double a = uni(), b = uni(); return sqrt(-2 * log(a)) * cos(2 * PI * b); }

/* mot kich ban. Chi so x: kenh X (phuong vi, yaw); y: kenh Y (goc ngang, pitch) */
static struct {
    double seed, T, warm, trace;
    double az, ampx, perx, phx, rampx; /* phuong vi cua vat, do: hang + bien do * sin(2 pi t / per + pha) + ramp * t */
    double el, ampy, pery, phy, rampy; /* goc ngang cua vat */
    double tstep, dstepx, dstepy;      /* tai tstep vat nhay them dstepx, dstepy */
    double lat, latj;                  /* tre that tu luc chup den luc FC nhan, s; latj: do lech chuan */
    double age;                        /* 1: gui tuoi anh; 0: khong gui, FC dung CameraDelay */
    double ageerr;                     /* sai so cua tuoi anh gui di, s */
    double fps, jit;                   /* toc do khung va do dao dong tuong doi cua chu ky */
    double px;                         /* nhieu tam bbox, px (anh 640x480) */
    double drop, occ0, occ1;           /* xac suat khung khong thay vat; che khuat tu occ0 den occ1 */
    double g;                          /* he so FOV, ca hai chieu: tan(FOV dat/2) / tan(FOV that/2) */
    double tilt, tiltset;              /* goc gan that / goc khai bao */
    double kpa, tauq, taur;            /* vong tu the: P goc; hang so thoi gian vong toc do roll/pitch va yaw */
    double roll;                       /* 0: khung thu khoa roll; 1: roll tu do, vong tu the giu 0 */
    double free, dist, dh, vox, voy;   /* 1: bay tu do o do cao ly tuong; vat cach dist, cao hon dh, chay vox (ra xa), voy (ngang), m, m/s */
    double ykp, ykd, kp, kd, ft, delay;/* < 0: giu mac dinh cua firmware */
    double hold;                       /* PitchHoldTime, s; < 0: giu mac dinh cua firmware */
} P;
static const struct { const char *n; double *v; double d; } par[] = {
#define A(x, d) { #x, &P.x, d }
    A(seed, 1), A(T, 30), A(warm, 10), A(trace, 0),
    A(az, 0), A(ampx, 0), A(perx, 0), A(phx, 0), A(rampx, 0), A(el, 0), A(ampy, 0), A(pery, 0), A(phy, 0), A(rampy, 0),
    A(tstep, 1e9), A(dstepx, 0), A(dstepy, 0), A(lat, 0.2), A(latj, 0), A(age, 1), A(ageerr, 0), A(fps, 8), A(jit, 0.15), A(px, 0),
    A(drop, 0), A(occ0, -1), A(occ1, -1), A(g, 1), A(tilt, 0), A(tiltset, 0), A(kpa, 2.5), A(tauq, 0.08), A(taur, 0.15), A(roll, 0),
    A(free, 0), A(dist, 3), A(dh, 0), A(vox, 0), A(voy, 0),
    A(ykp, -1), A(ykd, -1), A(kp, -1), A(kd, -1), A(ft, -1), A(delay, -1), A(hold, -1),
};
#define NPAR (sizeof par / sizeof par[0])

/* huong (phuong vi, goc ngang) -> toa do anh chuan hoa cua camera that; viet doc lap voi firmware.
 * off: goc giua truc camera va tia nhin, do */
static bool project(double az, double el, double yaw, double pitch, double roll, double tilt, double *X, double *Y, double *off)
{
    double v0 = cos(R(el)) * cos(R(az - yaw)), v1 = cos(R(el)) * sin(R(az - yaw)), v2 = -sin(R(el));
    double a  = R(pitch), f = cos(a) * v0 - sin(a) * v2, d = sin(a) * v0 + cos(a) * v2, t;
    a  = R(roll); t = v1; v1 = cos(a) * t + sin(a) * d; d = -sin(a) * t + cos(a) * d;
    a  = R(tilt); t = f; f = cos(a) * t - sin(a) * d; d = sin(a) * t + cos(a) * d;

    *X = v1 / f / tan(R(27));
    *Y = d / f / tan(R(20.5));
    if (off) { *off = atan2(hypot(v1, d), f) * 180 / PI; }
    return f > 0 && fabs(*X) <= 1 && fabs(*Y) <= 1;
}

/* chi so cua mot kenh */
typedef struct { double se, emax, over, settle, acc, ss, cc, sy, cy, dev; long n, na; double e0, u0; } axis_t;
static void axisAdd(axis_t *a, double t, double e, double ang, double per, double ph, double tref)
{
    if (t >= tref) {
        if (a->e0 == 0) { a->e0 = e; }
        if (e * a->e0 < 0 && fabs(e) > a->over) { a->over = fabs(e); }
        if (fabs(e) > 0.05 * fabs(a->e0)) { a->settle = t - tref; }
        if (fabs(e) > a->dev) { a->dev = fabs(e); }
    }
    if (t > P.warm) {
        double w = per > 0 ? 2 * PI * t / per + R(ph) : 0;
        a->se += e * e; a->n++;
        if (fabs(e) > a->emax) { a->emax = fabs(e); }
        a->sy += ang * sin(w); a->ss += sin(w) * sin(w); a->cy += ang * cos(w); a->cc += cos(w) * cos(w);
    }
}
static void axisPrint(const char *k, const axis_t *a, double per)
{
    double s = a->ss > 0 ? a->sy / a->ss : 0, c = a->cc > 0 ? a->cy / a->cc : 0;
    printf("\"rms%s\":%.5f,\"max%s\":%.5f,\"over%s\":%.5f,\"settle%s\":%.3f,\"dev%s\":%.5f,\"acc%s\":%.5f,\"amp%s\":%.6f,\"ph%s\":%.4f,", k, sqrt(a->se / fmax(1, a->n)), k, a->emax,
           k, a->over, k, a->settle, k, a->dev, k, sqrt(a->acc / fmax(1, a->na)), k, per > 0 ? hypot(s, c) : 0, k, per > 0 ? atan2(c, s) * 180 / PI : 0);
}

static void run(void)
{
    typedef struct { double t, cap, x, y; bool ok; } frame_t;
    static frame_t Q[256];
    int qh = 0, qn = 0;
    double p = 0, q = 0, r = 0, ro = 0, th = 0, ps = 0;             /* toc do goc than; roll, pitch, yaw */
    double x = 0, y = 0, vx = 0, vy = 0, next = 0, prev = 0, tEnd = P.T, dmin = 1e9, d = P.dist;
    double so = 0, mo = 0, sr = 0, mr = 0, vis = 0, trk = 0; long n = 0, nh = 0, na = 0;
    double tref = P.tstep < 1e8 ? P.tstep : 0;
    axis_t ax = { 0 }, ay = { 0 };
    bool first = true;

    rs = 88172645463325252ull ^ ((uint64_t)P.seed * 0x9E3779B97F4A7C15ull);
    for (int i = 0; i < 20; i++) { uni(); }
    memset(&tr, 0, sizeof tr); memset(&att, 0, sizeof att); memset(&sd, 0, sizeof sd); memset(&pos, 0, sizeof pos);
    loadDefaults(&fs);
    fs.CameraFOV.Horizontal = 2 * atan(P.g * tan(R(27))) * 180 / PI;
    fs.CameraFOV.Vertical   = 2 * atan(P.g * tan(R(20.5))) * 180 / PI;
    fs.CameraTilt = P.tiltset;
    if (P.ykp >= 0) { fs.YawPID.Kp = P.ykp; }
    if (P.ykd >= 0) { fs.YawPID.Kd = P.ykd; }
    if (P.kp >= 0) { fs.PitchKp = P.kp; }
    if (P.kd >= 0) { fs.PitchKd = P.kd; }
    if (P.ft >= 0) { fs.FilterTime = P.ft; }
    if (P.delay >= 0) { fs.CameraDelay = P.delay * 1000 + 0.5; }
    if (P.hold >= 0) { fs.PitchHoldTime = P.hold * 1000 + 0.5; }

    for (long ms = 0; ms < P.T * 1000; ms++) {
        double t = ms * 1e-3, E, Az, X, Y, off;
        tick = 100000 + ms;
        if (P.free) {
            double dx = P.dist * cos(R(P.az)) + P.vox * t - x, dy = P.dist * sin(R(P.az)) + P.voy * t - y;
            d = hypot(dx, dy);
            if (d < 0.3) { tEnd = t; break; } /* toi sat vat */
            E = atan2(P.dh, d) * 180 / PI; Az = atan2(dy, dx) * 180 / PI;
        } else {
            Az = P.az + P.rampx * t + (P.perx > 0 ? P.ampx * sin(2 * PI * t / P.perx + R(P.phx)) : 0) + (t >= P.tstep ? P.dstepx : 0);
            E  = P.el + P.rampy * t + (P.pery > 0 ? P.ampy * sin(2 * PI * t / P.pery + R(P.phy)) : 0) + (t >= P.tstep ? P.dstepy : 0);
        }

        if (t >= next) { /* chup anh */
            frame_t *f = &Q[(qh + qn++) % 256];
            next += (1 / P.fps) * (1 + P.jit * (2 * uni() - 1));
            f->cap = t;
            f->t   = t + fmax(0.02, P.lat + P.latj * gauss());
            if (qn > 1) { f->t = fmax(f->t, Q[(qh + qn - 2) % 256].t); }
            f->ok  = project(Az, E, ps, th, ro, P.tilt, &f->x, &f->y, NULL);
            f->x  += P.px * gauss() / 320;
            f->y  += P.px * gauss() / 240;
            if (uni() < P.drop || (t >= P.occ0 && t < P.occ1)) { f->ok = false; }
        }
        if (qn && t >= Q[qh].t) { /* FC nhan khung TRACK */
            frame_t *f = &Q[qh];
            tr.RxFrames++;
            tr.Valid = f->ok ? TRACKINGDATA_VALID_TRUE : TRACKINGDATA_VALID_FALSE;
            tr.X = f->x; tr.Y = f->y; tr.Confidence = 0.9f; tr.TrackId = 1;
            /* PROTOCOL.md: buoc 5 ms, 1..255 */
            tr.Age = P.age ? 5 * (uint16_t)fmin(255, fmax(1, floor((t - f->cap + P.ageerr) / 0.005 + 0.5))) : 0;
            qh = (qh + 1) % 256; qn--;
        }
        att.Roll = ro; att.Pitch = th; att.Yaw = remainder(ps, 360);
        if (ms % 20 == 0) {
            followMeHandler(first);
            first = false;
            /* gia toc cua lenh: dao ham lenh toc do yaw, va dao ham toc do diem dat pitch, do/s^2 */
            double uy = (sd.Pitch - prev) / 0.02;
            if (t > P.warm) {
                ax.acc += pow((sd.Yaw - ax.u0) / 0.02, 2); ay.acc += pow((uy - ay.u0) / 0.02, 2); ax.na++; ay.na++;
                na++; trk += st.State == FOLLOWMESTATUS_STATE_TRACKING;
            }
            ax.u0 = sd.Yaw; ay.u0 = uy; prev = sd.Pitch;
        }

        /* outerloop.c voi ForceRollPitchDuringYawTransition = True (mac dinh): sai so tung goc Euler, chi co P.
         * Vong toc do than xap xi bac nhat, roi dong hoc Euler */
        double er = 0 - ro, ep = sd.Pitch - th, dr, dth, dps;
        q += (P.kpa * ep - q) * 1e-3 / P.tauq;
        r += (sd.Yaw - r) * 1e-3 / P.taur;
        if (P.roll) {
            p  += (P.kpa * er - p) * 1e-3 / P.tauq;
            dr  = p + tan(R(th)) * (q * sin(R(ro)) + r * cos(R(ro)));
            dth = q * cos(R(ro)) - r * sin(R(ro));
            dps = (q * sin(R(ro)) + r * cos(R(ro))) / cos(R(th));
        } else { /* khung giu roll = 0 */
            dr = 0; dth = q; dps = r / cos(R(th));
        }
        ro += dr * 1e-3; th += dth * 1e-3; ps += dps * 1e-3;
        if (P.free) { /* luc nang bu dung trong luong */
            double af = -9.81 * tan(R(th)), as = 9.81 * tan(R(ro)) / cos(R(th));
            vx += (af * cos(R(ps)) - as * sin(R(ps))) * 1e-3; vy += (af * sin(R(ps)) + as * cos(R(ps))) * 1e-3;
            x  += vx * 1e-3; y += vy * 1e-3;
        }

        bool in = project(Az, E, ps, th, ro, P.tilt, &X, &Y, &off);
        axisAdd(&ax, t, P.free ? remainder(Az - ps, 360) : Az - ps, ps, P.perx, P.phx, tref);
        axisAdd(&ay, t, E - P.tilt - th, th, P.pery, P.phy, tref);
        nh++; vis += in; if (d < dmin) { dmin = d; }
        if (t > P.warm) { so += off * off; sr += ro * ro; n++; if (off > mo) { mo = off; } }
        if (fabs(ro) > mr) { mr = fabs(ro); }
        if (P.trace && ms % 20 == 0) {
            printf("# %.3f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.5f %.5f %d %.4f\n", t, Az, E - P.tilt, ps, th, ro, sd.Yaw, sd.Pitch, X, Y, (int)st.State, d);
        }
    }
    printf("{");
    axisPrint("x", &ax, P.perx); axisPrint("y", &ay, P.pery);
    printf("\"off\":%.5f,\"offmax\":%.4f,\"rollrms\":%.4f,\"rollmax\":%.4f,\"vis\":%.5f,\"trk\":%.4f,\"tend\":%.3f,\"d\":%.3f,\"dmin\":%.3f,\"v\":%.3f}\n",
           sqrt(so / fmax(1, n)), mo, sqrt(sr / fmax(1, n)), mr, vis / nh, trk / fmax(1, na), tEnd, d, dmin, hypot(vx, vy));
}

/* so sanh huong tinh boi firmware voi phep chieu doc lap. In: so mau, sai so lon nhat cua firmware,
 * roi sai so lon nhat va RMS cua cach cong goc tung truc: phuong vi, goc ngang */
static void geometry(void)
{
    double worst = 0, mx = 0, my = 0, sx = 0, sy = 0; long n = 0;

    rs = 12345;
    for (int i = 0; i < 20000; i++) {
        double y = 360 * uni() - 180, p = 30 * uni() - 15, ro = 20 * uni() - 10, tilt = 60 * uni() - 30, az = y + 50 * uni() - 25, el = p + tilt + 36 * uni() - 18, X, Y;
        if (!project(az, el, y, p, ro, tilt, &X, &Y, NULL)) { continue; }
        memset(&tr, 0, sizeof tr); memset(&att, 0, sizeof att);
        loadDefaults(&fs); fs.FilterTime = 0; fs.CameraTilt = tilt; att.Yaw = y; att.Pitch = p; att.Roll = ro;
        tick += 1000; followMeHandler(true);
        tr.X = X; tr.Y = Y; tr.Confidence = 1; tr.Valid = TRACKINGDATA_VALID_TRUE; tr.RxFrames = 1; tr.TrackId = 0;
        tick += 20; followMeHandler(false);
        double e  = fmax(fabs(remainder(st.YawError - (az - y), 360)), fabs(st.ElevationError - (el - tilt - p)));
        double nx = fabs(remainder(atan(X * tan(R(27))) * 180 / PI - (az - y), 360)), ny = fabs(-atan(Y * tan(R(20.5))) * 180 / PI - (el - tilt - p));
        worst = fmax(worst, e); mx = fmax(mx, nx); my = fmax(my, ny); sx += nx * nx; sy += ny * ny; n++;
    }
    printf("{\"n\":%ld,\"fw\":%.5f,\"maxx\":%.3f,\"rmsx\":%.3f,\"maxy\":%.3f,\"rmsy\":%.3f}\n", n, worst, mx, sqrt(sx / n), my, sqrt(sy / n));
}

int main(int argc, char **argv)
{
    char line[4096];

    if (argc > 1 && !strcmp(argv[1], "geometry")) { geometry(); return 0; }
    while (fgets(line, sizeof line, stdin)) {
        for (size_t i = 0; i < NPAR; i++) { *par[i].v = par[i].d; }
        for (char *s = strtok(line, " \r\n"); s; s = strtok(NULL, " \r\n")) {
            char *eq = strchr(s, '=');
            size_t i;
            if (!eq) { fprintf(stderr, "sai cu phap: %s\n", s); return 1; }
            *eq = 0;
            for (i = 0; i < NPAR && strcmp(par[i].n, s); i++) {}
            if (i == NPAR) { fprintf(stderr, "khong co tham so %s\n", s); return 1; }
            *par[i].v = atof(eq + 1);
        }
        run();
    }
    return 0;
}
