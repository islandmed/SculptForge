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
