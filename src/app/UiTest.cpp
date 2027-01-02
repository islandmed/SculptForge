// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// UI test scripts (.sfui): drive the real interface the way a person does and
// check what it shows. One step per line, '#' starts a comment, quote words
// containing spaces. Items are found by their ImGui label ("Find models",
// "Brush Lab/Save settings" for the one in that window).
//
//   click LABEL / double_click LABEL / right_click LABEL / hover LABEL
//   jump_click LABEL         the pointer jumps onto the item and clicks in the same frame, no hover frame first (a
//                            press in the same batch of events as the move, a tap: ImGui's hover is a frame behind)
//   tier_card new            the first-run tier card again, as on a machine it was never put away on
//   hover_model U V [S]      glide the mouse (no button) to a point on the model (fractions of its on-screen bounds,
//                            snapped onto the sculpt like stroke), e.g. to show the brush cursor
//   hover_window X Y [S]     the same to window fractions (anywhere, e.g. the background)
//   type LABEL TEXT          click a text field and type into it
//   type_here TEXT           type over the text field that is open now (a slider's typed value, after a double-click), no click
//   radial_import FILE       import a radial menu file (from the shots folder if radial_export wrote it there,
//                            otherwise relative to the script), as Import... would
//   radial_export N FILE     export radial menu N (1-based) to FILE in the shots folder, as Export... would
//   key_down KEY / key_up KEY  press a key and keep it down / let go of it (key presses and lets go), e.g. key_down t
//   action ID                run an action as its menu item or shortcut would (e.g. ui.palette.tool)
//   key COMBO                e.g. enter, escape, ctrl+z, ctrl+shift+z, 3, comma, backtick, tab, f3, space, minus,
//                            home, numpad1, ctrl+numpad7, numpad., numpadplus
//   hold MODS                ctrl / shift / alt / ctrl+shift ... or none (for strokes and drags)
//   key_down KEY / key_up KEY  press a key and keep it down over the next steps / let it go (e.g. space)
//   key_repeat KEY [N]       N auto-repeat events (repeat = true) of a key that is down: the OS repeating a held key
//   stroke U0 V0 U1 V1 [S]   brush stroke across the model (fractions of its on-screen bounds)
//   view_drag X0 Y0 X1 Y1 [S]  left-drag in the viewport at window fractions, gliding there first like stroke (same
//                            point twice = a click)
//   drag_frames X0 Y0 X1 Y1 N NAME  left-drag at window fractions in N steps, a shot NAME-0..NAME-N along the way
//   drag X0 Y0 X1 Y1 [S] [release]  left-drag in window fractions (rectangle hide, sliders...); release:
//                            let go of the held modifiers halfway (Alt-drag, release Alt to zoom)
//   drag_item LABEL DX DY [S] [keep] left-drag from the item by DX DY pixels (scrubbing, dragging a tile out);
//                            keep: leave the button down (a check mid-drag), then `release`
//   drag_item_to LABEL TARGET [S] [keep]  left-drag from the item onto the centre of another item (Customize Shelves + Ctrl+Alt held:
//                            drop a palette widget or button on a shelf)
//   drag_shelf_items N       Customize Shelves + Ctrl+Alt held: drag every action off the shelves; each must come off (at least N)
//   wheel_item LABEL X Y      the mouse wheel over the item (over its panel when it is scrolled out of view): X sideways (a trackpad swipe), Y up/down
//   drag_path U0 V0 U1 V1 ... [keep] [S=seconds]   left-drag through the points (fractions of the model's
//                            on-screen bounds; outside 0..1 is the background) with the held modifiers: a lasso,
//                            or a rectangle from the first point to the last. keep: leave the button down
//                            (for a shot mid-drag); `release` lets go, with the modifiers held then
//   release                  release the left button
//   gizmo_drag HANDLE DX DY [S] [keep]  left-drag a Transform gizmo handle by DX DY pixels with the held modifiers (alt: the
//                            gizmo only; shift: snapping). HANDLE: move_x move_y move_z plane_yz plane_xz plane_xy
//                            move_view rotate_x rotate_y rotate_z rotate_view scale_x scale_y scale_z scale_uniform;
//                            keep: leave the button down (a shot mid-drag), then `release`
//   gizmo_hover HANDLE       move the mouse onto a Transform gizmo handle (it lights up, for screenshots); edge_x edge_y edge_z:
//                            the end of All mode's faint edge-on ring about that axis (the status line says why it is no handle)
//   stroke_popup_item ITEM [click] [S]  glide onto an item of the open stroke popup (dots drag_stamp slide_stamp spray
//                            lazy add sub smooth mask select mask_pen mask_lasso mask_rect mask_circle cut_line cut_lasso
//                            cut_rect cut_circle cut_polyline, or outside: just right of the panel); click: press and let go;
//                            pen: with the pen, hovering (its tip taps for click)
//   drag_landmark N DX DY [S] left-drag Make sculptable's face landmark N (0-7, FaceLandmarks order) by DX DY pixels
//   orbit DX DY              right-drag on the background, in pixels (with the held modifiers)
//   axis_click +x|-x|+y|-y|+z|-z  click that end of the axis gizmo in the canvas corner (it snaps to that side view;
//                            again on the end facing you: the opposite side)
//   axis_drag DX DY          left-drag from a spot on the axis gizmo's disc clear of its ends, by DX DY unscaled pixels
//   axis_hover +x|...|-z|disc  rest the pointer on that end of the axis gizmo, or on its disc clear of the ends
//   button_drag middle|right X0 Y0 X1 Y1 [S]  drag with that button in window fractions (with the held modifiers)
//   set_shortcut ACTION KEYS rebind an action as Preferences > Hotkeys does (the key's other action loses it), e.g. set_shortcut view.pan_left J
//   expect_shortcut ACTION KEYS  the action's effective keys, e.g. expect_shortcut view.front Numpad 1
//   expect_popup_keys sub|smooth|mask|select KEYS  the keys the stroke popup's tile shows, e.g. expect_popup_keys sub Ctrl
//   camera YAW PITCH         set the view's angles in degrees (0 0 = the front view), e.g. for guide screenshots
//   brush_size PX            set Size (the brush radius, screen pixels)
//   facegroup_pick N         the Face group brush paints with group N from now on (as Shift+click on it)
//   reset_sliders            Size, Intensity, Colour intensity and Falloff back to their defaults
//   zoom FACTOR / look X Y Z  move the camera FACTOR times closer / turn it about (and look at) the point X Y Z
//   hide_ui 0|1              hide (1) or show (0) every panel and bar: the viewport alone, for clips and beauty shots
//   store_resume             the app comes back to the front (a store build's decision point: the next store answer may close the gate)
//   store_clock DAYS         the device's clock reads DAYS from now (negative: turned back), for the store build's app trial
//                            autosave waits to be restored
//   clear_status             empty the status message in the top bar (store and guide shots: no cut-off "...")
//   camera_distance D        put the camera D model units from the point it looks at (extreme zoom)
//   run COMMANDS             sculptforge-cli commands, e.g. run new_sphere subdivisions=4 ($SCRIPT_DIR: the script's folder)
//   drop FILE                as if FILE were dropped onto the window (relative to the script's folder)
//   drop_library FILE        as if FILE were dropped onto the middle of the Library strip (an SDL drop event there)
//   restart [FILE]           as quitting and starting again, for the preferences, shortcuts and layout: ui.json
//                            is saved (what waits), the defaults come back, then ui.json is read as at the start;
//                            FILE (beside the script) replaces ui.json first (an older version's settings); the
//                            tier card is shown again unless the saved hardware profile put it away
//   env NAME VALUE           set an environment variable; $SCRIPT_DIR is the script's folder, ${OTHER} another variable's value
//   generator_stub SHAPE...  Generate 3D answers from a stub instead of any service (never the network): candidate
//                            N (A first) gets the Nth shape (cycling): sphere cube torus capsule cone, or fail, textoff, nomodel (the free Spaces' real refusal / empty answers); off = the services
//   key_nav_speed X          the pan and zoom key speed (Preferences > Input), 0.1 to 5
//   input_style STYLE        classic, sculptforge (the default), blender or maya, as Preferences > Input sets it
//   set_left_handed 0|1      the Left-handed layout switch (the sides swap)
//   set_nav_drag MOVE GESTURE  Preferences > Navigation's drag gesture for orbit, pan or zoom, e.g. set_nav_drag zoom Shift+Middle (none clears)
//   delete_file PATH         delete a file of the working directory (a test that makes a path go missing, e.g. an added HDRI)
//   copy SRC DST             copy a file or folder (SRC relative to the script's folder, DST to the working
//                            directory), e.g. to stage what another program would write (the Blender bridge);
//                            $LIBRARY in DST (and in env values) is the test's Library library folder; a
//                            Bridge file stored with the fixture header gets the format's bytes back (the
//                            repository never holds them, docs/legal/trademarks.md)
//   support_card first_run [test_mode]   the full membership card's launch decision (Support.h)
//   launch_appeal [start] [starts=N] [supporter] [crash_recent] [new_launch] [test_mode]   the launch appeal (Support.h
//                            kLaunchAppeal): `start` makes the startup decision as a start on a screen would (`test_mode`:
//                            as a UI test, CI or offscreen start does); starts=N picks the copy (N mod 3); `supporter` sets
//                            the member preference; `crash_recent` a crash under half an hour ago; `new_launch` forgets
//                            that it showed (the next launch); days=N the clock N days on. support_card and member_card test the cards it replaces
//                            (they turn it off)
//   member_key test_key=HEX | stored=TEXT | restart   the offline member key (core/MemberKey.h): `test_key` checks keys
//                            against a throwaway public key instead of ours; `stored` sets the saved key text as an edited
//                            preference would; `restart` verifies the saved text again as a start does
//   member_card appeal starts=N      the appeal card's startup check (once per version, from the 2nd start)
//   member_card update_appeal starts=N   the same start after an update: the update moment, then the appeal check
//   member_card restart              the next start: the update moment (owed since the appeal) and the appeal check again
//   member_card MOMENT [days=N] [sculpt_seconds=S]   a good moment for the small membership card (sculpted, render,
//                            updated, challenge, none); member_sign_in ok|fail ends the GitHub sign-in it started
//   hold_busy NAME (the test of wait_idle's own message: that entry of App::backgroundBusy says busy from here on)
//   wait SECONDS / wait_idle [TIMEOUT] (AI requests, thumbnails, update checks and other background jobs; a failure names those that still run) / wait_for LABEL [TIMEOUT]
//   watch_layout S           for S seconds of frames count the frames My Panel's rects (labelled items, its windows) differ from the frame before
//                            (layout_flips) and the frames equal to two frames ago (layout_pingpong); layout_variants / layout_frames; a flip is logged
//   mypanel_resize DX DY [SECONDS] [keep] / resize_window "NAME" DX DY [SECONDS] [keep]   drag the key window's corner / any window's (ImGui name)
//   mypanel_fill N           the first N actions with a shortcut become My Panel buttons (a panel taller than its window)
//   wait_value NAME OP N [TIMEOUT]  wait (real time, default 30 s) until expect_value NAME OP N would pass
//   expect LABEL / expect_not LABEL
//   expect_text TEXT / expect_no_text TEXT   any text drawn this frame contains TEXT
//   expect_clear POPUP ANCHOR                the POPUP item's box does not overlap the ANCHOR item's (popups must not cover what opened them)
//   remember_items NAME SCOPE / expect_same_items NAME SCOPE   the items reachable in the panel SCOPE (its name in the
//                            bar: Alpha, Brush...), kept as NAME, and later the same list: one section in two layouts
//   expect_status TEXT       the status bar message contains TEXT
//   expect_help TEXT         the Ctrl-hover help box shown this frame contains TEXT (hold ctrl, then hover)
//   expect_tooltip TEXT      the plain hover tooltip (no Ctrl; after the hover delay) contains TEXT, e.g. "Size (S)"; polls 5 s.
//                            expect_tooltip none: no tooltip is shown
//   clipboard TEXT           put TEXT on the clipboard (to test pasting, e.g. a brush code)
//   expect_clipboard TEXT    the clipboard contains TEXT (after a copy)
//   click_part NAME [U V [N]] left-click Part NAME in the viewport (with the held modifiers, e.g.
//                            hold alt to select it); U V: fractions of its on-screen bounds; N clicks in a row
//                            (3 = a triple-click; 0 = only point at it, e.g. for a key that acts under the cursor)
//   expect_value pins_count / pin_index:tool.ID / all_tools_more / all_tools_open / temp_shown (the 2027 right panel's pinned Tool sections)
//   expect_value item_x:LABEL / item_y:LABEL (px of the item's top-left, -1 when not drawn; remember it, then compare), item_w / item_h (its size, px)
//   expect_value NAME OP N   triangles, vertices, layers, brushes, masked, masked_pos_x / masked_neg_x (masked on each side of X = 0), hidden, groups, colored,
//                            can_undo, newer_menu_rows (1 while the menu rows added after 0.13.0 show), level_switches (the Level slider's switches), typing (1 while a slider's number is typed), dirty, splats, show_face groups, show_mask, show_micro, show_mesh, wireframe,
//                            detached_panels (in windows of their own), flat_shading (the scene's: 1 Flat), gradient_background (1 Gradient, 0 Flat Colour),
//                            background_r / background_g / background_b (the flat colour, 0-255), part_shading (0 Scene, 1 Smooth, 2 Flat), part_glass (the active Part's transmission), part_glass_ior, part_glass_roughness, glass_drawn, glass_items, glass_thickness, glass_refraction (the scene behind bent: the colour copy was made), glass_refraction_setting (the Performance preference as the view has it), darkest_x@Y,X0,X1 (the window fraction X of the darkest pixel of the last shot's row Y between X0 and X1), row_contrast@Y,X0,X1 (its brightest minus its darkest pixel, 0-255), row_min@Y,X0,X1 (its darkest pixel's brightness),
//                            material (the scene's Lit Sphere index, -1 Studio), part_material (the active Part's own: -2 the scene's, -1 Studio, else its index),
//                            custom_lit spheres (Lit Spheres loaded from images), material_custom (1 when the view uses
//                            one), lit sphere_files (images in the library's Lit Spheres folder),
//                            support_requests (times Support SculptForge was clicked; never opens a browser in tests),
//                            whats_new_open, whats_new_cards, whats_new_tries (What's New and its Try it clicks),
//                            whats_new_more (improvements past its cards), whats_new_scrolled (1 once its cards scrolled),
//                            whats_new_contents / whats_new_expanded (its guide chapter: contents entries, open sections),
//                            custom_brush_active (a custom brush is the active one),
//                            member_card_open / member_card_pending / member_card_verifying / member_signed_in /
//                            supporter (the membership cards, Support.h), member_key_ok / member_key_refused (a genuine
//                            member key verified; the field's refusal showing), plea_blocked (no membership ask at all),
//                            featured_shown / featured_watch_requests (the welcome's featured creator card has an entry; Watch clicks),
//                            model_screen_x / model_screen_y (px of the scene's centre from the canvas's top-left),
//                            last_stroke_x / last_stroke_y (window px of where the last stroke landed; -1: none),
//                            last_stroke_off_centre_px (the same from the free area's middle; -1: none),
//                            model_side_clear (px between the model's projected box and the 3D view's nearer side, < 0: cut off),
//                            quick_tour_outside_px, quick_tour_win_w (the same for the quick tour slide or its waiting bar, and the slide's width), quick_tour_aside_top (the waiting bar is not under another window), welcome_open (the first-run welcome shown), welcome_outside_px (how far its window sticks out of
//                            the screen, 0: inside; a phone screen cut its X and Close off), welcome_bars_covered_px (a tablet: how far it covers the menu bar or shelves), welcome_overflow_px (how far its
//                            content runs past its right edge), new_look_card_open (the one-time
//                            "SculptForge has a new look" card),
//                            generate_candidates (Generate 3D's, waiting for a pick), generated_part (the pick's Part
//                            index, -1 none), high_detail_part (its hidden copy's index, -1 none, -2 shown),
//                            subdiv_levels (the active Part's, 0 none), ai_provenance (the active Part's AI tag: 0 none,
//                            1 generated, 2 sculpting base, 3 reference),
//                            brush_looks (different alpha + stroke looks the brush thumbnails were asked for, #208),
//                            thumbnails_regenerated (brush thumbnails remade by right-click > Regenerate thumbnail),
//                            parts (count), part_thumbnails (Part panel thumbnails rendered), active_part (index, 0 = top), parts_scroll_y (the Parts list's scroll, px), visible_parts,
//                            primitive_fresh (1 while the active Part is still the primitive Append made: its settings show), primitive_segments, open_edges (boundary edges; 0 = closed),
//                            linked_parts (Parts sharing the active one's mesh, #94; 1 = none), part_moved, part_x (its
//                            centre's x in the scene),
//                            boolean_preview (triangles of the Boolean result the view shows in place of its Parts, 0
//                            none), boolean_parts (shown Parts with a Boolean), boolean_blend (the active Part's Boolean blend radius),
//                            boolean_preview_masked (masked vertices of that result: the active Part's mask on it),
//                            boolean_preview_ms (the last preview run's time), boolean_preview_runs (preview runs finished), boolean_preview_raw (1 while
//                            the base is being edited and runs are too slow to follow: the Parts are drawn as they
//                            are), boolean_preview_raw_part (the id of a Part drawn as it is over the last result while
//                            runs are too slow to follow its edit, else 0), boolean_preview_synced (1 while the base is
//                            being sculpted and runs are too slow to follow: the last result shows, with the stroke's
//                            vertices copied into it), boolean_cutters_hidden (the Boolean's cutter Parts the view leaves out: not
//                            drawn, not in the orbit and Frame bounds), scene_min_x / scene_max_x (the scene bounds' x range),
//                            boolean_active_in_result (1 while the active Part is drawn as part of the shown Boolean result, 0 when it draws as itself),
//                            boolean_ghost (1 while the picked cutter is drawn see-through over the shown result: Parts > Boolean > See-through cutter),
//                            panel_preview (triangles of the Make panel preview's panel the view shows, 0 none), panel_ms (the last panel update's
//                            time), panel_updates (panel updates so far), panel_setup_ms (the region, its patch and the hiding at the start of a drag),
//                            extract_preview (1 while an Extract preview waits for Accept), open_edges (edges of
//                            the active Part with one triangle: 0 = watertight), solid_volume (the active Part's
//                            volume with its open borders capped),
//                            gizmo_axis_y_x / _y / _z (the Transform gizmo's Y axis in the scene: the selection's normal in Polygon mode),
//                            poly_mode (Tool > Polygon on), poly_box_from_empty (its Box select from empty space), poly_element (0 Points, 1 Edges, 2 Faces), poly_selected / poly_total
//                            (of that kind), poly_shown (drawn facing the camera), poly_drawn_front / poly_drawn_hidden (the selected elements the overlay drew last frame: facing the camera / dimmed on the far side), poly_hovered (the element under the cursor, -1 none), from_mask_preview / from_mask_drawn / from_mask_takes (the faces the From Mask preview outlines while its button is hovered, 0 otherwise / the ones drawn last frame / the faces From Mask would take now),
//                            poly_ops (operations in the registry), poly_preview (1 while an op's live preview is drawn),
//                            poly_selected_min_edge (the shortest edge of the selected faces, scene units: a sliver check after Inset),
//                            edited_parts (Parts with undo history), user_brushes (brushes in the
//                            user library), library_files (.sfbrush files in it; UI tests get an empty
//                            one in --ui-out/brush-library), ui_config (1 once ui.json is written: the preferences save themselves, or Save Layout),
//                            selection_pressed (a Ctrl+Shift press waits to be a click or a drag), console_open, command_palette_open, customize, shelves_visible,
//                            right_tray_open, left_tray_open, sheet_step / sheet_height (the bottom sheet's step and height, logical px), right_tray_width / left_tray_width / left_shelf_stored (stored, logical px), left_handed, right_tray_drawn_w / left_tray_drawn_w / right_tray_x / left_tray_x (as drawn, logical px), right_tray_shown / left_tray_shown (drawn), shell_narrow, touch_layout, dropdown_clearance (window px under the open drop-down's bottom edge), title_overlaps (top bar widgets over each other), timeline_overlaps (the timeline header's pieces over each other),  timeline_covers_windows (floating windows the Timeline strip is drawn over), menu_rect_changes (the open task menu moved or resized since last read), offscreen_items / offscreen_items@SCOPE (past the window edge; @##render_bridge: that window only), clipped_labels / clipped_labels@SCOPE (controls whose label is wider than they are, e.g. @Extract), hscroll_windows (shown vertical windows wider inside than out), hscrolled_windows (shown windows scrolled sideways), Library_open, guide_open, guide_hits (search results), shelves (1 shown), shelves_hidden (the shelves Tab hid one by one: 1 top, 2 left, 4 right, 8 bottom), shelf_flash_seen (the item just added to a shelf: 1 in sight, 2 behind More / Options / View, 3 not shown), left_tray / right_tray (palettes in
//                            the tray, -1 when closed); OP is == != < <= > >=; N may be $NAME, $NAME*K,
//                            $NAME+K or $NAME-K (see remember)
//                            view_others_marks (the view vs only the active Part shown: pixels off by > 25 grey levels),
//                            micro_live_edge_pixels, then micro_live_edge_off / _off_95 / _off_without (live clusters at their chunks' edges: see the value),
//                            micro_live_ghost_way (how the last frame read the heights beside a chunk: 1 a 2D texture, 0 a buffer texture, -1 not at all),
//                            micro_live_clusters, micro_live_frames, micro_live_uncounted_ms, micro_shading_off (a big undo's shading: clusters that wait; frames the wait took; ms a step's uploads waited, not counted as computing; points not as sent up whole),
//                            micro_live_programs (shader programs for such clusters that have drawn: ready before the first one waits),
//                            view_stale (gh#184: the view vs the same mesh sent up whole again, mean pixel difference 0-255),
//                            view_vs_mark (mean pixel difference to mark_view's view), view_nearer_mark (that, less the same to mark_view other's),
//                            micro_pending_coarse (Focus Detail: tiles whose coarse shading still waits for a frame),
//                            micro_side_dirty_pos/neg and micro_side_shaded_pos/neg (patches a stroke changed / shaded on the x >= 0 / x < 0 side while env SF_MICRO_COUNT_SIDES is 1: #184),
//                            micro_pending_shading (a micro level without Focus Detail: patches whose shading still waits),
//                            micro_widen_deferrals (live strokes' range widens shown a frame late, MicroRenderer::sync),
//                            moved (vertices moved since `snapshot`), moved_max / moved_sum (distance),
//                            moved_raised (the most a vertex rose along its snapshot normal), moved_raised_plane (along the
//                            last stroke's plane or its X mirror, the lesser: a plane cut lays undercuts in the plane), moved_masked (masked vertices that moved), moved_mirror_x (the worst gap between a vertex's move and its X mirror twin's, mirrored: 0 = the move kept X symmetry), mask_soft (vertices partly masked), mask_blur_passes / mask_blur_radius (the last Blur click's passes and their reach),
//                            noise_preview (1 while the Noise window's preview is drawn in place of the active Part),
//                            micro_moved (micro grid points whose height changed since `snapshot`), micro_masked / micro_mask_soft, micro_step
//                            (micro grid points masked at least half / partly),
//                            selection_shown (1 while a rectangle / lasso selection is drawn), selection_x0 / selection_y0 (its first point, window px)
//                            and selection_w / selection_h (from there to the cursor), symmetry_x / symmetry_y / symmetry_z,
//                            symmetry_enabled (0 when the symmetry toggles are greyed out), poly_mirror_items (Polygon mode: the mirror partners drawn dimmer), mesh_mirror_gap_x (the worst gap between a point and its X mirror twin, 0 = symmetric), symmetry_off_plane (1: Symmetry is on and the active Part is off a mirror plane, the Center on origin note),
//                            symmetry_radial (the radial copies, 0 off), radial_axis (0 X, 1 Y, 2 Z), symmetry_local,
//                            symmetry_copies (copies every stroke makes), cursor_copies (brush cursors drawn),
//                            symmetry_pivot_x (local symmetry's centre), local_axes_turned (1: the Part's axes are turned), timeline_top (1: the strip at the top),
//                            timeline_y / axis_gizmo_y (their tops / centre, fractions of the canvas from its top),
//                            timeline_height / library_height (the strips, logical px; 0 not shown), library_tile,
//                            axis_view (the side view named under the axis gizmo: 0-5 = +x +y +z -x -y -z, -1 none),
//                            style_window_min (ImGui's minimum window height, unscaled px: 32 in every look),
//                            style_popup_alpha / style_menu_alpha / style_window_alpha (the look's PopupBg, MenuBarBg and
//                            WindowBg alpha: 1, opaque, in every look),
//                            tablet_mouse_mode (Preferences > Tablet > Mouse mode),
//                            ui_mouse_x / ui_mouse_y (where ImGui sees the pointer), backface_culling, drawn_triangles,
//                            symmetry_line (View > Show symmetry line), symmetry_lines_drawn (mirror planes drawn),
//                            floor_grid (View > Display > Floor grid), floor_grid_drawn (the 3D view drawn once more
//                            now: 1 if it drew the grid), floor_height (the floor's y),
//                            viewport_cursor (the system cursor: 0 arrow, 1 text, 7 hand, 100 crosshair; #73),
//                            panel_drag_scrolls (left / middle drags that scrolled a panel, #100), panel_drag_scroll_y,
//                            drag_cursor (the same, at the end of the last button_drag, before letting go; #88),
//                            accumulate (Brush > Accumulate, this brush's own), smooth_keep_volume (Brush > Smooth keeps volume), stroke_keep_volume (1 when Smooth
//                            dabs keep the volume now: the option, flipped by letting go of Shift mid-stroke),
//                            smooth_group_borders (Brush > Smooth face group borders only, #81),
//                            moved_out (summed movement along the snapshot's normals: > 0 out, < 0 in),
//                            moved_off_stencil (moved vertices that showed off the Stencil's image), stencil_active,
//                            stencil_adjust, stencil_tile, stencil_outside_sculpts, stencil_x / stencil_y / stencil_size (x1000), stencil_angle (degrees),
//                            reference_count, reference_selected, reference_adjust, reference_gpu_kb, reference_x /
//                            reference_y / reference_height / reference_stretch / reference_origin_x..z (x1000, the
//                            selected one), reference_scene, reference_has_image, reference_facing (x1000),
//                            reference_render_r (a 64 px render's mean red: what renders show),
//                            pen_pressure (raw), brush_pressure (after the curve; 1 for the mouse),
//                            stroke_sample_pressure (the last stroke sample's, as its dabs got it),
//                            pen_lost_samples (pressure samples that lost their value), pen_axes_after_motion,
//                            pressure_status (0 no pen yet, 1 on, 2 not detected, 3 not known yet),
//                            stroke_continuous (Stroke > Continuous, 1 on),
//                            stroking (1 while a stroke is open), cursor_x / cursor_y (the brush cursor, pixels),
//                            surface_cursor (1 when the brush ring last drawn lay on the surface, #25),
//                            size_ring_preview / size_ring_px (the ring the S / O pop-up shows where it opened, #138),
//                            front_faces_tag (1 while the brush cursor carries the "Front faces only" tag), smooth_borders_tag (the same for "Smooth face group borders only" on a mesh without face groups), smooth_colour_tag (Shift held in Paint mode),
//                            cursor_ring (1 when the last brush cursor drawn had its ring; 0: the dot only, #88),
//                            hide_ring_while_stroking (Preferences > Cursor, 1 on),
//                            cursor_follows_surface (Preferences > Input, 1 on),
//                            saved_views (View > Views), mask_darkness (0-100), mask_colour_custom (1: a picked Mask colour),
//                            camera_yaw / camera_pitch / camera_roll (degrees), camera_yaw_tenth / camera_pitch_tenth (rounded to 0.1 degree),
//                            camera_up (the view's up vector . world Y), camera_aligned (1 when looking along a world
//                            axis), camera_distance, camera_pan (target offset), flying (1 in Fly navigation),
//                            fly_speed (its speed in view lengths a second * 1000), camera_eye_x_mm / camera_eye_z_mm (the eye, rounded to 0.001);
//                            N may be $NAME or $NAME*K for a value kept by `remember`
//                            paint_layers (paint layers above Base), active_paint_layer (-1 = Base),
//                            paint_layers_visible (those that show), active_paint_layer_opacity (0..1; Base 1) /
//                            active_paint_layer_blend (BlendMode index; Base 0),
//                            paint_mean_r / paint_mean_g / paint_mean_b (mean displayed vertex paint, sRGB 0-255),
//                            paint_rough (how uneven the vertex paint is: the mean distance, sRGB 0-255, between a vertex's colour
//                            and its neighbours' average; Shift with the Paint brush lowers it),
//                            brush_color_r / brush_color_g / brush_color_b (the brush's colour, sRGB 0-255: what C picks)
//                            uvs (1 when the Part has UVs), texture_size (0 = no texture), paint_texture (1 when
//                            painting goes into the texture), paint_mode (1: the Paint brush, colour only),
//                            texture_layers, active_texture_layer,
//                            texture_painted (texels of the texture composite that aren't white),
//                            texture_mean_r / texture_mean_g / texture_mean_b (mean composite, sRGB 0-255),
//                            material_channels (material channels on the texture, base colour not counted),
//                            channel_view (0 = colour, else the solo channel: 1 roughness ... 7 opacity),
//                            brush_channels (bit mask of what the brush paints), roughness_painted / metallic_painted (texels whose
//                            roughness differs from the default), shown_mean_r (mean red the viewport is sent),
//                            layer_channel_<id> (1 when the active texture layer has channel <id> on, e.g. roughness)
//                            auto_uv_running, qremesh_running (QRemesh working in the background),
//                            toast_texts (texts the 3D view's toast has shown),
//                            longest_frame_ms (the longest real time between two frames since the last read; resets),
//                            curves_hidden (curve Parts Hide curve after apply keeps out of this view), curve_reapply_waiting
//                            (1 while a moved curve's stroke waits to follow it),
//                            frame_spike (the longest frame over the median frame since the last read, resets: a slow or loaded
//                            machine moves both, so a bar on it needs no absolute ms; under 8 frames reads 1e6),
//                            time_limit_scale (timeLimit()'s factor: 4 on CI or in a parallel ctest, else 1),
//                            voxel_remesh_running, quick_remesh / remesh_after_stroke (Tool > Remesh, #121), stroke_stretched, remesh_skip_notes,
//                            voxel_keep_groups (Keep Face Groups), refresh_dabs (dabs of the last topology refresh drag), refresh_active,
//                            guide_strength (Guide Strength), retopo_target (Target Quads), guide_strength_on_shelves / target_quads_on_shelves / level_on_shelves, voxel_resolution, voxel_resolution_on_shelves (shelf slots holding its slider), voxel_triangle_estimate (the line under it), voxel_highres_confirm (1 while
//                            the above-512 confirmation is open),
//                            qremesh_guides (guide curves on the active Part), fold_guides (the Fold guides among them), fold_strength / fold_width (Tool > Cloth), qremesh_guide_loops (closed ones),
//                            guides_mode (1 while the QRemesh Guides brush is picked),
//                            quads (quad pairs in the active Part), quad_percent (quads among its polygons)
//                            mask_shape (0 MaskPen, 1 MaskLasso, 2 MaskRect, 7 MaskCircle), hide_shape (1 SelectLasso, 2 SelectRect, 7 SelectCircle, 8 CutCircle), cut_polyline_points, held_tile (the shape the left tray's tiles show while Ctrl / Ctrl+Shift is held: same numbers, -1 none)
//                            subdiv_level (the current subdivision level, 1 = base; 0 without levels), sdiv_levels (0 = none)
//                            antialiasing (Preferences > Performance: 1, 2, 4, 8), view_samples (what the interactive
//                            view draws with now: 1 while Fast Navigation moves a big scene), multithreading (1 on), threads (the shared pool's size), profile_threads (the saved profile's, for the next start),
//                            last_stroke_dabs (dabs of the last finished stroke)
//                            xray (1 on), pbr_view (1 PBR, 0 Lit Sphere), view_resolution (percent), light_yaw / light_pitch (degrees),
//                            light_intensity, light_ambient, render_aspect (Save Render's shape: 0 view, 1 1:1, 2 16:9,
//                            3 9:16, 4 4:3)
//                            dynamic (1 while dynamic topology is on), dynamic_detail (its Detail, 0-100)
//                            last_stroke_dabs (dabs of the last finished stroke), stroke_type (0 Dots, 1 DragRect,
//                            2 DragDot, 3 Spray, 4 LazyMouse), vdms (VDM brush maps), vdm_files (.sfvdm in the library)
//                            z_intensity, smooth_intensity, rgb_intensity (0-100), focal_shift (-100..100), draw_size,
//                            size_popup_open (the S / U / I / O slider), size_knob_x / size_knob_y (its knob, pixels),
//                            size_popup_x0 / _y0 / _x1 / _y1 (its window), size_popup_clear (1: the window does not touch the ring's box, 0: it does, -1: closed),
//                            help_search_broken (synonym targets that no longer exist), help_search_ms (one search, ms x 100), help_search_focus (the QuickMenu box has the cursor), quickmenu_top (the open menu's top edge), help_search_rows / help_search_rows_help (rows in the QuickMenu's and the Help menu's search box),
//                            quickmenu_open, right_click_menu, space_camera, space_held, air_strokes, radial_open / radial_menu (-1 none) / radial_held /
//                            radial_hover / radial_ran (radial menus: open, the menu, held by its key or button, the
//                            slot pointed at, the slot run last), radial_menus, radial_slots_N, stroke_popup_open / stroke_popup_held / stroke_popup_hover / stroke_popup_picked (the stroke popup: items are strokes 0-4, then Add, Sub, Smooth, Mask, Select, then the shapes 10-16), stroke_latch (0 none, 1 Smooth, 2 Mask, 3 Select), stroke_latch_badge (1: the "on, Esc turns it off" label is drawn in the corner of the canvas), invert_toggle, sculpt_mods (the held keys as sculpting reads them: Shift 1, Ctrl 2, Alt 4), lazy_mouse (the Lazy Stroke type),
//                            steady_stroke (Steady Stroke on, any type), steady_lag (px from the pointer to the brush on
//                            its string), steady_catch_up, world_size, world_radius_mm, draw_size_exact (px, unrounded),
//                            precision_active (Shift+Alt mid-stroke), precision_lag (px from the pointer to the brush),
//                            brush_curve_points / brush_curve_half (the current brush's
//                            pressure curve: its points, its value at half pressure x100), brush_curves (brushes with
//                            their own curve), dab_error_px (the last stroke's dab furthest from its cursor
//                            position, projected back), dab_jitter / dab_jitter_raw (its depth wobble with / without
//                            the pick filter, x1000 radii), dabs, pixel_density (2 on a HiDPI screen), input_style (0 classic, 1 SculptForge, 2 Blender), turntable, orbit_lock (0 free, 1 Y, 2 X, 3 Z),
//                            camera_ortho, split_view (0 off, 1 beside, 2 below) / split_active (the pointer's pane, 0 left or top) /
//                            split_lens_first / split_lens_second (0 free, 1 front, 2 right, 3 top) / split_ratio /
//                            split_first_u, split_first_v, split_second_u, split_second_v (a pane's middle, window fractions),
//                            checked@ACTION (1 when the toggle shows on), size_slider_ring (a Size slider's ring: 1 while it drags, then fading),
//                            right_column_clipped (right shelf items past its bottom), right_shelf_changes (frames that folded,
//                            unfolded or resized it; steady = no change), focus_mode and focus_hint_seen (Shift+Tab: every panel out of sight), right_shelf_folded, mask_brush (Blender's Mask brush on), shortcut_conflicts (keys two actions
//                            claim), brush_type (BrushType
//                            index, -1 for a custom brush or Paint), last_dab_x / last_dab_y (window pixels), paint_r, recent_colors (the left shelf's recent paint colours)
//                            gizmo_size / gizmo_line_weight / gizmo_opacity / gizmo_fade_to (percent), gizmo_fade, gizmo_alpha_now (x100), gizmo_radius_px,
//                            gizmo_mode (0 Draw, 1 Move, 2 Scale, 3 Rotate, 4 All), gizmo_hover (handle under the cursor,
//                            0 = none, in gizmo_drag's order from 1), gizmo_falloff, pivot_x / pivot_y / pivot_z, pivot_placed,
//                            insert_mask (0 none, 1 the piece, 2 the original), insert_pivot (0 base, 1 click, 2 centre), insert_new_part, insert_item (the set item the next press places), unmasked (vertices the mask leaves free),
//                            center_x / center_y / center_z and size_x / size_y / size_z (active mesh bounds)
//                            bake_running, baked_maps (maps in the last bake), bake_size, bake_files (files it wrote),
//                            normal_map_preview (1 when the active Part shows its baked normal map)
//                            splat_training (1 while a splat trains), splat_previews (checkpoints shown), splat_train_step,
//                            splat_train_stage (4 done, 5 failed, 6 cancelled), splat_train_psnr, splat_train_prompt
//                            sculptable_running, sculptable_review, sculptable_landmarks (8 when placed),
//                            sculptable_placing (next landmark to click, -1), sculptable_crop, sculptable_crop_height,
//                            show_splats, landmark_x_N / landmark_y_N / landmark_z_N (face landmark N, mesh space)
//                            phone_running (1 while the phone link listens), phone_uploads (uploads under way),
//                            phone_captures (captures received), phone_face_frames, phone_face_fps, phone_recording,
//                            phone_take_frames, phone_ar_version (AR models published), phone_ar_busy
//                            brush_sort / alpha_sort / material_sort / library_sort (0 A-Z, 1 Recent, 2 Pack),
//                            builtin_pack_brushes (built-in brush-pack brushes loaded), alpha_index (0 Round, -1 an image),
//                            alpha_pool_size, alpha_scale_jitter, alpha_position_jitter (the alpha pool and jitter, Alpha palette)
//   (mesh values are the active Part's)
//   snapshot                 remember the active mesh's vertices (for the moved* values)
//   interactive_strokes on|off   strokes as the window runs them: dabs queued and placed per frame, on the stroke thread for big
//                            meshes (SF_BACKGROUND_DABS=1 forces it; set before the app starts, they are read once); off by default
//                            (a UI test otherwise places a stroke's dabs at once). Values: stroke_async, stroke_draining, background_dabs, commands_waiting
//   remember VALUE NAME      keep VALUE's current value as $NAME
//                            (a kept name reads back as a value: expect_value NAME < N)
//   remember_min VALUE NAME  keep the lower of VALUE's current value and $NAME (if kept): the best of several runs, for a time that a
//                            shared runner spikes at random but a real cost shows in every run
//   remember_max NAME N      keep the higher of N (a number, $NAME or $NAME*K) and $NAME (if kept): a bound with a floor
//   run_fails COMMAND ...    run a command that must be refused (bad arguments)
//   python_startup           run the Run at start-up scripts again, as at a launch (app/Python.h)
//   python_startup append TEXT  the same, adding the line TEXT to each script between its check and its run
//   print VALUE              write VALUE's current value to the log (benchmarks: frame_ms)
//   shot NAME                save a screenshot NAME.png (to --ui-out)
//   expect_guide FILE        the User Guide shows FILE ("masking.md", "index.md")
//   Modes and the monkey (UiTestModes.cpp): expect_latched, expect_sculpts, expect_status_not, unlatch, try_action,
//                            maybe_action, click_exit, snapshot_start, undo_all, expect_restored, expect_mesh_valid,
//                            mode_matrix [known=FILE] [ID...], monkey SEED STEPS [COUNT]
//   dump_shortcuts NAME      write every default shortcut as a Markdown table to --ui-out/NAME
//   dump_ui NAME [GOLDEN]    write the interface as JSON to --ui-out/NAME: the palette bar and each palette's menu rows in drawing
//                            order (the label##id of each), the shelves, the trays with their panels open or collapsed, the colour
//                            cells, and the Preferences > Interface values. With GOLDEN (relative to the script) the dump must equal
//                            that file: a Classic default that moved fails; SF_UI_GOLDEN_UPDATE=1 rewrites it (on purpose, reviewed)
//   audit_pins NAME EXCLUDED  open every palette with all its sections, and list each control that can't be dragged onto a shelf or My
//                            Panel ("palette/section/label") in --ui-out/NAME. EXCLUDED (relative to the script) lists the ones that
//                            may not be, "palette/section/label  # reason" per line: a gap not listed fails
//                            (tests/ui/shelf_every_control.sfui)
//   sweep_ids                open every palette with all its sections, then each floating panel (Help, About, Brush Lab, UV
//                            Editor, ...) for a few frames: any two items sharing an ID fail the test, as in every script (the
//                            list is named in the log; SF_ID_CONFLICTS_LIST=1 lists them all and goes on). tests/ui/sweep_ids.sfui
//   action ID                run a registry action as its key, shelf tile or the command palette would
//   dialog_answer PATH|cancel   what the next file or folder dialog answers (none ever opens from a script:
//                            NativeDialog.h; PATH relative to the script, $CWD/... = in the run's folder); values dialogs_requested (dialogs and URLs
//                            asked for so far), dialog_kind (the last: 0 none, 1 open file, 2 save file, 3 open
//                            folder, 4 message box, 5 URL)
//   save_name_sheet DIR|off  saves (Save As, exports) ask their name in the sheet a phone or iPad shows (no system picker there),
//                            writing in DIR inside the shots folder (emptied first); value save_name_open (the sheet is up)
//   answer_dialog PATH|cancel   what the open pack or macro file dialog answers (Install Pack, Save Pack, a
//                            macro's "?"); values: packs_installed, pack_review_open, pack_review_brush, macros,
//                            macro_recording, macro_recorded, macro_confirm_open, macro_ran, macro_one_step ...
// A scripted phone for File > Capture from phone (link/PhoneLink.h), over real HTTP to the link on 127.0.0.1:
//   phone_upload KIND FILE... send files as the capture page does (KIND splat / photo / ply; FILE relative to the
//                            script), in 64 KB chunks with one lost chunk resumed, then finish the capture
//   phone_face NAME=W ... [frames=N]   N face messages (default 5) with these ARKit weights
//   phone_request METHOD PATH STATUS [BODY]   any request with the session token; fails unless the answer has
//                            STATUS (e.g. phone_request POST /api/ar 200 {"scope":"part","size":20})
//   deck_message ok|refused JSON   one message from the Forge Deck page, as its WebRTC channel delivers it (hello, ping,
//                            or ONE command); fails unless the desktop accepts (ok) or refuses (refused) it
// A scripted AI tool for live mode (PanelAiLink.cpp), over the real local socket / pipe (link/AiLink.h):
//   ai_client connect        connect to this window's live-mode endpoint (Preferences > AI > Let AI tools ...)
//   ai_client send JSON      send one message as is (a hello, a code, a tools/call); {resume} in it becomes the last
//                            resume secret the window sent (kept across close, as the attach process keeps it)
//   ai_client expect TEXT [S]   wait until a reply holding TEXT has come (default 10 s)
//   ai_client close          disconnect
//   values: ai_link_unknown_files, ai_link_state (0 off, 1 listening, 2 waiting for approval, 3 connected, 4 asking), ai_client_lines,
//                            undo_ai (1: the next undo step is labelled "AI: ..."), ai_session_allowed (the kinds
//                            of step allowed for this link)
//                            (tools/guide/update_shortcuts.py puts it into docs/guide/shortcuts.md)
//
// Simulated graphics tablet: real SDL3 pen events, each followed by the mouse event SDL 3.2 synthesizes
// from it (SDL_PEN_MOUSEID), in SDL's order (the app ignores those and makes its own, #95). The touch comes before its first pressure sample, as
// with Windows Ink, and every frame carries 4 pen samples (a 240 Hz pen at 60 fps).
//   pen_stroke U0 V0 U1 V1 P0 P1 [eraser] [leave] [tail] [S]   pen stroke across the model with pressure P0 -> P1;
//                            eraser: the eraser end; leave: the pen leaves proximity before lifting; tail: as a real
//                            tablet lifts, the last 8 samples (2 frames) move on a few pixels with the pressure falling to 0
//   pen_drag_item LABEL DX DY P0 P1 [stray X Y] [lost] [S]   pen stroke through the item's centre, DX DY pixels long
//                            (a short one is a tap with a little jitter); stray: as for pen_drag; lost: SDL drops
//                            the pen while it touches (out of proximity without lifting, then sdl_pen_mouse stuck
//                            and a new pen id, as SDL 3.2 on Windows after WM_POINTERCAPTURECHANGED)
//   pen_button N down|up [at X Y]   side button N (1 lower, 2 upper, 3 third) with SDL 3.4's synthesized click;
//                            at: the event carries that position (window fractions) instead of the pen's, as a
//                            stale one does (SDL keeps the last motion's position per pen, 0 0 before the first)
//   pen_move X Y [S]         the same to a point of the window (fractions): a fixed path, whatever the view does
//   view_trace on|off|check|zoom RATIO   on: note the camera's yaw and pitch at every pen_move sample; check: fail unless the view's step
//                            per sample is smooth (no sample's step below 1/RATIO or above RATIO times the median, no step
//                            against its neighbours' direction), ends excluded; zoom: the same for the distance alone, from where it first changes; off stops (the samples stay for check)
//   pen_hover U V [S]        move the hovering pen to a point on the model (drags the view while a
//                            button mapped to rotate / pan / right-click is held)
//   pen_drag X0 Y0 X1 Y1 [stray X Y] [release] [S]   pen tip drag from X0 Y0 to X1 Y1 (window fractions, like drag), e.g.
//                            on the background to rotate the view; stray: a plain mouse event at X Y after every
//                            pen sample, as some tablet drivers send (Ugee on X11, #7)
//   pen_pressure P           a pressure sample from the hovering pen (e.g. a stale value before a stroke)
//   pen_distance D           the pen's hover distance (0: on the tablet); some pens go on sending one while they touch
//   pen_enter U V            the pen comes into range at a point on the model (put down elsewhere, no hover)
//   pen_out                  the pen leaves proximity
//   pen_rest on|off          the pen lies still in range, sending tilt and sub-pixel motion every frame (a Wacom
//                            laid on the tablet); the mouse and trackpad work beside it; touching (pen_press): sub-pixel
//                            motion and pressure, as a pen resting its tip on the tablet
//   pen_press U V [P]        the pen moves to a point on the model and touches down (pressure P, default 0.5), and
//                            stays down until pen_lift
//   pen_press U V P land     the same as a pen without hover lands (an Apple Pencil on most iPads): its first motion there and the
//                            touch come in one frame, straight from wherever it lifted last; still down there (pen_tap ... hold):
//                            its lift comes in that frame too
//   pen_sample U V P         one sample of the touching pen: its motion to a point on the model, then pressure P
//                            (SDL's order on every platform)
//   pen_lift                 the touching pen lifts
//   tablet_plug [NAME]       a tablet plugged in while running (default name: a generic HID mouse); its pen gets
//                            a new id
//   tablet_unplug            ... and unplugged
//   pen_new                  the next pen has a new id, without a device event (Wacom Bridge, eraser on Wayland)
//   click_part NAME U V 1 pen [S]   tap the Part with the pen tip instead (held S seconds)
//   sdl_pen_mouse on|stuck   SDL's mouse events for the pen: on (SDL 3.2's), stuck (none, as after SDL dropped a
//                            touching pen on Windows, #95; the app makes its own)
//   pen_lost                 SDL drops the pen while it touches (WM_POINTERCAPTURECHANGED): it leaves proximity
//                            without lifting, and SDL's pen mouse events stop (sdl_pen_mouse stuck)
//   shell_motion on|off      shelves and trays ease over 0.16 s when they fold (a UI test has it off unless it asks: it samples right after a tap)
//   mouse_steps on|off       off: the mouse's motion carries its position only, no steps of its own (xrel, yrel 0: a
//                            warped or relative pointer)
//   pen_stream ink|huion|kde|kde_pointer|kde_stalled|kde_sparse|right_after|right_first|right_late     ink: the pen's events (and SDL's); huion: the driver also sends mouse events of its own; kde: the pen's lower / upper button is also a right / middle click of the compositor's pointer, which moves with the pen
//                            beside the pen's, a press at each touch whose release never comes; right_after / right_first: the
//                            driver also clicks the right mouse button for a pen side button, after / before the pen's own event
//                            (right_late: with the pen's first motion after it)
//   os_mods none|shift+ctrl+alt+cmd|off [events_only]   the modifiers the system reports are held (pair it with stuck_mods;
//                            off asks the system again; events_only:
//                            only a focus change or the stroke popup closing re-syncs, not each frame (OsModifiers.h)
//   stuck_mods none|shift+ctrl+alt+cmd   SDL's held modifiers set once, with no key-up to come (unlike `hold`, the script's
//                            held keys, which every step applies again)
//   window_focus 1|0         the window gains or loses keyboard focus; mouse_leave: the pointer leaves the window
//                            (another screen); values: focus_frames (1 while focus keeps it drawing), wants_frames (1
//                            while anything keeps the idle loop drawing: input, a job, an animation),
//                            pen_buttons / pen_nav_button / view_dragging (side buttons held, the one driving a view drag, a view drag on), pen_mouse_down, ui_left_down (the panels hold the left button), soft_cursor
//   wheel U V STEPS          the mouse wheel over the model point U V, STEPS notches (positive zooms in)
//   mouse_move U V           a plain mouse (not the pen) moves to a point on the model, e.g. the stray mouse
//                            events Windows Ink sends beside the pen's
//   click_item_twice LABEL DX DY [SLIP [GAP]]  two clicks on the item at DX DY px from its centre: the second GAP seconds (default 0.1)
//                            after the first and SLIP px to the right of it (the hand drifts, a pen's second tap lands beside the first)
//   popup_log on|off         the pop-up log (PopupLog.h) into popup-log.txt beside the shots; on empties it first
//   expect_popup_log TEXT / expect_no_popup_log TEXT   that file contains TEXT
//   click_here [right] [down|up]  click where the mouse is (the press and the release, no move); down or up: only that half
//   mouse_by DX DY           the mouse moves by DX DY pixels from where it is (no button): the S / U pop-up follows it;
//                            in a Fly flight it is the only step that turns the view (other glides carry no relative motion)
//   expect_value size_ring_value (the preview's value: Size px, Falloff -1..1, Intensity 0..1)
//
// Touch (Touch.cpp): fingers as SDL sends them, each step a frame.
//   touch_pinch U V SCALE TWIST DX DY [trackpad] [late]   two fingers about a point on the model, 120 px apart, over
//                            0.4 s: their span grows SCALE times, they turn TWIST degrees (clockwise > 0) and their
//                            midpoint moves DX DY pixels. Touch screen (SDL's mouse events for the first finger too)
//                            or trackpad; late: the first finger lands alone and drags 40 px first (a stroke starts)
//   trackpad_scroll U V POINTS [MOMENTUM] [nofingers] [raw]   a macOS two-finger scroll over the model point U V, as SDL
//                            sends it: two trackpad fingers down, 30 precise wheel events at 120 Hz (two a frame) adding up
//                            to POINTS points (0.1 wheel unit each; + zooms in), the fingers lift, then MOMENTUM (0) events
//                            of the system's decaying momentum; nofingers: no finger events (a Magic Mouse). Precise scroll
//                            is on for it; raw: off (every delta a wheel notch, as before 0.16.18: before/after clips).
//   trackpad_pinch U V SCALE  a macOS trackpad pinch over U V: SDL's pinch begin, 24 updates whose scales multiply to
//                            SCALE (> 1 spreads, zooms in), end; before SDL 3.4 (macOS, Windows builds) two trackpad
//                            fingers spreading SCALE times instead, a Mac's pinch there
//   touch_stroke U0 V0 U1 V1 one finger on the touch screen from one point on the model to another (sculpts)
//   touch_tap "label"        one finger taps an item as it is on screen (no wheel, no scrolling: a finger can't scroll a
//                            window that doesn't drag-scroll; fails when the item is not visible)
//   touch_tap_at X Y         the same at window fractions (0..1): a tap outside a window, on the canvas
//   touch_slide "label" S DX  one finger lands on an item and drags DX px sideways, evenly, over S seconds (a slow drag), and lifts; pen_slide is the same with the pen
//   touch_hold "label" [S [DX [DY]]]  one finger rests still on an item for S seconds (0.8), slides DX DY px if given, and lifts: a long press (ui::TouchPin: the
//                            menu to add it to My Panel or a shelf opens as it lifts). pen_hold is the same with the pen
//   touch_drag_at X0 Y0 X1 Y1  one finger lands at window fractions and swipes to the others over 0.4 s (scrolls a window)
//   touch_tap_welcome_x [DX DY]  a tap on the welcome window's title-bar X (DX DY px off its middle: a finger's 44 px area reaches 20 px each way)
//   finger_nav on|off|auto   Preferences > Input > Fingers navigate, pen sculpts (auto: on once a pen has been seen; resets that)
//   android_back             Android's Back button (SDLK_AC_BACK) down and up
//   window_size W H          the window turns (an iPad held the other way up): resized, then the app is told as on a rotation (a
//                            stroke in flight ends, fingers let go, the view reframed); expect_value window_w, window_h,
//                            tray_sheet (a tray is a bottom sheet: upright narrow window), canvas_height_pct, canvas_height
//   home_indicator PX | off  the shell keeps PX window px clear at the bottom (the iPad's home indicator; the device reads it itself)
//   recovery_card            the Welcome back card (after a crash) with made-up details and a picture of the view; its buttons touch no files
//   crashed                  as a start after a crash: the scene is autosaved, a new sphere replaces it and the card is offered
//   app_background / app_tick / app_finish   the app's own way to the background, autosave tick and quit (UI tests skip them)
//   app_ask_quit             as the window's close button: asks about unsaved work, then would close (value quitting; the test runs on)
//   picture_dab_hold         the next stroke on the picture keeps its last dab waiting until the press after it comes
//   dab_hang N|off           the N-th dab from now on the stroke thread hangs; off: it goes on, and none hangs
//   save_then quit|COMMAND   as Save in that question, at once, and what was to follow it
//   end_stroke_as_panel      as a panel that ends the stroke itself before its work
//   app_foreground           as the app coming back to the front (a store build's decision point)
//   app_destroyed            as Android closing the app's window: what it saves (there the process ends too; here the script goes on)
//   autosave_minutes N       File > Autosave (min), 0 = off
//   restore_autosave         opens the autosave file, to see what it holds
//   ui_language CODE         the interface language, as Preferences > Interface sets it (es, ja, zh-TW ...)
//   recovery_folder DIR      as a start whose settings folder is DIR (a test run's own is empty): its crash autosave is offered
//   safe_area L T R B [GL GR] window px the system covers (camera cut-out, bars, gesture area; GL GR: Android's Back-swipe margins); `safe_area off` clears them
//   expect_value tooltip_shown (a hover tooltip is up: 0 after a finger lifts), brush_ring_drawn (the brush ring is drawn: 0 once a finger lifts)
//   expect_value welcome_text_px (the welcome window's text size, px; >= 14 on a phone)
//   expect_value dismiss_controls / dismiss_reachable / dismiss_min_px / dismiss_outside_px (the dismiss controls drawn now, how many lie whole in the window, the smallest side
//                            of their hit areas: >= 44 on touch_display, and how far one reaches past the window)
//   expect_value touch_fingers (fingers down now), welcome_close_hidden_px / welcome_x_hidden_px (how far the welcome's
//                            Close button / X sit outside the visible part of the window or the safe area, 0: whole),
//                            welcome_scrolled_px (how far its body is scrolled), welcome_scroll_px (content below the fold: Close is only reachable by scrolling when > 0)
//
// Simulated 3Dconnexion SpaceMouse: an SDL virtual joystick with a SpaceMouse Compact's USB ids (256F:C635), six
// axes and two buttons, found and opened by the app as a real one would be (SpaceMouse.cpp, hot-plug included).
//   spacemouse TX TY TZ RX RY RZ [S]   plug it in if needed, hold the cap at these axis values (-1..1, the device's
//                            raw directions) for S seconds (default 0.5), then let go
//   spacemouse_hold TX TY TZ RX RY RZ  hold the cap there until the next spacemouse step (for steps in between,
//                            e.g. a pen stroke while the view turns); spacemouse_hold 0 0 0 0 0 0 lets go
//   spacemouse_button N      press and release button N (1 = left side button, 2 = right)
//   spacemouse_jitter on|off a held cap shivers by one count every other frame, as a hand's does (default on); off holds
//                            the exact value, as a model that never reports its release leaves it
//   spacemouse_echo on|off   while the cap is pushed, the system pointer drifts and the wheel scrolls every frame, as
//                            a SpaceMouse driver does for an app it doesn't know (3DxWare's defaults; fenix 11-06);
//                            scroll: only the wheel, from the cap's first stir (inside the dead zone) and on for a
//                            quarter second after it is let go (stragglers; fenix's slow tilt, 11-06). scroll MS: each
//                            of those last frames also takes MS milliseconds of real time, as on a busy machine
//   spacemouse_unplug        unplug it
//   expect_value spacemouse_connected (1 when the app opened it), spacemouse_moving (1 while it moves the view),
//                            spacemouse_echo (1 while a mouse wheel would be dropped as the driver's echo)
//
// Simulated game controller: an SDL virtual gamepad (Controller.cpp; hot-plug included). BUTTON is an id of
// core/Controller.h without "pad.": south, east, west, north, leftshoulder, dpad_up, start, back, ...
//   gamepad_plug             plug it in (the app opens it); gamepad_unplug unplugs it, letting go of what was held
//   gamepad_press BUTTON     press and let go (the frames between: a tap)
//   gamepad_down BUTTON      press and hold until gamepad_up BUTTON
//   gamepad_trigger left|right V   pull a trigger to V (0..1): a button once past 60 percent
//   expect_value controller_connected (gamepads the app opened), controller_buttons (buttons bound),
//                            controller_held (buttons whose press ran an action and are still down)
//   start_view               the camera as a fresh start has it, then the first frame's fit into the view (a phone's narrow one)
//   ui_scale PERCENT | auto  Preferences > Interface > UI scale (applied live, #87); menu_size PERCENT: its Menu size (0 = Normal); display_scale PERCENT: the display's
//                            content scale changes, with SDL's event (Windows DPI, another monitor); touch_display W H PERCENT [fresh] | off (fresh: the right tray starts folded away, as on a new install): an Android screen of W x H px at that density (Automatic takes the touch path); pixel_density PERCENT: the window's pixel density (Retina; expect_value font_density, glyph_texels: x100); logical_width W: the display scale that makes the window W logical px wide (#105)
//   expect_value reset_backup_file (1 when ui.reset-backup.json exists), ui_state_hash (layout, shortcuts, radial menus and panel windows in use: remember it, reset, undo, compare), saved_layout (1 after Save my layout)
//   expect_value ui_scale (percent built now), font_height (default font, px), frame_height, panel_width (right
//                            shelf, px), title_height, glyphs_missing (glyphs drawn as "?" in the last frame),
//                            glyphs_merged (typed characters taken from other fonts: SF_FALLBACK_FONTS, the system's),
//                            font_atlas_kpx (the font atlas texture, thousands of pixels)
//   expect_value silhouette_empty_pct (% of the free area the shown geometry's projected outline leaves empty on its limiting axis; the
//                            second F aims for ~1), silhouette_clipped_px (px of it outside the free area, 0 = none)
//   expect_value model_top_clear / model_bottom_clear (px between the shown model's projected vertices and the bands
//                            framing keeps it clear of: the open Library, the Sculpt Timeline strip; < 0: under one),
//                            camera_shift_y (the lens shift framing set, x1000; + up), left_shelf_width + colour_cell_min (logical px: the left column, its smallest colour cell), left_column_clipped (left shelf
//                            items past its visible bottom)
//   expect_value weld_count_ready (1 when Merge by Distance's count is for the Part and distance as they are now: a big Part is counted
//                            on a worker once it has been still for a moment),
//   expect_value weld_preview_points (Merge by Distance's orange dots drawn this frame: only while its distance is
//                            dragged or hovered, fading out after)
//   expect_value look (0 Classic, 1 Forge Terminal, 2 Phosphor, 3 Blueprint), shell_layout (0 classic, 1 SculptForge)
#include "ai/Process.h"
#include "app/PopupLog.h"
#include "app/App.h"
#include "app/BooleanPreview.h"
#include "app/OsModifiers.h"
#include "app/Python.h"
#include "app/SoftKeyboard.h"
#include "render/CameraViews.h"
#include "render/MicroRenderer.h"
#include "ai/Http.h"
#include "ai/GradioClient.h"
#include "ai/ImageTo3DService.h"

#ifndef SDL_PEN_INPUT_IN_PROXIMITY
#define SDL_PEN_INPUT_IN_PROXIMITY (1u << 31) // SDL 3.4's flag; older SDL 3 never sets it
#endif
#include "app/Demo.h"
#include "app/NativeDialog.h"
#include "app/HwProfileUi.h"
#include "app/I18n.h"
#include "app/Shell.h"
#include "app/ItemNotes.h"
#include "app/Ui.h"
#include "app/UserGlyphs.h"

#include "core/Project.h"
#include "core/BrushLibrary.h"
#include "core/CloseHoles.h"
#include "core/FaceGroups.h"
#include "core/ForgeSpheres.h"
#include "core/Mannequins.h"
#include "core/ListSort.h"
#include "core/UploadOrder.h"
#include "core/Micro.h"
#include "core/LitSphere.h"
#include "core/PolyOps.h"
#include "core/Multires.h"
#include "core/MicroTiles.h"
#include "core/PerfTrace.h"
#include "core/PictureMemory.h"
#include "core/ExtractMirror.h"
#include "core/PrimitiveKit.h"
#include "core/Primitives.h"
#include "core/Script.h"
#include "core/SelectionSets.h"
#include "core/ThreadPool.h"
#include "core/TierConfig.h"
#include "core/Timeline.h"
#include "io/BridgeProtocol.h"
#include "io/ObjIO.h"
#include "link/AiFiles.h"
#include "link/AiLink.h"
#include "link/HttpServer.h"

#include <imgui_internal.h>

#include <algorithm>
#include <limits>
#include <cstring>
#include <utility>
#include <thread>
#include <mutex>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <vector>

#ifndef SF_STORE_STANDIN
#define SF_STORE_STANDIN 0
#endif

namespace sf {

namespace {

// SF_TAKE_CHECKS: a take that is a test (ui_after_lift_*), not a benchmark: it may open panels, start a still and let the autosave tick.
bool takeChecks() {
    static const bool on = std::getenv("SF_TAKE_CHECKS") != nullptr;
    return on;
}

// Whether a history holds a step that edits something: not one that only added, renamed or deleted a Part (a test asks "was
// anything sculpted", and building the scene with part_append is not that).
bool hasEditStep(const UndoStack& s) {
    for (size_t k = 0; k < s.undoCount(); ++k) {
        const UndoRecord& r = *s.undoStep(k);
        const bool listStep = r.part && !r.part->isTransform && !r.part->isArray && !r.part->isGlass && !r.part->isLitsphere && !r.part->isFollow && !r.part->isOrder && !r.mesh &&
                              r.positions.empty();
        if (!listStep) return true;
    }
    return false;
}

// Calls f(ndc.x, ndc.y) for every vertex of a shown triangle (visible Parts, triangles not hidden), projected by `vp`;
// false when one is behind the eye.
template <class F> bool forShownProjected(const Document& doc, const glm::mat4& vp, F&& f) {
    bool ok = true;
    for (int i = 0; i < doc.partCount(); ++i) {
        if (!doc.parts[size_t(i)].visible) continue;
        const Mesh& m = doc.partMesh(i);
        const glm::mat4 world = vp * doc.parts[size_t(i)].transform;
        for (size_t k = 0; k < m.triangles.size(); ++k) {
            if (m.triangleHidden(uint32_t(k))) continue;
            for (int c = 0; c < 3; ++c) {
                const glm::vec4 p = world * glm::vec4(m.positions[m.triangles[k][c]], 1.0f);
                if (p.w <= 0.0f) ok = false;
                else f(p.x / p.w, p.y / p.w);
            }
        }
    }
    return ok;
}
// mark_view / view_vs_mark / view_nearer_mark: the 3D view as the GPU holds it now (no sync: what the user would see this frame), 480 x 270.
std::vector<uint8_t> gViewMark, gViewMarkOther; // (mark_view, mark_view other)
bool renderLiveView(App& app, std::vector<uint8_t>& out, const Camera& camera, const RenderSettings& settings, Renderer& renderer) {
    (void)app;
    Camera cam = camera;
    cam.aspect = 480.0f / 270.0f;
    std::string error;
    return renderer.renderToImage(cam, 480, 270, settings, out, error);
}

// copy: Bridge files under `dst` stored with the fixture header and name prefix get the format's own bytes back.
void restoreBridgeFixtures(const std::filesystem::path& dst) {
    namespace fs = std::filesystem;
    static constexpr std::string_view kFixtureHeader = "SFBRIDGE FIXTURE HEADER 01", kFixturePrefix = "SFOBJCT_";
    static_assert(kFixtureHeader.size() == sizeof(bridgefile::kHeader) - 1 &&
                  kFixturePrefix.size() == sizeof(bridgefile::kNamePrefix) - 1);
    std::error_code ec;
    std::vector<fs::path> files;
    if (fs::is_regular_file(dst, ec)) files.push_back(dst);
    else
        for (fs::recursive_directory_iterator it(dst, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec)) files.push_back(it->path());
    for (const fs::path& p : files) {
        std::string bytes;
        {
            std::ifstream in(p, std::ios::binary);
            bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        if (bytes.compare(0, kFixtureHeader.size(), kFixtureHeader) != 0) continue;
        bytes.replace(0, kFixtureHeader.size(), bridgefile::kHeader);
        if (const size_t at = bytes.find(kFixturePrefix); at != std::string::npos)
            bytes.replace(at, kFixturePrefix.size(), bridgefile::kNamePrefix);
        std::ofstream(p, std::ios::binary | std::ios::trunc).write(bytes.data(), std::streamsize(bytes.size()));
    }
}

// ai_client: the scripted AI tool's connection and what it has received (a reader thread fills `lines`).
struct AiTestClient {
    link::AiLinkConn conn;
    std::mutex mutex;
    std::vector<std::string> lines;
    std::thread reader;
    std::atomic<bool> stop{false};
    ~AiTestClient() {
        stop = true;
        conn.shutdown();
        if (reader.joinable()) reader.join();
    }
    size_t count() {
        std::lock_guard lock(mutex);
        return lines.size();
    }
    bool received(const std::string& text) {
        std::lock_guard lock(mutex);
        for (const std::string& l : lines)
            if (l.find(text) != std::string::npos) return true;
        return false;
    }
};
std::unique_ptr<AiTestClient> g_aiClient;
std::mutex g_aiResumeMutex;
std::string g_aiResume; // the last resume secret the window sent to ai_client

// Splits a line into words; "double quoted" words may contain spaces.
std::vector<std::string> splitWords(const std::string& line) {
    std::vector<std::string> out;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        if (i >= line.size() || line[i] == '#') break;
        std::string w;
        if (line[i] == '"') {
            ++i;
            while (i < line.size() && line[i] != '"') w += line[i++];
            ++i;
        } else {
            while (i < line.size() && !std::isspace(static_cast<unsigned char>(line[i]))) w += line[i++];
        }
        out.push_back(w);
    }
    return out;
}

// Everything after the first `skip` words, verbatim (for `run` and `type`).
std::string restOf(const std::string& line, int skip) {
    size_t i = 0;
    for (int k = 0; k < skip; ++k) {
        while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        if (i < line.size() && line[i] == '"') {
            i = line.find('"', i + 1);
            i = i == std::string::npos ? line.size() : i + 1;
        } else {
            while (i < line.size() && !std::isspace(static_cast<unsigned char>(line[i]))) ++i;
        }
    }
    while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
    std::string rest = line.substr(i);
    if (rest.size() >= 2 && rest.front() == '"' && rest.back() == '"') rest = rest.substr(1, rest.size() - 2);
    return rest;
}

// "{version}" in an expected text: the version as the window title and the top bar show it ("0.11.13 dev 1a2b3c4").
std::string withVersion(std::string text, const std::string& version) {
    if (const size_t at = text.find("{version}"); at != std::string::npos) text.replace(at, 9, version);
    return text;
}

SDL_Keymod parseMods(const std::string& text, std::string* key = nullptr) {
    SDL_Keymod mods = SDL_KMOD_NONE;
    std::stringstream ss(text);
    std::string part, last;
    while (std::getline(ss, part, '+')) {
        std::string p = part;
        std::transform(p.begin(), p.end(), p.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (p == "ctrl" || p == "control") mods |= SDL_KMOD_LCTRL;
        else if (p == "shift") mods |= SDL_KMOD_LSHIFT;
        else if (p == "alt") mods |= SDL_KMOD_LALT;
        else if (p == "cmd" || p == "gui" || p == "super") mods |= SDL_KMOD_LGUI;
        else last = part;
    }
    if (key) *key = last;
    return mods;
}

template <class T> bool busy(const std::future<T>& f) {
    return f.valid() && f.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
}

bool compare(double a, const std::string& op, double b) {
    if (op == "==") return std::abs(a - b) < 1e-6;
    if (op == "!=") return std::abs(a - b) >= 1e-6;
    if (op == "<") return a < b;
    if (op == "<=") return a <= b;
    if (op == ">") return a > b;
    if (op == ">=") return a >= b;
    return false;
}

// Where the pointer is and what it hovers, for a failure that depends on it (a tooltip that should not be there): the flake
// on shelf_chips_slim (a tray item's tooltip at the folded edge) went unexplained for want of this.
std::string pointerWhere() {
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    char buf[320];
    std::snprintf(buf, sizeof buf, " (pointer at %.0f,%.0f over window \"%s\" [%.0f,%.0f %.0fx%.0f], hovered id %u)", double(g.IO.MousePos.x),
                  double(g.IO.MousePos.y), g.HoveredWindow ? g.HoveredWindow->Name : "none", g.HoveredWindow ? double(g.HoveredWindow->Pos.x) : 0.0,
                  g.HoveredWindow ? double(g.HoveredWindow->Pos.y) : 0.0, g.HoveredWindow ? double(g.HoveredWindow->Size.x) : 0.0,
                  g.HoveredWindow ? double(g.HoveredWindow->Size.y) : 0.0, unsigned(g.HoveredId));
    return buf;
}

std::string notFound(const std::string& label) {
    std::string msg = "no UI item labelled \"" + label + "\"";
    const auto similar = Demo::similarItems(label);
    for (size_t i = 0; i < similar.size(); ++i) msg += (i ? ", \"" : " (similar: \"") + similar[i] + "\"";
    if (!similar.empty()) msg += ")";
    return msg;
}

std::string number(double v) {
    std::ostringstream ss;
    ss << v;
    return ss.str();
}

} // namespace

// (UiTestModes.cpp's generated lines are parsed like the script's own)
std::vector<std::string> splitScriptWords(const std::string& line) { return splitWords(line); }
std::string restOfLine(const std::string& line, int skip) { return restOf(line, skip); }

void Demo::fail(int line, const std::string& message) {
    if (softEnd_ != kNoCase && knownFailure(softEnd_, message)) return; // (a known mode matrix failure: its fix task)
    failures_.push_back(scriptName_ + ":" + std::to_string(line) + ": " + message + (context_.empty() ? "" : " [" + context_ + "]"));
    if (softEnd_ != kNoCase) { // inside a generated case: list it, write its script, go on with the next case
        if (const std::string replay = writeReplay(softEnd_); !replay.empty()) failures_.back() += " (replay: " + replay + ")";
        SDL_Log("FAIL %s", failures_.back().c_str());
        if (!shotDir_.empty()) shotRequest_ = shotDir_ + "/FAIL-" + std::to_string(failures_.size()) + ".png";
        jumpTo(softEnd_);
        return;
    }
    SDL_Log("FAIL %s", failures_.back().c_str());
    app_.pictureHoldOver_ = true, app_.pictureHold_ = 0, app_.layGo(); // (a stroke the script holds: no later step lets it go, and the app would wait for it at its end)
    if (!shotDir_.empty()) shotRequest_ = shotDir_ + "/FAIL-line-" + std::to_string(line) + ".png";
    step_ = steps_.size(); // stop: later steps depend on this one
    // The frame loop still renders one more frame, so the failure screenshot shows the state.
}

void Demo::noteBusy() {
    std::vector<const char*> names;
    app_.backgroundBusy(true, &names);
    const auto now = std::chrono::steady_clock::now();
    decltype(busySince_) next;
    for (const char* n : names) {
        const auto was = std::find_if(busySince_.begin(), busySince_.end(), [&](const auto& b) { return std::strcmp(b.first, n) == 0; });
        next.emplace_back(n, was != busySince_.end() ? was->second : now);
    }
    busySince_ = std::move(next);
}

std::string Demo::busyText() const {
    std::string s;
    const auto now = std::chrono::steady_clock::now();
    for (const auto& [name, since] : busySince_) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "%s%s for %.1f s", s.empty() ? "" : ", ", name, std::chrono::duration<double>(now - since).count());
        s += buf;
        if (std::strcmp(name, "thumbnails") == 0) s += " (" + app_.thumbs_.workLeft() + ")";
    }
    return s.empty() ? "nothing any more" : s;
}

bool Demo::attachVirtualSpaceMouse() {
    if (virtualSpaceMouse_) return true;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN; // (what SDL reports for a real one: it is no gamepad)
    desc.vendor_id = 0x256F; // 3Dconnexion
    desc.product_id = 0xC635; // SpaceMouse Compact: six axes, two side buttons
    desc.naxes = 6;
    desc.nbuttons = 2;
    desc.name = "SpaceMouse Compact (UI test)";
    virtualSpaceMouse_ = SDL_AttachVirtualJoystick(&desc);
    if (!virtualSpaceMouse_) return false;
    virtualSpaceMouseHandle_ = SDL_OpenJoystick(virtualSpaceMouse_); // (the same device the app opens; refcounted)
    if (!virtualSpaceMouseHandle_) {
        SDL_DetachVirtualJoystick(virtualSpaceMouse_);
        virtualSpaceMouse_ = 0;
        return false;
    }
    return true;
}

bool Demo::attachVirtualPad() {
    if (virtualPad_) return true;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD; // (SDL maps a virtual gamepad's buttons and axes in SDL_GamepadButton's order)
    desc.vendor_id = 0x1209;
    desc.product_id = 0x5F01;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Controller (UI test)";
    virtualPad_ = SDL_AttachVirtualJoystick(&desc);
    if (!virtualPad_) return false;
    virtualPadHandle_ = SDL_OpenJoystick(virtualPad_);
    if (!virtualPadHandle_) {
        SDL_DetachVirtualJoystick(virtualPad_);
        virtualPad_ = 0;
        return false;
    }
    for (SDL_GamepadAxis a : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) // triggers rest at their minimum
        SDL_SetJoystickVirtualAxis(virtualPadHandle_, a, -32768);
    return true;
}

void Demo::detachVirtualPad() {
    if (!virtualPad_) return;
    SDL_CloseJoystick(virtualPadHandle_);
    SDL_DetachVirtualJoystick(virtualPad_);
    virtualPad_ = 0;
    virtualPadHandle_ = nullptr;
}

void Demo::detachVirtualSpaceMouse() {
    if (!virtualSpaceMouse_) return;
    SDL_CloseJoystick(virtualSpaceMouseHandle_);
    SDL_DetachVirtualJoystick(virtualSpaceMouse_);
    virtualSpaceMouse_ = 0;
    virtualSpaceMouseHandle_ = nullptr;
    virtualAxes_ = {};
}

double Demo::query(const std::string& name, bool& known) const {
    const Mesh& m = app_.doc_.mesh;
    known = true;
    if (name == "mypanel_entries") return double(app_.layout_.myPanel.size()); // My Panel (PanelMyPanel.cpp)
    if (name == "mypanel_floating") return app_.myPanelFloating_ ? 1.0 : 0.0;
    if (name == "mypanel_free") return app_.layout_.myPanelFree ? 1.0 : 0.0;
    if (name == "mypanel_popup") return app_.layout_.myPanelPopup ? 1.0 : 0.0; // (the setting), and mypanel_popup_open: the popup is showing
    if (name == "mypanel_popup_open") return app_.myPanelFloating_ && app_.myPanelPopup_.active ? 1.0 : 0.0;
    // mypanel_cell@ENTRY: its column * 100 + row in the free grid (-1 no cell), mypanel_cell_col@ / mypanel_cell_row@ each alone.
    if (name.rfind("mypanel_cell", 0) == 0 && name.find('@') != std::string::npos) {
        const auto at = app_.layout_.myPanelCells.find(name.substr(name.find('@') + 1));
        if (at == app_.layout_.myPanelCells.end()) return -1.0;
        const std::string kind = name.substr(0, name.find('@'));
        return kind == "mypanel_cell_col" ? double(at->second.col) : kind == "mypanel_cell_row" ? double(at->second.row) : double(at->second.col * 100 + at->second.row);
    }
    if (name == "layout_flips") return double(layoutFlips_);
    if (name == "layout_variants") return double(layoutSeen_.size());
    if (name == "layout_pingpong") return double(layoutPingPong_);
    if (name == "layout_frames") return double(layoutFrames_);
    if (name == "mypanel_size_w") return double(app_.layout_.myPanelW); // the kept floating size, logical px (0: none kept)
    if (name == "mypanel_size_h") return double(app_.layout_.myPanelH);
    // The "Remove from My Panel" menus drawn in the last frame that drew any: one right-click, one menu (0 once it has closed).
    if (name == "mypanel_menus") return ImGui::GetFrameCount() - app_.myPanelMenusFrame_ <= 2 ? double(app_.myPanelMenus_) : 0.0;
    if (name == "mypanel_floating_h" || name == "mypanel_floating_w") { // the floating panel's size (-1 closed), for a layout that must not wobble
        const ImGuiWindow* w = ImGui::FindWindowByName("###mypanel.floating");
        return !w || !app_.myPanelFloating_ ? -1.0 : std::round(name == "mypanel_floating_h" ? w->Size.y : w->Size.x);
    }
    if (name.rfind("mypanel_at@", 0) == 0) { // mypanel_at@action:geometry.subdivide: its place in My Panel (0 first), -1 not in it
        const auto& list = app_.layout_.myPanel;
        const auto it = std::find(list.begin(), list.end(), name.substr(11));
        return it == list.end() ? -1.0 : double(it - list.begin());
    }
    if (name.rfind("checked@", 0) == 0) { // checked@ACTION: 1 when that toggle shows on (lit), 0 off, -1 no such action
        const Action* a = app_.actions_.find(name.substr(8));
        return !a ? -1.0 : a->checked && a->checked() ? 1.0 : 0.0;
    }
    if (name.rfind("luma@", 0) == 0) { // luma@X,Y: brightness 0-255 of the last shot at window fractions X, Y
        float fx = 0.0f, fy = 0.0f;
        if (std::sscanf(name.c_str() + 5, "%f,%f", &fx, &fy) != 2) {
            known = false;
            return 0.0;
        }
        if (lastShot_.empty()) return -1.0; // (no shot yet)
        const int x = std::clamp(int(fx * float(lastShotW_)), 0, lastShotW_ - 1);
        const int y = std::clamp(int(fy * float(lastShotH_)), 0, lastShotH_ - 1);
        const size_t i = size_t(y) * size_t(lastShotW_) * 4 + size_t(x) * 4;
        // (rows as saved: top first)
        return 0.2126 * lastShot_[i] + 0.7152 * lastShot_[i + 1] + 0.0722 * lastShot_[i + 2];
    }
    if (name.rfind("dark@", 0) == 0) { // dark@X0,Y0,X1,Y1,L: pixels of the last shot in that window-fraction box with brightness under L
        float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f, below = 0.0f;
        if (std::sscanf(name.c_str() + 5, "%f,%f,%f,%f,%f", &x0, &y0, &x1, &y1, &below) != 5) {
            known = false;
            return 0.0;
        }
        if (lastShot_.empty()) return -1.0;
        const int ax = std::clamp(int(std::min(x0, x1) * float(lastShotW_)), 0, lastShotW_ - 1), bx = std::clamp(int(std::max(x0, x1) * float(lastShotW_)), 0, lastShotW_ - 1);
        const int ay = std::clamp(int(std::min(y0, y1) * float(lastShotH_)), 0, lastShotH_ - 1), by = std::clamp(int(std::max(y0, y1) * float(lastShotH_)), 0, lastShotH_ - 1);
        size_t count = 0;
        for (int y = ay; y <= by; ++y)
            for (int x = ax; x <= bx; ++x) {
                const size_t i = size_t(y) * size_t(lastShotW_) * 4 + size_t(x) * 4; // (rows as saved: top first)
                count += 0.2126 * lastShot_[i] + 0.7152 * lastShot_[i + 1] + 0.0722 * lastShot_[i + 2] < double(below);
            }
        return double(count);
    }
    if (name.rfind("darkest_x@", 0) == 0) { // darkest_x@Y,X0,X1: the window fraction X of the darkest pixel of row Y between X0 and X1
        float fy = 0.0f, x0 = 0.0f, x1 = 0.0f;
        if (std::sscanf(name.c_str() + 10, "%f,%f,%f", &fy, &x0, &x1) != 3) {
            known = false;
            return 0.0;
        }
        if (lastShot_.empty()) return -1.0;
        const int y = std::clamp(int(fy * float(lastShotH_)), 0, lastShotH_ - 1);
        const int a = std::clamp(int(x0 * float(lastShotW_)), 0, lastShotW_ - 1), b = std::clamp(int(x1 * float(lastShotW_)), 0, lastShotW_ - 1);
        int best = a;
        double darkest = 1e9;
        for (int x = std::min(a, b); x <= std::max(a, b); ++x) {
            const size_t i = size_t(y) * size_t(lastShotW_) * 4 + size_t(x) * 4;
            const double l = 0.2126 * lastShot_[i] + 0.7152 * lastShot_[i + 1] + 0.0722 * lastShot_[i + 2];
            if (l < darkest) darkest = l, best = x;
        }
        return (double(best) + 0.5) / double(lastShotW_);
    }
    if (name.rfind("row_contrast@", 0) == 0 || name.rfind("row_min@", 0) == 0) { // row_contrast@Y,X0,X1: brightest minus darkest pixel (0-255) of row Y between X0 and X1; row_min@: the darkest
        const bool contrast = name[4] == 'c';
        float fy = 0.0f, x0 = 0.0f, x1 = 0.0f;
        if (std::sscanf(name.c_str() + (contrast ? 13 : 8), "%f,%f,%f", &fy, &x0, &x1) != 3) {
            known = false;
            return 0.0;
        }
        if (lastShot_.empty()) return -1.0;
        const int y = std::clamp(int(fy * float(lastShotH_)), 0, lastShotH_ - 1);
        const int a = std::clamp(int(x0 * float(lastShotW_)), 0, lastShotW_ - 1), b = std::clamp(int(x1 * float(lastShotW_)), 0, lastShotW_ - 1);
        double lo = 1e9, hi = -1e9;
        for (int x = std::min(a, b); x <= std::max(a, b); ++x) {
            const size_t i = size_t(y) * size_t(lastShotW_) * 4 + size_t(x) * 4;
            const double l = 0.2126 * lastShot_[i] + 0.7152 * lastShot_[i + 1] + 0.0722 * lastShot_[i + 2];
            lo = std::min(lo, l), hi = std::max(hi, l);
        }
        return contrast ? hi - lo : lo;
    }
    if (name.rfind("rgb_", 0) == 0 && name.size() > 5 && name[5] == '@') { // rgb_r@X,Y (or _g, _b): that channel 0-255 there
        const int k = name[4] == 'r' ? 0 : name[4] == 'g' ? 1 : name[4] == 'b' ? 2 : -1;
        float fx = 0.0f, fy = 0.0f;
        if (k < 0 || std::sscanf(name.c_str() + 6, "%f,%f", &fx, &fy) != 2) {
            known = false;
            return 0.0;
        }
        if (lastShot_.empty()) return -1.0;
        const int x = std::clamp(int(fx * float(lastShotW_)), 0, lastShotW_ - 1);
        const int y = std::clamp(int(fy * float(lastShotH_)), 0, lastShotH_ - 1);
        return double(lastShot_[size_t(y) * size_t(lastShotW_) * 4 + size_t(x) * 4 + size_t(k)]);
    }
    if (name.rfind("tint@", 0) == 0) { // tint@X0,Y0,X1,Y1: pixels of the last shot there with a hue (channels spread by more than 40)
        float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
        if (std::sscanf(name.c_str() + 5, "%f,%f,%f,%f", &x0, &y0, &x1, &y1) != 4) {
            known = false;
            return 0.0;
        }
        if (lastShot_.empty()) return -1.0;
        const int ax = std::clamp(int(x0 * float(lastShotW_)), 0, lastShotW_ - 1), bx = std::clamp(int(x1 * float(lastShotW_)), ax, lastShotW_);
        const int ay = std::clamp(int(y0 * float(lastShotH_)), 0, lastShotH_ - 1), by = std::clamp(int(y1 * float(lastShotH_)), ay, lastShotH_);
        double n = 0.0;
        for (int y = ay; y < by; ++y)
            for (int x = ax; x < bx; ++x) {
                const uint8_t* px = &lastShot_[size_t(y) * size_t(lastShotW_) * 4 + size_t(x) * 4];
                n += std::max({px[0], px[1], px[2]}) - std::min({px[0], px[1], px[2]}) > 40;
            }
        return n;
    }
    if (name.rfind("edges@", 0) == 0) { // edges@X0,Y0,X1,Y1: mean luma step between neighbouring pixels of the last shot there
        float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
        if (std::sscanf(name.c_str() + 6, "%f,%f,%f,%f", &x0, &y0, &x1, &y1) != 4) {
            known = false;
            return 0.0;
        }
        if (lastShot_.empty()) return -1.0;
        auto luma = [&](int x, int y) {
            const size_t i = size_t(y) * size_t(lastShotW_) * 4 + size_t(x) * 4;
            return 0.2126 * lastShot_[i] + 0.7152 * lastShot_[i + 1] + 0.0722 * lastShot_[i + 2];
        };
        const int ax = std::clamp(int(x0 * float(lastShotW_)), 0, lastShotW_ - 2), bx = std::clamp(int(x1 * float(lastShotW_)), ax + 1, lastShotW_ - 1);
        const int ay = std::clamp(int(y0 * float(lastShotH_)), 0, lastShotH_ - 2), by = std::clamp(int(y1 * float(lastShotH_)), ay + 1, lastShotH_ - 1);
        double sum = 0.0;
        for (int y = ay; y < by; ++y)
            for (int x = ax; x < bx; ++x) sum += std::abs(luma(x + 1, y) - luma(x, y)) + std::abs(luma(x, y + 1) - luma(x, y));
        return sum / double((bx - ax) * (by - ay));
    }
    if (name == "triangles") return double(m.triangleCount());
    if (name == "micro_heights_hash") { // every fine height of the shown Part in one number (a round trip through undo or a file)
        const Mesh& m = app_.displayedMesh();
        uint64_t h = 1469598103934665603ull;
        if (m.micro)
            for (int16_t d : m.micro->disp) h = (h ^ uint16_t(d)) * 1099511628211ull;
        return double(h % 1000000000000ull);
    }
    if (name == "position_sum") { // the active Part's shape in one number (remember it, compare after a round trip)
        double sum = 0.0;
        for (const glm::vec3& p : m.positions) sum += double(p.x) + 3.0 * double(p.y) + 7.0 * double(p.z);
        return sum;
    }
    // Adaptive Detail tiles (core/MicroTiles.h): tiles alive on the active Part's Micro level; delta pages on the GPU.
    if (name == "micro_step") return m.micro ? double(m.micro->step) : -1.0; // (the grid's height unit: grows when a stroke widens it)
    if (name == "micro_tiles") return m.micro && m.micro->tiles ? double(m.micro->tiles->alive()) : 0.0;
    if (name == "micro_tile_pages") return double(app_.renderer_.microTilePages());
    if (name == "micro_widen_deferrals") return double(app_.renderer_.microWidenDeferrals()); // (a stroke's range widen shown a frame late)
    if (name == "micro_pages_shaded") return double(app_.renderer_.microPagesShaded());
    if (name == "micro_pending_coarse") return double(app_.renderer_.microPendingCoarse()); // (Focus Detail: tiles whose coarse shading waits for a frame)
    // Patches a stroke dirtied / shaded on each side of the mesh (x >= 0: pos, x < 0: neg) while env SF_MICRO_COUNT_SIDES is 1 (without Focus Detail)
    if (name == "micro_side_dirty_pos" || name == "micro_side_dirty_neg" || name == "micro_side_shaded_pos" || name == "micro_side_shaded_neg")
        return double(app_.renderer_.microSideCount(name.starts_with("micro_side_shaded"), name.ends_with("neg") ? 1 : 0));
    if (name == "micro_pending_shading") return double(app_.renderer_.microPendingShading()); // (without Focus Detail: pending + stale patches)
    if (name == "full_uploads") return double(app_.renderer_.fullUploads());
    if (name == "vertices") return double(m.vertexCount());
    if (name == "mesh_mark" || name == "mesh_moved") { // mesh_mark keeps the points as they are; mesh_moved: the farthest any has gone since (1/1000 of the model's size)
        static std::vector<glm::vec3> marked;
        if (name == "mesh_mark" || marked.size() != m.positions.size()) return marked = m.positions, 0.0;
        glm::vec3 lo(1e30f), hi(-1e30f);
        float far = 0.0f;
        for (size_t i = 0; i < marked.size(); ++i) {
            lo = glm::min(lo, marked[i]), hi = glm::max(hi, marked[i]);
            far = std::max(far, glm::distance(marked[i], m.positions[i]));
        }
        const double most = 1000.0 * double(far) / double(std::max(glm::distance(lo, hi), 1e-9f));
        SDL_Log("mesh moved %.4f thousandths", most);
        if (far > 0.0f) { // where on the screen: the farthest in each of 48 columns of the view, and the box of all that went over a hundredth of it
            const Camera c = app_.partCamera();
            const glm::mat4 vp = c.projection() * c.view();
            const float wide = app_.canvasRect().w, high = app_.canvasRect().h;
            float col[48] = {}, x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
            size_t moved = 0;
            for (size_t i = 0; i < marked.size(); ++i) {
                const float d = glm::distance(marked[i], m.positions[i]);
                if (d < 0.01f * far) continue;
                const glm::vec4 q = vp * glm::vec4(marked[i], 1.0f);
                const float x = (q.x / q.w * 0.5f + 0.5f) * wide, y = (0.5f - q.y / q.w * 0.5f) * high;
                ++moved, x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
                float& f = col[std::clamp(int(x / wide * 48.0f), 0, 47)];
                f = std::max(f, d);
            }
            std::string line;
            char one[24];
            for (const float f : col) std::snprintf(one, sizeof one, " %.0f", 100.0 * double(f) / double(far)), line += f > 0.0f ? one : " .";
            SDL_Log("mesh moved: %zu points, x %.0f to %.0f, y %.0f to %.0f of %.0f x %.0f; by column (%% of the most):%s", moved, double(x0), double(x1), double(y0), double(y1), double(wide),
                    double(high), line.c_str());
        }
        return most;
    }
    if (name == "picture_strokes") return app_.screenFirstOn() ? 1.0 : 0.0; // the new strokes are on
    if (name == "picture_held_lists_now") return double(PictureWeights::alive());
    if (name == "picture_held_lists") // the most lists of what a mask and hidden faces hold there were at once, each of the whole mesh (PictureWeights)
        return double(PictureWeights::most()) / double(std::max<size_t>(app_.doc_.mesh.vertexCount(), 1) * sizeof(float));
    if (name == "picture_strokes_before") return app_.pictureWhy_.empty() ? 0.0 : 1.0; // the last stroke on a heavy model went the way it did before
    if (name == "picture_press_twins") return double(app_.pictureTwinPresses_); // presses of mirrored strokes that had the mirrored points' list
    if (name == "picture_twins_ready") return app_.pictureStrokes_.empty() && !app_.solverBusy() && app_.pictureTwins_ && app_.pictureTwinsAt_ == app_.doc_.mesh.changeStamp ? 1.0 : 0.0; // that list is there, of the mesh as it stands
    if (name == "picture_strokes_laid") return double(app_.pictureLaid_); // painted on the picture and on the mesh now, since the start
    if (name == "picture_twins_making") return app_.pictureTwinsAhead_.making.valid() ? 1.0 : 0.0; // one is being made aside, or is done and not taken yet
    if (name == "picture_strokes_redone") return double(app_.pictureRedone_); // ... of them, those done again on the mesh at the lay
    if (name == "clay_deep_picture") return double(app_.pictureKeptDeep_); // points of the last stroke laid that Clay found far below its plane and weighs by where: a stroke of the picture
    if (name == "clay_deep_mesh") return double(app_.doc_.sculptor.clayKeptDeep()); // the same, of the brush on the mesh
    if (name == "dabs_thinned") return double(app_.dabsThinned_); // dabs the brush on the mesh left out to keep up with the pointer, since the start
    if (name == "dabs_asked") return double(app_.dabsMade_); // dabs cut from the pointer's way since the start, counted before they are queued (each stroke's first one too, where the solver thread or a picture takes it)
    if (name == "dabs_handed_over") return double(app_.dabsHandedOver_); // ... of them, those that waited until it was settled whether the picture or the mesh takes the stroke
    if (name == "dabs_unaccounted") return double(app_.dabsMade_) - double(app_.dabsThinned_) - double(app_.dabsRun_.load()); // ... not run yet and not left out: 0 once a stroke is laid, below 0 where one ran twice
    if (name == "picture_strokes_not_ahead") return double(app_.pictureLaid_) - double(app_.pictureAheadUsed_.load()); // ... of them, those without a dab laid beside the pen
    if (name == "picture_memory_given_back") return double(app_.pictureGivenBack_.load()); // so often, at rest
    if (name == "picture_dabs_again_ahead") return app_.pictureAhead_ ? double(app_.pictureAhead_->doneAgain()) : 0.0; // dabs of the stroke in hand done again beside the pen by now
    if (name == "picture_strokes_again_ahead") return double(app_.pictureAgainAhead_.load()); // begun on a standing picture and done again beside the pen, all or part
    if (name == "picture_ahead_caught") return double(app_.pictureAheadCaught_); // the mesh was marked while a stroke was laid ahead on it, since the start (App::screenFirstAheadGuard)
    if (name == "mesh_marked_by_hand") return app_.doc_.mesh.topologyDirty = true, 1.0; // as a panel does that sends its Part up whole
    if (name == "mesh_masked_by_hand" || name == "mesh_hidden_by_hand" || name == "mesh_freed_by_hand") { // the mask, or the faces hidden, from a little left of the middle to the right, or none, marked as their commands do
        Mesh& to = app_.doc_.mesh;
        const auto held = [&](uint32_t v) { return to.positions[v].x > -0.25f; };
        if (name != "mesh_hidden_by_hand") {
            to.mask.assign(to.vertexCount(), 0.0f);
            for (uint32_t v = 0; v < uint32_t(to.vertexCount()); ++v) to.mask[v] = name == "mesh_masked_by_hand" && held(v) ? 1.0f : 0.0f, to.markMaskDirty(v);
            if (name == "mesh_freed_by_hand") to.clearMask(), to.clearHidden(), to.facesDirty = true;
        } else {
            to.hidden.assign(to.triangleCount(), 0);
            for (size_t t = 0; t < to.triangleCount(); ++t) to.hidden[t] = held(to.triangles[t][0]) && held(to.triangles[t][1]) && held(to.triangles[t][2]);
            to.facesDirty = true;
        }
        return 1.0;
    }
    if (name == "picture_press_waits") return double(app_.picturePressWaits_); // presses held back for strokes being laid
    if (name == "picture_strokes_waiting") return double(app_.pictureStrokes_.size());
    if (name == "picture_stage_held") return double(app_.pictureStage_.load()); // SF_PICTURE_HOLD: 1 moved, 2 packing, 3 packed, 4 going back, 5 about to move the mesh, 6 not begun, 7 about to say that it is right
    if (name == "mesh_right") return app_.strokeMeshRight() ? 1.0 : 0.0;        // the mesh is right for a stroke the card has not got yet
    if (name == "mesh_right_said") return app_.meshRightSaid() ? 1.0 : 0.0; // ... the word alone, whatever became of the stroke
    if (name == "mesh_reads") return double(app_.meshReads_);                  // SF_MESH_READ: how often it read, was asked to end, was ended
    if (name == "mesh_read_hash") return double(app_.meshReadHash_ % 1000000000000ull); // what it read: mesh_state_hash at that moment
    if (name == "mesh_reads_asked") return double(app_.meshReadsAsked_);
    if (name == "mesh_reads_finished") return double(app_.meshReadsFinished_);
    if (name == "mesh_readers") return double(app_.meshReaders_.count());
    if (name == "picture_goes_back") return !app_.pictureStrokes_.empty() && app_.pictureStrokes_.front()->goesBack ? 1.0 : 0.0; // taken back from the mesh, not through yet
    if (name == "picture_dabs_astray") return double(app_.pictureDabsAstray_); // dabs on the picture that saw the stroke thread's own view and brush
    if (name == "picture_taken_away") return double(app_.pictureTakenAway_.load()); // ... whose picture was dropped while the thread read it
    if (name == "picture_stroke_kept") return app_.pictureStrokeKept() ? 1.0 : 0.0; // the stroke thread keeps one in memory
    if (name == "picture_places_kept") return double(PictureMemory::shared().of(PictureMemory::Kind::Places)); // bytes: where a stroke on a layer found its points, until it is with the renderer
    if (name == "picture_backs") return double(app_.pictureBacks_);            // strokes taken back while they moved the mesh
    if (name == "picture_backs_whole") return double(app_.pictureBacksWhole_); // ... that left it as it was to the bit
    if (name == "picture_strokes_dropped") return double(app_.pictureDropped_); // taken back by Undo before they were on the mesh, since the start
    if (name == "undo_frames_over") return app_.undoFramesOver(); // (SF_UNDO_FRAMES; the log has the rest)
    if (name == "picture_strokes_undone") return double(app_.pictureUndone_.size()); // ... that Redo can bring back
    if (name == "picture_ahead_asked") return double(app_.renderer_.pictureAheadAsked()); // frames asked for to take a picture at rest, since the start: they end
    if (name == "picture_ahead_taken") return double(app_.renderer_.pictureAheadTaken());
    if (name == "picture_near_frames") return double(app_.pictureNearFrames_); // frames in which its memory is being taken as the pen comes near; 0: all there, or none asked for
    if (name == "picture_card_begun") { // 1: the picture taken at rest that a press would find now is wholly begun on the card
        int w = 0, h = 0;
        const size_t number = app_.renderer_.pictureAheadReady(w, h);
        return number && app_.pictureSpare_ && app_.pictureSpare_->ahead == number && app_.pictureCardBegun_ == number && app_.renderer_.pictureBegunPieces() == PictureSurface::kPieces ? 1.0 : 0.0;
    }
    if (name == "picture_card_bytes") return double(app_.renderer_.pictureBytes()); // what pictures hold on the graphics card
    if (name == "picture_mesh_shot") return app_.screenFirstShots_ >= 100 ? 1.0 : 0.0; // (SF_PICTURE_SHOTS: the last stroke's shot of the mesh is written)
    if (name == "view_shot") return app_.viewShotAsked_ = true, 1.0; // (SF_PICTURE_SHOTS)
    if (name == "mesh_points_hash") { // the points alone, every bit
        uint64_t b = 1469598103934665603ull;
        const auto* q = reinterpret_cast<const uint8_t*>(m.positions.data());
        for (size_t i = 0; i < m.positions.size() * sizeof(glm::vec3); ++i) b = (b ^ q[i]) * 1099511628211ull;
        return double(b % 1000000000000ull);
    }
    if (name == "mesh_state_hash") { // positions + normals, every bit (the whole of it in the log: a double holds 53 bits)
        const uint64_t h = App::meshStateHash(m);
        const auto bits = [](const auto& v) { // (points and normals apart: an undo brings every point back, a normal may be worked out anew)
            uint64_t b = 1469598103934665603ull;
            const auto* q = reinterpret_cast<const uint8_t*>(v.data());
            for (size_t i = 0; i < v.size() * sizeof(v[0]); ++i) b = (b ^ q[i]) * 1099511628211ull;
            return static_cast<unsigned long long>(b);
        };
        // off: how many normals differ from two calls ago, and the largest difference (an undo against before the stroke, a redo against after it).
        static std::vector<glm::vec3> before, last;
        size_t off = 0;
        float most = 0.0f;
        if (before.size() == m.normals.size())
            for (size_t i = 0; i < before.size(); ++i)
                if (std::memcmp(&before[i], &m.normals[i], sizeof(glm::vec3)) != 0) ++off, most = std::max(most, glm::distance(before[i], m.normals[i]));
        SDL_Log("mesh state %016llx, undo steps %zu, points %016llx, normals %016llx, off %zu (%.6f)", static_cast<unsigned long long>(h), app_.doc_.undo.undoCount(),
                bits(m.positions), bits(m.normals), off, double(most));
        std::swap(before, last);
        last.assign(m.normals.begin(), m.normals.end());
        return double(h % 1000000000000ull);
    }
    if (name == "head_shape1") return app_.paramHead_.identity.empty() ? 0.0 : double(app_.paramHead_.identity[0]); // (Tool > Parametric Head)
    if (name == "head_feminine") return double(app_.paramHead_.feminine);
    if (name == "head_presets_clipped") // -1: the expression grid is not on screen
        return ImGui::GetFrameCount() - app_.paramHeadPresetsFrame_ > 2 ? -1.0 : double(app_.paramHeadPresetsClipped_);
    if (name == "head_strength") return double(app_.paramHead_.strength);
    if (name == "head_expression_moved") { // the biggest expression slider's size (a named expression sets several)
        double big = 0.0;
        for (float x : app_.paramHead_.expression) big = std::max(big, double(std::abs(x)));
        return big;
    }
    if (name == "layers") return double(m.layers.size());
    if (name == "brushes") return double(app_.doc_.brushes.size());
    if (name == "colored") return m.hasColors() ? 1.0 : 0.0;
    if (name == "paint_layers") return double(m.paintLayers.size());
    if (name == "active_paint_layer") return m.paintLayers.empty() ? -1.0 : double(m.activePaintLayer);
    if (name == "paint_layers_visible") { // layers above Base that show (the Color palette's list and Tool > Paint Layers)
        double n = 0.0;
        for (const PaintLayer& l : m.paintLayers) n += l.visible ? 1.0 : 0.0;
        return n;
    }
    if (name == "active_paint_layer_opacity" || name == "active_paint_layer_blend") { // 0..1 / the BlendMode index; Base 1 / 0
        const bool on = !m.paintLayers.empty() && m.activePaintLayer >= 0 && m.activePaintLayer < int(m.paintLayers.size());
        const PaintLayer* l = on ? &m.paintLayers[size_t(m.activePaintLayer)] : nullptr;
        if (name == "active_paint_layer_blend") return l ? double(int(l->blend)) : 0.0;
        return l ? double(l->opacity) : 1.0;
    }
    if (name == "paint_mean_r" || name == "paint_mean_g" || name == "paint_mean_b") {
        if (!m.hasColors()) return 255.0;
        const int k = name.back() == 'r' ? 0 : name.back() == 'g' ? 1 : 2;
        double sum = 0.0;
        for (const glm::vec3& c : m.colors) sum += double(linearToSrgb(c)[k]);
        return 255.0 * sum / double(m.colors.size());
    }
    if (name == "paint_rough") {
        if (!m.hasColors()) return 0.0;
        double sum = 0.0;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) {
            const auto ring = m.neighbors(v);
            if (ring.empty()) continue;
            glm::vec3 avg(0.0f);
            for (uint32_t u : ring) avg += linearToSrgb(m.colors[u]);
            sum += double(glm::distance(linearToSrgb(m.colors[v]), avg / float(ring.size())));
        }
        return 255.0 * sum / double(m.vertexCount());
    }
    if (name == "brush_color_r" || name == "brush_color_g" || name == "brush_color_b")
        return std::round(255.0f * linearToSrgb(app_.doc_.paintColor)[name.back() == 'r' ? 0 : name.back() == 'g' ? 1 : 2]);
    if (name == "uvs") return m.hasUvs() ? 1.0 : 0.0;
    if (name == "subdiv_level") return subdivLevelCount(m) ? double(subdivCurrentLevel(m) + 1) : 0.0;
    if (name == "sdiv_levels") return double(subdivLevelCount(m));
    if (name == "antialiasing") return double(app_.uiPrefs_.antialiasing);
    if (name == "view_samples") return double(app_.perf_.samplesWanted);
    if (name == "frames_measured") return app_.hwProfile_ ? double(app_.hwProfile_->framesMeasured) : -1.0; // (for the frame governor)
    if (name == "frames_left_out") return app_.hwProfile_ ? double(app_.hwProfile_->framesLeftOut) : -1.0;  // (no view drawn: the picture under a stroke)
    if (name == "multithreading") return ThreadPool::shared().serial() ? 0.0 : 1.0;
    if (name == "threads") return double(ThreadPool::shared().threads()); // the shared pool's size now (workers + the caller)
    if (name == "predictive_strokes") return app_.predictiveStrokes() ? 1.0 : 0.0;
    if (name == "live_move") return app_.liveMoveEnabled() ? 1.0 : 0.0;
    if (name == "keep_strokes_editable") return app_.uiPrefs_.keepStrokesEditable ? 1.0 : 0.0;
    if (name == "background_preview") return app_.uiPrefs_.backgroundPreview ? 1.0 : 0.0;
    if (name == "fast_upload") return app_.uiPrefs_.fastUpload ? 1.0 : 0.0;
    if (name == "fast_big_brushes") return app_.fastBigBrushes() ? 1.0 : 0.0;
    if (name == "perf_trial") return app_.uiPrefs_.perfTrial.any() ? 1.0 : 0.0;           // settings on trial (PerfSafety.h)
    if (name == "perf_rolled_back") return app_.uiPrefs_.perfRolledBack.any() ? 1.0 : 0.0; // turned back off by the last start
    if (name == "perf_asleep") return app_.uiPrefs_.perfSessionAsleep ? 1.0 : 0.0;
    if (name == "perf_rollback_note_open") return app_.perfRollbackNoteOpen_ ? 1.0 : 0.0;
    if (name == "perf_guard_off") return app_.perfGuardOff_.any() ? 1.0 : 0.0;             // on in the settings, off for now
    if (name == "live_move_active") return app_.liveMove_.active ? 1.0 : 0.0; // (a Move drag drawn by the GPU)
    if (name == "move_set_waiting") return app_.moveSet_.waiting ? 1.0 : 0.0; // (Visible surface only: which points it sees is still being worked out)
    if (name == "move_set_cursor") return app_.moveSetShown_ ? 1.0 : 0.0;     // (... and the pointer shows it)
    if (name == "live_move_laid") return app_.liveMove_.active && app_.liveMove_.laid ? 1.0 : 0.0; // (... and the mesh has it already: its points are on their way to the card)
    if (name == "move_early") return app_.moveSet_.waiting && app_.moveSet_.early ? 1.0 : 0.0; // (... its points still being collected)
    if (name == "live_move_formula") return app_.liveMove_.active && app_.grabField_.formula ? 1.0 : 0.0; // (... from the falloff's formula, no list of weights)
    if (name == "card_keeps") return app_.renderer_.cardKeeps() ? 1.0 : 0.0; // a drag on the card whose whole steps are worked out once
    if (name == "card_room_wanted") { // the room for that is still to be taken, at rest
        if (!app_.testPicture_) app_.cardAheadSoon(), app_.benchmarkDrawMs(0); // (as stroke_programs_wanted)
        return app_.renderer_.cardWantsFrame() ? 1.0 : 0.0;
    }
    if (name == "card_beside_mb") return double(app_.renderer_.cardBesideBytes()) / 1048576.0; // ... and for a drag that begins behind another
    if (name == "behind_on") return app_.behind_.shown ? 1.0 : 0.0;   // a drag is shown over the last one, which the mesh may not have yet
    if (name == "behind_shown") return double(app_.behindShown_);     // ... so many were
    if (name == "card_room_mb") return double(app_.renderer_.cardKeptBytes()) / 1048576.0;
    if (name == "mesh_dirty") return app_.doc_.mesh.dirty() ? 1.0 : 0.0; // (points the card has not been given yet)
    if (name == "live_move_on_mesh") return app_.liveMove_.active && app_.liveMove_.steps ? double(app_.liveMove_.onMesh) : 0.0; // (... so many more are on the mesh already)
    if (name == "live_move_still") return app_.grabStill_ ? 1.0 : 0.0; // (the last Move found nothing under the brush that may move)
    if (name == "live_move_unpacked") return double(app_.roundsUnpacked_); // (rounds so far whose packing the lift broke off)
    if (name == "live_move_pieces") return app_.liveMove_.active && app_.liveMove_.steps ? double(app_.liveMove_.run.count()) : 0.0; // (... a drag of so many steps)
    if (name == "live_move_pull") return glm::length(app_.liveMove_.delta); // (how far it is pulled in the picture; the mesh has it once the pen lifts)
    if (name == "last_stroke_dabs") return double(app_.perf_.lastStroke.dabs);
    if (name == "texture_size") return hasTexture(m) ? double(m.texture->width) : 0.0;
    if (name == "paint_texture") return paintsTexture(m) ? 1.0 : 0.0;
    if (name == "paint_mode") return app_.paintMode_ ? 1.0 : 0.0;
    if (name == "texture_layers") return hasTexture(m) ? double(m.texture->layers.size()) : 0.0;
    if (name == "active_texture_layer") return hasTexture(m) && !m.texture->layers.empty() ? double(m.texture->activeLayer) : -1.0;
    if (name == "auto_uv_running") return app_.autoUv_ ? 1.0 : 0.0;
    if (name == "boolean_make_running") return app_.booleanMake_ ? 1.0 : 0.0; // Make Boolean Mesh with a blend, on its worker
    if (name == "curves_hidden") {
        int n = 0;
        for (int i = 0; i < app_.doc_.partCount(); ++i) n += app_.curveHiddenInView(i);
        return double(n);
    }
    if (name == "curve_reapply_waiting") return app_.curveReapply_.curve ? 1.0 : 0.0;
    if (name == "picture_dabs_waiting") return double(app_.dabQueue_.size());
    if (name == "picture_drain_worst_dabs") return std::exchange(app_.pictureDrainWorstDabs_, 0); // since the last read (it resets)
    if (name == "picture_waiting_shown") return !app_.pictureWaiting_.empty() && app_.renderer_.showsWaiting(app_.doc_.meshKey(app_.doc_.activePart)) ? 1.0 : 0.0; // the last frame drew the strokes the mesh lacks
    if (name == "picture_drain_worst_ms") return std::exchange(app_.pictureDrainWorstMs_, 0.0); // since the last read (it resets)
    if (name == "longest_frame_ms") return std::exchange(longestFrameMs_, 0.0); // since the last read (it resets)
    if (name == "frame_spike") { // the longest frame over the run's own median frame, since the last read (it resets)
        std::vector<float> ms = std::exchange(frameMs_, {});
        if (ms.size() < 8) return 1e6; // too few frames to judge: a main thread stuck for the whole window
        const float longest = *std::max_element(ms.begin(), ms.end());
        std::nth_element(ms.begin(), ms.begin() + ms.size() / 2, ms.end());
        return double(longest) / std::max(1.0f, ms[ms.size() / 2]);
    }
    if (name == "time_limit_scale") { // timeLimit()'s factor (tests/TestHarness.h): 4 on CI and in a parallel ctest
        if (const char* strict = std::getenv("SF_BENCH_LIMITS"); strict && std::string(strict) == "1") return 1.0;
        if (std::getenv("CI") || std::getenv("GITHUB_ACTIONS")) return 4.0;
        const char* scale = std::getenv("SF_TIME_LIMIT_SCALE");
        return std::max(1.0, scale ? std::atof(scale) : 1.0);
    }
    if (const double v = app_.bakeTestValue(name); !std::isnan(v)) return v;
    if (const double v = app_.uvEditorTestValue(name); !std::isnan(v)) return v;
    if (const double v = app_.garmentTestValue(name); !std::isnan(v)) return v;
    if (const double v = app_.pbrTestValue(name); !std::isnan(v)) return v; // material_channels, channel_view, ...
    if (const double v = app_.splatTrainTestValue(name); !std::isnan(v)) return v; // splat_training, ...
    if (const double v = app_.renderBridgeTestValue(name); !std::isnan(v)) return v; // render_bridge_state, ...
    if (const double v = app_.stillRenderTestValue(name); !std::isnan(v)) return v; // still_state, ...
    if (const double v = app_.turntableTestValue(name); !std::isnan(v)) return v;    // turntable_running, ...
    if (const double v = app_.sculptableTestValue(name); !std::isnan(v)) return v;
    if (const double v = app_.autoMaskTestValue(name); !std::isnan(v)) return v; // auto_mask_cavity, ...
    if (name == "qremesh_running") return app_.qremesh_ ? 1.0 : 0.0;
    if (name == "qremesh_note") return app_.qremeshNote_.empty() ? 0.0 : app_.qremeshNoteBad_ ? 1.0 : 2.0; // (1: why the last one gave nothing; 2: a remark on its result)
    if (name == "voxel_remesh_running") return app_.voxelRemesh_ ? 1.0 : 0.0;
    if (name == "voxel_keep_groups") return app_.voxelKeepGroups_ ? 1.0 : 0.0;
    if (name == "refresh_dabs") return double(app_.lastRefreshDabs_); // the last topology refresh gesture's dabs
    if (name == "refresh_active") return app_.drag_ == App::Drag::RefreshTopology ? 1.0 : 0.0;
    if (name == "voxel_resolution") return double(app_.voxelResolution_);
    if (name == "retopo_target") return double(app_.retopo_.target);
    if (name == "guide_strength") return double(app_.curvesStrength_);
    if (name == "sdiv_slider") return double(app_.sdivSlider_);
    if (name == "voxel_triangle_estimate") return double(app_.voxelEstimate().triangles);
    if (name == "voxel_highres_confirm") return app_.voxelHighResConfirm_.open && !app_.voxelHighResConfirm_.swap ? 1.0 : 0.0;
    if (name == "voxel_swap_confirm") return app_.voxelHighResConfirm_.open && app_.voxelHighResConfirm_.swap ? 1.0 : 0.0;
    if (name == "autosave_late") return double(app_.autosaveLate_);
    if (name == "autosave_amid") return app_.autosaveAmid_ ? 1.0 : 0.0;
    if (name == "autosave_written") return app_.autosaveWritten_ ? 1.0 : 0.0;
    if (name == "quick_remesh") return app_.quickRemeshOn() ? 1.0 : 0.0;
    if (name == "remesh_after_stroke") return app_.uiPrefs_.remeshAfterStroke ? 1.0 : 0.0;
    if (name == "stroke_stretched") return double(app_.lastStrokeStretched_);
    if (name == "remesh_skip_notes") return double(app_.remeshSkipNoted_.size()); // Remesh after each stroke told why (once per Part and reason)
    if (name == "qremesh_guides") return double(app_.doc_.qremeshGuides.size());
    if (name == "selection_sets") return m.selectionSets ? double(m.selectionSets->sets.size()) : 0.0;
    // Skeleton and Pose (core/Skeleton.h, PanelSkeleton.cpp): joints of the active Part's skeleton (0: none), whether it is
    // posed, the selected joint, Pose joints on.
    if (name == "skeleton_joints") return skinFits(m) ? double(m.skin->skeleton->joints.size()) : 0.0;
    if (name == "skeleton_posed") return skinFits(m) && !m.skin->atBind() ? 1.0 : 0.0;
    if (name == "skeleton_joint") return double(app_.skel_.joint);
    if (name == "skeleton_bind_symmetry") return app_.skel_.bindSymmetry && skinFits(m) && !m.skin->atBind() ? 1.0 : 0.0;
    if (name == "bind_symmetry_active") return app_.symmetry_.bind && app_.bindMirror_ ? 1.0 : 0.0; // (what the strokes use: set as the cursor or a stroke refreshes it)
    if (name == "skeleton_posing") return app_.skeletonPosing() ? 1.0 : 0.0;
    if (name == "morph_target") return m.selectionSets && !m.selectionSets->morphTarget.empty() ? 1.0 : 0.0;
    if (name == "morph_brush") return app_.brush_ == BrushType::Morph && app_.doc_.activeBrush < 0 ? 1.0 : 0.0;
    if (name == "qremesh_guide_loops") {
        size_t n = 0;
        for (const QRemeshGuide& g : app_.doc_.qremeshGuides) n += g.closed;
        return double(n);
    }
    if (name == "guides_mode") return app_.guidesMode_ ? 1.0 : 0.0;
    if (name == "facegroup_mode") return app_.faceGroupMode_ ? 1.0 : 0.0; // the Face group brush (PanelFaceGroupBrush.cpp)
    if (name == "facegroup_current") return double(app_.faceGroupCurrent_); // the picked group, or the one the last stroke made
    if (name == "facegroup_shown") return double(app_.faceGroupShown()); // the group the next stroke paints (the brush card's colour)
    if (name == "facegroup_new_per_stroke") return app_.faceGroupNewPerStroke_ ? 1.0 : 0.0;
    if (name == "group_errors") // the active Part's group buffer on the GPU against its face groups (Renderer::groupErrors)
        return double(app_.renderer_.groupErrors(app_.doc_.parts[size_t(app_.doc_.activePart)].id, app_.displayedMesh()));
    if (name == "face_uploads") return double(app_.renderer_.faceUploads(app_.doc_.parts[size_t(app_.doc_.activePart)].id));
    if (name == "group_bits") return double(app_.renderer_.groupBits(app_.doc_.parts[size_t(app_.doc_.activePart)].id));
    if (name == "group_updates") return double(app_.renderer_.groupUpdates(app_.doc_.parts[size_t(app_.doc_.activePart)].id));
    if (name == "triangles_mod_chunk") return double(app_.doc_.mesh.triangleCount() % UploadOrder::kChunkTriangles);
    if (name == "facegroup_of_triangle_0") return double(app_.doc_.mesh.facegroupAt(0));
    if (name == "edges_mode") return app_.edgesMode_ ? 1.0 : 0.0; // Geometry > Edges (PanelEdges.cpp)
    if (name == "edges_selected") return double(app_.doc_.edgeSelection.count);
    if (name == "edges_total") return app_.doc_.edgeSelection.topo ? double(app_.doc_.edgeSelection.topo->edgeCount()) : 0.0;
    if (name == "edges_creased")
        return app_.doc_.edgeSelection.topo ? double(edgeCreasedCount(app_.doc_.mesh, *app_.doc_.edgeSelection.topo)) : 0.0;
    if (name == "edges_shown") {
        size_t n = 0;
        for (uint8_t v : app_.edgeOverlay_.visible) n += v;
        return double(n);
    }
    // Polygon mode (Tool > Polygon, PanelPolygon.cpp, core/PolyMode.h)
    if (name == "poly_mode") return app_.polyMode_ ? 1.0 : 0.0;
    if (name == "poly_box_from_empty") return app_.uiPrefs_.polyBoxFromEmpty ? 1.0 : 0.0; // Tool > Polygon > Box select from empty space
    if (name == "poly_element") return double(int(app_.doc_.polySelection.element)); // 0 Points, 1 Edges, 2 Faces
    if (name == "poly_selected") return double(app_.doc_.polySelection.count());
    if (name == "gizmo_axis_y_x" || name == "gizmo_axis_y_y" || name == "gizmo_axis_y_z") // the gizmo's Y axis in the scene
        return double(app_.gizmoRestFrame()[1][name.back() - 'x']);
    if (name == "poly_total") return app_.doc_.polySelection.topo ? double(app_.doc_.polySelection.total(m)) : 0.0;
    if (name == "poly_shown") {
        size_t n = 0;
        for (uint8_t v : app_.polyOverlay_.visible) n += v;
        return double(n);
    }
    // The selected elements the overlay drew last frame: facing the camera, and on the far side (dimmer; Show hidden selection)
    if (name == "poly_drawn_front") return double(app_.polyOverlay_.drawnFront);
    if (name == "poly_drawn_hidden") return double(app_.polyOverlay_.drawnHidden);
    if (name == "poly_hovered") return app_.polyOverlay_.hovered == ~0u ? -1.0 : double(app_.polyOverlay_.hovered);
    // From Mask preview (PanelFaceGroups.cpp): the polygons it would take (0 unless a From Mask button is hovered), the ones drawn last frame, and what the command takes now
    if (name == "from_mask_preview")
        return ImGui::GetFrameCount() - app_.fromMaskPreview_.hotFrame <= 1 ? double(app_.fromMaskPreview_.faces) : 0.0;
    if (name == "from_mask_drawn") return double(app_.fromMaskPreview_.drawn);
    if (name == "from_mask_takes") {
        size_t n = 0;
        for (uint32_t t : trianglesFromMask(m)) {
            const uint32_t u = m.quadPartnerAt(t);
            if (u == Mesh::kNoQuad || t < u || m.triangleHidden(u)) ++n;
        }
        return double(n);
    }
    if (name == "poly_ops") return double(PolyOpRegistry::instance().all().size());
    if (name == "poly_preview") return app_.polyOverlay_.previewOk ? 1.0 : 0.0;
    // Symmetry in Polygon mode: the mirror partners the overlay draws dimmer (not selected themselves), and how far the mesh is from
    // its own X mirror image (the worst distance from a point to the nearest point at its mirrored place; 0 = symmetric; the
    // mesh is read in full up to 6000 points, 0 beyond).
    if (name == "poly_mirror_items") return double(app_.polyOverlay_.items.size() - std::min(app_.polyOverlay_.mirrorFrom, app_.polyOverlay_.items.size()));
    if (name == "mesh_mirror_gap_x") {
        if (m.vertexCount() > 6000) return 0.0;
        float worst = 0.0f;
        for (const glm::vec3& p : m.positions) {
            float best = 1e9f;
            for (const glm::vec3& q : m.positions) best = std::min(best, glm::length(q - glm::vec3(-p.x, p.y, p.z)));
            worst = std::max(worst, best);
        }
        return double(worst);
    }
    if (name == "poly_selected_min_edge") { // the shortest polygon edge of the selected faces (quad diagonals skipped), scene units; 0 with none
        const std::vector<uint8_t>& faces = app_.doc_.polySelection.faces;
        double best = std::numeric_limits<double>::infinity();
        for (uint32_t t = 0; t < m.triangleCount() && t < faces.size(); ++t) {
            if (!faces[t]) continue;
            const glm::uvec3& tri = m.triangles[t];
            const uint32_t u = m.quadPartnerAt(t);
            const int diag = u != Mesh::kNoQuad && u < m.triangleCount() ? m.quadDiagonal(t, u) : -1;
            for (int k = 0; k < 3; ++k)
                if (k != diag) best = std::min(best, double(glm::length(m.positions[tri[k]] - m.positions[tri[(k + 1) % 3]])));
        }
        return std::isfinite(best) ? best : 0.0;
    }
    if (name == "forgespheres") return double(m.forgespheres.size());
    if (name == "forgesphere_preview") return m.forgespherePreview ? 1.0 : 0.0;
    if (name == "tube_points") return double(m.tube.points.size()); // the active Tube Part's (Tube, PanelTube.cpp)
    if (name == "tube_draw") return app_.tubeDraw_ ? 1.0 : 0.0;
    if (name == "tube_handles") { // the active Tube Part's points with dragged handles
        double n = 0.0;
        for (const TubePoint& p : m.tube.points) n += p.handles ? 1.0 : 0.0;
        return n;
    }
    if (name == "curve_push_mode") return app_.curvePushMode_ ? 1.0 : 0.0; // Push along curve waits for a drag
    if (name == "tube_subtract") return app_.tubeSubtract_ ? 1.0 : 0.0;
    if (name == "symmetry_off_plane") return app_.symmetryOffPlane_ ? 1.0 : 0.0; // the active Part is off a mirror plane (the Centre on origin note)
    if (name == "insert_mode") return app_.insertType_.empty() ? 0.0 : 1.0; // Append > Insert on the model waits for a drag
    if (name == "tube_selected") return double(app_.tubeSelection());
    if (name == "tube_first_radius_x1000" || name == "tube_last_radius_x1000") // the active Tube Part's ends
        return m.tube.empty() ? -1.0 : 1000.0 * (name[5] == 'f' ? m.tube.points.front() : m.tube.points.back()).radius;
    if (name == "tube_profile") return double(int(m.tube.profile)); // 0 round, 1 square, 2 triangle, 3 ribbon, 4 rope, 5 braid, 6 sleeve, 7 star
    if (name == "tube_curve") return m.tube.curve ? 1.0 : 0.0; // the active Part is a Curve Part
    if (name == "curve_brush_spacing") return double(app_.curveBrushSpacing_); // Brush along curve: Spacing (0: the brush's own)
    if (name == "tube_sharp_count") { // the active Tube Part's sharp corners (Sharp corner, PanelTube.cpp)
        double n = 0.0;
        for (const TubePoint& p : m.tube.points) n += p.sharp ? 1.0 : 0.0;
        return n;
    }
    if (name == "tube_menu") return app_.tubeMenuShown_ ? 1.0 : 0.0; // the right-click menu on a tube point is open
    if (name == "curve_brush_fit") return app_.curveBrushFit_ ? 1.0 : 0.0; // Brush along curve: Whole stamps
    if (name == "tube_straight") return m.tube.straight ? 1.0 : 0.0; // ... a polyline (straight spans)
    if (name == "tube_selected_count") return double(app_.tubeSelectedPoints().size()); // points selected (Shift+click)
    if (name == "tube_points_style") return app_.tubePoints_ ? 1.0 : 0.0; // Draw > Points (click to place points)
    if (name == "tube_lock_view") return app_.tubeLockView_ ? 1.0 : 0.0;   // Draw > Points > Lock view
    if (name == "tube_line_open") return app_.tubePolyPart_ != 0 ? 1.0 : 0.0; // a polyline being built by clicks
    if (name == "tube_twist") return double(m.tube.twist);
    if (name == "tube_strands") return double(m.tube.strands);
    if (name == "tube_star_points") return double(m.tube.starPoints);
    if (name == "tube_corner") return double(m.tube.corner);
    if (name == "tube_roll") return double(m.tube.roll);
    if (name == "tube_spin") return double(m.tube.spin);
    if (name == "tube_spread") return double(m.tube.spread);
    if (name == "tube_slider_order") { // 1 when Tool > Tube's Turn, Twist, Spin, Strands and Spread sliders sit in that order, top to bottom (as in 0.12.10)
        ImVec2 at[5];
        const char* const items[5] = {"Tube/##tuberoll", "Tube/##tubetwist", "Tube/##tubespin", "Tube/##tubestrands", "Tube/##tubespread"};
        for (int i = 0; i < 5; ++i)
            if (!findItem(items[i], at[i])) return 0.0;
        for (int i = 1; i < 5; ++i)
            if (!(at[i - 1].y < at[i].y)) return 0.0;
        return 1.0;
    }
    if (name.compare(0, 8, "item_fx:") == 0 || name.compare(0, 8, "item_fy:") == 0) { // the same as a window fraction: for drag / drag_frames
        ImVec2 c;
        ImVec4 r;
        int ww = 0, wh = 0;
        SDL_GetWindowSize(app_.window_, &ww, &wh);
        if (ww <= 0 || wh <= 0 || !findItem(name.substr(8), c, nullptr, nullptr, &r)) return -1.0;
        return name[6] == 'x' ? double(r.x) / ww : double(r.y) / wh;
    }
    if (name.compare(0, 7, "item_x:") == 0 || name.compare(0, 7, "item_y:") == 0 || name.compare(0, 7, "item_w:") == 0 ||
        name.compare(0, 7, "item_h:") == 0) { // item_y:Stack/Repeat: where the item's box starts; item_w / item_h: its size (window px, -1: not drawn)
        ImVec2 c;
        ImVec4 r;
        if (!findItem(name.substr(7), c, nullptr, nullptr, &r)) return -1.0;
        switch (name[5]) {
        case 'x': return double(r.x);
        case 'y': return double(r.y);
        case 'w': return double(r.z - r.x);
        default: return double(r.w - r.y);
        }
    }
    if (name == "tube_taper_end") return double(m.tube.taperEnd);
    if (name == "tube_parts") {
        int n = 0;
        for (int i = 0; i < app_.doc_.partCount(); ++i) n += !app_.doc_.partMesh(i).tube.empty();
        return double(n);
    }
    if (name == "forgesphere_selected") return double(app_.forgesphereSelection());
    if (name == "forgesphere_menu") return app_.zsMenuShown_ ? 1.0 : 0.0;
    if (name == "view_figure_menu") return app_.figMenuShown_ ? 1.0 : 0.0; // the View Figure's right-click menu
    if (name == "forgesphere_child_size") return std::round(double(app_.forgesphereChildSize_) * 100.0);
    if (name == "forgesphere_place_child") return app_.forgespherePlaceChild_ ? 1.0 : 0.0;
    if (name == "forgesphere_hint") return double(app_.forgesphereHint_); // what a Draw drag would do: 0 -, 1 move, 2 resize, 3 add
    if (name.rfind("forgesphere_out", 0) == 0) { // forgesphere_out2: how far sphere 2 is from its parent, in the parent's radii
        const size_t i = size_t(std::atoi(name.c_str() + 15));
        if (i == 0 || i >= m.forgespheres.size()) return -1.0;
        const ForgeSphere& p = m.forgespheres[size_t(m.forgespheres[i].parent)];
        return double(glm::distance(m.forgespheres[i].center, p.center) / p.radius);
    }
    if (name.rfind("forgesphere_len", 0) == 0) { // forgesphere_len2: sphere 2's link length (to its parent), x1000
        const size_t i = size_t(std::atoi(name.c_str() + 15));
        if (i == 0 || i >= m.forgespheres.size()) return -1.0;
        return 1000.0 * double(glm::distance(m.forgespheres[i].center, m.forgespheres[size_t(m.forgespheres[i].parent)].center));
    }
    if (name.rfind("forgesphere_depth", 0) == 0) { // forgesphere_depth2: sphere 2's depth in the view, x1000
        const size_t i = size_t(std::atoi(name.c_str() + 17));
        if (i >= m.forgespheres.size()) return -1.0;
        const Camera c = app_.partCamera();
        return 1000.0 * double(glm::dot(m.forgespheres[i].center - c.position(), glm::normalize(c.forward())));
    }
    if (name == "forgesphere_snap") return app_.forgesphereSnap_ ? 1.0 : 0.0;
    if (name == "forgesphere_mode") return double(int(app_.forgesphereMode_)); // 0 Draw, 1 Move, 2 Scale, 3 Pose
    if (name.rfind("joint_", 0) == 0 && name.size() > 8 && name[7] == ':') { // joint_y:left_elbow: a named joint's centre, x1000
        const int i = forgesphereNamed(m.forgespheres, name.substr(8));
        const int axis = name[6] == 'x' ? 0 : name[6] == 'y' ? 1 : name[6] == 'z' ? 2 : -1;
        if (i < 0 || axis < 0) return -1e9;
        return 1000.0 * double(m.forgespheres[size_t(i)].center[axis]);
    }
    if (name == "pose_mirror_error") { // the worst gap between a mannequin joint and its twin's mirror image, x1000
        double worst = 0.0;
        for (size_t i = 0; i < m.forgespheres.size(); ++i)
            if (const int t = mannequinTwin(m.forgespheres, int(i)); t >= 0)
                worst = std::max(worst, 1000.0 * double(glm::distance(m.forgespheres[size_t(t)].center,
                                                                      m.forgespheres[i].center * glm::vec3(-1, 1, 1))));
        return worst;
    }
    if (name.rfind("forgesphere_surface", 0) == 0) { // forgesphere_surface2: sphere 2's centre's gap to the nearest other sphere's surface, x1000
        const size_t i = size_t(std::atoi(name.c_str() + 19));
        if (i >= m.forgespheres.size()) return -1.0;
        double best = 1e9;
        for (size_t j = 0; j < m.forgespheres.size(); ++j)
            if (j != i)
                best = std::min(best, std::abs(double(glm::distance(m.forgespheres[i].center, m.forgespheres[j].center)) -
                                               double(m.forgespheres[j].radius)));
        return 1000.0 * best;
    }
    if (name == "forgesphere_root_x") return m.forgespheres.empty() ? 0.0 : double(m.forgespheres[0].center.x);
    if (name == "mask_pen_front_faces") return app_.uiPrefs_.maskPenFrontFaces ? 1.0 : 0.0;
    if (name == "connected_only") return app_.uiPrefs_.connectedOnly ? 1.0 : 0.0;
    if (name == "view_falloff") return app_.uiPrefs_.viewFalloff ? 1.0 : 0.0;
    if (name == "surface_distance") return app_.uiPrefs_.surfaceDistance ? 1.0 : 0.0;
    if (name == "contact_facing") return app_.uiPrefs_.contactFacing ? 1.0 : 0.0;
    if (name == "mask_shape_visible_only") return app_.uiPrefs_.maskShapeVisibleOnly ? 1.0 : 0.0;
    if (name == "mask_shape_tag") return app_.maskShapeTag_;
    if (name == "undo_note") return app_.undoNote_.undo ? 1.0 : 0.0;
    if (name == "insert_mask") return double(app_.uiPrefs_.insertMask);
    if (name == "insert_pivot") return double(app_.uiPrefs_.insertPivotAt); // 0 base, 1 clicked point, 2 centre
    if (name == "insert_item") return double(app_.insertSet_.index);
    if (name == "insert_new_part") return app_.insertNewPart() ? 1.0 : 0.0;
    if (name == "insert_preview") return app_.uiPrefs_.insertPreview ? 1.0 : 0.0;
    if (name == "insert_preview_ms") return app_.insertPreviewMs_;
    if (name == "insert_preview_max_ms") return app_.insertPreviewMaxMs_;
    if (name == "insert_preview_tris") return double(app_.insertPreviewTriangles_); // what the ghost drew last frame (0: none)
    if (name == "visible_surface_only") return app_.uiPrefs_.visibleOnly ? 1.0 : 0.0;
    if (name == "blend_parts") return app_.uiPrefs_.blendParts ? 1.0 : 0.0;
    if (name == "smooth_remesh") return std::round(app_.doc_.sculptor.dyntopo.smoothRemesh * 100.0f);
    if (name == "invert_zoom") return app_.uiPrefs_.invertZoom ? 1.0 : 0.0;
    if (name == "invert_twist") return app_.uiPrefs_.invertTwist ? 1.0 : 0.0;
    if (name == "maya_zoom_horizontal") return app_.uiPrefs_.mayaZoomHorizontal ? 1.0 : 0.0;
    if (name == "maya_live") return app_.uiPrefs_.mayaLive ? 1.0 : 0.0;
    if (name == "maya_live_sends") return double(app_.mayaLiveSends_);
    if (name == "maya_get_auto") return app_.uiPrefs_.mayaAutoReceive ? 1.0 : 0.0;
    if (name == "maya_link") return app_.mayaLink_ ? 1.0 : 0.0;
    if (name == "maya_link_connected") return app_.mayaLink_ && app_.mayaLink_->connected() ? 1.0 : 0.0;
    if (name == "maya_link_streams") return double(app_.mayaLinkStreams_);
    if (name == "wheel_to_pointer") return app_.uiPrefs_.wheelZoomToPointer ? 1.0 : 0.0;
    if (name == "orbit_at_pointer") return app_.uiPrefs_.orbitAtPointer ? 1.0 : 0.0;
    if (name == "mouse_orbit_speed") return std::round(double(app_.uiPrefs_.mouseOrbitSpeed) * 100.0);
    if (name == "along_normal") return double(app_.uiPrefs_.alongNormal);
    if (name == "stroke_along_normal") return app_.strokeAlongNormal_ ? 1.0 : 0.0;
    if (name.rfind("forgesphere_x", 0) == 0 || name.rfind("forgesphere_r", 0) == 0) { // forgesphere_x2, forgesphere_r2: sphere 2's x / radius
        const size_t i = size_t(std::atoi(name.c_str() + 13));
        if (i >= m.forgespheres.size()) return -1.0;
        return name[12] == 'x' ? double(m.forgespheres[i].center.x) : double(m.forgespheres[i].radius);
    }
    if (name == "quads") return double(m.quadCount());
    if (name == "quad_percent")
        return m.triangleCount() ? 100.0 * double(m.quadCount()) / double(m.triangleCount() - m.quadCount()) : 0.0;
    if (name == "texture_changed") { // texels that differ from the `snapshot`
        if (!hasTexture(m) || baseTexels_.size() != m.texture->pixels.size()) return -1.0;
        const std::vector<uint8_t>& px = m.texture->pixels;
        double n = 0.0;
        for (size_t i = 0; i < px.size(); i += 4) n += std::memcmp(&px[i], &baseTexels_[i], 4) != 0 ? 1.0 : 0.0;
        return n;
    }
    if (name == "texture_painted" || name.rfind("texture_mean_", 0) == 0) {
        if (!hasTexture(m)) return 0.0;
        const std::vector<uint8_t>& px = m.texture->pixels;
        double painted = 0.0, sum[3] = {0, 0, 0};
        for (size_t i = 0; i < px.size(); i += 4) {
            if (px[i] != 255 || px[i + 1] != 255 || px[i + 2] != 255) painted += 1.0;
            for (int k = 0; k < 3; ++k) sum[k] += px[i + size_t(k)];
        }
        if (name == "texture_painted") return painted;
        const int k = name.back() == 'r' ? 0 : name.back() == 'g' ? 1 : 2;
        return sum[k] / double(px.size() / 4);
    }
    // classic feel (Input.cpp): the intensities and Falloff as shown (0-100, -100..100).
    if (name == "z_intensity") return std::round(app_.strength_ * 100.0f);
    if (name == "accumulate") return app_.accumulate_ ? 1.0 : 0.0;
    if (name == "smooth_keep_volume") return app_.smoothKeepVolume_ ? 1.0 : 0.0;
    if (name == "smooth_group_borders") return app_.smoothGroupBorders_ ? 1.0 : 0.0;
    if (name == "stroke_keep_volume") return app_.dabSettings().smoothKeepVolume ? 1.0 : 0.0; // (Smooth's dabs)
    if (name == "smooth_intensity") return std::round(app_.smoothStrength_ * 100.0f);
    // the Shift / Ctrl brushes (ModifierBrush.cpp): BrushType numbers, -1 the default; the stroke's brush and slot
    if (name == "shift_brush") return double(app_.uiPrefs_.modifierBrushes.shift);
    if (name == "ctrl_brush") return double(app_.uiPrefs_.modifierBrushes.ctrl);
    if (name == "shift_intensity") return std::round(app_.uiPrefs_.modifierBrushes.shiftIntensity * 100.0f);
    if (name == "stroke_brush") return double(int(app_.strokeBrush_));
    if (name == "stroke_slot") return double(int(app_.strokeSlot_));
    if (name == "main_brush") return double(int(app_.brush_));
    if (name == "rgb_intensity") return std::round(app_.rgbIntensity_ * 100.0f);
    if (name == "paint_blend") return double(app_.paintBlend_);
    if (name == "focal_shift") return std::round(app_.focalShift_ * 100.0f);
    // The 2027 preview's panels (Ui2027.cpp): where the shelf, its flyout and the dock were last drawn, in window pixels.
    if (name == "preview2027") return app_.uiPrefs_.preview2027 ? 1.0 : 0.0;
    if (name == "p27_flyout") return double(app_.p27_.flyout); // the open family (0 Build ... 6 Detail), else -1
    if (name == "p27_shelf_x") return std::round(app_.p27_.shelf.x);
    if (name == "p27_shelf_y") return std::round(app_.p27_.shelf.y);
    if (name == "p27_shelf_w") return std::round(app_.p27_.shelf.w);
    if (name == "p27_shelf_h") return std::round(app_.p27_.shelf.h);
    if (name == "p27_shelf_cols") return double(app_.p27_.shelfColumns);
    if (name == "p27_dock_height_pct") return 100.0 * double(app_.p27_.dock.h) / double(std::max(1.0f, ImGui::GetIO().DisplaySize.y));
    if (name == "p27_dock_x") return std::round(app_.p27_.dock.x);
    if (name == "p27_dock_y") return std::round(app_.p27_.dock.y);
    if (name == "p27_dock_w") return std::round(app_.p27_.dock.w);
    if (name == "p27_dock_h") return std::round(app_.p27_.dock.h);
    if (name == "p27_dock_rows") return double(app_.p27_.dockRows);
    if (name == "p27_flyout_w") return std::round(app_.p27_.flyoutRect.w);
    if (name == "p27_phone") return app_.uiPrefs_.preview2027 && app_.phone2027() ? 1.0 : 0.0; // the phone layout (Ui2027Phone.cpp)
    if (name == "p27_sheet") return double(app_.p27_.sheet);                                  // its open sheet: 1 Tools, 2 More, 3 View
    if (name == "p27_rail_x") return std::round(app_.p27_.rail.x);
    if (name == "p27_rail_y") return std::round(app_.p27_.rail.y);
    if (name == "p27_rail_w") return std::round(app_.p27_.rail.w);
    if (name == "p27_rail_h") return std::round(app_.p27_.rail.h);
    if (name == "p27_sheet_y") return std::round(app_.p27_.sheetRect.y);
    if (name == "p27_sheet_h") return std::round(app_.p27_.sheetRect.h);
    // From the open flyout's family tile to its second brush (centre to centre): a press-and-drag test glides there.
    if (name == "p27_item1_dx" || name == "p27_item1_dy") {
        if (app_.p27_.flyout < 0 || app_.p27_.itemRects.size() < 2) return 0.0;
        const CanvasRect& r = app_.p27_.itemRects[1];
        const ImVec2 t = app_.p27_.tileCenter[size_t(app_.p27_.flyout)];
        return std::round(name == "p27_item1_dx" ? r.x + r.w * 0.5f - t.x : r.y + r.h * 0.5f - t.y);
    }
    // 1 when no two of the preview's pieces overlap, and none leaves the canvas (the no-crowding rule, ui-ux.md).
    // How far the View Figure's left edge is right of the Tool Shelf's (px; negative: it lies under it), 999 when either is not up or they sit on different sides.
    if (name == "view_figure_shelf_gap") {
        const CanvasRect f = app_.viewFigureRect(), sh = app_.p27_.shelf;
        if (!app_.viewFigureOn() || sh.w <= 0.0f || f.x + f.w * 0.5f < sh.x + sh.w * 0.5f) return 999.0;
        return std::round(f.x - (sh.x + sh.w));
    }
    if (name == "p27_clear" || name == "p27_clear_why") {
        const auto touches = [](const CanvasRect& a, const CanvasRect& b) {
            return a.w > 0 && b.w > 0 && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
        };
        const CanvasRect c = app_.shell_.canvas;
        const auto inside = [&](const CanvasRect& r) { return r.w <= 0 || (r.x >= c.x - 0.5f && r.y >= c.y - 0.5f && r.x + r.w <= c.x + c.w + 0.5f && r.y + r.h <= c.y + c.h + 0.5f); };
        const CanvasRect& s = app_.p27_.shelf;
        const CanvasRect& d = app_.p27_.dock;
        const CanvasRect& f = app_.p27_.flyoutRect;
        const CanvasRect& a = app_.p27_.axisRect;
        // The View Figure (Draw > Camera) sits beside the shelf, clear of the axes and the dock; a flyout is a popover over it, as over the 3D view.
        CanvasRect fig = app_.viewFigureOn() && !app_.cleanView_ ? app_.viewFigureRect() : CanvasRect{};
        if (fig.w > 0) fig = {fig.x + 1.0f, fig.y + 1.0f, fig.w - 2.0f, fig.h - 2.0f}; // (it sits flush under the axes' label: rounding is no overlap)
        // The first failing pair as a number (p27_clear_why, 0 = clear): 1 figure/shelf, 2 figure/dock, 3 figure/axes, 4 figure outside, 5 bar or hint, 6 side shelf, 7 shelf/dock, 8 flyout/dock,
        // 9 flyout/shelf, 10 axes/shelf, 11 axes/dock, 12 axes/flyout, 13 something outside the view,
        // 17 the Show panels tab over the axes, the figure or the dock, or outside the view.
        const auto why = [&]() -> int {
            if (touches(fig, s)) return 1;
            if (touches(fig, d)) return 2;
            if (touches(fig, a)) return 3;
            if (!inside(fig)) return 4;
            // The first start's bar and how-to hint line float bottom-centre too: the dock must clear them.
            for (const char* wn : {"##startbar", "##hint.first_moves"}) {
                const ImGuiWindow* w = ImGui::FindWindowByName(wn);
                if (w && (w->Active || w->WasActive) && touches(d, {w->Pos.x, w->Pos.y, w->Size.x, w->Size.y})) return 5;
            }
            // An iPad's side shelves (the brush column, the right strip) lie over the canvas: the shelf and the dock may not touch them.
            if (app_.shell_.overlaySides && app_.shell_.shelves)
                for (const CanvasRect* side : {&app_.shell_.leftShelf, &app_.shell_.rightShelf})
                    if (touches(s, *side) || touches(d, *side)) return 6; // (the flyout is a popover over them, closed by Esc, Close or a tap outside)
            if (touches(s, d) && !(app_.phone2027() && inside(s) && s.y >= d.y)) return 7; // (a short phone view has Tools inside the pill)
            if (touches(f, d)) return 8;
            if (touches(f, s)) return 9;
            if (touches(a, s)) return 10;
            if (touches(a, d)) return 11;
            if (touches(a, f)) return 12;
            if (!(inside(s) && inside(d) && inside(f))) return 13;
            const CanvasRect& tab = app_.p27_.shelvesTabRect;
            if (touches(tab, a) || touches(tab, fig) || touches(tab, d) || !inside(tab)) return 17;
            if (app_.phone2027()) { // a phone: the thumb cluster, the pill, Tools and Back to my layout, clear of each other and the gizmo
                const CanvasRect& r = app_.p27_.rail;
                const CanvasRect& back = app_.p27_.back;
                const bool noPill = app_.p27_.dockRows == 0; // (the first start's notes: one thumb row, which is the "dock" too)
                const bool inRow = s.x >= r.x && s.y >= r.y && s.x + s.w <= r.x + r.w + 0.5f && s.y + s.h <= r.y + r.h + 0.5f;
                if ((!noPill && touches(r, d)) || (!inRow && touches(r, s)) || touches(r, a)) return 14;
                if (touches(back, a) || touches(back, r) || touches(back, s) || touches(back, d)) return 15;
                if (!(inside(r) && inside(back))) return 16;
                for (const char* wn : {"##startbar", "##hint.first_moves"}) { // nor the thumb cluster and Tools on the first start's bar
                    const ImGuiWindow* w = ImGui::FindWindowByName(wn);
                    if (w && (w->Active || w->WasActive) && (touches(r, {w->Pos.x, w->Pos.y, w->Size.x, w->Size.y}) || touches(s, {w->Pos.x, w->Pos.y, w->Size.x, w->Size.y}))) return 5;
                }
            }
            return 0;
        };
        return name == "p27_clear" ? (why() == 0 ? 1.0 : 0.0) : double(why());
    }
    if (name == "draw_size") return std::round(app_.radiusPx_);
    if (name == "brush_settings_saved") return double(app_.brushSettingsStore().savedCount()); // (#78)
    // #122: the current brush's pen pressure switches (0 Use global, 1 On, 2 Off) and what they come to (0 / 1).
    if (name == "pen_size_mode") return double(int(app_.penSize_));
    if (name == "pen_strength_mode") return double(int(app_.penStrength_));
    if (name == "pen_size") return app_.pressureSizeOn() ? 1.0 : 0.0;
    if (name == "pen_strength") return app_.pressureStrengthOn() ? 1.0 : 0.0;
    if (name == "share_brush_size") return app_.brushSettingsStore().shareSizeIntensity ? 1.0 : 0.0;
    if (name == "alpha_follow") return app_.alphaOptions_.followStroke ? 1.0 : 0.0; // alpha options (#76)
    if (name == "alpha_roll") return app_.alphaOptions_.roll ? 1.0 : 0.0;
    if (name == "alpha_roll_width") return app_.alphaOptions_.rollWidth ? 1.0 : 0.0;
    if (name == "roll_tiles") return double(app_.rollTiler_.tiles()); // the last Roll stroke's tiles
    if (name == "alpha_angle") return std::round(app_.alphaOptions_.angle);
    if (name == "slide_turned") return app_.slideTurn_.turned() ? 1.0 : 0.0; // Slide Stamp: the alpha turned with the rotate key (#175)
    if (name == "slide_turn") return std::round(glm::degrees(app_.slideTurn_.angle())); // its turn, degrees
    if (name == "alpha_jitter") return std::round(app_.alphaOptions_.jitter);
    if (name == "recipe_alpha_angle" || name == "recipe_alpha_jitter" || name == "recipe_alpha_follow" || name == "recipe_alpha_roll") { // its .sfbrush's (#136)
        const BrushRecipe* r = app_.activeRecipe();
        if (!r) return -999.0;
        if (name == "recipe_alpha_follow") return r->alphaFollow ? 1.0 : 0.0;
        if (name == "recipe_alpha_roll") return r->alphaRoll ? 1.0 : 0.0;
        return std::round(name == "recipe_alpha_angle" ? r->alphaAngle : r->alphaJitter);
    }
    if (name == "brush_sort") return double(int(listSortFromId(app_.uiPrefs_.brushSort))); // 0 A-Z, 1 Recent, 2 Pack
    if (name == "alpha_sort") return double(int(listSortFromId(app_.uiPrefs_.alphaSort)));
    if (name == "material_sort") return double(int(listSortFromId(app_.uiPrefs_.materialSort)));
    if (name == "library_sort") return double(int(listSortFromId(app_.uiPrefs_.librarySort)));
    if (name == "builtin_pack_brushes") // built-in brush-pack brushes loaded
        return double(std::count_if(app_.doc_.brushes.begin(), app_.doc_.brushes.end(), [](const BrushRecipe& r) {
            return r.origin.source == BrushSource::Builtin && !r.origin.pack.empty();
        }));
    if (name == "alpha_index") { // the alpha's place among the built-ins (0 = Round), -1 for an image
        const BrushAlpha& a = app_.doc_.brushAlpha;
        if (a.empty()) return 0.0;
        if (!a.path.empty()) return -1.0;
        const auto& all = BrushAlpha::libraryNames();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i] == a.name) return double(i);
        return -1.0;
    }
    if (name == "alpha_tile_x") return double(app_.doc_.brushAlpha.tileX);
    if (name == "alpha_tile_y") return double(app_.doc_.brushAlpha.tileY);
    if (name == "alpha_pool_size") return app_.alphaPool_ ? double(app_.alphaPool_->size()) : 0.0;
    if (name == "alpha_scale_jitter") return double(app_.alphaOptions_.scaleJitter);
    if (name == "alpha_position_jitter") return double(app_.alphaOptions_.positionJitter);
    if (name == "last_dab_angle") { // degrees, -180..180: the alpha's turn on the last dab
        const float d = std::remainder(glm::degrees(app_.lastDabAngle_), 360.0f);
        return std::round(d);
    }
    if (name == "quickmenu_open") return app_.quickMenu_.open ? 1.0 : 0.0;
    if (name == "help_search_broken") return double(app_.helpSearch_.brokenTargets(app_).size()); // synonym targets no longer in the registry or guide
    if (name == "help_search_rows") return double(app_.helpSearch_.rowCount("quickmenu"));
    if (name == "help_search_focus") return app_.helpSearch_.fieldHasKeyboard("quickmenu") ? 1.0 : 0.0; // the cursor is in the QuickMenu's box
    if (name == "help_search_focus_help") return app_.helpSearch_.fieldHasKeyboard("help") ? 1.0 : 0.0; // the cursor is in the Help menu's box
    if (name == "quickmenu_top") { // the open Quick Menu's top edge, px (-1 when it is not drawn)
        ImGuiWindow* w = ImGui::FindWindowByName(tr("Quick Menu##quickmenu"));
        return app_.quickMenu_.open && w ? std::round(w->Pos.y) : -1.0;
    }
    if (name == "help_search_rows_help") return double(app_.helpSearch_.rowCount("help"));
    if (name == "help_search_ms") { // the average of 20 searches (the guide and the synonyms are loaded by the first), milliseconds x 100
        app_.helpSearch_.search(app_, "make it smoother");
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 20; ++i) app_.helpSearch_.search(app_, i % 2 ? "lost my model" : "export for 3d print");
        return std::round(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20.0 * 100.0);
    }
    if (name == "help_search_providers") return double(app_.helpSearch_.providerCount());
    if (name == "right_click_menu") return app_.uiPrefs_.rightClickQuickMenu ? 1.0 : 0.0;
    if (name == "space_camera") return app_.uiPrefs_.spaceCamera ? 1.0 : 0.0;
    if (name == "look_popup_colors") return app_.uiPrefs_.look.rolePopups ? 1.0 : 0.0; // 1 by role, 0 plain
    if (name == "style_popup_role_edge") return theme::rolePopups ? 1.0 : 0.0;           // what the theme draws
    if (name == "look_outline_opacity") return double(std::lround(app_.uiPrefs_.look.outlineOpacity * 100.0f)); // percent
    if (name == "look_outlines") return double(app_.uiPrefs_.look.outlines); // 0 off, 1 subtle, 2 on
    if (name == "look_neutral") return app_.uiPrefs_.look.scheme == "neutral" ? 1.0 : 0.0; // Forge Terminal's Neutral colours
    if (name == "look_custom") return app_.uiPrefs_.look.custom ? 1.0 : 0.0;                       // Custom colours on
    if (name == "look_custom_warnings") { // how many of the Custom colours' two AA checks show a warning (0 when it is off)
        const looks::ContrastReport r = looks::checkContrast(app_.uiPrefs_.look.customColours);
        return app_.uiPrefs_.look.custom ? double(!r.textOk) + double(!r.accentOk) : 0.0;
    }
    if (name == "style_classic_greys") return theme::classicGreys() ? 1.0 : 0.0; // Classic's fixed greys (the Part list well...) in use
    if (name == "style_panel_bg") return double(int(theme::panelBg.x * 255.0f + 0.5f) << 16 | int(theme::panelBg.y * 255.0f + 0.5f) << 8 | int(theme::panelBg.z * 255.0f + 0.5f)); // what the theme draws
    if (name == "style_accent") return double(int(theme::accent.x * 255.0f + 0.5f) << 16 | int(theme::accent.y * 255.0f + 0.5f) << 8 | int(theme::accent.z * 255.0f + 0.5f));
    if (name == "look_monochrome") return app_.uiPrefs_.look.scheme == "monochrome" ? 1.0 : 0.0; // Forge Terminal's grey-only colours
    if (name == "style_accent_chroma") { // 0 when the accent has no hue (Monochrome), else the spread of its channels in 0-255
        const ImVec4& a = theme::accent;
        return std::round(std::max({a.x, a.y, a.z}) * 255.0f - std::min({a.x, a.y, a.z}) * 255.0f);
    }
    if (name == "style_active_contrast" || name == "style_on_contrast" || name == "style_text_contrast" || name == "style_on_text_contrast" ||
        name == "style_text_hover_contrast" || name == "style_danger_text_contrast") { // WCAG ratio x10
        auto lin = [](float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); };
        auto lum = [&](const ImVec4& c) { return 0.2126f * lin(c.x) + 0.7152f * lin(c.y) + 0.0722f * lin(c.z); };
        auto ratio = [&](const ImVec4& a, const ImVec4& b) { return (std::max(lum(a), lum(b)) + 0.05f) / (std::min(lum(a), lum(b)) + 0.05f); };
        const double r = name == "style_active_contrast" ? ratio(theme::accent, theme::button)       // current tool against an idle button
                         : name == "style_on_contrast"   ? ratio(theme::toggleOn, theme::toggleOff) // an on switch against an off one
                         : name == "style_on_text_contrast" ? std::min(ratio(theme::textBright, theme::toggleOn), ratio(theme::textBright, theme::toggleOnHover)) // its label
                                                         : name == "style_text_hover_contrast" ? ratio(theme::textOnAccent, theme::accentHover) // and on its hover
                                                         : name == "style_danger_text_contrast" ? ratio(theme::labelOnFill(theme::danger), theme::danger) // the window's Close, hovered
                                                         : ratio(theme::textOnAccent, theme::accent); // the label on the accent fill
        const bool label = name == "style_text_contrast" || name == "style_text_hover_contrast" || name == "style_danger_text_contrast";
        return label ? std::floor(r * 10.0) : std::round(r * 10.0); // (a label's 4.46 must not read as 4.5)
    }
    if (name == "look") return double(app_.uiPrefs_.look.look); // 0 Classic, 1 Forge Terminal, 2 Phosphor, 3 Blueprint
    if (name == "hover_rings") return double(ui::HoverRingsShown()); // hover and focus rings drawn last frame
    if (name == "hover_lifts") return double(ui::HoverLiftsShown()); // tiles lifted last frame
    if (name == "reduce_motion") return app_.uiPrefs_.reduceMotion ? 1.0 : 0.0;
    if (name == "shelves_tab_drawn") return app_.p27_.shelvesTab && app_.uiPrefs_.preview2027 ? 1.0 : 0.0; // the labelled Show panels tab a hidden shelf leaves in the 2027 preview
    if (name == "bench_strip_form") return double(app_.benchStripForm_); // the 2027 Bench row in the menu bar: 0 none, 1 the pill, 2 the full row
    if (name == "bench_strip_cell_w") return double(app_.benchStripCellW_); // its icon cells' width / height, device px (touch: 44 pt)
    if (name == "bench_strip_h") return double(app_.benchStripH_);
    if (name.rfind("bench_pos:", 0) == 0) { // bench_pos:ID, a Bench's place in the list (-1 none)
        for (size_t i = 0; i < app_.benches_.benches.size(); ++i)
            if (app_.benches_.benches[i].id == name.substr(10)) return double(i);
        return -1.0;
    }
    if (name == "bench_count") return double(app_.benches_.benches.size());
    if (name == "bench_active_index") {
        for (size_t i = 0; i < app_.benches_.benches.size(); ++i)
            if (app_.benches_.benches[i].id == app_.benches_.active) return double(i);
        return -1.0;
    }
    if (name == "bench_bar_h") return double(app_.shell_.benchBar.h); // the Bench tab row's height drawn last frame (0 hidden)
    if (name == "shell_layout") return double(app_.uiPrefs_.shellLayout); // 0 classic, 1 SculptForge
    if (name == "air_strokes") return app_.uiPrefs_.airStrokes ? 1.0 : 0.0;
    if (name == "emulate_3_button") return app_.uiPrefs_.emulate3Button ? 1.0 : 0.0; // Blender style (#77)
    if (name == "space_held") return app_.spaceHeld_ ? 1.0 : 0.0;
    if (name == "status_modules_x") return double(app_.statusModulesX_);
    // A store build's gate (core/StoreMembership.h): store_gate 0 open / 1 closed (the screen is up) / 2 waiting for the first answer
    if (name == "store_gate") return app_.storeGate_.state == store::Gate::Member ? 0.0 : app_.storeGate_.state == store::Gate::Locked ? 1.0 : 2.0;
    if (name == "store_screen_asked") return double(app_.storeScreenAsked_); // the frames the store's screens asked for to stand still
    if (name == "store_screen") return ImGui::GetFrameCount() - app_.storeScreenFrame_ <= 1 ? 1.0 : 0.0; // the gate's screen is drawn (either wording)
    if (name == "store_unlocked") return store::isUnlocked(app_.storeCache_, app_.storeSnap_) ? 1.0 : 0.0; // the app unlock is owned
    if (name == "store_member") return app_.storeMember() ? 1.0 : 0.0;
    if (name == "signin_asks") return double(app_.signinReport_.gen); // member sign-in: requests finished this run (as last polled)
    if (name == "store_trial") return double(int(app_.storeTrial())); // 0 never started, 1 running, 2 over, 3 the clock is behind
    if (name == "store_trial_days") return double(store::trialDaysLeft(app_.storeCache_, app_.storeSnap_, app_.memberClock()));
    if (name == "status_empty") return app_.status_.empty() ? 1.0 : 0.0; // (clear_status)
    if (name == "status_cut") return app_.statusCut_ ? 1.0 : 0.0; // the status message is shown cut short ("...")
    if (name == "status_chips") return double(app_.statusChips_);
    if (name == "status_mem_chips") return double(app_.statusMemChips_);
    if (name == "nav_hold") return double(app_.navHoldMove_ + 1);        // a Hold to orbit / pan / zoom key down: 1 / 2 / 3, 0 none
    if (name == "nav_conflicts") return double(app_.navConflictCount()); // Preferences > Navigation's warnings
    for (int i = 0; i < kNavMoves; ++i)                                  // nav_drag_orbit / pan / zoom: the gesture's button (0 none)
        if (name == std::string("nav_drag_") + kNavMoveIds[i]) return double(app_.uiPrefs_.nav.drag[i].button);
    if (name == "radial_open") return app_.radial_.menu >= 0 ? 1.0 : 0.0;
    if (name == "stroke_popup_open") return app_.strokePopup_.open ? 1.0 : 0.0;
    if (name == "stroke_popup_held") return app_.strokePopup_.open && app_.strokePopup_.held ? 1.0 : 0.0;
    if (name == "stroke_popup_hover") return double(app_.strokePopup_.hover); // item: strokes 0-4, Add 5 ... Select 9
    if (name == "stroke_popup_picked") return double(app_.strokePopup_.picked); // -1: none yet
    if (name == "stroke_latch") return double(int(app_.strokeLatch())); // 0 none, 1 Smooth, 2 Mask, 3 Select
    if (name == "stroke_latch_badge")
        return app_.strokeLatch() != StrokeLatch::None && !app_.strokePopup_.open && app_.radial_.menu < 0 && !app_.quickMenu_.open ? 1.0 : 0.0;
    if (name == "invert_toggle") return app_.invertToggle_ ? 1.0 : 0.0;
    if (name == "sculpt_mods") { // the held keys as the sculpting reads them (the classic meanings): Shift 1 + Ctrl 2 + Alt 4
        const SDL_Keymod k = app_.keyMods();
        return double(((k & SDL_KMOD_SHIFT) ? 1 : 0) + ((k & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) ? 2 : 0) + ((k & SDL_KMOD_ALT) ? 4 : 0));
    }
    if (name == "radial_menu") return double(app_.radial_.menu); // -1: none open
    if (name == "radial_held") return app_.radial_.menu >= 0 && app_.radial_.hold != App::RadialHold::None ? 1.0 : 0.0;
    if (name == "radial_hover") return double(app_.radial_.hover);
    if (name == "radial_ran") return double(app_.radial_.ran); // the slot run last, -1: none yet
    if (name == "radial_menus") return double(app_.radialMenus_.size());
    if (name == "memory_confirm_open") return app_.memoryConfirm_.open ? 1.0 : 0.0; // "Not enough free memory"
    if (const double v = app_.packsTestValue(name); !std::isnan(v)) return v; // packs_installed, macro_recording, ...
    if (const double v = app_.forgeNotesTestValue(name); !std::isnan(v)) return v; // forge_notes_* (PanelForgeNotes.cpp)
    if (name.rfind("radial_slots_", 0) == 0) { // radial_slots_N: menu N's items (1-based), -1: no such menu
        const size_t i = size_t(std::max(0, std::atoi(name.c_str() + 13) - 1));
        return i < app_.radialMenus_.size() ? double(app_.radialMenus_[i].slots.size()) : -1.0;
    }
    if (name == "size_popup_open" || name == "size_knob_x" || name == "size_knob_y") {
        ImVec2 knob(-1.0f, -1.0f);
        const bool open = PickerUi::sliderKnob(knob);
        return name == "size_popup_open" ? (open ? 1.0 : 0.0) : name == "size_knob_x" ? knob.x : knob.y;
    }
    if (name == "size_popup_x0" || name == "size_popup_y0" || name == "size_popup_x1" || name == "size_popup_y1" ||
        name == "size_popup_clear") { // the pop-up's window; _clear: 1 when it does not touch the ring's bounding box (small rings)
        ImVec2 lo(-1.0f, -1.0f), hi(-1.0f, -1.0f), at(0.0f, 0.0f);
        PickerUi::Slider which;
        float value;
        const bool open = PickerUi::sliderRect(lo, hi) && PickerUi::sliderPreview(app_, at, which, value);
        if (name == "size_popup_clear") {
            if (!open) return -1.0;
            const float r = app_.sizeRingPreviewPx_;
            const bool apart = hi.x <= at.x - r || lo.x >= at.x + r || hi.y <= at.y - r || lo.y >= at.y + r;
            return apart ? 1.0 : 0.0;
        }
        return name == "size_popup_x0" ? lo.x : name == "size_popup_y0" ? lo.y : name == "size_popup_x1" ? hi.x : hi.y;
    }
    if (name == "lazy_mouse") return app_.strokeType_ == StrokeType::LazyMouse ? 1.0 : 0.0;
    // Precision work (Precision.cpp)
    if (name == "steady_stroke") return app_.steadyOn() ? 1.0 : 0.0;
    if (name == "steady_lag") return double(glm::distance(app_.lazyMouse_.point, app_.steadyCursor_)); // px
    if (name == "steady_catch_up") return app_.steadyCatchUp_ ? 1.0 : 0.0;
    if (name == "world_size") return app_.worldSize_ ? 1.0 : 0.0;
    if (name == "world_radius_mm") return double(app_.worldRadius_ * kMmPerUnit);
    if (name == "draw_size_exact") return double(app_.radiusPx_);
    if (name == "precision_active") return app_.precisionActive_ ? 1.0 : 0.0;
    if (name == "precision_lag") // px between the brush and the pointer
        return double(glm::distance(app_.precision_.point, glm::vec2(app_.mouseX_, app_.mouseY_)));
    if (name == "brush_curve_points") {
        const PressurePoints* c = app_.activeBrushCurve();
        return c ? double(c->count) : 2.0;
    }
    if (name == "brush_curve_half") { // the current brush's curve at half pressure, x100
        const PressurePoints* c = app_.activeBrushCurve();
        return std::round(double(c ? c->apply(0.5f) : 0.5f) * 100.0);
    }
    if (name == "brush_curves") return double(app_.brushCurves_.size());
    if (name == "dab_error_px") return double(app_.dabAccuracy_.maxErrorPx); // the last stroke's worst dab, px
    if (name == "dab_jitter_raw" || name == "dab_jitter") { // x1000: mean depth wobble per dab, in brush radii
        const auto& a = app_.dabAccuracy_;
        const double n = std::max(1, a.count - 2);
        return 1000.0 * (name == "dab_jitter" ? a.jitterFiltered : a.jitterRaw) / n;
    }
    if (name == "pixel_density") return double(SDL_GetWindowPixelDensity(app_.window_));
    if (name == "font_density") return double(app_.fontDensity_ * 100.0f); // the font atlas's px per logical px, x100
    if (name == "glyph_texels") { // measured in the atlas: the default font's "M", texels per logical px, x100
        const ImFontAtlas* a = ImGui::GetIO().Fonts;
        const ImFontGlyph* g = ImGui::GetFont() ? ImGui::GetFont()->FindGlyphNoFallback('M') : nullptr;
        if (!g || a->TexHeight <= 0 || g->Y1 <= g->Y0) return 0.0;
        return 100.0 * double(g->V1 - g->V0) * double(a->TexHeight) / double(g->Y1 - g->Y0);
    }
    if (name == "dabs") return double(app_.dabAccuracy_.count);
    if (name == "stroke_type") return double(int(app_.strokeType_)); // 0 Dots, 1 DragRect, 2 DragDot, 3 Spray, 4 LazyMouse
    if (name == "stroke_continuous") return app_.strokeContinuous_ ? 1.0 : 0.0; // Continuous (#31)
    if (name == "vdms") return double(app_.doc_.vdms.size());
    if (double gv = 0.0; app_.gradientUiValue(name, gv)) return gv; // gradient_armed, gradient_placed (LineGradient.cpp)
    if (double rv = 0.0; app_.referenceUiValue(name, rv)) return rv; // reference_count, reference_x x1000, ... (ReferenceImages.cpp)
    if (double sv = 0.0; app_.stencilUiValue(name, sv)) return sv; // stencil_active, stencil_x / y / size x1000 (StencilOverlay.cpp)
    if (double cv = 0.0; app_.clothUiValue(name, cv)) return cv; // cloth_* (PanelCloth.cpp)
    if (double kv = 0.0; app_.kelvinUiValue(name, kv)) return kv; // capture_*, kelvin_* (PanelKelvinlet.cpp)
    // Facial shapes (PanelFace.cpp): landmarks placed, placing them, a take playing, and face_<shape>: that layer's weight.
    if (name == "face_landmarks") return double(app_.faceLandmarks_.count());
    if (name == "face_placing") return app_.facePlacing_ ? 1.0 : 0.0;
    if (name == "face_take_playing") return app_.faceTakePlaying_ ? 1.0 : 0.0;
    if (name.rfind("face_", 0) == 0) {
        for (const auto& l : m.layers)
            if (l.name == name.substr(5)) return double(l.weight);
        return -1.0; // no such layer
    }
    if (name == "input_style") return double(app_.uiPrefs_.inputStyle);
    if (name == "turntable") return app_.uiPrefs_.orbitLock == 1 ? 1.0 : 0.0;
    if (name == "orbit_lock") return double(app_.uiPrefs_.orbitLock);
    if (name == "camera_ortho") return app_.camera_.ortho ? 1.0 : 0.0;
    // Split view (SplitView.cpp): the mode, the pointer's pane, each pane's lens, the divider's share, and where the
    // second pane's middle is in window fractions (to hover or stroke there).
    if (name == "split_view") return double(app_.uiPrefs_.splitView);
    if (name == "split_active") return double(app_.splitActive_);
    if (name == "split_lens_first") return double(app_.uiPrefs_.splitLens[0]);
    if (name == "split_lens_second") return double(app_.uiPrefs_.splitLens[1]);
    if (name == "split_ratio") return double(app_.uiPrefs_.splitRatio);
    if (name == "split_second_u" || name == "split_second_v" || name == "split_first_u" || name == "split_first_v") {
        const CanvasRect r = app_.splitPaneRect(name.find("second") != std::string::npos ? 1 : 0);
        int ww = 0, wh = 0;
        SDL_GetWindowSize(app_.window_, &ww, &wh);
        return name.back() == 'u' ? double((r.x + r.w * 0.5f) / float(std::max(ww, 1))) : double((r.y + r.h * 0.5f) / float(std::max(wh, 1)));
    }
    if (name == "mask_brush") return app_.maskBrushActive() ? 1.0 : 0.0;
    if (name == "brush_sets") return double(app_.brushSets().size()); // brush sets in the library (#143)
    if (name == "brush_set_active") return double(app_.matchingBrushSet()); // the set the bottom shelf is, -1 none
    if (name == "ui_drag_payload") { // 1 while a shelf-item drag (Customize Shelves) is in flight
        const ImGuiPayload* p = ImGui::GetDragDropPayload();
        return p && p->IsDataType(ui::kUiItemPayload) ? 1.0 : 0.0;
    }
    if (name == "shelf_drop_accepted") return app_.shelfDrag_.accepted ? 1.0 : 0.0; // the last drag landed on a shelf
    if (name == "voxel_resolution_on_shelves") { // slots holding the Voxel Resolution slider (Customize Shelves)
        double n = 0;
        for (const auto* list : {&app_.layout_.topShelf, &app_.layout_.leftShelf, &app_.layout_.rightShelf, &app_.layout_.bottomShelf})
            n += double(std::count(list->begin(), list->end(), "widget.voxel_resolution"));
        return n;
    }
    for (const char* w : {"guide_strength", "target_quads", "level"}) { // slots holding that slider (Customize Shelves)
        if (name != std::string(w) + "_on_shelves") continue;
        double n = 0;
        for (const auto* list : {&app_.layout_.topShelf, &app_.layout_.leftShelf, &app_.layout_.rightShelf, &app_.layout_.bottomShelf})
            n += double(std::count(list->begin(), list->end(), std::string("widget.") + w));
        return n;
    }
    if (name == "bottom_shelf_items") return double(app_.layout_.bottomShelf.size());
    if (name == "shortcut_conflict_open") return app_.shortcutConflictOpen() ? 1.0 : 0.0; // the Replace / Cancel popup
    if (name == "shortcut_popup_overlaps_anchor") { // the popup over the button it belongs to (queue 14: popups clear their anchor)
        const ImVec4 p = app_.shortcutPopupRect_, a = app_.shortcutAnchor_;
        if (p.z <= p.x || a.z <= a.x) return -1.0; // no popup, or no anchor known
        return p.x < a.z && a.x < p.z && p.y < a.w && a.y < p.w ? 1.0 : 0.0;
    }
    if (name == "key_nav_speed") return std::round(double(app_.uiPrefs_.keyNavSpeed) * 100.0);
    if (name == "shortcut_conflicts") { // keys that two actions claim (only the first would ever run)
        int conflicts = 0;
        std::vector<Chord> seen;
        for (const Action& a : app_.actions_.all())
            for (const Chord& c : parseChords(app_.actions_.shortcutText(a.id))) {
                if (std::find(seen.begin(), seen.end(), c) != seen.end()) ++conflicts;
                else seen.push_back(c);
            }
        return conflicts;
    }
    if (name == "ai_link_unknown_files") { // (link/AiFiles.h)
        const std::vector<std::string> unknown = link::unknownFileParams(app_.commands_);
        for (const std::string& u : unknown) std::fprintf(stderr, "not in link/AiFiles.cpp: %s\n", u.c_str());
        return double(unknown.size());
    }
    if (name == "ai_link_state") return double(app_.aiLinkStateValue()); // live mode (PanelAiLink.cpp)
    if (name == "ai_session_allowed") return double(app_.aiLinkSessionAllowedCount());
    if (name == "ai_client_lines") return g_aiClient ? double(g_aiClient->count()) : 0.0;
    if (name == "undo_ai") return app_.doc_.undo.canUndo() && app_.doc_.undo.undoLabel().rfind("AI: ", 0) == 0 ? 1.0 : 0.0;
    if (name == "mask_shape") return double(int(app_.maskShape_)); // 0 MaskPen, 1 MaskLasso, 2 MaskRect, 7 MaskCircle, 9 MaskPolyline
    if (name == "hide_shape") return double(int(app_.hideShape_)); // 1 SelectLasso, 2 SelectRect, 7 SelectCircle, 8 CutCircle
    if (name == "cut_polyline_points") return double(app_.cutPolyline_.size()); // the points of a Cut Polyline being placed
    if (name == "held_tile") { // the shape the left tray's Brush / Stroke tiles show while Ctrl or Ctrl+Shift is held (-1: not showing one)
        const App::HeldBrushItem* it = app_.heldBrushCurrent(app_.heldBrush());
        return it ? double(int(it->shape)) : -1.0;
    }
    // The held-brush flyout (Ctrl / Ctrl+Shift on the Brush or Stroke picker): held_tiles = tiles in its last grid, held_items = the
    // live list for the held keys (so a new shape is counted), held_tiles_outside = tiles not wholly inside the flyout's window.
    if (name == "held_tiles") return double(app_.heldTiles_);
    if (name == "held_tiles_outside") return double(app_.heldTilesOutside_);
    if (name == "held_items") return double(App::heldBrushItems(app_.heldBrush()).size());
    if (name.rfind("phone_", 0) == 0) {
        const bool on = app_.phone_ && app_.phone_->running();
        const link::PhoneLinkStatus st = on ? app_.phone_->status() : link::PhoneLinkStatus{};
        if (name == "phone_running") return on ? 1.0 : 0.0;
        if (name == "phone_uploads")
            return double(std::count_if(st.uploads.begin(), st.uploads.end(), [](const auto& u) { return !u.finished; }));
        if (name == "phone_captures") return double(st.capturesReceived);
        if (name == "phone_face_frames") return double(st.faceFrames);
        if (name == "phone_face_fps") return st.faceFps;
        if (name == "phone_recording") return st.recording ? 1.0 : 0.0;
        if (name == "phone_take_frames") return double(st.takeFrames);
        if (name == "phone_ar_version") return double(st.arVersion);
        if (name == "phone_ar_busy") return st.arBusy || app_.phoneBusy() ? 1.0 : 0.0;
    }
    if (name.rfind("deck_", 0) == 0) { // Forge Deck prototype (PanelDeck.cpp)
        const link::DeckStatus ds = app_.phone_ && app_.phone_->running() ? app_.phone_->deckStatus() : link::DeckStatus{};
        if (name == "deck_on") return app_.showDeck_ && ds.enabled ? 1.0 : 0.0;
        if (name == "deck_window") return app_.showDeck_ ? 1.0 : 0.0;
        if (name == "deck_connected") return ds.connected ? 1.0 : 0.0;
        if (name == "deck_qr") return app_.deckQr_.size > 0 ? 1.0 : 0.0; // the pairing code is drawn
        if (name == "deck_accepted") return double(ds.accepted);
        if (name == "deck_refused") return double(ds.refused);
        if (name == "deck_symmetry_x") return app_.symmetry_.x ? 1.0 : 0.0;
        if (name == "deck_size_position") return std::round(link::deckPxToSize(app_.radiusPx_) * 100.0f); // the strip's number
        if (name == "deck_intensity") return std::round(app_.strength_ * 100.0f);
    }
    if (name == "dynamic") return app_.doc_.sculptor.dyntopo.enabled ? 1.0 : 0.0;
    if (name == "dynamic_detail") return std::round(app_.doc_.sculptor.dyntopo.detail * 100.0f);
    if (name == "saved_views") return double(app_.savedViews_.size());
    if (name == "lens_mm") return std::round(double(fovToFocal(app_.camera_.fovY)));
    if (name == "silhouette_open") return app_.showSilhouette_ ? 1.0 : 0.0;
    if (name == "silhouette_renders") return double(app_.silhouetteRenders_);
    if (name == "silhouette_texture") return app_.silhouetteTex_ ? 1.0 : 0.0;
    if (name == "silhouette_coverage") return std::round(double(app_.silhouetteCoverage_) * 100.0); // % of the picture inked
    if (name == "last_saved_view") return double(app_.lastSavedView_);
    if (name == "mask_colour_custom") return app_.renderSettings_.maskColorCustom ? 1.0 : 0.0;
    if (name == "mask_darkness") return std::round(app_.renderSettings_.maskDarkness * 100.0f);
    if (name == "brush_type") return app_.doc_.activeBrush >= 0 || app_.paintMode_ ? -1.0 : double(int(app_.brush_));
    if (name == "dab_scene_error_px") { // the last dab's centre, placed in the scene and shown by the view, to the cursor
        const Part& part = app_.doc_.activePartInfo(); // (a moved linked copy, #94: its own space and the scene's agree)
        const ImVec2 p = project(glm::vec3(part.transform * glm::vec4(app_.lastDabCentre_, 1.0f)));
        return double(glm::distance(glm::vec2(p.x, p.y), app_.lastDabScreen_));
    }
    if (name == "last_dab_x") return app_.lastDabScreen_.x;
    if (name == "last_dab_y") return app_.lastDabScreen_.y;
    if (name == "eyedropper_armed") return app_.eyedropperArmed_ ? 1.0 : 0.0; // the Color shelf's Eyedropper button
    if (name == "eyedropper_dragging") return app_.drag_ == App::Drag::Eyedropper ? 1.0 : 0.0; // the press-drag is live (the loupe shows)
    if (name == "recent_colors") return double(app_.recentColors_.size()); // the left shelf's recent colours
    if (name == "paint_r") return std::round(255.0f * linearToSrgb(app_.doc_.paintColor).x);
    if (name == "gizmo_mode") return double(int(app_.gizmo_.mode));
    if (name == "gizmo_hover") return double(int(app_.gizmo_.hover));
    // The gizmo's look (Draw > Camera > Transform gizmo): handle size / line weight / opacity / fade-to in percent, the fade switch,
    // the opacity the handles were drawn with last frame (x100) and the handles' radius on screen (px).
    if (name == "gizmo_size") return std::round(double(app_.uiPrefs_.gizmoSize) * 100.0);
    if (name == "gizmo_line_weight") return std::round(double(app_.uiPrefs_.gizmoLineWeight) * 100.0);
    if (name == "gizmo_opacity") return std::round(double(app_.uiPrefs_.gizmoOpacity) * 100.0);
    if (name == "gizmo_fade") return app_.uiPrefs_.gizmoFadeWhileDragging ? 1.0 : 0.0;
    if (name == "gizmo_fade_to") return std::round(double(app_.uiPrefs_.gizmoFadeTo) * 100.0);
    if (name == "gizmo_alpha_now") return std::round(double(app_.gizmo_.alphaNow) * 100.0);
    if (name == "gizmo_radius_px") return double(app_.gizmoRadius() * app_.uiScale_);
    if (name == "cursor_gizmo_r") { // the pointer's distance from the gizmo's centre, in the rings' radii (where a hovered handle lies)
        const gizmo_all::Screen sc = app_.gizmoAllScreen();
        return double(glm::length(glm::vec2(app_.mouseX_, app_.mouseY_) - sc.centre) / sc.unit);
    }
    if (name == "gizmo_falloff") return app_.gizmo_.falloff;
    if (name == "pivot_placed") return app_.gizmo_.pivotPlaced ? 1.0 : 0.0;
    if (name == "gizmo_turned") return app_.gizmo_.turned ? 1.0 : 0.0; // the axes were turned by hand (Reset gizmo orientation shows)
    if (name == "gizmo_pivot_kind") return double(app_.gizmo_.pivotKind); // 0 unmasked centre, 1 centre of mass, 2 masked centre, 3 mask border centre
    if (name == "pivot_x") return app_.gizmo_.pivot.x;
    if (name == "pivot_y") return app_.gizmo_.pivot.y;
    if (name == "pivot_z") return app_.gizmo_.pivot.z;
    if ((name.rfind("center_", 0) == 0 && name.size() == 8) || (name.rfind("size_", 0) == 0 && name.size() == 6)) {
        const AABB b = m.bounds();
        const int k = name.back() == 'x' ? 0 : name.back() == 'y' ? 1 : 2;
        return name[0] == 'c' ? b.center()[k] : b.extent()[k];
    }
    if (name == "timeline_steps" || name == "timeline_cursor" || name == "timeline_branches") { // (core/Timeline.h)
        Timeline* t = Timeline::of(app_.doc_.undo);
        if (!t) return 0.0;
        return name == "timeline_steps" ? double(t->path().size() - 1)
               : name == "timeline_cursor" ? double(t->cursor())
                                           : double(t->branches().size());
    }
    if (name == "newer_menu_rows") return app_.newerMenuRows() ? 1.0 : 0.0; // File > Render with... and the two Preferences rows shown
    if (name == "level_switches") return double(app_.sdivSwitches_); // subdiv_level runs from the Level slider
    if (name == "undo_steps") return double(app_.doc_.undo.undoCount());
    if (name == "groups_scanned") return double(app_.groupsScanned_); // (face groups read for the Parts panel's Split groups since the start)
    if (name == "timeline_captures") { // steps whose points the main thread copied itself (the solver thread's copy not taken)
        const Timeline* t = Timeline::of(app_.doc_.undo);
        return t ? double(t->capturedHere()) : -1.0;
    }
    if (name == "size_walks") return double(app_.sizeWalks_); // (times the size readouts measured a Part or the scene)
    if (name == "noise_preview") return app_.noise_.shown ? 1.0 : 0.0; // the Noise window's preview stands in for the Part
    // GPU slots of the active Part whose cavity bits differ from their vertex's first slot (Renderer::cavityCopyMismatches; -1 while
    // a stroke is going, or the Part is drawn another way).
    if (name == "gpu_cavity_copy_mismatches")
        return app_.solverBusy() || app_.doc_.sculptor.strokeActive()
                   ? -1.0
                   : double(app_.renderer_.cavityCopyMismatches(app_.doc_.meshKey(app_.doc_.activePart), app_.displayedMesh()));
    if (name == "can_undo") return hasEditStep(app_.doc_.undo) ? 1.0 : 0.0; // (adding, renaming, deleting a Part aren't edits)
    if (name == "can_redo") return app_.doc_.canRedo() ? 1.0 : 0.0;
    if (name == "typing") return GImGui->TempInputId != 0 && GImGui->TempInputId == GImGui->ActiveId ? 1.0 : 0.0; // a slider's number is being typed
    if (name == "dirty") return app_.doc_.dirty() ? 1.0 : 0.0;
    if (name == "splats") return double(app_.doc_.splats.size());
    if (name == "show_facegroups") return app_.renderSettings_.showFaceGroups ? 1.0 : 0.0;
    if (name == "show_mask") return app_.renderSettings_.showMask ? 1.0 : 0.0;
    if (name == "show_micro") return app_.renderSettings_.showMicro ? 1.0 : 0.0;
    if (name == "show_mesh") return app_.renderSettings_.showMesh ? 1.0 : 0.0;
    if (name == "key_sequence_waiting") return app_.actions_.sequenceWaiting() ? 1.0 : 0.0; // a first key waiting for its second
    if (name == "wireframe") return app_.renderSettings_.wireframe ? 1.0 : 0.0;
    if (name == "custom_litspheres") {
        int n = 0;
        for (int i = builtinLitSphereCount(); i < litsphereCount(); ++i) n += isLitSphereListed(i) ? 1 : 0;
        return double(n);
    }
    if (name == "favourite_materials") return double(app_.uiPrefs_.favouriteMaterials.size());
    if (name == "builtin_looks") return double(builtinLitSphereCount());
    if (name == "material_custom") return isCustomLitSphere(app_.renderSettings_.litsphere) ? 1.0 : 0.0;
    if (name == "litsphere_files") {
        int n = 0;
        std::error_code ec;
        const std::string dir = app_.litsphereFolder();
        for (std::filesystem::directory_iterator it(std::filesystem::path(std::u8string(dir.begin(), dir.end())), ec), end;
             !dir.empty() && !ec && it != end; it.increment(ec))
            n += isLitSphereFile(it->path().string()) ? 1 : 0;
        return double(n);
    }
    if (name == "litsphere_folder_files") { // images in the Lit Spheres folder's sub-folders (#124)
        int n = 0;
        for (const std::string& sub : app_.litsphereSubfolders()) {
            const std::string dir = app_.litsphereFolder() + "/" + sub;
            std::error_code ec;
            for (std::filesystem::directory_iterator it(std::filesystem::path(std::u8string(dir.begin(), dir.end())), ec), end;
                 !ec && it != end; it.increment(ec))
                n += isLitSphereFile(it->path().string()) ? 1 : 0;
        }
        return double(n);
    }
    if (name == "unlit") return app_.renderSettings_.unlit ? 1.0 : 0.0;
    if (name == "pbr_view") return app_.renderSettings_.pbr() ? 1.0 : 0.0;
    if (name == "flat_shading") return app_.renderSettings_.flatShading ? 1.0 : 0.0;
    if (name == "gradient_background") return app_.renderSettings_.gradientBackground ? 1.0 : 0.0;
    if (name == "background_r" || name == "background_g" || name == "background_b") // 0-255, display values
        return std::round(app_.renderSettings_.backgroundColor[name.back() == 'r' ? 0 : name.back() == 'g' ? 1 : 2] * 255.0f);
    if (name == "part_shading") return double(int(app_.doc_.activePartInfo().shading));
    if (name == "part_material") return double(app_.doc_.activePartInfo().litsphere); // -2 the scene's, -1 Studio, else the index
    if (name == "material") return double(app_.renderSettings_.litsphere);            // the scene's: -1 Studio, else the index
    if (name == "part_glass") return double(app_.doc_.activePartInfo().glass.transmission); // 0 = not glass
    if (name == "part_glass_ior") return double(app_.doc_.activePartInfo().glass.ior);
    if (name == "glass_drawn") return app_.renderer_.glassDrawn() ? 1.0 : 0.0;       // a glass Part was drawn last frame
    if (name == "glass_items") return double(app_.renderer_.glassItemsDrawn());      // ... how many glass draws (an array's copies each)
    if (name == "glass_thickness") return app_.renderer_.glassThickness() ? 1.0 : 0.0; // ... with the thickness tint
    if (name == "glass_refraction") return app_.renderer_.glassRefraction() ? 1.0 : 0.0; // ... bending the scene behind it (the colour copy)
    if (name == "glass_refraction_setting") return app_.renderSettings_.glassRefraction ? 1.0 : 0.0; // (the view's setting, from the preference)
    if (name == "part_glass_roughness") return double(app_.doc_.activePartInfo().glass.roughness);
    if (name == "clean_view") return app_.cleanView_ ? 1.0 : 0.0;
    if (name == "toast_texts") return double(app_.viewportToastTexts_);
    // Everything the shell draws around the 3D view, in px squared (0 in Clean view): bars, shelves, trays, console.
    if (name == "chrome_area") {
        double a = 0.0;
        for (const CanvasRect* r : {&app_.shell_.title, &app_.shell_.paletteBar, &app_.shell_.topShelf, &app_.shell_.leftShelf,
                                    &app_.shell_.rightShelf, &app_.shell_.bottomShelf, &app_.shell_.console,
                                    &app_.shell_.leftTray, &app_.shell_.rightTray})
            a += double(r->w) * double(r->h);
        return a;
    }
    // How far the shell's rightmost / lowest drawn edge is from the window's (window px): 0 = it fills the window; after a resize
    // that left the old size in place the gap (or a negative overhang) shows here.
    if (name == "shell_gap_right" || name == "shell_gap_bottom") {
        int w = 0, h = 0;
        SDL_GetWindowSize(app_.window_, &w, &h);
        const ShellGeometry& g = app_.shell_;
        float right = 0.0f, bottom = 0.0f;
        for (const CanvasRect* r : {&g.title, &g.paletteBar, &g.topShelf, &g.leftShelf, &g.rightShelf, &g.bottomShelf, &g.console,
                                    &g.leftTray, &g.rightTray, &g.canvas})
            if (r->w > 0.0f && r->h > 0.0f) right = std::max(right, r->x + r->w), bottom = std::max(bottom, r->y + r->h);
        return name == "shell_gap_right" ? double(w) - double(right) : double(h) - double(bottom);
    }
    if (name == "canvas_fills_window") { // the 3D view covers the window below the notch band
        int w = 0, h = 0;
        SDL_GetWindowSize(app_.window_, &w, &h);
        const CanvasRect c = app_.canvasRect();
        return std::abs(c.w - float(w)) < 1.0f && std::abs(c.y + c.h - float(h)) < 1.0f ? 1.0 : 0.0;
    }
    if (name == "shelves") return app_.layout_.shelvesVisible ? 1.0 : 0.0;
    if (name == "focus_mode") return app_.layout_.focusMode ? 1.0 : 0.0; // Shift+Tab / View > Hide all panels
    if (name == "focus_hint_seen") return app_.layout_.focusHintSeen ? 1.0 : 0.0;
    if (name == "shelves_hidden") return double(app_.layout_.shelvesHidden); // bits: 1 top, 2 left, 4 right, 8 bottom
    if (name == "shelf_flash_seen") return double(app_.shelfFlash_.seen); // the item just added to a shelf: 1 in sight, 2 behind More / Options / View, 3 not shown
    if (name == "header_strips") return double((app_.shell_.topInHeader ? 1 : 0) + (app_.shell_.railInHeader ? 2 : 0)); // the 2027 panel header
    if (name == "left_tray") return app_.layout_.leftTrayOpen ? double(app_.layout_.leftTray.size()) : -1.0;
    if (name == "right_tray") return app_.layout_.rightTrayOpen ? double(app_.layout_.rightTray.size()) : -1.0;
    if (name == "ui_config") {
        std::error_code ec;
        const std::string p = app_.uiConfigPath();
        return !p.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(p.begin(), p.end())), ec) ? 1.0 : 0.0;
    }
    if (name == "ui_prev_file") { // ui.json's copy from before this session's first write (Config.cpp writeJsonAtomic)
        std::error_code ec;
        const std::string p = app_.configDir_ + "ui.prev.json";
        return !app_.configDir_.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(p.begin(), p.end())), ec) ? 1.0 : 0.0;
    }
    if (name == "ui_prev_file") { // ui.json's copy from before this session's first write (Config.cpp backUpUiConfigOnce)
        std::error_code ec;
        const std::string p = app_.configDir_ + "ui.prev.json";
        return !app_.configDir_.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(p.begin(), p.end())), ec) ? 1.0 : 0.0;
    }
    if (name == "ui_prev2_file") { // the copy before ui.prev.json (Config.cpp backUpUiConfigOnce)
        std::error_code ec;
        const std::string p = app_.configDir_ + "ui.prev2.json";
        return !app_.configDir_.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(p.begin(), p.end())), ec) ? 1.0 : 0.0;
    }
    if (name == "reset_backup_file") { // ui.reset-backup.json: what the last Reset / Restore replaced (Config.cpp backUpBeforeReset)
        std::error_code ec;
        const std::string p = app_.resetBackupPath();
        return !p.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(p.begin(), p.end())), ec) ? 1.0 : 0.0;
    }
    if (name == "ui_state_hash") return double(std::hash<std::string>{}(app_.uiStateKey()) % 1000000000000ull); // layout + shortcuts + radial menus + panel windows
    if (name == "saved_layout") return app_.hasSavedLayout() ? 1.0 : 0.0;
    if (name == "saved_layout_hash") return double(std::hash<std::string>{}(app_.storedLayout_.dump()) % 1000000000000ull); // what Restore my saved layout returns to
    if (name == "preview_before_file") { // the 2027 preview's copy of the layout from before it (Back to my layout)
        std::error_code ec;
        const std::string p = app_.preview2027BeforePath();
        return !p.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(p.begin(), p.end())), ec) ? 1.0 : 0.0;
    }
    if (name == "imgui_ini_hash") { const char* ini = ImGui::SaveIniSettingsToMemory(nullptr); return double(std::hash<std::string>{}(ini ? ini : "") % 1000000000000ull); }
    if (name == "calibrating") return app_.hardwareCalibrating() ? 1.0 : 0.0;
    if (name == "calibration_box") return app_.calibrationBoxShown() ? 1.0 : 0.0; // the machine check's box is up
    if (name == "calibration_box_frames_on_touch") return double(app_.calibrationBoxFramesOnTouch());
    if (name == "start_pick_asked") return double(app_.startPickAsked_); // the frames the card asked for to get on screen
    if (name == "tools_over_gizmo") { // px² the Tool Shelf (or its Tools tab) covers of the view cube, this frame
        const CanvasRect axis = app_.p27_.axisRect, shelf = app_.p27_.shelf;
        if (axis.w <= 0.0f || shelf.w <= 0.0f) return 0.0;
        const float w = std::min(axis.x + axis.w, shelf.x + shelf.w) - std::max(axis.x, shelf.x);
        const float h = std::min(axis.y + axis.h, shelf.y + shelf.h) - std::max(axis.y, shelf.y);
        return double(std::max(0.0f, w) * std::max(0.0f, h));
    }
    if (name == "p27_back_w") return double(ImGui::FindWindowByName("##p27.back") && ImGui::FindWindowByName("##p27.back")->WasActive ? ImGui::FindWindowByName("##p27.back")->Size.x : 0.0f);
    if (name == "layout_autosaved") return app_.layoutKey() == app_.layoutSavedKey_ ? 1.0 : 0.0; // ui.json holds the layout in use
    if (name == "quitting") return quitAsked_ ? 1.0 : 0.0; // (app_ask_quit's action ran: nothing unsaved, or Save or Don't Save answered)
    if (name == "clean_exit_file") { // written by a quit (app_finish): the next start then offers no restore
        std::error_code ec;
        const std::string p = app_.prefDir_ + "clean_exit";
        return !app_.prefDir_.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(p.begin(), p.end())), ec) ? 1.0 : 0.0;
    }
    if (name == "autosave_file" || name == "autosave_prev_file") { // the project autosave in the settings folder (PanelProject.cpp)
        std::error_code ec;
        const std::string p = app_.prefDir_ + (name == "autosave_file" ? "autosave.sfproj" : "autosave.prev.sfproj");
        return !app_.prefDir_.empty() && std::filesystem::is_regular_file(std::filesystem::path(std::u8string(p.begin(), p.end())), ec) ? 1.0 : 0.0;
    }
    if (name == "console_open") return app_.layout_.consoleOpen ? 1.0 : 0.0;
    if (name == "console_selected") { // selected log rows
        const std::string text = app_.console_.logText(true);
        return double(std::count(text.begin(), text.end(), '\n'));
    }
    if (name == "confirm_session_off") return double(app_.confirmSessionOff_.size()); // commands whose pop-up is off until quit
    // Python scripting (app/Python.h): python_loads counts host loads (opening files must leave it 0).
    if (name == "python_loads") return app_.python_ ? app_.python_->loads() : 0.0;
    if (name == "python_loaded") return app_.python_ && app_.python_->loaded() ? 1.0 : 0.0;
    if (name == "python_enabled") return app_.python().enabled() ? 1.0 : 0.0;
    // Scripts from SCULPTFORGE_SCRIPT_PATH (tests/ui/python_script_path.sfui): how many are listed from the Scripts folder
    // and from the path; whether Run at start-up refuses every one of the path's.
    if (name == "python_scripts_listed") return double(app_.python().scripts().size());
    if (name == "python_path_scripts") return double(app_.python().pathScripts().size());
    if (name == "python_path_startup_refused") {
        PythonScripting& py = app_.python();
        bool all = true;
        for (const std::string& p : py.pathScripts()) all = !py.setRunAtStartup(p, true) && !py.runsAtStartup(p) && all;
        return all ? 1.0 : 0.0;
    }
    if (name == "touch_pin_menu") return ui::TouchPinMenuEntry().empty() ? 0.0 : 1.0; // the long-press menu is open
    if (name == "touch_pin_armed") return double(ui::TouchPinArmed());               // long presses that took, so far
    if (name == "my_panel_entries") return double(app_.layout_.myPanel.size());
    if (name.rfind("shelf_has_", 0) == 0) { // how many shelf slots hold the item (shelf_has_widget.color)
        const std::string id = name.substr(10);
        int n = 0;
        for (const auto* list : {&app_.layout_.topShelf, &app_.layout_.leftShelf, &app_.layout_.rightShelf, &app_.layout_.bottomShelf})
            n += int(std::count(list->begin(), list->end(), id));
        return n;
    }
    if (name == "command_palette_open") return app_.palette_.isOpen() ? 1.0 : 0.0;
    if (name == "customize") return app_.layout_.customize ? 1.0 : 0.0;
    if (name == "shelves_visible") return app_.layout_.shelvesVisible ? 1.0 : 0.0;
    if (name == "right_tray_open") return app_.layout_.rightTrayOpen ? 1.0 : 0.0;
    if (name == "left_tray_open") return app_.layout_.leftTrayOpen ? 1.0 : 0.0;
    if (name == "canvas_width") return double(app_.shell_.canvas.w / std::max(app_.uiScale_, 0.01f)); // logical px
    if (name == "canvas_height") return double(app_.shell_.canvas.h / std::max(app_.uiScale_, 0.01f));
    if (name == "canvas_height_pct") { // the 3D view's share of the window's height
        int ww = 0, wh = 0;
        SDL_GetWindowSize(app_.window_, &ww, &wh);
        return 100.0 * double(app_.shell_.canvas.h) / std::max(1.0, double(wh));
    }
    if (name == "canvas_area_pct") { // the 3D view's share of the window's area
        const ImVec2 d = ImGui::GetIO().DisplaySize;
        return 100.0 * double(app_.shell_.canvas.w) * double(app_.shell_.canvas.h) / std::max(1.0, double(d.x) * double(d.y));
    }
    if (name == "shelf_tabs" || name == "shelf_tab_min_px" || name == "shelf_tab_long_px") { // the shelves' edge lines: how many, the smallest press zone across, the shortest along (px)
        int n = 0;
        double minShort = 1e9, minLong = 1e9;
        for (int id = kEdgeTopShelf; id <= kEdgeBottomShelf; ++id) // (the shelves' lines)
            if (const EdgeSlot& e = app_.shell_.edge[id]; e.present) {
                ++n;
                minShort = std::min(minShort, double(e.side < 2 ? e.hit.w : e.hit.h));
                minLong = std::min(minLong, double(e.side < 2 ? e.hit.h : e.hit.w));
            }
        return name == "shelf_tabs" ? double(n) : n ? (name == "shelf_tab_min_px" ? minShort : minLong) : 0.0;
    }
    { // edge.<name>.present / .open / .span_pct / .off_edge_px / .x / .y / .w / .h (the line, window px) / .hit_x / .hit_y / .hit_w / .hit_h / .u / .v (the zone's middle as a window fraction)
        static const char* const kNames[] = {"top", "left", "right", "bottom", "lefttray", "righttray", "library"};
        if (name == "timeline_edge_gap_px") { // between the Timeline strip (or its tab) and the line on its edge of the model; -1: no line there
            double best = -1.0;
            const float y0 = app_.timelineStripY_, y1 = y0 + app_.timelineStripH_;
            if (app_.timelineStripH_ > 0.0f)
                for (const EdgeSlot& e : app_.shell_.edge) {
                    if (!e.present || e.side < 2) continue;
                    const double gap = e.side == 2 ? y0 - (e.line.y + e.line.h) : e.line.y - y1;
                    if (std::abs(gap) < 200.0 && (best < 0.0 || gap < best)) best = gap; // (the edge it lies along)
                }
            return best;
        }
        if (name == "edge_gap_min_px") { // the smallest gap between two halves on one edge (all solid: they read as two by it); -1 none shared
            double best = -1.0;
            for (int i = 0; i < kEdgeCount; ++i)
                for (int j = i + 1; j < kEdgeCount; ++j) {
                    const EdgeSlot &e = app_.shell_.edge[i], &f = app_.shell_.edge[j];
                    if (!e.present || !f.present || e.side != f.side) continue;
                    const bool v = e.side < 2;
                    const float a0 = v ? e.line.y : e.line.x, a1 = a0 + (v ? e.line.h : e.line.w), b0 = v ? f.line.y : f.line.x, b1 = b0 + (v ? f.line.h : f.line.w);
                    const double gap = std::max(a0, b0) - std::min(a1, b1);
                    if (best < 0.0 || gap < best) best = gap;
                }
            return best;
        }
        if (name.rfind("edge.", 0) == 0) {
            const size_t dot = name.find('.', 5);
            const std::string which = name.substr(5, dot == std::string::npos ? std::string::npos : dot - 5), field = dot == std::string::npos ? "present" : name.substr(dot + 1);
            for (int id = 0; id < kEdgeCount; ++id)
                if (which == kNames[id]) {
                    const EdgeSlot& e = app_.shell_.edge[id];
                    const ImVec2 d = ImGui::GetIO().DisplaySize;
                    if (field == "present") return e.present ? 1.0 : 0.0;
                    if (field == "open") return e.open ? 1.0 : 0.0;
                    const CanvasRect& cv = app_.shell_.canvas;
                    if (field == "span_pct") return e.side < 2 ? 100.0 * e.line.h / std::max(cv.h, 1.0f) : 100.0 * e.line.w / std::max(cv.w, 1.0f); // (its length, % of the model's edge)
                    if (field == "off_edge_px") { // how far the line lies from the model's own edge (0: on it; an open shelf's edge counts as on it)
                        if (e.side == 2) return std::abs(e.line.y - cv.y);
                        if (e.side == 3) return std::abs(e.line.y + e.line.h - (cv.y + cv.h));
                        return 0.0;
                    }
                    if (field == "x") return e.line.x;
                    if (field == "y") return e.line.y;
                    if (field == "w") return e.line.w;
                    if (field == "h") return e.line.h;
                    if (field == "hit_x") return e.hit.x;
                    if (field == "hit_y") return e.hit.y;
                    if (field == "hit_w") return e.hit.w;
                    if (field == "hit_h") return e.hit.h;
                    if (field == "u") return double(e.hit.x + e.hit.w * 0.5f) / std::max(1.0f, d.x);
                    if (field == "v") return double(e.hit.y + e.hit.h * 0.5f) / std::max(1.0f, d.y);
                }
        }
    }
    if (name == "fold_chips" || name == "fold_chip_reach_px" || name == "fold_chip_overlaps") { // the folded-edge chips drawn last frame: how many, the deepest reach into the model (logical px), pairs that overlap
        const std::vector<CanvasRect>& cs = app_.foldChips_;
        double reach = 0.0;
        int overlaps = 0;
        for (size_t i = 0; i < cs.size(); ++i) {
            reach = std::max(reach, double(std::min(cs[i].w, cs[i].h)) / std::max(0.01f, app_.uiScale_));
            for (size_t j = i + 1; j < cs.size(); ++j)
                if (cs[i].x < cs[j].x + cs[j].w && cs[j].x < cs[i].x + cs[i].w && cs[i].y < cs[j].y + cs[j].h && cs[j].y < cs[i].y + cs[i].h) ++overlaps;
        }
        return name == "fold_chips" ? double(cs.size()) : name == "fold_chip_reach_px" ? reach : double(overlaps);
    }
    if (name == "canvas_edge_left_u" || name == "canvas_edge_right_u" || name == "canvas_edge_top_v" || name == "canvas_edge_bottom_v") { // a point just inside the 3D view's edge, as a fraction of the window (hover_window)
        int ww = 0, wh = 0;
        SDL_GetWindowSize(app_.window_, &ww, &wh);
        const CanvasRect& c = app_.shell_.canvas;
        const float in = 8.0f * app_.uiScale_;
        return name == "canvas_edge_left_u"    ? double(c.x + in) / std::max(1, ww)
               : name == "canvas_edge_right_u" ? double(c.x + c.w - in) / std::max(1, ww)
               : name == "canvas_edge_top_v"   ? double(c.y + in) / std::max(1, wh)
                                               : double(c.y + c.h - in) / std::max(1, wh);
    }
    if (name == "grabbers_shown") { // edge lines drawn hot now (under the pointer, held, or the first-fold cue)
        int n = 0;
        for (const App::EdgeLook& l : app_.edgeLook_) n += l.drawn ? 1 : 0;
        return double(n);
    }
    if (name == "menu_size") return double(app_.menuSizePct());
    if (name == "handle_hint_drawn") return app_.handleHintDrawn_ || (app_.uiPrefs_.preview2027 && app_.p27_.hintDrawn) ? 1.0 : 0.0;
    if (name == "handle_hint_seen") return app_.layout_.handleHintSeen ? 1.0 : 0.0;
    if (name == "timeline_left_px") return double(app_.timelineStripX_); // the open history strip's edges (px; 0 / 0 when it is not the open strip)
    if (name == "timeline_right_px") return double(app_.timelineStripX_ + app_.timelineStripW_);
    if (name == "left_shelf_right_px") return app_.shell_.leftShelf.w > 0.0f ? double(app_.shell_.leftShelf.x + app_.shell_.leftShelf.w) : 0.0;
    if (name == "right_shelf_left_px") return app_.shell_.rightShelf.w > 0.0f ? double(app_.shell_.rightShelf.x) : double(app_.shell_.canvas.x + app_.shell_.canvas.w);
    if (name == "gizmo_left_px") return double(app_.axisGizmoCentre().x - kAxisGizmoDisc * app_.axisGizmoUnit()); // the corner gizmo's disc
    if (name == "sculpt_hint_seen") return app_.layout_.sculptHintSeen ? 1.0 : 0.0;
    if (name == "sheet_step") return double(app_.layout_.sheetStep); // the bottom sheet's resting height: 1 Compact, 2 Full
    if (name == "sheet_height") return app_.shell_.sheet ? double((app_.shell_.leftTray.w > 0.0f ? app_.shell_.leftTray.h : app_.shell_.rightTray.h) / std::max(app_.uiScale_, 0.01f)) : 0.0; // logical px
    if (name == "right_tray_width" || name == "left_tray_width") // the stored width (logical px): a drag lets go where it was dragged (240-480)
        return double(name == "right_tray_width" ? app_.layout_.rightTrayWidth : app_.layout_.leftTrayWidth);
    if (name == "left_shelf_stored") return double(app_.layout_.leftShelfWidth); // stored, 0 = the default
    if (name == "tray_sheet") return app_.shell_.sheet ? 1.0 : 0.0; // a tray is a sheet along the bottom (upright narrow window)
    if (name == "window_w" || name == "window_h") {
        int ww = 0, wh = 0;
        SDL_GetWindowSize(app_.window_, &ww, &wh);
        return name == "window_w" ? double(ww) : double(wh);
    }
    if (name == "dropdown_clearance") { // window px between the open drop-down's bottom edge and the window's bottom (the system's nav bar goes there)
        int ww = 0, wh = 0;
        SDL_GetWindowSize(app_.window_, &ww, &wh);
        const ImVec4 r = app_.sculptForgeLayout() ? app_.menuRect_ : app_.dropdownRect_; // (x, y, w, h)
        return double(wh) - double(r.y + r.w);
    }
    // A shelf drawn (not hidden for being empty outside Customize Shelves, #139): 0 top, 1 left, 2 right, 3 bottom.
    if (name.rfind("shelf_shown_", 0) == 0) {
        const CanvasRect* r[] = {&app_.shell_.topShelf, &app_.shell_.leftShelf, &app_.shell_.rightShelf, &app_.shell_.bottomShelf};
        const int k = std::atoi(name.c_str() + 12);
        return k >= 0 && k < 4 && r[k]->w > 0.0f && r[k]->h > 0.0f ? 1.0 : 0.0;
    }
    if (name == "left_handed") return app_.layout_.leftHanded ? 1.0 : 0.0;
    // The trays as drawn (logical px): their width, and the x of their screen-left edge (a tray's side shows in the mirrored layout).
    if (name == "right_tray_drawn_w") return std::round(double(app_.shell_.rightTray.w / app_.uiScale_));
    if (name == "left_tray_drawn_w") return std::round(double(app_.shell_.leftTray.w / app_.uiScale_));
    if (name == "right_tray_x") return std::round(double(app_.shell_.rightTray.x / app_.uiScale_));
    if (name == "left_tray_x") return std::round(double(app_.shell_.leftTray.x / app_.uiScale_));
    if (name == "left_tray_shown") return app_.shell_.leftTray.w > 0.0f ? 1.0 : 0.0;
    if (name == "right_tray_shown") return app_.shell_.rightTray.w > 0.0f ? 1.0 : 0.0; // drawn, not just set open (#107)
    if (name == "menu_rect_changes") { // times the open task menu moved or resized since the last read (a jitter is many)
        const int n = app_.menuRectChanges_;
        app_.menuRectChanges_ = 0;
        return double(n);
    }
    if (name == "shell_narrow") return app_.shell_.narrow ? 1.0 : 0.0;
    if (name == "touch_layout") return app_.touchLayout() ? 1.0 : 0.0; // fingers: no window buttons in the title bar
    // Spans (x from-to) drawn over each other last frame; names them in the log.
    auto overlaps = [](const std::vector<std::pair<float, float>>& b, const char* what) {
        int n = 0;
        for (size_t i = 0; i < b.size(); ++i)
            for (size_t j = i + 1; j < b.size(); ++j)
                if (b[i].first < b[j].second - 0.5f && b[j].first < b[i].second - 0.5f) {
                    std::printf("%s: %.0f-%.0f and %.0f-%.0f\n", what, b[i].first, b[i].second, b[j].first, b[j].second);
                    ++n;
                }
        return n;
    };
    if (name == "title_overlaps") return overlaps(app_.barSpans_, "title_overlaps"); // top bar widgets over each other
    if (name == "timeline_overlaps") return overlaps(app_.timelineSpans_, "timeline_overlaps"); // the timeline header's pieces
    if (name == "clipped_labels" || name.rfind("clipped_labels@", 0) == 0) { // clipped_labels@Extract: controls there whose
        // label was wider than the control last frame (all of them without @); names them in the log
        const std::vector<std::string> cut = Demo::clippedLabels(name.size() > 15 ? name.substr(15) : std::string());
        for (const std::string& c : cut) std::fprintf(stderr, "clipped label: %s\n", c.c_str());
        return double(cut.size());
    }
    if (name == "id_conflicts") return double(idConflictsSeen_.size()); // items that shared an ID in this run (named in the log)
    if (name == "offscreen_items" || name.rfind("offscreen_items@", 0) == 0) { // items drawn past the window's edge last frame
        // (#105); offscreen_items@##render_bridge: only those whose window/item name contains that; names them in the log
        const std::string scope = name.size() > 16 ? name.substr(16) : std::string();
        double n = 0;
        for (const std::string& o : Demo::offscreenItems())
            if (scope.empty() || o.find(scope) != std::string::npos) std::fprintf(stderr, "offscreen: %s\n", o.c_str()), ++n;
        return n;
    }
    if (name == "hscrolled_windows") { // shown windows scrolled sideways now (a sideways wheel moved them); names them
        int n = 0;
        for (ImGuiWindow* w : ImGui::GetCurrentContext()->Windows)
            if (w->Active && !w->Hidden && std::abs(w->Scroll.x) > 0.5f) {
                std::fprintf(stderr, "hscrolled: %s (%.0f px)\n", w->Name, w->Scroll.x);
                ++n;
            }
        return n;
    }
    if (name == "hscroll_windows") { // shown vertical windows (trays, side shelves) wider inside than out; names them
        int n = 0;
        for (ImGuiWindow* w : ImGui::GetCurrentContext()->Windows)
            if (w->Active && !w->Hidden && w->Size.y > w->Size.x && w->ScrollMax.x > 0.5f &&
                !(w->Flags & (ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_Popup))) {
                std::fprintf(stderr, "hscroll: %s (%.0f px over %.0f)\n", w->Name, w->ScrollMax.x, w->Size.x);
                ++n;
            }
        return n;
    }
    if (name.compare(0, 11, "past_right:") == 0) { // past_right:WINDOW: its items cut off at its right edge last frame
        const std::vector<std::string> past = Demo::pastRightEdge(name.substr(11));
        for (const std::string& p : past) std::fprintf(stderr, "past right edge: %s\n", p.c_str());
        return double(past.size());
    }
    if (name == "library_open") return app_.libraryBrowser_.open() ? 1.0 : 0.0;
    // The share of the screen that is free canvas, in percent: inside the 3D view and under no window (panels, pills, notes, sheets).
    if (name == "free_canvas_pct") {
        const CanvasRect c = app_.canvasRect();
        const ImVec2 view = ImGui::GetIO().DisplaySize;
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        constexpr int kN = 120;
        int freeCells = 0;
        if (std::getenv("SF_FREE_DEBUG")) {
            std::printf("canvas %g %g %g %g of %g %g\n", c.x, c.y, c.w, c.h, view.x, view.y);
            for (const ImGuiWindow* w : g.Windows)
                if (w->WasActive && !w->Hidden && !(w->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip)))
                    std::printf("win %s %g %g %g %g\n", w->Name, w->Pos.x, w->Pos.y, w->Size.x, w->Size.y);
        }
        for (int iy = 0; iy < kN; ++iy)
            for (int ix = 0; ix < kN; ++ix) {
                const ImVec2 at((float(ix) + 0.5f) * view.x / kN, (float(iy) + 0.5f) * view.y / kN);
                if (at.x < c.x || at.x >= c.x + c.w || at.y < c.y || at.y >= c.y + c.h) continue;
                bool covered = false;
                for (const ImGuiWindow* w : g.Windows)
                    if (w->WasActive && !w->Hidden && !(w->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip)) &&
                        std::strncmp(w->Name, "##Edge", 6) != 0 && !std::strstr(w->Name, "Divider") && // (the fold lines: hit areas, a hairline on screen)
                        (w->Size.x < view.x * 0.98f || w->Size.y < view.y * 0.98f) && at.x >= w->Pos.x && at.x < w->Pos.x + w->Size.x &&
                        at.y >= w->Pos.y && at.y < w->Pos.y + w->Size.y) {
                        covered = true;
                        break;
                    }
                if (!covered) ++freeCells;
            }
        return 100.0 * double(freeCells) / double(kN * kN);
    }
    // What stands in a person's way: the first start's card and bar, the switch note, any other note, card, tour, sheet or modal, the
    // one-time bubble and the Library strip.
    if (name == "first_start_popups")
        return double(int(app_.startPickShown_) + int(app_.startBarShown_) + int(app_.switch2027Note_) + int(app_.supportCardOpen()) +
                      int(app_.whatsNewOpen()) + int(app_.showWelcome_) + int(app_.quickTourOpen_) + int(app_.launchAppealOpen_) +
                      int(app_.firstLoadTurn_ != FirstLoadNote::None) + int(ImGui::GetTopMostPopupModal() != nullptr) +
                      int(app_.p27_.hintDrawn) + int(app_.libraryBrowser_.open()) + int(app_.calibrationBoxShown()) + int(app_.tierCardShowing()));
    if (name == "timeline_covers_windows") { // floating windows (not the shell) the Timeline strip or its tab is drawn over
        const ImGuiContext& g = *GImGui;
        int n = 0;
        for (const char* tn : {"##timeline", "##timeline_tab"}) {
            const ImGuiWindow* tw = ImGui::FindWindowByName(tn);
            if (!tw || !tw->Active || tw->Hidden) continue;
            for (int i = 0; i < g.Windows.Size; ++i) {
                const ImGuiWindow* w = g.Windows[i];
                if (w == tw || !w->Active || w->Hidden) continue;
                if (w->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Popup | ImGuiWindowFlags_Tooltip |
                                ImGuiWindowFlags_NoMouseInputs | ImGuiWindowFlags_NoBringToFrontOnFocus))
                    continue;
                if (std::strncmp(w->Name, "##timeline", 10) == 0 || !w->Rect().Overlaps(tw->Rect())) continue;
                int ti = -1;
                for (int j = 0; j < g.Windows.Size; ++j)
                    if (g.Windows[j] == tw) ti = j;
                if (i < ti) {
                    std::fprintf(stderr, "timeline_covers_windows: %s\n", w->Name);
                    ++n;
                }
            }
        }
        return double(n);
    }
    if (name == "guide_open") return app_.guide_.isOpen() ? 1.0 : 0.0;
    if (name == "guide_role_edge") return app_.guide_.roleShown() ? 1.0 : 0.0; // the guide window drew its Learn edge + strip
    if (name == "guide_load_failed") return app_.guide_.loadFailed() ? 1.0 : 0.0; // "Chapter ... not found" in the window
    if (name == "guide_chapters") return double(app_.guide_.chapterCount());
    if (name == "guide_hits") return double(app_.guide_.searchHits());
    const Document& doc = app_.doc_;
    if (name == "parts") return double(doc.partCount());
    if (name == "camera_inside") return partEnclosing(app_.doc_, app_.camera_.position()) >= 0 ? 1.0 : 0.0; // the eye is in a Part
    if (name == "import_over_bar") { // the import line's px of overlap with the 2027 brush bar
        const ImGuiWindow* bar = ImGui::FindWindowByName("##bar2027");
        for (const App::NoteBox& b : app_.noteBoxes_)
            if (b.id == "##importfit" && bar && bar->WasActive)
                return std::max(0.0f, std::min(b.rect.w, bar->Pos.y + bar->Size.y) - std::max(b.rect.y, bar->Pos.y));
        return 0.0;
    }
    if (name == "import_offer") return app_.importFit_.offer ? 1.0 : 0.0; // Scale to fit is on offer (PanelImportFit.cpp)
    if (name == "import_put_away") return double(app_.importFit_.hidden.size()); // Parts that stepped aside for an import
    if (name == "social_requests") return double(app_.socialRequests_); // Welcome icon row clicks
    if (name == "last_social") return double(app_.lastSocial_);
    if (name == "discord_requests") return double(app_.discordRequests_); // Join the community on Discord clicks
    if (name == "support_requests") return double(app_.supportPageRequests_); // Support SculptForge clicks
    if (name == "ai_enabled") return ai::aiEnabled() ? 1.0 : 0.0; // Preferences > AI (PanelAi.cpp)
    if (name == "connect_ai_open") return app_.showConnectAi_ ? 1.0 : 0.0; // Help > Connect an AI tool (PanelConnectAi.cpp)
    if (name == "discord_connects") return double(discord::connectAttempts()); // Show SculptForge on Discord: never in tests
    if (name == "discord_presence") return app_.discordPrefs_.enabled ? 1.0 : 0.0;
    if (name == "discord_mode") return double(int(app_.discordMode())); // what would be sent: 0 Idle, 1 Sculpting, 2 Painting
    if (name == "discord_options_note") return app_.discordPrefs_.optionsNote ? 1.0 : 0.0;
    if (name == "brushlab_prompt_len") return double(std::strlen(app_.chatInput_)); // Brush Lab's prompt (ui::PasteButton)
    if (name == "brushlab_top") { // the Brush Lab window's top, window px (App::liftFieldOverKeyboard)
        const ImGuiWindow* w = ImGui::FindWindowByName("Brush Lab");
        return w && w->Active ? double(w->Pos.y) : -1.0;
    }
    if (name == "field_over_keyboard") { // 1 while the focused field is under the on-screen keyboard (SoftKeyboard.h)
        const ImGuiContext& g = *GImGui;
        const float top = softkb::keyboardTop(app_.window_);
        return g.PlatformImeData.WantVisible && top > 0.0f &&
                       g.PlatformImeData.InputPos.y + g.PlatformImeData.InputLineHeight > top ? 1.0 : 0.0;
    }
    // The member-code box with its Sign in button while typed in: 1 when the keyboard or its window's edge hides any of it.
    if (name == "signin_box_hidden") {
        const float top = softkb::keyboardTop(app_.window_);
        if (!app_.signinTyping()) return -1.0;
        return app_.signinBoxClipped_ || (top > 0.0f && app_.signinBoxBottom_ > top) ? 1.0 : 0.0;
    }
    if (name == "field_bottom") { // the focused field's bottom, window px; -1 with none (SoftKeyboard.h)
        const ImGuiContext& g = *GImGui;
        return g.PlatformImeData.WantVisible ? double(g.PlatformImeData.InputPos.y + g.PlatformImeData.InputLineHeight) : -1.0;
    }
    if (name == "http_requests") return double(ai::httpRequestCount()); // every request this process started
    if (name == "generate_candidates") return double(app_.candidates_.size()); // Generate 3D's, waiting for a pick
    if (name == "generated_part") return double(app_.doc_.partIndex(app_.generatedPart_)); // the pick's Part (-1 none)
    if (name == "high_detail_part") { // its hidden high-detail copy: the index, -1 none (-2: shown)
        const int i = app_.doc_.partIndex(app_.highDetailPart_);
        return i < 0 ? -1.0 : app_.doc_.parts[size_t(i)].visible ? -2.0 : double(i);
    }
    if (name == "subdiv_levels") return double(subdivLevelCount(app_.doc_.mesh)); // the active Part's (0: none)
    if (name == "ai_provenance") { // the active Part's AI provenance tag: 0 none, 1 generated, 2 sculpting base, 3 reference
        const AiProvenance& ai = app_.doc_.activePartInfo().ai;
        return ai.empty() ? 0.0 : ai.role == AiProvenance::kSculptingBase ? 2.0 : ai.role == AiProvenance::kReference ? 3.0 : 1.0;
    }
    if (name == "start_bar") return app_.startBarShown_ ? (app_.startKeysOffer_ ? 2.0 : 1.0) : 0.0; // the first start's bar: 0 none, 1 the question, 2 the keys offer
    if (name == "start_pick") return app_.startPickShown_ ? 1.0 : 0.0;                              // the first start's interface choice is on screen
    if (name == "start_look") return double(app_.uiPrefs_.startLook);                                // -1 not asked, 0 Classic, 1 2027 preview
    if (name == "start_experience") return double(app_.uiPrefs_.startExperience);                    // -1 not asked, 0 new, 1 has sculpted before
    if (name == "start_settling") return app_.startSettling() ? 1.0 : 0.0;
    // The first-load boxes drawn this frame (FirstLoad.h, PanelFirstLoad.cpp): the welcome and the notes along the bottom.
    if (name.rfind("first_load_", 0) == 0) {
        const int frame = ImGui::GetFrameCount();
        std::vector<const App::NoteBox*> live;
        for (const App::NoteBox& b : app_.noteBoxes_)
            if (frame - b.frame <= 1) live.push_back(&b);
        if (name == "first_load_note") return double(int(app_.firstLoadTurn_)); // 0 none, 1 language, 2 tour offer, 3 tier card, 4 new look, 5 big mesh
        if (name == "first_load_boxes") return double(live.size());
        if (name == "first_load_overlaps") { // pairs of boxes on top of each other (more than a few px each way)
            int n = 0;
            for (size_t i = 0; i < live.size(); ++i)
                for (size_t j = i + 1; j < live.size(); ++j) {
                    const ImVec4 &a = live[i]->rect, &b = live[j]->rect;
                    if (std::min(a.z, b.z) - std::max(a.x, b.x) > 4.0f && std::min(a.w, b.w) - std::max(a.y, b.y) > 4.0f) ++n;
                }
            return double(n);
        }
        if (name == "first_load_outside_px") { // how far any box leaves the safe area
            const CanvasRect safe = app_.safeRect();
            float worst = 0.0f;
            for (const App::NoteBox* b : live)
                worst = std::max({worst, safe.x - b->rect.x, safe.y - b->rect.y, b->rect.z - (safe.x + safe.w), b->rect.w - (safe.y + safe.h)});
            return std::ceil(double(worst) - 0.5);
        }
        if (name == "first_load_centre_covered") { // a note over the middle of the 3D view (the welcome is the one box allowed there)
            const CanvasRect c = app_.noteRoom(); // (a phone: the whole safe area; a view under 560 px tall (a phone) has no clear middle: 0)
            const float cx = c.x + c.w * 0.5f, cy = c.y + c.h * 0.5f;
            int n = 0;
            if (c.h < 560.0f) return 0.0;
            for (const App::NoteBox* b : live)
                if (b->id != "##welcome" && cx >= b->rect.x && cx <= b->rect.z && cy >= b->rect.y && cy <= b->rect.w) ++n;
            return double(n);
        }
        if (name == "first_load_min_width_share") { // the narrowest box's width, % of the screen's short side
            const ImVec2 view = ImGui::GetIO().DisplaySize;
            float w = 1e9f;
            for (const App::NoteBox* b : live) w = std::min(w, b->rect.z - b->rect.x);
            return live.empty() ? -1.0 : std::round(double(w) / double(std::min(view.x, view.y)) * 100.0);
        }
        if (name == "first_load_text_px") return double(ImGui::GetFontSize()) * double(app_.noteTextScale_); // a note's body text on screen
    }
    if (name == "language_bar_open") return app_.languageBar_ ? 1.0 : 0.0; // the first start's "SculptForge is in..." note
    if (name == "welcome_open") return app_.showWelcome_ ? 1.0 : 0.0;
    // Dismiss controls (X, Close, Got it, Not now, Later...) drawn now: how many, and the smallest side of any hit area (ui::DismissHit
    // and friends file each one). On a touch layout (touch_display) every one is at least 44 px (ui::kMinTouchTarget).
    if (name == "dismiss_controls") return double(ui::DismissFrameStats().count);
    if (name == "dismiss_reachable") return double(ui::DismissFrameStats().inside);
    if (name == "dismiss_outside_px") return std::ceil(double(ui::DismissFrameStats().outside) - 0.5); // (hit rects past the window's edge: a control the finger can't reach)
    if (name == "dismiss_min_px") {
        const ui::DismissStats d = ui::DismissFrameStats();
        return d.count > 0 ? std::floor(double(d.minSide) + 0.5) : -1.0;
    }
    if (name == "welcome_close_hidden_px" || name == "welcome_x_hidden_px" || name == "welcome_scroll_px" || name == "welcome_scrolled_px") {
        const ImGuiWindow* w = ImGui::FindWindowByName("Welcome to SculptForge##welcome");
        if (!w || !w->WasActive) return -1.0;
        if (name == "welcome_scroll_px") return std::ceil(double(std::max(w->ScrollMax.y, app_.welcomeScrollMax_)) - 0.5);
        if (name == "welcome_scrolled_px") return std::ceil(double(app_.welcomeScrollY_) - 0.5);
        const bool close = name == "welcome_close_hidden_px";
        const ImVec4 r = close ? app_.welcomeCloseRect_ : app_.welcomeXRect_;
        const CanvasRect safe = app_.safeRect();
        // (the Close button sits in the scrolling part: its visible part is the window's inner rect; the X is the title bar's)
        const float x0 = std::max(safe.x, close ? w->InnerRect.Min.x : w->Pos.x), y0 = std::max(safe.y, close ? w->InnerRect.Min.y : w->Pos.y);
        const float x1 = std::min(safe.x + safe.w, close ? w->InnerRect.Max.x : w->Pos.x + w->Size.x);
        const float y1 = std::min(safe.y + safe.h, close ? w->InnerRect.Max.y : w->Pos.y + w->Size.y);
        const double out = std::max({double(x0 - r.x), double(y0 - r.y), double(r.z - x1), double(r.w - y1), 0.0});
        return std::ceil(out - 0.5);
    }
    if (name == "stroke_invert") return app_.strokeInvert_ ? 1.0 : 0.0; // the last or running stroke subtracts
    if (name == "brush_ring_inverted") { // the ring is drawn as a subtract ring (Alt held, or the toggle), wherever the pointer is
        const SDL_Keymod mod = app_.inputMods();
        return app_.invertToggle_ != (((mod & SDL_KMOD_ALT) != 0) || (app_.erasing() && app_.eraserAction() == PenAction::Invert)) ? 1.0 : 0.0;
    }
    if (name == "brush_ring_drawn") return app_.brushRingDrawn_ ? 1.0 : 0.0; // the sculpt view's brush ring (none after a finger lifts)
    if (name == "tooltip_shown") { // a hover tooltip is on screen (none may stay after a finger lifts: a finger has no hover)
        const ImGuiWindow* w = ImGui::FindWindowByName("##Tooltip_00");
        return w && w->WasActive && w->Active ? 1.0 : 0.0;
    }
    if (name == "welcome_text_px") { // the welcome's text size on screen (a phone's window used to shrink it to a third)
        const ImGuiWindow* w = ImGui::FindWindowByName("Welcome to SculptForge##welcome");
        if (!w || !w->WasActive) return -1.0;
        return std::floor(double(ImGui::GetFontSize() * w->FontWindowScale) + 0.5);
    }
    if (name == "welcome_bars_covered_px") { // a tablet: how far the welcome reaches over the menu bar or the shelves (0: inside the 3D view)
        const ImGuiWindow* w = ImGui::FindWindowByName("Welcome to SculptForge##welcome");
        if (!w || !w->WasActive) return -1.0;
        const CanvasRect safe = app_.safeRect(), c = app_.canvasRect();
        if (std::min(safe.w, safe.h) < 600.0f * app_.uiScale_) return 0.0; // (a phone's sheet takes the whole screen)
        const float x0 = std::max(c.x, safe.x), y0 = std::max(c.y, safe.y), x1 = std::min(c.x + c.w, safe.x + safe.w), y1 = std::min(c.y + c.h, safe.y + safe.h);
        const double out = std::max({double(x0 - w->Pos.x), double(y0 - w->Pos.y), double(w->Pos.x + w->Size.x - x1), double(w->Pos.y + w->Size.y - y1), 0.0});
        return std::ceil(out - 0.5);
    }
    if (name == "welcome_outside_px" || name == "welcome_overflow_px") {
        const ImGuiWindow* w = ImGui::FindWindowByName("Welcome to SculptForge##welcome");
        if (!w || !w->WasActive) return -1.0;
        if (name == "welcome_overflow_px") // content wider than the window: a button cut off at its right edge
            return std::ceil(std::max(double(w->ContentSize.x + 2.0f * w->WindowPadding.x - w->InnerRect.GetWidth()), 0.0) - 0.5);
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const double out = std::max({double(-w->Pos.x), double(-w->Pos.y), double(w->Pos.x + w->Size.x - screen.x),
                                     double(w->Pos.y + w->Size.y - screen.y), 0.0});
        return std::ceil(out - 0.5); // (rounding noise)
    }
    if (name == "recovery_card_open" || name == "recovery_card_outside_px" || name == "recovery_card_button_px") {
        const ImGuiWindow* w = ImGui::FindWindowByName("Welcome back##recovery"); // the Welcome back card (PanelRecovery.cpp)
        if (name == "recovery_card_button_px") return double(app_.recovery_.buttonH);
        if (name == "recovery_card_open") return w && w->WasActive ? 1.0 : 0.0;
        if (!w || !w->WasActive) return -1.0;
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const double out = std::max({double(-w->Pos.x), double(-w->Pos.y), double(w->Pos.x + w->Size.x - screen.x),
                                     double(w->Pos.y + w->Size.y - screen.y), 0.0});
        return std::ceil(out - 0.5);
    }
    if (name == "featured_shown") return app_.featuredCard() ? 1.0 : 0.0;       // the welcome's featured creator card has an entry
    if (name == "featured_watch_requests") return double(app_.featuredWatchRequests_);
    // Help > Quick tour (QuickTour.cpp): open, the slide (1-based), waiting aside after Show me, the one offer.
    if (name == "quick_tour_open") return app_.quickTourOpen_ ? 1.0 : 0.0;
    if (name == "quick_tour_win_w") { // the slide's window width on screen (an upright phone's 3D view column is far narrower)
        const ImGuiWindow* w = ImGui::FindWindowByName("New to SculptForge? A quick tour##quicktour");
        return w && w->WasActive ? double(w->Size.x) : -1.0;
    }
    if (name == "quick_tour_outside_px") { // how far the slide's window (or, after Show me, its waiting bar) sticks out of the screen
        const ImGuiWindow* w = ImGui::FindWindowByName("New to SculptForge? A quick tour##quicktour");
        if (!w || !w->WasActive) w = ImGui::FindWindowByName("##quicktour_aside");
        if (!w || !w->WasActive) return -1.0;
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        const double out = std::max({double(-w->Pos.x), double(-w->Pos.y), double(w->Pos.x + w->Size.x - screen.x),
                                     double(w->Pos.y + w->Size.y - screen.y), 0.0});
        return std::ceil(out - 0.5);
    }
    if (name == "quick_tour_aside_top") { // the waiting bar after Show me is not under another window at its centre: 1 on top, 0 covered, -1 not shown
        const ImGuiWindow* bar = ImGui::FindWindowByName("##quicktour_aside");
        if (!bar || !bar->WasActive) return -1.0;
        const ImVec2 mid(bar->Pos.x + bar->Size.x * 0.5f, bar->Pos.y + bar->Size.y * 0.5f);
        bool above = false; // (the windows are in drawing order, back to front)
        for (const ImGuiWindow* w : ImGui::GetCurrentContext()->Windows) {
            if (w == bar) { above = true; continue; }
            if (above && w->WasActive && !w->Hidden && !(w->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_NoMouseInputs)) &&
                mid.x >= w->Pos.x && mid.x < w->Pos.x + w->Size.x && mid.y >= w->Pos.y && mid.y < w->Pos.y + w->Size.y)
                return 0.0;
        }
        return 1.0;
    }
    if (name == "quick_tour_slide") return double(app_.quickTourSlide_ + 1);
    if (name == "quick_tour_aside") return app_.quickTourAside_ ? 1.0 : 0.0;
    if (name == "quick_tour_offer") return app_.quickTourOffer_ ? 1.0 : 0.0;
    if (name == "quick_tour_done") return app_.quickTourDone_ ? 1.0 : 0.0;
    if (name == "dropdown_open") return app_.dropdown_.empty() ? 0.0 : 1.0;
    if (name == "save_name_open") return app_.saveName_ ? 1.0 : 0.0; // the Save name sheet is up (a phone's Save As, PanelProject.cpp)
    if (name == "popups_open") return double(ImGui::GetCurrentContext()->OpenPopupStack.Size); // context menus and combos open
    if (name == "new_look_card_open") return app_.newLookCard_ ? 1.0 : 0.0; // "SculptForge has a new look" (0.10.7)
    if (name == "support_card_open") return app_.supportCardOpen() ? 1.0 : 0.0; // the support card at launch
    // The one big-mesh tip (BigMeshTip.h): open now, shown once (project.json), Preferences > Performance open.
    if (name == "big_mesh_tip_open") return app_.bigMeshTipOpen_ ? 1.0 : 0.0;
    if (name == "big_mesh_tip_done") return app_.bigMeshTipDone_ ? 1.0 : 0.0;
    if (name == "performance_prefs_open") {
        const auto& open = app_.layout_.openSubpalettes;
        return std::find(open.begin(), open.end(), "preferences.performance") != open.end() ? 1.0 : 0.0;
    }
    // What's New (WhatsNewPopup.cpp): open (1 while shown), its cards, Try it clicks; the guide chapter's contents
    // entries (versions in full, then groups) and its open sections.
    if (name == "whats_new_open") return app_.whatsNewOpen() ? 1.0 : 0.0;
    if (name == "whats_new_cards") return app_.whatsNewVersion() ? double(app_.whatsNewVersion()->cards.size()) : 0.0;
    if (name == "whats_new_note") return app_.whatsNewNote() ? 1.0 : 0.0; // the footer's membership line is showing
    if (name == "whats_new_scrolled") return app_.whatsNewScrolled() ? 1.0 : 0.0;
    if (name == "whats_new_more") return double(app_.whatsNewMore());
    if (name == "whats_new_button_contrast") return double(app_.whatsNewButtonContrast());
    if (name == "whats_new_overflow") return double(app_.whatsNewOverflow());
    if (name == "whats_new_lost_frames") return double(app_.whatsNewLostFrames());
    if (name == "whats_new_hidden_frames") return double(app_.whatsNewHiddenFrames());
    if (name == "whats_new_pictures") return double(app_.whatsNewPictures());
    if (name == "whats_new_pictures_missing") return double(app_.whatsNewPicturesMissing());
    if (name == "whats_new_tries") return double(app_.whatsNewTries_);
    if (name == "whats_new_contents") return double(app_.guide_.whatsNewContents().size());
    if (name == "whats_new_expanded") return double(app_.guide_.whatsNewExpanded());
    if (name == "custom_brush_active") return app_.doc_.activeBrush >= 0 && !app_.paintMode_ ? 1.0 : 0.0;
    if (name == "supporter") return app_.supportCardPrefs_.supporter ? 1.0 : 0.0;
    // The offline member key: a genuine one verified this run (1), the field's refusal showing (1), the plea blocked.
    if (name == "member_key_ok") return app_.supportCardPrefs_.memberKeyCode.empty() ? 0.0 : 1.0;
    if (name == "member_key_refused") return app_.memberKeyError_.empty() ? 0.0 : 1.0;
    if (name == "plea_blocked") return app_.pleaBlocked() ? 1.0 : 0.0;
    // The small membership card (Support.h): open (1), the sign-in running from it, member builds signed in.
    if (name == "member_card_open") return app_.memberCard_ != MemberMoment::None ? 1.0 : 0.0;
    if (name == "appeal_open") return app_.appealOpen_ ? 1.0 : 0.0;
    // The launch appeal (Support.h kLaunchAppeal): queued at startup, showing, its copy variant (0..2), shown this launch.
    if (name == "launch_appeal_queued") return app_.launchAppealQueued_ ? 1.0 : 0.0;
    if (name == "launch_appeal_open") return app_.launchAppealOpen_ ? 1.0 : 0.0;
    if (name == "launch_appeal_variant") return double(app_.launchAppealVariant_);
    if (name == "launch_appeal_hero") return double(app_.launchAppealHero_); // 0 the lion, 1 the Cyclops
    if (name == "launch_appeal_shown") return app_.launchAppealShown_ ? 1.0 : 0.0;
    if (name == "update_card_owed") return app_.supportCardPrefs_.updateOwed ? 1.0 : 0.0;
    if (name == "appeal_pending") return app_.appealPending_ ? 1.0 : 0.0;
    if (name == "member_card_pending") return app_.memberMomentPending_ != MemberMoment::None ? 1.0 : 0.0;
    if (name == "member_card_verifying") return app_.memberVerifying_ ? 1.0 : 0.0;
    if (name == "member_card_not_now") return double(app_.supportCardPrefs_.notNow);
    if (name == "member_card_saves") return double(app_.supportCardPrefs_.saves);
    if (name == "member_card_milestones") return double(app_.supportCardPrefs_.milestonesShown);
    if (name == "member_signed_in") return app_.memberSignedIn() ? 1.0 : 0.0;
    if (name == "part_thumbnails_stale") return app_.partThumbSchedule_.stale() ? 1.0 : 0.0;
    if (name == "part_thumbnails") { // Part panel thumbnails rendered (#43)
        double n = 0.0;
        for (const auto& [id, tex] : app_.partThumbs_) n += tex ? 1.0 : 0.0;
        return n;
    }
    if (name == "brush_looks") return double(app_.thumbs_.looksRequested()); // alpha looks the brush thumbnails were asked for (#208)
    if (name == "brush_builtin_looks") return double(app_.thumbs_.builtinLooksRequested()); // (built-in brushes that show an alpha)
    if (name == "thumbnails_regenerated") return double(app_.thumbs_.regenerated());
    if (name == "thumbnail_threads") return double(app_.thumbs_.runningThreads());
    if (name == "active_part") return double(doc.activePart);
    if (name == "parts_scroll_y") return std::floor(double(app_.partsScrollY_) + 0.5); // the Parts list's scroll (px)
    if (name == "extract_preview") return doc.extractPreviewCurrent() ? 1.0 : 0.0;
    if (name == "panel_preview") return app_.panel_.panel ? double(app_.panel_.panel->triangleCount()) : 0.0;
    if (name == "panel_ms") return app_.panel_.ms;
    if (name == "panel_setup_ms") return app_.panel_.setupMs;
    if (name == "panel_updates") return double(app_.panel_.updates);
    if (name == "boolean_preview") {
        const Mesh* r = app_.booleanPreviewMesh();
        return r ? double(r->triangleCount()) : 0.0;
    }
    if (name == "boolean_preview_voxel") return app_.boolPreview_ && app_.boolPreview_->shown.mesh && app_.boolPreview_->shown.voxel ? 1.0 : 0.0; // the shown result is a voxel one
    if (name == "boolean_preview_masked") { // masked vertices of the Boolean result the view shows (the active Part's mask drawn on it)
        const Mesh* r = app_.booleanPreviewMesh();
        size_t n = 0;
        if (r)
            for (float v : r->mask) n += v > 0.5f;
        return double(n);
    }
    if (name == "boolean_parts") return double(booleanPartIndices(doc).size());
    if (name == "boolean_cutters_hidden") return double(app_.hiddenCutters().size());
    if (name == "boolean_ghost") return app_.booleanGhostPart() >= 0 ? 1.0 : 0.0; // the picked cutter is drawn see-through
    if (name == "boolean_active_in_result") return app_.booleanPreviewDrawn(doc.activePartInfo().id) ? 1.0 : 0.0;
    if (name == "scene_min_x" || name == "scene_max_x") {
        const AABB b = app_.sceneBounds();
        return !b.valid() ? 0.0 : double(name == "scene_min_x" ? b.min.x : b.max.x);
    }
    if (name == "boolean_blend") // the active Part's Boolean blend radius (core/BooleanBlend.h)
        return doc.activePart >= 0 && doc.activePart < doc.partCount() ? double(doc.parts[size_t(doc.activePart)].booleanBlend) : -1.0;
    if (name == "boolean_preview_ms") return app_.boolPreview_ ? app_.boolPreview_->lastMs : 0.0; // the last run's time
    if (name == "boolean_preview_runs") return app_.boolPreview_ ? double(app_.boolPreview_->finished) : 0.0; // runs finished
    if (name == "boolean_preview_raw") return app_.boolPreview_ && app_.boolPreview_->raw ? 1.0 : 0.0; // Parts drawn as they are
    if (name == "boolean_preview_synced") return app_.boolPreview_ && app_.boolPreview_->synced ? 1.0 : 0.0; // stroke copied in
    if (name == "boolean_preview_raw_part") return app_.boolPreview_ ? double(app_.boolPreview_->rawPart) : 0.0; // drawn over it
    if (name == "open_edges") {
        std::map<std::pair<uint32_t, uint32_t>, int> edges;
        for (const auto& t : m.triangles)
            for (int k = 0; k < 3; ++k) ++edges[{std::min(t[k], t[(k + 1) % 3]), std::max(t[k], t[(k + 1) % 3])}];
        return double(std::count_if(edges.begin(), edges.end(), [](const auto& e) { return e.second == 1; }));
    }
    if (name == "solid_volume") { // the active Part's volume with its open borders capped (as Voxel Remesh caps them)
        Mesh capped;
        capped.positions = m.positions;
        capped.triangles = m.triangles;
        CloseHolesOptions o;
        o.refine = false;
        o.newGroup = false;
        CloseHolesStats stats;
        std::string error;
        closeHoles(capped, o, stats, error);
        double v = 0.0;
        for (const glm::uvec3& t : capped.triangles)
            v += glm::dot(glm::dvec3(capped.positions[t.x]),
                          glm::cross(glm::dvec3(capped.positions[t.y]), glm::dvec3(capped.positions[t.z])));
        return v / 6.0;
    }
    if (name == "linked_parts") return double(app_.doc_.linkCount(app_.doc_.activePart)); // (#94: 1 = not linked)
    if (name == "mirror_follow") { // 1 = the active Part's Mirror Copy pair follows, 0 = posed apart, -1 = not part of a pair
        const Document& d = app_.doc_;
        const int partner = d.mirrorPartner(d.activePart);
        if (partner < 0) return -1.0;
        const Part& copy = d.parts[size_t(d.parts[size_t(d.activePart)].mirrorOf ? d.activePart : partner)];
        return !copy.mirrorData || copy.mirrorData->follow ? 1.0 : 0.0;
    }
    if (name == "local_mirror_error") {
        // How far the active mesh is from mirror-symmetric about its own centre and axes (Symmetry X, Local), in permille of its
        // size: each vertex's mirror image against the nearest vertex. A stroke that honoured Local on a symmetric mesh leaves ~0.
        const Mesh& m = app_.doc_.mesh;
        if (m.vertexCount() == 0) return 0.0;
        const glm::vec3 pivot = symmetryPivot(m);
        const glm::mat3 f = m.frame.axes;
        const glm::mat3 mirror = f * glm::mat3(glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, 1)) * glm::transpose(f);
        const float diag = std::max(glm::length(m.bounds().extent()), 1e-6f);
        const float cap = diag * 0.05f;
        float worst = 0.0f;
        for (const glm::vec3& p : m.positions) {
            const glm::vec3 r = pivot + mirror * (p - pivot);
            const uint32_t v = app_.doc_.bvh.nearestVertex(m, r, cap);
            worst = std::max(worst, v == UINT32_MAX ? cap : glm::length(m.positions[v] - r));
        }
        return double(worst / diag * 1000.0f);
    }
    if (name == "partner_x") { // the X of the centre of the active Part's mirror partner (-1e9 when it has none)
        const int partner = app_.doc_.mirrorPartner(app_.doc_.activePart);
        return partner < 0 ? -1.0e9 : double(app_.doc_.partBounds(partner).center().x);
    }
    if (name == "part_moved") return app_.doc_.activePartInfo().moved() ? 1.0 : 0.0;
    if (name == "array_items") return double(app_.doc_.activePartInfo().array.items()); // (core/PartArray.h: 1 = no array)
    // Primitive settings (core/PrimitiveKit.h): 1 while the active Part is still exactly the primitive Append made.
    if (name == "primitive_fresh") return primitiveFresh(app_.doc_, app_.doc_.activePart) ? 1.0 : 0.0;
    if (name == "primitive_segments") { // (the check first: after undo it finds the settings the mesh matches)
        primitiveFresh(app_.doc_, app_.doc_.activePart);
        const PrimitiveState& st = app_.doc_.activePartInfo().data->primitive;
        return st.any() ? double(st.spec().segments) : -1.0;
    }
    if (name == "open_edges") return double(boundaryEdges(app_.doc_.mesh.triangles).size()); // 0 = closed (Solidify)
    if (name == "part_x") return double(app_.doc_.partBounds(app_.doc_.activePart).center().x);
    if (name == "part_min_x") return double(app_.doc_.partBounds(app_.doc_.activePart).min.x); // (Alt+drag Scale keeps that side)
    if (name == "part_max_x") return double(app_.doc_.partBounds(app_.doc_.activePart).max.x);
    if (name == "part_min_y") return double(app_.doc_.partBounds(app_.doc_.activePart).min.y); // (Ctrl+Alt+drag Scale clips it)
    if (name == "part_max_y") return double(app_.doc_.partBounds(app_.doc_.activePart).max.y); // (Ctrl+drag Scale clips it)
    if (name == "part_z_mm") return std::round(double(app_.doc_.partBounds(app_.doc_.activePart).center().z) * 1000.0);
    if (name == "mirror_weld_side") return double(app_.mirrorWeldSide_); // Make Symmetric's direction: 0 + to -, 1 - to +, 2 last stroke
    if (name == "mirror_visible_parts") return app_.mirrorVisibleParts() ? 1.0 : 0.0; // Symmetry > Mirror's choice in force
    if (name == "visible_parts")
        return double(std::count_if(doc.parts.begin(), doc.parts.end(), [](const Part& s) { return s.visible; }));
    if (name == "part0_undo_steps" || name == "part1_undo_steps") { // undo steps of Part 0 / 1 (by list position)
        const int i = name[4] - '0';
        return i < doc.partCount() ? double(doc.partUndo(i).undoCount()) : -1.0;
    }
    if (name == "buried_note") return doc.buriedPartNote().empty() ? 0.0 : 1.0; // the active Part sits inside a much denser visible one
    if (name == "edited_parts") { // Parts with undo history (the active one's lives in doc.undo); adding, renaming and deleting Parts aren't edits of one
        int n = 0;
        for (int i = 0; i < doc.partCount(); ++i) {
            const UndoStack& s = doc.partUndo(i);
            n += hasEditStep(s) ? 1 : 0;
        }
        return double(n);
    }
    if (name == "user_brushes")
        return double(std::count_if(doc.brushes.begin(), doc.brushes.end(), [](const BrushRecipe& b) { return isUserLibraryBrush(b); }));
    if (name == "library_files" || name == "vdm_files") { // .sfbrush / .sfvdm files in the user library
        const char* ext = name == "vdm_files" ? ".sfvdm" : ".sfbrush";
        const std::string& dir = brushLibraryPaths().userDir;
        std::error_code ec;
        size_t n = 0;
        if (!dir.empty())
            for (std::filesystem::directory_iterator it(std::filesystem::path(std::u8string(dir.begin(), dir.end())), ec), end;
                 !ec && it != end; it.increment(ec))
                n += it->path().extension() == ext;
        return double(n);
    }
    if (name == "masked") {
        size_t n = 0;
        for (float v : m.mask) n += v > 0.5f;
        return double(n);
    }
    if (name == "unmasked") { // vertices the mask leaves free (Insert's mask choice)
        size_t n = 0;
        for (uint32_t v = 0; v < m.vertexCount(); ++v) n += v >= m.mask.size() || m.mask[v] <= 0.5f;
        return double(n);
    }
    if (name == "masked_pos_x" || name == "masked_neg_x") { // masked vertices on each side of the X = 0 plane (mask strokes with symmetry)
        size_t n = 0;
        for (uint32_t v = 0; v < m.vertexCount() && v < m.mask.size(); ++v)
            n += m.mask[v] > 0.5f && (name == "masked_pos_x" ? m.positions[v].x > 0.0f : m.positions[v].x < 0.0f);
        return double(n);
    }
    if (name == "masked_far") { // masked vertices whose normal faces away from the camera (the far side of a thin part)
        const glm::vec3 fwd = app_.camera_.forward();
        size_t n = 0;
        for (size_t v = 0; v < m.mask.size() && v < m.normals.size(); ++v) n += m.mask[v] > 0.5f && glm::dot(m.normals[v], fwd) > 0.0f;
        return double(n);
    }
    if (name == "masked_steep") { // masked vertices whose normal is more than 50 degrees off the view (auto-mask View angle at 50)
        const glm::vec3 toward = -app_.camera_.forward();
        const float cosLimit = std::cos(glm::radians(50.0f)) - 0.01f;
        size_t n = 0;
        for (size_t v = 0; v < m.mask.size() && v < m.normals.size(); ++v) n += m.mask[v] > 0.01f && glm::dot(m.normals[v], toward) < cosLimit;
        return double(n);
    }
    if (name == "mask_blur_passes") return double(app_.maskBlurLastPasses_); // the last Blur click's passes
    if (name == "mask_blur_radius") return std::sqrt(double(app_.maskBlurLastPasses_)); // ... its reach (grows with sqrt passes)
    if (name == "micro_moved") { // micro grid points whose height changed since `snapshot` (-1: no micro level or snapshot)
        if (!m.micro || baseMicro_.size() != m.micro->disp.size()) return -1.0;
        size_t n = 0;
        const int16_t* d = m.micro->disp.data();
        for (size_t i = 0; i < baseMicro_.size(); ++i) n += d[i] != baseMicro_[i];
        return double(n);
    }
    if (name == "micro_masked" || name == "micro_mask_soft") { // micro grid points masked (>= half) / partly masked
        if (!m.micro) return -1.0;
        size_t n = 0;
        for (uint8_t v : m.micro->mask) n += name == "micro_masked" ? v >= 128 : v > 2 && v < 253;
        return double(n);
    }
    if (name == "mask_soft") { // vertices partly masked (a blurred edge)
        size_t n = 0;
        for (float v : m.mask) n += v > 0.01f && v < 0.99f;
        return double(n);
    }
    if (name == "selection_pressed") return app_.drag_ == App::Drag::Select ? 1.0 : 0.0; // a Ctrl+Shift / Ctrl press is waiting to become a click or a drag
    if (name == "selection_shown") return app_.drag_ == App::Drag::Select && app_.selectMoved_ ? 1.0 : 0.0;
    if (name == "selection_x0") return app_.selectPath_.empty() ? 0.0 : double(app_.selectPath_.front().x); // the shape's first point
    if (name == "selection_y0") return app_.selectPath_.empty() ? 0.0 : double(app_.selectPath_.front().y);
    if (name == "selection_w") return app_.selectPath_.empty() ? 0.0 : double(app_.mouseX_ - app_.selectPath_.front().x); // to the cursor
    if (name == "selection_h") return app_.selectPath_.empty() ? 0.0 : double(app_.mouseY_ - app_.selectPath_.front().y);
    if (name == "symmetry_x") return app_.symmetry_.x ? 1.0 : 0.0;
    if (name == "symmetry_y") return app_.symmetry_.y ? 1.0 : 0.0;
    if (name == "symmetry_enabled") { // 1 while the symmetry toggles can be clicked (Polygon mode greys them out)
        const Action* a = app_.actions_.find("transform.symmetry_x");
        return a && (!a->enabled || a->enabled()) ? 1.0 : 0.0;
    }
    if (name == "symmetry_z") return app_.symmetry_.z ? 1.0 : 0.0;
    // Radial and local symmetry (#63): the count while radial is on (0 off), its axis (0 X, 1 Y, 2 Z), local (1 on),
    // the copies every stroke makes, the brush cursors drawn last frame, the local centre.
    if (name == "symmetry_radial") return app_.symmetry_.radialOn() ? double(app_.symmetry_.radial) : 0.0;
    if (name == "radial_axis") return double(app_.symmetry_.radialAxis);
    if (name == "symmetry_local") return app_.symmetry_.local ? 1.0 : 0.0;
    if (name == "symmetry_copies") return double(Sculptor::copies(app_.symmetry_).size());
    if (name == "cursor_copies") return double(app_.symmetryCopiesDrawn_);
    if (name == "symmetry_pivot_x") return double(app_.symmetry_.pivot.x);
    if (name == "local_axes_turned") return app_.doc_.mesh.frame.axes != glm::mat3(1.0f) ? 1.0 : 0.0; // the Part's own axes (Local symmetry)
    // Timeline position (#63): 1 at the top of the viewport; the strip's top edge and the axis gizmo's centre as
    // fractions of the canvas height from its top (-1: the strip isn't shown).
    if (name == "timeline_top") return app_.uiPrefs_.timelineTop ? 1.0 : 0.0;
    // The Library strip's and the timeline strip's (or its tab's) heights in logical px (0: not shown), and the
    // Library's thumbnail size: compact by default (@factoberplay).
    if (name == "library_height")
        return app_.libraryBrowser_.open() ? double(LibraryBrowser::height(app_.layout_, 1.0f)) : 0.0;
    if (name == "picker_tile") // the brush / stroke / alpha picker tiles' edge, logical px
        return double(shell::pickerTile(ImGui::GetMainViewport()->Size.x / std::max(app_.uiScale_, 0.01f)));
    if (name == "picker_open") return pickerOpen() ? 1.0 : 0.0; // a brush / stroke / alpha / material picker is showing
    if (name == "sort_overflow") return std::round(double(PickerUi::sortOverflow())); // last Sort button past its window edge, px
    if (name == "library_y0") return std::round(double(app_.libraryBrowser_.shownMin().y)); // the strip as drawn, window px (0: not shown)
    if (name == "library_y1") return std::round(double(app_.libraryBrowser_.shownMax().y));
    if (name == "library_tile") return double(app_.layout_.libraryTile);
    if (name == "library_rows") return double(app_.layout_.libraryRows);
    if (name == "timeline_height") return std::round(double(app_.timelineStripH_ / std::max(app_.uiScale_, 0.01f)));
    // The style's minimum window height in unscaled px (32): switching looks must not scale it again each time.
    if (name == "ui_scale") return std::round(double(app_.uiScale_) * 100.0); // percent, as built now (#87)
    if (name == "glyphs_missing") return double(glyphs::missingLastFrame()); // drawn as "?" in the last frame
    if (name == "info_font_px") return double(app_.infoFontPx_); // the title strip's Verts / Tris / Part readout (12 px, or 15 for CJK)
    if (name == "glyphs_merged") return double(glyphs::mergedCount());       // typed characters taken from other fonts
    if (name == "font_atlas_kpx") { // the font atlas texture, thousands of pixels (its size: memory, upload time)
        const ImFontAtlas* a = ImGui::GetIO().Fonts;
        return std::round(double(a->TexWidth) * double(a->TexHeight) / 1000.0);
    }
    if (name == "font_height") { // the default UI font's size in pixels, as rasterised in the atlas
        const ImGuiIO& io = ImGui::GetIO();
        const ImFont* f = io.FontDefault ? io.FontDefault : io.Fonts->Fonts.empty() ? nullptr : io.Fonts->Fonts[0];
        return f ? double(f->FontSize) : 0.0;
    }
    if (name == "frame_height") return double(ImGui::GetFrameHeight()); // a button's height: font + style padding
    if (name == "panel_width") return double(app_.shell_.rightShelf.w); // the right shelf, 52 logical px
    if (name == "title_height") return double(app_.shell_.title.h);
    if (name == "style_popup_alpha") return double(ImGui::GetStyle().Colors[ImGuiCol_PopupBg].w);
    if (name == "style_menu_alpha") return double(ImGui::GetStyle().Colors[ImGuiCol_MenuBarBg].w);
    if (name == "style_window_alpha") return double(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w);
    if (name == "style_window_min") return double(ImGui::GetStyle().WindowMinSize.y / std::max(app_.uiScale_, 0.01f));
    // Draw > Camera > Gizmo size and View Figure: the axes' length in unscaled px (34 at Medium), the figure shown.
    if (name == "axis_gizmo_length") return double(34.0f * app_.axisGizmoUnit() / std::max(app_.uiScale_, 0.01f));
    if (name == "view_figure") return app_.uiPrefs_.showViewFigure && (!app_.calm2027() || (app_.uiPrefs_.preview2027Hidden & 8)) ? 1.0 : 0.0; // (calm 2027: off until asked for)
    // The calm layout and more space (Ui2027.cpp): how open each panel is (0 its pill, 1 open), where the dock / pill is.
    if (name == "p27_shelf_t") return double(app_.p27_.shelfT);
    if (name == "p27_dock_t") return double(app_.p27_.dockT);
    if (name == "bar_tray") return double(app_.p27_.barTray); // the 2027 bar: 0 closed, 1 Brush, 2 More
    if (name.compare(0, 10, "bar_brush:") == 0) return app_.brushInHandName() == name.substr(10) ? 1.0 : 0.0; // the brush the 2027 bar names
    if (name.compare(0, 9, "bar_slot:") == 0) { // its place among the controls the member put in the bar (-1: not one of them)
        const auto& v = app_.layout_.barSlots;
        const auto it = std::find(v.begin(), v.end(), name.substr(9));
        return it == v.end() ? -1.0 : double(it - v.begin());
    }
    if (name == "bar_tray_clear") { // the open tray's top, in window px under the middle of the view (< 0: it covers the middle)
        const CanvasRect c = app_.canvasRect();
        return double(app_.p27_.dock.y - 8.0f * app_.uiScale_ - app_.p27_.barTrayH - (c.y + c.h * 0.5f));
    }
    if (name == "bar_bubbles") return double(app_.p27_.barBubbles);
    if (name == "old_look_frames") return double(app_.p27_.oldLookFrames);
    if (name == "phone2027") return app_.phone2027() ? 1.0 : 0.0;
    if (name == "captions_cut") return double(app_.p27_.captionsCut);
    if (name.compare(0, 9, "bar_menu:") == 0) // the bar's own slot menu is on screen, for this slot
        return app_.p27_.barMenu.z > 0.0f && app_.p27_.barMenuSlot == name.substr(9) ? 1.0 : 0.0;
    if (name == "bar_menu_clear") { // the slot menu: above the bar and wholly inside the window
        const ImVec4 m = app_.p27_.barMenu;
        const ImVec2 d = ImGui::GetIO().DisplaySize;
        return m.z > 0.0f && m.x >= 0.0f && m.y >= 0.0f && m.x + m.z <= d.x && m.y + m.w <= app_.p27_.dock.y + 1.0f ? 1.0 : 0.0;
    }
    if (name == "sheet_cuts_history") { // a phone sheet's top edge inside the History chip
        const float top = app_.p27_.sheetRect.y, y = app_.timelineStripY_;
        return app_.p27_.sheet != 0 && y >= 0.0f && top > y + 1.0f && top < y + app_.timelineStripH_ - 1.0f ? 1.0 : 0.0;
    }
    if (name == "draw_sub") return app_.invertToggle_ ? 1.0 : 0.0; // Sub is the brushes' direction
    if (name == "bar_keep") return app_.p27_.barKeepOpen ? 1.0 : 0.0;
    if (name == "bar_tray_h") return double(app_.p27_.barTrayH);
    if (name == "bar_tray_asked") return double(app_.p27_.barTrayAsked); // the frames the open tray asked for
    if (name == "bar_full") return app_.p27_.barFull ? 1.0 : 0.0;
    if (name == "bar_hidden") return double(app_.p27_.barHidden);
    if (name == "p27_pill_t") return double(app_.p27_.pillT);
    if (name == "calm_2027") return app_.calm2027() ? 1.0 : 0.0;
    if (name == "pins_count") return double(app_.layout_.toolSections.size()); // this Bench's pinned Tool sections (0 = every section)
    if (name.compare(0, 10, "pin_index:") == 0) { // the place of a section in this Bench's list (-1: not on it), e.g. pin_index:tool.masking
        const auto& v = app_.layout_.toolSections;
        const auto it = std::find(v.begin(), v.end(), name.substr(10));
        return it == v.end() ? -1.0 : double(it - v.begin());
    }
    if (name == "all_tools_more") return double(app_.benchHidden_); // the N of "All tools - N more"
    if (name.compare(0, 9, "tool_row:") == 0) { // the place of a section in the All tools list (-1: not listed), e.g. tool_row:tool.bake
        const auto it = std::find(app_.toolRows_.begin(), app_.toolRows_.end(), name.substr(9));
        return it == app_.toolRows_.end() ? -1.0 : double(it - app_.toolRows_.begin());
    }
    if (name == "all_tools_open") return app_.allToolsOpen_ ? 1.0 : 0.0;
    if (name == "temp_shown") return double(app_.tempShown_.size()); // sections brought up from All tools for now (not pinned)
    if (name == "more_space") return app_.moreSpace2027() ? 1.0 : 0.0;
    if (name == "p27_dock_x" || name == "p27_dock_y" || name == "p27_dock_w" || name == "p27_dock_h") {
        const CanvasRect& r = app_.p27_.dock;
        return double(name.back() == 'x' ? r.x : name.back() == 'y' ? r.y : name.back() == 'w' ? r.w : r.h);
    }
    if (name == "glass_blur") return app_.glassBlurReady_ ? 1.0 : 0.0; // (the 2027 preview's glass shows the blurred 3D view)
    if (name == "view_figure_drawn") return app_.viewFigureOn() ? 1.0 : 0.0; // (on, and not a phone-sized window)
    // ... which figure (0 head, 1 skull, 2 the user's model), the triangles it draws and how far its farthest point is
    // from the centre (core/ViewFigure.h: at most kViewFigureTriangles, within kViewFigureRadius).
    if (name == "view_figure_refined") return app_.viewFigureRefined_ ? 1.0 : 0.0; // the full-quality picture (not the quick one drawn while turning)
    if (name == "view_figure_kind") return double(app_.uiPrefs_.viewFigureKind);
    if (name == "view_figure_triangles") return double(app_.viewFigureMesh().triangleCount());
    if (name == "view_figure_reach") {
        float reach = 0.0f;
        for (const glm::vec3& p : app_.viewFigureMesh().positions) reach = std::max(reach, glm::length(p));
        return double(reach);
    }
    // Draw > Camera > Screencast keys: the preference, and how many entries are on screen.
    if (name == "screencast_keys") return app_.uiPrefs_.screencastKeys ? 1.0 : 0.0;
    if (name == "screencast_presses") return double(app_.screencast_.presses());
    if (name == "screencast_entries") return double(app_.screencast_.shown(ImGui::GetTime()).size());
    // Draw > Camera > Corner gizmo (CornerGizmo.cpp): the widget shows (the preference, else by layout); what the corner
    // shows (0 hidden, 1 the axes, 2 the orientation widget); which corner and where the disc is; the dot under the
    // pointer; an eased camera turn running.
    if (name == "orientation_widget") return app_.uiPrefs_.showAxes && app_.orientationWidgetOn() ? 1.0 : 0.0;
    if (name == "corner_gizmo") return !app_.uiPrefs_.showAxes ? 0.0 : app_.orientationWidgetOn() ? 2.0 : 1.0;
    if (name == "corner_position") return double(app_.uiPrefs_.cornerPosition);
    if (name == "gizmo_arrows_outside") return app_.uiPrefs_.gizmoArrowsOutside ? 1.0 : 0.0;
    if (name == "axis_gizmo_x") return double(app_.axisGizmoCentre().x);
    if (name == "nav_hover_end") return double(app_.orientationWidgetHover(mouse_.x, mouse_.y)); // the dot under the pointer, -1 none
    if (name == "camera_moving") return app_.cameraMoving() ? 1.0 : 0.0;
    if (name == "view_moving") return app_.perf_.movingNow ? 1.0 : 0.0; // the view moved in the last few frames, whoever moved it (a press on the picture waits then)
    // The side view the axis gizmo names under it (0-5: +X +Y +Z -X -Y -Z, as axis_click), -1 between views.
    if (name == "axis_view") return double(axisGizmoAligned(app_.axisGizmoLayout()));
    // The shown model's projected vertices against the free area framing fits it into (App::freeCanvasArea: the canvas
    // less the open Library and the Sculpt Timeline strip), px: >= 0 when it clears the band above (below) it.
    if (name == "model_top_clear" || name == "model_bottom_clear") {
        const auto c = app_.canvasRect();
        const glm::vec4 area = app_.freeCanvasArea();
        const glm::mat4 vp = app_.camera_.projection() * app_.camera_.view();
        float top = 1e9f, bottom = -1e9f;
        auto at = [&](float ndcY) {
            const float y = c.y + (1.0f - ndcY) * 0.5f * c.h;
            top = std::min(top, y);
            bottom = std::max(bottom, y);
        };
        if (!forShownProjected(doc, vp, [&](float, float y) { at(y); })) return -1e9; // (the shown geometry; Frame fits that)
        if (const AABB b = app_.doc_.splats.empty() ? AABB() : app_.doc_.splats.bounds(0.9f); b.valid()) // (and any splats)
            for (int k = 0; k < 8; ++k) {
                const glm::vec4 h = vp * glm::vec4((k & 1) ? b.max.x : b.min.x, (k & 2) ? b.max.y : b.min.y, (k & 4) ? b.max.z : b.min.z, 1.0f);
                if (h.w <= 0.0f) return -1e9;
                at(h.y / h.w);
            }
        if (top > bottom) return -1e9;
        return name == "model_top_clear" ? double(top - (c.y + area.y * c.h)) : double(c.y + area.w * c.h - bottom);
    }
    // How much of the free area the shown geometry's projected outline leaves empty on its limiting axis, in percent (the
    // second F aims for about 1); negative when some of it is outside the area. silhouette_clipped_px: how far (px) it reaches out of it, 0 = nothing clipped.
    if (name == "silhouette_empty_pct" || name == "silhouette_clipped_px") {
        const auto c = app_.canvasRect();
        const glm::vec4 area = app_.freeCanvasArea();
        const glm::mat4 vp = app_.camera_.projection() * app_.camera_.view();
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        app_.forEachShownPoint(-1, [&](const glm::vec3& p) {
            const glm::vec4 h = vp * glm::vec4(p, 1.0f);
            if (h.w <= 0.0f) return;
            const float x = (h.x / h.w * 0.5f + 0.5f) * c.w, y = (0.5f - h.y / h.w * 0.5f) * c.h; // px from the canvas's top left
            x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
        });
        if (!(x1 >= x0)) return -1e9;
        const float ax0 = area.x * c.w, ax1 = area.z * c.w, ay0 = area.y * c.h, ay1 = area.w * c.h;
        if (name == "silhouette_clipped_px") return double(std::max({ax0 - x0, x1 - ax1, ay0 - y0, y1 - ay1, 0.0f}));
        return 100.0 * double(std::min(1.0f - (x1 - x0) / (ax1 - ax0), 1.0f - (y1 - y0) / (ay1 - ay0)));
    }
    // Where the scene's bounding-box centre is on the screen, px from the canvas's top-left (the view turned about the
    // pointer: how far it swings).
    if (name == "model_screen_x" || name == "model_screen_y") {
        const auto c = app_.canvasRect();
        const AABB b = app_.sceneBounds();
        if (!b.valid()) return -1e9;
        const glm::vec4 h = app_.camera_.projection() * app_.camera_.view() * glm::vec4(b.center(), 1.0f);
        if (h.w <= 0.0f) return -1e9;
        return name == "model_screen_x" ? double((h.x / h.w * 0.5f + 0.5f) * c.w) : double((1.0f - h.y / h.w) * 0.5f * c.h);
    }
    // How far the last stroke's place is from the middle of the free canvas area (what Frame last stroke centres it on),
    // px; -1 when there is no stroke to frame.
    if (name == "last_stroke_x" || name == "last_stroke_y") { // window px; -1 when there is none
        const auto p = app_.lastStrokePoint();
        const ImVec2 s = p ? project(*p) : ImVec2(-1.0f, -1.0f);
        return double(name == "last_stroke_x" ? s.x : s.y);
    }
    if (name == "last_stroke_off_centre_px") {
        const auto p = app_.lastStrokePoint();
        if (!p) return -1.0;
        const auto c = app_.canvasRect();
        const glm::vec4 area = app_.freeCanvasArea();
        const glm::vec4 h = app_.camera_.projection() * app_.camera_.view() * glm::vec4(*p, 1.0f);
        if (h.w <= 0.0f) return 1e9;
        const glm::vec2 at(c.x + (h.x / h.w * 0.5f + 0.5f) * c.w, c.y + (1.0f - h.y / h.w) * 0.5f * c.h);
        const glm::vec2 mid(c.x + (area.x + area.z) * 0.5f * c.w, c.y + (area.y + area.w) * 0.5f * c.h);
        return double(glm::distance(at, mid));
    }
    // The model's projected bounding box against the 3D view's sides, px: >= 0 when it fits across (a phone held upright
    // showed the middle of a model wider than the view: "nothing visible").
    if (name == "model_side_clear") {
        const auto c = app_.canvasRect();
        const AABB b = app_.sceneBounds();
        if (!b.valid()) return -1e9;
        const glm::mat4 vp = app_.camera_.projection() * app_.camera_.view();
        float left = 1e9f, right = -1e9f;
        for (int k = 0; k < 8; ++k) {
            const glm::vec3 p((k & 1) ? b.max.x : b.min.x, (k & 2) ? b.max.y : b.min.y, (k & 4) ? b.max.z : b.min.z);
            const glm::vec4 h = vp * glm::vec4(p, 1.0f);
            if (h.w <= 0.0f) return -1e9;
            const float x = c.x + (h.x / h.w * 0.5f + 0.5f) * c.w;
            left = std::min(left, x);
            right = std::max(right, x);
        }
        return double(std::min(left - c.x, c.x + c.w - right));
    }
    // Items of the left shelf (the brush tiles, the colour picker) past its visible bottom in the last frame.
    if (name == "left_shelf_width") return std::round(double(app_.shell_.leftShelf.w / app_.uiScale_)); // logical px
    if (name == "colour_cell_min") return std::floor(double(app_.colourCellMin_) + 0.5); // the shelf's smallest colour cell, logical px
    if (name == "left_tile_w") return std::round(double(app_.shelfTileW_[kShelfLeft])); // the left shelf's brush tile width, px as drawn
    if (name == "left_shelf_fit" || name == "right_shelf_fit") // the shrink-to-fit factor of a side shelf's tiles and picker, percent
        return std::round(100.0 * double(app_.shelfFit_[name[0] == 'l' ? kShelfLeft : kShelfRight]));
    if (name == "left_column_clipped") return double(app_.shelfClipped_[kShelfLeft]);
    if (name == "right_shelf_changes") return double(app_.rightShelfChanges_);
    if (name == "right_shelf_folded") return app_.rightShelfFolded_ ? 1.0 : 0.0;
    if (name == "right_column_clipped") return double(app_.shelfClipped_[kShelfRight]); // (the wheel scrolls to them)
    if (name == "size_slider_ring") return double(app_.sizeSliderRingAlpha_); // a Size slider's ring: 1 dragging, fading after
    if (name == "timeline_y" || name == "axis_gizmo_y") {
        const auto c = app_.canvasRect();
        if (name == "timeline_y")
            return app_.timelineStripY_ < 0.0f ? -1.0 : double((app_.timelineStripY_ - c.y) / std::max(c.h, 1.0f));
        const auto ends = app_.axisGizmoLayout();
        float y = 0.0f;
        for (const auto& e : ends) y += e.at.y;
        return double((y / float(ends.size()) - c.y) / std::max(c.h, 1.0f));
    }
    if (name == "hidden") {
        size_t n = 0;
        for (uint8_t h : m.hidden) n += h != 0;
        return double(n);
    }
    if (name == "moved_raised") { // the most any vertex rose along its snapshot normal since `snapshot` (0 = nothing added)
        if (basePositions_.size() != m.vertexCount() || baseNormals_.size() != basePositions_.size()) return -1.0;
        double up = 0.0;
        for (size_t v = 0; v < basePositions_.size(); ++v)
            up = std::max(up, double(glm::dot(m.positions[v] - basePositions_[v], baseNormals_[v])));
        return up;
    }
    if (name == "moved_raised_plane") { // the most any vertex rose along the last dab's plane (or its X mirror image, the lesser)
        const auto& f = app_.doc_.sculptor.lastFrame;
        if (basePositions_.size() != m.vertexCount() || !f.valid) return -1.0;
        const glm::vec3 n = f.normal, mirrored(-n.x, n.y, n.z);
        double up = 0.0;
        for (size_t v = 0; v < basePositions_.size(); ++v) {
            const glm::vec3 d = m.positions[v] - basePositions_[v];
            up = std::max(up, double(std::min(glm::dot(d, n), glm::dot(d, mirrored))));
        }
        return up;
    }
    if (name == "moved_mirror_x") { // the worst gap between a vertex's move since `snapshot` and its X mirror twin's, mirrored
        if (basePositions_.size() != m.vertexCount()) return -1.0;
        auto key = [](glm::vec3 p) {
            const auto q = [](float x) { return uint64_t(std::llround(double(x) * 1e5)) & 0x1fffff; };
            return q(p.x) | q(p.y) << 21 | q(p.z) << 42;
        };
        std::unordered_map<uint64_t, uint32_t> at;
        at.reserve(basePositions_.size());
        for (size_t v = 0; v < basePositions_.size(); ++v) at.emplace(key(basePositions_[v]), uint32_t(v));
        double worst = 0.0;
        for (size_t v = 0; v < basePositions_.size(); ++v) {
            const glm::vec3 b = basePositions_[v];
            const auto it = at.find(key(glm::vec3(-b.x, b.y, b.z)));
            if (it == at.end()) continue;
            const glm::vec3 d = m.positions[v] - b, e = m.positions[it->second] - basePositions_[it->second];
            worst = std::max(worst, double(glm::length(d - glm::vec3(-e.x, e.y, e.z))));
        }
        return worst;
    }
    if (name == "moved_masked") { // masked vertices (mask >= 0.5) that moved since `snapshot`
        if (basePositions_.size() != m.vertexCount()) return -1.0;
        double count = 0.0;
        for (size_t v = 0; v < basePositions_.size(); ++v)
            count += m.maskAt(uint32_t(v)) >= 0.5f && glm::length(m.positions[v] - basePositions_[v]) > 1e-6f ? 1.0 : 0.0;
        return count;
    }
    if (name == "moved_exact") { // vertices whose position differs in any bit from the `snapshot`
        if (basePositions_.size() != m.vertexCount()) return -1.0;
        return double(m.vertexCount() - size_t(std::count_if(basePositions_.begin(), basePositions_.end(), [&](const glm::vec3& b) {
            return std::memcmp(&b, &m.positions[size_t(&b - basePositions_.data())], sizeof(glm::vec3)) == 0;
        })));
    }
    if (name == "moved" || name == "moved_max" || name == "moved_sum" || name == "moved_out") {
        if (basePositions_.size() != m.vertexCount()) return -1.0; // no snapshot, or the topology changed
        double count = 0.0, maxD = 0.0, sum = 0.0, out = 0.0;
        for (size_t v = 0; v < basePositions_.size(); ++v) {
            const glm::vec3 d = m.positions[v] - basePositions_[v];
            const double len = glm::length(d);
            count += len > 1e-6 ? 1.0 : 0.0;
            maxD = std::max(maxD, len);
            sum += len;
            if (v < baseNormals_.size()) out += glm::dot(d, baseNormals_[v]);
        }
        return name == "moved" ? count : name == "moved_max" ? maxD : name == "moved_sum" ? sum : out;
    }
    if (name == "moved_off_stencil") { // vertices moved since `snapshot` that showed off the Stencil's image (#155)
        const Stencil& st = app_.doc_.stencil;
        if (basePositions_.size() != m.vertexCount() || !st.image) return -1.0;
        const CanvasRect c = app_.canvasRect();
        Stencil once = st;
        once.tile = false;
        once.visible = true;
        const StencilView view{&once, app_.camera_.projection() * app_.camera_.view(), c.h > 0.0f ? c.w / c.h : 1.0f};
        double count = 0.0;
        for (size_t v = 0; v < basePositions_.size(); ++v) {
            if (glm::length(m.positions[v] - basePositions_[v]) <= 1e-6f) continue;
            glm::vec2 at, uv;
            count += !view.canvasAt(basePositions_[v], at) || !once.imageCoord(at, view.canvasAspect, uv) ? 1.0 : 0.0;
        }
        return count;
    }
    if (name == "pen_pressure") return app_.penTracker_.raw();
    if (name == "pressure_status") { // 0 no pen yet, 1 on, 2 not detected, 3 not known yet
        const std::string st = app_.pressureStatus();
        return st == "Pressure: on" ? 1.0 : st == "Pressure: not detected" ? 2.0 : app_.penSeen_ ? 3.0 : 0.0;
    }
    if (name == "brush_pressure") return app_.strokePressure();
    if (name == "stroke_sample_pressure") return app_.lastStrokePressure_; // the last stroke sample's (dabs end there)
    if (name == "pen_lost_samples") return double(app_.penDiag_.lostSamples);
    if (name == "pen_axes_after_motion") return app_.penDiag_.axesAfterMotion ? 1.0 : 0.0;
    if (name == "stroking") return app_.drag_ == App::Drag::Stroke ? 1.0 : 0.0;
    if (name == "tablet_mouse_mode") return app_.uiPrefs_.tablet.mouseMode ? 1.0 : 0.0;
    if (name == "tablet_curve_gamma") return double(app_.uiPrefs_.tablet.curve.gamma); // 1 Linear, 0.55 Soft
    if (name == "tablet_view_speed") return double(app_.uiPrefs_.tablet.viewSpeed);
    if (name == "perf_trace") return perftrace::on() ? 1.0 : 0.0; // Help > Record a performance trace
    if (name == "perf_trace_long_frames" || name == "perf_trace_strokes" || name == "perf_trace_commands") {
        std::ifstream in(std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(perftrace::path().data()),
                                                             perftrace::path().size())));
        const std::string what = name == "perf_trace_long_frames" ? "  long frame " : name == "perf_trace_strokes" ? "  stroke " : "  command ";
        double n = 0.0;
        for (std::string row; std::getline(in, row);) n += row.find(what) != std::string::npos ? 1.0 : 0.0;
        return n;
    }
    if (name == "show_brush_mm_pref") return app_.uiPrefs_.showBrushMm ? 1.0 : 0.0; // Preferences > Interface
    if (name == "startup_splash_pref") return app_.uiPrefs_.startupSplash ? 1.0 : 0.0; // Preferences > Interface
    if (name == "startup_splash_enabled") return app_.splashEnabled_ ? 1.0 : 0.0;      // (never in a test: StartupSplash.h)
    if (name == "gl_context_current") return app_.glContext_ && SDL_GL_GetCurrentContext() == app_.glContext_ && gl::GetString(GL_VERSION) ? 1.0 : 0.0;
    if (name == "startup_splash_open") return app_.splash_ ? 1.0 : 0.0;
    if (name == "main_window_hidden") return app_.mainWindowHidden_ ? 1.0 : 0.0;
    if (name == "backface_culling") return app_.renderSettings_.backfaceCulling ? 1.0 : 0.0;
    if (name == "panel_scroll_y" || name == "panel_scroll_max" || name == "panel_scroll_short") { // the first panel window's body (panel_drag_bar)
        for (App::PanelWindow& p : app_.panelWindows_) {
            if (!p.ctx) continue;
            ImGuiContext* main = ImGui::GetCurrentContext();
            ImGui::SetCurrentContext(p.ctx);
            ImGuiWindow* win = ImGui::FindWindowByName("##panelbody");
            const double v = !win ? -1.0 : name == "panel_scroll_y" ? double(win->Scroll.y) : name == "panel_scroll_max" ? double(win->ScrollMax.y) : double(win->ScrollMax.y - win->Scroll.y);
            ImGui::SetCurrentContext(main);
            return v;
        }
        return -1.0;
    }
    if (name == "detached_panels") return double(app_.panelWindows_.size()); // in windows of their own (PanelWindows.cpp)
    if (name == "symmetry_line") return app_.uiPrefs_.showSymmetryLine ? 1.0 : 0.0; // View > Show symmetry line
    if (name == "symmetry_lines_drawn") return double(app_.symmetryLinesDrawn_); // (planes drawn last frame)
    if (name == "floor_grid") return app_.renderSettings_.floorGrid ? 1.0 : 0.0;
    if (name == "floor_height") return double(app_.renderSettings_.floorHeight); // (the visible Parts' lowest point)
    if (name == "floor_grid_fixed") return app_.uiPrefs_.floorGridFixed ? 1.0 : 0.0; // View > Display > Floor grid at Y=0
    if (name == "floor_grid_drawn") { // the 3D view drawn once more now: 1 if it drew the floor grid
        app_.benchmarkDrawMs(0);
        return app_.renderer_.floorGridDrawn() ? 1.0 : 0.0;
    }
    if (name == "xray") return app_.renderSettings_.xray ? 1.0 : 0.0;
    if (name == "xray_strength") return std::round((1.0 - double(app_.renderSettings_.xrayOpacity)) * 100.0); // See-through, in percent
    if (name == "view_ao") return app_.renderSettings_.ambientOcclusion ? 1.0 : 0.0;
    if (name == "view_shadows") return app_.renderSettings_.shadows ? 1.0 : 0.0;
    if (name == "occlusion_on") return app_.renderer_.occlusionWanted(app_.renderSettings_) ? 1.0 : 0.0; // shadows or AO shade the view
    if (name == "view_resolution") return double(app_.uiPrefs_.viewResolution);
    if (name == "light_yaw") return double(app_.renderSettings_.lightYaw);
    if (name == "light_pitch") return double(app_.renderSettings_.lightPitch);
    if (name == "light_intensity") return double(app_.renderSettings_.lightIntensity);
    if (name == "light_ambient") return double(app_.renderSettings_.lightAmbient);
    if (name == "lighting_studio_clay") // the view shows Studio clay exactly (Material > Viewport Shading > Lighting presets)
        return app_.currentLighting().sameLook(*findBuiltinLightingPreset("Studio clay")) ? 1.0 : 0.0;
    if (name == "lighting_mine") return double(app_.uiPrefs_.lightingPresets.size()); // the member's own presets
    if (name == "lighting_can_reset") return app_.lightingBefore_ ? 1.0 : 0.0;
    if (name == "lighting_previewing") return app_.lightingPreview_ ? 1.0 : 0.0; // the list is open and showing a look
    if (name == "env_rotation") return double(app_.renderSettings_.environmentRotation);
    if (name == "light_count") return double(app_.renderSettings_.lights.size()); // added lights (Material > Light > Lights)
    if (name == "added_light_yaw") return app_.renderSettings_.lights.empty() ? 0.0 : double(app_.renderSettings_.lights.back().yaw);
    if (name == "added_light_intensity") return app_.renderSettings_.lights.empty() ? 0.0 : double(app_.renderSettings_.lights.back().intensity);
    if (name == "shadow_strength") return double(app_.renderSettings_.shadowStrength);
    if (name == "lights_balance") return double(viewLightsBalance(app_.renderSettings_.lights)); // 1 = each light as its slider says
    if (name == "shadow_light_count") { // added lights that cast the shadows (0 or 1)
        int n = 0;
        for (const ViewLight& l : app_.renderSettings_.lights) n += l.shadows ? 1 : 0;
        return double(n);
    }
    if (name == "render_aspect") return double(app_.renderAspect_);
    if (name == "draw_ms") return app_.benchmarkDrawMs(30); // the 3D view drawn 30 times: ms per frame
    if (name == "drawn_triangles") { // the 3D view drawn once more now: the triangles it drew
        app_.benchmarkDrawMs(0);
        return double(app_.renderer_.lastDrawnTriangles());
    }
    if (name == "view_mean_luma" || name == "view_max_luma" || name == "view_clipped_share") {
        // The model's exposure in the view as drawn now (render/Occlusion.h pass included): over the pixels of the scene's
        // projected box in a 480x270 render with a black flat background, the mean luminance (0-255), the 99.5th
        // percentile (the highlights, one stray pixel apart) and the share of pixels at 250 or more (clipped), in percent.
        // The lights' balance test keeps a three-light setup within the one-light look's range (render_lights_balance.sfui).
        const int w = 480, h = 270;
        Camera cam = app_.camera_;
        cam.aspect = float(w) / float(h);
        RenderSettings rs = app_.renderSettings_;
        rs.gradientBackground = false;
        rs.backgroundColor = glm::vec3(0.0f);
        rs.environmentBackground = false;
        const AABB b = app_.sceneBounds();
        if (!b.valid()) return -1.0;
        const glm::mat4 vp = cam.projection() * cam.view();
        int x0 = w, x1 = -1, y0 = h, y1 = -1;
        for (int k = 0; k < 8; ++k) {
            const glm::vec3 q((k & 1) ? b.max.x : b.min.x, (k & 2) ? b.max.y : b.min.y, (k & 4) ? b.max.z : b.min.z);
            const glm::vec4 hc = vp * glm::vec4(q, 1.0f);
            if (hc.w <= 0.0f) return -1.0;
            const int px = int((hc.x / hc.w * 0.5f + 0.5f) * float(w)), py = int((0.5f - hc.y / hc.w * 0.5f) * float(h)); // (rows top-down)
            x0 = std::min(x0, px), x1 = std::max(x1, px), y0 = std::min(y0, py), y1 = std::max(y1, py);
        }
        x0 = std::clamp(x0, 0, w - 1), x1 = std::clamp(x1, 0, w - 1), y0 = std::clamp(y0, 0, h - 1), y1 = std::clamp(y1, 0, h - 1);
        if (x1 < x0 || y1 < y0) return -1.0;
        std::vector<uint8_t> rgba;
        std::string error;
        app_.syncScene();
        if (!app_.renderer_.renderToImage(cam, w, h, rs, rgba, error) || rgba.size() != size_t(w) * size_t(h) * 4) return -1.0;
        std::vector<float> luma;
        luma.reserve(size_t(x1 - x0 + 1) * size_t(y1 - y0 + 1));
        double sum = 0.0;
        size_t clipped = 0;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const uint8_t* px = &rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
                const float l = 0.2126f * px[0] + 0.7152f * px[1] + 0.0722f * px[2];
                luma.push_back(l);
                sum += l;
                if (l >= 250.0f) ++clipped;
            }
        if (luma.empty()) return -1.0;
        if (name == "view_mean_luma") return sum / double(luma.size());
        if (name == "view_clipped_share") return 100.0 * double(clipped) / double(luma.size());
        std::sort(luma.begin(), luma.end());
        return double(luma[std::min(luma.size() - 1, size_t(double(luma.size()) * 0.995))]);
    }
    if (name == "view_others_marks") {
        // Near-coplanar Parts (a garment, a Shell or a copy 0.5-2% off the body): the view against the same view with only
        // the active Part shown, as pixels whose grey level differs by more than 25. With the others wholly behind the
        // active Part (or it wholly over them) that is 0; each Part's fill stepped back by its own slope made them fight.
        const int w = 960, h = 540;
        Camera cam = app_.camera_;
        cam.aspect = float(w) / float(h);
        std::vector<uint8_t> all, solo;
        std::string error;
        app_.syncScene();
        if (!app_.renderer_.renderToImage(cam, w, h, app_.renderSettings_, all, error)) return -1.0;
        std::vector<bool> was;
        for (int i = 0; i < app_.doc_.partCount(); ++i) {
            was.push_back(app_.doc_.parts[size_t(i)].visible);
            if (i != app_.doc_.activePart) app_.doc_.parts[size_t(i)].visible = false;
        }
        app_.syncScene();
        const bool ok = app_.renderer_.renderToImage(cam, w, h, app_.renderSettings_, solo, error);
        for (size_t i = 0; i < was.size(); ++i) app_.doc_.parts[i].visible = was[i];
        app_.syncScene();
        if (!ok || solo.size() != all.size()) return -1.0;
        const auto luma = [](const std::vector<uint8_t>& v, size_t i) { return 0.2126 * v[i] + 0.7152 * v[i + 1] + 0.0722 * v[i + 2]; };
        size_t marks = 0;
        for (size_t i = 0; i < all.size(); i += 4) marks += std::abs(luma(all, i) - luma(solo, i)) > 25.0;
        return double(marks);
    }
    if (name == "micro_live_frames") return double(app_.renderer_.microLiveWait().frames); // (frames that shaded some of them: this wait's, or the last one's)
    if (name == "micro_live_uncounted_ms") return app_.renderer_.microLiveWait().uncountedMs(); // (a step of that shading by the clock, less the computing its price is made of: what its uploads waited)
    if (name == "micro_live_clusters") return double(app_.renderer_.microLiveClusters()); // (a big undo: drawn live, their shading waits)
    if (name == "micro_shading_off") { // fine points whose shading on the GPU differs in any bit from the same mesh's sent up whole
        if (const Mesh& m = app_.displayedMesh(); m.micro && m.micro->focus) return double(app_.renderer_.microFocusShadingOff(m)); // (its coarse grids and pages)
        const std::vector<uint32_t> now = app_.renderer_.readMicroShading();
        app_.displayedMesh().topologyDirty = true;
        app_.syncScene();
        const std::vector<uint32_t> whole = app_.renderer_.readMicroShading();
        if (now.empty() || now.size() != whole.size()) return -1.0;
        size_t off = 0;
        for (size_t i = 0; i < now.size(); ++i) off += now[i] != whole[i];
        return double(off);
    }
    if (name == "view_stale") {
        // gh#184: the view as the GPU holds it after the edits so far, against the same mesh sent up whole again: the
        // mean per-pixel difference (0-255) of the two renders. Stale GPU data (an undone stroke still drawn) shows here.
        const int w = 480, h = 270;
        Camera cam = app_.camera_;
        cam.aspect = float(w) / float(h);
        std::vector<uint8_t> now, whole;
        std::string error;
        app_.syncScene();
        if (!app_.renderer_.renderToImage(cam, w, h, app_.renderSettings_, now, error)) return -1.0;
        app_.displayedMesh().topologyDirty = true; // (a full upload)
        app_.syncScene();
        if (!app_.renderer_.renderToImage(cam, w, h, app_.renderSettings_, whole, error) || whole.size() != now.size()) return -1.0;
        uint64_t sum = 0;
        for (size_t i = 0; i < now.size(); ++i) sum += uint64_t(std::abs(int(now[i]) - int(whole[i])));
        return double(sum) / double(std::max<size_t>(1, now.size()));
    }
    if (name == "micro_live_edge_pixels" || name == "micro_live_edge_off" || name == "micro_live_edge_off_95" || name == "micro_live_edge_off_without") {
        // Live clusters at their chunks' edges (MicroRenderer::sendGhosts): the pixels that look different without the heights beside the edge, and how far those
        // are from the finished shading (mean, 0-255; _95: what 95 % of them stay within), with the heights and without. Worked out by the first name; the finished shading ends the wait, so the
        // others, asked after it, say what it found.
        static double off = -1.0, off95 = -1.0, without = -1.0;
        if (name == "micro_live_edge_off") return off;
        if (name == "micro_live_edge_off_95") return off95;
        if (name == "micro_live_edge_off_without") return without;
        off = off95 = without = -1.0;
        const int w = 960, h = 540;
        Camera cam = app_.camera_;
        cam.aspect = float(w) / float(h);
        std::vector<uint8_t> now, bare, whole;
        std::string error;
        app_.syncScene();
        const auto draw = [&](std::vector<uint8_t>& to) { return app_.renderer_.renderToImage(cam, w, h, app_.renderSettings_, to, error); };
        if (!draw(now)) return -1.0;
        MicroRenderer::tryNoGhosts = true;
        const bool drawn = draw(bare);
        MicroRenderer::tryNoGhosts = false;
        app_.displayedMesh().topologyDirty = true; // (a full upload)
        app_.syncScene();
        if (!drawn || !draw(whole) || now.size() != whole.size() || bare.size() != whole.size()) return -1.0;
        const size_t channels = whole.size() / (size_t(w) * size_t(h));
        uint64_t with = 0, less = 0;
        size_t pixels = 0;
        std::vector<int> each;
        for (size_t p = 0; p < size_t(w) * size_t(h); ++p) {
            int far = 0, a = 0, b = 0;
            for (size_t i = p * channels; i < (p + 1) * channels; ++i)
                far = std::max(far, std::abs(int(now[i]) - int(bare[i]))), a = std::max(a, std::abs(int(now[i]) - int(whole[i]))), b = std::max(b, std::abs(int(bare[i]) - int(whole[i])));
            if (far > 2) ++pixels, each.push_back(a), with += uint64_t(a), less += uint64_t(b);
        }
        std::sort(each.begin(), each.end());
        if (pixels) off = double(with) / double(pixels), without = double(less) / double(pixels), off95 = double(each[(pixels * 95 + 99) / 100 - 1]);
        SDL_Log("live edges: %zu pixels, off the finished shading by %.2f, 95 %% within %.0f, without the heights beside them by %.2f (of 255)", pixels, off, off95, without);
        return double(pixels);
    }
    if (name == "view_vs_mark" || name == "view_nearer_mark") {
        // view_vs_mark: the view as the GPU holds it now (not synced first) against mark_view's: mean pixel difference 0-255.
        // view_nearer_mark: how much nearer that is than to `mark_view other`'s (negative: the view is nearer the other). A stroke
        // running changes the whole shading a little, so the distance to one mark alone can't tell "undone" from "still shown".
        std::vector<uint8_t> now;
        if (gViewMark.empty() || !renderLiveView(app_, now, app_.camera_, app_.renderSettings_, app_.renderer_) || now.size() != gViewMark.size())
            return -1.0;
        const auto distance = [&now](const std::vector<uint8_t>& mark) {
            uint64_t sum = 0;
            for (size_t i = 0; i < now.size(); ++i) sum += uint64_t(std::abs(int(now[i]) - int(mark[i])));
            return double(sum) / double(std::max<size_t>(1, now.size()));
        };
        if (name == "view_vs_mark") return distance(gViewMark);
        if (gViewMarkOther.size() != now.size()) return -1.0;
        return distance(gViewMarkOther) - distance(gViewMark);
    }
    // Strokes on the stroke thread (interactive_strokes on; AsyncStroke.cpp): the stroke now running places its dabs there,
    // and the last one is still being placed (draining) or the thread is busy.
    if (name == "stroke_async") return app_.asyncStroke_ ? 1.0 : 0.0;
    if (name == "brush_list") return app_.doc_.bvh.hasVertexOwners() ? 2.0 : app_.doc_.bvh.vertexOwnersStarted() ? 1.0 : 0.0; // the brush search's owner list: 0 none, 1 half made, 2 ready
    if (name == "brush_list_longest_ms") return app_.doc_.bvh.vertexOwnersLongestMs(); // its longest step so far
    if (name == "strokes_waiting") return app_.strokesWaiting() || app_.doc_.sculptor.strokeActive() ? 1.0 : 0.0; // (any stroke not on the mesh yet)
    if (name == "unsaved") return app_.unsaved() ? 1.0 : 0.0;               // (what the title's star shows; dirty: the document alone)
    if (name == "solver_batches") return double(app_.commits_); // batches of dabs the stroke thread has handed back
    if (name == "heavy_open") return app_.heavyOpen_.empty() ? 0.0 : 1.0;  // a large model waits for its card to be seen
    if (name == "heavy_open_waiting") return double(app_.openAfter_.size()); // models asked for while one has its card
    if (name == "heavy_open_presented") return double(app_.heavyOpenPresented_); // frames with the card on the window before the load
    if (name == "stroke_closing_dabs") return double(app_.strokeClosingDabs_);
    if (name == "stroke_end_leftovers") return double(app_.strokeEndLeftovers_);
    if (name == "stroke_end_repacks") return double(app_.strokeEndRepacks_);
    if (name == "stroke_draining") return app_.strokeDraining() || app_.solverBusy() ? 1.0 : 0.0;
    if (name == "held_press_frames") return double(app_.heldPressFrames_); // held presses that waited for the picture of a model changed just before
    if (name == "commands_waiting") return double(app_.drainQueue_.size()); // what was asked for while a stroke is being laid: an undo, the next press
    if (name == "background_dabs") return app_.backgroundDabs() ? 1.0 : 0.0;
    if (name == "render_tier") return double(int(currentTierConfig().tier)); // 0 Software, 1 Laptop, 2 Workstation (the render profile)
    if (name == "view_budget") { // the triangles a frame may draw before a mesh goes coarse (render/Clusters.h viewTriangleBudget)
        RenderSettings still = app_.renderSettings_;
        still.motionProxy = false;
        return double(app_.renderer_.triangleBudget(still));
    }
    if (name == "coarse_clusters") { // the 3D view drawn once more now: the clusters it drew at a coarse level
        app_.benchmarkDrawMs(0);
        return double(app_.renderer_.coarseDrawnClusters());
    }
    if (name == "timelapse_ffmpeg_dialog") return app_.timelapseFfmpegDialogOpen() ? 1.0 : 0.0; // "The timelapse needs ffmpeg"
    if (name == "timelapse_flicker") {
        // The timelapse's frames on a static camera (320x180, as renderTimelapseFrame draws them): through the
        // history, then a hold on the last step. Held frames show the same model from the same place, so they must
        // match: the largest mean per-pixel luma change (0-255) between consecutive held frames.
        Timeline* t = Timeline::of(app_.doc_.undo);
        if (!t || t->cursor() == 0) return -1.0;
        const size_t last = t->cursor();
        Camera cam = app_.camera_;
        cam.frame(app_.sceneBounds());
        cam.pitch = app_.camera_.pitch;
        cam.distance *= 0.72f;
        cam.aspect = 320.0f / 180.0f;
        std::vector<uint8_t> prev, rgba;
        double worst = 0.0;
        std::string err;
        for (size_t step = 0; step <= last + 6; ++step) {
            const size_t at = std::min(step, last);
            if (at != t->cursor() && !t->seek(app_.doc_, at, &err)) return -2.0;
            if (!app_.renderTimelapseFrame(cam, 320, 180, rgba, err)) return -3.0;
            if (step > last && prev.size() == rgba.size()) {
                double sum = 0.0;
                for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
                    const auto luma = [](const uint8_t* p) { return 0.2126 * p[0] + 0.7152 * p[1] + 0.0722 * p[2]; };
                    sum += std::abs(luma(&rgba[i]) - luma(&prev[i]));
                }
                worst = std::max(worst, sum / double(rgba.size() / 4));
            }
            prev.swap(rgba);
        }
        return worst;
    }
    if (name == "timelapse_fit" || name == "timelapse_fill") {
        // The timelapse's camera (App::timelapseCamera, whatever the live view is) against the model: at
        // every step, the scene's bounds seen from eight sides of the turn. _fit = the largest |x| or |y| of a bounds corner in
        // the frame (1 = at its edge; under 1 = all of the model in view; planes that clip it count as outside), _fill = the same for the tightest side
        // (the model is not a speck: over 0.4). Also the near / far planes must hold the whole box (a failure to measure fails both).
        const double bad = name == "timelapse_fit" ? 1e9 : -1.0; // (a failure fails either check)
        Timeline* t = Timeline::of(app_.doc_.undo);
        if (!t || t->cursor() == 0) return bad;
        const size_t last = t->cursor();
        const Camera base = app_.timelapseCamera(t, 16.0f / 9.0f);
        double worst = 0.0, tight = 1e9;
        std::string err;
        for (size_t step = 0; step <= last; ++step) { // (every step of the history)
            if (!t->seek(app_.doc_, step, &err)) return bad;
            const AABB b = app_.sceneBounds();
            if (!b.valid()) return bad;
            for (int turn = 0; turn < 8; ++turn) {
                Camera cam = base;
                cam.yaw = base.yaw + 0.7853982f * float(turn);
                const glm::mat4 vp = cam.projection() * cam.view();
                double side = 0.0;
                for (int c = 0; c < 8; ++c) {
                    const glm::vec4 p = vp * glm::vec4(c & 1 ? b.max.x : b.min.x, c & 2 ? b.max.y : b.min.y, c & 4 ? b.max.z : b.min.z, 1.0f);
                    if (!(p.w > 0.0f) || std::abs(p.z) > p.w) return bad;
                    side = std::max({side, double(std::abs(p.x / p.w)), double(std::abs(p.y / p.w))});
                }
                worst = std::max(worst, side);
                tight = std::min(tight, side);
            }
            if (const char* dump = std::getenv("SF_TL_DUMP")) { // (for looking while developing)
                std::vector<uint8_t> rgba;
                if (app_.renderTimelapseFrame(base, 640, 360, rgba, err)) {
                    std::FILE* f = std::fopen((std::string(dump) + "/f" + std::to_string(step) + ".ppm").c_str(), "wb");
                    if (f) {
                        std::fprintf(f, "P6 640 360 255\n");
                        for (size_t i = 0; i + 3 < rgba.size(); i += 4) std::fwrite(&rgba[i], 1, 3, f);
                        std::fclose(f);
                    }
                }
            }
        }
        t->seek(app_.doc_, last, &err);
        return name == "timelapse_fit" ? worst : tight;
    }
    if (name == "timelapse_micro_change" || name == "timelapse_micro_stale") {
        // Strokes on a Micro level in the timelapse (member bug, 0.13.9: "recorded nothing inside the micro"). The frame
        // after step 1 (the script's Micro level, no stroke yet) and at the last step, as renderTimelapseFrame draws
        // them (static camera, 320x180):
        // _change = mean per-pixel difference (0-255) between the two (the strokes must show);
        // _stale = the last step's frame against the same frame with the whole level sent up again (0 = nothing missed).
        Timeline* t = Timeline::of(app_.doc_.undo);
        if (!t || t->cursor() == 0) return -1.0;
        const size_t last = t->cursor();
        Camera cam = app_.camera_;
        cam.frame(app_.sceneBounds());
        cam.pitch = app_.camera_.pitch;
        cam.distance *= 0.72f;
        cam.aspect = 320.0f / 180.0f;
        std::vector<uint8_t> first, end, whole;
        std::string err;
        if (!t->seek(app_.doc_, 1, &err) || !app_.renderTimelapseFrame(cam, 320, 180, first, err)) return -2.0;
        if (!t->seek(app_.doc_, last, &err) || !app_.renderTimelapseFrame(cam, 320, 180, end, err)) return -3.0;
        app_.displayedMesh().topologyDirty = true; // (a full upload)
        if (!app_.renderTimelapseFrame(cam, 320, 180, whole, err) || whole.size() != end.size() || first.size() != end.size())
            return -4.0;
        const std::vector<uint8_t>& other = name == "timelapse_micro_change" ? first : whole;
        uint64_t sum = 0;
        for (size_t i = 0; i < end.size(); ++i) sum += uint64_t(std::abs(int(end[i]) - int(other[i])));
        return double(sum) / double(std::max<size_t>(1, end.size()));
    }
    if (name == "gl_errors") { // GL errors the uploads and draws found so far (the 3D view drawn once more first)
        app_.benchmarkDrawMs(0);
        return double(Renderer::glErrorCount());
    }
    if (name == "render_stale_diff") {
        // What the GPU holds now (patches, a hide after a remeshing stroke) against the same mesh sent up whole: the mean
        // per-pixel difference (0-255) of the two frames, from the front and from behind (0 = nothing stale; shards of a
        // stale index buffer, #244, show as a few units).
        std::string err;
        Camera cam = app_.camera_;
        cam.frame(app_.sceneBounds());
        cam.aspect = 640.0f / 360.0f;
        double worst = 0.0;
        for (int side = 0; side < 2; ++side) {
            cam.yaw = app_.camera_.yaw + 3.1415927f * float(side);
            std::vector<uint8_t> now, whole;
            if (!app_.renderTimelapseFrame(cam, 640, 360, now, err) || !app_.renderTimelapseFrame(cam, 640, 360, now, err)) return -1.0; // (twice: the first frame settles what a stroke left pending)
            app_.displayedMesh().topologyDirty = true; // (a full upload)
            if (!app_.renderTimelapseFrame(cam, 640, 360, whole, err) || whole.size() != now.size()) return -2.0;
            uint64_t sum = 0;
            for (size_t i = 0; i < now.size(); ++i) sum += uint64_t(std::abs(int(now[i]) - int(whole[i])));
            worst = std::max(worst, double(sum) / double(std::max<size_t>(1, now.size())));
        }
        return worst;
    }
    if (name == "mesh_max_edge") { // the longest edge of the shown Part as a fraction of its bounding box diagonal (shards of spikes are long)
        const Mesh& m = app_.displayedMesh();
        glm::vec3 lo(1e30f), hi(-1e30f);
        for (const glm::vec3& p : m.positions) lo = glm::min(lo, p), hi = glm::max(hi, p);
        const float diag = std::max(glm::length(hi - lo), 1e-9f);
        float longest = 0.0f;
        for (const glm::uvec3& t : m.triangles)
            for (int c = 0; c < 3; ++c) longest = std::max(longest, glm::length(m.positions[t[c]] - m.positions[t[(c + 1) % 3]]));
        return double(longest / diag);
    }
    if (name == "micro_live_programs") return double(app_.renderer_.liveProgramsReady()); // ready to draw clusters whose shading waits, before any does
    if (name == "stroke_programs_late") return double(app_.renderer_.strokeProgramsLate()); // made by a stroke itself: RendererAhead.cpp's list lacks them
    if (name == "stroke_programs_wanted") { // some are still to be made at rest
        if (!app_.testPicture_) app_.benchmarkDrawMs(0); // (a drawn frame makes them, and a test draws the view only where a step asks for it)
        return app_.renderer_.strokeProgramsWantFrame() ? 1.0 : 0.0;
    }
    if (name == "stroke_programs") return double(app_.renderer_.strokePrograms()); // compiled before any stroke (warmed)
    if (name == "render_patch_errors") { // the 3D view drawn once more now: dynamic-topology patch triangles wrong on the GPU
        app_.benchmarkDrawMs(0);
        return double(app_.renderer_.patchErrors(app_.doc_.parts[size_t(app_.doc_.activePart)].id, app_.displayedMesh()));
    }
    if (name == "part_full_uploads") return double(app_.renderer_.fullUploads(app_.doc_.parts[size_t(app_.doc_.activePart)].id));
    if (name == "part_packed_slots") return double(app_.renderer_.packedSlots(app_.doc_.parts[size_t(app_.doc_.activePart)].id)); // (vertices packed for the GPU by syncs)
    if (name == "part_vertex_syncs") return double(app_.renderer_.vertexSyncs(app_.doc_.parts[size_t(app_.doc_.activePart)].id));
    if (name == "gizmo_gpu") // a Gizmo drag drawn by one matrix (App::gizmoDrawnTransform)
        return double(std::count(app_.gizmo_.gpu.begin(), app_.gizmo_.gpu.end(), uint8_t(1)));
    if (name == "render_patches") return double(app_.renderer_.patchCount(app_.doc_.parts[size_t(app_.doc_.activePart)].id));
    // A stroke is on its way: its thread has the mesh and the levels (hands off), and before it starts these would look at the state before the stroke.
    if ((name == "after_lift_points_off" || name == "after_lift_bounds_off" || name == "coarse_off") &&
        (app_.solverBusy() || app_.strokeFinishing_ || !app_.dabQueue_.empty() || app_.picture_ || !app_.pictureStrokes_.empty() || app_.afterLiftBusy()))
        return -1.0;
    if (name == "after_lift_points_off") return double(app_.renderer_.pointsOff(app_.doc_.meshKey(app_.doc_.activePart), app_.displayedMesh()));
    if (name == "after_lift_bounds_off") return double(app_.renderer_.boundsOff(app_.doc_.meshKey(app_.doc_.activePart), app_.displayedMesh()));
    if (name == "bounds_made_on_main") return double(app_.renderer_.boundsMadeOnMain());
    if (name == "coarse_off") return double(app_.renderer_.coarseOff(app_.doc_.meshKey(app_.doc_.activePart), app_.displayedMesh())); // -1: none, or some owed
    if (name == "coarse_made_on_main") return double(app_.renderer_.coarseMadeOnMain());
    if (name == "coarse_made_beside") return double(app_.renderer_.coarseMadeBeside());
    if (name == "coarse_new_grid") return double(app_.renderer_.coarseNewGrid());
    if (name == "coarse_given_up") return double(app_.renderer_.coarseGivenUp());
    if (name == "coarse_under_pen") return double(app_.coarseUnderPen_); // frames with the pen down that made levels
    if (name == "after_lift_frames") return double(app_.afterLiftFrames_.comparedSent); // (SF_AFTER_LIFT_FRAMES)
    if (name == "after_lift_frames_changed") return double(app_.afterLiftFrames_.changed);
    if (name == "after_lift_frames_missing") return double(app_.afterLiftFrames_.missing);
    if (name == "after_lift_bare_turn") // (the next turn is watched without a stroke: before the turn with one, in the same order)
        return ImGui::GetFrameCount() < 1 ? 0.0 : (app_.afterLiftFrames_.bare = 1, app_.afterLiftFrames_.bareFrom = app_.partCamera().view(), 1.0); // (not while the script is read)
    if (name == "after_lift_bare_turns") return double(app_.afterLiftFrames_.excused[1].size());
    if (name == "after_lift_edges_beyond") { // how many more edge pixels a turn with a stroke excuses than the same one without, a tenth and 20 allowed
        const auto& e = app_.afterLiftFrames_.excused;
        if (e[0].empty()) return -1.0;
        double most = 0.0;
        for (const auto& [view, excused] : e[0]) { // (the bare turn that ended in the same view)
            const auto bare = std::find_if(e[1].begin(), e[1].end(), [&v = view](const auto& b) { return b.first == v; });
            if (bare == e[1].end()) return -1.0;
            most = std::max(most, double(excused) - 1.1 * double(bare->second) - 20.0);
        }
        return most;
    }
    if (name == "after_lift_turns") return double(app_.afterLiftFrames_.excused[0].size());
    if (name == "after_lift_turns_empty") return double(app_.afterLiftFrames_.empty);
    if (name == "after_lift_coarse_frames") return double(app_.afterLiftFrames_.coarseCompared);
    if (name == "after_lift_coarse_off") return double(app_.afterLiftFrames_.coarseOff);
    if (name == "after_lift_frames_off") return double(app_.afterLiftFrames_.off);
    if (name == "coarse_preview") return app_.renderer_.coarsePreviewOnly() ? 1.0 : 0.0; // the last frame in coarse levels, and no better one to come
    if (name == "view_stood") return double(app_.renderer_.viewStood());            // frames that showed the finished view again while a stroke was on its way
    if (name == "view_drawn_waiting") return double(app_.renderer_.viewDrawnWaiting()); // ... and those that drew it
    if (name == "view_stood_wrong") return double(app_.renderer_.viewStoodWrong()); // SF_VIEW_STANDS=check
    if (name == "after_lift_twice") return double(app_.renderer_.drawnTwice());
    if (name == "drag_drawn_twice") return double(app_.dragTwice_);
    if (name == "after_lift_busy") return app_.afterLiftBusy() ? 1.0 : 0.0;
    if (name == "after_lift_landings") return double(app_.renderer_.spreadCount(0)); // strokes whose way to the card was spread, ended however it did
    if (name == "after_lift_one_go") return double(app_.renderer_.spreadCount(1));
    if (name == "after_lift_at_once") return double(app_.afterLiftAtOnce_);
    if (name == "view_targets_made") return double(app_.renderer_.viewTargetsMade());
    if (name == "after_lift_early") return double(app_.renderer_.spreadCount(3)); // something wanted the mesh whole meanwhile: the rest in one go
    if (name == "after_lift_lasted") return double(app_.renderer_.spreadCount(4)); // ms, the last one
    if (name == "after_lift_full_syncs") return double(app_.renderer_.spreadCount(2));
    if (name == "coarse_pending") return double(app_.renderer_.coarsePendingClusters()); // edited, levels not updated yet
    if (name == "panel_drag_scrolls") return double(ui::DragScrolls()); // #100: drags that scrolled a panel
    if (name == "panel_drag_scroll_y") return double(ui::DragScrollY());  // that panel's scroll after the last one
    if (name == "drag_cursor") return double(dragCursor_); // the system cursor during the last button_drag (#88)
    if (name == "viewport_cursor") return app_.cursorKind_; // the system cursor: 0 arrow, 100 crosshair (#73)
    if (name == "wants_frames") return app_.wantsFrames(double(SDL_GetTicksNS()) * 1e-9) ? 1.0 : 0.0;
    if (name == "focus_frames") return app_.focusKeepsDrawing(double(SDL_GetTicksNS()) * 1e-9) ? 1.0 : 0.0;
    if (name == "pen_mouse_down") return app_.penMouseDown_ ? 1.0 : 0.0;
    if (name == "pen_buttons") return double(app_.penButtons_);                       // the side buttons the app holds (bit per button)
    if (name == "pen_nav_button") return double(app_.penNavButton_);                  // the button driving a view drag (0: none)
    if (name == "view_dragging") return app_.drag_ == App::Drag::Orbit || app_.drag_ == App::Drag::Pan || app_.drag_ == App::Drag::Zoom ? 1.0 : 0.0;
    if (name == "tier_card") return app_.hwProfile_ && app_.hwProfile_->tierCard ? 1.0 : 0.0; // the first-run card is up
    if (name == "tier_card_saved") { // the saved profile puts it away on this machine (what the next start reads)
        HardwareProfile saved;
        return app_.hwProfile_ && loadHardwareProfile(hardwareProfilePath(), saved) &&
                       tierCardSeen(saved.overrides.tierCardFor, app_.hwProfile_->profile.hardware)
                   ? 1.0
                   : 0.0;
    }
    if (name == "profile_threads") { // the saved profile's thread count: what the next start's pool gets (0 = no profile)
        HardwareProfile saved;
        return loadHardwareProfile(hardwareProfilePath(), saved) ? double(saved.settings.threads) : 0.0;
    }
    if (name == "ui_left_down") return ImGui::IsMouseDown(ImGuiMouseButton_Left) ? 1.0 : 0.0;
    if (name == "soft_cursor") return app_.penSoftCursor() ? 1.0 : 0.0; // Mouse mode: the app draws the arrow
    if (name == "ui_mouse_x") return ImGui::GetIO().MousePos.x; // where the panels see the pointer
    if (name == "ui_mouse_y") return ImGui::GetIO().MousePos.y;
    if (name == "mouse_cursor") return double(ImGui::GetMouseCursor()); // ImGuiMouseCursor_: 0 arrow, 3 resize NS, 4 resize EW, 7 hand
    if (name == "cursor_x") return app_.mouseX_;
    if (name == "cursor_y") return app_.mouseY_;
    if (name == "pen_x") return penAt_.x; // where the pen last was (window px): the brush ring is there (#216)
    if (name == "pen_y") return penAt_.y;
    if (name == "surface_cursor") return app_.surfaceCursorShown_ ? 1.0 : 0.0;
    if (name == "surface_cursor_flat") return std::exchange(app_.surfaceCursorFlat_, 0); // cursors drawn flat since the last read (it resets)
    if (name == "surface_cursor_tilt") return double(app_.surfaceCursorTilt_);           // of the last one on the surface, degrees from the view
    if (name == "size_ring_preview") return app_.sizeRingPreview_ ? 1.0 : 0.0; // the S / O pop-up's ring (#138)
    if (name == "size_ring_px") return double(app_.sizeRingPreviewPx_);
    if (name == "size_ring_value") return std::round(double(app_.sizeRingPreviewValue_) * 100.0) / 100.0;
    if (name == "smooth_colour_tag") return app_.smoothColourTagShown_ ? 1.0 : 0.0;
    if (name == "smooth_borders_tag") return app_.smoothBordersTagShown_ ? 1.0 : 0.0;
    if (name == "front_faces_tag") return app_.frontFacesTagShown_ ? 1.0 : 0.0;
    if (name == "cursor_ring") return app_.ringShown_ ? 1.0 : 0.0;
    if (name == "show_brush_normal_line") return app_.uiPrefs_.showBrushNormalLine ? 1.0 : 0.0;
    if (name == "hide_ring_while_stroking") return app_.uiPrefs_.hideRingWhileStroking ? 1.0 : 0.0;
    if (name == "cursor_follows_surface") return app_.uiPrefs_.cursorFollowsSurface ? 1.0 : 0.0;
    if (name == "shown_fill" || name == "shown_inside") {
        // Frame (F): what the view's free area (the canvas less its bands) holds of the SHOWN geometry (visible Parts, triangles
        // not hidden): shown_fill = the larger of its width and height as a share of the area's (about 0.93 right after F);
        // shown_inside = 1 when every shown vertex is inside the area.
        const glm::vec4 area = app_.freeCanvasArea();
        glm::vec2 lo(1e30f), hi(-1e30f);
        bool inside = true, any = false;
        const float x0 = area.x * 2.0f - 1.0f, x1 = area.z * 2.0f - 1.0f; // (NDC: y is up)
        const float y0 = 1.0f - area.w * 2.0f, y1 = 1.0f - area.y * 2.0f;
        inside = forShownProjected(doc, app_.camera_.projection() * app_.camera_.view(), [&](float x, float y) {
            lo = glm::min(lo, glm::vec2(x, y)), hi = glm::max(hi, glm::vec2(x, y)), any = true;
            if (x < x0 - 1e-4f || x > x1 + 1e-4f || y < y0 - 1e-4f || y > y1 + 1e-4f) inside = false;
        }) && inside;
        if (!any) return 0.0;
        if (name == "shown_inside") return inside ? 1.0 : 0.0;
        return std::max(double((hi.x - lo.x) / std::max(x1 - x0, 1e-6f)), double((hi.y - lo.y) / std::max(y1 - y0, 1e-6f)));
    }
    if (name == "camera_yaw") return glm::degrees(app_.camera_.yaw);
    if (name == "camera_yaw_tenth") return std::round(double(glm::degrees(app_.camera_.yaw)) * 10.0); // (tenths of a degree: two drags that took different steps to the same place)
    if (name == "camera_pitch_tenth") return std::round(double(glm::degrees(app_.camera_.pitch)) * 10.0);
    if (name == "camera_target_x") return app_.camera_.target.x; // the orbit target (centre view on the pointer)
    if (name == "camera_target_y") return app_.camera_.target.y;
    if (name == "camera_target_z") return app_.camera_.target.z;
    if (name == "camera_eye_x_mm") return std::round(double(app_.camera_.position().x) * 1000.0); // (rounded: a turn about the eye leaves float noise)
    if (name == "camera_eye_z_mm") return std::round(double(app_.camera_.position().z) * 1000.0);
    if (name == "camera_eye_x") return app_.camera_.position().x; // where the eye is
    if (name == "camera_eye_y") return app_.camera_.position().y;
    if (name == "camera_eye_z") return app_.camera_.position().z;
    if (name == "camera_pitch") return glm::degrees(app_.camera_.pitch);
    if (name == "camera_roll") return glm::degrees(app_.camera_.roll);
    if (name == "camera_up") return (app_.camera_.orientation() * glm::vec3(0, 1, 0)).y;
    if (name == "camera_aligned") {
        const glm::vec3 f = glm::abs(app_.camera_.forward());
        return std::max({f.x, f.y, f.z}) > 0.99999f ? 1.0 : 0.0;
    }
    if (name.rfind("touch_taps_", 0) == 0 && name.size() == 12 && name[11] >= '2' && name[11] <= '4')
        return double(app_.touchTapsRun_[name[11] - '0']);
    if (name == "two_key_shortcuts") return app_.uiPrefs_.twoKeyShortcuts ? 1.0 : 0.0;
    if (name == "touch_drag_size") return app_.uiPrefs_.touchDragSize ? 1.0 : 0.0;
    if (name == "touch_fingers") return double(app_.touch_.fingers());
    if (name == "touch_finger_nav") return app_.touchFingersNavigate() ? 1.0 : 0.0;
    if (name == "tablet_palm_rejection") return app_.uiPrefs_.tablet.palmRejection ? 1.0 : 0.0;
    if (name == "palm_guard") return app_.palmGuard() ? 1.0 : 0.0;
    if (name == "controller_connected") return double(app_.pads_.size());
    if (name == "controller_buttons") return double(app_.uiPrefs_.controller.buttons.size());
    if (name == "controller_held") return double(app_.controllerHeld_.size());
    if (name == "spacemouse_connected") return app_.spaceMouse_ ? 1.0 : 0.0;
    if (name == "spacemouse_moving") return app_.spaceMouseMoving() ? 1.0 : 0.0;
    if (name == "spacemouse_echo") { // a mouse's wheel turned now would be taken for the driver's echo
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_WHEEL;
        return app_.spaceMouseEcho(e) ? 1.0 : 0.0;
    }
    if (name == "camera_distance") return app_.camera_.distance;
    if (name == "flying") return app_.flying_ ? 1.0 : 0.0; // Fly navigation on (FlyNav.cpp)
    if (name == "fly_speed") return std::round(double(app_.flySpeed_) * 1000.0);
    if (name == "camera_shift_y") return std::round(double(app_.camera_.shift.y) * 1000.0);
    if (name == "camera_pan") return glm::length(app_.camera_.target);
    if (name == "weld_count_ready") return app_.weldKey_ == (app_.meshCheckKey() | 1) && app_.weldKeyDistance_ == app_.weldDistance_ ? 1.0 : 0.0; // Merge by Distance's count is in for this Part and distance
    if (name == "weld_preview_points") return double(app_.weldPreviewDrawn_); // Merge by Distance's dots on the model now
    if (name == "groups") {
        std::set<uint32_t> ids(m.facegroups.begin(), m.facegroups.end());
        return double(std::max<size_t>(ids.size(), m.triangleCount() ? 1 : 0));
    }
    if (name == "group_max") return m.facegroups.empty() ? 0.0 : double(*std::max_element(m.facegroups.begin(), m.facegroups.end())); // the newest face group's id (its colour comes from it)
    if (name == "dialogs_requested") return double(dialogs::requested());
    if (name == "dialog_kind") return double(int(dialogs::lastKind()));
    if (name == "render_coverage") return queryRender(name, known); // (UiTestRender.cpp)
    if (const double v = querySynth(name, known); known) return v; // folded_edges, spike_verts ... (UiTestSynth.cpp)
    const double v = queryModes(name, known); // latched, sculpted ... (UiTestModes.cpp); sets known
    if (!known) { // a name kept by remember / remember_min reads back as a value too (expect_value best_open < $closed*4)
        if (const auto it = remembered_.find(name); it != remembered_.end()) {
            known = true;
            return it->second;
        }
    }
    return v;
}

double Demo::rememberedNumber(int line, const std::string& text, bool* found) {
    if (found) *found = true;
    if (text.empty() || text[0] != '$') return std::strtod(text.c_str(), nullptr);
    // $NAME, $NAME*K, $NAME+K or $NAME-K
    const size_t op = text.find_first_of("*+-", 1);
    const std::string key = text.substr(1, op == std::string::npos ? std::string::npos : op - 1);
    const auto it = remembered_.find(key);
    if (it == remembered_.end()) {
        fail(line, "nothing remembered as $" + key);
        if (found) *found = false;
        return 0.0;
    }
    const double k = op == std::string::npos ? 0.0 : std::strtod(text.c_str() + op + 1, nullptr);
    return op == std::string::npos ? it->second
           : text[op] == '*'       ? it->second * k
           : text[op] == '+'       ? it->second + k
                                   : it->second - k;
}

Demo::Reach Demo::reachItem(int line, const std::string& label, ImVec2& to, float t, ScrollProbe& probe, ImVec4* clipOut) {
    bool visible = false;
    ImVec4 clip;
    if (!findItem(label, to, &visible, &clip)) { // (give the UI a moment to appear)
        if (t <= 3.0f) return Reach::Wait;
        fail(line, notFound(label));
        return Reach::Failed;
    }
    if (visible) {
        if (clipOut) *clipOut = clip;
        return Reach::Seen;
    }
    // Hidden: a layout still settling may bring it in, so wait a second before judging; then wheel its panel towards it.
    const bool panel = clip.z > clip.x && clip.w > clip.y;
    const bool sideways = panel && to.y >= clip.y && to.y < clip.w && (to.x < clip.x || to.x >= clip.z); // (the rows fit; it is its columns that are out)
    if (panel && !sideways) {
        // The item has not moved since the last notch (the panel is at its end, or another window takes the wheel): stuck.
        if (probe.notches > 0 && std::abs(to.y - probe.lastY) < 0.5f) probe.stuck++;
        else probe.stuck = 0;
        probe.lastY = to.y;
        if (probe.stuck < 6 && probe.notches < 600) {
            // The panel's middle; when that moves nothing, a list there with a scroll of its own has the wheel (the material
            // grid): off it, towards the panel's edge on the item's side, then the other one, as a person would.
            const bool below = to.y >= clip.w;
            const float at = probe.stuck < 2 ? 0.5f : (probe.stuck < 4) == below ? 0.92f : 0.08f;
            mouseMotion((clip.x + clip.z) * 0.5f, clip.y + (clip.w - clip.y) * at);
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_WHEEL;
            e.wheel.windowID = SDL_GetWindowID(app_.window_);
            e.wheel.y = below ? -1.0f : 1.0f;
            e.wheel.mouse_x = mouse_.x;
            e.wheel.mouse_y = mouse_.y;
            app_.handleEvent(e);
            probe.notches++;
            return Reach::Wait;
        }
    }
    if (t <= 1.0f && probe.notches == 0) return Reach::Wait;
    int ww = 0, wh = 0;
    SDL_GetWindowSize(app_.window_, &ww, &wh);
    char where[320];
    if (!panel)
        std::snprintf(where, sizeof where, "it sits at (%.0f, %.0f) in a %dx%d window and no panel scrolls it into view", double(to.x), double(to.y), ww, wh);
    else if (sideways)
        std::snprintf(where, sizeof where, "it sits at x=%.0f but its panel shows x %.0f..%.0f (a sideways scroll, which a click step does not do)", double(to.x), double(clip.x), double(clip.z));
    else
        std::snprintf(where, sizeof where, "it sits at y=%.0f but its panel shows y %.0f..%.0f; %d wheel notches moved it %s", double(to.y), double(clip.y), double(clip.w),
                      probe.notches, probe.stuck >= 6 ? "no closer (the panel is at its end, or another window takes the wheel)" : "and it is still hidden");
    fail(line, "\"" + label + "\" is not visible: " + where);
    return Reach::Failed;
}

void Demo::testClick(int line, const std::string& label, int button, bool doubleClick) {
    // Find the item (give the UI a moment to appear), glide there, press and release.
    const auto clipAt = std::make_shared<ImVec4>(); // the item's panel when the mouse glided there
    const auto last = std::make_shared<ImVec2>(-1.0f, -1.0f); // where the item was a frame ago (-1: not seen yet)
    const auto moved = std::make_shared<bool>(false);          // logged once: it moved after it was first seen
    const auto probe = std::make_shared<ScrollProbe>();
    steps_.push_back([this, line, label, clipAt, last, moved, probe](float t) {
        ImVec2 to;
        const Reach r = reachItem(line, label, to, t, *probe); // (scrolled out of its panel: wheeled into view, as a person would)
        if (r != Reach::Seen) return r == Reach::Failed;
        // The step before (a run, a click that opened something) may still be moving the layout: a group that appears
        // in the next frame pushes everything under it down, and a press at the old spot would land on another item
        // (or off the panel, where the re-follow at press time can't see it). Take the item only once it has stayed
        // put for a frame; a jump is logged (a real one-frame layout jump a fast click would mis-hit), a layout that
        // never settles fails. A slow drift (a palette easing open, a hover lift: a pixel or two a frame) is no jump:
        // the press step follows that, as it always has.
        if (std::abs(to.x - last->x) > 3.0f || std::abs(to.y - last->y) > 3.0f) {
            if (last->x >= 0.0f && !*moved) {
                *moved = true;
                std::printf("  click \"%s\": the item moved %.0f px (y, down is positive) between frames (layout settling after the step before)\n",
                            label.c_str(), double(to.y - last->y));
            }
            *last = to;
            if (t > 3.0f) fail(line, "\"" + label + "\" kept moving (the layout never settled)");
            return t > 3.0f;
        }
        bool visible = false;
        findItem(label, to, &visible, clipAt.get());
        mouseMotion(to.x, to.y);
        return true;
    });
    steps_.push_back([this, label, clipAt, button, doubleClick](float t) {
        // A frame of hover first, so ImGui registers the item as hovered before the press.
        if (t == 0.0f) return false;
        // A panel still settling (after the wheel, or a sub-palette closing above) carries the item up or down:
        // follow it and hover again before pressing, so the press lands on the item, not on the row now under the
        // old spot. Only within the same panel and column: a label shared by an open menu's entry and another
        // item must not lead the mouse off the menu.
        ImVec2 to;
        ImVec4 clip;
        bool visible = false;
        if (t < 1.0f && findItem(label, to, &visible, &clip) && visible && std::abs(to.x - mouse_.x) <= 1.0f &&
            std::abs(to.y - mouse_.y) > 1.0f && clip.x == clipAt->x && clip.z == clipAt->z) {
            mouseMotion(to.x, to.y);
            return false;
        }
        mouseButton(true, button);
        mouseButton(false, button);
        if (doubleClick) {
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
            e.button.windowID = SDL_GetWindowID(app_.window_);
            e.button.button = Uint8(button);
            e.button.down = true;
            e.button.clicks = 2;
            e.button.x = mouse_.x;
            e.button.y = mouse_.y;
            app_.handleEvent(e);
            e.type = SDL_EVENT_MOUSE_BUTTON_UP;
            e.button.down = false;
            app_.handleEvent(e);
        }
        return true;
    });
    wait(0.1f);
}

void Demo::testKey(int line, const std::string& combo, int phase, int repeats) {
    std::string keyName;
    const SDL_Keymod mods = parseMods(combo, &keyName);
    // "key NAME@SCANCODE": another layout's key, the keycode NAME on the physical key SCANCODE (key .@/ is the slash key of a layout that types '.' there)
    SDL_Scancode scancodeOf = SDL_SCANCODE_UNKNOWN;
    if (const size_t at = keyName.find('@', 1); at != std::string::npos) {
        scancodeOf = SDL_GetScancodeFromName(keyName.substr(at + 1).c_str());
        keyName.resize(at);
        if (scancodeOf == SDL_SCANCODE_UNKNOWN) {
            run([this, line, combo] { fail(line, "unknown scancode in \"" + combo + "\""); });
            return;
        }
    }
    std::string lower = keyName;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (lower == "enter") keyName = "Return"; // SDL's name for it
    else if (lower == "esc") keyName = "Escape";
    else if (lower == "comma") keyName = ",";
    else if (lower == "backtick" || lower == "grave") keyName = "`";
    else if (lower == "tab") keyName = "Tab";
    else if (lower == "f3") keyName = "F3";
    else if (lower == "space") keyName = "Space";
    else if (lower == "minus") keyName = "-";
    else if (lower.rfind("numpad", 0) == 0) { // numpad1 .. numpad0, numpad., numpadplus, numpadminus
        const std::string k = lower.substr(6);
        keyName = "Keypad " + (k == "plus" ? std::string("+") : k == "minus" ? std::string("-") : k);
    }
    const SDL_Keycode key = SDL_GetKeyFromName(keyName.c_str());
    if (key == SDLK_UNKNOWN) {
        run([this, line, keyName] { fail(line, "unknown key \"" + keyName + "\""); });
        return;
    }
    steps_.push_back([this, mods, key, phase, repeats, scancodeOf](float) {
        const SDL_Keymod before = SDL_GetModState();
        SDL_SetModState(mods | held_);
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.windowID = SDL_GetWindowID(app_.window_);
        e.key.key = key;
        e.key.scancode = scancodeOf != SDL_SCANCODE_UNKNOWN ? scancodeOf : SDL_GetScancodeFromKey(key, nullptr);
        e.key.mod = mods | held_;
        e.key.down = true;
        if (phase == 3) { // key_repeat: the OS's auto-repeat of a key already held (the key stays down: no key-up)
            e.key.repeat = true;
            for (int i = 0; i < repeats; ++i) app_.handleEvent(e);
            SDL_SetModState(before);
            return true;
        }
        if (phase != 2) app_.handleEvent(e);
        e.type = SDL_EVENT_KEY_UP;
        e.key.down = false;
        e.key.mod = held_; // the combo's modifiers are released with the key
        if (phase != 1) app_.handleEvent(e);
        SDL_SetModState(before);
        return true;
    });
    wait(0.1f);
}

// Step verb -> its case in parseStep's switch. (A 147-link else-if chain reached MSVC's block-nesting limit, C1061;
// a table + switch has no depth, and a new step is a name here, an enumerator and a case.)
enum class StepVerb { None,
    SafeArea, AndroidBack, TouchDragAt, TouchTap, TouchHold,
    Click, JumpClick, TierCard, Hover, HoverModel, Type, TypeHere, Key, KeyDown, Hold, Stroke, ViewDrag, DragFrames, PictureDabMs, PictureDabHold, AxisClick,
    AxisDrag, ViewFigureClick, ClickPart, Drag, ButtonDrag, PopupLogFile, ExpectPopupLog, Action, SetShortcut, ExpectShortcut, ExpectPopupKeys, DragTubePoint, ClickJoint,
    PanelDragBar, DragForgesphere, DragLandmark, GizmoDrag, StrokePopupItem, DragItem, DragTo, DragShelfItems, DragPath, Release,
    Orbit, Camera, CameraTarget, Zoom, HideUi, ClearStatus, StoreResume, StoreClock, ClosePopups, CameraDistance, BrushSize, FaceGroupPick, ResetSliders, Look, Drop, DropLibrary, ChooseFile, DialogAnswer, SaveNameSheet,
    AnswerDialog, RadialImport, Copy, DeleteFile, AiClient, DeckMessage, PhoneUpload, UiScale, MenuSize, DisplayScale, TouchDisplay, PixelDensity, WindowSize, HomeIndicator, LogicalWidth,
    PalmGuard, FingerNav, ItemHook, ItemNotes, ClassicKeys, QuickTourOffers, RecoveryCard, Crashed, AppBackground, AppForeground, AppDestroyed, AutosaveMinutes, AppTick, AppFinish, AppAskQuit, DabHang, SaveThen, EndStrokeAsPanel, RestoreAutosave, UiLanguage, KeyNavSpeed, MouseOrbitSpeed, TwoKeyWindow, TwoKeyShortcuts, InputStyle, SetNavDrag, SetLeftHanded, Restart, RestartBrushes,
    RecoveryFolder, GeneratorStub, Env, MoveSetHold, Run, RunFails, PythonStartup, FirstRunLanguage, SupportCard, LaunchAppeal, MemberCard, MemberSignIn, MemberKey, Wait, WaitReal, WatchLayout, MyPanelResize, ResizeWindow, MyPanelFill,
    WaitIdle, HoldBusy, WaitFor, WaitFile, Expect, ExpectClear, ExpectText, RememberItems, ExpectTitle, ExpectStatus, ExpectHelp, ExpectTooltip,
    Clipboard, ExpectClipboard, ExpectValue, WaitValue, ExpectGuide, DumpShortcuts, DumpUi, AuditPins, SweepIds, Snapshot, InteractiveStrokes, MarkView, Print, Remember, RememberMin, RememberMax,
    PenStroke, PenDragItem, PenTap, ClickItemTwice, PenButton, PenHover, PenMove, PenEnter, PenDrag, PenPressure, PenDistance, SdlPenMouse, PenLost,
    PenStream, MouseSteps, ShellMotion, OsMods, StuckMods, WindowFocus, MouseLeave, Wheel, TrackpadZoom, WheelItem, MouseMove, ClickHere, MouseBy, TouchPinch, TouchMulti, Spacemouse,
    SpacemouseButton, SpacemouseUnplug, GamepadPlug, GamepadUnplug, GamepadButton, GamepadTrigger, TabletPlug, TabletUnplug, PenNew, PenOut, PenPress, PenSample, PenLift,
    SpacemouseEcho, SpacemouseJitter, PenRest, ViewTrace, Shot,
};
static const std::unordered_map<std::string_view, StepVerb>& stepVerbs() {
    static const std::unordered_map<std::string_view, StepVerb> verbs = {
        {"safe_area", StepVerb::SafeArea},
        {"android_back", StepVerb::AndroidBack},
        {"touch_drag_at", StepVerb::TouchDragAt},
        {"touch_tap", StepVerb::TouchTap}, {"touch_tap_at", StepVerb::TouchTap}, {"touch_tap_welcome_x", StepVerb::TouchTap},
        {"touch_hold", StepVerb::TouchHold}, {"pen_hold", StepVerb::TouchHold}, {"touch_slide", StepVerb::TouchHold}, {"pen_slide", StepVerb::TouchHold},
        {"click", StepVerb::Click}, {"double_click", StepVerb::Click}, {"right_click", StepVerb::Click},
        {"jump_click", StepVerb::JumpClick},
        {"tier_card", StepVerb::TierCard},
        {"hover", StepVerb::Hover},
        {"hover_model", StepVerb::HoverModel}, {"hover_window", StepVerb::HoverModel},
        {"type", StepVerb::Type}, {"type_here", StepVerb::TypeHere},
        {"key", StepVerb::Key},
        {"key_down", StepVerb::KeyDown}, {"key_up", StepVerb::KeyDown}, {"key_repeat", StepVerb::KeyDown},
        {"hold", StepVerb::Hold},
        {"stroke", StepVerb::Stroke},
        {"view_drag", StepVerb::ViewDrag},
        {"drag_frames", StepVerb::DragFrames},
        {"picture_dab_ms", StepVerb::PictureDabMs},
        {"picture_dab_hold", StepVerb::PictureDabHold},
        {"axis_click", StepVerb::AxisClick},
        {"axis_drag", StepVerb::AxisDrag}, {"axis_hover", StepVerb::AxisDrag},
        {"view_figure_click", StepVerb::ViewFigureClick},
        {"click_part", StepVerb::ClickPart},
        {"drag", StepVerb::Drag},
        {"button_drag", StepVerb::ButtonDrag},
        {"action", StepVerb::Action},
        {"set_shortcut", StepVerb::SetShortcut},
        {"expect_shortcut", StepVerb::ExpectShortcut},
        {"expect_popup_keys", StepVerb::ExpectPopupKeys},
        {"drag_tube_point", StepVerb::DragTubePoint},
        {"click_joint", StepVerb::ClickJoint},
        {"drag_forgesphere", StepVerb::DragForgesphere},
        {"drag_landmark", StepVerb::DragLandmark},
        {"gizmo_drag", StepVerb::GizmoDrag}, {"gizmo_hover", StepVerb::GizmoDrag},
        {"stroke_popup_item", StepVerb::StrokePopupItem},
        {"drag_item", StepVerb::DragItem},
        {"drag_to", StepVerb::DragTo},
        {"drag_shelf_items", StepVerb::DragShelfItems},
        {"drag_path", StepVerb::DragPath},
        {"release", StepVerb::Release},
        {"orbit", StepVerb::Orbit},
        {"camera", StepVerb::Camera},
        {"camera_target", StepVerb::CameraTarget},
        {"zoom", StepVerb::Zoom}, {"hide_ui", StepVerb::HideUi}, {"clear_status", StepVerb::ClearStatus},
#if SF_STORE_STANDIN
        {"store_resume", StepVerb::StoreResume}, {"store_clock", StepVerb::StoreClock},
#endif
        {"close_popups", StepVerb::ClosePopups},
        {"camera_distance", StepVerb::CameraDistance},
        {"brush_size", StepVerb::BrushSize},
        {"facegroup_pick", StepVerb::FaceGroupPick},
        {"reset_sliders", StepVerb::ResetSliders},
        {"look", StepVerb::Look},
        {"drop", StepVerb::Drop},
        {"drop_library", StepVerb::DropLibrary},
        {"choose_file", StepVerb::ChooseFile},
        {"dialog_answer", StepVerb::DialogAnswer},
        {"save_name_sheet", StepVerb::SaveNameSheet},
        {"answer_dialog", StepVerb::AnswerDialog},
        {"radial_import", StepVerb::RadialImport}, {"radial_export", StepVerb::RadialImport},
        {"copy", StepVerb::Copy},
        {"delete_file", StepVerb::DeleteFile},
        {"ai_client", StepVerb::AiClient}, {"deck_message", StepVerb::DeckMessage},
        {"phone_upload", StepVerb::PhoneUpload}, {"phone_face", StepVerb::PhoneUpload}, {"phone_request", StepVerb::PhoneUpload},
        {"ui_scale", StepVerb::UiScale},
        {"menu_size", StepVerb::MenuSize},
        {"display_scale", StepVerb::DisplayScale},
        {"touch_display", StepVerb::TouchDisplay},
        {"pixel_density", StepVerb::PixelDensity},
        {"window_size", StepVerb::WindowSize},
        {"home_indicator", StepVerb::HomeIndicator},
        {"logical_width", StepVerb::LogicalWidth},
        {"palm_guard", StepVerb::PalmGuard},
        {"finger_nav", StepVerb::FingerNav},
        {"item_hook", StepVerb::ItemHook},
        {"item_notes", StepVerb::ItemNotes},
        {"classic_keys", StepVerb::ClassicKeys},
        {"quick_tour_offers", StepVerb::QuickTourOffers},
        {"recovery_card", StepVerb::RecoveryCard}, {"crashed", StepVerb::Crashed},
        {"app_background", StepVerb::AppBackground}, {"app_foreground", StepVerb::AppForeground}, {"app_destroyed", StepVerb::AppDestroyed}, {"autosave_minutes", StepVerb::AutosaveMinutes}, {"app_tick", StepVerb::AppTick},
        {"app_finish", StepVerb::AppFinish}, {"app_ask_quit", StepVerb::AppAskQuit}, {"dab_hang", StepVerb::DabHang}, {"save_then", StepVerb::SaveThen}, {"end_stroke_as_panel", StepVerb::EndStrokeAsPanel}, {"restore_autosave", StepVerb::RestoreAutosave}, {"ui_language", StepVerb::UiLanguage},
        {"key_nav_speed", StepVerb::KeyNavSpeed},
        {"mouse_orbit_speed", StepVerb::MouseOrbitSpeed},
        {"two_key_window", StepVerb::TwoKeyWindow},
        {"two_key_shortcuts", StepVerb::TwoKeyShortcuts},
        {"input_style", StepVerb::InputStyle},
        {"set_nav_drag", StepVerb::SetNavDrag},
        {"set_left_handed", StepVerb::SetLeftHanded},
        {"restart", StepVerb::Restart},
        {"restart_brushes", StepVerb::RestartBrushes},
        {"recovery_folder", StepVerb::RecoveryFolder},
        {"generator_stub", StepVerb::GeneratorStub},
        {"env", StepVerb::Env},
        {"run", StepVerb::Run},
        {"run_fails", StepVerb::RunFails}, {"python_startup", StepVerb::PythonStartup},
        {"first_run_language", StepVerb::FirstRunLanguage},
        {"support_card", StepVerb::SupportCard},
        {"launch_appeal", StepVerb::LaunchAppeal},
        {"member_card", StepVerb::MemberCard},
        {"member_sign_in", StepVerb::MemberSignIn},
        {"member_key", StepVerb::MemberKey},
        {"wait", StepVerb::Wait},
        {"wait_real", StepVerb::WaitReal},
        {"move_set_hold", StepVerb::MoveSetHold},
        {"watch_layout", StepVerb::WatchLayout},
        {"mypanel_resize", StepVerb::MyPanelResize},
        {"resize_window", StepVerb::ResizeWindow},
        {"mypanel_fill", StepVerb::MyPanelFill},
        {"wait_idle", StepVerb::WaitIdle}, {"hold_busy", StepVerb::HoldBusy},
        {"wait_for", StepVerb::WaitFor},
        {"wait_file", StepVerb::WaitFile},
        {"expect", StepVerb::Expect}, {"expect_not", StepVerb::Expect},
        {"expect_clear", StepVerb::ExpectClear},
        {"expect_text", StepVerb::ExpectText}, {"expect_no_text", StepVerb::ExpectText},
        {"remember_items", StepVerb::RememberItems}, {"expect_same_items", StepVerb::RememberItems},
        {"expect_title", StepVerb::ExpectTitle},
        {"expect_status", StepVerb::ExpectStatus},
        {"expect_help", StepVerb::ExpectHelp},
        {"expect_tooltip", StepVerb::ExpectTooltip},
        {"clipboard", StepVerb::Clipboard},
        {"expect_clipboard", StepVerb::ExpectClipboard},
        {"expect_value", StepVerb::ExpectValue},
        {"wait_value", StepVerb::WaitValue},
        {"expect_guide", StepVerb::ExpectGuide},
        {"dump_shortcuts", StepVerb::DumpShortcuts},
        {"dump_ui", StepVerb::DumpUi},
        {"audit_pins", StepVerb::AuditPins},
        {"sweep_ids", StepVerb::SweepIds},
        {"snapshot", StepVerb::Snapshot},
        {"interactive_strokes", StepVerb::InteractiveStrokes},
        {"mark_view", StepVerb::MarkView},
        {"print", StepVerb::Print},
        {"remember", StepVerb::Remember},
        {"remember_min", StepVerb::RememberMin},
        {"remember_max", StepVerb::RememberMax},
        {"pen_stroke", StepVerb::PenStroke},
        {"pen_drag_item", StepVerb::PenDragItem},
        {"pen_tap", StepVerb::PenTap}, {"click_item_twice", StepVerb::ClickItemTwice},
        {"pen_button", StepVerb::PenButton},
        {"pen_hover", StepVerb::PenHover}, {"pen_move", StepVerb::PenMove},
        {"pen_enter", StepVerb::PenEnter}, {"panel_drag_bar", StepVerb::PanelDragBar},
        {"pen_drag", StepVerb::PenDrag},
        {"pen_pressure", StepVerb::PenPressure}, {"pen_distance", StepVerb::PenDistance},
        {"sdl_pen_mouse", StepVerb::SdlPenMouse},
        {"pen_lost", StepVerb::PenLost},
        {"pen_stream", StepVerb::PenStream}, {"mouse_steps", StepVerb::MouseSteps}, {"shell_motion", StepVerb::ShellMotion},
        {"os_mods", StepVerb::OsMods},
        {"stuck_mods", StepVerb::StuckMods},
        {"window_focus", StepVerb::WindowFocus},
        {"mouse_leave", StepVerb::MouseLeave},
        {"wheel", StepVerb::Wheel},
        {"trackpad_scroll", StepVerb::TrackpadZoom},
        {"trackpad_pinch", StepVerb::TrackpadZoom},
        {"wheel_item", StepVerb::WheelItem},
        {"mouse_move", StepVerb::MouseMove},
        {"click_here", StepVerb::ClickHere},
        {"popup_log", StepVerb::PopupLogFile}, {"expect_popup_log", StepVerb::ExpectPopupLog}, {"expect_no_popup_log", StepVerb::ExpectPopupLog},
        {"mouse_by", StepVerb::MouseBy},
        {"touch_pinch", StepVerb::TouchPinch}, {"touch_stroke", StepVerb::TouchPinch}, {"touch_multi", StepVerb::TouchMulti},
        {"spacemouse", StepVerb::Spacemouse}, {"spacemouse_hold", StepVerb::Spacemouse},
        {"spacemouse_button", StepVerb::SpacemouseButton},
        {"spacemouse_unplug", StepVerb::SpacemouseUnplug},
        {"gamepad_plug", StepVerb::GamepadPlug}, {"gamepad_unplug", StepVerb::GamepadUnplug},
        {"gamepad_press", StepVerb::GamepadButton}, {"gamepad_down", StepVerb::GamepadButton},
        {"gamepad_up", StepVerb::GamepadButton}, {"gamepad_trigger", StepVerb::GamepadTrigger},
        {"tablet_plug", StepVerb::TabletPlug},
        {"tablet_unplug", StepVerb::TabletUnplug},
        {"pen_new", StepVerb::PenNew},
        {"pen_out", StepVerb::PenOut},
        {"pen_press", StepVerb::PenPress},
        {"pen_sample", StepVerb::PenSample},
        {"pen_lift", StepVerb::PenLift},
        {"spacemouse_echo", StepVerb::SpacemouseEcho}, {"spacemouse_jitter", StepVerb::SpacemouseJitter},
        {"pen_rest", StepVerb::PenRest}, {"view_trace", StepVerb::ViewTrace},
        {"shot", StepVerb::Shot},
    };
    return verbs;
}

bool Demo::parseStep(int line, const std::vector<std::string>& w, std::string& error) {
    const std::string& verb = w[0];
    auto need = [&](size_t n) {
        if (w.size() >= n + 1) return true;
        error = "'" + verb + "' needs " + std::to_string(n) + " argument" + (n == 1 ? "" : "s");
        return false;
    };
    auto num = [&](size_t i, float fallback) { return i < w.size() ? std::strtof(w[i].c_str(), nullptr) : fallback; };
    // Pen verbs' optional words from w[from]: "stray X Y" (window fractions) gives a plain mouse event there after every
    // pen sample, as Windows Ink and some tablet drivers send; any other number is the duration in seconds.
    auto strayOption = [&](size_t from, float& seconds) -> std::function<void()> {
        std::function<void()> stray;
        for (size_t i = from; i < w.size(); ++i) {
            if (w[i] == "lost" || w[i] == "release" || w[i].rfind("press=", 0) == 0) continue; // (pen_drag_item's, pen_drag's)
            if (w[i] == "stray" && i + 2 < w.size()) {
                stray = [this, sx = num(i + 1, 0), sy = num(i + 2, 0)] {
                    int ww = 0, wh = 0;
                    SDL_GetWindowSize(app_.window_, &ww, &wh);
                    mouseMotion(sx * float(ww), sy * float(wh));
                };
                i += 2;
            } else {
                seconds = num(i, seconds);
            }
        }
        return stray;
    };

    const auto found = stepVerbs().find(verb);
    switch (found == stepVerbs().end() ? StepVerb::None : found->second) {
    case StepVerb::SafeArea: {
        if (!need(1)) return false;
        const bool off = w[1] == "off";
        if (!off && !need(4)) return false;
        run([this, off, l = num(1, 0), t = num(2, 0), r = num(3, 0), b = num(4, 0), gl = w.size() > 5 ? num(5, 0) : 0.0f,
             gr = w.size() > 6 ? num(6, 0) : 0.0f] {
            app_.safeInsetsTest_ = !off;
            app_.safeInsetsTestValue_ = off ? App::SafeInsets{} : App::SafeInsets{l, t, r, b};
            app_.gestureInsetsTestValue_ = off ? App::SafeInsets{} : App::SafeInsets{gl, 0.0f, gr, 0.0f}; // (Android's Back-swipe margins)
        });
        wait(0.2f);
        return true;
    }
    case StepVerb::AndroidBack: {
        run([this] {
            for (const bool down : {true, false}) {
                SDL_Event e{};
                e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                e.key.windowID = SDL_GetWindowID(app_.window_);
                e.key.key = SDLK_AC_BACK;
                e.key.scancode = SDL_SCANCODE_AC_BACK;
                e.key.down = down;
                app_.handleEvent(e);
            }
        });
        wait(0.2f);
        return true;
    }
    case StepVerb::TouchDragAt: {
        if (!need(4)) return false;
        const ImVec2 a(num(1, 0.5f), num(2, 0.5f)), b(num(3, 0.5f), num(4, 0.5f));
        steps_.push_back([this, a, b](float t) {
            const ImVec2 screen = ImGui::GetIO().DisplaySize;
            const float k = std::min(t / 0.4f, 1.0f);
            const ImVec2 p((a.x + (b.x - a.x) * k) * screen.x, (a.y + (b.y - a.y) * k) * screen.y);
            auto finger = [&](SDL_EventType type) {
                SDL_Event e{};
                e.type = type;
                e.tfinger.touchID = App::kUiTestTouchScreen;
                e.tfinger.fingerID = 1;
                e.tfinger.x = p.x / screen.x;
                e.tfinger.y = p.y / screen.y;
                e.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
                e.tfinger.windowID = SDL_GetWindowID(app_.window_);
                app_.handleEvent(e);
            };
            mouseMotion(p.x, p.y, SDL_TOUCH_MOUSEID);
            if (t == 0.0f) {
                mouseButton(true, SDL_BUTTON_LEFT, SDL_TOUCH_MOUSEID);
                finger(SDL_EVENT_FINGER_DOWN);
                return false;
            }
            finger(SDL_EVENT_FINGER_MOTION);
            if (t < 0.4f) return false;
            mouseButton(false, SDL_BUTTON_LEFT, SDL_TOUCH_MOUSEID);
            finger(SDL_EVENT_FINGER_UP);
            return true;
        });
        wait(0.2f);
        return true;
    }
    case StepVerb::TouchHold: {
        // A finger (SDL's mouse events for it, the finger event) or the pen rests on an item without moving, then lifts.
        if (!need(1)) return false;
        const std::string label = w[1];
        const bool pen = verb == "pen_hold" || verb == "pen_slide";
        const SDL_MouseID which = pen ? SDL_PEN_MOUSEID : SDL_TOUCH_MOUSEID;
        const bool slide = verb == "touch_slide" || verb == "pen_slide"; // (no rest: the finger lands and drags DX px over S seconds, slowly)
        const float seconds = num(2, 0.8f), dx = num(3, 0.0f), dy = num(4, 0.0f);
        const float slideSecs = slide ? std::max(seconds, 0.1f) : 0.3f;
        auto at = std::make_shared<ImVec2>();
        steps_.push_back([this, line, label, which, at, pen](float t) {
            ImVec2 to;
            bool visible = false;
            if (!findItem(label, to, &visible)) {
                if (t > 3.0f) fail(line, notFound(label));
                return t > 3.0f;
            }
            if (!visible) {
                if (t > 0.5f) fail(line, "\"" + label + "\" is not visible (off screen or scrolled out of view): a finger can't reach it");
                return t > 0.5f;
            }
            *at = to;
            if (pen) { // (the pen's own events, as pen_tap sends them)
                if (!penIn_) penProximity(true);
                penMove(to.x, to.y);
                if (t < 0.15f) return false; // (hover a moment first: a press with no hover before it is no click on a row)
                penTouch(true, false);
                penPressure(0.3f);
                return true;
            }
            mouseMotion(to.x, to.y, which);
            mouseButton(true, SDL_BUTTON_LEFT, which);
            return true;
        });
        auto finger = [this, at, pen](SDL_EventType type) {
            if (pen) return;
            int ww = 1, wh = 1;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            SDL_Event e{};
            e.type = type;
            e.tfinger.touchID = App::kUiTestTouchScreen;
            e.tfinger.fingerID = 1;
            e.tfinger.x = at->x / float(ww);
            e.tfinger.y = at->y / float(wh);
            e.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
            e.tfinger.windowID = SDL_GetWindowID(app_.window_);
            app_.handleEvent(e);
        };
        run([finger] { finger(SDL_EVENT_FINGER_DOWN); });
        if (!slide) wait(seconds);
        if (dx != 0.0f || dy != 0.0f) { // ... then drags by DX DY px over 0.3 s before it lifts (a rest, then a slide)
            steps_.push_back([this, at, which, pen, dx, dy, slideSecs](float t) {
                const float k = std::min(t / slideSecs, 1.0f);
                if (pen) penMove(at->x + dx * k, at->y + dy * k);
                else mouseMotion(at->x + dx * k, at->y + dy * k, which);
                return t >= slideSecs;
            });
        }
        steps_.push_back([this, finger, which, pen](float) {
            if (pen) {
                penTouch(false, false);
                penPressure(0.0f);
                return true;
            }
            mouseButton(false, SDL_BUTTON_LEFT, which);
            finger(SDL_EVENT_FINGER_UP);
            return true;
        });
        wait(0.3f);
        return true;
    }
    case StepVerb::TouchTap: {
        // One finger taps: SDL's mouse events for it (motion, press), the finger event, a few frames, then the lift.
        if (!need(verb == "touch_tap" ? 1 : verb == "touch_tap_at" ? 2 : 0)) return false;
        const std::string label = verb == "touch_tap" ? w[1] : std::string();
        const bool atFraction = verb == "touch_tap_at", onX = verb == "touch_tap_welcome_x";
        const float fx = atFraction ? num(1, 0.5f) : 0.0f, fy = atFraction ? num(2, 0.5f) : 0.0f;
        const float dx = onX ? num(1, 0.0f) : 0.0f, dy = onX ? num(2, 0.0f) : 0.0f; // (touch_tap_welcome_x DX DY: off its centre, px)
        auto at = std::make_shared<ImVec2>();
        steps_.push_back([this, line, label, atFraction, onX, fx, fy, dx, dy, at](float t) {
            ImVec2 to;
            if (atFraction) {
                to = ImVec2(fx * ImGui::GetIO().DisplaySize.x, fy * ImGui::GetIO().DisplaySize.y);
            } else if (onX) {
                const ImVec4 r = app_.welcomeXRect_;
                if (r.z <= r.x) {
                    if (t > 1.0f) fail(line, "touch_tap_welcome_x: no welcome window");
                    return t > 1.0f;
                }
                to = ImVec2((r.x + r.z) * 0.5f + dx, (r.y + r.w) * 0.5f + dy);
            } else {
                bool visible = false;
                if (!findItem(label, to, &visible)) {
                    if (t > 3.0f) fail(line, notFound(label));
                    return t > 3.0f;
                }
                if (!visible) {
                    if (t > 0.5f) fail(line, "\"" + label + "\" is not visible (off screen or scrolled out of view): a finger can't reach it");
                    return t > 0.5f;
                }
            }
            *at = to;
            mouseMotion(to.x, to.y, SDL_TOUCH_MOUSEID);
            mouseButton(true, SDL_BUTTON_LEFT, SDL_TOUCH_MOUSEID);
            return true;
        });
        auto finger = [this, at](SDL_EventType type) {
            int ww = 1, wh = 1;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            SDL_Event e{};
            e.type = type;
            e.tfinger.touchID = App::kUiTestTouchScreen;
            e.tfinger.fingerID = 1;
            e.tfinger.x = at->x / float(ww);
            e.tfinger.y = at->y / float(wh);
            e.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
            e.tfinger.windowID = SDL_GetWindowID(app_.window_);
            app_.handleEvent(e);
        };
        run([finger] { finger(SDL_EVENT_FINGER_DOWN); });
        wait(0.12f); // (a tap's few frames)
        steps_.push_back([this, finger](float) {
            mouseButton(false, SDL_BUTTON_LEFT, SDL_TOUCH_MOUSEID);
            finger(SDL_EVENT_FINGER_UP);
            return true;
        });
        wait(0.2f);
        return true;
    }
    case StepVerb::Click: {
        if (!need(1)) return false;
        testClick(line, w[1], verb == "right_click" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT, verb == "double_click");
        break;
    }
    case StepVerb::JumpClick: {
        if (!need(1)) return false;
        const std::string label = w[1];
        auto probe = std::make_shared<ScrollProbe>();
        steps_.push_back([this, line, label, probe](float t) {
            ImVec2 to;
            const Reach r = reachItem(line, label, to, t, *probe);
            if (r != Reach::Seen) return r == Reach::Failed;
            mouseMotion(to.x, to.y);
            mouseButton(true, SDL_BUTTON_LEFT);
            mouseButton(false, SDL_BUTTON_LEFT);
            return true;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::TierCard: {
        if (!need(1)) return false;
        if (w[1] != "new") {
            error = "tier_card takes new";
            return false;
        }
        run([this, line] {
            if (!app_.hwProfile_) return fail(line, "tier_card: no hardware profile (SF_HW_PROFILE_IN_TESTS=1)");
            ProfileOverrides o = app_.hwProfile_->profile.overrides;
            o.tierCardFor.clear();
            app_.saveProfileOverrides(o);
            app_.hwProfile_->tierCard = true;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::Hover: {
        if (!need(1)) return false;
        const std::string label = w[1];
        auto probe = std::make_shared<ScrollProbe>();
        steps_.push_back([this, line, label, probe](float t) {
            ImVec2 to;
            const Reach r = reachItem(line, label, to, t, *probe); // (scrolled out of its panel: wheel the panel towards it first, as click does)
            if (r != Reach::Seen) return r == Reach::Failed;
            mouseMotion(to.x, to.y);
            return true;
        });
        wait(0.6f); // tooltips appear after a short delay
        break;
    }
    case StepVerb::HoverModel: {
        if (!need(2)) return false;
        const std::string us = w[1], vs = w[2]; // fractions, or remembered values ($u) as drag takes them
        const float seconds = num(3, 0.3f);
        const bool window = verb == "hover_window";
        auto from = std::make_shared<ImVec2>();
        auto to = std::make_shared<ImVec2>();
        steps_.push_back([this, line, from, to, us, vs, seconds, window](float t) {
            if (t == 0.0f) {
                const float u = float(rememberedNumber(line, us)), v = float(rememberedNumber(line, vs));
                *from = mouse_;
                int ww = 0, wh = 0;
                SDL_GetWindowSize(app_.window_, &ww, &wh);
                *to = window ? ImVec2(u * float(ww), v * float(wh)) : onModel(u, v);
            }
            const float k = std::min(t / seconds, 1.0f);
            mouseMotion(from->x + (to->x - from->x) * k, from->y + (to->y - from->y) * k);
            return t >= seconds;
        });
        wait(0.05f);
        break;
    }
    case StepVerb::Type: {
        if (!need(2)) return false;
        testClick(line, w[1], SDL_BUTTON_LEFT, false);
        auto text = std::make_shared<std::string>(restOf(lineText_, 2));
        steps_.push_back([this, text](float) {
            // Select what's there, then type over it like a person would.
            testKeyNow(SDLK_A, SDL_KMOD_LCTRL);
            SDL_Event e{};
            e.type = SDL_EVENT_TEXT_INPUT;
            e.text.windowID = SDL_GetWindowID(app_.window_);
            e.text.text = text->c_str();
            app_.handleEvent(e);
            return true;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::TypeHere: {
        if (!need(1)) return false;
        auto text = std::make_shared<std::string>(restOf(lineText_, 1));
        steps_.push_back([this, text](float) {
            // Select what is there first, except in a slider's typed field, which opens with its number selected
            // (and where the app, not the field, would take Ctrl+A: Mask All).
            if (GImGui->TempInputId == 0 || GImGui->TempInputId != GImGui->ActiveId) testKeyNow(SDLK_A, SDL_KMOD_LCTRL);
            SDL_Event e{};
            e.type = SDL_EVENT_TEXT_INPUT;
            e.text.windowID = SDL_GetWindowID(app_.window_);
            e.text.text = text->c_str();
            app_.handleEvent(e);
            return true;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::Key: {
        if (!need(1)) return false;
        testKey(line, w[1]);
        break;
    }
    case StepVerb::KeyDown: { // a key held down over the next steps, then let go
        if (!need(1)) return false;
        if (verb == "key_repeat") testKey(line, w[1], 3, w.size() > 2 ? std::max(1, int(num(2, 1))) : 1);
        else testKey(line, w[1], verb == "key_down" ? 1 : 2);
        break;
    }
    case StepVerb::Hold: {
        if (!need(1)) return false;
        const SDL_Keymod mods = w[1] == "none" ? SDL_KMOD_NONE : parseMods(w[1]);
        run([this, mods] {
            held_ = mods;
            SDL_SetModState(mods);
        });
        break;
    }
    case StepVerb::Stroke: {
        if (!need(4)) return false;
        // stroke u0 v0 u1 v1 [seconds] [hold]: hold keeps the button down at the end (the release verb lets go)
        const float u0 = num(1, 0), v0 = num(2, 0), u1 = num(3, 0), v1 = num(4, 0), seconds = num(5, 0.6f);
        const bool hold = w.size() > 6 && w[6] == "hold";
        auto ends = std::make_shared<std::pair<ImVec2, ImVec2>>();
        run([this, ends, u0, v0, u1, v1] { *ends = {onModel(u0, v0), onModel(u1, v1)}; });
        stroke([ends](float u) {
            return ImVec2(ends->first.x + (ends->second.x - ends->first.x) * u,
                          ends->first.y + (ends->second.y - ends->first.y) * u);
        }, seconds, false, hold);
        run([this] { SDL_SetModState(held_); });
        wait(0.1f);
        break;
    }
    case StepVerb::ViewDrag: {
        // view_drag x0 y0 x1 y1 [seconds]: press, drag and release at window fractions, gliding there first like
        // stroke (so the panels have let go of the mouse); the same point twice is a click.
        if (!need(4)) return false;
        const float x0 = num(1, 0), y0 = num(2, 0), x1 = num(3, 0), y1 = num(4, 0), seconds = num(5, 0.4f);
        stroke([this, x0, y0, x1, y1](float u) {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            return ImVec2((x0 + (x1 - x0) * u) * float(ww), (y0 + (y1 - y0) * u) * float(wh));
        }, seconds);
        run([this] { SDL_SetModState(held_); });
        wait(0.1f);
        break;
    }
    case StepVerb::DragFrames: {
        // drag_frames x0 y0 x1 y1 N NAME [hold]: a left drag at window fractions in N even steps, a screenshot NAME-0 (pressed,
        // not moved yet) to NAME-N after each step; the button goes up after the last. For a drag's frames as reviewers see them.
        if (!need(6)) return false;
        const float x0 = num(1, 0), y0 = num(2, 0), x1 = num(3, 0), y1 = num(4, 0);
        const int n = std::clamp(int(num(5, 6)), 1, 30);
        const std::string name = w[6];
        // on_model as the last word: fractions of the active Part's box as the view shows it, whatever size the window got (a small screen gives a smaller one).
        const bool onIt = w.back() == "on_model";
        auto at = [this, onIt](float x, float y) {
            if (onIt) return onModel(x, y);
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            return ImVec2(x * float(ww), y * float(wh));
        };
        auto shoot = [this](const std::string& file) {
            steps_.push_back([this, file](float t) {
                if (t == 0.0f) return false; // a settled frame
                if (!shotDir_.empty()) shotRequest_ = shotDir_ + "/" + file + ".png";
                return true;
            });
            wait(0.05f);
        };
        run([this, at, x0, y0] { const ImVec2 p = at(x0, y0); mouseMotion(p.x, p.y); });
        wait(0.1f);
        run([this] { SDL_SetModState(held_); mouseButton(true, SDL_BUTTON_LEFT); });
        shoot(name + "-0");
        for (int k = 1; k <= n; ++k) {
            const float u = float(k) / float(n);
            run([this, at, x = x0 + (x1 - x0) * u, y = y0 + (y1 - y0) * u] { const ImVec2 p = at(x, y); mouseMotion(p.x, p.y); });
            shoot(name + "-" + std::to_string(k));
        }
        if (!(w.size() > 7 && w[7] == "hold")) // (hold: the release verb lets go)
            run([this] { mouseButton(false, SDL_BUTTON_LEFT); SDL_SetModState(held_); });
        wait(0.1f);
        break;
    }
    case StepVerb::PictureDabHold: {
        run([this] { app_.testPictureDabHold_ = true; });
        break;
    }
    case StepVerb::PictureDabMs: {
        if (!need(1)) return false;
        run([this, n = std::max(0, int(num(1, 0)))] { app_.testPictureDabMs_ = n; });
        break;
    }
    case StepVerb::AxisClick: {
        // axis_click +x|-x|+y|-y|+z|-z [double] [nowait]: click that end of the axis gizmo (Draw > Camera > Axes, #43), or
        // of the orientation widget; "double": a double-click (the second press as SDL counts it). The widget turns with
        // a 0.35 s eased move: the step settles until it ends (so the next line sees the view), "nowait" leaves it running.
        if (!need(1)) return false;
        static const char* const names[6] = {"+x", "+y", "+z", "-x", "-y", "-z"};
        const auto found = std::find_if(std::begin(names), std::end(names), [&](const char* n) { return w[1] == n; });
        if (found == std::end(names)) {
            error = "axis_click takes +x, -x, +y, -y, +z or -z";
            return false;
        }
        const size_t end = size_t(found - std::begin(names));
        auto at = std::make_shared<ImVec2>();
        run([this, at, end] {
            const AxisGizmoEnd e = app_.axisGizmoLayout()[end];
            *at = ImVec2(e.at.x, e.at.y);
        });
        stroke([at](float) { return *at; }, 0.2f);
        const bool twice = std::find(w.begin() + 2, w.end(), "double") != w.end();
        const bool nowait = std::find(w.begin() + 2, w.end(), "nowait") != w.end();
        if (twice)
            steps_.push_back([this](float) {
                SDL_Event e{};
                e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                e.button.windowID = SDL_GetWindowID(app_.window_);
                e.button.button = SDL_BUTTON_LEFT;
                e.button.down = true;
                e.button.clicks = 2;
                e.button.x = mouse_.x;
                e.button.y = mouse_.y;
                app_.handleEvent(e);
                e.type = SDL_EVENT_MOUSE_BUTTON_UP;
                e.button.down = false;
                app_.handleEvent(e);
                return true;
            });
        run([this] { SDL_SetModState(held_); });
        if (!nowait) steps_.push_back([this](float t) { return !app_.cameraMoving() || t > 2.0f; }); // (the eased turn settles)
        wait(0.1f);
        break;
    }
    case StepVerb::AxisDrag: {
        // axis_drag DX DY: a left-drag starting on the gizmo's disc where no end is (it orbits the view);
        // axis_hover END|disc: the pointer resting on an end or the disc (the hover look, for shots)
        if (!need(verb == "axis_drag" ? 2 : 1)) return false;
        static const char* const names[6] = {"+x", "+y", "+z", "-x", "-y", "-z"};
        int end = -1;
        if (verb == "axis_hover" && w[1] != "disc") {
            const auto found = std::find_if(std::begin(names), std::end(names), [&](const char* n) { return w[1] == n; });
            if (found == std::end(names)) {
                error = "axis_hover takes +x, -x, +y, -y, +z, -z or disc";
                return false;
            }
            end = int(found - std::begin(names));
        }
        const float dx = verb == "axis_drag" ? num(1, 0.0f) : 0.0f, dy = verb == "axis_drag" ? num(2, 0.0f) : 0.0f;
        auto from = std::make_shared<ImVec2>();
        run([this, from, end] {
            const auto ends = app_.axisGizmoLayout();
            const float unit = app_.axisGizmoUnit();
            if (end >= 0) {
                *from = ImVec2(ends[size_t(end)].at.x, ends[size_t(end)].at.y);
                return;
            }
            // The spot on the disc farthest from every end, three quarters of the way out.
            const glm::vec2 c = app_.axisGizmoCentre();
            float best = -1.0f;
            for (int i = 0; i < 24; ++i) {
                const float a = float(i) * 6.2831853f / 24.0f;
                const glm::vec2 p = c + glm::vec2(std::cos(a), std::sin(a)) * (kAxisGizmoDisc * 0.75f * unit);
                float nearest = 1e9f;
                for (const AxisGizmoEnd& e : ends) nearest = std::min(nearest, glm::length(e.at - p));
                if (nearest > best) {
                    best = nearest;
                    *from = ImVec2(p.x, p.y);
                }
            }
        });
        if (verb == "axis_hover") {
            run([this, from] { mouseMotion(from->x, from->y); });
            wait(0.15f);
        } else {
            stroke([this, from, dx, dy](float u) {
                const float s = app_.uiScale_;
                return ImVec2(from->x + dx * s * u, from->y + dy * s * u);
            }, 0.4f);
            run([this] { SDL_SetModState(held_); });
            wait(0.1f);
        }
        break;
    }
    case StepVerb::ViewFigureClick: {
        // view_figure_click [DX DY]: click the View Figure (Draw > Camera), DX DY its radii from the centre
        const float dx = num(1, 0.0f), dy = num(2, 0.0f);
        if (w.size() > 3 && w[3] == "right") { // view_figure_click 0 0 right: the menu
            run([this, dx, dy] {
                const glm::vec2 c = app_.viewFigureCentre() + glm::vec2(dx, dy) * app_.viewFigureRadius();
                mouseMotion(c.x, c.y);
            });
            wait(0.12f); // (a pointer arrives before it presses: the frames in between show what it is over)
            run([this] {
                mouseButton(true, SDL_BUTTON_RIGHT);
                mouseButton(false, SDL_BUTTON_RIGHT);
            });
            wait(0.2f);
            break;
        }
        auto at = std::make_shared<ImVec2>();
        run([this, at, dx, dy] {
            const glm::vec2 c = app_.viewFigureCentre() + glm::vec2(dx, dy) * app_.viewFigureRadius();
            *at = ImVec2(c.x, c.y);
        });
        stroke([at](float) { return *at; }, 0.2f);
        run([this] { SDL_SetModState(held_); });
        wait(0.1f);
        break;
    }
    case StepVerb::ClickPart: {
        if (!need(1)) return false;
        const std::string name = w[1];
        const float u = num(2, 0.5f), v = num(3, 0.5f);
        const int times = std::clamp(int(num(4, 1.0f)), 0, 3); // click_part NAME U V 3: a triple-click; 0: hover only
        const bool pen = w.back() == "pen" || (w.size() > 5 && w[5] == "pen"); // taps with the pen tip instead
        const float hold = pen && w.size() > 6 ? num(6, 0.0f) : 0.0f;        // ... held this long
        steps_.push_back([this, line, name, u, v, times, pen, hold](float t) {
            const int index = app_.doc_.findPart(name);
            if (index < 0) {
                fail(line, "no Part named \"" + name + "\"");
                return true;
            }
            // The point of its on-screen bounds nearest (U, V) where it's the front Part and no panel covers it.
            const AABB b = app_.doc_.partBounds(index);
            ImVec2 lo(1e9f, 1e9f), hi(-1e9f, -1e9f);
            for (int i = 0; i < 8; ++i) {
                const ImVec2 p = project(glm::vec3((i & 1) ? b.max.x : b.min.x, (i & 2) ? b.max.y : b.min.y,
                                                   (i & 4) ? b.max.z : b.min.z));
                lo = ImVec2(std::min(lo.x, p.x), std::min(lo.y, p.y));
                hi = ImVec2(std::max(hi.x, p.x), std::max(hi.y, p.y));
            }
            const ImVec2 want(lo.x + (hi.x - lo.x) * u, lo.y + (hi.y - lo.y) * v);
            auto covered = [](ImVec2 q) {
                for (ImGuiWindow* w : ImGui::GetCurrentContext()->Windows)
                    if (w->WasActive && !w->Hidden && w->Rect().Contains(q)) return true;
                return false;
            };
            ImVec2 p;
            bool found = false;
            float best = 1e30f;
            constexpr int kGrid = 16;
            for (int gy = 0; gy <= kGrid; ++gy) {
                for (int gx = 0; gx <= kGrid; ++gx) {
                    const ImVec2 q(lo.x + (hi.x - lo.x) * float(gx) / kGrid, lo.y + (hi.y - lo.y) * float(gy) / kGrid);
                    const float d = (q.x - want.x) * (q.x - want.x) + (q.y - want.y) * (q.y - want.y);
                    if (d >= best || covered(q) || app_.pickPart(q.x, q.y) != index) continue;
                    p = q;
                    best = d;
                    found = true;
                }
            }
            if (!found) {
                fail(line, "Part \"" + name + "\" can't be clicked (hidden, covered or off screen)");
                return true;
            }
            if (pen) {
                if (t == 0.0f) {
                    if (!penIn_) penProximity(true);
                    penMove(p.x, p.y);
                    return false;
                }
                if (!penDown_) {
                    penTouch(true, false);
                    penPressure(0.5f);
                    if (hold <= 0.0f) {
                        penTouch(false, false);
                        return true;
                    }
                    return false;
                }
                if (t < hold) return false;
                penTouch(false, false);
                return true;
            }
            if (t == 0.0f) { // hover for a frame first
                mouseMotion(p.x, p.y);
                return false;
            }
            for (int c = 1; c <= times; ++c) { // SDL counts the clicks of a quick series
                mouseButton(true, SDL_BUTTON_LEFT, 0, c);
                mouseButton(false, SDL_BUTTON_LEFT, 0, c);
            }
            return true;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::Drag: {
        if (!need(4)) return false;
        // X0 Y0 X1 Y1: window fractions, or remembered values ($u, $u-0.01: at any window size and UI scale).
        const std::vector<std::string> at(w.begin() + 1, w.begin() + 5);
        const float seconds = num(5, 0.4f);
        const bool release = w.size() > 6 && w[6] == "release";
        auto ends = std::make_shared<glm::vec4>();
        steps_.push_back([this, line, at, ends, seconds, release](float t) {
            if (t == 0.0f)
                for (int i = 0; i < 4; ++i) (*ends)[i] = float(rememberedNumber(line, at[size_t(i)]));
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            const ImVec2 a(ends->x * float(ww), ends->y * float(wh)), b(ends->z * float(ww), ends->w * float(wh));
            if (t == 0.0f) {
                mouseMotion(a.x, a.y);
                return false;
            }
            if (pressLate(t, seconds)) return false;
            if (!buttonDown_ && t < seconds) mouseButton(true, SDL_BUTTON_LEFT);
            const float u = std::min(t / seconds, 1.0f);
            if (release && u >= 0.5f && held_ != SDL_KMOD_NONE) {
                held_ = SDL_KMOD_NONE;
                SDL_SetModState(SDL_KMOD_NONE);
            }
            mouseMotion(a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u);
            if (t >= seconds) {
                mouseButton(false, SDL_BUTTON_LEFT);
                return true;
            }
            return false;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::ButtonDrag: { // button_drag middle|right X0 Y0 X1 Y1 [S]: navigation drags
        if (!need(5)) return false;
        const int button = w[1] == "middle" ? SDL_BUTTON_MIDDLE : w[1] == "right" ? SDL_BUTTON_RIGHT : 0;
        if (!button) {
            error = "button_drag needs middle or right";
            return false;
        }
        const float x0 = num(2, 0), y0 = num(3, 0), x1 = num(4, 0), y1 = num(5, 0), seconds = num(6, 0.4f);
        auto down = std::make_shared<bool>(false);
        steps_.push_back([this, button, down, x0, y0, x1, y1, seconds](float t) {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            const ImVec2 a(x0 * float(ww), y0 * float(wh)), b(x1 * float(ww), y1 * float(wh));
            if (t == 0.0f) {
                mouseMotion(a.x, a.y);
                return false;
            }
            if (!*down) {
                SDL_SetModState(held_);
                mouseButton(true, button);
                *down = true;
            }
            const float u = std::min(t / seconds, 1.0f);
            mouseMotion(a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u);
            if (t < seconds) return false;
            dragCursor_ = app_.cursorKind_; // (what the view showed while the drag ran)
            mouseButton(false, button);
            return true;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::Action: { // action ID: run it as its menu item or shortcut would (ui.palette.tool: the
        // palette in its tray, or its drop-down where the window is too narrow for the tray)
        if (!need(1)) return false;
        run([this, line, id = w[1]] {
            const Action* a = app_.actions_.find(id);
            if (!a || !a->run) fail(line, "no action " + id);
            else a->run();
        });
        wait(0.2f);
        break;
    }
    case StepVerb::SetShortcut: { // set_shortcut ACTION KEYS
        if (!need(2)) return false;
        const std::string id = w[1], keys = restOf(lineText_, 2);
        run([this, line, id, keys] {
            if (!app_.actions_.find(id)) fail(line, "no action " + id);
            else app_.actions_.assignShortcut(id, keys);
        });
        break;
    }
    case StepVerb::ExpectShortcut: { // expect_shortcut ACTION KEYS: the action's keys (none: no key)
        if (!need(1)) return false;
        const std::string id = w[1], want = restOf(lineText_, 2);
        run([this, line, id, want] {
            std::string got = app_.actions_.shortcutText(id);
            if (!app_.actions_.find(id)) fail(line, "no action " + id);
            else if (got != want) fail(line, id + " has \"" + got + "\", expected \"" + want + "\"");
        });
        break;
    }
    case StepVerb::ExpectPopupKeys: { // expect_popup_keys sub|smooth|mask|select KEYS: what the stroke popup's tile shows
        if (!need(2)) return false;
        const std::string which = w[1], want = restOf(lineText_, 2);
        run([this, line, which, want] {
            const StrokeModifier m = which == "sub" ? StrokeModifier::Sub : which == "smooth" ? StrokeModifier::Smooth
                                   : which == "mask" ? StrokeModifier::Mask : which == "select" ? StrokeModifier::Select
                                                                                                : StrokeModifier::Count;
            if (m == StrokeModifier::Count) return fail(line, "expect_popup_keys takes sub, smooth, mask or select");
            const std::string got = app_.strokeModifierKeysText(m);
            if (got != want) fail(line, "the " + which + " tile shows \"" + got + "\", expected \"" + want + "\"");
        });
        break;
    }
    case StepVerb::DragTubePoint: {
        // drag_tube_point K DX DY [seconds] [keep|right|in|out] (in, out: the point's Bezier handle instead of its dot): press on control point K of the active Tube Part (else the first
        // visible one; Tube, PanelTube.cpp) and drag it DX, DY pixels; 0 0 is a click. keep: the button stays down
        // (release lets go). right: the right button (0 0 opens the point's menu).
        if (!need(3)) return false;
        const int index = int(num(1, 0));
        const bool keep = w.back() == "keep", right = w.back() == "right";
        const int side = w.back() == "in" ? 0 : w.back() == "out" ? 1 : -1;
        const float dx = num(2, 0), dy = num(3, 0),
                    seconds = w.size() > 4 && w[4] != "keep" && w[4] != "right" && w[4] != "in" && w[4] != "out" ? num(4, 0.4f) : 0.4f;
        auto start = std::make_shared<ImVec2>();
        auto sent = std::make_shared<bool>(false);
        steps_.push_back([this, line, index, dx, dy, seconds, start, sent, keep, right, side](float t) {
            if (t == 0.0f) {
                const Document& doc = app_.doc_;
                int part = doc.mesh.tube.empty() ? -1 : doc.activePart;
                for (int i = 0; part < 0 && i < doc.partCount(); ++i)
                    if (doc.parts[size_t(i)].visible && !doc.partMesh(i).tube.empty()) part = i;
                const TubeShape* tube = part >= 0 ? &doc.partMesh(part).tube : nullptr;
                if (!tube || index < 0 || size_t(index) >= tube->points.size() ||
                    !app_.gizmoProject(tube->points[size_t(index)].position, *start)) {
                    fail(line, "tube point " + std::to_string(index) + " is not on screen");
                    return true;
                }
                if (side >= 0) {
                    bool found = false;
                    for (const auto& h : app_.tubeShownHandles())
                        if (h.point == index && h.side == side) found = app_.gizmoProject(h.end, *start);
                    if (!found) {
                        fail(line, "tube point " + std::to_string(index) + " shows no such handle");
                        return true;
                    }
                }
                mouseMotion(start->x, start->y);
                return false;
            }
            if (t >= seconds && !*sent) { // (as pressLate)
                *sent = true;
                mouseButton(true, right ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT);
                return false;
            }
            if (right ? !*sent && t < seconds : !buttonDown_ && t < seconds) { // (buttonDown_ follows the left button only)
                *sent = true;
                mouseButton(true, right ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT);
            }
            const float u = std::min(t / seconds, 1.0f);
            mouseMotion(start->x + dx * u, start->y + dy * u);
            if (t >= seconds) {
                if (!keep) mouseButton(false, right ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT);
                return true;
            }
            return false;
        });
        break;
    }
    case StepVerb::ClickJoint: {
        // click_joint NAME: a click on the joint NAME (its name or path) of the active Part's skeleton where the view
        // draws it (Pose joints, PanelSkeleton.cpp).
        if (!need(1)) return false;
        const std::string name = w[1];
        auto at = std::make_shared<ImVec2>();
        steps_.push_back([this, line, name, at](float t) {
            if (t == 0.0f) {
                const Mesh& m = app_.doc_.mesh;
                const int j = skinFits(m) ? m.skin->skeleton->find(name) : -1;
                if (j < 0 || !app_.skeletonJointScreen(j, *at)) {
                    fail(line, "joint " + name + " is not on screen (does the active Part have a skeleton?)");
                    return true;
                }
                mouseMotion(at->x, at->y);
                return false;
            }
            if (!buttonDown_) {
                mouseButton(true, SDL_BUTTON_LEFT);
                return false;
            }
            mouseButton(false, SDL_BUTTON_LEFT);
            return true;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::DragForgesphere: {
        // drag_forgesphere K body|rim|link DX DY [seconds] [right]: press on Forge Sphere K's body (its centre), just
        // inside its outline (the rim band Draw resizes with, #167) or on its link to its parent (halfway across the
        // gap between the surfaces), and drag DX, DY pixels; 0 0 is a click; "right" uses the right button. "hover"
        // in place of DX DY rests the pointer there (the hint, for shots). events=N sends N pointer moves a frame along
        // the way, as a fast mouse or pen does (default 1).
        if (!need(3)) return false;
        const int index = int(num(1, 0));
        const bool rim = w[2] == "rim", onLink = w[2] == "link", hoverOnly = w[3] == "hover";
        const float dx = hoverOnly ? 0.0f : num(3, 0), dy = hoverOnly ? 0.0f : num(4, 0), seconds = num(5, 0.4f);
        const Uint8 button = w.size() > 6 && w[6] == "right" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
        int events = 1;
        for (size_t k = 4; k < w.size(); ++k)
            if (w[k].rfind("events=", 0) == 0) events = std::clamp(std::atoi(w[k].c_str() + 7), 1, 64);
        auto start = std::make_shared<ImVec2>();
        auto pressed = std::make_shared<bool>(false);
        auto lastU = std::make_shared<float>(0.0f);
        steps_.push_back([this, line, index, rim, onLink, hoverOnly, dx, dy, seconds, button, events, start, pressed,
                          lastU](float t) {
            if (t == 0.0f) {
                const std::vector<ForgeSphere>& zs = app_.doc_.mesh.forgespheres;
                ImVec2 c;
                const bool valid = index >= 0 && size_t(index) < zs.size() && (!onLink || index > 0);
                glm::vec3 at = valid ? zs[size_t(index)].center : glm::vec3(0.0f);
                if (valid && onLink) { // halfway across the gap between the two spheres' surfaces
                    const ForgeSphere &z = zs[size_t(index)], &p = zs[size_t(z.parent)];
                    const float d = glm::distance(z.center, p.center);
                    if (d > 1e-6f) at = p.center + (z.center - p.center) / d * (p.radius + 0.5f * (d - p.radius - z.radius));
                }
                const float wpp = valid ? app_.worldPerPixel(at) : 0.0f;
                if (wpp <= 0.0f || !app_.partProject(at, c)) {
                    fail(line, "forge sphere " + std::to_string(index) + " is not on screen");
                    return true;
                }
                const float r = zs[size_t(index)].radius / wpp;
                *start = ImVec2(c.x + (rim ? r - std::min(0.12f * r, 5.0f * app_.uiScale_) : 0.0f), c.y);
                mouseMotion(start->x, start->y);
                return hoverOnly;
            }
            if (!*pressed) { // (the first frame after the hover, however late; buttonDown_ follows the left only)
                mouseButton(true, button);
                *pressed = true;
            }
            const float u = std::min(t / seconds, 1.0f);
            for (int e = 1; e <= events; ++e) {
                const float v = *lastU + (u - *lastU) * float(e) / float(events);
                mouseMotion(start->x + dx * v, start->y + dy * v);
            }
            *lastU = u;
            if (t >= seconds) {
                mouseButton(false, button);
                return true;
            }
            return false;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::DragLandmark: {
        if (!need(3)) return false;
        const int index = int(num(1, 0));
        const float dx = num(2, 0), dy = num(3, 0), seconds = num(4, 0.4f);
        auto start = std::make_shared<ImVec2>();
        steps_.push_back([this, line, index, dx, dy, seconds, start](float t) {
            if (t == 0.0f) {
                if (!app_.sculptableLandmarkScreen(index, *start)) {
                    fail(line, "face landmark " + std::to_string(index) + " is not shown (Make sculptable's review)");
                    return true;
                }
                mouseMotion(start->x, start->y);
                return false;
            }
            if (pressLate(t, seconds)) return false;
            if (!buttonDown_ && t < seconds) mouseButton(true, SDL_BUTTON_LEFT);
            const float u = std::min(t / seconds, 1.0f);
            mouseMotion(start->x + dx * u, start->y + dy * u);
            if (t >= seconds) {
                mouseButton(false, SDL_BUTTON_LEFT);
                return true;
            }
            return false;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::GizmoDrag: {
        static const char* kHandles[] = {"move_x",    "move_y",   "move_z",   "plane_yz",    "plane_xz",
                                         "plane_xy",  "move_view", "rotate_x", "rotate_y",   "rotate_z",
                                         "rotate_view", "scale_x", "scale_y",  "scale_z",     "scale_uniform"};
        if (!need(verb == "gizmo_drag" ? 3 : 1)) return false;
        int index = -1;
        for (int i = 0; i < int(std::size(kHandles)); ++i)
            if (w[1] == kHandles[i]) index = i + 1;
        if (verb == "gizmo_hover" && w[1].rfind("edge_", 0) == 0 && w[1].size() == 6 && w[1][5] >= 'x' && w[1][5] <= 'z') {
            const int axis = w[1][5] - 'x';
            auto at = std::make_shared<ImVec2>();
            const std::string name = w[1];
            steps_.push_back([this, line, axis, at, name](float t) {
                if (app_.gizmoEdgeOnRingScreen(axis, *at)) {
                    mouseMotion(at->x, at->y);
                    return true;
                }
                if (t > 1.0f) fail(line, "no faint edge-on ring " + name + " (is All mode on, in a view where that ring is seen edge-on?)");
                return t > 1.0f;
            });
            wait(0.1f);
            break;
        }
        if (index < 0) {
            error = "unknown gizmo handle '" + w[1] + "'";
            return false;
        }
        const auto handle = App::GizmoHandle(index);
        const bool drag = verb == "gizmo_drag";
        const bool keep = drag && w.back() == "keep";
        const float dx = drag ? num(2, 0) : 0.0f, dy = drag ? num(3, 0) : 0.0f;
        const float seconds = drag && w.size() > 4 && w[4] != "keep" ? num(4, 0.5f) : 0.5f;
        auto from = std::make_shared<ImVec2>();
        const std::string name = w[1];
        steps_.push_back([this, line, handle, from, name](float t) {
            if (app_.gizmoHandleScreen(handle, *from)) {
                mouseMotion(from->x, from->y);
                return true;
            }
            if (t > 1.0f) fail(line, "gizmo handle " + name + " isn't on screen (is the gizmo in that mode?)");
            return t > 1.0f;
        });
        if (drag) {
            steps_.push_back([this, from, dx, dy, seconds, keep](float t) {
                if (t == 0.0f) return false; // a frame of hover first
                if (pressLate(t, seconds)) return false;
                if (!buttonDown_ && t < seconds) mouseButton(true, SDL_BUTTON_LEFT);
                const float u = std::min(t / seconds, 1.0f);
                mouseMotion(from->x + dx * u, from->y + dy * u);
                if (t >= seconds) {
                    if (!keep) mouseButton(false, SDL_BUTTON_LEFT);
                    return true;
                }
                return false;
            });
        }
        wait(0.1f);
        break;
    }
    case StepVerb::StrokePopupItem: {
        if (!need(1)) return false;
        static const char* kItems[] = {"dots",      "drag_stamp", "slide_stamp", "spray",    "lazy",
                                       "add",       "sub",        "smooth",      "mask",     "select",
                                       "mask_pen",  "mask_lasso", "mask_rect",   "mask_circle", "mask_polyline", "cut_line",
                                       "cut_lasso", "cut_rect",   "cut_circle",  "cut_polyline"};
        static_assert(std::size(kItems) == size_t(kStrokePopupItems));
        int item = w[1] == "outside" ? -2 : -1;
        for (int i = 0; i < int(std::size(kItems)); ++i)
            if (w[1] == kItems[i]) item = i;
        if (item == -1) {
            error = "unknown stroke popup item '" + w[1] + "'";
            return false;
        }
        bool click = false, pen = false;
        float seconds = 0.2f;
        for (size_t i = 2; i < w.size(); ++i) {
            if (w[i] == "click") click = true;
            else if (w[i] == "pen") pen = true;
            else seconds = num(i, seconds);
        }
        auto from = std::make_shared<ImVec2>();
        auto to = std::make_shared<ImVec2>();
        steps_.push_back([this, line, item, from, to, seconds, pen](float t) {
            if (t == 0.0f) {
                if (pen && !penIn_) penProximity(true);
                *from = pen && penIn_ ? penAt_ : mouse_;
                ImVec2 last;
                if (!app_.strokePopupItemScreen(item == -2 ? strokePopupItem(StrokeModifier::Select) : item, last)) {
                    fail(line, "the stroke popup isn't open");
                    return true;
                }
                *to = item == -2 ? ImVec2(last.x + 120.0f * app_.uiScale_, last.y) : last;
            }
            const float k = std::min(t / seconds, 1.0f);
            const ImVec2 p(from->x + (to->x - from->x) * k, from->y + (to->y - from->y) * k);
            if (pen) penMove(p.x, p.y); // hovering, the tip up
            else mouseMotion(p.x, p.y);
            return t >= seconds;
        });
        if (click) {
            steps_.push_back([this, pen](float t) {
                if (t == 0.0f) return false; // a frame of hover first
                if (pen) {
                    penTouch(true, false);
                    penTouch(false, false);
                } else {
                    mouseButton(true, SDL_BUTTON_LEFT);
                    mouseButton(false, SDL_BUTTON_LEFT);
                }
                return true;
            });
        }
        wait(0.1f);
        break;
    }
    case StepVerb::DragItem: {
        if (!need(3)) return false;
        const std::string label = w[1];
        const bool keep = w.back() == "keep"; // leave the button down (a check mid-drag), then `release`
        const float dx = num(2, 0), dy = num(3, 0), seconds = w.size() > 4 && w[4] != "keep" ? num(4, 0.4f) : 0.4f;
        auto from = std::make_shared<ImVec2>();
        auto probe = std::make_shared<ScrollProbe>();
        steps_.push_back([this, line, label, from, probe](float t) {
            // Find the item; scrolled out of its panel, wheel the panel towards it first, as click does (a slider
            // below the fold of a long section: Tool > Polygon with every op's settings).
            const Reach r = reachItem(line, label, *from, t, *probe);
            if (r != Reach::Seen) return r == Reach::Failed;
            mouseMotion(from->x, from->y);
            return true;
        });
        steps_.push_back([this, from, dx, dy, seconds, keep](float t) {
            if (t == 0.0f) return false; // a frame of hover first
            if (pressLate(t, seconds)) return false;
            if (!buttonDown_ && t < seconds) mouseButton(true, SDL_BUTTON_LEFT);
            const float u = std::min(t / seconds, 1.0f);
            mouseMotion(from->x + dx * u, from->y + dy * u);
            if (t >= seconds) {
                if (!keep) mouseButton(false, SDL_BUTTON_LEFT);
                return true;
            }
            return false;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::DragTo: {
        // drag_to "from" "to" [dx dy] [seconds] [keep]: press on one item, glide to the middle of another (plus an offset) and
        // let go: a drag and drop between two panels (My Panel).
        if (!need(2)) return false;
        const std::string from = w[1], to = w[2];
        const bool keep = w.back() == "keep"; // the button stays down at the end (then `release`)
        const float dx = num(3, 0), dy = num(4, 0), seconds = w.size() > 5 && w[5] != "keep" ? num(5, 0.5f) : 0.5f;
        auto a = std::make_shared<ImVec2>(), b = std::make_shared<ImVec2>();
        auto probeA = std::make_shared<ScrollProbe>();
        steps_.push_back([this, line, from, a, probeA](float t) { // (the source is wheeled into view; the drop target is not: wheeling over it would move the pointer off the source)
            const Reach r = reachItem(line, from, *a, t, *probeA);
            if (r != Reach::Seen) return r == Reach::Failed;
            mouseMotion(a->x, a->y);
            return true;
        });
        steps_.push_back([this, line, to, b](float t) {
            if (findItem(to, *b)) return true;
            if (t > 3.0f) fail(line, notFound(to));
            return t > 3.0f;
        });
        steps_.push_back([this, a, b, dx, dy, seconds, keep](float t) {
            if (t == 0.0f) return false;
            if (!buttonDown_) mouseButton(true, SDL_BUTTON_LEFT);
            const float u = std::min(t / seconds, 1.0f);
            mouseMotion(a->x + (b->x + dx - a->x) * u, a->y + (b->y + dy - a->y) * u);
            if (t >= seconds + 0.1f) {
                if (!keep) mouseButton(false, SDL_BUTTON_LEFT);
                return true;
            }
            return false;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::DragShelfItems: {
        // Every action on the shelves (Customize Shelves, Ctrl+Alt held): drag it out onto the canvas; it must come off its
        // shelf (item 45: one button had no drag source). Expects at least N dragged.
        if (!need(1)) return false;
        const int atLeast = int(num(1, 1));
        struct Run { std::vector<std::pair<std::string, std::string>> todo; size_t done = 0; int dragged = 0, before = 0; ImVec2 from{}; std::string why, press; };
        auto uses = [this](const std::string& id) { // how many shelf slots hold it (Paint is on two shelves)
            int n = 0;
            for (const auto* list : {&app_.layout_.topShelf, &app_.layout_.leftShelf, &app_.layout_.rightShelf, &app_.layout_.bottomShelf})
                n += int(std::count(list->begin(), list->end(), id));
            return n;
        };
        auto st = std::make_shared<Run>();
        steps_.push_back([this, line, st, atLeast, uses](float t) {
            constexpr float kSlot = 1.0f;
            if (t == 0.0f) {
                for (const auto* list : {&app_.layout_.topShelf, &app_.layout_.leftShelf, &app_.layout_.rightShelf, &app_.layout_.bottomShelf})
                    for (const std::string& id : *list)
                        if (const Action* a = app_.actions().find(id == "brush.paint" ? std::string("draw.paint") : id))
                            st->todo.push_back({id, std::string(trAction(a->id, a->label)) + "##" + a->id});
                        else if (id.rfind("widget.", 0) == 0) st->todo.push_back({id, "##grab." + id}); // (sliders, tiles, colour: Shell.cpp's grab button)
                // (One label, two slots, e.g. Paint on the top and bottom shelves: the test can't tell which it grabbed.)
                std::map<std::string, int> seen;
                for (const auto& it : st->todo) ++seen[it.second];
                st->todo.erase(std::remove_if(st->todo.begin(), st->todo.end(), [&](const auto& it) { return seen[it.second] > 1; }),
                               st->todo.end());
                return false;
            }
            const size_t i = size_t(t / kSlot);
            if (i >= st->todo.size()) {
                if (buttonDown_) mouseButton(false, SDL_BUTTON_LEFT);
                if (st->dragged < atLeast) fail(line, "only " + std::to_string(st->dragged) + " shelf items dragged");
                return true;
            }
            const float local = t - float(i) * kSlot;
            if (i > st->done) { // the previous slot ended
                st->done = i;
            }
            const auto& [id, label] = st->todo[i];
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            if (local < 0.1f) {
                if (!findItem(label, st->from)) { // (an action may be off a scrolled shelf; a widget must be there)
                    if (label[0] == '#' && local > 0.08f) fail(line, "widget \"" + id + "\" has no drag handle in Customize Shelves");
                    return false;
                }
                st->before = uses(id);
                mouseMotion(st->from.x, st->from.y);
            } else if (local < 0.6f) {
                if (st->from.x == 0.0f && st->from.y == 0.0f) return false;
                if (!buttonDown_) mouseButton(true, SDL_BUTTON_LEFT);
                if (local < 0.2f && buttonDown_) { // the press just landed: who took it
                    ImGuiContext& g = *ImGui::GetCurrentContext();
                    st->press = std::string("press: hovered window ") + (g.HoveredWindow ? g.HoveredWindow->Name : "none") + ", hovered id " +
                                std::to_string(g.HoveredId) + (g.HoveredIdIsDisabled ? " (disabled)" : "") + ", active id " +
                                std::to_string(g.ActiveId) + " in " + (g.ActiveIdWindow ? g.ActiveIdWindow->Name : "none") +
                                (g.ActiveIdWindow && g.ActiveId == g.ActiveIdWindow->MoveId ? " (window move)" : "") + (g.TempInputId == g.ActiveId ? " (typed input)" : "") +
                                " ctrl " + (g.IO.KeyCtrl ? "yes" : "no") + "; ";
                }
                const float u = (local - 0.1f) / 0.4f;
                mouseMotion(st->from.x + (float(ww) * 0.5f - st->from.x) * u, st->from.y + (float(wh) * 0.5f - st->from.y) * u);
            } else if (local < 0.8f) {
                if (buttonDown_) {
                    ImGuiContext& g = *ImGui::GetCurrentContext();
                    st->why = std::string("drag active ") + (g.DragDropActive ? "yes" : "no") + ", active id " + std::to_string(g.ActiveId) +
                              ", hovered id " + std::to_string(g.HoveredId) + ", mouse " + std::to_string(int(g.IO.MousePos.x)) + "," +
                              std::to_string(int(g.IO.MousePos.y)) + " from " + std::to_string(int(st->from.x)) + "," + std::to_string(int(st->from.y));
                    mouseButton(false, SDL_BUTTON_LEFT);
                }
            } else if (local < 0.95f && st->from.x != 0.0f) {
                if (uses(id) >= st->before) fail(line, "\"" + id + "\" would not move: still on its shelf after Ctrl+Alt+drag (" + st->press + st->why + ")");
                else ++st->dragged;
                st->from = ImVec2(0, 0);
            }
            return false;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::DragPath: {
        // Points first, then the optional words: "keep", "S=seconds", and "view": window fractions, not the model's outline.
        std::vector<glm::vec2> uv;
        bool keep = false, view = false;
        float seconds = 0.6f;
        std::vector<float> nums;
        for (size_t i = 1; i < w.size(); ++i) {
            if (w[i] == "keep") keep = true;
            else if (w[i] == "view") view = true;
            else if (w[i].rfind("S=", 0) == 0) seconds = std::strtof(w[i].c_str() + 2, nullptr);
            else nums.push_back(std::strtof(w[i].c_str(), nullptr));
        }
        if (nums.size() < 4 || nums.size() % 2) {
            error = "'drag_path' needs at least 2 points (U V pairs)";
            return false;
        }
        for (size_t i = 0; i + 1 < nums.size(); i += 2) uv.push_back({nums[i], nums[i + 1]});
        auto points = std::make_shared<std::vector<ImVec2>>();
        steps_.push_back([this, uv, points, view](float t) {
            // The model's on-screen bounds, without onModel's walk onto the surface: points may be on the background.
            const AABB b = app_.doc_.partBounds(app_.doc_.activePart);
            ImVec2 lo(1e9f, 1e9f), hi(-1e9f, -1e9f);
            for (int i = 0; i < 8; ++i) {
                const ImVec2 p = project(glm::vec3((i & 1) ? b.max.x : b.min.x, (i & 2) ? b.max.y : b.min.y,
                                                   (i & 4) ? b.max.z : b.min.z));
                lo = ImVec2(std::min(lo.x, p.x), std::min(lo.y, p.y));
                hi = ImVec2(std::max(hi.x, p.x), std::max(hi.y, p.y));
            }
            if (view) {
                int ww = 0, wh = 0;
                SDL_GetWindowSize(app_.window_, &ww, &wh);
                lo = ImVec2(0.0f, 0.0f), hi = ImVec2(float(ww), float(wh));
            }
            points->clear();
            for (const glm::vec2& q : uv) points->push_back(ImVec2(lo.x + (hi.x - lo.x) * q.x, lo.y + (hi.y - lo.y) * q.y));
            if (t == 0.0f) { // hover the start for a frame first
                mouseMotion(points->front().x, points->front().y);
                return false;
            }
            return true;
        });
        steps_.push_back([this, points, keep, seconds](float t) {
            if (!buttonDown_) {
                SDL_SetModState(held_);
                mouseButton(true, SDL_BUTTON_LEFT);
            }
            // Walk the polyline at constant speed.
            const std::vector<ImVec2>& p = *points;
            std::vector<float> at(p.size(), 0.0f);
            for (size_t i = 1; i < p.size(); ++i) at[i] = at[i - 1] + std::hypot(p[i].x - p[i - 1].x, p[i].y - p[i - 1].y);
            const float d = std::min(t / seconds, 1.0f) * at.back();
            size_t i = 1;
            while (i + 1 < p.size() && at[i] < d) ++i;
            const float u = at[i] > at[i - 1] ? std::clamp((d - at[i - 1]) / (at[i] - at[i - 1]), 0.0f, 1.0f) : 1.0f;
            mouseMotion(p[i - 1].x + (p[i].x - p[i - 1].x) * u, p[i - 1].y + (p[i].y - p[i - 1].y) * u);
            if (t < seconds) return false;
            if (!keep) mouseButton(false, SDL_BUTTON_LEFT);
            return true;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::PanelDragBar: {
        // panel_drag_bar ID mouse|pen [SECONDS]: opens the palette ID in a window of its own (as SF_BENCH_PANELS does, offscreen
        // too), presses its scroll bar and drags it to the bottom with SDL events for that window, the way its own event path
        // gets them; panel_scroll_y and panel_scroll_max read the result. The window is made short first, so the body scrolls.
        // panel_drag_bar ID close: back in the main window.
        if (!need(2)) return false;
        const std::string id = w[1];
        if (w.size() > 2 && w[2] == "close") {
            run([this, id] {
                app_.dockPanel(id);
                app_.benchPanels_ = false;
            });
            wait(0.1f);
            break;
        }
        const bool pen = w.size() > 2 && w[2] == "pen";
        const float seconds = num(3, 0.5f);
        struct Drag {
            int phase = 0, frames = 0;
            float x = 0, y0 = 0, y1 = 0;
        };
        auto d = std::make_shared<Drag>();
        steps_.push_back([this, line, id, pen, seconds, d](float) {
            if (d->frames == 0 && d->phase == 0 && !app_.findPanel(id)) {
                app_.benchPanels_ = true;
                app_.detachPanel(id);
            }
            App::PanelWindow* p = app_.findPanel(id);
            if (!p || !p->window) {
                fail(line, "no panel window " + id);
                return true;
            }
            const auto body = [&] {
                ImGuiContext* main = ImGui::GetCurrentContext();
                ImGui::SetCurrentContext(p->ctx);
                ImGuiWindow* win = ImGui::FindWindowByName("##panelbody");
                ImRect bar = win ? ImGui::GetWindowScrollbarRect(win, ImGuiAxis_Y) : ImRect();
                const bool ok = win && win->ScrollbarY;
                ImGui::SetCurrentContext(main);
                return std::pair<bool, ImRect>(ok, bar);
            };
            const auto send = [&](SDL_EventType type, float x, float y) {
                SDL_Event e{};
                e.type = type;
                const Uint64 now = SDL_GetTicksNS();
                if (type == SDL_EVENT_PEN_MOTION) {
                    e.pmotion.timestamp = now, e.pmotion.windowID = p->windowId, e.pmotion.which = 1, e.pmotion.x = x, e.pmotion.y = y;
                } else if (type == SDL_EVENT_PEN_DOWN || type == SDL_EVENT_PEN_UP) {
                    e.ptouch.timestamp = now, e.ptouch.windowID = p->windowId, e.ptouch.which = 1, e.ptouch.x = x, e.ptouch.y = y;
                    e.ptouch.down = type == SDL_EVENT_PEN_DOWN;
                } else if (type == SDL_EVENT_MOUSE_MOTION) {
                    e.motion.timestamp = now, e.motion.windowID = p->windowId, e.motion.which = 1, e.motion.x = x, e.motion.y = y;
                    e.motion.state = SDL_BUTTON_LMASK;
                } else {
                    e.button.timestamp = now, e.button.windowID = p->windowId, e.button.which = 1, e.button.x = x, e.button.y = y;
                    e.button.button = SDL_BUTTON_LEFT, e.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN, e.button.clicks = 1;
                }
                app_.panelWindowEvent(e);
            };
            if (d->phase == 0) { // a short window, then a frame or two to lay it out
                if (d->frames == 0) SDL_SetWindowSize(p->window, 320, 240);
                app_.drawPanelWindows(true);
                if (++d->frames < 4) return false;
                const auto [ok, bar] = body();
                if (!ok) {
                    fail(line, "the panel body has no scroll bar (a window too tall for its content?)");
                    return true;
                }
                d->x = (bar.Min.x + bar.Max.x) * 0.5f;
                // On the grab, wherever the body is scrolled to (a press beside it on the track only pages once).
                ImGuiContext* main = ImGui::GetCurrentContext();
                ImGui::SetCurrentContext(p->ctx);
                const ImGuiWindow* win = ImGui::FindWindowByName("##panelbody");
                const float shown = win->InnerRect.GetHeight(), far = std::max(win->ScrollMax.y, 1.0f);
                const float grab = std::max(bar.GetHeight() * shown / (shown + far), ImGui::GetStyle().GrabMinSize);
                d->y0 = bar.Min.y + (bar.GetHeight() - grab) * (win->Scroll.y / far) + std::min(12.0f, grab * 0.5f);
                ImGui::SetCurrentContext(main);
                d->y1 = bar.Max.y - 4.0f;
                send(pen ? SDL_EVENT_PEN_MOTION : SDL_EVENT_MOUSE_MOTION, d->x, d->y0); // (the pointer arrives first, as a hand's does)
                app_.drawPanelWindows(true);
                d->phase = 1;
                d->frames = 0;
                return false;
            }
            if (d->phase == 1) {
                app_.drawPanelWindows(true);
                if (++d->frames < 3) return false;
                send(pen ? SDL_EVENT_PEN_DOWN : SDL_EVENT_MOUSE_BUTTON_DOWN, d->x, d->y0);
                app_.drawPanelWindows(true);
                app_.drawPanelWindows(true);
                d->phase = 2;
                d->frames = 0;
                return false;
            }
            const float k = std::min(float(++d->frames) / std::max(1.0f, seconds * 20.0f), 1.0f); // (about 20 steps a second)
            send(pen ? SDL_EVENT_PEN_MOTION : SDL_EVENT_MOUSE_MOTION, d->x, d->y0 + (d->y1 - d->y0) * k);
            app_.drawPanelWindows(true);
            SDL_Delay(5);
            if (k < 1.0f) return false;
            app_.drawPanelWindows(true);
            send(pen ? SDL_EVENT_PEN_UP : SDL_EVENT_MOUSE_BUTTON_UP, d->x, d->y1);
            app_.drawPanelWindows(true);
            return true;
        });
        break;
    }
    case StepVerb::Release: {
        run([this] {
            SDL_SetModState(held_);
            if (buttonDown_) mouseButton(false, SDL_BUTTON_LEFT);
        });
        wait(0.1f);
        break;
    }
    case StepVerb::Orbit: {
        if (!need(2)) return false;
        orbit(num(1, 0), num(2, 0), 0.4f);
        break;
    }
    case StepVerb::Camera: {
        if (!need(2)) return false;
        run([this, yaw = num(1, 0), pitch = num(2, 0)] {
            app_.camera_.yaw = glm::radians(float(yaw));
            app_.camera_.pitch = glm::radians(float(pitch));
            app_.camera_.roll = 0.0f;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::CameraTarget: { // camera_target X Y Z: the orbit target, in scene units (a close-up on one spot)
        if (!need(3)) return false;
        run([this, x = num(1, 0), y = num(2, 0), z = num(3, 0)] { app_.camera_.target = glm::vec3(float(x), float(y), float(z)); });
        wait(0.1f);
        break;
    }
    case StepVerb::Zoom: { // zoom FACTOR: the camera's distance divided by FACTOR
        if (!need(1)) return false;
        run([this, f = num(1, 1)] { app_.camera_.distance /= std::max(float(f), 1e-3f); });
        wait(0.1f);
        break;
    }
    case StepVerb::HideUi: { // hide_ui 0|1: the viewport alone (clips, beauty shots)
        if (!need(1)) return false;
        run([this, on = num(1, 1) != 0.0] { app_.hideUi_ = on; });
        wait(0.1f);
        break;
    }
#if SF_STORE_STANDIN // (beside the desktop stand-in store only: CMakeLists.txt, tests/store_build/check_store_release.py)
    case StepVerb::StoreResume: { // store_resume: as the app coming back to the front (Play and App Store builds: PanelStoreMembership.cpp)
        run([this] { app_.storeForeground(true); });
        wait(0.6f); // (the stand-in answers on the next poll, twice a second)
        break;
    }
    case StepVerb::StoreClock: { // store_clock DAYS: the clock reads that far from now (the store build's trial)
        if (!need(1)) return false;
        run([this, days = num(1, 0)] { app_.memberClockOffset_ = int64_t(days * 86400.0); });
        wait(0.6f);
        break;
    }
#else
    case StepVerb::StoreResume:
    case StepVerb::StoreClock: return false;
#endif
    case StepVerb::ClearStatus: { // clear_status: the top bar's message emptied, as before the first action
        run([this] { app_.status_.clear(); });
        wait(0.1f);
        break;
    }
    case StepVerb::ClosePopups: { // close_popups: every open pop-up closed as ImGui does for a focus change (an open window draws it again)
        run([] {
            ImGui::ClosePopupToLevel(0, false);
            ImGui::FocusWindow(nullptr);
        });
        break; // (no wait: the next step sees the very next frame, where ImGui hides the pop-up)
    }
    case StepVerb::CameraDistance: { // camera_distance D: the camera this far from its target (extreme zoom)
        if (!need(1)) return false;
        run([this, d = num(1, 4)] { app_.camera_.distance = std::max(float(d), 1e-4f); });
        wait(0.1f);
        break;
    }
    case StepVerb::BrushSize: { // brush_size PX: Size (the brush radius in screen pixels), as the S slider
        if (!need(1)) return false;
        run([this, px = num(1, 50)] { app_.radiusPx_ = std::clamp(float(px), 2.0f, 800.0f); });
        wait(0.05f);
        break;
    }
    case StepVerb::FaceGroupPick: { // facegroup_pick N: the Face group brush paints with group N (as Shift+click on it would)
        if (!need(1)) return false;
        run([this, n = num(1, 1)] { app_.pickFaceGroup(uint32_t(std::max(0.0, double(n)))); });
        wait(0.05f);
        break;
    }
    case StepVerb::ResetSliders: { // Size, Intensities and Falloff back to the defaults (a case that clicked a S / U pop-up kept its value)
        run([this] {
            app_.radiusPx_ = 60.0f;
            app_.strength_ = app_.smoothStrength_ = 0.5f;
            app_.rgbIntensity_ = 1.0f;
            app_.paintBlend_ = 0;
            app_.focalShift_ = 0.0f;
        });
        wait(0.05f);
        break;
    }
    case StepVerb::Look: { // look X Y Z: the camera turns about (and looks at) this point
        if (!need(3)) return false;
        run([this, x = num(1, 0), y = num(2, 0), z = num(3, 0)] { app_.camera_.target = glm::vec3(float(x), float(y), float(z)); });
        wait(0.1f);
        break;
    }
    case StepVerb::Drop: {
        if (!need(1)) return false;
        auto file = std::filesystem::path(std::u8string(w[1].begin(), w[1].end()));
        if (file.is_relative()) file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
        const auto u8 = file.lexically_normal().u8string();
        run([this, path = std::string(u8.begin(), u8.end())] { app_.openPathConfirmed(path); });
        break;
    }
    case StepVerb::DropLibrary: { // drop_library FILE: the file dropped on the middle of the Library strip
        if (!need(1)) return false;
        auto file = std::filesystem::path(std::u8string(w[1].begin(), w[1].end()));
        if (file.is_relative()) file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
        const auto u8 = file.lexically_normal().u8string();
        run([this, path = std::string(u8.begin(), u8.end())] {
            const ImVec2 at = app_.libraryBrowser_.shownCentre();
            SDL_Event e{};
            e.type = SDL_EVENT_DROP_FILE;
            e.drop.windowID = SDL_GetWindowID(app_.window_);
            e.drop.x = at.x;
            e.drop.y = at.y;
            e.drop.data = path.c_str();
            app_.handleEvent(e);
        });
        break;
    }
    case StepVerb::ChooseFile: { // choose_file insert|insert_set|append <path>: what a native dialog would answer
        if (w.size() > 2 && w[1] == "maya_folder") {
            // choose_file maya_folder <folder>: what File > Maya > Exchange folder's dialog would answer (relative to the
            // working directory, like copy's destination).
            run([this, to = w[2]] {
                const std::string d = expandLibrary(to);
                const auto u8 = std::filesystem::absolute(std::filesystem::path(std::u8string(d.begin(), d.end()))).lexically_normal().u8string();
                app_.setMayaFolder(std::string(u8.begin(), u8.end()));
            });
            break;
        }
        if (w.size() > 2 && (w[1] == "artcraft_folder" || w[1] == "artcraft_send_folder")) {
            // choose_file artcraft_folder|artcraft_send_folder <folder>: what File > ArtCraft's folder dialogs would answer
            run([this, send = w[1] == "artcraft_send_folder", to = w[2]] {
                const std::string d = expandLibrary(to);
                const auto u8 = std::filesystem::absolute(std::filesystem::path(std::u8string(d.begin(), d.end()))).lexically_normal().u8string();
                if (send) app_.setArtCraftSendFolder(std::string(u8.begin(), u8.end()));
                else app_.setArtCraftFolder(std::string(u8.begin(), u8.end()));
            });
            break;
        }
        if (w.size() > 2 && w[1] == "max_folder") { // choose_file max_folder <folder>: the same for File > 3ds Max
            run([this, to = w[2]] {
                const std::string d = expandLibrary(to);
                const auto u8 = std::filesystem::absolute(std::filesystem::path(std::u8string(d.begin(), d.end()))).lexically_normal().u8string();
                app_.setMaxFolder(std::string(u8.begin(), u8.end()));
            });
            break;
        }
        if (!need(2)) return false;
        App::FileAction action;
        if (w[1] == "insert") action = App::FileAction::InsertMesh;
        else if (w[1] == "insert_set") action = App::FileAction::InsertSet;
        else if (w[1] == "append") action = App::FileAction::AppendPart;
        else if (w[1] == "watch_usd") action = App::FileAction::WatchUsd;
        else {
            error = "'choose_file' takes insert, insert_set, append or watch_usd";
            return false;
        }
        auto file = std::filesystem::path(std::u8string(w[2].begin(), w[2].end()));
        if (action == App::FileAction::WatchUsd) file = std::filesystem::absolute(file); // (relative to the working directory, as copy's destination: the file is staged there)
        else if (file.is_relative()) file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
        const auto u8 = file.lexically_normal().u8string();
        run([this, action, path = std::string(u8.begin(), u8.end())] { app_.queueFile(action, path); });
        break;
    }
    case StepVerb::DialogAnswer: {
        if (!need(1)) return false;
        std::string path;
        if (w[1] != "cancel") {
            std::string name = restOf(lineText_, 1);
            const bool here = name.rfind("$CWD/", 0) == 0; // (the test run's own folder, where `run save_project path=x` writes)
            if (here) name = name.substr(5);
            auto file = std::filesystem::path(std::u8string(name.begin(), name.end()));
            if (here) file = std::filesystem::current_path() / file;
            if (file.is_relative()) file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
            const auto u8 = file.lexically_normal().u8string();
            path.assign(u8.begin(), u8.end());
        }
        run([path] { dialogs::answerNext(path); });
        break;
    }
    case StepVerb::SaveNameSheet: { // save_name_sheet DIR | off: saves ask their name in the phone's sheet, writing in DIR (in the shots folder)
        if (!need(1)) return false;
        std::string name = w[1] == "off" ? std::string() : restOf(lineText_, 1);
        const auto rel = std::filesystem::path(std::u8string(name.begin(), name.end()));
        if (!name.empty() && (rel.is_absolute() || name.find("..") != std::string::npos)) {
            error = "'save_name_sheet' takes a folder name inside the shots folder, or off";
            return false;
        }
        run([this, rel, off = name.empty()] {
            if (off) {
                dialogs::setSaveNamerTest("");
                return;
            }
            const auto dir = std::filesystem::path(std::u8string(shotDir_.begin(), shotDir_.end())) / rel;
            std::error_code ec;
            std::filesystem::remove_all(dir, ec); // (empty each run: a rerun finds no file from the last one)
            std::filesystem::create_directories(dir, ec);
            const auto u8 = dir.lexically_normal().u8string();
            dialogs::setSaveNamerTest(std::string(u8.begin(), u8.end()));
        });
        break;
    }
    case StepVerb::AnswerDialog: {
        // answer_dialog PATH | cancel: what the open pack or macro file dialog (Install Pack, New Pack's Save Pack,
        // a macro's "?") answers. PATH is relative to the script; a file that doesn't exist beside it (a save) lands
        // in the shots folder.
        if (!need(1)) return false;
        std::string path;
        if (w[1] != "cancel") {
            const std::string name = restOf(lineText_, 1); // (names may have spaces)
            auto file = std::filesystem::path(std::u8string(name.begin(), name.end()));
            if (file.is_relative()) {
                const auto beside = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
                std::error_code ec;
                file = std::filesystem::exists(beside, ec)
                           ? beside
                           : std::filesystem::path(std::u8string(shotDir_.begin(), shotDir_.end())) / file;
            }
            const auto u8 = file.lexically_normal().u8string();
            path.assign(u8.begin(), u8.end());
        }
        run([this, path] { app_.packDialogAnswered(path); });
        break;
    }
    case StepVerb::RadialImport: {
        // radial_import FILE (relative to the script) / radial_export N FILE (in the shots folder): what the file
        // dialogs of Preferences > Input > Radial Menus do with the path the user picked.
        const bool import = verb == "radial_import";
        if (!need(import ? 1 : 2)) return false;
        const std::string name = w[import ? 1 : 2];
        run([this, line, import, name, menu = int(num(1, 1)) - 1] {
            auto file = std::filesystem::path(std::u8string(name.begin(), name.end()));
            if (file.is_relative()) { // an import reads what radial_export wrote, or else a file beside the script
                const auto out = std::filesystem::path(std::u8string(shotDir_.begin(), shotDir_.end())) / file;
                std::error_code ec;
                file = !import || std::filesystem::exists(out, ec)
                           ? out
                           : std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
            }
            const auto u8 = file.lexically_normal().u8string();
            const std::string path(u8.begin(), u8.end());
            const bool ok = import ? app_.importRadialMenu(path) : app_.exportRadialMenu(menu, path);
            if (!ok) fail(line, std::string(import ? "radial_import" : "radial_export") + " failed: " + app_.status_);
        });
        break;
    }
    case StepVerb::Copy: {
        if (!need(2)) return false;
        namespace fs = std::filesystem;
        fs::path src(std::u8string(w[1].begin(), w[1].end()));
        if (src.is_relative()) src = fs::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / src;
        run([this, src, to = w[2]] {
            const std::string d = expandLibrary(to);
            const fs::path dst(std::u8string(d.begin(), d.end()));
            std::error_code ec;
            if (dst.has_parent_path()) fs::create_directories(dst.parent_path(), ec);
            fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
            if (ec) SDL_Log("copy %s: %s", src.string().c_str(), ec.message().c_str());
            restoreBridgeFixtures(dst);
        });
        break;
    }
    case StepVerb::DeleteFile: {
        if (!need(1)) return false;
        run([to = w[1]] {
            std::error_code ec;
            std::filesystem::remove(std::filesystem::path(std::u8string(to.begin(), to.end())), ec);
            if (ec) SDL_Log("delete_file %s: %s", to.c_str(), ec.message().c_str());
        });
        break;
    }
    case StepVerb::AiClient: {
        if (!need(1)) return false;
        const std::string what = w[1];
        if (what == "connect") {
            run([this, line] {
                g_aiClient.reset();
                auto c = std::make_unique<AiTestClient>();
                std::string err, endpoint = link::aiLinkEndpoint(err);
                if (endpoint.empty() || !link::aiLinkConnect(c->conn, endpoint, err)) {
                    fail(line, "can't connect: " + err);
                    return;
                }
                AiTestClient* raw = c.get();
                c->reader = std::thread([raw] {
                    std::string l;
                    while (!raw->stop) {
                        const int got = raw->conn.readLine(l, 50, link::kAiLinkMaxReplyLine);
                        if (got < 0) break;
                        if (got > 0) {
                            Json j;
                            std::string jerr;
                            if (Json::parse(l, j, jerr) && j["resume"].isString() && j["resume"].asString() != "refused") {
                                std::lock_guard lock(g_aiResumeMutex);
                                g_aiResume = j["resume"].asString();
                            }
                            std::lock_guard lock(raw->mutex);
                            raw->lines.push_back(l);
                        }
                    }
                });
                g_aiClient = std::move(c);
            });
        } else if (what == "send") {
            const std::string message = restOf(lineText_, 2);
            run([this, line, message] {
                std::string m = message;
                if (const size_t at = m.find("{resume}"); at != std::string::npos) {
                    std::lock_guard lock(g_aiResumeMutex);
                    m.replace(at, 8, g_aiResume);
                }
                if (!g_aiClient || !g_aiClient->conn.writeLine(m)) fail(line, "ai_client isn't connected");
            });
        } else if (what == "expect") {
            if (!need(2)) return false;
            const std::string text = w[2];
            const float timeout = num(3, 10.0f);
            steps_.push_back([this, line, text, timeout](float t) {
                if (g_aiClient && g_aiClient->received(text)) return true;
                SDL_Delay(10);
                if (t > timeout) fail(line, "no reply with \"" + text + "\" after " + number(timeout) + " s");
                return t > timeout;
            });
        } else if (what == "close") {
            run([] { g_aiClient.reset(); });
        } else {
            error = "ai_client connect | send JSON | expect TEXT [S] | close";
            return false;
        }
        break;
    }
    case StepVerb::DeckMessage: {
        if (!need(2)) return false;
        const std::string expected = w[1];
        const std::string body = restOf(lineText_, 2);
        run([this, line, expected, body] {
            if (!app_.phone_ || !app_.phone_->running()) {
                fail(line, "the phone link isn't running (turn the Forge Deck on first)");
                return;
            }
            std::string err;
            const bool ok = app_.phone_->receiveDeckMessage(body, "WebRTC", err);
            if (ok != (expected == "ok")) fail(line, std::string("the Deck ") + (ok ? "accepted" : "refused (" + err + ")") + " " + body);
        });
        break;
    }
    case StepVerb::PhoneUpload: {
        if (!need(verb == "phone_request" ? 3 : verb == "phone_upload" ? 2 : 1)) return false;
        std::vector<std::string> args(w.begin() + 1, w.end());
        const std::string body = verb == "phone_request" ? restOf(lineText_, 4) : std::string();
        run([this, line, verb, args, body] {
            if (!app_.phone_ || !app_.phone_->running()) {
                fail(line, "the phone link isn't running (open File > Capture from phone first)");
                return;
            }
            const uint16_t port = app_.phone_->port();
            const std::vector<std::pair<std::string, std::string>> headers = {
                {"X-SF-Token", app_.phone_->token()},
                {"User-Agent", "Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 Version/18.0 Mobile/15E148 Safari/604.1"}};
            auto call = [&](const std::string& method, const std::string& target, const std::string& data) {
                return link::httpLocalRequest("127.0.0.1", port, method, target, data, headers);
            };
            auto jsonOf = [](const std::string& text) {
                Json j;
                std::string err;
                Json::parse(text, j, err);
                return j;
            };
            if (verb == "phone_request") {
                const link::HttpClientResponse r = call(args[0], args[1], body);
                if (std::to_string(r.status) != args[2])
                    fail(line, args[0] + " " + args[1] + " answered " + std::to_string(r.status) + " " + r.body + r.error);
                return;
            }
            if (verb == "phone_face") {
                int frames = 5;
                std::string weights;
                for (const std::string& a : args) {
                    const size_t eq = a.find('=');
                    if (eq == std::string::npos) continue;
                    if (a.compare(0, eq, "frames") == 0) frames = std::atoi(a.c_str() + eq + 1);
                    else weights += (weights.empty() ? "\"" : ",\"") + a.substr(0, eq) + "\":" + a.substr(eq + 1);
                }
                for (int i = 0; i < frames; ++i) {
                    const std::string msg = "{\"type\":\"face\",\"t\":" + std::to_string(i * 33) + ",\"weights\":{" + weights +
                                            "},\"head\":[0,0.1,0,0.995]}";
                    const link::HttpClientResponse r = call("POST", "/api/face", msg);
                    if (r.status != 200) {
                        fail(line, "face frame refused: " + std::to_string(r.status) + " " + r.body + r.error);
                        return;
                    }
                }
                return;
            }
            // phone_upload KIND FILE...: the capture page's protocol, with a lost chunk to resume from.
            link::HttpClientResponse r = call("POST", "/api/capture", "{\"kind\":\"" + args[0] + "\"}");
            const std::string capture = jsonOf(r.body)["id"].asString();
            if (r.status != 200 || capture.empty()) {
                fail(line, "capture refused: " + std::to_string(r.status) + " " + r.body + r.error);
                return;
            }
            for (size_t f = 1; f < args.size(); ++f) {
                std::filesystem::path file(std::u8string(args[f].begin(), args[f].end()));
                if (file.is_relative()) file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
                std::ifstream in(file, std::ios::binary);
                const std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                if (data.empty()) {
                    fail(line, "can't read " + args[f]);
                    return;
                }
                const auto name = file.filename().u8string();
                r = call("POST", "/api/capture/" + capture + "/file",
                         "{\"name\":\"" + std::string(name.begin(), name.end()) + "\",\"size\":" + std::to_string(data.size()) + "}");
                const std::string id = jsonOf(r.body)["id"].asString();
                if (r.status != 200 || id.empty()) {
                    fail(line, "file refused: " + std::to_string(r.status) + " " + r.body + r.error);
                    return;
                }
                const size_t chunk = 64 * 1024;
                size_t offset = 0;
                bool skipped = false;
                while (offset < data.size()) {
                    size_t at = offset;
                    if (!skipped && data.size() > 2 * chunk && offset >= chunk) { // this chunk "gets lost": send the next
                        skipped = true;
                        at = offset + chunk;
                    }
                    r = call("PUT", "/api/file/" + id + "?offset=" + std::to_string(at), data.substr(at, chunk));
                    const double received = jsonOf(r.body)["received"].asNumber(-1);
                    if ((r.status != 200 && r.status != 409) || received < 0) {
                        fail(line, "chunk refused: " + std::to_string(r.status) + " " + r.body + r.error);
                        return;
                    }
                    offset = size_t(received); // a 409 says where to resume
                }
            }
            r = call("POST", "/api/capture/" + capture + "/finish", "");
            if (r.status != 200) fail(line, "finish refused: " + std::to_string(r.status) + " " + r.body + r.error);
        });
        break;
    }
    case StepVerb::UiScale: { // ui_scale 175 | auto: as Preferences > Interface > UI scale picks it (#87)
        if (!need(1)) return false;
        const float v = w[1] == "auto" ? 0.0f : num(1, 100) / 100.0f;
        run([this, v] { // the general choice only (the per-monitor entry comes from the Preferences slider: ui_scale_prefs.sfui;
            app_.uiPrefs_.uiScale = v; // a test's ui.json stays as the Classic golden has it: classic_defaults.sfui)
            app_.requestUiScale();
        });
        wait(0.2f);
        break;
    }
    case StepVerb::MenuSize: { // menu_size 85 | 0: Preferences > Interface > Menu size (Compact 85, Normal 100 or 0, Large 120)
        if (!need(1)) return false;
        run([this, v = int(num(1, 0))] { app_.setMenuSize(v); });
        wait(0.2f);
        break;
    }
    case StepVerb::DisplayScale: {
        // display_scale 150: the window's display now reports this content scale and SDL says so
        // (SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: Windows' per-monitor DPI, a move to a monitor at another scale)
        if (!need(1)) return false;
        run([this, v = num(1, 100) / 100.0f] {
            app_.displayScaleOverride_ = v;
            SDL_Event e{};
            e.type = SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED;
            e.window.windowID = SDL_GetWindowID(app_.window_);
            app_.handleEvent(e);
        });
        wait(0.2f);
        break;
    }
    case StepVerb::TouchDisplay: {
        // touch_display 2560 1600 160: an Android screen of this many pixels at this density (percent), so Automatic takes
        // the touch path (touchUiScale, UiScale.h) whatever the window's size; the welcome's size row and View > Interface
        // size show too. touch_display off: the window's own.
        if (!need(1)) return false;
        const bool off = w[1] == "off";
        if (!off && !need(3)) return false;
        run([this, off, fresh = !off && w.size() > 4 && w[4] == "fresh", pw = off ? 0 : int(num(1, 0)), ph = off ? 0 : int(num(2, 0)), d = off ? 0.0f : num(3, 100) / 100.0f] {
            app_.touchDisplay_ = {pw, ph};
            app_.displayScaleOverride_ = d;
            if (fresh) app_.applyTouchLayoutDefaults(); // as a new install on this screen starts
            SDL_Event e{};
            e.type = SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED;
            e.window.windowID = SDL_GetWindowID(app_.window_);
            app_.handleEvent(e);
        });
        wait(0.2f);
        break;
    }
    case StepVerb::PixelDensity: {
        // pixel_density 200: the window's pixel density (macOS Retina, a scaled Wayland output), as SDL reports it with
        // its display-scale event; the framebuffer here stays 1x, so only the font atlas shows it (font_density)
        if (!need(1)) return false;
        run([this, v = num(1, 100) / 100.0f] {
            app_.pixelDensityOverride_ = v;
            SDL_Event e{};
            e.type = SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED;
            e.window.windowID = SDL_GetWindowID(app_.window_);
            app_.handleEvent(e);
        });
        wait(0.2f);
        break;
    }
    case StepVerb::HomeIndicator: { // home_indicator PX | off: the shell keeps this many window px clear at the bottom
        if (!need(1)) return false;
        run([this, px = w[1] == "off" ? -1.0f : num(1, 0)] { app_.homeIndicatorTest_ = px; });
        wait(0.2f);
        break;
    }
    case StepVerb::WindowSize: {
        // window_size W H: the window changes shape as an iPad or a tablet turned does (window units): the app is told the way
        // SDL tells it (the resize event the platform builds handle), then the shell lays out for the new shape
        if (!need(2)) return false;
        run([this, nw = int(num(1, 0)), nh = int(num(2, 0))] {
            SDL_SetWindowSize(app_.window_, nw, nh);
            SDL_SyncWindow(app_.window_);
            app_.testWindowW_ = nw;
            app_.testWindowH_ = nh;
            app_.windowTurned();
        });
        wait(0.3f);
        break;
    }
    case StepVerb::LogicalWidth: {
        // logical_width 1280: the display reports the scale that makes the window this many logical px wide, as a
        // Windows laptop at 150-200 % does (#105: 2560x1600 at 200 % is 1280x800)
        if (!need(1)) return false;
        run([this, v = num(1, 1280)] {
            int pw = 0, ph = 0; // window units, as the shell lays out (the pixel density is covered by the framebuffer)
            SDL_GetWindowSize(app_.window_, &pw, &ph);
            app_.displayScaleOverride_ = float(pw) / std::max(1.0f, v);
            SDL_Event e{};
            e.type = SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED;
            e.window.windowID = SDL_GetWindowID(app_.window_);
            app_.handleEvent(e);
        });
        wait(0.2f);
        break;
    }
    case StepVerb::PalmGuard: { // palm_guard on|off [hold s [silent s]]: fingers are ignored while the pen is near (Android's default)
        if (!need(1)) return false;
        run([this, on = w[1] != "off", hold = num(2, PalmGuard::kAfterPen), silent = num(3, PalmGuard::kSilent)] {
            app_.uiPrefs_.tablet.palmRejection = on;
            app_.palm_.afterPen = hold;
            app_.palm_.silent = silent;
        });
        break;
    }
    case StepVerb::FingerNav: { // finger_nav on|off|auto: Preferences > Input > Fingers navigate, pen sculpts (auto: on once a pen has been seen)
        if (!need(1)) return false;
        run([this, v = w[1] == "on" ? 1 : w[1] == "off" ? 0 : -1] {
            app_.uiPrefs_.touchFingerNav = v;
            if (v < 0) app_.uiPrefs_.penEverSeen = app_.penSeen_ = false;
        });
        break;
    }
    case StepVerb::ItemHook: { // item_hook on|off: the ImGui item hook (Demo.cpp: finds items by label), off as it is for every user. What follows
        // (a hover, a ring, a shot) runs as a normal run does; verbs that look an item up by its label need it on.
        if (!need(1)) return false;
        run([on = w[1] != "off"] { ImGui::GetCurrentContext()->TestEngineHookItems = on; });
        break;
    }
    case StepVerb::ItemNotes: { // item_notes on|off: ImGui's always-on item callbacks (ItemNotes.h; on in every run): off only to time a frame without them
        if (!need(1)) return false;
        run([on = w[1] != "off"] { on ? ui::InstallItemNotes() : ui::UninstallItemNotes(); });
        break;
    }
    case StepVerb::ClassicKeys: { // the Classic sculpting keys (style 0), as Preferences > Input sets them
        run([this] { app_.setInputStyle(0); });
        break;
    }
    case StepVerb::RecoveryCard: { // recovery_card: the Welcome back card with made-up details (Restore / Start fresh touch no files)
        run([this] { app_.showRecoveryCardForTest(); });
        wait(0.3f);
        break;
    }
    case StepVerb::Crashed: { // crashed: a real autosave of this scene, left by a crash and not yet restored
        run([this] {
            std::string err;
            saveProject(app_.prefDir_ + "autosave.sfproj", app_.doc_, err, /*autosave*/ true);
            app_.runCommand("new_sphere", {{"subdivisions", 2.0}});
            app_.offerRestore_ = app_.recoveryHeld_ = true;
        });
        wait(0.6f);
        break;
    }
    case StepVerb::AppBackground:
    case StepVerb::AppTick:
    case StepVerb::AppFinish: {
        run([this, verb = found->second] {
            app_.projectTest_ = true;
            if (verb == StepVerb::AppBackground) {
#ifndef SF_IOS // SDL's own call, as Android's pause makes it: it reaches the app only through its watcher (AppLifecycle.cpp). (Not
                // the WillEnter one: it marks the window minimised and drops the keyboard focus, which a shared --ui-serve window would keep.)
                SDL_OnApplicationDidEnterBackground();
#else
                app_.saveForBackground();
#endif
            }
            else if (verb == StepVerb::AppTick) app_.tickProject(0.0f);
            else app_.finishProject();
            app_.projectTest_ = false;
        });
        wait(0.3f);
        break;
    }
    case StepVerb::AppForeground: {
#ifndef SF_IOS // (as Android's resume: the watcher, then the loop does the rest, AppLifecycle.cpp). Pushed, not SDL_OnApplicationDid-
        // EnterForeground: that one also gives the window keyboard focus and a RESTORED event, which on CI's window systems ate the next click.
        run([] {
            SDL_Event e{};
            e.type = SDL_EVENT_DID_ENTER_FOREGROUND;
            SDL_PushEvent(&e); // (watchers first, as SDL's own call; the queued copy reaches only the iPad's dispatchEvent)
        });
#else
        run([this] { app_.setPerfSessionAsleep(false), app_.storeForeground(true); });
#endif
        wait(1.2f); // (the stand-in answers on the next poll, twice a second)
        break;
    }
    case StepVerb::AutosaveMinutes: {
        if (!need(1)) return false;
        run([this, n = int(num(1, 5.0f))] { app_.autosaveMinutes_ = std::clamp(n, 0, 60); });
        break;
    }
    case StepVerb::AppDestroyed: {
        run([this] {
            app_.projectTest_ = true;
            SDL_Event e{};
            e.type = SDL_EVENT_TERMINATING;
            SDL_PushEvent(&e); // (the watcher acts on it, as on SDL's own call)
            app_.projectTest_ = false;
        });
        wait(0.3f);
        break;
    }
    case StepVerb::UiLanguage: {
        if (!need(1)) return false;
        run([this, code = w[1]] { app_.setInterfaceLanguage(languageFromCode(code)); });
        wait(0.6f); // (the fonts are built again)
        break;
    }
    case StepVerb::SaveThen: // (Save in the unsaved question, without its frames in between: the stroke is still waiting then)
        if (!need(1)) return false;
        run([this, name = w[1]] {
            quitAsked_ = false;
            app_.discardAction_ = [this, name] {
                if (name == "quit") quitAsked_ = true;
                else app_.runCommand(name, {});
            };
            app_.continueAfterSave_ = true;
            app_.saveProjectTo(app_.doc_.path);
        });
        break;
    case StepVerb::EndStrokeAsPanel: // (what Morph Target > Switch, Quad Remesh and other panels do before their work)
        run([this] {
            if (app_.doc_.sculptor.strokeActive()) app_.endStroke();
        });
        break;
    case StepVerb::DabHang: { // dab_hang N|off
        if (!need(1)) return false;
        run([this, n = w[1] == "off" ? -1 : std::max(1, int(num(1, 1)))] { app_.testDabHang_ = n; });
        break;
    }
    case StepVerb::AppAskQuit: {
        run([this] {
            app_.projectTest_ = true;
            quitAsked_ = false;
            app_.confirmDiscard([this] { quitAsked_ = true; }); // (App::requestQuit with a note in place of the end: the test goes on)
            app_.projectTest_ = false;
        });
        break;
    }
    case StepVerb::RestoreAutosave: {
        run([this] { app_.restoreAutosave(); });
        wait(0.6f);
        break;
    }
    case StepVerb::QuickTourOffers: {
        // quick_tour_offers: UI tests leave out the quick tour's one offer (it would sit over their clicks)
        run([this] { app_.quickTourOffersInTests_ = true; });
        break;
    }
    case StepVerb::KeyNavSpeed: { // key_nav_speed X: Preferences > Input's pan and zoom key speed (0.1 to 5)
        if (!need(1)) return false;
        run([this, v = num(1, 1.0f)] { app_.uiPrefs_.keyNavSpeed = std::clamp(v, 0.1f, 5.0f); });
        break;
    }
    case StepVerb::MouseOrbitSpeed: { // mouse_orbit_speed X: Preferences > Input's mouse orbit speed (0.1 to 2)
        if (!need(1)) return false;
        run([this, v = num(1, 1.0f)] { app_.uiPrefs_.mouseOrbitSpeed = clampMouseOrbitSpeed(v); });
        break;
    }
    case StepVerb::TwoKeyWindow: { // two_key_window X: Preferences > Input's two-key window (seconds)
        if (!need(1)) return false;
        run([this, v = num(1, 0.4f)] { app_.uiPrefs_.twoKeyWindow = v; });
        break;
    }
    case StepVerb::TwoKeyShortcuts: { // two_key_shortcuts on|off (or 1|0): Preferences > Input's switch
        if (!need(1)) return false;
        run([this, on = w[1] == "on" || w[1] == "1"] { app_.uiPrefs_.twoKeyShortcuts = on; });
        break;
    }
    case StepVerb::InputStyle: {
        // input_style classic|sculptforge|blender|maya: as Preferences > Input sets it (scripts written for one style)
        if (!need(1)) return false;
        const std::string n = w[1];
        const int style = n == "classic" ? 0 : n == "sculptforge" ? 1 : n == "blender" ? 2 : n == "maya" ? 3 : -1;
        if (style < 0) {
            fail(line, "input_style takes classic, sculptforge, blender or maya");
            return false;
        }
        run([this, style] { app_.setInputStyle(style); });
        break;
    }
    case StepVerb::SetNavDrag: {
        // set_nav_drag orbit|pan|zoom GESTURE: Preferences > Navigation's drag gesture, e.g. set_nav_drag zoom Shift+Middle (none clears)
        if (!need(2)) return false;
        const std::string n = w[1], text = restOf(lineText_, 2);
        int move = -1;
        for (int i = 0; i < kNavMoves; ++i)
            if (n == kNavMoveIds[i]) move = i;
        NavDrag d;
        if (move < 0 || !parseNavDrag(text, d)) {
            fail(line, "set_nav_drag takes orbit, pan or zoom and a gesture like Ctrl+Middle, Shift+Left, Right or none");
            return false;
        }
        run([this, move, d] { app_.uiPrefs_.nav.drag[move] = d; });
        break;
    }
    case StepVerb::SetLeftHanded: { // set_left_handed 0|1: Preferences > Interface > Left-handed layout (the sides swap)
        if (!need(1)) return false;
        const bool on = w[1] == "1" || w[1] == "on";
        run([this, on] {
            app_.layout_.leftHanded = on;
            app_.noteLayoutChanged();
        });
        break;
    }
    case StepVerb::Restart: {
        // restart [FILE]: as quitting and starting again, for the preferences (#117): what waits is saved, everything
        // goes back to the defaults, then ui.json is read as at the start. FILE (beside the script) replaces ui.json
        // first: a start with an older version's settings.
        std::string from;
        if (w.size() > 1) {
            const auto file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) /
                              std::filesystem::path(std::u8string(w[1].begin(), w[1].end()));
            const auto u8 = file.lexically_normal().u8string();
            from.assign(u8.begin(), u8.end());
        }
        run([this, from] {
            app_.restartPrefsForTest(from);
            app_.tierCardFromDisk();
        });
        break;
    }
    case StepVerb::RestartBrushes: // restart_brushes: the brush settings file read again, as at a start (the session's values are gone)
        run([this] { app_.restartBrushSettingsForTest(); });
        break;
    case StepVerb::RecoveryFolder: { // recovery_folder DIR: DIR is the settings folder, checked for a crash's autosave as at a start
        if (!need(1)) return false;
        run([this, dir = w[1] + "/"] {
            app_.prefDir_ = dir;
            setProjectAutosaveFolder(dir);
            app_.findRecovery();
        });
        wait(0.6f);
        break;
    }
    case StepVerb::GeneratorStub: {
        if (!need(1)) return false;
        std::vector<std::string> shapes(w.begin() + 1, w.end());
        for (const std::string& shape : shapes)
            if (shape != "off" && shape != "sphere" && shape != "cube" && shape != "torus" && shape != "capsule" &&
                shape != "cone" && shape != "fail" && shape != "textoff" && shape != "nomodel") {
                error = "unknown generator_stub shape '" + shape + "'";
                return false;
            }
        run([shapes] {
            if (shapes.front() == "off") return ai::setGeneratorStubForTests({});
            ai::setGeneratorStubForTests([shapes](int candidate, const std::string& stem) {
                const std::string& shape = shapes[size_t(candidate) % shapes.size()];
                ai::GeneratorResult r;
                if (shape == "textoff" || shape == "nomodel") { // the real wording of a Space refusing / returning nothing
                    r.error = shape == "textoff" ? "Hunyuan3D 2 mini Turbo (Tencent) - free, fast: " +
                                                       ai::friendlyGradioError("'Text to 3D is disable. Please enable it by `python gradio_app.py --enable_t23d`.'")
                                                 : "Hunyuan3D 2 (Tencent) - free finished without a model: try again or another provider";
                    return r;
                }
                if (shape == "fail") {
                    r.error = "The stub service said no";
                    return r;
                }
                const Mesh m = shape == "cube"    ? makeCube(24, 1.6f)
                               : shape == "torus"   ? makeTorus(48, 2.0f)
                               : shape == "capsule" ? makeCapsule(32, 2.0f)
                               : shape == "cone"    ? makeCone(48, 2.0f)
                                                    : makeIcosphere(4, 1.0f);
                r.outputPath = stem + ".obj";
                r.ok = saveObj(r.outputPath, m, r.error);
                return r;
            });
        });
        break;
    }
    case StepVerb::Env: {
        if (!need(2)) return false;
        std::string value = restOf(lineText_, 2);
        for (size_t at = value.find("$SCRIPT_DIR"); at != std::string::npos; at = value.find("$SCRIPT_DIR", at))
            value.replace(at, 11, scriptDir_);
        for (size_t at = value.find("${"); at != std::string::npos; at = value.find("${", at)) {
            const size_t end = value.find('}', at);
            if (end == std::string::npos) break;
            const char* other = std::getenv(value.substr(at + 2, end - at - 2).c_str());
            const std::string inserted = other ? other : "";
            value.replace(at, end - at + 1, inserted);
            at += inserted.size(); // never re-scan what was just inserted
        }
        // setenv can move the whole environment, and a background thread in getenv at that moment crashes (CI, 12-24:
        // a thumbnail thread). So the step waits until no background work runs; the main thread then starts none
        // before the variable is set. Thumbnail threads are joined within the step: they are busy in most scripts'
        // first frames, and waiting frames for them there changes what later steps see (ui_coarse_lod_groups).
        steps_.push_back([this, line, name = w[1], text = value](float t) {
            if (name == "SF_MOVE_LAY_MS") app_.layGo(); // (else this would wait for a stroke that waits for this)
            if (name == "SF_PICTURE_HOLD") app_.pictureHold_ = 0; // (the same)
            // (the stroke solver is not in backgroundBusy; other shared-pool work runs only inside a caller we wait for)
            if (app_.backgroundBusy(false) || app_.solverBusy()) {
                SDL_Delay(10); // real work runs in real time
                if (t <= 120.0f) return false;
                fail(line, "env " + name + ": not set, background work is still running after 120 s");
                return true;
            }
            for (const Uint64 from = SDL_GetTicks(); app_.thumbs_.runningThreads() > 0; SDL_Delay(2))
                if (SDL_GetTicks() - from > 120000) {
                    fail(line, "env " + name + ": not set, a thumbnail thread is still running after 120 s");
                    return true;
                }
            const std::string value = expandLibrary(text);
#if defined(_WIN32)
            _putenv_s(name.c_str(), value.c_str());
#else
            setenv(name.c_str(), value.c_str(), 1);
#endif
            return true;
        });
        break;
    }
    case StepVerb::Run: {
        if (!need(1)) return false;
        std::vector<ScriptStatement> statements;
        std::string text = restOf(lineText_, 1);
        for (size_t at = text.find("$SCRIPT_DIR"); at != std::string::npos; at = text.find("$SCRIPT_DIR", at)) {
            text.replace(at, 11, scriptDir_);
            at += scriptDir_.size();
        }
        if (!parseScript(text, statements, error)) return false;
        // (SF_TAKE_TESTS, a test's take: files too; only the app's own loop paints on the picture, and they compare exports)
        if (take_ && !std::getenv("SF_TAKE_TESTS")) { // a take: only commands that set up the scene (no files, no jobs that aren't the take's own)
            static const std::set<std::string> setup = {
                "new_sphere", "new_plane", "new_head", "new_bench_sphere", "new_starter_mesh", "ui_look", "subdivide",
                "subdiv_divide", "subdiv_level", "dyntopo", "set_color", "set_material", "set_shading", "viewport_shading",
                "mask_clear", "mask_rect", "part_select", "part_visibility", "transform", "layer_set_weight", "undo", "redo", "ui_2027"};
            static const std::set<std::string> checks = {"saved_view", "silhouette", "still_render"}; // (SF_TAKE_CHECKS)
            for (const auto& st : statements)
                if (!setup.count(st.command) && !(takeChecks() && checks.count(st.command))) {
                    error = "'run " + st.command + "' can't be used in a benchmark take (only the scene's set-up commands)";
                    return false;
                }
        }
        // A command that works on a worker (uv_auto: App::commandRunning) holds the script, frames still drawing,
        // until its result is in, like the console and an AI tool wait for it.
        auto next = std::make_shared<size_t>(0);
        steps_.push_back([this, line, statements, next](float t) {
            if (*next > 0 && app_.commandRunning()) {
                SDL_Delay(5); // real work runs in real time
                if (t > 600.0f) fail(line, statements[*next - 1].command + " still running after 600 s");
                return t > 600.0f;
            }
            if (CommandResult r; *next > 0 && app_.takeCommandResult(r) && !r.ok) {
                fail(line, statements[*next - 1].command + " failed: " + r.message);
                return true;
            }
            while (*next < statements.size()) {
                const ScriptStatement& st = statements[(*next)++];
                Args args = st.args; // $LIBRARY: the test's own library folder (known once the app runs)
                for (auto& [key, value] : args)
                    if (auto* sv = std::get_if<std::string>(&value)) *sv = expandLibrary(*sv);
                app_.runCommand(st.command, args);
                if (!app_.lastCommandOk_) {
                    fail(line, st.command + " failed: " + app_.status_);
                    return true;
                }
                if (app_.commandRunning()) return false;
            }
            return true;
        });
        break;
    }
    case StepVerb::PythonStartup: { // python_startup [append TEXT]: TEXT is added to each script after its check
        const std::string append = w.size() > 2 && w[1] == "append" ? restOf(lineText_, 2) + "\n" : std::string();
        run([this, append] {
            PythonScripting& py = app_.python();
            if (!append.empty())
                py.afterStartupCheck = [append](const std::string& path) {
                    const std::filesystem::path p(std::u8string(path.begin(), path.end()));
                    std::ofstream(p, std::ios::binary | std::ios::app) << append;
                };
            py.runStartupScripts(true);
            py.afterStartupCheck = nullptr;
        });
        break;
    }
    case StepVerb::RunFails: { // run_fails COMMAND ARGS...: the command must be refused ($SCRIPT_DIR as for run)
        if (!need(1)) return false;
        std::vector<ScriptStatement> statements;
        std::string text = restOf(lineText_, 1);
        for (size_t at = text.find("$SCRIPT_DIR"); at != std::string::npos; at = text.find("$SCRIPT_DIR", at)) {
            text.replace(at, 11, scriptDir_);
            at += scriptDir_.size();
        }
        if (!parseScript(text, statements, error)) return false;
        run([this, line, statements] {
            for (const auto& st : statements) {
                app_.runCommand(st.command, st.args);
                if (app_.lastCommandOk_) {
                    fail(line, st.command + " was expected to fail: " + app_.status_);
                    return;
                }
            }
        });
        break;
    }
    case StepVerb::FirstRunLanguage: {
        // The first start's language decision (App::offerFirstRunLanguage) for an OS language tag: `os=es-MX`.
        // UI tests never detect by themselves.
        std::string os;
        for (size_t i = 1; i < w.size(); ++i) {
            if (w[i].rfind("os=", 0) == 0) os = w[i].substr(3);
            else {
                error = "first_run_language: unknown option '" + w[i] + "'";
                return false;
            }
        }
        run([this, os] { app_.offerFirstRunLanguage(os); });
        break;
    }
    case StepVerb::SupportCard: {
        // The launch decision for the full membership card (Support.h), as a start would make it: `first_run` and
        // `test_mode` (how every UI test, render and CI run starts: never shown).
        bool firstRun = false, testMode = false;
        for (size_t i = 1; i < w.size(); ++i) {
            if (w[i] == "first_run") firstRun = true;
            else if (w[i] == "test_mode") testMode = true;
            else {
                error = "support_card: unknown option '" + w[i] + "'";
                return false;
            }
        }
        run([this, firstRun, testMode] {
            app_.launchAppealOff_ = true; // (the card the launch appeal replaces)
            app_.launchSupportCard(firstRun, app_.memberClock(), testMode);
            app_.tickSupportCardQueue(); // (a start's next frame: it opens now unless a first-run box is up)
        });
        break;
    }
    case StepVerb::LaunchAppeal: {
        bool start = false, supporter = false, crash = false, newLaunch = false, testMode = false;
        int starts = -1;
        double days = -1.0;
        for (size_t i = 1; i < w.size(); ++i) {
            if (w[i] == "start") start = true;
            else if (w[i] == "supporter") supporter = true;
            else if (w[i] == "crash_recent") crash = true;
            else if (w[i] == "new_launch") newLaunch = true;
            else if (w[i] == "test_mode") testMode = true;
            else if (w[i].rfind("starts=", 0) == 0) starts = std::atoi(w[i].c_str() + 7);
            else if (w[i].rfind("days=", 0) == 0) days = std::atof(w[i].c_str() + 5);
            else {
                error = "launch_appeal: unknown option '" + w[i] + "'";
                return false;
            }
        }
        run([this, start, supporter, crash, newLaunch, testMode, starts, days] {
            if (days >= 0.0) app_.memberClockOffset_ = int64_t(days * 86400.0);
            app_.launchAppealOff_ = false;
            app_.launchAppealTestMode_ = !testMode;
            if (starts >= 0) app_.supportCardPrefs_.starts = starts;
            if (supporter) app_.supportCardPrefs_.supporter = true;
            app_.launchAppealCrashRecent_ = crash;
            if (newLaunch) app_.launchAppealShown_ = app_.launchAppealQueued_ = app_.launchAppealOpen_ = false;
            if (start) app_.queueLaunchAppeal();
        });
        break;
    }
    case StepVerb::MemberCard: {
        // A good moment for the small membership card (Support.h): sculpted | render | updated | challenge |
        // milestone | none, with `days=N` (the clock N days on from the test's start), `sculpt_seconds=S` (this
        // session's stroke time so far: the next frame decides the sculpting moment), and the milestones' counts
        // `starts=N`, `sculpt_hours=H`, `saves=N` (`milestone` checks them now). UI tests otherwise never show it.
        if (!need(1)) return false;
        static const std::pair<const char*, MemberMoment> kMoments[] = {
            {"sculpted", MemberMoment::Sculpted}, {"render", MemberMoment::SavedRender},
            {"updated", MemberMoment::Updated}, {"challenge", MemberMoment::Challenge}, {"none", MemberMoment::None},
            {"milestone", MemberMoment::None}, {"appeal", MemberMoment::None}, {"restart", MemberMoment::None},
            {"update_appeal", MemberMoment::None}};
        MemberMoment moment = MemberMoment::None;
        bool known = false;
        for (const auto& [n, m] : kMoments)
            if (w[1] == n) moment = m, known = true;
        if (!known) {
            error = "member_card: unknown moment '" + w[1] + "'";
            return false;
        }
        const bool milestone = w[1] == "milestone", appeal = w[1] == "appeal", restart = w[1] == "restart", updateAppeal = w[1] == "update_appeal"; // (appeal: the startup check, at `starts=N`; restart: the next start)
        double days = -1.0, sculpt = -1.0, hours = -1.0;
        int starts = -1, saves = -1;
        for (size_t i = 2; i < w.size(); ++i) {
            if (w[i].rfind("days=", 0) == 0) days = std::atof(w[i].c_str() + 5);
            else if (w[i].rfind("sculpt_seconds=", 0) == 0) sculpt = std::atof(w[i].c_str() + 15);
            else if (w[i].rfind("sculpt_hours=", 0) == 0) hours = std::atof(w[i].c_str() + 13);
            else if (w[i].rfind("starts=", 0) == 0) starts = std::atoi(w[i].c_str() + 7);
            else if (w[i].rfind("saves=", 0) == 0) saves = std::atoi(w[i].c_str() + 6);
            else {
                error = "member_card: unknown option '" + w[i] + "'";
                return false;
            }
        }
        run([this, moment, days, sculpt, milestone, appeal, restart, updateAppeal, hours, starts, saves] {
            app_.memberCardTestMode_ = true;
            app_.launchAppealOff_ = true; // (the cards the launch appeal replaces)
            if (days >= 0.0) app_.memberClockOffset_ = int64_t(days * 86400.0);
            if (sculpt >= 0.0) app_.sessionSculptSeconds_ = sculpt;
            if (hours >= 0.0) app_.supportCardPrefs_.sculptSeconds = hours * 3600.0;
            if (starts >= 0) app_.supportCardPrefs_.starts = starts;
            if (saves >= 0) app_.supportCardPrefs_.saves = saves;
            if (moment == MemberMoment::Challenge) app_.challengeTitle_ = "Creatures";
            if (restart) { // the next start: the appeal card is gone (its version is recorded), the update moment and the appeal check run again
                app_.appealOpen_ = app_.appealPending_ = false;
                app_.memberCard_ = MemberMoment::None;
                app_.updatedThisStart_ = false;
                app_.startupUpdateMoment();
                app_.launchAppeal();
            } else if (updateAppeal) { // a start after an update with the appeal due: the update moment, then the appeal (as at startup)
                app_.memberMoment(MemberMoment::Updated);
                app_.launchAppeal();
            } else if (appeal) app_.launchAppeal();
            else if (milestone) app_.memberMilestoneCheck();
            else app_.memberMoment(moment);
        });
        break;
    }
    case StepVerb::MemberSignIn: {
        // Ends the GitHub sign-in that is running (UI tests never reach GitHub): `ok` (the account can read the
        // member repository), `fail`/`noaccess` (signed in, not on the member list), `pending` (an invitation waits),
        // `declined` or `expired`.
        if (!need(1)) return false;
        member::SignInResult result;
        if (w[1] == "ok") result = member::SignInResult::Member;
        else if (w[1] == "fail" || w[1] == "noaccess") result = member::SignInResult::NoAccess;
        else if (w[1] == "pending") result = member::SignInResult::InvitePending;
        else if (w[1] == "declined") result = member::SignInResult::Declined;
        else if (w[1] == "expired") result = member::SignInResult::Expired;
        else {
            error = "member_sign_in: ok, noaccess, pending, declined or expired";
            return false;
        }
        run([this, line, result] {
            if (!app_.memberSignIn_) {
                fail(line, "member_sign_in: no sign-in is running");
                return;
            }
            app_.finishMemberSignInForTest(result);
        });
        break;
    }
    case StepVerb::MemberKey: {
        if (!need(1)) return false;
        std::vector<uint8_t> key;
        std::string stored;
        bool setStored = false, restart = false;
        for (size_t i = 1; i < w.size(); ++i) {
            if (w[i].rfind("test_key=", 0) == 0) {
                key.resize(32);
                if (!update::parseHexKey(w[i].substr(9), key.data())) {
                    error = "member_key: test_key needs 64 hex digits";
                    return false;
                }
            } else if (w[i].rfind("stored=", 0) == 0) {
                stored = w[i].substr(7), setStored = true;
            } else if (w[i] == "restart") {
                restart = true;
            } else {
                error = "member_key: unknown option '" + w[i] + "'";
                return false;
            }
        }
        run([this, key, stored, setStored, restart] {
            if (!key.empty()) app_.memberKeyTestPublic_ = key;
            if (setStored) app_.supportCardPrefs_.memberKey = stored;
            if (restart || setStored)
                restoreMemberKey(app_.supportCardPrefs_, app_.supportCardPrefs_.memberKey,
                                 memberkey::dayFromUnix(app_.memberClock()), app_.memberKeyPublic());
        });
        break;
    }
    case StepVerb::Wait: {
        if (!need(1)) return false;
        wait(num(1, 0));
        break;
    }
    case StepVerb::MyPanelFill: { // mypanel_fill N: the first N actions that have a shortcut become My Panel buttons (a panel taller than its window)
        if (!need(1)) return false;
        const int count = int(num(1, 0));
        run([this, count] {
            int added = 0;
            for (const auto& a : app_.actions_.all()) {
                if (added >= count) break;
                if (a.shortcut.empty() || a.label.empty()) continue;
                if (app_.myPanelAdd("action:" + a.id, -1)) ++added;
            }
        });
        break;
    }
    case StepVerb::MyPanelResize:
    case StepVerb::ResizeWindow: { // mypanel_resize DX DY [SECONDS] [keep]: drag the key window's bottom-right corner (its resize grip) by DX, DY window px
        // resize_window "###float.mypanel" DX DY [SECONDS] [keep]: the same for any window by its ImGui name
        const bool named = w[0] == "resize_window";
        const size_t o = named ? 1 : 0;
        if (!need(2 + o)) return false;
        const std::string winName = named ? w[1] : "###mypanel.floating";
        const float dx = num(1 + o, 0), dy = num(2 + o, 0), secs = w.size() > 3 + o && w[3 + o] != "keep" ? num(3 + o, 0.4f) : 0.4f;
        const bool keep = w.back() == "keep"; // the button stays down (then `release`)
        auto from = std::make_shared<ImVec2>();
        steps_.push_back([this, line, from, winName](float t) {
            const ImGuiWindow* win = ImGui::FindWindowByName(winName.c_str());
            if (!win || !(win->Active || win->WasActive)) {
                if (t > 2.0f) {
                    std::string known;
                    for (const ImGuiWindow* o : ImGui::GetCurrentContext()->Windows)
                        if (!o->ParentWindow && (o->Active || o->WasActive)) known += std::string(known.empty() ? "" : ", ") + o->Name;
                    fail(line, "no window " + winName + " (open: " + known + ")");
                }
                return t > 2.0f;
            }
            *from = ImVec2(win->Pos.x + win->Size.x - 4.0f, win->Pos.y + win->Size.y - 4.0f);
            mouseMotion(from->x, from->y);
            return true;
        });
        steps_.push_back([this, from, dx, dy, keep, secs](float t) {
            if (t == 0.0f) return false; // a frame of hover first
            if (pressLate(t, secs)) return false;
            if (!buttonDown_ && t < secs) mouseButton(true, SDL_BUTTON_LEFT), sampleLayout(true); // (layout_pingpong counts the drag's frames)
            else sampleLayout(false);
            const float u = std::min(t / secs, 1.0f);
            mouseMotion(from->x + dx * u, from->y + dy * u);
            if (t >= secs) {
                if (!keep) mouseButton(false, SDL_BUTTON_LEFT);
                return true;
            }
            return false;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::WatchLayout: { // watch_layout S: for S seconds (frame time) count the frames where My Panel's rects differ from the frame before
        // (layout_flips) and how many different layouts it showed (layout_variants): a panel that settles has 0 flips and 1 variant.
        if (!need(1)) return false;
        const float seconds = num(1, 1.0f);
        steps_.push_back([this, seconds](float t) {
            sampleLayout(t == 0.0f);
            return t >= seconds;
        });
        break;
    }
    case StepVerb::MoveSetHold: { // move_set_hold on|off: a Move's set (Visible surface only) isn't there while on, however quick the thread. (No `env`: that waits for the thread.)
        if (!need(1)) return false;
        run([this, on = w[1] == "on"] { app_.moveSetHold_ = on; });
        break;
    }
    case StepVerb::WaitReal: { // wait_real S: S seconds of the clock (the app's timers run on it; "wait" is frame time)
        if (!need(1)) return false;
        const Uint64 ns = Uint64(num(1, 0) * 1e9f);
        auto from = std::make_shared<Uint64>(0);
        steps_.push_back([from, ns](float t) {
            if (t == 0.0f) *from = SDL_GetTicksNS();
            SDL_Delay(5);
            return SDL_GetTicksNS() - *from >= ns;
        });
        break;
    }
    case StepVerb::HoldBusy: { // hold_busy NAME: that entry of App::backgroundBusy says busy from here on
        if (!need(1)) return false;
        steps_.push_back([this, line, name = restOf(lineText_, 1)](float) {
            static std::string held; // (App keeps the pointer)
            held = name;
            app_.busyHeld_ = held.c_str();
            std::vector<const char*> names;
            app_.backgroundBusy(true, &names);
            if (std::none_of(names.begin(), names.end(), [&](const char* n) { return held == n; }))
                fail(line, "hold_busy: no background job is called \"" + name + "\"");
            return true;
        });
        break;
    }
    case StepVerb::WaitIdle: {
        const float timeout = num(1, 120.0f);
        // Idle for several frames in a row: work is often only requested by the frame after an input (a
        // double-clicked Library folder is listed when the strip next draws), and a single idle frame in
        // between let the test run on before it started (ui_Library failed that way under a loaded ctest -j).
        auto idleFrames = std::make_shared<int>(0);
        auto from = std::make_shared<std::pair<int, Uint64>>(); // frames and real time of this wait: t is the script's clock, 1/60 s a frame
        steps_.push_back([this, line, timeout, idleFrames, from](float t) {
            if (t == 0.0f) *from = {0, SDL_GetTicksNS()};
            ++from->first;
            const bool idle = !app_.backgroundBusy(); // (the same list keeps the app's loop drawing, #14)
            *idleFrames = idle ? *idleFrames + 1 : 0;
            if (*idleFrames >= 4) return true;
            if (idle) return false;
            SDL_Delay(10); // real work runs in real time
            if (t > timeout) {
                char real[64];
                std::snprintf(real, sizeof real, " (%d frames, %.1f s by the clock): ", from->first, double(SDL_GetTicksNS() - from->second) * 1e-9);
                noteBusy(); // (as it is now, not as the frame began)
                fail(line, "still busy after " + number(timeout) + " s" + real + busyText());
            }
            return t > timeout;
        });
        wait(0.2f); // let the app pick up the results
        break;
    }
    case StepVerb::WaitFor: {
        if (!need(1)) return false;
        const std::string label = w[1];
        const float timeout = num(2, 10.0f);
        steps_.push_back([this, line, label, timeout](float t) {
            ImVec2 at;
            if (findItem(label, at)) return true;
            SDL_Delay(10);
            if (t > timeout) fail(line, "\"" + label + "\" did not appear within " + number(timeout) + " s");
            return t > timeout;
        });
        break;
    }
    case StepVerb::WaitFile: { // wait_file NAME [S]: real time until NAME (beside the script) exists, e.g. a test's server signals it
        if (!need(1)) return false;
        const std::string name = w[1];
        const auto file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) /
                          std::filesystem::path(std::u8string(name.begin(), name.end()));
        const float timeout = num(2, 10.0f);
        steps_.push_back([this, line, name, file, timeout](float t) {
            std::error_code ec;
            if (std::filesystem::exists(file, ec)) return true;
            SDL_Delay(5);
            if (t > timeout) fail(line, name + " did not appear beside the script within " + number(timeout) + " s");
            return t > timeout;
        });
        break;
    }
    case StepVerb::Expect: {
        if (!need(1)) return false;
        const std::string label = w[1];
        const bool want = verb == "expect";
        // Expectations look at the frame drawn after the previous step settled.
        steps_.push_back([this, line, label, want](float t) {
            if (t == 0.0f) return false;
            ImVec2 at;
            if (findItem(label, at) != want)
                fail(line, want ? "expected UI item \"" + label + "\"" : "UI item \"" + label + "\" should not be shown");
            return true;
        });
        break;
    }
    case StepVerb::ExpectClear: { // expect_clear POPUP_ITEM ANCHOR_ITEM: the popup's box doesn't cover the anchor
        if (!need(2)) return false;
        const std::string popup = w[1], anchor = w[2];
        steps_.push_back([this, line, popup, anchor](float t) {
            if (t == 0.0f) return false;
            ImVec2 c;
            ImVec4 a, p;
            if (!findItem(anchor, c, nullptr, nullptr, &a)) fail(line, "no UI item \"" + anchor + "\"");
            else if (!findItem(popup, c, nullptr, nullptr, &p)) fail(line, "no UI item \"" + popup + "\"");
            else if (p.x < a.z && a.x < p.z && p.y < a.w && a.y < p.w)
                fail(line, "\"" + popup + "\" covers \"" + anchor + "\"");
            return true;
        });
        break;
    }
    case StepVerb::ExpectText: {
        if (!need(1)) return false;
        const std::string text = withVersion(restOf(lineText_, 1), App::appShownVersion().text());
        const bool want = verb == "expect_text";
        steps_.push_back([this, line, text, want](float t) {
            if (t == 0.0f) return false;
            if ((frameText_.find(text) != std::string::npos) != want)
                fail(line, want ? "no text \"" + text + "\" on screen" : "text \"" + text + "\" is on screen");
            return true;
        });
        break;
    }
    case StepVerb::RememberItems: {
        // remember_items NAME SCOPE: the items a person can reach in the panel SCOPE ("Alpha") now, kept as NAME.
        // expect_same_items NAME SCOPE: the panel shows exactly those (the same section in another layout).
        if (!need(2)) return false;
        const std::string name = w[1], scope = w[2];
        const bool keep = verb == "remember_items";
        steps_.push_back([this, line, name, scope, keep](float t) {
            if (t == 0.0f) return false; // the frame drawn after the previous step
            const std::vector<std::string> now = Demo::scopeItems(scope);
            if (keep) {
                if (now.empty()) fail(line, "no items drawn in \"" + scope + "\" to remember");
                rememberedItems_[name] = now;
                SDL_Log("remember_items %s = %zu items in %s", name.c_str(), now.size(), scope.c_str());
                return true;
            }
            const auto it = rememberedItems_.find(name);
            if (it == rememberedItems_.end()) {
                fail(line, "remember_items " + name + " came first?");
                return true;
            }
            std::string missing, extra;
            for (const std::string& s : it->second)
                if (!std::binary_search(now.begin(), now.end(), s)) missing += (missing.empty() ? "" : ", ") + s;
            for (const std::string& s : now)
                if (!std::binary_search(it->second.begin(), it->second.end(), s)) extra += (extra.empty() ? "" : ", ") + s;
            if (!missing.empty() || !extra.empty())
                fail(line, "\"" + scope + "\" differs from " + name + (missing.empty() ? "" : "; missing here: " + missing) +
                               (extra.empty() ? "" : "; only here: " + extra));
            return true;
        });
        break;
    }
    case StepVerb::ExpectTitle: { // the OS window title contains the text ({version}: the version as shown)
        if (!need(1)) return false;
        const std::string text = withVersion(restOf(lineText_, 1), App::appShownVersion().text());
        steps_.push_back([this, line, text](float t) {
            if (t == 0.0f) return false; // the title is set while the frame after the previous step draws
            const char* title = SDL_GetWindowTitle(app_.window_);
            const std::string have = title ? title : "";
            if (have.find(text) == std::string::npos) fail(line, "window title is \"" + have + "\", expected \"" + text + "\"");
            return true;
        });
        break;
    }
    case StepVerb::ExpectStatus: {
        if (!need(1)) return false;
        const std::string text = restOf(lineText_, 1);
        // Polls: some statuses come from a worker (Generate 3D's refusals), which a slow runner reports late.
        steps_.push_back([this, line, text](float t) {
            if (app_.status_.find(text) != std::string::npos) return true;
            SDL_Delay(10);
            if (t > 5.0f) fail(line, "status is \"" + app_.status_ + "\", expected it to contain \"" + text + "\"");
            return t > 5.0f;
        });
        break;
    }
    case StepVerb::ExpectHelp: {
        if (!need(1)) return false;
        const std::string text = restOf(lineText_, 1);
        steps_.push_back([this, line, text](float t) {
            if (t == 0.0f) return false; // the frame drawn after the previous step
            const std::string& shown = ui::HelpShown();
            if (shown.empty()) fail(line, "no Ctrl-help box is shown (hold ctrl, then hover an item)");
            else if (shown.find(text) == std::string::npos)
                fail(line, "the Ctrl-help box says \"" + shown.substr(0, 120) + "\", expected \"" + text + "\"");
            return true;
        });
        break;
    }
    case StepVerb::ExpectTooltip: {
        if (!need(1)) return false;
        const std::string text = restOf(lineText_, 1);
        steps_.push_back([this, line, text](float t) {
            if (t == 0.0f) return false; // the frame drawn after the previous step
            const std::string& shown = ui::TooltipShown();
            if (text == "none") {
                if (shown.empty()) return true;
            } else if (shown.find(text) != std::string::npos) {
                return true;
            }
            if (t > 5.0f) // (the hover delay is frame time too: the tooltip may take a few frames)
                fail(line, "the tooltip says \"" + shown.substr(0, 120) + "\", expected \"" + text + "\"" + pointerWhere());
            return t > 5.0f;
        });
        break;
    }
    case StepVerb::Clipboard: {
        if (!need(1)) return false;
        const std::string text = restOf(lineText_, 1);
        run([this, line, text] {
            if (!SDL_SetClipboardText(text.c_str())) fail(line, std::string("can't set the clipboard: ") + SDL_GetError());
        });
        break;
    }
    case StepVerb::ExpectClipboard: {
        if (!need(1)) return false;
        const std::string text = restOf(lineText_, 1);
        run([this, line, text] {
            char* clip = SDL_GetClipboardText();
            const std::string have = clip ? clip : "";
            SDL_free(clip);
            if (have.find(text) == std::string::npos)
                fail(line, "clipboard is \"" + have.substr(0, 80) + "\", expected it to contain \"" + text + "\"");
        });
        break;
    }
    case StepVerb::ExpectValue: {
        if (!need(3)) return false;
        bool known = false;
        query(w[1], known);
        if (!known && !rememberedNames_.count(w[1])) {
            error = "unknown value '" + w[1] + "'";
            return false;
        }
        const std::string name = w[1], op = w[2], wantText = w[3];
        run([this, line, name, op, wantText] {
            bool found = true;
            const double want = rememberedNumber(line, wantText, &found);
            if (!found) return;
            bool k = false;
            const double v = query(name, k);
            if (compare(v, op, want)) return;
            std::string why; // (what a retry keeps of a red is this one line; nothing here draws)
            if (name == "micro_live_frames") {
                const LiveWait w = app_.renderer_.microLiveWait();
                why = "; " + number(double(w.points)) + " points waited, " + number(double(w.share)) + " a frame at least, a point " + number(w.nsPerPoint()) +
                      " ns (dearest frame " + number(w.dearestNs) + "), computing " + number(w.shadeMs) + " of " + number(w.ms) + " ms, stroke programs " +
                      (app_.renderer_.strokeProgramsWantFrame() ? "still to be made" : "all made");
            }
            fail(line, name + " is " + number(v) + ", expected " + op + " " + number(want) + " (" + wantText + ")" + why);
        });
        break;
    }
    case StepVerb::WaitValue: { // wait (in real time) until a value holds, e.g. a background job's progress
        if (!need(3)) return false;
        bool known = false;
        query(w[1], known);
        if (!known) {
            error = "unknown value '" + w[1] + "'";
            return false;
        }
        const std::string name = w[1], op = w[2];
        const std::string text = w[3]; // (a number, or $NAME: known only once the script is there)
        const float timeout = num(4, 30.0f);
        steps_.push_back([this, line, name, op, text, timeout](float t) {
            bool found = true;
            const double want = rememberedNumber(line, text, &found);
            if (!found) return true;
            bool k = false;
            const double v = query(name, k);
            if (compare(v, op, want)) return true;
            SDL_Delay(10);
            if (t > timeout) fail(line, name + " is " + number(v) + ", still not " + op + " " + number(want) + " after " + number(timeout) + " s");
            return t > timeout;
        });
        break;
    }
    case StepVerb::ExpectGuide: {
        if (!need(1)) return false;
        const std::string file = w[1];
        steps_.push_back([this, line, file](float t) {
            if (t == 0.0f) return false;
            if (app_.guide_.currentFile() != file)
                fail(line, "the User Guide shows " + app_.guide_.currentFile() + ", expected " + file);
            return true;
        });
        break;
    }
    case StepVerb::DumpShortcuts: {
        if (!need(1)) return false;
        const std::string name = w[1];
        run([this, line, name] {
            std::ofstream f(std::filesystem::path(std::u8string(shotDir_.begin(), shotDir_.end())) / name, std::ios::binary);
            f << shortcutsMarkdown();
            if (!f) fail(line, "can't write " + name + " in " + shotDir_);
        });
        break;
    }
    case StepVerb::SweepIds: {
        // Every palette (its drop-down, all sections open), then the floating panels, a few frames each. Demo::reportIdConflicts
        // (every frame of every script) does the failing; this only draws what a script would not open one by one.
        struct Sweep {
            size_t at = 0;
            int frames = -1;
            std::vector<std::string> palettes;
        };
        auto st = std::make_shared<Sweep>();
        steps_.push_back([this, line, st](float) {
            const std::vector<std::pair<const char*, bool*>> panels = {
                {"Help", &app_.showHelp_},          {"About", &app_.showAbout_},        {"Brush Lab", &app_.showBrushLab_},
                {"UV Editor", &app_.showUvEditor_}, {"Garments", &app_.showGarments_},  {"Brush gallery", &app_.showBrushGallery_},
                {"Generate 3D", &app_.showImageTo3D_}};
            if (st->palettes.empty()) {
                int count = 0;
                const PaletteDef* list = palettes(count);
                for (int i = 0; i < count; ++i)
                    if (std::string(list[i].id) != "mypanel") st->palettes.push_back(list[i].id);
                app_.pinAuditOpenAll_ = true;
            }
            const size_t total = st->palettes.size() + panels.size();
            if (st->at < total) {
                const bool isPalette = st->at < st->palettes.size();
                if (st->frames < 0) {
                    if (isPalette) {
                        app_.removePaletteFromTrays(st->palettes[st->at]); // (a palette in a tray is not drawn in its drop-down)
                        app_.dropdown_ = st->palettes[st->at];
                        app_.openDropdown_ = true;
                    } else {
                        *panels[st->at - st->palettes.size()].second = true;
                    }
                    st->frames = 0;
                    return false;
                }
                if (++st->frames < 4) return false;
                if (isPalette) {
                    if (app_.dropdown_ != st->palettes[st->at]) fail(line, "the drop-down of palette " + st->palettes[st->at] + " did not open");
                    app_.dropdown_.clear();
                } else {
                    *panels[st->at - st->palettes.size()].second = false;
                }
                st->at++;
                st->frames = -1;
                return false;
            }
            app_.pinAuditOpenAll_ = false;
            return true;
        });
        break;
    }
    case StepVerb::AuditPins: {
        if (!need(2)) return false;
        const std::string name = w[1], excluded = w[2];
        // One palette per few frames (its drop-down, every section open); what the last frame drew and nothing offered as an entry.
        auto st = std::make_shared<std::pair<size_t, int>>(0, -1);
        auto order = std::make_shared<std::vector<std::string>>();
        auto gaps = std::make_shared<std::set<std::string>>();
        steps_.push_back([this, line, name, excluded, st, order, gaps](float) {
            if (order->empty()) {
                int count = 0;
                const PaletteDef* list = palettes(count);
                for (int i = 0; i < count; ++i)
                    if (std::string(list[i].id) != "mypanel") order->push_back(list[i].id); // (My Panel draws the others' controls)
                ui::PinAuditBegin();
                app_.pinAuditOpenAll_ = true;
            }
            if (st->first < order->size()) {
                const std::string& id = (*order)[st->first];
                if (st->second < 0) {
                    app_.removePaletteFromTrays(id); // (a palette in a tray is not drawn in its drop-down)
                    app_.dropdown_ = id;
                    app_.openDropdown_ = true;
                    st->second = 0;
                    return false;
                }
                if (++st->second < 4) return false;
                std::set<std::string> here;
                for (const std::string& g : ui::PinAuditGaps()) here.insert(g);
                const bool shown = app_.dropdown_ == id;
                if (!shown) fail(line, "the drop-down of palette " + id + " did not open");
                gaps->insert(here.begin(), here.end());
                app_.dropdown_.clear();
                st->first++;
                st->second = -1;
                return false;
            }
            ui::PinAuditEnd();
            app_.pinAuditOpenAll_ = false;
            const std::filesystem::path dir(std::u8string(shotDir_.begin(), shotDir_.end()));
            std::filesystem::create_directories(dir);
            std::ofstream f(dir / name, std::ios::binary);
            for (const std::string& g : *gaps) f << g << "\n";
            f.close();
            std::filesystem::path file(std::u8string(excluded.begin(), excluded.end()));
            if (file.is_relative()) file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
            std::set<std::string> allowed;
            std::ifstream in(file, std::ios::binary);
            if (!in) fail(line, "can't read " + file.string());
            for (std::string row; std::getline(in, row);) {
                if (const size_t hash = row.find("  #"); hash != std::string::npos) row.resize(hash);
                while (!row.empty() && (row.back() == ' ' || row.back() == '\r')) row.pop_back();
                if (!row.empty() && row[0] != '#') allowed.insert(row);
            }
            // A row ending in * excludes every gap that starts with the rest (a list of installed brushes, a table's rows).
            auto covers = [](const std::string& rule, const std::string& gap) {
                return !rule.empty() && rule.back() == '*' ? gap.compare(0, rule.size() - 1, rule, 0, rule.size() - 1) == 0 : rule == gap;
            };
            std::string bad;
            for (const std::string& g : *gaps)
                if (std::none_of(allowed.begin(), allowed.end(), [&](const std::string& r) { return covers(r, g); }))
                    bad += "\n  not draggable: " + g;
            // (A listed control that is no gap any more is no failure: some are drawn only at some window sizes.)
            if (!bad.empty()) fail(line, "controls that can't go on a shelf or My Panel:" + bad);
            return true;
        });
        break;
    }
    case StepVerb::DumpUi: {
        if (!need(1)) return false;
        const std::string name = w[1], golden = w.size() > 2 ? w[2] : std::string();
        // One palette's drop-down per two frames, then the shelves and preferences as they are.
        auto st = std::make_shared<std::pair<size_t, int>>(0, 0);
        auto order = std::make_shared<std::vector<std::string>>();
        auto menus = std::make_shared<Json>(Json::object());
        steps_.push_back([this, line, name, golden, st, order, menus](float t) {
            if (order->empty()) {
                int count = 0;
                const PaletteDef* list = palettes(count);
                std::vector<std::string> first, rest, last;
                for (int i = 0; i < count; ++i) { // the bar's order (Shell.cpp drawPaletteBar)
                    const std::string id = list[i].id;
                    if (id == "mypanel" && app_.layout_.myPanel.empty()) continue;
                    if (app_.uiPrefs_.alphabeticalPalettes) rest.push_back(id);
                    else if (id == "file" || id == "edit") first.insert(first.begin() + (id == "file" ? 0 : first.size()), id); // File, then Edit
                    else if (id == "help") last.push_back(id);
                    else rest.push_back(id);
                }
                for (const auto* v : {&first, &rest, &last}) order->insert(order->end(), v->begin(), v->end());
                st->second = -1;
            }
            if (st->first < order->size()) {
                const std::string& id = (*order)[st->first];
                if (st->second < 0) { // open its drop-down
                    app_.dropdown_ = id;
                    app_.openDropdown_ = true;
                    st->second = 0;
                    return false;
                }
                if (++st->second < 3) return false;
                const PaletteDef* def = findPalette(id);
                // The menu-like palettes only (the brush, alpha and material lists change with every pack and brush): rows in drawing
                // order without the drop-down's own buttons; a count in a label ("Undo Level 2") is not pinned.
                if (id == "file" || id == "edit" || id == "preferences" || id == "script") {
                    Json rows = Json::array();
                    for (std::string item : Demo::scopeItemsInOrder(def->name)) {
                        if (item.empty() || item.rfind("##", 0) == 0 || item == "Integrations##preferences.integrations") continue; // (chrome; a platform's)
                        for (size_t at = item.find("Level "); at != std::string::npos; at = item.find("Level ", at + 1)) {
                            size_t end = at + 6;
                            while (end < item.size() && std::isdigit(static_cast<unsigned char>(item[end]))) ++end;
                            if (end > at + 6) item.replace(at + 6, end - at - 6, "N");
                        }
                        rows.push(Json(item));
                    }
                    menus->set(id, std::move(rows));
                }
                app_.dropdown_.clear();
                st->first++;
                st->second = -1;
                return false;
            }
            Json out = Json::object();
            out.set("layout", std::string(app_.sculptForgeLayout() ? "sculptforge" : "classic"));
            Json bar = Json::array();
            for (const std::string& id : *order) bar.push(Json(id));
            out.set("palette_bar", std::move(bar));
            out.set("menus", *menus);
            auto strings = [](const std::vector<std::string>& v) {
                Json a = Json::array();
                for (const std::string& s : v) a.push(Json(s));
                return a;
            };
            const UiLayout& l = app_.layout_;
            Json shelves = Json::object();
            shelves.set("top", strings(l.topShelf));
            shelves.set("left", strings(l.leftShelf));
            shelves.set("right", strings(l.rightShelf));
            shelves.set("bottom", strings(l.bottomShelf));
            shelves.set("left_width", double(std::round(app_.shell_.leftShelf.w / app_.uiScale_)));
            out.set("shelves", std::move(shelves));
            Json trays = Json::object();
            trays.set("left", strings(l.leftTray));
            trays.set("right", strings(l.rightTray));
            trays.set("left_open", l.leftTrayOpen);
            trays.set("right_open", l.rightTrayOpen);
            trays.set("open_subpalettes", strings(l.openSubpalettes));
            trays.set("collapsed", strings(app_.collapsedPalettes_));
            out.set("trays", std::move(trays));
            Json cells = Json::object();
            cells.set("colour_cell_min", double(std::floor(double(app_.colourCellMin_) + 0.5)));
            out.set("colour_cells", std::move(cells));
            out.set("preferences", toJson(app_.uiPrefs_));
            const std::string text = out.dump(true) + "\n";
            const std::filesystem::path dir(std::u8string(shotDir_.begin(), shotDir_.end()));
            std::filesystem::create_directories(dir);
            std::ofstream f(dir / name, std::ios::binary);
            f << text;
            f.close();
            if (!f) fail(line, "can't write " + name + " in " + shotDir_);
            if (golden.empty()) return true;
            std::filesystem::path file(std::u8string(golden.begin(), golden.end()));
            if (file.is_relative()) file = std::filesystem::path(std::u8string(scriptDir_.begin(), scriptDir_.end())) / file;
            if (const char* update = std::getenv("SF_UI_GOLDEN_UPDATE"); update && *update == '1') {
                std::filesystem::create_directories(file.parent_path());
                std::ofstream g(file, std::ios::binary);
                g << text;
                return true;
            }
            std::ifstream in(file, std::ios::binary);
            const std::string want((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (!in.is_open()) {
                fail(line, "no golden " + file.string() + " (SF_UI_GOLDEN_UPDATE=1 writes it)");
            } else if (want != text) {
                // The first differing line, so the report says what moved.
                std::istringstream a(want), b(text);
                std::string la, lb;
                int n = 0;
                while (true) {
                    const bool ga = bool(std::getline(a, la)), gb = bool(std::getline(b, lb));
                    ++n;
                    if (!ga && !gb) break;
                    if (!ga || !gb || la != lb) {
                        fail(line, "the interface differs from " + file.filename().string() + " at line " + std::to_string(n) + ": wanted `" +
                                       (ga ? la : "(end)") + "`, have `" + (gb ? lb : "(end)") + "` (a Classic default moved; if on purpose: SF_UI_GOLDEN_UPDATE=1, review the diff)");
                        break;
                    }
                }
            }
            return true;
        });
        break;
    }
    case StepVerb::Snapshot: {
        run([this] {
            latchedAtSnapshot_ = app_.latchedForTest(), brushAtSnapshot_ = app_.pressIsBrushForTest();
            basePositions_ = app_.doc_.mesh.positions;
            baseNormals_ = app_.doc_.mesh.normals;
            baseTexels_ = hasTexture(app_.doc_.mesh) ? app_.doc_.mesh.texture->pixels : std::vector<uint8_t>{};
            baseMicro_ = app_.doc_.mesh.micro ? app_.doc_.mesh.micro->disp.toVector() : std::vector<int16_t>{};
        });
        break;
    }
    case StepVerb::InteractiveStrokes: { // interactive_strokes on|off|picture: strokes run as in the window (queued dabs; the stroke thread on big meshes; picture: New Engine's too)
        if (!need(1)) return false;
        const bool on = w[1] != "off";
        const bool picture = w[1] == "picture";
        run([this, on, picture] { app_.interactiveStrokes_ = on, app_.testPicture_ = picture; });
        break;
    }
    case StepVerb::MarkView: { // mark_view [other]: remember the view as the GPU holds it now, for view_vs_mark (other: view_nearer_mark)
        const bool other = w.size() > 1 && w[1] == "other";
        run([this, other] {
            std::vector<uint8_t>& mark = other ? gViewMarkOther : gViewMark;
            if (!renderLiveView(app_, mark, app_.camera_, app_.renderSettings_, app_.renderer_)) mark.clear();
        });
        break;
    }
    case StepVerb::Print: { // print NAME: writes a value to the log (benchmarks: frame_ms, ...)
        if (!need(1)) return false;
        bool known = false;
        query(w[1], known);
        if (!known) {
            error = "unknown value '" + w[1] + "'";
            return false;
        }
        run([this, name = w[1]] {
            bool k = false;
            const double v = query(name, k);
            std::printf("%s = %g\n", name.c_str(), v);
            std::fflush(stdout);
        });
        break;
    }
    case StepVerb::RememberMax: { // remember_max NAME N: $NAME = the higher of N and what $NAME already holds
        if (!need(2)) return false;
        rememberedNames_.insert(w[1]);
        run([this, line, as = w[1], text = w[2]] {
            bool found = true;
            const double v = rememberedNumber(line, text, &found);
            if (!found) return;
            const auto had = remembered_.find(as);
            remembered_[as] = had != remembered_.end() ? std::max(had->second, v) : v;
            SDL_Log("remember %s = %s", as.c_str(), number(remembered_[as]).c_str());
        });
        break;
    }
    case StepVerb::RememberMin:
    case StepVerb::Remember: {
        if (!need(2)) return false;
        bool known = false;
        query(w[1], known);
        if (!known) {
            error = "unknown value '" + w[1] + "'";
            return false;
        }
        rememberedNames_.insert(w[2]);
        run([this, name = w[1], as = w[2], keepMin = verb == "remember_min"] {
            bool k = false;
            const double v = query(name, k);
            const auto had = remembered_.find(as);
            remembered_[as] = keepMin && had != remembered_.end() ? std::min(had->second, v) : v;
            SDL_Log("remember %s = %s", as.c_str(), number(remembered_[as]).c_str());
        });
        break;
    }
    case StepVerb::PenStroke: {
        if (!need(6)) return false;
        const float u0 = num(1, 0), v0 = num(2, 0), u1 = num(3, 0), v1 = num(4, 0), p0 = num(5, 1), p1 = num(6, 1);
        bool eraser = false, leave = false, tail = false;
        float seconds = 0.6f;
        for (size_t i = 7; i < w.size(); ++i) {
            if (w[i] == "eraser") eraser = true;
            else if (w[i] == "leave") leave = true;
            else if (w[i] == "tail") tail = true;
            else seconds = num(i, seconds);
        }
        auto ends = std::make_shared<std::pair<ImVec2, ImVec2>>();
        run([this, ends, u0, v0, u1, v1] { *ends = {onModel(u0, v0), onModel(u1, v1)}; });
        penStroke([ends](float u) {
            return ImVec2(ends->first.x + (ends->second.x - ends->first.x) * u, ends->first.y + (ends->second.y - ends->first.y) * u);
        }, p0, p1, eraser, leave, seconds, {}, tail);
        wait(0.1f);
        break;
    }
    case StepVerb::PenDragItem: {
        if (!need(5)) return false;
        const std::string label = w[1];
        const float dx = num(2, 0), dy = num(3, 0), p0 = num(4, 1), p1 = num(5, 1);
        float seconds = 0.6f;
        const std::function<void()> strayEvent = strayOption(6, seconds);
        auto centre = std::make_shared<ImVec2>();
        steps_.push_back([this, line, label, centre](float t) {
            if (findItem(label, *centre)) return true;
            if (t > 3.0f) fail(line, notFound(label));
            return t > 3.0f;
        });
        const bool lost = std::find(w.begin() + 6, w.end(), "lost") != w.end();
        penStroke([centre, dx, dy](float u) { return ImVec2(centre->x + dx * (u - 0.5f), centre->y + dy * (u - 0.5f)); }, p0, p1,
                  false, lost, seconds, strayEvent);
        if (lost) run([this] { // SDL dropped the touching pen (#95): its mouse events stop; it comes back as a new pen
            sdlPenMouse_ = false;
            ++testPen_;
        });
        wait(0.1f);
        break;
    }
    case StepVerb::ClickItemTwice: {
        if (!need(3)) return false;
        const std::string label = w[1];
        auto centre = std::make_shared<ImVec2>();
        steps_.push_back([this, line, label, centre](float t) {
            if (findItem(label, *centre)) return true;
            if (t > 3.0f) fail(line, notFound(label));
            return t > 3.0f;
        });
        const float dx = num(2, 0.0f), dy = num(3, 0.0f), slip = num(4, 0.0f), gap = num(5, 0.1f);
        run([this, centre, dx, dy] { mouseMotion(centre->x + dx, centre->y + dy); });
        wait(0.1f);
        run([this] {
            mouseButton(true, SDL_BUTTON_LEFT);
            mouseButton(false, SDL_BUTTON_LEFT);
        });
        wait(gap);
        run([this, centre, dx, dy, slip] {
            mouseMotion(centre->x + dx + slip, centre->y + dy);
            mouseButton(true, SDL_BUTTON_LEFT);
            mouseButton(false, SDL_BUTTON_LEFT);
        });
        wait(0.1f);
        break;
    }
    case StepVerb::PenTap: {
        // pen_tap LABEL [enter] [hold]: a quick tap on the item, down and up within one frame (a pen's tap is often shorter
        // than a frame at 240 samples a second); enter: the pen only now comes into range there, no hover before it.
        if (!need(1)) return false;
        const std::string label = w[1];
        const bool enter = std::find(w.begin() + 2, w.end(), "enter") != w.end();
        const bool hold = std::find(w.begin() + 2, w.end(), "hold") != w.end(); // (stays down: pen_press ... land lifts it)
        auto centre = std::make_shared<ImVec2>();
        steps_.push_back([this, line, label, centre](float t) {
            if (findItem(label, *centre)) return true;
            if (t > 3.0f) fail(line, notFound(label));
            return t > 3.0f;
        });
        run([this, centre, enter, hold] {
            if (enter && penIn_) penProximity(false);
            if (!penIn_) penProximity(true);
            penMove(centre->x, centre->y);
            penTouch(true, false);
            penPressure(0.3f);
            if (hold) return;
            penTouch(false, false);
            penPressure(0.0f);
        });
        wait(0.1f);
        break;
    }
    case StepVerb::PenButton: {
        if (!need(2)) return false;
        const int button = int(num(1, 1));
        if (w[2] != "down" && w[2] != "up") {
            error = "pen_button needs down or up";
            return false;
        }
        const bool stale = w.size() >= 6 && w[3] == "at";
        const float sx = stale ? num(4, 0.0f) : 0.0f, sy = stale ? num(5, 0.0f) : 0.0f;
        run([this, button, down = w[2] == "down", stale, sx, sy] {
            if (!penIn_) penProximity(true);
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            const ImVec2 at(sx * float(ww), sy * float(wh));
            penButtonEvent(button, down, stale ? &at : nullptr);
        });
        wait(0.05f);
        break;
    }
    case StepVerb::PenHover: {
        if (!need(2)) return false;
        const float u = num(1, 0.5f), v = num(2, 0.5f), seconds = num(3, 0.4f);
        auto from = std::make_shared<ImVec2>();
        auto to = std::make_shared<ImVec2>();
        steps_.push_back([this, from, to, u, v, seconds](float t) {
            if (t == 0.0f) {
                *from = penIn_ ? penAt_ : mouse_;
                if (!penIn_) penProximity(true);
                *to = onModel(u, v);
            }
            const float k = std::min(t / seconds, 1.0f);
            penMove(from->x + (to->x - from->x) * k, from->y + (to->y - from->y) * k);
            return t >= seconds;
        });
        wait(0.05f);
        break;
    }
    case StepVerb::PenMove: { // the hovering pen to a point of the window (not of the model, which turns under it)
        if (!need(2)) return false;
        const float x = num(1, 0.5f), y = num(2, 0.5f), seconds = num(3, 0.4f);
        auto from = std::make_shared<ImVec2>();
        auto to = std::make_shared<ImVec2>();
        steps_.push_back([this, from, to, x, y, seconds](float t) {
            if (t == 0.0f) {
                *from = penIn_ ? penAt_ : mouse_;
                if (!penIn_) penProximity(true);
                int ww = 0, wh = 0;
                SDL_GetWindowSize(app_.window_, &ww, &wh);
                *to = ImVec2(x * float(ww), y * float(wh));
            }
            const float k = std::min(t / seconds, 1.0f);
            penMove(from->x + (to->x - from->x) * k, from->y + (to->y - from->y) * k);
            return t >= seconds;
        });
        wait(0.05f);
        break;
    }
    case StepVerb::PenEnter: {
        // The pen comes into range at u, v straight away (put down elsewhere on the tablet, no hover there).
        if (!need(2)) return false;
        run([this, u = num(1, 0.5f), v = num(2, 0.5f)] {
            if (penIn_) penProximity(false);
            penProximity(true);
            const ImVec2 p = onModel(u, v);
            penMove(p.x, p.y);
        });
        wait(0.05f);
        break;
    }
    case StepVerb::PenDrag: {
        if (!need(4)) return false;
        const float x0 = num(1, 0), y0 = num(2, 0), x1 = num(3, 0), y1 = num(4, 0);
        float seconds = 0.4f;
        const std::function<void()> strayEvent = strayOption(5, seconds);
        const bool release = std::find(w.begin() + 5, w.end(), "release") != w.end(); // Alt let go halfway, key-up and all
        auto released = std::make_shared<bool>(false);
        float p0 = 0.5f, p1 = 0.5f; // press=P0,P1: the pen's pressure from its touch to its lift
        for (size_t i = 5; i < w.size(); ++i)
            if (w[i].rfind("press=", 0) == 0) std::sscanf(w[i].c_str() + 6, "%f,%f", &p0, &p1);
        auto ends = std::make_shared<std::pair<ImVec2, ImVec2>>();
        run([this, ends, x0, y0, x1, y1] {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            *ends = {ImVec2(x0 * float(ww), y0 * float(wh)), ImVec2(x1 * float(ww), y1 * float(wh))};
        });
        penStroke([this, ends, release, released](float u) {
            if (release && u >= 0.5f && !*released && held_ != SDL_KMOD_NONE) { // (a key-up event, as the keyboard sends it)
                *released = true;
                held_ = SDL_KMOD_NONE;
                SDL_SetModState(SDL_KMOD_NONE);
                SDL_Event e{};
                e.type = SDL_EVENT_KEY_UP;
                e.key.windowID = SDL_GetWindowID(app_.window_);
                e.key.key = SDLK_LALT;
                e.key.scancode = SDL_SCANCODE_LALT;
                e.key.mod = SDL_KMOD_NONE;
                app_.handleEvent(e);
            }
            return ImVec2(ends->first.x + (ends->second.x - ends->first.x) * u, ends->first.y + (ends->second.y - ends->first.y) * u);
        }, p0, p1, false, false, seconds, strayEvent);
        wait(0.1f);
        break;
    }
    case StepVerb::PenPressure: {
        if (!need(1)) return false;
        run([this, p = num(1, 0)] {
            if (!penIn_) penProximity(true);
            penPressure(p);
        });
        break;
    }
    case StepVerb::PenDistance: {
        if (!need(1)) return false;
        run([this, d = num(1, 0)] {
            if (!penIn_) penProximity(true);
            penPressure(d, SDL_PEN_AXIS_DISTANCE);
        });
        break;
    }
    case StepVerb::SdlPenMouse: {
        if (!need(1)) return false;
        run([this, on = w[1] != "stuck"] { sdlPenMouse_ = on; });
        break;
    }
    case StepVerb::PenLost: {
        run([this] {
            penProximity(false); // no pen up: SDL's "touching" flag stays set
            sdlPenMouse_ = false;
            ++testPen_; // SDL adds it again at its next proximity, with a new id
        });
        wait(0.05f);
        break;
    }
    case StepVerb::MouseSteps: { // mouse_steps on|off
        if (!need(1)) return false;
        run([this, on = w[1] != "off"] { mouseSteps_ = on; });
        break;
    }
    case StepVerb::ShellMotion: { // shell_motion on|off: shelves and trays ease when they fold (off by default in tests: frames are sampled right after a tap)
        if (!need(1)) return false;
        run([this, on = w[1] != "off"] { app_.shellMotionInTest_ = on; });
        break;
    }
    case StepVerb::PenStream: {
        if (!need(1)) return false;
        run([this, mode = w[1]] {
            huionStream_ = mode == "huion";
            kdeStream_ = mode == "kde" ? 1 : mode == "kde_pointer" ? 2 : mode == "kde_stalled" ? 3 : mode == "kde_sparse" ? 4 : 0;
            kdeStall_ = kdeTick_ = 0;
            driverRight_ = mode == "right_after" ? 1 : mode == "right_first" ? 2 : mode == "right_late" ? 3 : 0;
        });
        break;
    }
    case StepVerb::OsMods: { // os_mods none|shift+ctrl+alt+cmd|off [events_only]
        if (!need(1)) return false;
        const bool frames = !(w.size() > 2 && w[2] == "events_only");
        run([this, text = w[1], frames] {
            app_.osModsEachFrame_ = frames;
            if (text == "off") return void(app_.osModsOverride_ = -1);
            const SDL_Keymod m = text == "none" ? SDL_KMOD_NONE : parseMods(text);
            app_.osModsOverride_ = ((m & SDL_KMOD_SHIFT) ? kOsModShift : 0) | ((m & SDL_KMOD_CTRL) ? kOsModCtrl : 0) |
                                   ((m & SDL_KMOD_ALT) ? kOsModAlt : 0) | ((m & SDL_KMOD_GUI) ? kOsModCmd : 0);
        });
        break;
    }
    case StepVerb::StuckMods: { // stuck_mods none|shift+ctrl+alt+cmd: SDL's idea of the held modifiers, set once (a key-up never came)
        if (!need(1)) return false;
        run([mods = w[1] == "none" ? SDL_KMOD_NONE : parseMods(w[1])] { SDL_SetModState(mods); });
        break;
    }
    case StepVerb::WindowFocus: {
        if (!need(1)) return false;
        run([this, in = num(1, 1) != 0.0f] {
            SDL_Event e{};
            e.type = in ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST;
            e.window.windowID = SDL_GetWindowID(app_.window_);
            app_.handleEvent(e);
        });
        break;
    }
    case StepVerb::MouseLeave: {
        run([this] {
            SDL_Event e{};
            e.type = SDL_EVENT_WINDOW_MOUSE_LEAVE;
            e.window.windowID = SDL_GetWindowID(app_.window_);
            app_.handleEvent(e);
        });
        wait(0.05f);
        break;
    }
    case StepVerb::Wheel: { // wheel U V STEPS: the mouse wheel over the model point U V (+ zooms in)
        if (!need(3)) return false;
        auto at = std::make_shared<ImVec2>();
        run([this, at, u = num(1, 0.5f), v = num(2, 0.5f)] {
            *at = onModel(u, v);
            mouseMotion(at->x, at->y);
        });
        wait(0.05f); // (the panels let go of the mouse first: ImGui's WantCaptureMouse is a frame behind)
        run([this, at, steps = num(3, 1.0f)] {
            const ImVec2 p = *at;
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_WHEEL;
            e.wheel.windowID = SDL_GetWindowID(app_.window_);
            e.wheel.y = steps;
            e.wheel.mouse_x = p.x;
            e.wheel.mouse_y = p.y;
            app_.handleEvent(e);
        });
        wait(0.05f);
        break;
    }
    case StepVerb::TrackpadZoom: {
        if (!need(3)) return false;
        auto at = std::make_shared<ImVec2>();
        run([this, at, u = num(1, 0.5f), v = num(2, 0.5f)] {
            *at = onModel(u, v);
            mouseMotion(at->x, at->y);
        });
        wait(0.05f); // (the panels let go of the mouse first)
        // The events, as SDL would send them, 120 a second: two each frame, stamped with their own times.
        struct Play {
            std::vector<SDL_Event> events;
            size_t next = 0;
            bool raw = false, was = false;
        };
        auto pl = std::make_shared<Play>();
        const bool pinch = verb == "trackpad_pinch";
        bool fingers = true;
        for (size_t i = 4; i < w.size(); ++i) {
            if (w[i] == "nofingers") fingers = false;
            if (w[i] == "raw") pl->raw = true;
        }
        run([this, at, pl, pinch, fingers, amount = num(3, pinch ? 1.0f : 0.0f),
             momentum = w.size() > 4 && std::isdigit(static_cast<unsigned char>(w[4][0])) ? int(num(4, 0.0f)) : 0] {
            const ImVec2 p = *at;
            Uint64 ns = SDL_GetTicksNS();
            const Uint64 kTick = 1000000000ull / 120ull;
            const SDL_WindowID win = SDL_GetWindowID(app_.window_);
            auto& out = pl->events;
            if (pinch) {
#if SDL_VERSION_ATLEAST(3, 4, 0)
                SDL_Event e{};
                e.type = SDL_EVENT_PINCH_BEGIN;
                e.pinch.timestamp = ns;
                e.pinch.windowID = win;
                out.push_back(e);
                const float s = std::pow(std::max(amount, 1e-3f), 1.0f / 24.0f);
                for (int i = 0; i < 24; ++i) {
                    e.type = SDL_EVENT_PINCH_UPDATE;
                    e.pinch.timestamp = ns += kTick;
                    e.pinch.scale = s;
                    out.push_back(e);
                }
                e.type = SDL_EVENT_PINCH_END;
                e.pinch.timestamp = ns += kTick;
                e.pinch.scale = 0.0f;
                out.push_back(e);
#else
                // SDL 3.2 (the macOS and Windows builds) has no pinch events: a Mac's pinch is the trackpad's two
                // fingers spreading apart (the same 24 steps, about the pad's centre, no travel).
                auto pad = [&](SDL_EventType type, SDL_FingerID id, float half) {
                    SDL_Event e{};
                    e.type = type;
                    e.common.timestamp = ns;
                    e.tfinger.touchID = App::kUiTestTrackpad;
                    e.tfinger.fingerID = id;
                    e.tfinger.x = 0.5f + (id == 1 ? -half : half);
                    e.tfinger.y = 0.5f;
                    e.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
                    e.tfinger.windowID = win;
                    out.push_back(e);
                };
                const float h0 = 0.1f, scale = std::max(amount, 1e-3f);
                pad(SDL_EVENT_FINGER_DOWN, 1, h0);
                pad(SDL_EVENT_FINGER_DOWN, 2, h0);
                float h = h0;
                for (int i = 1; i <= 24; ++i) {
                    ns += kTick;
                    h = h0 * std::pow(scale, float(i) / 24.0f);
                    pad(SDL_EVENT_FINGER_MOTION, 1, h);
                    pad(SDL_EVENT_FINGER_MOTION, 2, h);
                }
                ns += kTick;
                pad(SDL_EVENT_FINGER_UP, 1, h);
                pad(SDL_EVENT_FINGER_UP, 2, h);
#endif
                return;
            }
            auto finger = [&](SDL_EventType type, SDL_FingerID id) {
                SDL_Event e{};
                e.type = type;
                e.common.timestamp = ns;
                e.tfinger.touchID = App::kUiTestTrackpad;
                e.tfinger.fingerID = id;
                e.tfinger.x = 0.4f + 0.2f * float(id - 1);
                e.tfinger.y = 0.5f;
                e.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
                e.tfinger.windowID = win;
                out.push_back(e);
            };
            auto wheel = [&](float y) {
                SDL_Event e{};
                e.type = SDL_EVENT_MOUSE_WHEEL;
                e.wheel.timestamp = ns += kTick;
                e.wheel.windowID = win;
                e.wheel.y = y;
                e.wheel.mouse_x = p.x;
                e.wheel.mouse_y = p.y;
                out.push_back(e);
            };
            if (fingers) {
                finger(SDL_EVENT_FINGER_DOWN, 1);
                finger(SDL_EVENT_FINGER_DOWN, 2);
            }
            const float per = amount * 0.1f / 30.0f;
            for (int i = 0; i < 30; ++i) wheel(per);
            if (fingers) {
                finger(SDL_EVENT_FINGER_UP, 1);
                finger(SDL_EVENT_FINGER_UP, 2);
            }
            float m = per * (fingers ? 1.5f : 0.4f);
            for (int i = 0; i < momentum; ++i, m *= 0.95f) wheel(m);
        });
        steps_.push_back([this, pl](float) {
            // Precise scroll is on for it (macOS's default); raw: each delta taken as wheel notches (as before the fix).
            if (pl->next == 0) {
                pl->was = app_.preciseWheelOn_;
                app_.preciseWheelOn_ = !pl->raw;
            }
            for (int n = 0; n < 2 && pl->next < pl->events.size(); ++n) app_.handleEvent(pl->events[pl->next++]);
            if (pl->next < pl->events.size()) return false;
            app_.preciseWheelOn_ = pl->was;
            return true;
        });
        wait(0.05f);
        break;
    }
    case StepVerb::WheelItem: { // wheel_item LABEL X Y: the wheel over a UI item; X is sideways (a trackpad swipe)
        if (!need(3)) return false;
        const std::string label = w[1];
        auto at = std::make_shared<ImVec2>();
        steps_.push_back([this, line, label, at](float t) {
            bool visible = false;
            ImVec4 clip;
            if (findItem(label, *at, &visible, &clip)) {
                // An item scrolled out of its panel is not under the pointer: the wheel goes over the panel (its clip
                // rectangle), as a person's would, so a long tray scrolls towards it.
                if (!visible && clip.z > clip.x && clip.w > clip.y) *at = ImVec2((clip.x + clip.z) * 0.5f, (clip.y + clip.w) * 0.5f);
                mouseMotion(at->x, at->y);
                return true;
            }
            if (t > 3.0f) fail(line, notFound(label));
            return t > 3.0f;
        });
        wait(0.05f);
        run([this, at, dx = num(2, 0.0f), dy = num(3, 0.0f)] {
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_WHEEL;
            e.wheel.windowID = SDL_GetWindowID(app_.window_);
            e.wheel.x = dx;
            e.wheel.y = dy;
            e.wheel.mouse_x = at->x;
            e.wheel.mouse_y = at->y;
            app_.handleEvent(e);
        });
        wait(0.1f);
        break;
    }
    case StepVerb::MouseMove: {
        if (!need(2)) return false;
        run([this, u = num(1, 0.5f), v = num(2, 0.5f)] {
            const ImVec2 p = onModel(u, v);
            mouseMotion(p.x, p.y);
        });
        wait(0.05f);
        break;
    }
    case StepVerb::PopupLogFile: {
        if (!need(1)) return false;
        run([this, on = w[1] == "on"] {
            const std::filesystem::path dir(std::u8string(shotDir_.begin(), shotDir_.end()));
            std::filesystem::create_directories(dir);
            const std::u8string file = (dir / "popup-log.txt").u8string();
            popuplog::startAt(on ? std::string(file.begin(), file.end()) : std::string());
        });
        break;
    }
    case StepVerb::ExpectPopupLog: {
        if (!need(1)) return false;
        const bool want = verb == "expect_popup_log";
        run([this, line, text = restOf(lineText_, 1), want] {
            std::ifstream in(std::filesystem::path(std::u8string(shotDir_.begin(), shotDir_.end())) / "popup-log.txt", std::ios::binary);
            const std::string log((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (!in.is_open()) fail(line, "no popup-log.txt");
            else if ((log.find(text) != std::string::npos) != want)
                fail(line, (want ? "the pop-up log lacks \"" : "the pop-up log has \"") + text + "\"");
        });
        break;
    }
    case StepVerb::ClickHere: {
        const int button = w.size() > 1 && w[1] == "right" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
        const std::string half = !w.empty() && (w.back() == "down" || w.back() == "up") ? w.back() : std::string();
        run([this, button, half] {
            if (half != "up") mouseButton(true, button);
            if (half != "down") mouseButton(false, button);
        });
        wait(0.1f);
        break;
    }
    case StepVerb::MouseBy: {
        if (!need(2)) return false;
        run([this, dx = num(1, 0.0f), dy = num(2, 0.0f)] {
            mouseLook_ = true;
            if (app_.flying()) mouseMotion(mouse_.x + dx, mouse_.y + dy); // (a flight keeps the app's pointer where it was)
            else mouseMotion(app_.mouseX_ + dx, app_.mouseY_ + dy);
            mouseLook_ = false;
        });
        wait(0.05f);
        break;
    }
    case StepVerb::TouchPinch: {
        // Fingers as SDL sends them, on a touch screen with the mouse events SDL makes from the first finger (before
        // that finger's own event), or on a trackpad (no mouse events; the pointer rests over the model).
        if (!need(verb == "touch_pinch" ? 6 : 4)) return false;
        struct Touch {
            ImVec2 centre, end;
            float scale = 1.0f, twist = 0.0f, dx = 0.0f, dy = 0.0f;
            bool pad = false, late = false, stroke = false;
        };
        auto tc = std::make_shared<Touch>();
        tc->stroke = verb == "touch_stroke";
        const float u0 = num(1, 0.5f), v0 = num(2, 0.5f);
        float u1 = 0.0f, v1 = 0.0f;
        if (tc->stroke) {
            u1 = num(3, 0.5f);
            v1 = num(4, 0.5f);
        } else {
            tc->scale = num(3, 1.0f);
            tc->twist = glm::radians(num(4, 0.0f));
            tc->dx = num(5, 0.0f);
            tc->dy = num(6, 0.0f);
            for (size_t i = 7; i < w.size(); ++i) {
                if (w[i] == "trackpad") tc->pad = true;
                else if (w[i] == "late") tc->late = true;
            }
        }
        run([this, tc, u0, v0, u1, v1] {
            tc->centre = onModel(u0, v0);
            tc->end = tc->stroke ? onModel(u1, v1) : tc->centre;
        });
        steps_.push_back([this, tc](float t) {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            const SDL_TouchID device = tc->pad ? App::kUiTestTrackpad : App::kUiTestTouchScreen;
            auto finger = [&](SDL_EventType type, SDL_FingerID id, ImVec2 p) {
                SDL_Event e{};
                e.type = type;
                e.tfinger.touchID = device;
                e.tfinger.fingerID = id;
                // (a trackpad's own 0..1 square, as wide as App::kTrackpadAspect: the twist keeps its angle)
                e.tfinger.x = tc->pad ? p.x / float(wh) / 1.5f : p.x / float(ww);
                e.tfinger.y = p.y / float(wh);
                e.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
                e.tfinger.windowID = SDL_GetWindowID(app_.window_);
                app_.handleEvent(e);
            };
            auto first = [&](SDL_EventType type, ImVec2 p) { // the first finger, with SDL's mouse events for it
                if (!tc->pad) {
                    mouseMotion(p.x, p.y, SDL_TOUCH_MOUSEID);
                    if (type == SDL_EVENT_FINGER_DOWN) mouseButton(true, SDL_BUTTON_LEFT, SDL_TOUCH_MOUSEID);
                    if (type == SDL_EVENT_FINGER_UP) mouseButton(false, SDL_BUTTON_LEFT, SDL_TOUCH_MOUSEID);
                }
                finger(type, 1, p);
            };
            constexpr float kSeconds = 0.4f, kLate = 0.25f, kSpan = 120.0f;
            if (tc->stroke) {
                const float k = std::min(t / kSeconds, 1.0f);
                const ImVec2 p(tc->centre.x + (tc->end.x - tc->centre.x) * k, tc->centre.y + (tc->end.y - tc->centre.y) * k);
                first(t == 0.0f ? SDL_EVENT_FINGER_DOWN : SDL_EVENT_FINGER_MOTION, p);
                if (t >= kSeconds) first(SDL_EVENT_FINGER_UP, p);
                return t >= kSeconds;
            }
            // late: the first finger lands alone and drags (a stroke begins), the second lands kLate later.
            const float start = tc->late ? kLate : 0.0f;
            const float k = std::clamp((t - start) / kSeconds, 0.0f, 1.0f);
            const float span = kSpan * std::pow(tc->scale, k), a = tc->twist * k;
            const ImVec2 c(tc->centre.x + tc->dx * k, tc->centre.y + tc->dy * k);
            const ImVec2 off(std::cos(a) * span * 0.5f, std::sin(a) * span * 0.5f);
            ImVec2 pa(c.x - off.x, c.y - off.y);
            const ImVec2 pb(c.x + off.x, c.y + off.y);
            if (tc->late && t < start) pa = ImVec2(pa.x, pa.y - 40.0f * (1.0f - t / start)); // dragging down to pa
            if (t == 0.0f) {
                if (tc->pad) mouseMotion(c.x, c.y); // the pointer over the model
                first(SDL_EVENT_FINGER_DOWN, tc->late ? ImVec2(pa.x, pa.y - 40.0f) : pa);
                if (!tc->late) finger(SDL_EVENT_FINGER_DOWN, 2, pb);
                return false;
            }
            first(SDL_EVENT_FINGER_MOTION, pa);
            if (tc->late && t >= start && !app_.touch_.gesture()) finger(SDL_EVENT_FINGER_DOWN, 2, pb);
            if (t >= start) finger(SDL_EVENT_FINGER_MOTION, 2, pb);
            if (t < start + kSeconds) return false;
            first(SDL_EVENT_FINGER_UP, pa);
            finger(SDL_EVENT_FINGER_UP, 2, pb);
            return true;
        });
        wait(0.15f);
        break;
    }
    case StepVerb::TouchMulti: {
        // touch_multi N u v [dx dy [hold]]: N fingers (2 to 5) on a touch screen land side by side over the model at
        // u, v, drag by dx, dy pixels (0: a tap) and lift after `hold` seconds. The events carry their own time (the
        // frame time, as the wait verbs count it), as SDL stamps real ones.
        if (!need(3)) return false;
        struct Multi {
            int n = 2;
            ImVec2 centre;
            float dx = 0.0f, dy = 0.0f, hold = 0.1f;
        };
        auto mt = std::make_shared<Multi>();
        mt->n = std::clamp(int(num(1, 2)), 2, 5);
        mt->dx = num(4, 0.0f);
        mt->dy = num(5, 0.0f);
        mt->hold = num(6, 0.1f);
        run([this, mt, u = num(2, 0.5f), v = num(3, 0.5f)] { mt->centre = onModel(u, v); });
        steps_.push_back([this, mt](float t) {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(app_.window_, &ww, &wh);
            const bool moves = mt->dx != 0.0f || mt->dy != 0.0f;
            const float k = moves ? std::min(t / 0.4f, 1.0f) : 0.0f;
            const float liftAt = moves ? 0.45f : mt->hold;
            auto at = [&](int i) {
                return ImVec2(mt->centre.x + (float(i) - float(mt->n - 1) * 0.5f) * 60.0f + mt->dx * k,
                              mt->centre.y + mt->dy * k);
            };
            auto finger = [&](SDL_EventType type, int i) {
                const ImVec2 p = at(i);
                SDL_Event e{};
                e.type = type;
                e.common.timestamp = uint64_t((1000.0 + double(t)) * 1e9);
                e.tfinger.touchID = App::kUiTestTouchScreen;
                e.tfinger.fingerID = SDL_FingerID(i + 1);
                e.tfinger.x = p.x / float(ww);
                e.tfinger.y = p.y / float(wh);
                e.tfinger.pressure = type == SDL_EVENT_FINGER_UP ? 0.0f : 1.0f;
                e.tfinger.windowID = SDL_GetWindowID(app_.window_);
                if (i == 0) { // SDL's mouse events for the first finger come before its own
                    mouseMotion(p.x, p.y, SDL_TOUCH_MOUSEID);
                    if (type == SDL_EVENT_FINGER_DOWN) mouseButton(true, SDL_BUTTON_LEFT, SDL_TOUCH_MOUSEID);
                    if (type == SDL_EVENT_FINGER_UP) mouseButton(false, SDL_BUTTON_LEFT, SDL_TOUCH_MOUSEID);
                }
                app_.handleEvent(e);
            };
            if (t == 0.0f) {
                for (int i = 0; i < mt->n; ++i) finger(SDL_EVENT_FINGER_DOWN, i);
                return false;
            }
            if (t < liftAt) {
                if (moves)
                    for (int i = 0; i < mt->n; ++i) finger(SDL_EVENT_FINGER_MOTION, i);
                return false;
            }
            for (int i = 0; i < mt->n; ++i) finger(SDL_EVENT_FINGER_UP, i);
            return true;
        });
        wait(0.15f);
        break;
    }
    case StepVerb::Spacemouse: {
        if (!need(6)) return false;
        std::array<float, 6> v{};
        for (size_t i = 0; i < 6; ++i) v[i] = std::clamp(num(i + 1, 0), -1.0f, 1.0f);
        const bool hold = verb == "spacemouse_hold";
        const float seconds = num(7, 0.5f);
        steps_.push_back([this, line](float t) { // plug it in; the app opens it on the next frame's events
            if (t == 0.0f && !attachVirtualSpaceMouse()) {
                fail(line, std::string("cannot attach a virtual joystick: ") + SDL_GetError());
                return true;
            }
            if (app_.spaceMouse_) return true;
            if (t > 2.0f) fail(line, "the app didn't open the virtual SpaceMouse");
            return t > 2.0f;
        });
        auto setAxes = [this](const std::array<float, 6>& a) {
            virtualAxes_ = a;
            writeVirtualAxes();
        };
        if (hold) {
            run([setAxes, v] { setAxes(v); });
            wait(0.05f);
        } else {
            steps_.push_back([setAxes, v, seconds](float t) {
                setAxes(t < seconds ? v : std::array<float, 6>{});
                return t >= seconds;
            });
            wait(0.1f); // the view settles (the axes read back as centred)
        }
        break;
    }
    case StepVerb::SpacemouseButton: {
        if (!need(1)) return false;
        const int button = int(num(1, 1)) - 1;
        steps_.push_back([this, line, button](float t) {
            if (t == 0.0f && !attachVirtualSpaceMouse()) {
                fail(line, std::string("cannot attach a virtual joystick: ") + SDL_GetError());
                return true;
            }
            if (!app_.spaceMouse_) {
                if (t > 2.0f) fail(line, "the app didn't open the virtual SpaceMouse");
                return t > 2.0f;
            }
            SDL_SetJoystickVirtualButton(virtualSpaceMouseHandle_, button, true);
            return true;
        });
        wait(0.05f);
        run([this, button] { SDL_SetJoystickVirtualButton(virtualSpaceMouseHandle_, button, false); });
        wait(0.1f);
        break;
    }
    case StepVerb::GamepadPlug: {
        steps_.push_back([this, line](float t) {
            if (t == 0.0f && !attachVirtualPad()) {
                fail(line, std::string("cannot attach a virtual gamepad: ") + SDL_GetError());
                return true;
            }
            if (!app_.pads_.empty()) return true;
            if (t > 2.0f) fail(line, "the app didn't open the virtual gamepad");
            return t > 2.0f;
        });
        wait(0.05f);
        break;
    }
    case StepVerb::GamepadUnplug: {
        run([this] { detachVirtualPad(); });
        wait(0.1f);
        break;
    }
    case StepVerb::GamepadButton: {
        if (!need(1)) return false;
        // The button's index in SDL_GamepadButton (the virtual gamepad's button N is gamepad button N); SDL's own
        // names ("a", "dpad_up", "leftshoulder") or the places ("south", "east", "west", "north").
        int index = -1;
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b) {
            const char* name = SDL_GetGamepadStringForButton(SDL_GamepadButton(b));
            if (name && w[1] == name) index = b;
        }
        if (w[1] == "south") index = SDL_GAMEPAD_BUTTON_SOUTH;
        else if (w[1] == "east") index = SDL_GAMEPAD_BUTTON_EAST;
        else if (w[1] == "west") index = SDL_GAMEPAD_BUTTON_WEST;
        else if (w[1] == "north") index = SDL_GAMEPAD_BUTTON_NORTH;
        if (index < 0) {
            fail(line, "unknown gamepad button '" + w[1] + "'");
            return false;
        }
        const bool press = verb != "gamepad_up";
        steps_.push_back([this, line, press, index](float t) {
            if (t == 0.0f && !attachVirtualPad()) {
                fail(line, std::string("cannot attach a virtual gamepad: ") + SDL_GetError());
                return true;
            }
            if (app_.pads_.empty()) {
                if (t > 2.0f) fail(line, "the app didn't open the virtual gamepad");
                return t > 2.0f;
            }
            SDL_SetJoystickVirtualButton(virtualPadHandle_, index, press);
            return true;
        });
        wait(0.1f);
        if (verb == "gamepad_press") {
            run([this, index] { SDL_SetJoystickVirtualButton(virtualPadHandle_, index, false); });
            wait(0.1f);
        }
        break;
    }
    case StepVerb::GamepadTrigger: {
        if (!need(2)) return false;
        const bool left = w[1] == "left";
        const float v = std::clamp(num(2, 0), 0.0f, 1.0f);
        run([this, left, v] {
            if (!attachVirtualPad()) return;
            // (a virtual gamepad's trigger axis runs the joystick's full range: SDL reads -32768 as 0 and 32767 as 1)
            SDL_SetJoystickVirtualAxis(virtualPadHandle_, left ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                       Sint16(std::lround(v * 65535.0f - 32768.0f)));
        });
        wait(0.1f);
        break;
    }
    case StepVerb::SpacemouseUnplug: {
        run([this] { detachVirtualSpaceMouse(); });
        wait(0.1f);
        break;
    }
    case StepVerb::TabletPlug: {
        // A tablet plugged in while the app runs: its mouse device appears (NAME as SDL reports it; a generic one,
        // as on Windows or with Wacom Bridge, counts once its pen comes into range), and its pen has a new id.
        const std::string name = w.size() > 1 ? restOf(lineText_, 1) : std::string("HID-compliant mouse");
        run([this, name] {
            if (penIn_) penProximity(false);
            ++testPen_;
            testTabletMouse_ = 100 + uint32_t(testPen_);
            app_.tabletNote(app_.tabletHotplug_.mouseAdded(testTabletMouse_, name), name);
        });
        wait(0.05f);
        break;
    }
    case StepVerb::TabletUnplug: {
        run([this] { app_.tabletNote(app_.tabletHotplug_.mouseRemoved(testTabletMouse_), {}); });
        wait(0.05f);
        break;
    }
    case StepVerb::PenNew: {
        // A pen with an id not seen before and no device event (a Wacom Bridge session reconnecting, the eraser
        // end on Wayland).
        run([this] {
            if (penIn_) penProximity(false);
            ++testPen_;
        });
        break;
    }
    case StepVerb::PenOut: {
        run([this] { penProximity(false); });
        wait(0.05f);
        break;
    }
    case StepVerb::PenPress: {
        if (!need(2)) return false;
        const float u = num(1, 0.5f), v = num(2, 0.5f), pressure = num(3, 0.5f);
        const bool land = std::find(w.begin() + 3, w.end(), "land") != w.end();
        run([this, u, v, land, pressure] {
            if (!penIn_) penProximity(true);
            if (land && penDown_) { // (a slow frame: the lift from the panel and the landing arrive together)
                penTouch(false, false);
                penPressure(0.0f);
            }
            const ImVec2 p = onModel(u, v);
            penMove(p.x, p.y);
            if (!land) return;
            penTouch(true, false);
            penPressure(pressure);
            penPressed_ = true;
            penBoxFrozen_ = true;
        });
        if (land) {
            wait(0.1f);
            break;
        }
        wait(0.05f); // (the panels let go of the pointer first: ImGui's WantCaptureMouse is a frame behind)
        run([this, pressure] {
            penTouch(true, false);
            penPressure(pressure);
            penPressed_ = true;
            penBoxFrozen_ = true; // (pen_sample keeps the press's model box: onModel)
        });
        wait(0.1f);
        break;
    }
    case StepVerb::PenSample: {
        // One pen sample while touching, as SDL sends it (Wayland's tablet frame, X11, Windows Ink): the motion
        // to u, v, then its pressure.
        if (!need(3)) return false;
        run([this, u = num(1, 0.5f), v = num(2, 0.5f), pressure = num(3, 0.5f)] {
            const ImVec2 p = onModel(u, v);
            penMove(p.x, p.y);
            penPressure(pressure);
        });
        wait(0.05f);
        break;
    }
    case StepVerb::PenLift: {
        run([this] {
            penPressed_ = false;
            penBoxFrozen_ = false;
            if (!penDown_) return;
            penTouch(false, false);
            penPressure(0.0f);
        });
        wait(num(1, 0.1f)); // (pen_lift 0: the next press right after it)
        break;
    }
    case StepVerb::SpacemouseJitter: {
        if (!need(1)) return false;
        run([this, on = w[1] != "off"] { spaceMouseJitter_ = on; });
        break;
    }
    case StepVerb::SpacemouseEcho: {
        if (!need(1)) return false;
        run([this, mode = w[1], slow = std::clamp(int(num(2, 0)), 0, 1000)] {
            spaceMouseEcho_ = mode == "on";
            spaceMouseScrollEcho_ = mode == "scroll";
            spaceMouseSlowMs_ = slow;
            scrollMomentumLeft_ = 0.0f;
        });
        break;
    }
    case StepVerb::ViewTrace: {
        if (!need(1)) return false;
        const std::string mode = w[1];
        const float ratio = num(2, 3.0f);
        run([this, mode, ratio, line] {
            if (mode == "on") {
                viewTrace_ = true;
                viewTraceData_.clear();
            } else if (mode == "off") {
                viewTrace_ = false;
            } else {
                checkViewTrace(line, ratio, mode == "zoom");
            }
        });
        break;
    }
    case StepVerb::PenRest: {
        if (!need(1)) return false;
        run([this, on = w[1] != "off"] {
            if (on && !penIn_) penProximity(true);
            penRestAt_ = penAt_;
            penResting_ = on;
        });
        wait(0.05f);
        break;
    }
    case StepVerb::Shot: {
        if (!need(1)) return false;
        const std::string name = w[1];
        steps_.push_back([this, name](float t) {
            if (t == 0.0f) return false; // a settled frame
            if (!shotDir_.empty()) shotRequest_ = shotDir_ + "/" + name + ".png";
            return true;
        });
        wait(0.05f);
        break;
    }
    default: {
        bool handled = false;
        if (!parseSynthStep(line, w, error, handled)) return false; // stroke_synth, sweep (UiTestSynth.cpp)
        if (!handled && !parseModeStep(line, w, error, handled)) return false;
        if (!handled) {
            error = "unknown step '" + verb + "'";
            return false;
        }
    }
    }
    return true;
}

// drag_item_to LABEL TARGET [S] [keep]: its own function (a parseStep case would do as well; it predates the verb table).
bool Demo::parseDragItemTo(int line, const std::vector<std::string>& w, std::string& error) {
    if (w.size() < 3) {
        error = "'drag_item_to' needs 2 arguments";
        return false;
    }
    const std::string label = w[1], target = w[2];
    const bool keep = w.back() == "keep"; // leave the button down, then `release`
    const float seconds = w.size() > 3 && w[3] != "keep" ? std::strtof(w[3].c_str(), nullptr) : 0.6f;
    auto from = std::make_shared<ImVec2>(), to = std::make_shared<ImVec2>();
    auto press = std::make_shared<std::string>();
    auto probe = std::make_shared<ScrollProbe>();
    steps_.push_back([this, line, label, from, probe](float t) {
        const Reach r = reachItem(line, label, *from, t, *probe); // (scrolled out of its panel: wheeled into view first)
        if (r != Reach::Seen) return r == Reach::Failed;
        mouseMotion(from->x, from->y);
        return true;
    });
    wait(0.15f); // hover first, as a person does
    steps_.push_back([this, line, label, target, to, from, seconds, keep, press](float t) {
        if (t == 0.0f) {
            if (!findItem(target, *to)) {
                fail(line, notFound(target));
                return true;
            }
            return false;
        }
        if (pressLate(t, seconds)) return false;
        if (!buttonDown_ && t < seconds) mouseButton(true, SDL_BUTTON_LEFT);
        if (press->empty() && buttonDown_) { // the press just landed: who took it
            ImGuiContext& g = *ImGui::GetCurrentContext();
            *press = std::string("press: hovered window ") + (g.HoveredWindow ? g.HoveredWindow->Name : "none") + ", hovered id " +
                     std::to_string(g.HoveredId) + (g.HoveredIdIsDisabled ? " (disabled)" : "") + ", active id " +
                     std::to_string(g.ActiveId) + " in " + (g.ActiveIdWindow ? g.ActiveIdWindow->Name : "none") +
                     (g.ActiveIdWindow && g.ActiveId == g.ActiveIdWindow->MoveId ? " (window move)" : "") +
                     " ctrl " + (g.IO.KeyCtrl ? "yes" : "no") + " alt " + (g.IO.KeyAlt ? "yes" : "no") + "; ";
        }
        const float u = std::min(t / seconds, 1.0f);
        mouseMotion(from->x + (to->x - from->x) * u, from->y + (to->y - from->y) * u);
        if (t >= seconds) {
            const ImGuiPayload* payload = ImGui::GetDragDropPayload();
            if (!payload || !payload->IsDataType(ui::kUiItemPayload)) {
                ImGuiContext& g = *ImGui::GetCurrentContext();
                fail(line, "no drag began from \"" + label + "\": " + *press + "drag active " + (g.DragDropActive ? "yes" : "no") +
                               ", active id " + std::to_string(g.ActiveId) + ", mouse " + std::to_string(int(g.IO.MousePos.x)) + "," +
                               std::to_string(int(g.IO.MousePos.y)) + " from " + std::to_string(int(from->x)) + "," + std::to_string(int(from->y)));
            }
            if (!keep) mouseButton(false, SDL_BUTTON_LEFT);
            return true;
        }
        return false;
    });
    wait(0.2f);
    return true;
}

std::string Demo::expandLibrary(std::string text) const {
    const std::string& lib = app_.library_.user;
    for (size_t at = text.find("$LIBRARY"); at != std::string::npos; at = text.find("$LIBRARY", at + lib.size()))
        text.replace(at, 8, lib);
    return text;
}

// Every default shortcut, grouped by palette like the Controls window (F1), as Markdown for the user guide.
std::string Demo::shortcutsMarkdown() const {
    auto keys = [](const std::string& chord) {
        std::string out;
        size_t start = 0;
        while (start <= chord.size()) {
            const size_t at = chord.find(" / ", start);
            const std::string part = chord.substr(start, at == std::string::npos ? std::string::npos : at - start);
            if (!out.empty()) out += " or ";
            const auto parts = chordKeys(part);
            for (size_t i = 0; i < parts.size(); ++i) out += (i ? "+<kbd>" : "<kbd>") + parts[i] + "</kbd>";
            if (at == std::string::npos) break;
            start = at + 3;
        }
        return out;
    };
    auto cell = [](std::string text) {
        for (size_t at = text.find('|'); at != std::string::npos; at = text.find('|', at + 2)) text.replace(at, 1, "\\|");
        return text;
    };
    std::map<std::string, std::vector<const Action*>> groups;
    for (const auto& a : app_.actions_.all()) {
        if (a.shortcut.empty()) continue; // the defaults, not this session's overrides
        const std::string top = a.palette.substr(0, a.palette.find(" > "));
        groups[top.empty() ? "General" : top].push_back(&a);
    }
    std::string md;
    for (auto& [group, list] : groups) {
        std::stable_sort(list.begin(), list.end(), [](const Action* x, const Action* y) { return x->label < y->label; });
        md += "### " + group + "\n\n| Action | Keys | What it does |\n|---|---|---|\n";
        for (const Action* a : list) md += "| " + cell(a->label) + " | " + keys(a->shortcut) + " | " + cell(a->description) + " |\n";
        md += "\n";
    }
    if (!md.empty()) md.pop_back();
    return md;
}

// ---------------------------------------------------------------- simulated pen

void Demo::penProximity(bool in) {
    SDL_Event e{};
    e.type = in ? SDL_EVENT_PEN_PROXIMITY_IN : SDL_EVENT_PEN_PROXIMITY_OUT;
    e.pproximity.windowID = SDL_GetWindowID(app_.window_);
    e.pproximity.which = testPen_;
    penIn_ = in;
    if (!in) penDown_ = penEraser_ = false;
    penState_ = in ? SDL_PEN_INPUT_IN_PROXIMITY : 0; // leaving releases the tip and every button
    app_.handleEvent(e);
}

// view_trace check (steps in degrees of yaw, pitch and 1/100 units of the target): a steady pen drag turns the view by about the same each sample. A skip is a sample whose step is far
// below its neighbours' (the view waited, then caught up) or above them, or one against their direction (#216).
static float traceDot(const Demo::TraceSample& a, const Demo::TraceSample& b) {
    float d = 0.0f;
    for (size_t k = 0; k < a.size(); ++k) d += a[k] * b[k];
    return d;
}
static float traceLength(const Demo::TraceSample& a) { return std::sqrt(traceDot(a, a)); }

void Demo::checkViewTrace(int line, float ratio, bool zoomOnly) {
    const auto& d = viewTraceData_;
    if (d.size() < 8) return fail(line, "view_trace: only " + std::to_string(d.size()) + " samples");
    std::vector<Demo::TraceSample> step;
    for (size_t i = 1; i < d.size(); ++i) {
        Demo::TraceSample t;
        for (size_t k = 0; k < t.size(); ++k) t[k] = d[i][k] - d[i - 1][k];
        for (size_t k = 0; k < 2; ++k) t[k] = t[k] - 360.0f * std::round(t[k] / 360.0f); // (the angles wrap)
        step.push_back(t);
    }
    if (zoomOnly) { // view_trace zoom: the camera's distance alone, from the first sample that changed it (after an Alt pan, the zoom that follows it)
        for (auto& t : step) std::fill(t.begin(), t.begin() + 5, 0.0f);
        const auto first = std::find_if(step.begin(), step.end(), [](const Demo::TraceSample& t) { return t[5] != 0.0f; });
        if (first == step.end()) return fail(line, "view_trace: the distance never changed");
        step.erase(step.begin(), first);
        if (step.size() > 2) step.erase(step.begin()); // (the first sample is half a step)
    } else {
        step.erase(step.begin(), step.begin() + 3); // (the press and the first samples settle)
    }
    step.pop_back();
    std::vector<float> len;
    for (const auto& s : step) len.push_back(traceLength(s));
    std::vector<float> sorted = len;
    std::sort(sorted.begin(), sorted.end());
    const float med = sorted[sorted.size() / 2];
    if (med < 0.01f) return fail(line, "view_trace: the view moved in fewer than half the samples (median step " + std::to_string(med) + "): it waits, then catches up");
    for (size_t i = 0; i < step.size(); ++i) {
        const bool against = i > 0 && traceDot(step[i], step[i - 1]) < 0.0f;
        if (len[i] < med / ratio || len[i] > med * ratio || against)
            return fail(line, "view_trace: sample " + std::to_string(i) + " moved the view " + std::to_string(len[i]) + (against ? " against the one before" : "") +
                                  " (median " + std::to_string(med) + "; steps " + [&] {
                                      std::string all;
                                      for (size_t k = 0; k < len.size() && k < 16; ++k) all += (k ? " " : "") + std::to_string(int(len[k] * 10.0f) / 10.0f).substr(0, 5);
                                      return all;
                                  }() + ")");
    }
}

void Demo::penMove(float x, float y) {
    SDL_Event e{};
    e.type = SDL_EVENT_PEN_MOTION;
    e.pmotion.windowID = SDL_GetWindowID(app_.window_);
    e.pmotion.which = testPen_;
    e.pmotion.pen_state = penState_;
    e.pmotion.x = x;
    e.pmotion.y = y;
    penAt_ = ImVec2(x, y);
    if (eventNs_) e.common.timestamp = eventNs_; // (stroke_synth: the sample's own time)
    app_.handleEvent(e);
    if (sdlPenMouse_) mouseMotion(x, y, SDL_PEN_MOUSEID); // SDL moves the mouse with a touching or hovering pen
    // ... and the driver moves it too (kde_stalled: its pointer sends one move after a button, then no more: #216)
    // (kde_sparse: its pointer reports every third pen sample only, as a compositor that sends the pointer once a frame does)
    if (huionStream_ || (kdeStream_ != 0 && (kdeStream_ != 3 || !(penState_ & (SDL_PEN_INPUT_BUTTON_1 | SDL_PEN_INPUT_BUTTON_2)) || kdeStall_-- > 0) &&
                        (kdeStream_ != 4 || ++kdeTick_ % 3 == 0)))
        mouseMotion(x, y, kDriverMouse);
    if (viewTrace_) app_.flushPenMotion(); // (the frame's end does it before the view is drawn: what the frame shows)
    if (viewTrace_) viewTraceData_.push_back({glm::degrees(app_.camera_.yaw), glm::degrees(app_.camera_.pitch), app_.camera_.target.x * 100.0f, app_.camera_.target.y * 100.0f, app_.camera_.target.z * 100.0f, app_.camera_.distance * 10.0f}); // (view_trace)
    if (lateRight_ && penState_ != 0) { // pen_stream right_late: the driver's right press, after the pen's first motion
        lateRight_ = false;
        mouseButton(true, SDL_BUTTON_RIGHT, kDriverMouse);
        driverRightHeld_ = true;
    }
}

void Demo::penRestNoise() {
    if (!penIn_ || (penDown_ && !penPressed_)) return; // (not during a pen_stroke)
    if (std::hypot(penAt_.x - penRestAt_.x, penAt_.y - penRestAt_.y) > 2.0f) penRestAt_ = penAt_; // laid down elsewhere
    const float jitter = (++penRestFrame_ & 1) ? 0.4f : -0.4f;
    penMove(penRestAt_.x + jitter, penRestAt_.y);
    if (penDown_) { // the tip resting on the tablet: its pressure wavers a little
        penPressure(0.5f + jitter * 0.05f);
        return;
    }
    SDL_Event e{};
    e.type = SDL_EVENT_PEN_AXIS;
    e.paxis.windowID = SDL_GetWindowID(app_.window_);
    e.paxis.which = testPen_;
    e.paxis.pen_state = penState_;
    e.paxis.x = penAt_.x;
    e.paxis.y = penAt_.y;
    e.paxis.axis = SDL_PEN_AXIS_XTILT;
    e.paxis.value = 20.0f + jitter;
    app_.handleEvent(e);
}

void Demo::writeVirtualAxes() {
    if (!virtualSpaceMouseHandle_) return;
    for (int i = 0; i < 6; ++i) {
        int v = int(std::lround(virtualAxes_[size_t(i)] * 32767.0f));
        if (spaceMouseJitter_ && v != 0 && (spaceMouseFrame_ & 1)) v += v < 32767 ? 1 : -1;
        SDL_SetJoystickVirtualAxis(virtualSpaceMouseHandle_, i, Sint16(v));
    }
}

void Demo::spaceMouseEchoFrame(float dt) {
    if (!virtualSpaceMouseHandle_) return;
    if (spaceMouseScrollEcho_) {
        float push = 0.0f; // the cap's largest push, signed
        for (float a : virtualAxes_)
            if (std::abs(a) > std::abs(push)) push = a;
        if (std::abs(push) > 0.01f) {
            scrollMomentum_ = push * 3.0f; // wheel steps per frame, as the driver's scrolling accelerates
            scrollMomentumLeft_ = 0.25f;
        } else {
            scrollMomentumLeft_ -= dt;
            if (scrollMomentumLeft_ <= 0.0f) return;
            scrollMomentum_ *= 0.95f;
            if (spaceMouseSlowMs_ > 0) SDL_Delay(Uint32(spaceMouseSlowMs_)); // (a slow machine: the frame before this scroll)
        }
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_WHEEL;
        e.wheel.windowID = SDL_GetWindowID(app_.window_);
        e.wheel.which = kDriverMouse;
        e.wheel.y = scrollMomentum_;
        e.wheel.mouse_x = mouse_.x;
        e.wheel.mouse_y = mouse_.y;
        app_.handleEvent(e);
        return;
    }
    bool pushed = false;
    for (float a : virtualAxes_) pushed = pushed || std::abs(a) > 0.1f;
    if (!pushed) return;
    // The system pointer (no device: injected input) drifts away from the pen, and the wheel zooms.
    mouseMotion(mouse_.x + 7.0f, mouse_.y + 3.0f);
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.windowID = SDL_GetWindowID(app_.window_);
    e.wheel.y = 1.0f;
    e.wheel.mouse_x = mouse_.x;
    e.wheel.mouse_y = mouse_.y;
    app_.handleEvent(e);
}

void Demo::penPressure(float pressure, SDL_PenAxis axis) {
    SDL_Event e{};
    e.type = SDL_EVENT_PEN_AXIS;
    e.paxis.windowID = SDL_GetWindowID(app_.window_);
    e.paxis.which = testPen_;
    e.paxis.pen_state = penState_;
    e.paxis.x = penAt_.x;
    e.paxis.y = penAt_.y;
    e.paxis.axis = axis;
    e.paxis.value = pressure;
    if (eventNs_) e.common.timestamp = eventNs_; // (stroke_synth: the sample's own time)
    app_.handleEvent(e);
}

void Demo::penTouch(bool down, bool eraser) {
    penDown_ = down;
    penEraser_ = down && eraser;
    penState_ = (penState_ & ~(SDL_PEN_INPUT_DOWN | SDL_PEN_INPUT_ERASER_TIP)) | (down ? SDL_PEN_INPUT_DOWN : 0) |
                (penEraser_ ? SDL_PEN_INPUT_ERASER_TIP : 0);
    SDL_Event e{};
    e.type = down ? SDL_EVENT_PEN_DOWN : SDL_EVENT_PEN_UP;
    e.ptouch.windowID = SDL_GetWindowID(app_.window_);
    e.ptouch.which = testPen_;
    e.ptouch.pen_state = penState_;
    e.ptouch.x = penAt_.x;
    e.ptouch.y = penAt_.y;
    e.ptouch.eraser = eraser;
    e.ptouch.down = down;
    if (eventNs_) e.common.timestamp = eventNs_; // (stroke_synth: the sample's own time)
    app_.handleEvent(e);
    if (sdlPenMouse_) {
        if (down) mouseMotion(penAt_.x, penAt_.y, SDL_PEN_MOUSEID); // SDL_SendPenTouch: motion, then the left button
        mouseButton(down, SDL_BUTTON_LEFT, SDL_PEN_MOUSEID);
    }
    if (huionStream_ && down) mouseButton(true, SDL_BUTTON_LEFT, kDriverMouse); // its release never comes
}

void Demo::penButtonEvent(int button, bool down, const ImVec2* at) {
    const SDL_PenInputFlags bit = SDL_PenInputFlags(1u << button);
    penState_ = down ? (penState_ | bit) : (penState_ & ~bit);
    SDL_Event e{};
    e.type = down ? SDL_EVENT_PEN_BUTTON_DOWN : SDL_EVENT_PEN_BUTTON_UP;
    e.pbutton.windowID = SDL_GetWindowID(app_.window_);
    e.pbutton.which = testPen_;
    e.pbutton.pen_state = penState_;
    e.pbutton.x = at ? at->x : penAt_.x;
    e.pbutton.y = at ? at->y : penAt_.y;
    e.pbutton.button = Uint8(button);
    e.pbutton.down = down;
    // KDE maps the barrel buttons to mouse buttons in the compositor: the tablet protocol's button event, then the pointer's
    // click, at the pointer (where the pen is).
    static const int kKdeMouse[] = {0, SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE};
    if (kdeStream_ != 0 && button >= 1 && button <= 2) {
        if (kdeStream_ == 1) app_.handleEvent(e);
        kdeStall_ = down ? 1 : 0;
        mouseButton(down, kKdeMouse[button], kDriverMouse);
        return;
    }
    if (driverRight_ == 2 && button >= 1 && button < 5) mouseButton(down, SDL_BUTTON_RIGHT, kDriverMouse);
    app_.handleEvent(e);
    if (driverRight_ == 1 && button >= 1 && button < 5) mouseButton(down, SDL_BUTTON_RIGHT, kDriverMouse);
    if (driverRight_ == 3 && button >= 1 && button < 5) { // its press comes with the pen's first motion, its release with the pen's
        if (down) lateRight_ = true;
        else if (!lateRight_) mouseButton(false, SDL_BUTTON_RIGHT, kDriverMouse);
        else lateRight_ = false; // (never pressed: a tap)
        if (!down && driverRightHeld_) {
            driverRightHeld_ = false;
            mouseButton(false, SDL_BUTTON_RIGHT, kDriverMouse);
        }
    }
    // SDL 3.4 also clicks a mouse button for it (1: right, 2: middle ...); the app must ignore that.
    static const int kMouse[] = {SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE, SDL_BUTTON_X1, SDL_BUTTON_X2};
    if (sdlPenMouse_ && button >= 1 && button < 5) mouseButton(down, kMouse[button], SDL_PEN_MOUSEID);
}

void Demo::penStroke(std::function<ImVec2(float u)> path, float p0, float p1, bool eraser, bool leave, float seconds,
                     std::function<void()> afterSample, bool tail) {
    // Hover to the start, touch down, then 4 samples a frame along the path, then lift (or leave).
    auto from = std::make_shared<ImVec2>();
    steps_.push_back([this, path, from, afterSample](float t) {
        if (t == 0.0f) {
            *from = penIn_ ? penAt_ : mouse_;
            if (!penIn_) penProximity(true);
        }
        const ImVec2 p = path(0.0f);
        const float k = std::min(t / 0.25f, 1.0f), u = k * k * (3.0f - 2.0f * k);
        penMove(from->x + (p.x - from->x) * u, from->y + (p.y - from->y) * u);
        if (afterSample) afterSample();
        return t >= 0.25f;
    });
    auto last = std::make_shared<float>(-1.0f);
    auto tailFrame = std::make_shared<int>(0);
    steps_.push_back([this, path, p0, p1, eraser, leave, seconds, last, afterSample, tail, tailFrame](float t) {
        if (*last < 0.0f) {
            penTouch(true, eraser);
            penPressure(p0); // the first pressure sample comes after the touch
            *last = 0.0f;
            return false;
        }
        constexpr int kSamples = 4;
        if (*last < 1.0f) {
            const float u = std::min(t / seconds, 1.0f);
            for (int k = 1; k <= kSamples; ++k) { // (each sample as SDL sends it: the motion, then its pressure)
                const float uu = *last + (u - *last) * float(k) / float(kSamples);
                const ImVec2 p = path(uu);
                penMove(p.x, p.y);
                penPressure(p0 + (p1 - p0) * uu);
                if (afterSample) afterSample();
            }
            *last = u;
            if (u < 1.0f) return false;
            if (tail) return false; // (the lift's samples come in the next frames)
        }
        if (tail) { // the lift: 8 more samples on past the end, the pressure falling to 0
            const ImVec2 a = path(0.98f), b = path(1.0f);
            const float dx = b.x - a.x, dy = b.y - a.y, len = std::max(std::hypot(dx, dy), 1e-3f);
            for (int k = 1; k <= kSamples; ++k) {
                const int i = *tailFrame * kSamples + k;
                penMove(b.x + dx / len * 0.5f * float(i), b.y + dy / len * 0.5f * float(i));
                penPressure(p1 * (1.0f - float(i) / float(2 * kSamples)));
                if (afterSample) afterSample();
            }
            if (++*tailFrame < 2) return false;
            *tailFrame = 0;
        }
        if (leave) {
            penProximity(false); // out of range without lifting first
        } else {
            penTouch(false, eraser);
            penPressure(0.0f);
        }
        *last = -1.0f;
        return true;
    });
}

void Demo::testKeyNow(SDL_Keycode key, SDL_Keymod mods) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.windowID = SDL_GetWindowID(app_.window_);
    e.key.key = key;
    e.key.scancode = SDL_GetScancodeFromKey(key, nullptr);
    e.key.mod = mods;
    e.key.down = true;
    app_.handleEvent(e);
    e.type = SDL_EVENT_KEY_UP;
    e.key.down = false;
    e.key.mod = held_;
    app_.handleEvent(e);
}

bool Demo::loadTake(const std::string& path, std::string& error) {
    take_ = true;
    return loadScript(path, error);
}

bool Demo::loadScript(const std::string& path, std::string& error) {
    std::ifstream f(std::filesystem::path(std::u8string(path.begin(), path.end())));
    if (!f) {
        error = "Cannot read " + path;
        return false;
    }
    testing_ = true;
    dialogs::setScripted(true); // no native dialog or browser from a script, ever (NativeDialog.h)
    ai::setPickedFfmpeg({}); // (a picked ffmpeg is a process-wide setting: never carried from one --ui-serve script to the next)
    scriptName_ = std::filesystem::path(std::u8string(path.begin(), path.end())).filename().string();
    {
        std::error_code ec;
        const auto dir = std::filesystem::absolute(std::filesystem::path(std::u8string(path.begin(), path.end())), ec).parent_path().u8string();
        scriptDir_.assign(dir.begin(), dir.end());
    }
    shotDir_ = app_.options_.uiOutDir;
    if (!shotDir_.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(std::u8string(shotDir_.begin(), shotDir_.end())), ec);
    }
    mouse_ = ImVec2(float(app_.options_.width) * 0.5f, float(app_.options_.height) * 0.5f);
    const bool profile = std::getenv("SF_UI_PROFILE") != nullptr;
    wait(0.2f); // first frames: windows find their places
    std::string line;
    int n = 0;
    if (profile) scriptLines_.push_back("");
    while (std::getline(f, line)) {
        ++n;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (profile) scriptLines_.push_back(line);
        auto words = splitWords(line);
        if (words.empty()) continue;
        lineText_ = line;
        if (take_) { // a benchmark take: only what a person does in real time
            const std::string& verb = words[0];
            static const std::set<std::string> skipped = {"shot", "snapshot", "remember", "remember_items", "print", "dump_shortcuts", "dump_ui", "audit_pins", "sweep_ids"};
            const bool checks = verb == "remember" || verb == "expect_value";
            static const bool tests = takeChecks() || std::getenv("SF_TAKE_TESTS") != nullptr; // (a test's take: only the app's own loop paints on the picture, and it is checked there)
            if (tests && !checks && (verb.rfind("expect", 0) == 0 || verb.rfind("remember", 0) == 0)) { // (never a check that says nothing)
                error = scriptName_ + ":" + std::to_string(n) + ": '" + verb + "' isn't checked in a take: only expect_value and remember are";
                return false;
            }
            if (!(tests && checks) && (skipped.count(verb) || verb.rfind("expect", 0) == 0)) {
                SDL_Log("%s:%d: '%s' skipped (a take checks and shoots nothing)", scriptName_.c_str(), n, verb.c_str());
                continue;
            }
            static const std::set<std::string> allowed = {
                "click", "double_click", "right_click", "hover", "hover_model", "hover_window", "type", "type_here", "key", "key_down",
                "key_up", "key_repeat", "hold", "stroke", "stroke_synth", "view_drag", "drag_frames", "axis_click", "axis_hover", "axis_drag", "view_figure_click",
                "click_part", "click_joint", "drag", "button_drag", "drag_landmark", "gizmo_hover", "gizmo_drag", "stroke_popup_item",
                "drag_item", "drag_to", "drag_item_to", "drag_shelf_items", "drag_path", "release", "orbit", "camera", "camera_target", "zoom", "camera_distance", "brush_size", "facegroup_pick", "reset_sliders", "look",
                "run", "key_nav_speed", "mouse_orbit_speed", "wait", "wait_real", "wait_idle", "hold_busy", "wait_for", "wait_value", "pen_stroke", "pen_drag_item", "pen_button", "pen_hover", "pen_move",
                "pen_enter", "pen_press", "pen_sample", "pen_lift", "pen_drag", "pen_pressure", "pen_new", "pen_out", "pen_rest", "pen_tap", "click_item_twice", "wheel", "trackpad_scroll", "trackpad_pinch", "mouse_move", "mouse_by", "click_here",
                "touch_stroke", "touch_pinch", "touch_multi", "touch_tap", "touch_tap_at", "touch_drag_at", "touch_tap_welcome_x", "android_back", "safe_area", "palm_guard", "finger_nav", "item_hook", "item_notes", "classic_keys", "input_style", "set_nav_drag", "set_left_handed"};
            // (lets a held stroke go, or a stage of its laying; no other variable: a take can't lift what it is refused)
            const bool layGo = tests && verb == "env" && words.size() == 3 && (words[1] == "SF_MOVE_LAY_MS" || words[1] == "SF_PICTURE_HOLD" || words[1] == "SF_MESH_READ");
            if (!checks && !layGo && !(tests && (verb == "action" || verb == "picture_dab_hold")) && !allowed.count(verb)) { // (a test's take may set the app up by its own commands)
                error = scriptName_ + ":" + std::to_string(n) + ": '" + verb +
                        "' can't be used in a benchmark take (only input, the camera and waits play in real time)";
                return false;
            }
        }
        std::string err;
        if (!parseStep(n, words, err)) {
            error = scriptName_ + ":" + std::to_string(n) + ": " + err;
            return false;
        }
        setupLines_.push_back(line); // (a generated case's replay file starts with the lines before it)
        if (profile) stepLines_.resize(steps_.size(), n); // (steps the line added; the first wait counts as line 0)
    }
    wait(0.1f);
    if (profile) {
        stepLines_.resize(steps_.size(), 0);
        lineSeconds_.assign(scriptLines_.size(), 0.0);
    }
    return true;
}

} // namespace sf
