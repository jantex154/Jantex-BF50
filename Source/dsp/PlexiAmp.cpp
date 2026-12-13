#include "PlexiAmp.h"

namespace bf50
{

namespace
{
    /** 1M "A" (audio) taper: 15 % resistance at mid rotation. */
    inline double audioTaper (double x01) noexcept
    {
        constexpr double b = 32.1;
        return (std::pow (b, std::clamp (x01, 0.0, 1.0)) - 1.0) / (b - 1.0);
    }
}

//==============================================================================
// Tone stack
//==============================================================================
void ToneStack::setControls (double t, double m, double lIn)
{
    t = std::clamp (t, 0.0, 1.0);
    m = std::clamp (m, 0.0, 1.0);
    const double l = std::exp ((std::clamp (lIn, 0.0, 1.0) - 1.0) * 3.4);   // log-taper bass pot

    const double b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);

    const double b2 = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4)
                    - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                    + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                    + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
                    + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                    + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);

    const double b3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
                    - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                    + m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                    + t * C1 * C2 * C3 * R1 * R3 * R4 - t * m * C1 * C2 * C3 * R1 * R3 * R4
                    + t * l * C1 * C2 * C3 * R1 * R2 * R4;

    const double a0 = 1.0;

    const double a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);

    const double a2 = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                    + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                    - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                    + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
                    + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);

    const double a3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
                    - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                    + m * (C1 * C2 * C3 * R3 * R3 * R4 + C1 * C2 * C3 * R1 * R3 * R3 - C1 * C2 * C3 * R1 * R3 * R4)
                    + l * C1 * C2 * C3 * R1 * R2 * R4 + C1 * C2 * C3 * R1 * R3 * R4;

    const double c = 2.0 * fs, c2 = c * c, c3 = c2 * c;

    const double B0 = -b1 * c - b2 * c2 - b3 * c3;
    const double B1 = -b1 * c + b2 * c2 + 3.0 * b3 * c3;
    const double B2 =  b1 * c + b2 * c2 - 3.0 * b3 * c3;
    const double B3 =  b1 * c - b2 * c2 + b3 * c3;
    const double A0 = -a0 - a1 * c - a2 * c2 - a3 * c3;
    const double A1 = -3.0 * a0 - a1 * c + a2 * c2 + 3.0 * a3 * c3;
    const double A2 = -3.0 * a0 + a1 * c + a2 * c2 - 3.0 * a3 * c3;
    const double A3 = -a0 + a1 * c - a2 * c2 + a3 * c3;

    b = { B0 / A0, B1 / A0, B2 / A0, B3 / A0 };
    a = { 1.0, A1 / A0, A2 / A0, A3 / A0 };
}

//==============================================================================
// Phase inverter
//==============================================================================
void PhaseInverter::prepare (double sampleRate)
{
    fs = sampleRate;
    vb = 330.0;
    input.setup (fs, 22e-9, 1e6);
    bCoef = 1.0 - std::exp (-1.0 / (0.05 * fs));

    bSlow = 38.0; kWarm = 38.0; i1Warm = i2Warm = 1.2e-3;

    // DC operating point: grid leaks return to the bias node B.
    for (int n = 0; n < 200; ++n)
    {
        solve (0.0, 0.0);
        kWarm = tK; i1Warm = tI1; i2Warm = tI2;
        bSlow = tK - rBias * (tI1 + tI2 + tIg);
    }
    input.hist = 0.0;
    idle1 = plate1;
    idle2 = plate2;
}

