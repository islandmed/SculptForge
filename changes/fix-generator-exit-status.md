---
whats_new: **My generator command**: a command that exits with an error code after writing its mesh is imported with a note, and a failure says the exit code and the last line it printed.
fixed: **My generator command** (Generate 3D): a command that exited non-zero was an error even when it had written a valid GLB (a script that fails at its very end); the mesh is now imported with a note. A real failure names the exit code or signal (not the raw status, 256 for exit 1) and the last line the command wrote to stderr; the last 20 lines go to the log.
testers:
  - Any OS: Generate 3D > My generator command, a script that writes the GLB then ends with `exit 1`; the model imports and the status line says the generator exited with code 1.
  - Any OS: a script that prints "out of memory" to stderr and exits 1 without a mesh; the error shows that line; Help > Copy log to clipboard has the last lines.
---
