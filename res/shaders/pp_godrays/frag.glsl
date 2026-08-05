#version 330 core

in vec2 v_uv;
out vec4 frag_colour;

uniform sampler2D uni_tex;          /* "bright" maska - vec sadrzi okluziju besplatno,
                                        jer je izvucena iz vec renderovane/depth-testovane scene */
uniform vec2 uni_light_pos;         /* pozicija Sunca projektovana na ekran, 0..1 */
uniform float uni_exposure;
uniform float uni_decay;
uniform float uni_density;
uniform float uni_weight;
uniform float uni_light_visible;    /* 0..1 - POSTEPENO gasenje (fade), NE vise int on/off */

const int NUM_SAMPLES = 48;

void main()
{
    if(uni_light_visible <= 0.001)
    {
        frag_colour = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec2 uv = v_uv;
    vec2 delta = (uv - uni_light_pos) * (uni_density / float(NUM_SAMPLES));

    vec3 colour = texture(uni_tex, uv).rgb;
    float decay = 1.0;

    int i;
    for(i = 0; i < NUM_SAMPLES; i++)
    {
        uv -= delta;
        vec3 s = texture(uni_tex, uv).rgb;
        s *= decay * uni_weight;
        colour += s;
        decay *= uni_decay;
    }

    /* falloff sprjecava da drugi svijetli objekti (npr. Jupiter) prave
     * svoje "lazne" repove daleko od Sunca */
    float screen_dist = distance(v_uv, uni_light_pos);
    float falloff = exp(-screen_dist * 6.0);

    frag_colour = vec4(colour * uni_exposure * falloff * uni_light_visible, 1.0);
}
