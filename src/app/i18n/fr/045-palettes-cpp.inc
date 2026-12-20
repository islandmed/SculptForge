    // --- Palettes.cpp (tools/i18n/coverage.py) ---
    {"Brushes subtract instead of add. Holding Alt flips it for one stroke.",
     "Les pinceaux soustraient au lieu d'ajouter. Maintenir Alt l'inverse pour un trait."},
    {"Accumulate", "Accumuler"},
    {"This brush's own switch. Off: within one stroke a point moves at most as far as a single dab moves it, so a crossing or a second pass over the same spot leaves what one dab would, and a single pass is shallower too (its own dabs overlap): raise Intensity to make up for it. On (the default): strokes pile up as before. Only for the brushes that build on the surface.",
     "Interrupteur propre à ce pinceau. Désactivé : en un seul trait, un point ne se déplace au maximum que de la distance générée par une seule touche, de sorte qu'un croisement ou un second passage au même endroit ne laisse que l'effet d'une seule touche, et un passage unique est également moins profond (ses propres touches se chevauchent) : augmentez l'Intensité pour compenser. Activé (par défaut) : les traits s'accumulent comme auparavant. Uniquement pour les pinceaux qui construisent sur la surface."},
    {"Connected only", "Connecté uniquement"},
    {"Lock plane", "Verrouiller le plan"},
    {"Crisp edge", "Bord net"},
    {"Stop at mesh depth", "Arrêt à la profondeur maillage"},
    {"A pinching cut stops deepening and tightening once the mesh can't hold its groove (about a brush radius deep): repeated passes no longer saw the walls into teeth. Untick it, or turn on Dynamic, to cut on.", "Une coupe par pincement cesse de se creuser et de se resserrer dès que le maillage ne peut plus "
     "maintenir sa rainure (environ à une profondeur de rayon de pinceau): les passages répétés ne "
     "découpent plus les parois en dents de scie. Décochez-le, ou activez Dynamique, pour continuer à "
     "couper."},
    {"Keep the plane the stroke starts on for the whole stroke.", "Conservez le plan sur lequel le trait débute pendant toute la durée du trait."},
    {"A hard, clean tip edge and a full plane pull, for hard-surface planes.", "Un bord de pointe net et dur ainsi qu'une traction de plan complète, pour les plans de surfaces "
     "dures."},
    {"View falloff", "Atténuation de vue"},
    {"Visible surface only", "Surface visible seulement"},
    {"A brush moves only the surface you can see: what the model covers along the view (the inside of an eye, the mouth behind the lips, the far wall of a deep fold) stays as it is. Off (the default): brushes reach everything inside the brush. Saved with the preferences, the project and brush files.",
     "Un pinceau ne déplace que la surface que vous voyez : ce que le modèle cache dans la vue (l'intérieur d'un oeil, la bouche derrière les lèvres, la paroi lointaine d'un pli profond) reste tel quel. Désactivé (par défaut) : les pinceaux atteignent tout ce qui est dans le pinceau. Enregistré avec les préférences, le projet et les fichiers de pinceau."},
    {"Contact facing", "Orientation au contact"},
    {"Facing angle %.0f", "Angle d'orientation %.0f"},
    {"The surface under the cursor decides what moves: the falloff is measured along the surface, so the far wall of a narrow slot or the other side of a fold stays as it is while the rim under the cursor follows. Facing angle (180 at first) also fades surface turned away from it: full strength up to half of it, none past it. Smooth forms move as without it. Move and Grab still reach everything. Saved with the preferences and the project.",
     "La surface sous le curseur détermine ce qui se déplace: l'atténuation est mesurée le long de la "
     "surface, ainsi la paroi opposée d'une fente étroite ou l'autre côté d'un pli reste en l'état "
     "tandis que le bord sous le curseur suit. L'angle d'orientation (180 au départ) estompe "
     "également la surface qui lui tourne le dos: pleine intensité jusqu'à la moitié, nulle au-delà. "
     "Les formes lisses se déplacent comme sans cela. Move et Grab atteignent toujours tout. "
     "Enregistré avec les préférences et le projet."},
    {"The Smooth brush (and Shift) removes bumps without shrinking the form, instead of the plain smooth that also "
     "flattens it. Either way, let go of Shift while still pressing a Shift-smooth stroke to switch to the other "
     "smooth for the rest of the stroke.",
     "Le pinceau Smooth (et Shift) élimine les bosses sans rétrécir la forme, contrairement au "
     "lissage classique qui l'aplatit également. Dans les deux cas, relâchez Shift tout en maintenant "
     "la pression d'un trait de lissage Shift pour basculer vers l'autre lissage pour le reste du "
     "trait."},
    {"The Smooth brush (and Shift) straightens the borders between face groups and leaves everything else alone: a "
     "jagged clothing edge, a cuff or a panel line becomes a clean line along the surface. Corners where three "
     "groups meet stay where they are.",
     "Le pinceau Smooth (et Shift) redresse les bordures entre les groupes de faces et laisse tout le "
     "reste intact: un bord de vêtement dentelé, un revers ou une ligne de panneau devient une ligne "
     "nette le long de la surface. Les coins où trois groupes se rencontrent restent en place."},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely.",
     "Rayon du pinceau en pixels d'écran (0.5 à 800), et en mm sur la surface sous le curseur. [ et ] "
     "le modifient de 10%, Shift+[ et Shift+] de 1 px; Ctrl+Shift+glisser-droit l'ajuste finement."},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The brush cursor's inner ring shows where "
     "the brush works at half strength.",
     "L'atténuation du pinceau: en dessous de 0 une pointe large et dure, au-dessus de 0 une pointe "
     "douce. L'anneau intérieur du curseur du pinceau indique l'endroit où le pinceau agit à "
     "mi-puissance."},
    {"Off (the default): the triangle size follows the brush size on screen, as in Dynamic Topology. On: one size for "
     "the whole mesh, set by Detail. A preference (saved automatically).",
     "Désactivé (par défaut): la taille des triangles suit la taille du pinceau à l'écran, comme dans "
     "Dynamic Topology. Activé: une taille unique pour l'ensemble du maillage, définie par Détail. "
     "Une préférence (enregistrée automatiquement)."},
    {"Smooth remesh", "Lissage du remaillage"},
    {"How much Smooth (Shift) changes the topology while Dynamic is on. 100 (the default): it also simplifies, "
     "merging triangles toward twice the size. Lower: it remeshes less. 0: Smooth only smooths and the triangles "
     "stay as they are. A preference (saved automatically).",
     "Niveau de modification de la topologie par Smooth (Shift) lorsque Dynamique est activé. 100 "
     "(par défaut): il simplifie également, fusionnant les triangles vers une taille double. Plus "
     "bas: il remaille moins. 0: Smooth se contente de lisser et les triangles restent en l'état. Une "
     "préférence (enregistrée automatiquement)."},
    {"The viewport's lens, as on a full-frame camera: short (15-35 mm) exaggerates perspective, long (85-300 mm) "
     "flattens it, which helps judge proportions. Saved with the project; Ctrl+click to type.",
     "Objectif de la vue, comme sur un appareil photo plein format: court (15-35 mm) exagère la "
     "perspective, long (85-300 mm) l'aplatit, ce qui aide à juger les proportions. Enregistré avec "
     "le projet; Ctrl+clic pour saisir."},
    {"Show the X / Y / Z directions in the corner of the canvas.",
     "Affichez les directions X / Y / Z dans le coin du canevas."},
    {"View Figure", "Figurine de vue"},
    {"Show a small shaded head in the corner of the canvas that turns with the view. Click it to look from the "
     "nearest side (front, back, left, right, top or bottom).",
     "Affichez une petite tête ombrée dans le coin du canevas qui tourne avec la vue. Cliquez dessus "
     "pour regarder depuis le côté le plus proche (avant, arrière, gauche, droite, haut ou bas)."},
    // Split view (SplitView.cpp)
    {"Split view", "Fractionner la vue"},
    {"Beside", "Côte à côte"},
    {"Below", "En dessous"},
    {"Swap views", "Intervertir les vues"},
    {"Single view", "Vue unique"},
    {"Upper view", "Vue supérieure"},
    {"Lower view", "Vue inférieure"},
    {"One view, the whole canvas.", "Une seule vue, tout le canevas."},
    {"Two views side by side: left and right.", "Deux vues côte à côte: gauche et droite."},
    {"Two views one above the other.", "Deux vues l'une au-dessus de l'autre."},
    {"The two views trade places.", "Les deux vues échangent leur place."},
    {"This view's direction: Free turns like any view; Front, Right and Top hold that side (orthographic), pan and zoom still work. The view under the pointer is the one you sculpt and turn in.", "Direction de cette vue: Libre tourne comme n'importe quelle vue; Avant, Droite et Dessus "
     "maintiennent ce côté (orthographique), le panoramique et le zoom fonctionnent toujours. La vue "
     "sous le pointeur est celle dans laquelle vous sculptez et tournez."},
    {"A second live view of the scene beside this one (View > Split view: beside or below, and each view's direction). The view under the pointer is the one you sculpt and turn in; the other follows every stroke. Again: one view.", "Une seconde vue en direct de la scène à côté de celle-ci (Vue > Fractionner la vue: côte à côte "
     "ou en dessous, ainsi que la direction de chaque vue). La vue sous le pointeur est celle dans "
     "laquelle vous sculptez et tournez; l'autre suit chaque trait. À nouveau: vue unique."},
    {"Gizmo size", "Taille du gizmo"},
    {"AI features are off (Preferences > AI): Relief, Inflate and Stamp work offline.",
     "Les fonctionnalités d'IA sont désactivées (Préférences > IA): Relief, Inflate et Stamp "
     "fonctionnent hors ligne."},
    {"A sketch, concept, logo, photo or height map (or drop one on the window).",
     "Un croquis, un concept, un logo, une photo ou une carte de hauteur (ou déposez-en un sur la "
     "fenêtre)."},
    {"Light areas rise: logos, coins, emblems, height maps.",
     "Les zones claires s'élèvent: logos, pièces de monnaie, emblèmes, cartes de hauteur."},
    {"Inflates the outline into a rounded blockout.", "Gonfle le contour en un volume ébauché arrondi."},
    {"Projects the image onto the model from this view as surface detail.",
     "Projette l'image sur le modèle depuis cette vue sous forme de détails de surface."},
    {"Integrations", "Intégrations"},
    {"Support", "Support"},
    {"X-Ray", "Rayons X"},
    {"See-through %.0f%%", "Transparence %.0f%%"},
    {"See-through", "Transparence"},
    {"How much X-Ray lets through, 0 (solid) to 100 (a faint ghost); 70 is the usual X-Ray look. Only changes the view, never the Part or an export, and sculpting works on the visible front surface as always. Saved with the project; Ctrl+click to type.",
     "Quantité de lumière que le X-Ray laisse passer, de 0 (opaque) à 100 (un léger fantôme); 70 est "
     "l'aspect habituel du X-Ray. Ne change que la vue, jamais la Pièce ni un export, et la sculpture "
     "agit sur la surface avant visible comme toujours. Enregistré avec le projet; Ctrl+clic pour "
     "saisir."},
    {"View resolution", "Résolution de la vue"},
    {"Decimate leaves masked vertices where they are, so masked areas keep their triangles exactly; the rest is "
     "decimated around them.",
     "Décimer laisse les sommets masqués en place, ainsi les zones masquées conservent exactement "
     "leurs triangles; le reste est décimé autour d'elles."},
    {"Remeshing in the background (with a painted texture: Auto UV of the new surface, then the texture projected "
     "onto it). The result replaces the Part when it's done.",
     "Remaillage en arrière-plan (avec une texture peinte: Auto UV de la nouvelle surface, puis "
     "projection de la texture sur celle-ci). Le résultat remplace la Pièce une fois terminé."},
    {"Tool > Remesh", "Outil > Remesh"},
    {"Cut", "Couper"},
    {"Selection Sets", "Jeux de sélection"},
    {"Floor grid", "Grille de sol"},
    {"A faint grid on the floor the model stands on (its lowest point, Y up), fading into the distance: a "
     "reference for perspective and lining up Parts; the red and blue lines are the X and Z axes. It moves when "
     "a stroke or a move ends (Floor grid at Y=0 keeps it still). Off by default; saved automatically.",
     "Une grille discrète sur le sol sur lequel repose le modèle (son point le plus bas, Y vers le "
     "haut), s'estompant au loin: une référence pour la perspective et l'alignement des Pièces; les "
     "lignes rouge et bleue représentent les axes X et Z. Elle se déplace lorsqu'un trait ou un "
     "déplacement se termine (Grille de sol à Y=0 la maintient fixe). Désactivé par défaut; "
     "enregistré automatiquement."},
    {"Show symmetry line", "Afficher la ligne de symétrie"},
    {"Draw the line where each Symmetry plane (X, Y or Z; with Local, the Part's own) cuts the active Part, so you see where strokes mirror. Seen from the side a plane is a line. Off by default; saved automatically.",
     "Trace la ligne où chaque plan de symétrie (X, Y ou Z ; avec Local, celui de la Pièce) coupe la Pièce active, pour voir où les traits sont reflétés. Vu de côté, un plan est une ligne. Désactivé par défaut ; enregistré automatiquement."},
    {"Floor grid at Y=0", "Grille de sol à Y=0"},
    {"Keep the floor grid at world height zero (Y=0) instead of under the lowest point of the visible Parts: a "
     "fixed reference while you move Parts up and down or work on a base. Off by default (the grid follows the "
     "model); saved automatically.",
     "Maintenez la grille de sol à la hauteur zéro du monde (Y=0) plutôt que sous le point le plus "
     "bas des Pièces visibles: une référence fixe lorsque vous déplacez des Pièces vers le haut et "
     "vers le bas ou travaillez sur un socle. Désactivé par défaut (la grille suit le modèle); "
     "enregistré automatiquement."},
    {"Centre view on the pointer", "Centrer la vue sur le pointeur"},
    {"Slide the view so the point under the pointer is in the middle, keeping the zoom and the angle; the view then "
     "turns about that point. Alt+middle click on the canvas does it in every key style (a drag still pans); this "
     "action does the same at the pointer when you press its key (no key by default: bind one in Preferences > Hotkeys).",
     "Faites glisser la vue afin que le point sous le pointeur se trouve au centre, en conservant le "
     "zoom et l'angle; la vue tourne ensuite autour de ce point. Alt+clic milieu sur le canevas le "
     "fait dans chaque style de touches (un glissement effectue toujours un panoramique); cette "
     "action fait de même au niveau du pointeur lorsque vous appuyez sur sa touche (aucune touche par "
     "défaut: assignez-en une dans Préférences > Raccourcis clavier)."},
    {"Backface culling", "Suppression des faces arrière"},
    {"Don't draw the back faces of the model: faster on dense meshes, and you see through the openings of open meshes "
     "(a scan, a garment) instead of their inside. Brushes then work only on faces you can see. Off by default; "
     "saved automatically, projects keep their own.",
     "Ne dessinez pas les faces arrière du modèle: plus rapide sur les maillages denses, et vous "
     "voyez à travers les ouvertures des maillages ouverts (un scan, un vêtement) au lieu de leur "
     "intérieur. Les pinceaux agissent alors uniquement sur les faces que vous pouvez voir. Désactivé "
     "par défaut; enregistré automatiquement, les projets conservent leur propre réglage."},
    {"Radial Copies", "Copies radiales"},
    {"How many copies radial symmetry makes of every stroke, turned evenly around the axis (2 to 64). With X, Y or Z "
     "on too, each mirror image gets its copies.",
     "Nombre de copies que la symétrie radiale effectue de chaque trait, réparties uniformément "
     "autour de l'axe (2 à 64). Avec X, Y ou Z également activé, chaque image miroir obtient ses "
     "copies."},
