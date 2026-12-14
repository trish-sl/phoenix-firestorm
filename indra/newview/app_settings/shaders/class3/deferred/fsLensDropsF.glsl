// Weather: lens effects (FSWeatherLensDrops, fsprecipitation.cpp). One full screen pass after the finishing effects,
// on the display encoded image, at window size (after any upscale). What the weather leaves on the camera lens:
//  - drops (rain, drizzle, sleet): each a small lens showing the image around it upside down and shrunk, as a real
//    drop on glass does, with a soft dark rim and a soft highlight near its top. Up to 32 from a list kept on the
//    CPU (fsweather::LensDrops). Every outline is uneven, fixed per drop: a few low harmonics of the radius with the
//    drop's own phases and sizes, and a slight squash at the drop's own angle. Sliding drops draw out into a teardrop
//    and leave a short thin wet trail above them; merged drops are lumpier. Refraction, rim and highlight follow the
//    uneven outline.
//  - the film (fsweather::LensFilm): a soft wet sheen with a few downward streaks in rain, frost in snow, a dusty film
// Every pattern is fixed per drop or fixed on the screen, and everything is smooth: no noise, dither or jitter that
// would change from frame to frame.

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

uniform sampler2D diffuseRect;
uniform vec2 screen_res;
uniform vec4 fs_lens_drops[32];   // xy: the centre (0..1, y up), z: the radius in screen heights, w: how wet 0..1
uniform vec4 fs_lens_shape[32];   // x: teardrop stretch 0..1, y: trail length (screen heights), z: seed 0..1, w: lump
uniform int fs_lens_drop_count;
uniform vec4 fs_lens_film;        // x: wet sheen, y: frost, z: dust, each 0..1
// The weather's tint (FSWeatherTint), in display colour: rgb the colour, a how much. The water on the lens is the
// rain that fell, so the drops, their trails and the streaks take it fully, the sheen and the frost a little.
uniform vec4 fs_lens_tint;

// what the light through tinted water becomes: times the tint by share k of its amount
vec3 lens_tinted(vec3 c, float k)
{
    return c * mix(vec3(1.0), fs_lens_tint.rgb, fs_lens_tint.a * k);
}

in vec2 vary_fragcoord;

const float TAU = 6.2831853;

// A fixed hash of a cell on the screen, 0..1 (integer only, the same on every GPU and every frame)
float lens_hash(ivec2 c, int salt)
{
    uvec2 v = uvec2(c + ivec2(4096)) * uvec2(1664525u, 1013904223u) + uvec2(uint(salt) * 2654435761u);
    v.x += v.y * 1664525u;
    v.y += v.x * 1664525u;
    v = v ^ (v >> 16u);
    v.x += v.y * 1664525u;
    v.y += v.x * 1664525u;
    v = v ^ (v >> 16u);
    return float((v.x ^ v.y) & 0xffffffu) / 16777215.0;
}

// Smooth value noise, fixed on the screen (p in cells)
float lens_noise(vec2 p, int salt)
{
    vec2 i = floor(p);
    vec2 f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    ivec2 c = ivec2(i);
    float a = lens_hash(c, salt);
    float b = lens_hash(c + ivec2(1, 0), salt);
    float d = lens_hash(c + ivec2(0, 1), salt);
    float e = lens_hash(c + ivec2(1, 1), salt);
    return mix(mix(a, b, f.x), mix(d, e, f.x), f.y);
}

{
    for (int j = -1; j <= 1; ++j)
    {
        for (int i = -1; i <= 1; ++i)
        {
            ivec2 c = c0 + ivec2(i, j);
        }
    }
}

// A drop's own constants from its seed, 0..1 each (fixed while the drop lives)
float drop_rand(float seed, float k)
{
    return fract(sin(seed * 91.345 + k * 47.853) * 43758.5453);
}

