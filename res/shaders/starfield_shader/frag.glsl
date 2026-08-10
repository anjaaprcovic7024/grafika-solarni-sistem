#version 330 core

in vec2 v_uv;
out vec4 frag_colour;

uniform mat4 uni_inv_view;
uniform float uni_tan_half_fov;
uniform float uni_aspect;

float hash1(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

vec2 hash2(vec2 p)
{
    return vec2(hash1(p), hash1(p + vec2(31.7, 71.3)));
}

void main()
{
    // rekonstrukcija pravca pogleda za ovaj piksel iz NDC koordinata 
    vec2 ndc = v_uv * 2.0 - 1.0;
    vec3 view_dir = normalize(vec3(ndc.x * uni_aspect * uni_tan_half_fov,
                                     ndc.y * uni_tan_half_fov,
                                     -1.0));
    vec3 world_dir = normalize((uni_inv_view * vec4(view_dir, 0.0)).xyz);

    /* sfericne koordinate iz pravca pogleda - koriste se kao 2D "mreza"
    za proceduralno postavljanje zvijezda (klasicna grid-based tehnika:
    u svakoj celiji nasumicno postoji ili ne postoji jedna zvijezda) */
    float theta = atan(world_dir.z, world_dir.x);
    float phi = acos(world_dir.y);

    vec2 st = vec2(theta, phi) * 70.0; // gustina zvijezda 

    vec2 i_st = floor(st);
    vec2 f_st = fract(st);

    float brightness = 0.0;
    vec3 star_tint = vec3(1.0);

    int x, y;
    for(y = -1; y <= 1; y++)
    {
        for(x = -1; x <= 1; x++)
        {
            vec2 neighbor = vec2(float(x), float(y));
            vec2 point_pos = hash2(i_st + neighbor);
            vec2 diff = neighbor + point_pos - f_st;
            float dist = length(diff);

            // samo mali procenat celija zaista dobija zvijezdu 
            float star_chance = hash1(i_st + neighbor + vec2(5.0, 9.0));
            if(star_chance > 0.97)
            {
                float star = smoothstep(0.06, 0.0, dist);
                float twinkle_seed = hash1(i_st + neighbor + vec2(3.0, 7.0));
                float b = star * (0.5 + 0.5 * twinkle_seed);

                if(b > brightness)
                {
                    brightness = b;
                    float tint_seed = hash1(i_st + neighbor + vec2(1.0, 2.0));
                    star_tint = mix(vec3(0.75, 0.82, 1.0), vec3(1.0, 0.9, 0.75), tint_seed);
                }
            }
        }
    }

    frag_colour = vec4(star_tint * brightness, 1.0);
}
