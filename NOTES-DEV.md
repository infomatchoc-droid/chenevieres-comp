# Chènevières Comp — notes de développement

## Principe

- **16 modèles dans un seul plugin.** Le choix du modèle est un paramètre (`model`), automatisable.
- **Réglages partagés** (`Source/Params.h`) : seuil, ratio, attaque, relâchement, knee, gains, mix, HPF sidechain,
  link, comp/limit… Ils ne changent **jamais** quand on change de modèle. Chaque modèle les « lit » à sa façon dans
  `Source/Interpret.cpp` (bornes, crans, temps fixes). En revenant sur un modèle, on retrouve ses réglages à l'identique,
  et l'automation du DAW continue de marcher.
- **Réglages propres** (Punch, Feed back, Time constant, Zener drive…) : mémorisés par modèle.
- Seul cas où un changement de modèle écrit un paramètre : en arrivant sur Fair-670 / Vari-Mu V, le TIME CONSTANT est
  déduit du relâchement (`onModelChanged`). Tourner le TIME CONSTANT écrit attaque et relâchement partagés.
- Façades : les commandes « Input » des FET-76, Pressor-X et Zener-X, la Peak Reduction des Opto, etc. seront liées au
  seuil partagé par une correspondance `map` (affichée = a × paramètre + b) dans le fichier de façade.

## Moteur (`Source/CompEngine.cpp`, C++ pur)

Suréchantillonnage ×2 (JUCE, FIR, latence annoncée au DAW), puis par échantillon : gain d'entrée, sidechain (interne,
retour de sortie en feed back, ou externe), filtres du sidechain (HPF, pente Punch), détection crête / RMS / optique /
vari-mu, courbe (seuil, ratio, knee), temps (relâchement auto ou dépendant du programme, cellule optique à deux temps
avec mémoire), second étage (Shadow Master, Zener-X Dual), saturation propre au modèle, de-esser / air / gate (RC-Vox),
mix parallèle, gain de sortie. Bypass = mix 0 avec les mêmes lissages (pas de clic, latence conservée).

Tests : `ctest` (EngineTest) — pas de NaN, compression présente sur les 16 modèles, courbe statique du A-2500,
passage des réglages entre modèles, mix 0 %.

## Interface (v0.2) : `Source/SimpleView.cpp`

Interface unique et sobre, sur le modèle du Compressor de Logic (les façades sont mises de côté, voir plus bas) :
- onglets des 16 modèles en haut ;
- Input Gain (gauche) et Output Gain (droite) avec leurs vumètres : réglages communs `trimin` / `trimout` ;
- au centre : vue METER (vu-mètre de réduction de gain) ou GRAPH (courbe de transfert du modèle, point du signal en direct),
  puis Threshold, Ratio, Make Up, Auto Gain, Knee, Attack, Release, Auto release. Les valeurs affichées sont celles que
  le modèle utilise vraiment (crans, bornes, temps fixes) ;
