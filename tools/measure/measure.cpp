// Mesures d'un modèle de Chènevières Comp, à comparer à la fiche technique de l'appareil :
// courbe statique, temps d'attaque / de retour, THD.  Usage : measure <modèle> [param=valeur…]
#include "../../Source/CompEngine.h"
#include "../../Source/Interpret.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using namespace comp;

static const double fs = 96000.0;   // domaine suréchantillonné du plugin (48 kHz x 2)

static Values parse (int argc, char** argv, Model& m)
{
    Values v;
    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        auto eq = a.find ('=');
        if (eq == std::string::npos)
        {
            for (int k = 0; k < numModels; ++k) if (a == info ((Model) k).id) m = (Model) k;
            continue;
        }
        for (int p = 0; p < numParams; ++p)
            if (a.substr (0, eq) == spec (p).id) v[p] = std::stof (a.substr (eq + 1));
    }
    return v;
}

// sinus 1 kHz à un niveau donné (dBFS crête), renvoie la réduction de gain stable et la THD
static void steady (Model m, const Values& v, float lvl, float& gr, float& thd)
{
    Engine e; e.prepare (fs, 1); e.setParams (interpret (m, v));
    const int n = (int) (fs * 3);
    std::vector<float> x (n);
    const float a = std::pow (10.0f, lvl / 20.0f);
    for (int i = 0; i < n; ++i) x[i] = a * (float) std::sin (2 * M_PI * 1000.0 * i / fs);
    std::vector<float> y = x;
    float* ch[1] = { y.data() };
    e.process (ch, 1, n, nullptr, 0);
    // dernière seconde : niveau et THD (DFT sur les harmoniques 1..9)
    const int s0 = n - (int) fs, len = (int) fs;
    double h[10] {};
    for (int k = 1; k <= 9; ++k)
    {
        double re = 0, im = 0;
        for (int i = 0; i < len; ++i) { const double ph = 2 * M_PI * 1000.0 * k * (s0 + i) / fs; re += y[s0 + i] * std::cos (ph); im += y[s0 + i] * std::sin (ph); }
        h[k] = 2 * std::sqrt (re * re + im * im) / len;
    }
    double hs = 0; for (int k = 2; k <= 9; ++k) hs += h[k] * h[k];
    gr = 20 * std::log10 (h[1] / a) - (float) v[pOutput];
    thd = (float) (100 * std::sqrt (hs) / h[1]);
}

// temps : saut de +20 dB au-dessus du seuil, temps pour atteindre 63 % de la réduction finale ;
// retour après une salve courte (50 ms) et après une salve longue (2 s) : temps pour revenir à 37 %
static float t50s, t90s, t50l, t90l;
static void timing (Model m, const Values& v, float base, float& att, float& relShort, float& relLong)
{
    auto run = [&] (double burstS, float& tAtt, float& tRel, float& t50, float& t90)
    {
        Engine e; e.prepare (fs, 1); e.setParams (interpret (m, v));
        const int pre = (int) (fs * 0.5), burst = (int) (fs * burstS), post = (int) (fs * 12);
        const int n = pre + burst + post;
        std::vector<float> y (n);
        const float lo = std::pow (10.0f, (base - 30) / 20.0f), hi = std::pow (10.0f, base / 20.0f);
        for (int i = 0; i < n; ++i) y[i] = (i >= pre && i < pre + burst ? hi : lo) * (float) std::sin (2 * M_PI * 1000.0 * i / fs);
        std::vector<float> g (n);
        // gain instantané via un signal continu en parallèle : on mesure l'enveloppe de sortie / entrée par période
        std::vector<float> in = y;
        float* ch[1] = { y.data() };
        e.process (ch, 1, n, nullptr, 0);
        const int P = (int) (fs / 1000.0);
        auto grAt = [&] (int i) { double so = 0, si = 0; for (int k = i; k < i + P; ++k) { so += y[k] * y[k]; si += in[k] * in[k]; } return 10 * std::log10 (so / si); };
        const float g0 = (float) grAt (pre - 2 * P);
        const float gEnd = (float) grAt (pre + burst - 2 * P);
        tAtt = -1;
        for (int i = pre; i < pre + burst - P; i += P / 20)
            if (grAt (i) - g0 <= 0.63f * (gEnd - g0)) { tAtt = (float) ((i - pre + P) / fs * 1000); break; }
        auto rec = [&] (float frac) { for (int i = pre + burst; i < n - P; i += P / 4)
            if (grAt (i) - gEnd >= frac * (g0 - gEnd)) return (float) ((i - pre - burst) / fs * 1000); return -1.0f; };
        tRel = rec (0.63f); t50 = rec (0.5f); t90 = rec (0.9f);
    };
    float dummy;
    run (0.05, att, relShort, t50s, t90s);
    run (2.0, dummy, relLong, t50l, t90l);
}

int main (int argc, char** argv)
{
    Model m = Model::FET76;
    Values v = parse (argc, argv, m);
    const Eff e = interpret (m, v);
    std::printf ("%s  seuil effectif %.1f dB  ratio %.1f  genou %.1f dB  attaque %.3f ms  release %.0f ms (lent %.0f)\n",
                 info (m).name, e.thresholdDb, e.ratio, e.kneeDb, e.attackMs, e.releaseMs, e.releaseSlowMs);
    std::printf ("  entrée dBFS  sortie dB  réduction  pente  THD %%\n");
    float prevOut = 0;
    for (float l = -40; l <= 0.01f; l += 4)
    {
        float gr, thd; steady (m, v, l, gr, thd);
        const float out = l + gr;
        std::printf ("  %6.1f      %6.1f     %6.2f    %s  %.3f\n", l, out, gr,
                     l > -40 ? std::to_string (4.0f / std::max (0.001f, out - prevOut)).substr (0, 5).c_str() : "  -  ", thd);
        prevOut = out;
    }
    float att, rs, rl; timing (m, v, -6.0f, att, rs, rl);
    std::printf ("  attaque (63 %%) %.2f ms   retour après 50 ms : %.0f ms   après 2 s : %.0f ms\n", att, rs, rl);
    std::printf ("  retour 50 %% / 90 %% : après 50 ms %.0f / %.0f ms   après 2 s %.0f / %.0f ms\n", t50s, t90s, t50l, t90l);
}
