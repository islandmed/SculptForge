---
fixed: Thin stripes could show on a model just after it was opened, until the next stroke (seen in Apple's iPad simulator). The
  model and the saved file were never affected.
testers:
  - iPad: open a project, sculpt, Save, open it again and wait ten seconds. The model looks the same as at first, without stripes.
no test: it takes a driver that places two programs' triangles a hair apart, which our test machines' drivers don't; old and new app compared in Apple's simulator (12-31)
---
