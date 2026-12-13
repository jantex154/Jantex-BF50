#pragma once

#include "TubeModels.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace bf50
{

constexpr double kPi = 3.14159265358979323846;

//==============================================================================
/** Transposed direct-form II biquad in double precision. Exposes b0 and the
    first state so callers can treat its output as an affine function of the
    current input (needed by the implicit power-amp / feedback solvers).      */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }

    void setBandpass (double fs, double f0, double q, double gain) noexcept
    {
        const double w = 2.0 * kPi * f0 / fs, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        b0 = gain * al / a0; b1 = 0.0; b2 = -gain * al / a0;
        a1 = -2.0 * std::cos (w) / a0; a2 = (1.0 - al) / a0;
    }
    void setOnePoleHighpass (double fs, double fc, double gain = 1.0) noexcept
    {
        const double k = std::tan (kPi * std::min (fc, 0.45 * fs) / fs);
        b0 = gain / (1.0 + k); b1 = -b0; b2 = 0.0;
        a1 = -(1.0 - k) / (1.0 + k); a2 = 0.0;
    }
    void setLowpass2 (double fs, double fc, double q) noexcept
    {
        const double w = 2.0 * kPi * std::min (fc, 0.45 * fs) / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w), a0 = 1.0 + al;
        b0 = (1.0 - c) * 0.5 / a0; b1 = (1.0 - c) / a0; b2 = b0;
        a1 = -2.0 * c / a0; a2 = (1.0 - al) / a0;
    }
    void setHighpass2 (double fs, double fc, double q) noexcept
    {
        const double w = 2.0 * kPi * std::min (fc, 0.45 * fs) / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w), a0 = 1.0 + al;
        b0 = (1.0 + c) * 0.5 / a0; b1 = -(1.0 + c) / a0; b2 = b0;
        a1 = -2.0 * c / a0; a2 = (1.0 - al) / a0;
    }
};

//==============================================================================
/** Langmuir-style grid conduction, Ig = kg * Vgk^2 for Vgk > 0, solved in closed
    form against a Thevenin source (vth, rs) seen by the grid.                  */
struct GridConduction
{
    double u = 0, ig = 0, dudd = 1;   // u = Vgk, dudd = dVgk / d(vth - vk)
    bool conducting = false;

    inline void solve (double kg, double rs, double d) noexcept
    {
        if (d <= 0.0)
        {
            u = d; ig = 0.0; dudd = 1.0; conducting = false;
            return;
        }
        const double a  = kg * rs;
        const double sq = std::sqrt (1.0 + 4.0 * a * d);
        u = 2.0 * d / (1.0 + sq);
        ig = kg * u * u;
        dudd = 1.0 / sq;
        conducting = true;
    }
};

//==============================================================================
/** Common-cathode / cathode-follower triode stage (12AX7) solved per sample:
    plate resistor Rp to B+, cathode resistor Rk with optional bypass cap Ck
    (trapezoidal companion model), grid conduction through the source
    resistance. Unknown = total cathode current, solved by bracketed Newton.   */
class TriodeStage
{
public:
    void setup (double sampleRate, double bPlus, double rPlate, double rCathode, double cCathode, double gridK = 3.0e-4)
    {
        fs = sampleRate; vb = bPlus; rp = rPlate; rk = rCathode; ck = cCathode; kg = gridK;
        gc = ck > 0.0 ? 2.0 * ck * fs : 0.0;
        gk = 1.0 / rk + gc;
    }

    void setSupply (double bPlus) noexcept { vb = bPlus; }

    /** Solves the DC operating point with the grid held at vgDC. */
    void initDC (double vgDC, double rs)
    {
        const double gcSaved = gc;
        gc = 0.0; gk = 1.0 / rk; ieq = 0.0; ip = 1.0e-3; ig = 0.0;
        for (int i = 0; i < 8; ++i)
            process (vgDC, rs);
        gc = gcSaved; gk = 1.0 / rk + gc; ieq = gc * vk;
        idlePlate = vp; idleCathode = vk;
    }

