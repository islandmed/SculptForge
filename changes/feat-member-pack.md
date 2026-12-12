---
whats_new: **Member Pack shelf**: **Library > Packs** has a Member Pack shelf: members get a new pack of SculptForge-made brushes, alphas and materials every month, installed like any pack.
tour: none (a Library shelf, no slide)
added: **Monthly Member Pack** (Library > Packs > Member Pack): a shelf at the top of the Packs tab. A member sees this month's pack
  card (preview, credit, license, and a button per kind that opens that Library tab) or, before it is installed, how to get it and
  a working Install Pack... button; everyone else sees "Members get a new pack each month" with the way to join (a store build
  names no website link). Hide / Show Member Pack folds it. Pack 1 (eight brushes, twelve tileable alphas up to 2048 px, four Lit Spheres, four
  Material Recipes, each with a one-line use in its license file) is made from code by tools/member-pack/make_pack.py, byte for byte the same every run.
testers:
  - Library > Packs: the Member Pack shelf is at the top; Hide folds it and Show Member Pack brings it back (mouse, touch, pen).
  - Not a member: the card says "Members get a new pack each month"; See membership opens the page, I'm already a member signs in.
  - Install Pack... on the pack file from the members' channel: the review shows the credit and CC-BY-4.0, then the shelf shows its card.
---
Delivery (how a member's app fetches the pack) is a separate decision: docs/design/member-pack-delivery.md. This branch adds no network code.
