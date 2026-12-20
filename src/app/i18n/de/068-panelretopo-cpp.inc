    // --- PanelRetopo.cpp (tools/i18n/coverage.py) ---
    {"Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. Then divide it and use Part > Project > Project Detail to bring the detail back.", "Automatische Quad-Retopologie: Baut das Teil als saubere, reine Quad-Topologie neu auf, deren "
     "Kanten-Loops den Formen folgen, nahe an Ziel-Quads. Läuft im Hintergrund (Abbrechen stoppt den "
     "Vorgang); rückgängig machbar. Anschließend unterteilen und Teil > Projizieren > Project Detail "
     "nutzen, um die Details wiederherzustellen."},
    {"The Quad Remesh Guides brush: drag on the model to draw a curve for Quad Remesh's edge loops to follow, around "
     "an eye, the mouth or a joint. A curve that ends where it started becomes a loop. Symmetry mirrors it; "
     "Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Der Quad Remesh Guides-Pinsel: Ziehe auf dem Modell, um eine Kurve zu zeichnen, der die "
     "Kanten-Loops von Quad Remesh folgen sollen - um ein Auge, den Mund oder ein Gelenk. Eine Kurve, "
     "die am Ausgangspunkt endet, wird zu einem Loop. Symmetrie spiegelt sie; Alt+Klick auf eine "
     "Kurve löscht sie. Wähle einen beliebigen Pinsel, um wieder zu sculpten."},
    {"Delete the last Quad Remesh guide curve drawn (with its mirror copies).",
     "Die zuletzt gezeichnete Quad Remesh-Führungskurve löschen (mitsamt ihren Spiegelkopien)."},
    {"Delete every Quad Remesh guide curve of this Part.", "Alle Quad Remesh-Führungskurven dieses Teils löschen."},
    {"Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
     "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, "
     "divide it a few times, show the original, Project Detail.",
     "Form und Vertex-Malen jedes anderen sichtbaren Teils auf dieses projizieren: Jeder Vertex "
     "bewegt sich entlang seiner Normalen zur nächsten Oberfläche innerhalb von Dist. Die Maske hält "
     "Vertices zurück. Typische Nutzung: Quad Remesh auf eine Kopie anwenden, einige Male "
     "unterteilen, das Original einblenden, Project Detail anwenden."},
    {"After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part with sculpt layers.",
     "Nach einem Strich, der die Oberfläche gedehnt hat (Kanten auf mehr als das 1,6-Fache ihrer Länge gestreckt), wird das aktive Teil im Hintergrund mit der obigen Auflösung geremesht. Sculpting muss nie warten: Ein währenddessen ausgeführter Strich remesht erneut. Jedes Remeshen ist ein Rückgängig-Schritt. Ein Teil mit Unterteilungsstufen fragt zuerst (Freeze Levels und fortfahren); eine bemalte Textur wird übernommen (Textur behalten); nicht auf einem Teil mit Sculpt-Ebenen."},
    {"Remeshing in the background. The result replaces the Part when it's done.",
     "Remeshen im Hintergrund. Das Ergebnis ersetzt das Teil nach Fertigstellung."},
    {"Stop Quad Remesh; the Part stays as it is.", "Quad Remesh anhalten; das Teil bleibt unverändert."},
    {"Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, so poles "
     "appear only where the form needs them and edge loops run unbroken; open guide curves become exact edge loops. "
     "Legacy: the method of SculptForge 0.9 (more poles, a split look).",
     "Quad Remesh 2 (Standard): Ein an der Krümmung ausgerichtetes Layout, gelöst als ganzzahliges "
     "Gitter über das gesamte Modell, sodass Pole nur dort entstehen, wo die Form sie erfordert, und "
     "Kanten-Loops ununterbrochen verlaufen; offene Führungskurven werden zu exakten Kanten-Loops. "
     "Legacy: Die Methode aus SculptForge 0.9 (mehr Pole, geteilte Optik)."},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 100% sets it to the Part's current polygon count; 50% and 200% halve and double the Target, click after click.",
     "Ungefähre Zahl der Quads, die Quad Remesh erzeugt (Ctrl+Klick zum Eintippen einer Zahl). 100% "
     "setzt sie auf die aktuelle Polygonzahl des Teils; 50% und 200% halbieren und verdoppeln das "
     "Ziel, Klick für Klick."},
    {"Halve the target: each click halves Target Quads (the first click starts from the Part's current polygon count).",
     "Ziel halbieren: Jeder Klick halbiert die Ziel-Quads (der erste Klick geht von der aktuellen "
     "Polygonzahl des Teils aus)."},
    {"Target the Part's current polygon count (to clean up topology without changing its density).",
     "Zielt auf die aktuelle Polygonanzahl des Teils ab (um die Topologie ohne Änderung der Dichte zu "
     "bereinigen)."},
    {"Double the target: each click doubles Target Quads (the first click starts from the Part's current polygon count).",
     "Ziel verdoppeln: Jeder Klick verdoppelt die Ziel-Quads (der erste Klick geht von der aktuellen "
     "Polygonzahl des Teils aus)."},
    {"0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on flat areas "
     "(the count stays near the target).",
     "0: Alle Quads ungefähr gleich groß. Höher: Kleinere Quads bei gekrümmter Oberfläche, größere "
     "auf flachen Bereichen (die Gesamtzahl bleibt nahe am Zielwert)."},
    {"Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups where you "
     "want loops (around the eyes, the mouth) to guide the flow.",
     "Kanten-Loops folgen exakt den Grenzen der Flächengruppen und das Ergebnis behält die "
     "Flächengruppen bei. Male Gruppen dorthin, wo du Loops haben möchtest (um Augen, Mund), um den "
     "Fluss zu leiten."},
    {"Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees "
     "along a line at least a few quads long; legacy: more than 50 degrees).",
     "Harte Kanten erhalten einen Kanten-Loop, damit sie scharf bleiben (Quad Remesh 2: Flächen, die "
     "entlang einer mindestens einige Quads langen Linie in einem Winkel von mehr als etwa 60 Grad "
     "aufeinandertreffen; Legacy: mehr als 50 Grad)."},
    {"Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, white is "
     "unchanged.",
     "Male dort, wo du Dichte wünschst: Rote Bereiche erhalten bis zu 4-mal so viele Quads, blaue "
     "Bereiche bis zu einem Viertel, Weiß bleibt unverändert."},
    {"Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to Project Detail its "
     "detail back. Off: replace it (undo brings it back).",
     "Das Teil wie bisher ausgeblendet direkt unter dem neuen behalten (\"<name> Original\"), bereit, "
     "um mit Project Detail seine Details wiederherzustellen. Aus: Ersetzen (Rückgängig stellt es "
     "wieder her)."},
    {"How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), corners off "
     "square measure how far quad corners are from 90 degrees, and the distance is how far the new surface strays "
     "from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
     "Wie sauber die neue Topologie ist: Pole sind Vertices mit einer anderen Kantenanzahl als vier "
     "(weniger ist sauberer), Eckabweichungen messen den Abstand der Quad-Ecken von 90 Grad, und der "
     "Abstand gibt an, wie weit die neue Oberfläche vom Sculpt abweicht (als Prozentsatz seiner "
     "Größe; Project Detail bringt feine Details zurück)."},
    {"How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = about six "
     "quads to each side. The loop on the curve is always made.",
     "Wie weit der Kantenfluss um jede Führungskurve herum ihr folgt: 0 = nur der Kanten-Loop auf der "
     "Kurve, 100 = etwa sechs Quads zu jeder Seite. Der Loop auf der Kurve wird immer erstellt."},
    {"How far each vertex looks for the source surface, along its normal, as a fraction of the Part's size. Raise it "
     "if parts don't pick up the detail; lower it where surfaces are close together.",
     "Wie weit jeder Vertex entlang seiner Normalen nach der Quelloberfläche sucht, als Bruchteil der "
     "Größe des Teils. Erhöhe den Wert, falls Bereiche die Details nicht übernehmen; verringere ihn "
     "bei dicht beieinander liegenden Oberflächen."},
    {"Smooth the projected result this many times (softens noise from the source).",
     "Das projizierte Ergebnis so oft glätten (mindert Rauschen der Quelle)."},
    {"Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
     "Wenn die Quelle auf beiden Seiten eines Vertex gefunden wird, auf halbem Weg dazwischen "
     "anordnen statt am nächsten Punkt."},
    {"Project the shape (into the active sculpt layer).", "Form projizieren (in die aktive Sculpt-Ebene)."},
    {"Vertex Paint", "Vertex-Malen"},
    {"Project the vertex paint (into the active paint layer) when a source has any.",
     "Vertex-Malen projizieren (in die aktive Malebene), sofern eine Quelle solches besitzt."},
