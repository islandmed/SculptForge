    // --- Shell.cpp (tools/i18n/coverage.py) ---
    {"Brushes change the shape. Turn on Rgb to paint colour at the same time.",
     "Los pinceles cambian la forma. Activa Rgb para pintar color a la vez."},
    {"Paint colour without sculpting. Alt paints back to white, Shift still smooths.",
     "Pinta color sin esculpir. Alt pinta de vuelta a blanco, Mayús sigue suavizando."},
    {"Brushes add to the surface. Hold Alt to subtract for one stroke.",
     "Los pinceles suman a la superficie. Mantén Alt para restar durante un trazo."},
    {"Sub", "Restar"},
    {"Brushes subtract from the surface. Hold Alt to add for one stroke.",
     "Los pinceles restan a la superficie. Mantén Alt para sumar durante un trazo."},
    {"Dynamic topology: brushes add triangles where they need detail and remove them where they don't, so you can "
     "pull out horns or fingers without stretching. Detail sets how small the triangles get; zoom in or shrink the "
     "brush for finer ones. Needs a mesh without subdivision levels; quads under the brush become triangles; UVs and the "
     "painted texture are kept.",
     "Topología dinámica: los pinceles añaden triángulos donde necesitan detalle y los quitan donde no, para sacar "
     "cuernos o dedos sin estirar. Detalle fija lo pequeños que son los triángulos; acerca la vista o reduce el "
     "pincel para hacerlos más finos. Necesita una malla sin niveles de subdivisión; los quads bajo el pincel pasan "
     "a triángulos; las UV y la textura pintada se conservan."},
    {"Lit Sphere shading (the default): the chosen material sphere or the studio lights, made for reading forms while "
     "sculpting.",
     "Sombreado Lit Sphere (por defecto): la esfera de material elegida o las luces de estudio, pensado para leer "
     "las formas mientras esculpes."},
    {"PBR shading: the texture's material channels (base colour, roughness, metallic, normal, height, AO, emissive) "
     "lit by an environment, as a game engine or renderer shows them. Meshes without a material use the roughness "
     "and metallic set here.",
     "Sombreado PBR: los canales de material de la textura (color base, rugosidad, metálico, normal, altura, AO, "
     "emisión) iluminados por un entorno, como los muestra un motor de juego o un renderizador. Las mallas sin "
     "material usan la rugosidad y el metálico fijados aquí."},
    {"Smooth", "Suave"},
    {"Smooth shading (the default): normals blend across polygons, so the surface reads as one form.",
     "Sombreado suave (por defecto): las normales se mezclan entre polígonos, así la superficie se lee como una sola "
     "forma."},
    {"Flat shading: every polygon shows its own face, so the mesh's structure and each stroke's effect on it read "
     "clearly. Parts set to Smooth or Flat keep their own. A preference, saved automatically.",
     "Sombreado plano: cada polígono muestra su propia cara, así se leen claramente la estructura de la malla y el "
     "efecto de cada trazo. Las Piezas fijadas en Suave o Plano conservan el suyo. Una preferencia, se guarda "
     "automáticamente."},
    {"The view's background is the charcoal radial gradient (the default).",
     "El fondo de la vista es el degradado radial carbón (por defecto)."},
    {"The view's background is one solid colour (pick it below), without the gradient. A preference, saved "
     "automatically; projects keep their own.",
     "El fondo de la vista es un solo color (elígelo abajo), sin el degradado. Una preferencia, se guarda "
     "automáticamente; los proyectos guardan el suyo."},
    {"Fill the screen with SculptForge (again: back to a window).",
     "Llena la pantalla con SculptForge (otra vez: vuelve a ventana)."},
    {"Show the Gaussian splat capture.", "Muestra la captura de splats gaussianos."},
    {"Show only the active Part (again: show the others).",
     "Muestra solo la Pieza activa (otra vez: muestra las demás)."},
    {"Drag on this button to pan the view (or Alt+drag the background).",
     "Arrastra sobre este botón para desplazar la vista (o Alt+arrastra el fondo)."},
    {"Drag up and down on this button to zoom (or use the mouse wheel).",
     "Arrastra arriba y abajo sobre este botón para acercar (o usa la rueda del ratón)."},
    {"Drag on this button to orbit the view (or drag the background).",
     "Arrastra sobre este botón para orbitar la vista (o arrastra el fondo)."},
    {"Add a model file as a new Part.", "Añade un archivo de modelo como Pieza nueva."},
    {"Save the visible Parts as Wavefront OBJ.", "Guarda las Piezas visibles como Wavefront OBJ."},
    {"One GLB per level of detail.", "Un GLB por nivel de detalle."},
    {"OpenUSD for Apple, Omniverse and film pipelines.", "OpenUSD para Apple, Omniverse y pipelines de cine."},
    {"FBX sized and named for Unreal Engine, with LODs.", "FBX con tamaño y nombres para Unreal Engine, con LOD."},
    {"Save the visible Parts as a plain FBX: UVs, layers as blend shapes, the painted texture beside it; no LODs.",
     "Guarda las Parts visibles como un FBX sencillo: UVs, capas como blend shapes, la textura pintada al lado; sin LODs."},
    {"Save the Gaussian splats (PLY, glTF or USD).", "Guarda los splats gaussianos (PLY, glTF o USD)."},
    {"Close SculptForge (asks to save changes first).", "Cierra SculptForge (pregunta antes si guardar los cambios)."},
    {"Rebuild as an even surface: merges parts, fixes scans and generated models. Gaps under about a voxel close; wider gaps stay open, so run Fill Holes first (Solidify for a flat shell).",
     "Reconstruye como superficie uniforme: une partes, arregla escaneos y modelos generados. Los huecos menores que un vóxel aproximadamente se cierran; los más anchos siguen abiertos, así que ejecuta antes Rellenar agujeros (Solidificar para una cáscara plana)."},
    {"Remesh the active Part at the Voxel Remesh resolution, in the background (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Remalla la Pieza activa a la resolución de Remallado por vóxeles, en segundo plano (activado por defecto en la disposición SculptForge, desactivado en Classic; Herramienta > Remallado > Remallado rápido lo cambia)."},
    {"Quick Remesh (hold and drag)", "Remallado rápido (mantén y arrastra)"},
    {"Hold this key and click or drag on the background to remesh the active Part; hold it and drag on the model to refresh only the stretched triangles under the brush at the Part's detail (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Mantén esta tecla y haz clic o arrastra sobre el fondo para remallar la Pieza activa; mantenla y arrastra sobre el modelo para actualizar solo los triángulos estirados bajo el pincel al detalle de la Pieza (activado por defecto en la disposición SculptForge, desactivado en Classic; Herramienta > Remallado > Remallado rápido lo cambia)."},
    {"Turn the sculpt into Gaussian splats.", "Convierte la escultura en splats gaussianos."},
    {"Tap or click the model to take its colour as the paint colour, then go on with the same brush. Works with touch, pen and mouse. With a mouse, C over the model does the same without the button.",
     "Toca o haz clic en el modelo para tomar su color como color de pintura y sigue con el mismo pincel. Funciona con táctil, lápiz y ratón. Con el ratón, C sobre el modelo hace lo mismo sin el botón."},
    {"Fill the unmasked area with the colour.", "Rellena la zona sin máscara con el color."},
    {"Hide or show the shelves and trays around the canvas.",
     "Oculta o muestra los estantes y las bandejas alrededor del lienzo."},
    {"Clean view", "Vista limpia"},
    {"Fullscreen with only the 3D view: no menu bar, shelves, trays or status bar (again, or Esc: back).",
     "Pantalla completa solo con la vista 3D: sin barra de menús, estantes, bandejas ni barra de estado (otra vez, o Esc: volver)."},
    {"Press %s to leave Clean view", "Pulsa %s para salir de la vista limpia"},
    {"Hide all panels",
     "Ocultar todos los paneles"},
    {"Show all panels",
     "Mostrar todos los paneles"},
    {"Press %s to bring the panels back",
     "Pulsa %s para recuperar los paneles"},
    {"Hide every shelf, tray and edge grabber for a clean workspace; the menu bar stays. The same key (or View > Show all panels) brings them back as they were.",
     "Oculta todos los estantes, bandejas y tiradores de borde para un espacio de trabajo limpio; la barra de menús se queda. La misma tecla (o Vista > Mostrar todos los paneles) los devuelve como estaban."},
    {"Bring every shelf, tray and edge grabber back as they were (Shift+Tab does the same).",
     "Devuelve todos los estantes, bandejas y tiradores de borde como estaban (Shift+Tab hace lo mismo)."},
    {"Tap with four fingers to leave Clean view", "Toca con cuatro dedos para salir de la vista limpia"},
    {"Show or hide the palette bar under the title.", "Muestra u oculta la barra de paletas bajo el título."},
    {"Open or close the left tray (or click its divider).",
     "Abre o cierra la bandeja izquierda (o haz clic en su divisor)."},
    {"Open or close the right tray (or click its divider).",
     "Abre o cierra la bandeja derecha (o haz clic en su divisor)."},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf.",
     "Menús por tarea (Archivo, Editar, Esculpir, Pintar, Malla, Vista, Render, Ayuda), una barra de estado y un "
     "estante de herramientas de una fila."},
    {"The alphabetical palette bar and the two-row top shelf, as experienced sculptors expect.",
     "La barra de paletas alfabética y el estante superior de dos filas, como esperan los escultores con experiencia."},
    {"Palettes", "Paletas"},
