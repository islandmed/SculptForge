    // --- PanelFace.cpp (tools/i18n/coverage.py) ---
    {"Give the active Part (a humanoid head, looking down +Z in the front view) the 52 Apple ARKit blend shapes as "
     "sculpt layers: eyeBlinkLeft, jawOpen, mouthSmileRight and the rest, fitted to this head's proportions. Then "
     "fix any of them by sculpting into its layer (Tool > Layers), test them with the presets below, export them as "
     "morph targets (GLB, USD, FBX, Blender) or drive them live from your phone. The landmarks you placed (at least "
     "3) guide the fit; otherwise it finds the face by itself. Eyes, teeth and tongue Parts (by name) and Parts on "
     "the face get the shapes they need. Running it again replaces the 52 layers (undo brings back the old ones and "
     "the fixes sculpted into them).",
     "Weise dem aktiven Teil (ein humanoider Kopf, der in der Frontansicht nach +Z blickt) die 52 "
     "Apple-ARKit-Blendshapes als Skulptierebenen zu: eyeBlinkLeft, jawOpen, mouthSmileRight und den "
     "Rest, angepasst an die Proportionen dieses Kopfes. Korrigiere sie anschließend nach Belieben "
     "durch Skulptieren in deren Ebene (Tool > Layers), teste sie mit den Voreinstellungen unten, "
     "exportiere sie als Morph-Targets (GLB, USD, FBX, Blender) oder steuere sie live über dein "
     "Telefon an. Die von dir platzierten Landmarken (mindestens 3) leiten die Anpassung; andernfalls "
     "wird das Gesicht selbstständig erkannt. Teile für Augen, Zähne und Zunge (nach Name) sowie "
     "Teile im Gesicht erhalten die benötigten Shapes. Eine erneute Ausführung ersetzt die 52 Ebenen "
     "(Rückgängig stellt die alten Ebenen und die hineinskulptierten Korrekturen wieder her)."},
    {"Guide the fit for heads it gets wrong (stylised proportions, a turned head, a bust with big shoulders): click "
     "the eye corners, the nose tip, the mouth corners and the chin on the sculpt, in the order the canvas asks. "
     "Right and left are the character's own (its right eye is on your left in the front view). Click a dot again "
     "later to move it. 3 are enough to start; all 8 fit best. Auto places them all for you to check.",
     "Passe die Einpassung bei fehlerhaften Köpfen an (stilisierte Proportionen, gedrehter Kopf, "
     "Büste mit breiten Schultern): Klicke auf dem Sculpt auf Augenwinkel, Nasenspitze, Mundwinkel "
     "und Kinn in der vom Canvas abgefragten Reihenfolge. Rechts und links beziehen sich auf die "
     "Figur selbst (ihr rechtes Auge liegt in der Frontansicht links). Klicke später erneut auf einen "
     "Punkt, um ihn zu verschieben. 3 reichen für den Anfang; alle 8 passen am besten. Auto platziert "
     "alle zur Überprüfung."},
    {"Find the landmarks automatically (the same fit Generate makes without landmarks) and show them, so you can "
     "check where the eye and mouth corners landed and move any that are off before generating.",
     "Landmarken automatisch ermitteln (dieselbe Einpassung, die Generieren ohne Landmarken vornimmt) "
     "und anzeigen, damit du die Position der Augen- und Mundwinkel prüfen und ungenaue Punkte vor "
     "dem Generieren verschieben kannst."},
    {"Remove the landmarks: Generate then finds the face by itself.",
     "Landmarken entfernen: Generieren erkennt das Gesicht dann von selbst."},
    {"Play a recorded face take on the facial shapes: the JSON frames the phone link records ({\"type\":\"face\", "
     "\"t\":ms, \"weights\":{...}} as an array, {\"frames\":[...]} or JSON Lines).",
     "Einen aufgenommenen Face-Take auf den Gesichts-Shapes abspielen: die JSON-Frames, die die "
     "Smartphone-Verbindung aufzeichnet ({\"type\":\"face\", \"t\":ms, \"weights\":{...}} als Array, "
     "{\"frames\":[...]} oder JSON Lines)."},
    {"Play or pause the loaded take (it loops while Loop is on).",
     "Geladenen Take abspielen oder anhalten (wiederholt sich in Schleife, solange Loop aktiv ist)."},
    {"Bake the loaded take into keyframes at 30 fps: Export GLB writes them as a glTF animation of the morph target "
     "weights, Export USD as time samples (Blender, Maya, Unreal, Omniverse play them). Saved with the project.",
     "Bake den geladenen Take mit 30 fps in Keyframes: Export GLB schreibt sie als glTF-Animation der "
     "Morph-Target-Gewichte, Export USD als Time-Samples (Blender, Maya, Unreal, Omniverse spielen "
     "sie ab). Wird im Projekt gespeichert."},
    {"Remove the baked take, so exports are a still pose again.",
     "Gebakten Take entfernen, sodass Exporte wieder eine Standpose sind."},
    {"Auto: Left and Right shapes are made exact mirror images when the sculpt is symmetric about X = 0. On: always "
     "(asymmetric spots take the average). Off: each side as fitted.",
     "Auto: Left- und Right-Shapes werden exakt gespiegelt, wenn der Sculpt um X = 0 symmetrisch ist. "
     "Ein: Immer (asymmetrische Stellen übernehmen den Mittelwert). Aus: Jede Seite wie eingepasst."},
    {"Eyes (Parts named Eye...) turn for the eyeLook shapes, Teeth / Tongue follow the jaw below the bite (and "
     "tongueOut), and other Parts on the face (brows, lashes, a beard) follow the skin.",
     "Augen (Teile namens Eye...) drehen sich für die eyeLook-Shapes, Zähne / Zunge folgen dem Kiefer "
     "unterhalb des Bisses (und tongueOut), und andere Teile im Gesicht (Brauen, Wimpern, Bart) "
     "folgen der Haut."},
    {"How strongly the presets above are applied (click a preset again to see it).",
     "Wie stark die obigen Voreinstellungen angewendet werden (klicke erneut auf eine Voreinstellung, "
     "um sie zu sehen)."},
    {"This ARKit shape's weight (it drives the same-named layer on every Part). To fix the shape, select its layer in "
     "Tool > Layers, set the weight to 1 and sculpt.",
     "Gewicht dieses ARKit-Shapes (steuert die gleichnamige Ebene auf jedem Teil). Um das Shape zu "
     "korrigieren, wähle seine Ebene unter Werkzeug > Ebenen, setze das Gewicht auf 1 und sculpte."},
    {"Play the take again from the start when it ends.",
     "Take nach dem Ende wieder von vorne abspielen."},
