    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Fill Holes", "Rellenar agujeros"},
    {"Cap every open boundary of the active Part (a hole, an open bottom, the rim of an extracted shell) with a new "
     "patch sized like the polygons around it, so remeshing and sculpting see a closed surface. The rest of the Part "
     "stays as it is; the patches get a face group of their own (#103).",
     "Tapa cada borde abierto de la Pieza activa (un agujero, una base abierta, el borde de una cáscara extraída) "
     "con un parche nuevo del tamaño de los polígonos de alrededor, para que el remallado y la escultura vean una "
     "superficie cerrada. El resto de la Pieza no cambia; los parches reciben su propio grupo de caras (#103)."},
    {"Add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "Añade un nivel de subdivisión: cuatro veces los polígonos, y se conservan los niveles inferiores, para bajar a dar forma a lo grande y volver al detalle. Los quads siguen siendo quads (Catmull-Clark). Con Suavizar apagado divide sin suavizar."},
    {"Smooth the next new level (on by default). Off: the new level keeps the hard edges and flat faces of the one below.", "Suaviza el próximo nivel nuevo (activado por defecto). Apagado: el nuevo nivel conserva los bordes duros y las caras planas del de abajo."},
    {"Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept.",
     "Baja un nivel de subdivisión (menos polígonos, para las formas grandes). Se conserva el detalle de los niveles "
     "superiores."},
    {"Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along.",
     "Sube un nivel de subdivisión (más polígonos, para el detalle). Los cambios hechos abajo arrastran el detalle."},
    {"Store the surface above the highest level as micro displacements: hundreds of millions of sculptable triangles "
     "in a fraction of the memory (300M take about 0.4 GB). The Micro slider sets how fine.",
     "Guarda la superficie por encima del nivel más alto como microdesplazamientos: cientos de millones de "
     "triángulos esculpibles en una fracción de la memoria (300M ocupan unos 0,4 GB). El control Micro fija lo fino "
     "que es."},
    {"Turn the micro level into a regular mesh in a new Part (for export or tools that need real geometry).",
     "Convierte el nivel micro en una malla normal en una Pieza nueva (para exportar o para herramientas que "
     "necesitan geometría real)."},
    {"Write the micro level as a 32-bit EXR displacement map over the base UVs (next to the project).",
     "Escribe el nivel micro como mapa de desplazamiento EXR de 32 bits sobre las UV base (junto al proyecto)."},
    {"Sculpting: %s", "Esculpiendo: %s"},
    {"No Part under the cursor", "No hay ninguna Pieza bajo el cursor"},
    {"Sculpt the Part under the cursor", "Esculpir la Pieza bajo el cursor"},
    {"Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). "
     "The same key as Blender's; Preferences > Hotkeys changes it.",
     "Hace que la Pieza bajo el puntero sea la que esculpes, sin mover la vista (cada Pieza conserva su máscara). La misma tecla que en Blender; se cambia en Preferencias > Atajos de teclado."},
    {"Duplicate folder", "Duplicar carpeta"},
    {"Duplicate on drag", "Duplicar al arrastrar"},
    {"Duplicate together", "Duplicar juntas"},
    {"Each drag of a handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a handle does the same once, without this switch.", "Cada arrastre de un tirador copia primero la parte sin máscara dentro de la Pieza (un grupo de caras nuevo; el original se queda donde estaba, enmascarado) y mueve la copia. Ctrl+arrastrar un tirador hace lo mismo una vez, sin este interruptor."},
    {"Grow visible", "Crecer lo visible"},
    {"Shrink visible", "Reducir lo visible"},
    {"Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry on, the mirrored side grows too. One undo step.", "Muestra un anillo más de caras alrededor de la parte visible (Ctrl+]); púlsalo otra vez para seguir hacia fuera. Con simetría activada, el lado reflejado también crece. Un paso de deshacer."},
    {"Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step.", "Oculta el anillo exterior de caras de la parte visible (Ctrl+[); púlsalo otra vez para seguir hacia dentro (deshace lo que añadió Crecer lo visible). Con simetría activada, el lado reflejado también se reduce. Un paso de deshacer."},
    {"Grow by groups", "Crecer por grupos"},
    {"Shrink by groups", "Reducir por grupos"},
    {"Show the whole face groups next to the shown part, one ring a press (isolate a group, then grow to its neighbours). One undo step.", "Muestra los grupos de caras completos junto a la parte visible, un anillo por pulsación (aísla un grupo y crece hacia sus vecinos). Un paso de deshacer."},
    {"Hide the shown face groups that touch the hidden part, one ring a press (takes back what Grow by groups added). One undo step.", "Oculta los grupos de caras visibles que tocan la parte oculta, un anillo por pulsación (deshace lo que añadió Crecer por grupos). Un paso de deshacer."},
    {"Duplicate Part", "Duplicar Pieza"},
    {"Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's "
     "right-click menu).",
     "Copia la Pieza activa, con sus capas y atributos, y activa la copia (también en el menú contextual de la lista "
     "de Piezas)."},
    {"Make a shell from the masked part of the Part (a helmet, a strap, clothing), shown as a preview below it. "
     "Change Thickness, Edge Smooth, Both Sides, Corners or Border and it updates; Accept keeps it as a new Part.",
     "Crea una cáscara a partir de la parte enmascarada de la Pieza (un casco, una correa, ropa), con una vista "
     "previa debajo. Cambia Grosor, Suavizar borde, Ambos lados, Esquinas o Borde y se actualiza; Aceptar la guarda "
     "como Pieza nueva."},
    {"Keep the Extract preview as a new Part below this one. Ctrl+Z takes it away again.",
     "Guarda la vista previa de Extraer como Pieza nueva debajo de esta. Ctrl+Z la quita de nuevo."},
    {"Grow the extracted shell both inward and outward from the surface, instead of outward only.",
     "Haz crecer la cáscara extraída hacia dentro y hacia fuera de la superficie, en vez de solo hacia fuera."},
    {"Triangle corners: where the extracted edge turns sharply, the rim is made of triangles instead of quads.",
     "Esquinas en triángulos: donde el borde extraído gira bruscamente, el reborde se hace con triángulos en vez de "
     "quads."},
    {"Triangle border: the whole rim of the extracted shell is made of triangles instead of quads.",
     "Borde en triángulos: todo el reborde de la cáscara extraída se hace con triángulos en vez de quads."},
    {"Mirror the + side of the Part onto the - side across the chosen axis and weld the seam into one watertight "
     "mesh. Face Groups and vertex paint come along. To keep the other side, Symmetry > Mirror first.",
     "Refleja el lado + de la Pieza sobre el lado - en el eje elegido y suelda la costura en una sola malla estanca. "
     "Los grupos de caras y la pintura de vértices también pasan. Para conservar el otro lado, usa antes Simetría "
     "> Reflejar."},
    {"+ to -",
     "+ a -"},
    {"- to +",
     "- a +"},
    {"Copies the side you sculpted last onto the other.",
     "Copia el lado que esculpiste por última vez en el otro."},
    {"Make Symmetric copies the + side onto the - side (X: the model's left onto its right).",
     "Make Symmetric copia el lado + en el lado - (X: la izquierda del modelo en su derecha)."},
    {"Make Symmetric copies the - side onto the + side (X: the model's right onto its left).",
     "Make Symmetric copia el lado - en el lado + (X: la derecha del modelo en su izquierda)."},
    {"Make Symmetric keeps the side you sculpted last and copies it onto the other. Until you have sculpted this Part, the + side is used.",
     "Make Symmetric conserva el lado que esculpiste por última vez y lo copia en el otro. Hasta que esculpas esta Parte, se usa el lado +."},
    {"Mirror one side of the Part onto the other across the chosen axis and weld the seam into one watertight mesh. The arrows beside it pick which side is copied: + to -, - to +, or the side you sculpted last. Face Groups and vertex paint come along.",
     "Refleja un lado de la Parte en el otro a través del eje elegido y suelda la unión en una malla estanca. Las opciones de al lado eligen qué lado se copia: + a -, - a + o el último que esculpiste. Los grupos de caras y la pintura de vértices se conservan."},
    {"Sculpt this Part once: until then + is copied onto -.",
     "Esculpe esta Parte una vez: hasta entonces se copia + en -."},
    {"Visible Parts", "Piezas visibles"},
    {"Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.",
     "Reflejar solo esta pieza, o todas las piezas visibles sobre el mismo plano para que los ojos sigan a la cabeza."},
    {"Other Parts go with this one (Eyes, linked copies): pick Visible Parts to mirror them too.",
     "Otras piezas van con esta (ojos, copias enlazadas): elige Piezas visibles para reflejarlas también."},
    {"Flip the Part across the chosen axis, through the origin (the plane symmetry and Make Symmetric use).", "Voltea la Pieza en el eje elegido, a través del origen (el plano que usan la simetría y Hacer simétrico)."},
    {"An axis Make Symmetric mirrors across (several: one after the other).", "Un eje en el que refleja Hacer simétrico (varios: uno tras otro)."},
    {"An axis Mirror flips along (several: one after the other).",
     "Un eje en el que voltea Reflejar (varios: uno tras otro)."},
    {"New from Starter Mesh...", "Nuevo desde malla inicial..."},
    {"Start from a base mesh: human head, bust, full body, hand, foot, ear, eye, stylised and creature heads, torso, "
     "or a bevelled box, cylinder, capsule or ring (Library > Tool > Starter meshes).",
     "Empieza desde una malla base: cabeza humana, busto, cuerpo entero, mano, pie, oreja, ojo, cabezas estilizadas "
     "y de criatura, torso, o una caja biselada, cilindro, cápsula o anillo (Biblioteca > Herramienta > Mallas "
     "iniciales)."},
    {"Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats.",
     "Abre un proyecto (.sfproj), un modelo (.obj, .glb, .fbx, .stl, .ply, .usd ...) o splats."},
    {"Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time.",
     "Guarda el proyecto (.sfproj: cada Pieza, capa, pincel y ajuste). La primera vez pide un nombre."},
    {"Save the project under a new name.", "Guarda el proyecto con otro nombre."},
    {"Save Visible Parts As...", "Guardar piezas visibles como..."},
    {"Save a copy of the project (.sfproj) with only the visible Parts, and their materials and layers. The open project stays as it is.",
     "Guarda una copia del proyecto (.sfproj) solo con las Piezas visibles, con sus materiales y capas. El proyecto abierto no cambia."},
    {"Export the model as glTF binary, with sculpt layers as blend shapes (morph targets).",
     "Exporta el modelo como glTF binario, con las capas de escultura como formas de mezcla (morph targets)."},
    {"Save the visible Parts as one binary STL, for 3D printing.",
     "Guarda las Piezas visibles como un solo STL binario, para impresión 3D."},
    {"Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution).",
     "Exporta un FBX listo para juegos y lo importa en el Unreal Editor abierto (ejecución remota de Python)."},
    {"Send the visible Parts back to Blender (the SculptForge add-on): objects that came from Blender update in "
     "place, keeping their transform, materials and modifiers; new Parts become new objects.",
     "Envía las Piezas visibles de vuelta a Blender (el complemento de SculptForge): los objetos que vinieron de "
     "Blender se actualizan en su sitio, con su transformación, materiales y modificadores; las Piezas nuevas pasan "
     "a ser objetos nuevos."},
    {"Load what Blender last sent with the add-on's Send to SculptForge. Each object updates its Part (undoable) or "
     "becomes a new one; this happens by itself while Receive automatically is on.",
     "Carga lo último que Blender envió con Send to SculptForge del complemento. Cada objeto actualiza su Pieza (se "
     "puede deshacer) o pasa a ser una nueva; ocurre solo mientras Recibir automáticamente está activado."},
    {"Send to Maya", "Enviar a Maya"},
    {"Send the visible Parts to Maya (OBJ with quads and UVs) through the exchange folder you chose; Get from "
     "SculptForge on Maya's SculptForge shelf loads them, replacing the objects they came from by name.",
     "Envía las Piezas visibles a Maya (OBJ con quads y UV) por la carpeta de intercambio que elegiste; Get from "
     "SculptForge, en el estante de SculptForge de Maya, las carga y reemplaza por nombre los objetos de los que "
     "vinieron."},
    {"Get from Maya", "Recibir de Maya"},
    {"Load what Maya last sent with the shelf's Send to SculptForge. Each object replaces the Part with its name "
     "(undoable) or becomes a new one.",
     "Carga lo último que Maya envió con Send to SculptForge del estante. Cada objeto reemplaza la Pieza con su "
     "nombre (se puede deshacer) o pasa a ser una nueva."},
    {"Exchange folder...", "Carpeta de intercambio..."},
    {"Choose the folder SculptForge and Maya exchange meshes through (pick the same one in Maya's shelf script). "
     "SculptForge reads and writes only there: when you send or get, and when Maya sends while Get automatically is on.",
     "Elige la carpeta por la que SculptForge y Maya intercambian mallas (elige la misma en el script del estante de "
     "Maya). SculptForge solo lee y escribe ahí: cuando envías o recibes, y cuando Maya envía con Recibir "
     "automáticamente activado."},
    {"Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file.",
     "Añade el pincel del portapapeles: un código de pincel que alguien compartió, o el texto de un archivo .sfbrush."},
    {"Every brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and alpha while you work. This "
     "saves the current brush's, so it starts with them every time SculptForge opens.",
     "Cada pincel guarda su propio Tamaño, Intensidad, Atenuación, Intensidad RGB, trazo y alpha mientras trabajas. "
     "Esto guarda los del pincel actual, para que empiece con ellos cada vez que se abre SculptForge."},
    {"Put the current brush's Size, Intensity, Falloff, Colour intensity, stroke and alpha back to the values "
     "SculptForge ships with, and forget what Save Brush Settings stored for it.",
     "Devuelve el Tamaño, Intensidad, Atenuación, Intensidad RGB, trazo y alpha del pincel actual a los valores de "
     "fábrica de SculptForge, y olvida lo que guardó Guardar ajustes del pincel."},
    {"On: Size and Intensity stay as they are when you pick another brush (as before 0.10.8); Falloff, Colour "
     "intensity, the stroke and the alpha still follow each brush. Off (the default): every brush keeps its own.",
     "Activado: Tamaño e Intensidad no cambian al elegir otro pincel (como antes de 0.10.8); Atenuación, Intensidad "
     "RGB, el trazo y el alpha siguen a cada pincel. Desactivado (por defecto): cada pincel guarda los suyos."},
    {"Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel).",
     "Reduce el pincel un 10% (mantén para repetir; Mayús+[ baja un píxel)."},
    {"Make the brush 10% larger (hold to repeat; Shift+] steps one pixel).",
     "Agranda el pincel un 10% (mantén para repetir; Mayús+] sube un píxel)."},
    {"Mirror strokes across the X axis (left / right).", "Refleja los trazos en el eje X (izquierda / derecha)."},
    {"Show the mesh's polygons (quads and triangles) over the surface.",
     "Muestra los polígonos de la malla (quads y triángulos) sobre la superficie."},
    {"Fit the whole model in the view.", "Encuadra todo el modelo en la vista."},
    {"Center on origin", "Centrar en el origen"},
    {"Drop to floor", "Apoyar en el suelo"},
    {"Fit every visible Part in the view (bind a key to it: F frames the active Part on the Classic sculpting keys).", "Encuadra todas las piezas visibles en la vista (asígnale una tecla: con las teclas de escultura clásicas, F encuadra la pieza activa)."},
    {"Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene.", "Encuadra todo el modelo en la vista. Con las teclas de escultura clásicas y varias piezas, F encuadra la pieza activa y F dos veces seguidas encuadra toda la escena."},
    {"Frame double-tap", "Doble pulsación de Encuadrar"},
    {"Frame double-tap %.0f ms", "Doble pulsación de Encuadrar %.0f ms"},
    {"Frame scene", "Encuadrar escena"},
    {"Move the Part so the centre of its bounding box sits at the world origin 0,0,0, as one undo step (with All Parts: every visible Part together, keeping how they sit to each other).", "Mueve la pieza para que el centro de su caja envolvente quede en el origen del mundo 0,0,0, en un solo paso de deshacer (con Todas las piezas: todas las piezas visibles juntas, conservando su posición relativa)."},
    {"Move the Part straight down (or up) until its lowest point rests on the floor, Y = 0, as one undo step (with All Parts: every visible Part together).", "Mueve la pieza hacia abajo (o arriba) hasta que su punto más bajo toque el suelo, Y = 0, en un solo paso de deshacer (con Todas las piezas: todas las piezas visibles juntas)."},
    {"With several Parts, F frames the active Part and F twice within this time frames the whole scene. 0: F always frames the whole scene.", "Con varias piezas, F encuadra la pieza activa y F dos veces dentro de este tiempo encuadra toda la escena. 0: F siempre encuadra toda la escena."},
    {"Take the paint colour from the model under the cursor.", "Toma el color de pintura del modelo bajo el cursor."},
    {"Every shortcut and mouse gesture, generated from the commands themselves.",
     "Cada atajo y gesto del ratón, generados a partir de los propios comandos."},
    {"The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open "
     "the chapter about it.",
     "La guía de usuario de SculptForge: cada herramienta explicada, con búsqueda. Mantén Ctrl sobre un control y "
     "pulsa F1 para abrir su capítulo."},
    {"Your first sculpt (10 min)", "Tu primera escultura (10 min)"},
    {"A step-by-step lesson for complete beginners: a cute owl head from the default sphere, painted and rendered, in "
     "about ten minutes.",
     "Una lección paso a paso para principiantes totales: una cabeza de búho a partir de la esfera inicial, pintada "
     "y renderizada, en unos diez minutos."},
    {"Quick tour", "Recorrido rápido"},
    {"Short slides for sculptors who know another app: where remeshing, dynamic topology, Parts, posing, texturing and rendering are, each with a Show me button.",
     "Diapositivas breves para escultores que conocen otra app: dónde están el remallado, la topología dinámica, Piezas, el posado, el texturizado y el renderizado, cada una con un botón Muéstramelo."},
    {"What changed in this version and the ones before it (opens once by itself after an update).",
     "Qué cambió en esta versión y en las anteriores (se abre sola una vez tras actualizar)."},
    {"Ask the SculptForge website whether a newer version is out. SculptForge also checks by itself once a day "
     "(Preferences > Updates).",
     "Pregunta al sitio web de SculptForge si hay una versión nueva. SculptForge también lo comprueba solo una vez "
     "al día (Preferencias > Actualizaciones)."},
    {"Version, licence and the open-source components SculptForge is built with.",
     "Versión, licencia y los componentes de código abierto con los que está hecho SculptForge."},
    {"SculptForge is free and stays free. A membership adds each release about two weeks early, starting with SculptForge 2027, Member Requests (one request a month, built first and credited to you), a vote on what we build next and your name in the credits: opens sculptforge.app/support.html in your browser. Nothing in the app changes either way.",
     "SculptForge es gratis y seguirá siendo gratis. Una membresía añade cada versión unas dos semanas antes, a partir de SculptForge 2027, Member Requests (una solicitud al mes, implementada primero y acreditada a ti), un voto sobre lo que desarrollaremos a continuación y tu nombre en los créditos: abre sculptforge.app/support.html en tu navegador. Nada en la aplicación cambia en ningún caso."},
    {"The official SculptForge community on Discord: questions, tips and work in progress. Opens the invite in your "
     "browser. Bugs still go to Report a problem (GitHub issues).",
     "La comunidad oficial de SculptForge en Discord: preguntas, consejos y trabajos en curso. Abre la invitación en "
     "tu navegador. Los errores siguen yendo a Informar de un problema (issues de GitHub)."},
    {"The welcome note shown the first time SculptForge starts.",
     "La nota de bienvenida que se muestra la primera vez que se abre SculptForge."},
    {"Open the SculptForge website and user guide in your browser.",
     "Abre el sitio web y la guía de usuario de SculptForge en tu navegador."},
    {"Open the issue tracker in your browser.", "Abre el gestor de incidencias en tu navegador."},
    {"Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where a file can't be "
     "attached or found.",
     "Copia las últimas 60 líneas de sculptforge.log, para pegarlas en un informe de problema cuando no se puede adjuntar o encontrar un archivo."},
    {"Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
     "sculptforge-previous.log beside it is the last session's. Attach both to a problem report.",
     "Abre la carpeta con sculptforge.log: lo que hizo SculptForge y, tras un cierre inesperado, qué falló. "
     "sculptforge-previous.log, al lado, es el de la sesión anterior. Adjunta ambos a un informe de problema."},
    {"While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every frame over 33 ms "
     "with where its time went, strokes, uploads to the GPU, remeshes and other background jobs, the mesh size and "
     "levels, and the GPU and driver. Turn it on, do what is slow, turn it off and attach the file to your report. A "
     "small file on this computer only; off by default and costs nothing when off.",
     "Mientras está activado, sculptforge-trace.log en la carpeta de registros anota lo que hace lento a "
     "SculptForge: cada fotograma de más de 33 ms y en qué se fue su tiempo, trazos, subidas a la GPU, remallados y "
     "otras tareas en segundo plano, el tamaño de la malla y sus niveles, y la GPU y el controlador. Actívalo, haz "
     "lo que va lento, desactívalo y adjunta el archivo a tu informe. Un archivo pequeño solo en este equipo; "
     "desactivado por defecto y sin coste cuando está apagado."},
    {"Submit a request for a fix or a suggestion: opens the bug report and feature request forms in your browser.",
     "Envía una petición de arreglo o una sugerencia: abre en tu navegador los formularios de informe de error y de "
     "petición de función."},
    {"Search every command, brush and setting by name and run it. Commands that need parameters open in the console.",
     "Busca por nombre cualquier comando, pincel o ajuste y ejecútalo. Los comandos que necesitan parámetros se "
     "abren en la consola."},
    {"The script console: every command you run appears as a script line, and you can type commands yourself.",
     "La consola de scripts: cada comando que ejecutas aparece como una línea de script, y puedes escribir comandos "
     "tú mismo."},
    {"Run a text file of script statements, one per line (# starts a comment).",
     "Ejecuta un archivo de texto con sentencias de script, una por línea (# empieza un comentario)."},
    {"Put every command run this session on the clipboard as a script, ready to replay (a macro recorder).",
     "Copia al portapapeles cada comando ejecutado en esta sesión como un script, listo para repetirlo (una "
     "grabadora de macros)."},
    {"Empty the console log (the session script is kept).",
     "Vacía el registro de la consola (el script de la sesión se conserva)."},
    {"Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment after every change.",
     "Escribe ahora las preferencias y los atajos en el disco. No hace falta: se guardan solos un momento después de "
     "cada cambio."},
    {"Save the layout, shortcuts and interface preferences to a file you can share.",
     "Guarda el diseño, los atajos y las preferencias de la interfaz en un archivo que puedes compartir."},
    {"Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the shelves to remove it. (At any time, Customize off too, hold Alt and drag any button, checkbox, slider or choice from a palette onto a shelf.)",
     "Reorganiza los estantes: Ctrl+Alt+arrastra cualquier botón a un estante para añadirlo o moverlo, o fuera de los estantes para quitarlo. (En cualquier momento, también con Personalizar desactivado, mantén Alt y arrastra cualquier botón, casilla, deslizador u opción de una paleta a un estante.)"},
    {"The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a tool). Off hides them "
     "all; each also has its own Don't show again.",
     "Las notas breves que SculptForge muestra sobre la vista 3D (un modo activado, el siguiente paso de una "
     "herramienta). Apagado las oculta todas; cada una tiene también su propio No volver a mostrar."},
    {"Hover and focus highlights change colour only: no easing, and tiles don't lift or grow.",
     "Los resaltados al pasar y al enfocar solo cambian de color: sin transiciones, y los mosaicos no se elevan ni "
     "crecen."},
    {"Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every palette A to Z.",
     "Desactivado: Archivo y Editar van primero en la barra de paletas y Ayuda al final, el resto de la A a la Z. "
     "Activado: todas las paletas de la A a la Z."},
    {"Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS and Wayland: the "
     "display's scaling; X11: the desktop's font DPI). Untick, or move the slider, to choose a size.",
     "Seguir la pantalla en la que está la ventana (Windows: Configuración > Pantalla > Escala, por monitor; macOS y "
     "Wayland: el escalado de la pantalla; X11: el DPI de fuente del escritorio). Desmarque, o mueva el control "
     "deslizante, para elegir un tamaño."},
    {"Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to type a value). "
     "Below 100% the buttons keep a little more room around their text, so they stay easy to hit. The size is "
     "remembered for the monitor the window is on, so a laptop screen and a 4K monitor can each have their own.",
     "Tamaño del texto y los controles, del 70% al 300%, aplicado al soltar el control deslizante (haga doble clic "
     "para escribir un valor). Por debajo del 100%, los botones conservan un poco más de espacio alrededor de su "
     "texto, para que sigan siendo fáciles de pulsar. El tamaño se recuerda para el monitor en el que está la "
     "ventana, así que la pantalla de un portátil y un monitor 4K pueden tener cada uno el suyo."},
    {"Aa Bb 123", "Aa Bb 123"},
    {"Free: dragging turns the model about the screen's axes and can roll it over the top; press Shift while rotating "
     "to snap to the nearest front, side, top or bottom view. Turntable: the model stays upright and turns about its "
     "vertical axis, as in Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "Libre: arrastrar gira el modelo sobre los ejes de la pantalla y puede darle la vuelta por arriba; pulsa Mayús "
     "mientras giras para ajustar a la vista frontal, lateral, superior o inferior más cercana. Plataforma "
     "giratoria: el modelo se queda derecho y gira sobre su eje vertical, como en Blender o Maya."
     " Eje X, eje Z: gira solo sobre ese eje del mundo (Vista > Bloqueo de órbita)."},
    {"Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge fills the screen. "
     "Automatic asks the system (macOS) or recognises a notched MacBook display (Linux).",
     "Mantiene la interfaz por debajo de la muesca de la cámara de los MacBook (y otros portátiles) cuando "
     "SculptForge ocupa toda la pantalla. Automático pregunta al sistema (macOS) o reconoce una pantalla de MacBook "
     "con muesca (Linux)."},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default.",
     "Haz clic y pulsa la tecla nueva. Esc cancela, Retroceso borra. Naranja: cambiado respecto al de fábrica."},
    {"Undo every shortcut change.", "Deshace todos los cambios de atajos."},
    {"Open Library on the Project tab when SculptForge starts.",
     "Abre la Biblioteca en la pestaña Proyecto al iniciar SculptForge."},
    {"How many rows of thumbnails the Library strip shows.",
     "Cuántas filas de miniaturas muestra la tira de la Biblioteca."},
    {"Library opens along the top edge of the canvas.", "La Biblioteca se abre en el borde superior del lienzo."},
    {"Library opens above the bottom shelf.", "La Biblioteca se abre encima del estante inferior."},
    {"Where your projects, tools, brushes, alphas, images, splats and Snapshots live. Library shows it as User.",
     "Dónde viven tus proyectos, herramientas, pinceles, alphas, imágenes, splats e Instantáneas. La Biblioteca lo "
     "muestra como Usuario."},
    {"Colours", "Colores"},
    {"Forge Terminal's colour scheme, from well-known open-source terminal themes.",
     "El esquema de colores de Forge Terminal, de temas de terminal de código abierto conocidos."},
    {"Uses your Omarchy theme's colours when Omarchy is installed (read from its theme folder; SculptForge never "
     "changes it). After switching themes, toggle this to pick up the new colours.",
     "Usa los colores de tu tema de Omarchy cuando Omarchy está instalado (los lee de su carpeta de temas; "
     "SculptForge nunca lo cambia). Tras cambiar de tema, alterna esto para tomar los colores nuevos."},
    {"Faint scanlines and a glow around the focused panel, on the interface only (never on the 3D view). Off by "
     "default.",
     "Líneas de barrido tenues y un brillo alrededor del panel enfocado, solo en la interfaz (nunca en la vista 3D). "
     "Desactivado por defecto."},
    {"The borders around the panels in Forge Terminal, Phosphor and Blueprint. Subtle (the default): faint, and "
     "nothing lights up under the pointer. Off: no borders, the gaps alone separate the panels. On: clear borders, "
     "the panel under the pointer a faint step lighter.",
     "Los bordes de los paneles en Forge Terminal, Phosphor y Blueprint. Sutil (por defecto): tenues, y nada se "
     "ilumina bajo el puntero. Desactivado: sin bordes, solo los huecos separan los paneles. Activado: bordes "
     "claros, el panel bajo el puntero un poco más claro."},
    {"How strong the panel borders are (0-100%), on top of Outlines: 100% draws them as Subtle or On does, lower "
     "fades them into the panels (#98). Ctrl+click to type.",
     "La fuerza de los bordes de los paneles (0-100%), sobre Contornos: 100% los dibuja como Sutil o Activado, menos "
     "los funde con los paneles (#98). Ctrl+clic para escribir."},
    {"SculptForge layout", "Diseño de SculptForge"},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf. "
     "Every palette is a section of one menu, and F3 finds them all.",
     "Menús por tarea (Archivo, Editar, Esculpir, Pintar, Malla, Vista, Render, Ayuda), una barra de estado y un "
     "estante de herramientas de una fila. Cada paleta es una sección de un menú, y F3 las encuentra todas."},
    {"Classic layout", "Diseño clásico"},
    {"The alphabetical palette bar and the two-row top shelf.",
     "La barra de paletas alfabética y el estante superior de dos filas."},
