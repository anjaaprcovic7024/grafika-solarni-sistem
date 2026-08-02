#version 330 core

in vec2 v_uv;
in vec3 v_world_pos;
in vec3 v_world_normal;

out vec4 frag_colour;

uniform sampler2D uni_albedo_tex;
uniform sampler2D uni_night_tex;
uniform int uni_has_night_tex;

uniform vec3 uni_light_direction; /* iz planete ka Suncu, normalizovano - racuna se PO OBJEKTU u main_state.c */
uniform vec3 uni_light_colour;
uniform vec3 uni_ambient;
uniform vec3 uni_camera_position;
uniform vec3 uni_atmosphere_colour;

void main()
{
    vec3 N = normalize(v_world_normal);
    vec3 L = normalize(uni_light_direction);

    float ndotl = dot(N, L);
    float lit = max(ndotl, 0.0);

    vec3 albedo = texture(uni_albedo_tex, v_uv).rgb;
    vec3 colour = albedo * (uni_ambient + uni_light_colour * lit);

    /* Nocna strana: umjesto da ostane potpuno crna kao kod obicnog lamberta
     * sa casa, ovde mesamo "svjetla gradova" tamo gdje je ndotl < 0.
     * Ovo je nasa dodatna tekstura koja NIJE albedo - koristi se iskljucivo
     * emisivno, u zavisnosti od osvjetljenosti povrsine. */
    if(uni_has_night_tex == 1)
    {
        float night_factor = smoothstep(0.15, -0.15, ndotl); /* 0 na danu -> 1 u dubokoj noci */
        vec3 night = texture(uni_night_tex, v_uv).rgb;
        colour = mix(colour, night, night_factor * 0.9);
    }

    /* Fresnel "atmosfera" rub-osvjetljenje - modifikacija u odnosu na
     * obican lambert shader sa casa (nema je u object_shader-u sa vjezbi) */
    vec3 V = normalize(uni_camera_position - v_world_pos);
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    colour += uni_atmosphere_colour * fresnel * max(ndotl, 0.15);

    frag_colour = vec4(colour, 1.0);
}
