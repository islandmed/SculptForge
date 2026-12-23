---
whats_new: **AI checkpoints** go back even after a Part was set to flat shading or put in a folder.
tour: none (a fix)
fixed: `checkpoint_restore` (MCP) refused with "the scene could not be restored exactly" when a Part's shading, folder or place in the list had changed
  since the checkpoint: those are not undo steps. The checkpoint now keeps them and puts them back;
  the reply says that undo does not bring those changes back.
testers:
---
