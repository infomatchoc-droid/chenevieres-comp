// Chènevières Comp — paramètres
//
// Les paramètres « partagés » sont les mêmes pour tous les modèles : c'est ce qui permet de
// passer d'un compresseur à l'autre en gardant les réglages (et l'automation du DAW).
// Chaque façade les affiche à sa façon (ex. Peak Reduction de l'Opto-2A = seuil).
// Les paramètres « propres » n'existent que sur un modèle : ils restent mémorisés quand on le quitte.
#pragma once
#include <array>
#include <cstddef>
#include <cmath>

namespace comp
{
enum P : int
{
    // partagés
    pModel = 0, pThreshold, pRatio, pAttack, pRelease, pAutoRelease, pKnee,
    pInput, pOutput, pMix, pScHpf, pLink, pLimit, pAutoGain, pScExt, pBypass,
    // propres à un modèle
    pPunch,       // A-2500 (0 off, 1 low, 2 med, 3 high)
    pFeedback,    // A-2500 : 0 feed forward, 1 feed back
    pFetAll,      // FET-76 : tous les ratios enfoncés
    pTimeConst,   // Fair-670, Vari-Mu V : 1..6
    pPressorMode, // Pressor-X : clean, classic, brit, tape, nuke
    pDetector,    // Pressor-X (peak, rms, opto), Pro-CX (peak, rms)
    pDist2, pDist3, // Pressor-X
    pHfRolloff,   // Opto-3A
    pShadowTube,  // Shadow Master : 1 tube, 0 clean
    pZenerDrive,  // Shadow Master : 0..10
    pThd,         // Zener-X : 0..10
    pZenerDual,   // Zener-X : mode DUAL
    pProMode,     // Pro-CX : clean, classic, bus, punch, opto, vocal, mastering, pumping
    pVoxMode,     // RC-Vox : Fast (d'origine), Smooth, Natural (façade)
    pGate,        // RC-Vox : seuil de gate (-80 = coupé)
    pAir,         // RC-Vox : 0..100
    pDeEss,       // RC-Vox
    pDeEssFreq,   // RC-Vox : 2..10 kHz
    // réglages communs du tiroir (tous les modèles, comme la section de sortie du Compressor de Logic)
    pTrimIn,      // gain d'entrée global
    pTrimOut,     // gain de sortie global (avant le limiteur)
    pDist,        // distortion de sortie : off, soft, hard, clip
    pLimOn,       // limiteur de sortie
    pLimCeil,     // seuil du limiteur
    pScFilt,      // filtre du sidechain : off, HP, LP, BP
    pScFreq,      // fréquence du filtre du sidechain
    pScListen,    // écoute du sidechain
    pEmphasis,    // Opto-2A (R37), Opto-3A : accentuation des aigus du sidechain, 0..100 %
    pArSelect,    // Tube-One B : Fixed, Manual, Fix/Man
    pOptThr,      // Shadow Master : seuil de l'étage optique, 0 (off) à 10
    pXfmr,        // Shadow Master : transformateur de sortie Nickel, Iron, Steel
    pLimLevel,    // N-3309 : seuil du limiteur, +4 à +15 dBu
    pSlowAttack,  // N-3309 : attaque lente + sidechain moins sensible au grave
    pZenerMode,   // Zener-X : Comp 1, Comp 2, Limit
    pBehavior,    // RC-Ren : Electro, Opto
    pCharacter,   // RC-Ren : Warm, Smooth
    pOptAttack,   // Opto-3A (façade) : attaque, 0,5 à 10 ms
    pOptRelease,  // Opto-3A (façade) : release lente, 0,5 à 5 s
    pOptRatio,    // Opto-3A (façade) : ratio en COMP, 3:1 à l'infini (40 = ∞)
    pDbxAttack,   // DB-160X (façade) : attaque à 10 dB de dépassement, 0,1 à 200 ms
    pDbxRelease,  // DB-160X (façade) : temps de retour de 20 dB, 10 à 3000 ms
    pPxPeak,      // Pressor-X (façade) : détecteur crête (sinon RMS)
    pFairAttTc,   // Fair-670 (façade) : position d'attaque 1 à 6 (0 = celle du TIME CONSTANT)
    pFairRatio,   // Fair-670 (façade) : ratio de départ du vari-mu, 2:1 à 30:1
    pVmRatio,     // Vari-Mu V (façade) : ratio de départ, 1:1 à 10:1 (1,5:1 = d'origine)
    pVmAttack,    // Vari-Mu V (façade) : attaque, 5 à 70 ms
    pVmRelease,   // Vari-Mu V (façade) : release, 50 ms à 5 s
    pSmDiscrete,  // Shadow Master (façade) : étage discret (VCA) en service
    pN33Attack,   // N-3309 (façade) : attaque du compresseur, 1 à 20 ms (doublée en SLOW)
    pZxRatio,     // Zener-X (façade) : ratio en COMP, 1,5:1 à 20:1 (2:1 = d'origine)
    pZxChar,      // Zener-X (façade) : CHARACTER Smooth / Classic / Push
    pPcAutoRel,   // Pro-CX (façade) : release dépendant du programme (tous les styles sauf Mastering)
    numParams
};

enum class Kind { Float, Bool, Choice, Int };

struct ParamSpec
{
    const char* id;
    const char* name;
    Kind kind;
    float min, max, def;
    float centre;          // valeur au milieu de la course (0 = linéaire)
    const char* choices;   // séparées par '|'
    const char* unit;
};

inline const ParamSpec& spec (int p)
{
    static const std::array<ParamSpec, numParams> t {{
        { "model",      "Modèle",       Kind::Choice, 0, 15, 5, 0,
          "FET-76|Opto-2A|Opto-3A|Tube-One B|Bus-Comp G|A-2500|DB-160X|Pressor-X|Fair-670|Vari-Mu V|Shadow Master|N-3309|Zener-X|Pro-CX|RC-Ren|RC-Vox", "" },
        { "threshold",  "Threshold",    Kind::Float, -60.0f, 0.0f, -18.0f, 0, nullptr, "dB" },
        { "ratio",      "Ratio",        Kind::Float,  1.0f, 40.0f, 4.0f, 4.0f, nullptr, ":1" },
        { "attack",     "Attack",       Kind::Float,  0.02f, 300.0f, 10.0f, 3.0f, nullptr, "ms" },
        { "release",    "Release",      Kind::Float,  5.0f, 5000.0f, 200.0f, 250.0f, nullptr, "ms" },
        { "autorel",    "Auto release", Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "knee",       "Knee",         Kind::Float,  0.0f, 24.0f, 6.0f, 0, nullptr, "dB" },
        { "input",      "Input",        Kind::Float, -24.0f, 24.0f, 0.0f, 0, nullptr, "dB" },
        { "output",     "Output",       Kind::Float, -40.0f, 40.0f, 0.0f, 0, nullptr, "dB" },
        { "mix",        "Mix",          Kind::Float,  0.0f, 100.0f, 100.0f, 0, nullptr, "%" },
        { "schpf",      "Sidechain HPF",Kind::Float,  0.0f, 1000.0f, 0.0f, 120.0f, nullptr, "Hz" },
        { "link",       "Link",         Kind::Float,  0.0f, 100.0f, 100.0f, 0, nullptr, "%" },
        { "limit",      "Limit",        Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "autogain",   "Auto gain",    Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "scext",      "Sidechain ext",Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "bypass",     "Bypass",       Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "punch",      "Punch",        Kind::Choice, 0, 3, 0, 0, "Off|Low|Med|High", "" },
        { "feedback",   "Feed back",    Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "fetall",     "All buttons",  Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "timeconst",  "Time constant",Kind::Int,    1, 6, 2, 0, nullptr, "" },
        { "pressmode",  "Pressor mode", Kind::Choice, 0, 4, 1, 0, "Clean|Classic|Brit|Tape|Nuke", "" },
        { "detector",   "Detector",     Kind::Choice, 0, 2, 0, 0, "Peak|RMS|Opto", "" },
        { "dist2",      "Dist 2",       Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "dist3",      "Dist 3",       Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "hfroll",     "HF rolloff",   Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "shtube",     "Tube",         Kind::Bool,   0, 1, 1, 0, nullptr, "" },
        { "zdrive",     "Zener drive",  Kind::Float,  0.0f, 10.0f, 3.0f, 0, nullptr, "" },
        { "thd",        "THD drive",    Kind::Float,  0.0f, 10.0f, 0.0f, 0, nullptr, "" },
        { "zdual",      "Dual",         Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "promode",    "Pro mode",     Kind::Choice, 0, 7, 0, 0, "Clean|Classic|Bus|Punch|Opto|Vocal|Mastering|Pumping", "" },
        { "voxmode",    "Vox mode",     Kind::Choice, 0, 3, 0, 0, "Fast|Smooth|Natural|Punch", "" },
        { "gate",       "Gate",         Kind::Float, -80.0f, 0.0f, -80.0f, 0, nullptr, "dB" },
        { "air",        "Air",          Kind::Float,  0.0f, 100.0f, 0.0f, 0, nullptr, "%" },
        { "deess",      "De-esser",     Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "deessfreq",  "De-esser freq",Kind::Float,  2000.0f, 10000.0f, 6000.0f, 5000.0f, nullptr, "Hz" },
        { "trimin",     "Input gain",   Kind::Float, -24.0f, 24.0f, 0.0f, 0, nullptr, "dB" },
        { "trimout",    "Output gain",  Kind::Float, -24.0f, 24.0f, 0.0f, 0, nullptr, "dB" },
        { "dist",       "Distortion",   Kind::Choice, 0, 3, 0, 0, "Off|Soft|Hard|Clip", "" },
        { "limon",      "Limiter",      Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "limceil",    "Limiter threshold", Kind::Float, -20.0f, 0.0f, -0.3f, 0, nullptr, "dB" },
        { "scfilt",     "Sidechain filter", Kind::Choice, 0, 3, 0, 0, "Off|HP|LP|BP", "" },
        { "scfreq",     "Sidechain freq", Kind::Float, 20.0f, 20000.0f, 1000.0f, 1000.0f, nullptr, "Hz" },
        { "sclisten",   "Sidechain listen", Kind::Bool, 0, 1, 0, 0, nullptr, "" },
        { "emphasis",   "HF emphasis",  Kind::Float,  0.0f, 100.0f, 0.0f, 0, nullptr, "%" },
        { "arselect",   "Attack/Release select", Kind::Choice, 0, 2, 1, 0, "Fixed|Manual|Fix/Man", "" },
        { "optthr",     "Optical threshold", Kind::Float, 0.0f, 10.0f, 5.0f, 0, nullptr, "" },
        { "xfmr",       "Transformer",  Kind::Choice, 0, 2, 0, 0, "Nickel|Iron|Steel", "" },
        { "limlevel",   "Limit level",  Kind::Float,  4.0f, 15.0f, 15.0f, 0, nullptr, "dBu" },
        { "slowatt",    "Slow attack",  Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "zenermode",  "Zener mode",   Kind::Choice, 0, 2, 2, 0, "Comp 1|Comp 2|Limit", "" },
        { "behavior",   "Behavior",     Kind::Choice, 0, 1, 0, 0, "Electro|Opto", "" },
        { "character",  "Character",    Kind::Choice, 0, 1, 0, 0, "Warm|Smooth", "" },
        { "optattack",  "Opto attack",  Kind::Float,  0.5f, 10.0f, 1.5f, 2.24f, nullptr, "ms" },
        { "optrelease", "Opto release", Kind::Float,  0.5f, 5.0f, 1.7f, 1.58f, nullptr, "s" },
        { "optratio",   "Opto ratio",   Kind::Float,  3.0f, 40.0f, 3.5f, 11.0f, nullptr, ":1" },
        { "dbxattack",  "VCA attack",   Kind::Float,  0.1f, 200.0f, 15.0f, 4.5f, nullptr, "ms" },
        { "dbxrelease", "VCA release",  Kind::Float,  10.0f, 3000.0f, 160.0f, 170.0f, nullptr, "ms" },
        { "pxpeak",     "Peak detector",Kind::Bool,   0, 1, 0, 0, nullptr, "" },
        { "fairatttc",  "Fair attack",  Kind::Float,  0.0f, 6.0f, 0.0f, 0, nullptr, "" },
        { "fairratio",  "Fair ratio",   Kind::Float,  2.0f, 30.0f, 2.0f, 8.0f, nullptr, ":1" },
        { "vmratio",    "Vari-mu ratio",Kind::Float,  1.0f, 10.0f, 1.5f, 3.0f, nullptr, ":1" },
        { "vmattack",   "Vari-mu attack",Kind::Float, 5.0f, 70.0f, 25.0f, 25.0f, nullptr, "ms" },
        { "vmrelease",  "Vari-mu release",Kind::Float, 50.0f, 5000.0f, 200.0f, 500.0f, nullptr, "ms" },
        { "smdiscrete", "Discrete stage",Kind::Bool,  0, 1, 1, 0, nullptr, "" },
        { "n33attack",  "Diode attack", Kind::Float,  1.0f, 20.0f, 3.0f, 4.5f, nullptr, "ms" },
        { "zxratio",    "Zener ratio",  Kind::Float,  1.5f, 20.0f, 2.0f, 5.0f, nullptr, ":1" },
        { "zxchar",     "Zener character", Kind::Choice, 0, 2, 1, 0, "Smooth|Classic|Push", "" },
        { "pcautorel",  "Program release", Kind::Bool, 0, 1, 1, 0, nullptr, "" },
    }};
    return t[(std::size_t) p];
}

// Valeurs brutes de tous les paramètres (unités réelles)
struct Values
{
    std::array<float, numParams> v {};
    Values() { for (int i = 0; i < numParams; ++i) v[(std::size_t) i] = spec (i).def; }
    float& operator[] (int p) { return v[(std::size_t) p]; }
    float operator[] (int p) const { return v[(std::size_t) p]; }
    bool on (int p) const { return v[(std::size_t) p] >= 0.5f; }
    int choice (int p) const { return (int) std::lround (v[(std::size_t) p]); }
};
} // namespace comp