double PhaseInverter::solveIp (double rp, double vg, double k, double i0, double& tp, double& tg) const noexcept
{
    const auto& T = TriodeTable::get12AX7();
    double lo = 0.0, hi = std::max ((vb - k) / rp, 0.0);
    double i = std::clamp (i0, lo, hi);
    tp = tg = 0.0;

    for (int n = 0; n < 40; ++n)
    {
        const auto t = T.eval (vb - rp * i - k, vg - k);
        tp = t.dVpk; tg = t.dVgk;
        const double r = t.ip - i;
        if (r > 0.0) lo = i; else hi = i;
        if (std::abs (r) < 1.0e-12 || hi - lo < 1.0e-14)
            break;
        const double dr = -t.dVpk * rp - 1.0;
        double nx = i - r / dr;
        if (! (nx > lo && nx < hi))
            nx = 0.5 * (lo + hi);
        i = nx;
    }
    return i;
}

double PhaseInverter::residual (double k, double vth1, double rth1, double vg2, double& dg) noexcept
{
    GridConduction gcn;
    gcn.solve (kg, rth1, vth1 - k);
    const double vg1  = gcn.conducting ? k + gcn.u : vth1;
    const double dvg1 = gcn.conducting ? 1.0 - gcn.dudd : 0.0;

    double tp1, tg1, tp2, tg2;
    const double i1 = solveIp (rp1, vg1, k, i1Warm, tp1, tg1);
    const double i2 = solveIp (rp2, vg2, k, i2Warm, tp2, tg2);

    const double di1 = (-tp1 + tg1 * (dvg1 - 1.0)) / (1.0 + tp1 * rp1);
    const double di2 = (-tp2 - tg2) / (1.0 + tp2 * rp2);
    const double dig = gcn.conducting ? -2.0 * kg * gcn.u * gcn.dudd : 0.0;
    dg = di1 + di2 + dig - 1.0 / rTail;

    tI1 = i1; tI2 = i2; tIg = gcn.ig; tTp1 = tp1; tTp2 = tp2;
    return i1 + i2 + gcn.ig - k / rTail;
}

void PhaseInverter::solve (double vin, double fb) noexcept
{
    input.solve (vin, rSource);
    const double vth1 = bSlow + input.v1;
    const double rth1 = input.z11;
    const double vg2  = bSlow + feedbackInjection * fb;

    double lo = 0.0, hi = vb;
    double k = std::clamp (kWarm, 1.0e-6, vb - 1.0e-6);
    double dg = -1.0 / rTail;

    for (int n = 0; n < 50; ++n)
    {
        const double g = residual (k, vth1, rth1, vg2, dg);
        if (g > 0.0) lo = k; else hi = k;
        if (std::abs (g) < 1.0e-11 || hi - lo < 1.0e-10)
            break;
        double nx = dg < 0.0 ? k - g / dg : 0.5 * (lo + hi);
        if (! (nx > lo && nx < hi))
            nx = 0.5 * (lo + hi);
        k = nx;
        if (n == 49)
            residual (k, vth1, rth1, vg2, dg);
    }

    tK = k;
    input.inject (tIg);
    plate1 = vb - rp1 * tI1;
    plate2 = vb - rp2 * tI2;
    rOut1 = 1.0 / (1.0 / rp1 + std::max (tTp1, 0.0));
    rOut2 = 1.0 / (1.0 / rp2 + std::max (tTp2, 0.0));
}

void PhaseInverter::commit() noexcept
{
    input.commit();
    kWarm = tK; i1Warm = tI1; i2Warm = tI2;
    const double bNode = tK - rBias * (tI1 + tI2 + tIg);
    bSlow += (bNode - bSlow) * bCoef;
}