// Where p (screen heights, relative to the drop's centre, in radii) sits in a drop's uneven outline: the return is
// the distance as a share of the outline's radius in that direction (1 on the edge), and qn the point pulled onto a
// round drop of radius 1, which the refraction and highlight use.
float drop_shape(vec2 q, vec4 shape, out vec2 qn)
{
    float seed = shape.z;
    float lump = shape.w;
    float stretch = shape.x;

    // the squash, at the drop's own angle
    float ang = drop_rand(seed, 1.0) * TAU;
    float squash = 1.0 + 0.18 * drop_rand(seed, 2.0) * lump;
    vec2 cs = vec2(cos(ang), sin(ang));
    vec2 r = vec2(dot(q, cs), dot(q, vec2(-cs.y, cs.x)));
    r.x *= squash;
    q = r.x * cs + r.y * vec2(-cs.y, cs.x);

    // a sliding drop: drawn out upward into a teardrop, narrowing toward its tail
    if (q.y > 0.0 && stretch > 0.0)
    {
        q.y /= 1.0 + 1.3 * stretch;
        q.x *= 1.0 + 0.9 * stretch * clamp(q.y, 0.0, 1.0);
    }
    else
    {
        q.y *= 1.0 - 0.12 * stretch; // the front flattens a little
    }

    // the outline's wobble: low harmonics with the drop's own phases and sizes
    float a = atan(q.y, q.x + 1e-7); // atan(0, 0) is undefined, and AMD gives NaN at the drop's centre
    float wob = (0.04 + 0.05 * drop_rand(seed, 3.0)) * cos(2.0 * a + TAU * drop_rand(seed, 4.0))
              + (0.03 + 0.04 * drop_rand(seed, 5.0)) * cos(3.0 * a + TAU * drop_rand(seed, 6.0))
              + (0.01 + 0.02 * drop_rand(seed, 7.0)) * cos(5.0 * a + TAU * drop_rand(seed, 8.0));
    float edge = 1.0 + lump * wob;
    qn = q / edge;
    return length(q) / edge;
}

