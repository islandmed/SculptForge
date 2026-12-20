    // --- PanelVdm.cpp (tools/i18n/coverage.py) ---
    {"Load a vector displacement map for the VDM brush: a 32- or 16-bit OpenEXR from Blender's VDM Brush Baker (or "
     "any EXR whose RGB are X right, Y up, Z out of the surface, in brush radii) or a .sfvdm. It is kept in your "
     "brush library. You can also drop an .exr on the window.",
     "Carga un mapa de desplazamiento vectorial para el pincel VDM: un OpenEXR de 32 o 16 bits de VDM Brush Baker de "
     "Blender (o cualquier EXR cuyo RGB sea X a la derecha, Y arriba, Z hacia fuera de la superficie, en radios de "
     "pincel) o un .sfvdm. Se guarda en tu biblioteca de pinceles. También puedes soltar un .exr en la ventana."},
    {"Add a flat VDM plane to sculpt a new brush on: seen from the top, its border masked so it stays put; the other "
     "Parts are hidden. Sculpt anything (overhangs welcome), then Create VDM.",
     "Añade un plano VDM plano sobre el que esculpir un pincel nuevo: visto desde arriba, con su borde enmascarado "
     "para que no se mueva; las demás Piezas se ocultan. Esculpe lo que quieras (los voladizos son bienvenidos) y "
     "luego Crear VDM."},
    {"Turn the sculpted VDM plane into a vector displacement brush: how far every point moved from the flat grid "
     "becomes the map, saved in your brush library and picked as the VDM brush's map Needs the VDM plane (its UVs "
     "record where each point started).",
     "Convierte el plano VDM esculpido en un pincel de desplazamiento vectorial: lo que se movió cada punto respecto "
     "a la rejilla plana pasa a ser el mapa, guardado en tu biblioteca de pinceles y elegido como mapa del pincel "
     "VDM. Necesita el plano VDM (sus UV registran dónde empezó cada punto)."},
    {"Save the VDM brush's map as a 32-bit float OpenEXR, for Blender: add it as the texture of a Draw brush with "
     "Area Plane mapping and Vector Displacement on (Help > User Guide > Sculpting > Vector displacement brushes).",
     "Guarda el mapa del pincel VDM como OpenEXR float de 32 bits, para Blender: añádelo como textura de un pincel "
     "Draw con mapeo Area Plane y Vector Displacement activado (Ayuda > Guía del usuario > Sculpting > Vector "
     "displacement brushes)."},
    {"For maps that store the surface normal in G instead of B (Y-up apps). Blender's maps and ours need nothing; "
     "maps from other apps depend on how they were exported, so try this if a stamp comes out lying on its side.",
     "Para mapas que guardan la normal de la superficie en G en vez de B (apps con Y arriba). Los mapas de Blender y "
     "los nuestros no necesitan nada; los de otras apps dependen de cómo se exportaron, así que prueba esto si un "
     "sello sale tumbado de lado."},
    {"Mirror the map's sideways (R) channel when loading: for a stamp that comes out mirrored.",
     "Refleja el canal lateral (R) del mapa al cargarlo: para un sello que sale reflejado."},
    {"Mirror the map's up (G) channel when loading: for a stamp that leans the wrong way.",
     "Refleja el canal hacia arriba (G) del mapa al cargarlo: para un sello que se inclina hacia el lado equivocado."},
    {"Negate the map's height (B) when loading: for a map that digs in where it should rise.",
     "Niega la altura (B) del mapa al cargarlo: para un mapa que se hunde donde debería subir."},
    {"Multiply a loaded map's vectors: for maps saved in other units than the brush radius (1 = as stored).",
     "Multiplica los vectores de un mapa cargado: para mapas guardados en unidades distintas del radio del pincel (1 "
     "= tal cual)."},
    {"Quads per side of a new VDM plane. 256 is a good start; divide it (Ctrl+D) for finer detail.",
     "Quads por lado de un plano VDM nuevo. 256 es un buen comienzo; divídelo (Ctrl+D) para más detalle."},
    {"What Create VDM calls the new map (a map of the same name is replaced).",
     "Cómo llama Crear VDM al mapa nuevo (un mapa con el mismo nombre se reemplaza)."},
    {"Pixels a side of the map Create VDM makes. 256 holds most shapes; 512 for fine detail (Blender suggests 512 or "
     "less).",
     "Píxeles por lado del mapa que hace Crear VDM. 256 basta para la mayoría de formas; 512 para detalle fino "
     "(Blender sugiere 512 o menos)."},
