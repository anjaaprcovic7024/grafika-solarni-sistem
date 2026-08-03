#version 330 core

in vec2 v_uv;
out vec4 frag_colour;

uniform sampler2D uni_tex;
uniform float uni_threshold;

void main()
{
    vec3 c = texture(uni_tex, v_uv).rgb;
    float luminance = dot(c, vec3(0.2126, 0.7152, 0.0722));

    if(luminance > uni_threshold)
        frag_colour = vec4(c, 1.0);
    else
        frag_colour = vec4(0.0, 0.0, 0.0, 1.0);
}
