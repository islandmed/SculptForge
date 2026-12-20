    // --- PanelRetopo.cpp (tools/i18n/coverage.py) ---
    {"Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. Then divide it and use Part > Project > Project Detail to bring the detail back.", "Rétopologie automatique en quads: reconstruit la Pièce sous une topologie propre entièrement en "
     "quads dont les boucles d'arêtes épousent les formes, proche de Quads cibles. S'exécute en "
     "arrière-plan (Annuler l'interrompt); annulable. Subdivisez-la ensuite et utilisez Pièce > "
     "Projet > Project Detail pour réintégrer les détails."},
    {"The Quad Remesh Guides brush: drag on the model to draw a curve for Quad Remesh's edge loops to follow, around "
     "an eye, the mouth or a joint. A curve that ends where it started becomes a loop. Symmetry mirrors it; "
     "Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Pinceau Guides de Quad Remesh: faites glisser sur le modèle pour tracer une courbe que les "
     "boucles d'arêtes de Quad Remesh doivent suivre, autour d'un oeil, de la bouche ou d'une "
     "articulation. Une courbe qui se referme devient une boucle. La symétrie la reproduit en miroir; "
     "Alt+clic sur une courbe pour la supprimer. Choisissez n'importe quel pinceau pour sculpter à "
     "nouveau."},
    {"Delete the last Quad Remesh guide curve drawn (with its mirror copies).",
     "Supprimer la dernière courbe guide de Quad Remesh tracée (avec ses copies en miroir)."},
    {"Delete every Quad Remesh guide curve of this Part.", "Supprimer toutes les courbes guides de Quad Remesh de cette Pièce."},
    {"Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
     "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, "
     "divide it a few times, show the original, Project Detail.",
     "Projeter la forme et la peinture de sommets de toutes les autres Pièces visibles sur celle-ci: "
     "chaque sommet se déplace le long de sa normale vers la surface la plus proche dans la limite de "
     "Dist. Le masque retient les sommets. Utilisation type: appliquez Quad Remesh à une copie, "
     "subdivisez-la plusieurs fois, affichez l'original, appliquez Project Detail."},
    {"After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part with sculpt layers.",
     "Après un trait ayant étiré la surface (arêtes tirées à plus de 1.6 fois leur longueur), la Pièce active subit un nouveau maillage à la Résolution ci-dessus en arrière-plan. La sculpture n'attend jamais: un trait tracé entre-temps relance un maillage. Chaque nouveau maillage constitue une étape d'annulation. Une Pièce avec niveaux de subdivision demande d'abord (Figer les niveaux et continuer); une texture peinte est conservée (Conserver la texture); indisponible sur une Pièce avec calques de sculpture."},
    {"Remeshing in the background. The result replaces the Part when it's done.",
     "Nouveau maillage en cours en arrière-plan. Le résultat remplace la Pièce une fois terminé."},
    {"Stop Quad Remesh; the Part stays as it is.", "Arrêter Quad Remesh; la Pièce reste telle quelle."},
    {"Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, so poles "
     "appear only where the form needs them and edge loops run unbroken; open guide curves become exact edge loops. "
     "Legacy: the method of SculptForge 0.9 (more poles, a split look).",
     "Quad Remesh 2 (par défaut): agencement aligné sur la courbure résolu sous forme d'une grille "
     "entière unique sur tout le modèle, de sorte que les pôles n'apparaissent que là où la forme "
     "l'exige et que les boucles d'arêtes restent ininterrompues; les courbes guides ouvertes "
     "deviennent des boucles d'arêtes exactes. Hérité: méthode de SculptForge 0.9 (plus de pôles, "
     "aspect segmenté)."},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 100% sets it to the Part's current polygon count; 50% and 200% halve and double the Target, click after click.",
     "Nombre approximatif de quads créés par Quad Remesh (Ctrl+clic pour saisir un nombre). 100% "
     "reprend le nombre de polygones actuel de la Pièce; 50% et 200% divisent et doublent la cible, "
     "clic après clic."},
    {"Halve the target: each click halves Target Quads (the first click starts from the Part's current polygon count).",
     "Diviser la cible par deux: chaque clic divise par deux les Quads cibles (le premier clic part "
     "du nombre de polygones actuel de la Pièce)."},
    {"Target the Part's current polygon count (to clean up topology without changing its density).",
     "Viser le nombre de polygones actuel de la Pièce (pour nettoyer la topologie sans modifier sa "
     "densité)."},
    {"Double the target: each click doubles Target Quads (the first click starts from the Part's current polygon count).",
     "Doubler la cible: chaque clic double les Quads cibles (le premier clic part du nombre de "
     "polygones actuel de la Pièce)."},
    {"0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on flat areas "
     "(the count stays near the target).",
     "0: quads tous de taille similaire. Plus élevé: quads plus petits là où la surface s'incurve, "
     "plus grands sur les zones planes (le total reste proche de la cible)."},
    {"Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups where you "
     "want loops (around the eyes, the mouth) to guide the flow.",
     "Les boucles d'arêtes suivent exactement les bordures des groupes de faces et le résultat "
     "conserve les groupes de faces. Peignez des groupes là où vous souhaitez des boucles (autour des "
     "yeux, de la bouche) pour guider le flux."},
    {"Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees "
     "along a line at least a few quads long; legacy: more than 50 degrees).",
     "Les arêtes vives reçoivent une boucle d'arêtes, afin de rester nettes (Quad Remesh 2: faces se "
     "rejoignant à plus de 60 degrés environ le long d'une ligne d'au moins quelques quads de long; "
     "hérité: plus de 50 degrés)."},
    {"Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, white is "
     "unchanged.",
     "Peignez là où vous désirez de la densité: les zones rouges reçoivent jusqu'à 4 fois plus de "
     "quads, les zones bleues jusqu'à quatre fois moins, le blanc reste inchangé."},
    {"Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to Project Detail its "
     "detail back. Off: replace it (undo brings it back).",
     "Conserver la Pièce d'origine masquée juste en dessous de la nouvelle (\"<name> Original\"), "
     "prête pour récupérer ses détails avec Project Detail. Désactivé: la remplacer (annuler la "
     "rétablit)."},
    {"How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), corners off "
     "square measure how far quad corners are from 90 degrees, and the distance is how far the new surface strays "
     "from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
     "Niveau de propreté de la nouvelle topologie: les pôles sont des sommets ayant un nombre "
     "d'arêtes différent de quatre (moins il y en a, plus c'est propre), les angles non d'équerre "
     "mesurent l'écart des coins de quads par rapport à 90 degrés, et la distance mesure l'écart de "
     "la nouvelle surface par rapport à la sculpture (en pourcentage de sa taille; Project Detail "
     "restitue les détails fins)."},
    {"How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = about six "
     "quads to each side. The loop on the curve is always made.",
     "Distance sur laquelle le flux d'arêtes suit chaque courbe guide: 0 = uniquement la boucle "
     "d'arêtes sur la courbe, 100 = environ six quads de chaque côté. La boucle sur la courbe est "
     "systématiquement créée."},
    {"How far each vertex looks for the source surface, along its normal, as a fraction of the Part's size. Raise it "
     "if parts don't pick up the detail; lower it where surfaces are close together.",
     "Distance à laquelle chaque sommet cherche la surface source, le long de sa normale, sous forme "
     "d'une fraction de la taille de la Pièce. Augmentez la valeur si des zones ne récupèrent pas les "
     "détails; réduisez-la là où les surfaces sont très proches."},
    {"Smooth the projected result this many times (softens noise from the source).",
     "Lisser le résultat projeté ce nombre de fois (atténue le bruit de la source)."},
    {"Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
     "Lorsque la source se trouve des deux côtés d'un sommet, s'arrêter à mi-chemin plutôt que sur le "
     "point le plus proche."},
    {"Project the shape (into the active sculpt layer).", "Projeter la forme (dans le calque de sculpture actif)."},
    {"Vertex Paint", "Peinture de sommets"},
    {"Project the vertex paint (into the active paint layer) when a source has any.",
     "Projeter la peinture de sommets (dans le calque de peinture actif) lorsqu'une source en contient."},
