    // --- PanelTexture.cpp (tools/i18n/coverage.py) ---
    {"Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a texture "
     "(Tool > Texture Image).",
     "In die Vertices malen (Vertex-Malen): Die Farbauflösung entspricht der des Netzes. Angezeigt, "
     "wenn das Teil eine Textur hat (Werkzeug > Texturbild)."},
    {"Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint brush, Rgb "
     "sculpting, fills and Paint Layers all work on it.",
     "In die Textur des Teils malen: Farbauflösung stammt von der Textur, nicht vom Netz. "
     "Paint-Pinsel, Rgb-Sculpting, Füllungen und Malebenen funktionieren alle darauf."},
    {"Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) so paint "
     "goes into texels instead of vertices, and the detail comes from the texture, not the mesh. Without UVs, Auto "
     "UV unwraps the model first (in the background, with its progress in the status bar).",
     "Texturmalen starten: Dem Teil eine Textur zuweisen (in Werkzeug > Texturbild gewählte Größe, "
     "standardmäßig 2K), damit Farbe in Texel statt Vertices fließt und Details von der Textur statt "
     "vom Netz kommen. Ohne UVs wickelt Auto UV das Modell zuerst ab (im Hintergrund, mit Fortschritt "
     "in der Statusleiste)."},
    {"Show the painted texture on the model (multiplied over the material, like vertex paint).",
     "Gemalte Textur auf dem Modell anzeigen (über das Material multipliziert, wie Vertex-Malen)."},
    {"Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
     "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
     "Teil automatisch abwickeln: In UV-Inseln schneiden und packen, damit jedes Sculpt eine Textur "
     "tragen kann. Ersetzt bestehende UVs (rückgängig machbar). Läuft im Hintergrund; große Netze "
     "können eine Minute oder länger dauern."},
    {"Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. Replaces an "
     "existing texture (undoable).",
     "Dem Teil eine Textur der gewählten Größe zum Bemalen zuweisen (weiß). Benötigt UVs: Auto UV "
     "erstellt sie. Ersetzt vorhandene Textur (rückgängig machbar)."},
    {"Show the texture with the UV layout drawn over it, below these buttons.",
     "Textur mit darüber gezeichnetem UV-Layout unter diesen Schaltflächen anzeigen."},
    {"Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
     "Bake das Vertex-Malen (alle Malebenen) in die aktive Texturebene. Erstellt eine 2K-Textur, "
     "falls keine vorhanden ist."},
    {"Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
     "Textur in das Vertex-Malen jedes Vertex kopieren (feinere Details als das Netz gehen verloren)."},
    {"Save the texture (every visible layer composited) as a PNG image.",
     "Textur (alle sichtbaren Ebenen zusammengefügt) als PNG-Bild speichern."},
    {"Load an image as the Part's texture (replacing its layers; undoable).",
     "Bild als Textur des Teils laden (ersetzt dessen Ebenen; rückgängig machbar)."},
    {"Remove the Part's texture (undoable). Painting goes back to the vertices.",
     "Textur des Teils entfernen (rückgängig machbar). Malen wechselt zurück zu den Vertices."},
    {"Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
     "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging Parts "
     "keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
     "Voxel Remesh und Quad Remesh behalten eine gemalte Textur: Das neue Netz erhält Auto-UVs und "
     "die Textur (jede Ebene) wird im selben Rückgängig-Schritt von der alten Oberfläche darauf "
     "projiziert. Aus: Die Textur wird verworfen. Zusammenführen von Teilen behält Texturen ebenfalls "
     "bei. Angezeigt unter Remesh und Quad Remesh, wenn das Teil eine Textur hat."},
    {"Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto it from "
     "the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is dropped. Scripts: "
     "keep_texture=false.",
     "Gemalte Textur behalten: Neues Netz erhält Auto-UVs und die Textur (jede Ebene) wird im selben "
     "Rückgängig-Schritt von der alten Oberfläche darauf projiziert (erhöht die Dauer um die "
     "Auto-UV-Zeit). Aus: Textur wird verworfen. Skripte: keep_texture=false."},
    {"Unwrapping the Part in the background; you can keep working.",
     "Teil wird im Hintergrund abgewickelt; du kannst weiterarbeiten."},
    {"Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses more "
     "memory (8K: 256 MB per layer).",
     "Größe einer neuen Textur: 1K, 2K (Standard), 4K oder 8K Texel im Quadrat. Größer fasst feinere "
     "Malerei und benötigt mehr Speicher (8K: 256 MB pro Ebene)."},
    {"The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; the texture "
     "fills in here.",
     "Textur mit UV-Layout des Teils darüber (Inselränder bei großen Netzen). Male auf dem Modell; "
     "die Textur füllt sich hier."},
