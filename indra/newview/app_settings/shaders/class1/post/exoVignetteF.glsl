/***********************************
 * exolineartoneF.glsl
 * Provides linear tone mapping functionality.
 * Copyright Geenz Spad, 2012
 ***********************************/
#extension GL_ARB_texture_rectangle : enable

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

uniform sampler2D diffuseRect;
uniform vec2 screen_res;
uniform vec3 vignette;
uniform vec3 fs_tile_to_frame; // <FS:Trish/> a snapshot in tiles: this tile's uv to the picture's, uv + uv * z + xy; 0 without
in vec2 vary_fragcoord;


void main ()
{
    vec4 diff = texture(diffuseRect, vary_fragcoord.xy);
    // <FS:Trish> A snapshot in tiles: the vignette over the whole picture, not in each tile
    //vec2 tc = vary_fragcoord - 0.5f;
    vec2 tc = vary_fragcoord + vary_fragcoord * fs_tile_to_frame.z + fs_tile_to_frame.xy - 0.5f;
    // </FS:Trish>
    float vignette_val = 1 - dot(tc, tc);
    // <FS:Trish> A negative third value in RenderVignette made the base negative, NaN on AMD
    //diff.rgb *= clamp(pow(mix(1, vignette_val * vignette_val * vignette_val * vignette_val * vignette.z, vignette.x), vignette.y), 0, 1);
    diff.rgb *= clamp(pow(max(mix(1, vignette_val * vignette_val * vignette_val * vignette_val * vignette.z, vignette.x), 0), vignette.y), 0, 1);
    // </FS:Trish>
    frag_color = diff;
    // frag_color = vec4(0.0, 1.0, 0.0, 0.5);
}
