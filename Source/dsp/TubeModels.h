#pragma once

#include <vector>
#include <cmath>
#include <algorithm>

namespace bf50
{

//==============================================================================
/** Koren 12AX7/ECC83 triode plate-current model, pre-computed into a 2-D table
    over (Vpk, Vgk) and evaluated with bilinear interpolation. The interpolant's
    exact partial derivatives are returned so Newton solvers converge on it.     */
class TriodeTable
{
public:
    struct Result { double ip, dVpk, dVgk; };

    static const TriodeTable& get12AX7();

    inline Result eval (double vpk, double vgk) const noexcept
    {
        if (vpk <= 0.0)
            return { 0.0, 0.0, 0.0 };

        const double fx = std::min (vpk, vpkMax - 1.0e-6) * invVpkStep;
        const double fy = (std::clamp (vgk, vgkMin, vgkMax - 1.0e-6) - vgkMin) * invVgkStep;
        const int ix = (int) fx;
        const int iy = (int) fy;
        const double tx = fx - ix;
        const double ty = fy - iy;

        const float* r0 = table.data() + (size_t) iy * (size_t) nx + (size_t) ix;
        const float* r1 = r0 + nx;
        const double a = r0[0], b = r0[1], c = r1[0], d = r1[1];

        const double top = a + (b - a) * tx;
        const double bot = c + (d - c) * tx;
        Result r;
        r.ip   = top + (bot - top) * ty;
        r.dVpk = ((b - a) + ((d - c) - (b - a)) * ty) * invVpkStep;
        r.dVgk = (vgk < vgkMin || vgk > vgkMax) ? 0.0 : (bot - top) * invVgkStep;

        if (vpk > vpkMax)   // linear extrapolation on plate voltage
            r.ip += r.dVpk * (vpk - (vpkMax - 1.0e-6));

        return r;
    }

    /** Direct analytic Koren evaluation (used to build the table). */
    static double koren (double vpk, double vgk) noexcept;

private:
    TriodeTable();

    static constexpr double vpkMax = 600.0, vpkStep = 1.0;
    static constexpr double vgkMin = -30.0, vgkMax = 6.0, vgkStep = 0.04;
    const double invVpkStep = 1.0 / vpkStep;
    const double invVgkStep = 1.0 / vgkStep;
    int nx = 0, ny = 0;
    std::vector<float> table;
};

//==============================================================================
/** Koren EL34 pentode. With the screen at Vg2, the Koren equation factors into
    s^ex * F(Vg1/s) * atan(Vpk/kvb) where s = Vg2 / Vg2nom, so a single 1-D table
    of F covers screen-voltage sag exactly.                                       */
class PentodeTable
{
public:
    struct Result { double ip, dVpk, dVg1; };

    static const PentodeTable& getEL34();

    inline Result eval (double vg1, double vg2, double vpk) const noexcept
    {
        if (vpk <= 0.0 || vg2 <= 1.0)
            return { 0.0, 0.0, 0.0 };

        const double s  = vg2 / vg2Nom;
        const double x  = vg1 / s;
        const double fx = (std::clamp (x, xMin, xMax - 1.0e-6) - xMin) * invStep;
        const int i = (int) fx;
        const double t = fx - i;
        const double f0 = table[(size_t) i], f1 = table[(size_t) i + 1];
        const double f  = f0 + (f1 - f0) * t;
        const double df = (x < xMin || x > xMax) ? 0.0 : (f1 - f0) * invStep;

        const double sex = std::pow (s, ex);
        const double u   = vpk / kvb;
        const double at  = std::atan (u);
        Result r;
        r.ip   = sex * f * at;
        r.dVpk = sex * f / (kvb * (1.0 + u * u));
        r.dVg1 = sex * df / s * at;
        return r;
    }

    static constexpr double vg2Nom = 450.0;

private:
    PentodeTable();

    static constexpr double mu = 11.0, ex = 1.35, kg1 = 650.0, kp = 60.0, kvb = 24.0;
    static constexpr double xMin = -250.0, xMax = 60.0, step = 0.05;
    const double invStep = 1.0 / step;
    std::vector<float> table;
};

} // namespace bf50