- à droite, bascule OUTPUT (Limiter + seuil, Distortion Off/Soft/Hard/Clip, Mix) / SIDE CHAIN (source interne/externe,
  filtre Off/HP/LP/BP + fréquence, HPF du modèle, Listen, Link pour les modèles qui l'ont) ;
- en bas, les réglages propres au modèle choisi (Punch, Time constant, modes du Pressor-X, de-esser du RC-Vox…).

Section de sortie commune (moteur, après le mix) : gain de sortie → distortion → limiteur crête couplé (attaque
instantanée dans le domaine suréchantillonné, relâchement 60 ms). Auto Gain est désormais global (tous les modèles).
Les nouveaux paramètres sont ajoutés en fin de liste : les sessions existantes se rouvrent sans changement.

Polices et images partagées (`look::Resources`, Look.cpp) : libérées à l'arrêt de JUCE (DeletedAtShutdown),
jamais en variables statiques. Sous Windows, une police DirectWrite ou une image Direct2D libérée au déchargement
de la DLL fait planter l'hôte à la fermeture (corrigé en 0.2.1).

Cycle de vie complet (ouverture, clics partout, audio, fermeture, destruction) : `CompLifeCycle`, à lancer aussi
dans un build `-fsanitize=address` ; il ne doit afficher aucun « Leaked objects ».

Capture : `CompSnapshot sortie.png model=a2500 [graph] [sidechain] [param=valeur…]`.

## Façades (`tools/facades/`) — mises de côté pour plus tard

1. `design/facades-originales/<modèle>.png` : visuel d'origine (2172 × 724).
2. `tools/facades/layouts/<modèle>.json` : position des boutons rotatifs (centre, rayon, calibration valeur → angle),
   boutons lumineux (rectangles, valeurs), voyants, vu-mètres, textes à refaire, en-tête (logo retiré, titre recalé).
3. `python3 build_assets.py ../../Resources/panels ../../Source/layouts <modèle>` : façade de base (boutons éteints,
   sans pointeurs ni aiguilles), capuchons sans pointeur, boutons allumés avec halo, voyants.
4. `python3 gen_layouts.py` : `Source/Layouts.inc`.
Tant qu'un modèle n'a pas son fichier de façade, le plugin affiche une façade générique (6 boutons) avec le vrai son.

État : A-2500 fait. Les 15 autres à préparer.

## Publier

Comme l'EQ : la version est dans `CMakeLists.txt`, les installeurs sont dans les artefacts du build GitHub
(Windows `.exe`, Mac `.pkg`, kits de signature AAX).

## Modèles calés sur leur fiche technique (v0.3+)

Outil de mesure : `g++ -O2 -std=c++20 -I. tools/measure/measure.cpp Source/CompEngine.cpp Source/Interpret.cpp -o measure`
puis `./measure fet76 ratio=4 threshold=-20 attack=0.3 release=300` : courbe statique, pente, THD, attaque, retour
après une salve courte (50 ms) et longue (2 s).

### FET-76 ← UREI / Universal Audio 1176LN
Fiche : attaque 20-800 µs, release 50 ms-1,1 s, ratios 4/8/12/20, pas de seuil réglable (le seuil interne dépend du
ratio : -32 / -27 / -26 / -25 dBm), < 0,5 % THD en limitation (release 1,1 s), release et ratio dépendants du programme,
All buttons : ratio entre 12:1 et 20:1, polarisations décalées, attaque retardée sur les transitoires, forte distorsion.
Mesuré : décalage de seuil -7 / -2 / -1 / 0 dB ; 4:1 qui glisse vers 5:1 en compression soutenue ; retour après un
transitoire = réglage (52 / 310 / 1138 ms pour 50 / 300 / 1100), 2 à 2,4 fois plus lent après une compression soutenue ;
THD 0,05-0,2 % entre 8 et 15 dB de réduction ; All buttons : seuil -3 dB, courbe qui recule légèrement, 0,3 % à 10 dB
et plusieurs % au-delà de 18 dB de réduction.

### Opto-2A ← Teletronix LA-2A
Fiche : attaque moyenne 10 ms ; release 60 ms pour 50 %, puis 1 à 15 s pour le reste selon l'historique (plus rapide
après une compression brève) ; Compress ~3:1, Limit ~12:1 à ∞, ratios non linéaires ; jusqu'à 40 dB de réduction ;
< 0,35 % de distorsion ; R37 : accentuation des aigus du sidechain (pré-accentuation FM 75 µs).
Moteur : la contre-réaction convertit enfin le ratio (pente 1 - R sur la sortie), sinon 3:1 donnait 1,7:1 ; cellule
optique à deux composantes (moitié rapide = releaseMs, moitié lente de 10 à 100 % de releaseSlowMs selon une mémoire
qui se charge en 2,5 s et oublie en 8 s, interpolation géométrique).
Mesuré : 3:1 atteint au-dessus du genou (14 dB), Limit ~11:1 ; attaque ~8 ms ; retour 50 % en 70-90 ms, 90 % en 0,6 s
après une compression brève et 1,7 s après 2 s à -18 dB ; THD 0,1 à 0,37 %. EMPHASIS (R37) : plateau +15 dB à 2,1 kHz.

### Opto-3A ← Teletronix / UREI LA-3A
Fiche : cellule T4B en contre-réaction, électronique à transistors ; attaque 1,5 ms ou moins, plus lente sur les petits
transitoires ; release 60 ms pour 50 % puis 0,5 à 5 s selon la durée ; Limit : ratio qui approche 50:1 ; < 0,3 % THD.
Mesuré : Compress 3,5:1 au-dessus du genou, Limit ~20:1 et plus ; attaque ~1,8 ms ; retour 50 % en 58-77 ms, 90 % en
0,34 s (brève) à 1 s (longue) ; THD 0,05 à 0,15 %.

