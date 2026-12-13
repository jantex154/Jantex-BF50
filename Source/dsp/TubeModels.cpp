#include "TubeModels.h"

namespace bf50
{

namespace
{
    inline double softplus (double a) noexcept
    {
        return a > 30.0 ? a : std::log1p (std::exp (a));
    }
}

//==============================================================================
double TriodeTable::koren (double vpk, double vgk) noexcept
{
    // Norman Koren's 12AX7 parameters
    constexpr double mu = 100.0, ex = 1.4, kg1 = 1060.0, kp = 600.0, kvb = 300.0;

    if (vpk <= 0.0)
        return 0.0;

    const double e1 = vpk / kp * softplus (kp * (1.0 / mu + vgk / std::sqrt (kvb + vpk * vpk)));
    return e1 > 0.0 ? 2.0 * std::pow (e1, ex) / kg1 : 0.0;
}

TriodeTable::TriodeTable()
{
    nx = (int) (vpkMax / vpkStep) + 2;
    ny = (int) ((vgkMax - vgkMin) / vgkStep) + 2;
    table.resize ((size_t) nx * (size_t) ny);

    for (int y = 0; y < ny; ++y)
        for (int x = 0; x < nx; ++x)
            table[(size_t) y * (size_t) nx + (size_t) x] = (float) koren (x * vpkStep, vgkMin + y * vgkStep);
}

const TriodeTable& TriodeTable::get12AX7()
{
    static const TriodeTable instance;
    return instance;
}

//==============================================================================
PentodeTable::PentodeTable()
{
    const int n = (int) ((xMax - xMin) / step) + 2;
    table.resize ((size_t) n);

    for (int i = 0; i < n; ++i)
    {
        const double vg1 = xMin + i * step;
        const double e1  = vg2Nom / kp * softplus (kp * (1.0 / mu + vg1 / vg2Nom));
        table[(size_t) i] = (float) (e1 > 0.0 ? 2.0 * std::pow (e1, ex) / kg1 : 0.0);
    }
}

const PentodeTable& PentodeTable::getEL34()
{
    static const PentodeTable instance;
    return instance;
}

} // namespace bf50
