// The forge: one stage, one sculpt. While you swipe it breaks into glowing points that stream round the form and settle as the next one.
// Written by hand on WebGL 1, no library. Models: ours or CC0, made small by pack.py.
(function (root) {
  "use strict";
  function load(url) { // our small model file: gzip, byte planes, differences (see pack.py)
    return fetch(url).then(function (r) { if (!r.ok) throw r.status; return new Response(r.body.pipeThrough(new DecompressionStream("gzip"))).arrayBuffer(); }).then(function (ab) {
      var h = new Uint32Array(ab, 0, 2), nv = h[0], quads = h[1] >>> 30, nt = h[1] & 0x3fffffff, u = new Uint8Array(ab), o = 8;
      function plane(n) { var out = new Int32Array(n), a = 0; for (var i = 0; i < n; i++) { var z = u[o + i] | u[o + n + i] << 8; a += (z >>> 1) ^ -(z & 1); out[i] = a & 65535; } o += 2 * n; return out; }
      function small(n) { var out = new Uint8Array(n), a = 0; for (var i = 0; i < n; i++) { a = a + u[o + i] & 255; out[i] = a; } o += n; return out; }
      var x = plane(nv), y = plane(nv), z = plane(nv), p = small(nv), q = small(nv), tint = small(nv), f = plane(nt * 3), P = new Float32Array(nv * 3), N = new Float32Array(nv * 3);
      for (var i = 0; i < nv; i++) {
        P[3 * i] = x[i] / 8191.5 - 1; P[3 * i + 1] = y[i] / 8191.5 - 1; P[3 * i + 2] = z[i] / 8191.5 - 1;
        var a = p[i] / 127.5 - 1, b = q[i] / 127.5 - 1, c = 1 - Math.abs(a) - Math.abs(b), t = Math.max(-c, 0); a += a >= 0 ? -t : t; b += b >= 0 ? -t : t; var l = (Math.hypot(a, b, c) || 1) / (1 - tint[i] / 510); N[3 * i] = a / l; N[3 * i + 1] = b / l; N[3 * i + 2] = c / l;
      }
      return { P: P, N: N, F: f, nt: nt, quads: quads };
    });
  }
  function delay(x, y, z) { return Math.max(0, Math.min(1, 0.5 + (x * 0.62 - y * 0.5 + z * 0.12) * 0.62)); } // when the front reaches a place: it runs slantwise over the form
  function sample(m, n) { // n places spread evenly over the surface, in an order that keeps streams together
    var F = m.F, P = m.P, N = m.N, cum = new Float32Array(m.nt), s = 0, i, k;
    for (i = 0; i < m.nt; i++) { var a = 3 * F[3 * i], b = 3 * F[3 * i + 1], c = 3 * F[3 * i + 2], ux = P[b] - P[a], uy = P[b + 1] - P[a + 1], uz = P[b + 2] - P[a + 2], vx = P[c] - P[a], vy = P[c + 1] - P[a + 1], vz = P[c + 2] - P[a + 2]; s += Math.hypot(uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx); cum[i] = s; }
    var at = new Float32Array(n * 6), key = new Float64Array(n), t = 0, r1 = 0.5, r2 = 0.5;
    for (i = 0; i < n; i++) {
      var g = (i + 0.5) / n * s; while (cum[t] < g && t < m.nt - 1) t++;
      r1 = (r1 + 0.754877666) % 1; r2 = (r2 + 0.569840291) % 1; var u = r1, v = r2; if (u + v > 1) { u = 1 - u; v = 1 - v; }
      for (k = 0; k < 3; k++) { var A = 3 * F[3 * t] + k, B = 3 * F[3 * t + 1] + k, C = 3 * F[3 * t + 2] + k; at[6 * i + k] = P[A] * (1 - u - v) + P[B] * u + P[C] * v; at[6 * i + 3 + k] = N[A] * (1 - u - v) + N[B] * u + N[C] * v; }
      var d = delay(at[6 * i], at[6 * i + 1], at[6 * i + 2]); key[i] = Math.floor(d * 48) * 10 + Math.atan2(at[6 * i + 2], at[6 * i]) + 3.2;
    }
    var ord = Array.from(key.keys()).sort(function (p, q) { return key[p] - key[q]; }), out = new Float32Array(n * 6);
    ord.forEach(function (o, j) { out.set(at.subarray(6 * o, 6 * o + 6), 6 * j); }); return out;
  }
  var HEAD = "precision highp float;uniform mat4 vp;uniform mat3 rot;uniform float T,time;" +
    "float delay(vec3 p){return clamp(.5+(p.x*.62-p.y*.5+p.z*.12)*.62,0.,1.);}" +
    "float wob(vec3 p){return (sin(p.x*9.+p.y*7.)+sin(p.y*11.-p.z*8.)+sin(p.z*10.+p.x*6.))*.012;}";
  var MAT = "vec3 lit(sampler2D s,vec3 n){float l=length(n),w=smoothstep(.72,.55,l);n/=max(l,.001);vec3 c=texture2D(s,vec2(n.x,-n.y)*.485+.5).rgb;return mix(c,vec3(.84,.91,1.)*(.13+.85*max(c.r,max(c.g,c.b))),w);}" +
    "vec3 heat(float h){return vec3(1.,.42,.1)*h+vec3(.5,.42,.3)*h*h*h*1.4;}";
  var SV = HEAD + "attribute vec3 p,n;attribute vec3 b;varying vec3 vn,vb;varying float vd;void main(){vn=rot*n;vb=b;vd=delay(p)+wob(p);gl_Position=vp*vec4(rot*p,1.);}";
  var SF = "#extension GL_OES_standard_derivatives : enable\n" + HEAD + MAT + "uniform sampler2D tex;uniform float side,gain,mesh;varying vec3 vn,vb;varying float vd;" +
    "void main(){float h=0.,a;vec3 c=lit(tex,vn);c=pow(c,vec3(1.1))*gain;if(mesh>0.){vec3 w=fwidth(vb),e=smoothstep(w*.4,w*1.5,vb);c+=(vec3(.75,.68,.55)*.55+c*.6)*mesh*(1.-min(min(e.x,e.y),e.z));}" +
    "if(side<.5){float f=T*2.4-.06;a=vd-f;if(a<0.)discard;h=(1.-smoothstep(0.,.13,a))*smoothstep(0.,.04,T);}" + // the old form is eaten away, its edge glows
    "else{float f=(T-.5)*2.4-.12;a=f-vd;if(a<0.){" + // the new one: first its mesh as glowing lines, then the lit surface, still hot
    "vec3 w=fwidth(vb),e=smoothstep(vec3(0.),w*1.25,vb);float l=1.-min(min(e.x,e.y),e.z);float v=smoothstep(-.2,-.06,a);float hs=fract(sin(dot(floor(gl_FragCoord.xy*.5),vec2(12.9898,78.233)))*437.585);if(l<.75-.35*v||hs>v*1.15)discard;gl_FragColor=vec4(heat(.42+.36*v)*(.45+.55*v),1.);return;}" +
    "h=(1.-smoothstep(0.,.42,a))*(1.-smoothstep(.93,1.,T));}" +
    "c=c*(1.-h*.55)+heat(h)*(.35+.65*dot(c,vec3(.6)));gl_FragColor=vec4(c,1.);}";
  var PV = HEAD + MAT.replace("texture2D(s,vec2(n.x,-n.y)*.485+.5)", "texture2DLod(s,vec2(n.x,-n.y)*.485+.5,0.)") + "attribute vec3 p,n,q,m;attribute float r;uniform sampler2D ta,tb;uniform float px,lag,top,left;varying vec4 col;" +
    "void main(){float s=delay(p)+wob(p),e=delay(q)+wob(q),t0=(s+.06)/2.4,t1=.5+(e+.10)/2.4,u=(T-lag-t0)/(t1-t0);" +
    "float k=clamp(u,0.,1.),w=k*k*(3.-2.*k),b=sin(3.14159*k);" +
    "float ra=length(p.xz),rb=length(q.xz),aa=atan(p.z,p.x),ab=atan(q.z,q.x),da=ab-aa;da-=6.28318*floor((da+3.14159)/6.28318);" + // round the upright axis: streams follow the form
    "float ln=floor((p.y*.5+.5)*13.+r*1.6)/13.,wv=sin(ln*19.+aa),far=.10+.34*(.5+.5*wv)+.05*r+(r>.965?.35*r:0.);float an=aa+(da+6.28318)*mix(w,k,.25)+b*.35*wv,ru=mix(ra,rb,w)*(1.-.12*b)+b*far;" +
    "vec3 x=vec3(cos(an)*ru,mix(mix(p.y,q.y,w),(ln-.46)*1.7+.10*sin(an*2.+ln*9.),b*.62)+b*.035*(r-.5),sin(an)*ru);" +
    "vec3 nn=mix(n,m,w)+vec3(cos(an),.25,sin(an))*b*.7;vec4 g=vp*vec4(rot*x,1.);gl_Position=g;" +
    "vec3 c=mix(lit(ta,rot*nn),lit(tb,rot*nn),smoothstep(.35,.85,w));float h=.25+.75*b*b*(.55+.45*r);" +
    "c=max(c,vec3(.20,.13,.09))*(1.05+.35*b)+heat(h)*(.26+.34*r*b);float on=step(0.,u)*step(u,1.)*smoothstep(0.,.05,u)*(1.-smoothstep(.94,1.,u));" +
    "vec2 sc=abs(g.xy/g.w);on*=(1.-smoothstep(.74,.97,sc.x))*(1.-smoothstep(.80,.98,-g.y/g.w))*(1.-smoothstep(top-.16,top,g.y/g.w))*smoothstep(left,left+.2,g.x/g.w);float near=clamp((3.9-g.w)*.75,.25,1.);col=vec4(c*near,on*(1.-lag*22.));gl_PointSize=on>0.?px*(.55+.75*r*r+.35*b*r+(r>.965?.9*b:0.))*(1.-lag*9.)/g.w:0.;}";
  var PF = "precision mediump float;varying vec4 col;void main(){vec2 d=gl_PointCoord*2.-1.;float a=1.-dot(d,d);if(a<=0.)discard;a=smoothstep(0.,.9,a)*col.a;gl_FragColor=vec4(col.rgb*a,a*.55);}";

  function Forge(canvas, opt) {
    var g = canvas.getContext("webgl", { alpha: true, antialias: true, premultipliedAlpha: true, powerPreference: "high-performance" }); if (!g) return null;
    if (!g.getExtension("OES_standard_derivatives") || !g.getParameter(g.MAX_VERTEX_TEXTURE_IMAGE_UNITS)) return null;
    function prog(v, f, names) {
      var p = g.createProgram(); [[g.VERTEX_SHADER, v], [g.FRAGMENT_SHADER, f]].forEach(function (x) { var s = g.createShader(x[0]); g.shaderSource(s, x[1]); g.compileShader(s); if (!g.getShaderParameter(s, g.COMPILE_STATUS)) throw new Error(g.getShaderInfoLog(s)); g.attachShader(p, s); });
      names.forEach(function (n, i) { g.bindAttribLocation(p, i, n); }); g.linkProgram(p); if (!g.getProgramParameter(p, g.LINK_STATUS)) throw new Error(g.getProgramInfoLog(p));
      var U = {}, n = g.getProgramParameter(p, g.ACTIVE_UNIFORMS); for (var i = 0; i < n; i++) { var a = g.getActiveUniform(p, i).name; U[a] = g.getUniformLocation(p, a); } return { p: p, u: U };
    }
    var S = prog(SV, SF, ["p", "n", "b"]), D = prog(PV, PF, ["p", "n", "q", "m", "r"]), N = opt.points, R = g.createBuffer(), rnd = new Float32Array(N), s = 7;
    for (var i = 0; i < N; i++) { s = (s * 16807) % 2147483647; rnd[i] = s / 2147483647; } g.bindBuffer(g.ARRAY_BUFFER, R); g.bufferData(g.ARRAY_BUFFER, rnd, g.STATIC_DRAW);
    function buf(d) { var b = g.createBuffer(); g.bindBuffer(g.ARRAY_BUFFER, b); g.bufferData(g.ARRAY_BUFFER, d, g.STATIC_DRAW); return b; }
    var me = { n: N, trail: 3, top: 1, left: -2, dpr: opt.dpr, x: 0, y: 0, scale: 1 };
    me.model = function (b, img, gain, mesh) { // b = built(): ready for the graphics card
      var t = g.createTexture(); g.bindTexture(g.TEXTURE_2D, t); g.pixelStorei(g.UNPACK_FLIP_Y_WEBGL, 0); g.texImage2D(g.TEXTURE_2D, 0, g.RGB, g.RGB, g.UNSIGNED_BYTE, img); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_WRAP_S, g.CLAMP_TO_EDGE); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_WRAP_T, g.CLAMP_TO_EDGE);
      return { solid: buf(b.solid), n: b.n, gain: gain || 1.25, mesh: mesh || 0, pts: buf(b.pts), tex: t };
    };
    function attr(i, n, type, norm, stride, off) { g.enableVertexAttribArray(i); g.vertexAttribPointer(i, n, type, norm, stride, off); }
    me.draw = function (A, B, T, yaw, pitch, time) {
      var w = Math.round(canvas.clientWidth * me.dpr), h = Math.round(canvas.clientHeight * me.dpr); if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
      g.viewport(0, 0, w, h); g.clearColor(0, 0, 0, 0); g.clear(g.COLOR_BUFFER_BIT | g.DEPTH_BUFFER_BIT);
      var cy = Math.cos(yaw), sy = Math.sin(yaw), cp = Math.cos(pitch), sp = Math.sin(pitch), rot = [cy, sp * sy, -cp * sy, 0, cp, sp, sy, -sp * cy, cp * cy];
      var f = 3.05 * me.scale, z = 3.4, near = 1, far = 7, a = (far + near) / (near - far), b = 2 * far * near / (near - far), m = Math.min(w, h), vp = [f * m / w, 0, 0, 0, 0, f * m / h, 0, 0, -me.x, -me.y, a, -1, me.x * z, me.y * z, -a * z + b, z];
      function common(P) { g.useProgram(P.p); g.uniformMatrix4fv(P.u.vp, false, vp); g.uniformMatrix3fv(P.u.rot, false, rot); g.uniform1f(P.u.T, T); }
      g.enable(g.DEPTH_TEST); g.disable(g.BLEND); g.depthMask(true); common(S); g.activeTexture(g.TEXTURE0);
      [[A, 0], [B, 1]].forEach(function (x) {
        if (!x[0] || (x[1] ? T < 0.42 : T > 0.5)) return; g.bindTexture(g.TEXTURE_2D, x[0].tex); g.uniform1i(S.u.tex, 0); g.uniform1f(S.u.side, x[1]); g.uniform1f(S.u.gain, x[0].gain); g.uniform1f(S.u.mesh, x[0].mesh);
        g.bindBuffer(g.ARRAY_BUFFER, x[0].solid); attr(0, 3, g.SHORT, true, 12, 0); attr(1, 3, g.BYTE, true, 12, 6); attr(2, 3, g.BYTE, true, 12, 9); g.drawArrays(g.TRIANGLES, 0, x[0].n);
      });
      if (T > 0.001 && T < 0.999 && A && B) {
        g.enable(g.BLEND); g.blendFunc(g.ONE, g.ONE_MINUS_SRC_ALPHA); g.depthMask(false); common(D); g.uniform1f(D.u.top, me.top); g.uniform1f(D.u.left, me.left); g.uniform1f(D.u.px, m * 0.0165 * me.scale * Math.sqrt(26000 / me.n));
        g.bindTexture(g.TEXTURE_2D, A.tex); g.uniform1i(D.u.ta, 0); g.activeTexture(g.TEXTURE1); g.bindTexture(g.TEXTURE_2D, B.tex); g.uniform1i(D.u.tb, 1);
        g.bindBuffer(g.ARRAY_BUFFER, A.pts); attr(0, 3, g.FLOAT, false, 24, 0); attr(1, 3, g.FLOAT, false, 24, 12); g.bindBuffer(g.ARRAY_BUFFER, B.pts); attr(2, 3, g.FLOAT, false, 24, 0); attr(3, 3, g.FLOAT, false, 24, 12); g.bindBuffer(g.ARRAY_BUFFER, R); attr(4, 1, g.FLOAT, false, 0, 0);
        for (var k = me.trail; k >= 0; k--) { g.uniform1f(D.u.lag, k * 0.0085); g.drawArrays(g.POINTS, 0, me.n); } g.disableVertexAttribArray(3); g.disableVertexAttribArray(4); g.activeTexture(g.TEXTURE0); g.depthMask(true);
      }
    };
    return me;
  }
  function build(m, N) { // every corner on its own (for the lines), 12 bytes each, and the evenly spread points
    var n = m.nt * 3, ab = new ArrayBuffer(n * 12), s16 = new Int16Array(ab), s8 = new Int8Array(ab);
    for (var i = 0; i < n; i++) { var v = 3 * m.F[i], q = m.quads && m.F[i - i % 6 + 4] !== m.F[i - i % 6 + 5] ? (i % 6 < 3 ? 1 : 2) : -1; for (var k = 0; k < 3; k++) { s16[6 * i + k] = Math.round(m.P[v + k] * 32767); s8[12 * i + 6 + k] = Math.round(m.N[v + k] * 127); s8[12 * i + 9 + k] = i % 3 === k || k === q ? 127 : 0; } }
    return { solid: ab, n: n, pts: sample(m, N) };
  }
  // Loading and building run beside the page (a worker), so the page never waits for them.
  var src = root.document && document.currentScript && document.currentScript.src, helper = null, open = {}, count = 0;
  function fetchModel(url, N) {
    var here = function () { return load(url).then(function (m) { return build(m, N); }); }; if (!src || !root.Worker) return here();
    if (helper === null) { try { helper = new Worker(src); helper.onmessage = function (e) { var o = open[e.data.id]; delete open[e.data.id]; if (e.data.ok) o[0](e.data.b); else o[1](new Error("model")); }; helper.onerror = function () { helper = false; Object.keys(open).forEach(function (k) { open[k][1](new Error("worker")); }); open = {}; }; } catch (x) { helper = false; } }
    if (!helper) return here(); return new Promise(function (y, n) { open[++count] = [y, n]; helper.postMessage({ id: count, url: url, N: N }); }).catch(here);
  }
  if (!root.document) { root.onmessage = function (e) { var d = e.data; load(d.url).then(function (m) { return build(m, d.N); }).then(function (b) { root.postMessage({ id: d.id, ok: true, b: b }, [b.solid, b.pts.buffer]); }, function () { root.postMessage({ id: d.id }); }); }; return; }
  root.Forge = { model: fetchModel, make: Forge };
})(typeof window === "undefined" ? self : window);
