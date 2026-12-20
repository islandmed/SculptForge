    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"UV Editor", "UV-Editor"},
    {"Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands "
     "(here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay "
     "islands into trim sheet strips. Stretch and texel density show live on the model while you edit.",
     "UV-Editor öffnen: UV-Layout des Teils in 2D über den UDIM-Kacheln. Vertices, Kanten, Flächen "
     "oder Inseln wählen (hier oder auf dem Modell), bewegen, rotieren und skalieren, Nähte "
     "markieren, abwickeln, packen, Texeldichte festlegen und Inseln in Trim-Sheet-Streifen "
     "platzieren. Verzerrung und Texeldichte werden während des Bearbeitens live auf dem Modell "
     "angezeigt."},
    {"Select UV vertices, edges, faces or whole islands (1-4 while the pointer is over the UV view). The selection "
     "converts when you switch.",
     "UV-Vertices, Kanten, Flächen oder ganze Inseln wählen (1-4, während sich der Zeiger über der "
     "UV-Ansicht befindet). Auswahl konvertiert beim Umschalten."},
    {"Unwrap", "Abwickeln"},
    {"Unwrap with the chosen method: the selected faces (fitted where they were), or the whole Part (packed). Least "
     "Stretch keeps angles and lengths along the marked seams; Conformal keeps angles; By Face Groups cuts along the "
     "face group borders too; Planar projects each piece; Unfold flattens the current islands again in place, "
     "keeping pins; Auto Seams finds its own. Closed pieces get cut automatically. Runs in the background (Cancel "
     "under the view stops it).",
     "Mit gewählter Methode abwickeln: ausgewählte Flächen (dort eingepasst, wo sie waren) oder "
     "gesamtes Teil (gepackt). Geringste Verzerrung behält Winkel und Längen entlang markierter Nähte "
     "bei; Konform behält Winkel bei; Nach Flächengruppen schneidet auch entlang "
     "Flächengruppen-Rändern; Planar projiziert jedes Stück; Entfalten glättet aktuelle Inseln wieder "
     "an Ort und Stelle unter Beibehaltung von Pins; Automatische Nähte findet eigene. Geschlossene "
     "Stücke werden automatisch zerschnitten. Läuft im Hintergrund (Abbrechen unter der Ansicht "
     "stoppt es)."},
    {"Pack", "Packen"},
    {"Pack the selected islands (or all) as large as they fit into the 0-1 tile, or across the Columns x Rows grid of "
     "UDIM tiles: turned to their smallest box, scaled to one texel density, with the margin between them. "
     "Runs in the background (Cancel under the view stops it).",
     "Ausgewählte Inseln (oder alle) so groß wie möglich in die 0-1-Kachel oder über das "
     "Spalten-x-Zeilen-Raster von UDIM-Kacheln packen: auf kleinsten Begrenzungsrahmen gedreht, auf "
     "einheitliche Texeldichte skaliert, mit Abstand dazwischen. Läuft im Hintergrund (Abbrechen "
     "unter der Ansicht stoppt es)."},
    {"Packing...", "Packen..."},
    {"Packing: %d%%", "Packen: %d%%"},
    {"Unwrapping...", "Abwickeln..."},
    {"Unwrapping: %d%%", "Abwickeln: %d%%"},
    {"Stop the Unwrap or Pack that is running; the UVs stay as they are.", "Laufendes Abwickeln oder Packen stoppen; UVs bleiben unverändert."},
    {"Mark Seam", "Naht markieren"},
    {"Mark the selected edges (or the border of the selected faces) as seams: Unwrap cuts there.",
     "Ausgewählte Kanten (oder Rand der ausgewählten Flächen) als Nähte markieren: Abwickeln "
     "schneidet dort."},
    {"Clear Seam", "Naht aufheben"},
    {"Clear the seams on the selected edges (or the border of the selected faces).",
     "Nähte auf ausgewählten Kanten (oder Rand der ausgewählten Flächen) aufheben."},
    {"Mark every face group border as a seam.", "Jeden Flächengruppen-Rand als Naht markieren."},
    {"Island Borders", "Inselränder"},
    {"Mark every current UV island border as a seam (keeps an imported layout's cuts for Unwrap).",
     "Jeden aktuellen UV-Inselrand als Naht markieren (behält Schnitte eines importierten Layouts "
     "fürs Abwickeln bei)."},
    {"Sharp Edges", "Scharfe Kanten"},
    {"Mark every edge sharper than the angle as a seam (hard-surface models).",
     "Jede Kante, die schärfer als der Winkel ist, als Naht markieren (Hard-Surface-Modelle)."},
    {"Clear All", "Alle löschen"},
    {"Clear every marked seam.", "Alle markierten Nähte aufheben."},
    {"Seam Tool", "Naht-Werkzeug"},
    {"Draw seams on the model: drag along the edges you want cut (each stretch follows the shortest edge path); "
     "Alt+drag clears them. Seams show in red on the model while the UV Editor is open.",
     "Nähte auf dem Modell zeichnen: Entlang der zu schneidenden Kanten ziehen (jeder Abschnitt folgt "
     "dem kürzesten Kantenpfad); Alt+Ziehen hebt sie auf. Nähte werden rot auf dem Modell angezeigt, "
     "während der UV-Editor geöffnet ist."},
    {"Select in 3D", "In 3D wählen"},
    {"Select on the model: click or drag over it to select faces, islands, vertices or edges (the UV Editor's mode); "
     "Alt removes. The selection shows in both views.",
     "Auf dem Modell auswählen: Klicken oder darüberziehen, um Flächen, Inseln, Vertices oder Kanten "
     "auszuwählen (Modus des UV-Editors); Alt entfernt. Auswahl wird in beiden Ansichten angezeigt."},
    {"Pin", "Anheften"},
    {"Pin the selected UVs: Unfold and Unwrap keep them where they are (P over the UV view).",
     "Ausgewählte UVs anheften: Entfalten und Abwickeln belassen sie dort, wo sie sind (P über der "
     "UV-Ansicht)."},
    {"Unpin", "Lösen"},
    {"Unpin the selected UVs (Alt+P over the UV view).", "Ausgewählte UVs lösen (Alt+P über der UV-Ansicht)."},
    {"Weld", "Verschweißen"},
    {"Weld the selected vertices: where they meet across a seam they become one UV each (the seam goes). W over the "
     "UV view.",
     "Ausgewählte Vertices verschweißen: Wo sie sich über eine Naht hinweg treffen, werden sie "
     "jeweils zu einer UV (die Naht verschwindet). W über der UV-Ansicht."},
    {"Split", "Trennen"},
    {"Split the selection off: the selected edges, or the border of the selected faces, become seams so the faces "
     "move on their own (Y over the UV view).",
     "Auswahl abtrennen: Ausgewählte Kanten oder Rand der ausgewählten Flächen werden zu Nähten, "
     "sodass sich Flächen eigenständig bewegen (Y über der UV-Ansicht)."},
    {"Straighten", "Begradigen"},
    {"Line the selected vertices up on one horizontal or vertical line (an edge loop, a border).",
     "Ausgewählte Vertices auf einer horizontalen oder vertikalen Linie ausrichten (ein Kanten-Loop, "
     "ein Rand)."},
    {"Flip U", "U spiegeln"},
    {"Mirror the selected islands (or all) left to right.",
     "Ausgewählte Inseln (oder alle) von links nach rechts spiegeln."},
    {"Flip V", "V spiegeln"},
    {"Mirror the selected islands (or all) top to bottom.",
     "Ausgewählte Inseln (oder alle) von oben nach unten spiegeln."},
    {"Rotate 90", "90 drehen"},
    {"Turn the selection (or everything) a quarter turn counter-clockwise.",
     "Auswahl (oder alles) um eine Vierteldrehung gegen den Uhrzeigersinn drehen."},
    {"Set", "Zuweisen"},
    {"Scale the selected islands (or all) to the target texel density.",
     "Ausgewählte Inseln (oder alle) auf die Ziel-Texeldichte skalieren."},
    {"Match", "Angleichen"},
    {"Give the selected islands (or all) one texel density: their mean, so their sizes match on the surface.",
     "Ausgewählten Inseln (oder allen) einheitliche Texeldichte zuweisen: ihren Mittelwert, damit "
     "ihre Größen auf der Oberfläche übereinstimmen."},
    {"Pick", "Aufnehmen"},
    {"Take the target texel density from the selected islands (or the whole Part).",
     "Ziel-Texeldichte von ausgewählten Inseln (oder dem gesamten Teil) übernehmen."},
    {"Pack at Density", "Mit Dichte packen"},
    {"Pack at exactly the target texel density, using as many UDIM tiles as it takes (1001, 1002, ..., Columns wide, "
     "then the next row up): every island keeps the same texels per unit across the tiles.",
     "Exakt mit Ziel-Texeldichte packen unter Verwendung so vieler UDIM-Kacheln wie nötig (1001, "
     "1002, ..., Spalten breit, dann nächste Zeile nach oben): Jede Insel behält kachelübergreifend "
     "gleiche Texel pro Einheit."},
    {"Assign to Strip", "Streifen zuweisen"},
    {"Lay the selected islands into the chosen trim sheet strip: turned lengthwise, scaled to the strip's height and "
     "lined up along u. The texture stays put, so the islands pick up the strip's look.",
     "Ausgewählte Inseln im gewählten Trim-Sheet-Streifen platzieren: längs gedreht, auf Streifenhöhe "
     "skaliert und entlang u ausgerichtet. Textur bleibt unverändert, sodass Inseln das Aussehen des "
     "Streifens annehmen."},
    {"Fit the selection (or the whole layout) in the UV view (F over it).",
     "Auswahl (oder gesamtes Layout) in die UV-Ansicht einpassen (F darüber)."},
    {"What the faces show, here and on the model: Islands (a colour each), Stretch (green: true to the surface; "
     "yellow to red: stretched or squashed; magenta: folded over), Density (texel density; blue: fewer texels than "
     "the mean, red: more) or Plain.",
     "Was Flächen hier und auf dem Modell zeigen: Inseln (jeweils eine Farbe), Verzerrung (Grün: "
     "oberflächengetreu; Gelb bis Rot: gedehnt oder gestaucht; Magenta: umgeklappt), Dichte "
     "(Texeldichte; Blau: weniger Texel als Mittelwert, Rot: mehr) oder Einfach."},
    {"Behind the layout: nothing, a checker, or the painted texture (tile 1001).",
     "Hinter dem Layout: Nichts, Schachbrett oder gemalte Textur (Kachel 1001)."},
    {"Colours on the model", "Farben auf dem Modell"},
    {"Show the same colours on the model (islands, stretch, density and the selection), live while you edit.",
     "Dieselben Farben live beim Bearbeiten auf dem Modell anzeigen (Inseln, Verzerrung, Dichte und "
     "Auswahl)."},
    {"Checker", "Schachbrett"},
    {"Checker on the model", "Schachbrett auf dem Modell"},
    {"A checker on the model's UVs (tinted per UDIM tile): squares that stay square mean no stretch.",
     "Schachbrett auf den UVs des Modells (pro UDIM-Kachel getönt): Quadrate, die quadratisch "
     "bleiben, bedeuten keine Verzerrung."},
    {"Click to select (Shift adds, Ctrl removes), drag a box; drag the box handles to move, scale (corners) or rotate "
     "(the knob). Keys over the view: 1-4 modes, A all, Alt+A none, Ctrl+I invert, G / R / S move, rotate, scale (X "
     "/ Y lock an axis, Ctrl snaps), F frame, P / Alt+P pin, W weld, Y split. Wheel zooms, right or middle drag pans.",
     "Klicken zum Auswählen (Shift fügt hinzu, Ctrl entfernt), Rahmen ziehen; an Rahmengriffen ziehen "
     "zum Bewegen, Skalieren (Ecken) oder Drehen (Anfasser). Tasten über der Ansicht: 1-4 Modi, A "
     "alle, Alt+A keine, Ctrl+I invertieren, G / R / S bewegen, rotieren, skalieren (X / Y sperrt "
     "Achse, Ctrl rastet ein), F einpassen, P / Alt+P anheften, W verschweißen, Y trennen. Mausrad "
     "zoomt, Ziehen mit rechter oder mittlerer Maustaste verschiebt."},
    {"Least Stretch: angles and lengths, along the marked seams (the default). Conformal (LSCM): angles only. By Face "
     "Groups: also cuts along the face group borders. Planar: each piece projected flat. Unfold Islands: the current "
     "islands flattened again where they are, keeping pins. Auto Seams: finds its own seams.",
     "Geringste Verzerrung: Winkel und Längen entlang markierter Nähte (Standard). Konform (LSCM): "
     "nur Winkel. Nach Flächengruppen: schneidet auch entlang Flächengruppen-Rändern. Planar: jedes "
     "Stück flach projiziert. Inseln entfalten: aktuelle Inseln wieder an Ort und Stelle geglättet "
     "unter Beibehaltung von Pins. Automatische Nähte: findet eigene Nähte."},
    {"Refine %.0f", "Verfeinern %.0f"},
    {"Refine", "Verfeinern"},
    {"Least-stretch steps after the conformal start: more keeps lengths better (0 = conformal).",
     "Schritte für geringste Verzerrung nach konformem Start: Mehr erhält Längen besser (0 = konform)."},
    {"%.0f deg", "%.0f deg"},
    {"Sharp angle", "Scharfer Winkel"},
    {"Sharp Edges marks the edges whose faces meet at more than this angle.",
     "Scharfe Kanten markiert Kanten, deren Flächen in einem größeren Winkel als diesem "
     "aufeinandertreffen."},
    {"Margin %.0f px", "Abstand %.0f px"},
    {"Margin", "Abstand"},
    {"Texels kept free between islands (half of it at the tile borders), at the texture's size.",
     "Zwischen Inseln freigehaltene Texel (Hälfte davon an Kachelrändern), bei Größe der Textur."},
    {"Columns %.0f", "Spalten %.0f"},
    {"Columns", "Spalten"},
    {"UDIM tiles across (along u, 1001 onwards; ten make a full UDIM row). Packing fills Columns x Rows tiles and "
     "never goes wider, also when it packs at a fixed texel density.",
     "UDIM-Kacheln horizontal (entlang u, ab 1001; zehn ergeben eine volle UDIM-Zeile). Packen füllt "
     "Spalten x Zeilen Kacheln und wird nie breiter, auch wenn mit fester Texeldichte gepackt wird."},
    {"UDIM rows up (along v: 1011 sits above 1001). 10 Columns x 2 Rows fills 1001-1020; more tiles, more texels per "
     "island.",
     "UDIM-Zeilen vertikal (entlang v: 1011 liegt über 1001). 10 Spalten x 2 Zeilen füllt 1001-1020; "
     "mehr Kacheln, mehr Texel pro Insel."},
    {"Turn islands to their smallest box and allow quarter turns, so more fit.",
     "Inseln auf kleinsten Begrenzungsrahmen drehen und Vierteldrehungen erlauben, damit mehr "
     "hineinpassen."},
    {"Equal density", "Gleiche Dichte"},
    {"Scale the islands to one texel density before packing (off: they keep their sizes relative to each other).",
     "Inseln vor dem Packen auf einheitliche Texeldichte skalieren (aus: behalten Größen relativ "
     "zueinander)."},
    {"The texture size densities and margins are measured at (the Part's texture's when it has one).",
     "Texturgröße, bei der Dichten und Abstände gemessen werden (die der Textur des Teils, falls "
     "vorhanden)."},
    {"Target density", "Zieldichte"},
    {"Texels per unit of surface length that Set and Pack at Density give the islands.",
     "Texel pro Einheit der Oberflächenlänge, die Zuweisen und Mit Dichte packen den Inseln zuweisen."},
    {"Strips", "Streifen"},
    {"The sheet's horizontal strips: a count (4 equal strips), heights from the top (0.5,0.25,0.25), or v ranges "
     "(0-0.5;0.5-1). They show over tile 1001.",
     "Horizontale Streifen des Sheets: Anzahl (4 gleiche Streifen), Höhen von oben (0.5,0.25,0.25) "
     "oder v-Bereiche (0-0.5;0.5-1). Werden über Kachel 1001 angezeigt."},
    {"Fit width", "Breite einpassen"},
    {"Squeeze or stretch the row to fill u 0-1 exactly; off keeps the islands' proportions (trims repeat in u).",
     "Zeile stauchen oder strecken, um u 0-1 exakt auszufüllen; aus behält Proportionen der Inseln "
     "bei (Trims wiederholen sich in u)."},
    {"Checker %.0f per tile", "Schachbrett %.0f pro Kachel"},
    {"Paint stays on the model", "Farbe bleibt auf dem Modell"},
    {"When the Part has a painted texture, every UV edit moves the paint with it (re-projected onto the new layout in "
     "the same undo step), so the model looks the same. Off: the texture stays put and the model shows the UVs' new "
     "place on it (what trim sheets want).",
     "Hat das Teil eine gemalte Textur, verschiebt jede UV-Bearbeitung die Bemalung mit (im selben "
     "Rückgängig-Schritt auf das neue Layout reprojiziert), sodass das Modell gleich aussieht. Aus: "
     "Textur bleibt unverändert und Modell zeigt neue Position der UVs darauf (was für Trim-Sheets "
     "gewünscht ist)."},
