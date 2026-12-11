#include "CompEngine.h"
#include <algorithm>

namespace comp
{
static constexpr double pi = 3.14159265358979323846;

static void setRbj (Biquad& q, double b0, double b1, double b2, double a0, double a1, double a2)
{
    q.b0 = (float) (b0 / a0); q.b1 = (float) (b1 / a0); q.b2 = (float) (b2 / a0);
    q.a1 = (float) (a1 / a0); q.a2 = (float) (a2 / a0);
}

void Biquad::setHighPass (double fs, double f, double Q)
{
    const double w = 2 * pi * std::min (f, fs * 0.45) / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
    setRbj (*this, (1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}
void Biquad::setLowPass (double fs, double f, double Q)
{
    const double w = 2 * pi * std::min (f, fs * 0.45) / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
    setRbj (*this, (1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
}
void Biquad::setBandPass (double fs, double f, double Q)
{
    const double w = 2 * pi * std::min (f, fs * 0.45) / fs, c = std::cos (w), al = std::sin (w) / (2 * Q);
    setRbj (*this, al, 0, -al, 1 + al, -2 * c, 1 - al);
}
void Biquad::setHighShelf (double fs, double f, double g)
{
    const double A = std::pow (10.0, g / 40.0), w = 2 * pi * std::min (f, fs * 0.45) / fs;
    const double c = std::cos (w), s = std::sin (w), al = s / 2 * std::sqrt (2.0), sq = 2 * std::sqrt (A) * al;
    setRbj (*this, A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
            (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
}

void Biquad::setPeak (double fs, double f, double Q, double g)
{
    const double A = std::pow (10.0, g / 40.0), w = 2 * pi * std::min (f, fs * 0.45) / fs;
    const double c = std::cos (w), al = std::sin (w) / (2 * Q);
    setRbj (*this, 1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}

static inline float dbToGain (float db) { return std::exp (db * 0.11512925464970229f); }
static inline float gainToDb (float g) { return 8.685889638065035f * std::log (std::max (g, 1e-9f)); }

void Engine::prepare (double sampleRate, int maxChannels)
{
    fs = sampleRate;
    maxCh = std::min (2, std::max (1, maxChannels));
    dirty = true;
    reset();
}

void Engine::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        rms[c] = env[c] = env2[c] = slow[c] = memory[c] = yPrev[c] = tHold[c] = optF[c] = optS[c] = 0;
        gateEnv[c] = deEnv[c] = dcX[c] = dcY[c] = over[c] = 0;
        grPeak[c] = 0;
    }
    for (auto* q : { &scHpf, &scTilt, &scTilt2, &outLpf, &deEssBp, &deEssHp, &airShelf, &scFilt, &scEmph, &lfBump }) q->reset();
    curInGain = inGain; curOutGain = outGain * makeup; curMix = eff.mix;
    curTrimIn = trimIn; curTrimOut = trimOut;
    limGain = 1.0f; limGrPeak = 0.0f;
}

float Engine::computer (float L, float T, float R, float W) const
{
    const float over = L - T;
    const float s = R >= 999.0f ? -1.0f : (1.0f / std::max (R, 1.0f) - 1.0f);
    if (W <= 0.01f) return over > 0 ? s * over : 0.0f;
    if (2 * over < -W) return 0.0f;
    if (2 * std::abs (over) <= W) return s * (over + W / 2) * (over + W / 2) / (2 * W);
    return s * over;
}

float Engine::computerSlope (float L, float T, float s, float W) const
{
    const float over = L - T;
    if (W <= 0.01f) return over > 0 ? s * over : 0.0f;
    if (2 * over < -W) return 0.0f;
    if (2 * std::abs (over) <= W) return s * (over + W / 2) * (over + W / 2) / (2 * W);
    return s * over;
}

float Engine::staticGain (float L) const
{
    if (eff.detector == Detector::VariMu)
    {
        const float over = L - eff.thresholdDb, h = eff.kneeDb / 2;
        const float o = 0.5f * (over + std::sqrt (over * over + h * h));   // genou doux
        const float k = eff.varimuK;
        return std::log1p (k * o / eff.varimuR0) / k - o;
    }
    float g = eff.slope != 0.0f ? computerSlope (L, eff.thresholdDb, eff.slope, eff.kneeDb)
                                : computer (L, eff.thresholdDb, eff.ratio, eff.kneeDb);
    if (eff.secondStage)
        g += computer (L + g, eff.thresholdDb + eff.stage2Offset, eff.stage2Ratio, 3.0f);
    return g;
}

static float coefMs (double fs, float ms)
{
    return (float) std::exp (-1.0 / (std::max (0.005, (double) ms) * 0.001 * fs));
}

void Engine::update()
{
    dirty = false;
    aAtt = coefMs (fs, eff.attackMs);
    aHold = coefMs (fs, 20.0f);
    aAttSmall = coefMs (fs, std::max (eff.attackMs, eff.attackSmallMs));
    aAttLag = coefMs (fs, std::max (eff.attackMs, eff.attackLagMs));
    aRel = coefMs (fs, eff.releaseMs);
    aRelSlow = coefMs (fs, eff.releaseSlowMs);
    float rmsMs = eff.rmsMs;
    if (eff.detector == Detector::Opto) rmsMs = 10.0f;
    if (eff.detector == Detector::VariMu) rmsMs = 3.0f;
    aRms = rmsMs > 0 ? coefMs (fs, rmsMs) : 0.0f;
    aSlowAvg = coefMs (fs, eff.programMs);
    aMem = coefMs (fs, 2500.0f);
    aMemDown = coefMs (fs, 8000.0f);
    // lent optique : de 10 % (compression brève) à 100 % de releaseSlowMs (longue et forte), jamais plus vite que le rapide
    optTau0 = 0.001f * std::max (eff.releaseMs, 0.1f * eff.releaseSlowMs);
    optTau1 = 0.001f * std::max (eff.releaseMs, eff.releaseSlowMs);
    a2Att = coefMs (fs, eff.stage2AttackMs);
    a2Rel = coefMs (fs, eff.stage2ReleaseMs);
    aGateA = coefMs (fs, 1.0f); aGateR = coefMs (fs, 80.0f);
    aDeA = coefMs (fs, 1.0f); aDeR = coefMs (fs, 60.0f);
    aDc = 1.0f - (float) (2 * pi * 8.0 / fs);

    useScHpf = eff.scHpfHz >= 10.0f;
    if (useScHpf) scHpf.setHighPass (fs, eff.scHpfHz, 0.707);
    useTilt = eff.punch > 0;
    if (useTilt)
    {
        static const float f[] = { 0, 60, 120, 240 }, g[] = { 0, 2, 3, 4.5f };
        scTilt.setHighPass (fs, f[eff.punch], 0.55);
        scTilt2.setHighShelf (fs, 2500.0, g[eff.punch]);
    }
    useLpf = eff.outLpfHz > 0;
    if (useLpf) outLpf.setLowPass (fs, eff.outLpfHz, 0.6);
    deEssBp.setBandPass (fs, eff.deEssHz, 1.4);
    deEssHp.setHighPass (fs, eff.deEssHz * 0.7, 0.707);
    useAir = eff.airDb > 0.05f;
    if (useAir) airShelf.setHighShelf (fs, 10000.0, eff.airDb);

    useBump = std::abs (eff.lfBumpDb) > 0.05f;
    if (useBump) lfBump.setPeak (fs, eff.lfBumpHz, 0.8, eff.lfBumpDb);
    useEmph = eff.scEmphDb > 0.05f;
    if (useEmph) scEmph.setHighShelf (fs, 2100.0, eff.scEmphDb);   // pré-accentuation FM 75 µs
    useScFilt = eff.scFilt > 0;
    if (eff.scFilt == 1) scFilt.setHighPass (fs, eff.scFreqHz, 0.707);
    else if (eff.scFilt == 2) scFilt.setLowPass (fs, eff.scFreqHz, 0.707);
    else if (eff.scFilt == 3) scFilt.setBandPass (fs, eff.scFreqHz, 1.0);
    aLimRel = coefMs (fs, 60.0f);
    trimIn = dbToGain (eff.trimInDb);
    trimOut = dbToGain (eff.trimOutDb);

    inGain = dbToGain (eff.inputDb);
    outGain = dbToGain (eff.outputDb);
    makeup = eff.autoGain ? dbToGain (-0.5f * staticGain (0.0f)) : 1.0f;
}

float Engine::saturate (float x, float gr, int c)
{
    if (eff.sat == Sat::None && eff.dist2 <= 0 && eff.dist3 <= 0) return x;
    const float drive = eff.satDrive * (1.0f + eff.satGrMod * (-gr) / 10.0f);
    float y = x;
    bool dc = false;
    if (eff.sat != Sat::None && drive > 0.001f)
    {
        const float k = 0.15f + 2.5f * drive;
        switch (eff.sat)
        {
            case Sat::Transformer:
            case Sat::Console:
                y = std::tanh (k * x) / k + 0.04f * drive * x * x; dc = true; break;
            case Sat::Tube:
            {
                const float b = 0.05f + 0.15f * drive, tb = std::tanh (k * b);
                y = (std::tanh (k * (x + b)) - tb) / (k * (1.0f - tb * tb)); dc = true; break;
            }
            case Sat::Fet:
                // FET en diviseur de tension : surtout de l'harmonique 2, un peu de 3
                y = std::tanh (k * x) / k + 0.09f * drive * x * x; dc = true; break;
            case Sat::Diode:
            {
                const float u = x + 0.25f * drive * x * std::abs (x);
                y = std::tanh (k * u) / k; dc = true; break;
            }
            case Sat::Zener:
            {
                const float u = k * x;
                y = u / std::pow (1.0f + u * u * u * u, 0.25f) / k; break;
            }
            case Sat::Tape:
                y = std::tanh (k * (x + 0.03f)) / k - std::tanh (k * 0.03f) / k; dc = true; break;
            default: break;
        }
    }
    if (eff.dist2 > 0) { y += eff.dist2 * 0.3f * y * y; dc = true; }
    if (eff.dist3 > 0) { const float u = y * (1.0f + eff.dist3); y = std::tanh (u) / (1.0f + eff.dist3 * 0.5f); }
    if (dc)
    {
        const float o = y - dcX[c] + aDc * dcY[c];
        dcX[c] = y; dcY[c] = o;
        y = o;
    }
    return y;
}

void Engine::process (float* const* ch, int numCh, int n, const float* const* sc, int numScCh)
{
    if (dirty) update();
    numCh = std::min (numCh, 2);
    grPeak[0] = grPeak[1] = 0.0f;
    limGrPeak = 0.0f;
    const float tTrimIn = trimIn, tTrimOut = trimOut;
    const float ceil = dbToGain (eff.limCeilDb);
    const float sm = 1.0f - coefMs (fs, 15.0f);
    const float tIn = inGain, tOut = outGain * makeup, tMix = eff.mix;
    const bool ext = eff.scExternal && sc != nullptr && numScCh > 0;
    const bool optoLike = eff.detector == Detector::Opto;

    for (int i = 0; i < n; ++i)
    {
        curInGain += sm * (tIn - curInGain);
        curOutGain += sm * (tOut - curOutGain);
        curMix += sm * (tMix - curMix);
        curTrimIn += sm * (tTrimIn - curTrimIn);
        curTrimOut += sm * (tTrimOut - curTrimOut);

        float xi[2], lv[2], dryIn[2], listen[2];
        for (int c = 0; c < numCh; ++c)
        {
            dryIn[c] = ch[c][i] * curTrimIn;
            xi[c] = dryIn[c] * curInGain;
            float s = ext ? sc[std::min (c, numScCh - 1)][i] : (eff.feedback ? yPrev[c] : xi[c]);
            if (useScHpf) s = scHpf.process (s, c);
            if (useScFilt) s = scFilt.process (s, c);
            if (useEmph) s = scEmph.process (s, c);
            listen[c] = s;
            if (useTilt) s = scTilt2.process (scTilt.process (s, c), c);
            if (aRms > 0)
            {
                rms[c] = s * s + aRms * (rms[c] - s * s);
                lv[c] = std::sqrt (rms[c]);
            }
            else lv[c] = std::abs (s);
        }
        if (numCh == 2 && eff.link > 0)
        {
            const float m = std::max (lv[0], lv[1]);
            for (int c = 0; c < 2; ++c) lv[c] = eff.link * m + (1 - eff.link) * lv[c];
        }

        for (int c = 0; c < numCh; ++c)
        {
            const float L = gainToDb (lv[c]);
            float target;
            if (eff.detector == Detector::VariMu)
            {
                const float over = L - eff.thresholdDb, h = eff.kneeDb / 2;
                const float o = 0.5f * (over + std::sqrt (over * over + h * h));
                target = std::log1p (eff.varimuK * o / eff.varimuR0) / eff.varimuK - o;
            }
            else if (eff.feedback && ! ext)
            {
                // contre-réaction : le détecteur voit la sortie. Pente sur la sortie = 1 - R pour obtenir R:1 en entrée
                const float sEff = eff.ratio >= 999.0f ? -1.0f : 1.0f / std::max (eff.ratio, 1.0f) - 1.0f;
                const float sFb = sEff / (1.0f + std::max (sEff, -0.98f));
                target = computerSlope (L, eff.thresholdDb, sFb, eff.kneeDb);
            }
            else if (eff.slope != 0.0f) target = computerSlope (L, eff.thresholdDb, eff.slope, eff.kneeDb);
            else target = computer (L, eff.thresholdDb, eff.ratio, eff.kneeDb);
            if (eff.overshoot > 0) target *= (1.0f + eff.overshoot);

            float& e = env[c];
            // moyenne lente de la réduction : sert au relâchement et au ratio dépendants du programme
            // la moyenne ne s'accumule que pendant la compression ; pendant le retour, elle suit l'enveloppe
            tHold[c] = target < tHold[c] ? target : target + aHold * (tHold[c] - target);
            if (tHold[c] < e + 0.5f) slow[c] = e + aSlowAvg * (slow[c] - e);
            else slow[c] = std::max (slow[c], e);
            if (eff.ratioCreep > 0 && eff.ratio > 1.0f && eff.ratio < 999.0f)
            {
                // le ratio grimpe (jusqu'à x (1 + ratioCreep)) quand la compression dure
                const float rr = eff.ratio * (1.0f + eff.ratioCreep * std::clamp (-slow[c] / 6.0f, 0.0f, 1.0f));
                target *= (1.0f - 1.0f / rr) / (1.0f - 1.0f / eff.ratio);
            }
            if (optoLike)
            {
                // cellule optique (T4) : deux composantes. La moitié rapide relâche en releaseMs ; la moitié lente
                // relâche d'autant plus lentement que la compression a été longue et forte (mémoire de la cellule).
                const float depth = std::min (1.0f, -e / 10.0f);
                // la cellule se « charge » en 2,5 s et oublie en 8 s
                memory[c] = depth + (depth > memory[c] ? aMem : aMemDown) * (memory[c] - depth);
                const float tauS = optTau0 * std::pow (optTau1 / optTau0, memory[c]);   // interpolation géométrique
                const float aS = std::exp (-1.0f / (tauS * (float) fs));
                float& f = optF[c];
                float& sl = optS[c];
                const float aA = (eff.attackSmallMs > 0 && e - target < 3.0f) ? aAttSmall : aAtt;
                f = target + (target < f ? aA : aRel) * (f - target);
                sl = target + (target < sl ? aA : aS) * (sl - target);
                e = 0.5f * (f + sl);
            }
            else if (target < e)
            {
                // au repos, un transitoire est saisi avec retard (attackLagMs), puis l'attaque normale reprend
                float a = (eff.attackLagMs > 0 && e > -1.0f) ? aAttLag : aAtt;
                if (eff.attackProgram)
                {
                    // dbx : plus le dépassement est grand, plus l'attaque est rapide
                    const float d = std::max (1.0f, L - eff.thresholdDb);   // dépassement du seuil en entrée
                    const float k = eff.attackMs / 15.0f;   // bouton ATTACK de la façade (15 ms = fiche)
                    const float ms = std::clamp (8.0f * k * std::pow (10.0f / d, 1.45f), 1.0f * k, 60.0f * k)   /* 15 / 5 / 3 ms mesurés avec la détection RMS */;
                    a = std::exp (-1.0f / (ms * 0.001f * (float) fs));
                }
                e = target + a * (e - target);
            }
            else
            {
                if (eff.releaseRateDbS > 0)
                    e = std::min (target, e + eff.releaseRateDbS / (float) fs);   // dbx : vitesse constante en dB/s
                else
                {
                    float a = aRel;
                    if (eff.autoRelease)
                    {
                        const float w = std::clamp (-slow[c] / 6.0f, 0.0f, 1.0f);
                        if (eff.releaseGeometric)
                        {
                            const float ms = eff.releaseMs * std::pow (eff.releaseSlowMs / std::max (1.0f, eff.releaseMs), w);
                            a = std::exp (-1.0f / (ms * 0.001f * (float) fs));
                        }
                        else a = aRel * (1 - w) + aRelSlow * w;
                    }
                    if (eff.releaseShape > 0 && e > -3.0f)
                    {
                        // RComp : sous 3 dB de réduction, Electro accélère vers zéro, Opto ralentit
                        const float x = std::clamp (-e / 3.0f, 0.05f, 1.0f);              // 1 à -3 dB, -> 0 à 0 dB
                        const float k = eff.releaseShape == 1 ? x : 1.0f + 2.0f * (1.0f - x);
                        a = std::pow (a, 1.0f / k);
                    }
                    e = target + a * (e - target);
                }
            }
            float total = e;
            if (eff.secondStage)
            {
                // niveau vu par le second étage : sortie du premier (en contre-réaction, L est déjà ce niveau)
                const float L2 = eff.feedback ? gainToDb (std::abs (xi[c] * dbToGain (e))) : L + e;
                const float t2 = computer (L2, eff.thresholdDb + eff.stage2Offset, eff.stage2Ratio, 3.0f);
                float& e2 = env2[c];
                e2 = t2 < e2 ? t2 + a2Att * (e2 - t2) : t2 + a2Rel * (e2 - t2);
                total += e2;
            }
            grPeak[c] = std::min (grPeak[c], total);

            const float g = dbToGain (total);
            yPrev[c] = xi[c] * g;
            float y = eff.satPreGain ? saturate (xi[c], total, c) * g : saturate (xi[c] * g, total, c);
            if (useLpf) y = outLpf.process (y, c);
            if (useBump) y = lfBump.process (y, c);
            if (eff.deEss)
            {
                const float b = deEssBp.process (xi[c], c);
                const float a = std::abs (b);
                deEnv[c] = a > deEnv[c] ? a + aDeA * (deEnv[c] - a) : a + aDeR * (deEnv[c] - a);
                const float over = gainToDb (deEnv[c]) + 30.0f;          // seuil -30 dBFS
                const float red = over > 0 ? std::max (-12.0f, -over * 0.75f) : 0.0f;
                const float hp = deEssHp.process (y, c);
                y += hp * (dbToGain (red) - 1.0f);
            }
            if (useAir) y = airShelf.process (y, c);
            if (eff.gateDb > -79.5f)
            {
                const float gl = L < eff.gateDb ? std::max (-eff.gateRangeDb, (L - eff.gateDb) * eff.gateSlope) : 0.0f;
                gateEnv[c] = gl < gateEnv[c] ? gl + aGateA * (gateEnv[c] - gl) : gl + aGateR * (gateEnv[c] - gl);
                y *= dbToGain (gateEnv[c]);
            }
            const float dry = dryIn[c];
            ch[c][i] = (dry * (1.0f - curMix) + y * curMix) * curOutGain;
        }

        // section de sortie commune : écoute du sidechain, gain de sortie, distortion, limiteur
        float peak = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            float o = eff.scListen ? listen[c] : ch[c][i] * curTrimOut;
            switch (eff.dist)
            {
                case 1: o = std::tanh (o); break;                                            // soft
                case 2: o = o / std::pow (1.0f + std::pow (std::abs (o) * 1.2f, 8.0f), 0.125f) * 1.0f; break; // hard
                case 3: o = std::clamp (o, -1.0f, 1.0f); break;                              // clip
                default: break;
            }
            ch[c][i] = o;
            peak = std::max (peak, std::abs (o));
        }
        if (eff.limiter && ! eff.scListen)
        {
            // limiteur crête couplé : attaque instantanée (suréchantillonné), relâchement 60 ms
            const float target = peak > ceil ? ceil / peak : 1.0f;
            limGain = target < limGain ? target : target + aLimRel * (limGain - target);
            for (int c = 0; c < numCh; ++c) ch[c][i] = std::clamp (ch[c][i] * limGain, -ceil, ceil);
            limGrPeak = std::min (limGrPeak, gainToDb (limGain));
        }
        else limGain = 1.0f;
    }
    if (numCh == 1) grPeak[1] = grPeak[0];
}
} // namespace comp
