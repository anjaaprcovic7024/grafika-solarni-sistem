#version 330 core

in float v_seed;
out vec4 frag_colour;

void main()
{
    /* gl_PointCoord ide od (0,0) do (1,1) unutar tacke - odbacujemo
     * uglove kako bismo dobili krug umesto kvadrata */
    vec2 c = gl_PointCoord - vec2(0.5);
    if(dot(c, c) > 0.25) discard;

    /* proceduralna varijacija boje po asteroidu na osnovu "hash" semena */
    float n = fract(sin(v_seed) * 43758.5453);
    vec3 base_colour = mix(vec3(0.35, 0.30, 0.25), vec3(0.55, 0.50, 0.45), n);

    /* blaga sfericna senka ka ivici tacke, da ne izgleda kao ravan disk */
    float shade = 1.0 - length(c) * 0.6;

    frag_colour = vec4(base_colour * shade, 1.0);
}
