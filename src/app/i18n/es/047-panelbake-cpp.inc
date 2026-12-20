    // --- PanelBake.cpp (tools/i18n/coverage.py) ---
    {"Bake the chosen maps from the source Part(s), or this Part's own top subdivision or micro level, onto its UVs, "
     "in the background. Maps are saved as PNGs (displacement also as a 32-bit EXR, position as a 16-bit PNG) in the "
     "output folder, one set per UDIM tile when the UVs use them, and the normal map shows on the model.",
     "Hornea los mapas elegidos desde la(s) Pieza(s) de origen, o desde la subdivisión más alta o el nivel micro de "
     "esta Pieza, sobre sus UV, en segundo plano. Los mapas se guardan como PNG (el desplazamiento también como EXR "
     "de 32 bits, la posición como PNG de 16 bits) en la carpeta de salida, un juego por mosaico UDIM cuando las UV "
     "los usan, y el mapa de normales se ve en el modelo."},
    {"Stop the bake that is running. Nothing is written.", "Detiene el horneado en curso. No se escribe nada."},
    {"Show the baked tangent-space normal map on the low-poly in the viewport (decoded with the same MikkTSpace "
     "tangents a game engine uses), to check it against the high-poly. Turn it off to see the bare low-poly.",
     "Muestra en la vista el mapa de normales en espacio tangente horneado sobre el low-poly (decodificado con las "
     "mismas tangentes MikkTSpace que usa un motor de juego), para compararlo con el high-poly. Desactívalo para ver "
     "el low-poly sin más."},
    {"Open the folder the last bake wrote its maps to.",
     "Abre la carpeta donde el último horneado escribió sus mapas."},
    {"Choose the folder baked maps are written to. Empty: beside your last export, else the project's folder, else "
     "Bakes in your library folder.",
     "Elige la carpeta donde se escriben los mapas horneados. Vacío: junto a tu última exportación, si no la carpeta "
     "del proyecto, si no Bakes en la carpeta de tu biblioteca."},
    {"Maps are baked onto the active Part's UVs: make the low-poly active (it needs UVs from import or from Auto UV "
     "in Tool > Texture Image), and keep the high-poly Part(s) visible.",
     "Los mapas se hornean sobre las UV de la Pieza activa: activa el low-poly (necesita UV de la importación o de "
     "UV automáticas en Herramienta > Imagen de textura) y deja visibles las Piezas high-poly."},
    {"The high-poly to bake from: one Part, or every visible Part except the active one (the low-poly), or this "
     "Part's own top subdivision level baked onto its lowest level, or its micro level baked onto its base. Hidden "
     "faces of the source are ignored. UVs outside 0..1 bake as UDIM tiles (name.1001.png, ...).",
     "El high-poly del que hornear: una Pieza, o todas las Piezas visibles excepto la activa (el low-poly), o la "
     "subdivisión más alta de esta Pieza horneada en su nivel más bajo, o su nivel micro horneado en su base. Las "
     "caras ocultas del origen se ignoran. Las UV fuera de 0..1 se hornean como mosaicos UDIM (nombre.1001.png, ...)."},
    {"Width and height of the maps: 1K, 2K (the default), 4K or 8K. Bake time and memory grow with the area (an 8K "
     "bake holds about 200 MB per map while it runs).",
     "Ancho y alto de los mapas: 1K, 2K (por defecto), 4K u 8K. El tiempo y la memoria del horneado crecen con el "
     "área (un horneado 8K ocupa unos 200 MB por mapa mientras dura)."},
    {"AA %.0fx", "AA %.0fx"},
    {"Supersampling: n x n rays per texel, averaged. 1 is fastest; 2 (the default) gives clean edges; 4 costs 16 rays "
     "per texel.",
     "Supermuestreo: n x n rayos por téxel, promediados. 1 es lo más rápido; 2 (por defecto) da bordes limpios; 4 "
     "cuesta 16 rayos por téxel."},
    {"Measure how far the high-poly lies in front of and behind the low-poly before baking, and cast rays just that "
     "far. Turn it off to set Front and Rear yourself (e.g. when rays hit a nearby part).",
     "Mide cuánto queda el high-poly por delante y por detrás del low-poly antes de hornear, y lanza los rayos justo "
     "esa distancia. Desactívalo para fijar Frente y Atrás tú mismo (p. ej. cuando los rayos tocan una parte "
     "cercana)."},
    {"How far in front of the low-poly rays start, as a percentage of the model's size (its bounding-box diagonal). "
     "Raise it when details that stick out come out flat or missing.",
     "Cuánto por delante del low-poly empiezan los rayos, como porcentaje del tamaño del modelo (la diagonal de su "
     "caja envolvente). Súbelo cuando los detalles que sobresalen salen planos o faltan."},
    {"How far behind the low-poly rays look, as a percentage of the model's size. Raise it when carved detail is "
     "missing; lower it when rays reach the far side of thin parts.",
     "Cuánto por detrás del low-poly miran los rayos, como porcentaje del tamaño del modelo. Súbelo cuando falta "
     "detalle tallado; bájalo cuando los rayos llegan al otro lado de partes finas."},
    {"Texels filled around each UV island with the island's edge colours, so seams don't show once the maps are "
     "mipmapped in an engine. 8 is plenty for 2K; use more for 4K and 8K.",
     "Téxeles rellenados alrededor de cada isla UV con los colores de su borde, para que las costuras no se vean "
     "cuando un motor hace mipmaps de los mapas. 8 basta para 2K; usa más para 4K y 8K."},
    {"OpenGL (green up) suits Blender, Unity, Godot and Substance. DirectX (green down) is Unreal's native "
     "convention; Send to Unreal flips an OpenGL map on import, so either works there.",
     "OpenGL (verde arriba) va bien con Blender, Unity, Godot y Substance. DirectX (verde abajo) es la convención "
     "nativa de Unreal; Enviar a Unreal voltea un mapa OpenGL al importarlo, así que ahí sirven los dos."},
    {"Rays per texel for ambient occlusion: more is smoother and slower.",
     "Rayos por téxel para la oclusión ambiental: más es más suave y más lento."},
    {"How far away geometry still occludes, as a percentage of the model's size. Short: only creases darken. Long: "
     "whole cavities and the insides of shapes darken too.",
     "Hasta qué distancia la geometría sigue ocluyendo, como porcentaje del tamaño del modelo. Corta: solo se "
     "oscurecen los pliegues. Larga: también se oscurecen cavidades enteras y el interior de las formas."},
    {"Where the maps are written, as <Part>_normal.png, _ao.png, _displacement.png (+ .exr) and so on. Empty: beside "
     "your last export, else the project's folder, else Bakes in your library folder.",
     "Dónde se escriben los mapas, como <Part>_normal.png, _ao.png, _displacement.png (+ .exr), etc. Vacío: junto a "
     "tu última exportación, si no la carpeta del proyecto, si no Bakes en la carpeta de tu biblioteca."},
    {"Also write the displacement as a 32-bit float OpenEXR in world units (for renderers that take real distances). "
     "The 16-bit PNG is always written.",
     "Escribe también el desplazamiento como OpenEXR float de 32 bits en unidades del mundo (para renderizadores que "
     "usan distancias reales). El PNG de 16 bits se escribe siempre."},
    {"Baking on every core in the background; you can keep working.",
     "Horneando con todos los núcleos en segundo plano; puedes seguir trabajando."},
