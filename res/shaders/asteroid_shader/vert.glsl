#version 330 core

layout(location = 0) in vec3 pos;
layout(location = 1) in float point_size;

uniform mat4 uni_VP;

out float v_seed;

void main()
{
    gl_Position = uni_VP * vec4(pos, 1.0);
    gl_PointSize = point_size;

    /* jednostavan "hash" na osnovu pozicije - koristi se u fragment
     * shaderu za blagu varijaciju boje po asteroidu */
    v_seed = pos.x * 12.9898 + pos.z * 78.233;
}
