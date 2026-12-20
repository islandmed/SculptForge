    // --- PanelTexture.cpp (tools/i18n/coverage.py) ---
    {"Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a texture "
     "(Tool > Texture Image).",
     "Pinta en los vértices (pintura de vértices): la resolución del color es la de la malla. Se muestra cuando la "
     "Pieza tiene textura (Herramienta > Imagen de textura)."},
    {"Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint brush, Rgb "
     "sculpting, fills and Paint Layers all work on it.",
     "Pinta en la textura de la Pieza: la resolución del color viene de la textura, no de la malla. El pincel Paint, "
     "la escultura con Rgb, los rellenos y las Capas de pintura funcionan sobre ella."},
    {"Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) so paint "
     "goes into texels instead of vertices, and the detail comes from the texture, not the mesh. Without UVs, Auto "
     "UV unwraps the model first (in the background, with its progress in the status bar).",
     "Empieza a pintar texturas: da a la Pieza una textura (del tamaño elegido en Herramienta > Imagen de textura, 2K "
     "por defecto) para que la pintura vaya a los téxeles en vez de a los vértices, y el detalle venga de la "
     "textura, no de la malla. Sin UV, UV automáticas desenvuelve antes el modelo (en segundo plano, con su progreso "
     "en la barra de estado)."},
    {"Show the painted texture on the model (multiplied over the material, like vertex paint).",
     "Muestra la textura pintada en el modelo (multiplicada sobre el material, como la pintura de vértices)."},
    {"Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
     "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
     "Desenvuelve la Pieza automáticamente: la corta en islas UV y las empaqueta, para que cualquier escultura pueda "
     "llevar textura. Reemplaza las UV existentes (se puede deshacer). Se ejecuta en segundo plano; las mallas "
     "grandes pueden tardar un minuto o más."},
    {"Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. Replaces an "
     "existing texture (undoable).",
     "Da a la Pieza una textura del tamaño elegido para pintar (blanca). Necesita UV: UV automáticas las crea. "
     "Reemplaza una textura existente (se puede deshacer)."},
    {"Show the texture with the UV layout drawn over it, below these buttons.",
     "Muestra la textura con la distribución UV dibujada encima, bajo estos botones."},
    {"Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
     "Hornea la pintura de vértices (todas las capas de pintura) en la capa de textura activa. Crea una textura 2K "
     "si no hay ninguna."},
    {"Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
     "Copia la textura en la pintura de vértices de cada vértice (se pierde el detalle más fino que la malla)."},
    {"Save the texture (every visible layer composited) as a PNG image.",
     "Guarda la textura (todas las capas visibles combinadas) como imagen PNG."},
    {"Load an image as the Part's texture (replacing its layers; undoable).",
     "Carga una imagen como textura de la Pieza (reemplaza sus capas; se puede deshacer)."},
    {"Remove the Part's texture (undoable). Painting goes back to the vertices.",
     "Quita la textura de la Pieza (se puede deshacer). La pintura vuelve a los vértices."},
    {"Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
     "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging Parts "
     "keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
     "Remallado vóxel y Quad Remesh conservan una textura pintada: la malla nueva recibe UV automáticas y la "
     "textura (todas las capas) se proyecta sobre ella desde la superficie anterior, en el mismo paso de deshacer. "
     "Desactivado: la textura se descarta. Unir Piezas también conserva las texturas. Se muestra bajo Remallado y "
     "Quad Remesh cuando la Pieza tiene textura."},
    {"Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto it from "
     "the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is dropped. Scripts: "
     "keep_texture=false.",
     "Conserva la textura pintada: la malla nueva recibe UV automáticas y la textura (todas las capas) se proyecta "
     "sobre ella desde la superficie anterior, en el mismo paso de deshacer (suma el tiempo de UV automáticas). "
     "Desactivado: la textura se descarta. Scripts: keep_texture=false."},
    {"Unwrapping the Part in the background; you can keep working.",
     "Desenvolviendo la Pieza en segundo plano; puedes seguir trabajando."},
    {"Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses more "
     "memory (8K: 256 MB per layer).",
     "Tamaño de una textura nueva: 1K, 2K (por defecto), 4K u 8K téxeles de lado. Más grande admite pintura más fina "
     "y usa más memoria (8K: 256 MB por capa)."},
    {"The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; the texture "
     "fills in here.",
     "La textura con la distribución UV de la Pieza encima (bordes de islas en mallas grandes). Pinta en el modelo; "
     "la textura se rellena aquí."},
