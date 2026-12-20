    // --- PanelBake.cpp (tools/i18n/coverage.py) ---
    {"Bake the chosen maps from the source Part(s), or this Part's own top subdivision or micro level, onto its UVs, "
     "in the background. Maps are saved as PNGs (displacement also as a 32-bit EXR, position as a 16-bit PNG) in the "
     "output folder, one set per UDIM tile when the UVs use them, and the normal map shows on the model.",
     "Bake les cartes choisies depuis la ou les Pièces sources, ou depuis le niveau micro ou de "
     "subdivision le plus élevé de cette Pièce, sur ses UV, en arrière-plan. Les cartes sont "
     "enregistrées sous forme de PNG (le déplacement également sous forme d'EXR 32 bits, la position "
     "sous forme de PNG 16 bits) dans le dossier de sortie, un jeu par tuile UDIM lorsque les UV en "
     "utilisent, et la carte de normales s'affiche sur le modèle."},
    {"Stop the bake that is running. Nothing is written.", "Arrêtez le bake en cours. Rien n'est écrit."},
    {"Show the baked tangent-space normal map on the low-poly in the viewport (decoded with the same MikkTSpace "
     "tangents a game engine uses), to check it against the high-poly. Turn it off to see the bare low-poly.",
     "Affichez la carte de normales dans l'espace tangentiel calculée par bake sur le low-poly dans "
     "la vue (décodée avec les mêmes tangentes MikkTSpace qu'un moteur de jeu utilise), pour la "
     "vérifier par rapport au high-poly. Désactivez-le pour voir le low-poly brut."},
    {"Open the folder the last bake wrote its maps to.",
     "Ouvrez le dossier dans lequel le dernier bake a écrit ses cartes."},
    {"Choose the folder baked maps are written to. Empty: beside your last export, else the project's folder, else "
     "Bakes in your library folder.",
     "Choisissez le dossier dans lequel les cartes du bake sont écrites. Si vide: à côté de votre "
     "dernier export, sinon le dossier du projet, sinon Bakes dans votre dossier de bibliothèque."},
    {"Maps are baked onto the active Part's UVs: make the low-poly active (it needs UVs from import or from Auto UV "
     "in Tool > Texture Image), and keep the high-poly Part(s) visible.",
     "Les cartes sont calculées par bake sur les UV de la Pièce active: rendez le low-poly actif (il "
     "nécessite des UV issus de l'import ou d'Auto UV dans Outil > Image de texture), et gardez la ou "
     "les Pièces high-poly visibles."},
    {"The high-poly to bake from: one Part, or every visible Part except the active one (the low-poly), or this "
     "Part's own top subdivision level baked onto its lowest level, or its micro level baked onto its base. Hidden "
     "faces of the source are ignored. UVs outside 0..1 bake as UDIM tiles (name.1001.png, ...).",
     "Le high-poly à partir duquel effectuer le bake: une Pièce, ou chaque Pièce visible sauf la "
     "Pièce active (le low-poly), ou le niveau de subdivision le plus élevé de cette Pièce calculé "
     "par bake sur son niveau le plus bas, ou son micro-niveau calculé par bake sur sa base. Les "
     "faces masquées de la source sont ignorées. Les UV en dehors de 0..1 sont calculés par bake sous "
     "forme de tuiles UDIM (nom.1001.png, ...)."},
    {"Width and height of the maps: 1K, 2K (the default), 4K or 8K. Bake time and memory grow with the area (an 8K "
     "bake holds about 200 MB per map while it runs).",
     "Largeur et hauteur des cartes: 1K, 2K (par défaut), 4K ou 8K. Le temps de bake et la mémoire "
     "augmentent avec la surface (un bake en 8K occupe environ 200 MB par carte pendant son "
     "exécution)."},
    {"AA %.0fx", "AA %.0fx"},
    {"Supersampling: n x n rays per texel, averaged. 1 is fastest; 2 (the default) gives clean edges; 4 costs 16 rays "
     "per texel.",
     "Suréchantillonnage: n x n rayons par texel, moyennés. 1 est le plus rapide; 2 (par défaut) "
     "donne des bords nets; 4 coûte 16 rayons par texel."},
    {"Measure how far the high-poly lies in front of and behind the low-poly before baking, and cast rays just that "
     "far. Turn it off to set Front and Rear yourself (e.g. when rays hit a nearby part).",
     "Mesurez la distance à laquelle le high-poly se trouve devant et derrière le low-poly avant le "
     "bake, et lancez des rayons uniquement sur cette distance. Désactivez-le pour régler Avant et "
     "Arrière vous-même (par ex. lorsque les rayons touchent une partie voisine)."},
    {"How far in front of the low-poly rays start, as a percentage of the model's size (its bounding-box diagonal). "
     "Raise it when details that stick out come out flat or missing.",
     "Distance devant le low-poly à laquelle les rayons commencent, en pourcentage de la taille du "
     "modèle (la diagonale de sa boîte englobante). Augmentez-la lorsque des détails en relief "
     "ressortent aplatis ou manquants."},
    {"How far behind the low-poly rays look, as a percentage of the model's size. Raise it when carved detail is "
     "missing; lower it when rays reach the far side of thin parts.",
     "Distance derrière le low-poly sur laquelle les rayons cherchent, en pourcentage de la taille du "
     "modèle. Augmentez-la lorsque des détails gravés sont manquants; diminuez-la lorsque les rayons "
     "atteignent le côté opposé de parties minces."},
    {"Texels filled around each UV island with the island's edge colours, so seams don't show once the maps are "
     "mipmapped in an engine. 8 is plenty for 2K; use more for 4K and 8K.",
     "Texels remplis autour de chaque îlot UV avec les couleurs des bords de l'îlot, afin que les "
     "raccords n'apparaissent pas une fois les cartes mipmappées dans un moteur. 8 est largement "
     "suffisant pour 2K; utilisez-en davantage pour 4K et 8K."},
    {"OpenGL (green up) suits Blender, Unity, Godot and Substance. DirectX (green down) is Unreal's native "
     "convention; Send to Unreal flips an OpenGL map on import, so either works there.",
     "OpenGL (vert vers le haut) convient à Blender, Unity, Godot et Substance. DirectX (vert vers le "
     "bas) est la convention native d'Unreal; Send to Unreal inverse une carte OpenGL à l'import, les "
     "deux fonctionnent donc ici."},
    {"Rays per texel for ambient occlusion: more is smoother and slower.",
     "Rayons par texel pour l'occlusion ambiante: une valeur plus élevée est plus douce et plus lente."},
    {"How far away geometry still occludes, as a percentage of the model's size. Short: only creases darken. Long: "
     "whole cavities and the insides of shapes darken too.",
     "Distance jusqu'à laquelle la géométrie fait encore occlusion, en pourcentage de la taille du "
     "modèle. Courte: seuls les plis s'assombrissent. Longue: des cavités entières et l'intérieur des "
     "formes s'assombrissent également."},
    {"Where the maps are written, as <Part>_normal.png, _ao.png, _displacement.png (+ .exr) and so on. Empty: beside "
     "your last export, else the project's folder, else Bakes in your library folder.",
     "Emplacement où les cartes sont écrites, sous la forme <Part>_normal.png, _ao.png, "
     "_displacement.png (+ .exr), etc. Si vide: à côté de votre dernier export, sinon le dossier du "
     "projet, sinon Bakes dans votre dossier de bibliothèque."},
    {"Also write the displacement as a 32-bit float OpenEXR in world units (for renderers that take real distances). "
     "The 16-bit PNG is always written.",
     "Écrivez également le déplacement sous la forme d'un OpenEXR 32 bits flottant en unités du monde "
     "(pour les moteurs de rendu prenant en charge les distances réelles). Le PNG 16 bits est "
     "toujours écrit."},
    {"Baking on every core in the background; you can keep working.",
     "Bake en cours sur tous les coeurs en arrière-plan; vous pouvez continuer à travailler."},
