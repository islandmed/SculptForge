// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The French interface (wave 1 of the interface languages): a machine translation, checked by script (placeholders, spacing,
// glyphs, vocabulary) and open to a native speaker's review. The English text is the key (I18n.h); a label without an entry
// stays in English.
//
// Conventions:
//   - Names of tools, brushes and products stay in English: Quad Remesh, Forge Spheres, Lit Sphere, Clay Block and every
//     other brush, Project Detail, Mask Pen, VDM. Generic words are translated: Pièce (Part), Bibliothèque (Library),
//     Peinture de sommets (Vertex Paint), Groupes de faces (Face Groups).
//   - Tooltips and help address the reader as "vous"; labels are short (infinitive or noun), sentence case, no final period.
//   - Plain ASCII apostrophes and quotes and no "oe" ligature: the UI font is Basic Latin + Latin-1.
//   - printf conversions (%d, %.1f, %s, %%) stay in the same order: tests check every entry.
// Keep the entries sorted by English within each group, one entry per English text.
#include "app/I18n.h"

#include <iterator>

namespace sf::i18n {

namespace {

constexpr Entry kFrench[] = {
    // --- Palettes (the palette bar) and their sub-palettes ---
    {"Reading the mesh", "Lecture du maillage"},
    {"Cutting into islands", "Découpe en îlots"},
    {"Growing islands", "Extension des îlots"},
    {"Merging islands", "Fusion des îlots"},
    {"Flattening islands", "Mise à plat des îlots"},
    {"Packing islands", "Rangement des îlots"},
    {"Keeping quads whole", "Conservation des quads entiers"},
    {"Decimate a copy", "Décimer une copie"},
    {"Duplicates this Part and reduces the copy to 150,000 triangles. The original stays.", "Duplique cette Part et réduit la copie à 150 000 triangles. L'original est conservé."},
    {"Run without time limit", "Lancer sans limite de temps"},
    {"Auto UV stopped: this mesh is too detailed for it at this size. Nothing was lost, the mesh and its UVs are as before. Next: decimate a copy, unwrap that, and bake the detail onto it.", "Auto UV s'est arrêté : ce maillage est trop détaillé pour lui à cette taille. Rien n'est perdu, le maillage et ses UV sont comme avant. Ensuite : décimez une copie, dépliez-la et cuisez le détail dessus."},
    {"Alpha", "Alpha"},
    {"Brush", "Pinceau"},
    {"Color", "Couleur"},
    {"Draw", "Dessin"},
    {"Edit", "Édition"},
    {"File", "Fichier"},
    {"Generate", "Générer"},
    {"Help", "Aide"},
    {"Material", "Matériau"},
    {"Preferences", "Préférences"},
    {"Render", "Rendu"},
    {"Script", "Script"},
    {"Splats", "Splats"},
    {"Stroke", "Trait"},
    {"Tool", "Outil"},
    {"Transform", "Transformer"},
    // The SculptForge layout's task menus and their sections (Palettes.cpp taskMenus), Preferences > Interface > Look.
    {"Mesh", "Maillage"},
    {"View", "Vue"},
    {"Draw & Tablet", "Dessin & Tablette"},
    {"Symmetry & Gizmo", "Symétrie & Gizmo"},
    {"Vertex Paint & Color", "Peinture de sommets & Couleur"},
    {"Parts & Geometry", "Pièces & Géométrie"},
    {"Materials", "Matériaux"},
    {"Gaussian Splats", "Gaussian Splats"},
    {"Look", "Apparence"},
    {"Colours:", "Couleurs:"},
    {"Monochrome", "Monochrome"},
    {"Grey only, no hue: the accent is white. Warnings and deletes keep their red.", "Gris uniquement, sans teinte: l'accent est blanc. Les avertissements et suppressions conservent "
     "leur rouge."},
    {"Your own accent, panel and text colours in place of the look's scheme, in every look and both layouts. The other colours (borders, buttons, hovers) are worked out from the panel and the text.",
     "Vos propres couleurs d'accentuation, de panneau et de texte à la place de la palette de l'apparence, dans toutes les apparences et les deux dispositions. Les autres couleurs (bordures, boutons, survols) sont calculées à partir du panneau et du texte."},
    {"Custom colours", "Couleurs personnalisées"},
    {"Accent", "Accent"},
    {"Panel", "Panneau"},
    {"Text", "Texte"},
    {"Reset colours", "Réinitialiser les couleurs"},
    {"Text on the panel is below WCAG AA (4.5:1): small labels will be hard to read.", "Le texte sur le panneau est inférieur à WCAG AA (4.5:1) : les petits libellés seront difficiles à lire."},
    {"Accent on the panel is below WCAG AA (3:1): the current tool and focus will be hard to see.", "L'accent sur le panneau est inférieur à WCAG AA (3:1) : l'outil actif et le focus seront difficiles à voir."},
    {"Match my desktop theme", "Adapter au thème du bureau"},
    {"Uses your Omarchy theme's colours when Omarchy is installed", "Utilise les couleurs de votre thème Omarchy lorsqu'Omarchy est installé"},
    {"Green", "Vert"},
    {"Amber", "Ambre"},
    {"Scanlines & glow", "Lignes de balayage & lueur"},
    {"Classic", "Classique"},
    {"AI brush provider", "Fournisseur de pinceau IA"},
    {"Autosave", "Enregistrement automatique"},
    {"Bake", "Bake"},
    {"Saving & Layouts", "Enregistrement & Dispositions"},
    {"Reshape", "Remodeler"},
    {"Display", "Affichage"},
    {"Viewport Look", "Apparence de la vue"},
    {"Make Shell", "Créer une coque"},
    {"Export", "Exporter"},
    {"Facial Shapes", "Formes faciales"},
    {"Geometry", "Géométrie"},
    {"Hotkeys", "Raccourcis"},
    {"Input", "Entrée"},
    {"Interface", "Interface"},
    {"Kelvinlet & Capture", "Kelvinlet & Capture"},
    {"Layers", "Calques"},
    {"Library", "Bibliothèque"},
    {"Masking", "Masquage"},
    {"Paint Layers", "Calques de peinture"},
    {"Performance", "Performances"},
    {"Face Groups", "Groupes de faces"},
    {"Remesh", "Remailler"},
    {"Part", "Pièce"},
    {"Parts", "Pièces"},
    {"Tablet", "Tablette"},
    {"Texture Image", "Image de texture"},
    // --- Garments: Tool > Garments and the Pattern window (PanelGarments.cpp) ---
    {"%.1f x %.1f cm, %.0f cm2", "%.1f x %.1f cm, %.0f cm2"},
    {"%.1f, %.1f cm", "%.1f, %.1f cm"},
    {"%.1f, %.1f cm   %s: %.1f cm (Alt+click adds a point, C curves it)", "%.1f, %.1f cm   %s: %.1f cm (Alt+clic ajoute un point, C l'incurve)"},
    {"%s: %.1f cm", "%s: %.1f cm"},
    {"%d panels, %d seams", "%d panneaux, %d coutures"},
    {"A mirrored copy of the selected panel (the other sleeve) beside it, with no seams.", "Une copie symétrique du panneau sélectionné (l'autre manche) à côté, sans coutures."},
    {"Add a 40 x 30 cm rectangle panel, ready to reshape.", "Ajoutez un panneau rectangulaire de 40 x 30 cm, prêt à remodeler."},
    {"Add panels from an SVG: every closed shape, at the file's real size.", "Ajoutez des panneaux depuis un SVG: chaque forme fermée, à la taille réelle du fichier."},
    {"Copy the selected panel beside it (Ctrl+D over the window).", "Copiez le panneau sélectionné à côté (Ctrl+D sur la fenêtre)."},
    {"Delete Panel", "Supprimer le panneau"},
    {"Distance between the cloth's particles: smaller makes finer folds and drapes slower.", "Distance entre les particules du tissu: plus petite produit des plis plus fins et drape plus "
     "lentement."},
    {"Drag points to reshape, Alt+click an edge to add one, Delete removes it", "Faites glisser les points pour remodeler, Alt+clic sur une arête pour en ajouter un, Delete le "
     "supprime"},
    {"Dragged points land on the 5 mm grid and on other panels' points. Ctrl drags freely.", "Les points déplacés s'alignent sur la grille de 5 mm et sur les points des autres panneaux. "
     "Ctrl déplace librement."},
    {"Export DXF", "Exporter DXF"},
    {"Export SVG", "Exporter SVG"},
    {"Fit every panel in the view (F over it).", "Ajuster tous les panneaux dans la vue (F au-dessus)."},
    {"Flip the selected panel left to right in place.", "Retourner le panneau sélectionné de gauche à droite sur place."},
    {"Garment fabric", "Tissu du vêtement"},
    {"Garments", "Vêtements"},
    {"How the cloth stretches, bends and weighs.", "Comment le tissu s'étire, se plie et pèse."},
    {"Import SVG", "Importer SVG"},
    {"Mirror Copy", "Copie symétrique"},
    {"A linked copy of the active Part standing as its mirror image across the X, Y or Z plane. Sculpt either and both change; move either and the other moves mirrored. Apply makes it real geometry.",
     "Une copie liée de la pièce active, placée en image miroir de part et d'autre du plan X, Y ou Z. Sculptez l'une, les deux changent ; déplacez l'une, l'autre se déplace en miroir. Appliquer en fait une vraie géométrie."},
    {"World centre",
     "Centre du monde"},
    {"Part centre",
     "Centre de la pièce"},
    {"Make this copy real geometry: its own mesh, mirrored, no longer following. It can't be undone as a step; Make Unique lets go but keeps the mirrored place.",
     "Fait de cette copie une vraie géométrie : maillage propre, en miroir, qui ne suit plus la pièce. Non annulable en une étape ; Rendre unique la détache mais garde la place en miroir."},
    {"Mirror copy across the %s plane",
     "Copie symétrique selon le plan %s"},
    {"%s plane",
     "Plan %s"},
    {"Mirrors %s",
     "Miroir de %s"},
    {"Follow",
     "Suivre"},
    {"Re-mirror",
     "Re-miroir"},
    {"Ticked: move or turn either Part and the other goes mirrored. Untick to pose the copy on its own; sculpting still changes both, and Symmetry > Local still mirrors about the Part's own centre and axes.",
     "Coché : déplacez ou tournez l'une des pièces et l'autre suit en miroir. Décochez pour positionner la copie séparément ; la sculpture modifie toujours les deux, et Symétrie > Local continue de refléter autour du centre et des axes propres de la pièce."},
    {"Snap the copy back to the mirrored place of its Part and follow it again. Ctrl+Z undoes it.",
     "Replace la copie à la position en miroir de sa pièce et la suit de nouveau. Ctrl+Z annule l'action."},
    {"Where the mirror plane goes: through the world's centre (0, 0, 0), or through the middle of this Part.",
     "Où passe le plan de miroir : par le centre du monde (0, 0, 0) ou par le milieu de cette pièce."},
    {"No pattern yet", "Pas encore de patron"},
    {"No pattern yet: start from a T-shirt, add a rectangle or import an SVG", "Pas encore de patron: commencez par un T-shirt, ajoutez un rectangle ou importez un SVG"},
    {"Open the Pattern window: the garment's panels flat at real size. Drag points and curve handles, sew edges together, import and export SVG.", "Ouvrez la fenêtre Patron: les panneaux du vêtement à plat à taille réelle. Faites glisser les "
     "points et poignées de courbe, cousez les arêtes ensemble, importez et exportez du SVG."},
    {"Panels", "Panneaux"},
    {"Drape on the body", "Draper sur le corps"},
    {"Place panels", "Placer les panneaux"},
    {"Click the body for %s.", "Cliquez sur le corps pour %s."},
    {"Place each panel slightly in front of the body at its widest point, from the view that faces it: a front panel on the front of the chest, the back from behind, a sleeve on the upper arm from its side.", "Placez chaque panneau légèrement devant le corps à son point le plus large, depuis la vue qui "
     "lui fait face: un panneau avant sur le devant de la poitrine, le dos depuis l'arrière, une "
     "manche sur le haut du bras depuis son côté."},
    {"%s on the body:", "%s sur le corps:"},
    {"%d of %d panels placed", "%d sur %d panneaux placés"},
    {"Convert to Part", "Convertir en Pièce"},
    {"Click the body once for each panel: it sits a little in front of the click, facing you, its top up the screen. Place each panel slightly in front of the body at its widest point, from the view that faces it: a front panel on the front of the chest, the back from behind, a sleeve on the upper arm from its side. Cloth dropped from above settles behind overhangs like a chin or a beard.", "Cliquez sur le corps une fois pour chaque panneau: il se place un peu devant le clic, face à "
     "vous, son sommet vers le haut de l'écran. Placez chaque panneau légèrement devant le corps à "
     "son point le plus large, depuis la vue qui lui fait face: un panneau avant sur le devant de la "
     "poitrine, le dos depuis l'arrière, une manche sur le haut du bras depuis son côté. Le tissu "
     "déposé du dessus se pose derrière les surplombs comme un menton ou une barbe."},
    {"Curls the panel back round the body: 0 flat, 360 a closed tube. A panel sewn to itself (a sleeve, a trouser leg) starts nearly closed, its own seam on the far side from your click.", "Enroule le panneau autour du corps: 0 plat, 360 un tube fermé. Un panneau cousu sur lui-même "
     "(une manche, une jambe de pantalon) commence presque fermé, sa propre couture du côté opposé à "
     "votre clic."},
    {"Gap", "Écart"},
    {"Gap %.0f mm", "Écart %.0f mm"},
    {"Wrap", "Enroulement"},
    {"Wrap %.0f°", "Enroulement %.0f°"},
    {"How far in front of the click the panel starts. Keep it clear of the body.", "Distance devant le clic où commence le panneau. Maintenez-le à l'écart du corps."},
    {"Keeps the draped garment as a Part to sculpt: seams welded, UVs from the flat pattern, the pattern's thickness. One undo step.", "Conserve le vêtement drapé comme Pièce à sculpter: coutures soudées, UVs issus du patron plat, "
     "épaisseur du patron. Une étape d'annulation."},
    {"Sews the placed panels together and lets the garment settle on the visible Parts, live. Place every panel first.", "Coud les panneaux placés ensemble et laisse le vêtement se poser sur les Pièces visibles, en "
     "direct. Placez d'abord tous les panneaux."},
    {"Turns the panel in the view's plane: a sleeve's top toward the shoulder.", "Fait pivoter le panneau dans le plan de la vue: le haut d'une manche vers l'épaule."},
    {"Particles", "Particules"},
    {"Particles %.0f mm", "Particules %.0f mm"},
    {"Pattern", "Patron"},
    {"Rectangle", "Rectangle"},
    {"Redo it (Ctrl+Shift+Z over the window).", "Rétablissez (Ctrl+Shift+Z sur la fenêtre)."},
    {"Remove the selected panel and its seams.", "Supprimez le panneau sélectionné et ses coutures."},
    {"Save the outlines in millimetres for cutting machines.", "Enregistrez les contours en millimètres pour les machines de découpe."},
    {"Save the panels at real size for printing and sewing: sewing and cutting lines, notches, grain lines.", "Enregistrez les panneaux à taille réelle pour l'impression et la couture: lignes de couture et "
     "de coupe, crans, lignes de droit-fil."},
    {"Seams", "Coutures"},
    {"Sew", "Coudre"},
    {"Sew start to start: the fabric turns over along the seam (rarely wanted).", "Coudre début à début: le tissu se retourne le long de la couture (rarement souhaité)."},
    {"Sew two edges: click one, then the other. Their lengths show while you pick; Flip sews start to start.", "Cousez deux arêtes: cliquez sur l'une, puis sur l'autre. Leurs longueurs s'affichent pendant la "
     "sélection; Retourner coud début à début."},
    {"Sewing %.1f cm to %.1f cm", "Couture de %.1f cm à %.1f cm"},
    {"Sewing %.1f cm to...", "Couture de %.1f cm à..."},
    {"Simulation", "Simulation"},
    {"Snap", "Aimantation"},
    {"Start from a T-shirt pattern: front, back and two sleeves, sewn. Replaces the pattern.", "Commencer à partir d'un patron de T-shirt: devant, dos et deux manches, cousus. Remplace le patron."},
    {"Templates", "Modèles"},
    {"Start a garment from a template at your sizes: T-shirt, trousers, skirts, hoodie, dress, cloak, gloves. The size chart is saved in the project.", "Commencez un vêtement à partir d'un modèle à vos mesures: T-shirt, pantalon, jupes, sweat à "
     "capuche, robe, cape, gants. Le tableau des tailles est enregistré dans le projet."},
    {"Print", "Imprimer"},
    {"Print the pattern at home on A4 or Letter pages that tape together, at real size.", "Imprimez le patron chez vous sur des pages A4 ou Letter à assembler, à taille réelle."},
    {"Save PDF...", "Enregistrer en PDF..."},
    {"Every page in one PDF: trim lines, matching triangles, page names, the 50 mm square.", "Chaque page dans un seul PDF: lignes de découpe, repères triangulaires, noms de page, le carré "
     "de 50 mm."},
    {"Save SVG pages...", "Enregistrer les pages SVG..."},
    {"The same pages, one SVG file each (name-A1.svg, name-A2.svg, ...).", "Les mêmes pages, un fichier SVG chacune (name-A1.svg, name-A2.svg, ...)."},
    {"Chest", "Poitrine"},
    {"Waist", "Taille"},
    {"Hip", "Hanches"},
    {"Neck", "Cou"},
    {"Shoulder width", "Largeur d'épaules"},
    {"Arm length", "Longueur de bras"},
    {"Upper arm", "Tour de bras"},
    {"Wrist", "Poignet"},
    {"Back length", "Longueur de dos"},
    {"Inseam", "Entrejambe"},
    {"Rise", "Montant"},
    {"Waist to knee", "Taille au genou"},
    {"Head", "Tête"},
    {"Hand girth", "Tour de main"},
    {"Hand length", "Longueur de main"},
    {"Round the fullest part of the chest", "Autour de la partie la plus forte de la poitrine"},
    {"Round the natural waist", "Autour de la taille naturelle"},
    {"Round the fullest part of the hips", "Autour de la partie la plus large des hanches"},
    {"Round the base of the neck", "Autour de la base du cou"},
    {"Shoulder point to shoulder point, across the back", "D'une pointe d'épaule à l'autre, en travers du dos"},
    {"Shoulder point to wrist, arm hanging", "De la pointe de l'épaule au poignet, bras pendant"},
    {"Round the fullest part of the upper arm", "Autour de la partie la plus forte du bras"},
    {"Round the wrist", "Autour du poignet"},
    {"The bone at the base of the neck down to the waist", "De l'os à la base du cou jusqu'à la taille"},
    {"Crotch to the floor, or to where the trousers should end", "De l'entrejambe au sol, ou jusqu'à l'endroit où le pantalon doit s'arrêter"},
    {"Sitting on a hard chair: waist down to the seat, at the side", "Assis sur une chaise dure: de la taille jusqu'au siège, sur le côté"},
    {"Waist to knee, down the side", "De la taille au genou, le long du côté"},
    {"Round the forehead and the back of the head", "Autour du front et de l'arrière de la tête"},
    {"Round the knuckles, thumb out", "Autour des articulations des doigts, pouce exclu"},
    {"Wrist crease to the tip of the middle finger", "Du pli du poignet au bout du majeur"},
    {"New garment at your sizes", "Nouveau vêtement à vos mesures"},
    {"Trousers", "Pantalon"},
    {"Straight skirt", "Jupe droite"},
    {"A-line skirt", "Jupe trapèze"},
    {"Hoodie", "Sweat à capuche"},
    {"Dress", "Robe"},
    {"Cloak", "Cape"},
    {"Gloves", "Gants"},
    {"Add beside the pattern", "Ajouter à côté du patron"},
    {"Keep the pattern and add the new garment next to it (an outfit)", "Conservez le patron et ajoutez le nouveau vêtement à côté (une tenue)"},
    {"Size chart (mm)", "Tableau des tailles (mm)"},
    {"Default sizes", "Tailles par défaut"},
    {"Print at home, at real size", "Imprimer chez soi, à taille réelle"},
    {"A4", "A4"},
    {"Letter", "Letter"},
    {"Landscape", "Paysage"},
    {"%d pages", "%d pages"},
    {"Print at 100% (no fit to page), then measure the 50 mm square on page A1.", "Imprimez à 100% (sans ajustement à la page), puis mesurez le carré de 50 mm sur la page A1."},
    {"T-Shirt", "T-shirt"},
    {"The panel's name.", "Le nom du panneau."},
    {"Thickness of the Part the garment becomes (0: a single surface).", "Épaisseur de la Pièce que devient le vêtement (0: une seule surface)."},
    {"Undo the last pattern edit (Ctrl+Z over the window).", "Annulez la dernière modification du patron (Ctrl+Z sur la fenêtre)."},
    {"Unsew", "Découdre"},
    {"Updates", "Mises à jour"},
    {"Vector Displacement", "Déplacement vectoriel"},
    {"Visibility", "Visibilité"},
    {"Forge Spheres", "Forge Spheres"},
    {"Edit recipe", "Modifier la recette"},

    // --- Palette paths in the Ctrl-help box ("Tool > Geometry") ---
    {"Bottom shelf", "Étagère du bas"},
    {"Left shelf", "Étagère de gauche"},
    {"Right shelf", "Étagère de droite"},
    {"Top shelf", "Étagère du haut"},
    {"Title", "Titre"},
    {"Layout", "Disposition"},
    {"Dynamic topology", "Topologie dynamique"},
    {"Camera", "Caméra"},
    {"Import / Export", "Importer / Exporter"},
    {"From an image", "À partir d'une image"},
    {"From Image", "Depuis une image"},
    {"Voxel Remesh", "Remaillage voxel"},
    {"Quick Remesh", "Remaillage rapide"},
    {"Game Ready", "Prêt pour le jeu"},
    {"Navigation", "Navigation"},

    // --- Title bar, status line, search ---
    {"Untitled", "Sans titre"},
    {"Project", "Projet"},
    {"Search", "Rechercher"},
    {"Minimize", "Réduire"},
    {"Menus", "Menus"},
    {"More menus", "Plus de menus"},
    {"The menus that don't fit in the window's width.", "Les menus qui ne rentrent pas dans la largeur de la fenêtre."},
    {"Snapshots", "Instantanés"},
    {"Save Snapshot", "Enregistrer un instantané"},
    {"Base", "Base"},
    {"   Splats ", "   Splats "},
    {"Verts %s   Tris %s   Part %s (%d/%d)   Layer %s%s%s", "Sommets %s   Tris %s   Pièce %s (%d/%d)   Calque %s%s%s"},
    {"Customize: Ctrl+Alt+drag to move or remove items", "Personnaliser: Ctrl+Alt+glisser pour déplacer ou supprimer des éléments"},
    {"Customize off", "Personnalisation désactivée"},
    {"Standard layout and shortcuts restored", "Disposition standard et raccourcis restaurés"},
    {"Parts of this file were damaged and were repaired: some points may be back on the base shape. Keep a copy of the file before you save.",
     "Des parties de ce fichier étaient endommagées et ont été réparées : certains points sont peut-être revenus sur la forme de base. Gardez une copie du fichier avant d'enregistrer."},
    {"Saved layout restored", "Disposition enregistrée restaurée"},
    {"No saved layout yet - Save Layout first", "Pas encore de disposition enregistrée - Enregistrez d'abord la disposition"},
    {"Layout saved", "Disposition enregistrée"},
    {"Preferences saved (they also save themselves)", "Préférences enregistrées (elles s'enregistrent aussi d'elles-mêmes)"},
    {"Saved", "Enregistré"},
    {"Background: Flat Colour", "Arrière-plan: Couleur unie"},
    {"Background: Gradient", "Arrière-plan: Dégradé"},

    // --- Command palette ---
    {"Recently used", "Récemment utilisé"},
    {"  No matching commands", "  Aucune commande correspondante"},
    {" result", " résultat"},
    {" results", " résultats"},
    {"select", "sélectionner"},
    {"run", "exécuter"},
    {"edit in console", "modifier dans la console"},
    {"close", "fermer"},

    // --- Ctrl-help box ---
    {"No UVs yet: pick a method and Unwrap (or mark seams first)", "Pas encore d'UV: choisissez une méthode et Dépliez (ou marquez d'abord les coutures)"},
    {"No mesh", "Aucun maillage"},
    {"No description yet.", "Pas encore de description."},
    {"Not available right now.", "Non disponible actuellement."},
    {"Learn more: %s", "En savoir plus: %s"},
    {"Back to the palette bar", "Retour à la barre de palettes"},
    {"Move to the tray", "Déplacer vers le panneau"},
    {"Take this palette out of the tray.", "Retirer cette palette du panneau."},
    {"Bevel",
     "Biseau"},
    {"Keep this palette in the right tray (Shift+click: left tray), or drag the icon onto a tray.",
     "Conserver cette palette dans le panneau droit (Shift+clic: panneau gauche), ou faites glisser "
     "l'icône sur un panneau."},
    {"Click to open or close. Opening one closes the others (Shift+click keeps them open; Preferences > Interface).",
     "Cliquez pour ouvrir ou fermer. En ouvrir un ferme les autres (Shift+clic les maintient ouverts; "
     "Préférences > Interface)."},
    {"Click to save the project. * means it has unsaved changes.",
     "Cliquez pour enregistrer le projet. * signifie qu'il comporte des modifications non enregistrées."},
    {"Find any command, brush or material by name and run it.",
     "Recherchez une commande, un pinceau ou un matériau par son nom et exécutez-la."},
    {"Minimize the SculptForge window.", "Réduire la fenêtre SculptForge."},
    {"Left tray", "Panneau gauche"},
    {"Right tray", "Panneau droit"},
    {"Shortcut for", "Raccourci pour"},

    // --- Shelves ---
    {"Add a brush", "Ajouter un pinceau"},
    {"Limit width",
     "Limiter la largeur"},
    {"New face group",
     "Nouveau groupe de faces"},
    {"Profile",
     "Profil"},
    {"Put another brush (built-in or one of yours) on this shelf.",
     "Placez un autre pinceau (intégré ou personnalisé) sur cette étagère."},
    {"One of your custom brushes.", "Un de vos pinceaux personnalisés."},
    {"Remove from shelf", "Retirer de l'étagère"},
    {"Tile size", "Taille des vignettes"},
    {"Small", "Petit"},
    {"Medium", "Moyen"},
    {"Coarse", "Grossier"},
    {"Fine", "Fin"},
    {"Very fine", "Très fin"},
    {"Show panel",
     "Afficher le panneau"},
    {"Hide panel",
     "Masquer le panneau"},
    {"Brings this panel back: click it, or drag it toward the middle of the model.",
     "Ramène ce panneau : cliquez dessus ou faites-le glisser vers le milieu du modèle."},
    {"Folds this panel away to give the model more room. A Show panel button stays on the edge to bring it back.",
     "Replie ce panneau pour laisser plus de place au modèle. Un bouton Afficher le panneau reste au bord pour le ramener."},
    {"Show tools",
     "Afficher les outils"},
    {"Show Tool panel",
     "Afficher le panneau Outil"},
    {"Brings the Tool panel back: click it, or drag it toward the middle of the model.",
     "Ramène le panneau Outil : cliquez dessus ou faites-le glisser vers le milieu du modèle."},
    {"Large", "Grand"},
    {"Segments",
     "Segments"},
    {"The active brush. Click for the brush picker; the bottom shelf holds favourites.",
     "Le pinceau actif. Cliquez pour le sélecteur de pinceau; l'étagère du bas contient les favoris."},
    {"How dabs follow the cursor: Dots, Drag Stamp, Slide Stamp, Spray or Lazy Stroke. Click to choose.",
     "Comment les touches suivent le curseur: Dots, Drag Stamp, Slide Stamp, Spray ou Lazy Stroke. "
     "Cliquez pour choisir."},
    {"The VDM brush's vector displacement map. Click to pick another.",
     "La carte de déplacement vectoriel du pinceau VDM. Cliquez pour en choisir une autre."},
    {"The brush's stamp shape (white = full effect). Click for the alpha picker.",
     "La forme de tampon du pinceau (blanc = effet maximal). Cliquez pour le sélecteur d'alpha."},
    {"How the model is shaded in the view. Click for the material picker.",
     "Comment le modèle est ombré dans la vue. Cliquez pour le sélecteur de matériau."},
    {"Brush radius in screen pixels. [ and ] change it by 10%; Ctrl+click to type.",
     "Rayon du pinceau en pixels écran. [ et ] le modifient de 10%; Ctrl+clic pour saisir."},
    {"Brush radius in screen pixels. [ and ] change it by 10%.",
     "Rayon du pinceau en pixels écran. [ et ] le modifient de 10%."},
    {"ActiveTris / TotalTris", "ActiveTris / TotalTris"},
    {"Move", "Déplacer"},
    {"Zoom", "Zoom"},
    {"Rotate", "Rotation"},
    {"Scale", "Échelle"},

    // --- Draw and the top shelf ---
    {"Size", "Taille"},
    {"Intensity", "Intensité"},
    {"Smooth Intensity", "Intensité de lissage"},
    {"Blend", "Fusion"},
    {"How painted colour mixes with the colour already there, with the paint layers' maths (Multiply, Screen, Overlay, ...); Erase paints back to white. Each brush keeps its own.",
     "Comment la couleur peinte se mélange à la couleur déjà présente, avec les mêmes calculs que les calques de peinture (Multiply, Screen, Overlay, ...) ; Erase repeint en blanc. Chaque pinceau garde le sien."},
    {"Colour intensity", "Intensité de couleur"},
    {"Focal Length", "Distance focale"},
    {"Detail", "Détail"},
    {"Sculpt", "Sculpture"},
    {"Paint", "Peinture"},
    {"Dynamic", "Dynamique"},
    {"Constant detail", "Détail constant"},
    {"Axes", "Axes"},
    {"No pen detected", "Aucun stylet détecté"},
    {"Pen pressure", "Pression du stylet"},
    {"Pressure > Size", "Pression > Taille"},
    {"Pressure > Strength", "Pression > Force"},
    {"Front faces only", "Faces avant uniquement"},
    {"Shift smooths the colour; Sculpt mode smooths the shape", "Shift lisse la couleur; le mode Sculpt lisse la forme"},
    {"Front faces only is ON", "Faces avant uniquement est activé"},
    {"Turn off", "Désactiver"},
    {"Brushes skip surfaces that face away from you: the hidden inside of a thin or Extract-made Part, and its far side. Smooth cannot reach spikes there. Untick Front faces only below to reach them.",
     "Les pinceaux ignorent les surfaces orientées à l'opposé: l'intérieur masqué d'une Pièce fine ou "
     "créée par Extract, et sa face arrière. Smooth ne peut pas y atteindre les pointes. Décochez "
     "Faces avant uniquement ci-dessous pour les atteindre."},
    {"Ctrl+Shift+drag a Cut shape", "Ctrl+Shift+faites glisser une forme de découpe"},
    {"Depth %.2f", "Profondeur %.2f"},
    {"Copy the active Part (%s)", "Copier la Pièce active (%s)"},
    {"Lasso Mask, Rectangle Mask and Circle Mask mask only what faces you: the far side and folds turned away stay as they are.", "Lasso Mask, Rectangle Mask et Circle Mask ne masquent que ce qui vous fait face: la face "
     "arrière et les plis orientés à l'opposé restent inchangés."},
    {"The Mask Pen masks only what faces you: the far side of a thin part stays as it is. Untick it to paint through.", "Le Mask Pen ne masque que ce qui vous fait face: la face arrière d'une partie fine reste telle quelle. Décochez pour peindre à travers."},
    {"How deep Cut In goes, or how far Cut Add stands out, as a share of the Part's size.",
     "Profondeur de pénétration de Cut In ou dépassement de Cut Add, en proportion de la taille de la "
     "Pièce."},
    {"Added to the top shelf", "Ajouté à la barre supérieure"},
    {"Added to the left shelf", "Ajouté à la barre de gauche"},
    {"Added to the right shelf", "Ajouté à la barre de droite"},
    {"Added to the bottom shelf", "Ajouté à la barre inférieure"},
    {"Added to the right shelf, under its View button", "Ajouté à la barre de droite, sous son bouton Vue"},
    {"Added to the top shelf, under its Options button", "Ajouté à la barre supérieure, sous son bouton Options"},
    {"Added to the top shelf, under its More button", "Ajouté à la barre supérieure, sous son bouton Plus"},
    {"In this layout it is on the Stroke Dock: More has a star that puts it on the bar", "Dans cette disposition, il se trouve dans le Dock de trait : Plus dispose d'une étoile pour le placer sur la barre"},
    {"Added to the shelf: it shows when it applies", "Ajouté à la barre : il s'affiche lorsqu'il s'applique"},
    {"Added to the shelf, which this layout does not show", "Ajouté à la barre, que cette disposition n'affiche pas"},
    {"Invert (Ctrl)", "Inverser (Ctrl)"},
    {"Brushes subtract instead of add. Holding Ctrl flips it for one stroke.", "Les pinceaux soustraient au lieu d'ajouter. Maintenir Ctrl inverse l'effet le temps d'un trait."},
    {"Brushes add to the surface. Hold Ctrl to subtract for one stroke.", "Les pinceaux ajoutent à la surface. Maintenez Ctrl pour soustraire le temps d'un trait."},
    {"Brushes subtract from the surface. Hold Ctrl to add for one stroke.", "Les pinceaux soustraient de la surface. Maintenez Ctrl pour ajouter le temps d'un trait."},
    {"Shift+click: hold Shift to use it instead of Smooth.", "Shift+clic : maintenez Shift pour l'utiliser à la place de Smooth."},
    {"Added to the bottom shelf: it shows when the Tool panel is folded", "Ajouté à la barre inférieure : s'affiche lorsque le panneau Outils est replié"},
    {"Invert (Alt)", "Inverser (Alt)"},
    {"Invert", "Inverser"},
    {"Smooth keeps volume", "Lisser conserve le volume"},
    {"Smooth face group borders only", "Lisser seulement les bordures"},
    {"Symmetry X", "Symétrie X"},
    {"Local", "Local"},
    {"X axis", "Axe X"},
    {"Y axis", "Axe Y"},
    {"Z axis", "Axe Z"},
    {"Radial Copies %d", "Copies radiales %d"},
    {"Timeline position", "Position de la timeline"},
    {"Top of viewport", "Haut de la vue"},
    {"How strongly painting colours the surface (1-100); Ctrl+click to type.",
     "Intensité avec laquelle la peinture colore la surface (1-100); Ctrl+clic pour saisir."},
    {"This Part has subdivision levels, so strokes don't remesh it. Freeze Levels keeps the level shown as one plain "
     "mesh (Ctrl+Z brings the levels back).",
     "Cette Pièce possède des niveaux de subdivision, les traits ne la remaillent donc pas. Freeze "
     "Levels conserve le niveau affiché sous forme d'un maillage simple (Ctrl+Z rétablit les niveaux)."},

    // --- Edit, File, Help ---
    {"Undo", "Annuler"},
    {"Redo", "Rétablir"},
    {"Paste", "Coller"},
    {"Paste brush", "Coller le pinceau"},
    {"New Sphere", "Nouvelle sphère"},
    {"New Plane", "Nouveau plan"},
    {"New Forge Sphere", "Nouvelle Forge Sphere"},
    {"Open", "Ouvrir"},
    {"Open Recent", "Ouvrir récents"},
    {"Save", "Enreg."},
    {"Save As", "Enregistrer sous"},
    {"Import", "Importer"},
    {"Export OBJ", "Exporter OBJ"},
    {"Export STL", "Exporter STL"},
    {"Export GLB", "Exporter GLB"},
    {"Export LOD Chain", "Exporter la chaîne de LOD"},
    {"Export USD / USDZ", "Exporter USD / USDZ"},
    {"Export FBX for Unreal", "Exporter FBX pour Unreal"},
    {"Export FBX",
     "Exporter FBX"},
    {"Export EXR", "Exporter EXR"},
    {"Export Maps", "Exporter les cartes"},
    {"Export Texture", "Exporter la texture"},
    {"Export Displacement", "Exporter le déplacement"},
    {"Export timelapse", "Exporter le timelapse"},
    {"Send to Unreal", "Envoyer vers Unreal"},
    {"Send to Blender", "Envoyer vers Blender"},
    {"Receive from Blender", "Recevoir depuis Blender"},
    {"Save Splats", "Enregistrer les Splats"},
    {"Capture from phone", "Capturer depuis le téléphone"},
    {"Quit", "Quitter"},
    {"Controls", "Commandes"},
    {"User Guide", "Guide de l'utilisateur"},
    {"What's New", "Nouveautés"},
    {"Check for updates", "Rechercher des mises à jour"},
    {"Command palette", "Palette de commandes"},
    {"Website & documentation", "Site web & documentation"},
    {"Join the Discord", "Rejoindre le Discord"},
    {"Join the community on Discord", "Rejoindre la communauté sur Discord"},
    {"Report a problem", "Signaler un problème"},
    {"Copy log to clipboard", "Copier le journal dans le presse-papiers"},
    {"Open log folder", "Ouvrir le dossier des journaux"},
    {"Record a performance trace", "Enregistrer une trace de performance"},
    {"Fixes & suggestions", "Correctifs & suggestions"},
    {"Benchmark (proof mode)", "Benchmark (mode preuve)"},
    {"Support SculptForge", "Soutenir SculptForge"},
    {"About SculptForge", "À propos de SculptForge"},
    {"Welcome", "Bienvenue"},

    // --- Generate ---
    {"Generate 3D", "Générer en 3D"},
    {"Choose image", "Choisir une image"},
    {"Change image", "Changer d'image"},
    {"Relief", "Relief"},
    {"Inflate", "Inflate"},
    {"Stamp", "Stamp"},
    {"AI Brush", "Pinceau IA"},
    {"Image or text to a sculptable 3D model: Hugging Face (free), fal.ai, Meshy, your ComfyUI server, your own "
     "command, or an offline blockout.",
     "Image ou texte vers un modèle 3D sculptable: Hugging Face (gratuit), fal.ai, Meshy, votre "
     "serveur ComfyUI, votre propre commande ou un blockout hors ligne."},

    // --- Render, Display, Material ---
    {"Wireframe", "Fil de fer"},
    {"Show Mesh", "Afficher le maillage"},
    {"Show Vertex Paint", "Afficher la peinture de sommets"},
    {"Show Mask", "Afficher le masque"},
    {"Show Face Groups", "Afficher les groupes de faces"},
    {"Show Splats", "Afficher les Splats"},
    {"Show mesh", "Afficher le maillage"},
    {"Show mask", "Afficher le masque"},
    {"Faces", "Faces"},
    {"Touching", "Au contact"},
    {"Centre inside", "Centre dedans"},
    {"Touching: the rectangle, lasso or circle takes every face it touches, even a corner of one.\nCentre inside: only faces whose centre is inside it (dense meshes look alike either way).",
     "Au contact : le rectangle, le lasso ou le cercle prend chaque face qu'il touche, même par un seul coin.\nCentre dedans : seulement les faces dont le centre est à l'intérieur (sur un maillage dense, presque pareil)."},
    {"Show face groups", "Afficher les groupes de faces"},
    {"Not shown with this device's graphics (OpenGL ES 3.0) yet.",
     "Pas encore affiché avec les graphismes de cet appareil (OpenGL ES 3.0)."},
    {"Face group colours and textures are not shown with this device's graphics (OpenGL ES 3.0) yet.",
     "Les couleurs des groupes de faces et les textures ne sont pas encore affichées avec les graphismes de cet appareil (OpenGL ES 3.0)."},
    {"Show vertex paint", "Afficher la peinture de sommets"},
    {"Colour tints the material", "La couleur teinte le matériau"},
    {"Show texture", "Afficher la texture"},
    {"Show UVs", "Afficher les UV"},
    {"Mask", "Masque"},
    {"Groups", "Groupes"},
    {"Material colour", "Couleur du matériau"},
    {"Colour of the Studio material (the clay colour).", "Couleur du matériau Studio (la couleur de l'argile)."},
    {"Frame model", "Cadrer le modèle"},
    {"Frame Part", "Cadrer la Pièce"},
    {"Reset view", "Réinitialiser la vue"},
    {"Wheel zooms toward the pointer", "La molette zoome vers le pointeur"},
    {"Orbit around the pointer", "Orbiter autour du pointeur"},
    {"A rotation that starts over the model turns the view about the point under the pointer, and later zooms work at that depth. Started over the background, it turns about the middle of the view while that is on the model; when it is on empty space, it turns about where you last sculpted (if that is in view) or the middle of the model, so the model stays put. In every key style.",
     "Une rotation qui commence sur le modèle fait pivoter la vue autour du point sous le pointeur, "
     "et les zooms ultérieurs s'effectuent à cette profondeur. Commencée sur l'arrière-plan, elle "
     "pivote autour du centre de la vue tant que celui-ci est sur le modèle; lorsqu'il est dans le "
     "vide, elle pivote autour du dernier endroit sculpté (s'il est visible) ou du centre du modèle, "
     "pour que le modèle reste en place. Dans tous les styles de touches."},
    {"Frame last stroke", "Cadrer le dernier trait"},
    {"Move in on where you last sculpted (no key by default: bind one in Preferences > Hotkeys). The view keeps its angle; Frame fits the whole model.",
     "Rapprochez la vue du dernier endroit sculpté (aucune touche par défaut: attribuez-en une dans "
     "Préférences > Hotkeys). La vue conserve son angle; Cadrer ajuste tout le modèle."},
    {"Mouse orbit speed", "Vitesse d'orbite de la souris"},
    {"How far the view turns for each pixel a mouse or trackpad rotation drag moves, in every key style. 1x is the usual turn; lower it if the view spins too fast. The pen has its own View speed in Preferences > Tablet.", "Amplitude de rotation de la vue pour chaque pixel déplacé à la souris ou au pavé tactile, dans "
     "tous les styles de touches. 1x est la rotation habituelle; réduisez-la si la vue tourne trop "
     "vite. Le stylet a sa propre Vitesse de vue dans Préférences > Tablet."},
    {"Fullscreen", "Plein écran"},
    {"Gradient", "Dégradé"},
    {"Flat Colour", "Couleur unie"},
    {"Background colour", "Couleur d'arrière-plan"},
    {"Flat", "Plat"},
    {"Load Lit Sphere", "Charger une Lit Sphere"},
    {"Material picker", "Sélecteur de matériau"},
    {"Material swatches", "Échantillons de matériau"},
    {"Tick a channel to paint more than colour", "Cochez un canal pour peindre plus que la couleur"},
    {"Set the brush's colour, roughness and metallic at once, and make it paint those channels (adding roughness and metallic to the texture if it lacks them).", "Définissez la couleur, la rugosité et le métallique du pinceau en une fois, et faites-lui "
     "peindre ces canaux (en ajoutant la rugosité et le métallique à la texture si elle en manque)."},
    {"The greyed channels are not on the texture yet: tick one to add it and paint it. Tool > Texture Image > Material Channels lists them too, and is where a channel is taken off again.", "Les canaux grisés ne sont pas encore sur la texture: cochez-en un pour l'ajouter et le peindre. "
     "Outil > Texture Image > Material Channels les liste également, et permet de retirer un canal."},

    // --- Script ---
    {"Console", "Console"},
    {"Run script file", "Exécuter le fichier de script"},
    {"Copy session as script", "Copier la session sous forme de script"},
    {"Clear console", "Effacer la console"},
    {"Close the console", "Fermer la console"},
    {"Every action is a script command: run them with --script \"subdivide; remesh resolution=200\" or the "
     "sculptforge-cli tool.",
     "Chaque action est une commande de script: exécutez-les avec --script \"subdivide; remesh "
     "resolution=200\" ou l'outil sculptforge-cli."},

    // --- Stroke ---
    {"Continuous", "Continu"},
    {"Stroke picker", "Sélecteur de trait"},
    {"Lazy radius", "Rayon Lazy"},

    // --- Tool: header, Parts ---
    {"tris", "tris"},
    {"Append", "Ajouter"},
    {"Append as Part", "Ajouter comme Pièce"},
    {"Add a new Part beside the model", "Ajouter une nouvelle Pièce à côté du modèle"},
    {"Insert on the model", "Insérer sur le modèle"},
    {"Duplicate", "Dupliquer"},
    {"Rename", "Renommer"},
    {"Delete", "Supprimer"},
    {"Move up", "Monter"},
    {"Move down", "Descendre"},
    {"Drag between rows to move it, onto a folder to put it inside", "Glissez entre deux lignes pour déplacer, sur un dossier pour le ranger dedans"},
    {"Move %s above %s", "Placer %s au-dessus de %s"},
    {"Move %s below %s", "Placer %s sous %s"},
    {"Move %s into %s", "Placer %s dans %s"},
    {"Move up the list", "Monter dans la liste"},
    {"Move down the list", "Descendre dans la liste"},
    {"Merge down", "Fusion vers le bas"},
    {"Merge the active Part with the one below it", "Fusionner la Pièce active avec celle du dessous"},
    {"Merge visible", "Fusionner visibles"},
    {"Skeleton", "Squelette"},
    {"Pose joints", "Poser articulations"},
    {"Show joints", "Voir articulations"},
    {"Symmetry follows bind pose", "La symétrie suit la pose de liaison"},
    {"While the Part is posed, a mirrored stroke lands where the other side is in the bind pose (the other arm, the other side of a leaning chest), not across the world plane", "Lorsque la Pièce est en pose, un trait en miroir s'applique là où se trouve l'autre côté dans la pose de liaison (l'autre bras, l'autre côté d'un torse penché), et non de l'autre côté du plan du monde"},
    {"Reset pose", "Réinitialiser pose"},
    {"Rest pose", "Pose de repos"},
    {"Save pose...", "Enregistrer pose..."},
    {"Load pose...", "Charger pose..."},
    {"Apply as Part", "Appliquer en Pièce"},
    {"Remove skeleton", "Retirer squelette"},
    {"Click a joint in the view and turn it with the gizmo's rings; X symmetry turns the other side too", "Cliquez sur une articulation dans la vue et tournez-la avec les anneaux du gizmo ; la symétrie X tourne aussi l'autre côté"},
    {"Back to the bind pose the mesh was made in", "Revient à la pose de liaison dans laquelle le maillage a été créé"},
    {"The rest pose the file gives the skeleton", "La pose de repos donnée au squelette par le fichier"},
    {"A copy of the posed Part as a new Part; this one keeps its skeleton and pose", "Une copie de la Pièce en pose comme nouvelle Pièce ; celle-ci conserve son squelette et sa pose"},
    {"Take the skeleton off; the mesh stays as posed", "Retire le squelette ; le maillage conserve sa pose"},
    {"The skeleton's weights fit another version of this mesh (before a remesh or at another level).", "Les poids du squelette correspondent à une autre version de ce maillage (avant un remaillage ou à un autre niveau)."},
    {"Pose all Parts", "Poser toutes les Pièces"},
    {"A-pose", "Pose en A"},
    {"Drag a joint to turn it about the joint it grows from: everything growing from it comes along and keeps its shape, and every link keeps its length. Shift+drag twists it about its link. Drag the root to move the whole figure (Shift: turn it). Symmetry poses the left and right twin together.", "Faites glisser une articulation pour la faire pivoter autour de son articulation parente: tout ce qui en part suit et garde sa forme, et chaque segment garde sa longueur. Shift+glisser la fait pivoter sur son axe. Faites glisser la racine pour déplacer toute la figure (Shift: la faire tourner). La symétrie pose ensemble les parties jumelles gauche et droite."},
    {"Fist", "Poing"},
    {"Insert a posable adult figure, 7.5 heads tall, between the male and female builds. Drag its joints in Pose mode, pick a starter pose, then Make Mesh to sculpt it.", "Insère une figure adulte articulée de 7.5 têtes de haut, entre les morphologies masculine et féminine. Faites glisser ses articulations en mode Pose, choisissez une pose de départ, puis utilisez Make Mesh pour la sculpter."},
    {"Insert a posable adult man, 7.75 heads tall, with broad shoulders and narrow hips.", "Insère un homme adulte articulé de 7.75 têtes de haut, aux épaules larges et aux hanches étroites."},
    {"Insert a posable adult woman, 7.25 heads tall, with wider hips and a narrower waist.", "Insère une femme adulte articulée de 7.25 têtes de haut, aux hanches plus larges et à la taille plus fine."},
    {"Insert a posable four-legged animal: spine, neck, head, ears, a three-joint tail and four legs down to the paws.", "Insère un animal quadrupède articulé: colonne vertébrale, cou, tête, oreilles, queue à trois articulations et quatre membres jusqu'aux pattes."},
    {"Insert a posable head on its neck: skull, brow, a jaw that opens, chin, nose and ears.", "Insérer une tête articulée sur son cou : crâne, arcade sourcilière, une mâchoire qui s'ouvre, menton, nez et oreilles."},
    {"Insert a posable perching bird with folded wings, a tail and three toes forward and one back.", "Insère un oiseau perché articulé avec des ailes repliées, une queue et trois doigts vers l'avant et un vers l'arrière."},
    {"Insert a posable right hand: a wrist, a palm and three joints per finger and thumb (poses: Open, Fist, Point).", "Insère une main droite articulée: un poignet, une paume et trois articulations par doigt et pour le pouce (poses: Ouverte, Poing, Pointer)."},
    {"Joint", "Articulation"},
    {"Mannequin: Adult Body (Female)", "Mannequin: Corps adulte (femme)"},
    {"Mannequin: Adult Body (Male)", "Mannequin: Corps adulte (homme)"},
    {"Mannequin: Adult Body (Neutral)", "Mannequin: Corps adulte (neutre)"},
    {"Mannequin: Bird", "Mannequin: Oiseau"},
    {"Mannequin: Four-legged Animal", "Mannequin: Animal quadrupède"},
    {"Mannequin: Hand", "Mannequin: Main"},
    {"Mannequin: Head", "Mannequin: Tête"},
    {"Mannequins...", "Mannequins..."},
    {"No poses yet: Save Pose adds one.", "Aucune pose pour l'instant: Sauver pose en ajoute une."},
    {"Point", "Pointer"},
    {"Pose", "Pose"},
    {"Pose list", "Liste des poses"},
    {"Pose mode turns any sphere about its parent. Mannequins also have named joints and poses.", "Le mode Pose fait pivoter toute sphère autour de son parent. Les mannequins ont aussi des articulations nommées et des poses."},
    {"Pose name", "Nom de la pose"},
    {"Put the figure in the pose picked beside it, as one undo step.", "Place la figure dans la pose choisie à côté, en une seule étape d'annulation."},
    {"Ready-made posable figures (adult bodies, a hand, a head, a four-legged animal, a bird) in the Library: double-click one to add it as a Forge Sphere Part, pose it, then Make Mesh.", "Figures articulées prêtes à l'emploi (corps adultes, une main, une tête, un animal quadrupède, un oiseau) dans Library: double-cliquez sur l'une d'elles pour l'ajouter comme partie Forge Sphere, posez-la, puis utilisez Make Mesh."},
    {"Save Pose", "Sauver pose"},
    {"Save the figure's pose under the name beside it, in the library's Poses folder. It shows in the pose list for this and every figure of the same kind.", "Enregistre la pose de la figure sous le nom indiqué à côté, dans le dossier Poses de Library. Elle apparaît dans la liste des poses pour cette figure et toutes celles du même type."},
    {"Sitting", "Assis"},
    {"Standing", "Debout"},
    {"T-pose", "Pose en T"},
    {"The starter poses for this figure, then the poses saved in the library's Poses folder. Apply turns every joint the pose names; link lengths stay, so a pose fits every figure of its kind.", "Les poses de départ de cette figure, puis celles enregistrées dans le dossier Poses de Library. Appliquer fait pivoter chaque articulation nommée par la pose; les longueurs de segment restent identiques, donc une pose convient à toute figure de même type."},
    {"Walking", "Marche"},
    {"Apply Pose", "Appliquer la pose"},
    {"Cancel Pose", "Annuler la pose"},
    {"Keep posing", "Continuer la pose"},
    {"Drop the pose and show the Parts as they were. Ctrl+Z brings the pose back", "Abandonner la pose et montrer les Pièces comme avant. Ctrl+Z rétablit la pose"},
    {"Pose Mesh: up to %s triangles", "Pose Mesh : jusqu'à %s triangles"},
    {"Pose Mesh size", "Taille du Pose Mesh"},
    {"The most triangles the Pose Mesh uses: fewer is lighter to pose, more keeps small Parts' detail. Parts smaller than their share keep their own.", "Le maximum de triangles du Pose Mesh : moins, c'est plus léger à poser ; plus, cela garde le détail des petites Pièces. Une Pièce plus petite que sa part garde ses propres triangles."},
    {"Give every Part the Pose Mesh's moves at full resolution, as one undo step", "Appliquer à chaque Pièce les mouvements du Pose Mesh à pleine résolution, en une seule étape "
     "d'annulation"},
    {"Give every Part the Pose Mesh's moves at full resolution, as one undo step, and remove the Pose Mesh.", "Appliquer à chaque Pièce les mouvements du Pose Mesh à pleine résolution, en une seule étape "
     "d'annulation, et supprimer le Pose Mesh."},
    {"Merge the visible Parts into one light Pose Mesh and pose it with the Gizmo and masks; Apply Pose gives every Part the pose at full resolution.", "Fusionner les Pièces visibles en un Pose Mesh léger et le poser avec le Gizmo et des masques; "
     "Appliquer la pose donne à chaque Pièce la pose à pleine résolution."},
    {"Pose the visible Parts together on one light Pose Mesh with the Gizmo and masks, then Apply Pose", "Poser les Pièces visibles ensemble sur un Pose Mesh léger avec le Gizmo et des masques, puis "
     "Appliquer la pose"},
    {"Remove the Pose Mesh and show the Parts again; nothing changes.", "Supprimer le Pose Mesh et réafficher les Pièces; rien ne change."},
    {"Split parts", "Séparer les pièces"},
    {"Split groups", "Séparer les groupes"},
    {"One Part per disconnected piece. This can't be undone.", "Une Pièce par élément déconnecté. Action non annulable."},
    {"One Part per face group. This can't be undone.", "Une Pièce par groupe de faces. Action non annulable."},
    {"Alt+click a Part to select it", "Alt+clic sur une Pièce pour la sélectionner"},
    {"Arrows outside", "Flèches à l'extérieur"},
    {"All mode: the move arrows' heads stand outside the rings, at the end of each axis, instead of inside them (off by default). Grabbing follows what is drawn.",
     "Mode Tout : les pointes des flèches de déplacement se placent à l'extérieur des anneaux, au bout de chaque axe, au lieu de l'intérieur (désactivé par défaut). On saisit ce qui est dessiné."},
    {"All Parts", "Toutes les Pièces"},
    {"Exit Solo", "Quitter Solo"},
    {"Solo", "Solo"},
    {"Sphere", "Sphère"},
    {"Cube", "Cube"},
    {"Plane", "Plan"},
    {"From file", "Depuis un fichier"},
    {"Active Part's copy", "Copie de la Pièce active"},
    {"Insert set from file...", "Insérer le jeu depuis un fichier..."},
    {"Insert set from folder...", "Insérer le jeu depuis un dossier..."},
    {"Insert", "Insérer"},
    {"Insert set...", "Insérer un ensemble..."},
    {"Eyes", "Yeux"},
    {"Ears and fins", "Oreilles et nageoires"},
    {"Hard-surface bits", "Pièces hard-surface"},
    {"Original eyes to build on: round, slit, lidded, bulging and compound eyes and an eye on a stalk", "Yeux originaux comme base : yeux ronds, à pupille fendue, à paupières, globuleux, composés et un oeil sur tige"},
    {"Original ears and fins to build on: pointed, round, cat and bat ears, a frill and a dorsal fin", "Oreilles et nageoires originales comme base : oreilles pointues, rondes, de chat et de chauve-souris, une collerette et une nageoire dorsale"},
    {"Original hard-surface parts to kitbash with: hex bolt, rivet, gear, pipe elbow, vent and piston", "Pièces hard-surface originales pour le kitbash : boulon hexagonal, rivet, engrenage, coude de tuyau, grille d'aération et piston"},
    {"Round eye", "Oeil rond"},
    {"Slit eye", "Oeil à fente"},
    {"Lidded eye", "Oeil à paupières"},
    {"Eye stalk", "Oeil sur tige"},
    {"Bulging eye", "Oeil globuleux"},
    {"Compound eye", "Oeil composé"},
    {"Pointed ear", "Oreille pointue"},
    {"Round ear", "Oreille ronde"},
    {"Cat ear", "Oreille de chat"},
    {"Bat ear", "Oreille de chauve-souris"},
    {"Frill", "Collerette"},
    {"Dorsal fin", "Nageoire dorsale"},
    {"Hex bolt", "Boulon hexagonal"},
    {"Rivet", "Rivet"},
    {"Pipe elbow", "Coude de tuyau"},
    {"Vent", "Grille d'aération"},
    {"Piston", "Piston"},
    {"Symmetry is on, but this Part is off the mirror plane, so strokes won't mirror where you expect.", "La symétrie est activée, mais cette Pièce n'est pas sur le plan de symétrie, donc les traits ne se refléteront pas là où vous l'attendez."},
    {"A Part off the symmetry plane", "Une Pièce hors du plan de symétrie"},
    {"Creature bones", "Ossements de créature"},
    {"Skull", "Crâne"},
    {"Anvil", "Enclume"},
    {"Hide View Figure", "Masquer la figurine de vue"},
    {"Show View Figure", "Afficher la figurine de vue"},
    {"Planar head", "Tête à plans"},
    {"View Figure: a head of flat planes, made in SculptForge.", "Figurine de vue : une tête faite de plans plats, créée dans SculptForge."},
    {"View Figure: show the small head in the corner again.", "Figurine de vue : réaffiche la petite tête dans le coin."},
    {"Jaw", "Mâchoire"},
    {"Fang", "Croc"},
    {"Blade tooth", "Dent tranchante"},
    {"Swept horn", "Corne incurvée"},
    {"Spiral horn", "Corne en spirale"},
    {"Claw", "Griffe"},
    {"Vertebra", "Vertèbre"},
    {"Tail vertebrae", "Vertèbres caudales"},
    {"Rib", "Côte"},
    {"Limb bone", "Os de membre"},
    {"Wing bone", "Os d'aile"},
    {"Wing finger", "Doigt d'aile"},
    {"Original creature bones to build on: skull, jaw, teeth, horns, spine, ribs, limb and wing bones, claws and tail", "Os de créature originaux comme base de travail: crâne, mâchoire, dents, cornes, colonne "
     "vertébrale, côtes, os de membres et d'ailes, griffes et queue"},
    {"A model file with several objects: insert them one at a time", "Un fichier modèle contenant plusieurs objets: insérez-les un par un"},
    {"A folder of .obj, .ply or .glb files: insert them one at a time", "Un dossier de fichiers .obj, .ply ou .glb: insérez-les un par un"},
    {"Insert set", "Insérer le jeu"},
    {"[ / ] previous / next   Esc stops", "[ / ] précédent / suivant   Esc arrête"},
    {"Oldest undo step removed to free memory", "L'étape d'annulation la plus ancienne a été supprimée pour libérer de la mémoire"},
    {"Undo memory was full: the oldest steps were removed, and Ctrl+Z can't bring the last pose back any more", "La mémoire d'annulation était pleine : les étapes les plus anciennes ont été retirées et Ctrl+Z ne peut plus ramener la dernière pose"},
    {"Oldest %d undo steps removed to free memory", "Les %d étapes d'annulation les plus anciennes ont été supprimées pour libérer de la mémoire"},
    {"The last step alone is over the undo budget, so it is kept", "La dernière étape dépasse à elle seule le budget d'annulation, elle est donc conservée"},
    {"Not enough GPU memory to show every Part: hide some or step down a subdivision level.",
     "Mémoire GPU insuffisante pour afficher chaque Pièce: masquez-en certaines ou descendez d'un "
     "niveau de subdivision."},
    {"%s\n%zu vertices, %zu triangles%s%s%s%s\nClick to select, double-click to rename", "%s\n%zu sommets, %zu triangles%s%s%s%s\nCliquer pour sélectionner, double-cliquer pour renommer"},
    {"\nLinked: %d Parts share this mesh", "\nLié: %d Pièces partagent ce maillage"},
    {"Linked Duplicate", "Dupl. lié"},
    {"Make Unique", "Rendre unique"},
    {"A copy that shares the active Part's mesh, beside it: sculpt, paint or mask any of them and all change. Move each with the Gizmo; Make Unique gives one its own mesh again. Hundreds of copies cost about one mesh.",
     "Une copie partageant le maillage de la Pièce active, à côté d'elle: sculptez, peignez ou "
     "masquez l'une d'elles et toutes changent. Déplacez chacune avec le Gizmo; Make Unique redonne à "
     "l'une d'elles son propre maillage. Des centaines de copies coûtent environ un maillage."},
    {"Give the active linked Part its own copy of the mesh: it stays where it is and no longer changes with the others.",
     "Donner à la Pièce liée active sa propre copie du maillage: elle reste où elle est et ne change "
     "plus avec les autres."},
    {"Extract", "Extraire"},
    {"Accept", "Accepter"},
    {"Double", "Double"},
    {"Thickness %.3f", "Épaisseur %.3f"},
    {"Both Sides", "Des deux côtés"},
    {"Axis", "Axe"},
    {"The shape's axis: up (Y), or along X or Z", "L'axe de la forme: vers le haut (Y), ou le long de X ou Z"},
    {"Low-poly (Polygon mode)", "Low-poly (mode Polygone)"},
    {"Place at origin", "Placer à l'origine"},
    {"New Parts land with the centre of their box on the world origin (0, 0, 0), so symmetry works at once; off: beside the visible model, on +X.",
     "Les nouvelles Pièces se posent avec le centre de leur boîte sur l'origine du monde (0, 0, 0), la symétrie fonctionne donc tout de suite ; désactivé : à côté du modèle visible, sur +X."},
    {"Show hidden selection", "Afficher la sélection masquée"},
    {"Draw the selected points, edges and faces on the far side of the model too, dimmer than the visible ones.",
     "Dessiner également les points, arêtes et faces sélectionnés sur la face arrière du modèle, plus "
     "estompés que les éléments visibles."},
    {"New primitives come as a low-poly cage (12 segments, 1 ring, a 1-cell cube) for Polygon mode; off: the dense sculpting mesh. The settings stay editable below the list until you sculpt.", "Les nouvelles primitives apparaissent sous forme de cage low-poly (12 segments, 1 anneau, un "
     "cube d'une cellule) pour le mode Polygone; désactivé: le maillage dense de sculpture. Les "
     "réglages restent modifiables sous la liste jusqu'à ce que vous sculptiez."},
    {"Primitive", "Primitive"},
    {"This Part is still the primitive Append made: change its segments, rings, caps, radius or height here and it is built again (one undo step each). Sculpting, remeshing or editing its faces turns it into an ordinary mesh and the settings go; undo brings them back. Moving it whole with the Gizmo keeps them.", "Cette Pièce est toujours la primitive créée par Append: modifiez ses segments, anneaux, "
     "couvercles, son rayon ou sa hauteur ici et elle est reconstruite (une étape d'annulation "
     "chacune). Sculpter, remailler ou éditer ses faces la transforme en maillage ordinaire et les "
     "réglages disparaissent; annuler les rétablit. La déplacer entièrement avec le Gizmo les "
     "conserve."},
    {"Dense", "Dense"},
    {"The low-poly cage for Polygon mode", "La cage low-poly pour le mode Polygone"},
    {"The dense mesh for sculpting", "Le maillage dense pour la sculpture"},
    {"Segments %d", "Segments %d"},
    {"Cells %d", "Cellules %d"},
    {"Subdivisions %d", "Subdivisions %d"},
    {"Rings %d", "Anneaux %d"},
    {"Cap rings %d", "Anneaux de couvercle %d"},
    {"0: open ends; 1: a fan; more: rings of quads, then a fan", "0: extrémités ouvertes; 1: un éventail; plus: des anneaux de quads, puis un éventail"},
    {"Quad caps", "Couvercles en quads"},
    {"Caps as an all-quad grid with no pole (segments become a multiple of 4)", "Couvercles sous forme de grille entièrement en quads sans pôle (les segments deviennent un "
     "multiple de 4)"},
    {"Radius %.2f", "Rayon %.2f"},
    {"Top radius %.2f", "Rayon supérieur %.2f"},
    {"Tube radius %.2f", "Rayon du tube %.2f"},
    {"Inner radius %.2f", "Rayon intérieur %.2f"},
    {"1: a fan; more: rings of quads, then a fan", "1: éventail; plus: anneaux de quads, puis éventail"},
    {"Arch", "Arche"},
    {"Bevel steps %d", "Étapes de biseau %d"},
    {"Bowl", "Bol"},
    {"Capsule", "Capsule"},
    {"Chain Link", "Maillon"},
    {"L-Beam", "Profilé en L"},
    {"Top size %.2f", "Taille du haut %.2f"},
    {"U-Channel", "Profilé en U"},
    {"Coil", "Ressort"},
    {"Cone", "Cône"},
    {"Curves", "Courbes"},
    {"Cylinder", "Cylindre"},
    {"Dome", "Dôme"},
    {"Egg", "Oeuf"},
    {"Gear", "Engrenage"},
    {"Hard surface", "Surface dure"},
    {"Hole %.2f", "Trou %.2f"},
    {"I-Beam", "Poutre en I"},
    {"Icosphere", "Icosphère"},
    {"Knot", "Noeud"},
    {"Legs %.2f", "Piliers %.2f"},
    {"Loops %d", "Boucles %d"},
    {"Pipe", "Tuyau"},
    {"Prism", "Prisme"},
    {"Quad Sphere", "Sphère quad"},
    {"Rounded Box", "Boîte arrondie"},
    {"Rounded Cylinder", "Cylindre arrondi"},
    {"Sides %d", "Côtés %d"},
    {"Stairs", "Escalier"},
    {"Star", "Étoile"},
    {"Tapered Box", "Boîte effilée"},
    {"Teeth %d", "Dents %d"},
    {"Thread depth %.2f", "Profondeur de filetage %.2f"},
    {"Threaded Rod", "Tige filetée"},
    {"Tooth depth %.2f", "Profondeur de dent %.2f"},
    {"Torus", "Tore"},
    {"Turns %d", "Tours %d"},
    {"Twists %d", "Torsions %d"},
    {"Wire radius %.2f", "Rayon du fil %.2f"},
    {"Solidify", "Solidifier"},
    {"Centred", "Centré"},
    {"Give a flat, single-sided Part thickness in place: a back pushed along the normals by Thickness, joined by a rim of quads along every open edge, one closed mesh. For a Plane, or an Extract made with Thickness 0.", "Donner de l'épaisseur sur place à une Pièce plate à simple face: un dos poussé le long des "
     "normales selon Thickness, relié par un contour de quads le long de chaque arête ouverte, "
     "formant un maillage fermé. Pour un Plan, ou un Extract créé avec Thickness 0."},
    {"Solidify centres the thickness on the surface, half in front and half behind, instead of all behind it.", "Solidifier centre l'épaisseur sur la surface, moitié devant et moitié derrière, au lieu de tout "
     "placer derrière."},
    {"Thickness Solidify adds, as a fraction of the Part's size (0.03 is 3%). Positive grows behind the surface, negative in front of it.", "Épaisseur ajoutée par Solidify, sous forme de fraction de la taille de la Pièce (0.03 équivaut "
     "à 3%). Une valeur positive s'étend derrière la surface, négative devant elle."},
    {"Project Detail", "Project Detail"},
    {"Dist", "Dist"},

    // --- Geometry ---
    {"Subdivide", "Subdiviser"},
    {"Subdivide (removes levels)", "Subdiviser (supprime les niveaux)"},
    {"Symmetry", "Symétrie"},
    {"Levels", "Niveaux"},
    {"Cleanup", "Nettoyage"},
    {"Resolution (no levels)", "Résolution (sans niveaux)"},
    {"No subdivision levels - Add Level adds them", "Aucun niveau: Ajouter un niveau"},
    {"Remove levels %d to %d and the detail sculpted on them?", "Supprimer les niveaux %d à %d et le détail sculpté sur ceux-ci?"},
    {"Remove levels 1 to %d? Level %d becomes the base mesh.", "Supprimer les niveaux 1 à %d? Le niveau %d devient le maillage de base."},
    {"Add Level", "Ajouter un niveau"},
    {"Micro Detail", "Micro-détail"},
    {"Subdivide and Remove Levels", "Subdiviser et retirer les niveaux"},
    {"Freeze Levels and Proceed", "Figer les niveaux et continuer"},
    {"%d levels frozen (detail kept)", "%d niveaux figés (détails conservés)"},
    {"With Freeze Levels and Proceed, the detail is kept: Unfreeze Levels puts it back on new levels afterwards.", "Avec Figer les niveaux et continuer, le détail est conservé : Défiger les niveaux le réapplique ensuite sur de nouveaux niveaux."},
    {"Keep the sculpted detail aside and turn the level shown into a plain mesh (step to Level 1 for the base cage), so you can remesh it or edit its polygons. Unfreeze Levels then adds levels again and puts the detail back on them.", "Mettre de côté le détail sculpté et transformer le niveau affiché en un maillage simple (passez au Niveau 1 pour la cage de base), afin de pouvoir le remailler ou modifier ses polygones. Défiger les niveaux ajoute ensuite à nouveau des niveaux et y réapplique le détail."},
    {"Freeze Levels", "Figer les niveaux"},
    {"Unfreeze Levels", "Défiger les niveaux"},
    {"Proceed", "Continuer"},
    {"This Part has %d subdivision level, and %s works on one plain mesh.", "Cette Pièce a %d niveau de subdivision et %s agit sur un seul maillage simple."},
    {"This Part has %d subdivision levels, and %s works on one plain mesh.", "Cette Pièce a %d niveaux de subdivision et %s agit sur un seul maillage simple."},
    {"With Proceed, %s works on the level shown and the levels go (Undo brings them back).", "Avec Continuer, %s agit sur le niveau affiché et les niveaux disparaissent (Annuler les rétablit)."},
    {"Add levels to the edited base until it is as fine as before Freeze Levels, and put the frozen detail back on them (the lower levels follow). New forms far from the old surface stay smooth.", "Ajouter des niveaux à la base modifiée jusqu'à ce qu'elle soit aussi fine qu'avant Figer les niveaux, et y remettre le détail figé (les niveaux inférieurs suivent). Les nouvelles formes loin de l'ancienne surface restent lisses."},
    {"This drops %d subdivision level. %s keeps the level shown as one plain mesh.", "Cela supprime %d niveau de subdivision. %s conserve le niveau affiché sous forme d'un maillage "
     "simple."},
    {"This drops %d subdivision levels. %s keeps the level shown as one plain mesh.", "Cela supprime %d niveaux de subdivision. %s conserve le niveau affiché sous forme d'un maillage "
     "simple."},
    {"Undo brings the levels back.", "Annuler rétablit les niveaux."},
    {"Lower Level", "Niveau inférieur"},
    {"Higher Level", "Niveau supérieur"},
    {"Remove Below", "Supprimer en dessous"},
    {"Remove Above", "Supprimer au-dessus"},
    {"Rebuild Lower Levels", "Reconstruire les niveaux inférieurs"},
    {"Add Micro", "Ajouter Micro"},
    {"Delete Micro", "Supprimer Micro"},
    {"Bake Micro", "Bake Micro"},
    {"Micro Surface Noise", "Bruit de surface micro"},
    {"Streamed: full detail loads where you look and sculpt", "En continu: le détail complet se charge là où vous regardez et sculptez"},
    {"Focus Detail keeps this micro level in a .sfdetail file beside the project and loads full detail only where you look "
     "and sculpt. Keep the file with the project.",
     "Focus Detail conserve ce niveau micro dans un fichier .sfdetail à côté du projet et ne charge "
     "les détails complets que là où vous regardez et sculptez. Conservez le fichier avec le projet."},
    {"Micro", "Micro"},
    {"Level", "Niveau"},
    {"Decimate", "Décimer"},
    {"Keep", "Conserver"},
    {"Keep Face Groups", "Conserver les groupes de faces"},
    {"Keep Masked", "Conserver masqué"},
    {"Follow Face Groups", "Suivre les groupes de faces"},
    {"Keep Original", "Conserver l'original"},
    {"Keep Texture", "Conserver la texture"},
    {"Reduce the triangle count while keeping the shape. Sculpt layers are kept.",
     "Réduisez le nombre de triangles tout en conservant la forme. Les calques de sculpture sont "
     "conservés."},
    {"Fraction of the triangles Decimate keeps.", "Fraction des triangles que Décimer conserve."},
    {"Mirror", "Miroir"},
    {"Make Symmetric", "Rendre symétrique"},
    {"Close Gaps", "Fermer les écarts"},
    {"Fill holes", "Remplir les trous"},
    {"Remove Hidden", "Supprimer les éléments masqués"},

    // --- Quad Remesh and Remesh ---
    {"Quad Remesh", "Quad Remesh"},
    {"Quad Remesh Guides", "Guides de Quad Remesh"},
    {"Target Quads", "Quads cibles"},
    {"Size Variation", "Variation de taille"},
    {"Guide Strength", "Force des guides"},
    {"Guides", "Guides"},
    {"Use Vertex Paint", "Peinture sommets"},
    {"Keep Hard Edges", "Conserver les arêtes vives"},
    {"Fill Holes First", "Remplir les trous d'abord"},
    {"Fills the Part's open holes before remeshing, so the quads come out clean and watertight. Cracks are sewn, doubled points merged and loose triangles removed; the status line says what stayed open. Ignored with Keep Masked.", "Remplit les trous ouverts de la Partie avant de remailler, pour que les quads sortent propres et étanches. Les fentes sont recousues, les points en double fusionnés et les triangles isolés supprimés ; la ligne d'état indique ce qui reste ouvert. Ignoré avec Conserver masqué."},
    {"Fuse Overlapping Pieces", "Fusionner les pièces superposées"},
    {"Pieces that cross or sit inside one another (a kitbash of overlapping shapes) first become one closed surface, so one click gives clean quads with no faces left inside. Pieces that touch nothing stay separate. Off: each piece is remeshed on its own.", "Les pièces qui se croisent ou se trouvent les unes dans les autres (un kitbash de formes superposées) deviennent d'abord une seule surface fermée, de sorte qu'un seul clic donne des quads propres sans faces à l'intérieur. Les pièces qui ne touchent rien restent séparées. Désactivé : chaque pièce est remaillée indépendamment."},
    {"%zu overlapping pieces fused into one surface", "%zu pièces superposées fusionnées en une seule surface"},
    {"Quality Report", "Rapport de qualité"},
    {"no curves", "aucune courbe"},
    {"%zu curves (%zu loops)", "%zu courbes (%zu boucles)"},
    {"%zu polygons", "%zu polygones"},
    {"%s: %zu quads in %.1f s", "%s: %zu quads en %.1f s"},
    {"%zu piece(s) used the legacy method", "%zu pièce(s) ont utilisé l'ancienne méthode"},
    {"Corners off square: %.1f deg mean, %.0f deg worst 1%%",
     "Coins non d'équerre: moyenne %.1f deg, %.0f deg pour les pires 1%%"},
    {"Poles: %zu  (3 edges %zu, 5 edges %zu, other %zu)", "Pôles: %zu  (3 arêtes %zu, 5 arêtes %zu, autre %zu)"},
    {"Distance to the sculpt: %.3f%% mean, %.2f%% max", "Distance à la sculpture: moyenne %.3f%%, max %.2f%%"},
    {"Resolution", "Résolution"},
    {"Remeshing", "Remaillage"},
    {"Remesh after each stroke", "Remailler après chaque trait"},
    {"Remesh after each stroke: skipped, this Part has subdivision levels (a remesh would remove them). %s",
     "Remailler après chaque trait: ignoré, cette Pièce a des niveaux de subdivision (un remaillage "
     "les supprimerait). %s"},
    {"Remesh after each stroke: skipped, this Part has sculpt layers (a remesh would remove them). %s",
     "Remailler après chaque trait: ignoré, cette Pièce a des calques de sculpture (un remaillage les "
     "supprimerait). %s"},
    {"%s remeshes it anyway.",
     "%s la remaille quand même."},
    {"Tool > Remesh > Remesh remeshes it anyway.",
     "Outil > Remesh > Remesh la remaille quand même."},
    {"Cancel", "Annuler"},
    {"Stop the remesh; the Part stays as it is.", "Arrêtez le remaillage; la Pièce reste telle quelle."},
    {"Remesh for sculpting", "Remailler pour la sculpture"},

    // --- Masking ---
    {"Clear", "Effacer"},
    {"All", "Tout"},
    {"Blur", "Flouter"},
    {"Sharpen", "Accentuer"},
    {"Grow", "Étendre"},
    {"Shrink", "Réduire"},
    {"By cavity", "Par cavité"},
    {"By face group", "Par groupe de faces"},
    {"By peaks", "Par crêtes"},
    {"By colour", "Par couleur"},
    {"By facing", "Par orientation"},
    {"By border", "Par bordure"},
    {"Shapes", "Formes"},
    {"Mask by", "Masquer par"},
    {"Adjust", "Ajuster"},
    {"Mask by options", "Options de Masquer par"},
    {"Face group %d", "Groupe de faces %d"},
    {"Passes", "Passes"},
    {"Each blur widens %.1fx", "Chaque flou élargit de %.1fx"},
    {"Each blur widens", "Chaque flou élargit de"},
    {"Each Blur click in a row (within about 2 seconds, on the same mask) reaches this many times further than the click before: at 2x a few clicks go from a slightly soft edge to a very soft one. 1x blurs every click the same, as always. Big Parts cap the reach to stay quick.",
     "Chaque clic Flou à la suite (en 2 secondes environ, sur le même masque) porte plus loin que le "
     "précédent, de ce nombre de fois: à 2x, quelques clics passent d'un bord légèrement doux à un "
     "bord très doux. 1x floute chaque clic pareil, comme toujours. Les grosses Pièces plafonnent la "
     "portée pour rester rapides."},
    {"Mask Strength", "Force du masque"},
    {"Threshold", "Seuil"},
    {"Clear Mask", "Effacer le masque"},
    {"Invert Mask", "Invertir le masque"},
    {"Mask All", "Masque total"},
    {"Mask brush", "Pinceau Masque"},
    {"Unmask everything (Mask Pen: Ctrl + drag background)", "Démasquez tout (Mask Pen: Ctrl + glisser sur l'arrière-plan)"},
    {"Ctrl + click background", "Ctrl + clic sur l'arrière-plan"},
    {"Mask creases and folds (replaces the mask; uses the mask strength)",
     "Masque les plis et replis (remplace le masque; utilise la force du masque)"},
    {"Mask one face group (replaces the mask)", "Masquer un groupe (remplace le masque)"},

    // --- Face Groups and Visibility ---
    {"By normals", "Par normales"},
    {"By pieces", "Par pièces"},
    {"From mask", "Depuis le masque"},
    {"Clear groups", "Effacer les groupes"},
    {"Angle", "Angle"},
    {"Group from Mask", "Groupe depuis le masque"},
    {"Group by UVs", "Grouper par UV"},
    {"Masked triangles become a new group", "Les triangles masqués deviennent un nouveau groupe"},
    {"New group wherever the surface turns more than the angle",
     "Nouveau groupe dès que la surface tourne de plus que l'angle"},
    {"One group per disconnected piece", "Un groupe par pièce déconnectée"},
    {"Visible face groups", "Groupes de faces visibles"},
    {"Hide face group under cursor", "Masquer le groupe de faces sous le curseur"},
    {"Isolate face group under cursor", "Isoler le groupe de faces sous le curseur"},
    {"Show only this", "Afficher seulement celle-ci"},
    {"Show all", "Afficher tout"},
    {"Unhide all", "Tout afficher"},
    {"Invert visible", "Inverser les visibles"},
    {"Hide", "Masquer"},
    {"Show", "Afficher"},
    {"Ctrl+Shift+click a group to isolate it, +Alt to hide it, on the background to show all.\nCtrl+Shift+drag hides outside the rectangle, lasso or circle (Alt: inside).", "Ctrl+Shift+clic sur un groupe pour l'isoler, +Alt pour le masquer, sur l'arrière-plan pour tout "
     "afficher.\nCtrl+Shift+glisser masque l'extérieur du rectangle, du lasso ou du cercle (Alt: "
     "l'intérieur)."},

    // --- Layers, paint, texture ---
    {"New paint layer", "Nouveau calque de peinture"},
    {"Delete layer", "Supprimer le calque"},
    {"Opacity", "Opacité"},
    {"Blend mode", "Mode de fusion"},
    {"Texture", "Texture"},
    {"New Texture", "Nouvelle texture"},
    {"Import Texture", "Importer une texture"},
    {"Delete Texture", "Supprimer la texture"},
    {"Ignore vertex colour", "Ignorer la couleur de sommet"},
    {"Leave the Part's vertex colours out while it has a texture. They multiply the texture's colour otherwise, so a texture baked from the vertex paint (Vertex Paint > Texture) looks twice as dark with the vertex paint still on. Off: as before. Saved in the project.",
     "Ignore les couleurs de sommet de la Pièce tant qu'elle a une texture. Sinon, elles multiplient la couleur de la texture, si bien qu'une texture cuite depuis la peinture de sommets (Peinture de sommets > Texture) paraît deux fois plus sombre si la peinture de sommets reste active. Désactivé : comme avant. Enregistré dans le projet."},
    {"Vertex Paint > Texture", "Peinture de sommets > Texture"},
    {"Texture > Vertex Paint", "Texture > Peinture de sommets"},
    {"Texture size", "Taille de texture"},
    {"Auto UV", "Auto UV"},
    {"Eyedropper", "Pipette"},
    {"Pick colour", "Prélever la couleur"},
    {"Switch Color", "Permuter les couleurs"},
    {"Main colour", "Couleur principale"},
    {"Second colour", "Couleur secondaire"},

    // --- Transform and the gizmo ---
    {"Gizmo", "Gizmo"},
    {"Front view", "Vue de face"},
    {"Back view", "Vue arrière"},
    {"Left view", "Vue de gauche"},
    {"Right view", "Vue de droite"},
    // The orientation widget's sides (Draw > Camera > Corner gizmo; Top, Bottom, Front and Rear have entries elsewhere)
    {"Right", "Droite"},
    {"Left", "Gauche"},
    {"Corner gizmo", "Gizmo de coin"},
    {"Orientation", "Orientation"},
    {"Corner gizmo: the X / Y / Z axes in the corner of the canvas. Click an end to look from that side, drag the disc "
     "to orbit.",
     "Gizmo de coin: les axes X / Y / Z dans le coin du canevas. Cliquez sur une extrémité pour "
     "regarder depuis ce côté, faites glisser le disque pour tourner en orbite."},
    {"Corner gizmo: the orientation widget, the axes through a glass ball with a dot at each end. Click a dot to look from "
     "that side with a short move (the dot facing you again: the opposite side), drag it to orbit, double-click to frame "
     "the model.",
     "Gizmo de coin: le widget d'orientation, les axes à travers une bille de verre avec un point à "
     "chaque extrémité. Cliquez sur un point pour regarder depuis ce côté par un court déplacement "
     "(le point vous faisant à nouveau face: le côté opposé), faites-le glisser pour orbiter, "
     "double-cliquez pour cadrer le modèle."},
    {"Position", "Position"},
    {"Top left", "En haut à gauche"},
    {"Top right", "En haut à droite"},
    {"Position: the corner gizmo and the View Figure at the top left of the canvas.",
     "Position: le gizmo de coin et View Figure en haut à gauche du canevas."},
    {"Position: the corner gizmo and the View Figure at the top right of the canvas.",
     "Position: le gizmo de coin et View Figure en haut à droite du canevas."},
    {"Corner gizmo: nothing in the corner of the canvas.", "Gizmo de coin: rien dans le coin du canevas."},
    {"Top view", "Vue de dessus"},
    {"Bottom view", "Vue de dessous"},
    {"Opposite side", "Côté opposé"},
    {"Orbit left", "Orbiter à gauche"},
    {"Orbit right", "Orbiter à droite"},
    {"Orbit up", "Orbiter vers le haut"},
    {"Orbit down", "Orbiter vers le bas"},
    {"Zoom in", "Zoom avant"},
    {"Zoom out", "Zoom arrière"},
    {"Orthographic", "Orthographique"},
    {"Larger brush", "Pinceau plus grand"},
    {"Smaller brush", "Pinceau plus petit"},
    {"Pivot", "Pivot"},

    // --- Preferences > Saving & Layouts ---
    {"Customize Shelves", "Personnaliser les étagères"},
    {"Save Preferences Now", "Enregistrer les préférences maintenant"},
    {"Put back on the shelf: ", "Remettre sur l'étagère: "},

    // --- Preferences > Interface ---
    {"Language", "Langue"},
    {"Language:", "Langue:"},
    {"Change", "Changer"},
    {"SculptForge is in %s.", "SculptForge est en %s."},
    {"Units", "Unités"},
    {"OBJ/PLY in", "OBJ/PLY en"},
    {"Part size", "Taille de la pièce"},
    {"Export size", "Taille d'exportation"},
    {"Active Part only", "Pièce active seulement"},
    {"Exports write only the active Part (even if it is hidden), not every visible Part.",
     "Les exportations n'écrivent que la Pièce active (même masquée), pas toutes les Pièces visibles."},
    {"The unit sizes show in: the brush size, the Part size in Tool and the export size in File. SculptForge works in metres; this only changes how sizes read.", "Les tailles d'unités s'affichent dans: la taille du pinceau, la taille de la Pièce dans Outil "
     "et la taille d'exportation dans Fichier. SculptForge fonctionne en mètres; cela modifie "
     "uniquement la lecture des tailles."},
    {"OBJ and PLY files have no units. Their numbers are read in this unit (mm for most 3D printing files, m for Blender and game tools), and exporting OBJ or PLY writes them back in the unit they were opened with, so a part keeps its size. STL is always millimetres.", "Les fichiers OBJ et PLY n'ont pas d'unités. Leurs valeurs sont lues dans cette unité (mm pour "
     "la plupart des fichiers d'impression 3D, m pour Blender et les outils de jeu), et l'exportation "
     "OBJ ou PLY les réécrit dans l'unité avec laquelle ils ont été ouverts, afin qu'une pièce "
     "conserve sa taille. STL est toujours en millimètres."},
    {"The active Part's width x height x depth (X, Y, Z). The unit is set in Preferences > Interface > Units; STL exports write it in millimetres.", "Largeur x hauteur x profondeur (X, Y, Z) de la Pièce active. L'unité est définie dans "
     "Préférences > Interface > Unités; les exportations STL l'écrivent en millimètres."},
    {"The language of menus, palettes, shelves and messages. Brush and tool names (Quad Remesh, Forge Spheres, "
     "Clay Block...) stay as they are.",
     "La langue des menus, palettes, étagères et messages. Les noms de pinceaux et d'outils (Quad "
     "Remesh, Forge Spheres, Clay Block...) restent tels quels."},
    {"Ask before dropping subdivision levels", "Confirmer la suppression de niveaux"},
    {"Subdivide, Voxel and Quad Remesh, Decimate, Delete Masked or Hidden, Split, Mirror, Make Symmetric and Merge by Distance remove the subdivision levels of a Part that has them. On: they ask first (Ctrl+Z brings the levels back). Off: they go straight through.",
     "Subdivide, Voxel and Quad Remesh, Decimate, Delete Masked or Hidden, Split, Mirror, Make "
     "Symmetric et Merge by Distance suppriment les niveaux de subdivision d'une Pièce qui en "
     "possède. Activé: ils demandent confirmation d'abord (Ctrl+Z rétablit les niveaux). Désactivé: "
     "ils s'exécutent directement."},
    {"Ctrl+hover help", "Aide au survol avec Ctrl"},
    {"Help box opacity", "Opacité de la boîte d'aide"},
    {"Tooltip delay", "Délai des infobulles"},
    {"One sub-palette open", "Une seule sous-palette ouverte"},
    {"Reduce motion", "Réduire les animations"},
    {"Auto collapse left tray", "Replier le panneau gauche auto"},
    {"Auto collapse right tray", "Replier le panneau droit auto"},
    {"Palettes strictly A-Z", "Palettes strictement de A à Z"},
    {"Left-handed layout", "Disposition pour gauchers"},
    {"Shelf tiles", "Vignettes d'étagère"},
    {"Interface size", "Taille de l'interface"},
    {"Smaller", "Plus petite"},
    {"Larger", "Plus grande"},
    {"The size of text and buttons, the same as Preferences > Interface > UI scale.", "La taille du texte et des boutons, comme Préférences > Interface > Échelle de l'interface."},
    {"Click to show the tools", "Cliquez pour afficher les outils"},
    {"Tap to show the tools", "Touchez pour afficher les outils"},
    {"Menu size", "Taille des menus"},
    {"Menu size:", "Taille des menus :"},
    {"Make the menus smaller or larger: Compact, Normal or Large (Preferences > Interface).",
     "Rendez les menus plus petits ou plus grands : Compact, Normal ou Grand (Préférences > Interface)."},
    {"Makes the shelves, tiles, text and spacing of the menus smaller or larger together: Compact 85%, Normal 100%, Large 120% (a phone tops out at 110%). Applied when you let the slider go. It adds to the UI scale below.",
     "Réduit ou agrandit ensemble les étagères, les tuiles, le texte et les espacements des menus : Compact 85%, Normal 100%, Grand 120% (un téléphone va jusqu'à 110%). Appliqué quand vous relâchez le curseur. S'ajoute à l'échelle de l'interface ci-dessous."},
    {"Swipe in from the edge to show the tools", "Glissez depuis le bord pour afficher les outils"},
    {"UI scale", "Échelle de l'interface"},
    {"Automatic", "Automatique"},
    {"Rotation", "Rotation"},
    {"Free", "Libre"},
    {"Orbit lock",
     "Verrouillage d'orbite"},
    {"Y (turntable)",
     "Y (table tournante)"},
    {"Rotation drags turn the view about the screen's axes and can roll it over the top (the default). "
     "Saved with the preferences.",
     "Le glisser de rotation fait pivoter la vue autour des axes de l'écran et peut la faire basculer "
     "par-dessus (par défaut). Enregistré avec les préférences."},
    {"Rotation drags turn the view like a turntable: the model stays upright and turns about its vertical "
     "(Y) axis. Saved with the preferences.",
     "Le glisser de rotation fait tourner la vue comme une table tournante: le modèle reste droit et "
     "pivote autour de son axe vertical (Y). Enregistré avec les préférences."},
    {"Rotation drags turn the view about the world X axis only (red): from the front, an up or down drag "
     "tips the model towards you or away. Shift still snaps to a side view; the axis gizmo shows the "
     "lock. Saved with the preferences.",
     "Le glisser de rotation fait pivoter la vue uniquement autour de l'axe X universel (rouge): de "
     "face, un glissement vers le haut ou le bas incline le modèle vers vous ou l'éloigne. Shift "
     "aligne toujours sur une vue latérale; le gizmo d'axe indique le verrouillage. Enregistré avec "
     "les préférences."},
    {"Rotation drags turn the view about the world Z axis only (blue): from the front, a drag around the "
     "middle turns the model like a wheel. Shift still snaps to a side view; the axis gizmo shows the "
     "lock. Saved with the preferences.",
     "Le glisser de rotation fait pivoter la vue uniquement autour de l'axe Z universel (bleu): de "
     "face, un glissement autour du centre fait tourner le modèle comme une roue. Shift aligne "
     "toujours sur une vue latérale; le gizmo d'axe indique le verrouillage. Enregistré avec les "
     "préférences."},
    {"Turntable", "Table tournante"},
    {"Camera notch", "Encoche de caméra"},
    {"Always reserve", "Toujours réserver"},
    {"Off", "Désactivé"},
    {"Hold Ctrl and point at any control to see what it does and its shortcut. Ctrl+Alt shows a command's scripting "
     "parameters.",
     "Maintenez Ctrl et pointez sur n'importe quel contrôle pour voir sa fonction et son raccourci. "
     "Ctrl+Alt affiche les paramètres de script d'une commande."},
    {"How solid the Ctrl-help box is.", "Opacité de la boîte d'aide avec Ctrl."},
    {"How long to point at an icon-only button (or a clipped label) before its name appears.",
     "Durée de pointage sur un bouton avec icône seule (ou un libellé tronqué) avant que son nom "
     "n'apparaisse."},
    {"Opening a sub-palette closes the others in that palette. Shift+click opens more than one.",
     "L'ouverture d'une sous-palette ferme les autres dans cette palette. Shift+clic en ouvre plusieurs."},
    {"Opening a palette in the left tray collapses the others when they would not fit.",
     "Ouvrir une palette dans le panneau gauche replie les autres lorsqu'elles ne rentrent pas."},
    {"Opening a palette in the right tray collapses the others when they would not fit.",
     "Ouvrir une palette dans le panneau droit replie les autres lorsqu'elles ne rentrent pas."},
    {"Mirror the shelves and trays: tools on the left, navigation on the right.",
     "Inverser en miroir les étagères et les panneaux: les outils à gauche, la navigation à droite."},
    {"How big the brush tiles on the bottom shelf are. Small leaves the most room for the model.",
     "Taille des vignettes de pinceau sur l'étagère du bas. Petite laisse le plus de place pour le modèle."},

    // --- Preferences > Input ---
    {"Style", "Style"},
    {"Classic sculpting keys", "Touches de sculpture classiques"},
    {"Ctrl-drag on the background zooms while nothing is masked. Rectangle Mask (Tool > Masking) or the Classic sculpting keys (Preferences > Input) draw a mask rectangle.",
     "Glisser avec Ctrl sur l'arrière-plan zoome tant que rien n'est masqué. Rectangle Mask (Outil > Masquage) ou les Touches de sculpture classiques (Préférences > Entrée) tracent un rectangle de masque."},
    {"Blender", "Blender"},
    {"Maya", "Maya"},
    {"SculptForge", "SculptForge"},
    {"Emulate Numpad", "Émuler le pavé numérique"},
    {"Right click opens the Quick Menu", "Le clic droit ouvre le Quick Menu"},
    {"Hold Space and drag to move the camera", "Space + glisser: déplacer la caméra"},
    {"Start strokes off the model", "Commencer hors du modèle"},
    {"Sculpt: drag on the model. Turn: drag beside it. Zoom: pinch. Move: two fingers. Undo: the Undo button.",
     "Sculpter : glisser sur le modèle. Tourner : glisser à côté. Zoom : pincer. Déplacer : deux doigts. Annuler : le bouton Annuler."},
    {"Sculpt: drag on the model. Turn: middle-drag. Zoom: wheel. Move: Shift+middle-drag. Undo: Ctrl+Z.",
     "Sculpter : glisser sur le modèle. Tourner : glisser avec le bouton du milieu. Zoom : molette. Déplacer : Maj+glisser avec le bouton du milieu. Annuler : Ctrl+Z."},
    {"Sculpt: drag on the model. Turn: Alt+left-drag. Zoom: wheel. Move: Alt+middle-drag. Undo: Ctrl+Z.",
     "Sculpter : glisser sur le modèle. Tourner : Alt+glisser avec le bouton gauche. Zoom : molette. Déplacer : Alt+glisser avec le bouton du milieu. Annuler : Ctrl+Z."},
    {"Sculpt: drag on the model. Turn: right-drag. Zoom: wheel. Move: Alt+drag. Undo: Ctrl+Z.",
     "Sculpter : glisser sur le modèle. Tourner : glisser avec le bouton droit. Zoom : molette. Déplacer : Alt+glisser. Annuler : Ctrl+Z."},
    {"How to turn, zoom and undo",
     "Tourner, zoomer et annuler"},
    {"Where are you starting from?",
     "Par où commencer ?"},
    {"New to sculpting",
     "Je débute en sculpture"},
    {"I've sculpted before",
     "J'ai déjà sculpté"},
    {"Use the keys you know?",
     "Utiliser les touches que vous connaissez ?"},
    {"Blender keys",
     "Touches Blender"},
    {"Keep SculptForge keys",
     "Garder les touches SculptForge"},
    {"Keep the keys as they are. Preferences > Input changes them any time.",
     "Garder les touches telles quelles. Préférences > Entrée les change à tout moment."},
    {"Same as New to sculpting. The question is not asked again; Preferences > Interface > Starting point changes it.",
     "Identique à Je débute en sculpture. La question n'est plus posée ; Préférences > Interface > Point de départ la modifie."},
    {"New here? Your first sculpt (10 min)",
     "Nouveau ici ? Votre première sculpture (10 min)"},
    {"Starting point",
     "Point de départ"},
    {"New to sculpting keeps the short how-to line over the 3D view (how to turn, zoom and undo); I've sculpted before hides it. Nothing is locked either way; Preferences > Hints and Preferences > Input change the rest.",
     "Je débute en sculpture garde la courte ligne d'aide sur la vue 3D (tourner, zoomer, annuler) ; J'ai déjà sculpté la masque. Rien n'est verrouillé ; Préférences > Astuces et Préférences > Entrée règlent le reste."},
    {"Getting started",
     "Premiers pas"},
    {"The lesson, the quick tour, a starter head, the language, the look and the keys, in one window.",
     "La leçon, la visite rapide, une tête de départ, la langue, l'apparence et les touches, dans une seule fenêtre."},
    {"Strokes start off the model", "Les traits commencent hors du modèle"},
    {"Toggle strokes off the model", "Basculer les traits hors du modèle"},
    {"Cursor follows surface", "Le curseur suit la surface"},
    {"The PBR view on and off: on shows the texture's material channels lit by an environment, off is the Lit Sphere shading again (the same as Material > Viewport Shading).",
     "La vue PBR activée et désactivée : activée montre les canaux de matériau de la texture éclairés par un environnement, désactivée correspond à nouveau à l'ombrage Lit Sphere (identique à Matériau > Ombrage de la vue)."},
    {"The brush ring lies on the model under the pointer, turned to the form of the surface (on), or stays a flat circle on the screen (off): the same switch as Preferences > Cursor > Cursor follows surface.",
     "L'anneau du pinceau repose sur le modèle sous le pointeur, orienté selon la forme de la surface (activé), ou reste un cercle plat sur l'écran (désactivé) : le même commutateur que Préférences > Curseur > Le curseur suit la surface."},
    {"Hide ring while stroking", "Masquer l'anneau pendant le trait"},
    {"Outlines", "Contours"},
    {"Don't show again", "Ne plus afficher"},
    {"Hints", "Astuces"},
    {"Show hints in the viewport", "Afficher les astuces dans la vue"},
    {"Show all hints again", "Réafficher toutes les astuces"},
    {"Previewing an LOD", "Aperçu d'un LOD"},
    {"Face landmark steps", "Étapes des repères du visage"},
    {"Subtle", "Subtil"},
    {"Outline opacity", "Opacité du contour"},
    {"Pop-up colours", "Couleurs des pop-ups"},
    {"By role", "Par rôle"},
    {"Pop-up colours: by role", "Couleurs des pop-ups: par rôle"},
    {"Pop-up colours: plain", "Couleurs des pop-ups: unies"},
    {"Pop-ups in the panels' own colours, as before 0.12.15.", "Pop-ups aux couleurs des volets eux-mêmes, comme avant 0.12.15."},
    {"Pop-ups show what they are with a strip, an edge and an icon in one colour: tips and help blue, the welcome and the quick tour teal, What's New orange, warnings amber, deletes red. The default.", "Les pop-ups indiquent leur type avec un bandeau, un bord et une icône d'une même couleur: "
     "astuces et aide en bleu, bienvenue et visite guidée en sarcelle, What's New en orange, "
     "avertissements en ambre, suppressions en rouge. Par défaut."},
    {"Viewport cursor", "Curseur de vue"},
    {"Crosshair", "Réticule"},
    {"Arrow", "Flèche"},
    {"Import Blender keymap", "Importer les touches Blender"},
    {"Quick Menu", "Quick Menu"},

    // --- Preferences > Hotkeys ---
    {"Filter", "Filtrer"},
    {"press a key", "appuyez sur une touche"},
    {"Default shortcuts", "Raccourcis par défaut"},

    // --- Preferences > Navigation (NavBindings.h, Config.cpp drawNavigationSection) ---
    {"%s and %s both use %s: %s wins. Change one of them.", "%s et %s utilisent tous les deux %s: %s l'emporte. Modifiez l'un d'eux."},
    {"Hold to orbit", "Maintenir pour orbiter"},
    {"Hold to pan", "Maintenir pour déplacer la vue"},
    {"Hold to zoom", "Maintenir pour zoomer"},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to turn the view: it never sculpts while the key is down. Preferences > Navigation sets it beside the other camera keys.", "Aucune touche par défaut. Maintenez la touche assignée ici et faites glisser n'importe où sur "
     "le canevas, avec n'importe quel bouton de souris ou le stylet, pour tourner la vue: la "
     "sculpture n'a jamais lieu tant que la touche est enfoncée. Préférences > Navigation la place "
     "aux côtés des autres touches de caméra."},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to pan the view: it never sculpts while the key is down. Preferences > Navigation sets it beside the other camera keys.", "Aucune touche par défaut. Maintenez la touche assignée ici et faites glisser n'importe où sur "
     "le canevas, avec n'importe quel bouton de souris ou le stylet, pour déplacer la vue: la "
     "sculpture n'a jamais lieu tant que la touche est enfoncée. Préférences > Navigation la place "
     "aux côtés des autres touches de caméra."},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to zoom: drag up to come closer, down to back away (the Classic sculpting keys the other way round). Preferences > Navigation sets it beside the other camera keys.", "Aucune touche par défaut. Maintenez la touche assignée ici et faites glisser n'importe où sur "
     "le canevas, avec n'importe quel bouton de souris ou le stylet, pour zoomer: faites glisser vers "
     "le haut pour vous rapprocher, vers le bas pour vous éloigner (l'inverse des Touches de "
     "sculpture classiques). Préférences > Navigation la place aux côtés des autres touches de caméra."},
    {"Hold a key and drag with any button or the pen, or drag with a mouse button and Ctrl, Shift or Alt. Nothing is set until you choose it: the key style's own gestures stay.", "Maintenez une touche et faites glisser avec n'importe quel bouton ou le stylet, ou faites "
     "glisser avec un bouton de la souris et Ctrl, Shift ou Alt. Rien n'est défini tant que vous ne "
     "le choisissez pas: les gestes propres au style de touches restent."},
    {"Hold key", "Touche de maintien"},
    {"Drag gesture", "Geste de glissement"},
    {"The mouse button that drags this camera move, with the keys beside it held: Left needs Ctrl, Shift or Alt (a plain left drag sculpts). None: the key style's own gestures. A gesture set here comes first, before what the key style does with that button; the warning under the list says what it takes over.", "Le bouton de la souris qui effectue ce mouvement de caméra, les touches à côté étant "
     "maintenues: Gauche nécessite Ctrl, Shift ou Alt (un simple glisser gauche sculpte). Aucun: les "
     "gestes propres au style de touches. Un geste défini ici est prioritaire sur ce que le style de "
     "touches fait avec ce bouton; l'avertissement sous la liste indique ce qu'il remplace."},
    {"Hold this key with the button for the gesture. Orange: part of the gesture.", "Maintenez cette touche avec le bouton pour le geste. Orange: fait partie du geste."},
    {"Also bound to:", "Également assigné à:"},
    {"View keys", "Touches de vue"},
    {"Pen buttons", "Boutons du stylet"},
    {"Navigation defaults", "Valeurs par défaut de navigation"},
    {"The hold keys unbound, no drag gestures, the view keys above back to the key style's defaults, and the pen's side buttons as the Tablet defaults. Other shortcuts stay as they are.", "Les touches de maintien sont dissociées, aucun geste de glissement, les touches de vue "
     "ci-dessus reviennent aux valeurs par défaut du style de touches, et les boutons latéraux du "
     "stylet aux valeurs par défaut de Tablette. Les autres raccourcis restent tels quels."},
    {"a plain left drag sculpts: add Ctrl, Shift or Alt", "un simple glisser gauche sculpte: ajoutez Ctrl, Shift ou Alt"},
    {"is also", "est aussi"},
    {"takes over", "remplace"},
    {"Orbit", "Orbite"},
    {"Pan", "Panoramique"},
    {"Middle", "Milieu"},
    // --- Preferences > Display, Library, Tablet, Performance, Updates, Autosave ---
    {"Show at startup", "Afficher au démarrage"},
    {"Fix triangle winding on import", "Corriger l'orientation des triangles à l'import"},
    {"Opening a model file turns triangles wound against their neighbours, and closed pieces wound inside out, the right way (the status line says how many); otherwise such a file shows holes where back faces are hidden. Off: the file's windings stay as they are. Nothing is merged or deleted either way.",
     "À l'ouverture d'un fichier de modèle, les triangles orientés à l'opposé de leurs voisins, et les pièces fermées retournées, sont remis dans le bon sens (la ligne d'état indique combien) ; sinon un tel fichier montre des trous là où les faces arrière sont masquées. Désactivé : les orientations du fichier restent telles quelles. Rien n'est fusionné ni supprimé dans les deux cas."},
    {"Show startup splash", "Écran d'accueil au démarrage"},
    {"Show the SculptForge logo for half a second or more at every start. Turn it off for an instant start. Applies at the next start.",
     "Affichez le logo SculptForge pendant une demi-seconde ou plus à chaque démarrage. Désactivez-le "
     "pour un démarrage instantané. S'applique au prochain démarrage."},
    {"Show Library at startup", "Afficher la Bibliothèque au démarrage"},
    {"Placement", "Placement"},
    {"Top", "Haut"},
    {"Bottom", "Bas"},
    {"Rows", "Rangées"},
    {"Library folder", "Dossier de la Bibliothèque"},
    {"Use the default folder", "Utiliser le dossier par défaut"},
    {"Mouse & pen", "Souris et stylet"},
    {"Ignore fingers while the pen is near", "Ignorer les doigts près du stylet"},
    {"Palm rejection", "Rejet de la paume"},
    {"A hand resting on the screen while you draw is not a touch: fingers that land while the pen is in range, and for a moment after it leaves, do nothing. A trackpad is never ignored. On by default on Android.",
     "Une main posée sur l'écran pendant que vous dessinez n'est pas un contact tactile: les doigts "
     "qui se posent lorsque le stylet est à portée, et un instant après son départ, n'ont aucun "
     "effet. Un pavé tactile n'est jamais ignoré. Activé par défaut sur Android."},
    {"Mouse mode (relative)", "Mode souris (relatif)"},
    {"Mouse mode", "Mode souris"},
    {"View speed", "Vitesse de la vue"},
    {"View speed %.2f", "Vitesse de la vue %.2f"},
    {"How far the pen turns, pans and zooms the view, against the mouse's 1.00. A tablet spreads its whole area over "
     "the screen, so a short pen movement crosses many pixels: if the view spins too fast with the pen, turn this down.",
     "Amplitude avec laquelle le stylet pivote, fait un panoramique et zoome la vue, par rapport au "
     "1.00 de la souris. Une tablette répartit toute sa surface sur l'écran, donc un court mouvement "
     "du stylet traverse de nombreux pixels: si la vue tourne trop vite avec le stylet, baissez cette "
     "valeur."},
    {"Pressure curve", "Courbe de pression"},
    {"Pressure test", "Test de pression"},
    {"Pressure meter", "Indicateur de pression"},
    {"Tablet defaults", "Valeurs par défaut de la tablette"},
    {"Tilt  X %+.0f\xc2\xb0   Y %+.0f\xc2\xb0", "Inclinaison  X %+.0f°   Y %+.0f°"},
    {"Min", "Min"},
    {"Max", "Max"},
    {"Minimum", "Minimum"},
    {"Maximum", "Maximum"},
    {"Full at", "Plein à"},
    {"Full pressure at", "Pression maximale à"},
    {"Curve", "Courbe"},
    {"Pen", "Stylet"},
    {"Keyboard", "Clavier"},
    {"Bring the pen close to the tablet. Pressure works through the system's tablet driver.",
     "Approchez le stylet de la tablette. La pression fonctionne via le pilote de tablette du système."},
    {"Bring the pen close to the tablet. Wacom: turn on \"Use Windows Ink\" in Wacom Tablet Properties > Mapping; "
     "Huion / XP-Pen: enable Windows Ink in the driver.",
     "Approchez le stylet de la tablette. Wacom: activez \"Use Windows Ink\" dans Wacom Tablet "
     "Properties > Mapping; Huion / XP-Pen: activez Windows Ink dans le pilote."},
    {"SpaceMouse (experimental)", "SpaceMouse (expérimental)"},
    {"Clear controller buttons",
     "Effacer les boutons de la manette"},
    {"No game controller found",
     "Aucune manette de jeu trouvée"},
    {"Press a controller button for '%s'",
     "Appuyez sur un bouton de la manette pour '%s'"},
    {"A game controller's buttons (and the SpaceMouse's) run any action, as keys do: the action runs when the button goes down. A pie menu, the Quick Menu or the stroke popup on a button: hold it, point with the pen or mouse and let go to pick, or tap it and click. Buttons only: the sticks do nothing here.",
     "Les boutons d'une manette de jeu (et ceux de la SpaceMouse) lancent n'importe quelle action, "
     "comme les touches: l'action se lance à l'appui sur le bouton. Un menu circulaire, le Quick Menu "
     "ou la fenêtre de trait sur un bouton: maintenez-le, pointez avec le stylet ou la souris et "
     "relâchez pour choisir, ou tapez-le puis cliquez. Boutons seulement: les sticks ne font rien ici."},
    {"Bind a button to any action in Preferences > Hotkeys: click the controller tile beside the action, then press the button. A pie menu on a button works in Clean view too.",
     "Liez un bouton à n'importe quelle action dans Préférences > Raccourcis: cliquez sur la tuile de "
     "manette à côté de l'action, puis appuyez sur le bouton. Un menu circulaire sur un bouton "
     "fonctionne aussi en vue épurée."},
    {"Click, then press a button of a game controller (or the SpaceMouse) to run this action with it. Esc cancels, Backspace clears. A pie menu on a button works in Clean view too.",
     "Cliquez, puis appuyez sur un bouton d'une manette de jeu (ou de la SpaceMouse) pour lancer "
     "cette action avec lui. Échap annule, Retour arrière efface. Un menu circulaire sur un bouton "
     "fonctionne aussi en vue épurée."},
    {"Controller button",
     "Bouton de manette"},
    {"Controller buttons",
     "Boutons de la manette"},
    {"Esc cancels, Backspace clears. A button that's bound already moves here.",
     "Échap annule, Retour arrière efface. Un bouton déjà lié passe ici."},
    {"Frees every controller button.",
     "Libère tous les boutons de la manette."},
    {"Frees this button.",
     "Libère ce bouton."},
    {"Last button pressed:",
     "Dernier bouton pressé:"},
    {"No buttons bound.",
     "Aucun bouton lié."},
    {"Off: a game controller's buttons are ignored.",
     "Désactivé: les boutons d'une manette de jeu sont ignorés."},
    {"Unbind",
     "Délier"},
    {"Use controller buttons",
     "Utiliser les boutons de la manette"},
    {"Use SpaceMouse", "Utiliser la SpaceMouse"},
    {"SpaceMouse speed", "Vitesse de la SpaceMouse"},
    {"SpaceMouse defaults", "Réglages SpaceMouse par défaut"},
    {"Speed", "Vitesse"},
    {"Dead zone", "Zone morte"},
    {"Dominant axis", "Axe dominant"},
    {"Lock rotation to turntable", "Rotation verrouillée en plateau"},
    {"Flat shading", "Ombrage plat"},
    {"Flat shading (on): every polygon shows its own face. Off: smooth shading, the default. The same as Material > Smooth | Flat; Parts set to Smooth or Flat keep their own. A preference, saved automatically.", "Ombrage plat (activé): chaque polygone affiche sa propre face. Désactivé: ombrage lisse, par "
     "défaut. Identique à Matériau > Lisse | Plat; les Pièces réglées sur Lisse ou Plat conservent le "
     "leur. Une préférence, enregistrée automatiquement."},
    {"Rotation drags turn the view like a turntable, the model upright (on), or freely about the screen's axes (off). The same as View > Orbit lock: Y (turntable) or Free. Saved with the preferences.", "Les glissements de rotation font tourner la vue comme un plateau tournant, le modèle droit "
     "(activé), ou librement autour des axes de l'écran (désactivé). Identique à Vue > Verrouillage "
     "d'orbite: Y (plateau tournant) ou Libre. Enregistré avec les préférences."},
    {"Plug it in. If 3DxWare is installed it may keep the device to itself: see the Navigation page of the guide.",
     "Branchez-le. Si 3DxWare est installé, il peut monopoliser l'appareil: consultez la page "
     "Navigation du guide."},
    {"Push the cap: if the bars below stay still, another program (3DxWare, spacenavd) holds the SpaceMouse. See the "
     "Navigation page of the guide.",
     "Poussez le capuchon: si les barres ci-dessous restent immobiles, un autre programme (3DxWare, "
     "spacenavd) contrôle la SpaceMouse. Consultez la page Navigation du guide."},
    {"Opened, but no motion arrives while the 3Dconnexion driver runs: it keeps the cap's input "
     "to itself. Quit the driver (its menu bar or tray icon) while you sculpt here and start it "
     "again afterwards, or turn the view with the pen, mouse or trackpad.",
     "Ouvert, mais aucun mouvement n'arrive tant que le pilote 3Dconnexion est actif : il garde "
     "les entrées du capuchon pour lui. Quittez le pilote (via son icône dans la barre de menus "
     "ou la zone de notification) pendant que vous sculptez ici et relancez-le ensuite, ou "
     "tournez la vue avec le stylet, la souris ou le trackpad."},
    {"No joysticks or game controllers seen.", "Aucun joystick ou manette de jeu détecté."},
    {"Plug it in. SculptForge reads it as a joystick (/dev/input): you need read access to it, and spacenavd may hold "
     "it. See the Navigation page of the guide.",
     "Branchez-le. SculptForge le lit comme un joystick (/dev/input): vous devez avoir un accès en "
     "lecture, et spacenavd peut le bloquer. Consultez la page Navigation du guide."},
    {"Antialiasing", "Antialiasing"},
    {"Anti-aliasing", "Anti-aliasing"},
    {"Fast Navigation", "Navigation rapide"},
    {"Multithreading", "Multithreading"},
    {"Turn Turbo off",
     "Désactiver Turbo"},
    {"Turbo is on: the view stays light while it moves, whatever this says.",
     "Turbo est activé: la vue reste légère pendant son déplacement, quoi que dise ce réglage."},
    {"Predictive Strokes", "Traits prédictifs"},
    {"Draft Strokes", "Traits d'ébauche"},
    {"Keep Strokes Editable (Experimental)", "Traits modifiables (expérimental)"},
    {"On a micro level, every stroke keeps the dabs it was made of, so it can be moved, changed or "
     "taken out later and the strokes over it follow exactly. Each stroke sculpts and undoes exactly "
     "as before. Strokes that move the base (big Standard, Clay and Inflate brushes, Move on the "
     "base) or use the Stencil fix the strokes they reach in place; so does a stroke once 20 others "
     "sit on it. Off when memory is low."
     " Experimental: a tester reports Move results can snap back with it on; we're checking.",
     "Au niveau micro, chaque trait garde les touches dont il est fait : il peut être déplacé, "
     "modifié ou retiré plus tard, et les traits posés dessus suivent exactement. Chaque trait se "
     "sculpte et s'annule exactement comme avant. Les traits qui déplacent la base (grands pinceaux "
     "Standard, Clay et Inflate, Move sur la base) ou qui utilisent le Pochoir figent les traits "
     "qu'ils touchent ; de même pour un trait recouvert par 20 autres. Désactivé quand la mémoire est "
     "faible. Expérimental : un testeur signale que les résultats de Move peuvent revenir en arrière "
     "quand c'est activé ; nous vérifions."},
    {"Live Move (Experimental)", "Live Move (expérimental)"},
    {"Background Preview (Experimental)", "Aperçu en arrière-plan (expérimental)"},
    {"Fast Upload (Experimental)", "Chargement rapide (expérimental)"},
    {"%d threads", "%d threads"},
    {"Memory", "Mémoire"},
    {"Hardware profile", "Profil matériel"},
    {"Frame Governor", "Régulateur de cadence"},
    {"Re-calibrate", "Recalibrer"},
    {"Keep vertical sync on (frame rate capped at the display's)",
     "Garder la synchronisation verticale activée (fréquence d'images limitée à celle de l'écran)"},
    {"Every %d min", "Toutes les %d min"},
    {"Autosave off", "Enregistrement automatique désactivé"},
    {"Save a recovery copy this often (0 = off). Restored after a crash.",
     "Enregistrer une copie de récupération à cette fréquence (0 = désactivé). Restaurée après un "
     "plantage."},

    // --- Library ---
    {"Image", "Image"},
    {"Recent", "Récent"},
    {"Nothing here yet.", "Rien ici pour l'instant."},
    {"Nothing here yet. Projects you save (Ctrl+S) into the User folder show up here.",
     "Rien ici pour l'instant. Les projets que vous enregistrez (Ctrl+S) dans le dossier Utilisateur "
     "apparaissent ici."},
    {"Nothing here yet. Save Snapshot keeps timestamped copies of your scene here.",
     "Rien ici pour l'instant. Enregistrer un instantané conserve ici des copies horodatées de votre "
     "scène."},
    {"Nothing here yet. Files you open show up here.", "Rien ici pour l'instant. Les fichiers que vous ouvrez apparaissent ici."},
    {"Nothing here yet. Put reference images in the User folder.",
     "Rien ici pour l'instant. Placez les images de référence dans le dossier Utilisateur."},
    {"Nothing here yet. Put Gaussian splat captures (.ply, .splat) in the User folder.",
     "Rien ici pour l'instant. Placez les captures de Gaussian splat (.ply, .splat) dans le dossier "
     "Utilisateur."},
    {"Back", "Précédent"},
    {"Forward", "Suivant"},
    {"Open folder", "Ouvrir le dossier"},
    {"Close Library", "Fermer la Bibliothèque"},
    {"Relief from image", "Relief d'après l'image"},
    {"Inflate image", "Gonfler l'image"},
    {"Project onto model", "Projeter sur le modèle"},
    {"Use as alpha", "Utiliser comme alpha"},
    {"Use as Alpha", "Utiliser comme Alpha"},
    {"Use as VDM", "Utiliser comme VDM"},
    {"Show in file manager", "Afficher dans le gestionnaire"},
    {"Refresh thumbnail", "Actualiser la miniature"},
    {"Regenerate thumbnail", "Régénérer la miniature"},
    {"Nothing here matches \"%s\".", "Aucun élément ici ne correspond à \"%s\"."},
    {"Library rows", "Rangées de la Bibliothèque"},
    {"Library at the top", "Bibliothèque en haut"},
    {"Library at the bottom", "Bibliothèque en bas"},
    {"Show the items whose names contain this text.", "Afficher les éléments dont le nom contient ce texte."},
    {"Show only the items whose names contain this text.", "Afficher uniquement les éléments dont le nom contient ce texte."},
    {"The previous tab or folder.", "L'onglet ou dossier précédent."},
    {"Forward again after going back.", "Avancer à nouveau après un retour en arrière."},
    {"Hide the Library (comma toggles it).", "Masquer la Bibliothèque (la virgule bascule l'affichage)."},
    {"How many rows of thumbnails the Library shows (1-4).", "Nombre de rangées de miniatures affichées par la Bibliothèque (1-4)."},
    {"Your projects (.sfproj) and recently opened projects.", "Vos projets (.sfproj) et projets récemment ouverts."},
    {"Models to start from or append as Parts: primitives and model files.",
     "Modèles de départ ou à ajouter en tant que Pièces: primitives et fichiers modèles."},
    {"Every brush: built-in, custom and .sfbrush files in your library.",
     "Tous les pinceaux: intégrés, personnalisés et fichiers .sfbrush de votre bibliothèque."},
    {"Brush alphas: built-in stamps and images in your Alphas folder.",
     "Alphas de pinceau: tampons intégrés et images de votre dossier Alphas."},
    {"Viewport materials: Studio and the Lit Spheres.", "Matériaux de la vue: Studio et les Lit Spheres."},
    {"Reference images: generate 3D, relief, inflate, project onto the model or use as an alpha.",
     "Images de référence: générer de la 3D, du relief, gonfler, projeter sur le modèle ou utiliser "
     "comme alpha."},
    {"Gaussian splat captures (.ply, .splat) to sculpt against.",
     "Captures de Gaussian splat (.ply, .splat) servant de guide pour sculpter."},
    {"Snapshots and the autosave, newest first.", "Instantanés et enregistrement automatique, les plus récents en premier."},
    {"Recently opened files of every kind.", "Fichiers récemment ouverts de tous types."},
    {"Add a folder of your own to the Library (shown at the root of every tab).",
     "Ajouter votre propre dossier à la Bibliothèque (affiché à la racine de chaque onglet)."},
    {"Browse projects, models, brushes, alphas, materials, images and splats. Double-click to load; Shift+double-click "
     "a model to append it as a Part; drag sideways to scrub.",
     "Parcourez projets, modèles, pinceaux, alphas, matériaux, images et splats. Double-cliquez pour "
     "charger; Shift+double-cliquez sur un modèle pour l'ajouter en tant que Pièce; faites glisser "
     "latéralement pour faire défiler."},

    // --- Pickers and brushes ---
    {"Brush picker", "Sélecteur de pinceau"},
    {"Alpha picker", "Sélecteur d'alpha"},
    {"Community brushes", "Pinceaux de la communauté"},
    {"Save to Library", "Enregistrer dans la Bibliothèque"},
    {"Strength", "Force"},
    {"Falloff", "Atténuation"},
    {"Name", "Nom"},

    // --- Common words and buttons ---
    {"Apply", "Appliquer"},
    {"Reset", "Réinitialiser"},
    {"Preview", "Aperçu"},
    {"Turntable, Orthographic, Floor grid, Flat shading and Unlit: the window is too short to show them as buttons here, so they wait in this list.", "Plateau tournant, Orthographique, Grille de sol, Ombrage plat et Sans éclairage: la fenêtre est "
     "trop petite pour les afficher sous forme de boutons ici, ils restent donc dans cette liste."},
    {"Unlit", "Sans éclairage"},
    {"Unlit view (on): the base colour alone, with no lighting, Lit Sphere or PBR shading, so painted colour reads exactly as stored. Works with vertex paint, texture paint and PBR; the mask and wireframe still draw. Saved with the project.", "Vue sans éclairage (activée): la couleur de base seule, sans éclairage, ombrage Lit Sphere ou "
     "PBR, afin que la couleur peinte apparaisse exactement telle qu'enregistrée. Fonctionne avec la "
     "peinture de sommets, la peinture de texture et le PBR; le masque et le fil de fer restent "
     "affichés. Enregistré avec le projet."},
    {"Preview detail", "Aperçu des détails"},
    {"Finish", "Terminer"},
    {"Close", "Fermer"},
    {"OK", "OK"},
    {"Yes", "Oui"},
    {"No", "Non"},
    {"Lock", "Verrouiller"},
    {"Live", "En direct"},
    {"Mean", "Moyenne"},
    {"Source", "Source"},
    {"Method", "Méthode"},
    {"Weight", "Poids"},
    {"Review", "Vérifier"},
    {"Network", "Réseau"},
    {"Contents", "Contenu"},
    {"Video", "Vidéo"},
    {"Surface", "Surface"},
    {"World", "Monde"},
    {"Vertex", "Sommet"},
    {"Front", "Avant"},
    {"Rear", "Arrière"},
    {"Sharpness", "Netteté"},
    {"Padding", "Marge"},
    {"Map size", "Taille de la carte"},
    {"Map Size", "Taille de la carte"},
    {"Output folder", "Dossier de sortie"},
    {"Output Folder", "Dossier de sortie"},
    {"Open in browser", "Ouvrir dans le navigateur"},
    {"Open Folder", "Ouvrir le dossier"},

    // --- Project: unsaved changes, recovery, updates ---
    {"Clear Recent", "Effacer les récents"},
    {"Autosave (min)", "Enregistrement automatique (min)"},
    {"Opening %s", "Ouverture de %s"},
    {"This can take a minute. If your system says the app is not responding, choose Wait.", "Cela peut prendre une minute. Si le système indique que l'application ne répond pas, choisissez « Attendre »."},
    {"Save changes to %s before continuing?", "Enregistrer les modifications apportées à %s avant de continuer?"},
    {"Your changes will be lost if you don't save them.", "Vos modifications seront perdues si vous ne les enregistrez pas."},
    {"Not saved yet: still finishing your strokes", "Pas encore enregistré : vos traits sont en cours de finition"},
    {"Not saved: cancelled", "Non enregistré : annulé"},
    {"Not saved: the last stroke is not finished", "Non enregistré : le dernier trait n'est pas terminé"},
    {"Not saved: the disk is full", "Non enregistré : le disque est plein"},
    {"%s was not replaced: another program has it open, or it is read-only. It is as it was.", "%s n'a pas été remplacé : un autre programme l'utilise, ou le fichier est en lecture seule. Il est resté tel quel."},
    {"Your work is saved beside it: %s", "Votre travail est enregistré à côté : %s"},
    {"Not Saved", "Non enregistré"},
    {"Don't Save", "Ne pas enregistrer"},
    {"SculptForge did not close normally last time.", "SculptForge ne s'est pas fermé normalement la dernière fois."},
    {"Restore the autosaved work?", "Restaurer le travail enregistré automatiquement?"},
    {"What happened is in sculptforge-previous.log (Help > Open log folder);",
     "Ce qui s'est passé se trouve dans sculptforge-previous.log (Aide > Ouvrir le dossier des journaux);"},
    {"please attach it if you report the problem.", "veuillez le joindre si vous signalez le problème."},
    {"Restore", "Restaurer"},
    {"Discard", "Ignorer"},
    {"SculptForge %s is available", "SculptForge %s est disponible"},
    {"(you have %s)", "(vous avez %s)"},
    {"What's new", "Nouveautés"},
    {"Download", "Télécharger"},
    {"Later", "Plus tard"},
    {"Skip this version", "Ignorer cette version"},
    {"Become a member", "Devenir membre"},
    {"Insiders will get each release about two weeks early, starting with SculptForge 2027.",
     "Les Insiders recevront chaque version environ deux semaines à l'avance, à partir de SculptForge 2027."},
    {"Checking", "Vérification"},
    {"This build gets its updates from your package manager.",
     "Cette version reçoit ses mises à jour depuis votre gestionnaire de paquets."},
    {"This app doesn't look for updates itself: new versions come from where you installed it.",
     "Cette appli ne cherche pas de mises à jour toute seule : les nouvelles versions arrivent de là où vous l'avez installée."},

    // --- Sculpt Timeline ---
    {"Sculpt Timeline", "Chronologie de sculpture"},
    {"Step %zu of %zu", "Étape %zu sur %zu"},
    {"Step %d: %s", "Étape %d: %s"},
    {"Save with project", "Enregistrer avec le projet"},
    {"Start of the history", "Début de l'historique"},
    {"Show the model here", "Afficher le modèle ici"},
    {"Sculpting from an earlier step starts a branch;\nthe later steps stay as a lane above.",
     "Sculpter depuis une étape antérieure crée une branche;\nles étapes ultérieures restent sous "
     "forme de piste au-dessus."},
    {"The history of the active Part (%zu steps up to the cursor) played as a turntable.",
     "L'historique de la Pièce active (%zu étapes jusqu'au curseur) lu comme un plateau tournant."},
    {"Length", "Durée"},
    {"Rendering timelapse", "Rendu du timelapse"},

    // --- Color, Vertex Paint, paint layers ---
    {"Fill", "Remplir"},
    {"Fill layer", "Remplir le calque"},
    {"Fill masked", "Remplir la zone masquée"},
    {"Line Gradient", "Dégradé linéaire"},
    {"End", "Fin"},
    {"Swap", "Intervertir"},
    {"Drag a line across the model.", "Tracez une ligne à travers le modèle."},
    {"Drag its ends to adjust. Enter keeps it, Esc takes it back.", "Faites glisser ses extrémités pour ajuster. Enter valide, Esc annule."},
    {"Swap the paint colour and the End colour.", "Intervertir la couleur de peinture et la couleur de Fin."},
    {"The colour at the end of the line. The start is the paint colour above.",
     "La couleur à la fin de la ligne. Le début correspond à la couleur de peinture ci-dessus."},
    {"Fade the paint colour out instead: the paint underneath shows through towards the end of the line.",
     "Faire fondre la couleur de peinture à la place: la peinture sous-jacente apparaît en "
     "transparence vers la fin de la ligne."},
    {"Drag a line across the model: the paint colour at its start runs into the End colour (or fades to "
     "clear) at its end, in screen space, into vertex paint or the texture. Drag either end to adjust it; "
     "Enter keeps it, Esc takes it back. Respects the mask; one undo step.",
     "Tracez une ligne à travers le modèle: la couleur de peinture au départ se fond dans la couleur "
     "de Fin (ou s'estompe jusqu'à la transparence) à son extrémité, dans l'espace écran, dans la "
     "peinture de sommets ou la texture. Faites glisser l'une ou l'autre extrémité pour l'ajuster; "
     "Enter valide, Esc annule. Respecte le masque; une seule étape d'annulation."},
    {"Fill the unmasked area (the whole mesh if nothing is masked)",
     "Remplir la zone non masquée (tout le maillage si rien n'est masqué)"},
    {"Cavity", "Cavité"},
    {"Darken creases and cavities (respects the mask)", "Assombrir les plis et cavités (respecte le masque)"},
    {"Background", "Arrière-plan"},
    {"Shading", "Ombrage"},
    {"Scene", "Scène"},
    {"Colour", "Couleur"},
    {"Base colour", "Couleur de base"},
    {"Paint brush (P)", "Pinceau de peinture (P)"},
    {"Paint into", "Peindre dans"},
    {"Paint layer", "Calque de peinture"},
    {"Painting on: %s", "Peinture sur: %s"},
    {"Painting on: texture, %s", "Peinture sur: texture, %s"},
    {"Layer channel", "Canal du calque"},
    {"Channel view", "Vue des canaux"},
    {"RGB while sculpting", "RVB pendant la sculpture"},
    {"Sculpt brushes also paint the colour", "Les pinceaux de sculpture peignent aussi la couleur"},
    {"Min Opacity", "Opacité min"},
    {"+ Add", "+ Ajout"},
    {"Group %d", "Groupe %d"},
    {"Group", "Groupe"},
    {"(Ctrl paints, Ctrl+Alt erases)", "(Ctrl peint, Ctrl+Alt efface)"},
    {"(Ctrl masks, Ctrl+Alt unmasks)", "(Ctrl masque, Ctrl+Alt démasque)"},

    // --- More actions (shelves, Quick Menu, palettes) ---
    {"Shelves", "Étagères"},
    {"Frame", "Cadrer"},
    {"Size at cursor", "Taille au curseur"},
    {"Intensity at cursor", "Intensité au curseur"},
    {"Colour intensity at cursor", "Intensité de la couleur au curseur"},
    {"Falloff at cursor", "Atténuation au curseur"},
    {"Last stroke", "Dernier trait"},
    {"Both sides (average)", "Les deux côtés (moyenne)"},
    {"Make Symmetric blends the two sides: each point moves halfway to where the other side mirrors it, then the result is copied across. Use it when neither side is the one to keep. The two sides may have different topology.", "Rendre symétrique fusionne les deux côtés : chaque point se déplace à mi-chemin de l'endroit où l'autre côté le reflète, puis le résultat est copié de l'autre côté. À utiliser quand aucun des deux côtés n'est celui à garder. Les deux côtés peuvent avoir une topologie différente."},
    {"To Surface", "Vers la surface"},
    {"Crop Box", "Boîte de recadrage"},
    {"Make Mesh", "Créer un maillage"},
    {"Delete Last", "Supprimer le dernier"},
    {"Make sculptable", "Rendre sculptable"},
    {"Sculpt to Splats", "Sculpt to Splats"},
    {"Preview Normal Map", "Aperçu de la carte de normales"},
    {"AA Off", "AA désactivé"},
    {"AA 2x", "AA 2x"},
    {"AA 4x", "AA 4x"},
    {"AA 8x", "AA 8x"},
    {"These settings save themselves.", "Ces réglages s'enregistrent automatiquement."},
    {"Pan X", "Pan X"},
    {"Pan Y", "Pan Y"},
    {"Roll", "Roulis"},
    {"Tilt", "Inclinaison"},
    {"Spin", "Rotation"},

    // --- Reshape > Stack (PanelDeform.cpp) ---
    {"Turn", "Tourner"},
    {"Bend", "Courber"},
    {"Twist", "Tordre"},
    {"Taper", "Effiler"},
    {"Shear", "Cisailler"},
    {"Round", "Arrondir"},
    {"Box", "Boîte"},
    {"Sag", "Affaisser"},
    {"Some of this Part is hidden. %s works on all of it.",
     "Une partie de cette Pièce est masquée. %s s'applique à sa totalité."},
    {"Unhide and continue", "Afficher et continuer"},
    {"Unhide everything first, so you see what changes. Undo brings it back.",
     "Affichez tout d'abord, afin de voir ce qui change. Annuler permet de revenir en arrière."},
    {"Masked only", "Masqué uniquement"},
    {"Merge only masked points, with each other; the rest of the Part stays as it is. Mask a seam or an area first. The points that would merge show on the model while you point at this or the distance.",
     "Fusionner uniquement les points masqués entre eux; le reste de la Pièce reste inchangé. Masquez "
     "d'abord une jointure ou une zone. Les points qui fusionneraient s'affichent sur le modèle "
     "lorsque vous pointez ici ou sur la distance."},
    {"Shape", "Forme"},
    {"Bend & Twist", "Courber et tordre"},
    {"Stack", "Pile"},
    {"Add step", "Ajouter une étape"},
    {"No steps yet: Add step", "Aucune étape pour l'instant: Ajouter une étape"},
    {"Direction", "Direction"},
    {"Keep volume", "Conserver le volume"},
    {"Repeat", "Répéter"},
    {"Apply Selected", "Appliquer la sélection"},
    {"Add a deformation to the stack: Transform (Move, Turn, Scale, Squash), Bend & Twist (Bend, Twist, Taper, Shear), Shape (Round, Box, Flatten, Sag, Depth) or Surface (Polish, Relax, Smooth, Balloon). The steps run in order on the whole Part.",
     "Ajouter une déformation à la pile: Transform (Move, Tourner, Échelle, Écraser), Courber et "
     "tordre (Courber, Tordre, Effiler, Cisailler), Forme (Arrondir, Boîte, Flatten, Affaisser, "
     "Profondeur) ou Surface (Polir, Relaxer, Smooth, Ballon). Les étapes s'exécutent dans l'ordre "
     "sur toute la Pièce."},
    {"Add the selected step again right after it (twice the twist, a second bend...).",
     "Ajouter à nouveau l'étape sélectionnée juste après celle-ci (deux fois la torsion, une deuxième "
     "courbure...)."},
    {"An axis the selected step works along (several: one after the other, or together for Move, Scale, Round and Box).",
     "Un axe selon lequel l'étape sélectionnée agit (plusieurs: l'un après l'autre, ou ensemble pour "
     "Move, Échelle, Arrondir et Boîte)."},
    {"Ease the step out toward the ends of the Part instead of an even change along it (a bend that curves most in the middle, a cut with a rounded edge).",
     "Atténuez l'étape vers les extrémités de la Pièce au lieu d'une modification uniforme le long de "
     "celle-ci (une courbure plus prononcée au milieu, une découpe avec une arête arrondie)."},
    {"Keep only the selected step on the Part (one undo step) and take it off the stack; the rest stay to edit.",
     "Ne conservez que l'étape sélectionnée sur la Pièce (une étape d'annulation) et retirez-la de la "
     "pile; le reste demeure modifiable."},
    {"Keep the stack's result on the Part (one undo step) and start a new stack. With Preview on, what you see is what stays.",
     "Conservez le résultat de la pile sur la Pièce (une étape d'annulation) et commencez une "
     "nouvelle pile. Avec Aperçu activé, ce que vous voyez est conservé."},
    {"Show the stack on the Part as you edit it. It is applied for real (one undo step), so it saves and exports like any change; Reset takes it back.",
     "Affichez la pile sur la Pièce pendant que vous la modifiez. Elle est réellement appliquée (une "
     "étape d'annulation), elle s'enregistre et s'exporte donc comme toute modification; "
     "Réinitialiser l'annule."},
    {"Take the preview back off the Part and empty the stack.", "Retirez l'aperçu de la Pièce et videz la pile."},
    {"Take the selected step off the stack.", "Retirez l'étape sélectionnée de la pile."},
    {"Which way the step bends or leans, in degrees around its axis: 0 is toward +Y (toward +X for the Y axis).",
     "Sens dans lequel l'étape s'incline ou se courbe, en degrés autour de son axe: 0 est vers +Y "
     "(vers +X pour l'axe Y)."},
    {"Uniform",
     "Uniforme"},
    {"Resizing one side resizes the others in proportion, keeping the Part's shape.",
     "Redimensionner un côté redimensionne les autres proportionnellement, en conservant la forme de "
     "la Pièce."},
    {"The active Part's width (X), height (Y) and depth (Z) in scene units. Drag, or double-click and type an exact value: the Part resizes about its centre (one undo step). With Uniform, the other sides follow in proportion.",
     "Largeur (X), hauteur (Y) et profondeur (Z) de la Pièce active en unités de scène. Faites "
     "glisser, ou double-cliquez et saisissez une valeur exacte: la Pièce se redimensionne autour de "
     "son centre (une étape d'annulation). Avec Uniforme, les autres côtés suivent "
     "proportionnellement."},
    // --- Extract, Project, Deformation ---
    {"Edge Smooth", "Lissage d'arêtes"},
    {"Edge Smooth %.0f", "Lissage d'arêtes %.0f"},
    {"Corners", "Coins"},
    {"Border", "Bordure"},
    {"Parts too", "Pièces aussi"},
    {"This Part", "Cette Pièce"},
    {"Every Part follows the scene's material again: one material for the whole scene, as before any Part had its own.", "Chaque Pièce suit à nouveau le matériau de la scène : un seul matériau pour toute la scène, comme avant qu'une Pièce n'ait le sien."},
    {"Pick a material for the active Part alone: chrome eyes in a clay head. The other Parts keep the scene's material; the Scene tile puts the Part back on it. Saved in the project.", "Choisissez un matériau pour la Pièce active uniquement : des yeux chromés dans une tête en argile. Les autres Pièces conservent le matériau de la scène ; la tuile Scène y réassigne la Pièce. Enregistré dans le projet."},
    {"Pick the material every Part is shaded with (Parts with a material of their own keep it).", "Choisissez le matériau avec lequel chaque Pièce est ombrée (les Pièces ayant leur propre matériau le conservent)."},
    {"Scene material", "Matériau de la Scène"},
    {"Scene material for every Part", "Matériau de la Scène pour chaque Pièce"},
    {"The active Part follows the scene's material again (the material picker's Scene | This Part gives a Part a Lit Sphere of its own). Saved in the project.", "La Pièce active suit à nouveau le matériau de la scène (l'option Scène | Cette Pièce du sélecteur de matériau donne à une Pièce sa propre Lit Sphere). Enregistré dans le projet."},
    {"The active Part follows the scene's material again (the one shown here).", "La Pièce active suit à nouveau le matériau de la scène (celui affiché ici)."},
    {"Use for the whole scene", "Utiliser pour toute la Scène"},
    {"Use for this Part only", "Utiliser pour cette Pièce uniquement"},
    {"Move along normals", "Déplacer selon les normales"},
    {"Mirror left and right", "Symétrie gauche et droite"},
    {"Flip X", "Inverser X"},
    {"Flip Y", "Inverser Y"},
    {"Flip Z", "Inverser Z"},
    {"Swap Y/Z", "Intervertir Y/Z"},
    {"Squash", "Écraser"},
    {"Fit plane", "Ajuster au plan"},
    {"Edge Fade", "Fondu des arêtes"},
    {"Base Smoothing", "Lissage de base"},
    {"All pieces", "Toutes les pièces"},
    {"Face loops", "Boucles de faces"},
    {"Low-poly", "Low-poly"},
    {"Base mesh", "Maillage de base"},

    // --- Bake ---
    {"Baking", "Bake"},
    {"AO rays", "Rayons AO"},
    {"AO reach", "Portée AO"},
    {"Auto distance", "Distance auto"},
    {"Max Frontal Distance", "Distance frontale max"},
    {"Max Rear Distance", "Distance arrière max"},
    {"Normal map convention", "Convention de carte de normales"},
    {"Export preset", "Préréglage d'exportation"},
    {"EXR displacement", "Déplacement EXR"},
    {"UV view", "Vue UV"},

    // --- Facial shapes, Make sculptable, phone, splats ---
    {"Generate Facial Shapes", "Générer les formes faciales"},
    {"Record face take", "Enregistrer la prise faciale"},
    {"Play Take", "Lire la prise"},
    {"Load Take", "Charger la prise"},
    {"Bake Take", "Bake de la prise"},
    {"Clear Baked Take", "Effacer le bake de la prise"},
    {"Cancel Bake", "Annuler le bake"},
    {"Take", "Prise"},
    {"Live axes", "Axes en direct"},
    {"Landmarks", "Repères"},
    {"Place Landmarks", "Placer les repères"},
    {"Auto Landmarks", "Repères auto"},
    {"Clear Landmarks", "Effacer les repères"},
    {"Place by hand", "Placer manuellement"},
    {"Good enough - stop", "Suffisant - arrêter"},
    {"Try a test head", "Essayer une tête de test"},
    {"Face test", "Test de visage"},
    {"From scan", "Depuis le scan"},
    {"Keep scan", "Conserver le scan"},
    {"Generate from a photo at once", "Générer tout de suite d'une photo"},
    {"Capture from view", "Capturer depuis la vue"},
    {"Pairing code", "Code d'association"},
    {"QR code", "Code QR"},
    {"Unreal is on another computer", "Unreal est sur un autre ordinateur"},
    {"Receive automatically", "Recevoir automatiquement"},
    {"Update after each stroke", "Mettre à jour après chaque trait"},
    {"Record a video of the run (needs ffmpeg)", "Enregistrer une vidéo (ffmpeg requis)"},
    {"Choose Brush", "Choisir le pinceau"},
    {"Choose COLMAP", "Choisir COLMAP"},
    {"Photos Folder", "Dossier des photos"},
    {"Find again", "Rechercher à nouveau"},

    // --- VDM, Kelvinlet, brush editing ---
    {"Create VDM", "Créer un VDM"},
    {"Load VDM", "Charger un VDM"},
    {"New VDM Plane", "Nouveau plan VDM"},
    {"VDM name", "Nom du VDM"},
    {"Plane Res", "Rés. du plan"},
    {"Normal tilt", "Inclinaison des normales"},
    {"Detail Clone", "Clonage de détails"},
    {"Clone Spacing", "Espacement du clonage"},
    {"Clone follows stroke", "Le clonage suit le trait"},
    {"Drape", "Draper"},
    {"Cloth in one place: how the Cloth brush behaves while you sculpt, and dropping a whole Part as fabric.", "Le tissu réuni au même endroit: comportement du pinceau Cloth pendant la sculpture et retombée "
     "d'une Pièce entière comme tissu."},
    {"Cloth brush", "Pinceau Cloth"},
    {"Fabric, gravity and folds for the brush on the shelf: drag, push or settle cloth by hand.", "Tissu, gravité et plis pour le pinceau sur l'étagère: faites glisser, poussez ou stabilisez le "
     "tissu à la main."},
    {"Drape a Part", "Draper une Pièce"},
    {"Lets the active Part fall as cloth until it rests on the other Parts (a shirt on a body).", "Laisse la Pièce active tomber comme un tissu jusqu'à ce qu'elle repose sur les autres Pièces "
     "(une chemise sur un corps)."},
    {"Cloth settings...", "Réglages de Cloth..."},
    {"Opens Tool > Cloth: the Cloth brush settings and Drape together in one place.", "Ouvre Outil > Cloth: les réglages du pinceau Cloth et Draper réunis au même endroit."},
    {"Quad Remesh is in Remesh",
     "Quad Remesh est dans Remailler"},
    {"A thin part of the sculpt (a tip or a strand) may be missing from the result. Undo to compare.",
     "Une partie fine de la sculpture (une pointe ou une mèche) manque peut-être dans le résultat. Annulez pour comparer."},
    {"The open edge of the result has a small nick: look along the rim. Undo to compare.",
     "Le bord ouvert du résultat a une petite entaille: regardez le long du bord. Annulez pour comparer."},
    {"Open Remesh",
     "Ouvrir Remailler"},
    {"Quad Remesh, its Target Quads and options and the Quad Remesh Guides brush are in Tool > Remesh, next to Voxel Remesh. This opens it.",
     "Quad Remesh, ses Target Quads et options et le pinceau Quad Remesh Guides se trouvent dans Outil > Remesh, à côté de Voxel Remesh. Ceci l'ouvre."},
    {"Drops the active Part as cloth under gravity until it rests on the other Parts. It shows live; at rest the result is kept as one undo step.", "Fait tomber la Pièce active comme un tissu sous l'effet de la gravité jusqu'à ce qu'elle repose "
     "sur les autres Pièces. L'effet s'affiche en direct; au repos, le résultat est conservé comme "
     "une étape d'annulation."},
    {"How big the sculpt is in real life: 1 when it is modelled at real size (a SculptForge unit is a metre). A body 2 units tall that should be a 1.8 m person: 1.11. Cloth drapes by real size. The value was guessed from the size of the scene (centimetres above 20 units, millimetres above 600); move it to set it yourself.", "Taille réelle de la sculpture: 1 lorsqu'elle est modélisée à taille réelle (une unité "
     "SculptForge équivaut à un mètre). Un corps de 2 unités devant représenter une personne de 1.8 "
     "m: 1.11. Cloth drape selon la taille réelle. La valeur a été estimée d'après la taille de la "
     "scène (centimètres au-dessus de 20 unités, millimètres au-dessus de 600); déplacez-la pour la "
     "régler vous-même."},
    {"How the cloth hangs: Silk flows into many fine folds, Cotton medium ones, Denim holds broad folds, Leather barely folds.", "Façon dont le tissu retombe: Silk forme de nombreux plis fins, Cotton des plis moyens, Denim "
     "maintient de larges plis, Leather plisse à peine."},
    {"Masked areas hold still, like pins (a waistband, a collar).", "Les zones masquées restent immobiles, comme des épingles (une ceinture, un col)."},
    {"From view", "Depuis la vue"},
    {"Gusts", "Rafales"},
    {"Gusts %.0f%%", "Rafales %.0f%%"},
    {"How hard the air blows on the cloth, in metres per second: 0 none, 3 a breeze, 8 makes flags fly, 15 is hard to walk in. It pushes on the cloth's face and skims along it. Change it while the simulation runs, too.", "Force avec laquelle l'air souffle sur le tissu, en mètres par seconde: 0 aucun, 3 une brise, 8 "
     "fait flotter les drapeaux, 15 rend la marche difficile. Il pousse sur la face du tissu et "
     "glisse le long de celle-ci. Modifiez-la également pendant l'exécution de la simulation."},
    {"How much the wind varies from place to place and moment to moment: the cloth ripples and flaps and never quite settles, so press Keep at the frame you like (it stops by itself after a minute).", "Variation du vent d'un endroit à l'autre et d'un instant à l'autre: le tissu ondule et claque "
     "sans jamais se stabiliser tout à fait, appuyez donc sur Conserver à l'image souhaitée (il "
     "s'arrête de lui-même après une minute)."},
    {"Lift", "Portance"},
    {"Lift %.0f deg", "Portance %.0f deg"},
    {"Points the wind away from you: it blows from the camera toward the model (heading and lift).", "Oriente le vent à l'opposé de vous: il souffle de la caméra vers le modèle (cap et portance)."},
    {"Tilts the wind up from level (a skirt lifts) or down, in degrees.", "Incline le vent vers le haut par rapport à l'horizontale (une jupe se soulève) ou vers le bas, "
     "en degrés."},
    {"Toward", "Direction"},
    {"Toward %.0f deg", "Direction %.0f deg"},
    {"Where the wind blows toward, as a heading: 0 is away from the front view, 90 to the right, 180 toward it.", "Direction vers laquelle souffle le vent, sous forme de cap: 0 s'éloigne de la vue de face, 90 "
     "vers la droite, 180 vers celle-ci."},
    {"Wind", "Vent"},
    {"Wind %.1f m/s", "Vent %.1f m/s"},
    {"Pins from mask", "Épingles depuis le masque"},
    {"Resume", "Reprendre"},
    {"Simulate", "Simuler"},
    {"The cloth falls onto the other visible Parts and rests on them (a shirt on a body).", "Le tissu tombe sur les autres Pièces visibles et repose sur celles-ci (une chemise sur un corps)."},
    {"Units per metre", "Unités par mètre"},
    {"Units per metre %.2f", "Unités par mètre %.2f"},
    {"Cloth", "Cloth"},
    {"Cloth brush: pick it from the brush shelf. Masked areas hold still, like pins.", "Pinceau Cloth: choisissez-le sur l'étagère de pinceaux. Les zones masquées restent immobiles, "
     "comme des épingles."},
    {"Cloth mode", "Mode Cloth"},
    {"Collide with other Parts", "Collision avec les autres Pièces"},
    {"Cotton", "Cotton"},
    {"Denim", "Denim"},
    {"Drag", "Drag"},
    {"Drag: the surface under the brush follows the stroke as fabric, folding where it bunches up. Push: presses it in along the surface (Alt pulls it out) and the cloth around follows. Settle: only gravity, the surface under the brush sags and drapes over what is below it. Grab: the cloth where the stroke starts is held and follows the brush, the rest trails and folds. Expand and Pinch: spread the cloth out from the brush centre or gather it in (Alt swaps). Inflate: adds fabric under the brush so it balloons out and wrinkles (Alt takes fabric away).", "Drag: la surface sous le pinceau suit le trait comme du tissu, en plissant là où elle "
     "s'accumule. Push: l'enfonce le long de la surface (Alt l'extrait) et le tissu environnant suit. "
     "Settle: gravité uniquement, la surface sous le pinceau s'affaisse et drape sur ce qui se trouve "
     "en dessous. Grab: le tissu où commence le trait est maintenu et suit le pinceau, le reste "
     "traîne et plisse. Expand et Pinch: étalent le tissu depuis le centre du pinceau ou le "
     "rassemblent (Alt permute). Inflate: ajoute du tissu sous le pinceau pour qu'il gonfle et se "
     "froisse (Alt retire du tissu)."},
    {"Fabric", "Tissu"},
    {"Gravity", "Gravité"},
    {"Gravity %.0f", "Gravité %.0f"},
    {"How much of the surface around the brush is simulated, in brush radii. Further out stays put. More reach lets folds travel further and costs more.", "Portion de la surface autour du pinceau qui est simulée, en rayons de pinceau. Plus loin, elle "
     "reste immobile. Une plus grande portée permet aux plis de se propager plus loin et coûte plus "
     "cher."},
    {"How the cloth folds: Silk makes many fine folds, Cotton medium ones, Denim broad ones and Leather a few wide, stiff ones.", "Façon dont le tissu plisse: Silk forme de nombreux plis fins, Cotton des plis moyens, Denim de "
     "larges plis et Leather quelques plis larges et rigides."},
    {"Leather", "Leather"},
    {"Pulls the simulated cloth down (world down) while you drag, so folds hang. 0 keeps Drag and Push in place; Settle always uses at least 50.", "Tire le tissu simulé vers le bas (bas du monde) pendant que vous faites glisser, afin que les "
     "plis pendent. 0 maintient Drag et Push en place; Settle utilise toujours au moins 50."},
    {"Push", "Push"},
    {"Reach", "Portée"},
    {"Reach %.1f", "Portée %.1f"},
    {"Settle", "Settle"},
    {"Grab", "Grab"},
    {"Expand", "Expand"},
    {"Pinch", "Pinch"},
    {"Soft body", "Corps souple"},
    {"Soft body %.0f", "Corps souple %.0f"},
    {"Self-collision", "Auto-collision"},
    {"0: the cloth stays where the brush leaves it. Higher: it springs back toward its shape at the start of the stroke, like a stuffed or elastic surface.", "0: le tissu reste là où le pinceau le laisse. Plus élevé: il revient élastiquement vers sa "
     "forme au début du trait, comme une surface rembourrée ou élastique."},
    {"Folds push against each other instead of passing through. A little slower on big regions.", "Les plis se repoussent mutuellement au lieu de se traverser. Un peu plus lent sur les grandes zones."},
    {"Silk", "Silk"},
    {"Simulation steps per dab: more is softer and settles further, but slower.", "Étapes de simulation par touche: une valeur plus élevée est plus souple et drape davantage, "
     "mais est plus lente."},
    {"Steps", "Étapes"},
    {"Steps %d", "Étapes %d"},
    {"The cloth rests on the other visible Parts instead of passing through them (a shirt on a body).", "Le tissu repose sur les autres Pièces visibles au lieu de les traverser (une chemise sur un corps)."},
    {"Refine the selected brush", "Affiner le pinceau sélectionné"},
    {"Preset amount", "Quantité du préréglage"},
    {"preset amount", "quantité du préréglage"},
    {"Reset to 1", "Réinitialiser à 1"},
    {"Scatter", "Disséminer"},
    {"Loop", "Boucle"},
    {"Letter index", "Index des lettres"},
    {"Load image", "Charger l'image"},
    {"Invert loaded image", "Inverser l'image chargée"},
    {"Dark is high", "Le sombre est haut"},
    // --- App.cpp (tools/i18n/coverage.py) ---
    {"Strokes go into the base shape, not a layer.", "Les traits s'appliquent à la forme de base, pas à un calque."},
    {"Select to sculpt into this layer. With subdivision levels, record at any level: a layer keeps its own detail on every level and follows Lower Level / Higher Level and Add Level.", "Sélectionnez pour sculpter dans ce calque. Avec les niveaux de subdivision, enregistrez à "
     "n'importe quel niveau: un calque conserve ses propres détails à chaque niveau et suit Niveau "
     "inférieur / Niveau supérieur et Ajouter un niveau."},
    {"Animate this blend shape 0 -> 1 -> 0 (Stop sets it back to 1).",
     "Animer cette forme de fusion 0 -> 1 -> 0 (Arrêter la rétablit à 1)."},
    {"Delete this layer on every subdivision level (undoable).",
     "Supprimer ce calque sur tous les niveaux de subdivision (annulable)."},
    {"How strongly the layer shows: 0 = off, 1 = as sculpted. One weight for every subdivision level.",
     "Intensité d'affichage du calque: 0 = désactivé, 1 = comme sculpté. Un poids pour chaque niveau "
     "de subdivision."},
    {"Add a sculpt layer with the name typed beside it; strokes go into it.",
     "Ajoutez un calque de sculpture avec le nom saisi à côté; les traits s'y appliquent."},
    {"Hugging Face token", "Jeton Hugging Face"},
    {"Free at huggingface.co/settings/tokens (read access). Raises the free daily allowance in Generate 3D, and "
     "TRELLIS.2 needs it. Empty = the HF_TOKEN environment variable.",
     "Gratuit sur huggingface.co/settings/tokens (accès en lecture). Augmente le quota quotidien "
     "gratuit dans Générer en 3D, et TRELLIS.2 en a besoin. Vide = variable d'environnement HF_TOKEN."},
    {"Load a built-in test capture (a stylised head as Gaussian splats, with a few floaters) to try Make sculptable "
     "without a scan of your own. splat_test_capture kind=object loads a mug instead.",
     "Chargez une capture de test intégrée (une tête stylisée en Gaussian splats, avec quelques "
     "éléments flottants) pour essayer Rendre sculptable sans votre propre scan. splat_test_capture "
     "kind=object charge un mug à la place."},
    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Fill Holes", "Remplir les trous"},
    {"Cap every open boundary of the active Part (a hole, an open bottom, the rim of an extracted shell) with a new "
     "patch sized like the polygons around it, so remeshing and sculpting see a closed surface. The rest of the Part "
     "stays as it is; the patches get a face group of their own (#103).",
     "Bouchez chaque bord ouvert de la Pièce active (un trou, un fond ouvert, le rebord d'une coque "
     "extraite) avec une nouvelle pièce dimensionnée comme les polygones voisins, afin que le "
     "remaillage et la sculpture voient une surface fermée. Le reste de la Pièce demeure tel quel; "
     "les raccords reçoivent leur propre groupe de faces (#103)."},
    {"Add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "Ajoutez un niveau de subdivision: quatre fois plus de polygones, et les niveaux inférieurs sont "
     "conservés, vous permettant de redescendre pour modeler les grandes formes et de remonter vers "
     "les détails. Les quads restent des quads (Catmull-Clark). Lisser désactivé subdivise sans "
     "lisser."},
    {"Smooth the next new level (on by default). Off: the new level keeps the hard edges and flat faces of the one below.", "Lisser le prochain nouveau niveau (activé par défaut). Désactivé: le nouveau niveau conserve "
     "les arêtes vives et les faces planes du niveau inférieur."},
    {"Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept.",
     "Descendre d'un niveau de subdivision (moins de polygones, pour les grandes formes). Le détail "
     "des niveaux supérieurs est conservé."},
    {"Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along.",
     "Monter d'un niveau de subdivision (plus de polygones, pour les détails). Les modifications "
     "effectuées en dessous entraînent les détails."},
    {"Store the surface above the highest level as micro displacements: hundreds of millions of sculptable triangles "
     "in a fraction of the memory (300M take about 0.4 GB). The Micro slider sets how fine.",
     "Stockez la surface au-dessus du niveau le plus élevé sous forme de micro-déplacements: des "
     "centaines de millions de triangles sculptables dans une fraction de la mémoire (300M prennent "
     "environ 0.4 GB). Le curseur Micro règle la finesse."},
    {"Turn the micro level into a regular mesh in a new Part (for export or tools that need real geometry).",
     "Convertissez le niveau micro en maillage standard dans une nouvelle Pièce (pour l'exportation "
     "ou les outils nécessitant une géométrie réelle)."},
    {"Write the micro level as a 32-bit EXR displacement map over the base UVs (next to the project).",
     "Écrivez le niveau micro sous forme de carte de déplacement EXR 32 bits sur les UV de base (à "
     "côté du projet)."},
    {"Sculpting: %s", "Sculpture: %s"},
    {"No Part under the cursor", "Aucune Pièce sous le curseur"},
    {"Sculpt the Part under the cursor", "Sculpter la Pièce sous le curseur"},
    {"Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). "
     "The same key as Blender's; Preferences > Hotkeys changes it.",
     "Faites de la Pièce sous le pointeur celle que vous sculptez, sans déplacer la vue (chaque Pièce "
     "conserve son masque). La même touche que dans Blender; Préférences > Raccourcis la modifie."},
    {"Duplicate folder", "Dupliquer le dossier"},
    {"Duplicate on drag", "Dupliquer en glissant"},
    {"Duplicate together", "Dupliquer ensemble"},
    {"Each drag of a handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a handle does the same once, without this switch.", "Chaque glissement d'une poignée copie d'abord la partie non masquée dans la Pièce (un nouveau groupe de faces ; l'original reste en place, masqué) et déplace la copie. Ctrl+glisser une poignée fait la même chose une fois, sans cet interrupteur."},
    {"Grow visible", "Étendre le visible"},
    {"Shrink visible", "Réduire le visible"},
    {"Hide edge loop", "Masquer la boucle d'arêtes"},
    {"Point at an edge and press the key (Ctrl+Shift+E): the loop of faces running through that edge is hidden. Or click this, then click or tap edges; click it again or press Esc to stop. With symmetry on, the mirrored loop too. One undo step each.", "Pointez une arête et appuyez sur la touche (Ctrl+Shift+E) : la boucle de faces qui passe par cette arête est masquée. Ou cliquez ici, puis cliquez ou touchez des arêtes ; recliquez ou appuyez sur Échap pour arrêter. Avec la symétrie activée, la boucle miroir aussi. Une étape d'annulation à chaque fois."},
    {"Show edge loop", "Afficher la boucle d'arêtes"},
    {"Point at an edge on the hidden part's border and press the key (Ctrl+Alt+Shift+E): the hidden loop just beyond it comes back. Or click this, then click or tap border edges; click it again or press Esc to stop. One undo step each.", "Pointez une arête au bord de la partie masquée et appuyez sur la touche (Ctrl+Alt+Shift+E) : la boucle masquée juste au-delà réapparaît. Ou cliquez ici, puis cliquez ou touchez des arêtes du bord ; recliquez ou appuyez sur Échap pour arrêter. Une étape d'annulation à chaque fois."},
    {"Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry on, the mirrored side grows too. One undo step.", "Affiche un anneau de faces de plus autour de la partie visible (Ctrl+]) ; appuyez de nouveau pour continuer vers l'extérieur. Avec la symétrie activée, le côté miroir s'étend aussi. Une étape d'annulation."},
    {"Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step.", "Masque l'anneau de faces le plus externe de la partie visible (Ctrl+[) ; appuyez de nouveau pour continuer vers l'intérieur (annule ce qu'Étendre le visible a ajouté). Avec la symétrie activée, le côté miroir se réduit aussi. Une étape d'annulation."},
    {"Grow by groups", "Étendre par groupes"},
    {"Shrink by groups", "Réduire par groupes"},
    {"Show the whole face groups next to the shown part, one ring a press (isolate a group, then grow to its neighbours). One undo step.", "Affiche les groupes de faces entiers voisins de la partie affichée, un anneau par clic (isolez un groupe, puis étendez à ses voisins). Une étape d'annulation."},
    {"Hide the shown face groups that touch the hidden part, one ring a press (takes back what Grow by groups added). One undo step.", "Masque les groupes de faces affichés qui touchent la partie masquée, un anneau par clic (annule ce qu'Étendre par groupes a ajouté). Une étape d'annulation."},
    {"Duplicate Part", "Dupliquer la Pièce"},
    {"Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's "
     "right-click menu).",
     "Copiez la Pièce active, avec ses calques et attributs, et rendez la copie active (également "
     "dans le menu contextuel de la liste des Pièces)."},
    {"Make a shell from the masked part of the Part (a helmet, a strap, clothing), shown as a preview below it. "
     "Change Thickness, Edge Smooth, Both Sides, Corners or Border and it updates; Accept keeps it as a new Part.",
     "Créez une coque à partir de la partie masquée de la Pièce (un casque, une lanière, un "
     "vêtement), affichée comme un aperçu en dessous. Modifiez Épaisseur, Lissage d'arêtes, Deux "
     "côtés, Coins ou Bordure et elle se met à jour; Accepter la conserve comme nouvelle Pièce."},
    {"Keep the Extract preview as a new Part below this one. Ctrl+Z takes it away again.",
     "Conservez l'aperçu d'Extraire comme une nouvelle Pièce sous celle-ci. Ctrl+Z l'annule."},
    {"Grow the extracted shell both inward and outward from the surface, instead of outward only.",
     "Développez la coque extraite vers l'intérieur et vers l'extérieur de la surface, au lieu de "
     "l'extérieur uniquement."},
    {"Triangle corners: where the extracted edge turns sharply, the rim is made of triangles instead of quads.",
     "Coins triangulaires: là où l'arête extraite tourne brusquement, le bord est constitué de "
     "triangles au lieu de quads."},
    {"Triangle border: the whole rim of the extracted shell is made of triangles instead of quads.",
     "Bordure triangulaire: tout le rebord de la coque extraite est constitué de triangles au lieu de "
     "quads."},
    {"Mirror the + side of the Part onto the - side across the chosen axis and weld the seam into one watertight "
     "mesh. Face Groups and vertex paint come along. To keep the other side, Symmetry > Mirror first.",
     "Appliquez le côté + de la Pièce en miroir sur le côté - selon l'axe choisi et soudez la "
     "jonction en un maillage étanche. Les groupes de faces et la peinture de sommets sont conservés. "
     "Pour conserver l'autre côté, utilisez d'abord Symétrie > Symétrie."},
    {"+ to -",
     "+ vers -"},
    {"- to +",
     "- vers +"},
    {"Copies the side you sculpted last onto the other.",
     "Copie le côté sculpté en dernier sur l'autre."},
    {"Make Symmetric copies the + side onto the - side (X: the model's left onto its right).",
     "Make Symmetric copie le côté + sur le côté - (X : la gauche du modèle sur sa droite)."},
    {"Make Symmetric copies the - side onto the + side (X: the model's right onto its left).",
     "Make Symmetric copie le côté - sur le côté + (X : la droite du modèle sur sa gauche)."},
    {"Make Symmetric keeps the side you sculpted last and copies it onto the other. Until you have sculpted this Part, the + side is used.",
     "Make Symmetric garde le côté sculpté en dernier et le copie sur l'autre. Tant que cette Partie n'a pas été sculptée, le côté + est utilisé."},
    {"Mirror one side of the Part onto the other across the chosen axis and weld the seam into one watertight mesh. The arrows beside it pick which side is copied: + to -, - to +, or the side you sculpted last. Face Groups and vertex paint come along.",
     "Reflète un côté de la Partie sur l'autre à travers l'axe choisi et soude la jonction en un maillage étanche. Les choix à côté indiquent le côté copié : + vers -, - vers + ou le dernier sculpté. Les groupes de faces et la peinture de sommets suivent."},
    {"Sculpt this Part once: until then + is copied onto -.",
     "Sculptez cette Partie une fois : d'ici là, + est copié sur -."},
    {"Visible Parts", "Pièces visibles"},
    {"Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.",
     "Miroir ne retourne que cette Pièce, ou toutes les Pièces visibles autour du même plan pour que les yeux suivent la tête."},
    {"Other Parts go with this one (Eyes, linked copies): pick Visible Parts to mirror them too.",
     "D'autres Pièces vont avec celle-ci (yeux, copies liées) : choisissez Pièces visibles pour les retourner aussi."},
    {"Flip the Part across the chosen axis, through the origin (the plane symmetry and Make Symmetric use).", "Retournez la Pièce selon l'axe choisi, en passant par l'origine (le plan utilisé par la "
     "symétrie et Rendre symétrique)."},
    {"An axis Make Symmetric mirrors across (several: one after the other).", "Axe selon lequel Rendre symétrique applique le miroir (plusieurs: l'un après l'autre)."},
    {"An axis Mirror flips along (several: one after the other).",
     "Axe le long duquel Miroir retourne (plusieurs: l'un après l'autre)."},
    {"New from Starter Mesh...", "Nouveau depuis le maillage de base..."},
    {"Start from a base mesh: human head, bust, full body, hand, foot, ear, eye, stylised and creature heads, torso, "
     "or a bevelled box, cylinder, capsule or ring (Library > Tool > Starter meshes).",
     "Commencez à partir d'un maillage de base: tête humaine, buste, corps entier, main, pied, "
     "oreille, oeil, têtes stylisées et de créatures, torse, ou boîte biseautée, cylindre, capsule ou "
     "anneau (Bibliothèque > Outil > Maillages de base)."},
    {"Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats.",
     "Ouvrez un projet (.sfproj), un modèle (.obj, .glb, .fbx, .stl, .ply, .usd ...) ou des splats."},
    {"Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time.",
     "Enregistrez le projet (.sfproj: chaque Pièce, calque, pinceau et réglage). Demande un nom la "
     "première fois."},
    {"Save the project under a new name.", "Enregistrez le projet sous un nouveau nom."},
    {"Save Visible Parts As...", "Enregistrer les Pièces visibles..."},
    {"Save a copy of the project (.sfproj) with only the visible Parts, and their materials and layers. The open project stays as it is.",
     "Enregistrez une copie du projet (.sfproj) avec uniquement les Pièces visibles, ainsi que leurs "
     "matériaux et calques. Le projet ouvert reste tel quel."},
    {"Export the model as glTF binary, with sculpt layers as blend shapes (morph targets).",
     "Exportez le modèle au format binaire glTF, avec les calques de sculpture comme formes de fusion "
     "(cibles morphologiques)."},
    {"Save the visible Parts as one binary STL, for 3D printing.",
     "Enregistrez les Pièces visibles sous forme d'un fichier binaire STL, pour l'impression 3D."},
    {"Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution).",
     "Exportez un fichier FBX prêt pour le jeu et importez-le dans l'éditeur Unreal en cours "
     "d'exécution (exécution distante Python)."},
    {"Send the visible Parts back to Blender (the SculptForge add-on): objects that came from Blender update in "
     "place, keeping their transform, materials and modifiers; new Parts become new objects.",
     "Renvoyez les Pièces visibles vers Blender (l'extension SculptForge): les objets provenant de "
     "Blender se mettent à jour sur place, en conservant leurs transformations, matériaux et "
     "modificateurs; les nouvelles Pièces deviennent de nouveaux objets."},
    {"Load what Blender last sent with the add-on's Send to SculptForge. Each object updates its Part (undoable) or "
     "becomes a new one; this happens by itself while Receive automatically is on.",
     "Chargez ce que Blender a envoyé en dernier avec Envoyer vers SculptForge de l'extension. Chaque "
     "objet met à jour sa Pièce (annulable) ou en devient une nouvelle; cela se produit "
     "automatiquement lorsque Recevoir automatiquement est activé."},
    {"Send to Maya", "Envoyer vers Maya"},
    {"Send the visible Parts to Maya (OBJ with quads and UVs) through the exchange folder you chose; Get from "
     "SculptForge on Maya's SculptForge shelf loads them, replacing the objects they came from by name.",
     "Envoyez les Pièces visibles vers Maya (OBJ avec quads et UV) via le dossier d'échange que vous "
     "avez choisi; Obtenir depuis SculptForge sur l'étagère SculptForge de Maya les charge, en "
     "remplaçant par leur nom les objets dont elles proviennent."},
    {"Get from Maya", "Obtenir depuis Maya"},
    {"Load what Maya last sent with the shelf's Send to SculptForge. Each object replaces the Part with its name "
     "(undoable) or becomes a new one.",
     "Chargez ce que Maya a envoyé en dernier avec Envoyer vers SculptForge de l'étagère. Chaque "
     "objet remplace la Pièce portant son nom (annulable) ou en devient une nouvelle."},
    {"Exchange folder...", "Dossier d'échange..."},
    {"Choose the folder SculptForge and Maya exchange meshes through (pick the same one in Maya's shelf script). "
     "SculptForge reads and writes only there: when you send or get, and when Maya sends while Get automatically is on.",
     "Choisissez le dossier par lequel SculptForge et Maya échangent les maillages (choisissez le "
     "même dans le script d'étagère de Maya). SculptForge lit et écrit uniquement à cet emplacement: "
     "lorsque vous envoyez ou obtenez, et lorsque Maya envoie pendant qu'Obtenir automatiquement est "
     "activé."},
    {"Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file.",
     "Ajoutez le pinceau du presse-papiers: un code de pinceau partagé, ou le texte d'un fichier .sfbrush."},
    {"Every brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and alpha while you work. This "
     "saves the current brush's, so it starts with them every time SculptForge opens.",
     "Chaque pinceau conserve ses propres Taille, Intensité, Atténuation, Intensité de couleur, trait "
     "et alpha pendant votre travail. Cela enregistre ceux du pinceau actif, pour qu'il démarre avec "
     "chaque fois que SculptForge s'ouvre."},
    {"Put the current brush's Size, Intensity, Falloff, Colour intensity, stroke and alpha back to the values "
     "SculptForge ships with, and forget what Save Brush Settings stored for it.",
     "Rétablissez la Taille, l'Intensité, l'Atténuation, l'Intensité de couleur, le trait et l'alpha "
     "du pinceau actif aux valeurs par défaut de SculptForge, et oubliez ce qu'Enregistrer les "
     "réglages de pinceau a mémorisé pour lui."},
    {"On: Size and Intensity stay as they are when you pick another brush (as before 0.10.8); Falloff, Colour "
     "intensity, the stroke and the alpha still follow each brush. Off (the default): every brush keeps its own.",
     "Activé: Taille et Intensité restent telles quelles lorsque vous choisissez un autre pinceau "
     "(comme avant la version 0.10.8); Atténuation, Intensité de couleur, le trait et l'alpha suivent "
     "toujours chaque pinceau. Désactivé (par défaut): chaque pinceau conserve les siens."},
    {"Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel).",
     "Rétrécir le pinceau de 10% (maintenez pour répéter; Shift+[ avance d'un pixel)."},
    {"Make the brush 10% larger (hold to repeat; Shift+] steps one pixel).",
     "Agrandir le pinceau de 10% (maintenez pour répéter; Shift+] avance d'un pixel)."},
    {"Mirror strokes across the X axis (left / right).", "Appliquer les traits en miroir selon l'axe X (gauche / droite)."},
    {"Show the mesh's polygons (quads and triangles) over the surface.",
     "Afficher les polygones du maillage (quads et triangles) sur la surface."},
    {"Fit the whole model in the view.", "Ajuster tout le modèle dans la vue."},
    {"Center on origin", "Centrer sur l'origine"},
    {"Drop to floor", "Poser au sol"},
    {"Fit every visible Part in the view (bind a key to it: F frames the active Part on the Classic sculpting keys).", "Ajuster chaque Pièce visible dans la vue (attribuez-lui une touche: F cadre la Pièce active "
     "avec les raccourcis de sculpture Classique)."},
    {"Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene.", "Ajuster tout le modèle dans la vue. Raccourcis de sculpture Classique, avec plusieurs Pièces: F "
     "cadre la Pièce active, F deux fois rapidement cadre toute la scène."},
    {"Frame double-tap", "Double pression pour cadrer"},
    {"Frame double-tap %.0f ms", "Double appui cadrage %.0f ms"},
    {"Frame scene", "Cadrer la scène"},
    {"Move the Part so the centre of its bounding box sits at the world origin 0,0,0, as one undo step (with All Parts: every visible Part together, keeping how they sit to each other).", "Déplacez la Pièce pour que le centre de sa boîte englobante se trouve à l'origine du monde "
     "0,0,0, en une étape d'annulation (avec Toutes les Pièces: chaque Pièce visible ensemble, en "
     "conservant leur disposition relative)."},
    {"Move the Part straight down (or up) until its lowest point rests on the floor, Y = 0, as one undo step (with All Parts: every visible Part together).", "Déplacez la Pièce verticalement vers le bas (ou vers le haut) jusqu'à ce que son point le plus "
     "bas repose sur le sol, Y = 0, en une étape d'annulation (avec Toutes les Pièces: chaque Pièce "
     "visible ensemble)."},
    {"With several Parts, F frames the active Part and F twice within this time frames the whole scene. 0: F always frames the whole scene.", "Avec plusieurs Pièces, F cadre la Pièce active et F deux fois dans cet intervalle cadre toute "
     "la scène. 0: F cadre toujours toute la scène."},
    {"Take the paint colour from the model under the cursor.", "Prélever la couleur de peinture sur le modèle sous le curseur."},
    {"Every shortcut and mouse gesture, generated from the commands themselves.",
     "Tous les raccourcis et mouvements de souris, générés à partir des commandes elles-mêmes."},
    {"The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open "
     "the chapter about it.",
     "Le guide de l'utilisateur de SculptForge: chaque outil expliqué, avec recherche. Maintenez Ctrl "
     "sur une commande et appuyez sur F1 pour ouvrir le chapitre correspondant."},
    {"Your first sculpt (10 min)", "Votre première sculpture (10 min)"},
    {"A step-by-step lesson for complete beginners: a cute owl head from the default sphere, painted and rendered, in "
     "about ten minutes.",
     "Une leçon pas à pas pour les débutants complets: une jolie tête de chouette à partir de la "
     "sphère par défaut, peinte et rendue, en une dizaine de minutes."},
    {"Quick tour", "Visite rapide"},
    {"Short slides for sculptors who know another app: where remeshing, dynamic topology, Parts, posing, texturing and rendering are, each with a Show me button.",
     "Courtes diapositives pour les sculpteurs qui connaissent une autre application : où trouver le remaillage, la topologie dynamique, Pièces, la mise en pose, le texturage et le rendu, chacune avec un bouton Montrez-moi."},
    {"What changed in this version and the ones before it (opens once by itself after an update).",
     "Ce qui a changé dans cette version et les précédentes (s'ouvre automatiquement une fois après "
     "une mise à jour)."},
    {"Ask the SculptForge website whether a newer version is out. SculptForge also checks by itself once a day "
     "(Preferences > Updates).",
     "Demander au site web de SculptForge si une version plus récente est disponible. SculptForge "
     "vérifie également de lui-même une fois par jour (Préférences > Mises à jour)."},
    {"Version, licence and the open-source components SculptForge is built with.",
     "Version, licence et composants open-source avec lesquels SculptForge est conçu."},
    {"SculptForge is free and stays free. A membership adds each release about two weeks early, starting with SculptForge 2027, Member Requests (one request a month, built first and credited to you), a vote on what we build next and your name in the credits: opens sculptforge.app/support.html in your browser. Nothing in the app changes either way.",
     "SculptForge est gratuit et reste gratuit. Une adhésion ajoute chaque version environ deux semaines à l'avance, à partir de SculptForge 2027, Member Requests (une demande par mois, réalisée en priorité et créditée à votre nom), un vote sur ce que nous développerons ensuite et votre nom dans les crédits : ouvre sculptforge.app/support.html dans votre navigateur. Rien ne change dans l'application dans un cas comme dans l'autre."},
    {"The official SculptForge community on Discord: questions, tips and work in progress. Opens the invite in your "
     "browser. Bugs still go to Report a problem (GitHub issues).",
     "La communauté officielle de SculptForge sur Discord: questions, astuces et travaux en cours. "
     "Ouvre l'invitation dans votre navigateur. Les bogues doivent toujours être signalés dans "
     "Signaler un problème (tickets GitHub)."},
    {"The welcome note shown the first time SculptForge starts.",
     "Le mot de bienvenue affiché au premier démarrage de SculptForge."},
    {"Open the SculptForge website and user guide in your browser.",
     "Ouvrir le site web et le guide de l'utilisateur de SculptForge dans votre navigateur."},
    {"Open the issue tracker in your browser.", "Ouvrir le suivi des tickets dans votre navigateur."},
    {"Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where a file can't be "
     "attached or found.",
     "Copie les 60 dernières lignes de sculptforge.log, afin que vous puissiez les coller dans un "
     "rapport de problème lorsqu'un fichier ne peut pas être joint ou trouvé."},
    {"Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
     "sculptforge-previous.log beside it is the last session's. Attach both to a problem report.",
     "Ouvrez le dossier contenant sculptforge.log: ce que SculptForge a fait et, après un plantage, "
     "ce qui a planté. sculptforge-previous.log à côté correspond à la dernière session. Joignez les "
     "deux à un rapport de problème."},
    {"While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every frame over 33 ms "
     "with where its time went, strokes, uploads to the GPU, remeshes and other background jobs, the mesh size and "
     "levels, and the GPU and driver. Turn it on, do what is slow, turn it off and attach the file to your report. A "
     "small file on this computer only; off by default and costs nothing when off.",
     "Lorsqu'il est activé, sculptforge-trace.log dans le dossier des journaux enregistre ce qui "
     "ralentit SculptForge: chaque image dépassant 33 ms avec la répartition de son temps, les "
     "traits, les transferts vers le GPU, les remaillages et autres tâches d'arrière-plan, la taille "
     "du maillage et les niveaux, ainsi que le GPU et le pilote. Activez-le, reproduisez l'action "
     "lente, désactivez-le et joignez le fichier à votre rapport. Un petit fichier sur cet ordinateur "
     "uniquement; désactivé par défaut et n'a aucun impact lorsqu'il est désactivé."},
    {"Submit a request for a fix or a suggestion: opens the bug report and feature request forms in your browser.",
     "Soumettre une demande de correction ou une suggestion: ouvre les formulaires de rapport de "
     "bogue et de demande de fonctionnalité dans votre navigateur."},
    {"Search every command, brush and setting by name and run it. Commands that need parameters open in the console.",
     "Recherchez chaque commande, pinceau et réglage par son nom et exécutez-le. Les commandes "
     "nécessitant des paramètres s'ouvrent dans la console."},
    {"The script console: every command you run appears as a script line, and you can type commands yourself.",
     "La console de script: chaque commande que vous exécutez apparaît comme une ligne de script, et "
     "vous pouvez saisir des commandes vous-même."},
    {"Run a text file of script statements, one per line (# starts a comment).",
     "Exécuter un fichier texte d'instructions de script, une par ligne (# commence un commentaire)."},
    {"Put every command run this session on the clipboard as a script, ready to replay (a macro recorder).",
     "Placez chaque commande exécutée durant cette session dans le presse-papiers sous forme de "
     "script, prêt à être rejoué (un enregistreur de macros)."},
    {"Empty the console log (the session script is kept).",
     "Vider le journal de la console (le script de session est conservé)."},
    {"Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment after every change.",
     "Écrire les préférences et les raccourcis sur le disque maintenant. Inutile: ils s'enregistrent "
     "automatiquement peu après chaque modification."},
    {"Save the layout, shortcuts and interface preferences to a file you can share.",
     "Enregistrer la disposition, les raccourcis et les préférences d'interface dans un fichier que "
     "vous pouvez partager."},
    {"Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the shelves to remove it. (At any time, Customize off too, hold Alt and drag any button, checkbox, slider or choice from a palette onto a shelf.)",
     "Réorganisez les étagères: Ctrl+Alt+glisser n'importe quel bouton sur une étagère pour l'ajouter "
     "ou le déplacer, ou hors des étagères pour le retirer. (À tout moment, Personnaliser désactivé "
     "aussi, maintenez Alt et faites glisser n'importe quel bouton, case à cocher, curseur ou choix "
     "depuis une palette sur une étagère.)"},
    {"The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a tool). Off hides them "
     "all; each also has its own Don't show again.",
     "Les courtes notes que SculptForge affiche sur la vue 3D (un mode actif, l'étape suivante d'un "
     "outil). Désactivé les masque toutes; chacune possède également sa propre option Ne plus "
     "afficher."},
    {"Hover and focus highlights change colour only: no easing, and tiles don't lift or grow.",
     "Les surbrillances de survol et de focus changent uniquement de couleur: aucune transition, et "
     "les tuiles ne se soulèvent ni ne s'agrandissent."},
    {"Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every palette A to Z.",
     "Désactivé: Fichier et Édition viennent en premier dans la barre de palettes et Aide en dernier, "
     "le reste de A à Z. Activé: chaque palette de A à Z."},
    {"Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS and Wayland: the "
     "display's scaling; X11: the desktop's font DPI). Untick, or move the slider, to choose a size.",
     "Suivre l'affichage sur lequel se trouve la fenêtre (Windows: Réglages > Écran > Mise à "
     "l'échelle, par moniteur; macOS et Wayland: mise à l'échelle de l'affichage; X11: DPI de police "
     "du bureau). Décochez, ou déplacez le curseur, pour choisir une taille."},
    {"Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to type a value). "
     "Below 100% the buttons keep a little more room around their text, so they stay easy to hit. The size is "
     "remembered for the monitor the window is on, so a laptop screen and a 4K monitor can each have their own.",
     "Taille du texte et des contrôles, de 70% à 300%, appliquée lorsque vous relâchez le curseur "
     "(double-cliquez dessus pour saisir une valeur). En dessous de 100%, les boutons conservent un "
     "peu plus d'espace autour de leur texte, restant ainsi faciles à cliquer. La taille est "
     "mémorisée pour le moniteur sur lequel se trouve la fenêtre, de sorte qu'un écran d'ordinateur "
     "portable et un écran 4K peuvent avoir chacun la leur."},
    {"Aa Bb 123", "Aa Bb 123"},
    {"Free: dragging turns the model about the screen's axes and can roll it over the top; press Shift while rotating "
     "to snap to the nearest front, side, top or bottom view. Turntable: the model stays upright and turns about its "
     "vertical axis, as in Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "Libre: faire glisser fait tourner le modèle autour des axes de l'écran et peut le faire "
     "basculer par-dessus; appuyez sur Shift pendant la rotation pour vous aligner sur la vue de "
     "face, de côté, de dessus ou de dessous la plus proche. Table tournante: le modèle reste droit "
     "et tourne autour de son axe vertical, comme dans Blender ou Maya. Axe X, axe Z: il tourne "
     "uniquement autour de cet axe du monde (Vue > Verrouillage d'orbite)."},
    {"Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge fills the screen. "
     "Automatic asks the system (macOS) or recognises a notched MacBook display (Linux).",
     "Maintient l'interface sous l'encoche de caméra des MacBook (et autres ordinateurs portables) "
     "lorsque SculptForge occupe tout l'écran. Automatique interroge le système (macOS) ou reconnaît "
     "un écran de MacBook à encoche (Linux)."},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default.",
     "Cliquez, puis appuyez sur la nouvelle touche. Esc annule, Retour arrière efface. Orange: "
     "modifié par rapport à la valeur par défaut."},
    {"Undo every shortcut change.", "Annuler chaque modification de raccourci."},
    {"Open Library on the Project tab when SculptForge starts.",
     "Ouvrez la Bibliothèque sur l'onglet Projet au démarrage de SculptForge."},
    {"How many rows of thumbnails the Library strip shows.",
     "Nombre de rangées de miniatures affichées par le bandeau de la Bibliothèque."},
    {"Library opens along the top edge of the canvas.", "La Bibliothèque s'ouvre le long du bord supérieur du canevas."},
    {"Library opens above the bottom shelf.", "La Bibliothèque s'ouvre au-dessus de l'étagère inférieure."},
    {"Where your projects, tools, brushes, alphas, images, splats and Snapshots live. Library shows it as User.",
     "Emplacement de vos projets, outils, pinceaux, alphas, images, splats et Snapshots. La "
     "Bibliothèque l'affiche comme User."},
    {"Colours", "Couleurs"},
    {"Forge Terminal's colour scheme, from well-known open-source terminal themes.",
     "Jeu de couleurs de Forge Terminal, issu de thèmes de terminaux open source réputés."},
    {"Uses your Omarchy theme's colours when Omarchy is installed (read from its theme folder; SculptForge never "
     "changes it). After switching themes, toggle this to pick up the new colours.",
     "Utilise les couleurs de votre thème Omarchy lorsqu'Omarchy est installé (lues depuis son "
     "dossier de thèmes; SculptForge ne le modifie jamais). Après avoir changé de thème, basculez "
     "cette option pour appliquer les nouvelles couleurs."},
    {"Faint scanlines and a glow around the focused panel, on the interface only (never on the 3D view). Off by "
     "default.",
     "Lignes de balayage discrètes et lueur autour du panneau actif, uniquement sur l'interface "
     "(jamais sur la vue 3D). Désactivé par défaut."},
    {"The borders around the panels in Forge Terminal, Phosphor and Blueprint. Subtle (the default): faint, and "
     "nothing lights up under the pointer. Off: no borders, the gaps alone separate the panels. On: clear borders, "
     "the panel under the pointer a faint step lighter.",
     "Les bordures autour des panneaux dans Forge Terminal, Phosphor et Blueprint. Subtil (par "
     "défaut): discret, et rien ne s'illumine sous le pointeur. Désactivé: aucune bordure, seuls les "
     "espaces séparent les panneaux. Activé: bordures nettes, le panneau sous le pointeur étant "
     "légèrement plus clair."},
    {"How strong the panel borders are (0-100%), on top of Outlines: 100% draws them as Subtle or On does, lower "
     "fades them into the panels (#98). Ctrl+click to type.",
     "Intensité des bordures de panneaux (0-100%), en plus de Contours: 100% les dessine comme Subtil "
     "ou Activé, une valeur plus basse les estompe dans les panneaux (#98). Ctrl+clic pour saisir."},
    {"SculptForge layout", "Disposition SculptForge"},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf. "
     "Every palette is a section of one menu, and F3 finds them all.",
     "Menus par tâche (Fichier, Édition, Sculpter, Peindre, Maillage, Vue, Rendu, Aide), barre d'état "
     "et étagère d'outils sur une seule rangée. Chaque palette est une section d'un menu, et F3 les "
     "trouve toutes."},
    {"Classic layout", "Disposition classique"},
    {"The alphabetical palette bar and the two-row top shelf.",
     "Barre alphabétique des palettes et étagère supérieure sur deux rangées."},
    // --- Console.cpp (tools/i18n/coverage.py) ---
    {"Hide the console. The log and the session script are kept.",
     "Masquez la console. Le journal et le script de session sont conservés."},
    {"Runs SculptForge script: one command per line or separated by ';', parameters as name=value (quote text with "
     "spaces). Tab completes, Up/Down recalls, help lists every command.",
     "Exécute un script SculptForge: une commande par ligne ou séparée par ';', paramètres sous la "
     "forme nom=valeur (mettez entre guillemets le texte avec des espaces). Tab complète, Haut/Bas "
     "rappelle, help liste toutes les commandes."},
    // --- Gizmo.cpp (tools/i18n/coverage.py) ---
    {"Draw mode: brushes sculpt and paint (leaves the Gizmo).",
     "Mode Draw: les pinceaux sculptent et peignent (quitte le Gizmo)."},
    {"Gizmo, Move: drag an arrow to move along an axis, a square to move in a plane, the centre to move in the view. "
     "Masked parts stay; Shift snaps to the grid; Alt+drag moves only the gizmo. W again: back to Draw.",
     "Gizmo, Move: faites glisser une flèche pour déplacer le long d'un axe, un carré pour déplacer "
     "dans un plan, le centre pour déplacer dans la vue. Les parties masquées restent en place; Shift "
     "aligne sur la grille; Alt+glisser déplace uniquement le gizmo. W à nouveau: retour à Draw."},
    {"Gizmo, Scale: drag a ball to stretch along an axis or the centre to scale evenly (right or up: bigger). Shift "
     "snaps to 10% steps. E again: back to Draw.",
     "Gizmo, Scale: faites glisser une bille pour étirer le long d'un axe ou le centre pour mettre à "
     "l'échelle uniformément (vers la droite ou le haut: plus grand). Shift aligne par pas de 10%. E "
     "à nouveau: retour à Draw."},
    {"Gizmo, All: move, rotate and scale handles at once. Arrows and squares move, the centre moves in the view, "
     "rings turn, the ball on each axis stretches along it and the four outer tabs scale evenly. Shift snaps. "
     "Shift+W again: back to Draw.",
     "Gizmo, All: poignées de déplacement, rotation et mise à l'échelle à la fois. Les flèches et "
     "carrés déplacent, le centre déplace dans la vue, les anneaux tournent, la bille sur chaque axe "
     "étire le long de celui-ci et les quatre onglets extérieurs mettent à l'échelle uniformément. "
     "Shift aligne. Shift+W à nouveau: retour à Draw."},
    {"Gizmo, Rotate: drag a ring to turn about that axis, the outer ring to turn in the view. Mask the body and put "
     "the pivot at a joint to pose a limb. Shift snaps to 15 degrees. R again: back to Draw.",
     "Gizmo, Rotate: faites glisser un anneau pour tourner autour de cet axe, l'anneau extérieur pour "
     "tourner dans la vue. Masquez le corps et placez le pivot sur une articulation pour poser un "
     "membre. Shift aligne sur 15 degrés. R à nouveau: retour à Draw."},
    {"Put the gizmo back at the centre of what moves (the Part, or its unmasked part) with world axes.",
     "Replacez le gizmo au centre de ce qui se déplace (la Pièce, ou sa partie non masquée) avec les "
     "axes globaux."},
    {"Put the pivot on the surface: click this, then click the model (or Alt+click the model at any time). With "
     "Surface orientation the axes follow the surface there (Y along the normal).",
     "Placez le pivot sur la surface: cliquez ici, puis cliquez sur le modèle (ou Alt+clic sur le "
     "modèle à tout moment). Avec l'orientation Surface, les axes suivent la surface à cet endroit (Y "
     "le long de la normale)."},
    {"The gizmo's axes are the world's X, Y and Z.", "Les axes du gizmo sont les axes X, Y et Z du monde."},
    {"The gizmo's axes follow the surface where the pivot was snapped (Y along the normal) and turn with your "
     "rotations, for moving a part along itself.",
     "Les axes du gizmo suivent la surface où le pivot a été aligné (Y le long de la normale) et "
     "tournent avec vos rotations, pour déplacer une pièce le long d'elle-même."},
    {"Masked parts stay where they are and partly masked parts move partly (on by default). Off: the whole Part moves "
     "whatever the mask.",
     "Les parties masquées restent où elles sont et les parties partiellement masquées se déplacent "
     "partiellement (activé par défaut). Désactivé: toute la Pièce se déplace quel que soit le masque."},
    {"Folder", "Dossier"},
    {"Hide its Parts", "Masquer ses Pièces"},
    {"Show its Parts", "Afficher ses Pièces"},
    {"Move with the gizmo", "Déplacer avec le gizmo"},
    {"New folder", "Nouveau dossier"},
    {"New folder with the active Part (drag Parts onto a folder to add them)", "Nouveau dossier avec la Pièce active (faites glisser des Pièces sur un dossier pour les ajouter)"},
    {"Out of the folder", "Sortir du dossier"},
    {"Remove folder (keep its Parts)", "Supprimer le dossier (garder Pièces)"},
    {"Click to open, double-click to rename, drag Parts onto it", "Cliquez pour ouvrir, double-cliquez pour renommer, faites glisser des Pièces dessus"},
    {"Click to fold, double-click to rename, drag Parts onto it", "Cliquez pour replier, double-cliquez pour renommer, faites glisser des Pièces dessus"},
    {"Transform the visible Parts in the active Part's folder together (Parts list folders). Each Part gets its own undo step.", "Transformez ensemble les Pièces visibles dans le dossier de la Pièce active (dossiers de la "
     "liste de Pièces). Chaque Pièce obtient sa propre étape d'annulation."},
    {"Transform every visible Part together. Each Part gets its own undo step.",
     "Transformez toutes les Pièces visibles ensemble. Chaque Pièce obtient sa propre étape d'annulation."},
    {"Where the gizmo sits: rotation and scaling turn about this point. It follows the centre of what moves until you "
     "place it: Alt+drag the gizmo, Alt+click the model, To Surface, or type here.",
     "Position du gizmo: la rotation et la mise à l'échelle s'effectuent autour de ce point. Il suit "
     "le centre de ce qui se déplace jusqu'à ce que vous le placiez: Alt+glisser sur le gizmo, "
     "Alt+clic sur le modèle, Vers la surface, ou saisissez ici."},
    {"A soft joint for posing: the movement eases in over this distance from the masked part (a share of the Part's "
     "size), so a hard mask edge bends smoothly instead of creasing. It reaches at most half of each free area, so a"
     " small one still moves fully in its middle. 0: the mask as it is.",
     "Une articulation douce pour la pose: le mouvement s'amorce progressivement sur cette distance depuis "
     "la partie masquée (une fraction de la taille de la Pièce), de sorte qu'un bord de masque net s'infléchit "
     "en douceur au lieu de former un pli. Il s'étend au maximum jusqu'à la moitié de chaque zone libre, afin "
     "qu'une petite zone continue de bouger pleinement en son centre. 0: le masque tel quel."},
    {"Distance to move along X, Y and Z (the gizmo's axes) when you press Apply.",
     "Distance de déplacement le long de X, Y et Z (les axes du gizmo) lorsque vous appuyez sur Appliquer."},
    {"Degrees to turn about X, then Y, then Z (the gizmo's axes, through the pivot) when you press Apply.",
     "Degrés de rotation autour de X, puis Y, puis Z (les axes du gizmo passant par le pivot) lorsque "
     "vous appuyez sur Appliquer."},
    {"Size to scale to about the pivot when you press Apply (100% = unchanged).",
     "Taille vers laquelle mettre à l'échelle autour du pivot lorsque vous appuyez sur Appliquer "
     "(100% = inchangé)."},
    {"Move, rotate and scale by the numbers above, about the pivot, as one undo step (the transform command). Masked "
     "parts stay; with symmetry on, a masked transform is mirrored.",
     "Déplacez, pivotez et mettez à l'échelle selon les nombres ci-dessus, autour du pivot, en une "
     "seule étape d'annulation (la commande transform). Les parties masquées restent en place; avec "
     "la symétrie activée, une transformation masquée est répercutée en miroir."},
    {"Set Move and Rotate back to 0 and Scale to 100%.", "Réinitialisez Déplacement et Rotation à 0 et Échelle à 100%."},
    // --- Input.cpp (tools/i18n/coverage.py) ---
    {"An Intensity slider under the cursor: drag it, or type a number (1-100) and press Enter. Hold Shift (or pick "
     "Smooth) to set Smooth's own Intensity.",
     "Un curseur d'Intensité sous le curseur: faites-le glisser, ou saisissez un nombre (1-100) et "
     "appuyez sur Enter. Maintenez Shift (ou choisissez Smooth) pour définir la propre Intensité de "
     "Smooth."},
    {"An Colour intensity slider under the cursor: how strongly painting colours the surface (1-100).",
     "Un curseur d'intensité de couleur sous le curseur: force avec laquelle la peinture colore la "
     "surface (1-100)."},
    {"A Falloff slider under the cursor: below 0 a broad, hard brush tip, above 0 a soft point (-100..100). The inner "
     "ring of the brush cursor shows it.",
     "Un curseur d'Atténuation sous le curseur: en dessous de 0 une pointe de pinceau large et dure, "
     "au-dessus de 0 une pointe douce (-100..100). L'anneau intérieur du curseur du pinceau l'indique."},
    {"The Quick Menu under the cursor: brush, stroke, alpha, material, colour, Size, Falloff and the intensities. "
     "Hold Space and let go to close it, or tap Space to keep it open.",
     "Le menu rapide sous le curseur: pinceau, trait, alpha, matériau, couleur, Taille, Atténuation "
     "et les intensités. Maintenez Space et relâchez pour le fermer, ou appuyez sur Space pour le "
     "garder ouvert."},
    {"Steady Stroke", "Steady Stroke"},
    {"Steady Stroke on or off, with every stroke type (Dots, Drag Stamp, Slide Stamp, Spray): the brush trails the "
     "cursor on a string and only moves once the string is taut, for steady lines without hand shake.",
     "Activez ou désactivez Steady Stroke, avec chaque type de trait (Dots, Drag Stamp, Slide Stamp, "
     "Spray): le pinceau suit le curseur au bout d'une corde et ne se déplace qu'une fois la corde "
     "tendue, pour des lignes stables sans tremblement de la main."},
    {"Catch up on release", "Rattraper au relâchement"},
    {"Steady Stroke: when you let go, the line runs on to where the cursor is, instead of stopping a string's length "
     "behind it.",
     "Steady Stroke: lorsque vous relâchez, la ligne se prolonge jusqu'à l'emplacement du curseur, au "
     "lieu de s'arrêter à une longueur de corde derrière lui."},
    {"Keep the brush size in model units (mm) instead of screen pixels: it stays the same on the surface as you zoom "
     "in and out, for pores, wrinkles and trims of an exact width.",
     "Conservez la taille du pinceau en unités du modèle (mm) plutôt qu'en pixels d'écran: elle reste "
     "identique sur la surface lorsque vous zoomez et dézoomez, pour des pores, des rides et des "
     "bordures d'une largeur exacte."},
    {"Make the brush one pixel smaller (half a pixel below 2 px), down to 0.5 px.",
     "Réduisez la taille du pinceau d'un pixel (un demi-pixel en dessous de 2 px), jusqu'à 0.5 px."},
    {"Make the brush one pixel larger (half a pixel below 2 px).",
     "Agrandissez la taille du pinceau d'un pixel (un demi-pixel en dessous de 2 px)."},
    {"Continuous on or off: while you hold the brush still on the model it keeps adding, 30 dabs a second (build up a "
     "bump without moving). Not for Move, Tendril or the drag strokes.",
     "Activez ou désactivez Continu: tant que vous maintenez le pinceau immobile sur le modèle, il "
     "continue d'ajouter de la matière, à raison de 30 touches par seconde (créez une bosse sans "
     "bouger). Pas pour Move, Tendril ou les traits glissés."},
    {"Swap the main and the secondary colour.", "Intervertissez la couleur principale et la couleur secondaire."},
    {"Left shelf width", "Largeur de l'étagère gauche"},
    {"Drag to make the column wider or narrower (the colour field grows with it). Double-click for the default.",
     "Faites glisser pour élargir ou rétrécir la colonne (le champ de couleur s'agrandit avec). "
     "Double-cliquez pour la valeur par défaut."},
    {"Show newer menu rows", "Afficher les nouvelles lignes"},
    {"File > Render with..., and Preferences > Scripts and > Render bridge, came after 0.13.0. Off by default in the Classic layout, on in the SculptForge layout; a feature you already set up keeps its row either way.",
     "Fichier > Rendu avec..., et Préférences > Scripts et > Render bridge, sont apparus après la "
     "0.13.0. Désactivé par défaut dans la disposition Classique, activé dans la disposition "
     "SculptForge; une fonctionnalité déjà configurée conserve sa rangée dans les deux cas."},
    {"Mask the whole visible Part.", "Masquez toute la Pièce visible."},
    {"Unmask everything (also: Ctrl+drag on the background, away from the model).",
     "Démasquez tout (aussi: Ctrl+glisser sur l'arrière-plan, loin du modèle)."},
    {"Mask what is unmasked and unmask what is masked (also: Ctrl+click the background).",
     "Masquez ce qui n'est pas masqué et démasquez ce qui est masqué (aussi: Ctrl+clic sur "
     "l'arrière-plan)."},
    {"Turn the masked part into a new face group and clear the mask. With nothing masked, everything visible becomes "
     "one group (its own group when part of the mesh is hidden).",
     "Transformez la partie masquée en un nouveau groupe de faces et effacez le masque. Si rien n'est "
     "masqué, tout ce qui est visible devient un seul groupe (son propre groupe lorsqu'une partie du "
     "maillage est masquée)."},
    {"One face group per UV island: triangles that touch without a UV seam share a group. Only the visible part is "
     "regrouped. Needs UVs (Tool > Texture Image > Auto UV makes some).",
     "Un groupe de faces par îlot UV: les triangles qui se touchent sans couture UV partagent un "
     "groupe. Seule la partie visible est regroupée. Nécessite des UV (Outil > Image de texture > "
     "Auto UV en génère)."},
    {"The classic sculpting keys and gestures: I is Colour intensity, 9 saves a snapshot, the number keys don't pick "
     "brushes, and Ctrl+drag on the background only clears the mask.",
     "Les touches et gestes de sculpture classiques: I correspond à l'intensité de couleur, 9 "
     "enregistre un instantané, les touches numériques ne sélectionnent pas les pinceaux, et "
     "Ctrl+glisser sur l'arrière-plan efface uniquement le masque."},
    {"SculptForge's own keys (the default): 1-9 and 0 pick the first ten brushes, I is Falloff (as is O), U "
     "Intensity, and Ctrl+drag on the background zooms when nothing is masked.",
     "Les touches propres à SculptForge (par défaut): 1-9 et 0 sélectionnent les dix premiers "
     "pinceaux, I correspond à l'Atténuation (tout comme O), U à l'Intensité, et Ctrl+glisser sur "
     "l'arrière-plan zoome lorsque rien n'est masqué."},
    {"Blender's navigation and sculpt-mode keys: middle-drag orbits (Shift pans, Ctrl zooms), Alt+left-drag does the "
     "same for pens and trackpads, Ctrl inverts a stroke, Shift smooths, F / Shift+F set radius and strength, V S P "
     "I G C K pick brushes and M the mask brush, Home frames everything. Rotation switches to Turntable.",
     "Touches de navigation et du mode sculpture de Blender: glisser-milieu pivote (Shift effectue un "
     "panoramique, Ctrl zoome), Alt+glisser-gauche fait de même pour les stylets et pavés tactiles, "
     "Ctrl inverse un trait, Shift lisse, F / Shift+F définissent le rayon et la force, V S P I G C K "
     "sélectionnent les pinceaux et M le pinceau de masque, Home cadre tout. La rotation bascule sur "
     "Turntable."},
    {"Maya's view controls: Alt+left-drag orbits, Alt+middle-drag pans, Alt+right-drag zooms, anywhere on the canvas; "
     "hold Alt, then add Ctrl, and a left drag rolls the view. Alt+F frames the Part, Alt+H resets the view, the "
     "wheel zooms toward the pointer. Ctrl inverts a stroke, Ctrl+Alt masks (Ctrl+Alt+drag on the background clears "
     "the mask), Shift smooths, Ctrl+Shift hides and shows. The Classic sculpting keys stay for everything else.",
     "Contrôles de vue de Maya: Alt+glisser-gauche orbite, Alt+glisser-milieu effectue un "
     "panoramique, Alt+glisser-droit zoome, n'importe où sur le canevas; maintenez Alt, puis ajoutez "
     "Ctrl, et un glisser-gauche fait rouler la vue. Alt+F cadre la Pièce, Alt+H réinitialise la vue, "
     "la molette zoome vers le pointeur. Ctrl inverse un trait, Ctrl+Alt masque (Ctrl+Alt+glisser sur "
     "l'arrière-plan efface le masque), Shift lisse, Ctrl+Shift masque et affiche. Les touches de "
     "sculpture Classique restent pour tout le reste."},
    {"Blender style: the number keys above the letters work as the numpad (1 front, 3 right, 7 top, 5 "
     "orthographic...), for keyboards without one.",
     "Style Blender: les touches numériques au-dessus des lettres fonctionnent comme le pavé "
     "numérique (1 avant, 3 droite, 7 haut, 5 orthographique...), pour les claviers qui en sont "
     "dépourvus."},
    {"A right click on the canvas, without dragging, opens the Quick Menu under the cursor (Space does too). A right "
     "drag still turns, pans or zooms the view. A pen button set to Right click works the same.",
     "Un clic droit sur le canevas, sans glisser, ouvre le Menu rapide sous le curseur (Space aussi). "
     "Un glisser-droit tourne, effectue un panoramique ou zoome toujours sur la vue. Un bouton de "
     "stylet configuré sur Clic droit fonctionne de la même manière."},
    {"While Space is held, a drag on the canvas moves the camera: left-drag turns it, right- or middle-drag pans, and "
     "with Ctrl held too a drag zooms (#43). Off by default: with the Classic sculpting keys, Space opens the Quick "
     "Menu (with this on, a right click still does). Typing a space in a text field is never taken.",
     "Lorsque Space est maintenu, un glissement sur le canevas déplace la caméra: un glisser-gauche "
     "la tourne, un glisser-droit ou milieu effectue un panoramique, et avec Ctrl également maintenu, "
     "un glissement zoome (#43). Désactivé par défaut: avec les touches de sculpture Classique, Space "
     "ouvre le Menu rapide (avec cette option activée, un clic droit le fait toujours). La frappe "
     "d'un espace dans un champ de texte n'est jamais interceptée."},
    {"Emulate 3 Button Mouse", "Émuler la souris à 3 boutons"},
    {"Blender style: Alt+left-drag always turns the view (Shift pans, Ctrl zooms), as Blender's Emulate 3 Button "
     "Mouse preference does, for pens and trackpads. Off (as Blender's default keymap, 5.1 and later): Alt+left-drag "
     "on the model masks and Ctrl+Alt+left-drag unmasks; beside the model it still turns the view (#77).",
     "Style Blender: Alt+glisser-gauche tourne toujours la vue (Shift effectue un panoramique, Ctrl "
     "zoome), comme le fait la préférence Émuler la souris à 3 boutons de Blender, pour les stylets "
     "et pavés tactiles. Désactivé (comme le mappage de touches par défaut de Blender, 5.1 et "
     "ultérieur): Alt+glisser-gauche sur le modèle masque et Ctrl+Alt+glisser-gauche démasque; à côté "
     "du modèle, cela tourne toujours la vue (#77)."},
    {"A left-drag that starts on the background begins a brush stroke instead of turning the view; the brush touches "
     "the model once the cursor reaches it (#62). Ctrl (mask) and Shift (smooth) work the same way, and a Ctrl+click "
     "on the background still inverts the mask. The view still turns with a right-drag or a pen button set to Right "
     "click, pans with Alt+drag or a middle-drag, and moves with Space held if Hold Space is on; with Maya keys, "
     "Alt+left-drag orbits, with Blender keys beside the model. Shift+L (View > Lock camera) turns it on and off.",
     "Un glisser-gauche commençant sur l'arrière-plan débute un trait de pinceau au lieu de tourner "
     "la vue; le pinceau touche le modèle dès que le curseur l'atteint (#62). Ctrl (masque) et Shift "
     "(lissage) fonctionnent de la même façon, et un Ctrl+clic sur l'arrière-plan inverse toujours le "
     "masque. La vue tourne toujours avec un glisser-droit ou un bouton de stylet réglé sur Clic "
     "droit, effectue un panoramique avec Alt+glisser ou un glisser-milieu, et se déplace avec Space "
     "maintenu si Maintenir Space est activé; avec les touches Maya, Alt+glisser-gauche orbite, avec "
     "les touches Blender à côté du modèle. Shift+L (Vue > Verrouiller la caméra) l'active et le "
     "désactive."},
    {"Lock camera", "Verrouiller la caméra"},
    {"Lock the camera for left-drags: a drag that starts on the background sculpts once it reaches the model instead "
     "of turning the view (Preferences > Input > Start strokes off the model, #62). The status bar shows CAMERA "
     "LOCKED while it is on. Right-drag or Alt+drag still move the view. Shift+L turns it on and off.",
     "Verrouille la caméra pour les glisser-gauche: un glissement débutant sur l'arrière-plan sculpte "
     "dès qu'il atteint le modèle au lieu de tourner la vue (Préférences > Entrée > Démarrer les "
     "traits hors du modèle, #62). La barre d'état affiche CAMERA LOCKED lorsqu'elle est activée. Un "
     "glisser-droit ou Alt+glisser déplace toujours la vue. Shift+L l'active et la désactive."},
    {"The brush ring lies on the model under the pointer: a circle at the brush's real size there, turned to the form "
     "of the surface (averaged over the brush, so fine bumps don't make it wobble), with a short line along the "
     "surface's direction. With symmetry on, a dot shows where each mirrored or radial copy lands. Off the model, "
     "and with this off, the ring is a flat circle on the screen.",
     "L'anneau du pinceau repose sur le modèle sous le pointeur: un cercle à la taille réelle du "
     "pinceau à cet endroit, orienté selon la forme de la surface (moyennée sur le pinceau afin que "
     "les petites aspérités ne le fassent pas osciller), avec une courte ligne suivant la direction "
     "de la surface. Avec la symétrie activée, un point indique où chaque copie miroir ou radiale "
     "arrive. En dehors du modèle, et lorsque cette option est désactivée, l'anneau est un cercle "
     "plat à l'écran."},
    {"Cursor", "Curseur"},
    {"While a stroke runs, show only the dot where the brush touches (and the symmetry dots), not the ring: nothing "
     "between you and the surface you are shaping. Off by default: the ring shows the brush size throughout.",
     "Pendant qu'un trait s'exécute, n'affichez que le point où le pinceau touche (ainsi que les "
     "points de symétrie), pas l'anneau: rien entre vous et la surface que vous façonnez. Désactivé "
     "par défaut: l'anneau indique la taille du pinceau en permanence."},
    {"Use the keys from a keymap you exported in Blender (Preferences > Keymap > Export, a .py file). Switches to the "
     "Blender style, then takes the navigation and sculpt keys SculptForge has an equivalent for. The file is only "
     "read, never run. Saved automatically.",
     "Utilisez les touches d'un mappage de touches exporté depuis Blender (Préférences > Mappage de "
     "touches > Exporter, un fichier .py). Bascule vers le style Blender, puis adopte les touches de "
     "navigation et de sculpture pour lesquelles SculptForge a un équivalent. Le fichier est "
     "uniquement lu, jamais exécuté. Enregistré automatiquement."},
    {"Paint the mask with a plain left drag, Ctrl+drag to unmask (Blender's Mask brush). Press it again, or pick "
     "another brush, to go back.",
     "Peignez le masque avec un simple glisser-gauche, Ctrl+glisser pour démasquer (pinceau Mask de "
     "Blender). Appuyez à nouveau dessus, ou choisissez un autre pinceau, pour revenir en arrière."},
    {"Hide the face group under the cursor (Blender: hide the face set).",
     "Masquez le groupe de faces sous le curseur (Blender: masquer l'ensemble de faces)."},
    {"Show only the face group under the cursor; again, with it isolated, shows everything (Blender: toggle "
     "visibility).",
     "Affichez uniquement le groupe de faces sous le curseur; à nouveau, lorsqu'il est isolé, affiche "
     "tout (Blender: basculer la visibilité)."},
    {"Permanently delete the hidden part of the mesh (one undo step). What stays keeps its mask, paint, face groups, UVs and sculpt layers.",
     "Supprimez définitivement la partie masquée du maillage (une étape d'annulation). Ce qui reste "
     "conserve son masque, sa peinture, ses groupes de faces, ses UV et ses calques de sculpture."},
    {"Show every hidden part of the mesh.", "Affichez chaque partie masquée du maillage."},
    {"Look at the model from the front (orthographic).", "Regardez le modèle de face (orthographique)."},
    {"Look at the model from behind (orthographic).", "Regardez le modèle de dos (orthographique)."},
    {"Look at the model's right side (orthographic).", "Regardez le modèle depuis le côté droit (orthographique)."},
    {"Look at the model's left side (orthographic).", "Regardez le modèle depuis le côté gauche (orthographique)."},
    {"Look down on the model (orthographic).", "Regardez le modèle du dessus (orthographique)."},
    {"Look up at the model from below (orthographic).", "Regardez le modèle du dessous (orthographique)."},
    {"Gizmo size: how big the X / Y / Z axes and the View Figure are in the corner of the canvas. Grows with the UI "
     "scale.",
     "Taille du gizmo: taille des axes X / Y / Z et de la figurine de vue dans le coin du canevas. "
     "S'agrandit avec l'échelle de l'interface utilisateur."},
    {"Switch between a perspective and an orthographic view (no foreshortening: sizes don't shrink with depth).",
     "Basculez entre une vue en perspective et une vue orthographique (sans raccourci perspectif: les "
     "dimensions ne diminuent pas avec la profondeur)."},
    {"Turn the view 15 degrees to the left around the model.",
     "Tournez la vue de 15 degrés vers la gauche autour du modèle."},
    {"Turn the view 15 degrees to the right around the model.",
     "Tournez la vue de 15 degrés vers la droite autour du modèle."},
    {"Turn the view 15 degrees up over the model.", "Tournez la vue de 15 degrés vers le haut au-dessus du modèle."},
    {"Turn the view 15 degrees down under the model.", "Tournez la vue de 15 degrés vers le bas sous le modèle."},
    {"Look at the model from the other side.", "Regardez le modèle depuis l'autre côté."},
    {"Move the view closer.", "Rapprochez la vue."},
    {"Move the view back.", "Reculez la vue."},
    {"Fit the active Part in the view (Blender: View Selected; Maya keys: Alt+F).",
     "Ajustez la Pièce active dans la vue (Blender: Vue sélectionnée; touches Maya: Alt+F)."},
    {"Back to the view a new model opens with: from the front, in perspective, the whole model in view (Maya keys: "
     "Alt+H).",
     "Retour à la vue initiale d'un nouveau modèle: de face, en perspective, avec l'ensemble du "
     "modèle visible (touches Maya: Alt+H)."},
    {"Zoom drag", "Glisser pour zoomer"},
    {"Sideways (Maya)", "Latéral (Maya)"},
    {"Up and down", "Haut et bas"},
    {"Alt+right drag zooms. Sideways (the default, as Maya's own dolly): drag right to zoom in, left to zoom out. Up "
     "and down: drag up to zoom in, as the SculptForge style.",
     "Alt+glisser-droit zoome. Latéral (par défaut, comme le travelling de Maya): glissez vers la "
     "droite pour zoomer, vers la gauche pour dézoomer. Haut et bas: glissez vers le haut pour "
     "zoomer, selon le style de SculptForge."},
    {"Invert zoom", "Inverser le zoom"},
    {"Turn zoom drags around (the mouse wheel stays as it is).",
     "Inversez les glissements de zoom (la molette de la souris reste inchangée)."},
    {"Fingers navigate, pen sculpts", "Les doigts naviguent, le stylet sculpte"},
    {"On a touch screen with a pen: one finger turns the view, two fingers pan, pinch and twist it, a two-finger tap undoes, and fingers resting beside the pen are ignored. Only the pen sculpts. It starts on once a pen has been used on this computer (on Android a finger sculpts until you turn it on).", "Sur un écran tactile avec stylet : un doigt fait pivoter la vue, deux doigts la déplacent, la pincent et la font tourner, un appui à deux doigts annule et les doigts posés à côté du stylet sont ignorés. Seul le stylet sculpte. L'option est activée au démarrage dès qu'un stylet a été utilisé sur cet ordinateur (sur Android, un doigt sculpte jusqu'à ce que vous l'activiez)."},
    {"Touch gestures (over the 3D view)", "Gestes tactiles (sur la vue 3D)"},
    {"Two-finger tap undoes", "Toucher à deux doigts : annuler"},
    {"Three-finger tap redoes", "Toucher à trois doigts : rétablir"},
    {"Four-finger tap toggles fullscreen", "Toucher à quatre doigts : plein écran"},
    {"Tap the 3D view with two fingers at once, quickly and without moving them, to undo. Panning, pinching and twisting with two fingers still navigate. Touch screens only. On by default on Android.", "Touchez la vue 3D avec deux doigts à la fois, rapidement et sans les déplacer, pour annuler. Le panoramique, le pincement et la rotation à deux doigts permettent toujours de naviguer. Écrans tactiles uniquement. Activé par défaut sur Android."},
    {"Tap the 3D view with three fingers at once, quickly and without moving them, to redo.", "Touchez la vue 3D avec trois doigts à la fois, rapidement et sans les déplacer, pour rétablir."},
    {"Tap the 3D view with four fingers at once, quickly and without moving them, to fill the screen (again: back to a window).", "Touchez la vue 3D avec quatre doigts à la fois, rapidement et sans les déplacer, pour remplir l'écran (à nouveau : retour à une fenêtre)."},
    {"Drag three fingers up on the 3D view to make the brush bigger, down to make it smaller. The drag locks to up and down or to left and right once it starts, so it never changes both.", "Faites glisser trois doigts vers le haut sur la vue 3D pour agrandir le pinceau, vers le bas pour le réduire. Le glissement se verrouille vers le haut/bas ou vers la gauche/droite dès qu'il commence, il ne modifie donc jamais les deux."},
    {"Drag three fingers right on the 3D view for a stronger brush, left for a weaker one.", "Faites glisser trois doigts vers la droite sur la vue 3D pour un pinceau plus fort, vers la gauche pour un pinceau plus faible."},
    {"Three fingers up/down: Size", "Trois doigts haut/bas : Taille"},
    {"Three fingers left/right: Intensity", "Trois doigts gauche/droite : Intensité"},
    {"Invert twist", "Inverser la torsion"},
    {"Roll the view against your fingers when you twist two fingers on a touch screen or trackpad. Off: the view rolls with them. A rotation lock (Turntable, X or Z axis) ignores the twist.",
     "Faites rouler la vue dans le sens inverse de vos doigts lorsque vous effectuez une torsion à "
     "deux doigts sur un écran tactile ou un pavé tactile. Désactivé: la vue roule avec eux. Un "
     "verrouillage de rotation (Turntable, axe X ou Z) ignore la torsion."},
    {"The mouse wheel zooms toward the point of the model under the pointer, which stays under it, instead of the "
     "middle of the view. On with Maya keys (choosing a style sets it), off with the others.",
     "La molette de la souris zoome vers le point du modèle situé sous le pointeur, qui reste sous "
     "celui-ci, plutôt que vers le centre de la vue. Activé avec les touches Maya (le choix d'un "
     "style le configure), désactivé avec les autres."},
    {"Along the normal", "Le long de la normale"},
    {"Shift", "Shift"},
    {"Ctrl", "Ctrl"},
    {"Alt", "Alt"},
    {"Slide Stamp rotates with", "Slide Stamp pivote avec"},
    {"How dabs follow the cursor: Dots, Drag Stamp, Slide Stamp, Spray or Lazy Stroke. Click to choose. In Slide Stamp, hold Shift while dragging to turn the alpha toward the cursor (Preferences > Input).", "Manière dont les touches suivent le curseur: Dots, Drag Stamp, Slide Stamp, Spray ou Lazy "
     "Stroke. Cliquez pour choisir. Dans Slide Stamp, maintenez Shift pendant le glissement pour "
     "orienter l'alpha vers le curseur (Préférences > Entrée)."},
    {"With the Slide Stamp stroke, hold this key after the stroke has begun and the stamp stays where it is while its alpha turns toward the cursor; let go and it slides on with that turn. Held at the press it keeps its own meaning (Shift smooths, Ctrl masks, Alt inverts). The turn belongs to that stroke: the brush's Angle is not changed. Off: the key does nothing here.", "Avec le trait Slide Stamp, maintenez cette touche enfoncée après le début du trait et le tampon "
     "reste en place tandis que son alpha s'oriente vers le curseur; relâchez et il continue de "
     "glisser avec cette orientation. Maintenue dès l'appui, elle conserve sa propre fonction (Shift "
     "lisse, Ctrl masque, Alt inverse). L'orientation appartient à ce trait: l'Angle du pinceau n'est "
     "pas modifié. Désactivé: la touche ne fait rien ici."},
    {"Always", "Toujours"},
    {"Never", "Jamais"},
    {"Move, Tendril, Elastic Tendril and KelvinGrab: with the invert key held as the stroke begins (Alt; Ctrl in the "
     "Blender and Maya styles), the surface moves along the average normal under the brush instead of across the "
     "screen, so it pulls straight out of the surface or pushes straight in. Always: every stroke of those brushes "
     "does; Never: the key does nothing for them.",
     "Move, Tendril, Elastic Tendril et KelvinGrab: avec la touche d'inversion maintenue au début du "
     "trait (Alt; Ctrl dans les styles Blender et Maya), la surface se déplace le long de la normale "
     "moyenne sous le pinceau plutôt qu'à travers l'écran, tirant ainsi droit hors de la surface ou "
     "poussant droit vers l'intérieur. Toujours: chaque trait de ces pinceaux le fait; Jamais: la "
     "touche n'a aucun effet sur eux."},
    {"Share size and intensity across brushes", "Taille et intensité communes"},
    {"Free: the model turns about the screen's axes and can roll over the top. Turntable: it stays upright, as in "
     "Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "Libre: le modèle tourne autour des axes de l'écran et peut basculer par-dessus. Turntable: il "
     "reste droit, comme dans Blender ou Maya. Axe X, Axe Z: il tourne uniquement autour de cet axe "
     "global (Vue > Verrouillage d'orbite)."},
    {"The pointer over the 3D view: a crosshair (the default, as in most sculpting apps; it stays while the view "
     "turns) or the arrow. Panels, menus and popups always show the arrow (or their own resize and text cursors). "
     "Saved automatically.",
     "Le pointeur sur la vue 3D: un réticule (par défaut, comme dans la plupart des applications de "
     "sculpture; il reste visible pendant la rotation de la vue) ou la flèche. Les panneaux, menus et "
     "fenêtres contextuelles affichent toujours la flèche (ou leurs propres curseurs de "
     "redimensionnement et de texte). Enregistré automatiquement."},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface.",
     "Rayon du pinceau en pixels d'écran (0.5 à 800), et en mm sur la surface."},
    {"Below 0: a broad, hard tip. Above 0: a soft point.", "En dessous de 0: une pointe large et dure. Au-dessus de 0: une pointe douce."},
    {"How strongly the brush changes the surface.", "Force avec laquelle le pinceau modifie la surface."},
    {"How strongly painting colours the surface.", "Force avec laquelle la peinture colore la surface."},
    // --- LibraryBrowser.cpp (tools/i18n/coverage.py) ---
    {"Closes the Library strip. Esc, the comma key or the Library button open and close it too.",
     "Ferme le bandeau de la Bibliothèque. Échap, la touche virgule ou le bouton Bibliothèque l'ouvrent et la ferment aussi."},
    {"Close the Library (Esc)", "Fermer la Bibliothèque (Échap)"},
    {"Library tabs", "Onglets de la Bibliothèque"},
    {"What the Library shows: projects, models, brushes, alphas, materials, images, splats, snapshots, recent files "
     "and packs.",
     "Ce qu'affiche la Bibliothèque: projets, modèles, pinceaux, alphas, matériaux, images, splats, "
     "instantanés, fichiers récents et packs."},
    {"Hide the Library (comma toggles it; Esc closes it).",
     "Masquez la Bibliothèque (la virgule la bascule; Esc la ferme)."},
    {"Open the Library on the Project tab when SculptForge starts.",
     "Ouvrez la Bibliothèque sur l'onglet Projet au démarrage de SculptForge."},
    {"Rows of thumbnails in the Library strip.", "Rangées de miniatures dans le bandeau de la Bibliothèque."},
    {"Show the Library along the top or the bottom of the canvas.", "Affichez la Bibliothèque le long du haut ou du bas du canevas."},
    {"Show or hide the Library: thumbnails of your projects, models, brushes, alphas, materials, images, splats and "
     "Snapshots along the top of the canvas. Double-click to load.",
     "Affichez ou masquez la Bibliothèque: miniatures de vos projets, modèles, pinceaux, alphas, "
     "matériaux, images, splats et Snapshots le long du haut du canevas. Double-cliquez pour charger."},
    {"Pop up every brush under the cursor. Type the first letter of a brush, then the orange letter on its tile (B S "
     "T = Standard).",
     "Faites apparaître tous les pinceaux sous le curseur. Tapez la première lettre d'un pinceau, "
     "puis la lettre orange sur sa vignette (B S T = Standard)."},
    {"Pop up the stroke types: Dots, Drag Stamp, Slide Stamp, Spray and Lazy Stroke.",
     "Faites apparaître les types de traits: Dots, Drag Stamp, Slide Stamp, Spray et Lazy Stroke."},
    {"Pop up the brush alphas: built-in stamps and images from your library.",
     "Faites apparaître les alphas de pinceau: tampons intégrés et images de votre bibliothèque."},
    {"Pop up the materials under the cursor. Hover one to preview it on the model; click to keep it.",
     "Faites apparaître les matériaux sous le curseur. Survrolez-en un pour le prévisualiser sur le "
     "modèle; cliquez pour le conserver."},
    {"A Size slider under the cursor: drag it, or type a number and press Enter.",
     "Un curseur de Taille sous le curseur: faites-le glisser, ou saisissez un nombre et appuyez sur "
     "Enter."},
    {"Save a timestamped snapshot of the whole scene to your library (the last 10 are kept). Your project file is not "
     "changed. Find them in the Library's Snapshots tab.",
     "Enregistrez un instantané horodaté de toute la scène dans votre bibliothèque (les 10 derniers "
     "sont conservés). Votre fichier de projet n'est pas modifié. Retrouvez-les dans l'onglet "
     "Snapshots de la Bibliothèque."},
    {"Save Render", "Enregistrer le rendu"},
    {"Render the view (without the interface) to an image in your library: Library > Image lists it, and the status "
     "bar names the file. Material sets its size (twice the view by default), shape (the view's, 1:1, 16:9, 9:16, "
     "4:3) and format (PNG or JPG).",
     "Effectuez un rendu de la vue (sans l'interface) vers une image dans votre bibliothèque: "
     "Bibliothèque > Image la répertorie, et la barre d'état nomme le fichier. Matériau définit sa "
     "taille (le double de la vue par défaut), sa forme (celle de la vue, 1:1, 16:9, 9:16, 4:3) et "
     "son format (PNG ou JPG)."},
    // --- MemoryConfirm.cpp (tools/i18n/coverage.py) ---
    {"Not enough free memory", "Mémoire libre insuffisante"},
    {"If the computer runs out of memory it can stop responding and SculptForge may close without saving. Close other "
     "apps (or save first) before you go on.",
     "Si l'ordinateur manque de mémoire, il peut cesser de répondre et SculptForge pourrait se fermer "
     "sans enregistrer. Fermez d'autres applications (ou enregistrez d'abord) avant de continuer."},
    {"Continue anyway", "Continuer quand même"},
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
    {"Blend across Parts", "Fondre entre les Pièces"},
    {"Smooth and Dynamic strokes blend the Part you sculpt into the shown Parts it overlaps. With Dynamic on, a stroke that starts where another Part crosses this one first merges the two into one Part (the originals are kept, hidden; Undo brings them back), so the seam remeshes and smooths away. With Dynamic off, Smooth rounds this Part into the other along the seam and keeps them apart. Off at first. Saved with the preferences and the project.",
     "Les traits de Smooth et Dynamique fondent la Pièce que vous sculptez dans les Pièces visibles qu'elle chevauche. Avec Dynamique activé, un trait qui commence là où une autre Pièce croise celle-ci fusionne d'abord les deux en une seule Pièce (les originaux sont conservés, masqués ; Annuler les restaure), afin que la jonction soit remaillée et s'efface au lissage. Avec Dynamique désactivé, Smooth arrondit cette Pièce vers l'autre le long de la jonction et les garde séparées. Désactivé au départ. Enregistré avec les préférences et le projet."},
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
    // --- PanelAi.cpp (tools/i18n/coverage.py) ---
    {"Enable AI features", "Activer les fonctionnalités d'IA"},
    {"Brush Lab: describe a brush in words and AI builds it; tweak the recipe with sliders.",
     "Brush Lab: décrivez un pinceau avec des mots et l'IA le crée; ajustez la recette avec des curseurs."},
    {"Turn an image or a description into a sculptable model (Hugging Face, fal.ai, Meshy, ComfyUI or offline).",
     "Transformez une image ou une description en un modèle sculptable (Hugging Face, fal.ai, Meshy, "
     "ComfyUI ou hors ligne)."},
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
    // --- PanelBlender.cpp (tools/i18n/coverage.py) ---
    {"Load what Blender sends as soon as it arrives (checked once a second). Off: use Receive from Blender.",
     "Chargez ce que Blender envoie dès son arrivée (vérifié une fois par seconde). Désactivé: "
     "utilisez Receive from Blender."},
    // --- PanelBrushes.cpp (tools/i18n/coverage.py) ---
    {"Follow stroke direction", "Suivre la direction du trait"},
    {"The alpha turns with the stroke: its top points the way you are drawing, for scales, stitches and hair that "
     "line up along the stroke. Small wobbles are smoothed out (the direction is taken every 20 pixels, as Blender's "
     "Rake does). Angle still adds its turn.",
     "L'alpha tourne avec le trait: son sommet pointe dans la direction de tracé, pour des écailles, "
     "des coutures et des poils qui s'alignent le long du trait. Les légères oscillations sont "
     "lissées (la direction est relevée tous les 20 pixels, comme le fait Rake dans Blender). Angle "
     "ajoute toujours sa rotation."},
    {"Turn the alpha by a fixed angle in degrees (counter-clockwise); Ctrl+click to type.",
     "Tournez l'alpha d'un angle fixe en degrés (dans le sens inverse des aiguilles d'une montre); "
     "Ctrl+clic pour saisir."},
    {"Angle jitter %.0f", "Variation d'angle %.0f"},
    {"The stamp turns with you: with Drag Stamp its top points the way you drag; in a dots stroke it turns along "
     "the stroke. Off, Drag Stamp only sets the size and the stamp keeps Angle's turn. Slide Stamp never turns "
     "while you slide it.",
     "Le tampon tourne avec vous: avec Drag Stamp son sommet pointe dans la direction où vous "
     "glissez; dans un trait de points il s'oriente le long du trait. Désactivé, Drag Stamp définit "
     "uniquement la taille et le tampon conserve la rotation d'Angle. Slide Stamp ne tourne jamais "
     "pendant que vous le faites glisser."},
    {"Angle jitter", "Variation d'angle"},
    {"Add to alpha pool", "Ajouter au pool d'alphas"},
    {"Alpha pool", "Pool d'alphas"},
    {"Alpha pool: empty", "Pool d'alphas: vide"},
    {"Each dab and each Drag Stamp takes one of these alphas at random, ahead of the brush's own alpha. Clear puts the brush's own alpha back. Kept until you quit.", "Chaque touche et chaque Drag Stamp prend un de ces alphas au hasard, avant le propre alpha du "
     "pinceau. Effacer rétablit l'alpha propre du pinceau. Conservé jusqu'à ce que vous quittiez."},
    {"Make each dab bigger or smaller by a random amount, up to this many percent either way: wood grain, pores and chips that are never the same size twice.", "Rendez chaque touche plus grande ou plus petite d'une valeur aléatoire, jusqu'à ce pourcentage "
     "dans un sens ou dans l'autre: grain du bois, pores et éclats qui n'ont jamais deux fois la même "
     "taille."},
    {"Move each dab off the cursor by a random amount, up to this many percent of the brush radius, so a line of stamps does not sit in a tidy row.", "Déplacez chaque touche par rapport au curseur d'une valeur aléatoire, jusqu'à ce pourcentage du "
     "rayon du pinceau, afin qu'une ligne de tampons ne forme pas une rangée parfaite."},
    {"Position jitter", "Variation de position"},
    {"Position jitter %.0f%%", "Variation de position %.0f%%"},
    {"Right-click an alpha in the Library or the alpha list and pick Add to alpha pool, or right-click a folder of images and pick Use folder as alpha pool. Then every dab takes one of them at random, so scanned planks or pores never repeat. Tile does not apply to pool alphas.", "Faites un clic droit sur un alpha dans la Bibliothèque ou la liste d'alphas et choisissez "
     "Ajouter au pool d'alphas, ou faites un clic droit sur un dossier d'images et choisissez "
     "Utiliser le dossier comme pool d'alphas. Chaque touche prend alors l'un d'eux au hasard, de "
     "sorte que les planches numérisées ou les pores ne se répètent jamais. Répétition ne s'applique "
     "pas aux alphas du pool."},
    {"Scale jitter", "Variation d'échelle"},
    {"Scale jitter %.0f%%", "Variation d'échelle %.0f%%"},
    {"Use folder as alpha pool", "Dossier comme pool d'alphas"},
    {"Turn each dab by a random angle, up to this many degrees either way: breaks up repeats in skin, rock and noise "
     "alphas.",
     "Tournez chaque touche d'un angle aléatoire, jusqu'à ce nombre de degrés dans un sens ou dans "
     "l'autre: brise les répétitions dans les alphas de peau, de roche et de bruit."},
    {"Tile across %.0f", "Répéter horizontalement %.0f"},
    {"Tile across", "Répéter horizontalement"},
    {"Repeat the alpha this many times across the brush (1 = once).",
     "Répétez l'alpha ce nombre de fois horizontalement sur le pinceau (1 = une fois)."},
    {"Tile down %.0f", "Répéter verticalement %.0f"},
    {"Tile down", "Répéter verticalement"},
    {"Repeat the alpha this many times down the brush (1 = once).",
     "Répétez l'alpha ce nombre de fois verticalement sur le pinceau (1 = une fois)."},
    // --- PanelCut.cpp (tools/i18n/coverage.py) ---
    {"Depth", "Profondeur"},
    // --- PanelExtract.cpp (tools/i18n/coverage.py) ---
    {"Smooths the extracted edge, which otherwise follows the mask's triangles in steps (0 = as masked).",
     "Lisse le bord extrait, qui suit sinon les triangles du masque par paliers (0 = tel que masqué)."},
    {"Thickness of the shell, as a fraction of the Part's size (0.015 is 1.5%). Negative grows it inward; 0 makes a "
     "single-sided surface.",
     "Épaisseur de la coque, sous forme de fraction de la taille de la Pièce (0.015 correspond à "
     "1.5%). Une valeur négative l'étend vers l'intérieur; 0 crée une surface simple face."},
    {"Reshape > Smooth smooths without shrinking the form (Taubin smoothing) instead of the plain smooth, which "
     "also shrinks it.",
     "Remodeler > Smooth lisse sans rétrécir la forme (lissage de Taubin) contrairement au lissage "
     "ordinaire, qui la rétrécit également."},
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
    // --- PanelFill.cpp (tools/i18n/coverage.py) ---
    {"Fill Layers", "Calques de remplissage"},
    {"New Fill Layer", "Nouveau calque de remplissage"},
    {"Add a Fill layer: a material over the whole Part through a mask you build from effects (Edge Wear, Dirt, "
     "Gradient, Thickness, Light Direction, Noise, a painted mask, Levels, Blur, Invert). Change it any time; it "
     "follows the sculpt.",
     "Ajoutez un calque de remplissage: un matériau sur toute la Pièce à travers un masque construit "
     "à partir d'effets (Usure des arêtes, Saleté, Dégradé, Épaisseur, Direction de la lumière, "
     "Bruit, masque peint, Niveaux, Flou, Inverser). Modifiez-le à tout moment; il suit la sculpture."},
    {"Material Recipe", "Recette de matériau"},
    {"Lay a ready-made stack of Fill layers on the Part: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. They "
     "read the Part's Mesh Maps, so each model wears where it would. Undoable.",
     "Appliquez une pile prête à l'emploi de calques de remplissage sur la Pièce: Métal usé, Arêtes "
     "peintes, Saleté et poussière, Fer rouillé, Cire, Tache d'huile. Ils lisent les Mesh Maps de la "
     "Pièce, pour que chaque modèle s'use là où il le devrait. Annulable."},
    {"Baking Mesh Maps...", "Bake des Mesh Maps en cours..."},
    {"No Mesh Maps yet", "Aucune Mesh Map pour l'instant"},
    {"Mesh Maps", "Mesh Maps"},
    {"Ambient occlusion, curvature, thickness, position, world normal and ID of the Part on its texture's UVs, which "
     "Fill layers read. Baked in the background when a Fill layer needs them; with Live on, the tiles near what you "
     "sculpt are baked again after each stroke.",
     "Occlusion ambiante, courbure, épaisseur, position, normale universelle et ID de la Pièce sur "
     "les UV de sa texture, que les calques de remplissage lisent. Bake en arrière-plan lorsqu'un "
     "calque de remplissage en a besoin; avec Direct activé, les tuiles proches de votre zone de "
     "sculpture sont à nouveau bake après chaque trait."},
    {"Fill colour", "Couleur de remplissage"},
    {"The base colour the Fill layer lays down.", "Couleur de base appliquée par le calque de remplissage."},
    {"Paint on the model with this layer active (Alt erases)", "Peindre sur le modèle avec ce calque actif (Alt efface)"},
    {"Add mask effect", "Ajouter un effet de masque"},
    {"Add an effect to the bottom of the mask stack. Generators read the Mesh Maps: Edge Wear (convex edges), Dirt (crevices), Gradient, Thickness (thin parts), Light Direction (surfaces facing up). Noise is in 3D, so it has no UV seams. Pattern tiles an alpha along the UVs and joins the island borders. Paint lets you paint the mask with the Paint brush.",
     "Ajoutez un effet au bas de la pile de masques. Les générateurs lisent les Mesh Maps: Usure des arêtes (arêtes convexes), Saleté (crevasses), Dégradé, Épaisseur (parties fines), Direction de la lumière (surfaces orientées vers le haut). Le bruit est en 3D, il n'a donc pas de raccords d'UV. Motif répète un alpha le long des UV et raccorde les bords des îlots. Peinture vous permet de peindre le masque avec le pinceau Peinture."},
    // --- PanelForgeSpheres.cpp (tools/i18n/coverage.py) ---
    {"Add a Forge Sphere Part: one root sphere to block out a body, creature or plant from. Click a sphere to grow "
     "limbs from it, drag them into place and proportion, check the skin with Preview (A), then Make Mesh.",
     "Ajoutez une Pièce Forge Spheres: une sphère racine pour dégrossir un corps, une créature ou une "
     "plante. Cliquez sur une sphère pour en faire pousser des membres, faites-les glisser pour "
     "ajuster la position et les proportions, vérifiez la peau avec Aperçu (A), puis Créer le "
     "maillage."},
    {"Build without switching modes: click a sphere to grow a new one from it, drag a sphere to move it, drag "
     "near its edge to resize it (the cursor shows which). Click a link between two spheres to add a joint "
     "there, and drag to place it. Alt+click a sphere to delete it.",
     "Construisez sans changer de mode: cliquez sur une sphère pour en faire pousser une nouvelle, "
     "faites glisser une sphère pour la déplacer, faites glisser près de son bord pour la "
     "redimensionner (le curseur indique l'action). Cliquez sur une liaison entre deux sphères pour y "
     "ajouter une articulation, et faites glisser pour la placer. Alt+clic sur une sphère pour la "
     "supprimer."},
    {"Drag a sphere to move it; the links stretch to follow. Symmetry moves its mirror twin too.",
     "Faites glisser une sphère pour la déplacer; les liaisons s'étirent pour suivre. La symétrie "
     "déplace également son double en miroir."},
    {"Drag a sphere up or right to make it bigger, down or left to make it smaller.",
     "Faites glisser une sphère vers le haut ou vers la droite pour l'agrandir, vers le bas ou vers "
     "la gauche pour la rétrécir."},
    {"Drag a sphere to move it; it stays under the pointer at its depth and the links stretch to follow. Hold Shift to swing it around the sphere it grows from (its link keeps its length). Symmetry moves its mirror twin too.",
     "Faites glisser une sphère pour la déplacer; elle reste sous le pointeur à sa profondeur et les "
     "liaisons s'étirent pour suivre. Maintenez Shift pour la faire pivoter autour de la sphère dont "
     "elle est issue (sa liaison conserve sa longueur). La symétrie déplace également son double en "
     "miroir."},
    {"Snap to Surface",
     "Aligner sur la surface"},
    {"Move Branch",
     "Déplacer la branche"},
    {"Moving a sphere puts its centre on the surface of the sphere under the pointer (off them, it moves at its depth as usual). Handy for seating a head or limb on the body.",
     "Déplacer une sphère place son centre sur la surface de la sphère sous le pointeur (en dehors, "
     "elle se déplace à sa profondeur comme d'habitude). Pratique pour asseoir une tête ou un membre "
     "sur le corps."},
    {"Moving a sphere carries everything that grows from it along, keeping its shape: drag a leg and the foot comes too, drag the body and the whole creature moves. Off, only the sphere moves and its links stretch.",
     "Déplacer une sphère entraîne tout ce qui en découle, en conservant sa forme: faites glisser une "
     "jambe et le pied vient avec, faites glisser le corps et toute la créature se déplace. "
     "Désactivé, seule la sphère se déplace et ses liaisons s'étirent."},
    {"Drag places child", "Glisser place l'enfant"},
    {"Child size", "Taille enfant"},
    {"Child size %.2f", "Taille enfant %.2f"},
    {"How big a new sphere is, in its parent's radii. A Draw click and Drag places child start from this size.",
     "La taille d'une nouvelle sphère, en rayons de son parent. Un clic de Dessiner et Glisser place l'enfant partent de cette taille."},
    {"Draw: dragging on a sphere grows a new sphere and moves it away from it (one drag places a limb joint) "
     "instead of moving the sphere. Off, hold Ctrl while you drag for the same.",
     "Dessiner: faire glisser sur une sphère en fait pousser une nouvelle et l'éloigne d'elle (un "
     "seul glissement place une articulation de membre) au lieu de déplacer la sphère. Désactivé, "
     "maintenez Ctrl pendant que vous faites glisser pour obtenir le même effet."},
    {"click: add  drag: move", "clic: ajouter  glisser: déplacer"},
    {"drag: add", "glisser: ajouter"},
    {"drag: resize", "glisser: redimensionner"},
    {"Delete Selected", "Supprimer la sélection"},
    {"Delete the selected sphere (the one you last clicked or added, outlined in orange) and everything growing from "
     "it. The root stays.",
     "Supprimez la sphère sélectionnée (la dernière cliquée ou ajoutée, surlignée en orange) et tout "
     "ce qui en découle. La racine reste."},
    {"Insert Between", "Insérer entre"},
    {"Add a joint halfway along the link from the selected sphere to the one it grows from.",
     "Ajoutez une articulation à mi-chemin le long de la liaison entre la sphère sélectionnée et "
     "celle dont elle est issue."},
    {"Set as Root", "Définir comme racine"},
    {"Make the selected sphere the root: the armature keeps its shape and grows from there (the links on the way turn "
     "around).",
     "Faites de la sphère sélectionnée la racine: l'armature conserve sa forme et se développe à "
     "partir de là (les liaisons intermédiaires s'inversent)."},
    {"Show the skin Make Mesh would build instead of the spheres. Turn it off to edit the spheres again.",
     "Affichez la peau que Créer le maillage construirait au lieu des sphères. Désactivez-le pour "
     "éditer à nouveau les sphères."},
    {"Build the skin as a new, sculptable Part right below (watertight quads, one face group per link), like Make "
     "Adaptive Skin. The Forge Sphere Part is hidden and kept: show it to change the proportions and make a new mesh.",
     "Construisez la peau sous forme d'une nouvelle Pièce sculptable juste en dessous (quads "
     "étanches, un groupe de faces par liaison), comme Créer une peau adaptative. La Pièce Forge "
     "Spheres est masquée et conservée: affichez-la pour modifier les proportions et créer un nouveau "
     "maillage."},
    {"How dense Make Mesh's skin is: cells across the model's longest side. 128 suits a blockout; raise it for thin "
     "fingers or tails.",
     "Densité de la peau de Créer le maillage: cellules le long du côté le plus long du modèle. 128 "
     "convient à un dégrossissage; augmentez la valeur pour des doigts fins ou des queues."},
    {"Forge Sphere insert", "Insertion Forge Sphere"},
    {"Forge Sphere add", "Ajout Forge Sphere"},
    // --- PanelGeometry.cpp (tools/i18n/coverage.py) ---
    {"The subdivision level to sculpt at: 1 is the base cage, the highest has the finest detail. D / Shift+D step up "
     "/ down. Detail is kept on every level.",
     "Niveau de subdivision auquel sculpter: 1 est la cage de base, le plus élevé offre les détails "
     "les plus fins. D / Shift+D monte / descend d'un niveau. Les détails sont conservés à chaque "
     "niveau."},
    {"Micro levels above the highest subdivision level: each 4x the triangles, stored as one 16-bit displacement per "
     "point (no mesh), so 300 million triangles take about 0.4 GB and sculpt in real time. Move reshapes the level "
     "below and the detail rides along.",
     "Micro-niveaux au-dessus du niveau de subdivision le plus élevé: chacun multiplie les triangles "
     "par 4, stocké sous forme d'un déplacement 16 bits par point (aucun maillage), de sorte que 300 "
     "millions de triangles occupent environ 0.4 Go et se sculptent en temps réel. Move remodèle le "
     "niveau inférieur et les détails suivent."},
    // --- PanelIntegrations.cpp (tools/i18n/coverage.py) ---
    {"Show SculptForge on Discord", "Afficher SculptForge sur Discord"},
    {"Your Discord profile shows SculptForge, its icon, the time since you started it and one word for what you're "
     "doing: Sculpting, Painting or Idle. Sent only to the Discord app on this computer, which shows it to your "
     "friends. Needs the Discord app running. New installs on macOS and Linux start with it on; the Windows installer asks.",
     "Votre profil Discord affiche SculptForge, son icône, le temps écoulé depuis son lancement et un mot pour indiquer votre activité: Sculpture, Peinture ou Inactif. Envoyé uniquement à l'application Discord de cet ordinateur, qui l'affiche à vos amis. Nécessite que l'application Discord soit en cours d'exécution. Activé sur les nouvelles installations macOS et Linux ; l'installateur Windows pose la question."},
    {"Shown on your Discord profile: SculptForge, its icon, the time since you started it, and Sculpting, Painting "
     "or Idle (nothing done for five minutes). Sent only to the Discord app on this computer. Nothing else: no "
     "file names, folders, Part names, user name or model details.",
     "Affiché sur votre profil Discord: SculptForge, son icône, le temps écoulé depuis son lancement, "
     "et Sculpture, Peinture ou Inactif (aucune action pendant cinq minutes). Envoyé uniquement à "
     "l'application Discord de cet ordinateur. Rien d'autre: aucun nom de fichier, dossier, nom de "
     "Pièce, nom d'utilisateur ou détail du modèle."},
    {"Discord now shows only SculptForge and what you're doing, never the file name or a challenge theme. Those "
     "two options are gone.",
     "Discord n'affiche désormais que SculptForge et votre activité, jamais le nom du fichier ni un "
     "thème de défi. Ces deux options ont disparu."},
    // --- PanelKelvinlet.cpp (tools/i18n/coverage.py) ---
    {"How the Kelvinlet brushes' material keeps its volume (Poisson's ratio): 0 is rubbery (it stretches without "
     "bulging), 100 is incompressible clay (pressing in bulges the surface up around the thumb, pulling out draws "
     "the sides in).",
     "Manière dont le matériau des pinceaux Kelvinlet conserve son volume (coefficient de Poisson): 0 "
     "est élastique (s'étire sans gonfler), 100 est de l'argile incompressible (enfoncer fait gonfler "
     "la surface autour du pouce, tirer vers l'extérieur rentre les côtés)."},
    {"A tighter, more pointed peak at the brush centre with the same soft reach (a smaller inner scale of the "
     "multi-scale Kelvinlet): for pulling points and tips.",
     "Une crête plus serrée et plus pointue au centre du pinceau avec la même portée douce (une "
     "échelle interne plus petite du Kelvinlet multi-échelle): pour étirer des pointes et des "
     "extrémités."},
    {"Detail Clone: the distance between stamps along the stroke, in stamp widths (1 = edge to edge).",
     "Detail Clone: distance entre les empreintes le long du trait, en largeurs d'empreinte (1 = bord "
     "à bord)."},
    {"Detail Clone: each stamp's top turns with the stroke (a row of scales or rivets along a curve); off, every "
     "stamp keeps the screen's up.",
     "Detail Clone: le haut de chaque empreinte tourne avec le trait (une rangée d'écailles ou de "
     "rivets le long d'une courbe); désactivé, chaque empreinte conserve l'orientation haute de "
     "l'écran."},
    {"Alpha and VDM from the viewport: drag a square over any sculpted detail (Shift for a circle) and capture it as "
     "a grayscale height alpha and as a vector displacement brush, ready to stamp with the VDM brush or along "
     "strokes with Detail Clone, and to save in your library.",
     "Alpha et VDM depuis la vue: faites glisser un carré sur n'importe quel détail sculpté (Shift "
     "pour un cercle) et capturez-le sous forme d'alpha de hauteur en niveaux de gris et de pinceau à "
     "déplacement vectoriel, prêt à être appliqué avec le pinceau VDM ou le long des traits avec "
     "Detail Clone, et à être enregistré dans votre bibliothèque."},
    {"What counts as the detail: the capture is the surface minus a smoothed copy of itself. 0 measures from a flat "
     "plane (the whole shape); higher takes away more of the broad form, so a detail on a curved arm or cheek "
     "captures flat. The VDM keeps each point's sideways offset too (overhangs).",
     "Ce qui est considéré comme détail: la capture correspond à la surface moins une copie lissée "
     "d'elle-même. 0 mesure à partir d'un plan plat (la forme entière); une valeur plus élevée "
     "supprime davantage la forme générale, de sorte qu'un détail sur un bras courbé ou une joue est "
     "capturé à plat. Le VDM conserve également le décalage latéral de chaque point (surplombs)."},
    {"Fades the capture out toward its border, so stamps blend into any surface.",
     "Atténue la capture vers sa bordure, pour que les empreintes se fondent sur n'importe quelle surface."},
    {"Pixels a side of the alpha and the map (512 or less suits most details).",
     "Pixels par côté de l'alpha et de la texture (512 ou moins convient à la plupart des détails)."},
    {"Height alpha: measure from a plane fitted to the surface (a tilted surface captures level) instead of the "
     "screen's plane.",
     "Alpha de hauteur: mesurer à partir d'un plan ajusté à la surface (une surface inclinée est "
     "capturée à niveau) au lieu du plan de l'écran."},
    {"Height alpha: white = deepest (for carving brushes).",
     "Alpha de hauteur: blanc = le plus profond (pour les pinceaux à graver)."},
    {"What the alpha and the VDM are called in your library (the same name replaces).",
     "Nom de l'alpha et du VDM dans votre bibliothèque (un nom identique remplace)."},
    {"Make the height capture the brush alpha (it shapes every brush's stamp).",
     "Faire de la capture de hauteur l'alpha du pinceau (façonne l'empreinte de chaque pinceau)."},
    {"Make the capture the VDM brush's map and pick the VDM brush (Drag Stamp stamps it).",
     "Faire de la capture la texture du pinceau VDM et choisir le pinceau VDM (Glisser empreinte "
     "l'applique)."},
    {"Paint copies of the captured detail along your strokes, each turned to follow the stroke.",
     "Peignez des copies du détail capturé le long de vos traits, chacune orientée pour suivre le trait."},
    {"Keep both: the alpha as a PNG in your Library Alphas folder, the VDM in your brush library (Alpha picker, Brush "
     "> Vector Displacement and the Library's Brush tab), with thumbnails.",
     "Conserver les deux: l'alpha au format PNG dans votre dossier Bibliothèque Alphas, le VDM dans "
     "votre bibliothèque de pinceaux (sélecteur Alpha, Pinceau > Déplacement vectoriel et onglet "
     "Pinceaux de la bibliothèque), avec miniatures."},
    // --- PanelMasking.cpp (tools/i18n/coverage.py) ---
    {"Mask ridges, peaks and sharp edges (replaces the mask; uses the mask strength)",
     "Masquer les crêtes, pics et arêtes vives (remplace le masque; utilise l'intensité du masque)"},
    {"Mask where the vertex paint is close to the main colour (the left shelf's swatch); Tolerance sets how close.",
     "Masquer là où la peinture de sommets est proche de la couleur principale (l'échantillon de "
     "l'étagère gauche); Tolérance définit la proximité."},
    {"Mask what faces the camera (or faces up or down; Facing below), within the angle: e.g. the front of a face, or "
     "the top of a rock.",
     "Masquer ce qui fait face à la caméra (ou orienté vers le haut ou le bas; Orientation "
     "ci-dessous), dans la limite de l'angle: par ex. l'avant d'un visage ou le dessus d'un rocher."},
    {"Mask the open edges of the mesh and the edge rings inside them, so sculpting never moves the border. Replaces "
     "the mask and uses the mask strength. A closed mesh has no open edges.",
     "Masquer les arêtes ouvertes du maillage et les boucles d'arêtes à l'intérieur, afin que la "
     "sculpture ne déplace jamais la bordure. Remplace le masque et utilise l'intensité du masque. Un "
     "maillage fermé n'a pas d'arêtes ouvertes."},
    {"Cavity / peaks threshold %.2f", "Seuil de cavité / pics %.2f"},
    {"How deep a crease (By cavity) or how sharp a ridge (By peaks) must be: 0 takes anything, higher only the "
     "strongest.",
     "Profondeur d'un pli (Par cavité) ou netteté d'une crête (Par pics) requise: 0 prend tout, une "
     "valeur plus élevée uniquement les plus marquées."},
    {"Colour tolerance %.2f", "Tolérance de couleur %.2f"},
    {"Border rings %d", "Anneaux de bordure %d"},
    {"Face Group borders", "Bordures de groupes de faces"},
    {"By border also masks where face groups meet.",
     "Par bordure masque également là où les groupes de faces se rencontrent."},
    {"Soft", "Doux"},
    {"By border fades the mask from the border towards the innermost ring.",
     "Par bordure atténue le masque de la bordure vers l'anneau le plus intérieur."},
    // --- PanelMaya.cpp (tools/i18n/coverage.py) ---
    {"Get automatically", "Obtenir automatiquement"},
    {"Load what Maya sends as soon as it arrives: SculptForge checks the exchange folder's manifest every "
     "250 ms (its modification time and size only). On once you choose the folder; off: use Get from Maya.",
     "Chargez ce que Maya envoie dès son arrivée: SculptForge vérifie le manifeste du dossier "
     "d'échange toutes les 250 ms (date de modification et taille uniquement). Activé dès que vous "
     "choisissez le dossier; désactivé: utilisez Obtenir depuis Maya."},
    {"Turn the Maya bridge off", "Désactiver le pont Maya"},
    {"Forget the exchange folder; nothing in it is deleted.",
     "Oublier le dossier d'échange; rien à l'intérieur n'est supprimé."},
    // --- PanelPacks.cpp (tools/i18n/coverage.py) ---
    {"Install Pack...", "Installer un pack..."},
    {"Install a SculptForge pack (.sfpack): brushes, alphas, Lit Spheres, Material Recipes, VDMs, keymaps, pie menus "
     "and macros. A review shows exactly what's inside, its license and its author before anything is installed. "
     "Packs hold data only: nothing in one ever runs.",
     "Installez un pack SculptForge (.sfpack): pinceaux, alphas, Lit Spheres, Recettes de matériaux, "
     "VDM, configurations de touches, menus circulaires et macros. Un aperçu affiche exactement le "
     "contenu, sa licence et son auteur avant toute installation. Les packs ne contiennent que des "
     "données: rien ne s'exécute jamais."},
    {"New Pack...", "Nouveau pack..."},
    {"Make a pack from your own brushes, alphas, Lit Spheres, Material Recipe, VDMs, pie menus, shortcuts and macros, "
     "to share as one .sfpack file.",
     "Créez un pack à partir de vos propres pinceaux, alphas, Lit Spheres, Recettes de matériaux, "
     "VDM, menus circulaires, raccourcis et macros, à partager sous la forme d'un fichier .sfpack "
     "unique."},
    {"Packs", "Packs"},
    {"Library > Packs: the installed packs. Switch one off or remove it, apply its keymap, add its pie menus.",
     "Bibliothèque > Packs: les packs installés. Désactivez-en un ou supprimez-le, appliquez sa "
     "configuration de touches, ajoutez ses menus circulaires."},
    {"Record Macro", "Enregistrer une macro"},
    {"Start recording: the commands you run (menus, buttons, the console) are kept as a macro until you press it "
     "again. Files inside the project folder are kept as relative paths, any other file is asked for when the macro "
     "runs.",
     "Démarrer l'enregistrement: les commandes exécutées (menus, boutons, console) sont conservées "
     "sous forme de macro jusqu'à ce que vous appuyiez à nouveau. Les fichiers situés dans le dossier "
     "du projet sont conservés sous forme de chemins relatifs, tout autre fichier est demandé lors de "
     "l'exécution de la macro."},
    {"Macro Editor", "Éditeur de macro"},
    {"Write or change a macro: SculptForge commands, one per line, checked as you type. Only SculptForge's own "
     "commands, nothing that reaches the network, and files only inside the project folder or picked when it runs.",
     "Écrivez ou modifiez une macro: commandes SculptForge, une par ligne, vérifiées pendant la "
     "frappe. Uniquement les commandes propres à SculptForge, rien qui n'accède au réseau, et des "
     "fichiers uniquement situés dans le dossier du projet ou choisis lors de l'exécution."},
    {"Macros", "Macros"},
    {"Install Pack", "Installer le pack"},
    {"This pack can't be installed", "Ce pack ne peut pas être installé"},
    {"Nothing was installed. SculptForge only installs packs that pass every check: plain data files of the kinds a "
     "pack may hold, listed in its pack.json, within safe sizes, with nothing that could leave the pack's folder.",
     "Rien n'a été installé. SculptForge n'installe que les packs qui passent tous les contrôles: "
     "fichiers de données simples des types autorisés dans un pack, répertoriés dans son pack.json, "
     "avec des tailles sûres, sans rien qui puisse sortir du dossier du pack."},
    {"Member pack", "Pack de membre"},
    {"Author:", "Auteur:"},
    {"License:", "Licence:"},
    {"Replaces the installed version", "Remplace la version installée"},
    {"Contains:", "Contient:"},
    {"No license text in the pack (see License above).",
     "Aucun texte de licence dans le pack (voir Licence ci-dessus)."},
    {"Packs hold data only: nothing in this one runs on install or when a project opens. Its macros list their "
     "commands and ask before they first run.",
     "Les packs ne contiennent que des données: rien dans celui-ci ne s'exécute à l'installation ni à "
     "l'ouverture d'un projet. Ses macros affichent leurs commandes et demandent confirmation avant "
     "leur première exécution."},
    {"Keymaps and pie menus are only applied when you choose to (Library > Packs).",
     "Les configurations de touches et les menus circulaires ne sont appliqués que si vous le "
     "choisissez (Bibliothèque > Packs)."},
    {"Install", "Installer"},
    {"Copy the pack into SculptForge's packs folder and add its items to the lists.",
     "Copiez le pack dans le dossier packs de SculptForge et ajoutez ses éléments aux listes."},
    {"Stop Recording", "Arrêter l'enregistrement"},
    {"Safe mode (--no-packs): no pack is loaded this session",
     "Mode sans échec (--no-packs): aucun pack n'est chargé pour cette session"},
    {"No packs installed. Drop a .sfpack on the window or use Install Pack...",
     "Aucun pack installé. Déposez un fichier .sfpack sur la fenêtre ou utilisez Installer un pack..."},
    {"Pack on", "Pack activé"},
    {"Off: its items leave the lists until you switch it on again (nothing is deleted).",
     "Désactivé: ses éléments quittent les listes jusqu'à ce que vous le réactiviez (rien n'est supprimé)."},
    {"Free for everyone. Insiders will get each release about two weeks early, starting with SculptForge 2027, and a vote on what's next.",
     "Gratuit pour tous. Les Insiders recevront chaque version environ deux semaines à l'avance, à partir de SculptForge 2027, et un vote sur la suite."},
    {"Hold Ctrl over any control to see what it does. Shift+F1 opens the guide any time.", "Maintenez Ctrl sur n'importe quel contrôle pour voir sa fonction. Shift+F1 ouvre le guide à "
     "tout moment."},
    {"Opens in your browser.", "S'ouvre dans votre navigateur."},
    {"Your art is never uploaded or used for training.", "Vos créations artistiques ne sont jamais téléversées ni utilisées pour l'entraînement."},
    {"Details", "Détails"},
    {"Remove", "Supprimer"},
    {"Delete the pack and everything it brought. Your own files are never touched.",
     "Supprimez le pack et tout ce qu'il a apporté. Vos propres fichiers ne sont jamais modifiés."},
    {"Apply keymap", "Appliquer les touches"},
    {"Add pie menu", "Ajouter un menu circulaire"},
    {"Run", "Exécuter"},
    {"Your macros", "Vos macros"},
    {"Pack keymaps", "Configurations de touches du pack"},
    {"Take the keys of this keymap from an installed pack (only actions SculptForge knows; a key another action had "
     "moves here). Saved automatically.",
     "Récupérez les touches de cette configuration à partir d'un pack installé (uniquement les "
     "actions connues de SculptForge; une touche attribuée à une autre action est déplacée ici). "
     "Enregistré automatiquement."},
    {"New Pack", "Nouveau pack"},
    {"The pack's name, shown next to every item it brings.",
     "Nom du pack, affiché à côté de chaque élément qu'il apporte."},
    {"Id", "Id"},
    {"Its folder name: lower-case letters, digits, '.', '_' or '-'. A newer version keeps the same id.",
     "Nom de son dossier: lettres minuscules, chiffres, '.', '_' ou '-'. Une version plus récente "
     "conserve le même identifiant."},
    {"Version", "Version"},
    {"Author", "Auteur"},
    {"Who made it (shown when it's installed).", "Créateur (affiché lors de l'installation)."},
    {"License", "Licence"},
    {"For example CC-BY-4.0, CC0-1.0 or your own terms.", "Par exemple CC-BY-4.0, CC0-1.0 ou vos propres conditions."},
    {"Member pack (insider channel)", "Pack de membre (canal insider)"},
    {"Marks the pack as a members' pack (Member Requests). Display only: anyone can install it.",
     "Marque le pack comme pack réservé aux membres (Member Requests). Affichage uniquement: tout le "
     "monde peut l'installer."},
    {"Nothing of your own yet: save brushes, put alphas and Lit Spheres in your Library folders, record a macro...",
     "Rien de personnel pour l'instant: enregistrez des pinceaux, placez des alphas et des Lit "
     "Spheres dans vos dossiers Bibliothèque, enregistrez une macro..."},
    {"Save Pack...", "Enregistrer le pack..."},
    {"Save Pack", "Enregistrer le pack"},
    {"Write the .sfpack, checked exactly as an install would check it.",
     "Écrivez le fichier .sfpack, vérifié exactement comme lors d'une installation."},
    {"Run Macro?", "Exécuter la macro?"},
    {"Your macro", "Votre macro"},
    {"Files it uses stay inside the project folder.",
     "Les fichiers qu'elle utilise restent dans le dossier du projet."},
    {"Run it now. You won't be asked again for this macro unless it changes.",
     "Exécutez-la maintenant. La confirmation ne sera plus demandée pour cette macro, sauf si elle "
     "est modifiée."},
    {"One command per line, as in the console (# starts a comment). Files: a path inside the project folder, or ? to "
     "pick one when it runs.",
     "Une commande par ligne, comme dans la console (# commence un commentaire). Fichiers: un chemin "
     "dans le dossier du projet, ou ? pour en choisir un à l'exécution."},
    {"Recording macro", "Enregistrement de la macro"},
    // --- PanelPaintLayers.cpp (tools/i18n/coverage.py) ---
    {"New layer", "Nouveau calque"},
    {"A paint layer, as in Tool > Paint Layers. Click to paint on it. Layers composite bottom to top with their blend mode and opacity.",
     "Un calque de peinture, comme dans Outil > Calques de peinture. Cliquez pour peindre dessus. Les "
     "calques se composent de bas en haut selon leur mode de fusion et leur opacité."},
    {"Fill layer with a mask. Edit it under Tool > Paint Layers.", "Calque de remplissage avec un masque. Modifiez-le sous Outil > Calques de peinture."},
    {"Lock the layer: the Paint brush, fills, clears and merges leave it alone.",
     "Verrouillez le calque: le pinceau Peinture, les remplissages, les effacements et les fusions "
     "n'y touchent pas."},
    {"Show or hide the layer. Hidden layers don't show or export.",
     "Affichez ou masquez le calque. Les calques masqués ne s'affichent pas et ne s'exportent pas."},
    {"How the active layer mixes with the layers below, with Photoshop's maths: Multiply darkens, Screen lightens, "
     "Overlay adds contrast (50% grey changes nothing), Add brightens, ...",
     "Manière dont le calque actif se mélange avec les calques inférieurs, selon les calculs de "
     "Photoshop: Produit assombrit, Superposition éclaircit, Incrustation ajoute du contraste (50% de "
     "gris ne change rien), Ajouter illumine, ..."},
    {"How strongly the active layer shows (0-100%). Painting keeps its own coverage.",
     "Force avec laquelle le calque actif s'affiche (0-100%). La peinture conserve sa propre couverture."},
    {"Add a transparent paint layer above the active one and paint on it.",
     "Ajoutez un calque de peinture transparent au-dessus du calque actif et peignez dessus."},
    {"Copy the active layer (Base becomes an opaque layer) to a new layer above it.",
     "Copiez le calque actif (Base devient un calque opaque) vers un nouveau calque situé au-dessus."},
    {"Delete the active layer (undoable). Base can't be deleted.",
     "Supprimez le calque actif (annulable). Base ne peut pas être supprimé."},
    {"Move the active layer up the stack (it then covers the layer it passed).",
     "Montez le calque actif dans la pile (il recouvre alors le calque dépassé)."},
    {"Move the active layer down the stack (Base stays at the bottom).",
     "Descendez le calque actif dans la pile (Base reste au fond)."},
    {"Merge the active layer into the one below it (Base for the lowest layer), keeping how it looks.",
     "Fusionnez le calque actif avec celui situé en dessous (Base pour le calque le plus bas), en "
     "conservant son apparence."},
    {"Flatten", "Aplatir"},
    {"Bake every visible layer into Base and remove the layers (hidden layers are discarded).",
     "Bake chaque calque visible dans Base et supprimez les calques (les calques masqués sont ignorés)."},
    {"Clear the active layer: a layer becomes transparent, Base white. Undoable.",
     "Effacez le calque actif: un calque devient transparent, Base blanc. Annulable."},
    {"Fill the active layer with the current colour (respects the mask, like Color > Fill).",
     "Remplissez le calque actif avec la couleur courante (respecte le masque, comme Couleur > Remplir)."},
    // --- PanelParts.cpp (tools/i18n/coverage.py) ---
    {"Draw the other Parts solid again", "Dessiner à nouveau les autres Pièces en plein"},
    {"See through the other Parts to the active one", "Voir à travers les autres Pièces jusqu'à la Pièce active"},
    // --- PanelPbr.cpp (tools/i18n/coverage.py) ---
    {"Write the texture's channels as image files for an engine or DCC, with the export preset chosen beside the "
     "button (Unreal, Unity URP / HDRP, glTF, Godot, Blender, USD).",
     "Écrivez les canaux de la texture sous forme de fichiers image pour un moteur ou un DCC, avec le "
     "préréglage d'exportation choisi à côté du bouton (Unreal, Unity URP / HDRP, glTF, Godot, "
     "Blender, USD)."},
    {"Show one channel on its own on the model: roughness, metallic, height, AO and opacity in grey, the normal as "
     "its colours (with the height's normal in it), emission in colour. Painting updates it live.",
     "Affichez un canal individuellement sur le modèle: rugosité, métallique, hauteur, AO et opacité "
     "en niveaux de gris, la normale avec ses couleurs (en y incluant la normale de la hauteur), "
     "l'émission en couleur. Peindre le met à jour en direct."},
    {"Which files Export Maps writes and how channels are packed. Your own presets are JSON files (export_maps "
     "preset=path/to/preset.json; see the guide's Export presets page).",
     "Fichiers écrits par Exporter les textures et mode de compactage des canaux. Vos propres "
     "préréglages sont des fichiers JSON (export_maps preset=chemin/vers/preset.json; consultez la "
     "page Préréglages d'exportation du guide)."},
    {"Set the brush's colour, roughness and metallic at once, and make it paint those channels.",
     "Définissez la couleur, la rugosité et le métallique du pinceau en une seule fois, et "
     "configurez-le pour peindre ces canaux."},
    {"Which way painted normals lean (x, y); 0, 0 paints a flat normal.",
     "Direction vers laquelle penchent les normales peintes (x, y); 0, 0 peint une normale plate."},
    {"Whether this layer affects the channel. Right-click for the channel's blend mode (Normal Combine lays normal "
     "detail onto the normals below) and opacity.",
     "Détermine si ce calque affecte le canal. Clic droit pour le mode de fusion du canal "
     "(Combinaison de normales superpose les détails de relief sur les normales inférieures) et "
     "l'opacité."},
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
    // --- PanelPerformanceProfile.cpp (tools/i18n/coverage.py) ---
    {"Measure this computer again (about 2 seconds): the GPU's triangle throughput and upload speed, brush speed and "
     "memory bandwidth, then pick the performance profile. Your overrides are kept.",
     "Mesurer à nouveau cet ordinateur (environ 2 secondes): débit de triangles et vitesse de "
     "transfert du GPU, vitesse des pinceaux et bande passante mémoire, puis choisir le profil de "
     "performance. Vos personnalisations sont conservées."},
    {"Hold the view at the target frame rate (60 fps, or 120 on a 120 Hz display) by drawing big scenes' lighter "
     "motion proxy sooner or later while the view moves. Only what you see changes, never the model.",
     "Maintenir la vue à la fréquence d'images cible (60 fps, ou 120 sur un écran 120 Hz) en "
     "affichant le proxy de mouvement allégé des grandes scènes plus ou moins tôt pendant les "
     "déplacements de la vue. Seul ce que vous voyez change, jamais le modèle."},
    {"SculptForge measures this computer on first launch (and when the graphics card, its driver or the version "
     "changes) and picks settings to match: how many triangles the view draws per frame, when big scenes switch to "
     "their lighter motion proxy, GPU memory and upload budgets, texture and subdivision limits, threads. Nothing is "
     "sent anywhere.",
     "SculptForge évalue cet ordinateur au premier lancement (ainsi qu'en cas de changement de carte "
     "graphique, de pilote ou de version) et sélectionne les réglages adaptés: nombre de triangles "
     "affichés par trame, seuil de basculement des grandes scènes vers leur proxy de mouvement "
     "allégé, budgets de mémoire GPU et de transfert, limites de texture et de subdivision, threads. "
     "Rien n'est envoyé nulle part."},
    // --- PanelPhone.cpp (tools/i18n/coverage.py) ---
    {"Use your phone as SculptForge's camera: scan the QR code to send scans, photos and splat files, see the sculpt "
     "on your desk in AR, and drive a face with your own. No app to install; phone and computer on the same Wi-Fi.",
     "Utilisez votre téléphone comme caméra pour SculptForge: scannez le code QR pour envoyer des "
     "scans, photos et fichiers splat, visualisez la sculpture sur votre bureau en réalité augmentée, "
     "et animez un visage avec le vôtre. Aucune application à installer; téléphone et ordinateur "
     "connectés au même réseau Wi-Fi."},
    {"Record the live face feed into a take (Captures/<time>-face/take.jsonl, one frame of ARKit weights per line) "
     "for playback and export. Again: stop.",
     "Enregistrez le flux facial direct dans une prise (Captures/<time>-face/take.jsonl, une trame de "
     "poids ARKit par ligne) pour la lecture et l'exportation. Appuyez à nouveau pour arrêter."},
    {"Point your phone's camera at it and tap the link: the capture page opens, paired with this window. A new code "
     "is made every time the window opens.",
     "Pointez l'appareil photo de votre téléphone dessus et touchez le lien: la page de capture "
     "s'ouvre, jumelée à cette fenêtre. Un nouveau code est généré à chaque ouverture de la fenêtre."},
    {"For a phone that can't scan: open the address in its browser and type these 6 digits. After 5 wrong tries the "
     "code changes.",
     "Pour un téléphone qui ne peut pas scanner: ouvrez l'adresse dans son navigateur et saisissez "
     "ces 6 chiffres. Après 5 tentatives erronées, le code change."},
    {"This computer has several network addresses. If the phone can't open the page, pick the one on the Wi-Fi the "
     "phone uses (often 192.168.x.x).",
     "Cet ordinateur possède plusieurs adresses réseau. Si le téléphone ne parvient pas à ouvrir la "
     "page, choisissez celle correspondant au Wi-Fi utilisé par le téléphone (souvent 192.168.x.x)."},
    {"A photo sent from the phone starts Image to 3D straight away with the service chosen there (free Hugging Face "
     "by default). Off: it opens in Image to 3D and waits for Generate.",
     "Une photo envoyée depuis le téléphone lance Image vers 3D immédiatement avec le service qui y "
     "est sélectionné (Hugging Face gratuit par défaut). Désactivé: elle s'ouvre dans Image vers 3D "
     "et attend Générer."},
    {"While the phone shows the model, sculpting re-exports it (at most every few seconds); the phone offers the new "
     "version.",
     "Pendant que le téléphone affiche le modèle, la sculpture le réexporte (au maximum toutes les "
     "quelques secondes); le téléphone propose la nouvelle version."},
    {"Swap the left and right expressions (and the head's turn), if the character winks with the wrong eye.",
     "Intervertir les expressions gauche et droite (ainsi que la rotation de la tête), si le "
     "personnage cligne du mauvais oeil."},
    // --- PanelProject.cpp (tools/i18n/coverage.py) ---
    {"Featured creator", "Créateur en vedette"},
    {"Hide this video.", "Masquer cette vidéo."},
    {"Opens the video in your browser.", "Ouvre la vidéo dans votre navigateur."},
    {"Watch", "Regarder"},
    {"by", "par"},
    {"Once a day at startup, download a small file from the SculptForge website that names the newest version, and "
     "show a banner when there is a newer one. The welcome window's Featured creator card comes with it (off with this switch). "
     "Nothing about you or your computer is sent.",
     "Une fois par jour au démarrage, télécharger un petit fichier depuis le site web de SculptForge "
     "indiquant la version la plus récente, et afficher une bannière lorsqu'une version plus récente "
     "est disponible. La carte Créateur en vedette de la fenêtre d'accueil l'accompagne (désactivée "
     "avec cette option). Aucune information sur vous ou votre ordinateur n'est envoyée."},
        {"Once a day it fetches a small file from sculptforge.app that names the newest version. Nothing about you or your device is sent. Also in Preferences > Updates.",
     "Une fois par jour, recherche un petit fichier sur sculptforge.app indiquant la version la plus "
     "récente. Aucune information sur vous ou votre appareil n'est envoyée. Également dans "
     "Préférences > Mises à jour."},
{"Update channel", "Canal de mise à jour"},
    {"Stable", "Stable"},
    {"Preview (early builds)",
     "Aperçu (versions préliminaires)"},
    {"Members get early builds here when there are any. Right now this channel gets the same releases as Stable.",
     "Les membres ont ici accès à des versions préliminaires dès qu'il y en a. Actuellement, ce canal "
     "reçoit les mêmes versions que Stable."},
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
    // --- PanelSculptable.cpp (tools/i18n/coverage.py) ---
    {"Turn the capture into a clean, sculptable Part with its colours, in one go: a watertight surface (floaters "
     "dropped, holes filled), quad topology at the chosen polygon budget with edge loops round the eyes and mouth "
     "when it is a face, and vertex paint or a texture. The splats stay (hidden). Runs in the background; Cancel "
     "stops it.",
     "Convertir la capture en une Pièce sculptable propre avec ses couleurs, en une seule opération: "
     "surface étanche (flottants supprimés, trous comblés), topologie en quads selon le budget de "
     "polygones choisi avec boucles d'arêtes autour des yeux et de la bouche s'il s'agit d'un visage, "
     "et peinture de sommets ou texture. Les splats restent (masqués). S'exécute en arrière-plan; "
     "Annuler l'interrompt."},
    {"Quad Remesh the scan along the face guides you checked, then colour it: the sculptable Part appears next to the "
     "scan (which is hidden).",
     "Effectuer un Quad Remesh du scan le long des guides de visage vérifiés, puis le colorer: la "
     "Pièce sculptable apparaît à côté du scan (qui est masqué)."},
    {"Place the face landmarks yourself, one click each: the eye corners, the nose tip, the mouth corners and the "
     "chin (the panel says which is next). For faces the automatic search misses.",
     "Placez vous-même les repères faciaux, un clic pour chacun: les coins des yeux, le bout du nez, "
     "les coins de la bouche et le menton (le panneau indique le suivant). Conçu pour les visages que "
     "la recherche automatique ignore."},
    {"Only the splats inside the box count: drag the box's face handles in the viewport to cut away the ground, the "
     "background or a stand.",
     "Seuls les splats à l'intérieur de la boîte comptent: faites glisser les poignées de face de la "
     "boîte dans la vue pour découper le sol, l'arrière-plan ou un socle."},
    {"Working in the background; the new Part appears when it's done.",
     "Traitement en cours en arrière-plan; la nouvelle Pièce apparaît une fois l'opération terminée."},
    {"Stop Make sculptable; nothing changes.", "Arrêter Rendre sculptable; rien ne change."},
    {"Leave the review without remeshing (the scan Part stays as it is).",
     "Quitter la vérification sans réappliquer de maillage (la Pièce du scan reste inchangée)."},
    {"Look for the face again from the current view (turn the view to face it first).",
     "Rechercher à nouveau le visage depuis la vue actuelle (orientez d'abord la vue face à lui)."},
    {"How finely the surface follows the capture: voxels across the subject. Higher keeps thinner parts and more "
     "detail but takes longer (about 5 s at 384 for a million splats).",
     "Précision avec laquelle la surface suit la capture: voxels à travers le sujet. Une valeur plus "
     "élevée préserve les parties plus fines et davantage de détails mais prend plus de temps "
     "(environ 5 s à 384 pour un million de splats)."},
    {"When the capture is a head, find the eyes, nose, mouth and chin as seen from the current view and give Quad "
     "Remesh edge loops round the eyes and mouth and along the nasolabial folds, mirrored across the face (animation "
     "topology). Turn the view to face it first.",
     "Lorsque la capture est une tête, détecter les yeux, le nez, la bouche et le menton tels que vus "
     "depuis la vue actuelle et doter Quad Remesh de boucles d'arêtes autour des yeux, de la bouche "
     "et le long des sillons nasogéniens, avec symétrie sur le visage (topologie d'animation). "
     "Orientez d'abord la vue face à lui."},
    {"Stop after the scan to check the face landmarks and the loops: drag a dot to move it, or place them by hand, "
     "then Finish.",
     "S'arrêter après le scan pour vérifier les repères du visage et les boucles: faites glisser un "
     "point pour le déplacer, ou placez-les à la main, puis Terminer."},
    {"The capture's colours go into the vertices (vertex paint): more polygons, more colour detail.",
     "Les couleurs de la capture sont injectées dans les sommets (peinture de sommets): plus de "
     "polygones signifie plus de détails de couleur."},
    {"Auto UV the result and bake the capture's colours into a 2K texture (sharp colour on a light mesh, for games "
     "and exports).",
     "Générer automatiquement les UV du résultat et bake les couleurs de la capture dans une texture "
     "2K (couleurs nettes sur un maillage léger, pour les jeux et les exportations)."},
    {"Keep the dense voxel surface as a hidden \"<name> Scan\" Part, to Project Detail more detail from later.",
     "Conserver la surface dense en voxels sous forme de Pièce masquée \"<name> Scan\", pour "
     "récupérer ultérieurement plus de détails avec Project Detail."},
    {"Splats fainter than this are ignored (haze and floaters are usually faint).",
     "Les splats plus discrets que cette valeur sont ignorés (la brume et les éléments flottants sont "
     "généralement estompés)."},
    {"Seal gaps up to this many voxels between splats.", "Combler les écarts mesurant jusqu'à ce nombre de voxels entre les splats."},
    {"Fill big holes such as the open bottom of a subject standing on a table (space boxed in on five sides counts as "
     "inside). Turn off for open cavities like a cup.",
     "Combler les trous importants tels que le dessous ouvert d'un sujet posé sur une table (l'espace "
     "encadré sur cinq côtés est considéré comme intérieur). Désactivez pour les cavités ouvertes "
     "comme une tasse."},
    {"Keep every solid piece instead of only the largest (floaters come back too).",
     "Conserver chaque partie solide plutôt que seulement la plus grande (les éléments flottants "
     "réapparaissent également)."},
    // --- PanelSelectionSets.cpp (tools/i18n/coverage.py) ---
    {"Set name", "Définir le nom"},
    {"Name of the set Store makes; storing again with the same name replaces it.",
     "Nom du jeu créé par Enregistrer; enregistrer à nouveau avec le même nom le remplace."},
    {"Store", "Enregistrer"},
    {"Store the checked channels of this Part as a named set (one undo step). Sets restore at any subdivision level "
     "and are saved in the project.",
     "Enregistrez les canaux cochés de cette Pièce sous la forme d'un ensemble nommé (une étape "
     "d'annulation). Les ensembles se restaurent à tout niveau de subdivision et sont sauvegardés "
     "dans le projet."},
    {"From Visible", "Depuis les visibles"},
    {"Quick set: store the faces shown right now (Visible, Visible 2, ...).",
     "Jeu rapide: mémorise les faces actuellement affichées (Visible, Visible 2, ...)."},
    {"Restore mode", "Mode de restauration"},
    {"How Restore meets the current mask and visibility: Replace them, or Union, Intersect or Subtract the set's. "
     "Combine uses the same mode (not Replace) to make a new set from two.",
     "Façon dont Restaurer s'associe au masque et à la visibilité actuels: les Remplacer, ou Unir, "
     "Intersecter ou Soustraire ceux de l'ensemble. Combiner utilise le même mode (pas Remplacer) "
     "pour créer un nouvel ensemble à partir de deux."},
    {"No sets yet: Store saves one.", "Aucun ensemble pour l'instant: Enregistrer en mémorise un."},
    {"Put the selected set's channels back (not its shape: Morph to Set does that), carried to the current "
     "subdivision level. One undo step.",
     "Restituez les canaux de l'ensemble sélectionné (pas sa forme: Déformer vers l'ensemble s'en "
     "charge), reportés au niveau de subdivision actuel. Une étape d'annulation."},
    {"Delete the selected set (undo brings it back).", "Supprimer l'ensemble sélectionné (annuler le rétablit)."},
    {"Combine", "Combiner"},
    {"Make a new set from the selected one and this one by their mask and visibility, with the mode above (Union, "
     "Intersect or Subtract).",
     "Créer un nouvel ensemble à partir de celui sélectionné et de celui-ci selon leur masque et leur "
     "visibilité, avec le mode ci-dessus (Union, Intersection ou Différence)."},
    {"Clear Morph Target", "Effacer la cible de morphage"},
    {"Morph Target", "Cible de morphage"},
    {"Make this set's shape the Morph brush's target and pick the Morph brush: strokes pull the surface back toward "
     "the stored shape (Alt pushes away), at any subdivision level.",
     "Définir la forme de cet ensemble comme cible du pinceau Morph et sélectionner le pinceau Morph: "
     "les traits ramènent la surface vers la forme mémorisée (Alt repousse), à tout niveau de "
     "subdivision."},
    {"Morph to Set", "Morpher vers l'ensemble"},
    {"Move the whole surface toward the set's shape by the amount below, within the mask. One undo step.",
     "Déplacer toute la surface vers la forme de l'ensemble selon la valeur ci-dessous, à l'intérieur "
     "du masque. Une étape d'annulation."},
    {"Amount %.2f", "Valeur %.2f"},
    {"Store with Shape checked to morph toward a set.", "Mémoriser avec Forme cochée pour morpher vers un ensemble."},
    // --- PanelSplatTrain.cpp (tools/i18n/coverage.py) ---
    {"Train a Gaussian splat from a video of an object (walk slowly all the way around it). The sharpest frame of "
     "each moment is used. The splat shows in the viewport after a few hundred steps and sharpens live.",
     "Entraîner un Gaussian splat à partir d'une vidéo d'un objet (tournez lentement tout autour). "
     "L'image la plus nette de chaque instant est utilisée. Le splat apparaît dans la vue après "
     "quelques centaines d'étapes et s'affine en direct."},
    {"Train a Gaussian splat from a folder: photos taken all around an object, a phone-link capture, or a COLMAP / "
     "nerfstudio dataset (which already has camera positions).",
     "Entraîner un Gaussian splat à partir d'un dossier: photos prises tout autour d'un objet, "
     "capture phone-link ou jeu de données COLMAP / nerfstudio (qui possède déjà les positions de "
     "caméra)."},
    {"Stop training now and keep what it has learned (the newest checkpoint) as the result.",
     "Arrêter l'entraînement maintenant et conserver ce qui a été appris (le point de contrôle le "
     "plus récent) comme résultat."},
    {"Stop training. Nothing is saved; the last preview stays in the viewport until you Clear the splats.",
     "Arrêter l'entraînement. Rien n'est enregistré; le dernier aperçu reste dans la vue jusqu'à ce "
     "que vous effaciez les splats."},
    {"Use a Brush trainer you already have (brush_app): for example one you built yourself with cargo on Linux ARM, "
     "where there is no ready-made download.",
     "Utiliser un entraîneur de pinceau que vous possédez déjà (brush_app): par exemple un entraîneur "
     "compilé vous-même avec cargo sur Linux ARM, où aucun téléchargement prêt à l'emploi n'est "
     "disponible."},
    {"Use a COLMAP program you already have (it finds where each photo was taken).",
     "Utiliser un programme COLMAP que vous possédez déjà (il détermine où chaque photo a été prise)."},
    {"Download it once from its GitHub release; nothing else is sent.",
     "Téléchargez-le une fois depuis sa publication GitHub; rien d'autre n'est envoyé."},
    // --- PanelSupportCard.cpp (tools/i18n/coverage.py) ---
    {"I'm already a member", "Je suis déjà membre"},
    {"Signs in with GitHub, as member builds do (Preferences > Updates): no more membership cards, and the member "
     "builds are on.",
     "Se connecte avec GitHub, comme le font les versions membres (Préférences > Mises à jour): plus "
     "de cartes de membre, et les versions membres sont activées."},
    {"Member Requests: one a month, built first, credited to you",
     "Demandes de membres: une par mois, développée en priorité, créditée à votre nom"},
    {"The monthly feature vote: pick what we build next",
     "Le vote mensuel des fonctionnalités: choisissez ce que nous développerons ensuite"},
    {"The members' channel on Discord",
     "Le salon des membres sur Discord"},
    {"Your name in the credits, in the app and on the website",
     "Votre nom dans les crédits, dans l'application et sur le site web"},
    {"Members' requests are built first.",
     "Les demandes des membres sont développées en priorité."},
    {"$48 a year or $5 a month: the feature vote, Member Requests built first, and your name in the credits. Nothing in the desktop app is ever paywalled.",
     "48 $ par an ou 5 $ par mois: le vote des fonctionnalités, les demandes des membres développées "
     "en priorité et votre nom dans les crédits. Rien dans l'application de bureau n'est jamais payant."},
    // --- PanelTexture.cpp (tools/i18n/coverage.py) ---
    {"Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a texture "
     "(Tool > Texture Image).",
     "Peindre dans les sommets (peinture de sommets): la résolution de couleur est celle du maillage. "
     "Affiché lorsque la Pièce a une texture (Outil > Image de texture)."},
    {"Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint brush, Rgb "
     "sculpting, fills and Paint Layers all work on it.",
     "Peindre dans la texture de la Pièce: la résolution de couleur provient de la texture, pas du "
     "maillage. Le pinceau Paint, la sculpture Rgb, les remplissages et les Calques de peinture "
     "fonctionnent tous dessus."},
    {"Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) so paint "
     "goes into texels instead of vertices, and the detail comes from the texture, not the mesh. Without UVs, Auto "
     "UV unwraps the model first (in the background, with its progress in the status bar).",
     "Commencer la peinture de texture: attribuez une texture à la Pièce (la taille choisie dans "
     "Outil > Image de texture, 2K par défaut) pour que la peinture s'applique aux texels plutôt "
     "qu'aux sommets, et que le détail vienne de la texture et non du maillage. Sans UV, Auto UV "
     "déplie d'abord le modèle (en arrière-plan, avec sa progression dans la barre d'état)."},
    {"Show the painted texture on the model (multiplied over the material, like vertex paint).",
     "Afficher la texture peinte sur le modèle (multipliée sur le matériau, comme la peinture de sommets)."},
    {"Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
     "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
     "Déplier la Pièce automatiquement: découpez-la en îlots UV et emballez-les, afin que toute "
     "sculpture puisse porter une texture. Remplace les UV existants (annulable). S'exécute en "
     "arrière-plan; les gros maillages peuvent prendre une minute ou plus."},
    {"Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. Replaces an "
     "existing texture (undoable).",
     "Attribuer à la Pièce une texture de la taille choisie dans laquelle peindre (blanche). "
     "Nécessite des UV: Auto UV les crée. Remplace une texture existante (annulable)."},
    {"Show the texture with the UV layout drawn over it, below these buttons.",
     "Afficher la texture avec la disposition UV dessinée dessus, sous ces boutons."},
    {"Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
     "Bake la peinture de sommets (tous les calques de peinture) dans le calque de texture actif. "
     "Crée une texture 2K s'il n'y en a aucune."},
    {"Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
     "Copier la texture dans la peinture de sommets de chaque sommet (les détails plus fins que le "
     "maillage sont perdus)."},
    {"Save the texture (every visible layer composited) as a PNG image.",
     "Enregistrer la texture (tous les calques visibles composites) sous forme d'image PNG."},
    {"Load an image as the Part's texture (replacing its layers; undoable).",
     "Charger une image en tant que texture de la Pièce (remplace ses calques; annulable)."},
    {"Remove the Part's texture (undoable). Painting goes back to the vertices.",
     "Supprimer la texture de la Pièce (annulable). La peinture revient aux sommets."},
    {"Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
     "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging Parts "
     "keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
     "Voxel Remesh et Quad Remesh conservent une texture peinte: le nouveau maillage reçoit des Auto "
     "UV et la texture (chaque calque) est projetée dessus à partir de l'ancienne surface, dans la "
     "même étape d'annulation. Désactivé: la texture est abandonnée. La fusion de Pièces conserve "
     "également les textures. Affiché sous Remesh et Quad Remesh lorsque la Pièce a une texture."},
    {"Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto it from "
     "the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is dropped. Scripts: "
     "keep_texture=false.",
     "Conserver la texture peinte: le nouveau maillage reçoit des Auto UV et la texture (chaque "
     "calque) est projetée dessus à partir de l'ancienne surface, dans la même étape d'annulation "
     "(cela ajoute le temps d'Auto UV). Désactivé: la texture est abandonnée. Scripts: "
     "keep_texture=false."},
    {"Unwrapping the Part in the background; you can keep working.",
     "Dépliage de la Pièce en arrière-plan; vous pouvez continuer à travailler."},
    {"Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses more "
     "memory (8K: 256 MB per layer).",
     "Taille d'une nouvelle texture: 1K, 2K (par défaut), 4K ou 8K texels carrés. Une taille plus "
     "grande contient une peinture plus fine et utilise plus de mémoire (8K: 256 Mo par calque)."},
    {"The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; the texture "
     "fills in here.",
     "La texture avec la disposition UV de la Pièce dessus (bordures d'îlots sur les gros maillages). "
     "Peignez sur le modèle; la texture se remplit ici."},
    // --- PanelTimeline.cpp (tools/i18n/coverage.py) ---
    {"Show or hide the history strip along the top or bottom of the canvas (Preferences > Interface > Timeline "
     "position): every stroke and operation as a tick. Drag to see the model at any point, click to go there; "
     "sculpting from an earlier point keeps the old continuation as a branch. Right-click a stroke to change its "
     "strength.",
     "Afficher ou masquer la bande d'historique en haut ou en bas du canevas (Préférences > Interface "
     "> Position de la ligne temporelle): chaque trait et opération sous forme de graduation. Faites "
     "glisser pour voir le modèle à n'importe quel point, cliquez pour y aller; sculpter à partir "
     "d'un point antérieur conserve l'ancienne suite sous forme de branche. Cliquez avec le bouton "
     "droit sur un trait pour modifier sa force."},
    {"Timeline position: the Sculpt Timeline strip runs along the top of the viewport, below the top shelf and away "
     "from the brushes on the bottom shelf (the default). Saved automatically.",
     "Position de la ligne temporelle: la bande de ligne temporelle de sculpture longe le haut de la "
     "vue, sous l'étagère supérieure et à l'écart des pinceaux sur l'étagère inférieure (par défaut). "
     "Enregistré automatiquement."},
    {"Timeline position: the Sculpt Timeline strip runs along the bottom of the viewport, above the brush shelf. "
     "Saved automatically.",
     "Position de la ligne temporelle: la bande de ligne temporelle de sculpture longe le bas de la "
     "vue, au-dessus de l'étagère des pinceaux. Enregistré automatiquement."},
    {"Render the history of the active Part as a turntable timelapse video (1080p or 4K MP4, no captions).",
     "Rendre l'historique de la Pièce active sous forme de vidéo timelapse en plateau tournant (MP4 "
     "1080p ou 4K, sans sous-titres)."},
    {"Measure how responsive sculpting is on this computer: the standard scene (a 15 or 33 million triangle head; "
     "Clay small, medium and large, Move, Smooth and a 240 px brush) through the same code a pen uses, with a live "
     "display of frame times and how far the stroke trails the pointer. Writes a video and a JSON result you can "
     "share. Replaces the scene.",
     "Mesurer la réactivité de la sculpture sur cet ordinateur: la scène standard (une tête de 15 ou "
     "33 millions de triangles; Clay petit, moyen et grand, Move, Smooth et un pinceau de 240 px) via "
     "le même code qu'utilise un stylet, avec un affichage en direct des temps de trame et du retard "
     "du trait sur le pointeur. Écrit une vidéo et un résultat JSON que vous pouvez partager. "
     "Remplace la scène."},
    {"Open the history strip.", "Ouvrir la bande d'historique."},
    {"Also save the history beside the project as <name>.sfhist (strokes, masks, vertex paint, visibility; a topology "
     "change cuts it). Opening the project brings it back.",
     "Enregistrer également l'historique à côté du projet sous forme de <nom>.sfhist (traits, "
     "masques, peinture de sommets, visibilité; un changement de topologie le coupe). Ouvrir le "
     "projet le rétablit."},
    {"Render this history as a turntable timelapse video.",
     "Rendre cet historique sous forme de vidéo timelapse en plateau tournant."},
    {"Fold the timeline into a tab.", "Replier la ligne temporelle dans un onglet."},
    {"How strongly this stroke shows: 1 = as sculpted, 0 = gone, 2 = twice as strong. Later strokes are not redone: "
     "where they overlap this one they keep their own displacement on top.",
     "Force avec laquelle ce trait apparaît: 1 = tel que sculpté, 0 = disparu, 2 = deux fois plus "
     "fort. Les traits ultérieurs ne sont pas refaits: là où ils chevauchent celui-ci, ils conservent "
     "leur propre déplacement par-dessus."},
    // --- PanelUpdate.cpp (tools/i18n/coverage.py) ---
    {"SculptForge %s (%.0f MB) is downloaded from github.com/islandmed/SculptForge releases and checked.",
     "SculptForge %s (%.0f Mo) est téléchargé depuis les publications de "
     "github.com/islandmed/SculptForge et vérifié."},
    {"Restart now replaces %s after its code signature is checked too.",
     "Redémarrer maintenant remplace %s après vérification de sa signature de code."},
    {"Download the new version from SculptForge's GitHub releases over a checked connection. SculptForge checks the download arrived intact (its checksum must match the release's checksum list) and that the app inside passes macOS's code signature check and comes from the same developer as this one. You confirm before anything is replaced; the current version is kept until the new one has started.",
     "Téléchargez la nouvelle version depuis les publications GitHub de SculptForge via une connexion "
     "vérifiée. SculptForge vérifie que le téléchargement est arrivé intact (sa somme de contrôle "
     "doit correspondre à la liste de sommes de contrôle de la publication) et que l'application "
     "interne passe le contrôle de signature de code de macOS et provient du même développeur que "
     "celle-ci. Vous confirmez avant tout remplacement; la version actuelle est conservée jusqu'au "
     "démarrage de la nouvelle."},
    {"Download the new version from SculptForge's GitHub releases over a checked connection. SculptForge checks the download arrived intact (its checksum must match the release's checksum list) and that the app inside passes macOS's code signature check. You confirm before anything is replaced; the current version is kept until the new one has started.",
     "Téléchargez la nouvelle version depuis les publications GitHub de SculptForge via une connexion "
     "vérifiée. SculptForge vérifie que le téléchargement est arrivé intact (sa somme de contrôle "
     "doit correspondre à la liste de sommes de contrôle de la publication) et que l'application "
     "interne passe le contrôle de signature de code de macOS. Vous confirmez avant tout "
     "remplacement; la version actuelle est conservée jusqu'au démarrage de la nouvelle."},
    {"Download the new version from SculptForge's GitHub releases, check the download arrived intact, and install it. The current version is kept until the new one has started.",
     "Téléchargez la nouvelle version depuis les publications GitHub de SculptForge, vérifiez que le "
     "téléchargement est arrivé intact et installez-la. La version actuelle est conservée jusqu'au "
     "démarrage de la nouvelle."},
    {"Downloading the update...", "Téléchargement de la mise à jour..."},
    {"It installs when you quit.", "Elle s'installe lorsque vous quittez."},
    {"Restart now", "Redémarrer maintenant"},
    {"Install it when you quit SculptForge; the next start is the new version.",
     "Installez-la lorsque vous quittez SculptForge; le prochain démarrage utilisera la nouvelle version."},
    {"Update banner", "Bannière de mise à jour"},
    {"Starting SculptForge %s...", "Démarrage de SculptForge %s..."},
    {"The update didn't work: %s.", "La mise à jour n'a pas fonctionné: %s."},
    {"Nothing was changed. Download it from the website instead, or try again.",
     "Rien n'a été modifié. Téléchargez-la plutôt depuis le site web, ou réessayez."},
    {"Update with your package manager (%s)", "Mettre à jour avec votre gestionnaire de paquets (%s)"},
    {"Copy", "Copier"},
    {"Download the new package from the website and open it.",
     "Téléchargez le nouveau paquet depuis le site web et ouvrez-le."},
    {"Try again", "Réessayer"},
    {"Switched off by the Space's owner, use Image to 3D", "Désactivé par le propriétaire du Space, utilisez Image vers 3D"},
    {"Update", "Mettre à jour"},
    {"Asking GitHub...", "Demande à GitHub..."},
    {"On GitHub, enter this code:", "Sur GitHub, saisissez ce code:"},
    {"Open github.com/login/device", "Ouvrir github.com/login/device"},
    {"Open the invitations page", "Ouvrir la page des invitations"},
    {"Waiting for GitHub...", "En attente de GitHub..."},
    {"Member builds", "Versions membres"},
    {"Member and Studio members get each release early. Sign in with the GitHub account that has the invitation to "
     "the member repository: SculptForge then also offers the member builds, checked with the same signature as "
     "every release. The sign-in can only read that repository's releases; it is kept in your system's keychain and "
     "Sign out removes it.",
     "Les membres Member et Studio bénéficient de chaque version en avance. Connectez-vous avec le "
     "compte GitHub qui possède l'invitation au dépôt des membres: SculptForge propose alors "
     "également les versions membres, vérifiées avec la même signature que chaque version. La "
     "connexion ne peut que lire les versions de ce dépôt; elle est conservée dans le trousseau de "
     "votre système et Se déconnecter la supprime."},
    {"Signed in with GitHub: member builds on.", "Connecté avec GitHub: versions membres activées."},
    {"Signed in as %s: member builds on.", "Connecté en tant que %s: versions membres activées."},
    {"Sign out", "Se déconnecter"},
    {"Sign in with GitHub", "Se connecter avec GitHub"},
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
    // --- PanelVertexPaint.cpp (tools/i18n/coverage.py) ---
    {"The view's flat background colour. Choosing one switches the background to Flat Colour. It is saved "
     "automatically for the next session; projects keep their own.",
     "La couleur d'arrière-plan uni de la vue. En choisir une bascule l'arrière-plan sur Couleur "
     "unie. Elle est enregistrée automatiquement pour la session suivante; les projets conservent la "
     "leur."},
    {"The paint layer the Paint brush and fills write into. Add and arrange layers in Tool > Paint Layers.",
     "Le calque de peinture dans lequel le pinceau Paint et les remplissages écrivent. Ajoutez et "
     "organisez les calques dans Outil > Calques de peinture."},
    {"Remove all vertex paint from the Part, paint layers included (undoable).",
     "Supprimer toute la peinture de sommets de la Pièce, calques de peinture inclus (annulable)."},
    {"On a Part with no vertex paint, the colour above tints its Lit Sphere material, so you can try a skin, stone or "
     "metal tone without painting. Grey and black leave the material as it is. Vertex paint, once there, shows "
     "instead.",
     "Sur une Pièce sans peinture de sommets, la couleur ci-dessus teinte son matériau Lit Sphere, "
     "afin que vous puissiez essayer un ton de peau, de pierre ou de métal sans peindre. Le gris et "
     "le noir laissent le matériau tel quel. La peinture de sommets, une fois présente, s'affiche à "
     "la place."},
    {"Use a Lit Sphere image of your own: a lit sphere filling a square PNG, JPG or EXR. It joins the list and is "
     "kept in Documents/SculptForge/Lit Spheres; images you put in that folder show up when a material list opens. "
     "Right-click one of your Lit Spheres to remove it.",
     "Utiliser une image Lit Sphere personnelle: une sphère éclairée remplissant un fichier carré "
     "PNG, JPG ou EXR. Elle rejoint la liste et est conservée dans Documents/SculptForge/Lit Spheres; "
     "les images que vous placez dans ce dossier apparaissent à l'ouverture d'une liste de matériaux. "
     "Cliquez avec le bouton droit sur l'un de vos Lit Spheres pour le supprimer."},
    {"Viewport Shading", "Ombrage de la vue"},
    {"Environment", "Environnement"},
    {"The light around the model: Studio (generated), Photo Studio, Small Studio and Outdoor Sky. HDR files (.hdr, .exr) in the folders of SCULPTFORGE_HDRI_PATH are listed after them, then the files you added with Add HDRI... at the end of the list.",
     "La lumière autour du modèle: Studio (généré), Studio photo, Petit studio et Ciel extérieur. Les "
     "fichiers HDR (.hdr, .exr) dans les dossiers de SCULPTFORGE_HDRI_PATH sont listés après ceux-ci, "
     "puis les fichiers que vous avez ajoutés avec Ajouter HDRI... à la fin de la liste."},
    {"Environment fixed to",
     "Environnement fixé à"},
    {"Fixed in the world",
     "Fixé dans l'univers"},
    {"Follows the view",
     "Suit la vue"},
    {"Fixed in the world: the environment's highlights and background stay where they are while you orbit, so they move on screen. Follows the view: they stay still on screen while the model turns, as the Lit Sphere view does. The lights you add always follow the view. The Rotation slider works either way. Saved with the project.",
     "Fixé dans l'univers: les reflets et l'arrière-plan de l'environnement restent à leur place "
     "pendant que vous tournez, de sorte qu'ils se déplacent à l'écran. Suit la vue: ils restent "
     "immobiles à l'écran pendant que le modèle tourne, comme le fait la vue Lit Sphere. Les lumières "
     "que vous ajoutez suivent toujours la vue. Le curseur Rotation fonctionne dans les deux cas. "
     "Enregistré avec le projet."},
    {"This HDRI can't be used",
     "Ce HDRI ne peut pas être utilisé"},
    {"can't be used",
     "ne peut pas être utilisé"},
    {"Couldn't add this file",
     "Impossible d'ajouter ce fichier"},
    {"Add HDRI...",
     "Ajouter HDRI..."},
    {"Remove from list",
     "Retirer de la liste"},
    {"missing",
     "manquant"},
    {"This HDRI's file is missing. Put it back where it was, or remove it from the list.",
     "Le fichier de ce HDRI est manquant. Remettez-le là où il était ou retirez-le de la liste."},
    {"Takes the HDRI you added out of the Environment list. The file itself is not touched.",
     "Retire le HDRI que vous avez ajouté de la liste Environnement. Le fichier lui-même n'est pas "
     "modifié."},
    {"Brightness of the light in stops: +1 doubles it.", "Luminosité de la lumière en stops: +1 la double."},
    {"Exposure %+.1f EV", "Exposition %+.1f EV"},
    {"Turns the environment about the up axis, moving the highlights.",
     "Fait pivoter l'environnement autour de l'axe vertical, déplaçant les reflets."},
    {"Tone map", "Mappage tonal"},
    {"How bright light maps to the screen: ACES (filmic contrast), AgX (softer, keeps bright colours from going "
     "flat), Reinhard (gentle) or None.",
     "Façon dont la lumière vive est projetée sur l'écran: ACES (contraste filmique), AgX (plus doux, "
     "évite que les couleurs vives ne deviennent plates), Reinhard (doux) ou Aucun."},
    {"Show environment", "Afficher l'environnement"},
    {"Show the environment behind the model instead of the background.",
     "Afficher l'environnement derrière le modèle au lieu de l'arrière-plan."},
    {"How soft the environment behind the model is.", "Douceur de l'environnement derrière le modèle."},
    {"Roughness of Parts without a material texture (their colour comes from vertex paint or the base colour).",
     "Rugosité des Pièces sans texture de matériau (leur couleur provient de la peinture de sommets "
     "ou de la couleur de base)."},
    {"Roughness %.2f", "Rugosité %.2f"},
    {"Metallic of Parts without a material texture.", "Métallique des Pièces sans texture de matériau."},
    {"Metallic %.2f", "Métallique %.2f"},
    {"How much the sculpt's creases darken, so detail reads under even light. 0 is plain PBR.",
     "Niveau d'assombrissement des creux de la sculpture, pour que les détails soient lisibles sous "
     "un éclairage uniforme. 0 correspond au PBR simple."},
    // --- PanelView.cpp (tools/i18n/coverage.py) ---
    {"See through the other Parts to the active one (again: solid). With only the active Part shown, it is "
     "see-through itself (#80, #91).",
     "Voir à travers les autres Pièces pour atteindre la pièce active (à nouveau: solide). Lorsque "
     "seule la Pièce active est affichée, elle est elle-même transparente (#80, #91)."},
    {"Save Render writes a PNG (lossless).", "Enregistrer le rendu écrit un PNG (sans perte)."},
    {"Save Render writes a JPG (smaller files, for sharing).",
     "Enregistrer le rendu écrit un JPG (fichiers plus petits, pour le partage)."},
    {"Save Render's longer side: twice the view (at most 4096 pixels), or 1080, 1920, 2048 or 4096 pixels.",
     "Côté le plus long d'Enregistrer le rendu: deux fois la vue (au maximum 4096 pixels), ou 1080, "
     "1920, 2048 ou 4096 pixels."},
    {"Light", "Lumière"},
    {"Light direction", "Direction de la lumière"},
    {"Drag on the ball to move the light around the model (the dot is the light); double-click puts it back where the "
     "material has it. Lit Sphere and studio shading.",
     "Faites glisser la bille pour déplacer la lumière autour du modèle (le point représente la "
     "lumière); double-cliquez pour la replacer là où le matériau la définit. Ombrage Lit Sphere et "
     "studio."},
    {"How bright the light is: 1 is the material as made.",
     "Luminosité de la lumière: 1 correspond au matériau d'origine."},
    {"Ambient", "Ambiante"},
    {"Even light from everywhere that lifts the shadows, so the dark side still reads.",
     "Lumière uniforme venant de partout qui débouche les ombres, afin que le côté sombre reste lisible."},
    {"Ambient %.2f", "Ambiante %.2f"},
    {"The material's own light again: direction, intensity and no ambient.",
     "La propre lumière du matériau à nouveau: direction, intensité et pas d'ambiance."},
    {"PBR: Viewport Shading's rotation and exposure", "PBR: rotation et exposition de l'ombrage de la vue"},
    // --- Pickers.cpp (tools/i18n/coverage.py) ---
    {"Sort", "Trier"},
    {"quad remesh Guides: draw curves on the model for Quad Remesh's edge loops to follow (a curve that ends where it "
     "started makes a loop). Alt+click a curve to delete it.",
     "Guides Quad Remesh: tracez des courbes sur le modèle que suivront les boucles d'arêtes de Quad "
     "Remesh (une courbe qui se termine là où elle a commencé forme une boucle). Alt+clic sur une "
     "courbe pour la supprimer."},
    {"Brushes whose names start with this letter. Click to show only them.",
     "Pinceaux dont le nom commence par cette lettre. Cliquez pour n'afficher qu'eux."},
    {"Brush packs", "Packs de pinceaux"},
    {"How far spray dabs land from the cursor, as a fraction of the brush size.",
     "Distance à laquelle les touches de pulvérisation se déposent par rapport au curseur, sous forme "
     "de fraction de la taille du pinceau."},
    {"Stamp this vector displacement map with the VDM brush (Drag Stamp).",
     "Tamponner cette carte de déplacement vectoriel avec le pinceau VDM (Drag Stamp)."},
    {"Use any grayscale image as the alpha: white = full effect, black = none.",
     "Utiliser n'importe quelle image en niveaux de gris comme alpha: blanc = plein effet, noir = aucun."},
    {"Load image alphas as their negative (black = full effect).",
     "Charger les alphas d'image sous forme de négatif (noir = plein effet)."},
    {"The vertex paint colour (C over the model picks one).",
     "La couleur de la peinture de sommets (C sur le modèle en sélectionne une)."},
    {"Click to swap with the second colour.", "Cliquez pour échanger avec la deuxième couleur."},
    {"Click to swap it with the main colour.", "Cliquez pour l'échanger avec la couleur principale."},
    // --- Precision.cpp (tools/i18n/coverage.py) ---
    {"Steady radius %.0f px", "Rayon de stabilisation %.0f px"},
    {"Steady radius", "Rayon de stabilisation"},
    {"Length of the string the brush trails on: longer = steadier lines.",
     "Longueur de la ficelle sur laquelle le pinceau traîne: plus long = lignes plus stables."},
    {"Precision Intensity %.0f", "Intensité de précision %.0f"},
    {"Precision Intensity", "Intensité de précision"},
    {"Hold Shift+Alt while drawing: the brush moves at a quarter of the pen's speed for careful placement, and dabs "
     "at this intensity. Let go and it glides back under the pen.",
     "Maintenez Shift+Alt pendant le dessin: le pinceau se déplace au quart de la vitesse du stylet "
     "pour un placement précis et applique des touches à cette intensité. Relâchez et il glisse à "
     "nouveau sous le stylet."},
    {"Brush pressure curve", "Courbe de pression du pinceau"},
    {"How pen pressure (left to right) becomes this brush's pressure (bottom to top), after the tablet's curve. Each "
     "brush keeps its own. Drag a point; double-click the curve to add one (up to 5); right-click a point to remove "
     "it.",
     "Façon dont la pression du stylet (de gauche à droite) devient la pression de ce pinceau (de bas "
     "en haut), après la courbe de la tablette. Chaque pinceau conserve la sienne. Faites glisser un "
     "point; double-cliquez sur la courbe pour en ajouter un (jusqu'à 5); cliquez avec le bouton "
     "droit sur un point pour le supprimer."},
    // --- RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"Radial Menus", "Menus radiaux"},
    {"Pie menus of your own: hold a menu's key (or its mouse or pen button), flick toward an item and let go to run "
     "it. Tap the key instead and the pie stays open: click an item, or beside the pie to close it. Up to 8 menus of "
     "8 items; an item is anything the command palette (F3) finds.",
     "Menus circulaires personnels: maintenez la touche d'un menu (ou le bouton de la souris ou du "
     "stylet), donnez un coup vers un élément et relâchez pour l'exécuter. Appuyez brièvement sur la "
     "touche à la place et le menu reste ouvert: cliquez sur un élément, ou à côté du menu pour le "
     "fermer. Jusqu'à 8 menus de 8 éléments; un élément correspond à tout ce que la palette de "
     "commandes (F3) trouve."},
    {"Add menu", "Ajouter un menu"},
    {"A new radial menu (up to 8). Give it a key, then items.",
     "Un nouveau menu radial (jusqu'à 8). Attribuez-lui une touche, puis des éléments."},
    {"Key", "Touche"},
    {"Click, then press the key that opens this menu (Esc cancels, Backspace clears). A key another action has moves "
     "here. Preferences > Hotkeys lists it too.",
     "Cliquez, puis appuyez sur la touche qui ouvre ce menu (Esc annule, Retour arrière efface). Une "
     "touche déjà attribuée à une autre action est transférée ici. Préférences > Raccourcis la liste "
     "également."},
    {"Button", "Bouton"},
    {"A mouse or pen button that opens this menu while held, besides the key. It then stops doing what it did before "
     "(a pen button's Preferences > Tablet mapping, the middle button's pan, the right button's turn). Mouse buttons "
     "open it only when no modifier key is held: Alt+middle still pans, Alt+right still zooms (Maya style), "
     "Shift+right still turns the view.",
     "Un bouton de souris ou de stylet qui ouvre ce menu lorsqu'il est maintenu, en plus de la "
     "touche. Il cesse alors d'effectuer son action précédente (l'attribution dans Préférences > "
     "Tablette d'un bouton de stylet, le panoramique du bouton du milieu, la rotation du bouton "
     "droit). Les boutons de la souris ne l'ouvrent que lorsqu'aucune touche modificatrice n'est "
     "maintenue: Alt+milieu effectue toujours un panoramique, Alt+droit zoome toujours (style Maya), "
     "Shift+droit fait toujours pivoter la vue."},
    {"Item", "Élément"},
    {"Click to change its label, icon or action.", "Cliquez pour modifier son étiquette, son icône ou son action."},
    {"Label", "Étiquette"},
    {"What the pie shows for it; empty: the action's own name.",
     "Ce que le menu circulaire affiche pour lui; vide: le propre nom de l'action."},
    {"Icon", "Icône"},
    {"The icon the pie shows for it.", "L'icône que le menu circulaire affiche pour lui."},
    {"Save this menu as a .json file to share or keep (action names only).",
     "Enregistrer ce menu sous forme de fichier .json à partager ou conserver (noms d'actions uniquement)."},
    {"Load a menu someone exported. Only action names are read; ones this version doesn't have are left out. Goes "
     "into this menu if it's empty, otherwise into a new one.",
     "Charger un menu exporté par quelqu'un d'autre. Seuls les noms d'actions sont lus; ceux que "
     "cette version ne possède pas sont ignorés. Va dans ce menu s'il est vide, sinon dans un nouveau."},
    {"Empty this menu. Its key stays; an empty menu does nothing.",
     "Vider ce menu. Sa touche est conservée; un menu vide ne fait rien."},
    {"Restore default menus", "Restaurer les menus par défaut"},
    {"Back to the three built-in menus: Brushes (T), Masking (Y) and Strokes (J).",
     "Revenir aux trois menus intégrés: Pinceaux (T), Masquage (Y) et Traits (J)."},
    // --- Shell.cpp (tools/i18n/coverage.py) ---
    {"Sculpt brushes also paint the colour.", "Les pinceaux de sculpture peignent aussi la couleur."},
    {"Front faces only: brushes leave the far side of thin parts alone.",
     "Faces avant uniquement: les pinceaux laissent intacte la face arrière des pièces minces."},
    {"Brushes only reach the surface joined to the point under the cursor, within the brush size: the other leg, the "
     "next finger or a lip across a gap stay as they are. Saved with the preferences and "
     "the project.",
     "Les pinceaux n'atteignent que la surface reliée au point sous le curseur, dans la limite de la "
     "taille du pinceau: l'autre jambe, le doigt voisin ou une lèvre séparée par un écart restent "
     "intacts. Enregistré avec les préférences et le projet."},
    {"The brush falloff is measured on screen, as a cylinder along the view. Move and Grab reach everything "
     "inside the brush circle, through the model and out the back; the other brushes stop about 1.5 to 3 brush "
     "radii behind the surface under the cursor. Turn on Connected only too to keep it to one piece.",
     "L'atténuation du pinceau est mesurée à l'écran, sous la forme d'un cylindre le long de la vue. "
     "Move et Grab atteignent tout ce qui se trouve à l'intérieur du cercle du pinceau, à travers le "
     "modèle et jusqu'à l'arrière; les autres pinceaux s'arrêtent à environ 1.5 à 3 rayons de pinceau "
     "derrière la surface sous le curseur. Activez aussi Connecté uniquement pour limiter à une seule "
     "pièce."},
    {"Ctrl+drag paints the mask with the brush; Ctrl+Alt+drag erases it. Ctrl+drag on the background clears it.",
     "Ctrl+glisser peint le masque avec le pinceau; Ctrl+Alt+glisser l'efface. Ctrl+glisser sur "
     "l'arrière-plan l'efface."},
    {"Ctrl+drag draws a lasso and masks everything inside it; Ctrl+Alt+drag unmasks. The far side is included.",
     "Ctrl+glisser trace un lasso et masque tout ce qui s'y trouve; Ctrl+Alt+glisser démasque. La "
     "face arrière est incluse."},
    {"Ctrl+drag draws a rectangle and masks everything inside it; Ctrl+Alt+drag unmasks. The far side is included.",
     "Ctrl+glisser trace un rectangle et masque tout ce qui s'y trouve; Ctrl+Alt+glisser démasque. La "
     "face arrière est incluse."},
    {"Ctrl+Shift+drag a rectangle to keep what's inside and hide the rest; add Alt to hide the inside.",
     "Ctrl+Shift+glisser un rectangle pour conserver l'intérieur et masquer le reste; ajoutez Alt "
     "pour masquer l'intérieur."},
    {"Ctrl+Shift+drag a lasso to keep what's inside and hide the rest; add Alt to hide the inside.",
     "Ctrl+Shift+glisser un lasso pour conserver l'intérieur et masquer le reste; ajoutez Alt pour "
     "masquer l'intérieur."},
    {"Ctrl+Shift+drag a line: the shaded side is cut (Alt: the other side). Away removes it through the whole Part "
     "and closes the cut flat; In steps it down by Depth; Add raises it; Clip presses it flat onto the line.",
     "Ctrl+Shift+glisser une ligne: le côté ombré est coupé (Alt: l'autre côté). Away le supprime à "
     "travers toute la Pièce et referme la coupe à plat; In l'enfonce de Depth; Add le surélève; Clip "
     "l'écrase à plat sur la ligne."},
    {"Ctrl+Shift+drag a lasso: Away cuts a hole through the Part, In a pocket Depth deep, Add raises the shape, Clip "
     "presses what lies outside it onto its outline.",
     "Ctrl+Shift+glisser un lasso: Away découpe un trou à travers la Pièce, In une cavité de "
     "profondeur Depth, Add surélève la forme, Clip écrase ce qui se trouve à l'extérieur sur son "
     "contour."},
    {"Ctrl+Shift+drag a rectangle: Away cuts a hole through the Part, In a pocket Depth deep, Add a block, Clip "
     "presses what lies outside it onto its edges.",
     "Ctrl+Shift+glisser un rectangle: Away découpe un trou à travers la Pièce, In une cavité de "
     "profondeur Depth, Add un bloc, Clip écrase ce qui se trouve à l'extérieur sur ses arêtes."},
    {"Ctrl+Shift+click points: click the first point to cut the polygon, double-click or Enter to cut along an open "
     "bent line (Alt: the other side), Esc to drop it.",
     "Ctrl+Shift+cliquer sur des points: cliquez sur le premier point pour couper le polygone, "
     "double-cliquez ou appuyez sur Enter pour couper le long d'une ligne brisée ouverte (Alt: "
     "l'autre côté), Esc pour abandonner."},
    {"Away", "Away"},
    {"Remove what the shape covers, through the whole Part, and close the cut with a flat cap.",
     "Supprimer ce que la forme couvre, à travers toute la Pièce, et fermer la coupe avec un bouchon plat."},
    {"In", "In"},
    {"Cut a flat-bottomed pocket Depth deep where the shape covers the Part.",
     "Découper une cavité à fond plat de profondeur Depth là où la forme couvre la Pièce."},
    {"Add", "Add"},
    {"Add the shape, extruded Depth out of the surface, joined to the Part.",
     "Ajouter la forme, extrudée de Depth hors de la surface, jointe à la Pièce."},
    {"Clip", "Clip"},
    {"Remove nothing: press the shaded side of a line, or everything outside a lasso or rectangle, flat onto the "
     "shape's outline, through the whole Part (#102). Hard-surface planes and clean silhouettes; the mask holds "
     "parts back.",
     "Ne rien supprimer: écraser le côté ombré d'une ligne, ou tout ce qui est à l'extérieur d'un "
     "lasso ou rectangle, à plat sur le contour de la forme, à travers toute la Pièce (#102). Plans "
     "hard-surface et silhouettes nettes; le masque retient les pièces."},
    {"Remove nothing: cut the faces along the shape's outline and give what lies inside it (the left of a line) a new Face group, for each group it crosses. Use it to mark a region, then hide, mask or Split it.",
     "Ne retire rien : coupe les faces le long du contour de la forme et donne un nouveau groupe de faces à ce qui se trouve à l'intérieur (la gauche d'une ligne), pour chaque groupe traversé. Servez-vous-en pour marquer une zone, puis la masquer, la protéger par un masque ou la scinder."},
    {"Pen pressure scales the brush strength.", "La pression du stylet ajuste la force du pinceau."},
    {"Pen pressure scales the brush size.", "La pression du stylet ajuste la taille du pinceau."},
    {"Mirror strokes across X (left and right).", "Symétriser les traits selon X (gauche et droite)."},
    {"Mirror strokes across Y (top and bottom).", "Symétriser les traits selon Y (haut et bas)."},
    {"Mirror strokes across Z (front and back).", "Symétriser les traits selon Z (avant et arrière)."},
    {"Radial symmetry: repeat strokes around an axis (Radial Copies copies, Transform palette).",
     "Symétrie radiale: répéter les traits autour d'un axe (Radial Copies copies, palette Transform)."},
    {"Local symmetry: mirror and turn strokes about the active Part's centre instead of the world origin.",
     "Symétrie locale: symétriser et faire tourner les traits autour du centre de la Pièce active au "
     "lieu de l'origine du monde."},
    {"Set local axes from gizmo", "Définir les axes locaux d'après le gizmo"},
    {"Local symmetry for a head that is already turned (in its file, or imported turned): turn the gizmo to match it (Orient > Surface, then Alt+drag a rotate ring: the gizmo turns, the model stays), then click this. The mirror planes of Local symmetry take the gizmo's axes. One undo step; saved with the project.",
     "Symétrie locale pour une tête déjà tournée (dans son fichier, ou importée tournée) : tournez le gizmo pour l'aligner (Orientation > Surface, puis Alt+glisser un anneau de rotation : le gizmo tourne, pas le modèle), puis cliquez ici. Les plans de miroir de la symétrie locale prennent les axes du gizmo. Une seule étape d'annulation ; enregistré avec le projet."},
    {"Reset local axes", "Réinitialiser les axes locaux"},
    {"Local symmetry follows the active Part's position and turn (turning the whole Part turns its axes): set its axes back to the world's X, Y and Z. One undo step.",
     "La symétrie locale suit la position et la rotation de la Pièce active (faire tourner toute la Pièce fait tourner ses axes) : remet ses axes sur les X, Y et Z du monde. Une seule étape d'annulation."},
    {"Browse, search and install brushes other sculptors shared.",
     "Parcourir, rechercher et installer des pinceaux partagés par d'autres sculpteurs."},
    {"Wire", "Fil de fer"},
    {"Wireframe: show the polygons of the active Part (Shift+F).",
     "Fil de fer: afficher les polygones de la Pièce active (Shift+F)."},
    {"Colour each face group of the active Part.", "Colorer chaque groupe de faces de la Pièce active."},
    {"Show or hide the mask (masked areas drawn darker). Hiding it keeps the mask: masked areas stay protected from "
     "brushes until you clear it.",
     "Afficher ou masquer le masque (les zones masquées sont dessinées plus sombres). Le masquer "
     "conserve le masque: les zones masquées restent protégées des pinceaux jusqu'à ce que vous "
     "l'effaciez."},
    {"Show vertex paint colours (off: plain material).",
     "Afficher les couleurs de peinture de sommets (désactivé: matériau simple)."},
    {"Draw the sculpt.", "Dessiner la sculpture."},
    {"Open this menu. Its sections are the palettes of the Classic layout.",
     "Ouvrir ce menu. Ses sections sont les palettes de la disposition Classic."},
    {"Camera locked", "Caméra verrouillée"},
    {"Find any command, palette, brush or material by name and run it.",
     "Trouver n'importe quelle commande, palette, pinceau ou matériau par son nom et l'exécuter."},
    {"Click to open or close the tray, drag to resize it. Palettes go in trays from their header icon.",
     "Cliquez pour ouvrir ou fermer le panneau, faites glisser pour le redimensionner. Les palettes "
     "s'insèrent dans les panneaux depuis l'icône de leur en-tête."},
    {"Shell", "Coque"},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px, Ctrl+Shift+right-drag scrubs it finely; Ctrl+click to type.",
     "Rayon du pinceau en pixels écran (0.5 à 800), et en mm sur la surface sous le curseur. [ et ] "
     "le modifient de 10%, Shift+[ et Shift+] de 1 px, Ctrl+Shift+glisser-droit l'ajuste finement; "
     "Ctrl+clic pour taper."},
    {"Triangles you can see and sculpt (visible Parts, hidden parts left out) and in the whole scene. Micro: the "
     "micro triangles of the visible Parts' micro levels (Geometry > Micro).",
     "Triangles visibles et sculptables (Pièces visibles, pièces masquées exclues) et dans toute la "
     "scène. Micro: les micro-triangles des micro-niveaux des Pièces visibles (Geometry > Micro)."},
    {"Ctrl held: the mask brush (Ctrl+Shift: the selection brush). Click, or press B with Ctrl held, to pick Mask Pen, Lasso Mask, Rectangle Mask or Circle Mask (Select Rectangle, Lasso or Circle).", "Ctrl maintenu: le pinceau de masque (Ctrl+Shift: le pinceau de sélection). Cliquez, ou appuyez "
     "sur B avec Ctrl maintenu, pour choisir Mask Pen, Lasso Mask, Rectangle Mask ou Circle Mask "
     "(Select Rectangle, Lasso ou Circle)."},
    {"Ctrl held: the mask's stroke, Dots (Mask Pen), Lasso or Rect (Ctrl+Shift: the selection's). Click with Ctrl "
     "held to choose.",
     "Ctrl maintenu: le trait du masque, Dots (Mask Pen), Lasso ou Rect (Ctrl+Shift: celui de la "
     "sélection). Cliquez avec Ctrl maintenu pour choisir."},
    // --- SpaceMouse.cpp (tools/i18n/coverage.py) ---
    {"Copy device report", "Copier le rapport de périphérique"},
    {"Copies what SculptForge sees (each joystick's name, USB ids and why it was or wasn't used) to paste into a bug "
     "report.",
     "Copie ce que SculptForge détecte (le nom de chaque joystick, les identifiants USB et la raison "
     "pour laquelle il a été utilisé ou non) à coller dans un rapport de bogue."},
    {"Experimental. A 3Dconnexion SpaceMouse moves the view with one hand while the other holds the pen: push, pull "
     "and twist the cap to pan, zoom and turn the model about the pivot. Read directly as a USB device, without "
     "3Dconnexion's driver; tested only with simulated input so far.",
     "Expérimental. Une 3Dconnexion SpaceMouse déplace la vue d'une main pendant que l'autre tient le "
     "stylet: poussez, tirez et tournez le capuchon pour faire un panoramique, zoomer et faire "
     "tourner le modèle autour du pivot. Lu directement comme périphérique USB, sans le pilote "
     "3Dconnexion; testé uniquement avec une entrée simulée jusqu'ici."},
    {"Experimental. Off: the SpaceMouse is ignored.", "Expérimental. Désactivé: la SpaceMouse est ignorée."},
    {"How fast the view moves for the same push on the cap.",
     "Vitesse de déplacement de la vue pour une même poussée sur le capuchon."},
    {"How far the cap must move before the view does, so a hand resting on it or a slightly off-centre cap doesn't "
     "drift the view.",
     "Distance dont le capuchon doit bouger avant que la vue ne se déplace, afin qu'une main reposant "
     "dessus ou un capuchon légèrement décentré ne fasse pas dériver la vue."},
    {"The model stays upright: twisting turns it about the world's up axis, tilting looks over or under it, and "
     "rolling the cap does nothing.",
     "Le modèle reste vertical: le tourner le fait pivoter autour de l'axe vertical du monde, "
     "l'incliner permet de regarder au-dessus ou en dessous, et faire rouler le capuchon ne fait rien."},
    {"Stop when the cap stops reporting",
     "Arrêter quand le capuchon ne signale plus rien"},
    {"Some older models never report that the cap was let go, so the view would drift on at the last speed. On: a cap that has not changed at all for a third of a second counts as let go. Off: the last report is trusted for ever.",
     "Certains anciens modèles ne signalent jamais que le capuchon a été relâché : la vue continuerait à dériver à la dernière vitesse. Activé : un capuchon qui n'a pas changé du tout pendant un tiers de seconde est considéré comme relâché. Désactivé : le dernier signal reste toujours valable."},
    {"Hold during strokes", "Bloquer pendant les traits"},
    {"While you sculpt, paint or mask, the SpaceMouse leaves the view alone and its buttons do nothing, so a hand "
     "resting on the cap never moves the model under the pen. Off: the view turns mid-stroke.",
     "Pendant que vous sculptez, peignez ou masquez, la SpaceMouse ne modifie pas la vue et ses "
     "boutons ne font rien, afin qu'une main reposant sur le capuchon ne déplace jamais le modèle "
     "sous le stylet. Désactivé: la vue tourne en plein trait."},
    {"Only the direction you push the most moves the view: a twist doesn't also pan a little.",
     "Seule la direction où vous poussez le plus déplace la vue: une torsion n'ajoute pas un léger "
     "panoramique."},
    {"Move the view the other way for this push or turn of the cap.",
     "Déplacer la vue dans l'autre sens pour cette poussée ou rotation du capuchon."},
    {"What the SpaceMouse reports now: Pan X, Zoom, Pan Y, Tilt, Roll, Spin. Grey: inside the dead zone.",
     "Ce que la SpaceMouse transmet actuellement: Pan X, Zoom, Pan Y, Tilt, Roll, Spin. Gris: dans la "
     "zone morte."},
    {"On, speed 1, dead zone 8%, nothing inverted, free rotation, held during strokes, all axes at once; left button "
     "Frame, right button Front view.",
     "Activé, vitesse 1, zone morte 8%, rien d'inversé, rotation libre, bloqué pendant les traits, "
     "tous les axes à la fois; bouton gauche Frame, bouton droit vue Front."},
    // --- StrokePopup.cpp (tools/i18n/coverage.py) ---
    {"Stroke popup", "Popup trait"},
    {"A grid at the cursor with the stroke types, the modifiers (Add / Sub, Smooth, Mask, Select) and the mask and "
     "Cut shapes. Hold the key, point at one and let go; or tap the key and click. Smooth, Mask, Select and the "
     "shapes stay on without holding Shift or Ctrl, until you pick them again or another brush.",
     "Une grille au curseur avec les types de traits, les modificateurs (Add / Sub, Smooth, Mask, "
     "Select) et les formes de masque et de coupe. Maintenez la touche enfoncée, pointez sur l'un "
     "d'eux et relâchez; ou appuyez sur la touche et cliquez. Smooth, Mask, Select et les formes "
     "restent actifs sans maintenir Shift ou Ctrl, jusqu'à ce que vous les choisissiez à nouveau ou "
     "choisissiez un autre pinceau."},
    // --- Tablet.cpp (tools/i18n/coverage.py) ---
    {"Pressure", "Pression"},
    {"No pressure? In Wacom Tablet Properties > Mapping, switch \"Use Windows Ink\" (on for most tablets, off for "
     "some older drivers), then bring the pen back. Without pressure the pen draws at full strength.",
     "Pas de pression? Dans Wacom Tablet Properties > Mapping, basculez \"Use Windows Ink\" (activé "
     "pour la plupart des tablettes, désactivé pour certains pilotes plus anciens), puis ramenez le "
     "stylet. Sans pression, le stylet dessine à pleine force."},
    {"Whether the pen reports pressure. Without it the pen draws at full strength; check the tablet in your desktop's "
     "tablet settings.",
     "Indique si le stylet transmet la pression. Sans elle, le stylet dessine à pleine force; "
     "vérifiez la tablette dans les réglages de tablette de votre bureau."},
    {"The pen SculptForge last saw, and whether it is in range or touching.",
     "Le stylet que SculptForge a détecté en dernier, et s'il est à portée ou en contact."},
    {"Turn on if the tablet driver is set to Mouse mode: the pen moves the cursor by how far it moves, and lifting it "
     "and putting it down elsewhere leaves the cursor where it was. Off (Pen mode): the cursor is where the pen is.",
     "Activez cette option si le pilote de la tablette est réglé sur le mode Mouse: le stylet déplace "
     "le curseur de sa distance de mouvement, et le lever puis le reposer ailleurs laisse le curseur "
     "là où il était. Désactivé (mode Pen): le curseur est là où se trouve le stylet."},
    {"The pen's pressure as the tablet reports it, and after the pressure curve below (what brushes get).",
     "La pression du stylet telle que la tablette la transmet, et après la courbe de pression "
     "ci-dessous (ce que reçoivent les pinceaux)."},
    {"The pen's tilt, as the tablet reports it (brushes don't use it yet).",
     "L'inclinaison du stylet, telle que la tablette la transmet (les pinceaux ne l'utilisent pas encore)."},
    {"Draw here with the pen: the stroke is as thick as the brush pressure, and the line at the bottom plots it along "
     "the stroke.",
     "Dessinez ici avec le stylet: le trait est aussi épais que la pression du pinceau, et la ligne "
     "du bas la trace le long du trait."},
    {"How pen pressure (left to right) becomes brush pressure (bottom to top), before each brush's own curve. The dot "
     "is the pen right now.",
     "Comment la pression du stylet (de gauche à droite) devient la pression du pinceau (de bas en "
     "haut), avant la courbe propre à chaque pinceau. Le point représente le stylet en ce moment."},
    {"Below 1: soft, a light touch gives a lot. Above 1: firm, press harder.",
     "En dessous de 1: doux, un contact léger donne beaucoup. Au-dessus de 1: ferme, appuyez plus fort."},
    {"Brush pressure at the lightest touch.", "Pression du pinceau au contact le plus léger."},
    {"Brush pressure when pressing fully.", "Pression du pinceau en appuyant au maximum."},
    {"Pen pressure below this counts as the lightest touch (ignores a resting hand).",
     "La pression du stylet en dessous de ce seuil compte comme le contact le plus léger (ignore une "
     "main qui repose)."},
    {"Pen pressure that already counts as pressing fully (for a light hand).",
     "La pression du stylet qui compte déjà comme un appui maximal (pour une main légère)."},
    {"Eraser", "Gomme"},
    {"What the pen's eraser end does. Invert: brushes subtract, like holding Alt (with Ctrl it erases mask). Erase "
     "mask: removes mask wherever it draws.",
     "Action de l'embout gomme du stylet. Invert: les pinceaux soustraient, comme en maintenant Alt "
     "(avec Ctrl, cela efface le masque). Erase mask: supprime le masque partout où il passe."},
    {"Eraser: Invert; lower button: Right-click; upper button: Invert (Alt); third button: Pan view; View speed 1.00. "
     "The curve and Mouse mode stay.",
     "Gomme: Invert; bouton inférieur: Clic droit; bouton supérieur: Invert (Alt); troisième bouton: "
     "Panoramique de la vue; Vitesse de la vue 1.00. La courbe et le mode Mouse restent."},
    // --- UserGuide.cpp (tools/i18n/coverage.py) ---
    {"Go back to the page you were reading.", "Revenir à la page que vous lisiez."},
    {"Back (Alt+Left)", "Retour (Alt+Left)"},
    {"Go forward again.", "Avancer à nouveau."},
    {"Forward (Alt+Right)", "Suivant (Alt+Right)"},
    {"The guide's first page: every chapter.", "La première page du guide: tous les chapitres."},
    {"Find every place in the guide that mentions all of these words.",
     "Trouver tous les endroits du guide qui mentionnent l'ensemble de ces mots."},
    {"Clear the search", "Effacer la recherche"},
    {"Read this page on the SculptForge website.", "Lire cette page sur le site web de SculptForge."},
    // --- Shell.cpp (tools/i18n/coverage.py) ---
    {"Brushes change the shape. Turn on Rgb to paint colour at the same time.",
     "Les pinceaux modifient la forme. Activez Rgb pour peindre la couleur en même temps."},
    {"Paint colour without sculpting. Alt paints back to white, Shift still smooths.",
     "Peindre la couleur sans sculpter. Alt repeint en blanc, Shift lisse toujours."},
    {"Brushes add to the surface. Hold Alt to subtract for one stroke.",
     "Les pinceaux ajoutent de la matière à la surface. Maintenez Alt pour soustraire pendant un trait."},
    {"Sub", "Sub"},
    {"Brushes subtract from the surface. Hold Alt to add for one stroke.",
     "Les pinceaux soustraient de la matière de la surface. Maintenez Alt pour ajouter pendant un trait."},
    {"Dynamic topology: brushes add triangles where they need detail and remove them where they don't, so you can "
     "pull out horns or fingers without stretching. Detail sets how small the triangles get; zoom in or shrink the "
     "brush for finer ones. Needs a mesh without subdivision levels; quads under the brush become triangles; UVs and the "
     "painted texture are kept.",
     "Topologie dynamique: les pinceaux ajoutent des triangles là où ils ont besoin de détails et les "
     "suppriment là où ils n'en ont pas besoin, afin que vous puissiez étirer des cornes ou des "
     "doigts sans étirement. Detail définit la finesse des triangles; zoomez ou réduisez le pinceau "
     "pour en obtenir de plus fins. Nécessite un maillage sans niveaux de subdivision; les quads sous "
     "le pinceau deviennent des triangles; les UV et la texture peinte sont conservés."},
    {"Lit Sphere shading (the default): the chosen material sphere or the studio lights, made for reading forms while "
     "sculpting.",
     "Ombrage Lit Sphere (par défaut): la sphère de matériau choisie ou les lumières de studio, conçu "
     "pour bien lire les formes pendant la sculpture."},
    {"PBR shading: the texture's material channels (base colour, roughness, metallic, normal, height, AO, emissive) "
     "lit by an environment, as a game engine or renderer shows them. Meshes without a material use the roughness "
     "and metallic set here.",
     "Ombrage PBR: les canaux de matériau de la texture (couleur de base, rugosité, métallique, "
     "normale, hauteur, AO, émissif) éclairés par un environnement, tels qu'un moteur de jeu ou un "
     "moteur de rendu les affiche. Les maillages sans matériau utilisent la rugosité et le métallique "
     "définis ici."},
    {"Smooth", "Smooth"},
    {"Smooth shading (the default): normals blend across polygons, so the surface reads as one form.",
     "Ombrage Smooth (par défaut): les normales se mélangent entre les polygones, de sorte que la "
     "surface se lit comme une seule forme."},
    {"Flat shading: every polygon shows its own face, so the mesh's structure and each stroke's effect on it read "
     "clearly. Parts set to Smooth or Flat keep their own. A preference, saved automatically.",
     "Ombrage plat: chaque polygone montre sa propre face, afin que la structure du maillage et "
     "l'effet de chaque trait sur celui-ci soient bien lisibles. Les Pièces réglées sur Smooth ou "
     "Flat conservent le leur. Une préférence, enregistrée automatiquement."},
    {"The view's background is the charcoal radial gradient (the default).",
     "L'arrière-plan de la vue est le dégradé radial anthracite (par défaut)."},
    {"The view's background is one solid colour (pick it below), without the gradient. A preference, saved "
     "automatically; projects keep their own.",
     "L'arrière-plan de la vue est d'une couleur unie (choisissez-la ci-dessous), sans le dégradé. "
     "Une préférence, enregistrée automatiquement; les projets conservent la leur."},
    {"Fill the screen with SculptForge (again: back to a window).",
     "Remplir l'écran avec SculptForge (à nouveau: retour à une fenêtre)."},
    {"Show the Gaussian splat capture.", "Afficher la capture de Gaussian splats."},
    {"Show only the active Part (again: show the others).",
     "Afficher uniquement la Pièce active (à nouveau: afficher les autres)."},
    {"Drag on this button to pan the view (or Alt+drag the background).",
     "Faites glisser ce bouton pour déplacer la vue en panoramique (ou Alt+glisser sur l'arrière-plan)."},
    {"Drag up and down on this button to zoom (or use the mouse wheel).",
     "Faites glisser ce bouton vers le haut et le bas pour zoomer (ou utilisez la molette de la souris)."},
    {"Drag on this button to orbit the view (or drag the background).",
     "Faites glisser ce bouton pour faire orbiter la vue (ou faites glisser sur l'arrière-plan)."},
    {"Add a model file as a new Part.", "Ajouter un fichier de modèle comme nouvelle Pièce."},
    {"Save the visible Parts as Wavefront OBJ.", "Enregistrer les Pièces visibles au format Wavefront OBJ."},
    {"One GLB per level of detail.", "Un GLB par niveau de détail."},
    {"OpenUSD for Apple, Omniverse and film pipelines.", "OpenUSD pour Apple, Omniverse et les pipelines de cinéma."},
    {"FBX sized and named for Unreal Engine, with LODs.", "FBX dimensionné et nommé pour Unreal Engine, avec LODs."},
    {"Save the visible Parts as a plain FBX: UVs, layers as blend shapes, the painted texture beside it; no LODs.",
     "Enregistre les Parts visibles en FBX simple : UV, calques en blend shapes, texture peinte à côté ; sans LODs."},
    {"Save the Gaussian splats (PLY, glTF or USD).", "Enregistrer les Gaussian splats (PLY, glTF ou USD)."},
    {"Close SculptForge (asks to save changes first).", "Fermer SculptForge (demande d'abord d'enregistrer les modifications)."},
    {"Rebuild as an even surface: merges parts, fixes scans and generated models. Gaps under about a voxel close; wider gaps stay open, so run Fill Holes first (Solidify for a flat shell).",
     "Reconstruire en une surface régulière : fusionne les pièces, corrige les scans et les modèles générés. Les écarts inférieurs à environ un voxel se referment ; les écarts plus larges restent ouverts, donc lancez d'abord Remplir les trous (Solidifier pour une coque plate)."},
    {"Remesh the active Part at the Voxel Remesh resolution, in the background (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Remailler la Pièce active à la résolution de Voxel Remesh, en arrière-plan (activé par défaut dans la disposition SculptForge, désactivé dans Classic; Outil > Remesh > Quick Remesh permet de basculer)."},
    {"Quick Remesh (hold and drag)", "Quick Remesh (maintenir et faire glisser)"},
    {"Hold this key and click or drag on the background to remesh the active Part; hold it and drag on the model to refresh only the stretched triangles under the brush at the Part's detail (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Maintenez cette touche enfoncée et cliquez ou faites glisser sur l'arrière-plan pour remailler la Pièce active; maintenez-la enfoncée et faites glisser sur le modèle pour actualiser uniquement les triangles étirés sous le pinceau au niveau de détail de la Pièce (activé par défaut dans la disposition SculptForge, désactivé dans Classic; Outil > Remesh > Quick Remesh permet de basculer)."},
    {"Turn the sculpt into Gaussian splats.", "Convertir la sculpture en Gaussian splats."},
    {"Tap or click the model to take its colour as the paint colour, then go on with the same brush. Works with touch, pen and mouse. With a mouse, C over the model does the same without the button.",
     "Touchez ou cliquez le modèle pour prendre sa couleur comme couleur de peinture, puis continuez avec le même pinceau. Fonctionne au toucher, au stylet et à la souris. À la souris, C au-dessus du modèle fait la même chose sans le bouton."},
    {"Fill the unmasked area with the colour.", "Remplir la zone non masquée avec la couleur."},
    {"Hide or show the shelves and trays around the canvas.",
     "Masquer ou afficher les étagères et les panneaux autour du canevas."},
    {"Clean view", "Vue épurée"},
    {"Fullscreen with only the 3D view: no menu bar, shelves, trays or status bar (again, or Esc: back).",
     "Plein écran avec uniquement la vue 3D: pas de barre de menu, d'étagères, de panneaux ou de "
     "barre d'état (à nouveau, ou Esc: retour)."},
    {"Press %s to leave Clean view", "Appuyez sur %s pour quitter Clean view"},
    {"Hide all panels",
     "Masquer tous les panneaux"},
    {"Show all panels",
     "Afficher tous les panneaux"},
    {"Press %s to bring the panels back",
     "Appuyez sur %s pour ramener les panneaux"},
    {"Hide every shelf, tray and edge grabber for a clean workspace; the menu bar stays. The same key (or View > Show all panels) brings them back as they were.",
     "Masque toutes les étagères, tous les panneaux et toutes les poignées de bord pour un espace de travail dégagé; la barre de menu reste. La même touche (ou Vue > Afficher tous les panneaux) les ramène tels quels."},
    {"Bring every shelf, tray and edge grabber back as they were (Shift+Tab does the same).",
     "Ramène toutes les étagères, tous les panneaux et toutes les poignées de bord tels qu'ils étaient (Shift+Tab fait la même chose)."},
    {"Tap with four fingers to leave Clean view", "Touchez à quatre doigts pour quitter Clean view"},
    {"Show or hide the palette bar under the title.", "Afficher ou masquer la barre de palettes sous le titre."},
    {"Open or close the left tray (or click its divider).",
     "Ouvrir ou fermer le panneau gauche (ou cliquer sur son séparateur)."},
    {"Open or close the right tray (or click its divider).",
     "Ouvrir ou fermer le panneau droit (ou cliquer sur son séparateur)."},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf.",
     "Menus par tâche (Fichier, Édition, Sculpture, Peinture, Maillage, Vue, Rendu, Aide), une barre "
     "d'état et une étagère d'outils sur une rangée."},
    {"The alphabetical palette bar and the two-row top shelf, as experienced sculptors expect.",
     "La barre de palettes alphabétique et l'étagère supérieure sur deux rangées, comme les "
     "sculpteurs expérimentés l'attendent."},
    {"Palettes", "Palettes"},
    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Press a key for '%s'", "Appuyez sur une touche pour '%s'"},
    {"%s is already used by %s.", "%s est déjà utilisé par %s."},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default; the arrow beside it puts the default back.", "Cliquez, puis appuyez sur la nouvelle touche. Esc annule, Backspace efface. Orange: modifié par "
     "rapport à la valeur par défaut; la flèche à côté rétablit la valeur par défaut."},
    {"How fast the view moves while a Pan or Zoom key is held (Ctrl+Numpad 4, 6, 8 and 2 pan; Numpad Plus and Minus zoom; rebind them in Hotkeys). 1x is a screen in about two seconds.", "Vitesse de déplacement de la vue lorsqu'une touche de panoramique ou de zoom est maintenue "
     "enfoncée (Ctrl+Numpad 4, 6, 8 et 2 pour le panoramique; Numpad Plus et Minus pour le zoom; "
     "réassignez-les dans Hotkeys). 1x correspond à un écran en environ deux secondes."},
    {"Pan and zoom key speed", "Vitesse touches pan/zoom"},
    {"Two-key window", "Délai entre deux touches"},
    {"Two-key shortcuts", "Raccourcis à deux touches"},
    {"On: a key that is part of a two-key shortcut waits the Two-key window for its partner key. Off: every key with an action of its own runs the moment you press it, and two-key shortcuts work only on keys that do nothing alone.",
     "Activé : une touche qui fait partie d'un raccourci à deux touches attend sa touche partenaire pendant le délai entre deux touches. Désactivé : chaque touche qui a sa propre action s'exécute dès qu'on appuie, et les raccourcis à deux touches ne fonctionnent que sur des touches qui ne font rien seules."},
    {"How long the second key of a two-key shortcut (\"C then V\") has after the first, whether you press the two together (either one first) or tap them in a row. A key that is part of a two-key shortcut runs its own action once this time is up; every other key runs at once.", "Temps accordé à la seconde touche d'un raccourci à deux touches (\"C then V\") après la "
     "première, que vous appuyiez sur les deux en même temps (l'une ou l'autre en premier) ou que "
     "vous les tapiez successivement. Une touche qui fait partie d'un raccourci à deux touches "
     "exécute sa propre action une fois ce délai écoulé; toute autre touche s'exécute immédiatement."},
    {"It also works with both keys pressed together.", "Cela fonctionne aussi avec les deux touches enfoncées simultanément."},
    {"Puts this action's default shortcut back.", "Rétablit le raccourci par défaut de cette action."},
    {"Replace", "Remplacer"},
    {"Replace gives it to '%s' and takes it from there.", "Remplacer l'attribue à '%s' et le retire d'ici."},
    {"Press two keys in a row for '%s'", "Appuyez successivement sur deux touches pour '%s'"},
    {"then...", "puis..."},
    {"press 2 keys...", "appuyez sur 2 touches..."},
    {"Two keys, or one key twice. Esc cancels, Backspace removes the two-key shortcuts.",
     "Deux touches, ou une touche deux fois. Échap annule, Retour arrière supprime les raccourcis à deux touches."},
    {"Two keys in a row", "Deux touches successives"},
    {"Adds a second shortcut that takes two keys one after the other, like A then S (within the Two-key window in Preferences > Input), or both pressed together; or one key twice, like A then A (release it between). Each key still works alone if it is bound; it runs when the window is up and the other key did not come.",
     "Ajoute un deuxième raccourci qui utilise deux touches l'une après l'autre, comme A puis S (dans la Délai entre deux touches dans Préférences > Entrée), ou les deux enfoncées ensemble ; ou une touche deux fois, comme A puis A (relâchez entre les deux). Chaque touche fonctionne toujours seule si elle est assignée ; elle s'exécute lorsque la fenêtre est écoulée et que l'autre touche n'est pas arrivée."},
    {"This key is also part of a two-key shortcut, so pressed alone it runs once the Two-key window is up.",
     "Cette touche fait également partie d'un raccourci à deux touches ; ainsi, lorsqu'elle est pressée seule, elle s'exécute une fois la Délai entre deux touches écoulée."},
    {"Reset to default", "Réinitialiser aux valeurs par défaut"},
    {"Pan left", "Panoramique gauche"},
    {"Pan right", "Panoramique droite"},
    {"Pan up", "Panoramique haut"},
    {"Pan down", "Panoramique bas"},
    {"Esc cancels, Backspace clears. A key that's taken asks first.", "Esc annule, Backspace efface. Une touche déjà attribuée demande confirmation."},
    {"Now:", "Actuellement:"},
    {"none", "aucun"},
    {"No shortcut matches \"%s\".", "Aucun raccourci ne correspond à \"%s\"."},
    {"Double-click a row, or Ctrl+Alt+click any button, to assign a key.",
     "Double-cliquez sur une ligne, ou faites Ctrl+Alt+clic sur un bouton, pour assigner une touche."},
    // --- Input.cpp (tools/i18n/coverage.py) ---
    {"With Alt", "Avec Alt"},
    {"With Ctrl", "Avec Ctrl"},
    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"On model", "Sur le modèle"},
    {"Seams (%zu edges)", "Coutures (%zu arêtes)"},
    {"Select", "Sélectionner"},
    // --- RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"Right-drag opens this menu. Turn the view with %s.",
     "Le glisser-droit ouvre ce menu. Tournez la vue avec %s."},
    {"Action's own", "Propre à l'action"},
    {"Change action", "Modifier l'action"},
    {"Add item", "Ajouter un élément"},
    {"No matching actions", "Aucune action correspondante"},
    {"Your menus save themselves", "Vos menus s'enregistrent automatiquement"},
    // --- SpaceMouse.cpp (tools/i18n/coverage.py) ---
    {"No SpaceMouse found", "Aucune SpaceMouse trouvée"},
    {"Last button pressed: %d", "Dernier bouton pressé: %d"},
    // --- Tablet.cpp (tools/i18n/coverage.py) ---
    {"Pressure: no pen seen yet", "Pression: aucun stylet détecté pour le moment"},
    {"Pressure: on", "Pression: activée"},
    {"Pressure: not detected", "Pression: non détectée"},
    {"Pressure: touch the tablet to check", "Pression: touchez la tablette pour vérifier"},
    {"Troubleshooting", "Dépannage"},
    {"No pen seen yet", "Aucun stylet détecté pour le moment"},
    {"Tilt: not reported by this pen", "Inclinaison: non signalée par ce stylet"},
    {"Troubleshooting details", "Détails de dépannage"},
    {"Copy details", "Copier les détails"},
    {"Classic pen timing", "Timing classique du stylet"},
    {"The pen as in SculptForge 0.11.15 and before: strokes move without waiting for each pen sample's pressure, and a pressure sample the system lost is not held. Turn on only if pressure got worse with your tablet since 0.11.16, and tell us (Copy details below).", "Le stylet comme dans SculptForge 0.11.15 et avant: les traits bougent sans attendre la pression "
     "de chaque échantillon de stylet, et un échantillon de pression perdu par le système n'est pas "
     "conservé. N'activez que si la pression s'est dégradée avec votre tablette depuis la version "
     "0.11.16, et prévenez-nous (Copier les détails ci-dessous)."},
    {"Copies the lines above for a bug report about the pen: the SDL version, the display system, how SculptForge was installed and the pen's events.", "Copie les lignes ci-dessus pour un rapport de bogue concernant le stylet: la version de SDL, le "
     "système d'affichage, la façon dont SculptForge a été installé et les événements du stylet."},
    {"Running through XWayland. If the pen's pressure is poor, start SculptForge with SDL_VIDEO_DRIVER=wayland to use Wayland directly.", "Fonctionnement via XWayland. Si la pression du stylet est médiocre, démarrez SculptForge avec "
     "SDL_VIDEO_DRIVER=wayland pour utiliser directement Wayland."},
    {"Pressure curve (all brushes)", "Courbe de pression (tous les pinceaux)"},
    // --- UserGuide.cpp (tools/i18n/coverage.py) ---
    {"SculptForge is free and open source, and stays that way. If it helps your work, you can support its development.",
     "SculptForge est libre et open source, et le restera. S'il vous aide dans votre travail, vous "
     "pouvez soutenir son développement."},
    {"Nothing in the guide matches \"%s\".", "Rien dans le guide ne correspond à \"%s\"."},
    // --- core/RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"None", "Aucun"},
    {"Middle mouse button", "Bouton central de la souris"},
    {"Mouse back button", "Bouton précédent de la souris"},
    {"Mouse forward button", "Bouton suivant de la souris"},
    {"Pen lower button", "Bouton inférieur du stylet"},
    {"Pen upper button", "Bouton supérieur du stylet"},
    {"Pen third button", "Troisième bouton du stylet"},
    {"Right mouse button", "Bouton droit de la souris"},
    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {" (folds)", " (plis)"},
    {"%zu seam edges marked", "%zu arêtes de couture marquées"},
    {"%u islands  |  %zu selected  |  stretch %.3f%s  |  %.0f tx/u at %dK  |  %s",
     "%u îlots  |  %zu sélectionnés  |  étirement %.3f%s  |  %.0f tx/u à %dK  |  %s"},
    {"Density", "Densité"},
    {"Edge", "Arête"},
    {"Face", "Face"},
    {"Island", "Îlot"},
    {"Islands", "Îlots"},
    {"No Image", "Aucune image"},
    {"Plain", "Simple"},
    {"Selected", "Sélectionné"},
    {"Stretch", "Étirement"},
    {"Texel Density", "Densité de texels"},
    {"Trim Sheet", "Trim Sheet"},
    {"Has UVs", "Avec UV"},
    {"No UVs", "Sans UV"},
    {"Redo Parts with UVs", "Refaire les Pièces avec UV"},
    {"Unwrap all Parts", "Déplier toutes les Pièces"},
    {"Unwrap all Parts (%d)", "Déplier toutes les Pièces (%d)"},
    {"Unwrap all Parts also unwraps the Parts that have UVs already.", "Déplier toutes les Pièces déplie aussi celles qui ont déjà des UV."},
    {"Unwrap every Part that has no UVs, hidden ones too, with the chosen method (Redo Parts with UVs: every Part). One undo step. Runs in the background (Cancel under the view stops it, and no UVs change).", "Déplie chaque Pièce sans UV, même masquée, avec la méthode choisie (Refaire les Pièces avec UV : toutes). Une seule annulation. S'exécute en arrière-plan (Annuler, sous la vue, l'arrête et aucune UV ne change)."},
    {"Unwrap Selected", "Déplier la sélection"},
    // --- Brush palette (tools/i18n/coverage.py) ---
    {"Filter brushes", "Filtrer les pinceaux"},
    {"Alphas", "Alphas"},
    {"Built-in", "Intégré"},
    {"Custom", "Personnalisé"},
    {"Custom brushes", "Pinceaux personnalisés"},
    {"Larger brush by 1 px", "Agrandir le pinceau de 1 px"},
    {"Smaller brush by 1 px", "Réduire le pinceau de 1 px"},
    {"On", "Activé"},
    {"Use global", "Utiliser global"},
    {"Reset Brush to Default", "Réinitialiser le pinceau aux valeurs par défaut"},
    {"Save Brush Settings", "Enregistrer les réglages du pinceau"},
    {"Sort: Recent", "Trier: Récents"},
    {"Stamp rotation", "Rotation de tampon"},
    {"Vector displacement", "Vector displacement"},
    {"World Size", "Taille globale"},
    // Live mode (PanelAiLink.cpp)
    {"\"%s\" on this computer asks to sculpt in this window.", "\"%s\" sur cet ordinateur demande à sculpter dans cette fenêtre."},
    {"%d steps", "%d étapes"},
    {"%s wants to run:", "%s souhaite exécuter:"},
    {"AI connected: ", "IA connectée: "},
    {"AI connected: %s", "IA connectée: %s"},
    {"AI connection declined", "Connexion IA refusée"},
    {"AI connection request timed out", "Délai d'attente de la demande de connexion IA dépassé"},
    {"AI step declined", "Étape de l'IA refusée"},
    {"AI tool reconnected: ", "Outil d'IA reconnecté: "},
    {"AI tool asks again before this step", "L'outil d'IA redemande avant cette étape"},
    {"Allowed for this session: %s", "Autorisé pour cette session: %s"},
    {"Ask again before each of these steps.", "Redemander avant chacune de ces étapes."},
    {"Allow for this session", "Autoriser pour cette session"},
    {"Don't ask again until it disconnects: %s. Revoke it in the AI connected badge.", "Ne plus demander jusqu'à la déconnexion: %s. Révoquez-le dans le badge « IA connectée »."},
    {"Start a new scene over unsaved changes", "Démarrer une nouvelle scène malgré des modifications non enregistrées"},
    {"Recover AI-replaced scene", "Récupérer la scène remplacée par l'IA"},
    {"Previous scene kept (File menu)", "Scène gardée (menu Fichier)"},
    {"No AI-replaced scene to recover", "Aucune scène remplacée par l'IA à récupérer"},
    {"AI-replaced scene recovered: save it to keep it", "Scène remplacée par l'IA récupérée : enregistrez-la pour la conserver"},
    {"Open the scene an AI tool replaced while you had allowed that for the session (the last 3 are kept in the settings folder).", "Ouvre la scène remplacée par un outil d'IA alors que vous l'aviez autorisé pour la session (les 3 dernières sont conservées dans le dossier des paramètres)."},
    {"AI tool disconnected", "Outil d'IA déconnecté"},
    {"AI tools can ask to control this window (Preferences > AI)", "Les outils d'IA peuvent demander à contrôler cette fenêtre (Préférences > AI)"},
    {"AI tools can't control this window", "Les outils d'IA ne peuvent pas contrôler cette fenêtre"},
    {"Allow once", "Autoriser une fois"},
    {"Allow this AI step?", "Autoriser cette étape de l'IA?"},
    {"Approve", "Approuver"},
    {"Deny", "Refuser"},
    {"Disconnect AI tool", "Déconnecter l'outil d'IA"},
    {"Disconnect", "Déconnecter"},
    {"It can run SculptForge's commands and see the viewport; what it sees goes to that tool's AI service. Every step is in Undo. Files outside the project, scripts and the network ask you first.", "Il peut exécuter les commandes de SculptForge et voir la fenêtre de vue; ce qu'il voit est "
     "envoyé au service d'IA de cet outil. Chaque étape figure dans Annuler. Les fichiers extérieurs "
     "au projet, les scripts et le réseau vous demandent confirmation d'abord."},
    {"Let AI tools control this window", "Laisser l'IA contrôler la fenêtre"},
    {"Let an AI tool control this window?", "Laisser un outil d'IA contrôler cette fenêtre?"},
    {"Live mode can't start: ", "Impossible de démarrer le mode Live: "},
    {"Live mode: an AI tool on this computer (sculptforge-cli --mcp --attach) can ask to sculpt in this window while you watch. You approve each connection; files outside the project, scripts and the network ask first. Nothing listens on the network.", "Mode Live: un outil d'IA sur cet ordinateur (sculptforge-cli --mcp --attach) peut demander à "
     "sculpter dans cette fenêtre pendant que vous regardez. Vous approuvez chaque connexion; les "
     "fichiers extérieurs au projet, les scripts et le réseau demandent d'abord confirmation. Rien "
     "n'écoute sur le réseau."},
    {"Stop the AI tool controlling this window now (its steps stay in Undo).", "Arrêter l'outil d'IA qui contrôle cette fenêtre maintenant (ses étapes restent dans Annuler)."},
    {"Stop the AI tool now. Its steps stay in Undo.", "Arrêter l'outil d'IA maintenant. Ses étapes restent dans Annuler."},
    {"Your AI tool asks: ", "Votre outil d'IA demande: "},
    // The in-app guide (Help > Connect an AI tool, PanelConnectAi.cpp) and its dialogs, in the guide's words
    {"1. Pick your tool", "1. Choisissez votre outil"},
    {"2. Let it work in this window", "2. Laissez-le travailler dans cette fenêtre"},
    {"3. What happens next", "3. Ce qui se passe ensuite"},
    {"Add this to its configuration file (Settings > Developer > Edit Config), then restart Claude Desktop.", "Ajoutez ceci à son fichier de configuration (Réglages > Developer > Edit Config), puis "
     "redémarrez Claude Desktop."},
    {"An AI tool on this computer can ask to work in this window while you watch. You approve it with a 6-digit code. Every step lands in Undo. Files outside the project, scripts and the network ask you first. What it sees goes to that tool's AI service. Nothing listens on the network. To set up your tool: Help > Connect an AI tool.", "Un outil d'IA sur cet ordinateur peut demander à travailler dans cette fenêtre pendant que vous "
     "regardez. Vous l'approuvez avec un code à 6 chiffres. Chaque étape aboutit dans Annuler. Les "
     "fichiers extérieurs au projet, les scripts et le réseau vous demandent confirmation d'abord. Ce "
     "qu'il voit est envoyé au service d'IA de cet outil. Rien n'écoute sur le réseau. Pour "
     "configurer votre outil: Aide > Connect an AI tool."},
    {"Approval lasts until it disconnects. Every step lands in Undo. Files outside the project, scripts and the network ask you first. What it sees goes to that tool's AI service.", "L'approbation dure jusqu'à sa déconnexion. Chaque étape aboutit dans Annuler. Les fichiers "
     "extérieurs au projet, les scripts et le réseau vous demandent confirmation d'abord. Ce qu'il "
     "voit est envoyé au service d'IA de cet outil."},
    {"Ask your AI tool for something (below). SculptForge shows a 6-digit code: click Approve, or tell the AI the code.", "Demandez quelque chose à votre outil d'IA (ci-dessous). SculptForge affiche un code à 6 "
     "chiffres: cliquez sur Approuver, ou communiquez le code à l'IA."},
    {"Block out a creature head with horns for me to sculpt.", "Ébauchez une tête de créature avec des cornes que je pourrai sculpter."},
    {"Click Approve, or tell your AI tool this code:", "Cliquez sur Approuver, ou communiquez ce code à votre outil d'IA:"},
    {"Every step lands in Undo as \"AI: ...\", so you can step back.", "Chaque étape aboutit dans Annuler sous la forme \"AI: ...\", afin que vous puissiez revenir en "
     "arrière."},
    {"It asks you first before files outside the project, scripts and the network.", "Il vous demande confirmation d'abord avant d'accéder aux fichiers extérieurs au projet, aux "
     "scripts et au réseau."},
    {"It sees the viewport; what it sees goes to that tool's AI service.", "Il voit la fenêtre de vue; ce qu'il voit est envoyé au service d'IA de cet outil."},
    {"Look at my model from all sides and tell me what to fix.", "Regardez mon modèle sous tous les angles et dites-moi ce qu'il faut corriger."},
    {"Make three rock variations I can refine.", "Créez trois variations de rocher que je pourrai affiner."},
    {"On: your AI tool can ask to connect.", "Activé: votre outil d'IA peut demander à se connecter."},
    {"Plans and sign-in", "Forfaits et connexion"},
    {"Teach me: walk me through sculpting an ear, step by step.", "Apprenez-moi: guidez-moi dans la sculpture d'une oreille, étape par étape."},
    {"The AI blocks out a starting point and shows you options; you do the art.", "L'IA ébauche un point de départ et vous propose des options; vous réalisez la partie artistique."},
    {"Try asking", "Essayez de demander"},
    {"While it works, the AI connected badge sits at the bottom right. Disconnect stops it.", "Pendant son fonctionnement, le badge d'IA connectée s'affiche en bas à droite. Déconnecter l'arrête."},

    // --- Help > Connect an AI tool (PanelConnectAi.cpp, ConnectAi.cpp) ---
    {"Add to Cursor's global MCP file (or .cursor/mcp.json in a project).",
     "Ajouter au fichier MCP global de Cursor (ou .cursor/mcp.json dans un projet)."},
    {"Add to Kiro's user MCP file.",
     "Ajouter au fichier MCP utilisateur de Kiro."},
    {"Add to Rovo Dev's MCP file (acli rovodev mcp opens it).",
     "Ajouter au fichier MCP de Rovo Dev (acli rovodev mcp l'ouvre)."},
    {"Add to Zed's settings file (command palette: zed: open settings file).",
     "Ajouter au fichier de réglages de Zed (palette de commandes: zed: open settings file)."},
    {"Add to opencode.json.",
     "Ajouter à opencode.json."},
    {"Add to the global MCP file, then use it from Copilot Chat in Agent mode.",
     "Ajouter au fichier MCP global, puis l'utiliser depuis Copilot Chat en mode Agent."},
    {"Add to:",
     "Ajouter à:"},
    {"Add under extensions in Goose's configuration file (or goose configure > Add Extension > Command-Line Extension).",
     "Ajouter sous extensions dans le fichier de configuration de Goose (ou goose configure > Add "
     "Extension > Command-Line Extension)."},
    {"Claude Code uses your Pro, Max or Ultra plan when you sign in with your Claude account. If ANTHROPIC_API_KEY is set, it uses that key and API billing instead.",
     "Claude Code utilise votre forfait Pro, Max ou Ultra quand vous vous connectez avec votre compte "
     "Claude. Si ANTHROPIC_API_KEY est définie, il utilise cette clé et la facturation API à la place."},
    {"Claude on the web and on phones can't start programs on your computer: use Claude Desktop or Claude Code.",
     "Claude sur le Web et sur téléphone ne peut pas lancer de programmes sur votre ordinateur: "
     "utilisez Claude Desktop ou Claude Code."},
    {"Connect an AI tool",
     "Connecter un outil d'IA"},
    {"Connect an AI tool...",
     "Connecter un outil d'IA..."},
    {"Copied to the clipboard",
     "Copié dans le presse-papiers"},
    {"Fields:",
     "Champs:"},
    {"For Gemini Code Assist Standard or Enterprise, or a Gemini API key. Run once in a terminal.",
     "Pour Gemini Code Assist Standard ou Enterprise, ou une clé API Gemini. À exécuter une fois dans "
     "un terminal."},
    {"Google's CLI for personal Google accounts (free, Google AI Pro and Ultra). Add this to its MCP file, then sign in with Google.",
     "CLI de Google pour les comptes Google personnels (gratuit, Google AI Pro et Ultra). Ajoutez "
     "ceci à son fichier MCP, puis connectez-vous avec Google."},
    {"In a terminal:",
     "Dans un terminal:"},
    {"Other tools",
     "Autres outils"},
    {"Program tab > Install > Edit mcp.json, then paste this.",
     "Onglet Program > Install > Edit mcp.json, puis collez ceci."},
    {"Rovo in Atlassian's web apps only takes public HTTPS servers added by an admin: use Rovo Dev CLI.",
     "Rovo dans les applications web d'Atlassian n'accepte que les serveurs HTTPS publics ajoutés par "
     "un administrateur: utilisez la CLI Rovo Dev."},
    {"Run once in a terminal (Cline CLI), or paste into Cline's MCP settings (MCP Servers > Configure).",
     "Exécutez une fois dans un terminal (CLI Cline), ou collez dans les réglages MCP de Cline (MCP "
     "Servers > Configure)."},
    {"Run once in a terminal, or add to the user MCP file.",
     "Exécutez une fois dans un terminal, ou ajoutez au fichier MCP utilisateur."},
    {"Run once in a terminal, or open the command MCP: Open User Configuration and add the entry.",
     "Exécutez une fois dans un terminal, ou ouvrez la commande MCP: Open User Configuration et "
     "ajoutez l'entrée."},
    {"Run once in a terminal, then choose Sign in with ChatGPT when Codex starts.",
     "Exécutez une fois dans un terminal, puis choisissez Sign in with ChatGPT au démarrage de Codex."},
    {"Run once in a terminal.",
     "Exécutez une fois dans un terminal."},
    {"Run once in a terminal; it signs in with your Claude plan.",
     "Exécutez une fois dans un terminal; il se connecte avec votre forfait Claude."},
    {"Save as a file in your workspace's .continue/mcpServers folder; tools work in agent mode.",
     "Enregistrez sous forme de fichier dans le dossier .continue/mcpServers de votre espace de "
     "travail; les outils fonctionnent en mode agent."},
    {"Settings > Agents > MCP servers > Add, then paste this.",
     "Settings > Agents > MCP servers > Add, puis collez ceci."},
    {"Settings > MCP Servers > +, then fill in these fields.",
     "Settings > MCP Servers > +, puis renseignez ces champs."},
    {"Settings > Tools > AI Assistant > Model Context Protocol (MCP): Add, choose STDIO and paste this.",
     "Settings > Tools > AI Assistant > Model Context Protocol (MCP): Add, choisissez STDIO et collez "
     "ceci."},
    {"Since June 2026 personal Google accounts (free, Google AI Pro, Google AI Ultra) use Antigravity CLI; Gemini CLI is for Gemini Code Assist and API keys.",
     "Depuis juin 2026, les comptes Google personnels (gratuit, Google AI Pro, Google AI Ultra) "
     "utilisent Antigravity CLI ; Gemini CLI sert à Gemini Code Assist et aux clés API."},
    {"The ChatGPT app only connects to remote (HTTPS) servers, and SculptForge doesn't run one: nothing of yours listens on the network. Codex CLI runs on your computer and signs in with your ChatGPT plan.",
     "L'application ChatGPT ne se connecte qu'à des serveurs distants (HTTPS), et SculptForge n'en "
     "héberge aucun: rien chez vous n'écoute sur le réseau. Codex CLI s'exécute sur votre ordinateur "
     "et se connecte avec votre forfait ChatGPT."},
    {"The Grok app (web, phone, X) can't reach programs on your computer, only public HTTPS servers: use Grok Build. xAI's documentation doesn't say which plans Grok Build's sign-in includes; it also takes an xAI API key.",
     "L'application Grok (web, téléphone, X) ne peut pas atteindre les programmes de votre "
     "ordinateur, seulement des serveurs HTTPS publics : utilisez Grok Build. La documentation de xAI "
     "ne précise pas quels forfaits la connexion de Grok Build inclut ; il accepte aussi une clé API "
     "xAI."},
    {"Their documentation",
     "Leur documentation"},
    {"Turn this off in Preferences > AI.",
     "Désactivez cette option dans Préférences > IA."},
    {"Let an AI tool (Claude Code, Claude Desktop, Cursor and others) work in this window while you watch: pick your tool, copy its command, turn on live mode. The AI blocks out a starting point; you do the art. Nothing listens on the network.",
     "Laissez un outil d'IA (Claude Code, Claude Desktop, Cursor et autres) travailler dans cette "
     "fenêtre sous vos yeux: choisissez votre outil, copiez sa commande, activez le mode direct. L'IA "
     "ébauche un point de départ; vous faites l'art. Rien n'écoute sur le réseau."},
    {"User guide: AI agents",
     "Guide d'utilisation: agents IA"},
    {"Your own agent in Python (uses the OpenAI API with an API key).",
     "Votre propre agent en Python (utilise l'API OpenAI avec une clé API)."},
    {"Your own code with the OpenAI, Gemini or xAI API: sculptforge-cli --schema prints every tool as JSON (examples in the user guide, Scripting > AI agents).",
     "Votre propre code avec l'API OpenAI, Gemini ou xAI: sculptforge-cli --schema affiche chaque "
     "outil au format JSON (exemples dans le guide d'utilisation, Scripts > Agents IA)."},
    {"Your own code with the xAI API: sculptforge-cli --schema gives the tool definitions (examples in the user guide, Scripting > AI agents). API usage is billed by xAI.",
     "Votre propre code avec l'API xAI: sculptforge-cli --schema donne les définitions d'outils "
     "(exemples dans le guide d'utilisation, Scripts > Agents IA). L'utilisation de l'API est "
     "facturée par xAI."},
    {"xAI's coding agent (the grok command). Run once in a terminal; it signs in with your xAI account in the browser.",
     "L'agent de code de xAI (la commande grok). Exécutez une fois dans un terminal; il se connecte "
     "avec votre compte xAI dans le navigateur."},
    // --- Studio controls: Preferences > AI (PanelAi.cpp, ai/Providers.cpp, core/ManagedPolicy.cpp) ---
    {"AI tools (MCP)", "Outils d'IA (MCP)"},
    {"AI tools can't connect: your studio turned them off.", "Les outils d'IA ne peuvent pas se connecter: votre studio les a désactivés."},
    {"AI tools may use only the kinds of command your studio allows.", "Les outils d'IA ne peuvent utiliser que les types de commandes autorisés par votre studio."},
    {"AI tools work on their own scene; your studio doesn't let them control this window.", "Les outils d'IA travaillent sur leur propre scène; votre studio ne leur permet pas de contrôler "
     "cette fenêtre."},
    {"API key", "Clé API"},
    {"Tier", "Niveau"},
    {"Off until you add your own key: hyper3d.ai > API dashboard (a Creator plan or higher).", "Désactivé jusqu'à l'ajout de votre propre clé: hyper3d.ai > tableau de bord API (forfait "
     "Creator ou supérieur)."},
    {"Using your key from the system keychain.", "Utilisation de votre clé depuis le trousseau du système."},
    {"Sends your image or description to Hyper3D (api.hyper3d.com), which builds the model. Each generation is billed to your Hyper3D account. Basic API access covers Extreme Low and Low.", "Envoie votre image ou description à Hyper3D (api.hyper3d.com), qui génère le modèle. Chaque "
     "génération est facturée à votre compte Hyper3D. L'accès basique à l'API inclut Extreme Low et "
     "Low."},
    {"Audit log", "Journal d'audit"},
    {"Connecting...", "Connexion..."},
    {"Copy code", "Copier le code"},
    {"Copy path", "Copier le chemin"},
    {"Endpoint", "Point de terminaison"},
    {"Every AI action (AI tools, AI Brush, Generate 3D) is recorded on this computer: time, tool, command and settings, never your artwork or keys.", "Chaque action d'IA (outils d'IA, Pinceau d'IA, Générer 3D) est enregistrée sur cet ordinateur: "
     "heure, outil, commande et réglages, jamais vos oeuvres ni vos clés."},
    {"Find models", "Trouver des modèles"},
    {"In your browser, sign in and enter this code:", "Dans votre navigateur, connectez-vous et entrez ce code:"},
    {"Managed by", "Géré par"},
    {"Managed by your studio", "Géré par votre studio"},
    {"Model", "Modèle"},
    {"Open the sign-in page", "Ouvrir la page de connexion"},
    {"Provider", "Fournisseur"},
    {"Requests go only to the endpoint above. Keys are kept in your system keychain (never in a settings file); leave empty to use the environment (ANTHROPIC_API_KEY, OPENAI_API_KEY). For private, offline use, pick Ollama or LM Studio.", "Les requêtes vont uniquement au point d'accès ci-dessus. Les clés sont conservées dans le "
     "trousseau de votre système (jamais dans un fichier de réglages) ; laissez vide pour utiliser "
     "l'environnement (ANTHROPIC_API_KEY, OPENAI_API_KEY). Pour un usage privé et hors ligne, "
     "choisissez Ollama ou LM Studio."},
    {"Saved in your system keychain.", "Enregistré dans le trousseau de votre système."},
    {"SculptForge has no telemetry: nothing about you or your work is collected.", "SculptForge ne comporte aucune télémétrie: rien sur vous ou votre travail n'est collecté."},
    {"Sign in with your studio account", "Connexion au compte de studio"},
    {"Signed in as", "Connecté en tant que"},
    {"Signed out of your studio account", "Déconnecté de votre compte de studio"},
    {"Signs in through your studio's own login page in your browser. Nothing on this computer listens for it; the sign-in is kept in your system keychain.", "Se connecte via la page de connexion de votre studio dans votre navigateur. Rien sur cet "
     "ordinateur n'écoute pour cela; la connexion est conservée dans le trousseau de votre système."},
    {"Studio sign-in", "Connexion studio"},
    {"The studio policy can't be used, so AI, network features and AI tools are off:", "La politique du studio ne peut pas être utilisée, donc l'IA, les fonctions réseau et les outils "
     "d'IA sont désactivés:"},
    {"Uses your studio sign-in (Preferences > AI > Studio sign-in)", "Utilise votre connexion studio (Préférences > IA > Connexion studio)"},
    {"Using the key from the environment.", "Utilisation de la clé issue de l'environnement."},
    {"Your studio requires the sign-in for AI features.", "Votre studio requiert la connexion pour les fonctionnalités d'IA."},
    {"Free - no account or key", "Gratuit - sans compte ni clé"},
    {"Anthropic (Claude)", "Anthropic (Claude)"},
    {"OpenAI", "OpenAI"},
    {"Ollama (this computer)", "Ollama (cet ordinateur)"},
    {"LM Studio (this computer)", "LM Studio (cet ordinateur)"},
    {"vLLM server", "Serveur vLLM"},
    {"llama.cpp server", "Serveur llama.cpp"},
    {"LiteLLM proxy (studio gateway)", "Proxy LiteLLM (passerelle studio)"},
    {"OpenRouter", "OpenRouter"},
    {"Other OpenAI-compatible server", "Autre serveur compatible OpenAI"},
    {"An open model hosted by Pollinations.ai. Only your brush description and settings are sent.", "Un modèle ouvert hébergé par Pollinations.ai. Seuls la description de votre pinceau et vos "
     "réglages sont envoyés."},
    {"Your Anthropic API key (console.anthropic.com).", "Votre clé API Anthropic (console.anthropic.com)."},
    {"Your OpenAI API key (platform.openai.com); then Find models.", "Votre clé API OpenAI (platform.openai.com) ; puis Trouver des modèles."},
    {"Private: the model runs on this computer. No key.", "Privé: le modèle s'exécute sur cet ordinateur. Aucune clé."},
    {"Private: start LM Studio's server (Developer tab), then Find models. No key.", "Privé: démarrez le serveur de LM Studio (onglet Developer), puis Trouver des modèles. Aucune clé."},
    {"A vLLM server (vllm serve <model>): this computer or a GPU server at your studio.", "Un serveur vLLM (vllm serve <model>): cet ordinateur ou un serveur GPU de votre studio."},
    {"llama-server -m model.gguf: this computer or a server at your studio. No key.", "llama-server -m model.gguf: cet ordinateur ou un serveur de votre studio. Aucune clé."},
    {"Your studio's gateway: one address for every model your studio allows (Bedrock, Vertex AI, Azure OpenAI and others behind it). A virtual key, or your studio sign-in.", "La passerelle de votre studio: une seule adresse pour tous les modèles autorisés par votre "
     "studio (Bedrock, Vertex AI, Azure OpenAI et autres derrière). Une clé virtuelle, ou votre "
     "connexion studio."},
    {"Many models through one key (openrouter.ai/keys).", "Plusieurs modèles via une seule clé (openrouter.ai/keys)."},
    {"Any server with an OpenAI-style /v1/chat/completions endpoint.", "Tout serveur disposant d'un point de terminaison de style OpenAI /v1/chat/completions."},
    {"Your studio's policy doesn't allow AI requests to this address", "La politique de votre studio n'autorise pas les requêtes d'IA vers cette adresse"},
    {"AI features are turned off by your studio's policy", "Les fonctionnalités d'IA sont désactivées par la politique de votre studio"},
    {"Rate limited to a request every few seconds; if it can't be reached, a running Ollama is used instead.", "Limité à une requête toutes les quelques secondes; s'il ne peut être joint, une instance locale "
     "d'Ollama est utilisée à la place."},
    {"Your studio doesn't allow this provider: pick another", "Votre studio n'autorise pas ce fournisseur: choisissez-en un autre"},
    // Review fixes (fix/review-voidart-2)
    {"Ctrl+Z brings them back.", "Ctrl+Z les rétablit."},
    {"Remove Levels Above", "Supprimer les niveaux supérieurs"},
    {"Remove Levels Below", "Supprimer les niveaux inférieurs"},
    {"Delete view", "Supprimer la vue"},
    {"Destructive: four times the polygons as one plain mesh, with no lower levels to step back to. On a Part with subdivision levels it removes them (it asks first; Ctrl+Z brings them back). To keep levels, use Add Level instead.", "Destructif: quatre fois plus de polygones en un seul maillage simple, sans niveaux inférieurs "
     "vers lesquels revenir. Sur une Pièce avec des niveaux de subdivision, cela les supprime "
     "(demande confirmation d'abord; Ctrl+Z les rétablit). Pour conserver les niveaux, utilisez "
     "plutôt Ajouter un niveau."},
    {"Don't ask again", "Ne plus demander"},
    {"Dynamic needs one plain mesh: Freeze keeps the level shown and removes the others (Ctrl+Z brings them back).", "Le mode dynamique nécessite un maillage simple: Figer conserve le niveau affiché et supprime "
     "les autres (Ctrl+Z les rétablit)."},
    {"Extract makes a shell from the masked area: mask it first (Ctrl+drag on the model).", "Extraire crée une coque à partir de la zone masquée: masquez-la d'abord (Ctrl+glisser sur le "
     "modèle)."},
    {"Forget this saved view.", "Oublier cette vue enregistrée."},
    {"Freeze Levels + Dynamic", "Figer les niveaux + Dynamique"},
    {"Freeze Levels and Turn On Dynamic", "Figer les niveaux et activer Dynamique"},
    {"Go back to the view saved or restored last (View > Views).", "Revenir à la vue enregistrée ou restaurée en dernier (Vue > Vues)."},
    {"Go to this saved view (Numpad 0 goes to the last one used).", "Aller à cette vue enregistrée (Pavé num 0 va à la dernière utilisée)."},
    {"How dark masked areas show (also in Preferences > Interface).", "Niveau d'assombrissement des zones masquées (également dans Préférences > Interface)."},
    {"How dark masked areas show: 0 = not at all, 1 = nearly black. The default keeps the form readable under the mask.", "Niveau d'assombrissement des zones masquées: 0 = pas du tout, 1 = presque noir. La valeur par "
     "défaut maintient la forme lisible sous le masque."},
    {"Keep the subdivision level shown as a plain mesh, delete the other levels and turn Dynamic on (one undo step for the levels: Ctrl+Z brings them back).", "Conserver le niveau de subdivision affiché en tant que maillage simple, supprimer les autres "
     "niveaux et activer Dynamique (une étape d'annulation pour les niveaux: Ctrl+Z les rétablit)."},
    {"Mask Darkness", "Obscurité du masque"},
    {"Mask Darkness %.2f", "Obscurité du masque %.2f"},
    {"Mask colour", "Couleur du masque"},
    {"The colour masked areas show. Reset goes back to the default: the model's own colours, darkened.", "La couleur affichée pour les zones masquées. Réinitialiser revient à la valeur par défaut: les "
     "couleurs du modèle lui-même, assombries."},
    {"Mask darkness", "Obscurité du masque"},
    {"Mask darkness %.2f", "Obscurité du masque %.2f"},
    {"Mask first (Ctrl+drag)", "Masquer d'abord (Ctrl+glisser)"},
    {"Non-destructive: add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "Non-destructif: ajoute un niveau de subdivision: quatre fois plus de polygones, et les niveaux "
     "inférieurs sont conservés afin que vous puissiez redescendre pour ajuster les formes "
     "principales et remonter vers les détails. Les quads restent des quads (Catmull-Clark). Lisser "
     "désactivé divise sans lissage."},
    {"Remember this camera as a named view (View > Views; the name field names it). Saved with the project.", "Mémoriser cette caméra en tant que vue nommée (Vue > Vues; le champ nom la nomme). Enregistré "
     "avec le projet."},
    {"Restore View", "Restaurer la vue"},
    {"Save View", "Enregistrer la vue"},
    {"Saved view", "Vue enregistrée"},
    {"This Part has %d subdivision levels (%s).", "Cette Pièce a %d niveaux de subdivision (%s)."},
    {"This removes your %d subdivision levels. Undo brings them back.", "Ceci supprime vos %d niveaux de subdivision. Annuler les rétablit."},
    {"Views", "Vues"},
    {"name (optional)", "nom (facultatif)"},
    // --- Preferences > AI and live mode's confirm reasons (fix/i18n-ai-prefs) ---
    {"AI Brush and Generate 3D. Off: they are hidden and SculptForge makes no AI network calls.",
     "Pinceau d'IA et Générer 3D. Désactivé: ils sont masqués et SculptForge n'effectue aucun appel "
     "réseau d'IA."},
    {"AI services & privacy",
     "Services d'IA et confidentialité"},
    {"Set by this computer (SF_AI or --no-ai).",
     "Défini par cet ordinateur (SF_AI ou --no-ai)."},
    {"Your art is never uploaded or used for training. AI features run only when you use them and can be turned off.",
     "Vos oeuvres ne sont jamais téléversées ni utilisées pour l'entraînement. Les fonctions d'IA ne "
     "s'exécutent que lorsque vous les utilisez et peuvent être désactivées."},
    {"Hugging Face token (hf_...)",
     "Jeton Hugging Face (hf_...)"},
    {"Connects to the network",
     "Se connecte au réseau"},
    {"Runs a macro or script",
     "Exécute une macro ou un script"},
    {"Runs outside programs (splat training)",
     "Exécute des programmes externes (entraînement splat)"},
    {"Deletes a file from your library",
     "Supprime un fichier de votre bibliothèque"},
    {"Writes a program or settings file: %s",
     "Écrit un fichier de programme ou de réglages: %s"},
    {"Overwrites %s",
     "Écrase %s"},
    {"Writes %s (outside the project folder and the files you picked)",
     "Écrit %s (en dehors du dossier du projet et des fichiers choisis)"},
    {"Reads %s (outside the project folder and the files you picked)",
     "Lit %s (en dehors du dossier du projet et des fichiers choisis)"},
    {"Saves over the project",
     "Enregistre par-dessus le projet"},
    {"Replaces the scene: your unsaved changes would be lost",
     "Remplace la scène: vos modifications non enregistrées seront perdues"},
    // --- Labels that were shown without tr() until 11-06 (coverage.py --raw-check), Generate 3D first ---
    {"Hyper3D Rodin (direct) - paid, your key", "Hyper3D Rodin (direct) - payant, votre clé"},
    {"Gen-2.5 Extreme Low (fastest)", "Gen-2.5 Extreme Low (le plus rapide)"},
    {"Gen-2.5 Extreme High (more credits)", "Gen-2.5 Extreme High (plus de crédits)"},
    {"Hide the Parts in %s", "Masquer les Pièces dans %s"},
    {"Show the Parts in %s", "Afficher les Pièces dans %s"},
    {"%d frames, %.1f s",
     "%d images, %.1f s"},
    {"%s  connected",
     "%s  connecté"},
    {"%s: not seen for %.0f s",
     "%s: non vu depuis %.0f s"},
    {"Fill Layer",
     "Calque de remplissage"},
    {"Filter alphas",
     "Filtrer les alphas"},
    {"Search looks",
     "Rechercher des aspects"},
    {"Add to favourites",
     "Ajouter aux favoris"},
    {"Remove from favourites",
     "Retirer des favoris"},
    {"No look matches \"%s\"",
     "Aucun aspect ne correspond à \"%s\""},
    {"Favourites",
     "Favoris"},
    {"Basics",
     "Bases"},
    {"Scales",
     "Écailles"},
    {"Fabric & Leather",
     "Tissu et cuir"},
    {"Hard Surface",
     "Surfaces dures"},
    {"Nature",
     "Nature"},
    {"Ornament",
     "Ornement"},
    {"Symbols",
     "Symboles"},
    {"Roll Tiles",
     "Bandes pour Roll"},
    {"Creature Skin",
     "Peau de créature"},
    {"Clay & sculpt",
     "Argile et sculpture"},
    {"Wax, gel & jade",
     "Cire, gel et jade"},
    {"Ceramic & plastic",
     "Céramique et plastique"},
    {"Metals",
     "Métaux"},
    {"Toon & ink",
     "Toon et encre"},
    {"Reading aids",
     "Aides à la lecture"},
    {"Skin",
     "Peau"},
    {"Stylised",
     "Stylisé"},
    {"Filter shortcuts and gestures",
     "Filtrer les raccourcis et gestes"},
    {"New",
     "Nouveau"},
    {"Save now",
     "Enregistrer maintenant"},
    {"Sculpted before? Take the quick tour",
     "Déjà sculpté? Suivez la visite guidée"},
    {"Search actions",
     "Rechercher des actions"},
    {"Search the guide (Ctrl+F)",
     "Rechercher dans le guide (Ctrl+F)"},
    {"See memberships",
     "Voir les adhésions"},
    {"Show library folder",
     "Afficher le dossier Bibliothèque"},
    {"Show me",
     "Montrez-moi"},
    {"Start from a head",
     "Commencer à partir d'une tête"},
    {"Start the 10-minute lesson",
     "Lancer la leçon de 10 minutes"},
    {"Waiting for your phone...",
     "En attente de votre téléphone..."},
    {"  Designing brush%.*s",
     "  Conception du pinceau%.*s"},
    {"%.1f%% of texels found no surface: raise Front / Rear",
     "%.1f%% des texels n'ont trouvé aucune surface: augmentez Avant / Arrière"},
    {"%.1f%% of the map found no surface: raise the search distance to Front %.1f%%, Rear %.1f%%",
     "%.1f%% de la carte n'a trouvé aucune surface: augmentez la distance de recherche à Avant "
     "%.1f%%, Arrière %.1f%%"},
    {"Auto distance: Front %.1f%%, Rear %.1f%%",
     "Distance automatique: Avant %.1f%%, Arrière %.1f%%"},
    {"Bake Again with Suggested Distance",
     "Relancer le Bake avec la distance suggérée"},
    {"Some texels of the last bake found no surface because the search distance was too short. Turn Auto distance off, set Front and Rear to the distances that reach the high-poly for them, and bake again.",
     "Certains texels du dernier bake n'ont trouvé aucune surface car la distance de recherche était "
     "trop courte. Désactivez Distance automatique, réglez Avant et Arrière sur les distances qui "
     "atteignent le high-poly, et relancez le bake."},
    {"%d commands",
     "%d commandes"},
    {"%d items",
     "%d éléments"},
    {"%dx%d in %.1f s from %zu tris",
     "%dx%d en %.1f s à partir de %zu tris"},
    {"%dx%d texture, %d layer",
     "Texture %dx%d, %d calque"},
    {"%dx%d texture, %d layers",
     "Texture %dx%d, %d calques"},
    {"%s  -  %s unpacked",
     "%s  -  %s décompressé"},
    {"%s %zu branch",
     "%s %zu branche"},
    {"%s %zu branches",
     "%s %zu branches"},
    {"%s elapsed",
     "%s écoulé"},
    {"%s elapsed  -  %d photos",
     "%s écoulé  -  %d photos"},
    {"%s elapsed, about %s left",
     "%s écoulé, environ %s restant"},
    {"%s of memory free now (%s)",
     "%s de mémoire libre actuellement (%s)"},
    {"%s on '%s'",
     "%s sur '%s'"},
    {"%s: %s, %s, %d%%\nClick: on / off. Right-click: blend and opacity.",
     "%s: %s, %s, %d%%\nClic: activé / désactivé. Clic droit: fusion et opacité."},
    {"%s: roughness %.2f, metallic %.0f",
     "%s: rugosité %.2f, métallique %.0f"},
    {"Metal reflects its surroundings: it looks dark in a dark environment.", "Le métal reflète son environnement: il paraît sombre dans un environnement sombre."},
    {"%zu points, height %.3g, reach %.2f radii",
     "%zu points, hauteur %.3g, portée %.2f rayons"},
    {"%zu result",
     "%zu résultat"},
    {"%zu results",
     "%zu résultats"},
    {"%zu results (best 50)",
     "%zu résultats (50 meilleurs)"},
    {"%zu splats (SH %d)",
     "%zu splats (SH %d)"},
    {"(contains)  Backspace: undo a letter  Enter: first match",
     "(contient)  Retour arrière: annuler une lettre  Entrée: première correspondance"},
    {"(root selected)",
     "(racine sélectionnée)"},
    {"(sphere %d selected)",
     "(sphère %d sélectionnée)"},
    {"1. Install Ollama (or use your package manager, e.g. sudo pacman -S ollama):\n      curl -fsSL https://ollama.com/install.sh | sh\n2. Start it if needed:\n      sudo systemctl enable --now ollama\n3. Download the model:\n      ollama pull qwen3:4b-instruct\n4. Pick Ollama above, then Find models.",
     "1. Installez Ollama (ou utilisez votre gestionnaire de paquets, ex. sudo pacman -S "
     "ollama):\n      curl -fsSL https://ollama.com/install.sh | sh\n2. Démarrez-le si "
     "nécessaire:\n      sudo systemctl enable --now ollama\n3. Téléchargez le modèle:\n      ollama "
     "pull qwen3:4b-instruct\n4. Choisissez Ollama ci-dessus, puis Trouver des modèles."},
    {"1. Install Ollama from ollama.com/download and drag it to Applications.\n2. Download the model (in Terminal):\n      ollama pull qwen3:4b-instruct\n3. Ollama runs in the menu bar. Pick Ollama above, then Find models.",
     "1. Installez Ollama depuis ollama.com/download et glissez-le dans Applications.\n2. Téléchargez "
     "le modèle (dans Terminal):\n      ollama pull qwen3:4b-instruct\n3. Ollama s'exécute dans la "
     "barre des menus. Choisissez Ollama ci-dessus, puis Trouver des modèles."},
    {"1. Install Ollama from ollama.com/download, or in PowerShell:\n      winget install Ollama.Ollama\n2. Download the model (in PowerShell):\n      ollama pull qwen3:4b-instruct\n3. Ollama runs in the system tray. Pick Ollama above, then Find models.",
     "1. Installez Ollama depuis ollama.com/download, ou dans PowerShell:\n      winget install "
     "Ollama.Ollama\n2. Téléchargez le modèle (dans PowerShell):\n      ollama pull "
     "qwen3:4b-instruct\n3. Ollama s'exécute dans la barre d'état système. Choisissez Ollama "
     "ci-dessus, puis Trouver des modèles."},
    {"A live display shows the frame rate, frame times (median, 95th, 99th percentile), how far the stroke trails the pointer, and memory. The result is saved as JSON beside a video of the run:",
     "Un affichage en direct montre la fréquence d'images, les temps d'image (médiane, 95e, 99e "
     "percentile), le décalage du trait par rapport au pointeur et la mémoire. Le résultat est "
     "enregistré au format JSON à côté d'une vidéo du test:"},
    {"A neutral human head with clean quads and eye and mouth loops, ready for a portrait.",
     "Une tête humaine neutre avec des quads propres et des boucles pour les yeux et la bouche, prête "
     "pour un portrait."},
    {"A two-second check of the GPU, the CPU and memory, so big scenes stay smooth. Once, then again only when the graphics card, its driver or SculptForge changes. Nothing leaves this computer.",
     "Une vérification de deux secondes du GPU, du CPU et de la mémoire, afin que les grandes scènes "
     "restent fluides. Une seule fois, puis uniquement lorsque la carte graphique, son pilote ou "
     "SculptForge change. Rien ne quitte cet ordinateur."},
    {"AI features:",
     "Fonctionnalités d'IA:"},
    {"AI provider",
     "Fournisseur d'IA"},
    {"About %d quads, then 1 subdivision level",
     "Environ %d quads, puis 1 niveau de subdivision"},
    {"Add a brush to the shelf",
     "Ajouter un pinceau à l'étagère"},
    {"Ctrl held: the Ctrl brush (Ctrl+click a brush on the bottom shelf sets it). Click to pick a mask brush instead, and Ctrl masks again.",
     "Ctrl maintenu: le pinceau Ctrl (Ctrl+clic sur un pinceau de l'étagère inférieure le définit). "
     "Cliquez pour choisir plutôt un pinceau de masque, et Ctrl masque à nouveau."},
    {"Shift+click: hold Shift to use it instead of Smooth. Ctrl+click: hold Ctrl to use it instead of the mask.",
     "Maj+clic: maintenez Maj pour l'utiliser à la place de Lisser. Ctrl+clic: maintenez Ctrl pour "
     "l'utiliser à la place du masque."},
    {"Add to bottom shelf",
     "Ajouter à l'étagère inférieure"},
    {"All tags",
     "Toutes les étiquettes"},
    {"All visible Parts",
     "Toutes les Pièces visibles"},
    {"Android Chrome says \"This site can't be reached\"\n(ERR_TOO_MANY_RETRIES)? Recent Chrome versions can\nblock every home-network address, even your router.\nUse Firefox on the phone instead and allow it to\nreach local devices when it asks.",
     "Android Chrome indique \"Ce site est inaccessible\"\n(ERR_TOO_MANY_RETRIES)? Les versions "
     "récentes de Chrome\npeuvent bloquer toutes les adresses réseau local, même votre box.\nUtilisez "
     "plutôt Firefox sur le téléphone et autorisez-le\nà accéder aux appareils locaux lorsqu'il le "
     "demande."},
    {"Any local model or script: {input} = image, {output} = .glb/.obj to write. See docs/generators.md.",
     "Tout modèle local ou script: {input} = image, {output} = .glb/.obj à écrire. Voir "
     "docs/generators.md."},
    {"Append another Part first",
     "Ajoutez d'abord une autre Pièce"},
    {"Auto",
     "Auto"},
    {"Back to automatic",
     "Retour à l'automatique"},
    {"Back to the tour",
     "Retour à la visite"},
    {"Background Preview (experimental): a big brush shows under the pen while it's still being worked out.",
     "Aperçu en arrière-plan (expérimental): un gros pinceau s'affiche sous le stylet pendant son calcul."},
    {"Backspace: undo a letter  Enter: first match",
     "Retour arrière: annuler une lettre  Entrée: première correspondance"},
    {"Baked: %s (%.1f s, exports with GLB / USD)",
     "Baké: %s (%.1f s, s'exporte avec GLB / USD)"},
    {"Be the first: sculptforge.app/support.html",
     "Soyez le premier: sculptforge.app/support.html"},
    {"Benchmark results",
     "Résultats du benchmark"},
    {"Big meshes are faster now",
     "Les grands maillages sont désormais plus rapides"},
    {"Block out a base mesh from connected spheres, then Make Mesh to sculpt it.",
     "Ébauchez un maillage de base à partir de sphères connectées, puis Créer le maillage pour le "
     "sculpter."},
    {"Branch from step %zu: %zu step, ending with \"%s\"\nClick to make it the active branch",
     "Branche à partir de l'étape %zu: %zu étape, se terminant par \"%s\"\nCliquez pour en faire la "
     "branche active"},
    {"Branch from step %zu: %zu steps, ending with \"%s\"\nClick to make it the active branch",
     "Branche à partir de l'étape %zu: %zu étapes, se terminant par \"%s\"\nCliquez pour en faire la "
     "branche active"},
    {"Break-up %.2f",
     "Dispersion %.2f"},
    {"Bridge folder: %s",
     "Dossier de passerelle: %s"},
    {"Brush Lab",
     "Labo de pinceaux"},
    {"Brush is a free, open-source Gaussian splat trainer (Apache-2.0) that runs on your graphics card - NVIDIA, AMD, Intel or Apple, no CUDA needed. SculptForge runs it as a separate program.",
     "Brush est un outil d'entraînement de Gaussian splat libre et open source (Apache-2.0) qui "
     "fonctionne sur votre carte graphique - NVIDIA, AMD, Intel ou Apple, sans nécessiter CUDA. "
     "SculptForge l'exécute en tant que programme séparé."},
    {"Brushes",
     "Pinceaux"},
    {"Brushes are data only (no code), shared under CC0. Installed brushes join your library.",
     "Les pinceaux ne contiennent que des données (aucun code), partagées sous licence CC0. Les "
     "pinceaux installés rejoignent votre bibliothèque."},
    {"Builds a whole model from the description with a generative 3D model, then makes it sculptable.",
     "Génère un modèle complet à partir de la description avec un modèle 3D génératif, puis le rend "
     "sculptable."},
    {"Builds the whole model - limbs, face, back - from one picture with a reconstruction model, then makes it sculptable. Characters on a transparent background work best.",
     "Génère le modèle complet - membres, visage, dos - à partir d'une seule image avec un modèle de "
     "reconstruction, puis le rend sculptable. Les personnages sur fond transparent donnent les "
     "meilleurs résultats."},
    {"Built with SDL 3 (zlib), Dear ImGui (MIT), GLM (MIT), stb (MIT/public domain), ufbx (MIT/public domain), xatlas (MIT), MikkTSpace (zlib), tinyexr (BSD-3-Clause), TweetNaCl (public domain), the Lucide icons (ISC), the Inter, JetBrains Mono and Noto Sans CJK typefaces (SIL OFL 1.1) and the MIT-licensed colours of the Forge Terminal look's schemes. Starter meshes: MakeHuman (CC0). Face template: ICT-FaceKit (MIT). Environments: Poly Haven (CC0). Quad Remesh follows Instant Meshes (BSD-3-Clause). The phone link uses QR Code generator (MIT), libdatachannel and libjuice (MPL-2.0), usrsctp (BSD-3-Clause) and Mbed TLS (Apache-2.0). Plugins run in Wasmtime (Apache-2.0 with LLVM exception) and scripts in CPython (PSF). Uses libcurl (curl license) where available.",
     "Conçu avec SDL 3 (zlib), Dear ImGui (MIT), GLM (MIT), stb (MIT/domaine public), ufbx "
     "(MIT/domaine public), xatlas (MIT), MikkTSpace (zlib), tinyexr (BSD-3-Clause), TweetNaCl "
     "(domaine public), les icônes Lucide (ISC), les polices Inter, JetBrains Mono et Noto Sans CJK "
     "(SIL OFL 1.1) et les couleurs sous licence MIT des thèmes Forge Terminal. Maillages de base: "
     "MakeHuman (CC0). Modèle de visage: ICT-FaceKit (MIT). Environnements: Poly Haven (CC0). Quad "
     "Remesh suit Instant Meshes (BSD-3-Clause). La liaison téléphone utilise QR Code generator "
     "(MIT), libdatachannel et libjuice (MPL-2.0), usrsctp (BSD-3-Clause) et Mbed TLS (Apache-2.0). "
     "Les greffons fonctionnent dans Wasmtime (Apache-2.0 avec exception LLVM) et les scripts dans "
     "CPython (PSF). Utilise libcurl (licence curl) si disponible."},
    {"Bust, full body, hand, foot, ear, eye, stylised and creature heads, torso and bevelled primitives: Library > Tool > Starter meshes.",
     "Buste, corps entier, main, pied, oreille, oeil, têtes stylisées et de créatures, torse et "
     "primitives biseautées: Bibliothèque > Outil > Maillages de base."},
    {"C over the model picks its colour",
     "C sur le modèle sélectionne sa couleur"},
    {"C over the model picks its material",
     "C sur le modèle sélectionne son matériau"},
    {"COLMAP (BSD licence) works out where each photo was taken, which training needs. SculptForge runs it as a separate program.",
     "COLMAP (licence BSD) détermine l'endroit où chaque photo a été prise, ce qui est nécessaire "
     "pour l'entraînement. SculptForge l'exécute en tant que programme séparé."},
    {"Can't reach the brush gallery: %s",
     "Impossible de joindre la galerie de pinceaux: %s"},
    {"Capture again",
     "Capturer à nouveau"},
    {"Captures/%s",
     "Captures/%s"},
    {"Centre and scale to the sculpt",
     "Centrer et mettre à l'échelle sur la sculpture"},
    {"Check that the gallery folder exists and has an index.json. Brushes you already installed keep working.",
     "Vérifiez que le dossier de la galerie existe et contient un index.json. Les pinceaux déjà "
     "installés continuent de fonctionner."},
    {"Check your internet connection and try again. Brushes you already installed keep working.",
     "Vérifiez votre connexion Internet et réessayez. Les pinceaux déjà installés continuent de "
     "fonctionner."},
    {"Clay at 25, 60 and 120 px, Move, Smooth, a 240 px brush, then an orbit: the scene the website's table uses (same as sculptforge --benchmark %s)",
     "Clay à 25, 60 et 120 px, Move, Smooth, un pinceau de 240 px, puis une orbite: la scène utilisée "
     "par le tableau du site web (identique à sculptforge --benchmark %s)"},
    {"Clean floaters",
     "Nettoyer les éléments flottants"},
    {"Clear Base",
     "Effacer la base"},
    {"Clear chat",
     "Effacer la discussion"},
    {"Clear layer",
     "Effacer le calque"},
    {"Click %s.",
     "Cliquez sur %s."},
    {"Click a level to inspect it in the viewport.",
     "Cliquez sur un niveau pour l'inspecter dans la vue."},
    {"ComfyUI - your server",
     "ComfyUI - votre serveur"},
    {"Coming from:",
     "Provient de:"},
    {"Community gallery (or a URL / folder for a studio mirror)",
     "Galerie communautaire (ou une URL / dossier pour un miroir de studio)"},
    {"Connected (%s), no face for %.0f s",
     "Connecté (%s), aucun visage depuis %.0f s"},
    {"Connected - %d model installed",
     "Connecté - %d modèle installé"},
    {"Connected - %d models installed",
     "Connecté - %d modèles installés"},
    {"Contrast %.2f",
     "Contraste %.2f"},
    {"Copy brush code",
     "Copier le code du pinceau"},
    {"Copyright (C) 2026 The SculptForge contributors. This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License, version 3 or later. It comes with ABSOLUTELY NO WARRANTY.",
     "Copyright (C) 2026 Les contributeurs de SculptForge. Ce programme est un logiciel libre: vous "
     "pouvez le redistribuer et/ou le modifier selon les termes de la Licence Publique Générale GNU, "
     "version 3 ou ultérieure. Il est distribué SANS AUCUNE GARANTIE."},
    {"Create",
     "Créer"},
    {"Custom bridge folder (optional)",
     "Dossier de passerelle personnalisé (facultatif)"},
    {"Delete '%s' from your brush library?",
     "Supprimer '%s' de votre bibliothèque de pinceaux?"},
    {"Delete Sphere",
     "Supprimer la sphère"},
    {"Describe a brush the way you'd describe it to another sculptor.",
     "Décrivez un pinceau comme vous le décririez à un autre sculpteur."},
    {"Describe one object: \"a stylised dragon head with curled horns\", \"a cartoon fox sitting\".",
     "Décrivez un objet: \"une tête de dragon stylisée avec des cornes recourbées\", \"un renard de "
     "dessin animé assis\"."},
    {"Detected %s, %s -> %s",
     "Détecté %s, %s -> %s"},
    {"DirectX (Y-)",
     "DirectX (Y-)"},
    {"Displacement: mid-grey = 0, white = +%.4g",
     "Déplacement: gris moyen = 0, blanc = +%.4g"},
    {"Downloading...",
     "Téléchargement..."},
    {"Draft brushes: always",
     "Pinceaux brouillon: toujours"},
    {"Draft brushes: automatic",
     "Pinceaux brouillon: automatique"},
    {"Draft brushes: never",
     "Pinceaux brouillon: jamais"},
    {"Drag the dots to move the landmarks (the other side follows). The lines are the loops Quad Remesh will follow.",
     "Faites glisser les points pour déplacer les repères (l'autre côté suit). Les lignes sont les "
     "boucles que Quad Remesh suivra."},
    {"Drop on a shelf to add",
     "Déposez sur une étagère pour ajouter"},
    {"Drop on a shelf to move, elsewhere to remove",
     "Déposez sur une étagère pour déplacer, ailleurs pour supprimer"},
    {"Effort",
     "Effort"},
    {"Either way: Preferences > Interface > Look changes it later.",
     "Dans les deux cas: Préférences > Interface > Apparence le modifiera plus tard."},
    {"Exchange folder: %s",
     "Dossier d'échange: %s"},
    {"Export Bridge file...",
     "Exporter le fichier Bridge..."},
    {"Faces down",
     "Fait face vers le bas"},
    {"Faces the camera",
     "Face caméra"},
    {"Faces up",
     "Fait face vers le haut"},
    {"Fit",
     "Ajuster"},
    {"Flip",
     "Inverser"},
    {"A file with this name is already there: Replace writes over it.",
     "Un fichier portant ce nom existe déjà : Remplacer l'écrase."},
    {"Folder: %s",
     "Dossier: %s"},
    {"Founding Members",
     "Membres fondateurs"},
    {"Free and open-source digital sculpting.",
     "Sculpture numérique libre et open source."},
    {"From image",
     "Depuis une image"},
    {"From text",
     "Depuis un texte"},
    {"From text, Hunyuan3D 3.1 Rapid runs. Choose a Rodin model to use Rodin for text.",
     "À partir d'un texte, Hunyuan3D 3.1 Rapid s'exécute. Choisissez un modèle Rodin pour utiliser "
     "Rodin pour le texte."},
    {"Full 3D model (AI reconstruction)",
     "Modèle 3D complet (reconstruction par IA)"},
    {"Full guide: Windows, macOS, Linux, LM Studio",
     "Guide complet: Windows, macOS, Linux, LM Studio"},
    {"GLB + blend shapes",
     "GLB + blend shapes"},
    {"GPU memory budget (GB)",
     "Budget mémoire GPU (Go)"},
    {"Gallery",
     "Galerie"},
    {"Gamma %.2f",
     "Gamma %.2f"},
    {"Generate 3D model",
     "Générer le modèle 3D"},
    {"Generate LOD chain",
     "Générer la chaîne de LOD"},
    {"Generate the shapes first.",
     "Générez d'abord les formes."},
    {"Get a key at fal.ai/dashboard/keys",
     "Obtenez une clé sur fal.ai/dashboard/keys"},
    {"Get a key at meshy.ai (API settings)",
     "Obtenez une clé sur meshy.ai (API settings)"},
    {"Getting to know this computer",
     "Découverte de cet ordinateur"},
    {"Got it",
     "Compris"},
    {"HF token",
     "Jeton HF"},
    {"Height",
     "Hauteur"},
    {"Height %.2f",
     "Hauteur %.2f"},
    {"Height alpha",
     "Alpha de hauteur"},
    {"Hide layer",
     "Masquer le calque"},
    {"Hold Alt for the scripting parameters.",
     "Maintenez Alt pour les paramètres de script."},
    {"Hold Ctrl over any control to see what it does. The User Guide (Shift+F1) explains every tool, and the quick tour shows what is where.",
     "Maintenez Ctrl sur n'importe quel contrôle pour voir ce qu'il fait. Le Guide de l'utilisateur "
     "(Shift+F1) explique chaque outil, et la visite rapide montre où se trouve chaque élément."},
    {"How to share results",
     "Comment partager les résultats"},
    {"Hugging Face - free models",
     "Hugging Face - modèles gratuits"},
    {"Hunyuan3D 2 (Tencent) - free",
     "Hunyuan3D 2 (Tencent) - gratuit"},
    {"Hunyuan3D 2 mini Turbo (Tencent) - free, fastest",
     "Hunyuan3D 2 mini Turbo (Tencent) - gratuit, le plus rapide"},
    {"Hunyuan3D 2.1 (Tencent) - free, no token",
     "Hunyuan3D 2.1 (Tencent) - gratuit, sans jeton"},
    {"Hunyuan3D 3.1 Rapid (Tencent) - fast",
     "Hunyuan3D 3.1 Rapid (Tencent) - rapide"},
    {"Hunyuan3D licence",
     "Licence Hunyuan3D"},
    {"Hunyuan3D models are under the Tencent Hunyuan Community License, which doesn't cover use in the EU, UK or South Korea. There, choose TRELLIS.2 (free token) or another model.",
     "Les modèles Hunyuan3D sont sous licence Tencent Hunyuan Community License, qui ne couvre pas "
     "l'utilisation dans l'UE, au Royaume-Uni ou en Corée du Sud. Dans ces régions, choisissez "
     "TRELLIS.2 (jeton gratuit) ou un autre modèle."},
    {"Import Bridge file...",
     "Importer le fichier Bridge..."},
    {"Imports (or updates) the asset in the open Unreal Editor.\nNeeds the Python Editor Script Plugin and Project Settings > Python > Enable Remote Execution.",
     "Importe (ou met à jour) l'asset dans Unreal Editor ouvert.\nNécessite le Python Editor Script "
     "Plugin et Réglages du projet > Python > Enable Remote Execution."},
    {"In ComfyUI use Workflow > Export (API). The Load Image node (title it sf_image) gets the picture; the first mesh it saves is imported. See docs/comfyui.md.",
     "Dans ComfyUI, utilisez Workflow > Export (API). Le noeud Load Image (nommez-le sf_image) reçoit "
     "l'image; le premier maillage qu'il enregistre est importé. Consultez docs/comfyui.md."},
    {"In ComfyUI use Workflow > Export (API). The node titled sf_prompt gets the description; the first mesh it saves is imported. See docs/comfyui.md.",
     "Dans ComfyUI, utilisez Workflow > Export (API). Le noeud intitulé sf_prompt reçoit la "
     "description; le premier maillage qu'il enregistre est importé. Consultez docs/comfyui.md."},
    {"In Unreal: Project Settings > Plugins > Python > Advanced:\nMulticast Time-To-Live = 1, Multicast Bind Address = 0.0.0.0",
     "Dans Unreal: Réglages du projet > Plugins > Python > Advanced:\nMulticast Time-To-Live = 1, "
     "Multicast Bind Address = 0.0.0.0"},
    {"In high %.2f",
     "Entrée haute %.2f"},
    {"In low %.2f",
     "Entrée basse %.2f"},
    {"Inflates the outline into a rounded blob - good for simple shapes, not characters.",
     "Gonfle le contour en une masse arrondie - idéal pour les formes simples, pas pour les personnages."},
    {"Insert a copy of another Part into the active one",
     "Insérer une copie d'une autre Pièce dans la pièce active"},
    {"Install .sfbrush...",
     "Installer .sfbrush..."},
    {"Install a brush someone shared: a brush code (sfbrush1:...) or .sfbrush text on the clipboard (Ctrl+V in the viewport)",
     "Installez un pinceau partagé: un code de pinceau (sfbrush1:...) ou du texte .sfbrush dans le "
     "presse-papiers (Ctrl+V dans la vue)"},
    {"Its .sfbrush file is removed. Copy its brush code first if you might want it back.",
     "Son fichier .sfbrush est supprimé. Copiez d'abord son code de pinceau si vous souhaitez le "
     "récupérer."},
    {"Keep my layout",
     "Conserver ma disposition"},
    {"KelvinGrab moves like Move with elastic, volume-keeping falloff. KelvinTwist and KelvinScale act where you press: drag right to turn clockwise or swell, left to turn back or pinch. KelvinSnake pulls tapering horns. Detail Clone stamps the VDM brush's map along the stroke: capture one from the model with Capture from view.",
     "KelvinGrab se déplace comme Move avec une atténuation élastique préservant le volume. "
     "KelvinTwist et KelvinScale agissent là où vous appuyez: faites glisser vers la droite pour "
     "tourner dans le sens horaire ou gonfler, vers la gauche pour revenir en arrière ou pincer. "
     "KelvinSnake étire des cornes effilées. Detail Clone applique la texture du pinceau VDM le long "
     "du trait: capturez-en une depuis le modèle avec Capture from view."},
    {"LOD chain (GLB per level)",
     "Chaîne de LOD (GLB par niveau)"},
    {"LODs",
     "LOD"},
    {"Laptop / Budget",
     "Portable / Économique"},
    {"Learns from frames while the view moves.",
     "Apprend à partir des images lorsque la vue se déplace."},
    {"Legacy",
     "Hérité"},
    {"Level %.2f",
     "Niveau %.2f"},
    {"Light areas rise: logos, coins, emblems, height maps, texture photos.",
     "Les zones claires s'élèvent: logos, pièces de monnaie, emblèmes, cartes de hauteur, photos de "
     "textures."},
    {"Linux: allow port %d (TCP and UDP) through the\nfirewall, e.g. sudo ufw allow from\n<your network>/24 to any port %d",
     "Linux: autorisez le port %d (TCP et UDP) dans le\npare-feu, par ex. sudo ufw allow from\n<your "
     "network>/24 to any port %d"},
    {"Lit Spheres (no folder)",
     "Lit Spheres (aucun dossier)"},
    {"Live over %s, %.0f fps",
     "En direct via %s, %.0f ips"},
    {"Load",
     "Charger"},
    {"Loading the brush gallery...",
     "Chargement de la galerie de pinceaux..."},
    {"Lock against painting",
     "Verrouiller contre la peinture"},
    {"Make relief",
     "Créer un relief"},
    {"Manual overrides",
     "Remplacements manuels"},
    {"Mask brushes (Ctrl)",
     "Pinceaux de masque (Ctrl)"},
    {"Mask stroke (Ctrl)",
     "Trait de masque (Ctrl)"},
    {"Material Channels",
     "Canaux de matériau"},
    {"Maybe later",
     "Peut-être plus tard"},
    {"Meshy - paid, your key",
     "Meshy - payant, votre clé"},
    {"Model id",
     "Identifiant du modèle"},
    {"More starter meshes",
     "Plus de maillages de départ"},
    {"The rest of the tool row: it did not fit this window's width.", "Le reste de la barre d'outils : il ne tenait pas dans la largeur de cette fenêtre."},
    {"More",
     "Plus"},
    {"Motion proxy from (M triangles)",
     "Proxy de mouvement à partir de (M triangles)"},
    {"Move to folder",
     "Déplacer vers le dossier"},
    {"My generator command",
     "Ma commande de générateur"},
    {"Name of the new VDM",
     "Nom du nouveau VDM"},
    {"Needs the SculptForge add-on in Blender\n(Help > User Guide > Working with Blender).",
     "Nécessite l'add-on SculptForge dans Blender\n(Aide > Guide de l'utilisateur > Travailler avec "
     "Blender)."},
    {"Needs the SculptForge shelf script in Maya\n(Help > User Guide > Working with Maya).",
     "Nécessite le script d'étagère SculptForge dans Maya\n(Aide > Guide de l'utilisateur > "
     "Travailler avec Maya)."},
    {"Neutral grey panels with one orange accent, and the SculptForge layout: menus by task, a status bar and a one-row tool shelf. Your layout stays as it is unless you try it.",
     "Panneaux gris neutres avec un accent orange, et la disposition SculptForge: menus par tâche, "
     "une barre d'état et une étagère d'outils sur une ligne. Votre disposition reste inchangée à "
     "moins que vous ne l'essayiez."},
    {"New folder...",
     "Nouveau dossier..."},
    {"New from Starter Mesh",
     "Nouveau à partir d'un maillage de départ"},
    {"New to SculptForge? A quick tour",
     "Nouveau sur SculptForge? Une visite rapide"},
    {"New to SculptForge? A two-minute tour shows where everything is.",
     "Nouveau sur SculptForge? Une visite de deux minutes vous montre où tout se trouve."},
    {"Next",
     "Suivant"},
    {"No UVs: Auto UV makes them",
     "Aucun UV: Auto UV les crée"},
    {"This graphics chip cannot show the texture on a model this dense. Painting still goes into the texture (see it in the UV view or export it); lower the triangle count to see it on the model.",
     "Cette puce graphique ne peut pas afficher la texture sur un modèle aussi dense. La peinture "
     "s'applique toujours à la texture (visualisez-la dans la vue UV ou exportez-la); réduisez le "
     "nombre de triangles pour la voir sur le modèle."},
    {"This graphics chip rejected drawing the texture on the model. Painting still goes into the texture (see it in the UV view or export it). Help > Copy log to clipboard shows what failed.",
     "Cette puce graphique a refusé de dessiner la texture sur le modèle. La peinture s'applique "
     "toujours à la texture (visualisez-la dans la vue UV ou exportez-la). Aide > Copier le journal "
     "dans le presse-papiers indique ce qui a échoué."},
    {"No UVs: Tool > Texture Image > Auto UV",
     "Aucun UV: Outil > Image de texture > Auto UV"},
    {"No alpha matches \"%s\"",
     "Aucun alpha ne correspond à \"%s\""},
    {"No alpha",
     "Sans alpha"},
    {"Round (no alpha)",
     "Rond (sans alpha)"},
    {"No brush matches \"%s\"",
     "Aucun pinceau ne correspond à \"%s\""},
    {"No brushes match your search.",
     "Aucun pinceau ne correspond à votre recherche."},
    {"No camera? Open this in the phone's browser:",
     "Pas de caméra? Ouvrez ceci dans le navigateur du téléphone:"},
    {"No default bridge folder on this system;\nBridge files still import and export.",
     "Aucun dossier bridge par défaut sur ce système;\nLes fichiers Bridge s'importent et s'exportent "
     "toujours."},
    {"No face found: Place by hand, or Finish without face loops.",
     "Aucun visage trouvé: placez à la main, ou terminez sans boucles de visage."},
    {"No menus",
     "Aucun menu"},
    {"No parameters.",
     "Aucun paramètre."},
    {"No thanks",
     "Non merci"},
    {"Noise size %.3f",
     "Taille du bruit %.3f"},
    {"Normal view",
     "Vue normale"},
    {"Not enough free memory for %s: it will be skipped. Close other apps first.",
     "Mémoire libre insuffisante pour %s: il sera ignoré. Fermez d'abord les autres applications."},
    {"SculptForge runs on its members",
     "SculptForge fonctionne grâce à ses membres"},
    {"It's free for everyone. If it helps your work, $5 a month keeps new versions coming every few days.",
     "C'est gratuit pour tout le monde. Si cela vous aide dans votre travail, 5 $ par mois permet de "
     "proposer de nouvelles versions tous les quelques jours."},
    {"Not now",
     "Pas maintenant"},
    {"Terms & refunds", "Conditions et remboursements"},
    {"Nothing about memberships for a week.",
     "Rien sur les adhésions pendant une semaine."},
    {"Off (raw mesh)",
     "Désactivé (maillage brut)"},
    {"Off in this run: tests, renders and recordings use fixed settings.",
     "Désactivé pour cette exécution: les tests, les rendus et les enregistrements utilisent des "
     "réglages fixes."},
    {"Off: choose an exchange folder first.",
     "Désactivé: choisissez d'abord un dossier d'échange."},
    {"Offline - showing the gallery from your last visit (%s).",
     "Hors ligne - affichage de la galerie depuis votre dernière visite (%s)."},
    {"Offline and instant, but only a puffy blockout of the outline - not a real reconstruction.",
     "Hors ligne et instantané, mais seulement une ébauche gonflée du contour - pas une vraie "
     "reconstruction."},
    {"Offline blockout (inflate silhouette)",
     "Ébauche hors ligne (gonfler la silhouette)"},
    {"Offline: no outside connections. Updates come only from your studio's channel.",
     "Hors ligne: aucune connexion externe. Les mises à jour proviennent uniquement du canal de votre "
     "studio."},
    {"On a dense scan with micro levels, big brushes now keep up with the pen and the view turns smoothly right after a stroke.",
     "Sur un scan dense avec des micro-niveaux, les gros pinceaux suivent désormais le stylet et la "
     "vue tourne de manière fluide juste après un trait."},
    {"On the phone: %s",
     "Sur le téléphone: %s"},
    {"On the phone: Face capture. The front camera tracks 52 expressions on the phone; only the numbers come here.",
     "Sur le téléphone: Capture faciale. La caméra avant suit 52 expressions sur le téléphone; seuls "
     "les chiffres arrivent ici."},
    {"One line of text to share in chat, email or a forum",
     "Une ligne de texte à partager par message, e-mail ou sur un forum"},
    {"Only brushes in your own library can be deleted",
     "Seuls les pinceaux de votre propre bibliothèque peuvent être supprimés"},
    {"Onto %s (%zu tris, UVs)",
     "Sur %s (%zu tris, UV)"},
    {"Open or drop a .ply capture (Polycam, Luma, Postshot, Scaniverse...) to sculpt against it.",
     "Ouvrez ou déposez une capture .ply (Polycam, Luma, Postshot, Scaniverse...) pour sculpter dessus."},
    {"Open the User Guide",
     "Ouvrir le Guide de l'utilisateur"},
    {"OpenGL (Y+)",
     "OpenGL (Y+)"},
    {"Opens it in SculptForge; the tour waits at the bottom.",
     "L'ouvre dans SculptForge; la visite attend en bas."},
    {"Opens sculptforge.app/support.html in your browser.",
     "Ouvre sculptforge.app/support.html dans votre navigateur."},
    {"Or drop a sketch, concept, logo, photo or height map onto the window.",
     "Ou déposez un croquis, un concept, un logo, une photo ou une carte de hauteur sur la fenêtre."},
    {"Image size", "Taille de l'image"},
    {"Other file (API format)...",
     "Autre fichier (format API)..."},
    {"Output folder (default: last export's)",
     "Dossier de sortie (par défaut: celui du dernier export)"},
    {"Output folder (default: project / library)",
     "Dossier de sortie (par défaut: projet / bibliothèque)"},
    {"Own micro level",
     "Micro-niveau propre"},
    {"Own top subdivision level",
     "Niveau de subdivision propre"},
    {"Page won't open? Use Firefox on the phone: some Chrome versions block home-network addresses.",
     "La page ne s'ouvre pas? Utilisez Firefox sur le téléphone: certaines versions de Chrome "
     "bloquent les adresses du réseau local."},
    {"Pause",
     "Pause"},
    {"Pen detected",
     "Stylet détecté"},
    {"Performance settings",
     "Réglages de performances"},
    {"Phone and computer on the same Wi-Fi. No app to install.",
     "Téléphone et ordinateur sur le même Wi-Fi. Aucune application à installer."},
    {"Pick a look:",
     "Choisissez une apparence:"},
    {"Play",
     "Lecture"},
    {"Preparing the model for the phone...",
     "Préparation du modèle pour le téléphone..."},
    {"Press Esc to stop the run.",
     "Appuyez sur Esc pour arrêter l'exécution."},
    {"Pressure -",
     "Pression -"},
    {"Project page",
     "Page du projet"},
    {"Projects the image onto the model from the current view as surface detail (uses the active layer).",
     "Projette l'image sur le modèle depuis la vue actuelle sous forme de détail de surface (utilise "
     "le calque actif)."},
    {"Proof mode measures how responsive sculpting is on this computer. For each mesh size it builds a sphere with subdivision levels, then plays a scripted pen stroke through the same code your pen goes through (240 samples a second), with a normal and a large brush, and turns the view.",
     "Le mode Proof mesure la réactivité de la sculpture sur cet ordinateur. Pour chaque taille de "
     "maillage, il crée une sphère avec des niveaux de subdivision, puis applique un trait de stylet "
     "scripté via le même code que votre stylet emprunte (240 échantillons par seconde), avec un "
     "pinceau normal et un grand pinceau, et fait pivoter la vue."},
    {"Q W E R: Draw, Move, Scale, Rotate; Shift+W: All",
     "Q W E R: Draw, Move, Scale, Rotate; Shift+W: Tout"},
    {"Quad Remesh (default): clean quads ready for sculpting and subdividing, with one subdivision level holding the detail. Voxel remesh: an even, watertight triangle surface. Off: the model as the service made it.",
     "Quad Remesh (par défaut): des quadrilatères propres prêts pour la sculpture et la subdivision, "
     "avec un niveau de subdivision conservant les détails. Voxel remesh: une surface triangulaire "
     "régulière et étanche. Désactivé: le modèle tel que le service l'a créé."},
    {"Quad Remesh 2",
     "Quad Remesh 2"},
    {"Questions, tips and work in progress: opens the invite in your browser.",
     "Questions, astuces et travaux en cours: ouvre l'invitation dans votre navigateur."},
    {"Quick shapes (offline)",
     "Formes rapides (hors ligne)"},
    {"Radius %.0f px",
     "Rayon %.0f px"},
    {"Receive",
     "Recevoir"},
    {"Received",
     "Reçu"},
    {"Receiving %s (%s)",
     "Réception de %s (%s)"},
    {"Reduction",
     "Réduction"},
    {"Refresh",
     "Actualiser"},
    {"Refresh failed: %s",
     "Échec de l'actualisation: %s"},
    {"Regenerate",
     "Régénérer"},
    {"Result: %s",
     "Résultat: %s"},
    {"Reveal in folder",
     "Afficher dans le dossier"},
    {"Right-click to share, rename or delete",
     "Faites un clic droit pour partager, renommer ou supprimer"},
    {"Rodin 2.5 Fast (Hyper3D) - cheaper",
     "Rodin 2.5 Fast (Hyper3D) - moins cher"},
    {"Root sphere",
     "Sphère racine"},
    {"Run a model on this computer",
     "Modèle sur cet ordinateur"},
    {"Runs a workflow on your own ComfyUI - this computer or a studio GPU server - with whatever models it has (Hunyuan3D, TRELLIS and more). Nothing goes anywhere else.",
     "Exécute un workflow sur votre propre ComfyUI - cet ordinateur ou un serveur GPU de studio - "
     "avec les modèles dont il dispose (Hunyuan3D, TRELLIS et autres). Rien n'est envoyé ailleurs."},
    {"Runs free on Hugging Face's shared GPUs with a small daily allowance. A free token (huggingface.co/settings/tokens, read access) raises it; TRELLIS.2 needs one.",
     "Fonctionne gratuitement sur les GPU partagés de Hugging Face avec un quota quotidien limité. Un "
     "jeton gratuit (huggingface.co/settings/tokens, accès en lecture) permet de l'augmenter; "
     "TRELLIS.2 en nécessite un."},
    {"Runs on Hugging Face's shared GPUs with your account's free daily allowance.",
     "Fonctionne sur les GPU partagés de Hugging Face avec le quota quotidien gratuit de votre compte."},
    {"Same Wi-Fi: not a guest network, not mobile data.",
     "Même Wi-Fi: pas de réseau invité, pas de données mobiles."},
    {"Save .sfbrush...",
     "Enregistrer .sfbrush..."},
    {"Save as .sfbrush...",
     "Enregistrer sous .sfbrush..."},
    {"Save settings",
     "Enregistrer les réglages"},
    {"Save splats...",
     "Enregistrer les splats..."},
    {"Save your brush from Brush Lab, then open a pull request on the gallery.\nOpens %s",
     "Enregistrez votre pinceau depuis Brush Lab, puis ouvrez une pull request sur la galerie.\nOuvre %s"},
    {"Saved in %s/Captures. Only devices on your network can connect, and only while this window is open.",
     "Enregistré dans %s/Captures. Seuls les appareils sur votre réseau peuvent se connecter, et "
     "uniquement pendant que cette fenêtre est ouverte."},
    {"Scan with your phone's camera",
     "Numérisez avec la caméra de votre téléphone"},
    {"Sculpt a stroke to see what it costs.",
     "Sculptez un trait pour voir ce que cela coûte."},
    {"Sculpt expressions & correctives;\nexported as glTF morph targets.",
     "Sculptez les expressions et les correctifs;\nexportés en tant que cibles de morphing glTF."},
    {"Sculpt to splats",
     "Sculpter en splats"},
    {"SculptForge has a new look",
     "SculptForge a une nouvelle apparence"},
    {"Search brushes (scales, skin, stone...)",
     "Rechercher des pinceaux (écailles, peau, pierre...)"},
    {"Selection brushes (Ctrl+Shift)",
     "Pinceaux de sélection (Ctrl+Shift)"},
    {"Selection stroke (Ctrl+Shift)",
     "Trait de sélection (Ctrl+Shift)"},
    {"Send",
     "Envoyer"},
    {"Sending to Unreal...",
     "Envoi vers Unreal..."},
    {"Server",
     "Serveur"},
    {"Several networks? Pick the Wi-Fi one under Network.",
     "Plusieurs réseaux? Choisissez celui en Wi-Fi sous Réseau."},
    {"Share yours",
     "Partagez le vôtre"},
    {"Shift snaps (15 deg, grid, 10%). Alt+drag the gizmo: move it only. Alt+click the model: pivot there.",
     "Shift active l'accrochage (15 deg, grille, 10%). Alt+glisser le gizmo: déplacer uniquement. "
     "Alt+clic sur le modèle: pivoter ici."},
    {"Show layer",
     "Afficher le calque"},
    {"Show only the active Part",
     "Afficher uniquement la Pièce active"},
    {"Show the folder",
     "Afficher le dossier"},
    {"Show the memberships",
     "Afficher les adhésions"},
    {"Membership", "Adhésion"},
    {"SculptForge is free and stays free. Members get a say in what we build, their requests built first, and their name in the credits.",
     "SculptForge est gratuit et le restera. Les membres ont leur mot à dire sur ce que nous "
     "développons, leurs demandes sont traitées en priorité et leur nom apparaît dans les crédits."},
    {"Show the other Parts again",
     "Afficher à nouveau les autres Pièces"},
    {"Sign in with GitHub (the member builds' sign-in): no more cards.",
     "Connectez-vous avec GitHub (la connexion pour les versions membres): plus besoin de carte."},
    {"Silhouette blockout",
     "Ébauche de silhouette"},
    {"Skeletal mesh with %zu morph targets.",
     "Maillage squelettique avec %zu cibles de morphing."},
    {"Skip",
     "Ignorer"},
    {"Softness %.2f",
     "Douceur %.2f"},
    {"Software (safe mode)",
     "Logiciel (mode sans échec)"},
    {"Splat training needs Brush",
     "L'entraînement de splats nécessite Brush"},
    {"Splat training needs COLMAP",
     "L'entraînement de splats nécessite COLMAP"},
    {"Stable Fast 3D (Stability AI) - free, quick and simple",
     "Stable Fast 3D (Stability AI) - gratuit, rapide et simple"},
    {"Stamp from this view",
     "Tamponner depuis cette vue"},
    {"Stamp onto model",
     "Tamponner sur le modèle"},
    {"Stamp with Drag Stamp (drag sets size and turn) or Slide Stamp. Intensity 50 presses the map at its own size; Alt digs it in. A VDM moves points sideways, so it needs a dense mesh: divide first, and stamp at the highest subdivision level.",
     "Tamponnez avec Drag Stamp (glisser définit la taille et la rotation) ou Slide Stamp. "
     "L'intensité 50 applique la texture à sa propre taille; Alt creuse la surface. Un VDM déplace "
     "les points latéralement, il nécessite donc un maillage dense: subdivisez d'abord et tamponnez "
     "au niveau de subdivision le plus élevé."},
    {"Start",
     "Démarrer"},
    {"Static mesh with %d LODs.",
     "Maillage statique avec %d LOD."},
    {"Step %d: %s (%s)\n%u %s, %s%s\nClick or drag to show the model here; right-click to re-tune",
     "Étape %d: %s (%s)\n%u %s, %s%s\nCliquez ou faites glisser pour afficher le modèle ici; clic "
     "droit pour réajuster"},
    {"Stop",
     "Arrêter"},
    {"Stop download",
     "Arrêter le téléchargement"},
    {"Strokes",
     "Traits"},
    {"Subdivision limit (M triangles)",
     "Limite de subdivision (M triangles)"},
    {"Supporters",
     "Soutiens"},
    {"TRELLIS.2 (Microsoft) - detailed, open model",
     "TRELLIS.2 (Microsoft) - modèle ouvert et détaillé"},
    {"TRELLIS.2 (Microsoft, MIT) - Best detail (needs a Hugging Face PRO token)",
     "TRELLIS.2 (Microsoft, MIT) - Meilleur détail (nécessite un jeton Hugging Face PRO)"},
    {"TRELLIS.2 needs a Hugging Face PRO token; without one it stops and asks you to pick another model.",
     "TRELLIS.2 nécessite un jeton Hugging Face PRO ; sans lui, la génération s'arrête et vous demande de choisir un autre modèle."},
    {"Take the tour",
     "Faire la visite"},
    {"Tap View in AR on the phone: the active Part (or the scene) stands on your desk.",
     "Touchez Afficher en RA sur le téléphone: la Pièce active (ou la scène) apparaît sur votre bureau."},
    {"Target: automatic",
     "Cible: automatique"},
    {"Short slides: remeshing, dynamic topology, Parts, posing, texturing and rendering, each with a Show me button.",
     "Courtes diapositives : remaillage, topologie dynamique, Pièces, mise en pose, texturage et rendu, chacune avec un bouton Montrez-moi."},
    {"Test connection",
     "Tester la connexion"},
    {"Text to 3D (AI)",
     "Texte vers 3D (IA)"},
    {"Thank you to everyone who supports SculptForge:",
     "Merci à tous ceux qui soutiennent SculptForge:"},
    {"The %s brush of the same name is used again.",
     "Le pinceau %s du même nom est réutilisé."},
    {"The %s brush stays as it is; the renamed copy goes into your library.",
     "Le pinceau %s reste inchangé; la copie renommée va dans votre bibliothèque."},
    {"The 2.5 GB model needs about 4 GB of free memory and works without a graphics card (10-20 s per brush on a laptop CPU, a few seconds with a GPU).",
     "Le modèle de 2.5 Go nécessite environ 4 Go de mémoire libre et fonctionne sans carte graphique "
     "(10-20 s par pinceau sur un processeur d'ordinateur portable, quelques secondes avec un GPU)."},
    {"The 52 Apple ARKit blend shapes for rigs and live face capture, fitted to this head.",
     "Les 52 blend shapes Apple ARKit pour les rigs et la capture faciale en direct, ajustées à cette "
     "tête."},
    {"The current scene is replaced. Save your work first.",
     "La scène actuelle est remplacée. Enregistrez d'abord votre travail."},
    {"Founding Members are our first %d yearly members: a badge, their name in the credits and their price locked for good.",
     "Les Membres fondateurs sont nos %d premiers membres annuels: un badge, leur nom dans les crédits et leur tarif bloqué pour toujours."},
    {"Founding Members, our first %d yearly members, with our thanks for good:",
     "Les Membres fondateurs, nos %d premiers membres annuels, avec nos remerciements éternels:"},
    {"The gallery is empty.",
     "La galerie est vide."},
    {"The page may be closed or the phone asleep: open it again to carry on.",
     "La page est peut-être fermée ou le téléphone en veille: rouvrez-la pour continuer."},
    {"The phone can't open the page?",
     "Le téléphone n'ouvre pas la page?"},
    {"The phone link couldn't start.",
     "La liaison avec le téléphone n'a pas pu démarrer."},
    {"There is no ready-made %s for this computer. %s",
     "Il n'y a pas de %s prêt à l'emploi pour cet ordinateur. %s"},
    {"Thickness",
     "Épaisseur"},
    {"Third-party notices",
     "Mentions tierces"},
    {"This build has no WebRTC, so the phone's face page can't connect.",
     "Cette version n'intègre pas WebRTC, la page faciale du téléphone ne peut donc pas se connecter."},
    {"This code expires in %.0f s",
     "Ce code expire dans %.0f s"},
    {"This computer isn't on a local network.",
     "Cet ordinateur n'est pas sur un réseau local."},
    {"This stays in the Model tooltip.",
     "Ceci reste dans l'infobulle du modèle."},
    {"Threads (next start)",
     "Threads (au prochain démarrage)"},
    {"Tier: automatic",
     "Niveau: automatique"},
    {"Tools",
     "Outils"},
    {"Train from capture",
     "Entraîner à partir d'une capture"},
    {"Trainer: Brush is not installed yet (it is offered when you start).",
     "Entraîneur: Brush n'est pas encore installé (il est proposé au démarrage)."},
    {"Training - progress is over the viewport",
     "Entraînement - la progression s'affiche sur la vue"},
    {"Training splat - %s",
     "Entraînement du splat - %s"},
    {"Try an idea below, or ask for changes to the selected brush, like \"sharper\" or \"less buildup\".",
     "Essayez une idée ci-dessous, ou demandez des modifications pour le pinceau sélectionné, comme "
     "\"plus net\" ou \"moins d'accumulation\"."},
    {"Try it",
     "Essayer"},
    {"Open %s", "Ouvrir %s"},
    {"Turn 90",
     "Tourner de 90"},
    {"Turn off VPNs on the phone and the computer.",
     "Désactivez les VPN sur le téléphone et l'ordinateur."},
    {"Turn upside down (most captures are)",
     "Retourner à l'envers (la plupart des captures le sont)"},
    {"Two settings in Preferences > Performance help most on big meshes:",
     "Deux réglages dans Préférences > Performance aident le plus sur les grands maillages:"},
    {"Type a letter to narrow the brushes, then press its orange key",
     "Tapez une lettre pour filtrer les pinceaux, puis appuyez sur sa touche orange"},
    {"Type help and press Enter to list the commands.",
     "Tapez help et appuyez sur Enter pour lister les commandes."},
    {"UVs, no texture yet",
     "UVs, pas encore de texture"},
    {"Unlock (allow painting)",
     "Déverrouiller (autoriser la peinture)"},
    {"Uploads per frame (MB)",
     "Téléversements par image (MB)"},
    {"Use",
     "Utiliser"},
    {"Using FAL_KEY from the environment.",
     "Utilisation de FAL_KEY depuis l'environnement."},
    {"Using MESHY_API_KEY from the environment.",
     "Utilisation de MESHY_API_KEY depuis l'environnement."},
    {"Value %.2f",
     "Valeur %.2f"},
    {"View budget (M triangles)",
     "Budget de vue (M triangles)"},
    {"View in AR",
     "Voir en RA"},
    {"View resolution 75%: draws about half the pixels, for integrated graphics and big screens.",
     "Résolution de vue 75%: dessine environ la moitié des pixels, pour les graphismes intégrés et "
     "les grands écrans."},
    {"Remove flat background",
     "Supprimer l'arrière-plan plat"},
    {"Drops the flat plane a picture's background often becomes (a wall behind or ground under the subject) before the model lands. A relief or coin on its own is kept. Undo brings a removed plane back.",
     "Supprime le plan plat que devient souvent l'arrière-plan d'une image (un mur derrière ou le sol "
     "sous le sujet) avant que le modèle n'atterrisse. Un bas-relief ou une pièce de monnaie isolé(e) "
     "est conservé(e). Annuler rétablit un plan supprimé."},
    {"Voxel remesh",
     "Remaillage voxel"},
    {"Welcome to SculptForge",
     "Bienvenue dans SculptForge"},
    {"Windows: allow SculptForge on private networks\nwhen the firewall asks.",
     "Windows: autorisez SculptForge sur les réseaux privés\nlorsque le pare-feu le demande."},
    {"Workflow",
     "Flux de travail"},
    {"Working...",
     "Traitement en cours..."},
    {"Workstation",
     "Station de travail"},
    {"Your first sculpt: a cute owl head from this sphere, step by step, in about ten minutes.",
     "Votre première sculpture: une jolie tête de chouette à partir de cette sphère, étape par étape, "
     "en une dizaine de minutes."},
    {"and type the code  %.3s %.3s",
     "et tapez le code  %.3s %.3s"},
    {"by %s  -  %s  -  %s",
     "par %s  -  %s  -  %s"},
    {"e.g. bark of an old oak tree",
     "par ex. écorce d'un vieux chêne"},
    {"editable",
     "modifiable"},
    {"face_weights isn't in this build: the model doesn't move yet.",
     "face_weights n'est pas dans cette version: le modèle ne bouge pas encore."},
    {"fal.ai - paid, your key",
     "fal.ai - payant, votre clé"},
    {"help, or a command such as  remesh resolution=200",
     "help, ou une commande telle que  remesh resolution=200"},
    {"high",
     "élevé"},
    {"low",
     "faible"},
    {"medium",
     "moyen"},
    {"macOS: allow incoming connections for SculptForge\n(System Settings > Network > Firewall).",
     "macOS: autorisez les connexions entrantes pour SculptForge\n(Réglages Système > Réseau > Pare-feu)."},
    {"not found (photos without positions need it)",
     "introuvable (les photos sans position en ont besoin)"},
    {"not found (videos need it)",
     "introuvable (les vidéos en ont besoin)"},
    {"not installed",
     "non installé"},
    {"off",
     "désactivé"},
    {"opacity %.2f",
     "opacité %.2f"},
    {"weight %.2f",
     "poids %.2f"},
    {"x%.2f / level",
     "x%.2f / niveau"},
    {"triangles",
     "triangles"},
    {"vertices",
     "sommets"},
    {"Studio mode",
     "Mode Studio"},
    {"Studio build for %s",
     "Version Studio pour %s"},
    // Brush sets (#143)
    {"Brush set", "Jeu de pinceaux"},
    {"Delete brush set", "Supprimer le jeu de pinceaux"},
    {"Delete this brush set. The brushes and the shelf stay as they are.", "Supprimez ce jeu de pinceaux. Les pinceaux et l'étagère restent tels quels."},
    {"Keep the bottom shelf's brushes and their keys as a named set (Wood, Metal, Stone...). Switch between sets in one step from the Brush palette's Brush set menu, the bottom shelf's right-click menu or here.", "Conservez les pinceaux de l'étagère inférieure et leurs touches sous forme de jeu nommé (Wood, "
     "Metal, Stone...). Passez d'un jeu à l'autre en une seule étape depuis le menu Jeu de pinceaux "
     "de la palette Pinceau, le menu clic droit de l'étagère inférieure ou ici."},
    {"Name, e.g. Wood, Metal or Stone", "Nom, par ex. Wood, Metal ou Stone"},
    {"Named bottom shelves with their keys (Wood, Metal, Stone...): pick one to swap the shelf's brushes and their keys in one step. Save keeps the shelf as it is now, with its keys, as a set. Sets live in your brush library; F3 finds them too.", "Étagères inférieures nommées avec leurs touches (Wood, Metal, Stone...): choisissez-en une pour "
     "remplacer les pinceaux de l'étagère et leurs touches en une seule étape. Enregistrer conserve "
     "l'étagère telle quelle, avec ses touches, sous forme de jeu. Les jeux résident dans votre "
     "bibliothèque de pinceaux; F3 les trouve aussi."},
    {"No brush sets yet", "Aucun jeu de pinceaux pour l'instant"},
    {"Only the set goes: the brushes and the shelf stay as they are.", "Seul le jeu est supprimé: les pinceaux et l'étagère restent tels quels."},
    {"Save Shelf as Brush Set", "Enregistrer l'étagère comme jeu de pinceaux"},
    {"none yet", "aucun pour l'instant"},
    {"this shelf (not saved)", "cette étagère (non enregistrée)"},
    {"%d brush", "%d pinceau"},
    {"%d brushes", "%d pinceaux"},
    {"Save Brush Set", "Enregistrer le jeu de pinceaux"},
    {"Delete Brush Set?", "Supprimer le jeu de pinceaux?"},
    {"The bottom shelf's %d brushes, in order, and their keys. Switching to the set later puts both back.", "Les %d pinceaux de l'étagère inférieure, dans l'ordre, et leurs touches. Basculer vers ce jeu "
     "plus tard rétablit les deux."},
    {"Replaces the set %s.", "Remplace le jeu %s."},
    {"Delete the brush set %s?", "Supprimer le jeu de pinceaux %s?"},
    {"Switch the bottom shelf to this set's brushes and give them the set's keys.", "Basculer l'étagère inférieure vers les pinceaux de ce jeu et leur attribuer les touches du jeu."},
    {"%d key", "%d touche"},
    {"%d keys", "%d touches"},
    {"Brush set: %s (%s, %s)", "Jeu de pinceaux: %s (%s, %s)"},
    {"Brush set saved: %s (%s, %s)", "Jeu de pinceaux enregistré: %s (%s, %s)"},
    {"Brush set updated: %s (%s, %s)", "Jeu de pinceaux mis à jour: %s (%s, %s)"},
    {"Brush set deleted: %s (the shelf stays as it is)", "Jeu de pinceaux supprimé: %s (l'étagère reste telle quelle)"},
    {"No brush set called %s", "Aucun jeu de pinceaux nommé %s"},
    {"No brush sets yet: Save Shelf as Brush Set makes one", "Aucun jeu de pinceaux pour l'instant: Enregistrer l'étagère comme jeu de pinceaux en crée un"},
    {"A brush set's name must be 1 to 64 characters", "Le nom d'un jeu de pinceaux doit comporter de 1 à 64 caractères"},
    // --- Alpha > Stencil (#155, StencilOverlay.cpp) ---
    {"Stencil",
     "Pochoir"},
    {"Load Stencil...",
     "Charger un pochoir..."},
    {"Show Stencil",
     "Afficher le pochoir"},
    {"Adjust Stencil",
     "Ajuster le pochoir"},
    {"Use alpha",
     "Utiliser l'alpha"},
    {"Tile",
     "Mosaïque"},
    {"Paint its colours",
     "Peindre ses couleurs"},
    {"Hide while navigating",
     "Masquer pendant la navigation"},
    {"Outside the image",
     "Hors de l'image"},
    {"Block",
     "Bloquer"},
    {"What a stroke does where the Stencil's image isn't. Sculpt: it works as if there were no Stencil. Block: it does nothing (the image's edge is a wall). A tiled image covers the whole view.",
     "Ce que fait un trait là où l'image du pochoir ne se trouve pas. Sculpter: fonctionne comme s'il "
     "n'y avait pas de pochoir. Bloquer: ne fait rien (le bord de l'image forme un mur). Une image en "
     "mosaïque couvre toute la vue."},
    {"Reset placement",
     "Réinitialiser le placement"},
    {"Lay an image over the view and sculpt or paint through it: the sculpt brushes take its brightness (white = full effect), Vertex Paint its colours, only where it covers the model.",
     "Superposez une image sur la vue et sculptez ou peignez à travers elle: les pinceaux de "
     "sculpture utilisent sa luminosité (blanc = plein effet), Peinture de sommets ses couleurs, "
     "uniquement là où elle recouvre le modèle."},
    {"Hidden, the Stencil is off: the brushes work as if it weren't there.",
     "Masqué, le pochoir est désactivé: les pinceaux fonctionnent comme s'il n'était pas là."},
    {"Handles on the Stencil: drag inside it to move it, a corner to scale it, the round handle to turn it (Shift: 15 degree steps). Arrow keys move it, - and = scale it, comma and period turn it (Shift: finely). Enter or Esc goes back to sculpting.",
     "Poignées sur le pochoir: faites glisser à l'intérieur pour le déplacer, un coin pour le mettre "
     "à l'échelle, la poignée ronde pour le faire pivoter (Shift: pas de 15 degrés). Les touches "
     "fléchées le déplacent, - et = le mettent à l'échelle, la virgule et le point le font pivoter "
     "(Shift: avec précision). Enter ou Esc permet de revenir à la sculpture."},
    {"Make the brush's alpha (above, or one from the Library) the Stencil.",
     "Définir l'alpha du pinceau (ci-dessus ou depuis la Bibliothèque) comme pochoir."},
    {"Lay an image over the view, then sculpt or paint through it. Move it and repeat.",
     "Superposez une image sur la vue, puis sculptez ou peignez à travers elle. Déplacez-la et répétez."},
    {"Take the Stencil off the view.",
     "Retirer le pochoir de la vue."},
    {"Use the image's negative: black works, white leaves the surface alone.",
     "Utiliser le négatif de l'image: le noir agit, le blanc laisse la surface intacte."},
    {"Repeat the image across the whole view, for skin, fabric and other patterns.",
     "Répéter l'image sur toute la vue, pour la peau, les tissus et autres motifs."},
    {"Vertex Paint lays the image's own colours. Off, its brightness masks the paint colour instead.",
     "Peinture de sommets applique les couleurs propres de l'image. Désactivé, sa luminosité masque "
     "la couleur de peinture à la place."},
    {"Fade the Stencil while the view turns, moves or zooms, so you can see the model under it.",
     "Estomper le pochoir lorsque la vue pivote, se déplace ou zoome, afin de voir le modèle dessous."},
    {"How strongly the Stencil shows. The brushes always take all of it.",
     "Intensité d'affichage du pochoir. Les pinceaux l'utilisent toujours entièrement."},
    {"The Stencil's height, in percent of the view's height.",
     "Hauteur du pochoir, en pourcentage de la hauteur de la vue."},
    {"Turn the Stencil, in degrees counter-clockwise; Ctrl+click to type.",
     "Faites pivoter le pochoir, en degrés dans le sens inverse des aiguilles d'une montre; Ctrl+clic "
     "pour saisir."},
    {"Centre the Stencil again, upright, 80% of the view's height.",
     "Recentrer le pochoir, verticalement, à 80% de la hauteur de la vue."},
    // --- Maya Live and the Live link (PanelMaya.cpp, Shell.cpp) ---
    {"Keep Maya in step as you sculpt: after each stroke (once you pause for 300 ms), the Parts it changed go to the exchange folder by themselves, and what Maya sends loads by itself. Still files only: no network. Turn on Live on Maya's SculptForge shelf too.",
     "Gardez Maya synchronisé pendant la sculpture: après chaque trait (après une pause de 300 ms), "
     "les Pièces modifiées sont envoyées automatiquement vers le dossier d'échange, et ce que Maya "
     "envoie se charge automatiquement. Fichiers fixes uniquement: aucun réseau. Activez également "
     "Live sur l'étagère SculptForge de Maya."},
    {"Live link",
     "Live link"},
    {"Maya follows your strokes as you draw them, over a connection on this computer (the shelf's Link button). Asks first, every time; off again at every start.",
     "Maya suit vos traits au fur et à mesure que vous les tracez, via une connexion sur cet "
     "ordinateur (le bouton Link de l'étagère). Demande confirmation d'abord, à chaque fois; "
     "désactivé à chaque démarrage."},
    {"Live link: connected to %s",
     "Live link: connecté à %s"},
    {"Live link on: waiting for Maya",
     "Live link activé: en attente de Maya"},
    {"Pairing code: %s",
     "Code de jumelage: %s"},
    {"Copy pairing code",
     "Copier le code de jumelage"},
    {"Turn the Live link off",
     "Désactiver le Live link"},
    {"Turn on the Maya Live link?",
     "Activer le Live link Maya?"},
    {"The Live link lets the SculptForge shelf in Maya follow your strokes as you sculpt.",
     "Le Live link permet à l'étagère SculptForge dans Maya de suivre vos traits pendant que vous "
     "sculptez."},
    {"It opens a connection on this computer.",
     "Il ouvre une connexion sur cet ordinateur."},
    {"Anything running on this computer that knows the pairing code could send meshes into SculptForge. It carries meshes only: never commands, files or scripts. Other computers and web pages can't reach it.",
     "Tout ce qui s'exécute sur cet ordinateur et connaît le code de jumelage pourrait envoyer des "
     "maillages dans SculptForge. Il transmet uniquement des maillages: jamais de commandes, de "
     "fichiers ou de scripts. Les autres ordinateurs et pages web ne peuvent pas y accéder."},
    {"Turn it off when you're not using it: click \"Live link on\" in the top bar. It is off again every time SculptForge starts.",
     "Désactivez-le lorsque vous ne l'utilisez pas: cliquez sur \"Live link activé\" dans la barre "
     "supérieure. Il est à nouveau désactivé à chaque démarrage de SculptForge."},
    {"Turn on",
     "Activer"},
    {"Live link on",
     "Live link activé"},
    {"Click to turn the Maya Live link off.",
     "Cliquez pour désactiver le Live link Maya."},
    {"Top bar",
     "Barre supérieure"},
    {"Status bar",
     "Barre d'état"},
    {"%s: flat shading. Click: as the scene", "%s: ombrage plat. Clic: comme la scène"},
    {"%s: shading as the scene (%s). Click: Smooth", "%s: ombrage comme la scène (%s). Clic: Lissé"},
    {"%s: smooth shading. Click: Flat", "%s: ombrage lissé. Clic: Plat"},
    {"Delete Masked", "Supprimer sous masque"},
    {"Delete masked", "Supprimer sous masque"},
    {"Delete the masked triangles (average mask above 50%); undo brings them back", "Supprimer les triangles sous masque (masque moyen supérieur à 50%); Annuler les rétablit"},
    {"Delete the masked triangles (the average mask of their corners above 50%) of the active Part. Ctrl+Z brings them back.", "Supprimer les triangles sous masque (masque moyen de leurs coins supérieur à 50%) de la Pièce "
     "active. Ctrl+Z les rétablit."},
    {"Move the hidden triangles of the active Part into a new Part just below it, shown. One undo step.", "Déplacer les triangles masqués de la Pièce active dans une nouvelle Pièce juste en dessous, "
     "affichée. Une étape d'annulation."},
    {"Move the masked triangles (the average mask of their corners above 50%) into a new, unmasked Part just below. One undo step.", "Déplacer les triangles sous masque (masque moyen de leurs coins supérieur à 50%) dans une "
     "nouvelle Pièce sans masque juste en dessous. Une étape d'annulation."},
    {"Move the triangles that are not masked into a new Part just below; the masked ones stay. One undo step.", "Déplacer les triangles sans masque dans une nouvelle Pièce juste en dessous; ceux sous masque "
     "restent. Une étape d'annulation."},
    {"Split Hidden", "Séparer masqué"},
    {"Split Masked", "Séparer sous masque"},
    {"Split Unmasked", "Séparer sans masque"},
    {"flat", "plat"},
    {"smooth", "lissé"},
    {"Hidden", "Masqué"},
    {"Masked", "Par masque"},
    {"Unmasked", "Sans masq."},
    {"Split hidden: the hidden triangles become a new Part", "Séparer masqué: les triangles masqués deviennent une nouvelle Pièce"},
    {"Split masked: the masked triangles (average mask above 50%) become a new Part", "Séparer sous masque: les triangles sous masque (masque moyen supérieur à 50%) deviennent une "
     "nouvelle Pièce"},
    {"Split unmasked: the unmasked triangles become a new Part; the masked ones stay", "Séparer sans masque: les triangles sans masque deviennent une nouvelle Pièce; ceux sous masque "
     "restent"},
    {"Keep original", "Conserver l'original"},
    {"%s: Boolean %s. Click to change", "%s: Booléen %s. Cliquez pour modifier"},
    {"%s: no Boolean. Click to add, subtract or intersect it", "%s: aucun booléen. Cliquez pour l'ajouter, le soustraire ou l'intersecter"},
    {"Boolean", "Booléen"},
    {"Can't preview", "Aperçu impossible"},
    {"Combine the %d Parts with a Boolean into a new Part, in list order. They stay as they are, hidden. One undo step", "Combiner les %d Pièces avec un booléen dans une nouvelle Pièce, dans l'ordre de la liste. Elles "
     "restent telles quelles, masquées. Une étape d'annulation"},
    {"Combine the shown Parts with a Boolean (Add, Subtract or Intersect, set in the Parts list) into a new Part, in list order. They stay as they are, hidden. One undo step.", "Combiner les Pièces affichées avec un booléen (Ajouter, Soustraire ou Intersecter, défini dans "
     "la liste des Pièces) dans une nouvelle Pièce, dans l'ordre de la liste. Elles restent telles "
     "quelles, masquées. Une étape d'annulation."},
    {"Each source keeps its face groups. Off: one face group per source", "Chaque source conserve ses groupes de faces. Désactivé: un groupe de faces par source"},
    {"Exact, %d ms", "Exact, %d ms"},
    {"Give two or more shown Parts a Boolean (the mark in each row: Add, Subtract or Intersect) to combine them, in list order", "Attribuez un booléen à deux Pièces affichées ou plus (la marque dans chaque rangée: Ajouter, "
     "Soustraire ou Intersecter) pour les combiner, dans l'ordre de la liste"},
    {"Keep face groups", "Conserver les groupes de faces"},
    {"Make Boolean Mesh", "Créer le maillage booléen"},
    {"Cutter", "Forme de découpe"},
    {"Add cutter...", "Ajouter une forme de découpe..."},
    {"Pick a cutter, then click or drag on the model: it is added as a Part set to Subtract, standing on the surface", "Choisissez une forme de découpe, puis cliquez ou glissez sur le modèle : elle est ajoutée comme Pièce réglée sur Soustraire, posée sur la surface"},
    {"Your cutters", "Vos formes de découpe"},
    {"Save active Part as cutter...", "Enregistrer la Pièce active comme forme de découpe..."},
    {"Keep the active Part as a cutter in the Library's Cutters folder, to place again at any size. Its middle goes on the surface point", "Conserve la Pièce active comme forme de découpe dans le dossier Formes de découpe de la Bibliothèque, pour la replacer à n'importe quelle taille. Son centre se place sur le point de la surface"},
    {"Save as cutter", "Enregistrer comme forme de découpe"},
    {"Cutter size", "Taille de la forme de découpe"},
    {"Cutter size: auto", "Taille de la forme de découpe : auto"},
    {"Cutter depth", "Profondeur de la forme de découpe"},
    {"Cutter depth: auto", "Profondeur de la forme de découpe : auto"},
    {"The cutter's width (a round one's diameter) for a click. Auto: 6% of the scene. A drag on the model sets it by its length. Ctrl+click to type; 0 is auto", "Largeur de la forme de découpe (diamètre si ronde) lors d'un clic. Auto : 6% de la scène. Un glisser sur le modèle la définit selon sa longueur. Ctrl+click pour saisir ; 0 pour auto"},
    {"How far the cutter goes below the surface. Auto: the cutter's own depth. Ctrl+click to type; 0 is auto", "Profondeur de pénétration de la forme de découpe sous la surface. Auto : profondeur propre de la forme de découpe. Ctrl+click pour saisir ; 0 pour auto"},
    {"Rounded slot", "Fente arrondie"},
    {"Countersunk hole", "Trou fraisé"},
    {"Chamfered pocket", "Poche chanfreinée"},
    {"Cylinder bore", "Alésage cylindrique"},
    {"Panel groove", "Rainure de panneau"},
    {"A long pocket with rounded ends", "Une poche allongée aux extrémités arrondies"},
    {"A hole with a conical seat for a screw head", "Un trou à siège conique pour une tête de vis"},
    {"A rectangular pocket with a chamfered rim", "Une poche rectangulaire au bord chanfreiné"},
    {"A round hole that stops inside the model", "Un trou rond qui s'arrête à l'intérieur du modèle"},
    {"A narrow groove with a sloped floor, like a panel line", "Une rainure étroite à fond incliné, comme une ligne de panneau"},
    {"Make Boolean Mesh options", "Options de Créer le maillage booléen"},
    {"Blend: a soft fillet where the active Part meets the Parts above it. Give it a Boolean first (the mark in its row)", "Fusion : un congé doux là où la Pièce active rencontre les Pièces au-dessus d'elle. Attribuez-lui d'abord un booléen (la marque sur sa ligne)"},
    {"Blend: a soft fillet where a Part meets the Parts above it. This Part is the base (the first with a Boolean): set the blend on the Parts below it", "Fusion : un congé doux là où une Pièce rencontre les Pièces au-dessus d'elle. Cette Pièce est la base (la première avec un booléen) : définissez la fusion sur les Pièces en dessous d'elle"},
    {"Blend: a soft fillet of this radius (scene units) where %s meets the Parts above it. 0 is sharp. Add fills the crease; Subtract and Intersect round the rim. Saved in the project; Make Boolean Mesh applies it", "Fusion : un congé doux de ce rayon (unités de scène) là où %s rencontre les Pièces au-dessus d'elle. 0 est net. \"Add\" comble le pli ; \"Soustraire\" et \"Intersecter\" arrondissent le bord. Enregistrée dans le projet ; \"Créer le maillage booléen\" l'applique"},
    {"New face group on cut faces", "Nouveau groupe sur les faces coupées"},
    {"One closed surface. Off: each source keeps its own vertices along the cut (a hard edge)", "Une surface fermée. Désactivé: chaque source conserve ses propres sommets le long de la coupe "
     "(une arête vive)"},
    {"Preview off", "Aperçu désactivé"},
    {"Set a Boolean in two Parts' rows", "Booléen: deux rangées de Pièces"},
    {"Show the result in the view in place of the Parts with a Boolean", "Afficher le résultat dans la vue à la place des Pièces avec un booléen"},
    {"See-through cutter", "Forme de découpe transparente"},
    {"The Subtract or Intersect Part you pick is drawn see-through over the preview, so the cut shows under it while you move it (Esc during a Gizmo drag puts it back)", "La pièce Soustraire ou Intersecter choisie est dessinée en transparence sur l'aperçu, pour voir la découpe dessous pendant que vous la déplacez (Échap pendant un glisser du Gizmo la remet en place)"},
    {"The faces a Subtract or Intersect Part leaves behind get a face group of their own", "Les faces laissées par une Pièce en Soustraction ou Intersection reçoivent leur propre groupe "
     "de faces"},
    {"Voxel (a Part isn't closed)", "Voxel (une Pièce n'est pas fermée)"},
    {"Weld seams", "Souder les raccords"},
    {"Subtract", "Soustraire"},
    {"Intersect", "Intersecter"},
    {"Split copies the triangles into the new Part and leaves this Part as it is", "Séparer copie les triangles dans la nouvelle Pièce et laisse cette Pièce telle quelle"},
    {"%zu point will merge", "%zu point va fusionner"},
    {"%zu points will merge", "%zu points vont fusionner"},
    {"Check", "Vérifier"},
    {"Find Problems", "Rechercher les problèmes"},
    {"Count what makes the active Part hard to sculpt, remesh, print or export: non-manifold edges, holes, "
     "duplicate, degenerate and flipped triangles. Changes nothing; Tool > Geometry > Find Problems lists each "
     "with its Fix.",
     "Comptez ce qui rend la Pièce active difficile à sculpter, remailler, imprimer ou exporter: "
     "arêtes non-variétées, trous, triangles en double, dégénérés et inversés. Ne modifie rien; Outil "
     "> Géométrie > Rechercher les problèmes liste chacun avec sa Correction."},
    {"Degenerate triangles", "Triangles dégénérés"},
    {"Distance", "Distance"},
    {"Duplicate triangles", "Triangles en double"},
    {"Edges shared by three or more triangles. Fix gives each extra triangle its own copy of the edge, so it comes loose; nothing is deleted.", "Arêtes partagées par trois triangles ou plus. Corriger donne à chaque triangle supplémentaire "
     "sa propre copie de l'arête, pour qu'elle se détache; rien n'est supprimé."},
    {"Fix", "Corriger"},
    {"Fix all", "Tout corriger"},
    {"Fix every problem listed except holes, as one undo step, checking again until none is left. Holes stay open: a mesh can be open on purpose (use their own Fix to cap them). Whatever can't be fixed is listed below the rows, with why.", "Corrigez chaque problème listé sauf les trous, en une seule étape d'annulation, en revérifiant "
     "jusqu'à ce qu'il n'en reste aucun. Les trous restent ouverts: un maillage peut être ouvert "
     "volontairement (utilisez leur propre Corriger pour les boucher). Tout ce qui ne peut pas être "
     "corrigé est listé sous les rangées, avec la raison."},
    {"Not fixed:", "Non corrigé:"},
    {"Pits in the surface are flipped triangles, not holes: Fix on Flipped triangles turns them.",
     "Les petits creux dans la surface sont des triangles inversés, pas des trous : Corriger sur Triangles inversés les remet dans le bon sens."},
    {"Flipped triangles", "Triangles inversés"},
    {"Holes", "Trous"},
    {"Isolated points", "Points isolés"},
    {"Let go of the slider to count", "Relâchez le curseur pour compter"},
    {"Look for what makes a mesh hard to sculpt, remesh, print or export. Checking changes nothing; each Fix changes only what its row names, as one undo step.", "Recherchez ce qui rend un maillage difficile à sculpter, remailler, imprimer ou exporter. La "
     "vérification ne modifie rien; chaque Corriger modifie uniquement ce que sa rangée nomme, en une "
     "seule étape d'annulation."},
    {"Merge", "Fusionner"},
    {"Merge by Distance", "Fusionner par distance"},
    {"Merge the points of the active Part that are closer than the distance into one (an unwelded import, seams left by another program). Triangles that collapse are removed. One undo step.", "Fusionne les points de la Pièce active plus proches que la distance en un seul (un import non "
     "soudé, des coutures laissées par un autre programme). Les triangles qui s'effondrent sont "
     "supprimés. Une étape d'annulation."},
    {"No problems found", "Aucun problème trouvé"},
    {"Non-manifold edges", "Arêtes non-variétées"},
    {"Not checked yet", "Pas encore vérifié"},
    {"Open boundaries. Fix caps each one with a patch, as Fill Holes does.", "Limites ouvertes. Corriger bouche chacune d'elles avec un patch, comme le fait Remplir les trous."},
    {"Points no triangle uses. Fix removes them.", "Points qu'aucun triangle n'utilise. Corriger les supprime."},
    {"Points this close (in scene units) or closer merge. 0 merges only points exactly on top of each other. The points that would merge show on the model in orange.", "Les points situés à cette distance (en unités de scène) ou plus proches fusionnent. 0 fusionne "
     "uniquement les points exactement superposés. Les points qui fusionneraient s'affichent en "
     "orange sur le modèle."},
    {"The mesh changed: check again", "Le maillage a changé: vérifiez à nouveau"},
    {"Triangles on the same three points as another. Fix deletes the copies.", "Triangles reposant sur les trois mêmes points qu'un autre. Corriger supprime les copies."},
    {"Triangles that use one point twice. Fix deletes them.", "Triangles utilisant deux fois le même point. Corriger les supprime."},
    {"Triangles whose three points are in one line. Fix collapses their shortest edge.", "Triangles dont les trois points sont alignés. Corriger effondre leur arête la plus courte."},
    {"Triangles wound against their neighbours, or whole closed pieces inside out. Fix turns them to match.", "Triangles orientés à l'inverse de leurs voisins, ou pièces fermées entières à l'envers. "
     "Corriger les retourne pour les faire correspondre."},
    {"Zero-area triangles", "Triangles d'aire nulle"},
    // Compact bars (@factoberplay)
    {"%zu branch",
     "%zu branche"},
    {"%zu branches",
     "%zu branches"},
    {"Compact timeline",
     "Chronologie compacte"},
    {"Drag to make the Library's thumbnails bigger or smaller.",
     "Faites glisser pour agrandir ou réduire les vignettes de la Bibliothèque."},
    {"Fold the header row into the track's row: a thinner strip.",
     "Replier la rangée d'en-tête dans la rangée de la piste: une bande plus fine."},
    {"Full timeline",
     "Chronologie complète"},
    {"Library size",
     "Taille de la Bibliothèque"},
    {"Show the timeline with its header row (Preferences > Interface > Compact timeline).",
     "Affichez la chronologie avec sa rangée d'en-tête (Préférences > Interface > Chronologie compacte)."},
    {"Size of the Library's thumbnails (64 by default); dragging the strip's edge toward the canvas does the same.",
     "Taille des vignettes de la Bibliothèque (64 par défaut); faire glisser le bord de la bande vers "
     "le canevas produit le même effet."},
    {"The Sculpt Timeline as one thin row: the step count, the track and icon buttons (the default). Off: the full strip, with a header row above the track. Saved automatically.",
     "La Chronologie de sculpture sous forme d'une seule rangée fine: le nombre d'étapes, la piste et "
     "les boutons d'icônes (par défaut). Désactivé: la bande complète, avec une rangée d'en-tête "
     "au-dessus de la piste. Enregistré automatiquement."},
    {"Thumbnail size",
     "Taille des vignettes"},
    {"Thumbnails %.0f px",
     "Vignettes %.0f px"},
    // Membership moments (PanelSupportCard.cpp)
    {"Member", "Membre"},
    {"You've opened SculptForge %d times. Members keep it free and growing.",
     "Vous avez ouvert SculptForge %d fois. Les membres lui permettent de rester gratuit et d'évoluer."},
    {"You've sculpted %d hours in SculptForge. Members keep it free and growing.",
     "Vous avez sculpté %d heures dans SculptForge. Les membres lui permettent de rester gratuit et "
     "d'évoluer."},
    {"You've saved your work %d times in SculptForge. Members keep it free and growing.",
     "Vous avez enregistré votre travail %d fois dans SculptForge. Les membres lui permettent de "
     "rester gratuit et d'évoluer."},
    {"Members funded this month: %s.",
     "Membres ayant financé ce mois-ci: %s."},
    {"Founding Members so far: %d of %d. A badge, your name in the credits and your price locked for good.",
     "Membres Fondateurs jusqu'ici: %d sur %d. Un badge, votre nom dans les crédits et votre tarif "
     "bloqué définitivement."},
    {"%d change in this release was a member's request.",
     "%d modification dans cette version était une demande de membre."},
    {"%d changes in this release were members' requests.",
     "%d modifications dans cette version étaient des demandes de membres."},
    {"Thank you for being a member: you keep SculptForge free and growing.",
     "Merci d'être membre: vous permettez à SculptForge de rester gratuit et d'évoluer."},
    {"SculptForge is free and open source. Members keep it free and growing (Help > Support SculptForge).",
     "SculptForge est gratuit et open source. Les membres lui permettent de rester gratuit et "
     "d'évoluer (Aide > Soutenir SculptForge)."},
    // Recent colours (Oslen on Discord)
    {"Recent colour",
     "Couleur récente"},
    {"A colour you painted with lately: click to paint with it again.",
     "Une couleur avec laquelle vous avez peint récemment: cliquez pour peindre à nouveau avec."},
    // --- Tube (Tool > Tube, PanelTube.cpp) ---
    // (Shape, Point spacing, Simplify: GABO on Discord)
    {"A flat ribbon, lying flat towards you as you draw: straps, cloth strips, leaves, hair cards (for new tubes, and the active Tube Part). Thickness sets how flat.",
     "Un ruban plat, orienté à plat face à vous lorsque vous dessinez: sangles, bandes de tissu, "
     "feuilles, mèches de cheveux (pour les nouveaux tubes et la Pièce Tube active). L'épaisseur "
     "définit le niveau d'aplatissement."},
    {"A round cross-section (for new tubes, and the active Tube Part).",
     "Une section ronde (pour les nouveaux tubes et la Pièce Tube active)."},
    {"A square cross-section with sharp corners: beams, frames, planks (for new tubes, and the active Tube Part).",
     "Une section carrée aux angles vifs: poutres, cadres, planches (pour les nouveaux tubes et la "
     "Pièce Tube active)."},
    {"A triangular cross-section: ridges, blades, spines (for new tubes, and the active Tube Part).",
     "Une section triangulaire: arêtes, lames, épines (pour les nouveaux tubes et la Pièce Tube active)."},
    {"Circle",
     "Cercle"},
    {"Fewer points: takes out about a third of them, the ones the curve needs least (the ends stay). Press again for fewer still; undo brings them back.",
     "Moins de points: en supprime environ un tiers, ceux dont la courbe a le moins besoin (les "
     "extrémités restent). Appuyez à nouveau pour en avoir encore moins; Annuler les rétablit."},
    {"How far apart a drawn tube's points are, in tube radii: higher gives fewer points, easier to edit; lower follows the stroke more closely.",
     "Espacement des points d'un tube dessiné, en rayons de tube: une valeur plus élevée donne moins "
     "de points, plus faciles à modifier; une valeur plus basse suit le trait de plus près."},
    {"How much of the length narrows to a point at the end (0: none, 1: all of it).",
     "Proportion de la longueur qui s'affine en pointe à la fin (0: aucune, 1: la totalité)."},
    {"How much of the length narrows to a point at the start (0: none, 1: all of it): horns, claws, spikes.",
     "Proportion de la longueur qui s'affine en pointe au début (0: aucune, 1: la totalité): cornes, "
     "griffes, pointes."},
    {"How thick the ribbon is, as a fraction of its width.",
     "Épaisseur du ruban, en fraction de sa largeur."},
    {"Point spacing",
     "Espacement des points"},
    {"Point spacing %.2f",
     "Espacement des points %.2f"},
    {"Ribbon",
     "Ruban"},
    {"Simplify",
     "Simplifier"},
    {"Square",
     "Carré"},
    {"A hollow tube with open ends: sleeves, pipes, bracelets, hoses (for new tubes, and the active Tube Part). Spread sets how thick the wall is.",
     "Un tube creux aux extrémités ouvertes: manchons, tuyaux, bracelets, flexibles (pour les "
     "nouveaux tubes et la Pièce Tube active). Écartement définit l'épaisseur de la paroi."},
    {"Braid",
     "Tresse"},
    {"Each stroke makes a Curve Part: a guide line you can draw on or over the surface, move its points, Resample, and then turn into a tube with Tube from curve.",
     "Chaque trait crée une Pièce Courbe: une ligne guide que vous pouvez dessiner sur ou au-dessus "
     "de la surface, déplacer ses points, Rééchantillonner, puis transformer en tube avec Tube depuis "
     "une courbe."},
    {"Make the active Curve Part a tube, with the Shape, Ends and modifiers set here. Undo brings the curve back.",
     "Transformer la Pièce Courbe active en tube, avec la Forme, les Extrémités et les modificateurs "
     "définis ici. Annuler rétablit la courbe."},
    {"Replace the curve's points with exactly this many, evenly spaced along it (the ends stay). Fewer points give a smoother, easier to edit curve; more follow it closely.",
     "Remplace les points de la courbe par exactement ce nombre, régulièrement espacés le long de "
     "celle-ci (les extrémités restent). Moins de points donnent une courbe plus lisse et plus facile "
     "à modifier; plus de points la suivent fidèlement."},
    {"Resample",
     "Rééchantillonner"},
    {"Resample %.0f points",
     "Rééchantillonner %.0f points"},
    {"How far apart the copies are, in lengths of the Part: 1 is end to end, less overlaps them like chain links.",
     "Espacement des copies, en longueurs de la Pièce: 1 correspond à bout à bout, moins les fait se "
     "chevaucher comme des maillons de chaîne."},
    {"How many degrees each copy is turned about the curve more than the one before: positive is clockwise looking along the curve, negative the other way. 90 makes chain links alternate.",
     "De combien de degrés chaque copie pivote autour de la courbe par rapport à la précédente: positif = sens horaire en regardant le long de la courbe, négatif = sens inverse. 90 alterne les maillons d'une chaîne."},
    {"How many strands the rope or braid has (a braid starts with two). One round strand is a spring; Spread opens it up.",
     "Nombre de brins du cordage ou de la tresse (une tresse commence à deux). Un brin rond forme un "
     "ressort; Écartement l'ouvre."},
    {"Part to repeat",
     "Pièce à répéter"},
    {"Pick a Part...",
     "Choisir une Pièce..."},
    {"Repeat a Part along the curve",
     "Répéter une Pièce le long de la courbe"},
    {"Repeat along curve",
     "Répéter le long de la courbe"},
    {"Apply along curve", "Appliquer le long de la courbe"},
    {"Brush along curve", "Pinceau le long de la courbe"},
    {"Curve brush width", "Largeur du pinceau courbe"},
    {"Spacing: brush's own", "Espacement : celui du pinceau"},
    {"Curve brush spacing", "Espacement du pinceau courbe"},
    {"Whole stamps", "Tampons entiers"},
    {"Spaces the stamps so a whole number of them covers the curve from end to end: the pattern starts and ends clean, with the Spacing above rounded to what fits.", "Espace les tampons pour qu'un nombre entier d'entre eux couvre la courbe d'un bout à l'autre : le motif commence et finit proprement, avec l'espacement ci-dessus arrondi à ce qui convient."},
    {"How far apart the stamps are, in brush radii. Left at the start, the brush's own spacing is used: stamps overlap and blur into a line. 2 puts one stamp after another, edge to edge, so an alpha repeats as a pattern.", "Distance entre les tampons, en rayons de pinceau. Au départ, l'espacement propre au pinceau est utilisé : les tampons se chevauchent et forment une ligne floue. Avec 2, les tampons se suivent bord à bord et l'alpha se répète comme un motif."},
    {"Curve to follow", "Courbe à suivre"},
    {"Follow thickness", "Suivre l'épaisseur"},
    {"How wide the brush is, in thicknesses of the curve: make a point thicker or thinner to widen or narrow the stroke there.", "Largeur du pinceau en multiples de l'épaisseur de la courbe : épaississez ou affinez un point pour élargir ou rétrécir le trait à cet endroit."},
    {"Sculpts with the current brush along the curve, on the surface under it. Move the curve's points and press again: the last stroke from that curve is replaced by one along the new line.", "Sculpte avec le pinceau actuel le long de la courbe, sur la surface située dessous. Déplacez les points de la courbe et appuyez à nouveau : le dernier trait de cette courbe est remplacé par un nouveau le long de la ligne modifiée."},
    {"The Curve or Tube Part the brush follows. Draw it on the model (Result > Curve), snap it to the surface or take it from edges.", "La Pièce Courbe ou Tube suivie par le pinceau. Dessinez-la sur le modèle (Résultat > Courbe), aimantez-la à la surface ou extrayez-la des arêtes."},
    {"The brush presses as hard as the curve is thick there, so a tapered curve fades the stroke out.", "Le pinceau appuie proportionnellement à l'épaisseur de la courbe à cet endroit, de sorte qu'une courbe effilée fait s'estomper le trait."},
    {"Stroke follows curve", "Le trait suit la courbe"},
    {"Hide curve after apply", "Masquer la courbe appliquée"},
    {"Move a point of the curve and, when you let go, its last stroke is made again along the new line (one undo step with the move). Off: the stroke stays where it is.", "Déplacez un point de la courbe et, lorsque vous relâchez, son dernier trait est refait le long de la nouvelle ligne (une seule étape d'annulation avec le déplacement). Désactivé : le trait reste où il est."},
    {"Up close, a curve whose stroke is on the surface isn't drawn, so it doesn't cover the stroke; zoomed out it shows where the stroke runs. Selected, its points and line still show.", "De près, une courbe dont le trait est sur la surface n'est pas dessinée afin de ne pas masquer le trait ; en dézoomant, elle montre où passe le trait. Une fois sélectionnée, ses points et sa ligne restent affichés."},
    {"Apply %s along curve", "Appliquer %s le long de la courbe"},
    {"Apply %s again", "Appliquer %s à nouveau"},
    {"Repeat spacing",
     "Espacement de répétition"},
    {"Repeat turn",
     "Rotation de répétition"},
    {"Bridge to another curve",
     "Créer un pont vers une autre courbe"},
    {"Pick a curve...",
     "Choisir une courbe..."},
    {"Curve to bridge to",
     "Courbe cible du pont"},
    {"The second curve (a Curve or Tube Part: draw one with this tool, or make one with Curve from edges). The strip joins the same fraction of each curve, on a surface or in space.",
     "La seconde courbe (une Pièce Courbe ou Tube : tracez-en une avec cet outil, ou créez-en une avec Courbe depuis les arêtes). La bande relie la même fraction de chaque courbe, sur une surface ou dans l'espace."},
    {"Bridge rows",
     "Rangées du pont"},
    {"How many quads lie across the strip, from one curve to the other.",
     "Nombre de quads en travers de la bande, d'une courbe à l'autre."},
    {"Bridge thickness",
     "Épaisseur du pont"},
    {"0 leaves an open sheet. Above 0 the strip is a closed solid this thick, as a fraction of the strip's width.",
     "0 laisse une feuille ouverte. Au-dessus de 0, la bande est un solide fermé de cette épaisseur, en fraction de la largeur de la bande."},
    {"Follow surface",
     "Suivre la surface"},
    {"Bridge follow surface",
     "Pont : suivre la surface"},
    {"For curves drawn on a model: the rows between them lie on its surface instead of straight across.",
     "Pour les courbes tracées sur un modèle : les rangées entre elles épousent sa surface au lieu de traverser en ligne droite."},
    {"Bridge curves",
     "Relier les courbes par un pont"},
    {"Makes a Bridge Part between this curve and the other. It follows both curves while you move, add or resize their points, until you sculpt it or press Bake.",
     "Crée une Pièce Pont entre cette courbe et l'autre. Elle suit les deux courbes pendant que vous déplacez, ajoutez ou redimensionnez leurs points, jusqu'à ce que vous la sculptiez ou appuyiez sur Cuire."},
    {"Select strip",
     "Sélectionner la bande"},
    {"Bake strip",
     "Figer la bande"},
    {"Flip strip",
     "Retourner la bande"},
    {"Spacing %.2f",
     "Espacement %.2f"},
    {"Strands",
     "Brins"},
    {"Strands %.0f",
     "Brins %.0f"},
    {"Corner",
     "Coin"},
    {"Corner %.2f",
     "Coin %.2f"},
    {"How round the corners are: 0 is sharp, 1 makes the section a circle.",
     "Degré d'arrondi des coins : 0 est vif, 1 transforme la section en cercle."},
    {"How many points the star has.",
     "Nombre de pointes de l'étoile."},
    {"A star-shaped cross-section, three to twelve points: fluted columns, spikes, decorative trim (for new tubes, and the active Tube Part). Star points sets how many.",
     "Une section en étoile, de trois à douze pointes : colonnes cannelées, pics, moulures décoratives (pour les nouveaux tubes et la Partie de tube active). Pointes de l'étoile définit leur nombre."},
    {"Star points",
     "Pointes de l'étoile"},
    {"The Part whose copies are laid along the curve: a chain link, a bead, a scale. Its longest side follows the curve.",
     "La Pièce dont les copies sont disposées le long de la courbe: un maillon de chaîne, une perle, "
     "une écaille. Son côté le plus long suit la courbe."},
    {"Rope",
     "Corde"},
    {"Rope: how far apart the strands are (0.5: touching). Braid: how loose the weave is (0: strands packed together, 1: apart, long turns). Sleeve: how thick the wall is.",
     "Corde: espacement des brins (0.5: en contact). Tresse: relâchement du tressage (0: brins serrés "
     "les uns contre les autres, 1: espacés, longues torsades). Manchon: épaisseur de la paroi."},
    {"Sleeve",
     "Manchon"},
    {"Round strands twisted over and under each other, two by default: braided cord, plaits, hair (for new tubes, and the active Tube Part). Spread sets how tight the weave is: 0 packs the strands together, 1 opens it up.",
     "Brins ronds entrelacés les uns au-dessus et en dessous des autres, deux par défaut: cordon "
     "tressé, nattes, cheveux (pour les nouveaux tubes et la Pièce Tube active). Écartement définit "
     "le serrage du tressage: 0 serre les brins ensemble, 1 l'ouvre."},
    {"Three strands wound round the curve: rope, cable, twine. Spread sets how far apart the strands are, Twist and Spin turn them (for new tubes, and the active Tube Part).",
     "Trois brins enroulés autour de la courbe: corde, câble, ficelle. Écartement définit "
     "l'espacement des brins, Torsion et Rotation les font pivoter (pour les nouveaux tubes et la "
     "Pièce Tube active)."},
    {"Tube from curve",
     "Tube depuis une courbe"},
    {"Turns the cross-section a little more along the tube, so it has turned this many degrees by the far end: twisted ribbons, beams and ropes.",
     "Fait pivoter la section un peu plus le long du tube, de sorte qu'elle ait pivoté de ce nombre "
     "de degrés à l'extrémité opposée: rubans, poutres et cordes torsadés."},
    {"Turns the cross-section steadily, this many degrees per tube radius of length: a screw thread, a barley twist.",
     "Fait pivoter la section de façon continue, de ce nombre de degrés par rayon de tube de "
     "longueur: un filetage de vis, une torsade hélicoïdale."},
    {"Spread", "Écartement"},
    {"Spread %.2f", "Écartement %.2f"},
    {"Wall", "Paroi"},
    {"Wall %.2f", "Paroi %.2f"},
    {"Taper end",
     "Effilement fin"},
    {"Taper end %.2f",
     "Effilement fin %.2f"},
    {"Taper start",
     "Effilement début"},
    {"Taper start %.2f",
     "Effilement début %.2f"},
    {"Thickness %.2f",
     "Épaisseur %.2f"},
    {"Triangle",
     "Triangle"},
    {"Spin %.0f\xc2\xb0",
     "Rotation %.0f°"},
    {"Turn %.0f\xc2\xb0",
     "Tourner %.0f°"},
    {"Turns the cross-section about the curve, in degrees.",
     "Fait tourner la section transversale autour de la courbe, en degrés."},
    {"Delete Point", "Supprimer le point"},
    {"Ends", "Extrémités"},
    {"Even edges", "Arêtes régulières"},
    {"Fixed", "Fixe"},
    {"Insert Point", "Insérer un point"},
    {"Distance %.2f", "Distance %.2f"},
    {"New Part", "Nouvelle Pièce"},
    {"(point %d selected)", "(point %d sélectionné)"},
    {"%d points", "%d points"},
    {"Pressure %.2f", "Pression %.2f"},
    {"Radius %.4g", "Rayon %.4g"},
    {"Draw Tube", "Dessiner un tube"},
    {"Result", "Résultat"},
    {"Rounded", "Arrondi"},
    {"Select a Tube Part to edit its points.", "Sélectionnez une Pièce Tube pour modifier ses points."},
    {"Smoothing %.2f", "Lissage %.2f"},
    {"Snap to surfaces", "Accrocher aux surfaces"},
    {"Add a point halfway between the selected point and the next one.",
     "Ajoutez un point à mi-chemin entre le point sélectionné et le suivant."},
    {"Bake re-sweeps the tube in triangles of one size (good for dynamic topology) instead of keeping its quads.",
     "Bake balaie à nouveau le tube en triangles d'une seule taille (idéal pour la topologie "
     "dynamique) au lieu de conserver ses quads."},
    {"Delete the selected point (the one last dragged, in orange). Alt+click a point does the same.",
     "Supprimez le point sélectionné (le dernier déplacé, en orange). Alt+clic sur un point fait de même."},
    {"Drag anywhere in the view to draw a clay tube in the air, like a 3D pen: on the model or off it. Pen pressure makes it thinner, Symmetry X draws the mirror copy. Alt+drag still moves the view.",
     "Faites glisser n'importe où dans la vue pour tracer un tube d'argile dans les airs, comme un "
     "stylo 3D: sur le modèle ou en dehors. La pression du stylet l'affine, Symétrie X dessine la "
     "copie miroir. Alt+glisser déplace toujours la vue."},
    {"Each stroke goes into the active Part, with even edge lengths close to that Part's own, ready for dynamic topology.",
     "Chaque trait rejoint la Pièce active, avec des longueurs d'arêtes régulières proches de celles "
     "de cette Pièce, prêtes pour la topologie dynamique."},
    {"Each stroke is carved out of the active Part: where the tube lies on the surface it cuts a groove as deep as its radius, and where it runs through, a channel. The view previews the cut while you draw; one undo step. Needs a Part with no subdivision levels (the result is a plain mesh).",
     "Chaque trait est creusé dans la Pièce active : là où le tube repose sur la surface, il taille une "
     "rainure aussi profonde que son rayon, et là où il la traverse, un canal. La vue affiche un aperçu de "
     "la découpe pendant que vous dessinez ; une étape d'annulation. Nécessite une Pièce sans niveaux de "
     "subdivision (le résultat est un maillage simple)."},
    {"Each stroke makes a Tube Part whose points stay editable until Bake.",
     "Chaque trait crée une Pièce Tube dont les points restent modifiables jusqu'au Bake."},
    {"Flat ends (for new tubes, and the active Tube Part).",
     "Extrémités plates (pour les nouveaux tubes et la Pièce Tube active)."},
    {"How much a light touch of the pen thins the tube. 0: the same thickness all along.",
     "Dans quelle mesure un effleurement du stylet affine le tube. 0: même épaisseur tout du long."},
    {"How much the stroke's wobble is smoothed out before the tube is made.",
     "Niveau de lissage des tremblements du trait avant la création du tube."},
    {"How thick new tubes are, as a radius on screen at the depth you draw at.",
     "Épaisseur des nouveaux tubes, sous forme de rayon à l'écran à la profondeur où vous dessinez."},
    {"Make the active Tube Part a plain mesh to sculpt. Its points can't be edited after this (undo brings them back).",
     "Convertissez la Pièce Tube active en un maillage simple à sculpter. Ses points ne peuvent plus "
     "être modifiés après cela (Annuler les rétablit)."},
    {"Round ends (for new tubes, and the active Tube Part).",
     "Extrémités arrondies (pour les nouveaux tubes et la Pièce Tube active)."},
    {"Smoothing", "Lissage"},
    {"Strokes are drawn at a fixed distance from the camera (Depth below); orbit to draw at another angle.",
     "Les traits sont dessinés à une distance fixe de la caméra (Profondeur ci-dessous); orbitez pour "
     "dessiner sous un autre angle."},
    {"Strokes are drawn at the depth of the surface under the pen where they start; started off the model, at the depth where the last stroke ended (or the pivot).",
     "Les traits sont dessinés à la profondeur de la surface sous le stylet à leur point de départ; "
     "s'ils démarrent hors du modèle, à la profondeur où le dernier trait s'est terminé (ou au pivot)."},
    {"Strokes are drawn on the plane through the view's pivot, facing you.",
     "Les traits sont dessinés sur le plan passant par le pivot de la vue, face à vous."},
    {"Where the pen is over a surface, the tube lies on it (half sunk in), and off it the stroke carries on in the air from where it left the surface. Off: every point lies on the drawing plane.",
     "Lorsque le stylet survole une surface, le tube repose dessus (à moitié enfoncé), et en dehors, "
     "le trait continue dans les airs depuis l'endroit où il a quitté la surface. Désactivé: chaque "
     "point repose sur le plan de dessin."},
    {"%s, %s: %s render profile",
     "%s, %s: profil de rendu %s"},
    {"Change it any time in",
     "Modifiez-le à tout moment dans"},
    {"Compute",
     "Calcul"},
    {"Everything this computer can safely give to sculpting speed, in one click: antialiasing off and a lighter view while you sculpt and orbit (full quality the moment you stop), and the top budgets of the tier this machine carries. It never goes past what the memory holds. Off puts everything back as you set it. Remembered on this computer.",
     "Tout ce que cet ordinateur peut allouer en toute sécurité à la vitesse de sculpture, en un "
     "clic: antialiasing désactivé et vue allégée pendant que vous sculptez et orbitez (qualité "
     "maximale dès que vous vous arrêtez), et les budgets maximaux du niveau supporté par cette "
     "machine. Ne dépasse jamais la capacité de la mémoire. Désactivé remet tout comme vous l'aviez "
     "réglé. Mémorisé sur cet ordinateur."},
    {"Graphics card",
     "Carte graphique"},
    {"Performance tier",
     "Niveau de performance"},
    {"Put this card away. It doesn't come back on this computer; the tier is in Preferences > Performance.",
     "Masquer cette fiche. Elle ne réapparaîtra plus sur cet ordinateur; le niveau se trouve dans "
     "Préférences > Performance."},
    {"Preferences > Performance",
     "Préférences > Performance"},
    {"Render profile",
     "Profil de rendu"},
    {"Render profile: automatic",
     "Profil de rendu: automatique"},
    {"The hardware tier SculptForge runs at on this computer. Click for what it turns on and to change it (Preferences > Performance).",
     "Le niveau matériel auquel SculptForge fonctionne sur cet ordinateur. Cliquez pour voir ce qu'il "
     "active et pour le modifier (Préférences > Performance)."},
    {"The hardware tier this computer runs at, why, and what it turns on (Preferences > Performance).",
     "Le niveau matériel auquel cet ordinateur fonctionne, pourquoi, et ce qu'il active (Préférences "
     "> Performance)."},
    {"Tuned for your machine",
     "Optimisé pour votre machine"},
    {"Turned on:",
     "Activé:"},
    {"What this computer can carry beyond the essentials: bigger Focus Detail caches, 16K textures and the levels to come switch on by themselves where they fit, never where they don't. Every tier sculpts smoothly; nothing is sent anywhere.",
     "Ce que cet ordinateur peut prendre en charge au-delà de l'essentiel: des caches Focus Detail "
     "plus grands, des textures 16K et les niveaux à venir s'activent d'eux-mêmes là où ils "
     "s'adaptent, jamais là où ils ne peuvent pas. Chaque niveau sculpte de manière fluide; rien "
     "n'est envoyé nulle part."},
    {"What this turns on:",
     "Ce que cela active:"},
    {"Where the heavy work runs: on the processor (CPU) or the graphics card (GPU). Auto takes the GPU only where it measured faster on this computer, and never on the Essential tier. If a GPU path fails, that task switches to the CPU and says so once. Tasks without a GPU path yet stay on the CPU.",
     "Où s'exécutent les calculs lourds: sur le processeur (CPU) ou la carte graphique (GPU). Auto "
     "choisit le GPU uniquement là où il a été mesuré plus rapide sur cet ordinateur, et jamais sur "
     "le niveau Essentiel. Si un traitement GPU échoue, cette tâche bascule sur le CPU et le signale "
     "une fois. Les tâches sans traitement GPU restent pour l'instant sur le CPU."},
    {"Which graphics card draws SculptForge, on computers with two (a laptop's integrated and discrete GPU, or two cards). Auto takes the fastest discrete one. It applies the next time SculptForge starts, through the system's own setting (Windows' graphics preference; on Linux, Mesa's DRI_PRIME or NVIDIA's render offload). If that card can't start, SculptForge falls back to the system's choice and says so.",
     "Quelle carte graphique affiche SculptForge, sur les ordinateurs qui en ont deux (GPU intégré et "
     "dédié d'un portable, ou deux cartes). Auto sélectionne la carte dédiée la plus rapide. "
     "S'applique au prochain démarrage de SculptForge, via le réglage système (préférence graphique "
     "de Windows; sur Linux, DRI_PRIME de Mesa ou le render offload de NVIDIA). Si cette carte ne "
     "peut pas démarrer, SculptForge revient au choix du système et le signale."},
    {"free",
     "libre"},
    {"RAM used by SculptForge",
     "RAM utilisée par SculptForge"},
    {"RAM free",
     "RAM libre"},
    {"Graphics card memory in use (all programs)",
     "Mémoire de la carte graphique utilisée (tous les programmes)"},
    {"Graphics card memory free",
     "Mémoire de la carte graphique libre"},
    {"This graphics card doesn't report its memory use",
     "Cette carte graphique n'indique pas son utilisation de la mémoire"},
    {"Updated every second",
     "Mis à jour chaque seconde"},
    // Sandboxed plugins (PanelPlugins.cpp, PanelPacks.cpp)
    {"%s %s by %s, from %s",
     "%s %s par %s, de %s"},
    {"%s plugin, %s KB",
     "%s plugin, %s KB"},
    {"Add Part",
     "Ajouter une Pièce"},
    {"Defaults",
     "Valeurs par défaut"},
    {"Nothing in this pack runs on install or when a project opens. Its plugins run sandboxed, only when you run them, with time and memory limits; macros list their commands and ask before they first run.",
     "Rien dans ce pack ne s'exécute à l'installation ou à l'ouverture d'un projet. Ses plugins "
     "s'exécutent en bac à sable, uniquement lorsque vous les lancez, avec des limites de temps et de "
     "mémoire; les macros listent leurs commandes et demandent confirmation avant leur première "
     "exécution."},
    {"Permissions: none. It sees only the mesh it's given and returns a mesh: no files, network, clock or system access.",
     "Autorisations: aucune. Il ne voit que le maillage fourni et renvoie un maillage: aucun accès "
     "aux fichiers, au réseau, à l'horloge ou au système."},
    {"Plugins",
     "Plugins"},
    {"Running... %.1f s",
     "Exécution... %.1f s"},
    {"Sandboxed: no files, network or system access; time and memory limits.",
     "En bac à sable: aucun accès aux fichiers, au réseau ou au système; limites de temps et de mémoire."},
    {"Settings:",
     "Réglages:"},
    {"Turn on again",
     "Réactiver"},
    {"Turned off:",
     "Désactivé:"},
    {"Deformer",
     "Déformeur"},
    {"Generator",
     "Générateur"},
    // Generate 3D: candidates and the sculpting base (PanelGenerate3D.cpp)
    {"%d of %d ready - %s",
     "%d sur %d prêts - %s"},
    {"%zu tris",
     "%zu tris"},
    {"Candidates",
     "Candidats"},
    {"Discard all",
     "Tout rejeter"},
    {"Each candidate is one generation on your key: %d are billed.",
     "Chaque candidat correspond à une génération sur votre clé: %d sont facturés."},
    {"For experts: the model as generated stays as a hidden Part right below the sculpting base. Divide the base, then Project Detail from it to bring fine detail back.",
     "Pour les experts: le modèle généré reste sous forme de Pièce masquée juste en dessous de la "
     "base de sculpture. Divisez la base, puis utilisez Project Detail depuis celle-ci pour récupérer "
     "les détails fins."},
    {"Generate a model and pick one first.",
     "Générez un modèle et choisissez-en un d'abord."},
    {"How many shapes to make at once, shown side by side so you can pick the strongest form before you spend time sculpting it.",
     "Nombre de formes à créer à la fois, affichées côte à côte afin que vous puissiez choisir la "
     "silhouette la plus forte avant de consacrer du temps à la sculpter."},
    {"Judge the outline (the black shapes), not the detail: a strong silhouette sculpts well. The one you pick becomes a Part.",
     "Jugez le contour (les formes noires), pas les détails: une silhouette forte se sculpte bien. "
     "Celle que vous choisissez devient une Pièce."},
    {"Keep a high-detail copy (hidden)",
     "Copie haute définition (masquée)"},
    {"Keep the others as hidden Parts",
     "Garder les autres Pièces masquées"},
    {"Moves the sculpting base onto the generated surface. Best after a Divide or two.",
     "Déplace la base de sculpture sur la surface générée. Idéal après une ou deux subdivisions."},
    {"Off: the ones you don't pick are discarded. On: they stay in the Parts list, hidden, to compare or use later.",
     "Désactivé: ceux que vous ne choisissez pas sont rejetés. Activé: ils restent dans la liste des "
     "Pièces, masqués, pour comparer ou utiliser plus tard."},
    {"Pick the strongest form",
     "Choisissez la silhouette la plus forte"},
    {"Pick %s",
     "Choisir %s"},
    {"Project Detail from the high-detail copy",
     "Project Detail depuis la copie détaillée"},
    {"Same shape as %s",
     "Même forme que %s"},
    {"Sculpting base",
     "Base de sculpture"},
    {"The AI gives the form; SculptForge gives the topology. Use as sculpting base rebuilds the picked model as a clean, even mesh to sculpt on.",
     "L'IA donne la forme; SculptForge donne la topologie. Utiliser comme base de sculpture "
     "reconstruit le modèle choisi sous forme de maillage propre et régulier sur lequel sculpter."},
    {"Then Quad Remesh",
     "Puis Quad Remesh"},
    {"Use as sculpting base",
     "Utiliser comme base de sculpture"},
    // Generate 3D: the Result choice and the AI provenance tag (PanelGenerate3D.cpp, PanelParts.cpp, Ui.cpp)
    {"AI: %s",
     "IA: %s"},
    {"Advanced",
     "Avancé"},
    {"Generate a model and pick one: it stays exactly as generated.",
     "Générez un modèle et choisissez-en un: il reste exactement tel qu'il a été généré."},
    {"Rebuilds the picked model as a sculpting base. A pick does this on its own; the button does it again, after Undo or for a model picked as a reference.",
     "Reconstruit le modèle choisi comme base de sculpture. Une sélection effectue cela "
     "automatiquement; le bouton le refait, après Annuler ou pour un modèle choisi comme référence."},
    {"Reference",
     "Référence"},
    {"High fidelity, exactly as generated",
     "Haute fidélité, exactement tel qu'il a été généré"},
    {"Moderate density, clean quads",
     "Densité modérée, quads propres"},
    {"The AI gives the form; SculptForge gives the topology. Choose what the model you pick becomes:",
     "L'IA donne la forme; SculptForge donne la topologie. Choisissez ce que devient le modèle "
     "sélectionné:"},
    {"The model exactly as the service made it, every triangle. Sculpt on a base of your own and Project Detail from it, or export it as it is.",
     "Le modèle exactement tel que le service l'a créé, chaque triangle. Sculptez sur votre propre "
     "base et appliquez Project Detail depuis celle-ci, ou exportez-le tel quel."},
    {"Voxel Remesh, then Quad Remesh: about %d quads with one subdivision level, ready to divide and sculpt. The model as generated stays hidden as a Reference for Project Detail.",
     "Voxel Remesh, puis Quad Remesh: environ %d quads avec un niveau de subdivision, prêts à "
     "subdiviser et sculpter. Le modèle généré reste masqué comme Référence pour Project Detail."},
    {"Voxel Remesh: one even, watertight surface of about %d triangles. The model as generated stays hidden as a Reference for Project Detail.",
     "Voxel Remesh: une surface étanche et régulière d'environ %d triangles. Le modèle généré reste "
     "masqué comme Référence pour Project Detail."},
    {"generated",
     "généré"},
    {"reference",
     "référence"},
    {"sculpting base",
     "base de sculpture"},
    {"Voxel Remesh first makes one even, watertight surface. Quad Remesh then turns it into clean quads with one subdivision level holding the detail, ready to divide and sculpt. Off: the even triangle surface.",
     "Voxel Remesh crée d'abord une surface étanche et régulière. Quad Remesh la transforme ensuite "
     "en quads propres avec un niveau de subdivision conservant les détails, prêts à subdiviser et "
     "sculpter. Désactivé: la surface régulière de triangles."},
    {"Ready",
     "Prêt"},
    {"Failed",
     "Échec"},
    {"Reading the model...",
     "Lecture du modèle..."},
    {"Sculpting base: Voxel Remesh, then Quad Remesh...",
     "Base de sculpture: Voxel Remesh, puis Quad Remesh..."},
    {"Sculpting base: Voxel Remesh...",
     "Base de sculpture: Voxel Remesh..."},
    // --- Tool > Geometry > Edges (PanelEdges.cpp, #108) ---
    {"Crease", "Plier"},
    {"Crease %.2f", "Pli %.2f"},
    {"Crease the selected edges by the Crease value (1 = fully sharp), for subdivision. Creased edges show tinted on the base level.", "Pliez les arêtes sélectionnées selon la valeur de pli (1 = totalement net), pour la "
     "subdivision. Les arêtes pliées apparaissent teintées sur le niveau de base."},
    {"How sharp Crease makes the selected edges: 1 is fully sharp, lower values are softer.", "Niveau de netteté conféré aux arêtes sélectionnées par le pli: 1 est totalement net, les "
     "valeurs inférieures sont plus douces."},
    {"Remove the crease from the selected edges.", "Supprimer le pli des arêtes sélectionnées."},
    {"Uncrease", "Retirer le pli"},
    {"creased", "plié"},
    {"Add every edge that touches a selected one.", "Ajoutez chaque arête qui touche une arête sélectionnée."},
    {"Add the open (border) edges: the rims of holes and of open surfaces.", "Ajoutez les arêtes ouvertes (de contour): le bord des trous et des surfaces ouvertes."},
    {"Deselect All", "Aucune"},
    {"Deselect every edge.", "Désélectionnez chaque arête."},
    {"Drop the selected edges at the loose ends of the selection (Shrink takes back what Grow added; closed loops keep every edge).", "Retirez les arêtes sélectionnées aux extrémités libres de la sélection (Rétrécir annule ce que "
     "Développer a ajouté; les boucles fermées conservent chaque arête)."},
    {"Edges", "Arêtes"},
    {"Edges mode", "Mode Arêtes"},
    {"Edges mode selects edges of the base level", "Le mode Arêtes sélectionne les arêtes du niveau de base"},
    // --- Tool > Polygon > Extrude (core/PolyExtrude.cpp op labels and help, shown by PanelPolygon.cpp) ---
    {"Extrude", "Extruder"},
    {"Dissolve",
     "Dissoudre"},
    {"Collapse",
     "Effondrer"},
    {"Remove leftover points",
     "Supprimer les points restants"},
    {"Remove the selected edges and keep the surface: the faces on both sides of each edge become one face, and a whole edge loop merges the strip it ran through. Points left with only two edges go too, so a quad mesh stays quads. Borders, UV seams and edges that would leave a hole are left alone and counted. One undo step; the merged faces stay selected.",
     "Supprime les arêtes sélectionnées tout en conservant la surface : les faces de chaque côté d'une arête n'en forment plus qu'une, et toute une boucle d'arêtes fusionne la bande qu'elle traverse. Les points qui ne gardent que deux arêtes disparaissent aussi, afin qu'un maillage en quads reste en quads. Les bordures, les coutures UV et les arêtes qui créeraient un trou sont laissées intactes et comptées. Une seule étape d'annulation ; les faces fusionnées restent sélectionnées."},
    {"Weld all the selected points (or the points of the selected edges or faces) into one point at their centre: close a gap, join two corners, or pull a whole face or edge to a single corner. Faces left with fewer than three corners go. One undo step; the merged point stays selected.",
     "Soude tous les points sélectionnés (ou les points des arêtes ou faces sélectionnées) en un seul point en leur centre : referme un espace, joint deux coins ou ramène toute une face ou une arête à un seul coin. Les faces qui se retrouvent avec moins de trois coins disparaissent. Une seule étape d'annulation ; le point fusionné reste sélectionné."},
    {"Shrink each connected group of selected points to one point at its own centre: every selected edge, or every run of selected faces, becomes a point; groups apart from each other stay apart (Merge joins them into one). Faces left with fewer than three corners go. One undo step.",
     "Réduit chaque groupe connecté de points sélectionnés en un seul point à son propre centre : chaque arête sélectionnée, ou chaque suite de faces sélectionnées, devient un point ; les groupes séparés restent séparés (Fusionner les réunit en un seul). Les faces qui se retrouvent avec moins de trois coins disparaissent. Une seule étape d'annulation."},
    {"Also remove the points the dissolve leaves with only two edges (the straight-through points of a loop). Off: they stay as extra corners of the merged faces.",
     "Supprime aussi les points auxquels la dissolution ne laisse que deux arêtes (les points intermédiaires d'une boucle). Désactivé : ils restent comme coins supplémentaires des faces fusionnées."},
    {"The gizmo's axes follow the surface where the pivot was snapped (Y along the normal) and turn with your rotations, for moving a part along itself. In Polygon mode: the average normal of the selected points, edges or faces, so Move and Scale work along a curved or angled surface (on by default; World: the world's axes).",
     "Les axes du gizmo suivent la surface sur laquelle le pivot a été aimanté (Y le long de la normale) et tournent avec vos rotations, pour déplacer une partie dans son propre axe. En mode Polygone : la normale moyenne des points, arêtes ou faces sélectionnés, afin que Déplacer et Échelle fonctionnent le long d'une surface courbe ou inclinée (activé par défaut ; Monde : les axes du monde)."},
    {"Box select from empty space", "Sélection par boîte depuis le vide"},
    {"Off: a drag from empty space turns the view, as in sculpting (Alt, the right or middle button and Space still navigate too). On, with Lock camera on, or holding Shift (add) or Ctrl (remove): a drag from empty space draws a selection box. A drag that starts on the model always selects. Remembered in the preferences.",
     "Désactivé : un glisser depuis le vide fait tourner la vue, comme en sculpture (Alt, le bouton droit ou central et Espace naviguent aussi). Activé, avec Verrouiller la caméra, ou en maintenant Maj (ajouter) ou Ctrl (retirer) : un glisser depuis le vide trace une boîte de sélection. Un glisser qui commence sur le modèle sélectionne toujours. Mémorisé dans les préférences."},
    {"Auto Face group",
     "Groupe de faces auto"},
    {"Every operation that makes new faces (Extrude walls, Inset rim, Bevel, Span) puts them in one new face group of its own, so one double-click selects them. Off: each keeps its own setting (Inset's rim and Bevel's New face group checkboxes). Remembered in the preferences.",
     "Chaque opération qui crée de nouvelles faces (parois d'Extrusion, bordure d'Incrustation, Biseau, Portée) les place dans un nouveau groupe de faces dédié, afin qu'un double-clic les sélectionne. Désactivé : chacune conserve son propre réglage (les cases à cocher bordure d'Incrustation et Nouveau groupe de faces de Biseau). Mémorisé dans les préférences."},
    {"Inset", "Insérer"},
    {"Individual", "Individuel"},
    {"Even thickness", "Épaisseur régulière"},
    {"Keep shape", "Conserver la forme"},
    {"Close bottom", "Fermer le dessous"},
    {"A whole open patch (a plane, a sheet) gets its back closed, so the result is solid; a selection on a closed Part is unchanged.", "Un patch ouvert entier (un plan, une feuille) voit son dos refermé, le résultat est donc plein ; une sélection sur une Pièce fermée ne change pas."},
    {"Edges along normals", "Arêtes le long des normales"},
    {"Push the selected faces out along their normals (in, with a negative distance) with new side walls, as one region or face by face; selected open border edges extrude into a strip along the surface.", "Extrudez les faces sélectionnées le long de leurs normales (vers l'intérieur avec une distance "
     "négative) avec de nouvelles parois latérales, en une seule région ou face par face; les arêtes "
     "de contour ouvertes sélectionnées s'extrudent en une bande le long de la surface."},
    {"How far out, as a fraction of the Part's size (negative: in).", "Distance vers l'extérieur, en fraction de la taille de la Pièce (négatif: vers l'intérieur)."},
    {"Narrow the cap first by this much (a fraction of the selected region's narrowest width, per region), so the walls slant in.", "Rétrécissez d'abord l'extrémité de cette valeur (une fraction de la largeur la plus étroite de "
     "la région sélectionnée, par région), afin que les parois s'inclinent vers l'intérieur."},
    {"Each face on its own, with a groove between neighbours, instead of the connected region.", "Chaque face individuellement, avec une rainure entre voisines, au lieu de la région connectée."},
    {"Where the selection bends, every face still moves the full distance along its own normal.", "Là où la sélection se courbe, chaque face se déplace toujours de la distance totale le long de "
     "sa propre normale."},
    {"Move the whole region along one direction (its average normal) so it keeps its shape.", "Déplacez l'ensemble de la région dans une seule direction (sa normale moyenne) afin qu'elle "
     "conserve sa forme."},
    {"Edges: the strip stands on the surface instead of extending it.", "Arêtes: la bande se dresse sur la surface au lieu de la prolonger."},
    // --- Tool > Polygon (Polygon mode, PanelPolygon.cpp) ---
    {"By Group", "Par groupe"},
    {"Extend each selected edge to its edge loop: across the quads, on through every vertex with four edges, until it comes back round or meets a pole or a border (a double-click on an edge does the same).", "Étendez chaque arête sélectionnée à sa boucle d'arêtes: à travers les quads, via chaque sommet "
     "à quatre arêtes, jusqu'à boucler ou rencontrer un pôle ou une bordure (un double-clic sur une "
     "arête fait de même)."},
    {"Extend each selected edge to its edge ring: the edges across the quads beside it, on until the ring comes back round or meets a triangle or a border (what an added edge loop would cut through).", "Étendez chaque arête sélectionnée à son anneau d'arêtes: les arêtes à travers les quads "
     "adjacents, jusqu'à ce que l'anneau boucle ou rencontre un triangle ou une bordure (ce qu'une "
     "nouvelle boucle d'arêtes couperait)."},
    {"Extend the selection to the whole face groups the selected faces are in (a double-click on a face does the same).", "Étendez la sélection à l'ensemble des groupes de faces auxquels appartiennent les faces "
     "sélectionnées (un double-clic sur une face fait de même)."},
    {"Model with polygons: select Points, Edges or Faces of the Part on the model (click, Shift adds, Ctrl removes, drag a box; double-click an edge for its loop, a face for its face group), move them with the Transform gizmo and run the operations below on them. For low and medium-density meshes without subdivision or Micro levels. Esc, the button or any brush goes back to sculpting.", "Modélisez avec des polygones: sélectionnez des Points, Arêtes ou Faces de la Pièce sur le "
     "modèle (clic, Shift ajoute, Ctrl supprime, glissez un cadre; double-clic sur une arête pour sa "
     "boucle, sur une face pour son groupe de faces), déplacez-les avec le gizmo Transformer et "
     "appliquez-leur les opérations ci-dessous. Pour les maillages de densité faible à moyenne sans "
     "niveaux de subdivision ou Micro. Esc, le bouton ou n'importe quel pinceau revient à la "
     "sculpture."},
    {"Operations", "Opérations"},
    {"Polygon", "Polygone"},
    {"Polygon mode", "Mode Polygone"},
    {"Polygon mode selects points, edges and faces of the Part to model with", "Le mode Polygone sélectionne les points, arêtes et faces de la Pièce pour modéliser"},
    {"Ring", "Anneau"},
    {"Only within selection", "Uniquement dans la sélection"},
    {"Open Edges", "Ouvertes"},
    {"Select by Angle", "Par angle"},
    {"Select by Angle keeps only the edges among those selected now (e.g. a loop's sharp stretch).", "Sélectionner par angle ne conserve que les arêtes parmi celles actuellement sélectionnées (par "
     "ex. la section nette d'une boucle)."},
    {"Select by Angle takes the edges where the faces on either side meet at more than this many degrees (0 = flat). 30 finds the hard edges of most models; lower finds softer ones too.", "Sélectionner par angle retient les arêtes où les faces de part et d'autre se rejoignent à plus "
     "de ce nombre de degrés (0 = plat). 30 détecte les arêtes vives de la plupart des modèles; une "
     "valeur plus faible détecte aussi les plus douces."},
    {"Select edges of the base level on the model, for edge creases: click an edge, Shift+click adds, Ctrl+click removes, double-click takes its edge loop. A Part with subdivision levels steps down to Level 1 (its base) first. Click the button again to sculpt.", "Sélectionnez les arêtes du niveau de base sur le modèle, pour les plis d'arêtes: cliquez sur "
     "une arête, Shift+clic ajoute, Ctrl+clic supprime, double-clic sélectionne sa boucle d'arêtes. "
     "Une Pièce avec des niveaux de subdivision passe d'abord au Niveau 1 (sa base). Cliquez à "
     "nouveau sur le bouton pour sculpter."},
    {"Select every edge where the faces on either side meet at more than the Angle (30 degrees by default): the hard edges of a model. With Only within selection it keeps just those among the edges selected now.", "Sélectionnez chaque arête où les faces de part et d'autre se rejoignent à plus de l'Angle (30 "
     "degrés par défaut): les arêtes vives d'un modèle. Avec Uniquement dans la sélection, seules "
     "celles parmi les arêtes actuellement sélectionnées sont conservées."},
    {"Select the edges that aren't selected, and drop those that are.", "Sélectionnez les arêtes qui ne sont pas sélectionnées, et désélectionnez celles qui le sont."},
    // --- AI: the first-use notice for online services (PanelAiConsent.cpp, ai/Consent.h) ---
    {"Send to %s?", "Envoyer à %s?"},
    {"What", "Quoi"},
    {"To", "À"},
    {"Pays", "Payeur"},
    {"your brush description and the current brush settings", "la description de votre pinceau et les réglages actuels du pinceau"},
    {"this image (framed, up to 1024 px)", "cette image (cadrée, jusqu'à 1024 px)"},
    {"your description of the model", "votre description du modèle"},
    {"a check that the server answers, then your image or description", "une vérification que le serveur répond, puis votre image ou description"},
    {"Free: Pollinations.ai pays (rate limited), no account", "Gratuit: pris en charge par Pollinations.ai (débit limité), sans compte"},
    {"Free: Hugging Face's shared GPUs (a daily allowance on your account or connection)", "Gratuit: GPU partagés de Hugging Face (quota quotidien sur votre compte ou votre connexion)"},
    {"You: billed per generation to your fal.ai key", "Vous: facturé par génération sur votre clé fal.ai"},
    {"You: billed per generation to your Meshy key", "Vous: facturé par génération sur votre clé Meshy"},
    {"You: billed per generation to your Hyper3D key", "Vous: facturé par génération sur votre clé Hyper3D"},
    {"You: billed to your Anthropic (Claude) key", "Vous: facturé sur votre clé Anthropic (Claude)"},
    {"You: billed to your OpenAI key", "Vous: facturé sur votre clé OpenAI"},
    {"You: billed to your OpenRouter key", "Vous: facturé sur votre clé OpenRouter"},
    {"You: billed to your API key", "Vous : facturé sur votre clé API"},
    {"Whoever runs that server (your key, if you added one)", "La personne gérant ce serveur (votre clé, si vous en avez ajouté une)"},
    {"Whoever runs that ComfyUI server", "La personne gérant ce serveur ComfyUI"},
    {"Your sculpt stays on this computer. Asked once per service; Preferences > AI can revoke it.", "Votre sculpture reste sur cet ordinateur. Demandé une fois par service; Préférences > IA peut "
     "le révoquer."},
    {"Allow", "Autoriser"},
    {"Use local instead", "Utiliser local à la place"},
    {"Set up local", "Configurer en local"},
    {"Looking for a model on this computer...", "Recherche d'un modèle sur cet ordinateur..."},
    {"Runs on this computer: nothing leaves it", "S'exécute sur cet ordinateur: rien ne le quitte"},
    {"No local model found: how to run one (User Guide)", "Aucun modèle local trouvé: comment en exécuter un (Guide de l'utilisateur)"},
    {"Online AI services", "Services d'IA en ligne"},
    {"Before the first request to a service on someone else's computer, SculptForge says what is sent and asks. Models on this computer never ask.", "Avant la première requête à un service sur l'ordinateur de quelqu'un d'autre, SculptForge "
     "indique ce qui est envoyé et demande confirmation. Les modèles sur cet ordinateur ne demandent "
     "jamais."},
    {"Blocked by your studio", "Bloqué par votre studio"},
    {"Allowed by your studio", "Autorisé par votre studio"},
    {"Allowed", "Autorisé"},
    {"Asks first", "Demande confirmation"},
    {"Revoke", "Révoquer"},
    // Voxel Remesh up to 4096 (PanelRetopo.cpp)
    {"Estimate",
     "Estimation"},
    {"About %s triangles",
     "Environ %s triangles"},
    {"About %s triangles, ~%s of memory",
     "Environ %s triangles, ~%s de mémoire"},
    {"About %s triangles, needs ~%s, %s free",
     "Environ %s triangles, nécessite ~%s, %s libre"},
    {"About %s triangles, needs ~%s, %s free (may use swap)",
     "Environ %s triangles, nécessite ~%s, %s libre (peut utiliser le swap)"},
    {"Proceed anyway",
     "Continuer quand même"},
    {"Remesh may use swap",
     "Le remesh peut utiliser le swap"},
    {"This needs about %s; %s is free. It may use swap and be slow.",
     "Nécessite environ %s; %s est libre. Cela peut utiliser le swap et être lent."},
    {"Voxel Remesh at resolution %d makes about %s triangles.",
     "Voxel Remesh à la résolution %d crée environ %s triangles."},
    {"Your work is saved to the recovery copy first. Cancel in Tool > Remesh stops it and the Part stays as it is. This asks every time. A lower Resolution is lighter.",
     "Votre travail est d'abord enregistré dans la copie de récupération. Annuler dans Outil > Remesh "
     "l'interrompt et la Pièce reste telle quelle. Demandé à chaque fois. Une Résolution plus basse "
     "est plus légère."},
    {"About how many triangles Voxel Remesh makes at this Resolution, from the Part's surface area (fine detail smaller than a voxel counts, so a dense scan comes out lower). Above 512 also the memory the remesh needs; in orange when that is more than is free now but could run on swap (slow), in red when the computer can't hold it at all.",
     "Estimation du nombre de triangles générés par Voxel Remesh à cette Résolution, d'après la "
     "superficie de la Pièce (les détails fins plus petits qu'un voxel comptent, donc un scan dense "
     "en donne moins). Au-delà de 512, indique aussi la mémoire nécessaire au remesh; en orange "
     "lorsque cela dépasse la mémoire actuellement libre mais peut tourner sur le swap (lent), en "
     "rouge lorsque l'ordinateur ne peut pas du tout la contenir."},
    {"Voxels across the model, 4 to 4096: higher keeps more detail and makes more triangles (about 4x for each doubling). 4 to 16 gives about 100 to 2,000 triangles to start a sculpt from; a loose piece smaller than a voxel can vanish (the status line says so). The buttons under it jump to Coarse, Medium, Fine and Very fine. The line under the buttons estimates the result. Above 512 a remesh can make tens of millions of triangles and take minutes; it asks once first. If it needs more than the free memory it asks every time (swap makes it slow), and it won't start if the computer can't hold it at all. Ctrl+click or double-click to type a value; Medium goes back to 200.",
     "Voxels sur la largeur du modèle, de 4 à 4096 : une valeur plus élevée conserve plus de détails et génère plus de triangles (environ 4x à chaque doublement). De 4 à 16 donne environ 100 à 2 000 triangles pour démarrer une sculpture ; un morceau détaché plus petit qu'un voxel peut disparaître (la ligne d'état l'indique). Les boutons en dessous passent directement à Grossier, Moyen, Fin et Très fin. La ligne sous les boutons estime le résultat. Au-dessus de 512, un remaillage peut créer des dizaines de millions de triangles et prendre plusieurs minutes ; une confirmation est demandée une première fois. S'il nécessite plus que la mémoire libre, il demande confirmation à chaque fois (le swap le ralentit), et il ne démarrera pas si l'ordinateur ne peut pas du tout le contenir. Ctrl+clic ou double-clic pour saisir une valeur ; Moyen revient à 200."},
    {"High resolution remesh",
     "Remesh haute résolution"},
    {"Voxel Remesh at resolution %d makes about %s triangles and needs about %s of memory (%s free).",
     "Voxel Remesh à la résolution %d crée environ %s triangles et nécessite environ %s de mémoire "
     "(%s libre)."},
    {"It can take a few minutes; Cancel in Tool > Remesh stops it and the Part stays as it is. This won't ask again until the Resolution goes back to 512 or less.",
     "Cela peut prendre quelques minutes; Annuler dans Outil > Remesh l'interrompt et la Pièce reste "
     "telle quelle. Ne demandera plus confirmation tant que la Résolution ne redescend pas à 512 ou "
     "moins."},
    {"Sculpting that many triangles needs a fast computer: Decimate or a lower Resolution makes it lighter.",
     "Sculpter autant de triangles nécessite un ordinateur rapide: Décimer ou une Résolution plus "
     "faible l'allège."},
    // Panels in windows of their own (PanelWindows.cpp)
    {"Back in the main window", "Retour à la fenêtre principale"},
    {"Controls in its own window", "Commandes dans sa propre fenêtre"},
    {"In a window of its own", "Dans sa propre fenêtre"},
    {"Show it", "L'afficher"},
    {"Move Controls to a window of its own, to keep on another monitor. It opens there next time too.", "Déplacez Commandes dans sa propre fenêtre, pour le garder sur un autre écran. Il s'y ouvrira "
     "aussi la prochaine fois."},
    {"Move the guide to a window of its own, to keep on another monitor. It opens there next time too.", "Déplacez le guide dans sa propre fenêtre, pour le garder sur un autre écran. Il s'y ouvrira "
     "aussi la prochaine fois."},
    {"Move this palette to a window of its own, to keep on another monitor or a pen display. Close that window to bring it back. It opens there next time too.", "Déplacez cette palette dans sa propre fenêtre, pour la garder sur un autre écran ou un écran à "
     "stylet. Fermez cette fenêtre pour la réintégrer. Elle s'y ouvrira aussi la prochaine fois."},
    {"Open Controls (every shortcut and gesture) in a window of its own, to keep on another monitor.", "Ouvrez Commandes (tous les raccourcis et gestes) dans sa propre fenêtre, pour le garder sur un "
     "autre écran."},
    {"Open in its own window", "Ouvrir dans sa propre fenêtre"},
    {"Open the User Guide in a window of its own, to keep on another monitor. It opens there next time too.", "Ouvrez le Guide de l'utilisateur dans sa propre fenêtre, pour le garder sur un autre écran. Il "
     "s'y ouvrira aussi la prochaine fois."},
    {"Put this panel back in the main window. Preferences > Saving & Layouts > Reset panel windows puts all of them back.", "Replacez ce panneau dans la fenêtre principale. Préférences > Enregistrement et dispositions > "
     "Réinitialiser les fenêtres de panneau les replace tous."},
    {"Reset panel windows", "Réinitialiser les fenêtres de panneau"},
    {"User Guide in its own window", "Guide de l'utilisateur dans sa propre fenêtre"},
    {"Alt+drag to add or move. Right-click an entry to remove it.", "Alt+glisser pour ajouter ou déplacer. Clic droit sur une entrée pour la supprimer."},
    {"Drop on My Panel to add", "Déposer sur Mon Panneau pour ajouter"},
    {"Drop on My Panel to move, elsewhere to remove", "Déposer sur Mon Panneau pour déplacer, ailleurs pour supprimer"},
    {"Drop on My Panel or a shelf to add", "Déposer sur Mon Panneau ou une étagère pour ajouter"},
    {"Drop on My Panel or a shelf to move, elsewhere to remove", "Déposer sur Mon Panneau ou une étagère pour déplacer, ailleurs pour supprimer"},
    {"Hold Alt and drag a button, or a section's title, from any palette into this panel. Right-click an entry to remove it.", "Maintenez Alt et faites glisser un bouton, ou le titre d'une section, depuis n'importe quelle "
     "palette dans ce panneau. Clic droit sur une entrée pour la supprimer."},
    {"My Panel", "Mon Panneau"},
    {"Add to My Panel", "Ajouter à Mon Panneau"},
    {"Add to the top shelf", "Ajouter à l'étagère supérieure"},
    {"Add to the left shelf", "Ajouter à l'étagère de gauche"},
    {"Add to the right shelf", "Ajouter à l'étagère de droite"},
    {"Add to the bottom shelf", "Ajouter à l'étagère inférieure"},
    {"Remove from My Panel", "Retirer de Mon Panneau"},
    {"Your own panel, floating at the cursor: the buttons, controls and sections you dragged into it (hold Alt and drag from any palette). Press the key again, or Esc, to close it. It is also a palette (Edit > My Panel) for a tray, and can be moved to a window of its own.", "Votre propre panneau, flottant sous le curseur: les boutons, commandes et sections que vous y "
     "avez glissés (maintenez Alt et glissez depuis n'importe quelle palette). Appuyez à nouveau sur "
     "la touche, ou Esc, pour le fermer. C'est également une palette (Édition > Mon Panneau) pour un "
     "panneau latéral, et il peut être déplacé dans sa propre fenêtre."},
    {"Add images...",
     "Ajouter des images..."},
    {"Adjust Reference",
     "Ajuster la référence"},
    {"Behind the model: centred, 80% of the view's height. In the scene: just behind the model, as tall as it. Both back to the image's own proportions.",
     "Derrière le modèle: centré, 80% de la hauteur de la vue. Dans la scène: juste derrière le "
     "modèle, de la même hauteur que lui. Tous deux rétablis aux proportions d'origine de l'image."},
    {"Embed",
     "Intégrer"},
    {"Embed in the project",
     "Intégrer dans le projet"},
    {"Flip across",
     "Retourner horizontalement"},
    {"Flip up/down",
     "Retourner verticalement"},
    {"Front reference image",
     "Image de référence avant"},
    {"Front + side...",
     "Avant + côté..."},
    {"GPU memory",
     "Mémoire GPU"},
    {"GPU memory %.1f MB",
     "Mémoire GPU %.1f MB"},
    {"Handles on the selected reference image: drag inside it to move it, a corner to scale it (Shift keeps its proportions). Arrow keys move it, - and = scale it. Click another one to adjust that. Enter or Esc goes back to sculpting.",
     "Poignées sur l'image de référence sélectionnée: faites glisser à l'intérieur pour la déplacer, "
     "un coin pour la mettre à l'échelle (Shift conserve ses proportions). Les touches fléchées la "
     "déplacent, - et = la mettent à l'échelle. Cliquez sur une autre pour l'ajuster. Enter ou Esc "
     "revient à la sculpture."},
    {"Hide every reference image, or show them again.",
     "Masquer chaque image de référence, ou les réafficher."},
    {"How strongly the reference image shows over what is behind it.",
     "Intensité avec laquelle l'image de référence apparaît sur ce qui se trouve derrière elle."},
    {"Locked, Adjust leaves it where it is.",
     "Verrouillée, Ajuster la laisse là où elle est."},
    {"Mirror the image left to right.",
     "Créer une copie miroir de l'image de gauche à droite."},
    {"Mirror the image top to bottom.",
     "Créer une copie miroir de l'image de haut en bas."},
    {"(missing)",
     "(manquant)"},
    {"(invalid image)",
     "(image non valide)"},
    {"linked:",
     "lié:"},
    {"Not found:",
     "Introuvable:"},
    {"Off, the reference shows only in this view: renders, exports, project thumbnails and the timelapse leave it out.",
     "Désactivé, la référence s'affiche uniquement dans cette vue: les rendus, les exports, les "
     "vignettes de projet et le timelapse ne l'incluent pas."},
    {"Pictures that stay in the view while you sculpt, to match against: behind the model, or as a plane at its front, side or top. They never take strokes. Dropping an image on the window while this section shows adds it too.",
     "Images qui restent dans la vue pendant que vous sculptez, comme référence: derrière le modèle, "
     "ou sous forme de plan devant, sur le côté ou au-dessus. Elles ne reçoivent jamais de traits. "
     "Déposer une image sur la fenêtre lorsque cette section est affichée l'ajoute également."},
    {"Pictures to sculpt against: behind the model, or planes at its front, side or top. Drop images on the window while this shows.",
     "Images de référence pour sculpter: derrière le modèle, ou plans devant, sur le côté ou "
     "au-dessus. Déposez des images sur la fenêtre lorsque cette section est affichée."},
    {"Reference image",
     "Image de référence"},
    {"Stamp view",
     "Figer la vue"},
    {"Clear all",
     "Tout effacer"},
    {"Frozen views",
     "Vues figées"},
    {"Take every frozen view off the canvas.",
     "Retire toutes les vues figées du canevas."},
    {"Freeze this view as a picture beside the model, turn, and freeze another to compare angles.",
     "Figez cette vue en une image à côté du modèle, tournez, puis figez-en une autre pour comparer les angles."},
    {"%d of %d frozen, %.1f MB of pictures",
     "%d sur %d figées, %.1f Mo d'images"},
    {"Freeze the current view as a flat picture down the edge of the canvas. Turn the model and stamp again to compare angles side by side. At most four: the oldest goes. Pictures only, no extra mesh memory; they are not saved with the project.",
     "Fige la vue actuelle en une image plate au bord du canevas. Tournez le modèle et figez à nouveau pour comparer les angles côte à côte. Quatre au maximum : la plus ancienne disparaît. Des images seulement, aucune mémoire de maillage en plus ; elles ne sont pas enregistrées avec le projet."},
    {"Reference images",
     "Images de référence"},
    {"Save the image inside the project, so it opens anywhere. Off, the project keeps only the file's path (a smaller project; the image must stay where it is).",
     "Enregistrez l'image dans le projet afin qu'elle s'ouvre partout. Désactivé, le projet ne "
     "conserve que le chemin du fichier (projet plus petit; l'image doit rester à son emplacement)."},
    {"Show in renders",
     "Afficher dans les rendus"},
    {"Show or hide this shelf on its own. Tab over a shelf hides it; its tab on the canvas edge brings it back.",
     "Affichez ou masquez cette étagère séparément. Tab au-dessus d'une étagère la masque; son onglet au bord de la toile la ramène."},
    {"Show or hide this reference image.",
     "Affichez ou masquez cette image de référence."},
    {"Show Reference Images",
     "Afficher les images de référence"},
    {"Side reference image",
     "Image de référence latérale"},
    {"Take this reference image off the view.",
     "Retirez cette image de référence de la vue."},
    {"Two images, a front and a side view: each a plane in the scene behind the model, the same height, so the front shows in the Front view and the side in the Right view.",
     "Deux images, une vue de face et une de côté: chacune sous forme de plan dans la scène derrière "
     "le modèle, à la même hauteur, afin que la face s'affiche dans la vue Face et le côté dans la "
     "vue Droite."},
    {"What the reference images' textures take on the graphics card. Images over 4096 pixels are scaled down when they load.",
     "Mémoire occupée par les textures des images de référence sur la carte graphique. Les images de "
     "plus de 4096 pixels sont réduites lors de leur chargement."},
    // --- The command line of the F3 search (CommandBar.cpp) ---
    {"Search, or say what you want: clay 40, mirror x", "Recherchez, ou indiquez ce que vous souhaitez: clay 40, mirror x"},
    {"%s - type a number", "%s - saisissez un nombre"},
    {"%s - name a Part, or say all", "%s - nommez une Pièce, ou indiquez all"},
    {"%s - about %s triangles", "%s - environ %s triangles"},
    {"%s - %s voxels", "%s - %s voxels"},
    {"Hide all", "Masquer tout"},
    {"Hide all except %s", "Masquer tout sauf %s"},
    {"Hide %s", "Masquer %s"},
    {"Show all except %s", "Afficher tout sauf %s"},
    {"Show only %s", "Afficher uniquement %s"},
    {"Show %s", "Afficher %s"},
    {"Isolate", "Isoler"},
    {"Isolate %s", "Isoler %s"},
    // View shadows and AO (PanelView.cpp)
    {"AO softness", "Douceur de l'AO"},
    {"AO strength", "Intensité de l'AO"},
    {"Ambient occlusion", "Occlusion ambiante"},
    {"Creases and hollows darken where the light around the model can't reach. Auto: on when the graphics card has room for it (Standard tier and up).", "Les plis et creux s'assombrissent là où la lumière autour du modèle ne peut pas atteindre. "
     "Auto: activé lorsque la carte graphique a la capacité nécessaire (niveau Standard et supérieur)."},
    {"How dark the occlusion gets.", "Niveau d'assombrissement de l'occlusion."},
    {"How soft and wide the occlusion looks.", "Douceur et étendue de l'occlusion."},
    {"How soft the shadows' edges are.", "Douceur des contours des ombres."},
    {"Add a fill light: cool and soft, from the right, to lift the dark side.", "Ajoutez une lumière de remplissage: froide et douce, depuis la droite, pour déboucher le côté "
     "sombre."},
    {"Add a key light: warm, from the upper left in front; it casts the view's shadows.", "Ajoutez une lumière principale: chaude, depuis l'avant en haut à gauche; elle projette les "
     "ombres de la vue."},
    {"Add a rim light: from behind and above, along the silhouette.", "Ajoutez une lumière de contour: depuis l'arrière et le haut, le long de la silhouette."},
    {"Drag on the ball to move the light around the model (the dot is the light; past the edge it goes round the back and shows as a ring); double-click puts it back where the material has it. Lit Sphere and studio shading.", "Faites glisser sur la sphère pour déplacer la lumière autour du modèle (le point est la "
     "lumière; au-delà du bord, il passe derrière et apparaît comme un anneau); un double-clic la "
     "replace selon le matériau. Ombrage Lit Sphere et studio."},
    {"Drag on the ball to move this light around the model (the dot is the light; past the edge it goes round the back and shows as a ring); double-click puts it back where its role starts.", "Faites glisser sur la sphère pour déplacer cette lumière autour du modèle (le point est la "
     "lumière; au-delà du bord, il passe derrière et apparaît comme un anneau); un double-clic la "
     "replace à sa position initiale."},
    {"Fill light", "Lumière de remplissage"},
    {"Four lights at most: remove one to add another.", "Quatre lumières au maximum: supprimez-en une pour en ajouter une autre."},
    {"How bright this light is. With several lights, the brightest one's intensity is the total they share.", "Luminosité de cette lumière. Avec plusieurs lumières, l'intensité de la plus brillante "
     "correspond au total partagé."},
    {"How dark the shadows get: 1 is the light's own share, towards 2 they deepen to black.", "Obscurité des ombres: 1 correspond à la part propre de la lumière, vers 2 elles s'assombrissent "
     "jusqu'au noir."},
    {"Key light", "Lumière principale"},
    {"Lights", "Lumières"},
    {"Rim light", "Lumière de contour"},
    {"Shadow strength", "Intensité des ombres"},
    {"Shadow strength %.2f", "Intensité des ombres %.2f"},
    {"Take this light away.", "Retirez cette lumière."},
    {"The light's colour: warm for a key, cool for a fill, white for a rim.", "Couleur de la lumière: chaude pour une principale, froide pour un remplissage, blanche pour un "
     "contour."},
    {"The view's cast shadows come from this light (Shadows & AO on). One light at most casts them: ticking it here takes them over; with none ticked they come from the material's light or the environment, as before.", "Les ombres portées de la vue proviennent de cette lumière (Ombres & AO activés). Une seule "
     "lumière au maximum les projette: la cocher ici lui en confie le rôle; si aucune n'est cochée, "
     "elles proviennent de la lumière du matériau ou de l'environnement, comme auparavant."},
    {"Up to four lights of your own on top of the material's light or the PBR environment: a Key (the main light; it starts with the view's shadows), a Fill (soft, from the other side) and a Rim (from behind, along the edges). Each has a direction pad, a colour, an intensity and a Shadows tick (one light casts them). Together they add one light's worth of exposure: a second light shares it with the first instead of piling on, up to the strongest light's own intensity. Saved in the project.", "Jusqu'à quatre lumières personnalisées en plus de la lumière du matériau ou de l'environnement "
     "PBR: une Principale (la lumière maîtresse; elle gère initialement les ombres de la vue), un "
     "Remplissage (doux, du côté opposé) et un Contour (depuis l'arrière, le long des contours). "
     "Chacune possède un pavé directionnel, une couleur, une intensité et une case Ombres (une seule "
     "lumière les projette). Ensemble, elles ajoutent l'équivalent de l'exposition d'une lumière: une "
     "seconde lumière la partage avec la première au lieu de s'y ajouter, jusqu'à l'intensité de la "
     "lumière la plus forte. Enregistré dans le projet."},
    {"Shadow softness", "Douceur des ombres"},
    {"Shadows", "Ombres"},
    {"Shadows & AO", "Ombres & AO"},
    {"Shadows and ambient occlusion with the Lit Sphere and studio shading too, not only in the PBR view.", "Ombres et occlusion ambiante avec l'ombrage Lit Sphere et studio également, pas seulement dans "
     "la vue PBR."},
    {"Shadows cast by the key light: the nose on the cheek, the brow over the eyes. Auto: on when the graphics card has room for them (Standard tier and up). They step aside while you orbit or sculpt if the frame needs it.", "Ombres portées par la lumière principale: le nez sur la joue, l'arcade au-dessus des yeux. "
     "Auto: activé lorsque la carte graphique a la capacité nécessaire (niveau Standard et "
     "supérieur). Elles se désactivent lors des rotations orbitales ou de la sculpture si la "
     "fréquence d'affichage le requiert."},
    {"With Lit Sphere shading", "Avec ombrage Lit Sphere"},
    {"Recommended models",
     "Modèles recommandés"},
    {"Get a free token",
     "Obtenir un jeton gratuit"},
    {"Get a key",
     "Obtenir une clé"},
    {"Billed to your own account, at the provider's list price (it can change).",
     "Facturé sur votre propre compte, au tarif public du fournisseur (susceptible de changer)."},
    {"Sharp, clean shapes with fine detail.",
     "Formes nettes et précises avec des détails fins."},
    {"Clean geometry. Not licensed in the EU, UK or South Korea.",
     "Géométrie propre. Non concédé sous licence dans l'UE, au Royaume-Uni ou en Corée du Sud."},
    {"The most photographic look.",
     "Le rendu le plus photographique."},
    {"Shared GPUs with a daily allowance: no key, no account.",
     "GPU partagés avec quota quotidien: sans clé ni compte."},
    {"The fastest free one; works from text too.",
     "Le plus rapide des gratuits; fonctionne aussi à partir de texte."},
    {"The best detail; needs a Hugging Face PRO token.",
     "Le meilleur détail ; nécessite un jeton Hugging Face PRO."},
    {"Switched off",
     "Désactivé"},
    {"May be slow to start",
     "Le démarrage peut être lent"},
    {"Tripo (direct) - paid, your key",
     "Tripo (direct) - payant, votre clé"},
    {"Tripo v3.1 (H3.1) - recommended",
     "Tripo v3.1 (H3.1) - recommandé"},
    {"Tripo v3.0",
     "Tripo v3.0"},
    {"Off until you add your own key from your Tripo account (developers.tripo3d.ai).",
     "Désactivé jusqu'à ce que vous ajoutiez votre propre clé depuis votre compte Tripo "
     "(developers.tripo3d.ai)."},
    {"Sends your image or description to Tripo (openapi.tripo3d.ai), which builds the shape. About $0.20 a picture and $0.10 a description, billed to your Tripo account.",
     "Envoie votre image ou description à Tripo (openapi.tripo3d.ai), qui génère la forme. Environ "
     "$0.20 par image et $0.10 par description, facturés sur votre compte Tripo."},
    {"Choose another model, or a paid service from the Recommended list.",
     "Choisissez un autre modèle, ou un service payant dans la liste Recommandé."},
    {"You: billed per generation to your Tripo key",
     "Vous: facturé par génération sur votre clé Tripo"},
    {"Start from an image, then make it yours.",
     "Partez d'une image, puis appropriez-vous-la."},
    {"List prices as of %s; they may change.",
     "Tarifs publics au %s; susceptibles de changer."},
    {"About 2 minutes and 20 credits a picture (10 for text). Fast and good all-round.",
     "Environ 2 minutes et 20 crédits par image (10 pour le texte). Rapide et polyvalent."},
    {"Best results: a single object on a plain or transparent background.",
     "Meilleurs résultats: un seul objet sur fond uni ou transparent."},
    // --- Circle shapes (#213) ---
    {"Draw from corner", "Dessiner depuis le coin"},
    {"Keep round", "Garder circulaire"},
    {"Always a perfect circle. Shift while dragging flips it for that drag (Select and Cut already hold Shift: letting go of it flips).", "Toujours un cercle parfait. Shift pendant le glissement inverse pour ce glissement (Select et "
     "Cut maintiennent déjà Shift: le relâcher inverse)."},
    {"The press and the cursor are opposite corners of the circle's box, not its centre. Cut Circle: Alt at the press turns it on for one drag.", "L'appui et le curseur forment des coins opposés de la boîte du cercle, non son centre. Cut "
     "Circle: Alt à l'appui l'active pour un glissement."},
    {"Ctrl+Shift+drag a circle from its centre (Alt at the press: from a corner): Away cuts a round hole through the Part, In a pocket Depth deep, Add a round boss, Clip presses what lies outside it onto its rim. Let go of Shift while dragging to keep it round.", "Ctrl+Shift+glisser un cercle depuis son centre (Alt à l'appui: depuis un coin): Away découpe un "
     "trou circulaire à travers la Pièce, In une cavité de profondeur Depth, Add un bossage arrondi, "
     "Clip plaque ce qui se trouve à l'extérieur sur son bord. Relâchez Shift pendant le glissement "
     "pour garder la forme circulaire."},
    {"Ctrl+Shift+drag a circle from its centre to keep what's inside and hide the rest; add Alt to hide the inside. Let go of Shift while dragging to keep it round.", "Ctrl+Shift+glisser un cercle depuis son centre pour conserver ce qui est à l'intérieur et "
     "masquer le reste; ajoutez Alt pour masquer l'intérieur. Relâchez Shift pendant le glissement "
     "pour garder la forme circulaire."},
    {"Ctrl+drag a circle from its centre and masks everything inside it; Ctrl+Alt+drag unmasks. Shift while dragging keeps it round; drag from a corner with the option in Tool > Masking. The far side is included.", "Ctrl+glisser un cercle depuis son centre masque tout ce qui est à l'intérieur; Ctrl+Alt+glisser "
     "démasque. Shift pendant le glissement garde la forme circulaire; glissez depuis un coin avec "
     "l'option dans Outil > Masking. La face arrière est incluse."},
    // --- Python scripting (app/Python.h, PanelPython.cpp, Console.cpp) ---
    {"A Python script can do anything a program on this computer can. Only run scripts you trust. Scripts run only when you run them, or at start-up if you tick one below; nothing you open can start one.",
     "Un script Python peut faire tout ce qu'un programme peut faire sur cet ordinateur. N'exécutez "
     "que des scripts de confiance. Les scripts ne s'exécutent que lorsque vous les lancez, ou au "
     "démarrage si vous en cochez un ci-dessous; aucun élément ouvert ne peut en démarrer un."},
    {"Commands",
     "Commandes"},
    {"Enable Python scripts",
     "Activer les scripts Python"},
    {"Lets the console and the Scripts folder run Python. A Python script is a program: it can do anything you can on this computer (files, network, other programs). Only run scripts you trust. Off by default.",
     "Permet à la console et au dossier Scripts d'exécuter Python. Un script Python est un programme: "
     "il peut faire tout ce que vous pouvez faire sur cet ordinateur (fichiers, réseau, autres "
     "programmes). N'exécutez que des scripts de confiance. Désactivé par défaut."},
    {"Open Scripts folder",
     "Ouvrir le dossier Scripts"},
    {"Put .py files in the Scripts folder (Preferences > Scripts) to list them here.",
     "Placez les fichiers .py dans le dossier Scripts (Préférences > Scripts) pour les lister ici."},
    {"Python scripts",
     "Scripts Python"},
    {"Python, such as  sf.run('remesh', resolution=200)   or   print(doc.parts)",
     "Python, tel que  sf.run('remesh', resolution=200)   ou   print(doc.parts)"},
    {"Scripts",
     "Scripts"},
    {"The .py files in this folder are listed under File > Script. Packages you install into its site-packages folder can be imported.",
     "Les fichiers .py de ce dossier sont listés sous Fichier > Script. Les paquets installés dans "
     "son dossier site-packages peuvent être importés."},
    {"Run at start-up",
     "Exécuter au démarrage"},
    {"Ticked scripts run each time SculptForge starts (with Python on), so the buttons and panels they add are there. A script that changed doesn't run until you tick it again.",
     "Les scripts cochés s'exécutent à chaque démarrage de SculptForge (avec Python activé), afin que "
     "les boutons et panneaux ajoutés soient présents. Un script ayant changé ne s'exécute pas tant "
     "que vous ne le cochez pas à nouveau."},
    {"Trust this version",
     "Faire confiance à cette version"},
    {"changed, didn't run",
     "modifié, non exécuté"},
    {"The script changed since you chose to run it at start-up, so it didn't run. Look at what changed; if you trust it, this runs it at start-up from now on (it doesn't run it now).",
     "Le script a changé depuis que vous avez choisi de l'exécuter au démarrage, il n'a donc pas été "
     "exécuté. Examinez les modifications; si vous lui faites confiance, ceci l'exécutera au "
     "démarrage désormais (cela ne l'exécute pas maintenant)."},
    // --- PanelRenderBridge.cpp (tools/i18n/coverage.py) ---
    {"Changed since you confirmed it",
     "Modifié depuis votre confirmation"},
    {"Choose Editor...",
     "Choisir l'éditeur..."},
    {"Choose Folder...",
     "Choisir le dossier..."},
    {"Choose Helper...",
     "Choisir l'utilitaire..."},
    {"Choose the image editor finished stills open in: any program.",
     "Choisissez l'éditeur d'images dans lequel s'ouvrent les images fixes rendues: n'importe quel "
     "programme."},
    {"Choose the program that renders: OpenUSD's usdrecord (from your USD install, a USD Python bundle or your studio's tools). It runs as its own program with the renderers your USD install finds.",
     "Choisissez le programme qui effectue le rendu: usdrecord d'OpenUSD (depuis votre installation "
     "USD, un bundle Python USD ou les outils de votre studio). Il s'exécute comme un programme "
     "autonome avec les moteurs de rendu détectés par votre installation USD."},
    {"Choose where finished stills are kept.",
     "Choisissez l'emplacement où sont conservées les images fixes."},
    {"Default",
     "Par défaut"},
    {"Format",
     "Format"},
    {"Height of the still in pixels (from the view's shape while Match view is on).",
     "Hauteur de l'image fixe en pixels (d'après les proportions de la vue quand Match view est activé)."},
    {"Image editor",
     "Éditeur d'images"},
    {"Key, fill and rim lights that turn with the camera, and a soft white sky. Off: the renderer's own camera light.",
     "Lumières principale, de remplissage et de contour qui tournent avec la caméra, et un ciel blanc "
     "doux. Désactivé: la lumière de caméra propre au moteur de rendu."},
    {"Looking for renderers...",
     "Recherche de moteurs de rendu..."},
    {"Match view",
     "Adapter à la vue"},
    {"Open each finished still in your image editor (Preferences > Render bridge).",
     "Ouvrez chaque image fixe rendue dans votre éditeur d'images (Préférences > Render bridge)."},
    {"Open in Image Editor",
     "Ouvrir dans l'éditeur d'images"},
    {"Open in editor when done",
     "Ouvrir dans l'éditeur à la fin"},
    {"Open stills with your system's default program for images.",
     "Ouvrez les images fixes avec le programme par défaut de votre système pour les images."},
    {"Open the folder the stills are kept in.",
     "Ouvrez le dossier où sont conservées les images fixes."},
    {"Open the still in the image editor chosen in Preferences > Render bridge (else your system's default).",
     "Ouvrez l'image fixe dans l'éditeur d'images choisi dans Préférences > Render bridge (sinon "
     "celui par défaut de votre système)."},
    {"PNG for previews; EXR (linear, high dynamic range) for compositing.",
     "PNG pour les aperçus; EXR (linéaire, haute dynamique) pour le compositing."},
    {"Render a still from this view with a renderer you have installed (any Hydra render delegate your USD tools find), then see it here, keep it and open it in your image editor.",
     "Rendez une image fixe depuis cette vue avec un moteur de rendu installé (tout délégué de rendu "
     "Hydra détecté par vos outils USD), puis visualisez-la ici, conservez-la et ouvrez-la dans votre "
     "éditeur d'images."},
    {"Render bridge",
     "Render bridge"},
    {"Render helper",
     "Utilitaire de rendu"},
    {"Render the visible Parts from the current view with the chosen renderer.",
     "Rendez les Pièces visibles depuis la vue actuelle avec le moteur de rendu choisi."},
    {"Render with... (preview)",
     "Rendre avec... (aperçu)"},
    {"Renderer",
     "Moteur de rendu"},
    {"Rendering %d:%02d",
     "Rendu %d:%02d"},
    {"Renders folder",
     "Dossier des rendus"},
    {"Renders go through a render helper you already have: OpenUSD's usdrecord, with any Hydra renderer your USD install finds. Choose it once:",
     "Les rendus passent par un utilitaire de rendu déjà installé: usdrecord d'OpenUSD, avec tout "
     "moteur de rendu Hydra détecté par votre installation USD. Choisissez-le une fois:"},
    {"Save a copy of the still somewhere else.",
     "Enregistrez une copie de l'image fixe ailleurs."},
    {"SculptForge runs this program as a separate process to render, with the renderers your USD install finds. Only use one you trust.",
     "SculptForge exécute ce programme dans un processus distinct pour le rendu, avec les moteurs de "
     "rendu détectés par votre installation USD. N'en utilisez qu'un de confiance."},
    {"Show Folder",
     "Afficher le dossier"},
    {"Stop the render.",
     "Arrêter le rendu."},
    {"Studio light",
     "Éclairage de studio"},
    {"System Default",
     "Par défaut du système"},
    {"The Hydra renderers your render helper finds (its own plugin paths). Default is the helper's own (the fast preview renderer that comes with OpenUSD).",
     "Les moteurs de rendu Hydra détectés par votre utilitaire de rendu (ses propres chemins de "
     "plug-ins). Par défaut correspond à celui de l'utilitaire (le moteur d'aperçu rapide fourni avec "
     "OpenUSD)."},
    {"The render helper changed",
     "L'utilitaire de rendu a changé"},
    {"The still has the viewport's shape; off: the width and height you type.",
     "L'image fixe prend les proportions de la vue; désactivé: la largeur et la hauteur saisies."},
    {"This file is different from the one you confirmed (an update, or something replaced it). SculptForge runs it only if you say so.",
     "Ce fichier est différent de celui que vous avez confirmé (une mise à jour ou un remplacement). "
     "SculptForge ne l'exécute que si vous l'autorisez."},
    {"Turned off by your studio's policy",
     "Désactivé par la politique de votre studio"},
    {"Use Found",
     "Utiliser l'élément trouvé"},
    {"Use This Helper",
     "Utiliser cet utilitaire"},
    {"Use the usdrecord found on your PATH (you confirm it before it runs).",
     "Utilisez le usdrecord trouvé dans votre PATH (vous le confirmez avant son exécution)."},
    {"Use this render helper?",
     "Utiliser cet utilitaire de rendu?"},
    {"Width",
     "Largeur"},
    {"Width of the still in pixels.",
     "Largeur de l'image fixe en pixels."},
    {"not set up",
     "non configuré"},
    {"system default",
     "par défaut du système"},
    {"Freehand",
     "Main levée"},
    {"Points",
     "Points"},
    {"Straight",
     "Rectiligne"},
    {"Line",
     "Ligne"},
    {"Next line",
     "Ligne suivante"},
    {"Snap points to surface",
     "Magnétiser les points sur la surface"},
    {"Cut with tube",
     "Couper avec le tube"},
    {"Make this tube a cutter: the Part it lies on is shown with the tube carved out (Boolean Subtract), and the cut follows every edit of the tube's points, radii and shape. Unlike Result > Subtract the tube stays a tube, so you can keep reshaping the cut. Click again to stop cutting. Make Boolean Mesh keeps the result as a Part.",
     "Transforme ce tube en outil de découpe : la Pièce sur laquelle il repose s'affiche creusée par le tube (Boolean Soustraire), et la découpe suit chaque modification des points, des rayons et de la forme du tube. Contrairement à Résultat > Soustraire, le tube reste un tube, ce qui vous permet de continuer à remodeler la découpe. Cliquez à nouveau pour arrêter la découpe. Créer le maillage booléen conserve le résultat en tant que Pièce."},
    {"The cut is approximate: the Boolean fell back to voxels. A tube that folds over itself at a tight bend (or a Part that isn't closed) does this: move the tube's points apart or make it thinner there.",
     "La découpe est approximative : le Boolean est passé aux voxels. Un tube qui se replie sur lui-même dans un virage serré (ou une Pièce qui n'est pas fermée) en est la cause : écartez les points du tube ou amincissez-le à cet endroit."},
    {"(%d selected)",
     "(%d sélectionnés)"},
    {"Drag to draw: the stroke becomes the tube or curve, smoothed and simplified into points.",
     "Faites glisser pour dessiner: le trait devient le tube ou la courbe, lissé et simplifié en points."},
    {"Click to place points one by one: each click adds a point to the curve being built, on the model where Snap to surfaces finds it. Enter, Next line, Esc or Draw Tube off ends the line; the next click starts a new one.",
     "Cliquez pour placer des points un par un: chaque clic ajoute un point à la courbe en cours de "
     "création, sur le modèle là où Snap to surfaces le détecte. Enter, Ligne suivante, Esc ou Draw "
     "Tube désactivé termine la ligne; le clic suivant en commence une nouvelle."},
    {"End the curve being built: the next click starts a new one (Enter does the same).",
     "Terminez la courbe en cours de création: le clic suivant en commence une nouvelle (Enter a le "
     "même effet)."},
    {"A smooth curve through the points (for new tubes and curves, and the active one). Switching keeps the points.",
     "Une courbe lisse reliant les points (pour les nouveaux tubes et courbes, ainsi que l'élément "
     "actif). Changer conserve les points."},
    {"Straight spans between the points with sharp corners, a polyline (for new tubes and curves, and the active one). Switching keeps the points.",
     "Segments rectilignes entre les points avec des angles nets, une polyligne (pour les nouveaux "
     "tubes et courbes, ainsi que l'élément actif). Changer conserve les points."},
    {"Put the selected points (or all of them) on the nearest surface of the other visible Parts: a curve lies on it, a tube half sunk in. One undo step. With Snap to surfaces on, a curve's dot dragged over a Part lands on it too.",
     "Placez les points sélectionnés (ou tous) sur la surface la plus proche des autres Pièces "
     "visibles: une courbe repose dessus, un tube s'y enfonce à moitié. Une étape d'annulation. Avec "
     "Snap to surfaces activé, un point de courbe glissé sur une Pièce s'y plaque également."},
    {"Delete the selected points (orange; Shift+click selects several). Alt+click a point does the same.",
     "Supprimez les points sélectionnés (orange; Shift+clic en sélectionne plusieurs). Alt+clic sur "
     "un point a le même effet."},
    {"Shift+click dots to select several; Move, Scale and Rotate (W, E, R) work on them.",
     "Shift+clic sur les points pour en sélectionner plusieurs; Move, Scale et Rotate (W, E, R) "
     "agissent dessus."},
    {"Hold Alt and drag a button, a slider, a checkbox or a section's title from any palette into this panel. Right-click an entry to remove it.", "Maintenez Alt et faites glisser un bouton, un curseur, une case à cocher ou un titre de section "
     "depuis n'importe quelle palette dans ce panneau. Clic droit sur une entrée pour la retirer."},
    {"(not shown now)", "(non affiché actuellement)"},
    {"Its palette does not show this control right now (it depends on the Part or the mode). It comes back when it does.", "Sa palette n'affiche pas cette commande actuellement (cela dépend de la Pièce ou du mode). Elle "
     "réapparaîtra dès que ce sera le cas."},
    {"Triangle count", "Nombre de triangles"},
    {"How many triangles the active Part has at its current level. Hold Alt and drag it into My Panel to keep it in view.", "Nombre de triangles de la Pièce active à son niveau actuel. Maintenez Alt et faites-le glisser "
     "dans My Panel pour le garder en vue."},
    {"Subdivision levels", "Niveaux de subdivision"},
    {"The level you are on, how many the Part has, and the triangles of the lowest and highest. Hold Alt and drag it into My Panel to keep it in view.", "Le niveau actuel, le nombre dont dispose la Pièce, et les triangles du plus bas et du plus "
     "haut. Maintenez Alt et faites-le glisser dans My Panel pour le garder en vue."},
    // Tool > Scatter (PanelScatter.cpp)
    {"Another seed gives another random scatter with the same settings.",
     "Une autre graine produit une dispersion aléatoire différente avec les mêmes réglages."},
    {"Copies",
     "Copies"},
    {"Count",
     "Nombre"},
    {"Count %d",
     "Nombre %d"},
    {"Each copy becomes its own Part (up to 500). Off: all of them are one Part, each copy its own face group.",
     "Chaque copie devient sa propre Pièce (jusqu'à 500). Désactivé: toutes forment une seule Pièce, "
     "chaque copie ayant son propre groupe de faces."},
    {"Each copy gets a random size between these two (1 = the piece's own size).",
     "Chaque copie reçoit une taille aléatoire entre ces deux valeurs (1 = taille propre de la pièce)."},
    {"Each copy is turned about its up side by a random angle up to this either way (180: any way round).",
     "Chaque copie pivote autour de son axe vertical selon un angle aléatoire allant jusqu'à cette "
     "valeur dans les deux sens (180: orientation quelconque)."},
    {"Each copy leans off the surface by a random angle up to this.",
     "Chaque copie s'incline par rapport à la surface selon un angle aléatoire allant jusqu'à cette "
     "valeur."},
    {"Each copy stands along the surface where it sits (its up side along the surface's normal). Off: every copy stays upright, as the piece was made.",
     "Chaque copie se dresse selon la surface où elle repose (son axe vertical le long de la normale "
     "de la surface). Désactivé: chaque copie reste droite, telle que la pièce a été créée."},
    {"Follow the surface",
     "Suivre la surface"},
    {"How many copies to scatter.",
     "Nombre de copies à disperser."},
    {"Keep apart",
     "Maintenir séparé"},
    {"Keep it",
     "Conserver"},
    {"Keeps the copies' boxes apart, so long or flat pieces pack close. Off: a round space around each copy (looser, more even gaps).",
     "Maintient les boîtes des copies séparées afin que les pièces longues ou plates se resserrent. "
     "Désactivé: un espace circulaire autour de chaque copie (espaces plus larges et réguliers)."},
    {"Keeps this Scatter as it is: the settings no longer change it.",
     "Conserve ce Scatter tel quel: les réglages ne le modifient plus."},
    {"Lie flat",
     "Poser à plat"},
    {"Only the masked area",
     "Uniquement la zone masquée"},
    {"Piece",
     "Pièce"},
    {"Random tilt",
     "Inclinaison aléatoire"},
    {"Random turn",
     "Rotation aléatoire"},
    {"Scatter only where the active Part is masked (mask it first: Ctrl+drag), not over all of it.",
     "Disperser uniquement là où la Pièce active est masquée (masquez-la d'abord: Ctrl+glisser), pas "
     "sur l'ensemble."},
    {"Scatters the copies over the active Part as a new Part (one undo step). Until you do something else, changing a setting scatters them again in its place.",
     "Disperse les copies sur la Pièce active sous la forme d'une nouvelle Pièce (une étape "
     "d'annulation). Tant que vous ne faites rien d'autre, modifier un réglage les redisperse à sa "
     "place."},
    {"Seed",
     "Graine"},
    {"Seed %d",
     "Graine %d"},
    {"Separate Parts",
     "Séparer les Pièces"},
    {"Shape size",
     "Taille de la forme"},
    {"Shape size %.3f",
     "Taille de la forme %.3f"},
    {"Size from",
     "Taille de"},
    {"Size from %.2f",
     "Taille de %.2f"},
    {"Size to",
     "Taille à"},
    {"Slides the copies over the surface until no two overlap or touch. Copies that still have no room are left out (the status line says how many): fewer or smaller copies, or less spacing, fit more.",
     "Fait glisser les copies sur la surface jusqu'à ce qu'aucune ne se chevauche ni ne se touche. "
     "Les copies qui manquent encore d'espace sont exclues (la barre d'état indique combien): des "
     "copies moins nombreuses ou plus petites, ou un espacement réduit, permettent d'en loger "
     "davantage."},
    {"Spacing",
     "Espacement"},
    {"The built-in shape's size, as a fraction of the active Part's size.",
     "Taille de la forme intégrée, sous forme de fraction de la taille de la Pièce active."},
    {"The gap kept between copies, in copy sizes: 0 lets them just touch.",
     "Espacement maintenu entre les copies, exprimé en tailles de copie: 0 leur permet de simplement "
     "se toucher."},
    {"The piece's thinnest side faces out of the surface, so scales, coins and leaves lie flat. Off: its own up side (+Y) does.",
     "Le côté le plus mince de la pièce est orienté vers l'extérieur de la surface, afin que les "
     "écailles, pièces et feuilles reposent à plat. Désactivé: c'est son propre côté supérieur (+Y) "
     "qui l'est."},
    {"Tight fit",
     "Ajustement serré"},
    {"What is scattered over the active Part: a built-in shape (a pebble, a cube...) or another Part, such as a scale, a stud or a leaf you made. Its copies go on the active Part.",
     "Ce qui est dispersé sur la Pièce active: une forme intégrée (un galet, un cube...) ou une autre "
     "Pièce, comme une écaille, un rivet ou une feuille que vous avez créée. Ses copies sont placées "
     "sur la Pièce active."},
    {"Where the copies sit, in their own heights along the surface: 0 is half sunk in it, 0.5 resting on it, below 0 deeper in.",
     "Positionnement des copies le long de la surface selon leur propre hauteur: 0 correspond à une "
     "demi-immersion, 0.5 à reposer dessus, en dessous de 0 à un enfoncement plus profond."},
    {"to %.2f",
     "à %.2f"},
    // --- Navigation: gesture names, hold-key status lines (NavBindings.h, Input.cpp) ---
    {"Brush size, finely (Ctrl+Shift+right-drag)", "Taille du pinceau, avec précision (Ctrl+Shift+glisser-droit)"},
    {"Centre the view on the pointer (Alt+middle click); a drag pans", "Centrer la vue sur le pointeur (Alt+clic milieu); un glissement déplace la vue"},
    {"Erase mask (Ctrl+Alt+drag)", "Effacer le masque (Ctrl+Alt+glisser)"},
    {"Hide / show by a shape (Ctrl+Shift+drag)", "Masquer / afficher par une forme (Ctrl+Shift+glisser)"},
    {"Invert a stroke (Alt+drag; on the background: pan)", "Inverser un trait (Alt+glisser; sur l'arrière-plan: panoramique)"},
    {"Invert a stroke (Ctrl+drag)", "Inverser un trait (Ctrl+glisser)"},
    {"Mask (Ctrl+Alt+drag)", "Masque (Ctrl+Alt+glisser)"},
    {"Mask (Ctrl+drag; on the background: clear the mask)", "Masque (Ctrl+glisser; sur l'arrière-plan: effacer le masque)"},
    {"Mask (Ctrl+drag; on the background: zoom)", "Masque (Ctrl+glisser; sur l'arrière-plan: zoom)"},
    {"Pan (Alt+middle-drag)", "Panoramique (Alt+glisser-milieu)"},
    {"Pan (Alt+right-drag)", "Panoramique (Alt+glisser-droit)"},
    {"Pan (Shift+Alt+left-drag)", "Panoramique (Shift+Alt+glisser-gauche)"},
    {"Pan (Shift+drag)", "Panoramique (Shift+glisser)"},
    {"Pan (middle-drag)", "Panoramique (glisser-milieu)"},
    {"Select and frame a Part (Shift+Alt+click)", "Sélectionner et cadrer une Pièce (Shift+Alt+clic)"},
    {"Smooth (Shift+drag)", "Lisser (Shift+glisser)"},
    {"Turn the view", "Tourner la vue"},
    {"Turn the view (Alt+left-drag)", "Tourner la vue (Alt+glisser-gauche)"},
    {"Turn the view (Alt+left-drag, Blender's emulated middle button)", "Tourner la vue (Alt+glisser-gauche, émulation du bouton milieu de Blender)"},
    {"Turn the view (right-drag)", "Tourner la vue (glisser-droit)"},
    {"Turn the view, snapping (Shift+right-drag)", "Tourner la vue avec magnétisme (Shift+glisser-droit)"},
    {"Zoom (Alt+right-drag)", "Zoom (Alt+glisser-droit)"},
    {"Zoom (Ctrl+drag)", "Zoom (Ctrl+glisser)"},
    {"Zoom (Ctrl+middle-drag)", "Zoom (Ctrl+glisser-milieu)"},
    {"Zoom (Ctrl+right-drag)", "Zoom (Ctrl+glisser-droit)"},
    {"Zoom beside the model, Erase mask on it (Ctrl+Alt+left-drag)", "Zoom à côté du modèle, Effacer le masque dessus (Ctrl+Alt+glisser-gauche)"},
    {"%s: give it a key in Preferences > Navigation, then hold it and drag", "%s: attribuez-lui une touche dans Préférences > Navigation, puis maintenez-la et faites glisser"},
    {"Hold %s and drag anywhere to turn the view", "Maintenez %s et faites glisser n'importe où pour tourner la vue"},
    {"Hold %s and drag anywhere to pan the view", "Maintenez %s et faites glisser n'importe où pour déplacer la vue"},
    {"Hold %s and drag anywhere to zoom", "Maintenez %s et faites glisser n'importe où pour zoomer"},
    {"Navigation bindings back to their defaults", "Raccourcis de navigation rétablis à leurs valeurs par défaut"},
    {"%s on  \xc2\xb7  Esc turns it off", "%s activé  ·  Esc le désactive"},
    // --- Preferences > Saving & Layouts: My layout / Share / Start over, Undo last reset ---
    {"Save my layout",
     "Enregistrer ma disposition"},
    {"Reset layout and shortcuts",
     "Réinitialiser disposition et raccourcis"},
    {"Reset panels and shelves",
     "Réinitialiser panneaux et étagères"},
    {"Restore my saved layout",
     "Restaurer ma disposition"},
    {"Undo last reset",
     "Annuler la dernière réinit."},
    {"Import layout file...",
     "Importer un fichier de disposition..."},
    {"Export layout file...",
     "Exporter un fichier de disposition..."},
    {"My layout",
     "Ma disposition"},
    {"Share",
     "Partager"},
    {"Start over",
     "Recommencer"},
    {"Nothing saved yet",
     "Rien d'enregistré"},
    {"Saved ",
     "Enregistré "},
    {"Last backup",
     "Dernière sauvegarde"},
    {"Replace my layout",
     "Remplacer ma disposition"},
    {"Keep the current layout (shelves, trays, open palettes) as your saved layout, the one Restore my saved layout returns to. The layout, preferences and shortcuts also save themselves.",
     "Conserve la disposition actuelle (étagères, panneaux, palettes ouvertes) comme disposition "
     "enregistrée, celle que Restaurer ma disposition rétablit. La disposition, les préférences et "
     "les raccourcis s'enregistrent aussi d'eux-mêmes."},
    {"Go back to the built-in layout, shortcuts and radial menus. Your current ones are kept as a backup (Undo last reset); your saved layout stays, and Restore my saved layout still returns to it.",
     "Retourne aux dispositions, raccourcis et menus radiaux intégrés. Les vôtres sont conservés en "
     "sauvegarde (Annuler la dernière réinit.); votre disposition enregistrée reste, et Restaurer ma "
     "disposition y ramène toujours."},
    {"Back to the built-in shelves, trays and panels, with every panel in the main window. Shortcuts and preferences stay. Your current layout is kept as a backup (Undo last reset). Always works, whatever state the layout is in (a layout that can't be used: start with --reset-layout).",
     "Retourne aux étagères, panneaux et fenêtres intégrés, avec tous les panneaux dans la fenêtre "
     "principale. Les raccourcis et les préférences restent. Votre disposition actuelle est conservée "
     "en sauvegarde (Annuler la dernière réinit.). Fonctionne toujours, quel que soit l'état de la "
     "disposition (une disposition inutilisable: lancez avec --reset-layout)."},
    {"Go back to the layout the last Save my layout kept (the layout in use saves itself, so this is the way back to it). The layout you have now is kept as a backup (Undo last reset).",
     "Retourne à la disposition conservée par le dernier Enregistrer ma disposition (la disposition "
     "en cours s'enregistre d'elle-même, c'est donc le chemin de retour). La disposition actuelle est "
     "conservée en sauvegarde (Annuler la dernière réinit.)."},
    {"Put back the layout, shortcuts, radial menus and panel windows you had before the last reset (or restore). Kept across a restart.",
     "Rétablit la disposition, les raccourcis, les menus radiaux et les fenêtres de panneaux d'avant "
     "la dernière réinitialisation (ou restauration). Conservé après un redémarrage."},
    {"Load a layout and shortcuts file someone shared (or you saved with Export layout file).",
     "Charge un fichier de disposition et de raccourcis partagé par quelqu'un (ou enregistré avec "
     "Exporter un fichier de disposition)."},
    {"Put every panel that is in a window of its own back in the main window, and forget where those windows were. Undo last reset brings the windows back.",
     "Remet dans la fenêtre principale chaque panneau qui a sa propre fenêtre, et oublie où étaient "
     "ces fenêtres. Annuler la dernière réinit. ramène les fenêtres."},
    {"Each of these asks once and keeps your current layout as a backup first. Preferences, shortcuts and the layout save themselves.",
     "Chacune de ces actions demande une confirmation et conserve d'abord votre disposition actuelle "
     "en sauvegarde. Les préférences, les raccourcis et la disposition s'enregistrent d'eux-mêmes."},
    {"This replaces your current layout. Your current one is kept as a backup.",
     "Cela remplace votre disposition actuelle. L'actuelle est conservée en sauvegarde."},
    {"Shortcuts and radial menus go back to the built-in ones too.",
     "Les raccourcis et les menus radiaux reviennent aussi à ceux d'origine."},
    {"Undo last reset (Preferences > Saving & Layouts) puts it back, also after a restart.",
     "Annuler la dernière réinit. (Préférences > Enregistrement & Dispositions) la rétablit, même "
     "après un redémarrage."},
    {"Replace your layout?",
     "Remplacer votre disposition?"},
    // The launch appeal (Support.h launchAppealCopy, PanelLaunchAppeal.cpp).
    {"Help keep SculptForge going",
     "Aidez SculptForge à continuer"},
    {"A small independent team builds it in the open. Members keep it going.",
     "Une petite équipe indépendante le développe ouvertement. Les membres lui permettent de continuer."},
    {"Free for everyone, funded by the people who use it.",
     "Gratuit pour tous, financé par ceux qui l'utilisent."},
    {"Every release is free. Members make the next one possible.",
     "Chaque version est gratuite. Les membres rendent la suivante possible."},
    {"Early builds",
     "Versions préliminaires"},
    {"Monthly feature vote",
     "Vote mensuel sur les fonctionnalités"},
    {"Requests built first",
     "Demandes développées en priorité"},
    {"$5 a month or $48 a year",
     "$5 par mois ou $48 par an"},
    {"Visit the shop",
     "Visiter la boutique"},
    {"Copy share link",
     "Copier le lien de partage"},
    {"Link copied",
     "Lien copié"},
    {"Share on X",
     "Partager sur X"},
    {"Share on Bluesky",
     "Partager sur Bluesky"},
    {"Can't pay right now? Sharing helps too.",
     "Vous ne pouvez pas payer pour l'instant ? Partager aide aussi."},
    {"Closes this. It opens again the next time you start SculptForge.",
     "Ferme cette fenêtre. Elle s'ouvrira à nouveau la prochaine fois que vous lancerez SculptForge."},
    {"A membership panel opens each time you start SculptForge. Members never see it: if you have joined, use I'm already a member.",
     "Un panneau d'adhésion s'ouvre à chaque démarrage de SculptForge. Les membres ne le voient jamais : si vous avez rejoint le projet, utilisez Je suis déjà membre."},
    // The offline member key (PanelSupportCard.cpp drawMemberKeyField)
    {"No GitHub? Paste your member key from the welcome mail:",
     "Pas de GitHub ? Collez votre clé de membre reçue dans l'e-mail de bienvenue :"},
    {"Use key",
     "Utiliser la clé"},
    {"Thanks, %s!",
     "Merci, %s !"},
    {"Thanks, %s! Your member key is on this computer: no membership asks show.",
     "Merci, %s ! Votre clé de membre est sur cet ordinateur : aucune invitation à l'adhésion ne s'affiche."},
    {"That key didn't work. Paste the whole key from the welcome mail, or reply to that mail.",
     "Cette clé n'a pas fonctionné. Collez la clé complète de l'e-mail de bienvenue, ou répondez à cet e-mail."},
    {"That key is dated after today: check this computer's date.",
     "Cette clé est datée d'après aujourd'hui : vérifiez la date de cet ordinateur."},
    {"Face group brush: a stroke gives the triangles under the brush a face group (a new group each stroke, or the one you picked with Shift+click). Respects the mask, hidden parts and symmetry. Alt+drag takes the group you press on back to its neighbour.",
     "Pinceau groupe de faces : un trait attribue aux triangles sous le pinceau un groupe de faces (un nouveau groupe à chaque trait, ou celui que vous avez choisi avec Shift+click). Respecte le masque, les parties masquées et la symétrie. Alt+drag ramène le groupe sur lequel vous appuyez à son voisin."},
    {"New group each stroke",
     "Nouveau groupe à chaque trait"},
    {"On: every stroke of the Face group brush makes a new face group. Off: strokes paint with the picked group (Shift+click a group on the model, or press C over it).",
     "Activé : chaque trait du pinceau groupe de faces crée un nouveau groupe de faces. Désactivé : les traits peignent avec le groupe sélectionné (faites Shift+click sur un groupe sur le modèle, ou appuyez sur C dessus)."},
    {"Paint with the face group under the cursor (with the Face group brush: Shift+click it, or press C over it).",
     "Peindre avec le groupe de faces sous le curseur (avec le pinceau groupe de faces : faites Shift+click dessus, ou appuyez sur C dessus)."},
    {"Painting with group %u",
     "Peinture avec le groupe %u"},
    {"Pick group",
     "Choisir le groupe"},
    {"The Face group brush: a stroke on the model gives the triangles under the brush a face group (a new group each stroke, or the one you picked). Mask, hidden parts and symmetry are respected. Alt+drag takes the group you press on back to its neighbour; Shift+click, or C over the model, picks a group to paint with. Pick any brush to sculpt again.",
     "Le pinceau groupe de faces : un trait sur le modèle attribue aux triangles sous le pinceau un groupe de faces (un nouveau groupe à chaque trait, ou celui que vous avez sélectionné). Le masque, les parties masquées et la symétrie sont respectés. Alt+drag ramène le groupe sur lequel vous appuyez à son voisin ; Shift+click, ou C sur le modèle, sélectionne un groupe avec lequel peindre. Choisissez n'importe quel pinceau pour sculpter à nouveau."},
    {"The next stroke makes a new group",
     "Le prochain trait crée un nouveau groupe"},
    {"Cyclops by fxrtst",
     "Cyclope par fxrtst"},
    // --- Sculpt > Brush > Auto-masking (PanelAutoMask.cpp) ---
    {"Auto-masking",
     "Masquage automatique"},
    {"Auto-masking: %s",
     "Masquage automatique : %s"},
    {"Back faces",
     "Faces arrière"},
    {"Back faces curve",
     "Courbe des faces arrière"},
    {"Back faces strength",
     "Force des faces arrière"},
    {"Cavity curve",
     "Courbe de cavité"},
    {"Cavity invert",
     "Inverser la cavité"},
    {"Cavity strength",
     "Force de cavité"},
    {"Connected surface",
     "Surface connectée"},
    {"Connected surface curve",
     "Courbe de surface connectée"},
    {"Connected surface strength",
     "Force de surface connectée"},
    {"Face group",
     "Groupe de faces"},
    {"Face group curve",
     "Courbe de groupe de faces"},
    {"Face group strength",
     "Force de groupe de faces"},
    {"How much this auto-mask holds back (100: all of it).",
     "Niveau de retenue de ce masquage automatique (100 : la totalité)."},
    {"Limit angle %.0f",
     "Angle limite %.0f"},
    {"Ridges and peaks instead of cavities.",
     "Crêtes et pointes au lieu des cavités."},
    {"Surface turned this far from the view (degrees) is left alone; up to half of it, full strength.",
     "La surface inclinée à cet angle par rapport à la vue (degrés) reste intacte ; jusqu'à la moitié, pleine force."},
    {"The shape of this auto-mask's fade: above 1 only what it fully lets through moves much, below 1 what it partly lets through moves more.",
     "La forme du dégradé de ce masquage automatique : au-dessus de 1, seul ce qui passe entièrement bouge nettement ; en dessous de 1, ce qui passe partiellement bouge davantage."},
    {"This brush fades out on surface that turns away from you: full strength where it faces you, none from the Limit angle on. A softer way to keep the sides of a form as they are.",
     "Cette brosse s'estompe sur les surfaces orientées vers l'opposé : pleine force face à vous, aucune à partir de l'angle limite. Une méthode plus douce pour préserver les côtés d'une forme."},
    {"This brush leaves surface that faces away from you alone: the far side of a thin part, the inside of a shell. Unlike Front faces only (every brush), it is this brush's own and Strength sets how much it holds back.",
     "Cette brosse ne touche pas aux surfaces orientées vers l'opposé : le côté éloigné d'une pièce fine, l'intérieur d'une coque. Contrairement à Faces avant uniquement (toutes les brosses), ceci est propre à cette brosse et Force définit son niveau de retenue."},
    {"This brush moves only the face group where the stroke begins: one panel of a garment, one plate, even when the stroke runs over its border. The border's vertices move part way; Curve above 1 holds them still.",
     "Cette brosse ne déplace que le groupe de faces où commence le trait : un pan de vêtement, une plaque, même si le trait dépasse sa bordure. Les sommets de la bordure bougent en partie ; une Courbe supérieure à 1 les immobilise."},
    {"This brush moves only the surface joined to the point under the cursor within the brush: the next finger, the other lip or a separate piece inside the brush stay put.",
     "Cette brosse ne déplace que la surface reliée au point sous le curseur dans le rayon : le doigt voisin, l'autre lèvre ou une pièce séparée dans la brosse restent immobiles."},
    {"This brush works only into cavities: creases, folds and pits. Invert works only on ridges and peaks (wear on edges). Curve above 1 keeps it to the deepest; below 1 lets shallower dips take more.",
     "Cette brosse n'agit que dans les cavités : plis, fentes et creux. Inverser n'agit que sur les crêtes et pointes (usure des arêtes). Une Courbe supérieure à 1 la restreint aux zones les plus profondes ; inférieure à 1 permet aux creux moins profonds d'être davantage affectés."},
    {"View angle",
     "Angle de vue"},
    {"View angle curve",
     "Courbe d'angle de vue"},
    {"View angle limit",
     "Limite d'angle de vue"},
    {"View angle strength",
     "Force d'angle de vue"},
    // Arrays (Tool > Parts > Array, core/PartArray.h)
    {"Showing %d of %d items: the copies' triangle limit. Lower the count to Apply.",
     "%d éléments affichés sur %d : la limite de triangles des copies. Réduisez le nombre pour appliquer."},
    {"%d of %d copies are drawn as glass; the rest show solid. Lower the count to see them all as glass.",
     "%d copies sur %d sont affichées en verre ; les autres sont pleines. Réduisez le nombre pour toutes les voir en verre."},
    {"A point the axis goes through: X, Y, Z in scene units.",
     "Un point par lequel passe l'axe : X, Y, Z en unités de scène."},
    {"Array",
     "Réseau"},
    {"Centre",
     "Centre"},
    {"Copies of the active Part placed by a rule: a ring (Radial), a row (Linear), a Grid or a Spiral. They are drawn from the Part's own mesh, so sculpting it changes every copy and they cost almost no memory. Apply makes them linked Parts; Merge makes one mesh of them all. Each change is one undo step.",
     "Copies de la Pièce active disposées selon une règle : un anneau (Radial), une rangée (Linear), une Grid ou une Spiral. Elles sont tracées à partir du maillage propre de la Pièce, donc le sculpter modifie chaque copie et elles n'utilisent presque pas de mémoire. Appliquer en fait des Pièces liées ; Fusionner en fait un maillage unique. Chaque modification correspond à une étape d'annulation."},
    {"From one item to the next along X, Y and Z, in scene units.",
     "D'un élément au suivant selon X, Y et Z, en unités de scène."},
    {"From one item to the next: X, Y, Z in scene units.",
     "D'un élément au suivant : X, Y, Z en unités de scène."},
    {"Grid",
     "Grille"},
    {"How far the last item is from the first along the axis.",
     "Distance entre le dernier élément et le premier le long de l'axe."},
    {"How many items, the Part itself included (Ctrl+click to type up to 1024).",
     "Combien d'éléments, la Pièce elle-même comprise (Ctrl+clic pour taper jusqu'à 1024)."},
    {"Items along X, Y and Z (up to 1024 in all).",
     "Éléments selon X, Y et Z (jusqu'à 1024 au total)."},
    {"Linear",
     "Linéaire"},
    {"Make the copies Parts: linked to this one (one shared mesh), each where it is shown",
     "Transformer les copies en Pièces : liées à celle-ci (un maillage partagé), chacune à l'endroit affiché"},
    {"Merge every copy into this Part's mesh (real geometry: one mesh)",
     "Fusionner chaque copie dans le maillage de cette Pièce (géométrie réelle : un seul maillage)"},
    {"Moves the ring's centre away from the Part, so the ring gets wider.",
     "Éloigne le centre de l'anneau de la Pièce, ce qui élargit l'anneau."},
    {"Moves the spiral's centre away from the Part, so it gets wider.",
     "Éloigne le centre de la spirale de la Pièce, ce qui l'élargit."},
    {"Offset",
     "Décalage"},
    {"Origin",
     "Origine"},
    {"Put the centre back at the scene origin",
     "Replacer le centre à l'origine de la scène"},
    {"Radial",
     "Radial"},
    {"Radius",
     "Rayon"},
    {"Radius %.3f",
     "Rayon %.3f"},
    {"Span",
     "Étendue"},
    {"Span %.0f\xc2\xb0",
     "Étendue %.0f°"},
    {"Spiral",
     "Spirale"},
    {"Take the array away (undo brings it back)",
     "Supprimer le réseau (annuler le rétablit)"},
    {"The angle the copies spread over: 360 makes a closed ring; less puts the last copy at the end of it.",
     "L'angle sur lequel les copies se répartissent : 360 forme un anneau fermé ; une valeur inférieure place la dernière copie à son extrémité."},
    {"The axis the copies turn about (through Centre)",
     "L'axe autour duquel tournent les copies (passant par Centre)"},
    {"This Part shares its mesh with linked Parts: Make Unique first, or Apply",
     "Cette Pièce partage son maillage avec des Pièces liées : Rendre unique d'abord, ou Appliquer"},
    {"Turns",
     "Tours"},
    {"Turns %.2f",
     "Tours %.2f"},
    {"Whole turns from the first item to the last.",
     "Tours complets du premier élément au dernier."},
    {"Curve from Edges",
     "Courbe depuis arêtes"},
    {"Make a Curve Part along the selected edges (an edge loop stays a closed loop): its points are the vertices. Resample, Fit and Tube from curve in Tool > Tube work on it. Separate lines of edges make one curve each.",
     "Crée une Pièce Courbe le long des arêtes sélectionnées (une boucle d'arêtes reste fermée) : ses points sont les sommets. Rééchantillonner, Ajuster et Tube depuis une courbe dans Tool > Tube s'appliquent à elle. Chaque ligne d'arêtes séparée forme sa propre courbe."},
    {"Fit Smooth",
     "Ajuster lisse"},
    {"A smooth curve with as few points as it needs: keeps the fewest points that stay within half a radius of the line now. A polyline of many points (from edges, or clicked point by point) becomes a smooth curve that is easy to edit. Undo brings the points back.",
     "Une courbe lisse avec aussi peu de points que nécessaire : garde le moins de points possible restant à moins d'un demi-rayon de la ligne actuelle. Une polyligne de nombreux points (issue d'arêtes ou placée point par point) devient une courbe lisse facile à modifier. Annuler rétablit les points."},
    {"Show or hide the micro detail: off draws the surface under it, faster on a big level. Strokes on a micro level wait while it is hidden; the level itself is kept.",
     "Affiche ou masque le détail micro : désactivé, la surface en dessous est dessinée, plus rapide sur un grand niveau. Les coups de pinceau sur un niveau micro attendent tant qu'il est masqué ; le niveau est conservé."},
    {"Glass",
     "Verre"},
    {"How much glass gives the full tint, in quarter-sizes of the Part: thicker parts are tinted deeper, thin ones stay clear.",
     "Quantité de verre donnant la teinte maximale, en quarts de la Pièce : les parties plus épaisses sont teintées plus profondément, les fines restent transparentes."},
    {"How see-through the Part is: 1 is clear, less lets its own surface show through.",
     "Transparence de la Pièce : 1 est transparent, une valeur inférieure laisse apparaître sa propre surface."},
    {"Glass Refraction",
     "Réfraction du verre"},
    {"Glass recipe",
     "Recette de verre"},
    {"Glass, water and diamond Parts (Material > This Part) show the scene behind them bent by their index and blurred when frosted: one copy of the frame per frame while a glass Part is on screen. Off, they are seen straight through, as a pane, and cost less on slow GPUs. Scenes without glass are unaffected either way.",
     "Les Pièces en verre, eau et diamant (Matériau > Cette Pièce) montrent la scène située derrière déformée par leur indice et floutée lorsqu'elles sont dépolies : une copie de l'image par image lorsqu'une Pièce en verre est à l'écran. Désactivées, elles sont vues directement au travers, comme une vitre, et coûtent moins de ressources sur les GPU lents. Les scènes sans verre ne sont pas affectées dans les deux cas."},
    {"How frosted the glass is: 0 shows the scene behind sharp, higher blurs it and softens the reflections (Frosted Glass is 0.4).",
     "Niveau de dépolissage du verre : 0 affiche la scène arrière nette, une valeur supérieure la floute et adoucit les reflets (Frosted Glass est à 0.4)."},
    {"Index",
     "Indice"},
    {"Index %.2f",
     "Indice %.2f"},
    {"The colour the glass takes on at full depth. White is clear.",
     "La couleur que prend le verre à pleine profondeur. Le blanc est transparent."},
    {"The index of refraction: water 1.33, glass 1.5, diamond 2.42. A higher index mirrors the environment more strongly at the edges. The view does not bend what is behind the Part.",
     "L'indice de réfraction : eau 1.33, verre 1.5, diamant 2.42. Un indice plus élevé reflète plus fortement l'environnement sur les bords. La vue ne déforme pas ce qui se trouve derrière la Pièce."},
    {"This graphics chip can't tint glass by its thickness: it is drawn clear.",
     "Cette puce graphique ne peut pas teinter le verre selon son épaisseur : il est affiché transparent."},
    {"Lay a ready-made look on the Part: Clear Glass, Water, Diamond or Frosted Glass (a Material Recipe with a material; your own .sfmaterial files with one apply through Tool > Paint Layers or material_recipe). Undoable.",
     "Appliquer un aspect prédéfini sur la Pièce : Clear Glass, Water, Diamond ou Frosted Glass (un Material Recipe avec un matériau ; vos propres fichiers .sfmaterial s'appliquent via Outil > Calques de peinture ou material_recipe). Annulable."},
    {"Lay a ready-made stack of Fill layers on the Part: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. They read the Part's Mesh Maps, so each model wears where it would. Clear Glass, Water, Diamond and Frosted Glass set the Part's own look instead (Material > This Part). Undoable.",
     "Appliquer une pile prédéfinie de calques de remplissage sur la Pièce : Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. Ils lisent les Mesh Maps de la Pièce afin que chaque modèle s'use là où il le devrait. Clear Glass, Water, Diamond et Frosted Glass définissent plutôt l'aspect propre de la Pièce (Matériau > Cette Pièce). Annulable."},
    {"Roughness",
     "Rugosité"},
    {"The index of refraction: water 1.33, glass 1.5, diamond 2.42. A higher index bends the scene behind the Part more and mirrors the environment more strongly at the edges. Only what is on screen can show through bent.",
     "L'indice de réfraction : eau 1.33, verre 1.5, diamant 2.42. Un indice plus élevé dévie davantage la scène derrière la Pièce et reflète plus fortement l'environnement sur les bords. Seul ce qui est à l'écran peut transparaître dévié."},
    {"Tint",
     "Teinte"},
    {"Transmission",
     "Transmission"},
    {"Transmission %.2f",
     "Transmission %.2f"},
    {"Stored Masks",
     "Masques stockés"},
    {"Up",
     "Haut"},
    {"Down",
     "Bas"},
    {"Wipe All",
     "Tout effacer"},
    {"No stored masks yet: Store saves the mask.",
     "Aucun masque stocké pour l'instant : Stocker enregistre le masque."},
    {"Delete the selected sets (undo brings them back).",
     "Supprimer les ensembles sélectionnés (annuler les restaure)."},
    {"Move the selected set one place up the list. Order is kept in the project.",
     "Monter l'ensemble sélectionné d'un rang dans la liste. L'ordre est conservé dans le projet."},
    {"Move the selected set one place down the list. Order is kept in the project.",
     "Descendre l'ensemble sélectionné d'un rang dans la liste. L'ordre est conservé dans le projet."},
    {"Make a new set from the picked ones (Ctrl+click or Shift+click to pick several): the larger of their masks at every vertex, and the faces any of them shows. The picked sets stay.",
     "Créer un nouvel ensemble à partir de ceux choisis (Ctrl+click ou Shift+click pour en choisir plusieurs) : le plus grand de leurs masques à chaque sommet, et les faces affichées par l'un d'eux. Les ensembles choisis restent."},
    {"Make the picked sets' masks hard-edged: values from one half up become fully masked, the rest unmasked. Their other channels stay.",
     "Rendre les masques des ensembles choisis à bords nets : les valeurs à partir de la moitié deviennent totalement masquées, le reste démasqué. Leurs autres canaux restent."},
    {"Mask name",
     "Nom du masque"},
    {"Load mode",
     "Mode de chargement"},
    {"Name of the stored mask Store makes; storing again with the same name replaces it.",
     "Nom du masque enregistré créé par Enregistrer ; enregistrer à nouveau sous le même nom le remplace."},
    {"Store this Part's mask, soft edges included, as a named mask (one undo step). Stored masks restore at any subdivision level and are saved in the project.",
     "Enregistre le masque de cette Pièce, bords adoucis inclus, comme masque nommé (une étape d'annulation). Les masques enregistrés se restaurent à n'importe quel niveau de subdivision et sont enregistrés dans le projet."},
    {"How Restore meets the current mask: Replace it, or Union (the larger of the two), Intersect or Subtract the stored one.",
     "Comment Restaurer se combine au masque actuel : Remplacer, ou Union (le plus élevé des deux), Intersection ou Soustraire avec le masque enregistré."},
    {"Put the selected stored mask back, carried to the current subdivision level. One undo step.",
     "Réapplique le masque enregistré sélectionné, adapté au niveau de subdivision actuel. Une étape d'annulation."},
    {"Delete every stored mask (sets that also hold groups, paint, visibility, UVs or a shape stay). One undo step.",
     "Supprime tous les masques enregistrés (les ensembles qui contiennent aussi des groupes, de la peinture, de la visibilité, des UV ou une forme sont conservés). Une étape d'annulation."},
    {"Delete every set of this Part. One undo step.",
     "Supprime tous les ensembles de cette Pièce. Une étape d'annulation."},
    {"Store Morph Target",
     "Mémoriser la cible de Morph"},
    {"Switch",
     "Permuter"},
    {"Swap the surface with the stored Morph Target: the surface becomes the stored shape and the target becomes the shape it was, so the Morph brush brings the other one back. Switch again to go back. Whole Part, positions only, needs the same mesh. One undo step.",
     "Échange la surface avec la cible de Morph mémorisée : la surface devient la forme mémorisée et la cible devient la forme qu'elle avait, donc le pinceau Morph ramène l'autre. Permutez à nouveau pour revenir. Toute la Partie, positions seulement, même maillage requis. Une étape d'annulation."},
    {"Switch is off: the Morph Target doesn't fit this mesh (its topology changed).",
     "Permuter est désactivé : la cible de Morph ne correspond pas à ce maillage (sa topologie a changé)."},
    {"Delete Morph Target",
     "Supprimer la cible de Morph"},
    {"Project Morph",
     "Projeter le Morph"},
    {"Morph",
     "Morph"},
    {"Morph %.2f",
     "Morph %.2f"},
    {"No morph target yet: Store Morph Target saves the shape.",
     "Aucune cible de morph pour l'instant : Mémoriser la cible de Morph enregistre la forme."},
    {"Store this Part's shape as its morph target (storing again replaces it). One undo step; saved in the project.",
     "Mémorise la forme de cette Pièce comme cible de morph (mémoriser à nouveau la remplace). Une étape d'annulation ; enregistrée dans le projet."},
    {"Delete the stored shape (undo brings it back).",
     "Supprime la forme mémorisée (annuler la rétablit)."},
    {"How much of the morph moves the surface along X (the Part's left to right). 0 keeps every X.",
     "Dans quelle mesure le morph déplace la surface le long de X (de gauche à droite de la Pièce). 0 conserve chaque X."},
    {"How much of the morph moves the surface along Y (up and down). 0 keeps every Y.",
     "Dans quelle mesure le morph déplace la surface le long de Y (de haut en bas). 0 conserve chaque Y."},
    {"How much of the morph moves the surface along Z (toward and away from you). 0 keeps every Z.",
     "Dans quelle mesure le morph déplace la surface le long de Z (vers vous et loin de vous). 0 conserve chaque Z."},
    {"Blend the surface from where it is (0) to the stored shape (1), within the mask. Letting go is one undo step.",
     "Mélange la surface de sa position actuelle (0) vers la forme mémorisée (1), dans le masque. Relâcher crée une étape d'annulation."},
    {"Move the whole surface all of the way to the stored shape (within the mask and the Width, Height and Distance above). One undo step.",
     "Déplace toute la surface jusqu'à la forme mémorisée (dans le masque et selon Largeur, Hauteur et Distance ci-dessus). Une étape d'annulation."},
    {"Move every vertex onto the nearest point of the stored shape's surface within Reach, so detail sculpted since follows it. One undo step.",
     "Déplace chaque sommet sur le point le plus proche de la surface de la forme mémorisée dans la Portée, afin que les détails sculptés depuis la suivent. Une étape d'annulation."},
    {"How far Project Morph searches, as a fraction of the Part's size.",
     "Distance de recherche de Projeter le Morph, en fraction de la taille de la Pièce."},
    {"Fly",
     "Voler"},
    {"Fly through the scene: W A S D move, Q and E go down and up, the mouse looks around, the wheel sets the speed and Shift is faster. Press it again, Esc or click to land: orbiting then turns about the middle of the view. Hold the key instead of tapping it to fly only while it is down. Needs the perspective view (Orthographic off); the keys are free outside a flight.",
     "Voler à travers la scène : W A S D déplacent, Q et E descendent et montent, la souris regarde autour, la molette règle la vitesse et Shift va plus vite. Appuyez à nouveau, Esc ou cliquez pour atterrir : l'orbite pivote alors autour du centre de la vue. Maintenez la touche enfoncée au lieu d'appuyer brièvement pour voler uniquement tant qu'elle est enfoncée. Nécessite la vue en perspective (Orthographique désactivé) ; les touches sont libres en dehors du vol."},
    {"Fly needs the perspective view: turn Orthographic off first",
     "Le vol nécessite la vue en perspective : désactivez d'abord Orthographique"},
    {"Fly off: orbiting turns about the middle of the view",
     "Vol désactivé : l'orbite pivote autour du centre de la vue"},
    {"Fly speed %.2f view lengths a second",
     "Vitesse de vol %.2f longueurs de vue par seconde"},
    {"Flying: W A S D move, Q / E down and up. Esc lands",
     "En vol : W A S D déplacent, Q / E descendent et montent. Esc atterrit"},
    {"Fold guides",
     "Guides de pli"},
    {"Draw curves on the cloth: the Cloth brush and Drape fold along them.",
     "Tracez des courbes sur le tissu : le Pinceau Cloth et Drape créent des plis le long de celles-ci."},
    {"Fold strength %.0f",
     "Force des plis %.0f"},
    {"Fold strength",
     "Force des plis"},
    {"Fold width %.0f%%",
     "Largeur des plis %.0f%%"},
    {"Fold width",
     "Largeur des plis"},
    {"How strongly the cloth folds along the curves: 0 ignores them, 100 pre-creases the fabric there so the folds run along each curve. Stiff fabric (Leather) needs more.",
     "Intensité avec laquelle le tissu se plie le long des courbes : 0 les ignore, 100 pré-marque le tissu à cet endroit pour que les plis suivent chaque courbe. Les tissus rigides (Cuir) demandent une valeur plus élevée."},
    {"How far from a curve the pull reaches, as a share of the Part's size. A narrow band makes one crisp fold; a wide one a bundle of folds.",
     "Distance de traction depuis une courbe, en proportion de la taille de la Pièce. Une bande étroite crée un pli net ; une bande large, un faisceau de plis."},
    {"Folds run along the curve. Mask the cloth to hold it in place: masked areas never fold.",
     "Les plis suivent la courbe. Masquez le tissu pour le maintenir en place : les zones masquées ne se plient jamais."},
    {"The Fold Guides brush: drag on a cloth Part to draw a curve the Cloth brush and Drape pull folds along. A curve that ends where it started becomes a loop. Symmetry mirrors it; Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Pinceau Guides de pli : faites glisser sur une Pièce de tissu pour tracer une courbe le long de laquelle le Pinceau Cloth et Drape tirent des plis. Une courbe qui finit là où elle a commencé forme une boucle. La symétrie la reflète ; faites Alt+click sur une courbe pour la supprimer. Choisissez un autre pinceau pour recommencer à sculpter."},
    {"Delete the last Fold guide curve drawn (with its mirror copies).",
     "Supprime la dernière courbe de Guide de pli tracée (avec ses copies symétriques)."},
    {"Delete every Fold guide curve of this Part.",
     "Supprime toutes les courbes de Guide de pli de cette Pièce."},
    {"Choose OBJ...",
     "Choisir un OBJ..."},
    {"Use active Part",
     "Utiliser la Pièce active"},
    {"View Figure: a skull, made in SculptForge.",
     "Figurine de vue : un crâne, créé dans SculptForge."},
    {"View Figure: an anvil, made in SculptForge.",
     "Figurine de vue : une enclume, créée dans SculptForge."},
    {"View Figure: pick an .obj file to show in the corner (decimated to a few thousand triangles).",
     "Figurine de vue : choisir un fichier .obj à afficher dans le coin (décimé à quelques milliers de triangles)."},
    {"View Figure: show a small copy of the active Part in the corner (decimated, the Part itself is not touched).",
     "Figurine de vue : afficher une petite copie de la Pièce active dans le coin (décimée, la Pièce elle-même n'est pas modifiée)."},
    {"View Figure: the shaded head (the default).",
     "Figurine de vue : la tête ombrée (par défaut)."},
    {"View Figure: your own model, the one you last picked with Use active Part or Choose OBJ (the active Part when you have not picked one yet).",
     "Figurine de vue : votre propre modèle, le dernier choisi avec Utiliser la Pièce active ou Choisir un OBJ (la Pièce active si vous n'en avez pas encore choisi)."},
    {"Screencast keys",
     "Touches à l'écran"},
    {"Left click",
     "Clic gauche"},
    {"Middle click",
     "Clic milieu"},
    {"Right click",
     "Clic droit"},
    {"Mouse button",
     "Bouton de souris"},
    {"Pen tip",
     "Pointe du stylet"},
    {"Pen button",
     "Bouton du stylet"},
    {"Scroll up",
     "Défiler vers le haut"},
    {"Scroll down",
     "Défiler vers le bas"},
    {"For talks and tutorials: show the keys, mouse buttons and pen buttons you press in a small stack at the bottom right of the canvas, each fading a moment after you let go. Off by default. Nothing you type into a text field is ever shown.",
     "Pour les présentations et les tutoriels : affiche les touches, les boutons de souris et les boutons du stylet sur lesquels vous appuyez dans une petite pile en bas à droite du canevas, chacun s'estompant un instant après avoir été relâché. Désactivé par défaut. Rien de ce que vous saisissez dans un champ de texte n'est jamais affiché."},
    {"Watch USD file...",
     "Surveiller un fichier USD..."},
    {"Stop watching USD file",
     "Arrêter de surveiller le fichier USD"},
    {"USD file changed",
     "Fichier USD modifié"},
    {"Reload from file",
     "Recharger depuis le fichier"},
    {"Keep mine",
     "Garder les miennes"},
    {"The file was saved again, and these Parts were also changed here:",
     "Le fichier a été réenregistré et ces Pièces ont aussi été modifiées ici :"},
    {"Reload from file replaces them with the file's version (Undo brings your changes back). Keep mine leaves them as they are.",
     "Recharger depuis le fichier les remplace par la version du fichier (Annuler restaure vos modifications). Garder les miennes les laisse telles quelles."},
    {"Open a USD file as Parts and reload them each time the file is saved again (a scene another program keeps saving, a script's output). A Part you changed here asks first. Local files only.",
     "Ouvrir un fichier USD en tant que Pièces et les recharger à chaque nouvel enregistrement (une scène qu'un autre programme enregistre en continu, la sortie d'un script). Une Pièce modifiée ici demande d'abord confirmation. Fichiers locaux uniquement."},
    {"Leave the watched USD file's Parts as they are: they no longer reload when it is saved.",
     "Laisser les Pièces du fichier USD surveillé telles quelles : elles ne sont plus rechargées lorsqu'il est enregistré."},
    {"Another seed gives another pattern with the same settings.",
     "Une autre graine donne un autre motif avec les mêmes réglages."},
    {"Bumps",
     "Bosses"},
    {"Cells",
     "Cellules"},
    {"Could not save the preset",
     "Impossible d'enregistrer le préréglage"},
    {"Fine Pores",
     "Pores fins"},
    {"Hammered",
     "Martelé"},
    {"How many noise features fit across the Part: higher is finer.",
     "Nombre de détails de bruit sur la Pièce : plus c'est élevé, plus c'est fin."},
    {"Layers of finer noise on top (each twice as fine and half as strong).",
     "Couches de bruit plus fin par-dessus (chacune deux fois plus fine et deux fois moins forte)."},
    {"Make Noise",
     "Créer du bruit"},
    {"Pattern alpha",
     "Alpha du motif"},
    {"The alpha tiled along the UVs: a built-in pattern, or the brush's alpha (load an image as the brush's alpha to use your own).",
     "L'alpha répété le long des UV : un motif intégré ou l'alpha de la brosse (chargez une image comme alpha de la brosse pour utiliser la vôtre)."},
    {"Through UVs",
     "Selon les UV"},
    {"Tiles the alpha along the Part's UVs instead of from three sides, and joins the island borders so no seam shows. Needs UVs (Tool > UV > Unwrap).",
     "Répète l'alpha le long des UV de la partie au lieu de trois côtés, et raccorde les bords des îlots pour qu'aucune couture ne se voie. Nécessite des UV (Tool > UV > Unwrap)."},
    {"Mask Magnify",
     "Amplifier masque"},
    {"Mask by noise",
     "Masquer par bruit"},
    {"Masks the Part by the noise (the curve's height: high is masked), adding to the mask it has.",
     "Masque la Pièce selon le bruit (hauteur de la courbe : haut est masqué), en s'ajoutant au masque existant."},
    {"No preview on a Part this dense: Apply, then undo to compare",
     "Pas d'aperçu sur une Pièce si dense : Appliquer, puis annuler pour comparer"},
    {"Noise",
     "Bruit"},
    {"Noise curve",
     "Courbe de bruit"},
    {"Noise type",
     "Type de bruit"},
    {"Opens the Noise window: procedural noise or an alpha over the whole Part, with a curve, a live preview, Mask and Unmask by noise and presets, then Apply.",
     "Ouvre la fenêtre Bruit : bruit procédural ou alpha sur toute la Pièce, avec courbe, aperçu en direct, Masquer et Démasquer par bruit et préréglages, puis Appliquer."},
    {"Pebbles",
     "Galets"},
    {"Preset name",
     "Nom du préréglage"},
    {"Presets",
     "Préréglages"},
    {"Removes mask where the noise is high.",
     "Retire le masque là où le bruit est élevé."},
    {"Ridges",
     "Crêtes"},
    {"Rough Stone",
     "Pierre brute"},
    {"Save preset",
     "Enregistrer préréglage"},
    {"Saved preset",
     "Préréglage enregistré"},
    {"Saves these settings as a preset in the Library's Noise folder, listed under Presets from then on.",
     "Enregistre ces réglages comme préréglage dans le dossier Bruit de la Bibliothèque, listé ensuite sous Préréglages."},
    {"Sets the curve back to a straight line (the noise as it is).",
     "Remet la courbe en ligne droite (le bruit tel quel)."},
    {"Shapes the noise: its value (left to right) becomes the height (bottom to top), and the middle is no change. Flatten the top for plateaus, the bottom for pits only. Drag a point; double-click to add one (up to 5); right-click a point to remove it.",
     "Façonne le bruit : sa valeur (de gauche à droite) devient la hauteur (de bas en haut), le milieu ne change rien. Aplatissez le haut pour des plateaux, le bas pour des creux seuls. Glissez un point ; double-cliquez pour en ajouter un (jusqu'à 5) ; clic droit sur un point pour le retirer."},
    {"Shows the noise on the Part while you set it. Nothing changes until Apply: the preview is not in the undo history and is never saved or exported.",
     "Affiche le bruit sur la Pièce pendant le réglage. Rien ne change avant Appliquer : l'aperçu n'est pas dans l'historique d'annulation et n'est jamais enregistré ni exporté."},
    {"Starting points (Fine Pores, Wrinkles, Rough Stone, Pebbles, Hammered), then the presets you saved, kept in the Library's Noise folder.",
     "Points de départ (Pores fins, Rides, Pierre brute, Galets, Martelé), puis vos préréglages enregistrés, conservés dans le dossier Bruit de la Bibliothèque."},
    {"Straight curve",
     "Courbe droite"},
    {"Symmetric",
     "Symétrique"},
    {"The alpha tiled over the surface: a built-in pattern, or the brush's alpha (load an image as the brush's alpha to use your own).",
     "L'alpha répété en mosaïque sur la surface : un motif intégré ou l'alpha du pinceau (chargez une image comme alpha du pinceau pour utiliser la vôtre)."},
    {"The brush's alpha",
     "Alpha du pinceau"},
    {"Stamps (edges show when tiled)", "Tampons (bords visibles en mosaïque)"},
    {"The largest offset, in percent of the Part's size. Below 0 the noise goes the other way (bumps become dents).",
     "Le décalage maximal, en pourcentage de la taille de la Pièce. Sous 0, le bruit s'inverse (les bosses deviennent des creux)."},
    {"The name to save these settings under.",
     "Le nom sous lequel enregistrer ces réglages."},
    {"The same noise on both sides of X = 0, for a symmetric model.",
     "Le même bruit des deux côtés de X = 0, pour un modèle symétrique."},
    {"Unmask by noise",
     "Démasquer par bruit"},
    {"What the mask does: 0 keeps masked areas as they are (as brushes do), 1 ignores the mask, above 1 makes the noise that many times stronger where it is masked.",
     "Effet du masque : 0 laisse les zones masquées intactes (comme les pinceaux), 1 ignore le masque, au-dessus de 1 amplifie le bruit d'autant là où c'est masqué."},
    {"Wrinkles",
     "Rides"},
    {"Adds the noise to the active Part (its micro level when it has one) as one undo step. Preview goes off: turn it on again to add more on top.",
     "Ajoute le bruit à la Pièce active (à son niveau micro lorsqu'elle en a un) en une seule étape d'annulation. L'Aperçu se désactive : réactivez-le pour en ajouter davantage par-dessus."},
    {"X ring is edge-on: use Rotate (R) or turn the view", "L'anneau X est vu de tranche : utilisez Rotation (R) ou tournez la vue"},
    {"Y ring is edge-on: use Rotate (R) or turn the view", "L'anneau Y est vu de tranche : utilisez Rotation (R) ou tournez la vue"},
    {"Z ring is edge-on: use Rotate (R) or turn the view", "L'anneau Z est vu de tranche : utilisez Rotation (R) ou tournez la vue"},
    // --- PanelDaz.cpp, Config.cpp: the DAZ Studio and Poser bridge (tools/i18n/coverage.py) ---
    {"DAZ Studio and Poser bridge scripts: RAMWorks & Claude, CC BY 4.0, changed for SculptForge.",
     "Scripts de la passerelle DAZ Studio et Poser : RAMWorks & Claude, CC BY 4.0, modifiés pour SculptForge."},
    {"DAZ Studio and Poser",
     "DAZ Studio et Poser"},
    {"Dynamic topology adds and removes points. %s can only take back the same points, in the same order, that it sent.",
     "La topologie dynamique ajoute et supprime des points. %s ne peut reprendre que les mêmes points, dans le même ordre, que ceux envoyés."},
    {"Get from DAZ Studio or Poser",
     "Récupérer depuis DAZ Studio ou Poser"},
    {"Keep it on",
     "Laisser activée"},
    {"Load the figure as soon as the Send to SculptForge script writes it (checked once a second). Off: use Get from DAZ Studio or Poser.",
     "Charge la figurine dès que le script Send to SculptForge l'écrit (vérifié chaque seconde). Désactivé : utilisez Récupérer depuis DAZ Studio ou Poser."},
    {"Load the figure the Send to SculptForge script last wrote. This happens by itself while Get automatically is on.",
     "Charge la dernière figurine écrite par le script Send to SculptForge. Cela se fait automatiquement lorsque Récupérer automatiquement est activé."},
    {"Nothing was sent.",
     "Rien n'a été envoyé."},
    {"Pick Poser's own folder (the one that holds Runtime): SculptForge puts the two bridge scripts into its Scripts menu, after showing you the list.",
     "Choisissez le dossier de Poser (celui qui contient Runtime) : SculptForge place les deux scripts de passerelle dans son menu Scripts, après vous avoir montré la liste."},
    {"Pick your DAZ Studio content library: SculptForge puts the two bridge scripts into its Scripts folder, after showing you the list.",
     "Choisissez votre bibliothèque de contenu DAZ Studio : SculptForge place les deux scripts de passerelle dans son dossier Scripts, après vous avoir montré la liste."},
    {"Replace the changed files",
     "Remplacer les fichiers modifiés"},
    {"Scripts by RAMWorks & Claude (CC BY 4.0).",
     "Scripts par RAMWorks & Claude (CC BY 4.0)."},
    {"SculptForge will write these files:",
     "SculptForge va écrire ces fichiers :"},
    {"Send back",
     "Renvoyer"},
    {"Send back needs the same points",
     "Renvoyer nécessite les mêmes points"},
    {"Send back to %s",
     "Renvoyer vers %s"},
    {"Send the sculpt back to DAZ Studio or Poser, where Get from SculptForge makes it a morph. Same points, same order: dynamic topology, remesh and decimate can't go back.",
     "Renvoie la sculpture vers DAZ Studio ou Poser, où Get from SculptForge en fait un morph. Mêmes points, même ordre : topologie dynamique, remaillage et décimation ne peuvent pas être renvoyés."},
    {"new file",
     "nouveau fichier"},
    {"already there",
     "déjà présent"},
    {"will be updated",
     "sera mis à jour"},
    {"changed by someone",
     "modifié par quelqu'un"},
    {"Sent back: now run Get from SculptForge in %s",
     "Renvoyé : lancez maintenant Get from SculptForge dans %s"},
    {"Already set up: these files are in place.",
     "Déjà configuré : ces fichiers sont en place."},
    {"Set up %s",
     "Configurer %s"},
    {"Set up in DAZ Studio...",
     "Configurer dans DAZ Studio..."},
    {"Set up in Poser...",
     "Configurer dans Poser..."},
    {"Set up once, then use Send to SculptForge\nthere (Help > User Guide > DAZ Studio and Poser).",
     "Configurez une fois, puis utilisez Send to SculptForge\nlà-bas (Aide > Guide de l'utilisateur > DAZ Studio et Poser)."},
    {"Set up",
     "Configurer"},
    {"Then in DAZ Studio: Content Library > Scripts > RAMWorks > RAMWorks SculptForge Bridge > Send to SculptForge.",
     "Puis dans DAZ Studio : Content Library > Scripts > RAMWorks > RAMWorks SculptForge Bridge > Send to SculptForge."},
    {"Then restart Poser: Scripts > RAMWorks SculptForge Bridge > Send to SculptForge.",
     "Puis redémarrez Poser : Scripts > RAMWorks SculptForge Bridge > Send to SculptForge."},
    {"This Part's points are not the ones %s sent: dynamic topology, a remesh, decimate or a cut changes them.",
     "Les points de cette Partie ne sont pas ceux envoyés par %s : topologie dynamique, remaillage, décimation ou découpe les modifient."},
    {"Turn it off",
     "Désactiver"},
    {"Way back: Undo until before that step. If the step is gone: duplicate this Part, send the figure again, then use Project Detail from the copy.",
     "Pour revenir en arrière : Annulez jusqu'avant cette étape. Si l'étape n'est plus disponible : dupliquez cette Partie, renvoyez la figurine, puis utilisez Project Detail depuis la copie."},
    // --- PanelMax.cpp, Config.cpp: the 3ds Max bridge (tools/i18n/coverage.py) ---
    {"Send to 3ds Max",
     "Envoyer vers 3ds Max"},
    {"Get from 3ds Max",
     "Obtenir depuis 3ds Max"},
    {"Turn the 3ds Max bridge off",
     "Désactiver le pont 3ds Max"},
    {"Needs the SculptForge script in 3ds Max\n(Help > User Guide > Working with 3ds Max).",
     "Nécessite le script SculptForge dans 3ds Max\n(Aide > Guide de l'utilisateur > Travailler avec 3ds Max)."},
    {"Send the visible Parts to 3ds Max (OBJ with quads and UVs) through the exchange folder you chose; Get from SculptForge in 3ds Max's SculptForge menu loads them, replacing the objects they came from by name.",
     "Envoie les Parties visibles vers 3ds Max (OBJ avec quads et UVs) via le dossier d'échange choisi ; Récupérer depuis SculptForge dans le menu SculptForge de 3ds Max les charge en remplaçant par nom les objets d'origine."},
    {"Load what 3ds Max last sent with the script's Send to SculptForge. Each object replaces the Part with its name (undoable) or becomes a new one.",
     "Charge le dernier envoi de 3ds Max effectué via Envoyer vers SculptForge du script. Chaque objet remplace la Partie du même nom (annulable) ou en crée une nouvelle."},
    {"Choose the folder SculptForge and 3ds Max exchange meshes through (pick the same one in 3ds Max's SculptForge script). SculptForge reads and writes only there: when you send or get, and when 3ds Max sends while Get automatically is on.",
     "Choisissez le dossier par lequel SculptForge et 3ds Max échangent les maillages (sélectionnez le même dans le script SculptForge de 3ds Max). SculptForge lit et écrit uniquement à cet endroit : lors des envois ou récupérations, et lorsque 3ds Max envoie avec Récupérer automatiquement activé."},
    {"Load what 3ds Max sends as soon as it arrives: SculptForge checks the exchange folder's manifest every 250 ms (its modification time and size only). On once you choose the folder; off: use Get from 3ds Max.",
     "Charge ce que 3ds Max envoie dès son arrivée : SculptForge vérifie le manifeste du dossier d'échange toutes les 250 ms (uniquement sa date de modification et sa taille). Activé dès que vous choisissez le dossier ; désactivé : utilisez Récupérer depuis 3ds Max."},
    {"Symmetry is on: operations and Gizmo moves of the selection also act on its mirror image (drawn dimmer). An operation that doesn't mirror yet says so and applies to the selection only, not its mirror image.",
     "Symétrie activée : les opérations et les déplacements au gizmo de la sélection agissent aussi sur son image miroir (dessinée plus pâle). Une opération qui n'a pas encore de miroir le dit et ne s'applique qu'à la sélection, pas à son image miroir."},
    {"Radial symmetry doesn't follow a Gizmo move of the selection yet: turn Radial off to move it",
     "La symétrie radiale ne suit pas encore un déplacement de la sélection au gizmo : désactivez Radiale pour la déplacer"},
    {"Radial: operations mirror; Gizmo moves of the selection don't follow it yet.", "Radial : les opérations s'appliquent en miroir ; les déplacements au gizmo de la sélection ne le suivent pas encore."},
    {"Twist along %.0f\xc2\xb0",
     "Torsion %.0f\xc2\xb0"},
    {"Size %.2f",
     "Taille %.2f"},
    {"Size at the end %.2f",
     "Taille à la fin %.2f"},
    {"Stand on surface %.2f",
     "Poser sur la surface %.2f"},
    {"Stop following",
     "Ne plus suivre"},
    {"This Part follows the curve while you edit it.",
     "Cette Pièce suit la courbe pendant que vous la modifiez."},
    {"Repeat twist",
     "Torsion de répétition"},
    {"Repeat size",
     "Taille de répétition"},
    {"Repeat size at the end",
     "Taille de répétition à la fin"},
    {"Repeat follow thickness",
     "Suivre l'épaisseur en répétition"},
    {"Repeat stand on surface",
     "Poser sur la surface en répétition"},
    {"How many degrees the copies have turned in all from the start to the end of the curve, however many there are (positive is clockwise looking along the curve). Turn is per copy; this is the total.",
     "De combien de degrés les copies ont pivoté au total, du début à la fin de la courbe, quel que soit leur nombre (positif = sens horaire en regardant le long de la courbe). Tourner est par copie; ceci est le total."},
    {"The size of the copies, 1 is the Part as it is.",
     "La taille des copies, 1 correspond à la Pièce telle quelle."},
    {"The size at the end of the curve as a multiple of the size at its start: below 1 tapers the copies, above 1 grows them.",
     "La taille à la fin de la courbe en tant que multiple de la taille au début : une valeur inférieure à 1 effile les copies, supérieure à 1 les agrandit."},
    {"Sizes the copies with the curve's point radii too (relative to their average), so a thicker stretch of the curve gets bigger copies.",
     "Adapte aussi la taille des copies aux rayons des points de la courbe (par rapport à leur moyenne), de sorte qu'une portion plus épaisse de la courbe a des copies plus grandes."},
    {"Leans the thinnest side of each copy to the surface under it: 1 lies stitches flat and stands rivets up. Put the curve on the surface first (Snap points to surface).",
     "Incline le côté le plus fin de chaque copie vers la surface en dessous : 1 pose les points de couture à plat et redresse les rivets. Placez d'abord la courbe sur la surface (Magnétiser les points sur la surface)."},
    {"Front faces only is holding part of this surface still. Turn it off to pull it fully.",
     "\"Faces avant uniquement\" immobilise une partie de cette surface. Désactivez l'option pour la tirer complètement."},
    {"Videos need ffmpeg",
     "Les vidéos nécessitent ffmpeg"},
    {"ffmpeg is a free program that reads the frames out of a video. It is not installed on this computer. Run this command in a terminal, then press Check again (no restart needed):",
     "ffmpeg est un programme gratuit qui extrait les images d'une vidéo. Il n'est pas installé sur cet ordinateur. Exécutez cette commande dans un terminal, puis appuyez sur Vérifier à nouveau (aucun redémarrage nécessaire) :"},
    {"Copy command",
     "Copier la commande"},
    {"Check again",
     "Vérifier à nouveau"},
    {"ffmpeg is still not found.",
     "ffmpeg est toujours introuvable."},
    {"Use a folder of photos instead",
     "Utiliser plutôt un dossier de photos"},
    {"Guide",
     "Guide"},
    // --- Member small asks (12-05): Reset to default, Insert mask, mask shape Visible surface only, Export, tray Undo ---
    {"Mask the inserted piece",
     "Masquer la pièce insérée"},
    {"The inserted piece is masked, so brushes leave it alone while you sculpt around it. Clear the mask (Tool > Masking) to sculpt it too.",
     "La pièce insérée est masquée: les pinceaux n'y touchent pas pendant que vous sculptez autour. Effacez le masque (Outil > Masquage) pour la sculpter aussi."},
    {"Show a preview",
     "Afficher un aperçu"},
    {"A ghost of the piece follows the pointer over the model. It is only a drawing until you let go; Esc drops it.",
     "Un aperçu fantôme de la pièce suit le pointeur sur le modèle. Ce n'est qu'un dessin tant que vous ne relâchez pas ; Échap l'abandonne."},
    {"Mask nothing",
     "Ne rien masquer"},
    {"Insert changes no mask.",
     "L'insertion ne modifie aucun masque."},
    {"Mask the original",
     "Masquer l'original"},
    {"The model that was there is masked and the new piece is not, so you can sculpt it, split it or give it a face group at once. The model's own mask is replaced (Undo brings it back).",
     "Le modèle déjà présent est masqué et la nouvelle pièce ne l'est pas, ce qui permet de la sculpter, de la scinder ou de lui attribuer un groupe de faces aussitôt. Le masque propre du modèle est remplacé (Annuler le rétablit)."},
    {"Through the model",
     "À travers le modèle"},
    {"Lasso Mask, Rectangle Mask and Circle Mask skip the surface the model covers along the view, as the Mask Pen does: the far side and the inside of an opening stay as they are. Off, a shape goes through the whole model. Kept between sessions; the cursor says which.",
     "Lasso Mask, Rectangle Mask et Circle Mask ignorent la surface que le modèle recouvre dans la vue, comme le Mask Pen: la face arrière et l'intérieur d'une ouverture restent inchangés. Désactivé, une forme traverse tout le modèle. Conservé entre les sessions; le curseur indique l'état."},
    {"Save the model in a format you pick: OBJ, STL, GLB, USD, FBX and more (the same as File > Import / Export).",
     "Enregistre le modèle dans le format de votre choix: OBJ, STL, GLB, USD, FBX et d'autres (comme Fichier > Importer / Exporter)."},
    {"%s left the tray",
     "%s a quitté le panneau"},
    {"As new Part", "Comme nouvelle Pièce"},
    {"Faces across the bevel: 1 is a flat chamfer, more make it round.", "Faces sur le biseau : 1 donne un chanfrein plat, plus de faces l'arrondissent."},
    {"How far the bevel cuts back from the panel's visible edge, as a fraction of the Part's size. 0 leaves it sharp; a low wall holds it to half its height.", "Distance de recul du biseau depuis le bord visible du panneau, en fraction de la taille de la Pièce. 0 le laisse vif ; une paroi basse le limite à la moitié de sa hauteur."},
    {"How far the panel stands out of the surface, as a fraction of the Part's size. Negative sinks it in; 0 cuts the groove only.", "Distance dont le panneau ressort de la surface, en fraction de la taille de la Pièce. Une valeur négative l'enfonce ; 0 ne creuse que la rainure."},
        {"Make a thick inset panel from a face group, the masked area or the strip along the mask's edge: cut along its border with a Gap, pushed out or in by Depth, the visible edge bevelled. One undo step; the face groups, paint and UVs stay.", "Créer un panneau épais encastré à partir d'un groupe de faces, de la zone masquée ou de la bande le long du bord du masque : découpé le long de sa bordure avec un Écart, poussé vers l'extérieur ou l'intérieur selon la Profondeur, le bord visible étant biseauté. Une étape d'annulation ; les groupes de faces, la peinture et les UV sont conservés."},
    {"Make panel", "Créer le panneau"},
    {"Make the panel as a closed solid of its own, a new Part, and leave the Part as it is.", "Créer le panneau comme un solide fermé indépendant, une nouvelle Pièce, et laisser la Pièce telle quelle."},
    {"Make the panel from the face group picked in Tool > Face groups.", "Créer le panneau à partir du groupe de faces sélectionné dans Outil > Groupes de faces."},
    {"Make the panel from the masked area (Ctrl+drag to mask).", "Créer le panneau à partir de la zone masquée (Ctrl+glisser pour masquer)."},
    {"Make the panel from the strip of faces the mask's edge runs through: a panel strip all round the masked area.", "Créer le panneau à partir de la bande de faces traversée par le bord du masque : une bande de panneau tout autour de la zone masquée."},
    {"Mask border", "Bordure du masque"},
    {"Panel strips", "Bandes de panneau"},
    {"The face group the panel is made from: the one picked in Tool > Face groups (the group the last stroke made, or the one clicked).", "Le groupe de faces servant à créer le panneau : celui sélectionné dans Outil > Groupes de faces (le groupe créé par le dernier trait, ou celui cliqué)."},
    {"The groove cut between the panel and the surface round it, as a fraction of the Part's size (0.01 is 1%). 0 stands the panel on the region's own border.", "La rainure découpée entre le panneau et la surface qui l'entoure, en fraction de la taille de la Pièce (0.01 correspond à 1%). 0 place le panneau sur la bordure même de la région."},
    {"Evens out the panel's outline: a mask or face group on a triangle mesh has a staircase edge, and this turns it into a smooth line before the walls stand on it. Needs a Gap; 0 follows the faces exactly.", "Régularise le contour du panneau : un masque ou un groupe de faces sur un maillage triangulaire a un bord en escalier, et cela le transforme en une ligne lisse avant que les parois ne s'y dressent. Nécessite un Écart ; 0 suit exactement les faces."},
    {"%s isn't answering right now; your membership is remembered on this device for a week.",
     "%s ne répond pas pour le moment ; votre abonnement est mémorisé sur cet appareil pendant une semaine."},
    {"%s's billing isn't available on this device right now.",
     "La facturation de %s n'est pas disponible sur cet appareil pour le moment."},
    {"A membership funds SculptForge's development: new tools, fixes and the apps on every device.",
     "Un abonnement finance le développement de SculptForge : nouveaux outils, correctifs et applications sur chaque appareil."},
    {"Already a member on this store account (another device, a reinstall)? This asks the store again.",
     "Déjà membre sur ce compte de boutique (autre appareil, réinstallation) ? Cela interroge à nouveau la boutique."},
    {"Asking %s for the prices...",
     "Demande des tarifs à %s..."},
    {"Become a member, restore a membership on this device or manage it in the store.",
     "Devenez membre, restaurez un abonnement sur cet appareil ou gérez-le dans la boutique."},
    {"Billed by %s to your account. It renews until you cancel it in %s; cancelling keeps it on until the end of the period you paid for.",
     "Facturé par %s sur votre compte. Il se renouvelle jusqu'à ce que vous l'annuliez dans %s ; en cas d'annulation, il reste actif jusqu'à la fin de la période payée."},
    {"Cancelled: your membership stays on until the end of the period you paid for.",
     "Annulé : votre abonnement reste actif jusqu'à la fin de la période payée."},
    {"Free for the first %d days, then the price above.",
     "Gratuit pendant les %d premiers jours, puis au tarif ci-dessus."},
    {"From %s, sculpting in this app needs a membership. Opening, viewing, saving and exporting your files stays free.",
     "À partir du %s, sculpter dans cette application nécessite un abonnement. Ouvrir, afficher, enregistrer et exporter vos fichiers reste gratuit."},
    {"Manage subscription",
     "Gérer l'abonnement"},
    {"Members keep SculptForge growing (Help > Membership).",
     "Les membres font grandir SculptForge (Aide > Abonnement)."},
    {"Monthly membership",
     "Abonnement mensuel"},
    {"Opens your subscriptions in the store: cancel, change the plan or the payment card.",
     "Ouvre vos abonnements dans la boutique : annulez, changez de formule ou de carte de paiement."},
    {"Restore purchases",
     "Restaurer les achats"},
    {"Sculpting in this app needs a membership now. Opening, viewing, saving and exporting your files stays free.",
     "Sculpter dans cette application nécessite désormais un abonnement. Ouvrir, afficher, enregistrer et exporter vos fichiers reste gratuit."},
    {"Sculpting needs a membership now: Help > Membership. Your files still open, show and export.",
     "Sculpter nécessite désormais un abonnement : Aide > Abonnement. Vos fichiers continuent de s'ouvrir, de s'afficher et de s'exporter."},
    {"Thank you for becoming a member!",
     "Merci d'être devenu membre !"},
    {"Thank you for being a member! You keep SculptForge growing.",
     "Merci d'être membre ! Vous faites grandir SculptForge."},
    {"Thank you for being a member: you keep SculptForge growing.",
     "Merci d'être membre : vous faites grandir SculptForge."},
    {"Yearly membership",
     "Abonnement annuel"},
    {"Your payment is waiting to be completed in %s.",
     "Votre paiement est en attente de finalisation dans %s."},
    {"%s lists your purchase, but this device couldn't verify it, so it doesn't count yet. Restart the device, then try Restore purchases again.",
     "%s indique votre achat, mais cet appareil n'a pas pu le vérifier : il ne compte pas encore. Redémarrez l'appareil, puis réessayez « Restaurer les achats »."},
    {"Not finished yet: confirm it in the window of %s. Nothing is charged until you do.",
     "Pas encore terminé : confirmez dans la fenêtre de %s. Rien n'est débité avant."},
    {"The purchase wasn't finished in the window of %s: nothing was charged. Press the button again to finish it.",
     "L'achat n'a pas été terminé dans la fenêtre de %s : rien n'a été débité. Appuyez de nouveau sur le bouton pour le terminer."},
    {"%s didn't complete the purchase. Try again, or press Restore purchases if you were charged.",
     "%s n'a pas terminé l'achat. Réessayez, ou appuyez sur « Restaurer les achats » si vous avez été débité."},
    {"%s finished, but doesn't list the purchase yet. Wait a minute, then press Restore purchases.",
     "%s a terminé, mais n'indique pas encore l'achat. Attendez une minute, puis appuyez sur « Restaurer les achats »."},
    {"You own SculptForge. Thank you!",
     "SculptForge est à vous. Merci !"},
    {"SculptForge is unlocked on this device. Thank you!",
     "SculptForge est déverrouillé sur cet appareil. Merci !"},
    {"Thank you! SculptForge is unlocked.",
     "Merci ! SculptForge est déverrouillé."},
    {"Checking your purchases with %s...",
     "Vérification de vos achats avec %s..."},
    {"Free trial, days left: %d",
     "Essai gratuit, jours restants : %d"},
    {"One payment, no subscription. The app is yours to keep.",
     "Un seul paiement, sans abonnement. L'app vous appartient définitivement."},
    {"Own it, %s",
     "L'acheter, %s"},
    {"Own the app or subscribe again to keep sculpting. Your files are still here: open, save and export them below.",
     "Achetez l'app ou réabonnez-vous pour continuer à sculpter. Vos fichiers sont toujours là : ouvrez-les, enregistrez-les et exportez-les ci-dessous."},
    {"Own the app to keep sculpting. Your files are still here: open, save and export them below.",
     "Achetez l'app pour continuer à sculpter. Vos fichiers sont toujours là : ouvrez-les, enregistrez-les et exportez-les ci-dessous."},
    {"Sculpt on this device: try the whole app first, or own it with one payment.",
     "Sculptez sur cet appareil : essayez d'abord toute l'app, ou achetez-la en un seul paiement."},
    {"Sculpting is locked: see the screen in front for your choices. Your files still open, save and export.",
     "La sculpture est verrouillée : consultez l'écran devant vous pour vos choix. Vos fichiers peuvent toujours être ouverts, enregistrés et exportés."},
    {"The membership's first %d days are free. Then the plan you pick renews at the price on its button. Cancel any time in %s > Subscriptions before the free days end and you pay nothing.",
     "Les %d premiers jours de l'adhésion sont gratuits. Ensuite, la formule choisie se renouvelle au prix affiché sur son bouton. Annulez à tout moment dans %s > Abonnements avant la fin des jours gratuits et vous ne payez rien."},
    {"The membership's first %d days are free. Then the plan you pick renews at the price on its button. Cancel any time in Settings > your name > Subscriptions, at least 24 hours before the free days end, and you pay nothing.",
     "Les %d premiers jours de l'adhésion sont gratuits. Ensuite, la formule choisie se renouvelle au prix affiché sur son bouton. Annulez à tout moment dans Réglages > votre nom > Abonnements, au moins 24 heures avant la fin des jours gratuits, et vous ne payez rien."},
    {"This device's date is earlier than it was. Set today's date to go on with your free trial.",
     "La date de cet appareil est antérieure à ce qu'elle était. Réglez la date d'aujourd'hui pour continuer votre essai gratuit."},
    {"Try free for %d days",
     "Essayer gratuitement pendant %d jours"},
    {"Your free 7-day trial has started.",
     "Votre essai gratuit de 7 jours a commencé."},
    {"Your free trial",
     "Votre essai gratuit"},
    {"Your free trial has ended.",
     "Votre essai gratuit est terminé."},
    {"%s can't be reached right now. Check the connection and that you are signed in there, then try again.",
     "Impossible de joindre %s pour le moment. Vérifiez la connexion et que vous y êtes connecté, puis réessayez."},
    {"Bought the app on this store account (another device, a reinstall)? This asks the store again.",
     "Vous avez acheté l'app sur ce compte de boutique (autre appareil, réinstallation) ? Ceci interroge à nouveau la boutique."},
    {"Free trial, days left: %d. To keep SculptForge after it, own it with one payment: Help > Purchase and restore.",
     "Essai gratuit, jours restants : %d. Pour garder SculptForge ensuite, achetez-la en un seul paiement : Aide > Achat et restauration."},
    {"Own the app or restore your purchase on this device.",
     "Achetez l'app ou restaurez votre achat sur cet appareil."},
    {"Own the app, restore your purchase on this device or sign in with a member code.",
     "Achetez l'app, restaurez votre achat sur cet appareil ou connectez-vous avec un code membre."},
    {"Purchase and restore",
     "Achat et restauration"},
    {"The whole app for %d days, nothing to pay. After that, sculpting stops until you own it (%s, one time). Your files still open, save and export.",
     "Toute l'app pendant %d jours, rien à payer. Après cela, la sculpture s'arrête jusqu'à ce que vous l'achetiez (%s, paiement unique). Vos fichiers peuvent toujours être ouverts, enregistrés et exportés."},
    {"Go online once to keep SculptForge unlocked on this device.",
     "Connectez-vous à Internet une fois pour que SculptForge reste déverrouillé sur cet appareil."},
    {"Go online once to unlock SculptForge on this device again.",
     "Connectez-vous à Internet une fois pour déverrouiller à nouveau SculptForge sur cet appareil."},
    {"This member code was used on 6 new devices in the last 90 days, so a new one can't sign in now. Devices signed in already keep working. Need help? Reply to your welcome mail.",
     "Ce code de membre a été utilisé sur 6 nouveaux appareils au cours des 90 derniers jours : aucun nouvel appareil ne peut se connecter pour le moment. Les appareils déjà connectés continuent de fonctionner. Besoin d'aide ? Répondez à votre e-mail de bienvenue."},
    {"Your yearly membership includes this app, also after it ends, unless the payment is refunded or disputed. Go online at least once every 90 days.",
     "Votre abonnement annuel comprend cette app, même après sa fin, sauf si le paiement est remboursé ou contesté. Connectez-vous à Internet au moins une fois tous les 90 jours."},
    {"The membership service didn't accept this device with your code. Check again in a minute. If it stays like this, reply to your welcome mail for a new code, then sign in with it under Replace code.",
     "Le service d'abonnement n'a pas accepté cet appareil avec votre code. Vérifiez à nouveau dans une minute. Si cela persiste, répondez à votre e-mail de bienvenue pour obtenir un nouveau code, puis connectez-vous avec lui via Remplacer le code."},
    {"The membership service didn't accept this device with your code. Sign in again in a minute. If it stays like this, reply to your welcome mail for a new code, then sign in with it here.",
     "Le service d'abonnement n'a pas accepté cet appareil avec votre code. Reconnectez-vous dans une minute. Si cela persiste, répondez à votre e-mail de bienvenue pour obtenir un nouveau code, puis connectez-vous avec lui ici."},
    {"The membership service couldn't answer just now. Try again in a minute.",
     "Le service d'abonnement n'a pas pu répondre pour l'instant. Réessayez dans une minute."},
    {"Check again (%d s)",
     "Vérifier à nouveau (%d s)"},
    {"Ask the membership service now. It can be asked once a minute; after too many tries, once a quarter of an hour.",
     "Interroger le service d'abonnement maintenant. Il peut être interrogé une fois par minute ; après trop de tentatives, une fois par quart d'heure."},
    {"Check again (%d min)",
     "Vérifier à nouveau (%d min)"},
    {"Your membership doesn't include this app: only a yearly membership paid at its full price does. Try it free or own it with one payment.",
     "Votre abonnement ne comprend pas cette app : seul un abonnement annuel payé au plein tarif la comprend. Essayez-la gratuitement ou achetez-la en un seul paiement."},
    {"The membership service hasn't said yet whether your membership includes this app. A yearly membership paid at its full price does: the app asks again by itself. With any other membership, try it free or own it with one payment.",
     "Le service d'abonnement n'a pas encore indiqué si votre abonnement comprend cette app. Un abonnement annuel payé au plein tarif la comprend : l'app redemande d'elle-même. Avec tout autre abonnement, essayez-la gratuitement ou achetez-la en un seul paiement."},
    {"A yearly membership paid at its full price includes this app: sign in with the member code from your welcome mail.",
     "Un abonnement annuel payé au plein tarif comprend cette app : connectez-vous avec le code membre de votre e-mail de bienvenue."},
    {"Your SculptForge",
     "Votre SculptForge"},
    {"Your purchase, and Restore purchases for another device, are in Help > Purchase and restore.",
     "Votre achat, et Restaurer les achats pour un autre appareil, se trouvent dans Aide > Achat et restauration."},
    {"asking for your purchases again",
     "nouvelle vérification de vos achats"},
    {"Asking %s for your purchases...",
     "Vérification de vos achats sur %s..."},
    {"No purchases found. If you bought with another account, sign in to it in %s, then try again.",
     "Aucun achat trouvé. Si vous avez acheté avec un autre compte, connectez-vous avec ce compte dans %s, puis réessayez."},
    {"Restore didn't work: couldn't reach %s. Check the connection and that you are signed in, then try again.",
     "La restauration n'a pas fonctionné : impossible de joindre %s. Vérifiez votre connexion et que vous êtes connecté, puis réessayez."},
    {"the purchase window didn't open; try again in a moment",
     "la fenêtre d'achat ne s'est pas ouverte ; réessayez dans un instant"},
    {"Monthly: %s a month",
     "Mensuel : %s par mois"},
    {"Yearly: %s a year",
     "Annuel : %s par an"},
    {"%s can't be reached for the membership on this device right now. Check the connection, and that the %s app is installed, up to date and signed in, then try again.",
     "Impossible de joindre %s pour l'abonnement sur cet appareil pour le moment. Vérifiez la connexion et que l'appli %s est installée, à jour et connectée, puis réessayez."},
    {"Couldn't reach %s. Check the connection, then try again.",
     "Impossible de joindre %s. Vérifiez la connexion, puis réessayez."},
    {"%s isn't answering right now; your membership is remembered on this device for two weeks.",
     "%s ne répond pas pour le moment ; votre abonnement est mémorisé sur cet appareil pendant deux semaines."},
    {"Billed by %s to your account. It renews until you cancel it in %s (Subscriptions); cancelling keeps it on until the end of the period you paid for.",
     "Facturé par %s sur votre compte. L'abonnement est renouvelé jusqu'à son annulation dans %s (Abonnements) ; après annulation, il reste actif jusqu'à la fin de la période payée."},
    {"Checking your membership with %s...",
     "Vérification de votre abonnement auprès de %s..."},
    {"Save your changes (Save As) before opening another file.",
     "Enregistrez vos modifications (Enregistrer sous) avant d'ouvrir un autre fichier."},
    {"SculptForge on this device is for members.",
     "SculptForge sur cet appareil est réservé aux abonnés."},
    {"SculptForge on this device needs a membership: see the membership screen. Your files still open, save and export.",
     "SculptForge sur cet appareil nécessite un abonnement : consultez l'écran d'abonnement. Vous pouvez toujours ouvrir, enregistrer et exporter vos fichiers."},
    {"Start the free trial, then %s a month",
     "Commencer l'essai gratuit, puis %s par mois"},
    {"Start the free trial, then %s a year",
     "Commencer l'essai gratuit, puis %s par an"},
    {"Subscribe again to keep sculpting. Your files are still here: open, save and export them below.",
     "Abonnez-vous de nouveau pour continuer à sculpter. Vos fichiers sont toujours là : ouvrez-les, enregistrez-les et exportez-les ci-dessous."},
    {"Try it free for %d days. After the trial the plan you pick renews at the price on its button. Cancel any time in %s > Subscriptions before the trial ends and you pay nothing.",
     "Essayez gratuitement pendant %d jours. Après l'essai, la formule choisie se renouvelle au prix indiqué sur son bouton. Annulez à tout moment dans %s > Abonnements avant la fin de l'essai et vous ne paierez rien."},
    {"Your files",
     "Vos fichiers"},
    {"Your membership has ended.",
     "Votre abonnement est terminé."},
    {"Your payment is waiting to be completed in %s. SculptForge opens as soon as it goes through.",
     "Votre paiement est en attente de finalisation dans %s. SculptForge s'ouvrira dès qu'il sera validé."},
    // Forge Notes (PanelForgeNotes.cpp)
    {" (resolved)",
     " (résolu)"},
    {"%zu unreadable items were skipped",
     "%zu éléments illisibles ont été ignorés"},
    {"(no comment)",
     "(aucun commentaire)"},
    {"(too big for most email)",
     "(trop volumineux pour la plupart des e-mails)"},
    {"Add an earlier version (a model, a project, or an earlier Forge Notes folder's model_preview.glb): the client drags a line across the model to compare it with this one.",
     "Ajoutez une version antérieure (un modèle, un projet ou le fichier model_preview.glb d'un dossier Forge Notes précédent) : le client fait glisser une ligne sur le modèle pour le comparer à celui-ci."},
    {"Also writes model_full.glb: your full-resolution mesh, which anyone with the folder can download. Off: the client only gets the preview.",
     "Écrit aussi model_full.glb : votre maillage en pleine résolution, que toute personne ayant le dossier peut télécharger. Désactivé : le client ne reçoit que l'aperçu."},
    {"Artist or studio",
     "Artiste ou studio"},
    {"Before",
     "Avant"},
    {"Before / after",
     "Avant / après"},
    {"Change earlier version",
     "Changer de version antérieure"},
    {"Change logo",
     "Changer de logo"},
    {"Choose folder and export",
     "Choisir un dossier et exporter"},
    {"Close notes",
     "Fermer les notes"},
    {"Export Forge Notes",
     "Exporter Forge Notes"},
    {"Flies from note to note like a presentation: each saved view, then the pins outside them. Right and Left arrows step, Space pauses, Esc stops.",
     "Passe d'une note à l'autre comme une présentation : chaque vue enregistrée, puis les épingles en dehors. Les flèches droite et gauche naviguent, Espace met en pause, Échap arrête."},
    {"Fly from note to note like a presentation: each saved view, then the pins. Arrow keys step, Space pauses, Esc stops.",
     "Passez d'une note à l'autre comme une présentation : chaque vue enregistrée, puis les épingles. Les flèches naviguent, Espace met en pause, Échap arrête."},
    {"From",
     "De"},
    {"Import Forge Notes",
     "Importer Forge Notes"},
    {"Include the full-resolution model",
     "Inclure le modèle en pleine résolution"},
    {"Its name",
     "Son nom"},
    {"Last written:",
     "Dernière écriture :"},
    {"Logo",
     "Logo"},
    {"Markup",
     "Annotations"},
    {"Notes",
     "Notes"},
    {"One page your client opens in any browser, offline, with nothing to install. They draw on the model, add arrows, circles, notes and pins, save views, and send you back forge-notes.json.",
     "Une page que votre client ouvre dans n'importe quel navigateur, hors ligne et sans rien installer. Il dessine sur le modèle, ajoute des flèches, cercles, notes et épingles, enregistre des vues et vous renvoie forge-notes.json."},
    {"Open the page",
     "Ouvrir la page"},
    {"Pins",
     "Épingles"},
    {"Play Forge Notes",
     "Lire Forge Notes"},
    {"Play notes",
     "Lire les notes"},
    {"Preview (thousand triangles)",
     "Aperçu (milliers de triangles)"},
    {"Resolved",
     "Résolu"},
    {"Show a client's forge-notes.json on the model: their drawings, arrows, circles, notes and pins, their saved views and comment threads. It never changes the mesh.",
     "Affiche le fichier forge-notes.json d'un client sur le modèle : ses dessins, flèches, cercles, notes et épingles, ses vues enregistrées et fils de commentaires. Ne modifie jamais le maillage."},
    {"Show all markup",
     "Afficher toutes les annotations"},
    {"Show on the model",
     "Afficher sur le modèle"},
    {"Shown in the page's header next to the title.",
     "Affiché dans l'en-tête de la page à côté du titre."},
    {"Six pictures around the model, rendered as the viewport shows it.",
     "Six images autour du modèle, rendues telles que la vue 3D l'affiche."},
    {"The model in the page: every visible Part decimated to its share of this. More shows finer detail; less opens faster on a phone and makes a smaller file.",
     "Le modèle dans la page : chaque Pièce visible est décimée selon sa part de ce total. Plus montre des détails plus fins ; moins s'ouvre plus vite sur téléphone et produit un fichier plus léger."},
    {"Turntable stills",
     "Vues tournantes"},
    {"What you want the client to look at. The page shows it under Notes.",
     "Ce que vous voulez que le client examine. La page l'affiche sous Notes."},
    {"Write one page your client opens in any browser, offline, with nothing to install: they draw on the model, add arrows, circles, notes, pins and views, and send you back forge-notes.json.",
     "Écrit une page que votre client ouvre dans n'importe quel navigateur, hors ligne et sans rien installer : il dessine sur le modèle, ajoute des flèches, cercles, notes, épingles et vues, et vous renvoie forge-notes.json."},
    {"Writes what you marked Resolved back into the notes file.",
     "Réécrit dans le fichier de notes ce que vous avez marqué Résolu."},
    {"Your logo in the page's header (made at most 256 pixels; only the picture goes in).",
     "Votre logo dans l'en-tête de la page (au plus 256 pixels ; seule l'image est incluse)."},
    {"notes.html: about %.0f MB",
     "notes.html : environ %.0f Mo"},
    {"Clay",
     "Argile"},
    {"Lit",
     "Éclairé"},
    {"Gold",
     "Or"},
    {"How the page shows the model at first; your client can switch. Vertex paint shows in every look.",
     "Comment la page affiche le modèle au départ ; votre client peut en changer. La peinture de sommets est visible dans chaque rendu."},
    // Benches (PanelBenches.cpp)
    {"Delete this Bench",
     "Supprimer cet Établi"},
    {"Hide on this Bench",
     "Masquer sur cet Établi"},
    {"Hide the Bench tabs",
     "Masquer les onglets d'Établi"},
    {"New Bench from this one",
     "Nouvel Établi depuis celui-ci"},
    {"New Bench with every tool",
     "Nouvel Établi avec tous les outils"},
    {"Open Bench file...",
     "Ouvrir un fichier d'Établi..."},
    {"Reset this Bench",
     "Réinitialiser cet Établi"},
    {"Hide from this Bench",
     "Masquer de cet Établi"},
    {"Pin to this Bench",
     "Épingler à cet Établi"},
    {"%d more",
     "%d de plus"},
    {"All tools",
     "Tous les outils"},
    {"Back to the pinned sections. Esc does the same.",
     "Retour aux sections épinglées. Échap fait de même."},
    {"Close search",
     "Fermer la recherche"},
    {"Every Tool section, by name or by the name of a control in it. The star pins one to this Bench; right-click any section to pin, hide or move it.",
     "Toutes les sections d'Outil, par nom ou par le nom d'une commande. L'étoile en épingle une à cet Établi ; clic droit sur une section pour l'épingler, la masquer ou la déplacer."},
    {"Every tool is on this Bench",
     "Tous les outils sont sur cet Établi"},
    {"Hidden on this Bench - All tools at the bottom of the panel has it",
     "Masquée sur cet Établi - Tous les outils, en bas du panneau, la retrouve"},
    {"Mask or pick a Face group first",
     "Masque ou choisissez d'abord un groupe de faces"},
    {"Needs 2 Parts",
     "Nécessite 2 pièces"},
    {"No tools match",
     "Aucun outil ne correspond"},
    {"Search tools",
     "Rechercher des outils"},
    {"Type a section's name or a control's name. Esc clears the search, Esc again closes it.",
     "Tapez le nom d'une section ou d'une commande. Échap efface la recherche, Échap encore la ferme."},
    {"Save Bench as file...",
     "Enregistrer l'Établi en fichier..."},
    {"Show all sections",
     "Afficher toutes les sections"},
    {"This Bench...",
     "Cet Établi..."},
    {"A Bench of your own (a copy of this one), or open a Bench file someone shared.",
     "Votre propre Établi (copie de celui-ci), ou ouvrez un fichier d'Établi partagé."},
    {"A Bench of your own, starting as a copy of this one. Right-click its tab to rename it.",
     "Votre propre Établi, créé comme copie de celui-ci. Clic droit sur son onglet pour le renommer."},
    {"Add a Bench someone shared (a .sfbench file) as one of your own.",
     "Ajoutez un Établi partagé (fichier .sfbench) parmi les vôtres."},
    {"Bench",
     "Établi"},
    {"Bench reset:",
     "Établi réinitialisé:"},
    {"Bench tabs",
     "Onglets d'Établi"},
    {"Bench:",
     "Établi:"},
    {"Bench: Paint",
     "Établi: Peinture"},
    {"Bench: Pose",
     "Établi: Pose"},
    {"Bench: Render",
     "Établi: Rendu"},
    {"Bench: Sculpt",
     "Établi: Sculpture"},
    {"Bench: Topology",
     "Établi: Topologie"},
    {"Benches",
     "Établis"},
    {"Click it again (or right-click) to rename, duplicate, reset or share it. Every tool stays in the menus and F3.",
     "Cliquez à nouveau (ou clic droit) pour le renommer, dupliquer, réinitialiser ou partager. Tous les outils restent dans les menus et F3."},
    {"Colour the model: Paint mode, the colour, paint layers and textures.",
     "Colorez le modèle: mode Peinture, couleur, calques de peinture et textures."},
    {"Every Tool section is on this Bench now - right-click its tab > Reset this Bench for the short list",
     "Toutes les sections Outil sont sur cet Établi - clic droit sur son onglet > Réinitialiser cet Établi pour la liste courte"},
    {"More sections",
     "Plus de sections"},
    {"My Bench",
     "Mon Établi"},
    {"New Bench",
     "Nouvel Établi"},
    {"Pose and reshape: the gizmo, masks, Reshape and Morph.",
     "Pose et remodelage: gizmo, masques, Remodeler et Morph."},
    {"Put this Bench's trays and shelves back as they came (your own Bench: as Sculpt's). Undo last reset brings it back.",
     "Remet les tiroirs et étagères de cet Établi à l'état d'origine (votre Établi: comme Sculpture). Annuler la dernière réinit. le rétablit."},
    {"Rebuild the surface: remesh, Quad Remesh, polygons and face groups.",
     "Reconstruisez la surface: remaillage, Quad Remesh, polygones et groupes de faces."},
    {"Save this Bench to a .sfbench file to share it.",
     "Enregistrez cet Établi dans un fichier .sfbench pour le partager."},
    {"Section hidden on this Bench - More sections at the bottom of the palette shows them all again",
     "Section masquée sur cet Établi - Plus de sections en bas de la palette les réaffiche toutes"},
    {"Shape the model: brushes, Parts, layers, remesh and masking.",
     "Façonnez le modèle: pinceaux, Pièces, calques, remaillage et masquage."},
    {"Show it off: materials, lighting, the background, turntable and export.",
     "Mettez-le en valeur: matériaux, éclairage, arrière-plan, plateau tournant et export."},
    {"Show the Bench tabs under the menu bar: one click switches the trays and shelves to a stage of your work (Sculpt, Paint, Pose, Topology, Render or your own). Every tool stays in the menus and F3.",
     "Affiche les onglets d'Établi sous la barre de menu: un clic adapte les tiroirs et étagères à une étape de votre travail (Sculpture, Peinture, Pose, Topologie, Rendu ou le vôtre). Tous les outils restent dans les menus et F3."},
    {"Switch layouts for each stage of your work. Every tool stays in the menus and search.",
     "Changez d'agencement selon chaque étape de votre travail. Tous les outils restent dans les menus et la recherche."},
    {"The Bench you work on: tap to switch to another stage of your work (Sculpt, Paint, Pose, Topology, Render or your own). Every tool stays in the menus and search.",
     "L'Établi actif: cliquez pour passer à une autre étape de votre travail (Sculpture, Peinture, Pose, Topologie, Rendu ou le vôtre). Tous les outils restent dans les menus et la recherche."},
    {"This Bench shows the Tool sections for its stage. Click to show every section here; the Mesh menu and F3 always have them all.",
     "Cet Établi affiche les sections Outil de son étape. Cliquez pour toutes les afficher ici; le menu Maillage et F3 les ont toujours toutes."},
    {"Topology",
     "Topologie"},
    {"Undo last reset brings back the one you had",
     "Annuler la dernière réinit. rétablit celui que vous aviez"},
    {"Your own Bench: its trays and shelves as you left them.",
     "Votre propre Établi: ses tiroirs et étagères tels que vous les avez laissés."},
    // --- Surface distance (Move / Elastic Grab falloff along the surface) ---
    {"Surface distance",
     "Distance sur la surface"},
    {"Move and Elastic Grab measure the falloff along the surface from the point you grab, not through space: a lip under the cursor does not carry the other lip that lies inside the brush circle, and the cheek under the nose follows while the lip below stays. The reach is fixed when you press, so a long drag keeps to the patch it took hold of. Off (the default): the falloff is measured in space. Saved with the preferences, the project and brush files.",
     "Déplacer et Saisie élastique mesurent la décroissance le long de la surface depuis le point saisi, et non à travers l'espace : une lèvre sous le curseur n'entraîne pas l'autre lèvre qui se trouve dans le cercle du pinceau, et la joue sous le nez suit pendant que la lèvre du dessous reste en place. La portée est fixée à l'appui, donc un long glissement reste sur la zone saisie. Désactivé (par défaut) : la décroissance est mesurée dans l'espace. Enregistré avec les préférences, le projet et les fichiers de pinceau."},
    {"Already a member? Sign in with the member code from your welcome mail.",
     "Déjà membre ? Connectez-vous avec le code membre de votre e-mail de bienvenue."},
    {"Checking your code...",
     "Vérification de votre code..."},
    {"Checking your membership...",
     "Vérification de votre abonnement..."},
    {"Connect once to keep your membership active.",
     "Connectez-vous une fois pour garder votre abonnement actif."},
    {"Keep the current code",
     "Garder le code actuel"},
    {"Renew it to keep sculpting, then connect once. Your files are still here: open, save and export them below.",
     "Renouvelez-le pour continuer à sculpter, puis connectez-vous une fois. Vos fichiers sont toujours là : ouvrez-les, enregistrez-les et exportez-les ci-dessous."},
    {"Replace code",
     "Remplacer le code"},
    {"SculptForge on this device is for members. Sign in with the member code from your welcome mail.",
     "SculptForge sur cet appareil est réservé aux membres. Connectez-vous avec le code membre de votre e-mail de bienvenue."},
    {"Sign in with another member code (a new one from the welcome mail or support).",
     "Connectez-vous avec un autre code membre (un nouveau provenant de l'e-mail de bienvenue ou de l'assistance)."},
    {"Sign in",
     "Se connecter"},
    {"Signed in with your member code. Thank you for being a member!",
     "Connecté avec votre code membre. Merci d'être membre !"},
    {"Signed in with your member code.",
     "Connecté avec votre code membre."},
    {"That code has no membership, so your current one stays.",
     "Ce code n'a pas d'abonnement, votre abonnement actuel est donc conservé."},
    {"Signed in. Thank you for being a member!",
     "Connecté. Merci d'être membre !"},
    {"That isn't a member code: it has 26 letters and digits, as in your welcome mail.",
     "Ce n'est pas un code membre : il comporte 26 lettres et chiffres, comme dans votre e-mail de bienvenue."},
    {"That member code isn't active. Check it against your welcome mail; a code that was replaced stops working.",
     "Ce code membre n'est pas actif. Vérifiez-le dans votre e-mail de bienvenue ; un code remplacé cesse de fonctionner."},
    {"The code couldn't be stored on this device. Try again.",
     "Impossible d'enregistrer le code sur cet appareil. Réessayez."},
    {"The membership service couldn't be reached. Check the connection and try again.",
     "Impossible de joindre le service d'abonnement. Vérifiez la connexion et réessayez."},
    {"This device's date and time look wrong. Set them right, then try again.",
     "La date et l'heure de cet appareil semblent incorrectes. Réglez-les, puis réessayez."},
    {"Too many tries for now. Wait a few minutes, then try again.",
     "Trop de tentatives pour le moment. Attendez quelques minutes, puis réessayez."},
    {"No member code in what you copied. Copy it from your welcome mail, then tap Paste.",
     "Aucun code membre dans ce que vous avez copié. Copiez-le depuis votre e-mail de bienvenue, puis touchez Coller."},
    {"Your member code is in your welcome mail.",
     "Votre code membre se trouve dans votre e-mail de bienvenue."},
    {"Your membership doesn't renew: it ends on %s.",
     "Votre abonnement ne se renouvelle pas : il prend fin le %s."},
    {"Membership screen",
     "Écran d'abonnement"},
    {"Help > Membership",
     "Aide > Abonnement"},
    {"Your membership is in use on 2 devices. Sign out one of them to use it here:",
     "Votre abonnement est utilisé sur 2 appareils. Déconnectez l'un d'eux pour l'utiliser ici :"},
    {"%s, last used %s",
     "%s, dernière utilisation : %s"},
    {"A device",
     "Un appareil"},
    {"Signing that device out...",
     "Déconnexion de cet appareil..."},
    {"Lost it? Reply to your welcome mail and we'll send a new one. Not a member yet? See sculptforge.app.",
     "Vous l'avez perdu ? Répondez à votre e-mail de bienvenue et nous vous en enverrons un nouveau. Pas encore membre ? Consultez sculptforge.app."},
    {"Ctrl+click points and click the first one (or press Enter) to close the polygon and mask everything inside it; Ctrl+Alt unmasks. Backspace takes back the last point, Esc drops it. The far side is included.",
     "Faites Ctrl+clic pour placer des points et cliquez sur le premier (ou appuyez sur Enter) pour fermer le polygone et masquer tout ce qu'il contient ; Ctrl+Alt démasque. Backspace annule le dernier point, Esc l'abandonne. La face opposée est incluse."},
    // --- File > ArtCraft (PanelArtCraft.cpp) ---
    {"Add as Part",
     "Ajouter comme pièce"},
    {"ArtCraft usually saves them in %s",
     "ArtCraft les enregistre généralement dans %s"},
    {"Centre on the origin and drop to the floor",
     "Centrer sur l'origine et poser sur le sol"},
    {"Change folder...",
     "Changer de dossier..."},
    {"Choose folder...",
     "Choisir un dossier..."},
    {"Choose the folder ArtCraft saves its models in. SculptForge lists only that folder (and the folders directly in it), and only when you open the list; it never reads ArtCraft's settings or accounts.",
     "Choisissez le dossier où ArtCraft enregistre ses modèles. SculptForge ne liste que ce dossier (et les dossiers qu'il contient directement), et seulement quand vous ouvrez la liste ; il ne lit jamais les réglages ni les comptes d'ArtCraft."},
    {"Choose the folder ArtCraft saves your models in. Nothing is read until you choose it.",
     "Choisissez le dossier où ArtCraft enregistre vos modèles. Rien n'est lu tant que vous ne l'avez pas choisi."},
    {"Choose the folder Send to ArtCraft writes its GLB files to.",
     "Choisissez le dossier où Envoyer vers ArtCraft écrit ses fichiers GLB."},
    {"Clean up",
     "Nettoyer"},
    {"Export the visible Parts as a GLB (UVs, textures and vertex paint kept) into the send folder you chose, then show it there: drop it into ArtCraft's 3D import.",
     "Exporte les pièces visibles en GLB (UV, textures et peinture de sommets conservés) dans le dossier d'envoi choisi, puis l'y affiche : déposez-le dans l'import 3D d'ArtCraft."},
    {"Files only: nothing is run and no connection is made.",
     "Fichiers uniquement : rien n'est exécuté et aucune connexion n'est établie."},
    {"Fix mesh problems",
     "Réparer les problèmes du maillage"},
    {"Forget the ArtCraft folders",
     "Oublier les dossiers ArtCraft"},
    {"Generated models: check the terms of the model or service you used; SculptForge adds none.",
     "Modèles générés : vérifiez les conditions du modèle ou du service utilisé ; SculptForge n'en ajoute aucune."},
    {"List the models ArtCraft saved (.glb, .gltf, .obj) in the folder you chose, newest first, and open one. Nothing is opened by itself; a Clean up step follows (even surface, centred, on the floor).",
     "Liste les modèles enregistrés par ArtCraft (.glb, .gltf, .obj) dans le dossier choisi, les plus récents d'abord, et en ouvre un. Rien ne s'ouvre tout seul ; une étape de nettoyage suit (surface régulière, centré, posé sur le sol)."},
    {"Models folder...",
     "Dossier des modèles..."},
    {"No .glb, .gltf or .obj models here yet.",
     "Aucun modèle .glb, .gltf ou .obj ici pour l'instant."},
    {"Not shown: %zu links or oversized files",
     "Non affichés : %zu liens ou fichiers trop volumineux"},
    {"Open from ArtCraft",
     "Ouvrir depuis ArtCraft"},
    {"Open from ArtCraft...",
     "Ouvrir depuis ArtCraft..."},
    {"Problems found: %s",
     "Problèmes trouvés : %s"},
    {"Remesh to an even surface",
     "Remailler en une surface régulière"},
    {"Scale to the size of a new sphere",
     "Mettre à l'échelle d'une nouvelle sphère"},
    {"Send folder...",
     "Dossier d'envoi..."},
    {"Send to ArtCraft...",
     "Envoyer vers ArtCraft..."},
    // --- Displacement Map (Tool > Reshape) ---
    {"Apply Displacement Map",
     "Appliquer une carte de déplacement"},
    {"Apply Displacement Map...",
     "Appliquer une carte de déplacement..."},
    {"Choose...",
     "Choisir..."},
    {"Displacement Map",
     "Carte de déplacement"},
    {"Map file",
     "Fichier de la carte"},
    {"Midlevel",
     "Niveau médian"},
    {"Subdivide first",
     "Subdiviser d'abord"},
    {"How far white moves the surface, in scene units (negative: inside out).",
     "De combien le blanc déplace la surface, en unités de scène (négatif : vers l'intérieur)."},
    {"The map value that does not move the surface: 0.5, or 0 for a 0 to 1 map that only rises.",
     "La valeur de la carte qui ne bouge pas la surface : 0,5, ou 0 pour une carte de 0 à 1 qui ne fait que monter."},
    {"The Part needs UVs: UV Editor > Unwrap first.",
     "La pièce a besoin d'UV : Éditeur UV > Déplier d'abord."},
    {"Opens the Displacement Map window: moves the Part along its normals by a height map (PNG, EXR or TIFF, up to 16K or 32K a side) read through the Part's UVs. A UDIM set takes one map per tile.",
     "Ouvre la fenêtre Carte de déplacement : déplace la pièce le long de ses normales avec une carte de hauteur lue par ses UV (PNG, EXR ou TIFF, jusqu'à 16K ou 32K de côté). Un jeu UDIM prend une carte par tuile."},
    {"Privacy Policy",
     "Politique de confidentialité"},
    {"Terms of Use",
     "Conditions d'utilisation"},
    {"The App Store can't be reached for the membership right now. Check the connection and that you are signed in to the App Store, then try again.",
     "Impossible de joindre l'App Store pour l'abonnement pour le moment. Vérifiez votre connexion et assurez-vous d'être connecté à l'App Store, puis réessayez."},
    {"Try it free for %d days. After the trial the plan you pick renews at the price on its button. Cancel any time in Settings > your name > Subscriptions, at least 24 hours before the trial ends, and you pay nothing.",
     "Essayez gratuitement pendant %d jours. Après l'essai, la formule choisie se renouvelle au prix indiqué sur son bouton. Annulez à tout moment dans Réglages > votre nom > Abonnements, au moins 24 heures avant la fin de l'essai, et vous ne paierez rien."},
    {"SculptForge Membership is an auto-renewing subscription, monthly or yearly at the price on its button. Payment is charged to your Apple Account when you confirm the purchase, or when a free trial ends. It renews automatically unless you cancel at least 24 hours before the end of the current period, and your account is charged for the next period within 24 hours before it ends. Cancelling keeps it on until the end of the period you paid for. Manage or cancel it in Settings > your name > Subscriptions, or with the button below.",
     "SculptForge Membership est un abonnement à renouvellement automatique, mensuel ou annuel, au prix indiqué sur son bouton. Le paiement est facturé sur votre compte Apple lorsque vous confirmez l'achat ou à la fin d'un essai gratuit. Il se renouvelle automatiquement sauf si vous l'annulez au moins 24 heures avant la fin de la période en cours, et votre compte est facturé pour la période suivante dans les 24 heures précédant la fin de la période en cours. L'annulation maintient l'abonnement actif jusqu'à la fin de la période déjà payée. Gérez-le ou annulez-le dans Réglages > votre nom > Abonnements, ou à l'aide du bouton ci-dessous."},
    {"Welcome back",
     "Bon retour"},
    {"SculptForge stopped unexpectedly last time. It was not something you did, and your work was saved as you went.",
     "SculptForge s'est arrêté de manière inattendue la dernière fois. Vous n'y êtes pour rien, et votre travail a été enregistré au fur et à mesure."},
    {"just now",
     "à l'instant"},
    {"%d min ago",
     "il y a %d min"},
    {"%d h %d min ago",
     "il y a %d h %d min"},
    {"%d days ago",
     "il y a %d jours"},
    {"Saved at",
     "Enregistré à"},
    {"Untitled sculpt",
     "Sculpture sans titre"},
    {"Your last autosave",
     "Votre dernière sauvegarde automatique"},
    {"Restore my work",
     "Restaurer"},
    {"Start fresh",
     "Repartir à zéro"},
    {"Start fresh keeps the autosave until you next save or quit, so nothing is lost.",
     "Repartir à zéro conserve la sauvegarde automatique jusqu'au prochain enregistrement ou à la fermeture, rien n'est donc perdu."},
    {"Later keeps your autosave as it is, and asks again next time.",
     "Plus tard laisse la sauvegarde automatique telle quelle et repose la question la prochaine fois."},
    {"Enter restores. Esc starts fresh.",
     "Enter restaure. Esc repart à zéro."},
    {"Show log folder",
     "Ouvrir journaux"},
    {"Copy log",
     "Copier le journal"},
    {"Copied",
     "Copié"},
    {"Report it",
     "Signaler"},
    {"Opens the issue tracker on GitHub in your browser.",
     "Ouvre le suivi des problèmes sur GitHub dans votre navigateur."},
    {"Ask on Discord",
     "Aide sur Discord"},
    {"What stopped it:",
     "Cause de l'arrêt :"},
    {"Last thing it did:",
     "Dernière action effectuée :"},
    {"Version:",
     "Version :"},
    {"Graphics:",
     "Graphismes :"},
    {"Memory:",
     "Mémoire :"},
    {"Something ended it from outside (Force Quit, the system running out of memory, or a power cut).",
     "Quelque chose l'a arrêté de l'extérieur (arrêt forcé, manque de mémoire du système ou coupure de courant)."},
    {"The last log shows nothing out of the ordinary. The work was saved by the autosave.",
     "Le dernier journal ne montre rien d'inhabituel. Le travail a été conservé par la sauvegarde automatique."},
    {"Nothing is sent anywhere. The log stays on this computer unless you copy or attach it yourself.",
     "Rien n'est envoyé nulle part. Le journal reste sur cet ordinateur, sauf si vous le copiez ou le joignez vous-même."},
    {"Last line of its log:",
     "Dernière ligne du journal :"},
    // --- Still Render (Material palette) ---
    {"%d of %d samples", "%d sur %d échantillons"},
    {"(restarted: the scene changed)", "(redémarré : la scène a changé)"},
    {"Aperture", "Ouverture"},
    {"Aperture %.2f", "Ouverture %.2f"},
    {"Blur what is nearer or farther than the focus, like a camera lens. The model's centre is sharp.", "Floute ce qui est plus proche ou plus éloigné de la mise au point, comme un objectif photo. Le centre du modèle reste net."},
    {"Build a still from many frames of the view: clean edges, soft shadows from the environment's light and, if you turn it on, depth of field. The window shows the image growing; Stop keeps what is there. Size and shape come from Save Render's choices above. Nothing runs until you press this.", "Construit une image fixe à partir de nombreuses images de la vue : bords nets, ombres douces de l'éclairage ambiant et, si vous l'activez, profondeur de champ. La fenêtre montre l'image qui s'affine ; Arrêter conserve le résultat actuel. La taille et le format proviennent des choix d'Enregistrer le rendu ci-dessus. Rien ne se lance tant que vous n'appuyez pas ici."},
    {"Depth of field", "Prof. de champ"},
    {"Focus", "Mise au point"},
    {"Focus %.2f", "Mise au point %.2f"},
    {"How dark the cast shadows get: 0 none, 1 as the light says.", "Intensité des ombres portées : 0 aucune, 1 selon l'éclairage."},
    {"How many directions of the environment's light cast shadows in each frame. More directions give smoother soft shadows sooner, at a cost per frame.", "Nombre de directions de l'éclairage ambiant projetant des ombres dans chaque image. Plus de directions donnent plus vite des ombres douces et lisses, au prix d'un coût par image."},
    {"How many frames are added up. More is cleaner (smoother shadows, cleaner edges) and takes longer: 16 is a quick look, 64 a good still, 256 for the final. Stop keeps what is there.", "Nombre d'images cumulées. Plus il y en a, plus le rendu est propre (ombres plus douces, bords plus nets) et plus c'est long : 16 pour un aperçu rapide, 64 pour une bonne image fixe, 256 pour le rendu final. Arrêter conserve le résultat actuel."},
    {"Lights per frame", "Lumières/image"},
    {"Lights per frame %d", "Lumières/image %d"},
    {"Render Still", "Rendu fixe"},
    {"Render a ring of stills turning once round the model, at a lower sample count each, into a folder you choose (PNG files, turntable_000.png and on).", "Rend une série d'images fixes faisant un tour complet du modèle, avec moins d'échantillons chacune, dans le dossier de votre choix (fichiers PNG, à partir de turntable_000.png)."},
    {"Samples", "Échantillons"},
    {"Samples %d", "Échantillons %d"},
    {"Save EXR", "Sauver EXR"},
    {"Save PNG", "Sauver PNG"},
    {"Save the still as a PNG in your library (Library > Image lists it).", "Enregistre l'image fixe en PNG dans votre bibliothèque (visible dans Library > Image)."},
    {"Save the still as an EXR (linear light, half floats) in your library, for compositing.", "Enregistre l'image fixe en EXR (lumière linéaire, demi-flottants) dans votre bibliothèque, pour le compositing."},
    {"Show Still", "Voir l'image"},
    {"Size and shape: Save Render's", "Taille et format : d'Enregistrer le rendu"},
    {"Still Render", "Still Render"},
    {"Stop the still; the image so far stays.", "Arrête l'image fixe ; le rendu obtenu jusqu'ici est conservé."},
    {"The first frame is on its way...", "La première image arrive..."},
    {"The lens size: larger blurs more.", "La taille de l'objectif : plus il est grand, plus c'est flou."},
    {"Where the sharp plane sits, from the near side of the model (-1) to the far side (1).", "Position du plan net, du côté proche du modèle (-1) au côté éloigné (1)."},
    // --- Still Render (Material palette) ---
    {"Match view brightness", "Même luminosité que la vue"},
    {"Shadows take light away, so a still is darker than the view. On: it is lifted so the picture averages what the view shows. Off: exactly as the shadows leave it.", "Les ombres retirent de la lumière, donc une image fixe est plus sombre que la vue. Activé : la luminosité est relevée pour que l'image corresponde en moyenne à ce qu'affiche la vue. Désactivé : exactement telle que les ombres la laissent."},
    {"Your first %d days are free",
     "Vos %d premiers jours sont gratuits"},
    {"Try everything free for %d days. After that, continue with a SculptForge membership. Members also get a vote on what we build next. You can manage or cancel it any time in your %s account settings.",
     "Essayez tout gratuitement pendant %d jours. Ensuite, continuez avec une adhésion SculptForge. Les membres peuvent aussi voter pour ce que nous développerons ensuite. Vous pouvez la gérer ou l'annuler à tout moment dans les paramètres de votre compte %s."},
    {"SculptForge membership",
     "Adhésion SculptForge"},
    {"Continue with a SculptForge membership through %s. Members also get a vote on what we build next. You can manage or cancel it any time in your account settings there.",
     "Continuez avec une adhésion SculptForge via %s. Les membres peuvent aussi voter pour ce que nous développerons ensuite. Vous pouvez y gérer ou annuler votre adhésion à tout moment dans les paramètres de votre compte."},
    // --- Tube / curve polish ---
    {"%s is repeated along %s as %s. This Part is the %s: edit the curve or the source, the result follows.", "%s est répété le long de %s pour former %s. Cette Pièce sert de %s : modifiez la courbe ou la source, le résultat suit."},
    {"A curve's points stay on the surface of the other visible Parts while you move them (the gizmo and a dragged dot). Off: they go where you put them.", "Les points d'une courbe restent sur la surface des autres Pièces visibles quand vous les déplacez (gizmo et point glissé). Désactivé : ils vont là où vous les placez."},
    {"Add the point on each side of the selected ones.", "Ajoute le point de chaque côté des points sélectionnés."},
    {"Click to place points one by one: each click adds a point to the curve being built, on the model where Snap to surfaces finds it. Drag to turn the view between points (Lock view off). Enter, Next line, Esc or Draw Tube off ends the line; the next click starts a new one.", "Cliquez pour placer les points un par un : chaque clic ajoute un point à la courbe en cours, sur le modèle là où Aimanter aux surfaces le détecte. Glissez pour tourner la vue entre deux points (Verrouiller la vue désactivé). Enter, Ligne suivante, Esc ou désactiver Dessiner un tube termine la ligne ; le clic suivant en commence une nouvelle."},
    {"Edit the curve", "Modifier la courbe"},
    {"Edit the source", "Modifier la source"},
    {"Edit the source Part", "Modifier la Pièce source"},
    {"Keep on surface", "Maintenir sur la surface"},
    {"Lock view", "Verrouiller la vue"},
    {"Points: a drag places the point where you let go and the view stays still. Off (the default): a click places a point and a drag turns the view, so you can go round the model while you place points.", "Points : un glissement place le point où vous relâchez et la vue reste fixe. Désactivé (par défaut) : un clic place un point et un glissement tourne la vue, pour faire le tour du modèle tout en plaçant des points."},
    {"Scales the radius of the selected points by one factor (every point when none is selected), so the differences between them stay. Shift+click or Ctrl+Shift+drag a loop selects several.", "Met à l'échelle le rayon des points sélectionnés par un même facteur (tous les points si aucun n'est sélectionné), pour préserver les écarts entre eux. Shift+clic ou tracer une boucle avec Ctrl+Shift+glisser en sélectionne plusieurs."},
    {"Select all", "Tout sélectionner"},
    {"Select every point of this curve or tube (orange). Ctrl+Shift+drag a loop around dots selects those.", "Sélectionne tous les points de cette courbe ou de ce tube (orange). Tracer une boucle autour des points avec Ctrl+Shift+glisser sélectionne ceux-ci."},
    {"Select the Part being repeated so you can sculpt it. The copies along the curve follow the source while you edit it; come back to the curve from the source's Tube panel.", "Sélectionne la Pièce répétée pour la sculpter. Les copies le long de la courbe suivent la source pendant que vous la modifiez ; revenez à la courbe depuis le panneau Tube de la source."},
    {"Select the result", "Sélectionner le résultat"},
    {"Take the outer points off the selection (a run of points gets two shorter).", "Retire les points extérieurs de la sélection (une suite de points perd deux points)."},
    {"Thickness of all x%.2f", "Épaisseur de tous x%.2f"},
    {"Thickness of selected x%.2f", "Épaisseur de la sélection x%.2f"},
    {"result", "résultat"},
    {"source", "source"},
    // --- Generate 3D setup: key on paste, one confirm, Options (feat/ai-setup-flow) ---
    {"Hunyuan3D licence: not for use in the EU, UK or South Korea.", "Licence Hunyuan3D : pas d'usage dans l'UE, au Royaume-Uni ni en Corée du Sud."},
    {" %d candidates: %d generations.", " %d candidats : %d générations."},
    {"%s elapsed.", "%s écoulé."},
    {"%s elapsed. %s a generation on your %s key.", "%s écoulé. %s par génération sur ta clé %s."},
    {"A sketch, concept, photo or render: one object on a plain background works best.", "Un croquis, un concept, une photo ou un rendu : un seul objet sur un fond uni donne le meilleur résultat."},
    {"Allow also lets Generate 3D and later AI steps send to %s (Preferences > AI can revoke it).", "Autoriser laisse aussi Générer en 3D et les étapes AI suivantes envoyer à %s (Préférences > AI peut le révoquer)."},
    {"Allow and create", "Autoriser et créer"},
    {"Allow and generate", "Autoriser et générer"},
    {"Allow and send", "Autoriser et envoyer"},
    {"Any fal.ai image-to-3D model id, for a model the list doesn't have.", "N'importe quel id de modèle image vers 3D de fal.ai, pour un modèle absent de la liste."},
    {"Asked once for %s. Preferences > AI can revoke it.", "Demandé une fois pour %s. Préférences > AI peut le révoquer."},
    {"Asks once before the first send.", "Demande une fois avant le premier envoi."},
    {"Basic API access covers Extreme Low and Low (a Creator plan or higher).", "L'accès API de base couvre Extreme Low et Low (forfait Creator ou supérieur)."},
    {"Describe one object: \"a cartoon fox sitting\"", "Décris un objet : \"un renard de dessin animé assis\""},
    {"Describe the model first", "Décris d'abord le modèle"},
    {"Drop an image here", "Dépose une image ici"},
    {"Drop or choose an image first", "Dépose ou choisis d'abord une image"},
    {"Kept exactly as generated (Ctrl+Z removes it).", "Gardé tel que généré (Ctrl+Z le retire)."},
    {"Key saved (...%s)", "Clé enregistrée (...%s)"},
    {"No key yet.", "Pas encore de clé."},
    {"Optional: raises the free daily allowance.", "Facultatif : augmente le quota quotidien gratuit."},
    {"Options", "Options"},
    {"or click to choose a file", "ou clique pour choisir un fichier"},
    {"Or drop another image onto the window", "Ou dépose une autre image sur la fenêtre"},
    {"Paste your %s key above to generate.", "Colle ta clé %s ci-dessus pour générer."},
    {"Paste your key", "Colle ta clé"},
    {"Press Enter to save the key", "Appuie sur Entrée pour enregistrer la clé"},
    {"Remove key", "Retirer la clé"},
    {"Runs on this computer: nothing is sent.", "S'exécute sur cet ordinateur : rien n'est envoyé."},
    {"Sends to %s: %s a generation (list price) on your %s key.", "Envoie à %s : %s par génération (prix public) sur ta clé %s."},
    {"Sends to %s. %s", "Envoie à %s. %s"},
    {"Sends to %s. %s.", "Envoie à %s. %s."},
    {"Service", "Service"},
    {"The model you pick becomes:", "Le modèle choisi devient :"},
    {"Using %s from the environment", "Utilise %s depuis l'environnement"},
    {"You: %s a generation (list price), billed to your %s key", "Toi : %s par génération (prix public), facturé sur ta clé %s"},
    {"A turn around the model with Eevee, in the look you picked: the frames are saved in a folder in the Renders folder and play here as a loop.",
     "Une rotation autour du modèle avec Eevee, selon l'éclairage choisi : les images sont enregistrées dans un dossier du dossier Renders et lues ici en boucle."},
    {"Asking Blender which version it is...",
     "Vérification de la version de Blender..."},
    {"Back to Renderers",
     "Retour aux moteurs"},
    {"Blender (for Eevee)",
     "Blender (pour Eevee)"},
    {"Blender changed",
     "Blender modifié"},
    {"Choose Blender...",
     "Choisir Blender..."},
    {"Choose your Blender (3.6 or newer). It runs as its own program, headless, only to render; nothing runs until you choose it.",
     "Choisissez votre Blender (3.6 ou ultérieur). Il s'exécute comme son propre programme, sans interface, uniquement pour le rendu ; rien ne se lance avant votre choix."},
    {"Eevee (Blender)",
     "Eevee (Blender)"},
    {"Eevee renders through your own Blender (3.6 or newer), started without a window only to render. Choose it once:",
     "Eevee effectue le rendu via votre propre Blender (3.6 ou ultérieur), lancé sans fenêtre uniquement pour le rendu. Choisissez-le une fois :"},
    {"Go back to the renderers your render helper finds.",
     "Revenir aux moteurs de rendu détectés par votre assistant de rendu."},
    {"Hero Still",
     "Image principale"},
    {"How many frames one turn around the model has (2 to 120).",
     "Nombre d'images pour une rotation autour du modèle (2 à 120)."},
    {"One still of this view with Eevee, in the look you picked (it saves a PNG in the Renders folder).",
     "Une image fixe de cette vue avec Eevee, selon l'éclairage choisi (enregistre un PNG dans le dossier Renders)."},
    {"Or, with Blender 3.6 or newer on this computer: a hero still or a turntable with Eevee.",
     "Ou, avec Blender 3.6 ou ultérieur sur cet ordinateur : une image principale ou une vue tournante avec Eevee."},
    {"Render with Eevee through your own Blender 3.6 or newer: a hero still or a turntable.",
     "Effectuer le rendu avec Eevee via votre propre Blender 3.6 ou ultérieur : une image principale ou une vue tournante."},
    {"SculptForge runs this program as a separate process, without a window, only to render with Eevee. It starts with Blender's factory settings: none of your add-ons or scripts. Only use one you trust.",
     "SculptForge lance ce programme dans un processus séparé, sans fenêtre, uniquement pour le rendu avec Eevee. Il démarre avec les réglages d'usine de Blender : aucun de vos modules complémentaires ni scripts. N'utilisez qu'une version de confiance."},
    {"Studio: soft key, fill and rim lights on a light grey room. Rim: a dark room with two strong back lights. Outdoor: sun and sky.",
     "Studio : lumières clé, d'appoint et de contour douces dans une pièce gris clair. Contre-jour : pièce sombre avec deux contre-jours puissants. Extérieur : soleil et ciel."},
    {"The Hydra renderers your render helper finds (its own plugin paths), or Eevee through your own Blender (3.6 or newer: a hero still or a turntable). Default is the helper's own (the fast preview renderer that comes with OpenUSD).",
     "Les moteurs de rendu Hydra détectés par votre assistant de rendu (ses propres chemins de plugins), ou Eevee via votre propre Blender (3.6 ou ultérieur : une image principale ou une vue tournante). Par défaut, celui de l'assistant est utilisé (le moteur d'aperçu rapide fourni avec OpenUSD)."},
    {"Turntable frames",
     "Images de rotation"},
    {"Turntable, frame %d / %d",
     "Vue tournante, image %d / %d"},
    {"Use Eevee (Blender)",
     "Utiliser Eevee (Blender)"},
    {"Use This Blender",
     "Utiliser ce Blender"},
    {"Use the Blender found on your computer (you confirm it before it runs).",
     "Utiliser le Blender trouvé sur votre ordinateur (vous confirmez avant son lancement)."},
    {"Use this Blender?",
     "Utiliser ce Blender ?"},
    // --- 2027 preview ---
    {"The 2027 interface, on by default; untick this to go back to Classic.",
     "L'interface 2027, activée par défaut ; décochez pour revenir à la Classique."},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.",
     "Rayon du pinceau en pixels d'écran (0,5 à 800). [ et ] le changent de 10 pour cent. Faites glisser, ou Ctrl+clic pour saisir."},
    {"Draw Tools and the bar as solid panels, not tinted glass over the model (the clearest text on bright clay).",
     "Dessine les Outils et la barre en panneaux pleins, sans verre teinté au-dessus du modèle (le texte le plus net sur de l'argile claire)."},
    {"Falloff curve: drag the dot to make the tip harder or softer (double-click resets)",
     "Courbe d'atténuation : faites glisser le point pour rendre la pointe plus dure ou plus douce (double-clic pour réinitialiser)"},
    {"Hide the bar (a Bar pill brings it back)",
     "Masquer la barre (une pastille Barre la ramene)"},
    {"Hide Tools (a Tools pill brings it back)",
     "Masquer les Outils (une pastille Outils les ramene)"},
    {"Library: brushes, materials, alphas and packs",
     "Bibliothèque : pinceaux, matériaux, alphas et packs"},
    {"Light (Daylight Atelier)",
     "Clair (Daylight Atelier)"},
    {"Mask: paint a mask to protect parts of the surface",
     "Masque : peignez un masque pour protéger des parties de la surface"},
    {"Show or hide each panel. Each also folds to a labeled pill over the 3D view, and Clean view hides both.",
     "Affiche ou masque chaque panneau. Chacun se replie aussi en pastille nommee au-dessus de la vue 3D, et la Vue épurée masque les deux."},
    {"Show the bar",
     "Afficher la barre"},
    {"Keep open", "Garder ouvert"},
    {"Bar is full, remove one first", "La barre est pleine, retirez-en un d'abord"},
    {"Remove from bar", "Retirer de la barre"},
    {"Move left", "Déplacer à gauche"},
    {"Move right", "Déplacer à droite"},
    {"Reset bar", "Réinitialiser la barre"},
    {"Add to the bar", "Ajouter à la barre"},
    {"More space",
     "Plus d'espace"},
    {"Every panel glides away and one pill stays (Shift+Tab; the pill's Show panels brings them back)",
     "Tous les panneaux s'effacent et une pastille reste (Maj+Tab ; « Afficher les panneaux » les ramène)"},
    {"Bring Tools, rails and the rest back (Shift+Tab does the same)",
     "Ramène les outils, les rails et le reste (Maj+Tab fait de même)"},
    {"click for this family's brushes",
     "Clic pour voir les brosses de cette famille"},
    {"One home for each control: the bar holds the brushes, Size, Intensity and, under More, the settings, so the mode row, the left rail and the brush row fold away. Each can be brought back from View > Panels.",
     "Une place pour chaque commande : la barre contient les brosses, Taille, Intensité et, sous Plus, les réglages ; la rangée de modes, le rail gauche et la rangée de brosses se replient. Chacun revient depuis Vue > Panneaux."},
    {"The brushes of the family, the brush look, Size, Intensity and Falloff. Folded, a Bar pill brings it back.",
     "Les brosses de la famille, l'aspect de la brosse, Taille, Intensité et Atténuation. Repliée, une pastille Barre la ramène."},
    {"The families of brushes, Mask and the Library. Folded, a Tools pill brings it back.",
     "Les familles de brosses, Masque et la Bibliothèque. Repliée, une pastille Outils la ramène."},
    {"The history strip: every stroke as a tick. Folded, a History tab brings it back.",
     "La bande d'historique : chaque trait en repère. Repliée, un onglet Historique la ramène."},
    {"The small head that turns with the view.",
     "La petite tête qui tourne avec la vue."},
    {"The view's axes or orientation widget in the corner.",
     "Le widget d'axes ou d'orientation de la vue, dans le coin."},
    {"Show panels",
     "Afficher les panneaux"},
    {"Calm layout",
     "Disposition calme"},
    {"Axes gizmo",
     "Indicateur d'axes"},
    {"Show Tools",
     "Afficher les Outils"},
    {"Solid panels",
     "Panneaux pleins"},
    {"Bar",
     "Barre"},
    {"2027 in plaster and bronze instead of graphite and ember.",
     "2027 en platre et bronze au lieu de graphite et braise."},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The curve beside it shows how the strength drops from the centre to the edge.",
     "L'atténuation du pinceau : sous 0 une pointe large et dure, au-dessus de 0 une pointe douce. La courbe à côté montre comment la force baisse du centre au bord."},
    {"Tools and the bar",
     "Les Outils et la barre"},
    // --- Silhouette view, saved views, lens ---
    {"3/4 view", "Vue 3/4"},
    {"A light outline on a dark ground instead.", "Un contour clair sur fond sombre à la place."},
    {"A small window with the model as a flat dark outline on a light ground, from the view you work in (it follows as you orbit) or from a saved view. A quick check that the form reads at a glance. Costs nothing while it is closed.", "Une petite fenêtre affichant le modèle en contour sombre plat sur fond clair, depuis la vue de travail (elle suit vos rotations) ou une vue enregistrée. Un moyen rapide de vérifier que la forme se lit au premier coup d'oeil. Ne coûte rien lorsqu'elle est fermée."},
    {"From the view", "Depuis la vue"},
    {"From the view: the outline follows the view as you orbit. Or pick a saved view to keep checking the model against one fixed angle while you work from another.", "Depuis la vue : le contour suit la vue lorsque vous tournez autour. Ou choisissez une vue enregistrée pour vérifier le modèle sous un angle fixe pendant que vous travaillez sous un autre."},
    {"Go to this saved view (Numpad 0 goes to the last one used; the key before its name goes to it). Right-click to rename it, set it to the current view, or delete it.", "Aller à cette vue enregistrée (Numpad 0 revient à la dernière utilisée ; la touche avant son nom y accède). Clic droit pour la renommer, la définir sur la vue actuelle ou la supprimer."},
    {"Lens", "Objectif"},
    {"Look at the model from a quarter turn off the front, a little above, in perspective. Front, Side and Top are the numpad views.", "Regarder le modèle avec un quart de tour depuis la face, légèrement en plongée, en perspective. Face, Côté et Dessus sont les vues du pavé numérique."},
    {"Mirror the outline left to right: a quick way to see the form with fresh eyes.", "Inverser le contour horizontalement : un moyen rapide de voir la forme d'un oeil neuf."},
    {"Rename or update", "Renommer ou mettre à jour"},
    {"Rename this view, or set it to the current view.", "Renommer cette vue ou la définir sur la vue actuelle."},
    {"Set to the current view", "Définir sur la vue actuelle"},
    {"Silhouette from", "Silhouette depuis"},
    {"Silhouette view", "Vue silhouette"},
    {"The viewport's lens in millimetres, as on a full-frame camera (35 mm film, 24 mm tall frame): short (15-35 mm) exaggerates perspective, long (85-300 mm) flattens it, which helps judge proportions. The field of view in degrees is beside it. Orthographic views don't use it. Saved with the project; Ctrl+click to type.", "L'objectif de la vue en millimètres, comme sur un appareil plein format (film 35 mm, cadre de 24 mm de haut) : court (15-35 mm) accentue la perspective, long (85-300 mm) l'aplatit, ce qui aide à juger les proportions. Le champ de vision en degrés est affiché à côté. Non utilisé en vue orthographique. Enregistré avec le projet ; Ctrl+click pour saisir."},
    // --- File > Export > Turntable video (PanelTurntable.cpp) ---
    {"%d frames, %d x %d, %.1f degrees apart: a full turn that loops with no repeated picture.", "%d images, %d x %d, espacées de %.1f degrés : un tour complet en boucle sans image répétée."},
    {"%d px, long side", "%d px, côté long"},
    {"A GIF looks choppier than an MP4: choose MP4 wherever the site accepts it.", "Un GIF est plus saccadé qu'un MP4 : choisissez MP4 partout où le site l'accepte."},
    {"A file with this name is replaced.", "Un fichier portant ce nom sera remplacé."},
    {"Dark", "Sombre"},
    {"Ease in/out", "Lissage entrée/sortie"},
    {"Even", "Constante"},
    {"Frame %d of %d, %d:%02d so far", "Image %d sur %d, %d:%02d écoulé"},
    {"Frame rate", "Fréquence d'images"},
    {"MP4 video", "Vidéo MP4"},
    {"Making the turntable", "Création de la vidéo de rotation"},
    {"Save PNG frames for an editor instead", "Enregistrer plutôt des images PNG pour un éditeur"},
    {"Tall 9:16", "Vertical 9:16"},
    {"The model turned once round, from the view's angle and tilt, into one file. Parts you hid stay hidden.", "Le modèle effectue un tour complet, selon l'angle et l'inclinaison de la vue, dans un seul fichier. Les parties masquées restent masquées."},
    {"Transparent", "Transparent"},
    {"Transparent works for a GIF or PNG frames only: an MP4 has no transparency.", "Transparent fonctionne uniquement pour un GIF ou des images PNG : un MP4 ne gère pas la transparence."},
    {"Turn the model once round into an MP4 video or a looping GIF (or PNG frames for an editor).", "Faites effectuer un tour complet au modèle pour créer une vidéo MP4 ou un GIF en boucle (ou des images PNG pour un éditeur)."},
    {"Turntable video", "Vidéo de rotation"},
    {"Wide 16:9", "Horizontal 16:9"},
    {"frames a second", "images par seconde"},
    // Export timelapse: the "needs ffmpeg" dialog (PanelTimeline.cpp)
    {"1. Install it: open a terminal, paste this command and press Enter:", "1. Installez-le : ouvrez un terminal, collez cette commande et appuyez sur Enter :"},
    {"1. Install it: open PowerShell (Start menu, type PowerShell), paste this command and press Enter. It works on Windows 10 and 11:", "1. Installez-le : ouvrez PowerShell (menu Démarrer, tapez PowerShell), collez cette commande et appuyez sur Enter. Fonctionne sous Windows 10 et 11 :"},
    {"1. Install it: open Terminal (Applications > Utilities), paste this command and press Enter:", "1. Installez-le : ouvrez Terminal (Applications > Utilitaires), collez cette commande et appuyez sur Enter :"},
    {"2. Or, if you already have an ffmpeg program file (a static build you extracted), pick it. Nothing else to set up.", "2. Ou, si vous avez déjà un fichier programme ffmpeg (une version statique que vous avez extraite), sélectionnez-le. Rien d'autre à configurer."},
    {"2. Or, if you already have an ffmpeg program file, pick it. Nothing else to set up.", "2. Ou, si vous avez déjà un fichier programme ffmpeg, sélectionnez-le. Rien d'autre à configurer."},
    {"2. Or, if you already have ffmpeg (a zip you downloaded and extracted), pick ffmpeg.exe: it is in the zip's bin folder. Nothing else to set up.", "2. Ou, si vous avez déjà ffmpeg (un fichier zip que vous avez téléchargé et extrait), sélectionnez ffmpeg.exe : il se trouve dans le dossier bin du zip. Rien d'autre à configurer."},
    {"Back to sculpting; Export timelapse brings this back.", "Retour à la sculpture ; Exporter le timelapse réaffiche cette fenêtre."},
    {"Choose the ffmpeg program you already have; SculptForge remembers it.", "Choisissez le programme ffmpeg que vous avez déjà ; SculptForge le mémorise."},
    {"Copied. Paste it, press Enter, wait until it finishes, then press Check again.", "Copié. Collez-la, appuyez sur Enter, attendez la fin, puis cliquez sur Vérifier à nouveau."},
    {"Copy the install command, to paste in a terminal.", "Copiez la commande d'installation pour la coller dans un terminal."},
    {"ffmpeg is still not found. If the install just finished, wait a moment and press Check again; or pick the program (step 2).", "ffmpeg est toujours introuvable. Si l'installation vient de se terminer, attendez un instant et cliquez sur Vérifier à nouveau ; ou sélectionnez le programme (étape 2)."},
    {"Found ffmpeg: ", "ffmpeg trouvé : "},
    {"If PowerShell says winget is not recognized, install \"App Installer\" from the Microsoft Store, or use step 2.", "Si PowerShell indique que winget n'est pas reconnu, installez \"App Installer\" depuis le Microsoft Store, ou utilisez l'étape 2."},
    {"Look for ffmpeg again and, when it is there, export the timelapse.", "Recherchez à nouveau ffmpeg et, lorsqu'il est présent, exportez le timelapse."},
    {"Pick ffmpeg", "Choisir ffmpeg"},
    {"Pick ffmpeg...", "Choisir ffmpeg..."},
    {"SculptForge makes the video with ffmpeg, a free video program. It isn't on this computer yet. Two ways to get it:", "SculptForge crée la vidéo avec ffmpeg, un programme vidéo gratuit. Il n'est pas encore sur cet ordinateur. Deux façons de l'obtenir :"},
    {"Then press Check again: the export starts. No restart needed.", "Cliquez ensuite sur Vérifier à nouveau : l'exportation démarre. Aucun redémarrage nécessaire."},
    {"The timelapse needs ffmpeg", "Le timelapse nécessite ffmpeg"},
    {"This needs Homebrew (brew.sh). No Homebrew? Use step 2.", "Nécessite Homebrew (brew.sh). Pas de Homebrew ? Utilisez l'étape 2."},
    {"History", "Historique"},
    {"Open the history strip: every step you made, to go back to any of them.", "Ouvre la bande d'historique : chaque étape réalisée, pour revenir à n'importe laquelle."},
    {"%s on screen = %s on the model, at the point under the cursor (the model's own units; it changes as you zoom).", "%s à l'écran = %s sur le modèle, au point sous le curseur (les unités propres au modèle ; change avec le zoom)."},
    {"Save options", "Options d'enregistrement"},
    {"Save, Save As and a quick snapshot of the model.", "Enregistrer, Enregistrer sous et un instantané rapide du modèle."},
    {"Saves the project. The orange dot means unsaved changes, the check means everything is saved. Long-press, or use the arrow beside it, for Save As.", "Enregistre le projet. Le point orange indique des modifications non enregistrées, la coche que tout est enregistré. Appui long, ou la flèche à côté, pour Enregistrer sous."},
    // --- Parametric Head (PanelParamHead.cpp) ---
    {"-1 is the average masculine face's shape and 1 the average feminine one's, as the head model learned them from real scans; 0 is in between, and out to -2 or 2 it goes as far again. Double-click to put it back to 0.", "-1 est la forme moyenne d'un visage masculin et 1 celle d'un visage féminin, tels que le modèle de tête les a appris de scans réels ; 0 est entre les deux, et jusqu'à -2 ou 2 il va encore aussi loin. Double-cliquez pour revenir à 0."},
    {"A mix of the four groups the head model was trained with (Google's GNM): African, Asian, European, Middle Eastern. Each slider is a weight and only the proportions count; mixing them gives in-between faces, and the shape sliders refine from there. The model learned these from scans, so the differences are subtle, as between real people. Double-click a slider for the even mix.", "Un mélange des quatre groupes sur lesquels le modèle de tête a été entraîné (GNM de Google) : africain, asiatique, européen, moyen-oriental. Chaque curseur est un poids et seules les proportions comptent ; les mélanger donne des visages intermédiaires, et les curseurs de forme affinent ensuite. Le modèle les a appris de scans, donc les différences sont subtiles, comme entre de vraies personnes. Double-cliquez sur un curseur pour le mélange égal."},
    {"A new random face (the expression stays): a varied, natural face, never extreme. Click again for another; Reset Face goes back to the average.", "Un nouveau visage au hasard (l'expression reste) : un visage varié et naturel, jamais extrême. Cliquez encore pour un autre ; Réinitialiser le visage revient à la moyenne."},
    {"Ancestry", "Origines"},
    {"Ancestry back to an even mix, Strength to 1, Masculine - Feminine and every face-shape slider back to 0: the average head.", "Origines en mélange égal, Force à 1, Masculin - Féminin et tous les curseurs de forme du visage à 0 : la tête moyenne."},
    {"Character: how far the face is from the average head, as a multiple of everything above and the face shapes (1 is as set, 0 the average head, up to 3 a caricature). Random Face sets 1.5 so random people look clearly different. Double-click to put it back to 1.", "Caractère : à quel point le visage s'éloigne de la tête moyenne, en multiple de tout ce qui précède et des formes du visage (1 tel quel, 0 la tête moyenne, jusqu'à 3 une caricature). Visage au hasard met 1,5 pour que les personnes au hasard soient nettement différentes. Double-cliquez pour revenir à 1."},
    {"Face shape", "Forme du visage"},
    {"Masculine - Feminine", "Masculin - Féminin"},
    {"Mouth and eye sliders", "Curseurs de bouche et d'yeux"},
    {"African", "Africain"},
    {"Asian", "Asiatique"},
    {"European", "Européen"},
    {"Middle Eastern", "Moyen-Orient"},
    {"Smile", "Sourire"},
    {"Wide Smile", "Grand sourire"},
    {"Frown", "Moue triste"},
    {"Surprise", "Surprise"},
    {"Disgust", "Dégoût"},
    {"Snarl", "Rictus"},
    {"Squint", "Plisser les yeux"},
    {"Scrunch", "Grimace"},
    {"Wide Mouth", "Étirer"},
    {"Pucker", "Bisou"},
    {"Oh", "Oh"},
    {"Puff Cheeks", "Joues gonflées"},
    {"Cheeks In", "Joues creusées"},
    {"Lips In", "Lèvres rentrées"},
    {"Wink Left", "Clin d'oeil gauche"},
    {"Wink Right", "Clin d'oeil droit"},
    {"A realistic human head you shape with sliders, then sculpt.", "Une tête humaine réaliste que vous façonnez avec des curseurs, puis sculptez."},
    {"Back to the sliders: a new Parametric Head with the shape you last sculpted from (the sculpting is discarded; save it first to keep it).", "Retour aux curseurs : une nouvelle Tête paramétrique avec la forme dont vous êtes parti pour sculpter (la sculpture est abandonnée ; enregistrez-la avant pour la garder)."},
    {"Both eyes alike", "Les deux yeux pareils"},
    {"Done shaping: divide the head twice (about 250,000 polygons, step down with the subdivision levels) so it is ready for brushes. The sliders stop here; Shape Again brings them back.", "Forme terminée : divise la tête deux fois (environ 250 000 polygones ; redescendez avec les niveaux de subdivision) pour qu'elle soit prête pour les pinceaux. Les curseurs s'arrêtent ici ; Façonner à nouveau les ramène."},
    {"Each slider is one way real heads differ, from the scans the model was learned from: the first ones change the most (overall size and proportions), later ones finer features. 0 is the average; double-click a slider to put it back to 0.", "Chaque curseur est une façon dont les vraies têtes diffèrent, d'après les scans dont le modèle a appris : les premiers changent le plus (taille et proportions générales), les suivants des traits plus fins. 0 est la moyenne ; double-cliquez sur un curseur pour le remettre à 0."},
    {"Every mouth and eye slider back to 0: a neutral face.", "Tous les curseurs de bouche et d'yeux à 0 : un visage neutre."},
    {"Expression", "Expression"},
    {"Left eye", "Oeil gauche"},
    {"More face shapes", "Plus de formes du visage"},
    {"Mouth", "Bouche"},
    {"Mouth, lips, jaw and cheeks, from the biggest movement to the smallest.", "Bouche, lèvres, mâchoire et joues, du plus grand mouvement au plus petit."},
    {"New Parametric Head", "Nouvelle tête paramétrique"},
    {"One set of sliders moves both eyes and lids as mirror images. Off: a set for each eye (a wink, an asymmetric squint).", "Un seul jeu de curseurs bouge les deux yeux et paupières en miroir. Désactivé : un jeu par oeil (un clin d'oeil, un plissement asymétrique)."},
    {"Parametric Head", "Tête paramétrique"},
    {"Random Face", "Visage au hasard"},
    {"Reset Expression", "Réinitialiser l'expression"},
    {"Reset Face", "Réinitialiser le visage"},
    {"Right eye", "Oeil droit"},
    {"Sculpt It", "Sculpter"},
    {"Shape Again", "Façonner à nouveau"},
    {"Start from a realistic human head (skin, eyes, teeth and tongue as Parts, all quads with UVs) and shape it with sliders in Tool > Parametric Head: face shape, mouth and jaw, eyes. Sculpt It makes it ready for brushes.", "Partez d'une tête humaine réaliste (la peau, les yeux, les dents et la langue en Pièces, tout en quads avec UVs) et façonnez-la avec des curseurs dans Outil > Tête paramétrique : forme du visage, bouche et mâchoire, yeux. Sculpter la rend prête pour les pinceaux."},
    // --- Turntable video without ffmpeg (PanelTimeline.cpp drawFfmpegNeeded) ---
    {"The turntable needs ffmpeg", "La vidéo de rotation a besoin de ffmpeg"},
    {"Make an MP4 instead", "Créer un MP4 à la place"},
    {"Save PNG frames instead", "Enregistrer des images PNG à la place"},
    {"Look for ffmpeg again and, when it is there, make the turntable.", "Chercher ffmpeg à nouveau et, dès qu'il est là, créer la vidéo de rotation."},
    {"This computer makes MP4 videos with nothing to install: the same turn as an MP4.", "Cet ordinateur crée des vidéos MP4 sans rien installer : la même rotation en MP4."},
    {"Write the frames to a folder now, with the command that makes the video from them.", "Enregistrer les images dans un dossier maintenant, avec la commande qui crée la vidéo à partir d'elles."},
    {"Back to sculpting; File > Export > Turntable video brings this back.", "Retour à la sculpture ; Fichier > Exporter > Vidéo de rotation permet d'y revenir."},
    {"A bigger light makes softer shadows (the sun: how wide it looks, in degrees).", "Une lumière plus grande produit des ombres plus douces (le soleil : sa largeur apparente, en degrés)."},
    {"A multiplier over every light's power below (1 = as set).", "Un multiplicateur appliqué à la puissance de chaque lumière ci-dessous (1 = valeur définie)."},
    {"Add another light (up to 8).", "Ajoute une autre lumière (jusqu'à 8)."},
    {"Add light", "Ajouter une lumière"},
    {"All lights", "Toutes les lumières"},
    {"All lights x%.2f", "Toutes les lumières x%.2f"},
    {"Area: a soft panel facing the model. Sun: parallel light from far away. Point: a small bulb. Changing the kind sets a usual power and size.", "Zone : un panneau doux orienté vers le modèle. Soleil : lumière parallèle venant de loin. Point : une petite ampoule. Changer de type applique une puissance et une taille habituelles."},
    {"Delete this light from the list.", "Supprime cette lumière de la liste."},
    {"Eevee's exposure in stops (EV): up brightens the whole render, down darkens it. 0 is the look's own.", "Exposition d'Eevee en diaphragmes (EV) : augmenter éclaircit tout le rendu, diminuer l'assombrit. 0 correspond à celle du style."},
    {"Environment rotation", "Rotation de l'environnement"},
    {"Environment rotation %+.0f°", "Rotation de l'environnement %+.0f°"},
    {"Environment tint", "Teinte de l'environnement"},
    {"Exposure", "Exposition"},
    {"How Eevee turns light into the picture's colours. Standard keeps your colours as painted; Filmic and AgX roll the highlights off and look softer.", "Comment Eevee transforme la lumière en couleurs d'image. Standard conserve vos couleurs telles que peintes ; Filmic et AgX adoucissent les hautes lumières pour un rendu plus doux."},
    {"How far the light is, in model sizes. Moving it never changes how bright it is.", "Distance de la lumière, en tailles du modèle. La déplacer ne change jamais sa luminosité."},
    {"How high the light is: 0 level with the model, 90 straight above.", "Hauteur de la lumière : 0 au niveau du modèle, 90 juste au-dessus."},
    {"How much light the world gives. Less makes deeper shadows; more fills them in.", "Quantité de lumière fournie par le monde. Moins crée des ombres plus profondes ; plus les atténue."},
    {"How strong the light is (watts for a model of size 1; the sun: its strength).", "Intensité de la lumière (watts pour un modèle de taille 1 ; le soleil : sa force)."},
    {"Light angle", "Angle de lumière"},
    {"Light colour", "Couleur de lumière"},
    {"Light distance", "Distance de lumière"},
    {"Light height", "Hauteur de lumière"},
    {"Light kind", "Type de lumière"},
    {"Light on", "Lumière activée"},
    {"Light power", "Puissance de lumière"},
    {"Light size", "Taille de lumière"},
    {"Lighting options", "Options d'éclairage"},
    {"Power %.0f", "Puissance %.0f"},
    {"Put every lighting value back to the look chosen above (Studio, Rim or Outdoor).", "Remet toutes les valeurs d'éclairage sur le style choisi ci-dessus (Studio, Rim ou Outdoor)."},
    {"Remove light", "Supprimer la lumière"},
    {"Reset to look", "Réinitialiser le style"},
    {"Softness %.1f°", "Douceur %.1f°"},
    {"Starting points that fill the lighting options below. Studio: soft key, fill and rim lights on a grey room. Rim: a dark room with two strong back lights. Outdoor: sun and sky. Studio clay: soft softbox light with a blue rim, for a plasticine clay look.", "Points de départ qui remplissent les options d'éclairage ci-dessous. Studio : lumières douces principale, d'appoint et de contour dans une pièce grise. Rim : une pièce sombre avec deux forts contre-jours. Outdoor : soleil et ciel. Studio clay : lumière douce de softbox avec un contour bleu, pour un rendu pâte à modeler."},
    {"Switch this light on or off.", "Allume ou éteint cette lumière."},
    {"These are Eevee's own lighting settings. Use viewport lighting (below) copies the viewport's lighting into them.", "Ce sont les réglages d'éclairage propres à Eevee. Utiliser l'éclairage de la vue (ci-dessous) y copie l'éclairage de la vue."},
    {"The viewport environment whose light this world gives (Material > Viewport Shading lists them).", "L'environnement de la vue dont ce monde fournit la lumière (Matériau > Ombrage de la vue en donne la liste)."},
    {"Turn all lights", "Tourner toutes les lumières"},
    {"Turn all lights %+.0f°", "Tourner toutes les lumières %+.0f°"},
    {"Turns every light around the model together, keeping how they sit against each other.", "Fait tourner toutes les lumières ensemble autour du modèle, en conservant leur position relative."},
    {"Turns the environment about the up axis, moving its bright sun or softboxes around the model. Only Sunset, Softboxes and HDRI have a bright side to turn; the others look the same from every side.", "Fait tourner l'environnement autour de l'axe vertical, déplaçant son soleil lumineux ou ses boîtes à lumière autour du modèle. Seuls Coucher de soleil, Boîtes à lumière et HDRI ont un côté lumineux à tourner ; les autres ont le même aspect de tous les côtés."},
    {"View transform", "Transformation de vue"},
    {"What surrounds the model: a flat colour, a built-in environment (sky, sunset, overcast, softboxes) or HDRI, the light of a viewport environment (smoothed: no sharp reflections). It lights the model and fills the background.", "Ce qui entoure le modèle : une couleur unie, un environnement intégré (ciel, coucher de soleil, couvert, boîtes à lumière) ou HDRI, la lumière d'un environnement de la vue (adoucie : sans reflets nets). Il éclaire le modèle et remplit l'arrière-plan."},
    {"Where the light sits around the model: 0 in front, + to the right, 180 behind.", "Position de la lumière autour du modèle : 0 devant, + à droite, 180 derrière."},
    {"World colour", "Couleur du monde"},
    {"World strength", "Force du monde"},
    {"World strength %.2f", "Force du monde %.2f"},
    {"Flat colour", "Couleur unie"},
    {"Sky", "Ciel"},
    {"Sunset", "Coucher de soleil"},
    {"Overcast", "Couvert"},
    {"Softboxes", "Boîtes à lumière"},
    {"Standard", "Standard"},
    {"Filmic", "Filmic"},
    {"Area", "Zone"},
    {"Sun", "Soleil"},
    {"Point light", "Lumière ponctuelle"},
    {"Use viewport lighting", "Utiliser l'éclairage de la vue"},
    {"Copy the viewport's lighting into these options: its lights (direction, colour, strength, shadow on or off), exposure and tone map, and the light of its PBR environment or its Lit Sphere.", "Copie l'éclairage de la vue dans ces options : ses lumières (direction, couleur, intensité, ombre activée ou non), l'exposition et le mappage tonal, ainsi que la lumière de son environnement PBR ou de son Lit Sphere."},
    {"ACES becomes Filmic, 0.7 EV brighter to match. An HDRI or Lit Sphere comes as its soft light, without sharp reflections; shadow strength, ambient occlusion and roughness are not read.", "ACES devient Filmic, 0,7 EV plus lumineux pour correspondre. Un HDRI ou un Lit Sphere est repris sous forme de lumière douce, sans reflets nets ; l'intensité des ombres, l'occlusion ambiante et la rugosité ne sont pas lues."},
    {"Studio clay", "Studio argile"},
    {"This light casts a shadow of the model.", "Cette lumière projette une ombre du modèle."},
    {"Light shadows", "Ombre de la lumière"},
    // --- Lighting presets (Material > Viewport Shading) ---
    {"Back to the lighting you had before you picked the last preset. It is there until you pick another.", "Revenir à l'éclairage que vous aviez avant de choisir le dernier préréglage. Il reste disponible jusqu'à ce que vous en choisissiez un autre."},
    {"Export yours...", "Exporter les vôtres..."},
    {"Give one of your own presets another name (pick it in the list first; ours keep theirs).", "Donner un autre nom à l'un de vos préréglages (choisissez-le d'abord dans la liste ; les nôtres gardent le leur)."},
    {"Import presets...", "Importer des préréglages..."},
    {"Keep the look you have now under a name of your own, in the list.", "Conserver l'aspect actuel dans la liste sous un nom à vous."},
    {"Lighting presets", "Préréglages d'éclairage"},
    {"Lighting presets list", "Liste des préréglages d'éclairage"},
    {"Ours", "Les nôtres"},
    {"Pick a look. Your own are listed after ours; Import presets... adds a file a friend sent you, Export yours... writes yours to one.", "Choisissez un aspect. Les vôtres apparaissent après les nôtres ; Importer des préréglages... ajoute un fichier envoyé par un ami, Exporter les vôtres... enregistre les vôtres dans un fichier."},
    {"Reset to the look before", "Revenir à l'aspect précédent"},
    {"Save as...", "Enregistrer sous..."},
    {"Take one of your own presets out of the list (pick it first; the look in the view stays).", "Retirer l'un de vos préréglages de la liste (choisissez-le d'abord ; l'aspect dans la vue reste)."},
    {"The whole lit look in one pick: shading, environment, exposure, tone map, material values, shadows, ambient occlusion and every light. Studio clay is ours; Save as... keeps your own. Move over the list (or use the arrow keys) to see each look before you pick it; Reset goes back to the look you had.", "Tout l'aspect d'éclairage en un seul choix : ombrage, environnement, exposition, mappage des tons, valeurs de matériau, ombres, occlusion ambiante et chaque lumière. Studio clay est à nous ; Enregistrer sous... garde les vôtres. Parcourez la liste (ou utilisez les touches fléchées) pour voir chaque aspect avant de le choisir ; Réinitialiser revient à l'aspect que vous aviez."},
    {"Your own lighting", "Votre propre éclairage"},
    {"Yours", "Les vôtres"},
    {"Search help",
     "Rechercher dans l'aide"},
    {"try: make it smoother",
     "essayez : le rendre plus lisse"},
    {"Back to menu",
     "Retour au menu"},
    {"Nothing found. Try shorter words, or a menu name like Mask or Save.",
     "Rien trouvé. Essayez des mots plus courts ou le nom d'un menu, comme Masque ou Enregistrer."},
    {"Where most people start:",
     "Par où la plupart des gens commencent :"},
    {"Do it",
     "Faites-le"},
    {"Open guide",
     "Ouvrir le guide"},
    {"Not available right now",
     "Indisponible pour le moment"},
    {"Done",
     "Fait"},
    {"Lost? Right-click and search.",
     "Perdu ? Clic droit et recherchez."},
    {"Type what you want in your own words (\"make it smoother\", \"lost my model\") and get the control, its key or the guide section. Also at the top of the right-click menu.",
     "Écrivez ce que vous voulez avec vos propres mots (« le rendre plus lisse », « j'ai perdu mon modèle ») et trouvez la commande, sa touche ou la section du guide. C'est aussi en haut du menu du clic droit."},
    {"Scale all",
     "Tout mettre à l'échelle"},
    {"Fade while dragging",
     "Atténuer pendant le glissement"},
    {"Handle size",
     "Taille des poignées"},
    {"Handle size %.0f%%",
     "Poignées %.0f%%"},
    {"Line weight",
     "Épaisseur des lignes"},
    {"Line weight %.0f%%",
     "Lignes %.0f%%"},
    {"Opacity while dragging",
     "Opacité pendant le glissement"},
    {"Opacity while dragging %.0f%%",
     "Opacité en glissant %.0f%%"},
    {"Reset gizmo look",
     "Réinitialiser l'apparence du gizmo"},
    {"Transform gizmo",
     "Gizmo de transformation"},
    {"How big the Transform gizmo is on screen: its arrows and rings and the outer ring that scales. 100%: as it has always been.",
     "Taille du gizmo de transformation à l'écran: ses flèches et ses anneaux, et l'anneau extérieur qui met à l'échelle. 100%: comme toujours."},
    {"How thick the gizmo's lines are: thinner to see more of the model, thicker for a pen or a big screen.",
     "Épaisseur des lignes du gizmo: plus fines pour voir plus du modèle, plus épaisses pour un stylet ou un grand écran."},
    {"How solid the gizmo is while you are not dragging it. 100%: fully solid.",
     "Degré d'opacité du gizmo tant qu'on ne le glisse pas. 100%: entièrement opaque."},
    {"While you drag a handle the whole gizmo fades, so the model under it shows. On by default.",
     "Pendant que vous faites glisser une poignée, tout le gizmo s'estompe pour laisser voir le modèle dessous. Activé par défaut."},
    {"How much of the gizmo's opacity is left while you drag a handle (the readout stays clear).",
     "Part d'opacité du gizmo qui reste pendant le glissement d'une poignée (l'affichage reste net)."},
    {"Handle size, line weight, opacity and fade back to how they came.",
     "La taille des poignées, l'épaisseur des lignes, l'opacité et l'atténuation reviennent à leurs valeurs d'origine."},
    {"Face group borders",
     "Bords des groupes de faces"},
    {"How far each pass moves a border point toward the middle of its two border neighbours. Low and many iterations is gentle; 100 is the strongest each pass goes.",
     "Distance dont chaque passe déplace un point de bord vers le milieu de ses deux voisins de bord. Une force faible avec beaucoup d'itérations donne un résultat doux ; 100 est le maximum par passe."},
    {"How many passes Smooth group borders makes. More passes: a cleaner curve.",
     "Nombre de passes de Lisser les bords de groupes. Plus de passes : une courbe plus propre."},
    {"Iterations",
     "Itérations"},
    {"Iterations %d",
     "Itérations %d"},
    {"Relax every face group border into a clean curve in one click (set Strength and Iterations beside it, in Tool > Reshape or Tool > Face Groups). Border points slide along the surface, so the shape and size stay; points where three groups meet stay put. The mask holds what it covers, mirror axes are respected, hidden faces stay; one undo step. It needs face groups (Tool > Face Groups > By normals or From mask makes some).",
     "Détend chaque bord de groupe de faces en une courbe propre en un clic (réglez la force et les itérations à côté, dans Outil > Reshape ou Outil > Groupes de faces). Les points de bord glissent le long de la surface : la forme et la taille restent ; les points où trois groupes se rejoignent ne bougent pas. Le masque protège ce qu'il couvre, les axes de symétrie sont respectés, les faces cachées restent ; une seule étape d'annulation. Il faut des groupes de faces (Outil > Groupes de faces > Par normales ou Depuis le masque en crée)."},
    {"Smooth group borders",
     "Lisser les bords de groupes"},
    {"Needs face groups: Tool > Face Groups > By normals or From mask.",
     "Il faut des groupes de faces : Outil > Groupes de faces > Par normales ou Depuis le masque."},
    // --- My Panel: Settings, free grid, popup ---
    {"Settings",
     "Réglages"},
    {"Hide settings",
     "Masquer les réglages"},
    {"Button width",
     "Largeur des boutons"},
    {"Close gaps",
     "Combler les vides"},
    {"The key opens it as",
     "La touche l'ouvre comme"},
    {"How My Panel lays out its buttons, how wide they are, and how its key opens it.",
     "Comment Mon Panneau dispose ses boutons, quelle est leur largeur et comment sa touche l'ouvre."},
    {"Stacked: buttons fill each line, one after the other. Free grid: drop a button on any cell, leave gaps.",
     "Empilé: les boutons remplissent chaque ligne, l'un après l'autre. Grille libre: déposez un bouton sur n'importe quelle cellule, les vides restent."},
    {"How wide one cell of the grid is.",
     "Largeur d'une cellule de la grille."},
    {"Moves the rows up so there is no empty row between them.",
     "Remonte les lignes pour qu'il ne reste aucune ligne vide entre elles."},
    {"A window stays open and can be moved and resized. A popup appears at the cursor like the Quick Menu (Space) and closes after a click on a button.",
     "Une fenêtre reste ouverte et peut être déplacée et redimensionnée. Un menu flottant apparaît sous le curseur comme le Quick Menu (Space) et se ferme après un clic sur un bouton."},
    {"Alt+drag to add or move: drop on any cell, the gaps stay. Right-click an entry to remove it.",
     "Alt+glisser pour ajouter ou déplacer: déposez sur n'importe quelle cellule, les vides restent. Clic droit sur une entrée pour la retirer."},
    {"Stacked",
     "Empilé"},
    {"Free grid",
     "Grille libre"},
    {"Narrow",
     "Étroit"},
    {"Wide",
     "Large"},
    {"A window",
     "Une fenêtre"},
    {"A popup",
     "Un menu flottant"},
    {"Show brush size in mm",
     "Afficher la taille du pinceau en mm"},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely. Right-click: Show brush size in mm.",
     "Rayon du pinceau en pixels d'écran (0,5 à 800). [ et ] le changent de 10%, Maj+[ et Maj+] de 1 px ; Ctrl+Maj+glisser avec le bouton droit l'ajuste finement. Clic droit : Afficher la taille du pinceau en mm."},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10%, Shift+[ and Shift+] by 1 px, Ctrl+Shift+right-drag scrubs it finely; Ctrl+click to type. Right-click: Show brush size in mm.",
     "Rayon du pinceau en pixels d'écran (0,5 à 800). [ et ] le changent de 10%, Maj+[ et Maj+] de 1 px, Ctrl+Maj+glisser avec le bouton droit l'ajuste finement ; Ctrl+clic pour le saisir. Clic droit : Afficher la taille du pinceau en mm."},
    {"The Size sliders and the brush readout add the brush radius on the model next to the pixels (\"Size 60 px, 12 mm\", in the unit above). Off: just the pixels. With World Size on the real size always shows, as the size is kept in it. Also in the right-click menu of a Size slider.",
     "Les curseurs Taille et l'indicateur du pinceau ajoutent le rayon du pinceau sur le modèle à côté des pixels (\"Taille 60 px, 12 mm\", dans l'unité ci-dessus). Désactivé : seulement les pixels. Avec Taille globale activée, la taille réelle s'affiche toujours, puisque la taille y est conservée. Aussi dans le menu du clic droit d'un curseur Taille."},
    {"Brush radius in screen pixels (0.5 to 800). Right-click: Show brush size in mm.",
     "Rayon du pinceau en pixels d'écran (0,5 à 800). Clic droit : Afficher la taille du pinceau en mm."},
    {"Show brush normal line",
     "Afficher la ligne normale du pinceau"},
    {"The short line out of the centre of the brush ring, along the direction of the surface under it. Off: the ring and the dot where the brush touches stay, the line goes. Needs Cursor follows surface. The same switch in Preferences > Cursor.",
     "La courte ligne qui part du centre de l'anneau du pinceau, dans la direction de la surface dessous. Désactivé : l'anneau et le point de contact du pinceau restent, la ligne disparaît. Nécessite \"Le curseur suit la surface\". Le même réglage est dans Préférences > Curseur."},
    {"Sharp corner", "Angle vif"},
    {"Make the selected points corners: the curve is smooth up to a Sharp point, then turns sharply, and the tube is mitred there with no pinch. Click again for Smooth. Square dots are sharp, round dots smooth. Also in the right-click menu on a point.",
     "Transforme les points sélectionnés en angles : la courbe est lisse jusqu'à un point vif, puis tourne net, et le tube est raccordé en onglet sans pincement. Cliquez à nouveau pour revenir à Lisse. Les points carrés sont vifs, les ronds sont lisses. Aussi dans le menu du clic droit sur un point."},
    // --- first start: pick the interface ---
    {"Pick your interface",
     "Choisis ton interface"},
    {"Suggested",
     "Conseillée"},
    {"Change it any time in Preferences > Interface.",
     "Tu peux la changer à tout moment dans Préférences > Interface."},
    {"Keep the highlighted interface. Preferences > Interface changes it any time.",
     "Garder l'interface en surbrillance. Préférences > Interface la change à tout moment."},
    {"The menu bar and shelves you may know: the palettes along the sides, nothing floating over the model.",
     "La barre de menus et les étagères que tu connais peut-être : les palettes sur les côtés, rien qui flotte au-dessus du modèle."},
    {"The new interface: the brush families in Tools and one steady bar, over the 3D view.",
     "La nouvelle interface : les familles de pinceaux dans Outils et une barre fixe, au-dessus de la vue 3D."},
    {"Classic is the menu bar and shelves; 2027 puts Tools and one steady bar over the 3D view, in the Ember look. Every brush and every key works in both, and switching back brings your Classic look back as it was.",
     "Classique, c'est la barre de menus et les étagères ; 2027 place les Outils et une barre fixe au-dessus de la vue 3D, dans le style Ember. Chaque pinceau et chaque touche fonctionne dans les deux, et en revenant en arrière tu retrouves ton style Classique tel qu'il était."},
    {"Back to my layout",
     "Retour à ma disposition"},
    {"2027 has a saved layout of its own. Yours is kept as it was and comes back with Back to my layout.",
     "2027 a sa propre disposition enregistrée. La vôtre reste telle quelle et revient avec Retour à ma disposition."},
    {"Turn 2027 off and put your layout back exactly as it was",
     "Désactive 2027 et remet votre disposition exactement comme elle était"},
    {"Turn 2027 off and put your layout back exactly as it was when you turned it on: shelves, trays, My Panel, panel sizes and window places, and your saved layout (2027 never touches it).",
     "Désactive 2027 et remet votre disposition exactement comme elle était à son activation : étagères, tiroirs, Mon panneau, tailles des panneaux et places des fenêtres, ainsi que votre disposition enregistrée (2027 n'y touche jamais)."},
    // --- Roll stroke (Stroke settings) ---
    {"Roll stroke",
     "Trait en rouleau"},
    {"Roll stroke width follows pressure",
     "Largeur du trait en rouleau selon la pression"},
    {"A harder press lays a wider strip.",
     "Une pression plus forte trace une bande plus large."},
    {"Lays the alpha along the curve as one unbroken strip, one whole alpha per stamp. Spacing is not used.",
     "Déroule l'alpha le long de la courbe en une seule bande continue, un alpha entier par tampon. L'Espacement n'est pas utilisé."},
    {"Lays the alpha along the stroke like a tape, one whole alpha after another with no gaps: seams, stitches, zips and treads in one strip. Works with the Dots and Lazy Stroke types.",
     "Déroule l'alpha le long du trait comme un ruban, un alpha entier après l'autre sans espace : coutures, piqûres, fermetures éclair et crampons en une seule bande. Fonctionne avec les types Points et Trait lent."},
    {"Build", "Ajouter"},
    {"Carve", "Creuser"},
    {"Trim", "Rogner"},
    {"Add to",
     "Ajouter à"},
    {"Clicked point",
     "Point cliqué"},
    {"Nothing",
     "Rien"},
    {"Original",
     "Original"},
    {"Place on model",
     "Placer sur le modèle"},
    {"The piece joins the active Part as a new face group.",
     "La pièce rejoint la Partie active en tant que nouveau groupe de faces."},
    {"The piece is a Part of its own, placed on whichever Part you press on.",
     "La pièce est une Partie à part entière, placée sur la Partie sur laquelle vous appuyez."},
    {"The Gizmo's pivot lands at the foot of the new piece.",
     "Le pivot du Gizmo se place à la base de la nouvelle pièce."},
    {"The Gizmo's pivot lands on the point you pressed.",
     "Le pivot du Gizmo se place sur le point appuyé."},
    {"The Gizmo's pivot lands at the centre of the new piece.",
     "Le pivot du Gizmo se place au centre de la nouvelle pièce."},
    {"The inserted piece is masked.",
     "La pièce insérée est masquée."},
    {"The model that was there is masked, the new piece is free.",
     "Le modèle déjà présent est masqué, la nouvelle pièce est libre."},
    {"This Part has levels: the piece becomes a new Part, so no level changes.",
     "Cette Partie a des niveaux : la pièce devient une nouvelle Partie, aucun niveau ne change."},
    {"Press on the model and drag: the shape is put there, sized and turned by the drag.",
     "Appuyez sur le modèle et faites glisser : la forme est posée là, redimensionnée et orientée par le glissement."},
    {"Insert as a new Part",
     "Insérer comme nouvelle Partie"},
    {"On: what an Insert brush puts down is a Part of its own, placed on whichever Part you press on. Off: it joins the active Part as a new face group.",
     "Activé : ce qu'un pinceau d'insertion pose devient une Partie à part entière, placée sur la Partie sur laquelle vous appuyez. Désactivé : cela rejoint la Partie active en tant que nouveau groupe de faces."},
    {"Insert pivot: base",
     "Pivot d'insertion : base"},
    {"Insert pivot: clicked point",
     "Pivot d'insertion : point cliqué"},
    {"Insert pivot: centre",
     "Pivot d'insertion : centre"},
    {"After an insert the Gizmo's pivot sits at the foot of the new piece, its axes along the surface.",
     "Après une insertion, le pivot du Gizmo se place à la base de la nouvelle pièce, ses axes le long de la surface."},
    {"After an insert the Gizmo's pivot sits on the point you pressed, its axes along the surface.",
     "Après une insertion, le pivot du Gizmo se place sur le point appuyé, ses axes le long de la surface."},
    {"After an insert the Gizmo's pivot sits at the centre of the new piece.",
     "Après une insertion, le pivot du Gizmo se place au centre de la nouvelle pièce."},
    {"Then press on the model and drag: the chosen model is put there as a new Part, sized and turned by the drag, with its mirrored twin when Symmetry is on.",
     "Ensuite, appuyez sur le modèle et faites glisser : le modèle choisi est posé là comme nouvelle Partie, redimensionné et orienté par le glissement, avec son double en miroir lorsque la Symétrie est activée."},
    {"Conform",
     "Conformer"},
    {"Sink depth",
     "Profondeur d'enfoncement"},
    {"Variations",
     "Variations"},
    {"Same item",
     "Même élément"},
    {"Next in set",
     "Suivant de l'ensemble"},
    {"Random from set",
     "Aléatoire de l'ensemble"},
    {"Random size",
     "Taille aléatoire"},
    {"How far the piece bends to hug the surface: 0 keeps its shape, 1 follows the surface. Right-click resets.",
     "Amplitude de courbure de la pièce pour épouser la surface : 0 garde sa forme, 1 suit la surface. Clic droit pour réinitialiser."},
    {"In the piece's heights: -0.5 half in, 0 resting on the surface, -1 wholly under. Right-click resets.",
     "En hauteurs de la pièce : -0.5 à moitié enfoncée, 0 posée sur la surface, -1 entièrement dessous. Clic droit pour réinitialiser."},
    {"Every press places the item shown.",
     "Chaque appui place l'élément affiché."},
    {"Each press places the next item of the set.",
     "Chaque appui place l'élément suivant de l'ensemble."},
    {"Each press places a random item of the set.",
     "Chaque appui place un élément aléatoire de l'ensemble."},
    {"Each piece comes a little larger or smaller, by up to this share. Right-click resets.",
     "Chaque pièce est légèrement plus grande ou plus petite, jusqu'à cette proportion. Clic droit pour réinitialiser."},
    {"Each piece is turned about the surface normal by up to this many degrees. Right-click resets.",
     "Chaque pièce pivote autour de la normale de surface jusqu'à ce nombre de degrés. Clic droit pour réinitialiser."},
    {"Place", "Placer"},
    {"Kept curve",
     "Courbe conservée"},
    {"Edit curve",
     "Modifier la courbe"},
    {"Show the curve this tube was made from (kept hidden in the Curves folder) and select it. Move, add or resize its points or change its Shape, and the tube is swept again from it. A tube you sculpted is swept again too.",
     "Affiche la courbe à l'origine de ce tube (conservée masquée dans le dossier Curves) et la sélectionne. Déplacez, ajoutez ou redimensionnez ses points ou modifiez sa Forme, et le tube est balayé à nouveau à partir d'elle. Un tube que vous avez sculpté est également balayé à nouveau."},
    {"Back to the tube",
     "Retour au tube"},
    {"Hide the kept curve again and select its tube.",
     "Masque à nouveau la courbe conservée et sélectionne son tube."},
    {"Editing the kept curve",
     "Modification de la courbe conservée"},
    {"The tube follows while you move, add or resize points or change the Shape.",
     "Le tube suit pendant que vous déplacez, ajoutez ou redimensionnez les points ou modifiez la Forme."},
    {"The kept curve is gone.",
     "La courbe conservée a disparu."},
    {"Keep curve",
     "Conserver la courbe"},
    {"Leaves the curve hidden in the Curves folder when it becomes a tube (or when the tube is baked), so Edit curve can change its points and Shape later and the tube follows. Off: the curve is gone, as before.",
     "Laisse la courbe masquée dans le dossier Curves lorsqu'elle devient un tube (ou lorsque le tube est cuit), afin que Modifier la courbe puisse changer ses points et sa Forme plus tard et que le tube suive. Désactivé : la courbe disparaît, comme avant."},
    {"Ring round model",
     "Anneau autour du modèle"},
    {"Drag a line across the model: a plane through the line and the view direction slices it, and the closed section (over the back, all the way round) becomes the curve or tube. Holding Shift while you drag does the same for one stroke. Click again to draw freely.",
     "Tracez une ligne en glissant sur le modèle : un plan passant par la ligne et la direction de vue le coupe, et la section fermée (tout autour, par l'arrière) devient la courbe ou le tube. Maintenir Shift en glissant fait de même pour un seul trait. Cliquez à nouveau pour dessiner librement."},
    {"Ring: let go to wrap round the model",
     "Anneau : relâchez pour entourer le modèle"},
    {"Auto handles",
     "Poignées automatiques"},
    {"Done pushing",
     "Terminer la poussée"},
    {"Drag on the model and the surface along the whole curve moves as one piece: up pulls it out, down pushes it in. Width and Taper ends shape it. Press again or Esc to stop.",
     "Faites glisser sur le modèle pour déplacer la surface le long de toute la courbe d'un seul bloc : vers le haut pour tirer vers l'extérieur, vers le bas pour enfoncer. Largeur et Affiner les extrémités façonnent le résultat. Appuyez de nouveau ou sur Échap pour arrêter."},
    {"Give the selected points (all with none selected) the smooth curve's own handles again, undoing handles you dragged or a Resample set. Select a point of a Smooth curve to see its two handles; drag one to bend the curve.",
     "Redonne aux points sélectionnés (ou à tous si aucun n'est sélectionné) les poignées propres de la courbe lisse, en annulant celles que vous avez déplacées ou celles créées par Rééchantillonner. Sélectionnez un point d'une courbe Lisse pour afficher ses deux poignées ; faites-en glisser une pour courber le tracé."},
    {"Push along curve",
     "Pousser le long de la courbe"},
    {"Push along curve follows the drag, in the plane of the screen.",
     "Pousser le long de la courbe suit le glissement dans le plan de l'écran."},
    {"Push along curve moves out from the surface (drag up) or into it (drag down).",
     "Pousser le long de la courbe déplace vers l'extérieur de la surface (glisser vers le haut) ou vers l'intérieur (glisser vers le bas)."},
    {"Replace the curve's points with exactly this many, evenly spaced along it (the ends stay): drag the slider or type the number. A smooth curve keeps its shape (the new points get handles where needed).",
     "Remplace les points de la courbe par exactement ce nombre, répartis uniformément le long de celle-ci (les extrémités restent en place) : faites glisser le curseur ou saisissez le nombre. Une courbe lisse conserve sa forme (les nouveaux points reçoivent des poignées si nécessaire)."},
    {"Screen plane",
     "Plan de l'écran"},
    {"Surface normal",
     "Normale de surface"},
    {"Taper ends",
     "Affiner les extrémités"},
    {"Taper ends %.2f",
     "Affiner les extrémités %.2f"},
    {"The push eases to nothing towards both ends of the curve.",
     "La poussée s'atténue progressivement jusqu'à zéro vers les deux extrémités de la courbe."},
    {"Then drag on the model: the surface along the whole curve moves as one piece, up to pull out, down to push in. Width sets how far it reaches. One undo step, and Stroke follows curve covers it too.",
     "Faites ensuite glisser sur le modèle : la surface le long de toute la courbe se déplace d'un seul bloc, vers le haut pour tirer vers l'extérieur, vers le bas pour enfoncer. Largeur définit sa portée. Une seule étape d'annulation, et Le trait suit la courbe le prend aussi en charge."},
    {"%s is %s across, the start sphere is %s.", "%s mesure %s, la sphère de départ %s."},
    {"%s is %s across, your sculpt is %s.", "%s mesure %s, votre sculpture %s."},
    {"The start sphere is hidden.", "La sphère de départ est masquée."},
    {"Only the new Part is shown.", "Seule la nouvelle Pièce est affichée."},
    {"Scale to fit", "Ajuster à la taille"},
    {"Keep real size", "Garder la taille réelle"},
    {"Show sphere", "Afficher la sphère"},
    {"Show all Parts", "Afficher toutes les Pièces"},
    {"Remove %s from My Panel", "Retirer %s de Mon Panneau"},
    {"Don't ask again until I quit", "Ne plus demander jusqu'à la fermeture"},
    {"Ask before deleting Parts", "Demander avant de supprimer des pièces"},
    {"Ask before merging Parts", "Demander avant de fusionner des pièces"},
    {"Copy all", "Tout copier"},
    {"Copy selection", "Copier la sélection"},
    {"Copy the whole console log as text: commands, results, errors and warnings.", "Copier tout le journal de la console sous forme de texte : commandes, résultats, erreurs et avertissements."},
    {"Copy the selected console lines. Click a line or drag over several to select; Shift+click extends.", "Copier les lignes sélectionnées de la console. Cliquez sur une ligne ou glissez sur plusieurs pour les sélectionner ; Maj+clic étend la sélection."},
    {"Copy console", "Copier la console"},
    {"Copy console selection", "Copier la sélection de la console"},
    {"Delete Part and Cancel Pose ask first (Ctrl+Z brings the Part or the pose back). Off: they go straight through. Tick Don't ask again until I quit in the pop-up to skip it for one session only.", "Supprimer la pièce et Annuler la pose demandent d'abord (Ctrl+Z ramène la pièce ou la pose). Désactivé : ils s'exécutent directement. Cochez \" Ne plus demander jusqu'à la fermeture \" dans la fenêtre pour ne plus demander le temps d'une session."},
    {"Merge Down and Merge Visible ask first. Off: they go straight through. Tick Don't ask again until I quit in the pop-up to skip it for one session only.", "Fusionner vers le bas et Fusionner les visibles demandent d'abord. Désactivé : ils s'exécutent directement. Cochez \" Ne plus demander jusqu'à la fermeture \" dans la fenêtre pour ne plus demander le temps d'une session."},
    {"%.0f quads, ends open. Move them with the gizmo; undo brings the tube back.",
     "%.0f quads, extrémités ouvertes. Déplacez-les avec le gizmo ; annuler rétablit le tube."},
    {"Bake low-poly quads",
     "Convertir en quads low-poly"},
    {"Gives the selected points (every point when none is selected) exactly this radius, in scene units: drag it, or double-click and type a value. Thickness above scales instead.",
     "Donne aux points sélectionnés (à tous les points si aucun n'est sélectionné) exactement ce rayon, en unités de scène : faites glisser ou double-cliquez et saisissez une valeur. Épaisseur ci-dessus met plutôt à l'échelle."},
    {"How many bands of quads lie along the curve (the rings are evenly spaced by length). Each band gets its own Face group.",
     "Nombre de bandes de quads le long de la courbe (les anneaux sont espacés uniformément selon la longueur). Chaque bande reçoit son propre Groupe de faces."},
    {"How many quads go round the tube. Rings times Segments is the number of quads.",
     "Nombre de quads autour du tube. Anneaux multiplié par Segments donne le nombre de quads."},
    {"Low-poly quads",
     "Quads low-poly"},
    {"Low-poly rings",
     "Anneaux low-poly"},
    {"Low-poly segments",
     "Segments low-poly"},
    {"Make the active Tube Part a coarse mesh of pure quads you choose the size of: Rings bands along the curve of Segments quads round it, one Face group per band, so you can move it with the gizmo or sculpt it. Undo brings the tube back.",
     "Transforme la Pièce tube active en un maillage grossier de quads purs dont vous choisissez la taille : Anneaux bandes le long de la courbe de Segments quads autour, un Groupe de faces par bande, afin de pouvoir le déplacer avec le gizmo ou le sculpter. Annuler rétablit le tube."},
    {"Repeat vary along curve",
     "Faire varier la répétition le long de la courbe"},
    {"Rings %.0f",
     "Anneaux %.0f"},
    {"Set radius",
     "Définir le rayon"},
    {"Set radius of all %.4g",
     "Définir le rayon de tous %.4g"},
    {"Set radius of selected %.4g",
     "Définir le rayon de la sélection %.4g"},
    {"The rotation of the last copy about this axis: the copies between ramp smoothly from the start value.",
     "La rotation de la dernière copie autour de cet axe : les copies intermédiaires évoluent progressivement depuis la valeur de départ."},
    {"The rotation ramps from the start values to End X, Y and Z at the end of the curve, instead of staying the same on every copy.",
     "La rotation évolue progressivement des valeurs de départ vers Fin X, Y et Z à la fin de la courbe, au lieu de rester identique sur chaque copie."},
    {"Vary along curve",
     "Varier le long de la courbe"},
    {"Rotate %s", "Rotation %s"},
    {"Rotate %s at start", "Rotation %s au début"},
    {"Rotate %s at end", "Rotation %s à la fin"},
    {"Along the tube", "Le long du tube"},
    {"Whole tube", "Tout le tube"},
    {"Start and end", "Début et fin"},
    {"Each point", "Chaque point"},
    {"Twist at start", "Torsion au début"},
    {"Twist at end", "Torsion à la fin"},
    {"Spin at start", "Rotation au début"},
    {"Spin at end", "Rotation à la fin"},
    {"Spread at start", "Écart au début"},
    {"Spread at end", "Écart à la fin"},
    {"Wall at start", "Paroi au début"},
    {"Wall at end", "Paroi à la fin"},
    {"Twist at start %.0f\xc2\xb0", "Torsion au début %.0f\xc2\xb0"},
    {"Twist at end %.0f\xc2\xb0", "Torsion à la fin %.0f\xc2\xb0"},
    {"Spin at start %.0f\xc2\xb0", "Rotation au début %.0f\xc2\xb0"},
    {"Spin at end %.0f\xc2\xb0", "Rotation à la fin %.0f\xc2\xb0"},
    {"Spread at start %.2f", "Écart au début %.2f"},
    {"Spread at end %.2f", "Écart à la fin %.2f"},
    {"Wall at start %.2f", "Paroi au début %.2f"},
    {"Wall at end %.2f", "Paroi à la fin %.2f"},
    {"Point twist %.0f\xc2\xb0", "Torsion du point %.0f\xc2\xb0"},
    {"Point spin %.0f\xc2\xb0", "Rotation du point %.0f\xc2\xb0"},
    {"Point spread %.2f", "Écart du point %.2f"},
    {"Point wall %.2f", "Paroi du point %.2f"},
    {"Subdivide %.0f", "Subdiviser %.0f"},
    {"Select points to set their Twist, Spin and Spread.", "Sélectionnez des points pour régler leur torsion, rotation et écart."},
    {"Twist, Spin and Spread: for the whole tube, from its start to its end, or point by point.", "Torsion, rotation et écart : pour tout le tube, du début à la fin ou point par point."},
    {"The value at this end of the tube; it blends evenly to the other end.", "La valeur à cette extrémité du tube ; elle varie régulièrement jusqu'à l'autre."},
    {"A denser tube while its points stay editable: each step halves the edges, so Bake gives a finer mesh.", "Un tube plus dense tant que ses points restent modifiables : chaque niveau divise les arêtes par deux, le maillage obtenu par Bake est plus fin."},
    // --- Gizmo scale modifiers (feat/gizmo-wacom-pass) ---
    {"Alt: move the gizmo only", "Alt: déplacer uniquement le gizmo"},
    {"Alt: the far side stays put", "Alt: le côté opposé reste fixe"},
    {"Alt: turn the gizmo's axes only", "Alt: pivoter uniquement les axes du gizmo"},
    {"Ctrl+Alt: flatten from the far end", "Ctrl+Alt: aplatir depuis l'extrémité opposée"},
    {"Ctrl+Shift: inflate (push out along the surface)", "Ctrl+Shift: gonfler (pousser vers l'extérieur le long de la surface)"},
    {"Ctrl: flatten from this end", "Ctrl: aplatir depuis cette extrémité"},
    {"Ctrl: move a copy", "Ctrl: déplacer une copie"},
    {"Move: drag", "Déplacer: glisser"},
    {"Rotate: drag", "Pivoter: glisser"},
    {"Scale along the axis: drag", "Mettre à l'échelle sur l'axe: glisser"},
    {"Scale evenly: drag", "Mettre à l'échelle uniformément: glisser"},
    {"Shift: 10% steps", "Shift: pas de 10%"},
    {"Shift: 15° steps", "Shift: pas de 15°"},
    {"Shift: grid steps", "Shift: pas de grille"},
    {"Each drag of a move handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a move handle does the same once, without this switch.", "Chaque glisser d'une poignée de déplacement copie d'abord la zone non masquée dans la Pièce (un nouveau groupe de faces ; l'original reste en place, masqué) puis déplace la copie. Ctrl+glisser une poignée de déplacement fait la même chose une fois, sans cette option."},
    {"Gizmo, Scale: drag a ball to stretch along an axis or the centre to scale evenly (right or up: bigger). Shift snaps to 10% steps; Alt+drag a ball keeps the opposite side, Ctrl+drag clips flat, Ctrl+Shift+drag inflates. E again: back to Draw.", "Gizmo, Échelle : faites glisser une sphère pour étirer le long d'un axe ou le centre pour redimensionner uniformément (droite ou haut : plus grand). Shift aimante par pas de 10% ; Alt+glisser une sphère maintient le côté opposé fixe, Ctrl+glisser aplatit, Ctrl+Shift+glisser gonfle. E à nouveau : retour à Dessiner."},
    // --- Gizmo: aim the axes, pivot menu ---
    {"Alt: turn the gizmo toward the pointer",
     "Alt : orienter le gizmo vers le pointeur"},
    {"Centre of mass",
     "Centre de masse"},
    {"Ctrl+Alt: in 15° steps",
     "Ctrl+Alt : par pas de 15°"},
    {"Gizmo, Move: drag an arrow to move along an axis, a square to move in a plane, the centre to move in the view. Masked parts stay; Shift snaps to the grid; Alt+drag an arrow turns only the gizmo toward the pointer (Ctrl: 15 degree steps), Alt+drag a square or the centre moves only the gizmo. W again: back to Draw.",
     "Gizmo, Déplacer : faites glisser une flèche pour déplacer selon un axe, un carré pour déplacer dans un plan, le centre pour déplacer dans la vue. Les zones masquées restent fixes ; Shift magnétise sur la grille ; Alt+glisser sur une flèche oriente uniquement le gizmo vers le pointeur (Ctrl : pas de 15 degrés), Alt+glisser sur un carré ou le centre déplace uniquement le gizmo. W à nouveau : retour à Dessiner."},
    {"Mask border centre",
     "Centre du bord du masque"},
    {"Masked centre",
     "Centre masqué"},
    {"Pivot at",
     "Pivot sur"},
    {"Pivot at the centre of mass: where the Part's surface balances (every triangle by its area), whatever the mask.",
     "Pivot au centre de masse : là où la surface de la Pièce s'équilibre (chaque triangle selon son aire), quel que soit le masque."},
    {"Pivot at the centre of the mask's border, the ring where masked meets free: turn a limb about its joint. With no mask border it stays at the centre of what moves.",
     "Pivot au centre du bord du masque, l'anneau où la zone masquée rencontre la zone libre : faites tourner un membre autour de son articulation. Sans bord de masque, il reste au centre de ce qui bouge."},
    {"Pivot at the centre of the masked zone (the middle of its bounds). With nothing masked it stays at the centre of what moves.",
     "Pivot au centre de la zone masquée (le milieu de ses limites). Si rien n'est masqué, il reste au centre de ce qui bouge."},
    {"Pivot at the centre of what moves: the Part, or its unmasked part (the default).",
     "Pivot au centre de ce qui bouge : la Pièce, ou sa partie non masquée (par défaut)."},
    {"Reset gizmo orientation",
     "Réinitialiser l'orientation du gizmo"},
    {"Shift snaps (15 deg, grid, 10%). Alt+drag the gizmo: move it only, an arrow turns it. Alt+click the model: pivot there.",
     "Shift magnétise (15 degrés, grille, 10%). Alt+glisser sur le gizmo : le déplace seul, une flèche l'oriente. Alt+cliquer sur le modèle : place le pivot à cet endroit."},
    {"Turn the axes back to the world's (or the surface's), as they were before Alt+drag turned them. The pivot and the model stay where they are.",
     "Ramenez les axes sur ceux du monde (ou de la surface), tels qu'ils étaient avant que Alt+glisser ne les oriente. Le pivot et le modèle restent où ils sont."},
    {"Turn the gizmo's axes back to the world's (or the surface's, with Surface) after Alt+drag turned them. The pivot and the model stay where they are.",
     "Ramenez les axes du gizmo sur ceux du monde (ou de la surface, avec Surface) après que Alt+glisser les a orientés. Le pivot et le modèle restent où ils sont."},
    {"Unmasked centre",
     "Centre non masqué"},
    {"Where the pivot sits by itself: Unmasked centre (the centre of what moves, the default), Centre of mass (where the surface balances), Masked centre (the middle of the masked zone), Mask border centre (the middle of the ring where masked meets free). Alt+drag or Alt+click still places it by hand; Reset puts it back.",
     "Où le pivot se place automatiquement : Centre non masqué (le centre de ce qui bouge, par défaut), Centre de masse (là où la surface s'équilibre), Centre masqué (le milieu de la zone masquée), Centre du bord du masque (le milieu de l'anneau où la zone masquée rencontre la zone libre). Alt+glisser ou Alt+cliquer permet toujours de le placer manuellement ; Réinitialiser le remet en place."},
};

} // namespace

std::span<const Entry> frenchTable() { return {kFrench, std::size(kFrench)}; }

} // namespace sf::i18n
