    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"UV Editor", "Editor UV"},
    {"Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands "
     "(here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay "
     "islands into trim sheet strips. Stretch and texel density show live on the model while you edit.",
     "Abre el Editor UV: la distribución UV de la Pieza en 2D sobre los mosaicos UDIM. Selecciona vértices, aristas, "
     "caras o islas (aquí o en el modelo), muévelos, rótalos y escálalos, marca costuras, desenvuelve, empaqueta, "
     "fija la densidad de téxeles y coloca islas en franjas de trim sheet. El estiramiento y la densidad de téxeles "
     "se ven en vivo en el modelo mientras editas."},
    {"Select UV vertices, edges, faces or whole islands (1-4 while the pointer is over the UV view). The selection "
     "converts when you switch.",
     "Selecciona vértices, aristas, caras o islas UV enteras (1-4 con el puntero sobre la vista UV). La selección se "
     "convierte al cambiar."},
    {"Unwrap", "Desenvolver"},
    {"Unwrap with the chosen method: the selected faces (fitted where they were), or the whole Part (packed). Least "
     "Stretch keeps angles and lengths along the marked seams; Conformal keeps angles; By Face Groups cuts along the "
     "face group borders too; Planar projects each piece; Unfold flattens the current islands again in place, "
     "keeping pins; Auto Seams finds its own. Closed pieces get cut automatically. Runs in the background (Cancel "
     "under the view stops it).",
     "Desenvuelve con el método elegido: las caras seleccionadas (ajustadas donde estaban), o toda la Pieza "
     "(empaquetada). Least Stretch conserva ángulos y longitudes a lo largo de las costuras marcadas; Conformal "
     "conserva ángulos; By Face Groups corta también por los bordes de grupos de caras; Planar proyecta cada pieza; "
     "Unfold vuelve a aplanar las islas actuales en su sitio, respetando los anclajes; Auto Seams busca sus propias "
     "costuras. Las piezas cerradas se cortan automáticamente. Se ejecuta en segundo plano (Cancelar, bajo la vista, lo detiene)."},
    {"Pack", "Empaquetar"},
    {"Pack the selected islands (or all) as large as they fit into the 0-1 tile, or across the Columns x Rows grid of "
     "UDIM tiles: turned to their smallest box, scaled to one texel density, with the margin between them. "
     "Runs in the background (Cancel under the view stops it).",
     "Empaqueta las islas seleccionadas (o todas) lo más grandes que quepan en el mosaico 0-1, o en la rejilla "
     "Columnas x Filas de mosaicos UDIM: giradas a su caja más pequeña, escaladas a una densidad de téxeles, con el "
     "margen entre ellas. Se ejecuta en segundo plano (Cancelar, bajo la vista, lo detiene)."},
    {"Packing...", "Empaquetando..."},
    {"Packing: %d%%", "Empaquetando: %d%%"},
    {"Unwrapping...", "Desenvolviendo..."},
    {"Unwrapping: %d%%", "Desenvolviendo: %d%%"},
    {"Stop the Unwrap or Pack that is running; the UVs stay as they are.", "Detiene el Desenvolver o Empaquetar en curso; las UV se quedan como están."},
    {"Mark Seam", "Marcar costura"},
    {"Mark the selected edges (or the border of the selected faces) as seams: Unwrap cuts there.",
     "Marca como costuras las aristas seleccionadas (o el borde de las caras seleccionadas): Desenvolver corta ahí."},
    {"Clear Seam", "Quitar costura"},
    {"Clear the seams on the selected edges (or the border of the selected faces).",
     "Quita las costuras de las aristas seleccionadas (o del borde de las caras seleccionadas)."},
    {"Mark every face group border as a seam.", "Marca como costura cada borde de grupo de caras."},
    {"Island Borders", "Bordes de islas"},
    {"Mark every current UV island border as a seam (keeps an imported layout's cuts for Unwrap).",
     "Marca como costura cada borde de isla UV actual (conserva los cortes de una distribución importada para "
     "Desenvolver)."},
    {"Sharp Edges", "Aristas duras"},
    {"Mark every edge sharper than the angle as a seam (hard-surface models).",
     "Marca como costura cada arista más aguda que el ángulo (modelos hard-surface)."},
    {"Clear All", "Quitar todas"},
    {"Clear every marked seam.", "Quita todas las costuras marcadas."},
    {"Seam Tool", "Costuras"},
    {"Draw seams on the model: drag along the edges you want cut (each stretch follows the shortest edge path); "
     "Alt+drag clears them. Seams show in red on the model while the UV Editor is open.",
     "Dibuja costuras en el modelo: arrastra por las aristas que quieres cortar (cada tramo sigue el camino de "
     "aristas más corto); Alt+arrastrar las quita. Las costuras se ven en rojo en el modelo mientras el Editor UV "
     "está abierto."},
    {"Select in 3D", "Elegir en 3D"},
    {"Select on the model: click or drag over it to select faces, islands, vertices or edges (the UV Editor's mode); "
     "Alt removes. The selection shows in both views.",
     "Selecciona en el modelo: haz clic o arrastra sobre él para seleccionar caras, islas, vértices o aristas (el "
     "modo del Editor UV); Alt quita. La selección se ve en las dos vistas."},
    {"Pin", "Anclar"},
    {"Pin the selected UVs: Unfold and Unwrap keep them where they are (P over the UV view).",
     "Ancla las UV seleccionadas: Unfold y Desenvolver las dejan donde están (P sobre la vista UV)."},
    {"Unpin", "Desanclar"},
    {"Unpin the selected UVs (Alt+P over the UV view).", "Desancla las UV seleccionadas (Alt+P sobre la vista UV)."},
    {"Weld", "Soldar"},
    {"Weld the selected vertices: where they meet across a seam they become one UV each (the seam goes). W over the "
     "UV view.",
     "Suelda los vértices seleccionados: donde se encuentran a través de una costura pasan a ser una sola UV cada "
     "uno (la costura desaparece). W sobre la vista UV."},
    {"Split", "Separar"},
    {"Split the selection off: the selected edges, or the border of the selected faces, become seams so the faces "
     "move on their own (Y over the UV view).",
     "Separa la selección: las aristas seleccionadas, o el borde de las caras seleccionadas, pasan a ser costuras "
     "para que las caras se muevan por su cuenta (Y sobre la vista UV)."},
    {"Straighten", "Enderezar"},
    {"Line the selected vertices up on one horizontal or vertical line (an edge loop, a border).",
     "Alinea los vértices seleccionados en una línea horizontal o vertical (un bucle de aristas, un borde)."},
    {"Flip U", "Voltear U"},
    {"Mirror the selected islands (or all) left to right.",
     "Refleja las islas seleccionadas (o todas) de izquierda a derecha."},
    {"Flip V", "Voltear V"},
    {"Mirror the selected islands (or all) top to bottom.",
     "Refleja las islas seleccionadas (o todas) de arriba abajo."},
    {"Rotate 90", "Rotar 90"},
    {"Turn the selection (or everything) a quarter turn counter-clockwise.",
     "Gira la selección (o todo) un cuarto de vuelta en sentido antihorario."},
    {"Set", "Fijar"},
    {"Scale the selected islands (or all) to the target texel density.",
     "Escala las islas seleccionadas (o todas) a la densidad de téxeles objetivo."},
    {"Match", "Igualar"},
    {"Give the selected islands (or all) one texel density: their mean, so their sizes match on the surface.",
     "Da a las islas seleccionadas (o a todas) una sola densidad de téxeles: su media, para que sus tamaños "
     "coincidan en la superficie."},
    {"Pick", "Tomar"},
    {"Take the target texel density from the selected islands (or the whole Part).",
     "Toma la densidad de téxeles objetivo de las islas seleccionadas (o de toda la Pieza)."},
    {"Pack at Density", "Empaquetar a densidad"},
    {"Pack at exactly the target texel density, using as many UDIM tiles as it takes (1001, 1002, ..., Columns wide, "
     "then the next row up): every island keeps the same texels per unit across the tiles.",
     "Empaqueta exactamente a la densidad de téxeles objetivo, usando tantos mosaicos UDIM como haga falta (1001, "
     "1002, ..., Columnas de ancho, luego la fila siguiente hacia arriba): cada isla conserva los mismos téxeles por "
     "unidad en todos los mosaicos."},
    {"Assign to Strip", "Asignar a franja"},
    {"Lay the selected islands into the chosen trim sheet strip: turned lengthwise, scaled to the strip's height and "
     "lined up along u. The texture stays put, so the islands pick up the strip's look.",
     "Coloca las islas seleccionadas en la franja de trim sheet elegida: giradas a lo largo, escaladas a la altura "
     "de la franja y alineadas a lo largo de u. La textura no se mueve, así que las islas toman el aspecto de la "
     "franja."},
    {"Fit the selection (or the whole layout) in the UV view (F over it).",
     "Encuadra la selección (o toda la distribución) en la vista UV (F sobre ella)."},
    {"What the faces show, here and on the model: Islands (a colour each), Stretch (green: true to the surface; "
     "yellow to red: stretched or squashed; magenta: folded over), Density (texel density; blue: fewer texels than "
     "the mean, red: more) or Plain.",
     "Qué muestran las caras, aquí y en el modelo: Islas (un color cada una), Estiramiento (verde: fiel a la "
     "superficie; de amarillo a rojo: estirado o aplastado; magenta: doblado), Densidad (densidad de téxeles; azul: "
     "menos téxeles que la media, rojo: más) o Simple."},
    {"Behind the layout: nothing, a checker, or the painted texture (tile 1001).",
     "Detrás de la distribución: nada, un damero o la textura pintada (mosaico 1001)."},
    {"Colours on the model", "Colores en el modelo"},
    {"Show the same colours on the model (islands, stretch, density and the selection), live while you edit.",
     "Muestra los mismos colores en el modelo (islas, estiramiento, densidad y la selección), en vivo mientras "
     "editas."},
    {"Checker", "Damero"},
    {"Checker on the model", "Damero en el modelo"},
    {"A checker on the model's UVs (tinted per UDIM tile): squares that stay square mean no stretch.",
     "Un damero sobre las UV del modelo (teñido por mosaico UDIM): los cuadrados que siguen cuadrados indican que no "
     "hay estiramiento."},
    {"Click to select (Shift adds, Ctrl removes), drag a box; drag the box handles to move, scale (corners) or rotate "
     "(the knob). Keys over the view: 1-4 modes, A all, Alt+A none, Ctrl+I invert, G / R / S move, rotate, scale (X "
     "/ Y lock an axis, Ctrl snaps), F frame, P / Alt+P pin, W weld, Y split. Wheel zooms, right or middle drag pans.",
     "Clic para seleccionar (Mayús añade, Ctrl quita), arrastra una caja; arrastra los tiradores de la caja para "
     "mover, escalar (esquinas) o rotar (el mando). Teclas sobre la vista: 1-4 modos, A todo, Alt+A nada, Ctrl+I "
     "invertir, G / R / S mover, rotar, escalar (X / Y bloquean un eje, Ctrl ajusta), F encuadrar, P / Alt+P fijar, "
     "W soldar, Y separar. La rueda acerca, arrastrar con el derecho o el medio desplaza."},
    {"Least Stretch: angles and lengths, along the marked seams (the default). Conformal (LSCM): angles only. By Face "
     "Groups: also cuts along the face group borders. Planar: each piece projected flat. Unfold Islands: the current "
     "islands flattened again where they are, keeping pins. Auto Seams: finds its own seams.",
     "Least Stretch: ángulos y longitudes, a lo largo de las costuras marcadas (por defecto). Conformal (LSCM): solo "
     "ángulos. By Face Groups: corta también por los bordes de grupos de caras. Planar: cada pieza proyectada plana. "
     "Unfold Islands: las islas actuales aplanadas de nuevo donde están, respetando los anclajes. Auto Seams: busca "
     "sus propias costuras."},
    {"Refine %.0f", "Refinar %.0f"},
    {"Refine", "Refinar"},
    {"Least-stretch steps after the conformal start: more keeps lengths better (0 = conformal).",
     "Pasos de mínimo estiramiento tras el inicio conformal: más conserva mejor las longitudes (0 = conformal)."},
    {"%.0f deg", "%.0f grados"},
    {"Sharp angle", "Ángulo agudo"},
    {"Sharp Edges marks the edges whose faces meet at more than this angle.",
     "Aristas duras marca las aristas cuyas caras se juntan a más de este ángulo."},
    {"Margin %.0f px", "Margen %.0f px"},
    {"Margin", "Margen"},
    {"Texels kept free between islands (half of it at the tile borders), at the texture's size.",
     "Téxeles libres entre islas (la mitad en los bordes del mosaico), al tamaño de la textura."},
    {"Columns %.0f", "Columnas %.0f"},
    {"Columns", "Columnas"},
    {"UDIM tiles across (along u, 1001 onwards; ten make a full UDIM row). Packing fills Columns x Rows tiles and "
     "never goes wider, also when it packs at a fixed texel density.",
     "Mosaicos UDIM a lo ancho (en u, desde 1001; diez forman una fila UDIM completa). Empaquetar llena Columnas x "
     "Filas mosaicos y nunca se hace más ancho, también al empaquetar a una densidad de téxeles fija."},
    {"UDIM rows up (along v: 1011 sits above 1001). 10 Columns x 2 Rows fills 1001-1020; more tiles, more texels per "
     "island.",
     "Filas UDIM hacia arriba (en v: 1011 queda sobre 1001). 10 Columnas x 2 Filas llena 1001-1020; más mosaicos, "
     "más téxeles por isla."},
    {"Turn islands to their smallest box and allow quarter turns, so more fit.",
     "Gira las islas a su caja más pequeña y permite cuartos de vuelta, para que quepan más."},
    {"Equal density", "Densidad igual"},
    {"Scale the islands to one texel density before packing (off: they keep their sizes relative to each other).",
     "Escala las islas a una sola densidad de téxeles antes de empaquetar (desactivado: conservan sus tamaños "
     "relativos)."},
    {"The texture size densities and margins are measured at (the Part's texture's when it has one).",
     "El tamaño de textura con el que se miden densidades y márgenes (el de la textura de la Pieza cuando tiene una)."},
    {"Target density", "Densidad objetivo"},
    {"Texels per unit of surface length that Set and Pack at Density give the islands.",
     "Téxeles por unidad de longitud de superficie que dan a las islas Fijar y Empaquetar a densidad."},
    {"Strips", "Franjas"},
    {"The sheet's horizontal strips: a count (4 equal strips), heights from the top (0.5,0.25,0.25), or v ranges "
     "(0-0.5;0.5-1). They show over tile 1001.",
     "Las franjas horizontales de la hoja: un número (4 franjas iguales), alturas desde arriba (0.5,0.25,0.25) o "
     "rangos de v (0-0.5;0.5-1). Se ven sobre el mosaico 1001."},
    {"Fit width", "Ajustar al ancho"},
    {"Squeeze or stretch the row to fill u 0-1 exactly; off keeps the islands' proportions (trims repeat in u).",
     "Comprime o estira la fila para llenar u 0-1 exactamente; desactivado conserva las proporciones de las islas "
     "(los remates se repiten en u)."},
    {"Checker %.0f per tile", "Damero %.0f por mosaico"},
    {"Paint stays on the model", "La pintura se queda en el modelo"},
    {"When the Part has a painted texture, every UV edit moves the paint with it (re-projected onto the new layout in "
     "the same undo step), so the model looks the same. Off: the texture stays put and the model shows the UVs' new "
     "place on it (what trim sheets want).",
     "Cuando la Pieza tiene una textura pintada, cada edición de UV mueve la pintura con ella (reproyectada sobre la "
     "distribución nueva en el mismo paso de deshacer), así el modelo se ve igual. Desactivado: la textura no se "
     "mueve y el modelo muestra el nuevo sitio de las UV sobre ella (lo que quieren los trim sheets)."},