float lens_luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec2 uv = vary_fragcoord;
    vec4 base = textureLod(diffuseRect, uv, 0.0);
    vec3 col = base.rgb;
    float aspect = screen_res.x / max(screen_res.y, 1.0);
    vec2 p = vec2(uv.x * aspect, uv.y); // screen heights, so round things stay round
    vec2 px = 1.0 / max(screen_res, vec2(1.0));

    float wet = fs_lens_film.x;
    float frost = fs_lens_film.y;
    float dust = fs_lens_film.z;

    // ---- the film over the whole lens ----
    if (wet > 0.0 || frost > 0.0 || dust > 0.0)
    {
        float frost_mask = 0.0;  // how much frost covers this pixel, 0..1
        if (frost > 0.0)
        {
            {
                {
                }
            }
        }

        vec3 soft = col;
        if (blur_px > 0.25)
        {
            vec2 o = px * blur_px;
            soft = col * 0.2
                 + 0.1 * (textureLod(diffuseRect, uv + vec2(o.x, 0.0), 0.0).rgb + textureLod(diffuseRect, uv - vec2(o.x, 0.0), 0.0).rgb
                        + textureLod(diffuseRect, uv + vec2(0.0, o.y), 0.0).rgb + textureLod(diffuseRect, uv - vec2(0.0, o.y), 0.0).rgb)
                 + 0.1 * (textureLod(diffuseRect, uv + o * 0.7, 0.0).rgb + textureLod(diffuseRect, uv - o * 0.7, 0.0).rgb
                        + textureLod(diffuseRect, uv + vec2(o.x, -o.y) * 0.7, 0.0).rgb + textureLod(diffuseRect, uv + vec2(-o.x, o.y) * 0.7, 0.0).rgb);
        }

        // the wet sheen: softer and a little flatter, as through a wet window
        if (wet > 0.0)
        {
            col = mix(col, lens_tinted(soft, 0.35), 0.6 * wet);
            float l = lens_luma(soft);
            col = mix(col, vec3(l) * 0.35 + col * 0.65, 0.15 * wet);   // a little colour lost
            col = col * (1.0 - 0.1 * wet) + vec3(0.05 + 0.1 * l) * wet; // a little contrast lost

            // a few downward streaks, fixed on the screen; more show as the lens gets wetter
            const float COLUMNS = 26.0;
            float cx = p.x * COLUMNS;
            ivec2 cell = ivec2(int(floor(cx)), 0);
            float h0 = lens_hash(cell, 21);
            float show = smoothstep(h0 * 0.9, h0 * 0.9 + 0.15, wet) * step(0.7, lens_hash(cell, 22));
            if (show > 0.0)
            {
                float top = 0.55 + 0.45 * lens_hash(cell, 23);
                float len = 0.25 + 0.45 * lens_hash(cell, 24);
                float centre = floor(cx) + 0.2 + 0.6 * lens_hash(cell, 25)
                             + 0.12 * sin(p.y * 7.0 + TAU * lens_hash(cell, 26)); // a gentle fixed meander
                float width = 0.06 + 0.06 * lens_hash(cell, 27); // in columns
                float d = (cx - centre) / width;
                float along = (top - p.y) / len; // 0 at its top, 1 at its end
                float m = (1.0 - smoothstep(0.6, 1.0, abs(d)))
                        * smoothstep(0.0, 0.08, along) * (1.0 - smoothstep(0.6, 1.0, along)) * show;
                if (m > 0.0)
                {
                    // a thin lens of water: bends the image sideways across it, with a faint bright edge
                    vec2 bent = uv + vec2(d * width / COLUMNS / aspect * -1.5, 0.0);
                    vec3 through = textureLod(diffuseRect, clamp(bent, vec2(0.0), vec2(1.0)), 0.0).rgb;
                    col = mix(col, lens_tinted(through * 1.04 + vec3(0.025), 1.0), 0.75 * m);
                }
            }
        }

        // the dust: a warm dull film and fixed specks that build with it
        if (dust > 0.0)
        {
            col = mix(col, soft, 0.3 * dust);
            col = mix(col, col * vec3(0.93, 0.86, 0.74) + vec3(0.07, 0.055, 0.035), 0.45 * dust);
            const float SPECK_CELLS = 70.0;
            vec2 sp = p * SPECK_CELLS;
            ivec2 sc = ivec2(floor(sp));
            float order = lens_hash(sc, 31); // which specks come first as the dust builds
            if (order < 0.35 * dust)
            {
                vec2 at = vec2(sc) + vec2(0.25) + 0.5 * vec2(lens_hash(sc, 32), lens_hash(sc, 33));
                float rad = 0.08 + 0.17 * lens_hash(sc, 34); // in cells
                float d = length(sp - at) / rad;
                float speck = (1.0 - smoothstep(0.5, 1.0, d)) * smoothstep(0.0, 0.05, 0.35 * dust - order);
                col = mix(col, col * vec3(0.55, 0.47, 0.38), 0.55 * speck);
            }
        }

        if (frost_mask > 0.0)
        {
        }
    }

    // ---- the wet trails behind sliding drops ----
    float trail_best = 0.0;
    float trail_d = 0.0;
    for (int i = 0; i < fs_lens_drop_count; ++i)
    {
        vec4 s = fs_lens_shape[i];
        if (s.y <= 0.0)
        {
            continue;
        }
        vec4 d = fs_lens_drops[i];
        float t = (p.y - d.y) / s.y; // 0 at the drop, 1 at the trail's far end
        if (t < 0.0 || t > 1.0)
        {
            continue;
        }
        float x = d.x * aspect + d.z * 0.12 * sin(t * s.y * 70.0 + TAU * s.z); // a slight fixed wobble
        float width = d.z * (0.22 - 0.1 * t);
        float dx = (p.x - x) / max(width, 1.0e-4);
        float m = (1.0 - smoothstep(0.5, 1.0, abs(dx))) * (1.0 - t) * d.w * 0.7;
        if (m > trail_best)
        {
            trail_best = m;
            trail_d = dx * width;
        }
    }
    if (trail_best > 0.0)
    {
        vec3 through = textureLod(diffuseRect, clamp(uv - vec2(trail_d * 1.2 / aspect, 0.0), vec2(0.0), vec2(1.0)), 0.0).rgb;
        col = mix(col, lens_tinted(through * 0.96 + vec3(0.02), 0.8), trail_best);
    }

    // ---- the drops ----
    // the drop that covers this pixel most (merged drops never overlap much)
    float best = 0.0;
    vec2 q_best = vec2(0.0);
    float r_best = 0.0;
    vec4 d_best = vec4(0.0);
    for (int i = 0; i < fs_lens_drop_count; ++i)
    {
        vec4 d = fs_lens_drops[i];
        vec2 q = (p - vec2(d.x * aspect, d.y)) / max(d.z, 1.0e-4); // about -1..1 across the drop
        if (dot(q, q) > 6.0) // beyond any outline, even a long teardrop's
        {
            continue;
        }
        vec2 qn;
        float rn = drop_shape(q, fs_lens_shape[i], qn);
        float w = d.w * (1.0 - smoothstep(0.88, 1.0, rn));
        if (w > best)
        {
            best = w;
            q_best = qn;
            r_best = rn;
            d_best = d;
        }
    }
    if (best > 0.0)
    {
        // the view through the drop: upside down and shrunk, from about three radii around it
        vec2 centre = vec2(d_best.x, d_best.y);
        vec2 look = centre - q_best * (1.5 * d_best.z) * vec2(1.0 / aspect, 1.0);
        vec3 through = textureLod(diffuseRect, clamp(look, vec2(0.0), vec2(1.0)), 0.0).rgb;
        // a little darker toward the rim, where the glass bends the light away; a soft highlight up and to the left
        float rim = smoothstep(0.55, 1.0, r_best);
        vec2 h = q_best - vec2(-0.3, 0.4);
        float highlight = 0.25 * exp(-dot(h, h) * 18.0);
        // the drop's water holds the tint, deepest where it is thickest (its middle)
        vec3 drop = lens_tinted(through, 1.0 - 0.4 * rim) * (1.0 - 0.35 * rim) + vec3(highlight);
        col = mix(col, drop, best);
    }

    frag_color = vec4(col, base.a);
}