//==============================================================================
// Power amp
//==============================================================================
void PowerAmp::prepare (double sampleRate, const CircuitConfig& cfg)
{
    fs = sampleRate;
    raa = cfg.raa;
    rSupply = cfg.rSupply;
    iAux = cfg.iAux;
    nTubes = (double) std::max (cfg.tubesPerSide, 1);
    grid[0].setup (fs, cfg.powerGridCap, 220e3);
    grid[1].setup (fs, cfg.powerGridCap, 220e3);

    // Fixed bias set for ~35 mA idle per EL34 at nominal supply
    const auto& P = PentodeTable::getEL34();
    double lo = -120.0, hi = 0.0;
    for (int i = 0; i < 80; ++i)
    {
        const double mid = 0.5 * (lo + hi);
        if (P.eval (mid, vbNom - screenDrop, vbNom).ip > 0.035) hi = mid; else lo = mid;
    }
    bias = lo;

    const double idle = 2.0 * nTubes * P.eval (bias, vbNom - screenDrop, vbNom).ip + iAux;
    vnl = vbNom + rSupply * idle;
    vb = vbIdle = vbNom;

    kOut = std::sqrt (raa * rLoad) * 0.5;
    zRes.setBandpass (fs, 90.0, 2.0, 2.0);     // cabinet/speaker LF resonance
    zInd.setOnePoleHighpass (fs, 1700.0, 1.0); // voice-coil inductance rise
    zRes.reset(); zInd.reset();
    d = tD = 0.0;
    tItot = idle - iAux;
}

double PowerAmp::gridVoltage (int k, double drive, double rs) noexcept
{
    auto& g = grid[k];
    g.solve (drive, rs);
    // Parallel tubes on one side: each has its own grid stopper, so the pair
    // conducts like one grid with nTubes x kg behind rStopper / nTubes.
    GridConduction gcn;
    gcn.solve (kgP * nTubes, g.z11 + rStopper / nTubes, g.v1 + bias);
    g.inject (gcn.ig);
    return gcn.conducting ? gcn.u : g.v1 + bias;
}

double PowerAmp::solve (double drive1, double rs1, double drive2, double rs2) noexcept
{
    const auto& P = PentodeTable::getEL34();
    const double g1 = gridVoltage (0, drive1, rs1);
    const double g2 = gridVoltage (1, drive2, rs2);

    const double zg = 1.0 + zRes.b0 + zInd.b0;
    const double zs = zRes.z1 + zInd.z1;
    const double vg2 = vb - screenDrop;
    const double kq = raa * 0.25;
    const double nt = nTubes;

    // r(D) = N*Ia(Vb - Vh(D)) - N*Ib(Vb + Vh(D)) - D is strictly decreasing:
    // Newton safeguarded by a bracket (needed when a tube saturates or cuts off).
    double dd = d, lo = -10.0, hi = 10.0;
    PentodeTable::Result a {}, b {};
    for (int n = 0; n < 60; ++n)
    {
        const double vh = (zg * dd + zs) * kq;
        a = P.eval (g1, vg2, vb - vh);
        b = P.eval (g2, vg2, vb + vh);
        const double r = nt * (a.ip - b.ip) - dd;
        if (r > 0.0) lo = dd; else hi = dd;
        if (std::abs (r) < 1.0e-10 || hi - lo < 1.0e-12)
            break;
        const double dr = -nt * (a.dVpk + b.dVpk) * zg * kq - 1.0;
        double nx = dd - r / dr;
        if (! (nx > lo && nx < hi))
            nx = 0.5 * (lo + hi);
        dd = nx;
    }

    tD = dd;
    tItot = nt * (a.ip + b.ip);
    return -(zg * dd + zs) * kOut;   // OT secondary phased for negative feedback
}

void PowerAmp::commit() noexcept
{
    grid[0].commit();
    grid[1].commit();
    d = tD;
    zRes.process (d);
    zInd.process (d);

    // Solid-state rectifier + transformer resistance + reservoir capacitor
    vb += ((vnl - vb) / rSupply - (tItot + iAux)) / (cSupply * fs);
    vb = std::clamp (vb, 200.0, vnl);
}

