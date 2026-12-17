---
whats_new: **Eevee lighting options**: the Render window's new **Lighting options** set Eevee's own exposure, view transform, world (flat colour or a Sky, Sunset, Overcast or Softboxes environment with rotation) and a list of lights (angle, height, distance, power, size, colour, on/off), kept in the project.
highlight: Set Eevee's exposure, world and lights in the Render window
tour: none (a section of the Render window, no slide)
added: **Eevee lighting options** (File > Render with... > Eevee > Lighting options): Exposure and View transform (Standard, Filmic, AgX); a World (Flat colour, Sky, Sunset, Overcast or Softboxes, built into the render so no image files are read) with colour or tint, strength and environment rotation; and up to 8 lights (Area, Sun or Point light) with on/off, angle, height, distance, power, size and colour, plus All lights and Turn all lights trims and Reset to look. Studio, Rim and Outdoor are starting points that fill these values. The values are saved in the project and the same keys (`exposure`, `view_transform`, `world`, `world_strength`, `world_colour`, `hdri_rotation`, `light_strength`, `light_angle`, `lights`) work in `render_bridge` from the app, sculptforge-cli and the AI assistant. The viewport's PBR and Lit Sphere settings are not read by this render. Asked for by a member.
member_request: true
testers:
  - Windows, macOS or Linux with Blender: File > Render with... > Eevee (Blender) > Lighting options. Drag Exposure, change a light's Angle, switch a light off, pick Sunset and turn Environment rotation; Hero Still after each change shows it. Reset to look returns to the look's lighting.
  - Save the project, reopen it, open the Render window: the lighting you set is still there.
---
Follows the Studio/Rim/Outdoor exposure fix (fix/eevee-studio-exposure). Studio is a touch calmer than that fix (key 155 W, fill 35 W: unpainted clay no longer clips, more form) and the Outdoor sky bluer. Checked in Blender 4.3.2 and 5.2: the same pictures. New strings are in all 10 languages.
