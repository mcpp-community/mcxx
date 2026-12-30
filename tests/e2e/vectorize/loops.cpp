// Apache License 2.0, see LICENSE-APACHE
// Copyright (c) 2026 mcpp-community

#include <climits>
#include <cstddef>
#include <cstdio>
#include <initializer_list>

// Running maxima and minima whose result is widened after the loop, with and without the index of the extreme.
__attribute__((noinline)) long top_of(const int* a, const int* b, int n) {
    int top = INT_MIN;
    for (int i = 0; i < n; ++i) {
        int x = a[i] ^ b[i];
        top = x > top ? x : top;
    }
    return top;
}
__attribute__((noinline)) unsigned long long low_of(const int* a, int n) {
    int low = INT_MAX;
    for (int i = 0; i < n; ++i)
        if (a[i] < low) low = a[i];
    return static_cast<unsigned long long>(low);
}
__attribute__((noinline)) long first_top(const int* a, int n) {
    int top = -1;
    long at = 0;
    for (int i = 0; i < n; ++i)
        if (a[i] > top) top = a[i], at = i;
    return top * 1000L + at;
}

// The same addresses written several times in one block, in pairs and across pairs, with reads in between.
__attribute__((noinline)) void mix(double* v, const double* d) {
    v[0] += d[0], v[1] += d[1];
    v[0] *= d[2], v[1] *= d[3];
    v[2] = v[1] + d[4], v[3] = v[0] + d[5];
    v[0] -= d[6], v[1] -= d[7];
    v[3] *= d[0], v[2] *= d[1];
    v[1] += v[2], v[2] += v[1];
    v[0] += d[2], v[1] += d[3];
}

// Sums of three squares over structures, updated by every pair of them: the loops unroll and pairs of terms are packed.
struct Body {
    double x, y, z, vx, vy, vz, mass;
};
__attribute__((noinline)) void advance(Body* b, double dt) {
    for (std::size_t i = 0; i < 5; ++i)
        for (std::size_t j = i + 1; j < 5; ++j) {
            double dx = b[i].x - b[j].x, dy = b[i].y - b[j].y, dz = b[i].z - b[j].z;
            double d2 = dx * dx + dy * dy + dz * dz;
            double mag = dt / (d2 * __builtin_sqrt(d2));
            double mi = b[i].mass, mj = b[j].mass;
            b[i].vx -= dx * mj * mag, b[i].vy -= dy * mj * mag, b[i].vz -= dz * mj * mag;
            b[j].vx += dx * mi * mag, b[j].vy += dy * mi * mag, b[j].vz += dz * mi * mag;
        }
    for (std::size_t i = 0; i < 5; ++i) b[i].x += dt * b[i].vx, b[i].y += dt * b[i].vy, b[i].z += dt * b[i].vz;
}

int main() {
    static int a[4099], b[4099];
    for (int i = 0; i < 4099; ++i) a[i] = (i * 7919) % 20011 - 10000, b[i] = (i * 104729) % 9973 - 4000;
    for (int n : {0, 1, 7, 16, 33, 1000, 4099})
        std::printf("%d %ld %llu %ld\n", n, top_of(a, b, n), low_of(a, n), first_top(a, n));

    double v[4] = {1.5, -2.25, 3.0, 0.5}, d[8] = {0.5, 1.25, 1.5, 0.75, 2.0, -1.0, 0.125, 3.5};
    for (int i = 0; i < 4; ++i) mix(v, d);
    std::printf("%a %a %a %a\n", v[0], v[1], v[2], v[3]);

    Body bodies[5];
    for (int i = 0; i < 5; ++i)
        bodies[i] = {0.5 + i * 1.25, 0.25 * i * i - 1.0, 0.125 * i, 0.01 * i, -0.02 * i, 0.005, 1.0 + 0.5 * i};
    for (int step = 0; step < 1000; ++step) advance(bodies, 0.001);
    for (const Body& o : bodies) std::printf("%a %a %a %a %a %a\n", o.x, o.y, o.z, o.vx, o.vy, o.vz);
}