### Tube-One B ← Tube-Tech CL 1B
Fiche : optique, lampes push-pull ; seuil off à -40 dBu ; ratio 2:1 à 10:1 ; attaque 0,5-300 ms ; release 50 ms-10 s ;
sélecteur Fixed (1 ms / 50 ms), Manual, Fix/Man (release rapide fixe + lent manuel = release adaptatif).
Nouveau réglage ATTACK / RELEASE (param `arselect`). Mesuré : Fixed 50 % en 61 ms ; Manual (1 s) 63 % en ~1 s ;
Fix/Man 90 % en 0,22 s (brève) à 0,6 s (longue) ; 4:1 ; THD 0,1 à 0,2 %.

### Bus-Comp G ← SSL série G (compresseur de bus)
Fiche : VCA ; ratios 2, 4, 10:1 ; attaque 0,1/0,3/1/3/10/30 ms ; release 0,1/0,3/0,6/1,2 s ou Auto (plusieurs étages,
programme) ; seuil -15 à +15 dB ; make-up -5 à +15 dB ; genou qui se déplace avec le ratio (ratio bas = seuil plus bas).
Les décalages de seuil par ratio (-4 / -2 / 0 dB) sont estimés : la fiche ne les chiffre pas.
Mesuré : 4:1 net ; Auto 50 % en 78 ms (brève) / 0,73 s (longue) ; THD 0,02 à 0,05 %.

### A-2500 ← API 2500
Fiche : VCA, RMS ; seuil -20 à +10 dBu ; attaque 30 µs/100 µs/300 µs/1/3/10/30 ms ; ratios 1,5/2/3/4/6/10/inf ; release
variable ; genou Hard/Med/Soft ; New (direct) / Old (contre-réaction) ; Thrust Norm/Med/Loud ; link IND/50/100 %.
Interface : THRUST (NORM / MED / LOUD), TYPE (NEW / OLD). Mesuré : 4:1 en New et en Old (genou plus doux en Old) ;
THD 0,1 à 0,19 %.

### DB-160X ← dbx 160X
Fiche : VCA, RMS vrai ; seuil -40 à +20 dBu ; ratio 1:1 à inf:1 puis jusqu'à -1:1 (Infinity+) ; OverEasy ou dur ; pas de
réglage de temps : attaque selon le dépassement (15 / 5 / 3 ms pour 10 / 20 / 30 dB), release ~125 dB/s ; sortie ±20 dB.
Moteur : pente imposée (`slope`), attaque selon le dépassement (`attackProgram`), release à vitesse constante
(`releaseRateDbS`). Bouton RATIO : 1-20 ratio, 20-30 inf:1, 30-40 Infinity+ jusqu'à -1:1 ; Attack affiche
« Programme », Release « 125 dB/s ». Mesuré : 4:1 net ; -1:1 au maximum ; attaque 18,8 / 7,2 / 4,3 ms.

### Pressor-X ← Empirical Labs Distressor EL8-X
Fiche : 8 courbes au bouton RATIO (1:1 chaleur sans compression, 2, 3, 4, 6, 10:1 Opto, 20:1, Nuke brickwall) ; attaque
50 µs-50 ms ; release 50 ms-3,5 s (20 s en Opto) ; Dist 2 (H2, lampe), Dist 3 (H3, bande) ; British Mode ; détecteur
passe-haut 100 Hz ou band emphasis. Les anciens modes Clean/Classic/Brit/Tape/Nuke (inventés) sont remplacés :
RATIO > 25 = Nuke ; 10:1 = Opto ; DETECTOR OFF / HP 100 / BAND ; BRITISH MODE (ancien bouton ∞) ; DIST 2 ; DIST 3.
La couleur suit le niveau d'entrée. Mesuré : THD 0,05 / 0,3 / 1,4 % à -20 / -8 / 0 dBFS ; Dist 2 0,3 à 3,3 % ;
Dist 3 0,2 à 11 %.