    double process (double vth, double rs) noexcept
    {
        const auto& T = TriodeTable::get12AX7();
        double it = std::max (ip + ig, 0.0);
        double lo = 0.0, hi = 0.1;
        const double dvk = 1.0 / gk;
        GridConduction g;
        TriodeTable::Result t {};

        for (int n = 0; n < 40; ++n)
        {
            const double vkx = (it + ieq) * dvk;
            g.solve (kg, rs, vth - vkx);
            const double vpx = vb - rp * (it - g.ig);
            t = T.eval (vpx - vkx, g.u);
            const double r = t.ip + g.ig - it;

            if (r > 0.0) lo = it; else hi = it;
            if (std::abs (r) < 1.0e-11 || hi - lo < 1.0e-13)
                break;

            const double du  = -g.dudd * dvk;
            const double dig = g.conducting ? 2.0 * kg * g.u * du : 0.0;
            const double dvp = -rp * (1.0 - dig);
            const double dr  = t.dVpk * (dvp - dvk) + t.dVgk * du + dig - 1.0;

            double nx = dr < 0.0 ? it - r / dr : 0.5 * (lo + hi);
            if (! (nx > lo && nx < hi))
                nx = 0.5 * (lo + hi);
            it = nx;
        }

        vk = (it + ieq) * dvk;
        g.solve (kg, rs, vth - vk);
        ig = g.ig;
        ip = it - ig;
        vp = vb - rp * ip;
        gp = std::max (t.dVpk, 0.0);

        if (gc > 0.0)
        {
            const double ic = gc * vk - ieq;
            ieq = gc * vk + ic;
        }
        return vp;
    }

    /** Small-signal plate output resistance Rp || rp at the current point. */
    double outputResistance() const noexcept { return rp > 0.0 ? 1.0 / (1.0 / rp + gp) : 0.0; }

    double vp = 0, vk = 0, ip = 1.0e-3, ig = 0, gp = 0;
    double idlePlate = 0, idleCathode = 0;

private:
    double fs = 48000, vb = 300, rp = 100e3, rk = 820, ck = 0, kg = 3.0e-4;
    double gc = 0, gk = 1, ieq = 0;
};

//==============================================================================
/** Source (v, rs) -> series C -> node -> Rleak -> AC ground.  Gives the
    Thevenin equivalent at the node for a grid, accepts the grid current, and
    commits the capacitor state (trapezoidal).  Trial solves are side-effect
    free until commit() so implicit outer loops can re-evaluate freely.       */
struct CouplingRC
{
    double fs = 48000, c = 22e-9, rleak = 1e6;
    double hist = 0;
    double v0 = 0, v1 = 0, z11 = 0, z01 = 0, gc = 0;

    void setup (double sampleRate, double cap, double leak) { fs = sampleRate; c = cap; rleak = leak; gc = 2.0 * c * fs; hist = 0; }

    inline void solve (double v, double rs) noexcept
    {
        const double gs = 1.0 / rs, gl = 1.0 / rleak;
        const double a11 = gs + gc, a12 = -gc, a22 = gc + gl;
        const double det = a11 * a22 - a12 * a12;
        const double r0 = gs * v + hist, r1 = -hist;
        v0 = (r0 * a22 - a12 * r1) / det;
        v1 = (a11 * r1 - a12 * r0) / det;
        z11 = a11 / det;
        z01 = -a12 / det;
    }
    inline void inject (double ig) noexcept { v0 -= z01 * ig; v1 -= z11 * ig; }
    inline void commit() noexcept
    {
        const double vc = v0 - v1;
        const double ic = gc * vc - hist;
        hist = gc * vc + ic;
    }
};

//==============================================================================
/** Small dense modified-nodal-analysis network of resistors, capacitors
    (trapezoidal companions) and Norton sources. The inverse is rebuilt only
    when component values change (pots).                                     */
template <int N, int MaxR = 16, int MaxC = 8, int MaxS = 4>
class LinearNetwork
{
public:
    void clear (double sampleRate) { fs = sampleRate; nr = nc = ns = 0; }
    int  addR (int a, int b, double r)           { res[(size_t) nr] = { a, b, 1.0 / std::max (r, 1.0e-3) }; return nr++; }
    void addC (int a, int b, double c)           { cap[(size_t) nc++] = { a, b, 2.0 * c * fs, 0.0 }; }
    void addSource (int a, double rSeries)       { src[(size_t) ns++] = { a, 1.0 / rSeries }; }
    void setR (int index, double r)              { res[(size_t) index].g = 1.0 / std::max (r, 1.0e-3); }

