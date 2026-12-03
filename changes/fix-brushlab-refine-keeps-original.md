---
whats_new: **Brush Lab never overwrites your brush**: a refine that comes back under the same name is saved as "NAME (refined)", and a new brush with a taken name gets a number.
fixed: Brush Lab with **Refine the selected brush** ticked could overwrite the selected brush (a Scraper) when the reply used its name, losing the original. The reply is now stored as "NAME (refined)" (a number for any other taken name) and the original stays; the MCP brush_ai command does the same.
member_request: true
testers:
  - Any OS: Brush Lab, Refine the selected brush ticked, a custom brush active; ask for "make a stroke-only incision brush". The original brush is still in the library; the reply sits next to it.
  - Refine that new copy again: it updates the copy, no "(refined) (refined)".
---
Fenix (Discord): a refine overwrote the Scraper (0.15.3). Name rule in ai::nameForReply; test: tests/test_brush_reply_name.cpp.
