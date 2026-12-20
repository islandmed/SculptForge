    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"UV Editor", "Éditeur UV"},
    {"Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands "
     "(here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay "
     "islands into trim sheet strips. Stretch and texel density show live on the model while you edit.",
     "Ouvrir l'Éditeur UV: la disposition UV de la Pièce en 2D sur les tuiles UDIM. Sélectionnez des "
     "sommets, des arêtes, des faces ou des îlots (ici ou sur le modèle), déplacez-les, faites-les "
     "pivoter et mettez-les à l'échelle, marquez des coutures, dépliez, emballez, définissez la "
     "densité de texels et disposez les îlots en bandes de trim sheet. L'étirement et la densité de "
     "texels s'affichent en direct sur le modèle pendant que vous modifiez."},
    {"Select UV vertices, edges, faces or whole islands (1-4 while the pointer is over the UV view). The selection "
     "converts when you switch.",
     "Sélectionner des sommets, arêtes, faces UV ou des îlots entiers (1-4 lorsque le pointeur est "
     "sur la vue UV). La sélection se convertit lorsque vous changez de mode."},
    {"Unwrap", "Déplier"},
    {"Unwrap with the chosen method: the selected faces (fitted where they were), or the whole Part (packed). Least "
     "Stretch keeps angles and lengths along the marked seams; Conformal keeps angles; By Face Groups cuts along the "
     "face group borders too; Planar projects each piece; Unfold flattens the current islands again in place, "
     "keeping pins; Auto Seams finds its own. Closed pieces get cut automatically. Runs in the background (Cancel "
     "under the view stops it).",
     "Déplier selon la méthode choisie: les faces sélectionnées (ajustées là où elles étaient) ou "
     "toute la Pièce (emballée). Moins d'étirement conserve les angles et les longueurs le long des "
     "coutures marquées; Conforme conserve les angles; Par groupes de faces découpe également le long "
     "des bordures de groupe de faces; Planaire projette chaque pièce; Déployer aplatit à nouveau les "
     "îlots actuels sur place, en conservant les épingles; Coutures auto trouve les siennes. Les "
     "pièces fermées sont découpées automatiquement. S'exécute en arrière-plan (Annuler sous la vue "
     "l'arrête)."},
    {"Pack", "Emballer"},
    {"Pack the selected islands (or all) as large as they fit into the 0-1 tile, or across the Columns x Rows grid of "
     "UDIM tiles: turned to their smallest box, scaled to one texel density, with the margin between them. "
     "Runs in the background (Cancel under the view stops it).",
     "Emballer les îlots sélectionnés (ou tous) aussi grands qu'ils rentrent dans la tuile 0-1, ou "
     "sur la grille Colonnes x Lignes de tuiles UDIM: tournés selon leur plus petite boîte, mis à "
     "l'échelle à une densité de texels uniforme, avec la marge entre eux. S'exécute en arrière-plan "
     "(Annuler sous la vue l'arrête)."},
    {"Packing...", "Emballage..."},
    {"Packing: %d%%", "Emballage: %d%%"},
    {"Unwrapping...", "Dépliage..."},
    {"Unwrapping: %d%%", "Dépliage: %d%%"},
    {"Stop the Unwrap or Pack that is running; the UVs stay as they are.", "Arrêter le Dépliage ou l'Emballage en cours d'exécution; les UV restent tels quels."},
    {"Mark Seam", "Marq. couture"},
    {"Mark the selected edges (or the border of the selected faces) as seams: Unwrap cuts there.",
     "Marquer les arêtes sélectionnées (ou la bordure des faces sélectionnées) comme coutures: "
     "Déplier découpe à cet endroit."},
    {"Clear Seam", "Effacer la couture"},
    {"Clear the seams on the selected edges (or the border of the selected faces).",
     "Effacer les coutures sur les arêtes sélectionnées (ou la bordure des faces sélectionnées)."},
    {"Mark every face group border as a seam.", "Marquer chaque bordure de groupe de faces comme une couture."},
    {"Island Borders", "Bordures d'îlots"},
    {"Mark every current UV island border as a seam (keeps an imported layout's cuts for Unwrap).",
     "Marquer chaque bordure d'îlot UV actuel comme une couture (conserve les découpes d'une "
     "disposition importée pour Déplier)."},
    {"Sharp Edges", "Arêtes vives"},
    {"Mark every edge sharper than the angle as a seam (hard-surface models).",
     "Marquer chaque arête plus vive que l'angle comme une couture (modèles hard-surface)."},
    {"Clear All", "Tout effacer"},
    {"Clear every marked seam.", "Effacer chaque couture marquée."},
    {"Seam Tool", "Outil de couture"},
    {"Draw seams on the model: drag along the edges you want cut (each stretch follows the shortest edge path); "
     "Alt+drag clears them. Seams show in red on the model while the UV Editor is open.",
     "Dessiner des coutures sur le modèle: faites glisser le long des arêtes que vous souhaitez "
     "couper (chaque tracé suit le chemin d'arêtes le plus court); Alt+glisser les efface. Les "
     "coutures s'affichent en rouge sur le modèle lorsque l'Éditeur UV est ouvert."},
    {"Select in 3D", "Sélect. en 3D"},
    {"Select on the model: click or drag over it to select faces, islands, vertices or edges (the UV Editor's mode); "
     "Alt removes. The selection shows in both views.",
     "Sélectionner sur le modèle: cliquez ou faites glisser dessus pour sélectionner des faces, des "
     "îlots, des sommets ou des arêtes (le mode de l'Éditeur UV); Alt supprime. La sélection "
     "s'affiche dans les deux vues."},
    {"Pin", "Épingler"},
    {"Pin the selected UVs: Unfold and Unwrap keep them where they are (P over the UV view).",
     "Épingler les UV sélectionnés: Déployer et Déplier les conservent là où ils sont (P sur la vue UV)."},
    {"Unpin", "Désépingler"},
    {"Unpin the selected UVs (Alt+P over the UV view).", "Désépingler les UV sélectionnés (Alt+P sur la vue UV)."},
    {"Weld", "Souder"},
    {"Weld the selected vertices: where they meet across a seam they become one UV each (the seam goes). W over the "
     "UV view.",
     "Souder les sommets sélectionnés: là où ils se rencontrent à travers une couture, ils deviennent "
     "un seul UV chacun (la couture disparaît). W sur la vue UV."},
    {"Split", "Scinder"},
    {"Split the selection off: the selected edges, or the border of the selected faces, become seams so the faces "
     "move on their own (Y over the UV view).",
     "Scinder la sélection: les arêtes sélectionnées, ou la bordure des faces sélectionnées, "
     "deviennent des coutures pour que les faces se déplacent indépendamment (Y sur la vue UV)."},
    {"Straighten", "Aligner"},
    {"Line the selected vertices up on one horizontal or vertical line (an edge loop, a border).",
     "Aligner les sommets sélectionnés sur une seule ligne horizontale ou verticale (une boucle "
     "d'arêtes, une bordure)."},
    {"Flip U", "Retourner U"},
    {"Mirror the selected islands (or all) left to right.",
     "Miroir des îlots sélectionnés (ou tous) de gauche à droite."},
    {"Flip V", "Retourner V"},
    {"Mirror the selected islands (or all) top to bottom.",
     "Miroir des îlots sélectionnés (ou tous) de haut en bas."},
    {"Rotate 90", "Pivoter 90"},
    {"Turn the selection (or everything) a quarter turn counter-clockwise.",
     "Faire pivoter la sélection (ou tout) d'un quart de tour dans le sens antihoraire."},
    {"Set", "Définir"},
    {"Scale the selected islands (or all) to the target texel density.",
     "Mettre à l'échelle les îlots sélectionnés (ou tous) à la densité de texels cible."},
    {"Match", "Associer"},
    {"Give the selected islands (or all) one texel density: their mean, so their sizes match on the surface.",
     "Donner aux îlots sélectionnés (ou tous) une densité de texels uniforme: leur moyenne, afin que "
     "leurs tailles correspondent sur la surface."},
    {"Pick", "Prélever"},
    {"Take the target texel density from the selected islands (or the whole Part).",
     "Prendre la densité de texels cible à partir des îlots sélectionnés (ou de toute la Pièce)."},
    {"Pack at Density", "Emballer à la densité"},
    {"Pack at exactly the target texel density, using as many UDIM tiles as it takes (1001, 1002, ..., Columns wide, "
     "then the next row up): every island keeps the same texels per unit across the tiles.",
     "Emballer exactement à la densité de texels cible, en utilisant autant de tuiles UDIM que "
     "nécessaire (1001, 1002, ..., sur la largeur de Colonnes, puis la ligne suivante au-dessus): "
     "chaque îlot conserve les mêmes texels par unité sur l'ensemble des tuiles."},
    {"Assign to Strip", "Assigner à la bande"},
    {"Lay the selected islands into the chosen trim sheet strip: turned lengthwise, scaled to the strip's height and "
     "lined up along u. The texture stays put, so the islands pick up the strip's look.",
     "Disposer les îlots sélectionnés dans la bande de trim sheet choisie: tournés dans le sens de la "
     "longueur, mis à l'échelle à la hauteur de la bande et alignés le long de u. La texture reste en "
     "place, de sorte que les îlots adoptent l'aspect de la bande."},
    {"Fit the selection (or the whole layout) in the UV view (F over it).",
     "Ajuster la sélection (ou toute la disposition) dans la vue UV (F dessus)."},
    {"What the faces show, here and on the model: Islands (a colour each), Stretch (green: true to the surface; "
     "yellow to red: stretched or squashed; magenta: folded over), Density (texel density; blue: fewer texels than "
     "the mean, red: more) or Plain.",
     "Ce que les faces affichent, ici et sur le modèle: Îlots (une couleur chacun), Étirement (vert: "
     "fidèle à la surface; jaune à rouge: étiré ou écrasé; magenta: replié), Densité (densité de "
     "texels; bleu: moins de texels que la moyenne, rouge: plus) ou Uni."},
    {"Behind the layout: nothing, a checker, or the painted texture (tile 1001).",
     "Derrière la disposition: rien, un damier ou la texture peinte (tuile 1001)."},
    {"Colours on the model", "Couleurs sur le modèle"},
    {"Show the same colours on the model (islands, stretch, density and the selection), live while you edit.",
     "Afficher les mêmes couleurs sur le modèle (îlots, étirement, densité et la sélection), en "
     "direct pendant que vous modifiez."},
    {"Checker", "Damier"},
    {"Checker on the model", "Damier sur le modèle"},
    {"A checker on the model's UVs (tinted per UDIM tile): squares that stay square mean no stretch.",
     "Un damier sur les UV du modèle (teinté par tuile UDIM): des carrés qui restent carrés indiquent "
     "l'absence d'étirement."},
    {"Click to select (Shift adds, Ctrl removes), drag a box; drag the box handles to move, scale (corners) or rotate "
     "(the knob). Keys over the view: 1-4 modes, A all, Alt+A none, Ctrl+I invert, G / R / S move, rotate, scale (X "
     "/ Y lock an axis, Ctrl snaps), F frame, P / Alt+P pin, W weld, Y split. Wheel zooms, right or middle drag pans.",
     "Cliquez pour sélectionner (Shift ajoute, Ctrl supprime), faites glisser une boîte; faites "
     "glisser les poignées de la boîte pour déplacer, mettre à l'échelle (coins) ou faire pivoter (la "
     "molette). Touches sur la vue: modes 1-4, A tout, Alt+A rien, Ctrl+I inverser, G / R / S "
     "déplacer, faire pivoter, mettre à l'échelle (X / Y verrouillent un axe, Ctrl magnétise), F "
     "cadrer, P / Alt+P épingler, W souder, Y scinder. La molette zoome, glisser droit ou milieu "
     "effectue un panoramique."},
    {"Least Stretch: angles and lengths, along the marked seams (the default). Conformal (LSCM): angles only. By Face "
     "Groups: also cuts along the face group borders. Planar: each piece projected flat. Unfold Islands: the current "
     "islands flattened again where they are, keeping pins. Auto Seams: finds its own seams.",
     "Moins d'étirement: angles et longueurs, le long des coutures marquées (par défaut). Conforme "
     "(LSCM): angles uniquement. Par groupes de faces: découpe également le long des bordures de "
     "groupe de faces. Planaire: chaque pièce projetée à plat. Déployer les îlots: les îlots actuels "
     "aplatis à nouveau là où ils sont, en conservant les épingles. Coutures auto: trouve ses propres "
     "coutures."},
    {"Refine %.0f", "Affiner %.0f"},
    {"Refine", "Affiner"},
    {"Least-stretch steps after the conformal start: more keeps lengths better (0 = conformal).",
     "Étapes de moindre étirement après le départ conforme: un nombre plus grand conserve mieux les "
     "longueurs (0 = conforme)."},
    {"%.0f deg", "%.0f deg"},
    {"Sharp angle", "Angle vif"},
    {"Sharp Edges marks the edges whose faces meet at more than this angle.",
     "Arêtes vives marque les arêtes dont les faces se rencontrent à un angle supérieur à celui-ci."},
    {"Margin %.0f px", "Marge %.0f px"},
    {"Margin", "Marge"},
    {"Texels kept free between islands (half of it at the tile borders), at the texture's size.",
     "Texels laissés libres entre les îlots (la moitié sur les bordures de tuiles), à la taille de la "
     "texture."},
    {"Columns %.0f", "Colonnes %.0f"},
    {"Columns", "Colonnes"},
    {"UDIM tiles across (along u, 1001 onwards; ten make a full UDIM row). Packing fills Columns x Rows tiles and "
     "never goes wider, also when it packs at a fixed texel density.",
     "Tuiles UDIM horizontales (le long de u, à partir de 1001; dix forment une rangée UDIM "
     "complète). L'emballage remplit Colonnes x Lignes tuiles et ne s'étend jamais plus largement, "
     "même lorsqu'il emballe à une densité de texels fixe."},
    {"UDIM rows up (along v: 1011 sits above 1001). 10 Columns x 2 Rows fills 1001-1020; more tiles, more texels per "
     "island.",
     "Lignes UDIM verticales (le long de v: 1011 se trouve au-dessus de 1001). 10 Colonnes x 2 Lignes "
     "remplit 1001-1020; plus de tuiles, plus de texels par îlot."},
    {"Turn islands to their smallest box and allow quarter turns, so more fit.",
     "Tourner les îlots selon leur plus petite boîte et autoriser les quarts de tour pour en faire "
     "rentrer davantage."},
    {"Equal density", "Densité uniforme"},
    {"Scale the islands to one texel density before packing (off: they keep their sizes relative to each other).",
     "Mettre les îlots à l'échelle selon une densité de texels uniforme avant d'emballer (désactivé: "
     "ils conservent leurs tailles relatives les uns par rapport aux autres)."},
    {"The texture size densities and margins are measured at (the Part's texture's when it has one).",
     "La taille de texture selon laquelle les densités et les marges sont mesurées (celle de la "
     "texture de la Pièce lorsqu'elle en a une)."},
    {"Target density", "Densité cible"},
    {"Texels per unit of surface length that Set and Pack at Density give the islands.",
     "Texels par unité de longueur de surface que Définir et Emballer à la densité attribuent aux îlots."},
    {"Strips", "Bandes"},
    {"The sheet's horizontal strips: a count (4 equal strips), heights from the top (0.5,0.25,0.25), or v ranges "
     "(0-0.5;0.5-1). They show over tile 1001.",
     "Les bandes horizontales de la feuille: un nombre (4 bandes égales), des hauteurs depuis le haut "
     "(0.5,0.25,0.25) ou des plages v (0-0.5;0.5-1). Elles s'affichent sur la tuile 1001."},
    {"Fit width", "Ajuster la largeur"},
    {"Squeeze or stretch the row to fill u 0-1 exactly; off keeps the islands' proportions (trims repeat in u).",
     "Comprimer ou étirer la ligne pour remplir u 0-1 exactement; désactivé conserve les proportions "
     "des îlots (les bandes se répètent en u)."},
    {"Checker %.0f per tile", "Damier %.0f par tuile"},
    {"Paint stays on the model", "La peinture reste sur le modèle"},
    {"When the Part has a painted texture, every UV edit moves the paint with it (re-projected onto the new layout in "
     "the same undo step), so the model looks the same. Off: the texture stays put and the model shows the UVs' new "
     "place on it (what trim sheets want).",
     "Lorsque la Pièce a une texture peinte, chaque modification d'UV déplace la peinture avec elle "
     "(reprojetée sur la nouvelle disposition dans la même étape d'annulation), de sorte que le "
     "modèle conserve le même aspect. Désactivé: la texture reste en place et le modèle affiche le "
     "nouvel emplacement des UV sur celle-ci (ce que requièrent les trim sheets)."},
