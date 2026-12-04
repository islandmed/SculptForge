---
fixed: `sculptforge-cli --schema` now lists the same tools as the MCP server's tool list: `viewport_image`, `view_closeup`,
  `batch` and the checkpoint tools were missing from it, and it listed pack and plugin management tools the server hides
  from agents. Both now come from one table (reported by @fnord23).
---
A test compares the two lists (names, descriptions, parameters). The Python `sf.tool_schema()` is unchanged.
