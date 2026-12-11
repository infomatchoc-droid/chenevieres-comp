#include "Interpret.h"
#include <algorithm>
#include <cmath>

namespace comp
{
static float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }

float snap (float v, const float* list, int n, bool logScale)
{
    float best = list[0], bestD = 1e30f;
    for (int i = 0; i < n; ++i)
    {
        const float d = logScale ? std::abs (std::log (std::max (v, 1e-6f)) - std::log (std::max (list[i], 1e-6f)))
                                 : std::abs (v - list[i]);
        if (d < bestD) { bestD = d; best = list[i]; }
    }
    return best;
}

int nearestTimeConst (float releaseMs, bool autoRelease)
{
    if (autoRelease) return 5;
    int best = 1; float bestD = 1e30f;
    for (int tc = 1; tc <= 4; ++tc)
    {
        const float d = std::abs (std::log (releaseMs) - std::log (timeConst (tc).releaseMs));
        if (d < bestD) { bestD = d; best = tc; }
    }
    return best;
}

void onModelChanged (Values& v, Model from, Model to)
{
    // seul le Fair-670 a des time constants (le Vari-Mu V a une attaque et un recovery)
    if (to == Model::Fair670 && from != Model::Fair670)
        v[pTimeConst] = (float) nearestTimeConst (v[pRelease], v.on (pAutoRelease));
}

void applyTimeConst (Values& v, int tc)
{
    const auto t = timeConst (tc);
    v[pTimeConst] = (float) tc;
    v[pAttack] = t.attackMs;
    v[pRelease] = t.releaseMs;
    v[pAutoRelease] = t.program ? 1.0f : 0.0f;
}

