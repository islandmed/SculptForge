---
whats_new: **Model pictures from the command line**: `sculptforge-cli` can now write a PNG of a model with
  `save_image`, with no window, display or GPU. Choose the view and size.
tour: none (command line only)
added: **`save_image`** in `sculptforge-cli`: writes a PNG of the visible Parts, drawn on the CPU (no window, display
  or GPU), the same picture as the headless MCP server's `viewport_image`, with its size, view, framing and zoom
  options. For example `sculptforge-cli -c 'open path=bust.sfproj; save_image path=bust.png preset=front'`.
testers:
  - Command line: sculptforge-cli -c 'open path=YOUR_MODEL.obj; save_image path=pic.png'; pic.png shows the model, three-quarter view, 768 px.
  - Add preset=right size=1024 to save_image: the model's right side, 1024 px.
  - A missing model file, or path=pic.jpg: a clear error and a non-zero exit code.
---
`save_image` is registered by the CLI only and hidden from AI agents (they have `viewport_image`).
