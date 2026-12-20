    // --- PanelVdm.cpp (tools/i18n/coverage.py) ---
    {"Load a vector displacement map for the VDM brush: a 32- or 16-bit OpenEXR from Blender's VDM Brush Baker (or "
     "any EXR whose RGB are X right, Y up, Z out of the surface, in brush radii) or a .sfvdm. It is kept in your "
     "brush library. You can also drop an .exr on the window.",
     "Charger une carte de déplacement vectoriel pour le pinceau VDM: un fichier OpenEXR 32 ou 16 "
     "bits provenant du VDM Brush Baker de Blender (ou tout EXR dont les canaux RGB sont X droite, Y "
     "haut, Z hors de la surface, en rayons de pinceau) ou un .sfvdm. Il est conservé dans votre "
     "bibliothèque de pinceaux. Vous pouvez également glisser-déposer un .exr sur la fenêtre."},
    {"Add a flat VDM plane to sculpt a new brush on: seen from the top, its border masked so it stays put; the other "
     "Parts are hidden. Sculpt anything (overhangs welcome), then Create VDM.",
     "Ajouter un plan VDM plat pour y sculpter un nouveau pinceau: vu du dessus, sa bordure masquée "
     "pour qu'il reste en place; les autres Pièces sont masquées. Sculptez n'importe quoi (surplombs "
     "bienvenus), puis Créer VDM."},
    {"Turn the sculpted VDM plane into a vector displacement brush: how far every point moved from the flat grid "
     "becomes the map, saved in your brush library and picked as the VDM brush's map Needs the VDM plane (its UVs "
     "record where each point started).",
     "Convertir le plan VDM sculpté en un pinceau de déplacement vectoriel: la distance dont chaque "
     "point s'est déplacé par rapport à la grille plane devient la carte, enregistrée dans votre "
     "bibliothèque de pinceaux et choisie comme carte du pinceau VDM. Nécessite le plan VDM (ses UV "
     "enregistrent le point de départ de chaque point)."},
    {"Save the VDM brush's map as a 32-bit float OpenEXR, for Blender: add it as the texture of a Draw brush with "
     "Area Plane mapping and Vector Displacement on (Help > User Guide > Sculpting > Vector displacement brushes).",
     "Enregistrer la carte du pinceau VDM sous forme d'OpenEXR flottant 32 bits, pour Blender: "
     "ajoutez-la comme texture d'un pinceau Draw avec un plaquage Area Plane et Vector Displacement "
     "activé (Aide > Guide de l'utilisateur > Sculpture > Pinceaux de déplacement vectoriel)."},
    {"For maps that store the surface normal in G instead of B (Y-up apps). Blender's maps and ours need nothing; "
     "maps from other apps depend on how they were exported, so try this if a stamp comes out lying on its side.",
     "Pour les cartes qui enregistrent la normale de surface dans G au lieu de B (applications avec Y "
     "vers le haut). Les cartes de Blender et les nôtres n'ont besoin de rien; les cartes d'autres "
     "applications dépendent de la façon dont elles ont été exportées, essayez donc ceci si un tampon "
     "apparaît couché sur le côté."},
    {"Mirror the map's sideways (R) channel when loading: for a stamp that comes out mirrored.",
     "Miroir du canal latéral (R) de la carte lors du chargement: pour un tampon qui apparaît inversé."},
    {"Mirror the map's up (G) channel when loading: for a stamp that leans the wrong way.",
     "Miroir du canal vertical (G) de la carte lors du chargement: pour un tampon qui penche du "
     "mauvais côté."},
    {"Negate the map's height (B) when loading: for a map that digs in where it should rise.",
     "Inverser la hauteur (B) de la carte lors du chargement: pour une carte qui creuse là où elle "
     "devrait s'élever."},
    {"Multiply a loaded map's vectors: for maps saved in other units than the brush radius (1 = as stored).",
     "Multiplier les vecteurs d'une carte chargée: pour les cartes enregistrées dans d'autres unités "
     "que le rayon du pinceau (1 = tel qu'enregistré)."},
    {"Quads per side of a new VDM plane. 256 is a good start; divide it (Ctrl+D) for finer detail.",
     "Quads par côté d'un nouveau plan VDM. 256 est un bon début; subdivisez-le (Ctrl+D) pour des "
     "détails plus fins."},
    {"What Create VDM calls the new map (a map of the same name is replaced).",
     "Nom donné par Créer VDM à la nouvelle carte (une carte portant le même nom est remplacée)."},
    {"Pixels a side of the map Create VDM makes. 256 holds most shapes; 512 for fine detail (Blender suggests 512 or "
     "less).",
     "Pixels par côté de la carte créée par Créer VDM. 256 convient à la plupart des formes; 512 pour "
     "les détails fins (Blender suggère 512 ou moins)."},