Eff interpret (Model m, const Values& v)
{
    Eff e;
    // valeurs communes : chaque modèle borne ou remplace ensuite
    e.thresholdDb = v[pThreshold];
    e.ratio = v[pRatio];
    e.kneeDb = v[pKnee];
    e.attackMs = v[pAttack];
    e.releaseMs = v[pRelease];
    e.autoRelease = v.on (pAutoRelease);
    e.inputDb = 0.0f;               // seuls les modèles qui ont un bouton INPUT l'utilisent
    e.outputDb = v[pOutput];
    e.mix = clampf (v[pMix] / 100.0f, 0.0f, 1.0f);
    e.scHpfHz = v[pScHpf];
    e.link = 1.0f;                  // couplé, sauf modèles avec LINK
    e.scExternal = v.on (pScExt);

    const bool limit = v.on (pLimit);

    switch (m)
    {
        case Model::FET76:
        {
            // UREI / UA 1176LN (fiche technique) : pas de bouton de seuil, le seuil interne dépend du ratio
            // (-32 dBm à 4:1, -27 à 8:1, -26 à 12:1, -25 à 20:1), attaque 20-800 µs, release 50 ms-1,1 s
            // dépendant du programme, moins de 0,5 % de THD en limitation (release 1,1 s).
            static const float r[] = { 4, 8, 12, 20 };
            static const float thrOfs[] = { -7.0f, -2.0f, -1.0f, 0.0f };
            static const float knee[] = { 8.0f, 5.0f, 4.0f, 3.0f };
            static const float attMul[] = { 1.0f, 1.08f, 1.15f, 1.25f };   // les petits ratios gardent l'attaque la plus rapide
            e.detector = Detector::Peak;
            e.ratio = snap (e.ratio, r, 4, true);
            const int ri = e.ratio <= 4.0f ? 0 : e.ratio <= 8.0f ? 1 : e.ratio <= 12.0f ? 2 : 3;
            e.thresholdDb += thrOfs[ri];
            e.kneeDb = std::max (0.0f, knee[ri] + v[pKnee] - 6.0f);   // bouton KNEE de la façade : 6 dB = courbe d'origine
            e.attackMs = clampf (e.attackMs, 0.02f, 0.8f) * attMul[ri];
            e.releaseMs = clampf (e.releaseMs, 50.0f, 1100.0f);
            // release dépendant du programme : rapide après un transitoire, plus lent après une compression soutenue
            e.autoRelease = true;
            e.releaseSlowMs = e.releaseMs * 2.5f;
            e.programMs = 1500.0f;  // il faut rester en compression un moment avant que le release ralentisse
            e.ratioCreep = 0.25f;   // le ratio monte un peu après le transitoire (4:1 -> 5:1 en compression soutenue)
            e.sat = Sat::Fet; e.satDrive = 0.045f; e.satGrMod = 0.3f; e.satPreGain = true;
            if (v.on (pFetAll))
            {
                // All buttons : ratio entre 12:1 et 20:1, courbe qui « recule », polarisations décalées :
                // seuil plus bas, attaque retardée sur les transitoires, release en plateau, distorsion forte
                e.ratio = 16.0f; e.kneeDb = 0.0f; e.overshoot = 0.08f;
                e.thresholdDb -= 3.0f;
                e.attackLagMs = 2.0f;
                e.releaseSlowMs = e.releaseMs * 4.0f;
                e.satDrive = 0.4f; e.satGrMod = 0.4f;
            }
            e.scHpfHz = 0.0f;
            break;
        }
        case Model::Opto2A:
        case Model::Opto3A:
        {
            const bool la3 = (m == Model::Opto3A);
            e.feedback = true;
            e.detector = Detector::Opto;
            e.scEmphDb = v[pEmphasis] / 100.0f * 15.0f;
            if (! la3)
            {
                // Teletronix LA-2A (fiche) : attaque moyenne 10 ms ; release 60 ms pour 50 %, puis 1 à 15 s pour le
                // reste selon l'historique ; Compress ~3:1, Limit ~12:1 à l'infini (ratios non linéaires) ;
                // jusqu'à 40 dB de réduction ; < 0,35 % de distorsion ; R37 : accentuation des aigus du sidechain.
                e.ratio = limit ? 12.0f : 3.0f;
                e.kneeDb = limit ? 5.0f : 14.0f;
                e.attackMs = 16.0f;         // ~10 ms mesurés en contre-réaction
                e.releaseMs = 30.0f;        // moitié rapide : ~50 % de retour en 60 ms
                e.releaseSlowMs = 3000.0f;  // moitié lente : 0,3 s (compression brève) à 3 s (longue et forte)
                e.sat = Sat::Tube; e.satDrive = 0.26f;
            }
            else
            {
                // Teletronix / UREI LA-3A (fiche) : même cellule optique T4B en contre-réaction, électronique à
                // transistors ; attaque 1,5 ms ou moins (plus lente sur les petits transitoires) ; release 60 ms pour
                // 50 % puis 0,5 à 5 s selon la durée de compression ; Limit : ratio qui approche 50:1 ;
                // < 0,3 % de distorsion ; genou doux, seuil fixe.
                // ATTACK, RELEASE et RATIO de la façade : leurs valeurs par défaut (1,5 ms, 1,7 s, 3,5:1) sont la fiche ;
                // en LIMIT, le ratio reste celui de l'appareil (vers 50:1)
                e.ratio = limit ? 40.0f : clampf (v[pOptRatio], 3.0f, 40.0f);
                e.kneeDb = limit ? 4.0f : 12.0f;
                e.attackMs = clampf (v[pOptAttack], 0.5f, 10.0f);
                e.attackSmallMs = 4.0f * e.attackMs;
                e.releaseMs = 30.0f;
                e.releaseSlowMs = 1000.0f * clampf (v[pOptRelease], 0.5f, 5.0f);   // retour complet en 0,5 à 5 s
                e.sat = Sat::Transformer; e.satDrive = 0.4f;
                if (v.on (pHfRolloff)) e.outLpfHz = 12000.0f;
            }
            e.autoRelease = true;
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 200.0f);
            break;
        }
        case Model::TubeOneB:
        {
            // Tube-Tech CL 1B (fiche) : optique, amplificateur à lampes push-pull ; seuil off à -40 dBu ;
            // ratio 2:1 à 10:1 ; attaque 0,5-300 ms ; release 50 ms-10 s ; sélecteur Fixed (1 ms / 50 ms),
            // Manual, Fix/Man (release rapide fixe + release lent manuel : release adaptatif, pour le mix).
            e.detector = Detector::Opto;
            e.ratio = clampf (e.ratio, 1.5f, 10.0f);                 // la façade descend à 1,5:1
            e.thresholdDb = clampf (e.thresholdDb, -40.0f, 0.0f);
            e.kneeDb = v[pKnee] * (8.0f / 6.0f);                        // KNEE de la façade : 6 (défaut) = 8 dB d'origine
            const float att = clampf (e.attackMs, 0.3f, 300.0f), rel = clampf (e.releaseMs, 50.0f, 10000.0f);
            switch (v.choice (pArSelect))
            {
                case 0:  e.attackMs = 1.0f; e.releaseMs = 50.0f; e.releaseSlowMs = 50.0f; break;   // Fixed
                case 2:  e.attackMs = att; e.releaseMs = 50.0f; e.releaseSlowMs = rel; break;       // Fix/Man
                default: e.attackMs = att; e.releaseMs = rel; e.releaseSlowMs = rel; break;        // Manual
            }
            e.autoRelease = true;
            e.sat = Sat::Tube; e.satDrive = 0.22f;
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 1000.0f);
            break;
        }

        case Model::BusCompG:
        {
            // SSL série G, compresseur de bus (fiche) : VCA ; ratios 2, 4, 10:1 ; attaque 0,1/0,3/1/3/10/30 ms ;
            // release 0,1/0,3/0,6/1,2 s ou Auto (plusieurs étages, dépendant du programme) ; seuil -15 à +15 dB ;
            // make-up -5 à +15 dB ; le genou se déplace avec le ratio : un ratio plus bas abaisse le seuil effectif.
            static const float r[] = { 2, 4, 10 };
            static const float thrOfs[] = { -4.0f, -2.0f, 0.0f };   // valeurs estimées (la fiche ne les chiffre pas)
            static const float knee[] = { 6.0f, 4.0f, 2.0f };
            e.detector = Detector::Rms; e.rmsMs = 1.0f;
            e.ratio = snap (e.ratio, r, 3, true);
            const int ri = e.ratio <= 2.0f ? 0 : e.ratio <= 4.0f ? 1 : 2;
            static const float a[] = { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
            e.attackMs = snap (e.attackMs, a, 6, true);
            static const float rel[] = { 100.0f, 300.0f, 600.0f, 1200.0f };
            e.releaseMs = snap (e.releaseMs, rel, 4, true);
            if (e.autoRelease) { e.releaseMs = 100.0f; e.releaseSlowMs = 1200.0f; e.programMs = 600.0f; }
            e.kneeDb = knee[ri];
            e.autoGain = v.on (pAutoGain);
            e.link = v[pLink] >= 50.0f ? 1.0f : 0.0f;
            e.outputDb = clampf (e.outputDb, -5.0f, 24.0f);         // la façade va jusqu'à +24 dB
            e.thresholdDb = clampf (e.thresholdDb, -40.0f, 0.0f) + thrOfs[ri];
            e.sat = Sat::Console; e.satDrive = 0.08f;
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 400.0f);
            break;
        }
        case Model::A2500:
        {
            // API 2500 (fiche) : VCA, détecteur RMS ; seuil -20 à +10 dBu ; attaque 30 µs/100 µs/300 µs/1/3/10/30 ms ;
            // ratios 1,5/2/3/4/6/10/inf ; release variable 50 ms à 3 s ; genou Hard/Med/Soft ; type New (direct)
            // ou Old (contre-réaction) ; Thrust Norm/Med/Loud (filtre du sidechain) ; link IND/50 %/100 %.
            static const float k[] = { 0.0f, 6.0f, 12.0f };
            static const float l[] = { 0.0f, 50.0f, 100.0f };
            static const float r[] = { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f, 1000.0f };
            static const float a[] = { 0.03f, 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
            e.feedback = v.on (pFeedback);
            e.detector = Detector::Rms; e.rmsMs = 0.5f;
            e.kneeDb = snap (e.kneeDb, k, 3, false);
            e.ratio = e.ratio > 20.0f ? 1000.0f : snap (e.ratio, r, 6, true);
            e.attackMs = snap (e.attackMs, a, 7, true);
            e.releaseMs = clampf (e.releaseMs, 50.0f, 5000.0f);   // le cadran de la façade va au-delà de 3 s
            if (e.autoRelease) { e.releaseMs = 80.0f; e.releaseSlowMs = 1500.0f; }
            e.thresholdDb = clampf (e.thresholdDb, -40.0f, 0.0f);
            e.outputDb = clampf (e.outputDb, -20.0f, 20.0f);
            e.punch = v.choice (pPunch);   // Thrust : 0 Norm, 2 Med, 3 Loud
            e.link = snap (v[pLink], l, 3, false) / 100.0f;
            e.sat = Sat::Transformer; e.satDrive = 0.2f;
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 250.0f);
            break;
        }
        case Model::DB160X:
        {
            // dbx 160X (fiche) : VCA, RMS vrai ; seuil -40 à +20 dBu ; ratio 1:1 à inf:1 puis jusqu'à -1:1 (Infinity+,
            // inversion de la dynamique) ; genou OverEasy ou dur ; pas de réglage de temps : attaque selon le dépassement
            // (15 ms à 10 dB, 5 ms à 20 dB, 3 ms à 30 dB), release à vitesse constante ~125 dB/s ; sortie ±20 dB.
            // Bouton RATIO : 1 à 20 = ratio, 20 à 30 = inf:1, 30 à 40 = Infinity+ jusqu'à -1:1.
            static const float k[] = { 0.0f, 12.0f };
            e.detector = Detector::Rms; e.rmsMs = 4.0f;
            e.kneeDb = snap (e.kneeDb, k, 2, false);
            const float rp = v[pRatio];
            if (rp <= 20.0f) e.ratio = std::max (1.0f, rp);
            else if (rp <= 30.0f) e.ratio = 1000.0f;
            else { e.ratio = 1000.0f; e.slope = -1.0f - (rp - 30.0f) / 10.0f; }   // -1 (inf) à -2 (-1:1)
            e.thresholdDb = clampf (e.thresholdDb, -40.0f, 0.0f);
            e.outputDb = clampf (e.outputDb, -20.0f, 20.0f);
            // ATTACK et RELEASE de la façade : 15 ms et 160 ms (20 dB à 125 dB/s) par défaut, les valeurs de la fiche
            e.attackProgram = true; e.attackMs = clampf (v[pDbxAttack], 0.1f, 200.0f);
            e.releaseRateDbS = 20000.0f / clampf (v[pDbxRelease], 10.0f, 3000.0f); e.releaseMs = 80.0f;
            e.autoRelease = false;
            e.link = v[pLink] >= 50.0f ? 1.0f : 0.0f;
            e.sat = Sat::Transformer; e.satDrive = 0.05f;
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 320.0f);
            break;
        }
        case Model::PressorX:
        {
            // Empirical Labs Distressor EL8-X (fiche) : 8 courbes au bouton RATIO : 1:1 (chaleur sans compression),
            // 2, 3, 4, 6, 10:1 « Opto » (détecteur optique séparé, release jusqu'à 20 s), 20:1, Nuke (brickwall) ;
            // attaque 50 µs à 50 ms ; release 50 ms à 3,5 s ; Dist 2 (harmonique 2, lampe), Dist 3 (harmonique 3,
            // bande) ; British Mode (surcharge façon 1176, sur tous les ratios) ; détecteur : passe-haut 100 Hz ou
            // accentuation des aigus (band emphasis).
            static const float r[] = { 1, 2, 3, 4, 6, 10, 20 };
            const float rp = v[pRatio];
            const bool nuke = rp > 25.0f;
            e.ratio = nuke ? 1000.0f : snap (rp, r, 7, true);
            const bool opto = ! nuke && e.ratio > 8.0f && e.ratio < 15.0f;
            e.detector = opto ? Detector::Opto : (v.on (pPxPeak) ? Detector::Peak : Detector::Rms);   // AUDIO DETECTOR de la façade
            e.rmsMs = 1.0f;
            e.attackMs = clampf (e.attackMs, 0.05f, 50.0f);
            e.releaseMs = clampf (e.releaseMs, 50.0f, opto ? 20000.0f : 3500.0f);
            e.releaseSlowMs = opto ? e.releaseMs * 4.0f : e.releaseMs * 3.0f;
            e.kneeDb = nuke ? 0.0f : 4.0f;   // genou « classique »
            if (e.ratio <= 1.0f) e.thresholdDb = 100.0f;   // 1:1 : aucune compression, juste la couleur
            e.inputDb = 0.0f;
            e.sat = Sat::Tube; e.satDrive = 0.1f;          // mode propre : un peu d'harmonique 2
            e.satPreGain = true;                           // la couleur vient de l'étage d'entrée
            e.satDrive += 0.05f * clampf (v[pThd], 0.0f, 10.0f);   // SATURATION de la façade : Off / 1 / 2 / 3
            e.dist2 = v.on (pDist2) ? 0.25f : 0.0f;
            e.dist3 = v.on (pDist3) ? 0.4f : 0.0f;
            if (v.on (pFetAll))
            {
                // British Mode : courbe de surcharge façon 1176 « all buttons »
                e.overshoot = 0.08f; e.attackLagMs = 1.5f; e.thresholdDb -= 3.0f;
                e.sat = Sat::Fet; e.satDrive = 0.35f; e.satGrMod = 0.4f; e.satPreGain = true;
            }
            const int det = v.choice (pDetector);
            e.scHpfHz = det == 1 ? 100.0f : 0.0f;
            e.scEmphDb = det == 2 ? 8.0f : 0.0f;
            e.link = v[pLink] >= 50.0f ? 1.0f : 0.0f;
            break;
        }
        case Model::Fair670:
        {
            // Fairchild 670 (bulletin technique) : vari-mu à lampes ; 6 time constants (attaque / release) :
            // 0,2 ms/0,3 s ; 0,2 ms/0,8 s ; 0,4 ms/2 s ; 0,8 ms/5 s ; 0,4 ms/2 s (transitoire) à 10 s (crêtes répétées) ;
            // 0,2 ms/0,3 s, 10 s, 25 s (programme constamment fort) ; ratio de 2:1 à 30:1 selon la limitation ;
            // < 1 % de distorsion à 10 dB de limitation ; 20 Hz-15 kHz.
            const auto t = timeConst (v.choice (pTimeConst));
            e.detector = Detector::VariMu;
            const float r0 = clampf (v[pFairRatio], 2.0f, 30.0f);      // RATIO de la façade (2:1 = d'origine)
            e.varimuR0 = limit ? std::max (4.0f, r0) : r0;
            e.varimuK = 1.0f;                 // ratio local 2:1 au seuil, ~22:1 à 20 dB, 30:1 à 28 dB
            e.kneeDb = 6.0f;
            const int attTc = (int) std::lround (v[pFairAttTc]);          // ATTACK de la façade (0 = suit le TIME CONSTANT)
            e.attackMs = attTc >= 1 ? timeConst (attTc).attackMs : t.attackMs;
            e.releaseMs = t.releaseMs;
            e.releaseSlowMs = t.slowMs;
            e.autoRelease = t.program;
            e.releaseGeometric = true;
            e.programMs = v.choice (pTimeConst) == 6 ? 2500.0f : 800.0f;   // position 6 : 25 s seulement si ça dure
            e.inputDb = clampf (v[pInput], -24.0f, 20.0f);
            e.outputDb = clampf (e.outputDb, -20.0f, 20.0f);
            e.thresholdDb = clampf (e.thresholdDb, -30.0f, 0.0f);
            e.sat = Sat::Tube; e.satDrive = 0.16f; e.satGrMod = 0.15f;
            e.scExternal = false;
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 400.0f);
            e.outLpfHz = 18000.0f;            // bande passante 20 Hz-15 kHz ±1 dB
            break;
        }
        case Model::VariMuV:
        {
            // Manley Variable Mu (fiche) : vari-mu à lampes ; attaque variable 25 à 70 ms ; recovery 0,2 / 0,4 / 0,6 /
            // 4 / 8 s ; Compress 1,5:1 genou doux ; Limit de 4:1 à 20:1 au-delà de 12 dB, genou qui s'adoucit avec la
            // limitation ; passe-haut du sidechain 100 Hz (1 pôle) ; entrée ±8 dB ; 20 Hz-25 kHz.
            static const float rec[] = { 200.0f, 400.0f, 600.0f, 4000.0f, 8000.0f };
            e.detector = Detector::VariMu;
            // RATIO, ATTACK, RELEASE de la façade : 1,5:1, 25 ms et 200 ms par défaut (le réglage d'origine)
            const float r0 = clampf (v[pVmRatio], 1.0f, 10.0f);
            if (limit) { e.varimuR0 = std::max (4.0f, r0); e.varimuK = 1.0f; e.kneeDb = 3.0f; }   // 20:1 vers 16 dB de dépassement
            else       { e.varimuR0 = r0; e.varimuK = 0.0001f; e.kneeDb = 10.0f; }
            e.attackMs = clampf (v[pVmAttack], 5.0f, 70.0f);
            e.releaseMs = clampf (v[pVmRelease], 50.0f, 5000.0f);
            (void) rec;
            e.autoRelease = v.on (pAutoRelease);                 // AUTO RELEASE de la façade
            if (e.autoRelease) { e.releaseSlowMs = e.releaseMs * 6.0f; e.programMs = 800.0f; }
            e.autoGain = v.on (pAutoGain);
            e.inputDb = clampf (v[pInput], -8.0f, 8.0f);
            e.outputDb = clampf (e.outputDb, -20.0f, 20.0f);
            e.thresholdDb = clampf (e.thresholdDb, -30.0f, 0.0f);
            e.sat = Sat::Tube; e.satDrive = 0.14f; e.satGrMod = 0.15f;
            e.link = v[pLink] >= 50.0f ? 1.0f : 0.0f;
            e.scHpfHz = v.on (pHfRolloff) ? 100.0f : 0.0f;   // HP SC
            break;
        }
        case Model::ShadowMaster:
        {
            // Shadow Hills Mastering Compressor (fiche) : étage optique (2:1 fixe, attaque lente, release en deux temps
            // façon LA-2A ; seuil et gain seulement) puis étage discret VCA (ratios 1,2/2/3/4/6/10, attaques
            // 0,1/0,3/1/3/10/30 ms, releases 0,1 à 1,2 s ou Auto) ; transformateurs de sortie : Nickel (le plus doux),
            // Iron (harmoniques paires classe A, bosse vers 110 Hz), Steel (le plus de distorsion, renfort vers 40 Hz).
            static const float r[] = { 1.2f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f };
            static const float a[] = { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
            static const float rel[] = { 100.0f, 250.0f, 500.0f, 800.0f, 1200.0f };
            const float userThr = clampf (e.thresholdDb, -40.0f, 0.0f);
            // étage optique : seuil propre (OPTICAL 0 = coupé, 1..10 = de +4 à -14 dB autour du seuil discret)
            const float ot = v[pOptThr];
            const float optThr = ot < 0.5f ? 100.0f : userThr + 6.0f - 2.0f * ot;
            e.detector = Detector::Opto;
            e.thresholdDb = optThr;
            e.ratio = 2.0f; e.kneeDb = v[pKnee] * (10.0f / 6.0f);   // KNEE de la façade : 6 (défaut) = 10 dB d'origine
            e.attackMs = 20.0f; e.releaseMs = 40.0f; e.releaseSlowMs = 1500.0f; e.autoRelease = true;
            // étage discret VCA
            e.secondStage = v.on (pSmDiscrete);                     // DISCRETE de la façade (en service par défaut)
            e.stage2Ratio = snap (clampf (v[pRatio], 1.2f, 10.0f), r, 6, true);
            e.stage2Offset = userThr - optThr;
            e.stage2AttackMs = snap (clampf (v[pAttack], 0.1f, 30.0f), a, 6, true);
            e.stage2ReleaseMs = v.on (pAutoRelease) ? 400.0f : snap (clampf (v[pRelease], 100.0f, 1200.0f), rel, 5, true);
            e.inputDb = clampf (v[pInput], -20.0f, 20.0f);
            switch (v.choice (pXfmr))
            {
                case 1:  e.sat = Sat::Transformer; e.satDrive = 0.15f; e.dist2 = 0.07f; e.lfBumpHz = 110.0f; e.lfBumpDb = 1.0f; break; // Iron
                case 2:  e.sat = Sat::Transformer; e.satDrive = 0.5f; e.lfBumpHz = 40.0f; e.lfBumpDb = 1.5f; break;                 // Steel
                default: e.sat = Sat::Transformer; e.satDrive = 0.08f; break;                                                         // Nickel
            }
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 400.0f);
            break;
        }

        case Model::N3309:
        {
            // Neve 33609 (fiche) : pont de diodes, classe A ; compresseur (contre-réaction façon 2254) puis limiteur,
            // sidechains séparés. Compresseur : ratios 1,5/2/3/4/6:1, genou doux (ratio atteint 5 à 10 dB au-dessus
            // du seuil), seuil -20 à +10 dBu, attaque ~3-6 ms, recovery 100/400/800/1500 ms ou Auto (100 ms / 2 s).
            // Limiteur : seuil +4 à +15 dBu, ratio > 100:1, attaque 2 ms (lente 4 ms), recovery 50 à 800 ms.
            // Slow attack (33609/N) : attaque plus lente et sidechain -6 dB/oct sous 100 Hz.
            static const float r[] = { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f };
            static const float rec[] = { 100.0f, 400.0f, 800.0f, 1500.0f };
            const bool slowAtt = v.on (pSlowAttack);
            e.feedback = true;
            e.detector = Detector::Rms; e.rmsMs = 1.0f;
            e.ratio = snap (clampf (e.ratio, 1.5f, 6.0f), r, 5, true);
            e.kneeDb = v[pKnee] * (10.0f / 6.0f);                     // KNEE de la façade : 6 (défaut) = 10 dB d'origine
            e.attackMs = clampf (v[pN33Attack], 1.0f, 20.0f) * (slowAtt ? 2.0f : 1.0f);   // ATTACK de la façade (3 ms = fiche)
            e.releaseMs = snap (clampf (e.releaseMs, 100.0f, 1500.0f), rec, 4, true);
            if (e.autoRelease) { e.releaseMs = 100.0f; e.releaseSlowMs = 2000.0f; e.programMs = 800.0f; e.releaseGeometric = true; }
            if (slowAtt) e.scHpfHz = std::max (e.scHpfHz, 100.0f);
            e.thresholdDb = clampf (e.thresholdDb, -38.0f, -8.0f);   // -20 à +10 dBu (0 dBFS = +18 dBu)
            e.outputDb = clampf (e.outputDb, 0.0f, 20.0f);
            if (limit)
            {
                // limiteur après le compresseur : seuil +4..+15 dBu = -14..-3 dBFS, ratio > 100:1
                const float limThr = v[pLimLevel] - 18.0f;
                e.secondStage = true;
                e.stage2Ratio = 100.0f;
                e.stage2Offset = limThr - e.outputDb - e.thresholdDb;   // le gain du compresseur précède le limiteur
                e.stage2AttackMs = slowAtt ? 4.0f : 2.0f;
                e.stage2ReleaseMs = 200.0f;
            }
            e.sat = Sat::Diode; e.satDrive = 0.12f; e.satGrMod = 0.6f;
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 220.0f);
            break;
        }

        case Model::ZenerX:
        {
            // Chandler / EMI TG12413 Zener Limiter (fiche) : Comp 1 (2:1, temps lents, façon Altec 436 / RS124),
            // Comp 2 (courbe de Comp 1, releases rapides), Limit (rapide, façon Fairchild 660) ; attaque 11 crans
            // 5-100 ms (28-570 ms en Comp 2) ; release 21 crans 10 ms-2 s ; passe-haut du sidechain 30/50/90/150/300 Hz ;
            // fonction THD : contourne le limiteur et pousse le circuit à 2 % de THD et plus.
            static const float att[] = { 5, 8, 12, 18, 25, 37, 50, 62, 75, 87, 100 };
            static const float att2[] = { 28, 47, 68, 100, 125, 210, 285, 350, 425, 495, 570 };
            static const float rel[] = { 10, 25, 50, 65, 75, 100, 125, 150, 200, 250, 300, 350, 400, 450, 500, 625, 750,
                                         1000, 1250, 1500, 2000 };
            static const float hp[] = { 30, 50, 90, 150, 300 };
            const int mode = v.choice (pZenerMode);
            e.detector = Detector::Peak;
            const float kneeK = v[pKnee] / 6.0f;                        // KNEE de la façade : 6 = courbe d'origine
            if (mode == 2) { e.ratio = 20.0f; e.kneeDb = 4.0f * kneeK; }                              // Limit
            else           { e.ratio = clampf (v[pZxRatio], 1.5f, 20.0f); e.kneeDb = 6.0f * kneeK; }  // Comp : RATIO de la façade
            e.attackMs = mode == 1 ? snap (clampf (e.attackMs, 28.0f, 570.0f), att2, 11, true)
                                   : snap (clampf (e.attackMs, 5.0f, 100.0f), att, 11, true);
            float r = snap (clampf (e.releaseMs, 10.0f, 2000.0f), rel, 21, true);
            if (mode == 0) r = std::max (r, 300.0f);                 // Comp 1 : temps lents
            e.releaseMs = r;
            e.autoRelease = v.on (pAutoRelease);                    // AUTO RELEASE de la façade
            if (e.autoRelease) { e.releaseSlowMs = r * 4.0f; e.programMs = 800.0f; }
            const float thd = v[pThd];
            if (thd > 0.05f)
            {
                // THD : limiteur contourné, le circuit est poussé (2 % et plus)
                e.thresholdDb = 100.0f;
                e.sat = Sat::Zener; e.satDrive = 0.3f + 0.05f * thd; e.satPreGain = true;
            }
            else { e.sat = Sat::Zener; e.satDrive = 0.05f; e.satPreGain = true; }
            static const float charK[] { 0.6f, 1.0f, 1.8f };            // CHARACTER : Smooth / Classic (d'origine) / Push
            e.satDrive *= charK[std::clamp (v.choice (pZxChar), 0, 2)];
            e.scHpfHz = e.scHpfHz >= 10.0f ? snap (clampf (e.scHpfHz, 30.0f, 300.0f), hp, 5, true) : 0.0f;
            break;
        }
        case Model::ProCX:
        {
            // FabFilter Pro-C 2 (manuel) : 8 styles : Clean (direct, très peu de distorsion, programme), Classic
            // (contre-réaction vintage, très programme), Opto (lent, genou très doux), Vocal (ratio et genou
            // automatiques), Mastering (transparent), Bus (colle, release qui respire), Punch (analogique
            // traditionnel), Pumping (pompage marqué). Plages complètes de ratio, genou, attaque et release.
            e.inputDb = clampf (v[pInput], -24.0f, 24.0f);
            e.detector = v.choice (pDetector) == 1 ? Detector::Rms : Detector::Peak;
            e.rmsMs = 10.0f;
            e.autoRelease = v.on (pPcAutoRel);   // tous les styles dépendent du programme, sauf si AUTO RELEASE est coupé
            e.releaseSlowMs = e.releaseMs * 2.0f;
            switch (v.choice (pProMode))
            {
                case 1: // Classic
                    e.feedback = true; e.sat = Sat::Transformer; e.satDrive = 0.15f;
                    e.releaseSlowMs = e.releaseMs * 4.0f; break;
                case 2: // Bus
                    e.detector = Detector::Rms; e.rmsMs = 20.0f;
                    e.releaseSlowMs = e.releaseMs * 3.0f; e.programMs = 250.0f;
                    e.sat = Sat::Console; e.satDrive = 0.06f; break;
                case 3: // Punch
                    e.detector = Detector::Rms; e.rmsMs = 1.0f;
                    e.kneeDb = std::min (e.kneeDb, 3.0f);
                    e.sat = Sat::Console; e.satDrive = 0.1f; break;
                case 4: // Opto
                    e.detector = Detector::Opto;
                    e.kneeDb = std::max (e.kneeDb, 14.0f);
                    e.attackMs = std::max (e.attackMs * 2.0f, 5.0f);
                    e.releaseSlowMs = e.releaseMs * 5.0f; break;
                case 5: // Vocal : ratio et genou automatiques
                    e.ratio = 3.0f; e.kneeDb = 14.0f;
                    e.detector = Detector::Rms; e.rmsMs = 5.0f; break;
                case 6: // Mastering : transparent
                    e.detector = Detector::Rms; e.rmsMs = 5.0f;
                    e.autoRelease = v.on (pAutoRelease); break;
                case 7: // Pumping : retour à vitesse constante, très audible
                    e.detector = Detector::Rms; e.rmsMs = 1.0f;
                    e.releaseRateDbS = 12000.0f / std::max (10.0f, e.releaseMs); break;
                default: break;   // Clean
            }
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 400.0f);
            break;
        }

        case Model::RCRen:
            // Waves Renaissance Compressor (manuel) : ratio jusqu'à 50:1 ; seuil -60 à 0 dB ; release ARC
            // (automatique, programme) ou manuel ; Behavior Electro (le retour accélère sous 3 dB de réduction) ou
            // Opto (il ralentit) ; Character Warm (harmoniques graves qui montent avec la réduction) ou Smooth.
            e.detector = Detector::Rms; e.rmsMs = 5.0f;
            e.ratio = clampf (e.ratio, 1.0f, 40.0f);
            e.kneeDb = std::min (e.kneeDb, 10.0f);
            e.attackMs = clampf (e.attackMs, 0.5f, 500.0f);
            e.releaseMs = clampf (e.releaseMs, 5.0f, 5000.0f);
            e.releaseShape = v.choice (pBehavior) == 1 ? 2 : 1;
            if (e.autoRelease) { e.releaseSlowMs = e.releaseMs * 2.5f; e.releaseGeometric = true; }   // ARC
            e.thresholdDb = clampf (e.thresholdDb, -60.0f, 0.0f);
            if (v.choice (pCharacter) == 0) { e.sat = Sat::Tube; e.satDrive = 0.03f; e.satGrMod = 3.0f; }   // Warm
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 220.0f);
            break;

        case Model::RCVox:
        {
            // Waves Renaissance Vox (manuel) : trois commandes. COMPRESSION (0 à -36) réunit seuil et ratio, genou
            // doux, make-up automatique ; GATE : expandeur vers le bas très doux ; GAIN : plafond de sortie
            // (limiteur Clip-Guard). Temps automatiques (ARC). De-esser et Air : bonus Chènevières (absents de l'original).
            const float comp = clampf (e.thresholdDb, -36.0f, 0.0f);
            e.thresholdDb = comp;
            e.ratio = 1.5f + (-comp / 36.0f) * 4.5f;     // le ratio grandit avec la compression (1,5:1 -> 6:1)
            e.kneeDb = 12.0f;
            e.detector = Detector::Rms; e.rmsMs = 5.0f;
            e.attackMs = 3.0f;
            e.releaseMs = 80.0f; e.releaseSlowMs = 600.0f; e.autoRelease = true; e.releaseGeometric = true;
            switch (v.choice (pVoxMode))   // FAST (d'origine) / SMOOTH / NATURAL de la façade
            {
                case 1:  e.attackMs = 10.0f; e.releaseMs = 150.0f; e.releaseSlowMs = 1200.0f; break;
                case 2:  e.attackMs = 20.0f; e.releaseMs = 250.0f; e.releaseSlowMs = 2000.0f; e.kneeDb = 16.0f; break;
                default: break;
            }
            e.autoGain = true;
            e.clipGuard = true;
            e.gateDb = v[pGate];
            e.gateSlope = 1.0f; e.gateRangeDb = 20.0f;   // expansion 1:2, douce
            e.deEss = v.on (pDeEss);
            e.deEssHz = v[pDeEssFreq];
            e.airDb = v[pAir] / 100.0f * 6.0f;
            e.scHpfHz = clampf (e.scHpfHz, 0.0f, 200.0f);
            break;
        }

        default: break;
    }

    // Les modèles à bouton INPUT
    switch (m)
    {
        case Model::Fair670: case Model::VariMuV: case Model::ShadowMaster: case Model::ProCX: break;
        default: e.inputDb = 0.0f; break;
    }
    // LINK réglable seulement sur A-2500, Bus-Comp G, DB-160X, Pressor-X, Vari-Mu V

    // Réglages communs du tiroir : jamais modifiés par le modèle
    e.autoGain = v.on (pAutoGain) || (e.autoGain && m == Model::RCVox);   // Auto Gain : global, comme dans Logic
    e.trimInDb = v[pTrimIn];
    e.trimOutDb = v[pTrimOut];
    e.dist = v.choice (pDist);
    e.limiter = v.on (pLimOn) || e.clipGuard;
    e.limCeilDb = v.on (pLimOn) ? v[pLimCeil] : -0.1f;
    e.scFilt = v.choice (pScFilt);
    e.scFreqHz = v[pScFreq];
    e.scListen = v.on (pScListen);
    return e;
}
} // namespace comp
