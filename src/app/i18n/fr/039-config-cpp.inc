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
