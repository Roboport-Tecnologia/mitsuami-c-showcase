// The GPU surface page's scene, from mitsuami's examples/gpu-surface
// scene.wgsl: a cube in space, before stars, a nebula, a sun and a ringed
// planet, all traced per pixel; and the pointer's trail, ink that drifts
// and fades in a texture drawn to from the last frame's. TRAIL or SCENE
// picks the fragment shader's pass.

struct Params {
  vec4 eye;     // xyz: the camera; w: seconds
  vec4 right;   // w: tan of half the vertical field of view
  vec4 up;      // w: this frame's seconds
  vec4 forward; // w: 1 while the pointer draws a trail
  vec4 spin0;   // the cube's rotation, by columns
  vec4 spin1;   // w: how lit up the cube is (hovered, held)
  vec4 spin2;
  vec4 size;    // pixels wide and high, scale
  vec4 stroke;  // the trail's newest stretch, xy to zw, in pixels
  vec4 planet;  // xyz: its centre; w: its radius
};
uniform Params params;
uniform sampler2D ink;
out vec4 fragment;

const float TAU = 6.2831853;
const vec3 SUN = vec3(0.5656854, 0.3394113, -0.7542472);
const vec3 SUN_COLOR = vec3(1.0, 0.86, 0.66);
const vec3 RING_AXIS = vec3(0.2279212, 0.9116846, 0.3418817);
const float CORNER = 0.09;

float hash3(vec3 p) {
  vec3 q = fract(p * vec3(0.1031, 0.1030, 0.0973));
  q += dot(q, q.yxz + 33.33);
  return fract((q.x + q.y) * q.z);
}

vec3 hash33(vec3 p) {
  vec3 q = fract(p * vec3(0.1031, 0.1030, 0.0973));
  q += dot(q, q.yxz + 33.33);
  return fract((q.xxy + q.yxx) * q.zyx);
}

// WGSL's noise3: GLSL has a noise3 of its own.
float value_noise(vec3 p) {
  vec3 i = floor(p);
  vec3 f = fract(p);
  vec3 u = f * f * (3.0 - 2.0 * f);
  vec3 x = vec3(1.0, 0.0, 0.0);
  vec3 y = vec3(0.0, 1.0, 0.0);
  vec3 z = vec3(0.0, 0.0, 1.0);
  return mix(
      mix(mix(hash3(i), hash3(i + x), u.x),
          mix(hash3(i + y), hash3(i + x + y), u.x), u.y),
      mix(mix(hash3(i + z), hash3(i + x + z), u.x),
          mix(hash3(i + y + z), hash3(i + x + y + z), u.x), u.y),
      u.z);
}

float fbm(vec3 start) {
  vec3 p = start;
  float amplitude = 0.5;
  float sum = 0.0;
  for (int i = 0; i < 5; i++) {
    sum += amplitude * value_noise(p);
    p = p * 2.03 + vec3(1.7, 9.2, 4.1);
    amplitude *= 0.5;
  }
  return sum;
}

float luma(vec3 c) { return dot(c, vec3(0.3333)); }

// Colours that cycle as `t` goes from 0 to 1.
vec3 spectrum(float t) {
  return 0.5 + 0.5 * cos(TAU * (t + vec3(0.0, 0.33, 0.67)));
}

// Stars in three layers, each a star to a cell of a grid the direction
// passes through. `pixel`: how wide a pixel is, in radians, so stars stay
// a pixel or two across.
vec3 stars(vec3 dir, float pixel) {
  vec3 color = vec3(0.0);
  for (int layer = 0; layer < 3; layer++) {
    float scale = 40.0 * pow(1.8, float(layer));
    vec3 p = dir * scale;
    vec3 cell = floor(p);
    vec3 h = hash33(cell + float(layer) * 17.0);
    vec3 star = cell + 0.2 + 0.6 * h;
    float d = length(p - star) / (pixel * scale);
    // Most cells have none, and most stars are faint.
    float bright = step(0.55, h.x) * pow(fract(h.x * 7.31 + h.y * 3.7), 6.0) *
                   3.0 / (1.0 + float(layer));
    float twinkle =
        0.75 + 0.25 * sin(params.eye.w * (1.5 + 5.0 * h.z) + h.y * 40.0);
    vec3 tint = mix(vec3(1.0, 0.72, 0.5), vec3(0.62, 0.78, 1.0), h.z);
    color += tint * bright * twinkle *
             (exp(-d * d * 0.9) + 0.03 * bright / (1.0 + d * d));
  }
  return color;
}

