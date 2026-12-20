    // --- PanelFace.cpp (tools/i18n/coverage.py) ---
    {"Give the active Part (a humanoid head, looking down +Z in the front view) the 52 Apple ARKit blend shapes as "
     "sculpt layers: eyeBlinkLeft, jawOpen, mouthSmileRight and the rest, fitted to this head's proportions. Then "
     "fix any of them by sculpting into its layer (Tool > Layers), test them with the presets below, export them as "
     "morph targets (GLB, USD, FBX, Blender) or drive them live from your phone. The landmarks you placed (at least "
     "3) guide the fit; otherwise it finds the face by itself. Eyes, teeth and tongue Parts (by name) and Parts on "
     "the face get the shapes they need. Running it again replaces the 52 layers (undo brings back the old ones and "
     "the fixes sculpted into them).",
     "Da a la Pieza activa (una cabeza humanoide, mirando hacia +Z en la vista frontal) las 52 formas de mezcla de "
     "Apple ARKit como capas de escultura: eyeBlinkLeft, jawOpen, mouthSmileRight y el resto, ajustadas a las "
     "proporciones de esta cabeza. Luego corrige cualquiera esculpiendo en su capa (Herramienta > Capas), pruébalas "
     "con los ajustes de abajo, expórtalas como morph targets (GLB, USD, FBX, Blender) o contrólalas en vivo desde "
     "tu teléfono. Los puntos de referencia que pusiste (al menos 3) guían el ajuste; si no, encuentra la cara por "
     "sí solo. Las Piezas de ojos, dientes y lengua (por nombre) y las Piezas sobre la cara reciben las formas que "
     "necesitan. Ejecutarlo otra vez reemplaza las 52 capas (deshacer recupera las anteriores y las correcciones "
     "esculpidas en ellas)."},
    {"Guide the fit for heads it gets wrong (stylised proportions, a turned head, a bust with big shoulders): click "
     "the eye corners, the nose tip, the mouth corners and the chin on the sculpt, in the order the canvas asks. "
     "Right and left are the character's own (its right eye is on your left in the front view). Click a dot again "
     "later to move it. 3 are enough to start; all 8 fit best. Auto places them all for you to check.",
     "Guía el ajuste en cabezas que salen mal (proporciones estilizadas, una cabeza girada, un busto con hombros "
     "grandes): haz clic en las comisuras de los ojos, la punta de la nariz, las comisuras de la boca y la barbilla "
     "sobre la escultura, en el orden que pide el lienzo. Derecha e izquierda son las del personaje (su ojo derecho "
     "está a tu izquierda en la vista frontal). Haz clic otra vez en un punto para moverlo. Con 3 basta para "
     "empezar; los 8 ajustan mejor. Auto los coloca todos para que los revises."},
    {"Find the landmarks automatically (the same fit Generate makes without landmarks) and show them, so you can "
     "check where the eye and mouth corners landed and move any that are off before generating.",
     "Busca los puntos de referencia automáticamente (el mismo ajuste que hace Generar sin puntos) y los muestra, "
     "para que compruebes dónde cayeron las comisuras de ojos y boca y muevas las que estén mal antes de generar."},
    {"Remove the landmarks: Generate then finds the face by itself.",
     "Quita los puntos de referencia: Generar encontrará entonces la cara por sí solo."},
    {"Play a recorded face take on the facial shapes: the JSON frames the phone link records ({\"type\":\"face\", "
     "\"t\":ms, \"weights\":{...}} as an array, {\"frames\":[...]} or JSON Lines).",
     "Reproduce una toma facial grabada en las formas faciales: los fotogramas JSON que graba el enlace del teléfono "
     "({\"type\":\"face\", \"t\":ms, \"weights\":{...}} como array, {\"frames\":[...]} o JSON Lines)."},
    {"Play or pause the loaded take (it loops while Loop is on).",
     "Reproduce o pausa la toma cargada (se repite mientras Bucle está activado)."},
    {"Bake the loaded take into keyframes at 30 fps: Export GLB writes them as a glTF animation of the morph target "
     "weights, Export USD as time samples (Blender, Maya, Unreal, Omniverse play them). Saved with the project.",
     "Hornea la toma cargada en fotogramas clave a 30 fps: Exportar GLB los escribe como animación glTF de los pesos "
     "de los morph targets, Exportar USD como muestras de tiempo (Blender, Maya, Unreal y Omniverse los reproducen). "
     "Se guarda con el proyecto."},
    {"Remove the baked take, so exports are a still pose again.",
     "Quita la toma horneada, para que las exportaciones vuelvan a ser una pose fija."},
    {"Auto: Left and Right shapes are made exact mirror images when the sculpt is symmetric about X = 0. On: always "
     "(asymmetric spots take the average). Off: each side as fitted.",
     "Auto: las formas Left y Right se hacen reflejos exactos cuando la escultura es simétrica respecto a X = 0. "
     "Activado: siempre (las zonas asimétricas toman la media). Desactivado: cada lado según se ajustó."},
    {"Eyes (Parts named Eye...) turn for the eyeLook shapes, Teeth / Tongue follow the jaw below the bite (and "
     "tongueOut), and other Parts on the face (brows, lashes, a beard) follow the skin.",
     "Los ojos (Piezas llamadas Eye...) giran para las formas eyeLook, Teeth / Tongue siguen a la mandíbula bajo la "
     "mordida (y tongueOut), y las demás Piezas sobre la cara (cejas, pestañas, una barba) siguen a la piel."},
    {"How strongly the presets above are applied (click a preset again to see it).",
     "Con qué fuerza se aplican los ajustes de arriba (haz clic otra vez en un ajuste para verlo)."},
    {"This ARKit shape's weight (it drives the same-named layer on every Part). To fix the shape, select its layer in "
     "Tool > Layers, set the weight to 1 and sculpt.",
     "El peso de esta forma de ARKit (controla la capa del mismo nombre en cada Pieza). Para corregir la forma, "
     "elige su capa en Herramienta > Capas, pon el peso a 1 y esculpe."},
    {"Play the take again from the start when it ends.",
     "Vuelve a reproducir la toma desde el principio cuando termina."},
