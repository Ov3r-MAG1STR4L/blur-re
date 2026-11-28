/* Check of the drone's quaternion helpers (no game needed). Build and run (x86 tools, as build.bat):
     cl /nologo /O2 test_drone.c user32.lib && test_drone.exe
   Prints FAIL and returns 1 on any mismatch. */
#include "photocam.c"

static int fails = 0;
static void check(int ok, const char *what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what); fails += !ok; }
static int near3(const float a[3], const float b[3]) { return fabsf(a[0] - b[0]) + fabsf(a[1] - b[1]) + fabsf(a[2] - b[2]) < 1e-4f; }

int main(void)
{
    static const float X[3] = {1.f, 0.f, 0.f}, Y[3] = {0.f, 1.f, 0.f}, Z[3] = {0.f, 0.f, 1.f};
    float r[3], u[3], f[3], o[3];
    int k;
    Quat q;
    /* qbasis gives back the axes of any rotation (4 branches of the matrix -> quaternion conversion) */
    for (k = 0; k < 4; k++) {
        static const float ang[4][3] = {{0.3f, 0.2f, 0.1f}, {3.0f, 0.1f, 0.2f}, {0.2f, 3.0f, 0.4f}, {0.1f, 0.3f, 3.0f}};
        Quat t = qmul(qmul(qaxis(1.f, 0.f, 0.f, ang[k][0]), qaxis(0.f, 1.f, 0.f, ang[k][1])), qaxis(0.f, 0.f, 1.f, ang[k][2]));
        qrot(t, X, r); qrot(t, Y, u); qrot(t, Z, f);
        q = qbasis(r, u, f);
        qrot(q, X, o); check(near3(o, r), "qbasis right");
        qrot(q, Y, o); check(near3(o, u), "qbasis up");
        qrot(q, Z, o); check(near3(o, f), "qbasis forward");
    }
    /* signs used by the controls: pitch forward tilts the thrust forward, roll right to the right, yaw right turns right */
    qrot(qaxis(1.f, 0.f, 0.f, 0.3f), Y, o); check(o[2] > 0.f, "pitch + : thrust forward (+z)");
    qrot(qaxis(0.f, 0.f, 1.f, -0.3f), Y, o); check(o[0] > 0.f, "roll + (angle -) : thrust right (+x)");
    qrot(qaxis(0.f, 1.f, 0.f, 0.3f), Z, o); check(o[0] > 0.f, "yaw + : nose right (+x)");
    qrot(qaxis(1.f, 0.f, 0.f, -0.3f), Z, o); check(o[1] > 0.f, "camera tilt (angle -) : looks up");
    /* qease reaches the target */
    q = qaxis(0.f, 1.f, 0.f, 0.f);
    for (k = 0; k < 200; k++) q = qease(q, qaxis(0.f, 1.f, 0.f, 2.f), 0.1f);
    qrot(q, Z, o); qrot(qaxis(0.f, 1.f, 0.f, 2.f), Z, f); check(near3(o, f), "qease converges");
    /* trail: car went along +x for 20 m, then turned to +z for 6 m; 10 m back = on the first leg, 4 m before the turn */
    {
        float p[3], back[3], dir[3];
        trail_reset();
        for (k = 0; k <= 40; k++) { p[0] = k * 0.5f; p[1] = 0.f; p[2] = 0.f; trail_add(p); }
        for (k = 1; k <= 12; k++) { p[0] = 20.f; p[1] = 0.f; p[2] = k * 0.5f; trail_add(p); }
        check(trail_back(p, 10.f, back, dir) && fabsf(back[0] - 16.f) < 1e-3f && fabsf(back[2]) < 1e-3f && dir[0] > 0.99f,
              "trail_back follows the path round the corner");
        check(!trail_back(p, 100.f, back, dir), "trail_back: trail too short");
        p[0] = 500.f; trail_add(p);
        check(trail_n == 1, "trail resets on a teleport");
    }
    {   /* shock camera: forward 70 deg above the heading, right axis level */
        static const float h[3] = {0.f, 0.f, -2.f};
        float e[3] = {0.f, 0.f, 0.f};
        e[1] = sinf(70.f * 0.0174533f); e[2] = -cosf(70.f * 0.0174533f);
        q = sky_look(h, 70.f);
        qrot(q, Z, f); qrot(q, X, r);
        check(near3(f, e), "sky_look: forward up 70 deg on the heading");
        check(fabsf(r[1]) < 1e-4f, "sky_look: right axis level");
    }
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
