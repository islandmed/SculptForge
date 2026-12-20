    // --- PanelFace.cpp (tools/i18n/coverage.py) ---
    {"Give the active Part (a humanoid head, looking down +Z in the front view) the 52 Apple ARKit blend shapes as "
     "sculpt layers: eyeBlinkLeft, jawOpen, mouthSmileRight and the rest, fitted to this head's proportions. Then "
     "fix any of them by sculpting into its layer (Tool > Layers), test them with the presets below, export them as "
     "morph targets (GLB, USD, FBX, Blender) or drive them live from your phone. The landmarks you placed (at least "
     "3) guide the fit; otherwise it finds the face by itself. Eyes, teeth and tongue Parts (by name) and Parts on "
     "the face get the shapes they need. Running it again replaces the 52 layers (undo brings back the old ones and "
     "the fixes sculpted into them).",
     "Attribuez à la Pièce active (une tête humanoïde, regardant vers +Z dans la vue de face) les 52 "
     "formes de mélange Apple ARKit sous forme de calques de sculpture: eyeBlinkLeft, jawOpen, "
     "mouthSmileRight et les autres, ajustées aux proportions de cette tête. Corrigez ensuite chacune "
     "d'entre elles en sculptant dans son calque (Outil > Calques), testez-les avec les préréglages "
     "ci-dessous, exportez-les sous forme de cibles de morphage (GLB, USD, FBX, Blender) ou "
     "pilotez-les en direct depuis votre téléphone. Les repères que vous avez placés (au moins 3) "
     "guident l'ajustement; sinon, le visage est détecté automatiquement. Les Pièces yeux, dents et "
     "langue (d'après leur nom) et les Pièces sur le visage reçoivent les formes nécessaires. Une "
     "nouvelle exécution remplace les 52 calques (annuler rétablit les anciens ainsi que les "
     "corrections sculptées dedans)."},
    {"Guide the fit for heads it gets wrong (stylised proportions, a turned head, a bust with big shoulders): click "
     "the eye corners, the nose tip, the mouth corners and the chin on the sculpt, in the order the canvas asks. "
     "Right and left are the character's own (its right eye is on your left in the front view). Click a dot again "
     "later to move it. 3 are enough to start; all 8 fit best. Auto places them all for you to check.",
     "Guidez l'ajustement pour les têtes mal détectées (proportions stylisées, tête tournée, buste "
     "aux larges épaules): cliquez sur les coins des yeux, le bout du nez, les coins de la bouche et "
     "le menton sur la sculpture, dans l'ordre demandé par le canevas. La droite et la gauche sont "
     "celles du personnage (son oeil droit est à votre gauche en vue de face). Cliquez à nouveau sur "
     "un point plus tard pour le déplacer. 3 suffisent pour commencer; les 8 offrent le meilleur "
     "ajustement. Auto les place tous pour que vous puissiez vérifier."},
    {"Find the landmarks automatically (the same fit Generate makes without landmarks) and show them, so you can "
     "check where the eye and mouth corners landed and move any that are off before generating.",
     "Trouvez automatiquement les repères (le même ajustement que Generate effectue sans repères) et "
     "affichez-les, afin de vérifier l'emplacement des coins des yeux et de la bouche et déplacer "
     "ceux qui sont mal placés avant de générer."},
    {"Remove the landmarks: Generate then finds the face by itself.",
     "Supprimez les repères: Generate trouve alors le visage de lui-même."},
    {"Play a recorded face take on the facial shapes: the JSON frames the phone link records ({\"type\":\"face\", "
     "\"t\":ms, \"weights\":{...}} as an array, {\"frames\":[...]} or JSON Lines).",
     "Lisez une prise de visage enregistrée sur les formes faciales: les trames JSON enregistrées par "
     "la liaison téléphonique ({\"type\":\"face\", \"t\":ms, \"weights\":{...}} sous forme de "
     "tableau, {\"frames\":[...]} ou JSON Lines)."},
    {"Play or pause the loaded take (it loops while Loop is on).",
     "Lisez ou mettez en pause la prise chargée (elle tourne en boucle tant que Boucle est activé)."},
    {"Bake the loaded take into keyframes at 30 fps: Export GLB writes them as a glTF animation of the morph target "
     "weights, Export USD as time samples (Blender, Maya, Unreal, Omniverse play them). Saved with the project.",
     "Bake la prise chargée en images clés à 30 fps: Exporter GLB les écrit sous forme d'animation "
     "glTF des poids de morph targets, Exporter USD sous forme d'échantillons temporels (Blender, "
     "Maya, Unreal, Omniverse les lisent). Enregistré avec le projet."},
    {"Remove the baked take, so exports are a still pose again.",
     "Supprimez la prise bake, afin que les exports redeviennent une pose fixe."},
    {"Auto: Left and Right shapes are made exact mirror images when the sculpt is symmetric about X = 0. On: always "
     "(asymmetric spots take the average). Off: each side as fitted.",
     "Auto: les formes gauche et droite deviennent des miroirs exacts quand la sculpture est "
     "symétrique par rapport à X = 0. Activé: toujours (les zones asymétriques prennent la moyenne). "
     "Désactivé: chaque côté tel qu'ajusté."},
    {"Eyes (Parts named Eye...) turn for the eyeLook shapes, Teeth / Tongue follow the jaw below the bite (and "
     "tongueOut), and other Parts on the face (brows, lashes, a beard) follow the skin.",
     "Les yeux (Pièces nommées Eye...) tournent pour les formes eyeLook, Dents / Langue suivent la "
     "mâchoire sous l'occlusion (et tongueOut), et les autres Pièces du visage (sourcils, cils, "
     "barbe) suivent la peau."},
    {"How strongly the presets above are applied (click a preset again to see it).",
     "Force d'application des préréglages ci-dessus (cliquez à nouveau sur un préréglage pour le voir)."},
    {"This ARKit shape's weight (it drives the same-named layer on every Part). To fix the shape, select its layer in "
     "Tool > Layers, set the weight to 1 and sculpt.",
     "Poids de cette forme ARKit (il pilote le calque du même nom sur chaque Pièce). Pour corriger la "
     "forme, sélectionnez son calque dans Outil > Calques, réglez le poids sur 1 et sculptez."},
    {"Play the take again from the start when it ends.",
     "Rejouer la prise depuis le début lorsqu'elle se termine."},
