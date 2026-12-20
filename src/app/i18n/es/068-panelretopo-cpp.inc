    // --- PanelRetopo.cpp (tools/i18n/coverage.py) ---
    {"Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. Then divide it and use Part > Project > Project Detail to bring the detail back.", "Retopología automática en quads: reconstruye la Pieza como topología limpia, toda de quads, cuyos bucles de aristas siguen las formas, cerca de Quads objetivo. Se ejecuta en segundo plano (Cancelar la detiene); se puede deshacer. Luego divídela y usa Pieza > Proyectar > Project Detail para recuperar el detalle."},
    {"The Quad Remesh Guides brush: drag on the model to draw a curve for Quad Remesh's edge loops to follow, around "
     "an eye, the mouth or a joint. A curve that ends where it started becomes a loop. Symmetry mirrors it; "
     "Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "El pincel Quad Remesh Guides: arrastra sobre el modelo para dibujar una curva que sigan los bucles de aristas "
     "de Quad Remesh, alrededor de un ojo, la boca o una articulación. Una curva que acaba donde empezó se vuelve un "
     "bucle. La simetría la refleja; Alt+clic en una curva la borra. Elige cualquier pincel para volver a esculpir."},
    {"Delete the last Quad Remesh guide curve drawn (with its mirror copies).",
     "Borra la última curva guía de Quad Remesh dibujada (con sus copias reflejadas)."},
    {"Delete every Quad Remesh guide curve of this Part.", "Borra todas las curvas guía de Quad Remesh de esta Pieza."},
    {"Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
     "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, "
     "divide it a few times, show the original, Project Detail.",
     "Proyecta la forma y la pintura de vértices de todas las demás Piezas visibles sobre esta: cada vértice se "
     "mueve por su normal hasta la superficie más cercana dentro de Dist. La máscara retiene vértices. Uso típico: "
     "Quad Remesh a una copia, divídela unas veces, muestra el original, Project Detail."},
    {"After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part with sculpt layers.",
     "Tras un trazo que estiró la superficie (aristas estiradas a más de 1,6 veces su longitud), la Pieza activa se remalla en segundo plano a la Resolución de arriba. Esculpir nunca espera: un trazo hecho mientras tanto remalla de nuevo. Cada remallado es un paso de deshacer. Una Pieza con niveles de subdivisión pregunta primero (Congelar los niveles y continuar); una textura pintada se conserva (Conservar textura); no en una Pieza con capas de escultura."},
    {"Remeshing in the background. The result replaces the Part when it's done.",
     "Remallando en segundo plano. El resultado reemplaza la Pieza cuando termina."},
    {"Stop Quad Remesh; the Part stays as it is.", "Detiene Quad Remesh; la Pieza se queda como está."},
    {"Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, so poles "
     "appear only where the form needs them and edge loops run unbroken; open guide curves become exact edge loops. "
     "Legacy: the method of SculptForge 0.9 (more poles, a split look).",
     "Quad Remesh 2 (por defecto): una distribución alineada con la curvatura resuelta como una sola rejilla entera "
     "sobre todo el modelo, así los polos aparecen solo donde la forma los necesita y los bucles de aristas corren "
     "sin cortes; las curvas guía abiertas se vuelven bucles de aristas exactos. Heredado: el método de SculptForge "
     "0.9 (más polos, un aspecto partido)."},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 100% sets it to the Part's current polygon count; 50% and 200% halve and double the Target, click after click.",
     "Más o menos cuántos quads hace Quad Remesh (Ctrl+clic para escribir un número). 100% lo fija en el número de polígonos actual de la Pieza; 50% y 200% reducen a la mitad y duplican el Objetivo, clic tras clic."},
    {"Halve the target: each click halves Target Quads (the first click starts from the Part's current polygon count).",
     "Reducir a la mitad el objetivo: cada clic divide Quads objetivo entre dos (el primer clic parte del número de polígonos actual de la Pieza)."},
    {"Target the Part's current polygon count (to clean up topology without changing its density).",
     "Objetivo: los polígonos actuales de la Pieza (para limpiar la topología sin cambiar su densidad)."},
    {"Double the target: each click doubles Target Quads (the first click starts from the Part's current polygon count).",
     "Duplicar el objetivo: cada clic multiplica Quads objetivo por dos (el primer clic parte del número de polígonos actual de la Pieza)."},
    {"0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on flat areas "
     "(the count stays near the target).",
     "0: quads todos más o menos del mismo tamaño. Más alto: quads más pequeños donde la superficie se curva, más "
     "grandes en las zonas planas (el número se queda cerca del objetivo)."},
    {"Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups where you "
     "want loops (around the eyes, the mouth) to guide the flow.",
     "Los bucles de aristas siguen exactamente los bordes de los grupos de caras y el resultado conserva los grupos "
     "de caras. Pinta grupos donde quieras bucles (alrededor de los ojos, la boca) para guiar el flujo."},
    {"Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees "
     "along a line at least a few quads long; legacy: more than 50 degrees).",
     "Los bordes duros reciben un bucle de aristas, así siguen afilados (Quad Remesh 2: caras que se juntan a más de "
     "unos 60 grados a lo largo de una línea de al menos unos pocos quads; heredado: más de 50 grados)."},
    {"Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, white is "
     "unchanged.",
     "Pinta donde quieras densidad: las zonas rojas reciben hasta 4 veces los quads, las azules hasta una cuarta "
     "parte, el blanco no cambia."},
    {"Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to Project Detail its "
     "detail back. Off: replace it (undo brings it back).",
     "Conserva la Pieza como estaba, oculta, justo debajo de la nueva (\"<name> Original\"), lista para recuperar su "
     "detalle con Project Detail. Desactivado: la reemplaza (deshacer la recupera)."},
    {"How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), corners off "
     "square measure how far quad corners are from 90 degrees, and the distance is how far the new surface strays "
     "from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
     "Lo limpia que es la topología nueva: los polos son vértices con un número de aristas distinto de cuatro (menos "
     "es más limpio), esquinas no rectas mide cuánto se alejan de 90 grados las esquinas de los quads, y la "
     "distancia es cuánto se aparta la superficie nueva de la escultura (en porcentaje de su tamaño; Project Detail "
     "recupera el detalle fino)."},
    {"How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = about six "
     "quads to each side. The loop on the curve is always made.",
     "Hasta dónde alrededor de cada curva guía la sigue el flujo de aristas: 0 = solo el bucle sobre la curva, 100 = "
     "unos seis quads a cada lado. El bucle sobre la curva se hace siempre."},
    {"How far each vertex looks for the source surface, along its normal, as a fraction of the Part's size. Raise it "
     "if parts don't pick up the detail; lower it where surfaces are close together.",
     "Hasta dónde busca cada vértice la superficie de origen, por su normal, como fracción del tamaño de la Pieza. "
     "Súbelo si hay partes que no toman el detalle; bájalo donde las superficies están muy juntas."},
    {"Smooth the projected result this many times (softens noise from the source).",
     "Suaviza el resultado proyectado estas veces (atenúa el ruido del origen)."},
    {"Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
     "Donde el origen está a ambos lados de un vértice, se queda a medio camino en vez de en el más cercano."},
    {"Project the shape (into the active sculpt layer).", "Proyecta la forma (en la capa de escultura activa)."},
    {"Vertex Paint", "Pintura de vértices"},
    {"Project the vertex paint (into the active paint layer) when a source has any.",
     "Proyecta la pintura de vértices (en la capa de pintura activa) cuando un origen la tiene."},