//==============================================================================
// Complete amp
//==============================================================================
void PlexiAmp::prepare (double sampleRate)
{
    fs = sampleRate;

    // V1: ECC83, 100k plate, 68k grid stoppers. Cathode per CircuitConfig
    // (a shared 820R / 250uF cathode is modelled as 1640R / 125uF per half).
    v1a.setup (fs, v1Supply, 100e3, config.v1Rk, config.v1Ck);
    v1b.setup (fs, v1Supply, 100e3, config.v1Rk, config.v1Ck);
    // V2a: 100k plate, 820R cathode (unbypassed on both 1966-67 circuits)
    v2a.setup (fs, v2Supply, 100e3, 820.0, config.v2Ck);
    // V2b: direct-coupled cathode follower, 100k cathode resistor
    cf.setup (fs, v2Supply, 0.0, 100e3, 0.0);

    v1a.initDC (0.0, 68e3);
    v1b.initDC (0.0, 68e3);
    v2a.initDC (0.0, 500e3);
    cf.initDC (v2a.idlePlate, 38e3);

    toneStack.prepare (fs);
    toneStack.setComponents (config.stackSlope, config.stackTreble);
    pi.prepare (fs);
    power.prepare (fs, config);

    buildMixer();
    setControls (controls, true);

    otHighpass.setHighpass2 (fs, 32.0, 0.6);   // OT primary inductance
    otLowpass.setLowpass2 (fs, 15000.0, 0.65); // OT leakage / winding capacitance
    dcBlock.setOnePoleHighpass (fs, 6.0);
    otHighpass.reset(); otLowpass.reset(); dcBlock.reset();

    fbPrev = 0.0;
    sag = 1.0;
    sagCoef = 1.0 - std::exp (-1.0 / (0.04 * fs));

    // settle coupling capacitors
    for (int i = 0; i < 512; ++i)
        processSample (0.0);
}

void PlexiAmp::buildMixer()
{
    mixer.clear (fs);
    // High Treble channel (V1a plate = node 0)
    mixer.addSource (0, v1Rout);
    mixer.addC (0, 1, 22e-9);
    potIdx[0] = mixer.addR (1, 2, 500e3);
    potIdx[1] = mixer.addR (2, -1, 500e3);
    if (config.brightCap > 0.0)
        mixer.addC (1, 2, config.brightCap);   // bright cap across the volume pot
    mixer.addR (2, 3, 470e3);                  // mixing resistor
    mixer.addC (2, 3, config.mixerCap);        // treble bypass on the mixer
    // Normal channel (V1b plate = node 4)
    mixer.addSource (4, v1Rout);
    mixer.addC (4, 5, 22e-9);
    potIdx[2] = mixer.addR (5, 6, 500e3);
    potIdx[3] = mixer.addR (6, -1, 500e3);
    mixer.addR (6, 3, 470e3);
    mixer.build();
}

void PlexiAmp::updatePresence()
{
    // Feedback divider: NFB resistor from the 16R tap into 4.7k || (presence pot + 0.1uF)
    const double R1 = nfbResistor;
    constexpr double R2 = 4.7e3, C = 0.1e-6;
    const double rp = std::max ((1.0 - controls.presence / 10.0) * 5e3, 10.0);
    const double b0 = R2, b1 = R2 * rp * C;
    const double a0 = R1 + R2, a1 = R1 * (R2 + rp) * C + R2 * rp * C;
    const double c = 2.0 * fs;
    const double B0 = b0 + b1 * c, B1 = b0 - b1 * c, A0 = a0 + a1 * c, A1 = a0 - a1 * c;
    feedback.b0 = B0 / A0; feedback.b1 = B1 / A0; feedback.b2 = 0.0;
    feedback.a1 = A1 / A0; feedback.a2 = 0.0;
}

void PlexiAmp::setFeedbackResistor (double ohms) noexcept
{
    if (ohms == nfbResistor)
        return;
    nfbResistor = ohms;
    updatePresence();   // keeps the filter state: the change is click-free
}

