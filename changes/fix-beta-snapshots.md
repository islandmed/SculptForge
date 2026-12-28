---
fixed: A beta installed beside SculptForge no longer shares the ten kept snapshots with it: each app deletes only its own old ones,
  and the Library's Snapshots tab shows both.
---
Both apps wrote to <library>/QuickSave and each deleted everything there beyond the ten newest, whoever wrote it. The beta's go to
"QuickSave Beta" beside it (not inside: released apps never look there). The stable app's folder is unchanged.
Tests: quicksave_beside_a_beta (both apps' saves in one library, both orders); ui_library lists the other app's snapshot.
