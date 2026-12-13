#pragma once

#include "CircuitBlocks.h"

namespace bf50
{

/** Front-panel controls, all knobs 0..10 like the real amp. */
struct AmpControls
{
    double presence = 5, bass = 5, middle = 5, treble = 5;
    double volumeHighTreble = 5, volumeNormal = 3;
    int inputSelect = 2;   // 0 = High Treble, 1 = Normal, 2 = Jumpered (both channels in parallel)

    bool operator== (const AmpControls& o) const noexcept
    {
        return presence == o.presence && bass == o.bass && middle == o.middle && treble == o.treble
            && volumeHighTreble == o.volumeHighTreble && volumeNormal == o.volumeNormal && inputSelect == o.inputSelect;
    }
};

//==============================================================================
/** Marshall-style TMB tone stack, exact 3rd-order transfer function from the
    component values (Yeh & Smith), bilinear-transformed.                        */
class ToneStack
{
public:
    void prepare (double sampleRate) { fs = sampleRate; z = {}; }
    void setControls (double treble01, double middle01, double bass01);
    inline double process (double x) noexcept
    {
        const double y = b[0] * x + z[0];
        z[0] = b[1] * x - a[1] * y + z[1];
        z[1] = b[2] * x - a[2] * y + z[2];
        z[2] = b[3] * x - a[3] * y;
        return y;
    }

    // '60s plexi values: 250k treble, 1M bass, 25k mid, 33k slope, 470p / 22n / 22n
    static constexpr double R1 = 250e3, R2 = 1e6, R3 = 25e3, R4 = 33e3;
    static constexpr double C1 = 470e-12, C2 = 22e-9, C3 = 22e-9;

private:
    double fs = 48000;
    std::array<double, 4> b { 0, 0, 0, 0 }, a { 1, 0, 0, 0 };
    std::array<double, 3> z {};
};

//==============================================================================
/** Long-tailed-pair phase inverter (ECC83): 82k / 100k plate loads, 470R bias
    + 10k tail (with the 4.7k feedback-injection resistor), 1M grid leaks,
    0.022uF input coupling with grid conduction. Feedback drives the
    inverting half. Solved for the shared cathode voltage by bracketed Newton,
    with each triode's plate current solved in an inner Newton.               */
class PhaseInverter
{
public:
    void prepare (double sampleRate);
    void setSupply (double bPlus) noexcept { vb = bPlus; }

    /** Trial solve (no state change). vin = tone-stack output, fb = feedback. */
    void solve (double vin, double fb) noexcept;
    void commit() noexcept;

    double plate1 = 0, plate2 = 0;      // trial results
    double rOut1 = 82e3, rOut2 = 100e3; // trial small-signal output resistances
    double idle1 = 0, idle2 = 0;

    static constexpr double feedbackInjection = 0.3;

private:
    double solveIp (double rp, double vg, double k, double i0, double& tp, double& tg) const noexcept;
    double residual (double k, double vth1, double rth1, double vg2, double& dg) noexcept;

    double fs = 48000, vb = 330.0;
    static constexpr double rp1 = 82e3, rp2 = 100e3, rTail = 15.17e3, rBias = 470.0, kg = 1.5e-4, rSource = 130e3;

    CouplingRC input;
    double bSlow = 38.0, bCoef = 0;
    double kWarm = 38.0, i1Warm = 1.2e-3, i2Warm = 1.2e-3;

    // trial working values
    double tK = 0, tI1 = 0, tI2 = 0, tIg = 0, tTp1 = 0, tTp2 = 0;
};

//==============================================================================
/** Push-pull EL34 output stage: grid coupling caps / bias feeds / grid stoppers
    with grid conduction (blocking), fixed bias, output transformer with a
    reactive speaker load, and a solid-state-rectified supply with sag.       */
class PowerAmp
{
public:
    void prepare (double sampleRate);

    /** Trial solve; returns the speaker voltage. */
    double solve (double drive1, double rs1, double drive2, double rs2) noexcept;
    void commit() noexcept;

    double supplyRatio() const noexcept { return vb / vbIdle; }
    double bias = -42.0;

    // affine view of the speaker-impedance filter for the implicit solve
private:
    double gridVoltage (int k, double drive, double rs) noexcept;

    double fs = 48000;
    CouplingRC grid[2];
    Biquad zRes, zInd;     // speaker impedance: LF resonance + voice-coil inductance

    static constexpr double vbNom = 460.0, raa = 3400.0, rLoad = 16.0, rStopper = 5.6e3, kgP = 4.0e-4;
    static constexpr double rSupply = 120.0, cSupply = 50e-6, screenDrop = 10.0, iAux = 0.018;
    double kOut = 0, vb = vbNom, vbIdle = vbNom, vnl = vbNom;
    double d = 0;              // committed differential plate current
    double tD = 0, tItot = 0;  // trial
};

//==============================================================================
/** The complete circuit:
      input -> V1a (High Treble) / V1b (Normal) -> 0.022u -> volume pots
      (bright cap) -> 470k mixers (470p) -> V2a -> V2b cathode follower ->
      TMB tone stack -> LTP phase inverter -> 2 x EL34 -> OT -> speaker,
    with global negative feedback + presence network solved implicitly.      */
class PlexiAmp
{
public:
    void prepare (double sampleRate);
    void setControls (const AmpControls& c, bool force = false);

    /** Input in volts at the guitar jack; returns volts across the 16 ohm load. */
    double processSample (double inputVolts) noexcept;

private:
    void buildMixer();
    void updatePresence();

    double fs = 48000;
    AmpControls controls;

    TriodeStage v1a, v1b, v2a, cf;
    LinearNetwork<7> mixer;
    int potIdx[4] { 0, 0, 0, 0 };
    ToneStack toneStack;
    PhaseInverter pi;
    PowerAmp power;
    Biquad feedback;           // 27k / 4.7k + presence network divider
    Biquad otHighpass, otLowpass, dcBlock;

    double fbPrev = 0.0;
    double sag = 1.0, sagCoef = 0.0;

    static constexpr double v1Supply = 270.0, v2Supply = 290.0, piSupply = 330.0;
    static constexpr double v1Rout = 38e3;
};

} // namespace bf50