// Violet and teal dust along a band across the sky.
vec3 nebula(vec3 dir) {
  vec3 warp =
      vec3(fbm(dir * 1.6), fbm(dir * 1.6 + 5.2), fbm(dir * 1.6 + 9.7));
  float n = fbm(dir * 2.4 + warp * 1.8);
  // WGSL's pow(x, 2.0), of an x that may be negative: its square.
  float across = dot(dir, vec3(0.28, 0.93, 0.23)) * 2.0;
  float band = exp(-(across * across));
  float dust = smoothstep(0.32, 0.85, n) * (0.25 + band);
  vec3 violet = vec3(0.42, 0.10, 0.60);
  vec3 teal = vec3(0.04, 0.38, 0.52);
  vec3 glow = mix(violet, teal, smoothstep(0.35, 0.65, warp.x)) * dust * 0.32;
  return glow + vec3(0.003, 0.004, 0.010);
}

// Whatever is infinitely far: the sky, the sun.
vec3 sky(vec3 dir, float pixel) {
  // Rounding takes the dot a little past 1, where the pow overflows.
  float s = clamp(dot(dir, SUN), 0.0, 1.0);
  vec3 sun = SUN_COLOR * (pow(s, 20000.0) * 30.0 + pow(s, 400.0) * 0.3 +
                          pow(s, 16.0) * 0.05);
  return nebula(dir) + stars(dir, pixel) + sun;
}

// The sky in the cube's panels: the nebula and the sun, stars faint.
vec3 sky_reflected(vec3 dir, float pixel) {
  return sky(dir, pixel) - stars(dir, pixel) * 0.8 + nebula(dir) * 0.5;
}

float sphere(vec3 ro, vec3 rd, vec3 centre, float radius) {
  vec3 oc = ro - centre;
  float b = dot(oc, rd);
  float h = b * b - dot(oc, oc) + radius * radius;
  if (h < 0.0) {
    return -1.0;
  }
  return -b - sqrt(h);
}

// How much of the ring there is `r` from the planet's centre: bands, with
// a gap.
float ring_density(float r) {
  float radius = params.planet.w;
  float x = (r - radius * 1.3) / (radius * 0.95);
  if (x < 0.0 || x > 1.0) {
    return 0.0;
  }
  float bands = (0.7 + 0.3 * sin(r * 2.3)) * (0.75 + 0.25 * sin(r * 9.7 + 1.0));
  float gap = smoothstep(0.02, 0.05, abs(x - 0.62));
  return bands * gap * smoothstep(0.0, 0.05, x) * smoothstep(1.0, 0.9, x) *
         0.85;
}

float ring_hit(vec3 ro, vec3 rd) {
  float t = dot(params.planet.xyz - ro, RING_AXIS) / dot(rd, RING_AXIS);
  return t > 0.0 ? t : -1.0;
}

vec3 planet_color(vec3 p) {
  vec3 n = normalize(p - params.planet.xyz);
  float latitude = dot(n, RING_AXIS);
  float swirl = fbm(n * 3.0 + vec3(0.0, params.eye.w * 0.01, 0.0));
  float bands = 0.5 + 0.5 * sin(latitude * 22.0 + swirl * 5.0);
  vec3 base = mix(vec3(0.55, 0.32, 0.18), vec3(0.93, 0.78, 0.55), bands);
  // The ring's shadow on it.
  float light = smoothstep(-0.05, 0.25, dot(n, SUN));
  float t = ring_hit(p, SUN);
  if (t > 0.0) {
    light *= 1.0 - ring_density(length(p + SUN * t - params.planet.xyz));
  }
  float rim = pow(1.0 - abs(dot(n, normalize(params.eye.xyz - p))), 3.0);
  return base * (light * SUN_COLOR + 0.015) +
         vec3(0.3, 0.55, 1.0) * rim * (0.15 + light);
}

vec3 ring_color(vec3 p) {
  float r = length(p - params.planet.xyz);
  vec3 dust = mix(vec3(0.75, 0.66, 0.55), vec3(0.5, 0.45, 0.42),
                  hash3(vec3(floor(r * 4.0))));
  // The planet's shadow on it, softened at its edge.
  vec3 to_planet = params.planet.xyz - p;
  float off_axis = length(cross(to_planet, SUN)) / params.planet.w;
  float shadow = dot(to_planet, SUN) > 0.0
                     ? mix(0.1, 1.0, smoothstep(0.96, 1.04, off_axis))
                     : 1.0;
  return dust * SUN_COLOR * (0.35 + 0.65 * abs(dot(RING_AXIS, SUN))) * shadow;
}

// The cube's own space: its centre at the origin, 2 across, corners
// rounded.
float cube_distance(vec3 p) {
  vec3 q = abs(p) - vec3(1.0 - CORNER);
  return length(max(q, vec3(0.0))) + min(max(q.x, max(q.y, q.z)), 0.0) -
         CORNER;
}

