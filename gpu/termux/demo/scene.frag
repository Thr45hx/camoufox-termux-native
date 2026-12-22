#version 450
// a chip-like knot, ray marched, with soft light and a floor grid
layout(location = 0) out vec4 o; layout(push_constant) uniform P { vec2 r; float t; } u;
mat2 R(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
float knot(vec3 p) { p.xz *= R(u.t * .6); p.xy *= R(u.t * .35); float a = atan(p.z, p.x), l = length(p.xz) - 1.15; vec2 q = vec2(l, p.y); q *= R(a * 1.5); q.x = abs(q.x) - .36; q *= R(a * 3. + u.t); vec2 b = abs(q) - vec2(.13); return (length(max(b, 0.)) + min(max(b.x, b.y), 0.) - .04) * .6; }
float map(vec3 p) { return min(knot(p), p.y + 1.75); }
vec3 N(vec3 p) { vec2 e = vec2(.0015, 0); return normalize(vec3(map(p + e.xyy) - map(p - e.xyy), map(p + e.yxy) - map(p - e.yxy), map(p + e.yyx) - map(p - e.yyx))); }
void main() {
  vec2 v = (2. * gl_FragCoord.xy - u.r) / u.r.y; vec3 ro = vec3(0, .55, -4.1), rd = normalize(vec3(v, 1.75)); rd.yz *= R(.12);
  float t = 0., d = 1.; int i = 0; for (; i < 110 && t < 18. && d > .001; i++) { d = map(ro + rd * t); t += d; }
  vec3 sky = mix(vec3(.02, .03, .07), vec3(.10, .05, .20), .5 + .5 * v.y), c = sky;
  if (t < 18.) {
    vec3 p = ro + rd * t, n = N(p), l = normalize(vec3(.6, 1., -.7)); float sh = 1., s = .03; for (int k = 0; k < 28; k++) { float h = map(p + l * s); sh = min(sh, 9. * h / s); s += clamp(h, .03, .3); if (h < .002) break; } sh = clamp(sh, 0., 1.);
    float df = max(dot(n, l), 0.) * sh, sp = pow(max(dot(reflect(rd, n), l), 0.), 40.) * sh, fr = pow(1. + dot(rd, n), 3.);
    if (p.y > -1.74) c = (.5 + .5 * cos(vec3(0, 2, 4) + atan(p.z, p.x) * 2. + u.t)) * (.18 + df) + sp + fr * vec3(.3, .6, 1.);
    else { vec2 g = abs(fract(p.xz + vec2(0, u.t * .5)) - .5); float w = smoothstep(.47, .5, max(g.x, g.y)); c = mix(vec3(.03, .04, .08) + df * .12, vec3(.1, .9, .8), w * .7); }
    c = mix(c, sky, smoothstep(6., 18., t)); }
  o = vec4(pow(c, vec3(.4545)), 1); }
