    // --- PanelPerformance.cpp (tools/i18n/coverage.py) ---
    {"While you rotate, pan or zoom a big scene (over the hardware profile's motion proxy threshold, which the frame "
     "governor adjusts; 10 million triangles without a profile), draw a lighter version without antialiasing, so the "
     "view keeps up; it is full detail again as soon as the view stops.",
     "Beim Drehen, Schwenken oder Zoomen einer großen Szene (über dem Motion-Proxy-Schwellenwert des "
     "Hardwareprofils, den der Frame-Governor anpasst; 10 Millionen Dreiecke ohne Profil) eine "
     "leichtere Version ohne Kantenglättung zeichnen, damit die Ansicht flüssig bleibt; sobald die "
     "Bewegung stoppt, wird wieder das volle Detail dargestellt."},
    {"Run brushes, normal and BVH updates and project saving on every core. Turn it off only to compare speeds or "
     "rule it out when troubleshooting: the results are the same either way.",
     "Pinsel, Normalen- und BVH-Aktualisierungen sowie Projektspeicherung auf allen Kernen ausführen. "
     "Nur deaktivieren, um Geschwindigkeiten zu vergleichen oder Fehlerursachen einzugrenzen: Die "
     "Ergebnisse sind in beiden Fällen identisch."},
    {"Sculpt strokes work out the brush on their own thread while the view keeps drawing at full speed, and show the "
     "dabs still being worked out as a preview on the surface, with the cursor and the stroke's head drawn where the "
     "pen is about to be. On a heavy mesh the surface moves under the pen at once and lifting the pen is instant. "
     "The finished sculpt is exactly the same either way.",
     "Sculpt-Striche berechnen den Pinsel auf einem eigenen Thread, während die Ansicht mit voller "
     "Geschwindigkeit weiterzeichnet, und zeigen noch in Berechnung befindliche Tupfer als Vorschau "
     "auf der Oberfläche an, wobei Zeiger und Strichspitze dort gezeichnet werden, wo der Stift "
     "gleich sein wird. Bei einem dichten Netz bewegt sich die Oberfläche sofort unter dem Stift und "
     "das Absetzen erfolgt verzögerungsfrei. Das fertige Sculpt ist in beiden Fällen exakt gleich."},
    {"Experimental. The Move brush's drag is drawn by the graphics card from where the surface started, so it follows "
     "the pen at the view's frame rate whatever the mesh size; the move itself is applied once, exactly, when you "
     "lift the pen. Big drags on meshes of a million vertices or more always move this way; this turns it on for every mesh and size. Not "
     "with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before "
     "there).",
     "Experimentell. Das Ziehen des Move-Pinsels wird von der Grafikkarte ab der ursprünglichen "
     "Oberfläche gezeichnet, sodass es dem Stift unabhängig von der Netzgröße mit der "
     "Bildwiederholrate der Ansicht folgt; die Verschiebung selbst wird beim Absetzen des Stifts "
     "einmal exakt angewendet. Weites Ziehen auf Netzen ab einer Million Vertices bewegt sich immer "
     "so; dies aktiviert es für jedes Netz und jede Größe. Nicht bei Masken, ausgeblendeten Teilen, "
     "Sculpt-Ebenen, Mikrostufen, Connected Only oder Ansichts-Abfall (Move arbeitet dort wie bisher)."},
    {"Experimental. On meshes of 2 million vertices or more, big brushes are worked out on their own thread; with "
     "this on, the dabs still being worked out are shown as a preview on the surface (as Predictive Strokes does), "
     "so the stroke stays under the pen. The finished sculpt is exactly the same either way.",
     "Experimentell. Auf Netzen mit 2 Millionen oder mehr Vertices werden große Pinsel auf einem "
     "eigenen Thread berechnet; hierbei werden noch in Berechnung befindliche Tupfer als Vorschau auf "
     "der Oberfläche angezeigt (wie bei Predictive Strokes), sodass der Strich unter dem Stift "
     "bleibt. Das fertige Sculpt ist in beiden Fällen exakt gleich."},
    {"Experimental. While you sculpt, the changed part of the mesh goes to the graphics card through memory both can "
     "see, and the card copies it into place itself, instead of the driver copying it during the frame. The sculpt "
     "and the view are exactly the same either way; needs a driver with buffer storage (OpenGL 4.4).",
     "Experimentell. Beim Sculpten gelangt der veränderte Teil des Netzes über gemeinsam genutzten "
     "Speicher an die Grafikkarte, und die Karte kopiert ihn selbst an Ort und Stelle, anstatt dass "
     "der Treiber dies während des Frames übernimmt. Sculpt und Ansicht sind in beiden Fällen exakt "
     "gleich; erfordert einen Treiber mit Buffer-Storage (OpenGL 4.4)."},
    {"With Predictive Strokes: while you sculpt, the brush only moves the surface and shades the moved part from its "
     "facets; the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on "
     "laptops and on battery: the hardware profile turns it on there by itself (its Draft brushes setting); this "
     "turns it on everywhere. Brushes that follow the surface's direction (Inflate, the plane brushes) use its "
     "direction from the stroke's start, so the result can differ slightly from a full stroke.",
     "Mit Predictive Strokes: Beim Sculpten bewegt der Pinsel nur die Oberfläche und schattiert den "
     "verschobenen Teil anhand seiner Facetten; die weiche Schattierung, Vertiefungen und der Rest "
     "werden beim Absetzen des Stifts einmalig berechnet. Ressourcenschonender auf Laptops und im "
     "Akkubetrieb: Das Hardwareprofil aktiviert dies dort automatisch (dessen Einstellung Draft "
     "brushes); dies schaltet es überall ein. Pinsel, die der Oberflächenrichtung folgen (Inflate, "
     "die Ebenen-Pinsel), nutzen die Richtung vom Strichbeginn, sodass das Ergebnis minimal von einem "
     "vollständigen Strich abweichen kann."},
    {"Fast Big Brushes (Experimental)", "Schnelle Pinsel (experimentell)"},
    {"Experimental. Big brushes on dense meshes: a dab that reaches more than 150,000 vertices finds its plane from a "
     "sample of them and turns the shading along with the move it makes, and the dabs waiting for a frame are placed "
     "together in one pass. Every vertex still moves by the brush itself; the exact shading follows behind the brush "
     "and when you lift the pen. Small brushes, Smooth, Layer, Inflate, Nudge, Clay Block, alphas and masked areas "
     "are placed dab by dab as before. Try it on a heavy mesh and tell us how it feels.",
     "Experimentell. Große Pinsel auf dichten Netzen: Ein Tupfer, der mehr als 150.000 Vertices "
     "erfasst, ermittelt seine Ebene aus einer Stichprobe davon und passt die Schattierung an die "
     "ausgeführte Bewegung an; die auf einen Frame wartenden Tupfer werden in einem Durchgang "
     "zusammen platziert. Jeder Vertex bewegt sich weiterhin durch den Pinsel selbst; die exakte "
     "Schattierung folgt hinter dem Pinsel und beim Absetzen des Stifts. Kleine Pinsel, Smooth, "
     "Layer, Inflate, Nudge, Clay Block, Alphas und maskierte Bereiche werden wie bisher Tupfer für "
     "Tupfer gesetzt. Probiere es auf einem dichten Netz aus und teile uns deine Erfahrungen mit."},
    {"Samples per pixel in the 3D view: more smooths edges, fewer is faster on huge meshes.",
     "Samples pro Pixel in der 3D-Ansicht: Mehr glättet Kanten, weniger ist auf riesigen Netzen schneller."},
    {"Draw the 3D view at a share of the window's resolution and scale it up: 75% draws about half the pixels, 50% a "
     "quarter. For slow or integrated GPUs and big screens; Save Render stays sharp (#80).",
     "3D-Ansicht mit einem Bruchteil der Fensterauflösung zeichnen und hochskalieren: 75% zeichnet "
     "etwa die Hälfte der Pixel, 50% ein Viertel. Für langsame oder integrierte GPUs und große "
     "Bildschirme; Save Render bleibt scharf (#80)."},
    {"What the last brush stroke cost, per dab (one step of the brush, all symmetry sides): finding and moving the "
     "vertices, updating their normals and the BVH (the picking structure), and sending the change to the GPU (per "
     "frame). Under 16 ms keeps up with a 60 Hz display.",
     "Rechenaufwand des letzten Pinselstrichs pro Tupfer (ein Pinselschritt, alle Symmetrieseiten): "
     "Auffinden und Verschieben der Vertices, Aktualisieren ihrer Normalen und des BVH (die "
     "Picking-Struktur) sowie Senden der Änderung an die GPU (pro Frame). Unter 16 ms hält mit einem "
     "60-Hz-Display Schritt."},
    {"What the scene holds: the meshes with their topology, the BVHs, the subdivision levels kept for stepping "
     "between them, the undo history (Edit keeps as much as free memory allows, dropping the oldest steps), painted textures with their "
     "layers and material channels (only painted 64x64 tiles of a channel use memory), and the GPU buffers of the "
     "visible Parts.",
     "Was die Szene enthält: Die Netze mit ihrer Topologie, die BVHs, die zum Wechseln vorgehaltenen "
     "Unterteilungsstufen, den Rückgängig-Verlauf (Bearbeiten behält so viel wie der freie Speicher "
     "erlaubt und verwirft die ältesten Schritte), bemalte Texturen mit ihren Ebenen und "
     "Materialkanälen (nur bemalte 64x64-Kacheln eines Kanals belegen Speicher) sowie die GPU-Puffer "
     "der sichtbaren Teile."},