// Marches from where the ray meets the cube's bounds.
float cube_hit(vec3 ro, vec3 rd) {
  vec3 t0 = (-1.0 - ro) / rd;
  vec3 t1 = (1.0 - ro) / rd;
  vec3 lower = min(t0, t1);
  vec3 upper = max(t0, t1);
  float enter = max(max(lower.x, lower.y), lower.z);
  float leave = min(min(upper.x, upper.y), upper.z);
  if (enter > leave || leave < 0.0) {
    return -1.0;
  }
  float t = max(enter, 0.0);
  for (int i = 0; i < 48; i++) {
    float d = cube_distance(ro + rd * t);
    if (d < 0.0005) {
      return t;
    }
    t += d;
    if (t > leave) {
      break;
    }
  }
  return -1.0;
}

vec3 cube_normal(vec3 p) {
  vec2 e = vec2(0.0005, 0.0);
  return normalize(vec3(cube_distance(p + e.xyy) - cube_distance(p - e.xyy),
                        cube_distance(p + e.yxy) - cube_distance(p - e.yxy),
                        cube_distance(p + e.yyx) - cube_distance(p - e.yyx)));
}

// Iridescent panels, with glowing Truchet circuits that pulse out from
// each face's middle, and the sky reflected in them. `p` and `nl` in the
// cube's space, `n` and `rd` in the world's; `pixel`: a pixel's width in
// radians, `depth`: how far the face is.
vec3 cube_color(vec3 p, vec3 nl, vec3 n, vec3 rd, float pixel, float depth) {
  vec3 a = abs(nl);
  vec2 uv;
  float face;
  if (a.x > a.y && a.x > a.z) {
    uv = p.yz;
    face = sign(nl.x);
  } else if (a.y > a.z) {
    uv = p.xz;
    face = sign(nl.y) * 2.0;
  } else {
    uv = p.xy;
    face = sign(nl.z) * 3.0;
  }
  float time = params.eye.w;
  float cells = 5.0;
  vec2 g = (uv * 0.5 + 0.5) * cells;
  vec2 cell = floor(g);
  vec2 f = fract(g) - 0.5;
  float h = hash3(vec3(cell, face * 7.0));
  if (h > 0.5) {
    f.x = -f.x;
  }
  float arc = min(abs(length(f - 0.5) - 0.5), abs(length(f + 0.5) - 0.5));
  float width = max(depth * pixel * cells, 0.015);
  float line = 1.0 - smoothstep(0.035, 0.035 + width, arc);
  float seam = smoothstep(0.0, 0.03 + width, 0.5 - max(abs(f.x), abs(f.y)));
  float pulse = pow(0.5 + 0.5 * sin(time * 2.2 - length(uv) * 5.0 + face), 6.0);
  float energy = line * (0.12 + pulse) * seam;
  vec3 emissive =
      mix(vec3(0.1, 0.9, 1.0), vec3(1.0, 0.25, 0.85),
          0.5 + 0.5 * sin(face * 1.7 + time * 0.4 + uv.x * 1.5));

  float facing = max(dot(n, -rd), 0.0);
  vec3 film = spectrum(facing * 1.2 + h * 0.2 + face * 0.1);
  float brushed = 0.8 + 0.2 * value_noise(vec3(uv.x * 3.0, uv.y * 90.0, face));
  vec3 base = mix(vec3(0.02, 0.022, 0.03), film * 0.5, 0.6) * brushed *
              (0.25 + 0.75 * seam) * (0.85 + 0.3 * h);
  float diffuse = max(dot(n, SUN), 0.0);
  vec3 half_way = normalize(SUN - rd);
  float specular = pow(max(dot(n, half_way), 0.0), 90.0) * 3.0;
  float fresnel = 0.04 + 0.96 * pow(1.0 - facing, 5.0);
  vec3 reflected = sky_reflected(reflect(rd, n), pixel);
  float edge = smoothstep(0.9, 1.0, max(abs(uv.x), abs(uv.y)));
  float glow = params.spin1.w * pow(1.0 - facing, 2.0);

  return base * (diffuse * SUN_COLOR * 1.6 + vec3(0.12, 0.1, 0.18)) +
         (specular * SUN_COLOR + reflected * (0.2 + 0.8 * fresnel)) * seam +
         emissive * (energy * 2.5 + edge * 0.25 + glow * 0.6);
}

