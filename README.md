# Onirique Shaper

Processeur de transitoires spectral : il ne coupe ou ne pousse que les fréquences qui composent
les transitoires, et laisse le reste intact. Chaque bin est comparé à sa propre moyenne récente,
en dB : la détection ne dépend pas du niveau d'entrée.

Les paramètres sont ceux de spiff, ni plus ni moins, sous les mêmes identifiants (`gain mode`,
`cut depth`, `band2 freq`, `decay lf/hf`...). L'interface et le code sont ONIRIQUE.

Même architecture que ResoBox : le moteur (`Source/dsp`) ne dépend pas de JUCE et se teste hors
ligne ; la FFT est celle de ResoBox.

## État

| Partie | État |
|---|---|
| Moteur (fenêtres, oversample, résolution, phase linéaire / minimale, stéréo, écoute de bande) | fait, testé hors ligne |
| Plugin VST3 / AU, paramètres automatisables | compile sur Mac (universel arm64 + x86_64) |
| Licence ONIRIQUE (`brumebox`) | branchée ; fiche CENTRAL « fondateurs seulement », démo et image en ligne |
| Presets | 32 d'usine, personnels, ouverture de fichiers |
| Interface | faite (`snapshot.png`), vérifiée sur capture (`shaper_snapshot`) |
| Version Mac | VST3, AU et AAX signés et validés par Apple (`tools/signer-mac.sh`) |
| Version Windows | compile (Visual Studio 2022, x64) ; 1.0.5 publiée sur CENTRAL |
| Écoute dans un DAW | **pas encore faite** |

Latence : (FFT + fenêtre) / 2, soit 2048 échantillons en fenêtre medium sans oversample à 48 kHz,
1024 en short, 4096 en long ; l'oversample l'allonge (medium 4x : 5120). Annoncée à l'hôte à chaque
changement.

## Construire

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSHAPER_JUCE_DIR=../ResoBox/JUCE
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Le test écrit `build/shaper_sec.wav`, `shaper_cut.wav` et `shaper_boost.wav` pour écouter
l'effet sans DAW.

## Interface

![Shaper](snapshot.png)

- **La barre** : les presets et leur navigateur, IN (marche), A/B, Copy, Paste, ⋯ (couleur, licence).
- **La colonne** : Cut / Boost, Delta, Depth (celui du mode choisi), puis Sensitivity, Decay, Sharpness,
  Decay LF/HF.
- **L'écran** : l'entrée en gris, la sortie en surface, ce qui est coupé ou poussé en couleur (échelle de droite), la
  courbe de sensibilité en blanc (échelle de gauche) et ses cinq points (LC, 1, 2, 3, HC). Un point se glisse ; Cmd (Ctrl)
  en glissant ou la molette règle sa largeur ; Alt en glissant le fait écouter ; double clic l'éteint.
- **La bande choisie**, sous l'écran : marche, bande précédente / suivante, forme (ou pente), Listen, Freq, Sens, Q.
- **Le pied** : Mix, Out | stéréo, Link, Balance | Window, Phase. Resolution et oversample n'ont pas de bouton : ils
  gardent leur valeur, suivent les presets et l'automation.

La fenêtre garde ses proportions et grandit d'un bloc. Laisser le curseur sur un contrôle affiche sa description, en français.

Capture sans hôte : `cmake --build build --target shaper_snapshot`, puis
`build/shaper_snapshot snapshot.png [largeur hauteur] [--boost] [--band 0..4] [--scale 2]`.
`build/shaper_snapshot --selftest` vérifie les presets (identifiants, enregistrer puis rouvrir, fichier spiff).

## Ce qu'il fait (les usages de spiff)

- **Retirer les bruits de bouche** et autres petits bruits : preset « Vocal mouth noise ».
- **Donner de la clarté et de l'expression à un instrument** : « More expression ».
- **Mettre un son en avant ou en arrière sans changer son volume** : « Bring forward », « Push back ».
- **Rendre dynamique et détail à un mix trop compressé** : « Revive a squashed mix ».

`shaper_snapshot --selftest` mesure les quatre sur le plugin et ses presets, avec des sons fabriqués
(voix et claquements, corde pincée, mix passé dans un compresseur rapide).

