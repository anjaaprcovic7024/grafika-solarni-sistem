#version 330 core

in vec2 v_uv;
in vec3 v_world_pos;
in vec3 v_world_normal;

out vec4 frag_colour;

uniform sampler2D uni_albedo_tex;
uniform float uni_time;

void main()
{
    vec3 base = texture(uni_albedo_tex, v_uv).rgb;

    /* Blago "treperanje" povrsine sunca - pomjeramo uzorkovanje teksture
     * kroz vrijeme na osnovu sinusa/kosinusa. Ovo je namjerno drugaciji
     * shader od planet_shader-a (Sunce je jedini emisivni objekat u sceni,
     * bez ikakvog osvjetljenja/sjenke). */
    vec2 flicker_uv = v_uv + vec2(sin(uni_time * 0.3 + v_uv.y * 20.0) * 0.003,
                                    cos(uni_time * 0.25 + v_uv.x * 20.0) * 0.003);
    vec3 flicker = texture(uni_albedo_tex, flicker_uv).rgb;

    vec3 colour = mix(base, flicker, 0.5) * 1.6;

    frag_colour = vec4(colour, 1.0);
}