### Fair-670 ← Fairchild 670
Fiche (bulletin technique) : time constants 0,2 ms/0,3 s ; 0,2/0,8 s ; 0,4/2 s ; 0,8/5 s ; 0,4 ms/2 s à 10 s (programme) ;
0,2 ms/0,3, 10, 25 s (programme) ; ratio de 2:1 à 30:1 selon la limitation ; < 1 % THD à 10 dB ; 20 Hz-15 kHz.
Moteur : courbe vari-mu généralisée (ratio local = R0 + K x dépassement), release « programme » à interpolation
géométrique. Mesuré : ratio 1,6 -> 20:1 ; TC5 1,8 s (transitoire) / > 7 s (soutenu) ; TC6 0,27 s / très lent ; THD < 0,2 %.

### Vari-Mu V ← Manley Variable Mu
Fiche : attaque 25-70 ms ; recovery 0,2/0,4/0,6/4/8 s ; Compress 1,5:1 genou doux ; Limit de 4:1 à 20:1 au-delà de
12 dB ; passe-haut du sidechain 100 Hz ; entrée ±8 dB. Ce modèle n'a plus de time constants (c'était faux) : ATTACK et
RELEASE (5 crans) directs ; HP SC 100 Hz (param `hfroll`). Mesuré : 1,5:1 ; Limit 4 -> ~20:1 ; recovery conforme.

### Shadow Master ← Shadow Hills Mastering Compressor
Fiche : étage optique (2:1 fixe, attaque lente, release en deux temps façon LA-2A) puis étage discret VCA (ratios
1,2/2/3/4/6/10, attaques 0,1/0,3/1/3/10/30 ms, releases + Auto) ; transformateurs Nickel (doux), Iron (H2 classe A, bosse
~110 Hz), Steel (le plus de distorsion, renfort ~40 Hz). Les anciens TUBE et ZENER DRIVE (inventés) sont remplacés par
OPTICAL (param `optthr`, 0 = coupé) et TRANSFORMER (param `xfmr`). Threshold / Ratio / Attack / Release = étage discret.
Mesuré : optique coupé 4:1 ; optique à 5 ~8:1 ; THD Nickel 0,02-0,04 %, Iron 0,16-0,24 %, Steel 0,3-0,7 %.

### N-3309 ← Neve 33609
Fiche : pont de diodes, classe A ; compresseur (contre-réaction 2254) puis limiteur, sidechains séparés. Compresseur :
1,5/2/3/4/6:1, genou doux (ratio atteint 5-10 dB au-dessus du seuil), seuil -20 à +10 dBu, attaque ~3-6 ms, recovery
100/400/800/1500 ms ou Auto (100 ms / 2 s). Limiteur : +4 à +15 dBu, > 100:1, attaque 2 ms (4 ms lente). Slow attack
(33609/N) : attaque plus lente, sidechain -6 dB/oct sous 100 Hz.
Interface : LIMITER (param `limit`), LIMIT LEVEL (`limlevel`), ATTACK SLOW (`slowatt`). Moteur : en contre-réaction,
le second étage lit la sortie du premier (bug corrigé) et le make-up précède le limiteur.
Mesuré : 4:1 atteint ~12 dB au-dessus du seuil ; Auto 96 ms / 1,4 s ; limiteur brickwall au niveau réglé ; THD < 0,08 %.

### Zener-X ← Chandler / EMI TG12413 Zener Limiter
Fiche : Comp 1 (2:1 lent, Altec 436/RS124), Comp 2 (courbe de Comp 1, releases rapides), Limit (rapide, Fairchild 660) ;
attaque 11 crans 5-100 ms (28-570 ms en Comp 2) ; release 21 crans 10 ms-2 s ; passe-haut du sidechain 30/50/90/150/300 Hz ;
fonction THD : limiteur contourné, circuit poussé à 2 % et plus. MODE (param `zenermode`) remplace COMPRESS/LIMIT et
DUAL (inventé) ; THD (défaut 0 = off). Mesuré : Comp 1 2:1 ; Limit ~15-18:1 ; THD en mode normal < 0,1 % ;
fonction THD 0,2 à 3,4 % à -8 dBFS.