void PlexiAmp::setControls (const AmpControls& c, bool force)
{
    const bool volChanged = force || c.volumeHighTreble != controls.volumeHighTreble || c.volumeNormal != controls.volumeNormal;
    const bool toneChanged = force || c.treble != controls.treble || c.middle != controls.middle || c.bass != controls.bass;
    const bool presChanged = force || c.presence != controls.presence;
    controls = c;

    if (volChanged)
    {
        const double p1 = audioTaper (c.volumeHighTreble / 10.0);
        const double p2 = audioTaper (c.volumeNormal / 10.0);
        mixer.setR (potIdx[0], std::max ((1.0 - p1) * 1e6, 50.0));
        mixer.setR (potIdx[1], std::max (p1 * 1e6, 50.0));
        mixer.setR (potIdx[2], std::max ((1.0 - p2) * 1e6, 50.0));
        mixer.setR (potIdx[3], std::max (p2 * 1e6, 50.0));
        mixer.build();
    }
    if (toneChanged)
        toneStack.setControls (c.treble / 10.0, c.middle / 10.0, c.bass / 10.0);
    if (presChanged)
        updatePresence();
}

double PlexiAmp::processSample (double x) noexcept
{
    // Supply sag propagates to the preamp / PI B+ through the dropping resistors
    sag += (power.supplyRatio() - sag) * sagCoef;
    v1a.setSupply (v1Supply * sag);
    v1b.setSupply (v1Supply * sag);
    v2a.setSupply (v2Supply * sag);
    cf.setSupply (v2Supply * sag);
    pi.setSupply (piSupply * sag);

    // ---- V1: input stages (68k grid stoppers, grid conduction)
    double src[2] = { 0.0, 0.0 };
    if (controls.inputSelect != 1) src[0] = v1a.process (x, 68e3) - v1a.idlePlate;
    if (controls.inputSelect != 0) src[1] = v1b.process (x, 68e3) - v1b.idlePlate;

    // ---- Volume pots / bright cap / mixing network, V2a grid current loads it
    mixer.solve (src);
    v2a.process (mixer.voltage (3), mixer.resistanceAt (3));
    mixer.drawCurrent (3, v2a.ig);
    mixer.commit();

    // ---- V2b cathode follower (grid draws current through V2a's plate)
    cf.process (v2a.vp, std::max (v2a.outputResistance(), 1.0e3));
    const double vts = toneStack.process (cf.vk - cf.idleCathode);

    // ---- Phase inverter + power amp + global NFB, solved implicitly for the
    //      feedback node voltage F:  F = Hfb(vout(F))   (monotone -> bracketed secant)
    const double fg = feedback.b0, fz = feedback.z1;
    auto evalAt = [&] (double f) noexcept
    {
        pi.solve (vts, f);
        return power.solve (pi.plate1 - pi.idle1, pi.rOut1, pi.plate2 - pi.idle2, pi.rOut2);
    };

    constexpr double vMax = 250.0, tol = 1.0e-6;
    double lo = fz - std::abs (fg) * vMax - 1.0e-9;
    double hi = fz + std::abs (fg) * vMax + 1.0e-9;

    double f = std::clamp (fbPrev, lo, hi);
    double v = evalAt (f);
    double r = f - (fg * v + fz);
    auto bracket = [&] (double ff, double rr) { if (rr < 0.0) lo = ff; else hi = ff; };
    bracket (f, r);

    if (std::abs (r) > tol)
    {
        double fPrev = f, rPrev = r;
        f = std::clamp (fg * v + fz, lo, hi);  // fixed-point step
        v = evalAt (f);
        r = f - (fg * v + fz);
        bracket (f, r);

        for (int n = 0; n < 40 && std::abs (r) > tol && hi - lo > 1.0e-12; ++n)
        {
            double nx = (r != rPrev) ? f - r * (f - fPrev) / (r - rPrev) : 0.5 * (lo + hi);
            if (! (nx > lo && nx < hi))
                nx = 0.5 * (lo + hi);
            fPrev = f; rPrev = r;
            f = nx;
            v = evalAt (f);
            r = f - (fg * v + fz);
            bracket (f, r);
        }
    }

    pi.commit();
    power.commit();
    fbPrev = feedback.process (v);

    return dcBlock.process (otLowpass.process (otHighpass.process (v)));
}

} // namespace bf50
