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
    {"Voxels across the model, 32 to 4096: higher keeps more detail and makes more triangles (about 4x for each doubling). The line under it estimates the result. Above 512 a remesh can make tens of millions of triangles and take minutes; it asks once first. If it needs more than the free memory it asks every time (swap makes it slow), and it won't start if the computer can't hold it at all. Ctrl+click to type a value.",
     "Voxels à travers le modèle, de 32 à 4096: une valeur plus élevée conserve plus de détails et "
     "crée plus de triangles (environ 4x à chaque doublement). La ligne du dessous estime le "
     "résultat. Au-delà de 512, un remesh peut générer des dizaines de millions de triangles et "
     "prendre plusieurs minutes; une confirmation est demandée la première fois. S'il nécessite plus "
     "que la mémoire libre, il demande à chaque fois (le swap le ralentit), et il ne démarrera pas si "
     "l'ordinateur ne peut pas du tout le supporter. Ctrl+clic pour saisir une valeur."},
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
