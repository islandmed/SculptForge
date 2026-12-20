    // --- PanelPerformance.cpp (tools/i18n/coverage.py) ---
    {"While you rotate, pan or zoom a big scene (over the hardware profile's motion proxy threshold, which the frame "
     "governor adjusts; 10 million triangles without a profile), draw a lighter version without antialiasing, so the "
     "view keeps up; it is full detail again as soon as the view stops.",
     "Mientras giras, desplazas o acercas una escena grande (por encima del umbral de proxy de movimiento del perfil "
     "de hardware, que ajusta el regulador de fotogramas; 10 millones de triángulos sin perfil), dibuja una versión "
     "más ligera sin antialiasing, para que la vista vaya fluida; vuelve al detalle completo en cuanto la vista se "
     "detiene."},
    {"Run brushes, normal and BVH updates and project saving on every core. Turn it off only to compare speeds or "
     "rule it out when troubleshooting: the results are the same either way.",
     "Ejecuta pinceles, actualizaciones de normales y BVH y el guardado del proyecto en todos los núcleos. "
     "Desactívalo solo para comparar velocidades o descartarlo al buscar un problema: el resultado es el mismo en "
     "ambos casos."},
    {"Sculpt strokes work out the brush on their own thread while the view keeps drawing at full speed, and show the "
     "dabs still being worked out as a preview on the surface, with the cursor and the stroke's head drawn where the "
     "pen is about to be. On a heavy mesh the surface moves under the pen at once and lifting the pen is instant. "
     "The finished sculpt is exactly the same either way.",
     "Los trazos de escultura calculan el pincel en su propio hilo mientras la vista sigue dibujando a toda "
     "velocidad, y muestran como vista previa en la superficie los toques que aún se calculan, con el cursor y la "
     "cabeza del trazo dibujados donde va a estar el lápiz. En una malla pesada la superficie se mueve bajo el lápiz "
     "al instante y levantar el lápiz es inmediato. La escultura final es exactamente la misma en ambos casos."},
    {"Experimental. The Move brush's drag is drawn by the graphics card from where the surface started, so it follows "
     "the pen at the view's frame rate whatever the mesh size; the move itself is applied once, exactly, when you "
     "lift the pen. Big drags on meshes of a million vertices or more always move this way; this turns it on for every mesh and size. Not "
     "with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before "
     "there).",
     "Experimental. El arrastre del pincel Move lo dibuja la tarjeta gráfica desde donde empezó la superficie, así "
     "sigue al lápiz a la velocidad de la vista sea cual sea el tamaño de la malla; el movimiento en sí se aplica "
     "una vez, exacto, al levantar el lápiz. Los arrastres grandes en mallas de un millón de vértices o más siempre se "
     "mueven así; esta opción lo activa para todas las mallas y tamaños. No con máscaras, partes ocultas, capas de escultura, niveles micro, "
     "Solo conectado ni Ver atenuación (ahí Move funciona como antes)."},
    {"Experimental. On meshes of 2 million vertices or more, big brushes are worked out on their own thread; with "
     "this on, the dabs still being worked out are shown as a preview on the surface (as Predictive Strokes does), "
     "so the stroke stays under the pen. The finished sculpt is exactly the same either way.",
     "Experimental. En mallas de 2 millones de vértices o más, los pinceles grandes se calculan en su propio hilo; "
     "con esto activado, los toques que aún se calculan se muestran como vista previa en la superficie (como hace "
     "Trazos predictivos), así el trazo se queda bajo el lápiz. La escultura final es exactamente la misma en ambos "
     "casos."},
    {"Experimental. While you sculpt, the changed part of the mesh goes to the graphics card through memory both can "
     "see, and the card copies it into place itself, instead of the driver copying it during the frame. The sculpt "
     "and the view are exactly the same either way; needs a driver with buffer storage (OpenGL 4.4).",
     "Experimental. Mientras esculpes, la parte cambiada de la malla va a la tarjeta gráfica por memoria que ven "
     "ambas, y la tarjeta la copia a su sitio ella misma, en vez de copiarla el controlador durante el fotograma. La "
     "escultura y la vista son exactamente iguales en ambos casos; necesita un controlador con buffer storage "
     "(OpenGL 4.4)."},
    {"With Predictive Strokes: while you sculpt, the brush only moves the surface and shades the moved part from its "
     "facets; the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on "
     "laptops and on battery: the hardware profile turns it on there by itself (its Draft brushes setting); this "
     "turns it on everywhere. Brushes that follow the surface's direction (Inflate, the plane brushes) use its "
     "direction from the stroke's start, so the result can differ slightly from a full stroke.",
     "Con Trazos predictivos: mientras esculpes, el pincel solo mueve la superficie y sombrea la parte movida a "
     "partir de sus facetas; el sombreado suave, las cavidades y lo demás se calculan una vez al levantar el lápiz. "
     "Más ligero en portátiles y con batería: el perfil de hardware lo activa solo ahí (su ajuste de pinceles en "
     "borrador); esto lo activa en todas partes. Los pinceles que siguen la dirección de la superficie (Inflate, los "
     "pinceles de plano) usan su dirección del inicio del trazo, así que el resultado puede diferir un poco de un "
     "trazo completo."},
    {"Fast Big Brushes (Experimental)", "Pinceles grandes rápidos (experimental)"},
    {"Experimental. Big brushes on dense meshes: a dab that reaches more than 150,000 vertices finds its plane from a "
     "sample of them and turns the shading along with the move it makes, and the dabs waiting for a frame are placed "
     "together in one pass. Every vertex still moves by the brush itself; the exact shading follows behind the brush "
     "and when you lift the pen. Small brushes, Smooth, Layer, Inflate, Nudge, Clay Block, alphas and masked areas "
     "are placed dab by dab as before. Try it on a heavy mesh and tell us how it feels.",
     "Experimental. Pinceles grandes en mallas densas: un toque que alcanza más de 150.000 vértices calcula su plano "
     "con una muestra de ellos y gira el sombreado junto con el movimiento que hace, y los toques que esperan un "
     "fotograma se colocan juntos en una pasada. Cada vértice sigue moviéndolo el propio pincel; el sombreado exacto "
     "llega detrás del pincel y al levantar el lápiz. Los pinceles pequeños, Smooth, Layer, Inflate, Nudge, Clay "
     "Block, los alphas y las zonas enmascaradas se colocan toque a toque como antes. Pruébalo en una malla pesada y "
     "cuéntanos qué tal."},
    {"Samples per pixel in the 3D view: more smooths edges, fewer is faster on huge meshes.",
     "Muestras por píxel en la vista 3D: más suaviza los bordes, menos es más rápido en mallas enormes."},
    {"Draw the 3D view at a share of the window's resolution and scale it up: 75% draws about half the pixels, 50% a "
     "quarter. For slow or integrated GPUs and big screens; Save Render stays sharp (#80).",
     "Dibuja la vista 3D a una fracción de la resolución de la ventana y la escala: 75% dibuja más o menos la mitad "
     "de los píxeles, 50% una cuarta parte. Para GPU lentas o integradas y pantallas grandes; Guardar render sigue "
     "nítido (#80)."},
    {"What the last brush stroke cost, per dab (one step of the brush, all symmetry sides): finding and moving the "
     "vertices, updating their normals and the BVH (the picking structure), and sending the change to the GPU (per "
     "frame). Under 16 ms keeps up with a 60 Hz display.",
     "Lo que costó el último trazo, por toque (un paso del pincel, todos los lados de simetría): buscar y mover los "
     "vértices, actualizar sus normales y el BVH (la estructura de selección), y enviar el cambio a la GPU (por "
     "fotograma). Menos de 16 ms sigue el ritmo de una pantalla de 60 Hz."},
    {"What the scene holds: the meshes with their topology, the BVHs, the subdivision levels kept for stepping "
     "between them, the undo history (Edit keeps as much as free memory allows, dropping the oldest steps), painted textures with their "
     "layers and material channels (only painted 64x64 tiles of a channel use memory), and the GPU buffers of the "
     "visible Parts.",
     "Lo que contiene la escena: las mallas con su topología, los BVH, los niveles de subdivisión guardados para "
     "pasar entre ellos, el historial de deshacer (Editar guarda tanto como permita la memoria libre, descartando los pasos más antiguos), "
     "las texturas pintadas con sus capas y canales de material (solo los mosaicos pintados de 64x64 de un canal "
     "usan memoria), y los buffers de GPU de las Piezas visibles."},
