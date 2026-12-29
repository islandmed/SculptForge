---
fixed: A beta installed beside SculptForge no longer shares the ten kept snapshots with it: each app deletes only its own old ones,
  and the Library's Snapshots tab shows both. A beta's snapshots stay listed and open after the beta is removed.
---
Both apps wrote to <library>/QuickSave and each deleted everything there beyond the ten newest, whoever wrote it. The beta's go to
"QuickSave Beta" beside it (not inside: released apps never look there). The stable app's folder is unchanged.
Snapshots a beta 1 wrote into "QuickSave" are not moved: they stay the stable app's, as before.
Tests: quicksave_beside_a_beta (both apps' saves in one library, both orders, then the beta gone); ui_snapshots_two_apps opens the beta's in the stable app.
