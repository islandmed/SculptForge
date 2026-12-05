---
fixed: Generate 3D with your own ComfyUI workflow squared the picture before sending it, which changed a wide or tall piece's proportions. It now keeps the picture's own proportions (padded, never cropped or stretched), and a new Image size setting lets it go up to 2048 px (1024 as before by default) (Reported by Ohmio).
---
A test sends a wide transparent picture and a 3000x1500 one: the aspect holds, and the size follows the setting.
