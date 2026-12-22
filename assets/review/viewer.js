// Forge Notes viewer (SculptForge). One self-contained page: no libraries, no network, no dynamic code.
// Everything the reviewer adds is in model space, so it sticks to the model while it turns and lands on the
// artist's model in SculptForge. Text is only ever set with textContent or drawn on a canvas.
(function () {
  'use strict';

  var $ = function (id) { return document.getElementById(id); };
  var data = JSON.parse($('sf-data').textContent);
  var PACK = String(data.id || 'pack');
  var STORE_KEY = 'sf-forge-notes:' + PACK;
  var COLORS = ['#ff4040', '#ffb020', '#3ccf6a', '#3aa0ff', '#c060ff', '#ffffff'];
  var MAX_TEXT = 4000, MAX_NAME = 200, MAX_POINTS = 1000000;

  // ---------- small math (column-major 4x4) ----------
  function v3(x, y, z) { return [x, y, z]; }
  function sub(a, b) { return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]; }
  function add(a, b) { return [a[0] + b[0], a[1] + b[1], a[2] + b[2]]; }
  function mul(a, s) { return [a[0] * s, a[1] * s, a[2] * s]; }
  function dot(a, b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
  function cross(a, b) { return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]; }
  function len(a) { return Math.sqrt(dot(a, a)); }
  function norm(a) { var l = len(a); return l > 1e-12 ? mul(a, 1 / l) : [0, 1, 0]; }
  function perspective(fovy, aspect, near, far) {
    var f = 1 / Math.tan(fovy / 2), nf = 1 / (near - far);
    return [f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, (far + near) * nf, -1, 0, 0, 2 * far * near * nf, 0];
  }
  function lookAt(eye, at, up) {
    var z = norm(sub(eye, at)), x = norm(cross(up, z)), y = cross(z, x);
    return [x[0], y[0], z[0], 0, x[1], y[1], z[1], 0, x[2], y[2], z[2], 0, -dot(x, eye), -dot(y, eye), -dot(z, eye), 1];
  }
  function mat4mul(a, b) {
    var o = new Array(16);
    for (var c = 0; c < 4; c++)
      for (var r = 0; r < 4; r++)
        o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
    return o;
  }
  function clampText(s, n) { s = typeof s === 'string' ? s : ''; return s.length > n ? s.slice(0, n) : s; }
  function round6(x) { return Math.abs(x) < 1e-12 ? 0 : Number(x.toPrecision(7)); }
  function nowIso() { return new Date().toISOString().replace(/\.\d+Z$/, 'Z'); }

  // ---------- the model ----------
  function b64bytes(s) {
    var bin = atob(s), out = new Uint8Array(bin.length);
    for (var i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
    return out;
  }
  // A model from the page's data: positions, triangles, normals and cavity, its Parts' triangle ranges.
  function decode(list) {
    var parts = [], nv = 0, nt = 0;
    (list || []).forEach(function (p) {
      var pos = new Float32Array(b64bytes(p.positions).buffer), idx = new Uint32Array(b64bytes(p.indices).buffer);
      var ao = typeof p.ao === 'string' ? b64bytes(p.ao) : null, col = typeof p.colors === 'string' ? b64bytes(p.colors) : null;
      parts.push({ name: String(p.name || ''), pos: pos, idx: idx, v0: nv, t0: nt, ao: ao && ao.length === pos.length / 3 ? ao : null,
        col: col && col.length === pos.length ? col : null });
      nv += pos.length / 3; nt += idx.length / 3;
    });
    var P = new Float32Array(nv * 3), I = new Uint32Array(nt * 3), N = new Float32Array(nv * 3), C = new Float32Array(nv);
    var AO = new Float32Array(nv).fill(1), COL = new Float32Array(nv * 4);
    parts.forEach(function (p) {
      P.set(p.pos, p.v0 * 3);
      var nvp = p.pos.length / 3;
      for (var q = 0; q < nvp; q++) {
        if (p.ao) AO[p.v0 + q] = p.ao[q] / 255;
        if (p.col) { var o = (p.v0 + q) * 4; COL[o] = p.col[q * 3] / 255; COL[o + 1] = p.col[q * 3 + 1] / 255; COL[o + 2] = p.col[q * 3 + 2] / 255; COL[o + 3] = 1; }
      }
      for (var i = 0; i < p.idx.length; i++) I[p.t0 * 3 + i] = Math.min(p.idx[i] + p.v0, nv - 1);
    });
    for (var t = 0; t < nt; t++) {
      var a = I[t * 3] * 3, b = I[t * 3 + 1] * 3, c = I[t * 3 + 2] * 3;
      var e1x = P[b] - P[a], e1y = P[b + 1] - P[a + 1], e1z = P[b + 2] - P[a + 2];
      var e2x = P[c] - P[a], e2y = P[c + 1] - P[a + 1], e2z = P[c + 2] - P[a + 2];
      var nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
      for (var k = 0; k < 3; k++) { var v = I[t * 3 + k] * 3; N[v] += nx; N[v + 1] += ny; N[v + 2] += nz; }
    }
    for (var v3i = 0; v3i < nv * 3; v3i += 3) {
      var l = Math.hypot(N[v3i], N[v3i + 1], N[v3i + 2]) || 1; N[v3i] /= l; N[v3i + 1] /= l; N[v3i + 2] /= l;
    }
    // Cavity: how far each vertex sits below the average of its neighbours, along its normal (creases darken, ridges
    // catch light), scaled by the local edge length so it reads the same on any density; one smoothing pass.
    var sum = new Float32Array(nv * 3), cnt = new Float32Array(nv), edge = new Float32Array(nv);
    for (var t1 = 0; t1 < nt; t1++)
      for (var k1 = 0; k1 < 3; k1++) {
        var a1 = I[t1 * 3 + k1], b1 = I[t1 * 3 + (k1 + 1) % 3];
        var dx = P[b1 * 3] - P[a1 * 3], dy = P[b1 * 3 + 1] - P[a1 * 3 + 1], dz = P[b1 * 3 + 2] - P[a1 * 3 + 2], el = Math.sqrt(dx * dx + dy * dy + dz * dz);
        sum[a1 * 3] += P[b1 * 3]; sum[a1 * 3 + 1] += P[b1 * 3 + 1]; sum[a1 * 3 + 2] += P[b1 * 3 + 2]; cnt[a1]++; edge[a1] += el;
        sum[b1 * 3] += P[a1 * 3]; sum[b1 * 3 + 1] += P[a1 * 3 + 1]; sum[b1 * 3 + 2] += P[a1 * 3 + 2]; cnt[b1]++; edge[b1] += el;
      }
    for (var w = 0; w < nv; w++) {
      if (!cnt[w]) continue;
      var d = ((sum[w * 3] / cnt[w] - P[w * 3]) * N[w * 3] + (sum[w * 3 + 1] / cnt[w] - P[w * 3 + 1]) * N[w * 3 + 1] +
        (sum[w * 3 + 2] / cnt[w] - P[w * 3 + 2]) * N[w * 3 + 2]) / (edge[w] / cnt[w] + 1e-12);
      C[w] = Math.max(-1, Math.min(1, d * 3));
    }
    var S = new Float32Array(nv), n2 = new Float32Array(nv);
    for (var t2 = 0; t2 < nt; t2++)
      for (var k2 = 0; k2 < 3; k2++) { var a2 = I[t2 * 3 + k2], b2 = I[t2 * 3 + (k2 + 1) % 3]; S[a2] += C[b2]; n2[a2]++; S[b2] += C[a2]; n2[b2]++; }
    for (var w2 = 0; w2 < nv; w2++) if (n2[w2]) C[w2] = 0.5 * C[w2] + 0.5 * S[w2] / n2[w2];
    return { parts: parts, P: P, I: I, N: N, C: C, AO: AO, COL: COL, nv: nv, nt: nt };
  }
  var model = decode(data.parts), before = data.before && Array.isArray(data.before.parts) ? decode(data.before.parts) : null;
  var parts = model.parts, P = model.P, I = model.I, N = model.N, totalV = model.nv, totalT = model.nt;
  var bmin = [Infinity, Infinity, Infinity], bmax = [-Infinity, -Infinity, -Infinity];
  for (var q = 0; q < totalV; q++)
    for (var d = 0; d < 3; d++) { var x = P[q * 3 + d]; if (x < bmin[d]) bmin[d] = x; if (x > bmax[d]) bmax[d] = x; }
  if (!totalV) { bmin = [-1, -1, -1]; bmax = [1, 1, 1]; }
  var center = mul(add(bmin, bmax), 0.5), diag = Math.max(len(sub(bmax, bmin)), 1e-6);
  function partOfTriangle(t) {
    for (var i = parts.length - 1; i >= 0; i--) if (t >= parts[i].t0) return parts[i].name;
    return '';
  }

  // ---------- picking: a BVH over the triangles ----------
  var bvh = (function () {
    var n = totalT, order = new Uint32Array(n), cx = new Float32Array(n * 3), tb = new Float32Array(n * 6);
    for (var t = 0; t < n; t++) {
      order[t] = t;
      for (var d = 0; d < 3; d++) {
        var a = P[I[t * 3] * 3 + d], b = P[I[t * 3 + 1] * 3 + d], c = P[I[t * 3 + 2] * 3 + d];
        tb[t * 6 + d] = Math.min(a, b, c); tb[t * 6 + 3 + d] = Math.max(a, b, c); cx[t * 3 + d] = (a + b + c) / 3;
      }
    }
    var cap = Math.max(1, Math.ceil(n / 2)) * 2 + 1;
    var box = new Float32Array(cap * 6), left = new Int32Array(cap), start = new Uint32Array(cap), count = new Uint32Array(cap);
    var used = 0, stack = [];
    function make(s, e) {
      var id = used++;
      var lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
      for (var i = s; i < e; i++) {
        var t = order[i];
        for (var d = 0; d < 3; d++) { lo[d] = Math.min(lo[d], tb[t * 6 + d]); hi[d] = Math.max(hi[d], tb[t * 6 + 3 + d]); }
      }
      for (var d2 = 0; d2 < 3; d2++) { box[id * 6 + d2] = lo[d2]; box[id * 6 + 3 + d2] = hi[d2]; }
      start[id] = s; count[id] = e - s; left[id] = -1;
      return id;
    }
    if (n) stack.push(make(0, n));
    while (stack.length) {
      var id = stack.pop(), s = start[id], e = s + count[id];
      if (e - s <= 8) continue;
      var ext = [box[id * 6 + 3] - box[id * 6], box[id * 6 + 4] - box[id * 6 + 1], box[id * 6 + 5] - box[id * 6 + 2]];
      var ax = ext[0] > ext[1] ? (ext[0] > ext[2] ? 0 : 2) : (ext[1] > ext[2] ? 1 : 2);
      var mid = (box[id * 6 + ax] + box[id * 6 + 3 + ax]) / 2, i = s, j = e - 1;
      while (i <= j) {
        if (cx[order[i] * 3 + ax] < mid) i++;
        else { var tmp = order[i]; order[i] = order[j]; order[j] = tmp; j--; }
      }
      if (i === s || i === e) i = (s + e) >> 1;
      var l = make(s, i); make(i, e);
      left[id] = l; count[id] = 0;
      stack.push(l, l + 1);
    }
    function slab(id, o, inv, tmax) {
      var t0 = 0, t1 = tmax;
      for (var d = 0; d < 3; d++) {
        var a = (box[id * 6 + d] - o[d]) * inv[d], b = (box[id * 6 + 3 + d] - o[d]) * inv[d];
        if (a > b) { var tt = a; a = b; b = tt; }
        if (a > t0) t0 = a; if (b < t1) t1 = b;
        if (t0 > t1) return false;
      }
      return true;
    }
    return function (o, dir) {
      if (!n) return null;
      var inv = [1 / dir[0], 1 / dir[1], 1 / dir[2]], best = Infinity, bt = -1, st = [0];
      while (st.length) {
        var id = st.pop();
        if (!slab(id, o, inv, best)) continue;
        if (left[id] >= 0) { st.push(left[id], left[id] + 1); continue; }
        for (var i = start[id], e = i + count[id]; i < e; i++) {
          var t = order[i], a = I[t * 3] * 3, b = I[t * 3 + 1] * 3, c = I[t * 3 + 2] * 3;
          var e1 = [P[b] - P[a], P[b + 1] - P[a + 1], P[b + 2] - P[a + 2]], e2 = [P[c] - P[a], P[c + 1] - P[a + 1], P[c + 2] - P[a + 2]];
          var pv = cross(dir, e2), det = dot(e1, pv);
          if (Math.abs(det) < 1e-14) continue;
          var id2 = 1 / det, tv = [o[0] - P[a], o[1] - P[a + 1], o[2] - P[a + 2]], u = dot(tv, pv) * id2;
          if (u < 0 || u > 1) continue;
          var qv = cross(tv, e1), w = dot(dir, qv) * id2;
          if (w < 0 || u + w > 1) continue;
          var tt = dot(e2, qv) * id2;
          if (tt > 1e-9 && tt < best) { best = tt; bt = t; }
        }
      }
      if (bt < 0) return null;
      var A = I[bt * 3] * 3, B = I[bt * 3 + 1] * 3, C = I[bt * 3 + 2] * 3;
      var nrm = norm(cross([P[B] - P[A], P[B + 1] - P[A + 1], P[B + 2] - P[A + 2]], [P[C] - P[A], P[C + 1] - P[A + 1], P[C + 2] - P[A + 2]]));
      if (dot(nrm, dir) > 0) nrm = mul(nrm, -1);
      return { t: best, p: add(o, mul(dir, best)), n: nrm, part: partOfTriangle(bt) };
    };
  })();

  // ---------- camera ----------
  // The eye looks at `target` from target + distance * (sin yaw cos pitch, sin pitch, cos yaw cos pitch).
  var cam = { target: center.slice(), yaw: 0.45, pitch: 0.12, distance: diag * 1.25, fov: 40 * Math.PI / 180 };
  function eyeDir(c) { return [Math.sin(c.yaw) * Math.cos(c.pitch), Math.sin(c.pitch), Math.cos(c.yaw) * Math.cos(c.pitch)]; }
  function eyePos(c) { return add(c.target, mul(eyeDir(c), c.distance)); }
  function fitDistance() {
    // The model about 85% of the view's height (or width, on a tall screen), from any side.
    var e = sub(bmax, bmin), t = Math.tan(cam.fov / 2), r = Math.hypot(e[0], e[2]) / 2, aspect = W / Math.max(H, 1);
    return Math.max(e[1] / 2 / (0.85 * t), r / (0.85 * t * aspect)) + r * 0.6;
  }
  function frameAll() { ui.sway = false; flyTo({ target: center.slice(), yaw: 0.45, pitch: 0.12, distance: fitDistance(), fov: cam.fov }); } // the home view: front, three-quarter

  // ---------- GL ----------
  var canvas = $('gl'), overlay = $('overlay'), ctx2 = overlay.getContext('2d');
  var gl = canvas.getContext('webgl2', { antialias: true }) || canvas.getContext('webgl', { antialias: true });
  var hasGl = !!gl && (typeof WebGL2RenderingContext !== 'undefined' && gl instanceof WebGL2RenderingContext || !!gl.getExtension('OES_element_index_uint'));
  if (!hasGl) $('nogl').hidden = false;

  function shader(type, src) {
    var s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s); return s;
  }
  function program(vs, fs) {
    var p = gl.createProgram();
    gl.attachShader(p, shader(gl.VERTEX_SHADER, vs)); gl.attachShader(p, shader(gl.FRAGMENT_SHADER, fs)); gl.linkProgram(p);
    return p;
  }
  var meshProg, lineProg, wireProg, shadowProg, buf = {}, wireCount = 0, lineCount = 0, reveal = { t0: 0, v: 1 };
  if (hasGl) {
    meshProg = program(
      'attribute vec3 aPos; attribute vec3 aNrm; attribute float aCav; attribute float aAo; attribute vec4 aCol;' +
      'uniform mat4 uMvp; uniform mat4 uView;' +
      'varying vec3 vN; varying vec3 vV; varying float vCav; varying float vAo; varying vec4 vCol;' +
      'void main(){ vN = mat3(uView) * aNrm; vV = (uView * vec4(aPos,1.0)).xyz; vCav = aCav; vAo = aAo; vCol = aCol;' +
      ' gl_Position = uMvp * vec4(aPos,1.0); }',
      // A studio light in view space: a warm key from the upper left, a cool fill, a cool rim from behind, the baked
      // occlusion and the cavity in the creases. Clay: a warm matte clay. Lit: neutral grey, sharper highlight.
      // Gold: a polished metal reflecting a soft studio (a bright top, a dark floor).
      'precision mediump float; varying vec3 vN; varying vec3 vV; varying float vCav; varying float vAo; varying vec4 vCol;' +
      'uniform float uLook;' +
      'void main(){ vec3 n = normalize(vN); if (!gl_FrontFacing) n = -n; vec3 v = normalize(-vV);' +
      ' vec3 key = normalize(vec3(-0.55,0.65,0.55)), fill = normalize(vec3(0.7,0.1,0.45)), rimL = normalize(vec3(0.35,0.45,-0.85));' +
      ' float ndv = max(dot(n,v),0.0); float wrap = max((dot(n,key) + 0.3) / 1.3, 0.0); float f = max(dot(n,fill),0.0);' +
      ' float rim = pow(1.0 - ndv, 3.0) * (0.3 + 0.7 * max(dot(n,rimL) + 0.6, 0.0));' +
      ' float occ = clamp(1.0 + vCav * 0.9, 0.5, 1.12) * mix(0.35, 1.0, vAo); vec3 h = normalize(key + v);' +
      ' vec3 paint = pow(vCol.rgb, vec3(2.2));' +
      ' vec3 c;' +
      ' if (uLook < 1.5) {' +
      '  vec3 albedo = mix(mix(vec3(0.62,0.52,0.45), vec3(0.50,0.51,0.53), uLook), paint, vCol.a);' +
      '  float spec = pow(max(dot(n,h),0.0), mix(20.0, 48.0, uLook)) * mix(0.10, 0.22, uLook);' +
      '  c = albedo * (vec3(1.0,0.93,0.84) * wrap * 1.05 + vec3(0.45,0.55,0.75) * f * 0.22 + vec3(0.10,0.10,0.12)) * occ' +
      '    + vec3(0.55,0.70,1.0) * rim * 0.35 * mix(0.6, 1.0, vAo) + vec3(spec) * occ;' +
      ' } else {' +
      '  vec3 gold = mix(vec3(1.0,0.68,0.24), paint, vCol.a * 0.6); vec3 r = reflect(-v, n);' +
      '  float sky = smoothstep(-0.2, 0.95, r.y); vec3 env = mix(vec3(0.03,0.025,0.02), vec3(0.95,0.88,0.78), sky * sky)' +
      '   + vec3(2.2) * pow(max(dot(r, key),0.0), 24.0) + vec3(0.6,0.7,0.9) * pow(max(dot(r, rimL),0.0), 6.0);' +
      '  float fres = 0.65 + 0.35 * pow(1.0 - ndv, 5.0);' +
      '  c = gold * env * fres * mix(0.25, 1.0, vAo) * clamp(1.0 + vCav * 0.6, 0.55, 1.1) + gold * wrap * 0.12 * occ;' +
      ' }' +
      ' c = c / (1.0 + c * 0.35);' +
      ' gl_FragColor = vec4(pow(c * 1.25, vec3(1.0/2.2)), 1.0); }');
    wireProg = program('attribute vec3 aPos; uniform mat4 uMvp; void main(){ gl_Position = uMvp * vec4(aPos,1.0); }',
      'precision mediump float; void main(){ gl_FragColor = vec4(0.08,0.08,0.1,0.55); }');
    // Thick lines on the model: each segment a quad, widened in screen space, pulled a little toward the eye so it
    // sits on the surface without fighting it, and depth-tested so the back of the model hides it.
    lineProg = program(
      'attribute vec3 aA; attribute vec3 aB; attribute vec2 aCorner; attribute vec3 aColor; attribute vec2 aWidth; attribute vec2 aT;' +
      'uniform mat4 uMvp; uniform vec2 uViewport; uniform vec3 uEye; uniform float uLift; uniform float uWidthMul; uniform float uWidthAdd;' +
      'varying vec3 vColor; varying float vT;' +
      'void main(){ vec3 a = aA + normalize(uEye - aA) * uLift; vec3 b = aB + normalize(uEye - aB) * uLift;' +
      ' vec4 ca = uMvp * vec4(a,1.0); vec4 cb = uMvp * vec4(b,1.0); vec4 c = aCorner.x < 0.5 ? ca : cb;' +
      ' vec2 sa = ca.xy / max(ca.w,1e-6) * uViewport * 0.5; vec2 sb = cb.xy / max(cb.w,1e-6) * uViewport * 0.5;' +
      ' vec2 d = sb - sa; d = length(d) > 1e-4 ? normalize(d) : vec2(1.0,0.0); vec2 nn = vec2(-d.y, d.x);' +
      ' float wd = (aCorner.x < 0.5 ? aWidth.x : aWidth.y) * uWidthMul + uWidthAdd;' +
      ' vec2 off = (nn * aCorner.y + d * (aCorner.x < 0.5 ? -1.0 : 1.0)) * wd * 0.5;' +
      ' c.xy += off / (uViewport * 0.5) * c.w; if (c.w <= 0.0) c = vec4(2.0,2.0,2.0,1.0);' +
      ' vColor = aColor; vT = aCorner.x < 0.5 ? aT.x : aT.y; gl_Position = c; }',
      'precision mediump float; varying vec3 vColor; varying float vT; uniform vec4 uTint; uniform float uReveal;' +
      'void main(){ if (vT > uReveal) discard; gl_FragColor = vec4(uTint.a < 0.0 ? vColor : uTint.rgb, abs(uTint.a)); }');
    // A soft contact shadow on the floor under the model.
    shadowProg = program(
      'attribute vec2 aQ; uniform mat4 uMvp; uniform vec3 uC; uniform vec2 uR; varying vec2 vQ;' +
      'void main(){ vQ = aQ; gl_Position = uMvp * vec4(uC + vec3(aQ.x * uR.x, 0.0, aQ.y * uR.y), 1.0); }',
      'precision mediump float; varying vec2 vQ; uniform float uA;' +
      'void main(){ float d = length(vQ); float a = (1.0 - smoothstep(0.15, 1.0, d)); gl_FragColor = vec4(0.0, 0.0, 0.0, a * a * uA); }');
    buf.quad = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, buf.quad);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1]), gl.STATIC_DRAW);
    model.gl = upload(model);
    if (before) before.gl = upload(before);
    buf.line = gl.createBuffer();
  }
  function upload(m) {
    var g = {};
    g.pos = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, g.pos); gl.bufferData(gl.ARRAY_BUFFER, m.P, gl.STATIC_DRAW);
    g.nrm = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, g.nrm); gl.bufferData(gl.ARRAY_BUFFER, m.N, gl.STATIC_DRAW);
    g.cav = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, g.cav); gl.bufferData(gl.ARRAY_BUFFER, m.C, gl.STATIC_DRAW);
    g.ao = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, g.ao); gl.bufferData(gl.ARRAY_BUFFER, m.AO, gl.STATIC_DRAW);
    g.col = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, g.col); gl.bufferData(gl.ARRAY_BUFFER, m.COL, gl.STATIC_DRAW);
    g.idx = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, g.idx); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, m.I, gl.STATIC_DRAW);
    return g;
  }
  function buildWire() {
    // Each edge once: the (a, b) with a < b of every triangle (an open border's other half is rare in a preview).
    var out = [];
    for (var t = 0; t < totalT; t++)
      for (var k = 0; k < 3; k++) {
        var a = I[t * 3 + k], b = I[t * 3 + (k + 1) % 3];
        if (a < b) out.push(a, b);
      }
    buf.wire = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, buf.wire);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint32Array(out), gl.STATIC_DRAW); wireCount = out.length;
  }

  // ---------- state ----------
  var state = { who: '', marks: [], pins: [], views: [], next: 1 };
  var undoStack = [];
  var LOOKS = ['clay', 'lit', 'gold'];
  var ui = { tool: 'view', color: 0, look: LOOKS.indexOf(data.look) >= 0 ? data.look : 'clay', shadow: true, wire: false, spin: false, sway: true, sway0: 0, activeView: '', unit: 'mm', measure: [], compare: false, split: 0.5 };
  function load() {
    try {
      var s = JSON.parse(localStorage.getItem(STORE_KEY) || 'null');
      if (s && typeof s === 'object') {
        state.who = clampText(s.who, 60);
        state.marks = Array.isArray(s.marks) ? s.marks.filter(validMark) : [];
        state.pins = Array.isArray(s.pins) ? s.pins.filter(validPin) : [];
        state.views = Array.isArray(s.views) ? s.views.filter(validView) : [];
        state.next = Math.max(1, Math.floor(Number(s.next) || 1));
      }
    } catch (e) { /* private window or blocked storage: start empty */ }
  }
  function persist() {
    try { localStorage.setItem(STORE_KEY, JSON.stringify(state)); } catch (e) { /* full or blocked: Save notes still works */ }
  }
  function finiteVec(a) { return Array.isArray(a) && a.length === 3 && a.every(function (x) { return typeof x === 'number' && isFinite(x); }); }
  function validMark(m) {
    return m && typeof m === 'object' && ['stroke', 'arrow', 'circle', 'text'].indexOf(m.kind) >= 0 && Array.isArray(m.points) &&
      m.points.length >= 1 && m.points.every(finiteVec);
  }
  function validPin(p) { return p && typeof p === 'object' && finiteVec(p.position) && Array.isArray(p.thread); }
  function validView(v) { return v && typeof v === 'object' && finiteVec(v.target) && isFinite(v.yaw) && isFinite(v.pitch) && v.distance > 0; }
  function newId(prefix) { return prefix + (state.next++); }
  function author() { return state.who || 'Reviewer'; }
  function colorOf(m) { return /^#[0-9a-f]{6}$/i.test(m.color) ? m.color : COLORS[0]; }
  function inActiveView(kind, id) {
    if (!ui.activeView) return true;
    var v = state.views.filter(function (x) { return x.id === ui.activeView; })[0];
    if (!v) return true;
    return (kind === 'mark' ? v.marks : v.pins).indexOf(id) >= 0;
  }
  function changed() { persist(); rebuildLines(); renderLists(); requestDraw(); }
  function showSide(on) { document.body.classList.toggle('collapsed', !on); $('sideToggle').classList.toggle('on', on); resize(); }

  // ---------- lines on the model (strokes, circles) ----------
  function circlePoints(m) {
    if (m.points.length > 2) return m.points.slice(1); // the outline as it lies on the surface
    var c = m.points[0], n = norm(m.normal || [0, 1, 0]), r = m.radius || diag * 0.02;
    var u = norm(Math.abs(n[1]) < 0.9 ? cross(n, [0, 1, 0]) : cross(n, [1, 0, 0])), w = cross(n, u), out = [];
    for (var i = 0; i <= 48; i++) {
      var a = i / 48 * Math.PI * 2;
      out.push(add(c, add(mul(u, Math.cos(a) * r), mul(w, Math.sin(a) * r))));
    }
    return out;
  }
  // A pen line's width along it: the pen's pressure (0-1 per point, when it had one) and a taper at both ends, so it
  // reads like ink: thin in, full, thin out.
  function strokeWidths(m) {
    var n = m.points.length, out = new Array(n), taper = Math.min(8, Math.floor(n / 3));
    for (var i = 0; i < n; i++) {
      var p = Array.isArray(m.widths) && typeof m.widths[i] === 'number' ? Math.max(0.15, Math.min(1, m.widths[i])) : 1;
      var t = taper ? Math.min(1, (Math.min(i, n - 1 - i) + 0.5) / taper) : 1;
      out[i] = p * (0.35 + 0.65 * Math.sin(t * Math.PI / 2));
    }
    return out;
  }
  function hexRgb(h) { return [parseInt(h.slice(1, 3), 16) / 255, parseInt(h.slice(3, 5), 16) / 255, parseInt(h.slice(5, 7), 16) / 255]; }
  function rebuildLines() {
    if (!hasGl) return;
    var out = [];
    state.marks.forEach(function (m) {
      if (!inActiveView('mark', m.id)) return;
      var pts = m.kind === 'stroke' ? m.points : m.kind === 'circle' ? circlePoints(m) : null;
      if (!pts) return;
      var col = hexRgb(colorOf(m)), w = Math.min(Math.max(Number(m.width) || 3, 1), 24);
      var ws = m.kind === 'stroke' ? strokeWidths(m) : null, last = Math.max(1, pts.length - 1);
      for (var i = 0; i + 1 < pts.length; i++) {
        var a = pts[i], b = pts[i + 1], wa = ws ? w * ws[i] : w, wb = ws ? w * ws[i + 1] : w, ta = i / last, tb = (i + 1) / last;
        [[0, -1], [1, -1], [1, 1], [0, -1], [1, 1], [0, 1]].forEach(function (c) {
          out.push(a[0], a[1], a[2], b[0], b[1], b[2], c[0], c[1], col[0], col[1], col[2], wa, wb, ta, tb);
        });
      }
    });
    gl.bindBuffer(gl.ARRAY_BUFFER, buf.line); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(out), gl.DYNAMIC_DRAW);
    lineCount = out.length / 15;
  }

  // ---------- drawing ----------
  var dpr = 1, W = 1, H = 1, mvp = null, view = null, drawPending = false;
  function resize() {
    dpr = Math.min(window.devicePixelRatio || 1, 2);
    var r = canvas.getBoundingClientRect();
    W = Math.max(1, Math.round(r.width)); H = Math.max(1, Math.round(r.height));
    canvas.width = overlay.width = Math.round(W * dpr); canvas.height = overlay.height = Math.round(H * dpr);
    requestDraw();
  }
  function requestDraw() { if (!drawPending) { drawPending = true; requestAnimationFrame(draw); } }
  function matrices() {
    var eye = eyePos(cam), up = Math.abs(Math.cos(cam.pitch)) < 1e-3 ? [0, 0, -1] : [0, 1, 0];
    view = lookAt(eye, cam.target, up);
    var near = Math.max(cam.distance - diag * 2, cam.distance * 0.01, diag * 1e-4), far = cam.distance + diag * 2;
    mvp = mat4mul(perspective(cam.fov, W / H, near, far), view);
  }
  function attrib(p, name, buffer, size, stride, offset) {
    var loc = gl.getAttribLocation(p, name);
    if (loc < 0) return;
    gl.bindBuffer(gl.ARRAY_BUFFER, buffer); gl.enableVertexAttribArray(loc);
    gl.vertexAttribPointer(loc, size, gl.FLOAT, false, stride || 0, offset || 0);
  }
  function disableAttribs() { for (var i = 0; i < 8; i++) gl.disableVertexAttribArray(i); }
  function drawModel(m) {
    gl.useProgram(meshProg); disableAttribs();
    attrib(meshProg, 'aPos', m.gl.pos, 3); attrib(meshProg, 'aNrm', m.gl.nrm, 3); attrib(meshProg, 'aCav', m.gl.cav, 1);
    attrib(meshProg, 'aAo', m.gl.ao, 1); attrib(meshProg, 'aCol', m.gl.col, 4);
    gl.uniformMatrix4fv(gl.getUniformLocation(meshProg, 'uMvp'), false, mvp);
    gl.uniformMatrix4fv(gl.getUniformLocation(meshProg, 'uView'), false, view);
    gl.uniform1f(gl.getUniformLocation(meshProg, 'uLook'), LOOKS.indexOf(ui.look));
    gl.enable(gl.POLYGON_OFFSET_FILL); gl.polygonOffset(1, 1);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, m.gl.idx); gl.drawElements(gl.TRIANGLES, m.I.length, gl.UNSIGNED_INT, 0);
    gl.disable(gl.POLYGON_OFFSET_FILL);
  }
  var lastT = 0;
  function draw(time) {
    drawPending = false;
    if (ui.sway) {
      // The opening: a slow sway around the front three-quarter view, the face always in sight, until a first touch.
      if (!ui.sway0) ui.sway0 = time;
      cam.yaw = 0.45 + 0.7 * Math.sin((time - ui.sway0) / 1000 * 0.45);
      requestDraw();
    } else if (ui.spin) {
      if (lastT) cam.yaw += Math.min((time - lastT) / 1000, 0.1) * 0.5;
      lastT = time; requestDraw();
    } else lastT = 0;
    stepFly(time);
    matrices();
    if (hasGl) {
      gl.viewport(0, 0, canvas.width, canvas.height);
      gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
      gl.enable(gl.DEPTH_TEST);
      if (ui.shadow) {
        gl.useProgram(shadowProg); disableAttribs(); attrib(shadowProg, 'aQ', buf.quad, 2);
        gl.uniformMatrix4fv(gl.getUniformLocation(shadowProg, 'uMvp'), false, mvp);
        var ext = sub(bmax, bmin);
        gl.uniform3f(gl.getUniformLocation(shadowProg, 'uC'), center[0], bmin[1] - diag * 0.002, center[2]);
        gl.uniform2f(gl.getUniformLocation(shadowProg, 'uR'), Math.max(ext[0], ext[2] * 0.6) * 0.75 + diag * 0.08, Math.max(ext[2], ext[0] * 0.6) * 0.75 + diag * 0.08);
        gl.uniform1f(gl.getUniformLocation(shadowProg, 'uA'), 0.55);
        gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.depthMask(false);
        gl.drawArrays(gl.TRIANGLES, 0, 6);
        gl.depthMask(true); gl.disable(gl.BLEND);
      }
      // Before / after: the earlier model left of the split, this one right of it.
      var split = ui.compare && before ? Math.round(ui.split * canvas.width) : 0;
      if (split > 0) {
        gl.enable(gl.SCISSOR_TEST);
        gl.scissor(0, 0, split, canvas.height); drawModel(before);
        gl.scissor(split, 0, canvas.width - split, canvas.height); drawModel(model);
        gl.disable(gl.SCISSOR_TEST);
      } else drawModel(model);
      if (ui.wire) {
        if (!buf.wire) buildWire();
        gl.useProgram(wireProg); disableAttribs(); attrib(wireProg, 'aPos', model.gl.pos, 3);
        gl.uniformMatrix4fv(gl.getUniformLocation(wireProg, 'uMvp'), false, mvp);
        gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.depthMask(false);
        gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, buf.wire); gl.drawElements(gl.LINES, wireCount, gl.UNSIGNED_INT, 0);
        gl.depthMask(true); gl.disable(gl.BLEND);
      }
      if (lineCount) {
        // Ink: a soft glow of its colour, a dark edge so it reads on any surface, then the line; drawn in as it appears.
        gl.useProgram(lineProg); disableAttribs();
        var st = 60, U = function (n) { return gl.getUniformLocation(lineProg, n); };
        attrib(lineProg, 'aA', buf.line, 3, st, 0); attrib(lineProg, 'aB', buf.line, 3, st, 12); attrib(lineProg, 'aCorner', buf.line, 2, st, 24);
        attrib(lineProg, 'aColor', buf.line, 3, st, 32); attrib(lineProg, 'aWidth', buf.line, 2, st, 44); attrib(lineProg, 'aT', buf.line, 2, st, 52);
        gl.uniformMatrix4fv(U('uMvp'), false, mvp);
        gl.uniform2f(U('uViewport'), canvas.width / dpr, canvas.height / dpr);
        gl.uniform3fv(U('uEye'), eyePos(cam));
        gl.uniform1f(U('uLift'), diag * 0.003);
        var rv = reveal.v < 1 ? Math.min(1, (time - reveal.t0) / 900) : 1;
        if (rv < 1) requestDraw(); else reveal.v = 1;
        if (!reveal.t0 && reveal.v < 1) { reveal.t0 = time; rv = 0; }
        gl.uniform1f(U('uReveal'), rv * 1.0001);
        gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.depthMask(false);
        gl.uniform1f(U('uWidthMul'), 3.2); gl.uniform1f(U('uWidthAdd'), 4.0); gl.uniform4f(U('uTint'), 0, 0, 0, -0.16);
        gl.drawArrays(gl.TRIANGLES, 0, lineCount);
        gl.uniform1f(U('uWidthMul'), 1.0); gl.uniform1f(U('uWidthAdd'), 3.0); gl.uniform4f(U('uTint'), 0.03, 0.03, 0.04, 0.7);
        gl.drawArrays(gl.TRIANGLES, 0, lineCount);
        gl.depthMask(true);
        gl.uniform1f(U('uWidthAdd'), 0.0); gl.uniform4f(U('uTint'), 0, 0, 0, -1);
        gl.drawArrays(gl.TRIANGLES, 0, lineCount);
        gl.disable(gl.BLEND);
      }
    }
    drawOverlay();
  }
  // Screen position (CSS px) of a model point, or null behind the eye.
  function project(p) {
    var x = mvp[0] * p[0] + mvp[4] * p[1] + mvp[8] * p[2] + mvp[12], y = mvp[1] * p[0] + mvp[5] * p[1] + mvp[9] * p[2] + mvp[13];
    var w = mvp[3] * p[0] + mvp[7] * p[1] + mvp[11] * p[2] + mvp[15];
    if (w <= 1e-9) return null;
    return [(x / w * 0.5 + 0.5) * W, (0.5 - y / w * 0.5) * H];
  }
  function visible(p) {
    var eye = eyePos(cam), d = sub(p, eye), l = len(d), hit = bvh(eye, mul(d, 1 / l));
    return !hit || hit.t >= l - diag * 0.004;
  }
  function rayAt(x, y) {
    var nx = x / W * 2 - 1, ny = 1 - y / H * 2, f = Math.tan(cam.fov / 2), eye = eyePos(cam);
    var z = norm(sub(eye, cam.target)), up = Math.abs(Math.cos(cam.pitch)) < 1e-3 ? [0, 0, -1] : [0, 1, 0];
    var xa = norm(cross(up, z)), ya = cross(z, xa);
    return { o: eye, d: norm(add(add(mul(xa, nx * f * W / H), mul(ya, ny * f)), mul(z, -1))) };
  }
  function pick(x, y) { var r = rayAt(x, y); return bvh(r.o, r.d); }
  // Where the ray at (x, y) meets the plane through p facing the eye (an arrow's tail off the model).
  function onViewPlane(x, y, p) {
    var r = rayAt(x, y), n = norm(sub(eyePos(cam), cam.target)), den = dot(r.d, n);
    if (Math.abs(den) < 1e-9) return p.slice();
    return add(r.o, mul(r.d, dot(sub(p, r.o), n) / den));
  }

  function arrowHead(c, a, b, col, w) {
    var dx = b[0] - a[0], dy = b[1] - a[1], l = Math.hypot(dx, dy);
    if (l < 1) return;
    dx /= l; dy /= l;
    var s = 8 + w * 2;
    c.beginPath(); c.moveTo(b[0], b[1]);
    c.lineTo(b[0] - dx * s - dy * s * 0.55, b[1] - dy * s + dx * s * 0.55);
    c.lineTo(b[0] - dx * s + dy * s * 0.55, b[1] - dy * s - dx * s * 0.55);
    c.closePath(); c.fillStyle = col; c.fill();
  }
  function wrap(c, text, maxW, maxLines) {
    var lines = [];
    text.split('\n').forEach(function (para) {
      var words = para.split(' '), line = '';
      words.forEach(function (word) {
        var t = line ? line + ' ' + word : word;
        if (c.measureText(t).width > maxW && line) { lines.push(line); line = word; } else line = t;
      });
      lines.push(line);
    });
    if (lines.length > maxLines) { lines = lines.slice(0, maxLines); lines[maxLines - 1] += ' …'; }
    return lines;
  }
  function callout(c, anchor, text, col, faded) {
    c.font = '600 14px system-ui, -apple-system, "Segoe UI", Roboto, sans-serif';
    var lines = wrap(c, text, 240, 6), w = 0;
    lines.forEach(function (l) { w = Math.max(w, c.measureText(l).width); });
    var bx = anchor[0] + 28, by = anchor[1] - 28 - lines.length * 17;
    if (bx + w + 16 > W) bx = anchor[0] - 28 - w - 16;
    if (by < 4) by = anchor[1] + 20;
    c.globalAlpha = faded ? 0.35 : 1;
    c.strokeStyle = col; c.lineWidth = 2; c.beginPath(); c.moveTo(anchor[0], anchor[1]);
    c.lineTo(bx + (bx > anchor[0] ? 0 : w + 16), by + lines.length * 8.5 + 6); c.stroke();
    var bw = w + 22, bh = lines.length * 19 + 14;
    c.shadowColor = 'rgba(0,0,0,0.45)'; c.shadowBlur = 14; c.shadowOffsetY = 4;
    c.fillStyle = 'rgba(16,17,20,0.94)'; c.beginPath();
    if (c.roundRect) c.roundRect(bx, by, bw, bh, 8); else c.rect(bx, by, bw, bh);
    c.fill(); c.shadowColor = 'transparent'; c.shadowBlur = 0; c.shadowOffsetY = 0;
    c.fillStyle = col; c.fillRect(bx, by + 6, 3, bh - 12);
    c.fillStyle = '#f2f3f5';
    lines.forEach(function (l, i) { c.fillText(l, bx + 12, by + 21 + i * 19); });
    c.beginPath(); c.arc(anchor[0], anchor[1], 4, 0, Math.PI * 2); c.fillStyle = col; c.fill();
    c.globalAlpha = 1;
  }
  function drawOverlay() {
    var c = ctx2;
    c.setTransform(dpr, 0, 0, dpr, 0, 0); c.clearRect(0, 0, W, H); c.lineCap = 'round'; c.lineJoin = 'round';
    state.marks.forEach(function (m) {
      if (!inActiveView('mark', m.id)) return;
      var col = colorOf(m);
      if (m.kind === 'arrow') {
        // The head is on the model; the shaft is drawn on the screen, pointing the way it was drawn, at a readable
        // length from any angle (a tail in the air would shrink to nothing seen end on).
        var hd = project(m.points[1]), tl = project(m.points[0]);
        if (!hd) return;
        var dx = tl ? tl[0] - hd[0] : -1, dy = tl ? tl[1] - hd[1] : -1, dl = Math.hypot(dx, dy);
        if (dl < 12) { dx = -0.7; dy = -0.7; dl = 1; }
        var L = Math.max(70, Math.min(dl, 220)), tail = [hd[0] + dx / dl * L, hd[1] + dy / dl * L], aw = (m.width || 4) + 1;
        if (!visible(m.points[1])) return; // its spot is behind the model
        c.globalAlpha = 1;
        c.strokeStyle = 'rgba(8,8,10,0.7)'; c.lineWidth = aw + 3; c.beginPath(); c.moveTo(tail[0], tail[1]); c.lineTo(hd[0], hd[1]); c.stroke();
        c.strokeStyle = col; c.lineWidth = aw; c.beginPath(); c.moveTo(tail[0], tail[1]); c.lineTo(hd[0], hd[1]); c.stroke();
        arrowHead(c, tail, hd, col, aw); c.globalAlpha = 1;
      } else if (m.kind === 'text') {
        var p = project(m.points[0]);
        if (p && visible(m.points[0])) callout(c, p, m.text || '', col, false);
      }
    });
    state.pins.forEach(function (pin, i) {
      if (!inActiveView('pin', pin.id)) return;
      var p = project(pin.position);
      if (!p) return;
      c.globalAlpha = visible(pin.position) ? 1 : 0.25;
      c.beginPath(); c.arc(p[0], p[1], 11, 0, Math.PI * 2); c.fillStyle = pin.resolved ? '#6b7079' : '#e8893a'; c.fill();
      c.lineWidth = 2; c.strokeStyle = '#121316'; c.stroke();
      c.fillStyle = '#121316'; c.font = 'bold 12px system-ui, sans-serif'; c.textAlign = 'center'; c.fillText(String(i + 1), p[0], p[1] + 4);
      c.textAlign = 'start'; c.globalAlpha = 1;
    });
    // In progress: the pen's line, an arrow or circle being dragged, the measurement.
    if (live && live.kind === 'stroke' && live.points.length > 1) {
      c.strokeStyle = COLORS[ui.color];
      var prevS = null;
      live.points.forEach(function (q, i) {
        var s = project(q);
        if (s && prevS) { c.lineWidth = 3 * live.widths[i]; c.beginPath(); c.moveTo(prevS[0], prevS[1]); c.lineTo(s[0], s[1]); c.stroke(); }
        prevS = s;
      });
    } else if (live && live.kind === 'arrow' && live.points[1]) {
      var la = project(live.points[0]), lb = project(live.points[1]);
      if (la && lb) { c.strokeStyle = COLORS[ui.color]; c.lineWidth = 3; c.beginPath(); c.moveTo(la[0], la[1]); c.lineTo(lb[0], lb[1]); c.stroke(); arrowHead(c, la, lb, COLORS[ui.color], 3); }
    } else if (live && live.kind === 'circle' && live.radius > 0) {
      c.strokeStyle = COLORS[ui.color]; c.lineWidth = 3; c.beginPath();
      circlePoints(live).forEach(function (q, i) { var s = project(q); if (s) { if (i) c.lineTo(s[0], s[1]); else c.moveTo(s[0], s[1]); } });
      c.stroke();
    }
    if (ui.measure.length) {
      var m0 = project(ui.measure[0]);
      if (m0) { c.fillStyle = '#ffffff'; c.beginPath(); c.arc(m0[0], m0[1], 4, 0, Math.PI * 2); c.fill(); }
      if (ui.measure.length === 2) {
        var m1 = project(ui.measure[1]);
        if (m0 && m1) {
          c.strokeStyle = '#ffffff'; c.lineWidth = 2; c.setLineDash([6, 4]); c.beginPath(); c.moveTo(m0[0], m0[1]); c.lineTo(m1[0], m1[1]); c.stroke(); c.setLineDash([]);
          c.beginPath(); c.arc(m1[0], m1[1], 4, 0, Math.PI * 2); c.fillStyle = '#ffffff'; c.fill();
          var label = lengthText(len(sub(ui.measure[1], ui.measure[0])));
          c.font = 'bold 13px system-ui, sans-serif';
          var tw = c.measureText(label).width, mx = (m0[0] + m1[0]) / 2, my = (m0[1] + m1[1]) / 2 - 12;
          c.fillStyle = 'rgba(18,19,22,0.9)'; c.fillRect(mx - tw / 2 - 6, my - 14, tw + 12, 20); c.fillStyle = '#ffffff'; c.fillText(label, mx - tw / 2, my);
        }
      }
    }
  }
  function lengthText(units) {
    var upm = Number(data.unitsPerMetre) > 0 ? Number(data.unitsPerMetre) : 1, metres = units / upm;
    var per = { mm: 1000, cm: 100, m: 1, in: 39.3700787 }[ui.unit] || 1000, v = metres * per;
    return (Math.abs(v) >= 100 ? v.toFixed(1) : Math.abs(v) >= 10 ? v.toFixed(2) : v.toPrecision(3)) + ' ' + ui.unit;
  }

  // ---------- camera moves ----------
  var fly = null;
  function flyTo(to) {
    var dy = to.yaw - cam.yaw;
    dy = Math.atan2(Math.sin(dy), Math.cos(dy));
    fly = { from: { target: cam.target.slice(), yaw: cam.yaw, pitch: cam.pitch, distance: cam.distance, fov: cam.fov },
      to: { target: to.target, yaw: cam.yaw + dy, pitch: to.pitch, distance: to.distance, fov: to.fov }, t0: 0 };
    requestDraw();
  }
  function stepFly(time) {
    if (!fly) return;
    if (!fly.t0) fly.t0 = time;
    var k = Math.min((time - fly.t0) / 450, 1), e = k < 0.5 ? 2 * k * k : 1 - Math.pow(-2 * k + 2, 2) / 2;
    var f = fly.from, t = fly.to;
    cam.target = add(f.target, mul(sub(t.target, f.target), e));
    cam.yaw = f.yaw + (t.yaw - f.yaw) * e; cam.pitch = f.pitch + (t.pitch - f.pitch) * e;
    cam.distance = f.distance * Math.pow(t.distance / f.distance, e); cam.fov = f.fov + (t.fov - f.fov) * e;
    if (k >= 1) fly = null; else requestDraw();
  }
  function orbit(dx, dy) {
    cam.yaw -= dx * 0.008; cam.pitch = Math.max(-1.55, Math.min(1.55, cam.pitch + dy * 0.008)); requestDraw();
  }
  function pan(dx, dy) {
    var s = 2 * cam.distance * Math.tan(cam.fov / 2) / H, z = norm(sub(eyePos(cam), cam.target));
    var xa = norm(cross([0, 1, 0], z)), ya = cross(z, xa);
    cam.target = add(cam.target, add(mul(xa, -dx * s), mul(ya, dy * s))); requestDraw();
  }
  function zoom(f) { cam.distance = Math.max(diag * 0.02, Math.min(diag * 50, cam.distance * f)); requestDraw(); }

  // ---------- input ----------
  var pointers = new Map(), drag = null, live = null, pressure = 1;
  // A pen's pressure (a mouse or finger reports 0.5 while down, which means none).
  function notePressure(e) { pressure = e.pointerType === 'pen' && e.pressure > 0 ? Math.max(0.15, Math.min(1, e.pressure * 1.25)) : 1; }
  function local(e) { var r = canvas.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; }
  canvas.addEventListener('contextmenu', function (e) { e.preventDefault(); });
  canvas.addEventListener('wheel', function (e) { e.preventDefault(); zoom(Math.exp(Math.max(-60, Math.min(60, e.deltaY)) * 0.004)); }, { passive: false });
  canvas.addEventListener('pointerdown', function (e) {
    canvas.setPointerCapture(e.pointerId);
    notePressure(e);
    if (ui.spin || ui.sway) { ui.spin = ui.sway = false; $('spin').classList.remove('on'); } // the first touch takes over
    var p = local(e);
    pointers.set(e.pointerId, p);
    fly = null;
    if (pointers.size === 2) { live = null; drag = { mode: 'pinch' }; requestDraw(); return; }
    if (pointers.size > 2) return;
    var mode = e.button === 2 || e.button === 1 || (e.button === 0 && e.shiftKey) ? 'pan' : e.altKey ? 'orbit' : null;
    if (!mode) mode = startTool(p) ? 'tool' : 'orbit';
    drag = { mode: mode, start: p, last: p, moved: false };
  });
  canvas.addEventListener('pointermove', function (e) {
    if (!pointers.has(e.pointerId)) return;
    var p = local(e), prev = pointers.get(e.pointerId);
    notePressure(e);
    pointers.set(e.pointerId, p);
    if (!drag) return;
    if (drag.mode === 'pinch') {
      if (pointers.size !== 2) return;
      var it = Array.from(pointers.values()), other = it[0] === p ? it[1] : it[0];
      var d0 = Math.hypot(prev[0] - other[0], prev[1] - other[1]), d1 = Math.hypot(p[0] - other[0], p[1] - other[1]);
      if (d0 > 1 && d1 > 1) zoom(d0 / d1);
      orbit((p[0] - prev[0]) * 0.5, (p[1] - prev[1]) * 0.5);
      return;
    }
    if (Math.hypot(p[0] - drag.start[0], p[1] - drag.start[1]) > 4) drag.moved = true;
    var dx = p[0] - drag.last[0], dy = p[1] - drag.last[1];
    drag.last = p;
    if (drag.mode === 'orbit') orbit(dx, dy);
    else if (drag.mode === 'pan') pan(dx, dy);
    else if (drag.mode === 'tool') moveTool(p);
  });
  function endPointer(e) {
    if (!pointers.has(e.pointerId)) return;
    pointers.delete(e.pointerId);
    if (drag && drag.mode === 'tool') endTool(local(e), drag.moved);
    if (!pointers.size) drag = null;
  }
  canvas.addEventListener('pointerup', endPointer);
  canvas.addEventListener('pointercancel', function (e) { live = null; endPointer(e); requestDraw(); });

  // A tool starts on the model; false = this drag orbits instead (the arrow can start off the model).
  function startTool(p) {
    var t = ui.tool;
    if (t === 'view') return false;
    var hit = pick(p[0], p[1]);
    if (t === 'arrow') {
      var tail = hit ? hit.p : onViewPlane(p[0], p[1], cam.target);
      live = { kind: 'arrow', points: [tail, null] };
      return true;
    }
    if (!hit) return false;
    if (t === 'pen') live = { kind: 'stroke', points: [hit.p], widths: [pressure], screen: p, smooth: p.slice() };
    else if (t === 'circle') live = { kind: 'circle', points: [hit.p], normal: hit.n, radius: 0 };
    else live = { kind: 'click', hit: hit };
    return true;
  }
  function moveTool(p) {
    if (!live) return;
    if (live.kind === 'stroke') {
      // A lazy follower smooths the hand's shake; each smoothed point is cast onto the surface, so the line stays on it.
      live.smooth = [live.smooth[0] + (p[0] - live.smooth[0]) * 0.45, live.smooth[1] + (p[1] - live.smooth[1]) * 0.45];
      if (Math.hypot(live.smooth[0] - live.screen[0], live.smooth[1] - live.screen[1]) < 2.5) return;
      var hit = pick(live.smooth[0], live.smooth[1]);
      if (!hit || live.points.length >= 20000) return;
      // Ink thins when the hand moves fast (and with less pen pressure).
      var now = performance.now(), dt = Math.max(1, now - (live.at || now - 16)), speed = Math.hypot(live.smooth[0] - live.screen[0], live.smooth[1] - live.screen[1]) / dt;
      live.speedW = 0.7 * (live.speedW || 1) + 0.3 * Math.max(0.55, Math.min(1, 1.25 - speed * 0.35));
      live.points.push(hit.p); live.widths.push(Math.round(pressure * live.speedW * 100) / 100); live.screen = live.smooth.slice(); live.at = now;
    } else if (live.kind === 'arrow') {
      var h = pick(p[0], p[1]);
      live.points[1] = h ? h.p : onViewPlane(p[0], p[1], live.points[0]);
    } else if (live.kind === 'circle') {
      // The radius is what the drag covers on the screen, at the centre's depth (a slanted surface would stretch it).
      var cs = project(live.points[0]);
      if (cs) {
        var depth = len(sub(live.points[0], eyePos(cam))), perPx = 2 * depth * Math.tan(cam.fov / 2) / H;
        live.radius = Math.min(Math.hypot(p[0] - cs[0], p[1] - cs[1]) * perPx, diag * 0.5);
      }
    }
    requestDraw();
  }
  // A circle laid onto the model: each point of the flat ring is cast back onto the surface along the normal, so it
  // follows a cheek or a brow instead of floating as a disc.
  function onSurface(c) {
    var n = norm(c.normal), r = c.radius, reach = Math.max(r * 0.6, diag * 0.01), flat = circlePoints({ points: c.points, normal: n, radius: r });
    flat.pop(); // (the closing point: added back below)
    // Only a hit close to the flat ring counts (a tuft of hair far above it doesn't); then a few smoothing passes
    // round the ring, so it reads as a circle that hugs the form.
    var ring = flat.map(function (q) {
      var h = bvh(add(q, mul(n, reach)), mul(n, -1));
      return h && h.t < reach * 2 ? h.p : q;
    });
    for (var pass = 0; pass < 3; pass++)
      ring = ring.map(function (q, i) {
        var a = ring[(i + ring.length - 1) % ring.length], b = ring[(i + 1) % ring.length];
        return [(a[0] + 2 * q[0] + b[0]) / 4, (a[1] + 2 * q[1] + b[1]) / 4, (a[2] + 2 * q[2] + b[2]) / 4];
      });
    ring.push(ring[0]);
    return ring;
  }
  function totalPoints() { var n = 0; state.marks.forEach(function (m) { n += m.points.length; }); return n; }
  function addMark(m) {
    if (totalPoints() + m.points.length > MAX_POINTS) { hint('This page holds no more markup: Save notes and start a new round.'); return; }
    m.id = newId('m'); m.author = author(); m.created = nowIso(); m.color = COLORS[ui.color]; m.width = m.width || (m.kind === 'stroke' ? 5 : 4);
    state.marks.push(m); undoStack.push({ list: 'marks', id: m.id }); changed();
  }
  function endTool(p, moved) {
    var l = live;
    live = null;
    if (!l) { requestDraw(); return; }
    if (l.kind === 'stroke' && l.points.length > 1) {
      var hasPressure = l.widths.some(function (w) { return w < 0.99; });
      addMark(hasPressure ? { kind: 'stroke', points: l.points, widths: l.widths.map(function (w) { return Math.round(w * 100) / 100; }) }
        : { kind: 'stroke', points: l.points });
    }
    else if (l.kind === 'arrow' && l.points[1] && len(sub(l.points[1], l.points[0])) > diag * 0.005) addMark({ kind: 'arrow', points: l.points });
    else if (l.kind === 'circle' && l.radius > diag * 0.002) addMark({ kind: 'circle', points: [l.points[0]].concat(onSurface(l)), normal: l.normal, radius: l.radius });
    else if (l.kind === 'click' && !moved) clickTool(l.hit, p);
    requestDraw();
  }
  function clickTool(hit, p) {
    if (ui.tool === 'measure') {
      if (ui.measure.length >= 2) ui.measure = [];
      ui.measure.push(hit.p);
      if (ui.measure.length === 2) hint('Distance ' + lengthText(len(sub(ui.measure[1], ui.measure[0]))));
    } else if (ui.tool === 'text') {
      openText(hit, p);
    } else if (ui.tool === 'pin') {
      if (state.pins.length >= 5000) return;
      var pin = { id: newId('p'), part: hit.part, position: hit.p, normal: hit.n, resolved: false, thread: [] };
      state.pins.push(pin); undoStack.push({ list: 'pins', id: pin.id }); changed();
      openThread(pin, p, true);
      showSide(true); selectTab('pins');
    }
  }

  // ---------- pop-ups ----------
  function placePop(el, p) {
    var r = canvas.getBoundingClientRect();
    el.hidden = false;
    var x = Math.min(r.left + p[0] + 16, window.innerWidth - el.offsetWidth - 12), y = Math.min(r.top + p[1] - 20, window.innerHeight - el.offsetHeight - 12);
    el.style.left = Math.max(12, x) + 'px'; el.style.top = Math.max(12, y) + 'px';
  }
  var textHit = null;
  function openText(hit, p) {
    textHit = hit; $('textValue').value = ''; placePop($('textPop'), p); $('textValue').focus();
  }
  function closeText(ok) {
    var v = clampText($('textValue').value.trim(), MAX_TEXT);
    $('textPop').hidden = true;
    if (ok && v && textHit) addMark({ kind: 'text', points: [textHit.p], normal: textHit.n, text: v, width: 2 });
    textHit = null;
  }
  $('textOk').addEventListener('click', function () { closeText(true); });
  $('textCancel').addEventListener('click', function () { closeText(false); });
  $('textValue').addEventListener('keydown', function (e) {
    if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) closeText(true);
    if (e.key === 'Escape') closeText(false);
  });

  var threadPin = null, threadNew = false;
  function openThread(pin, p, isNew) {
    threadPin = pin; threadNew = !!isNew;
    $('threadTitle').textContent = 'Pin ' + (state.pins.indexOf(pin) + 1) + (pin.part ? ' · ' + pin.part : '');
    $('threadResolved').checked = !!pin.resolved; $('threadText').value = '';
    renderThread();
    placePop($('thread'), p || [W / 2, H / 3]);
    $('threadText').focus();
  }
  function renderThread() {
    var list = $('threadList');
    list.replaceChildren();
    if (!threadPin) return;
    threadPin.thread.forEach(function (c) {
      var li = document.createElement('li'), meta = document.createElement('div'), body = document.createElement('div');
      meta.className = 'meta'; meta.textContent = c.author + ' · ' + shortDate(c.created);
      body.className = 'body'; body.textContent = c.text;
      li.append(meta, body); list.append(li);
    });
  }
  function closeThread() {
    if (threadPin && threadNew && !threadPin.thread.length) removeItem('pins', threadPin.id);
    threadPin = null; $('thread').hidden = true;
  }
  $('threadSend').addEventListener('click', function () {
    var v = clampText($('threadText').value.trim(), MAX_TEXT);
    if (!threadPin || !v) return;
    if (threadPin.thread.length >= 200) return;
    threadPin.thread.push({ author: author(), created: nowIso(), text: v });
    threadNew = false; $('threadText').value = ''; renderThread(); changed();
  });
  $('threadText').addEventListener('keydown', function (e) {
    if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) $('threadSend').click();
    if (e.key === 'Escape') closeThread();
  });
  $('threadResolved').addEventListener('change', function () { if (threadPin) { threadPin.resolved = $('threadResolved').checked; changed(); } });
  $('threadDelete').addEventListener('click', function () { if (threadPin) { removeItem('pins', threadPin.id); threadPin = null; $('thread').hidden = true; } });
  $('threadClose').addEventListener('click', closeThread);

  // ---------- lists ----------
  function shortDate(iso) { return typeof iso === 'string' ? iso.replace('T', ' ').replace(/:\d\dZ$/, '') : ''; }
  function removeItem(list, id) {
    state[list] = state[list].filter(function (x) { return x.id !== id; });
    state.views.forEach(function (v) { v.marks = v.marks.filter(function (x) { return x !== id; }); v.pins = v.pins.filter(function (x) { return x !== id; }); });
    changed();
  }
  function item(dot, metaText, bodyText, onOpen, onDelete, done) {
    var li = document.createElement('li'), meta = document.createElement('div');
    li.className = 'item' + (done ? ' done' : ''); li.tabIndex = 0; meta.className = 'meta';
    if (dot) { var d = document.createElement('span'); d.className = 'dot'; d.style.background = dot; meta.append(d); }
    var m = document.createElement('span'); m.textContent = metaText; meta.append(m);
    if (onDelete) {
      var x = document.createElement('button'); x.className = 'x'; x.textContent = '×'; x.title = 'Delete';
      x.addEventListener('click', function (e) { e.stopPropagation(); onDelete(); }); meta.append(x);
    }
    li.append(meta);
    if (bodyText) { var b = document.createElement('div'); b.className = 'body'; b.textContent = bodyText; li.append(b); }
    li.addEventListener('click', onOpen);
    li.addEventListener('keydown', function (e) { if (e.key === 'Enter') onOpen(); });
    return li;
  }
  var KIND = { stroke: 'Pen', arrow: 'Arrow', circle: 'Circle', text: 'Text' };
  function lookAtPoint(p) {
    var d = sub(eyePos(cam), cam.target);
    flyTo({ target: p, yaw: cam.yaw, pitch: cam.pitch, distance: Math.min(cam.distance, len(d), diag * 0.8), fov: cam.fov });
  }
  function renderLists() {
    var ml = $('markList'); ml.replaceChildren();
    state.marks.forEach(function (m) {
      ml.append(item(colorOf(m), KIND[m.kind] + ' · ' + m.author, m.kind === 'text' ? m.text : '',
        function () { lookAtPoint(m.points[Math.floor(m.points.length / 2)]); }, function () { removeItem('marks', m.id); }));
    });
    $('marksEmpty').hidden = state.marks.length > 0;
    var pl = $('pinList'); pl.replaceChildren();
    state.pins.forEach(function (p, i) {
      var first = p.thread[0], last = p.thread[p.thread.length - 1];
      pl.append(item(null, (i + 1) + '. ' + (first ? first.author : author()) + (p.thread.length > 1 ? ' · ' + p.thread.length + ' comments' : '') +
        (p.resolved ? ' · resolved' : ''), last ? last.text : '', function () {
        lookAtPoint(p.position);
        var s = project(p.position);
        openThread(p, s || [W / 2, H / 3], false);
      }, function () { removeItem('pins', p.id); }, p.resolved));
    });
    $('pinsEmpty').hidden = state.pins.length > 0;
    var vl = $('viewList'); vl.replaceChildren();
    if (state.views.length) vl.append(item(null, ui.activeView ? 'Show all markup' : 'Showing all markup', '', function () { ui.activeView = ''; changed(); }));
    state.views.forEach(function (v) {
      vl.append(item(null, v.name + ' · ' + v.author + ' · ' + (v.marks.length + v.pins.length) + ' items' + (ui.activeView === v.id ? ' · shown' : ''), '',
        function () { ui.activeView = v.id; reveal = { t0: 0, v: 0 }; flyTo({ target: v.target.slice(), yaw: v.yaw, pitch: v.pitch, distance: v.distance, fov: v.fov }); changed(); },
        function () { if (ui.activeView === v.id) ui.activeView = ''; state.views = state.views.filter(function (x) { return x !== v; }); changed(); }));
    });
    $('viewsEmpty').hidden = state.views.length > 0;
  }
  $('addView').addEventListener('click', function () {
    if (state.views.length >= 500) return;
    // The view takes the markup made since the last saved view: what was drawn for this angle.
    var taken = {};
    state.views.forEach(function (v) { v.marks.concat(v.pins).forEach(function (id) { taken[id] = true; }); });
    var v = { id: newId('v'), name: clampText($('viewName').value.trim(), 120) || 'View ' + (state.views.length + 1), author: author(),
      target: cam.target.slice(), yaw: cam.yaw, pitch: cam.pitch, distance: cam.distance, fov: cam.fov,
      marks: state.marks.filter(function (m) { return !taken[m.id]; }).map(function (m) { return m.id; }),
      pins: state.pins.filter(function (p) { return !taken[p.id]; }).map(function (p) { return p.id; }) };
    state.views.push(v); undoStack.push({ list: 'views', id: v.id }); $('viewName').value = ''; changed();
    showSide(true);
  });
  $('viewName').addEventListener('keydown', function (e) { if (e.key === 'Enter') $('addView').click(); });

  // ---------- toolbar ----------
  function setTool(t) {
    ui.tool = t; live = null; if (t !== 'measure') ui.measure = [];
    document.querySelectorAll('#tools button').forEach(function (b) { b.classList.toggle('on', b.dataset.tool === t); });
    var tips = { view: 'Drag to turn · right drag or Shift + drag to pan · wheel or pinch to zoom',
      pen: 'Draw on the model · drag off the model to turn it', arrow: 'Drag from the tail to the spot it points at',
      circle: 'Drag out from the centre', text: 'Click the model where the note belongs', pin: 'Click the model to start a comment thread',
      measure: 'Click two points on the model' };
    hint(tips[t]); requestDraw();
  }
  function hint(t) { $('hint').textContent = t || ''; }
  document.querySelectorAll('#tools button').forEach(function (b) { b.addEventListener('click', function () { setTool(b.dataset.tool); }); });
  COLORS.forEach(function (c, i) {
    var b = document.createElement('button');
    b.className = 'swatch c' + i; b.title = c; b.setAttribute('aria-label', 'Colour ' + c);
    b.addEventListener('click', function () { ui.color = i; document.querySelectorAll('.swatch').forEach(function (s, k) { s.classList.toggle('on', k === i); }); });
    $('colors').append(b);
  });
  if (ui.look === 'gold') ui.color = 3; // red sinks into gold: blue reads
  document.querySelectorAll('.swatch')[ui.color].classList.add('on');
  function toggle(id, key, onText, offText) {
    $(id).addEventListener('click', function () {
      ui[key] = !ui[key]; $(id).classList.toggle('on', ui[key]); if (onText) $(id).textContent = ui[key] ? onText : offText; requestDraw();
    });
  }
  var LOOK_NAMES = { clay: 'Clay', lit: 'Lit', gold: 'Gold' };
  $('shade').textContent = LOOK_NAMES[ui.look];
  $('shade').addEventListener('click', function () {
    ui.look = LOOKS[(LOOKS.indexOf(ui.look) + 1) % LOOKS.length]; $('shade').textContent = LOOK_NAMES[ui.look]; requestDraw();
  });
  toggle('wire', 'wire'); toggle('spin', 'spin');
  $('spin').addEventListener('click', function () { ui.sway = false; });
  $('home').addEventListener('click', frameAll);
  $('who').addEventListener('input', function () { state.who = clampText($('who').value.trim(), 60); persist(); });
  $('unit').addEventListener('change', function () { ui.unit = $('unit').value; requestDraw(); });
  function selectTab(name) { var b = document.querySelector('#tabs button[data-tab=' + name + ']'); if (b) b.click(); }
  $('sideToggle').addEventListener('click', function () { showSide(document.body.classList.contains('collapsed')); });
  document.querySelectorAll('#tabs button').forEach(function (b) {
    b.addEventListener('click', function () {
      document.querySelectorAll('#tabs button').forEach(function (x) { x.classList.toggle('on', x === b); x.setAttribute('aria-selected', x === b); });
      document.querySelectorAll('.tab').forEach(function (s) { s.classList.toggle('show', s.id === 'tab-' + b.dataset.tab); });
    });
  });
  document.addEventListener('keydown', function (e) {
    var tag = e.target && e.target.tagName;
    if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') return;
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'z') {
      var u = undoStack.pop();
      if (u) removeItem(u.list, u.id);
      e.preventDefault(); return;
    }
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    var keys = { v: 'view', p: 'pen', a: 'arrow', c: 'circle', t: 'text', n: 'pin', m: 'measure' };
    var k = e.key.toLowerCase();
    if (keys[k]) setTool(keys[k]);
    else if (k === 'f') frameAll();
    else if (k === 'escape') { closeThread(); closeText(false); ui.measure = []; requestDraw(); }
  });

  // ---------- save ----------
  function vecOut(a) { return [round6(a[0]), round6(a[1]), round6(a[2])]; }
  $('save').addEventListener('click', function () {
    var out = {
      format: 'sculptforge-forge-notes', version: 1, pack: PACK, title: clampText(String(data.title || ''), MAX_NAME),
      reviewer: author(), saved: nowIso(),
      pins: state.pins.map(function (p) {
        return { id: p.id, part: clampText(p.part, MAX_NAME), position: vecOut(p.position), normal: vecOut(p.normal || [0, 1, 0]),
          resolved: !!p.resolved, thread: p.thread };
      }),
      marks: state.marks.map(function (m) {
        var o = { id: m.id, kind: m.kind, author: m.author, created: m.created, color: colorOf(m), width: m.width,
          points: [].concat.apply([], m.points.map(vecOut)) };
        if (m.normal) o.normal = vecOut(m.normal);
        if (m.kind === 'circle') o.radius = round6(m.radius);
        if (m.kind === 'text') o.text = m.text;
        if (m.kind === 'stroke' && Array.isArray(m.widths) && m.widths.length === m.points.length) o.widths = m.widths;
        return o;
      }),
      views: state.views.map(function (v) {
        return { id: v.id, name: v.name, author: v.author, target: vecOut(v.target), yaw: round6(v.yaw), pitch: round6(v.pitch),
          distance: round6(v.distance), fov: round6(v.fov * 180 / Math.PI), marks: v.marks, pins: v.pins };
      })
    };
    var blob = new Blob([JSON.stringify(out)], { type: 'application/json' }), url = URL.createObjectURL(blob);
    var a = document.createElement('a');
    a.href = url; a.download = 'forge-notes.json'; document.body.append(a); a.click(); a.remove();
    setTimeout(function () { URL.revokeObjectURL(url); }, 4000);
    hint('Saved forge-notes.json: send it back to the artist.');
  });

  // ---------- start ----------
  $('title').textContent = String(data.title || '');
  $('artist').textContent = String(data.artist || '');
  if (typeof data.logo === 'string' && data.logo.indexOf('data:image/png;base64,') === 0) { $('logo').src = data.logo; $('logo').hidden = false; }
  $('notes').textContent = (String(data.notes || '') || 'No notes from the artist.') + '\n\n' + String(data.created || '').replace('T', ' ').replace('Z', ' UTC');
  (data.stills || []).forEach(function (s, i) {
    if (typeof s !== 'string' || s.indexOf('data:image/jpeg;base64,') !== 0) return;
    var img = document.createElement('img'); img.src = s; img.alt = 'Turntable still ' + (i + 1); $('stills').append(img);
  });
  load();
  $('who').value = state.who;
  rebuildLines(); renderLists();
  reveal = { t0: 0, v: 0 }; // markup from an earlier visit draws itself in
  document.querySelector('#tabs button').click();
  document.body.classList.add('collapsed'); // the model first: the list slides in when there are pins or views
  setTool('view');
  window.addEventListener('resize', resize);
  resize();
  cam.distance = fitDistance();
  // Before / after: only when the artist included an earlier version.
  if (before) {
    $('compare').hidden = false;
    $('beforeLabel').textContent = String(data.before.label || 'Before');
    var handle = $('wipe');
    $('compare').addEventListener('click', function () {
      ui.compare = !ui.compare; $('compare').classList.toggle('on', ui.compare); handle.hidden = !ui.compare; placeWipe(); requestDraw();
    });
    var placeWipe = function () { handle.style.left = (ui.split * 100) + '%'; };
    handle.addEventListener('pointerdown', function (e) {
      handle.setPointerCapture(e.pointerId); e.preventDefault(); e.stopPropagation();
      var r = canvas.getBoundingClientRect();
      var move = function (ev) { ui.split = Math.max(0.02, Math.min(0.98, (ev.clientX - r.left) / r.width)); placeWipe(); requestDraw(); };
      var up = function () { handle.removeEventListener('pointermove', move); handle.removeEventListener('pointerup', up); };
      handle.addEventListener('pointermove', move); handle.addEventListener('pointerup', up);
    });
  }
  // Open on the model already turning (no focus jump into the name field: that would scroll a phone's page).
})();