#if defined(TRAIL)
// The ink: last frame's, carried along a swirling flow and fading, and the
// pointer's newest stretch drawn in. Its rows count down from the top, as
// WGSL's do: row 0 is the texture's first.
vec4 trail(vec2 at) {
  vec2 dims = vec2(textureSize(ink, 0));
  vec2 uv = at / dims;
  float scale = params.size.z;
  float dt = params.up.w;
  float time = params.eye.w;
  // The flow: the curl of a noise field, so it swirls without sinks.
  vec2 q = uv * params.size.xy / scale / 110.0;
  float e = 0.01;
  float n_up = value_noise(vec3(q.x, q.y + e, time * 0.2));
  float n_down = value_noise(vec3(q.x, q.y - e, time * 0.2));
  float n_right = value_noise(vec3(q.x + e, q.y, time * 0.2));
  float n_left = value_noise(vec3(q.x - e, q.y, time * 0.2));
  vec2 flow = vec2(n_up - n_down, n_left - n_right) / (2.0 * e) * 45.0;
  vec2 drifted = uv - flow * dt * scale / params.size.xy;
  vec3 color = textureLod(ink, drifted, 0.0).rgb * exp(-dt * 2.6);
  if (params.forward.w > 0.5) {
    vec2 p = uv * params.size.xy;
    vec2 a = params.stroke.xy;
    vec2 ab = params.stroke.zw - a;
    float along = clamp(dot(p - a, ab) / max(dot(ab, ab), 0.0001), 0.0, 1.0);
    float d = length(p - a - ab * along) / scale;
    float moved = length(ab) / scale;
    float sparkle = 0.5 + value_noise(vec3(p / scale / 5.0, time * 3.0));
    color += spectrum(time * 0.15) * exp(-d * d / 30.0) *
             clamp(moved / 6.0, 0.0, 1.0) * 0.7 * sparkle;
  }
  return vec4(min(color, vec3(3.0)), 1.0);
}

void main() { fragment = trail(gl_FragCoord.xy); }
#endif

#if defined(SCENE)
vec4 scene(vec2 at) {
  vec2 size = params.size.xy;
  vec2 uv = at / size;
  // The ink bends the view through it, as a lens would, by its slope.
  vec2 texel = 1.0 / vec2(textureSize(ink, 0));
  vec3 here = textureLod(ink, uv, 0.0).rgb;
  float dx = luma(textureLod(ink, uv + vec2(texel.x, 0.0), 0.0).rgb) -
             luma(textureLod(ink, uv - vec2(texel.x, 0.0), 0.0).rgb);
  float dy = luma(textureLod(ink, uv + vec2(0.0, texel.y), 0.0).rgb) -
             luma(textureLod(ink, uv - vec2(0.0, texel.y), 0.0).rgb);
  vec2 bent = at + vec2(dx, dy) * 18.0 * params.size.z;

  float tan_half = params.right.w;
  vec2 ndc = (bent - size * 0.5) / (size.y * 0.5);
  vec3 ro = params.eye.xyz;
  vec3 rd = normalize(params.forward.xyz +
                      (params.right.xyz * ndc.x - params.up.xyz * ndc.y) *
                          tan_half);
  float pixel = 2.0 * tan_half / size.y;

  // Nearest last: the sky, the planet, the cube, the ring over either.
  vec3 color = sky(rd, pixel);
  float nearest = 1e9;
  float tp = sphere(ro, rd, params.planet.xyz, params.planet.w);
  if (tp > 0.0) {
    color = planet_color(ro + rd * tp);
    nearest = tp;
  }
  mat3 spin = mat3(params.spin0.xyz, params.spin1.xyz, params.spin2.xyz);
  vec3 local_ro = ro * spin;
  vec3 local_rd = rd * spin;
  float tc = cube_hit(local_ro, local_rd);
  if (tc > 0.0 && tc < nearest) {
    vec3 p = local_ro + local_rd * tc;
    vec3 nl = cube_normal(p);
    color = cube_color(p, nl, spin * nl, rd, pixel, tc);
    nearest = tc;
  }
  float tr = ring_hit(ro, rd);
  if (tr > 0.0 && tr < nearest) {
    vec3 p = ro + rd * tr;
    color = mix(color, ring_color(p),
                ring_density(length(p - params.planet.xyz)));
  }

  color = min(color + here * 0.9 + vec3(pow(luma(here), 3.0) * 0.5),
              vec3(64.0));
  // Tone mapped (ACES, fitted), and darker towards the corners.
  color = clamp((color * (2.51 * color + 0.03)) /
                    (color * (2.43 * color + 0.59) + 0.14),
                vec3(0.0), vec3(1.0));
  vec2 centred = (at - size * 0.5) / size;
  color *= 1.0 - 0.6 * dot(centred, centred);
  // Dithered, so the nebula's gradients don't band.
  color += (hash3(vec3(at, params.eye.w)) - 0.5) / 255.0;
  return vec4(color, 1.0);
}

// Linear to sRGB, as WGSL's sRGB target encodes it: GL's default
// framebuffer here doesn't.
vec3 encode(vec3 linear) {
  vec3 c = clamp(linear, 0.0, 1.0);
  return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055,
             step(vec3(0.0031308), c));
}

void main() {
  // GL's rows count up from the bottom, WGSL's down from the top.
  vec4 color = scene(vec2(gl_FragCoord.x, params.size.y - gl_FragCoord.y));
  fragment = vec4(encode(color.rgb), 1.0);
}
#endif
