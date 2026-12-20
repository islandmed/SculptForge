    // --- PanelPerformance.cpp (tools/i18n/coverage.py) ---
    {"While you rotate, pan or zoom a big scene (over the hardware profile's motion proxy threshold, which the frame "
     "governor adjusts; 10 million triangles without a profile), draw a lighter version without antialiasing, so the "
     "view keeps up; it is full detail again as soon as the view stops.",
     "Lorsque vous effectuez une rotation, un panoramique ou un zoom dans une grande scène (au-delà "
     "du seuil de proxy de mouvement du profil matériel, ajusté par le régulateur de trame; 10 "
     "millions de triangles sans profil), affichez une version plus légère sans anticrénelage pour "
     "que la vue suive le rythme; elle retrouve tous ses détails dès que la vue s'arrête."},
    {"Run brushes, normal and BVH updates and project saving on every core. Turn it off only to compare speeds or "
     "rule it out when troubleshooting: the results are the same either way.",
     "Exécutez les pinceaux, les mises à jour des normales et du BVH ainsi que l'enregistrement du "
     "projet sur tous les coeurs. Désactivez cette option uniquement pour comparer les vitesses ou "
     "l'écarter lors d'un dépannage: les résultats sont identiques dans les deux cas."},
    {"Sculpt strokes work out the brush on their own thread while the view keeps drawing at full speed, and show the "
     "dabs still being worked out as a preview on the surface, with the cursor and the stroke's head drawn where the "
     "pen is about to be. On a heavy mesh the surface moves under the pen at once and lifting the pen is instant. "
     "The finished sculpt is exactly the same either way.",
     "Les traits de sculpture calculent le pinceau sur leur propre thread pendant que la vue continue "
     "de s'afficher à pleine vitesse, et montrent les touches encore en cours de calcul sous forme "
     "d'aperçu sur la surface, avec le curseur et la tête du trait tracés là où la pointe est sur le "
     "point d'arriver. Sur un maillage lourd, la surface se déplace sous la pointe immédiatement et "
     "lever la pointe est instantané. La sculpture terminée est rigoureusement identique dans les "
     "deux cas."},
    {"Experimental. The Move brush's drag is drawn by the graphics card from where the surface started, so it follows "
     "the pen at the view's frame rate whatever the mesh size; the move itself is applied once, exactly, when you "
     "lift the pen. Big drags on meshes of a million vertices or more always move this way; this turns it on for every mesh and size. Not "
     "with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before "
     "there).",
     "Expérimental. Le glissement du pinceau Move est tracé par la carte graphique depuis la position "
     "initiale de la surface, de sorte qu'il suit la pointe au taux de rafraîchissement de la vue "
     "quelle que soit la taille du maillage; le déplacement lui-même est appliqué une fois, "
     "exactement, lorsque vous levez la pointe. Les grands déplacements sur des maillages d'un "
     "million de sommets ou plus se déplacent toujours ainsi; ceci l'active pour chaque maillage et "
     "chaque taille. Pas avec les masques, les parties masquées, les calques de sculpture, les "
     "micro-niveaux, Uniquement connecté ou l'atténuation Vue (Move y fonctionne comme auparavant)."},
    {"Experimental. On meshes of 2 million vertices or more, big brushes are worked out on their own thread; with "
     "this on, the dabs still being worked out are shown as a preview on the surface (as Predictive Strokes does), "
     "so the stroke stays under the pen. The finished sculpt is exactly the same either way.",
     "Expérimental. Sur les maillages de 2 millions de sommets ou plus, les gros pinceaux sont "
     "calculés sur leur propre thread; avec cette option active, les touches encore en cours de "
     "calcul s'affichent en aperçu sur la surface (comme le fait Traits prédictifs), de sorte que le "
     "trait reste sous la pointe. La sculpture finale est rigoureusement identique dans les deux cas."},
    {"Experimental. While you sculpt, the changed part of the mesh goes to the graphics card through memory both can "
     "see, and the card copies it into place itself, instead of the driver copying it during the frame. The sculpt "
     "and the view are exactly the same either way; needs a driver with buffer storage (OpenGL 4.4).",
     "Expérimental. Pendant que vous sculptez, la partie modifiée du maillage est envoyée à la carte "
     "graphique via une mémoire partagée accessible aux deux, et la carte la copie elle-même en "
     "place, au lieu que le pilote la copie pendant la trame. La sculpture et la vue sont "
     "rigoureusement identiques dans les deux cas; nécessite un pilote avec stockage tampon (OpenGL "
     "4.4)."},
    {"With Predictive Strokes: while you sculpt, the brush only moves the surface and shades the moved part from its "
     "facets; the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on "
     "laptops and on battery: the hardware profile turns it on there by itself (its Draft brushes setting); this "
     "turns it on everywhere. Brushes that follow the surface's direction (Inflate, the plane brushes) use its "
     "direction from the stroke's start, so the result can differ slightly from a full stroke.",
     "Avec Traits prédictifs: pendant que vous sculptez, le pinceau déplace uniquement la surface et "
     "ombre la partie déplacée à partir de ses facettes; l'ombrage lissé, les cavités et le reste "
     "sont calculés une seule fois lorsque vous levez la pointe. Plus léger sur les ordinateurs "
     "portables et sur batterie: le profil matériel l'active automatiquement dans ces cas-là (son "
     "réglage Pinceaux brouillon); ceci l'active partout. Les pinceaux qui suivent la direction de la "
     "surface (Inflate, les pinceaux de plan) utilisent sa direction depuis le début du trait, le "
     "résultat peut donc différer légèrement d'un trait complet."},
    {"Fast Big Brushes (Experimental)", "Gros pinceaux rapides (expér.)"},
    {"Experimental. Big brushes on dense meshes: a dab that reaches more than 150,000 vertices finds its plane from a "
     "sample of them and turns the shading along with the move it makes, and the dabs waiting for a frame are placed "
     "together in one pass. Every vertex still moves by the brush itself; the exact shading follows behind the brush "
     "and when you lift the pen. Small brushes, Smooth, Layer, Inflate, Nudge, Clay Block, alphas and masked areas "
     "are placed dab by dab as before. Try it on a heavy mesh and tell us how it feels.",
     "Expérimental. Gros pinceaux sur maillages denses: une touche qui touche plus de 150 000 sommets "
     "trouve son plan à partir d'un échantillon d'entre eux et oriente l'ombrage selon le déplacement "
     "effectué, et les touches en attente d'une trame sont positionnées ensemble en une seule passe. "
     "Chaque sommet est toujours déplacé par le pinceau lui-même; l'ombrage exact suit derrière le "
     "pinceau et lorsque vous levez la pointe. Les petits pinceaux, Smooth, Layer, Inflate, Nudge, "
     "Clay Block, les alphas et les zones masquées sont appliqués touche par touche comme auparavant. "
     "Essayez sur un maillage lourd et donnez-nous vos impressions."},
    {"Samples per pixel in the 3D view: more smooths edges, fewer is faster on huge meshes.",
     "Échantillons par pixel dans la vue 3D: un nombre plus élevé lisse les bords, un nombre plus "
     "faible est plus rapide sur les maillages gigantesques."},
    {"Draw the 3D view at a share of the window's resolution and scale it up: 75% draws about half the pixels, 50% a "
     "quarter. For slow or integrated GPUs and big screens; Save Render stays sharp (#80).",
     "Afficher la vue 3D à une fraction de la résolution de la fenêtre et la mettre à l'échelle: 75% "
     "calcule environ la moitié des pixels, 50% un quart. Conçu pour les GPU lents ou intégrés et les "
     "grands écrans; Enregistrer le rendu reste net (#80)."},
    {"What the last brush stroke cost, per dab (one step of the brush, all symmetry sides): finding and moving the "
     "vertices, updating their normals and the BVH (the picking structure), and sending the change to the GPU (per "
     "frame). Under 16 ms keeps up with a 60 Hz display.",
     "Coût du dernier trait de pinceau, par touche (une étape du pinceau, tous côtés de symétrie "
     "compris): recherche et déplacement des sommets, mise à jour de leurs normales et du BVH (la "
     "structure de sélection), et envoi de la modification au GPU (par trame). Moins de 16 ms permet "
     "de maintenir un affichage à 60 Hz."},
    {"What the scene holds: the meshes with their topology, the BVHs, the subdivision levels kept for stepping "
     "between them, the undo history (Edit keeps as much as free memory allows, dropping the oldest steps), painted textures with their "
     "layers and material channels (only painted 64x64 tiles of a channel use memory), and the GPU buffers of the "
     "visible Parts.",
     "Contenu de la scène: maillages et leur topologie, BVH, niveaux de subdivision conservés pour "
     "passer de l'un à l'autre, historique d'annulation (Édition en conserve autant que la mémoire "
     "libre le permet, en supprimant les étapes les plus anciennes), textures peintes avec leurs "
     "calques et canaux de matériaux (seules les tuiles 64x64 peintes d'un canal occupent de la "
     "mémoire), et tampons GPU des Pièces visibles."},
