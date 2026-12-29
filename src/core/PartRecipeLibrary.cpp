// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The library of exact parts (core/PartRecipes.h): recipes of our own, millimetres, Z out of the surface at z = 0; what is
// below it closes the rim on a curved sculpt. Ids stay as they are (projects keep them); names go through tr().
// partRecipeText() puts the measures in front. The last line rounds the hard edges, so one direction per point shades them right.
#include "core/PartRecipes.h"

namespace sf {

const std::vector<PartRecipe>& partRecipes() {
    static const std::vector<PartRecipe> all = {
        {"bolt", "Hex bolt", "screw fastener head",
         {{"w", "Head width", "mm", 6.0f, 80.0f, 21.0f, 0.5f},
          {"h", "Head height", "mm", 2.0f, 40.0f, 7.0f, 0.5f},
          {"e", "Corner", "mm", 0.2f, 4.0f, 0.8f, 0.1f},
          {"s", "Shaft width", "mm", 3.0f, 60.0f, 11.0f, 0.5f, true}},
         R"(_h = cyl(w/2, h, segs=6, z0=0) | bevel(top_rim, min(e, h*0.4))
part = _h | add(cyl(min(s/2, w*0.4), 14, segs=48, z0=-13.8))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=6, z0=-20)"},
        {"capscrew", "Cap screw", "socket allen fastener",
         {{"w", "Head width", "mm", 6.0f, 80.0f, 20.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 40.0f, 6.0f, 0.5f},
          {"k", "Socket width", "mm", 2.0f, 50.0f, 9.0f, 0.5f},
          {"e", "Corner", "mm", 0.2f, 4.0f, 1.2f, 0.1f, true}},
         R"(_h = cyl(w/2, h, segs=64, z0=-1) | bevel(top_rim, min(e, h*0.3), segs=3)
part = _h | cut(cyl(min(k/2, w*0.38), h, segs=6, z0=h*0.3)) | add(cyl(w*0.25, 12, segs=48, z0=-12.8))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"slotscrew", "Slotted screw", "fastener flat",
         {{"w", "Head width", "mm", 6.0f, 80.0f, 18.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 30.0f, 4.0f, 0.5f},
          {"k", "Slot width", "mm", 0.8f, 12.0f, 2.4f, 0.1f}},
         R"(_h = cyl(w/2, h, segs=64, z0=-1) | bevel(top_rim, h*0.25, segs=3)
part = _h | cut(box(w*1.4, min(k, w*0.4), h, z0=h*0.35)) | add(cyl(w*0.25, 12, segs=48, z0=-12.8))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"crossscrew", "Cross screw", "fastener",
         {{"w", "Head width", "mm", 6.0f, 80.0f, 18.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 30.0f, 4.0f, 0.5f},
          {"k", "Slot width", "mm", 0.8f, 12.0f, 2.4f, 0.1f}},
         R"(_k = min(k, w*0.25)
_h = cyl(w/2, h, segs=64, z0=-1) | bevel(top_rim, h*0.25, segs=3)
part = _h | cut(box(w*0.62, _k, h, z0=h*0.35) | add(box(_k, w*0.62, h, z0=h*0.35))) | add(cyl(w*0.25, 12, segs=48, z0=-12.8))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"rivet", "Rivet", "dome round head stud",
         {{"w", "Head width", "mm", 3.0f, 100.0f, 20.0f, 0.5f},
          {"h", "Head height", "mm", 1.0f, 50.0f, 6.0f, 0.5f}},
         R"(part = sphere(w/2, segs=64, rings=32) | scale(1,1,2*h/w) | intersect(box(w*2,w*2,h*4,z0=-h*0.3)) | add(cyl(w*0.25,w/2,segs=48,z0=-w/2+0.2))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"nut", "Hex nut", "fastener",
         {{"w", "Width", "mm", 6.0f, 100.0f, 24.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 50.0f, 8.0f, 0.5f},
          {"k", "Hole width", "mm", 2.0f, 80.0f, 12.0f, 0.5f}},
         R"(part = cyl(w/2, h+2, segs=6, z0=-2) | cut(cyl(min(k/2, w*0.38), h*3+10, segs=64))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=6, z0=-20)"},
        {"washer", "Washer", "ring disc",
         {{"w", "Width", "mm", 6.0f, 200.0f, 40.0f, 0.5f},
          {"h", "Height", "mm", 1.0f, 30.0f, 3.0f, 0.5f},
          {"k", "Hole width", "mm", 2.0f, 180.0f, 20.0f, 0.5f}},
         R"(part = cyl(w/2, h+2, segs=96, z0=-2) | cut(cyl(min(k/2, w*0.45), h*3+10, segs=64))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"wingnut", "Wing nut", "fastener butterfly",
         {{"w", "Width", "mm", 16.0f, 150.0f, 44.0f, 0.5f},
          {"h", "Height", "mm", 6.0f, 60.0f, 18.0f, 0.5f},
          {"t", "Thickness", "mm", 1.5f, 14.0f, 4.0f, 0.5f}},
         R"(_t = min(t, w*0.16)
part = cyl(w*0.18, h*0.6+1, segs=64, z0=-1) | add(box(w*0.36, _t, h*0.8, at=(-w*0.32,0,h*0.6)) | bevel(top_rim, 0.8)) | add(box(w*0.36, _t, h*0.8, at=(w*0.32,0,h*0.6)) | bevel(top_rim, 0.8)) | cut(cyl(w*0.08, h*4, segs=48))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w*0.18, 80, segs=96, z0=-20)"},
        {"spike", "Spike", "cone thorn point",
         {{"w", "Width", "mm", 4.0f, 100.0f, 16.0f, 0.5f},
          {"h", "Height", "mm", 4.0f, 200.0f, 30.0f, 0.5f}},
         R"(part = revolve([(0,-3),(w/2,-3),(w/2,1),(w*0.44,2),(0.3,h),(0,h)], segs=64)
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"pyramid", "Pyramid stud", "punk point square",
         {{"w", "Width", "mm", 4.0f, 100.0f, 18.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 80.0f, 9.0f, 0.5f}},
         R"(part = cone(w*0.7071, 0.4, h, segs=4, z0=0) | add(cyl(w*0.7071, 4, segs=4, z0=-3.8))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w*0.7071, 80, segs=4, z0=-20)"},
        {"flange", "Flange", "pipe ring plate",
         {{"w", "Width", "mm", 20.0f, 300.0f, 80.0f, 0.5f},
          {"h", "Height", "mm", 4.0f, 100.0f, 18.0f, 0.5f},
          {"n", "Bolts", "", 3.0f, 16.0f, 6.0f, 1.0f},
          {"k", "Hole width", "mm", 4.0f, 200.0f, 20.0f, 0.5f},
          {"t", "Plate height", "mm", 2.0f, 40.0f, 8.0f, 0.5f, true}},
         R"(_k = min(k/2, w*0.2)
_r = w*0.225
_t = min(t, h*0.8)
part = cyl(w/2, _t+3, segs=96, z0=-3) | add(cyl(max(_r, _k+w*0.03), h+3, segs=64, z0=-3)) | cut(cyl(_k, h*4+20, segs=64)) | cut(cyl(w*0.05, h*4+20, segs=32), at=[(w*0.375*cos(2*i*pi/n), w*0.375*sin(2*i*pi/n), 0) for i in range(n)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"pipeend", "Pipe end", "tube outlet exhaust",
         {{"w", "Width", "mm", 6.0f, 200.0f, 32.0f, 0.5f},
          {"h", "Height", "mm", 4.0f, 200.0f, 40.0f, 0.5f},
          {"t", "Wall", "mm", 1.0f, 40.0f, 5.0f, 0.5f},
          {"r", "Foot width", "mm", 8.0f, 260.0f, 48.0f, 0.5f}},
         R"(_i = max(w/2 - t, w*0.12)
part = cyl(w/2, h+3, segs=64, z0=-3) | add(cyl(max(r/2, w*0.55), 9, segs=96, z0=-3)) | cut(cyl(_i, h*3+20, segs=64))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"elbow", "Pipe bend", "tube elbow corner",
         {{"w", "Width", "mm", 6.0f, 100.0f, 24.0f, 0.5f},
          {"r", "Bend", "mm", 12.0f, 160.0f, 34.0f, 0.5f},
          {"t", "Wall", "mm", 1.0f, 30.0f, 4.0f, 0.5f}},
         R"(_r = max(r, w*0.8)
_p = [(0,0,-4),(0,0,2)] + [(_r-_r*cos(i*pi/24), 0, 2+_r*sin(i*pi/24)) for i in range(1,13)] + [(_r+8,0,2+_r)]
part = sweep(circle2d(w/2, segs=48), _p) | cut(sweep(circle2d(max(w/2-t, w*0.15), segs=48), [(0,0,-6)] + _p + [(_r+12,0,2+_r)])) | add(cyl(w*0.72, 6, segs=96, z0=-2) | cut(cyl(max(w/2-t, w*0.15), 40, segs=48)))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"ring", "Ring", "torus loop hoop",
         {{"w", "Width", "mm", 8.0f, 200.0f, 40.0f, 0.5f},
          {"t", "Thickness", "mm", 1.0f, 40.0f, 8.0f, 0.5f}},
         R"(_t = min(t, w*0.4)
part = torus(w/2-_t/2, _t/2, segs=96, rings=48))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"porthole", "Porthole", "window round glass",
         {{"w", "Width", "mm", 12.0f, 250.0f, 60.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 60.0f, 8.0f, 0.5f},
          {"n", "Bolts", "", 4.0f, 16.0f, 8.0f, 1.0f},
          {"k", "Glass width", "mm", 6.0f, 200.0f, 38.0f, 0.5f}},
         R"(_k = min(k/2, w*0.36)
_b = (w/2+_k)/2
part = cyl(w/2, h+3, segs=96, z0=-3) | bevel(top_rim, h*0.25, segs=2) | cut(cyl(_k, h*2, segs=96, z0=h*0.35)) | add(cyl((w/2-_k)*0.24, h*0.9, segs=6, z0=h*0.4), at=[(_b*cos(2*i*pi/n), _b*sin(2*i*pi/n), 0) for i in range(n)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"lens", "Lens", "eye camera scope",
         {{"w", "Width", "mm", 8.0f, 200.0f, 40.0f, 0.5f},
          {"h", "Height", "mm", 3.0f, 100.0f, 14.0f, 0.5f},
          {"k", "Glass width", "mm", 4.0f, 180.0f, 28.0f, 0.5f}},
         R"(_k = min(k/2, w*0.42)
part = cyl(w/2, h+3, segs=96, z0=-3) | cut(cyl(_k, h*2, segs=96, z0=h*0.55)) | add(sphere(_k*0.96, segs=64, rings=32) | scale(1,1,0.4), at=[(0,0,h*0.5)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"dome", "Dome light", "lamp button half ball",
         {{"w", "Width", "mm", 6.0f, 200.0f, 36.0f, 0.5f},
          {"h", "Height", "mm", 3.0f, 100.0f, 16.0f, 0.5f},
          {"r", "Base height", "mm", 1.0f, 40.0f, 4.0f, 0.5f}},
         R"(part = cyl(w/2, r+3, segs=96, z0=-3) | add(sphere(w*0.42, segs=64, rings=32) | scale(1,1,(h-0)/(w*0.42)) | intersect(box(w*2,w*2,h*4,z0=0)), at=[(0,0,r-0.2)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"knob", "Knob", "dial grip volume",
         {{"w", "Width", "mm", 8.0f, 200.0f, 36.0f, 0.5f},
          {"h", "Height", "mm", 4.0f, 100.0f, 16.0f, 0.5f},
          {"n", "Grips", "", 6.0f, 32.0f, 16.0f, 1.0f},
          {"e", "Corner", "mm", 0.2f, 6.0f, 2.0f, 0.1f}},
         R"(part = cyl(w/2, h+2, segs=96, z0=-2) | bevel(top_rim, min(e, h*0.3), segs=3) | cut(cyl(w*1.1/n, h*4, segs=24), at=[(w*0.53*cos(2*i*pi/n), w*0.53*sin(2*i*pi/n), h+0) for i in range(n)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"dial", "Dial", "pointer knob switch",
         {{"w", "Width", "mm", 8.0f, 200.0f, 34.0f, 0.5f},
          {"h", "Height", "mm", 3.0f, 80.0f, 10.0f, 0.5f},
          {"t", "Grip width", "mm", 1.5f, 40.0f, 7.0f, 0.5f}},
         R"(part = cyl(w/2, h*0.4+2, segs=96, z0=-2) | bevel(top_rim, h*0.1, segs=2) | add(box(w*0.86, min(t, w*0.4), h*0.8, z0=h*0.2) | bevel(vertical, min(t, w*0.4)*0.4, segs=4))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"gear", "Gear", "cog wheel teeth",
         {{"w", "Width", "mm", 16.0f, 300.0f, 66.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 60.0f, 9.0f, 0.5f},
          {"n", "Teeth", "", 8.0f, 40.0f, 20.0f, 1.0f},
          {"k", "Hole width", "mm", 2.0f, 150.0f, 16.0f, 0.5f}},
         R"(part = gear(n, m=w/(n+2), h=h+2, bore=min(k/2, w*0.3), z0=-2)
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"turbine", "Turbine", "fan jet blades engine",
         {{"w", "Width", "mm", 20.0f, 300.0f, 70.0f, 0.5f},
          {"h", "Height", "mm", 4.0f, 100.0f, 14.0f, 0.5f},
          {"n", "Blades", "", 4.0f, 24.0f, 12.0f, 1.0f}},
         R"(part = pipe(w/2, w*0.43, h+3) | align_z0(-3) | add(cyl(w*0.12, h+2, segs=64, z0=-3) | bevel(top_rim, h*0.2, segs=3)) | add(cyl(w*0.45, 3, segs=96, z0=-3)) | add(box(w*0.36, max(w*0.02, 1), h*0.7) | rotate(30,0,0) | radial(n, r=w*0.27) | translate(0,0,h*0.45))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"nozzle", "Nozzle", "thruster rocket exhaust cone",
         {{"w", "Width", "mm", 10.0f, 250.0f, 50.0f, 0.5f},
          {"h", "Height", "mm", 6.0f, 200.0f, 36.0f, 0.5f},
          {"k", "Throat width", "mm", 4.0f, 150.0f, 24.0f, 0.5f},
          {"t", "Wall", "mm", 1.0f, 20.0f, 3.0f, 0.5f}},
         R"(_k = min(k, w*0.8)/2
_t = min(t, _k*0.7)
part = revolve([(0,-3),(_k+_t,-3),(_k+_t,h*0.15),(_k*0.6+w*0.2,h*0.5),(w/2,h),(w/2-_t,h),(_k*0.6+w*0.2-_t,h*0.5),(_k,h*0.15),(_k,h*0.05),(0,h*0.05)], segs=96)
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"button", "Button", "push key round",
         {{"w", "Width", "mm", 6.0f, 150.0f, 26.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 60.0f, 7.0f, 0.5f},
          {"r", "Frame width", "mm", 8.0f, 200.0f, 34.0f, 0.5f}},
         R"(_r = max(r/2, w*0.56)
part = cyl(_r, 5, segs=96, z0=-3) | cut(cyl(w*0.52, 6, segs=96, z0=0.6)) | add(cyl(w/2, h+2, segs=96, z0=-2) | bevel(top_rim, h*0.25, segs=3))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"plate", "Plate", "sheet armour armor screws",
         {{"w", "Width", "mm", 10.0f, 300.0f, 70.0f, 0.5f},
          {"d", "Depth", "mm", 10.0f, 300.0f, 48.0f, 0.5f},
          {"h", "Height", "mm", 1.0f, 40.0f, 4.0f, 0.5f},
          {"k", "Hole width", "mm", 1.0f, 30.0f, 6.0f, 0.5f},
          {"r", "Corner", "mm", 0.5f, 40.0f, 8.0f, 0.5f, true}},
         R"(_r = min(r, w*0.45, d*0.45)
_x = w/2 - max(_r, k)
_y = d/2 - max(_r, k)
part = extrude2d(rect2d(w, d, r=_r, segs=8), -3, h+3) | cut(cyl(min(k, w*0.2, d*0.2)/2, h*4+20, segs=32), at=[(-_x,-_y,0),(_x,-_y,0),(-_x,_y,0),(_x,_y,0)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = extrude2d(rect2d(w, d, r=min(r, w*0.45, d*0.45), segs=8), -20, 60)"},
        {"hexplate", "Hex plate", "armour armor tile scale",
         {{"w", "Width", "mm", 8.0f, 300.0f, 50.0f, 0.5f},
          {"h", "Height", "mm", 1.0f, 60.0f, 5.0f, 0.5f},
          {"e", "Edge", "mm", 0.2f, 20.0f, 2.5f, 0.1f}},
         R"(part = cyl(w/2, h+3, segs=6, z0=-3) | bevel(top_rim, min(e, h*0.8, w*0.2))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=6, z0=-20)"},
        {"hatch", "Hatch", "door lid cover access",
         {{"w", "Width", "mm", 16.0f, 300.0f, 70.0f, 0.5f},
          {"d", "Depth", "mm", 16.0f, 300.0f, 70.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 50.0f, 6.0f, 0.5f},
          {"r", "Corner", "mm", 0.5f, 60.0f, 12.0f, 0.5f}},
         R"(_r = min(r, w*0.4, d*0.4)
part = extrude2d(rect2d(w, d, r=_r, segs=8), -3, h*0.5+3) | add(extrude2d(rect2d(w*0.8, d*0.8, r=_r*0.8, segs=8), 0, h)) | add(box(w*0.34, d*0.08, h*0.9, at=(0,0,h*1.2)) | bevel(vertical, d*0.03, segs=3))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = extrude2d(rect2d(w, d, r=min(r, w*0.4, d*0.4), segs=8), -20, 60)"},
        {"frame", "Frame", "window border screen",
         {{"w", "Width", "mm", 12.0f, 300.0f, 80.0f, 0.5f},
          {"d", "Depth", "mm", 12.0f, 300.0f, 54.0f, 0.5f},
          {"h", "Height", "mm", 1.0f, 50.0f, 6.0f, 0.5f},
          {"t", "Border", "mm", 1.5f, 60.0f, 7.0f, 0.5f},
          {"r", "Corner", "mm", 0.5f, 60.0f, 8.0f, 0.5f, true}},
         R"(_t = min(t, w*0.35, d*0.35)
_r = min(r, w*0.4, d*0.4)
part = extrude2d(rect2d(w, d, r=_r, segs=8), -3, h+3) | cut(extrude2d(rect2d(w-2*_t, d-2*_t, r=max(_r-_t, 0.5), segs=8), h*0.25, h*3))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = extrude2d(rect2d(w, d, r=min(r, w*0.4, d*0.4), segs=8), -20, 60)"},
        {"vent", "Vent", "slots louvre air",
         {{"w", "Width", "mm", 16.0f, 300.0f, 80.0f, 0.5f},
          {"d", "Depth", "mm", 16.0f, 300.0f, 50.0f, 0.5f},
          {"h", "Height", "mm", 1.5f, 50.0f, 6.0f, 0.5f},
          {"n", "Slots", "", 1.0f, 10.0f, 5.0f, 1.0f}},
         R"(part = extrude2d(rect2d(w, d, r=min(w,d)*0.12, segs=6), -3, h+3) | cut(box(w*0.78, d*0.72/n*0.5, h*2, z0=h*0.2), at=[(0, d*0.72*((i+0.5)/n-0.5), 0) for i in range(n)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = extrude2d(rect2d(w, d, r=min(w,d)*0.12, segs=8), -20, 60)"},
        {"roundvent", "Round vent", "slots air speaker",
         {{"w", "Width", "mm", 12.0f, 300.0f, 60.0f, 0.5f},
          {"h", "Height", "mm", 1.5f, 50.0f, 6.0f, 0.5f},
          {"n", "Slots", "", 2.0f, 9.0f, 5.0f, 1.0f}},
         R"(_b = cyl(w*0.43, h*0.7, segs=96, z0=0) | cut(box(w, w*0.42/n, h*4), at=[(0, w*0.84*((i+0.5)/n-0.5), 0) for i in range(n)])
part = cyl(w/2, h+3, segs=96, z0=-3) | cut(cyl(w*0.42, h*2, segs=96, z0=h*0.2)) | add(_b)
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"grille", "Grille", "speaker holes mesh mic",
         {{"w", "Width", "mm", 16.0f, 300.0f, 70.0f, 0.5f},
          {"h", "Height", "mm", 1.5f, 50.0f, 6.0f, 0.5f},
          {"k", "Hole width", "mm", 2.0f, 30.0f, 6.4f, 0.5f}},
         R"(_p = max(k*1.25, w/9)
_k = min(k/2, _p*0.42)
part = cyl(w/2, h+3, segs=96, z0=-3) | cut(cyl(_k, h*2, segs=6, z0=h*0.2), at=[(_p*(x+0.5*(y%2)), _p*0.875*y, 0) for x in range(-4,5) for y in range(-4,5) if (_p*(x+0.5*(y%2)))*(_p*(x+0.5*(y%2)))+_p*_p*0.766*y*y < (w*0.44-_k)*(w*0.44-_k)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"fins", "Cooling fins", "heat sink radiator ribs",
         {{"w", "Width", "mm", 12.0f, 300.0f, 60.0f, 0.5f},
          {"d", "Depth", "mm", 12.0f, 300.0f, 44.0f, 0.5f},
          {"h", "Height", "mm", 4.0f, 100.0f, 18.0f, 0.5f},
          {"n", "Fins", "", 2.0f, 16.0f, 8.0f, 1.0f}},
         R"(part = box(w, d, h*0.2+3, z0=-3) | add(box(w/n*0.42, d, h, z0=0), at=[(w*((i+0.5)/n-0.5)*0.96, 0, 0) for i in range(n)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = box(w, d, 80, z0=-20)"},
        {"hinge", "Hinge", "door joint",
         {{"w", "Width", "mm", 12.0f, 250.0f, 50.0f, 0.5f},
          {"d", "Depth", "mm", 16.0f, 300.0f, 64.0f, 0.5f},
          {"k", "Pin width", "mm", 2.0f, 60.0f, 10.0f, 0.5f},
          {"t", "Plate height", "mm", 1.0f, 20.0f, 4.0f, 0.5f}},
         R"(part = box(w, d, t+2, z0=-2) | add(cyl(min(k, d*0.4)/2, w, segs=48, axis=x, at=(0,0,t))) | cut(cyl(min(k, d*0.4)*0.6, w*0.02+0.4, segs=48, axis=x), at=[(-w/6,0,t+min(k, d*0.4)*0.62),(w/6,0,t+min(k, d*0.4)*0.62)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = box(w, d, 80, z0=-20)"},
        {"handle", "Handle", "grip bar pull",
         {{"w", "Width", "mm", 20.0f, 300.0f, 80.0f, 0.5f},
          {"h", "Height", "mm", 8.0f, 120.0f, 26.0f, 0.5f},
          {"t", "Thickness", "mm", 3.0f, 40.0f, 9.0f, 0.5f}},
         R"(_t = min(t, h*0.6, w*0.2)
_x = w/2 - _t/2
_c = min(h*0.45, w*0.2)
_z = h - _t/2
_a = [(-_x + _c - _c*cos(i*pi/16), 0, _z - _c + _c*sin(i*pi/16)) for i in range(0,9)]
_b = [(_x - _c + _c*sin(i*pi/16), 0, _z - _c + _c*cos(i*pi/16)) for i in range(0,9)]
part = sweep(circle2d(_t/2, segs=32), [(-_x,0,-3)] + _a + _b + [(_x,0,-3)]) | add(cyl(_t*0.85, 5, segs=48, z0=-3), at=[(-_x,0,0),(_x,0,0)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = box(w, t, 80, z0=-20)"},
        {"eyebolt", "Eye bolt", "ring loop hook hang",
         {{"w", "Width", "mm", 8.0f, 150.0f, 30.0f, 0.5f},
          {"t", "Thickness", "mm", 1.5f, 30.0f, 6.0f, 0.5f}},
         R"(_t = min(t, w*0.3)
part = torus(w/2-_t/2, _t/2, segs=64, rings=32) | rotate(90,0,0) | translate(0,0,w/2+_t*0.4) | add(cyl(w*0.32, _t*0.7+3, segs=64, z0=-3))
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w*0.32, 80, segs=96, z0=-20)"},
        {"socket", "Socket", "jack port plug connector",
         {{"w", "Width", "mm", 8.0f, 150.0f, 34.0f, 0.5f},
          {"h", "Height", "mm", 2.0f, 60.0f, 8.0f, 0.5f},
          {"n", "Pins", "", 2.0f, 8.0f, 3.0f, 1.0f}},
         R"(part = cyl(w/2, h+3, segs=96, z0=-3) | cut(cyl(w*0.38, h*2, segs=96, z0=h*0.3)) | add(cyl(w*0.06, h*0.6, segs=32, z0=h*0.1), at=[(w*0.2*cos(2*i*pi/n), w*0.2*sin(2*i*pi/n), 0) for i in range(n)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"rail", "Rail", "track mount scope",
         {{"w", "Width", "mm", 16.0f, 300.0f, 80.0f, 0.5f},
          {"d", "Depth", "mm", 6.0f, 100.0f, 22.0f, 0.5f},
          {"h", "Height", "mm", 3.0f, 60.0f, 10.0f, 0.5f},
          {"n", "Slots", "", 1.0f, 16.0f, 7.0f, 1.0f}},
         R"(part = box(w, d*0.7, h*0.6+3, z0=-3) | add(box(w, d, h*0.5, z0=h*0.5)) | cut(box(w/n*0.45, d*2, h, z0=h*0.72), at=[(w*((i+0.5)/n-0.5), 0, 0) for i in range(n)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = box(w, d, 80, z0=-20)"},
        {"antenna", "Antenna", "aerial mast rod",
         {{"w", "Foot width", "mm", 4.0f, 100.0f, 16.0f, 0.5f},
          {"h", "Height", "mm", 10.0f, 300.0f, 70.0f, 0.5f},
          {"t", "Thickness", "mm", 0.8f, 20.0f, 3.0f, 0.5f}},
         R"(_t = min(t, w*0.5)
part = revolve([(0,-3),(w/2,-3),(w/2,h*0.04),(w*0.32,h*0.12),(_t/2,h*0.18),(_t*0.35,h*0.95),(0,h*0.95)], segs=48) | add(sphere(_t*0.9, segs=48, rings=24), at=[(0,0,h*0.95)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = cyl(w/2, 80, segs=96, z0=-20)"},
        {"bracket", "Bracket", "angle corner support L",
         {{"w", "Width", "mm", 8.0f, 200.0f, 40.0f, 0.5f},
          {"h", "Height", "mm", 6.0f, 200.0f, 36.0f, 0.5f},
          {"d", "Depth", "mm", 8.0f, 200.0f, 36.0f, 0.5f},
          {"t", "Thickness", "mm", 1.5f, 30.0f, 5.0f, 0.5f}},
         R"(_t = min(t, h*0.3, d*0.3)
part = box(w, d, _t+3, z0=-3) | add(box(w, _t, h+3, at=(0,-d/2+_t/2,h/2-1.5))) | cut(cyl(min(w,d)*0.1, 60, segs=32), at=[(0,d*0.12,0)]) | cut(cyl(min(w,h)*0.1, d, segs=32, axis=y), at=[(0,-d/2,h*0.6)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = box(w, d, 80, z0=-20)"},
        {"step", "Step", "ladder rung tread",
         {{"w", "Width", "mm", 12.0f, 250.0f, 60.0f, 0.5f},
          {"d", "Depth", "mm", 6.0f, 100.0f, 20.0f, 0.5f},
          {"h", "Height", "mm", 3.0f, 80.0f, 12.0f, 0.5f},
          {"n", "Ribs", "", 2.0f, 12.0f, 6.0f, 1.0f}},
         R"(part = box(w, d, h+3, z0=-3) | cut(box(w/n*0.4, d*2, h*0.24, z0=h*0.88), at=[(w*((i+0.5)/n-0.5), 0, 0) for i in range(n)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = box(w, d, 80, z0=-20)"},
        {"keyhole", "Keyhole", "lock escutcheon",
         {{"w", "Width", "mm", 6.0f, 120.0f, 26.0f, 0.5f},
          {"d", "Depth", "mm", 10.0f, 200.0f, 44.0f, 0.5f},
          {"h", "Height", "mm", 1.0f, 30.0f, 4.0f, 0.5f}},
         R"(part = extrude2d(rect2d(w, d, r=min(w,d)*0.45, segs=16), -3, h+3) | cut(cyl(w*0.16, h*3+4, segs=48, z0=h*0.1), at=[(0,d*0.1,0)]) | cut(box(w*0.16, d*0.26, h*3+4, z0=h*0.1), at=[(0,-d*0.05,0)])
part = part | bevel(sharp, 0.3, segs=2))",
         "part = extrude2d(rect2d(w, d, r=min(w,d)*0.45, segs=8), -20, 60)"},
    };
    return all;
}

} // namespace sf
