#version 330 core

layout(location = 0) in vec3 pos;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec3 norm;

uniform mat4 uni_M;
uniform mat4 uni_VP;

out vec2 v_uv;
out vec3 v_world_pos;
out vec3 v_world_normal;

void main()
{
    vec4 world_pos = uni_M * vec4(pos, 1.0);
    gl_Position = uni_VP * world_pos;

    v_uv = uv;
    v_world_pos = world_pos.xyz;

    /* skaliranje je uniformno (isti faktor po sve 3 ose), pa nam ovde
     * ne treba puna inverzno-transponovana normal matrica */
    v_world_normal = normalize(mat3(uni_M) * norm);
}