    void build()
    {
        std::array<std::array<double, 2 * N>, N> m {};
        auto stamp = [&m] (int a, int b, double g)
        {
            if (a >= 0) m[(size_t) a][(size_t) a] += g;
            if (b >= 0) m[(size_t) b][(size_t) b] += g;
            if (a >= 0 && b >= 0) { m[(size_t) a][(size_t) b] -= g; m[(size_t) b][(size_t) a] -= g; }
        };
        for (int i = 0; i < nr; ++i) stamp (res[(size_t) i].a, res[(size_t) i].b, res[(size_t) i].g);
        for (int i = 0; i < nc; ++i) stamp (cap[(size_t) i].a, cap[(size_t) i].b, cap[(size_t) i].g);
        for (int i = 0; i < ns; ++i) stamp (src[(size_t) i].a, -1, src[(size_t) i].g);

        for (int i = 0; i < N; ++i)
            m[(size_t) i][(size_t) (N + i)] = 1.0;

        for (int col = 0; col < N; ++col)
        {
            int piv = col;
            for (int r = col + 1; r < N; ++r)
                if (std::abs (m[(size_t) r][(size_t) col]) > std::abs (m[(size_t) piv][(size_t) col])) piv = r;
            std::swap (m[(size_t) col], m[(size_t) piv]);
            const double inv = 1.0 / m[(size_t) col][(size_t) col];
            for (auto& v : m[(size_t) col]) v *= inv;
            for (int r = 0; r < N; ++r)
            {
                if (r == col) continue;
                const double f = m[(size_t) r][(size_t) col];
                if (f != 0.0)
                    for (int k = 0; k < 2 * N; ++k)
                        m[(size_t) r][(size_t) k] -= f * m[(size_t) col][(size_t) k];
            }
        }
        for (int r = 0; r < N; ++r)
            for (int k = 0; k < N; ++k)
                inv_[(size_t) r][(size_t) k] = m[(size_t) r][(size_t) (N + k)];
    }

    /** Open-circuit solve with the given source voltages. */
    inline void solve (const double* sourceVoltages) noexcept
    {
        std::array<double, N> rhs {};
        for (int i = 0; i < ns; ++i)
            rhs[(size_t) src[(size_t) i].a] += src[(size_t) i].g * sourceVoltages[i];
        for (int i = 0; i < nc; ++i)
        {
            const auto& c = cap[(size_t) i];
            if (c.a >= 0) rhs[(size_t) c.a] += c.h;
            if (c.b >= 0) rhs[(size_t) c.b] -= c.h;
        }
        for (int r = 0; r < N; ++r)
        {
            double acc = 0.0;
            for (int k = 0; k < N; ++k) acc += inv_[(size_t) r][(size_t) k] * rhs[(size_t) k];
            x[(size_t) r] = acc;
        }
    }

    /** Current drawn out of node n (e.g. by a conducting grid). */
    inline void drawCurrent (int n, double i) noexcept
    {
        for (int r = 0; r < N; ++r) x[(size_t) r] -= inv_[(size_t) r][(size_t) n] * i;
    }

    inline double resistanceAt (int n) const noexcept { return inv_[(size_t) n][(size_t) n]; }
    inline double voltage (int n) const noexcept { return x[(size_t) n]; }

    inline void commit() noexcept
    {
        for (int i = 0; i < nc; ++i)
        {
            auto& c = cap[(size_t) i];
            const double v = (c.a >= 0 ? x[(size_t) c.a] : 0.0) - (c.b >= 0 ? x[(size_t) c.b] : 0.0);
            const double ic = c.g * v - c.h;
            c.h = c.g * v + ic;
        }
    }

    void resetState() noexcept { for (int i = 0; i < nc; ++i) cap[(size_t) i].h = 0.0; x.fill (0.0); }

private:
    struct R { int a, b; double g; };
    struct C { int a, b; double g, h; };
    struct S { int a; double g; };
    double fs = 48000;
    std::array<R, MaxR> res {};
    std::array<C, MaxC> cap {};
    std::array<S, MaxS> src {};
    int nr = 0, nc = 0, ns = 0;
    std::array<std::array<double, N>, N> inv_ {};
    std::array<double, N> x {};
};

} // namespace bf50