## Calé sur spiff

`shaper_compare <plugin.vst3> <dossier> [nom=valeur ...]` (tools/compare.cpp) passe quatre sons (voix et clics,
corde, batterie sur un accord, nappe seule) dans n'importe quel VST3 et dit ce qui change sur les attaques et sur
le tenu, dans les graves, les médiums et les aigus. Le moteur a été calé dessus face à spiff (installé sur le PC de
Tom) : détection fine sur des trames de 5 ms en tiers d'octave, chaque bande comparée à son niveau des 5 à 30 ms
d'avant, puis seuil, douceur, profondeur et decay ajustés sur 7 réglages de spiff. Écart moyen restant : 0,9 dB.
Au réglage CUT 5 par défaut de spiff, la voix entre les clics perd 0,1 dB dans les aigus (spiff 0,0 ; l'ancien
moteur 5,7 dB). Les valeurs par défaut sont celles de spiff (sensitivity 7,5, decay 3,3, decay lf/hf 3,3,
coupe-bas 50 Hz, coupe-haut 16 kHz, bandes 100 Hz / 430 Hz / 2 kHz +3 dB, phase minimale).

## Presets

32 presets d'usine ONIRIQUE (`Source/Presets.h`), rangés par tags : Vocals, Drums, Bass, Guitar, Keys, Stereo, Mix,
Master. Un projet enregistré avec un ancien nom français retrouve son preset. Les presets personnels se gardent avec Save
dans le navigateur ; les anciens fichiers `.preset` de `Documents/Onirique/Shaper/Presets` y sont recopiés une fois, sans
être effacés.

## Visuels pour CENTRAL

- `visuels/fiche-shaper.png` (et `-boost`) : l'image de la fiche, l'interface au travail, en 2x.
  `build/shaper_snapshot visuels/fiche-shaper.png 1290 790 --scale 2`
- La démo interactive : `cmake --build build --target shaper_demo`, puis `build/shaper_demo visuels/demo`
  (base.png + demo.json, format onirique-demo-v1 : le travail d'onirique-probe, fait sur Mac). À rattacher
  par `deploy/attach-demo.mjs` du dépôt ONIRIQUE CENTRAL.

## Paramètres

| Identifiant | Plage | Rôle |
|---|---|---|
| `gain mode` | Cut / Boost | couper ou pousser les transitoires |
| `cut depth`, `boost depth` | 0 – 10 | quantité de traitement de chaque mode (jusqu'à −30 dB / +15 dB) |
| `sensitivity` | 0 – 10 | plus haut, plus de transitoires détectées |
| `sharpness` | 0 – 10 | largeur de chaque coupe ou boost, de 2 octaves à 1/30 d'octave |
| `decay` | 0 – 10 | temps de retour, de 4 ms à environ 1,4 s |
| `decay lf/hf` | 0 – 10 | < 5 graves plus longs, > 5 aigus plus longs |
| `band0 on/freq/mode` | 20 Hz – 20 kHz | coupe-bas de la détection, pente 6 / 12 / 24 / 48 dB/oct |
| `band1–3 on/freq/sens/q/mode` | sens ±18 dB, q 0,1 – 10 | low shelf, parametric, high shelf, tilt shelf |
| `band4 on/freq/mode` | 20 Hz – 20 kHz | coupe-haut de la détection |
| `stereo mode` | Left/Right, Mid/Side | |
| `stereo link` | 0 – 100 % | détection commune (100 %) ou deux mono (0 %) |
| `stereo balance` | 100/0 – 100/100 – 0/100 | part de traitement de chaque canal |
| `resolution` | Normal, High | pas d'analyse : quart ou huitième de fenêtre |
| `oversample` | 1x, 2x, 4x | FFT plus fine, avec la place pour les résonances du filtre |
| `window length` | Short, Medium, Long | 1024 / 2048 / 4096 échantillons à 48 kHz |
| `phase mode` | Linear, Minimum | |
| `mix` | 0 – 100 % | |
| `trim` | ±12 dB | gain du signal traité seulement |
| `delta`, `bypass` | | |

L'écoute d'une bande (LISTEN) est un état de l'interface, pas un paramètre.