### Pro-CX ← FabFilter Pro-C 2 (manuel)
8 styles : Clean (direct, propre, programme), Classic (contre-réaction vintage, très programme), Bus (colle, release qui
respire), Punch (analogique), Opto (lent, genou très doux), Vocal (ratio et genou automatiques 3:1 / 14 dB), Mastering
(transparent, pas d'effet programme), Pumping (retour à vitesse constante). STYLE garde les anciens indices (0 Clean,
1 Classic = ancien Vintage, 2 Bus, 3 Punch) : les sessions existantes ne bougent pas. Lookahead et Hold non modélisés.
Mesuré (4:1, release 200 ms) : retour 50 % bref / long : Clean 176/296, Classic 154/560, Bus 221/454, Opto 165/232,
Mastering 148/148, Pumping 99/99 ms.

### RC-Ren ← Waves Renaissance Compressor (manuel)
Ratio jusqu'à 50:1 ; seuil -60 à 0 dB ; ARC (bouton Auto release) ou manuel ; Behavior Electro (retour plus rapide sous
3 dB de réduction) / Opto (plus lent) ; Character Warm (harmoniques qui montent avec la réduction) / Smooth.
COMPRESS/LIMIT (inexistant sur l'original) remplacé par BEHAVIOR (`behavior`) et CHARACTER (`character`).
Mesuré : retour 90 % Electro 0,6 s / Opto 0,9 s (release 300 ms) ; Warm THD 0,02-0,2 %, Smooth 0.

### RC-Vox ← Waves Renaissance Vox (manuel)
Trois commandes : COMPRESSION (Threshold, 0 à -36 : seuil + ratio qui grandit de 1,5:1 à 6:1, genou doux, make-up
automatique), GATE (expandeur 1:2 doux, 20 dB max), GAIN (plafond : limiteur de sortie Clip-Guard à -0,1 dBFS).
Temps automatiques (ARC). Les modes VOX/CLEAN/SMOOTH/PUNCH (inventés) sont retirés ; de-esser et Air gardés comme
bonus Chènevières (absents de l'original, désactivés par défaut).

## Travail à faire

- **Topologies de dynamique** (piste de Pierre Atyasse, validée par Mathieu le 09/12/2026) : s'inspirer de la
  Valley People Dyna-mite et du 430 (manuels : thehistoryofrecording.com/Manuals/Valley People/ValleyPeople_430.pdf,
  media.uaudio.com/support/manuals/dd/Valley People Dyna-mite Manual.pdf). Un même circuit qui passe d'un mode à
  l'autre : porte, expandeur, limiteur, ducking, dé-esseur (sidechain filtré), avec détection crête / RMS. À étudier
  comme un modèle de plus ou comme des modes du moteur. Pas de nom de marque dans le plugin.

## Façades (FacadeView)
- FET-76, Opto-2A, Opto-3A : fond = maquette nettoyée (tools/facades/clean_*.py), commandes dessinées par le code.
- Opto-3A : ATTACK / RELEASE / RATIO de la façade = nouveaux paramètres optattack (1,5 ms), optrelease (1,7 s),
  optratio (3,5:1) ; leurs valeurs par défaut sont celles de la fiche. En LIMIT, le ratio reste ~40:1 (bouton RATIO ignoré).
- FET-76 : KNEE = décalage autour de la courbe d'origine (6 dB = fiche).
- Tube-One B : RELEASE va jusqu'à AUTO (= Fix/Man, pArSelect 2) ; MODE = FIXED / MANUAL ; RATIO descend à 1,5:1 ;
  KNEE de la façade : pKnee × 8/6 (6 = 8 dB d'origine) ; ATTACK dès 0,3 ms.
- Bus-Comp G : boutons à crans (ratio 2/4/10, attaque 6 crans, release 4 crans + Auto) ; touche OFF du SC FILTER (garde
  la fréquence) ; MAKE UP jusqu'à +24 dB (avant +15) ; mesures à diodes sur la façade.
- A-2500 : logo bleu de la maquette retiré (trop proche d'une marque), médaillon de Pistache à la place ; KNEE SOFT/HARD
  (second appui = MED) ; 3e touche de TYPE = LINK (100 % / 0 %) ; release jusqu'à 5 s (avant 3 s) ; ratio à 6 crans.
- DB-160X : logos de marque de la maquette effacés, nom du modèle dessiné à la place ; ATTACK / RELEASE de la façade =
  dbxattack (15 ms, échelle de l'attaque dépendante du dépassement) et dbxrelease (160 ms pour 20 dB = 125 dB/s) ;
  MODE COMP = genou OverEasy, LIMIT = genou dur ; INFINITY+ = ratio 40 (−1:1).
- Pressor-X : INPUT = −18 dB − seuil (0 = réglage d'usine) ; touches RATIO / Opto (10:1) / Nuke ; AUDIO DETECTOR RMS/Peak =
  nouveau paramètre pxpeak ; SATURATION Off/1/2/3 = pThd 0/3,3/6,7/10 (+0,05 de drive par point) ; HP SC = pDetector 1.
- Bandeau : MIX ajouté pour toute façade qui n'a pas de bouton MIX (A-2500, DB-160X, Pressor-X, Opto-2A).
- Fair-670 : RATIO = fairratio (ratio de départ du vari-mu, 2:1 = d'origine) ; ATTACK = fairatttc (0 = suit le TIME
  CONSTANT, 1-6 = attaque de cette position) ; RELEASE = TIME CONSTANT 1-6 ; voyant AUTO RELEASE = positions 5 et 6 ;
  INPUT descend à −24 dB.
- Vari-Mu V : RATIO / ATTACK / RELEASE = vmratio (1,5:1), vmattack (25 ms), vmrelease (200 ms, continu au lieu des
  5 crans) ; AUTO RELEASE = release dépendant du programme ; AUTO GAIN actif ; HP SC dans le bandeau.
- Shadow Master : deux vu-mètres (gauche / droite, réduction par canal) ; OPTICAL coupe l'étage optique (seuil gardé,
  réglable dans le bandeau) ; DISCRETE = nouveau paramètre smdiscrete (en service par défaut) ; levier DUAL-STAGE = les
  deux étages ou l'étage discret seul ; KNEE agit sur l'étage optique (6 = 10 dB d'origine) ; TRANSFORMER à 3 crans.
- Bandeau : la courbe est retirée quand il reste moins de 120 px (Shadow Master).
- N-3309 : KNEE (6 = 10 dB d'origine), ATTACK = n33attack (3 ms, doublée en SLOW) ; RELEASE 4 crans + AUTO ;
  LIMITER = pLimit ; niveau du limiteur et SLOW dans le bandeau. Correctif : le limiteur du N-3309 avait hérité par
  erreur de la commande DISCRETE du Shadow Master (sans effet tant qu'elle restait en service) — corrigé.
- Correctif d'affichage : les images des touches héritaient de la transparence de la dernière couleur (texte fantôme).
- Zener-X : référence de marque du sous-titre effacée et réécrite ; RATIO = zxratio (en COMP, 2:1 d'origine) ;
  CHARACTER = zxchar (drive × 0,6 / 1 / 1,8, Classic = d'origine) ; KNEE ×(pKnee/6) ; ATTACK 11 crans (selon Comp 1/2),
  RELEASE 21 crans ; THD 0..5 = pThd 0..10 ; AUTO RELEASE actif ; GRAPH dessine la courbe dans le cadran ;
  Comp 1 / Comp 2 dans le bandeau.
- Pro-CX : écran dessiné par le code (GRAPH : courbe + point ; METER : barres ; SIDE CHAIN : réglages), onglet gardé
  dans l'état (pctab) ; STYLE par menu ; AUTO RELEASE = pcautorel (en service par défaut, comme avant) sauf en
  Mastering (pAutoRelease, comme avant) ; LOOKAHEAD affiché mais pas encore disponible (il faut gérer la latence).
- RC-Ren : sous-titre de la maquette (nom d'un produit réel) effacé et réécrit « Smooth digital compressor » ;
  barre de réduction horizontale dessinée ; BEHAVIOR, CHARACTER et KNEE dans le bandeau.
- RC-Vox : nom de produit de la pastille remplacé par le mode ; FAST / SMOOTH / NATURAL = pVoxMode (Fast = d'origine ;
  Smooth 10 ms / 150 ms-1,2 s ; Natural 20 ms / 250 ms-2 s, genou 16 dB) ; GATE, DE-ESS, FREQ, AIR dans le bandeau.
- Correctif : la courbe du bandeau n'est plus dessinée quand elle n'a pas de place (point blanc parasite).
