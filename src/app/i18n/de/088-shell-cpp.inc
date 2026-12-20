    // --- Shell.cpp (tools/i18n/coverage.py) ---
    {"Brushes change the shape. Turn on Rgb to paint colour at the same time.",
     "Pinsel verändern die Form. Aktiviere Rgb, um gleichzeitig Farbe zu malen."},
    {"Paint colour without sculpting. Alt paints back to white, Shift still smooths.",
     "Farbe malen ohne zu sculpten. Alt malt zurück zu Weiß, Shift glättet weiterhin."},
    {"Brushes add to the surface. Hold Alt to subtract for one stroke.",
     "Pinsel tragen auf die Oberfläche auf. Halte Alt gedrückt, um für einen Strich zu subtrahieren."},
    {"Sub", "Sub"},
    {"Brushes subtract from the surface. Hold Alt to add for one stroke.",
     "Pinsel tragen von der Oberfläche ab. Halte Alt gedrückt, um für einen Strich aufzutragen."},
    {"Dynamic topology: brushes add triangles where they need detail and remove them where they don't, so you can "
     "pull out horns or fingers without stretching. Detail sets how small the triangles get; zoom in or shrink the "
     "brush for finer ones. Needs a mesh without subdivision levels; quads under the brush become triangles; UVs and the "
     "painted texture are kept.",
     "Dynamische Topologie: Pinsel fügen Dreiecke dort hinzu, wo Details benötigt werden, und "
     "entfernen sie dort, wo nicht, sodass Hörner oder Finger ohne Dehnung herausgezogen werden "
     "können. Detail bestimmt, wie klein die Dreiecke werden; zoome heran oder verkleinere den Pinsel "
     "für feinere Dreiecke. Erfordert ein Netz ohne Unterteilungsstufen; Quads unter dem Pinsel "
     "werden zu Dreiecken; UVs und die gemalte Textur bleiben erhalten."},
    {"Lit Sphere shading (the default): the chosen material sphere or the studio lights, made for reading forms while "
     "sculpting.",
     "Lit-Sphere-Shading (Standard): Die gewählte Materialkugel oder die Studiolichter, geschaffen "
     "zum Erkennen von Formen beim Sculpten."},
    {"PBR shading: the texture's material channels (base colour, roughness, metallic, normal, height, AO, emissive) "
     "lit by an environment, as a game engine or renderer shows them. Meshes without a material use the roughness "
     "and metallic set here.",
     "PBR-Shading: Die Materialkanäle der Textur (Basisfarbe, Rauheit, Metallisch, Normal, Höhe, AO, "
     "Emissiv), beleuchtet von einer Umgebung, wie sie eine Game-Engine oder ein Renderer anzeigt. "
     "Netze ohne Material verwenden die hier eingestellte Rauheit und Metallizität."},
    {"Smooth", "Glätten"},
    {"Smooth shading (the default): normals blend across polygons, so the surface reads as one form.",
     "Smooth Shading (Standard): Normalen gehen über Polygone ineinander über, sodass die Oberfläche "
     "als eine zusammenhängende Form erscheint."},
    {"Flat shading: every polygon shows its own face, so the mesh's structure and each stroke's effect on it read "
     "clearly. Parts set to Smooth or Flat keep their own. A preference, saved automatically.",
     "Flat Shading: Jedes Polygon zeigt seine eigene Fläche, sodass die Struktur des Netzes und die "
     "Wirkung jedes Strichs darauf deutlich erkennbar sind. Teile, die auf Smooth oder Flat "
     "eingestellt sind, behalten ihre Einstellung bei. Eine Voreinstellung, die automatisch "
     "gespeichert wird."},
    {"The view's background is the charcoal radial gradient (the default).",
     "Der Hintergrund der Ansicht ist der anthrazitfarbene radiale Verlauf (Standard)."},
    {"The view's background is one solid colour (pick it below), without the gradient. A preference, saved "
     "automatically; projects keep their own.",
     "Der Hintergrund der Ansicht ist eine durchgehende Farbe (unten auswählen) ohne Verlauf. Eine "
     "Voreinstellung, die automatisch gespeichert wird; Projekte behalten ihre eigene."},
    {"Fill the screen with SculptForge (again: back to a window).",
     "Den Bildschirm mit SculptForge füllen (erneut: zurück zum Fenster)."},
    {"Show the Gaussian splat capture.", "Die Gauß-Splat-Erfassung anzeigen."},
    {"Show only the active Part (again: show the others).",
     "Nur das aktive Teil anzeigen (erneut: die anderen anzeigen)."},
    {"Drag on this button to pan the view (or Alt+drag the background).",
     "Ziehe an dieser Schaltfläche, um die Ansicht zu verschieben (oder ziehe mit Alt auf dem "
     "Hintergrund)."},
    {"Drag up and down on this button to zoom (or use the mouse wheel).",
     "Ziehe an dieser Schaltfläche nach oben und unten, um zu zoomen (oder nutze das Mausrad)."},
    {"Drag on this button to orbit the view (or drag the background).",
     "Ziehe an dieser Schaltfläche, um die Ansicht zu rotieren (oder ziehe auf dem Hintergrund)."},
    {"Add a model file as a new Part.", "Modelldatei als neues Teil hinzufügen."},
    {"Save the visible Parts as Wavefront OBJ.", "Sichtbare Teile als Wavefront OBJ speichern."},
    {"One GLB per level of detail.", "Eine GLB pro Detailstufe."},
    {"OpenUSD for Apple, Omniverse and film pipelines.", "OpenUSD für Apple, Omniverse und Film-Pipelines."},
    {"FBX sized and named for Unreal Engine, with LODs.", "FBX skaliert und benannt für Unreal Engine, mit LODs."},
    {"Save the visible Parts as a plain FBX: UVs, layers as blend shapes, the painted texture beside it; no LODs.",
     "Die sichtbaren Parts als einfache FBX speichern: UVs, Ebenen als Blend Shapes, die gemalte Textur daneben; keine LODs."},
    {"Save the Gaussian splats (PLY, glTF or USD).", "Gauß-Splats speichern (PLY, glTF oder USD)."},
    {"Close SculptForge (asks to save changes first).", "SculptForge schließen (fragt zuerst nach dem Speichern von Änderungen)."},
    {"Rebuild as an even surface: merges parts, fixes scans and generated models. Gaps under about a voxel close; wider gaps stay open, so run Fill Holes first (Solidify for a flat shell).",
     "Als gleichmäßige Oberfläche neu aufbauen: Verbindet Teile, repariert Scans und generierte Modelle. Lücken unter etwa einem Voxel schließen sich; breitere Lücken bleiben offen, führe daher zuerst Löcher füllen aus (Solidify für eine flache Schale)."},
    {"Remesh the active Part at the Voxel Remesh resolution, in the background (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Aktives Teil mit der Voxel-Remesh-Auflösung im Hintergrund neu vernetzen (standardmäßig im SculptForge-Layout aktiv, in Classic aus; Werkzeug > Remesh > Quick Remesh schaltet es um)."},
    {"Quick Remesh (hold and drag)", "Quick Remesh (halten und ziehen)"},
    {"Hold this key and click or drag on the background to remesh the active Part; hold it and drag on the model to refresh only the stretched triangles under the brush at the Part's detail (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Halte diese Taste gedrückt und klicke oder ziehe auf dem Hintergrund, um das aktive Teil neu zu vernetzen; halte sie gedrückt und ziehe auf dem Modell, um nur die gedehnten Dreiecke unter dem Pinsel mit der Detailstufe des Teils zu aktualisieren (standardmäßig im SculptForge-Layout aktiv, in Classic aus; Werkzeug > Remesh > Quick Remesh schaltet es um)."},
    {"Turn the sculpt into Gaussian splats.", "Den Sculpt in Gauß-Splats umwandeln."},
    {"Tap or click the model to take its colour as the paint colour, then go on with the same brush. Works with touch, pen and mouse. With a mouse, C over the model does the same without the button.",
     "Tippe oder klicke auf das Modell, um dessen Farbe als Malfarbe zu übernehmen, und male dann mit demselben Pinsel weiter. Funktioniert mit Touch, Stift und Maus. Mit der Maus macht C über dem Modell dasselbe, ohne die Schaltfläche."},
    {"Fill the unmasked area with the colour.", "Unmaskierten Bereich mit der Farbe füllen."},
    {"Hide or show the shelves and trays around the canvas.",
     "Leisten und Ablagen um den Arbeitsbereich aus- oder einblenden."},
    {"Clean view", "Reine Ansicht"},
    {"Fullscreen with only the 3D view: no menu bar, shelves, trays or status bar (again, or Esc: back).",
     "Vollbild nur mit der 3D-Ansicht: keine Menüleiste, Leisten, Ablagen oder Statusleiste (erneut "
     "oder Esc: zurück)."},
    {"Press %s to leave Clean view", "Drücke %s, um die Reine Ansicht zu verlassen"},
    {"Hide all panels",
     "Alle Bereiche ausblenden"},
    {"Show all panels",
     "Alle Bereiche einblenden"},
    {"Press %s to bring the panels back",
     "Drücke %s, um die Bereiche zurückzuholen"},
    {"Hide every shelf, tray and edge grabber for a clean workspace; the menu bar stays. The same key (or View > Show all panels) brings them back as they were.",
     "Blendet alle Leisten, Ablagen und Randgriffe für einen aufgeräumten Arbeitsbereich aus; die Menüleiste bleibt. Dieselbe Taste (oder Ansicht > Alle Bereiche einblenden) holt sie so zurück, wie sie waren."},
    {"Bring every shelf, tray and edge grabber back as they were (Shift+Tab does the same).",
     "Holt alle Leisten, Ablagen und Randgriffe so zurück, wie sie waren (Shift+Tab macht dasselbe)."},
    {"Tap with four fingers to leave Clean view", "Tippe mit vier Fingern, um die Reine Ansicht zu verlassen"},
    {"Show or hide the palette bar under the title.", "Palettenleiste unter dem Titel ein- oder ausblenden."},
    {"Open or close the left tray (or click its divider).",
     "Linke Ablage öffnen oder schließen (oder auf deren Trennlinie klicken)."},
    {"Open or close the right tray (or click its divider).",
     "Rechte Ablage öffnen oder schließen (oder auf deren Trennlinie klicken)."},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf.",
     "Menüs nach Aufgabe (Datei, Bearbeiten, Sculpten, Malen, Netz, Ansicht, Rendern, Hilfe), eine "
     "Statusleiste und eine einzeilige Werkzeugleiste."},
    {"The alphabetical palette bar and the two-row top shelf, as experienced sculptors expect.",
     "Die alphabetische Palettenleiste und die zweizeilige obere Leiste, wie erfahrene Sculptor es "
     "erwarten."},
    {"Palettes", "Paletten"},
