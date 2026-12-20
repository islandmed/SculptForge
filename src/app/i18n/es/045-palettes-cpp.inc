    // --- Palettes.cpp (tools/i18n/coverage.py) ---
    {"Brushes subtract instead of add. Holding Alt flips it for one stroke.",
     "Los pinceles restan en vez de sumar. Mantener Alt lo invierte durante un trazo."},
    {"Accumulate", "Acumular"},
    {"This brush's own switch. Off: within one stroke a point moves at most as far as a single dab moves it, so a crossing or a second pass over the same spot leaves what one dab would, and a single pass is shallower too (its own dabs overlap): raise Intensity to make up for it. On (the default): strokes pile up as before. Only for the brushes that build on the surface.",
     "Interruptor propio de este pincel. Desactivado: dentro de un trazo, un punto se mueve como máximo lo que lo movería una sola huella, por lo que un cruce o una segunda pasada por el mismo punto deja lo que dejaría una sola huella, y una sola pasada también es menos profunda (sus propias huellas se superponen): aumente la Intensidad para compensarlo. Activado (predeterminado): los trazos se acumulan como antes. Solo para los pinceles que construyen sobre la superficie."},
    {"Connected only", "Solo conectado"},
    {"Lock plane", "Fijar plano"},
    {"Crisp edge", "Borde nítido"},
    {"Stop at mesh depth", "Parar a la profundidad de la malla"},
    {"A pinching cut stops deepening and tightening once the mesh can't hold its groove (about a brush radius deep): repeated passes no longer saw the walls into teeth. Untick it, or turn on Dynamic, to cut on.", "Un corte con pellizco deja de profundizar y estrecharse cuando la malla ya no sostiene su surco (a un radio de pincel de profundidad): los pasos repetidos ya no serran las paredes en dientes. Desmárcalo, o activa Dynamic, para seguir cortando."},
    {"Keep the plane the stroke starts on for the whole stroke.", "Mantiene el plano donde empieza el trazo durante todo el trazo."},
    {"A hard, clean tip edge and a full plane pull, for hard-surface planes.", "Un borde de punta duro y limpio y un aplanado completo, para planos de superficie dura."},
    {"View falloff", "Ver atenuación"},
    {"Visible surface only", "Solo superficie visible"},
    {"A brush moves only the surface you can see: what the model covers along the view (the inside of an eye, the mouth behind the lips, the far wall of a deep fold) stays as it is. Off (the default): brushes reach everything inside the brush. Saved with the preferences, the project and brush files.",
     "Un pincel mueve solo la superficie que ves: lo que el modelo tapa en la vista (el interior de un ojo, la boca detrás de los labios, la pared lejana de un pliegue profundo) se queda como está. Desactivado (por defecto): los pinceles alcanzan todo lo que hay dentro del pincel. Se guarda con las preferencias, el proyecto y los archivos de pincel."},
    {"Contact facing", "Orientación de contacto"},
    {"Facing angle %.0f", "Ángulo de orientación %.0f"},
    {"The surface under the cursor decides what moves: the falloff is measured along the surface, so the far wall of a narrow slot or the other side of a fold stays as it is while the rim under the cursor follows. Facing angle (180 at first) also fades surface turned away from it: full strength up to half of it, none past it. Smooth forms move as without it. Move and Grab still reach everything. Saved with the preferences and the project.",
     "La superficie bajo el cursor decide qué se mueve: la atenuación se mide a lo largo de la superficie, así que la pared opuesta de una ranura estrecha o el otro lado de un pliegue se quedan como están mientras el borde bajo el cursor sigue al pincel. Ángulo de orientación (180 al principio) también atenúa la superficie que mira hacia otro lado: fuerza completa hasta la mitad del ángulo, ninguna más allá. Las formas suaves se mueven igual que sin la opción. Mover y Agarrar siguen alcanzándolo todo. Se guarda con las preferencias y el proyecto."},
    {"The Smooth brush (and Shift) removes bumps without shrinking the form, instead of the plain smooth that also "
     "flattens it. Either way, let go of Shift while still pressing a Shift-smooth stroke to switch to the other "
     "smooth for the rest of the stroke.",
     "El pincel Smooth (y Mayús) quita bultos sin encoger la forma, en vez del suavizado simple que también la "
     "aplana. En ambos casos, suelta Mayús mientras sigues pulsando un trazo de suavizado para cambiar al otro "
     "suavizado el resto del trazo."},
    {"The Smooth brush (and Shift) straightens the borders between face groups and leaves everything else alone: a "
     "jagged clothing edge, a cuff or a panel line becomes a clean line along the surface. Corners where three "
     "groups meet stay where they are.",
     "El pincel Smooth (y Mayús) endereza los bordes entre grupos de caras y deja todo lo demás igual: un borde de "
     "ropa dentado, un puño o una línea de panel se vuelve una línea limpia sobre la superficie. Las esquinas donde "
     "se juntan tres grupos se quedan donde están."},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely.",
     "Radio del pincel en píxeles de pantalla (0,5 a 800), y en mm sobre la superficie bajo el cursor. [ y ] lo "
     "cambian un 10%, Mayús+[ y Mayús+] 1 px; Ctrl+Mayús+arrastrar con el derecho lo ajusta fino."},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The brush cursor's inner ring shows where "
     "the brush works at half strength.",
     "La atenuación del pincel: bajo 0 una punta ancha y dura, sobre 0 una punta suave. El anillo interior del "
     "cursor muestra dónde trabaja el pincel a media fuerza."},
    {"Off (the default): the triangle size follows the brush size on screen, as in Dynamic Topology. On: one size for "
     "the whole mesh, set by Detail. A preference (saved automatically).",
     "Desactivado (por defecto): el tamaño de los triángulos sigue al tamaño del pincel en pantalla, como en "
     "Topología dinámica. Activado: un solo tamaño para toda la malla, fijado por Detalle. Una preferencia (se "
     "guarda automáticamente)."},
    {"Smooth remesh", "Remallado al suavizar"},
    {"How much Smooth (Shift) changes the topology while Dynamic is on. 100 (the default): it also simplifies, "
     "merging triangles toward twice the size. Lower: it remeshes less. 0: Smooth only smooths and the triangles "
     "stay as they are. A preference (saved automatically).",
     "Cuánto cambia la topología Smooth (Mayús) mientras Dinámica está activada. 100 (por defecto): también "
     "simplifica, uniendo triángulos hacia el doble de tamaño. Menos: remalla menos. 0: Smooth solo suaviza y los "
     "triángulos no cambian. Una preferencia (se guarda automáticamente)."},
    {"The viewport's lens, as on a full-frame camera: short (15-35 mm) exaggerates perspective, long (85-300 mm) "
     "flattens it, which helps judge proportions. Saved with the project; Ctrl+click to type.",
     "El objetivo de la vista, como en una cámara de fotograma completo: corto (15-35 mm) exagera la perspectiva, "
     "largo (85-300 mm) la aplana, lo que ayuda a juzgar las proporciones. Se guarda con el proyecto; Ctrl+clic para "
     "escribir."},
    {"Show the X / Y / Z directions in the corner of the canvas.",
     "Muestra las direcciones X / Y / Z en la esquina del lienzo."},
    {"View Figure", "Figura de vista"},
    {"Show a small shaded head in the corner of the canvas that turns with the view. Click it to look from the "
     "nearest side (front, back, left, right, top or bottom).",
     "Muestra una pequeña cabeza sombreada en la esquina del lienzo que gira con la vista. Haz clic en ella para "
     "mirar desde el lado más cercano (frente, atrás, izquierda, derecha, arriba o abajo)."},
    // Split view (SplitView.cpp)
    {"Split view", "Vista dividida"},
    {"Beside", "Al lado"},
    {"Below", "Debajo"},
    {"Swap views", "Intercambiar vistas"},
    {"Single view", "Una vista"},
    {"Upper view", "Vista superior"},
    {"Lower view", "Vista inferior"},
    {"One view, the whole canvas.", "Una sola vista, todo el lienzo."},
    {"Two views side by side: left and right.", "Dos vistas una junto a otra: izquierda y derecha."},
    {"Two views one above the other.", "Dos vistas una encima de otra."},
    {"The two views trade places.", "Las dos vistas intercambian su lugar."},
    {"This view's direction: Free turns like any view; Front, Right and Top hold that side (orthographic), pan and zoom still work. The view under the pointer is the one you sculpt and turn in.", "La dirección de esta vista: Libre gira como cualquier vista; Frente, Derecha y Arriba mantienen ese lado (ortográfica), desplazar y acercar siguen funcionando. La vista bajo el puntero es en la que esculpes y giras."},
    {"A second live view of the scene beside this one (View > Split view: beside or below, and each view's direction). The view under the pointer is the one you sculpt and turn in; the other follows every stroke. Again: one view.", "Una segunda vista en vivo de la escena junto a esta (Vista > Vista dividida: al lado o debajo, y la dirección de cada vista). La vista bajo el puntero es en la que esculpes y giras; la otra sigue cada trazo. Otra vez: una sola vista."},
    {"Gizmo size", "Tamaño del gizmo"},
    {"AI features are off (Preferences > AI): Relief, Inflate and Stamp work offline.",
     "Las funciones de IA están desactivadas (Preferencias > IA): Relieve, Inflar y Estampar funcionan sin conexión."},
    {"A sketch, concept, logo, photo or height map (or drop one on the window).",
     "Un boceto, concepto, logo, foto o mapa de alturas (o suelta uno en la ventana)."},
    {"Light areas rise: logos, coins, emblems, height maps.",
     "Las zonas claras se elevan: logos, monedas, emblemas, mapas de alturas."},
    {"Inflates the outline into a rounded blockout.", "Infla el contorno en un bloqueo redondeado."},
    {"Projects the image onto the model from this view as surface detail.",
     "Proyecta la imagen sobre el modelo desde esta vista como detalle de superficie."},
    {"Integrations", "Integraciones"},
    {"Support", "Apoyo"},
    {"X-Ray", "Rayos X"},
    {"See-through %.0f%%", "Transparencia %.0f%%"},
    {"See-through", "Transparencia"},
    {"How much X-Ray lets through, 0 (solid) to 100 (a faint ghost); 70 is the usual X-Ray look. Only changes the view, never the Part or an export, and sculpting works on the visible front surface as always. Saved with the project; Ctrl+click to type.",
     "Cuánto deja ver Rayos X, de 0 (sólido) a 100 (un fantasma tenue); 70 es el aspecto habitual. Solo cambia la vista, nunca la Pieza ni una exportación, y se esculpe sobre la superficie frontal visible como siempre. Se guarda con el proyecto; Ctrl+clic para escribir el valor."},
    {"View resolution", "Resolución de vista"},
    {"Decimate leaves masked vertices where they are, so masked areas keep their triangles exactly; the rest is "
     "decimated around them.",
     "Diezmar deja los vértices enmascarados donde están, así las zonas enmascaradas conservan sus triángulos "
     "exactos; el resto se diezma a su alrededor."},
    {"Remeshing in the background (with a painted texture: Auto UV of the new surface, then the texture projected "
     "onto it). The result replaces the Part when it's done.",
     "Remallando en segundo plano (con una textura pintada: UV automáticas de la superficie nueva y luego la textura "
     "proyectada en ella). El resultado reemplaza la Pieza cuando termina."},
    {"Tool > Remesh", "Herramienta > Remallado"},
    {"Cut", "Cortar"},
    {"Selection Sets", "Conjuntos de selección"},
    {"Floor grid", "Cuadrícula del suelo"},
    {"A faint grid on the floor the model stands on (its lowest point, Y up), fading into the distance: a "
     "reference for perspective and lining up Parts; the red and blue lines are the X and Z axes. It moves when "
     "a stroke or a move ends (Floor grid at Y=0 keeps it still). Off by default; saved automatically.",
     "Una cuadrícula tenue en el suelo sobre el que se apoya el modelo (su punto más bajo, Y hacia arriba), que "
     "se desvanece a lo lejos: una referencia para la perspectiva y para alinear Piezas; las líneas roja y azul "
     "son los ejes X y Z. Se mueve al terminar un trazo o un movimiento (Cuadrícula del suelo en Y=0 la deja fija). Desactivada por defecto; se guarda "
     "automáticamente."},
    {"Show symmetry line", "Mostrar línea de simetría"},
    {"Draw the line where each Symmetry plane (X, Y or Z; with Local, the Part's own) cuts the active Part, so you see where strokes mirror. Seen from the side a plane is a line. Off by default; saved automatically.",
     "Dibuja la línea donde cada plano de simetría (X, Y o Z; con Local, el propio de la Parte) corta la Parte activa, para ver dónde se reflejan los trazos. Visto de lado, un plano es una línea. Desactivado por defecto; se guarda automáticamente."},
    {"Floor grid at Y=0", "Cuadrícula del suelo en Y=0"},
    {"Keep the floor grid at world height zero (Y=0) instead of under the lowest point of the visible Parts: a "
     "fixed reference while you move Parts up and down or work on a base. Off by default (the grid follows the "
     "model); saved automatically.",
     "Mantén la cuadrícula del suelo a la altura cero del mundo (Y=0) en lugar de bajo el punto más bajo de las Piezas visibles: una referencia fija mientras subes y bajas Piezas o trabajas en una base. Desactivada por defecto (la cuadrícula sigue al modelo); se guarda automáticamente."},
    {"Centre view on the pointer", "Centrar la vista en el puntero"},
    {"Slide the view so the point under the pointer is in the middle, keeping the zoom and the angle; the view then "
     "turns about that point. Alt+middle click on the canvas does it in every key style (a drag still pans); this "
     "action does the same at the pointer when you press its key (no key by default: bind one in Preferences > Hotkeys).",
     "Desplaza la vista para que el punto bajo el puntero quede en el centro, manteniendo el zoom y el ángulo; después la vista gira alrededor de ese punto. Alt+clic central en el lienzo lo hace en todos los estilos de teclas (arrastrar sigue desplazando); esta acción hace lo mismo en el puntero al pulsar su tecla (sin tecla por defecto: asigna una en Preferencias > Atajos)."},
    {"Backface culling", "Ocultar caras traseras"},
    {"Don't draw the back faces of the model: faster on dense meshes, and you see through the openings of open meshes "
     "(a scan, a garment) instead of their inside. Brushes then work only on faces you can see. Off by default; "
     "saved automatically, projects keep their own.",
     "No dibuja las caras traseras del modelo: más rápido en mallas densas, y ves a través de las aberturas de "
     "mallas abiertas (un escaneo, una prenda) en vez de su interior. Los pinceles solo actúan entonces sobre las "
     "caras visibles. Desactivado por defecto; se guarda automáticamente, los proyectos guardan el suyo."},
    {"Radial Copies", "Copias radiales"},
    {"How many copies radial symmetry makes of every stroke, turned evenly around the axis (2 to 64). With X, Y or Z "
     "on too, each mirror image gets its copies.",
     "Cuántas copias de cada trazo hace la simetría radial, repartidas por igual alrededor del eje (2 a 64). Con X, "
     "Y o Z también activados, cada imagen reflejada recibe sus copias."},
