#version 330 core

in vec2 v_uv;
out vec4 frag_colour;

uniform sampler2D uni_tex;
uniform float uni_target_height;

void main()
{
    float texel = 1.0 / uni_target_height;
    float weights[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);

    vec3 result = texture(uni_tex, v_uv).rgb * weights[0];

    int i;
    for(i = 1; i < 5; i++)
    {
        result += texture(uni_tex, v_uv + vec2(0.0, texel * i)).rgb * weights[i];
        result += texture(uni_tex, v_uv - vec2(0.0, texel * i)).rgb * weights[i];
    }

    frag_colour = vec4(result, 1.0);
}
