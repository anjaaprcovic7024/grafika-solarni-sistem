#version 330 core

in vec2 v_uv;
out vec4 frag_colour;

uniform sampler2D uni_scene_tex;
uniform sampler2D uni_bloom_tex;

void main()
{
    vec3 scene = texture(uni_scene_tex, v_uv).rgb;
    vec3 bloom = texture(uni_bloom_tex, v_uv).rgb;

    vec3 colour = scene + bloom * 0.9;

    /* jednostavan Reinhard tone-mapping */
    colour = colour / (colour + vec3(1.0));

    frag_colour = vec4(colour, 1.0);
}
