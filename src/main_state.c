#include <main_state.h>
#include <glad/glad.h>
#include <math.h>
#include <stdlib.h>

#include <rafgl.h>
#include <game_constants.h>

#include "sphere_gen.h"
#include "proc_textures.h"

/*

Hijerarhija: Sunce (root)
         - Zemlja  (orbitira oko Sunca, rotira oko sopstvene ose)
         - Mjesec (orbitira oko Zemlje)
         - "Jupiter" (orbitira oko Sunca)

 svako tijelo cuva samo svoju SVJETSKU POZICIJU
 (position), a ne punu matricu roditelja
 */

#define NUM_BODIES 4

#define BODY_SUN     0
#define BODY_EARTH   1
#define BODY_MOON    2
#define BODY_JUPITER 3

typedef struct
{
    rafgl_meshPUN_t mesh;
    rafgl_texture_t albedo_tex;
    rafgl_texture_t night_tex;
    int has_night_tex;
    int is_sun;

    float radius;         /* vizuelni poluprecnik (uniformno skaliranje) */
    float orbit_radius;   /* rastojanje od roditelja (0 za Sunce) */
    float orbit_speed;    /* rad/s oko roditelja */
    float spin_speed;     /* rad/s oko sopstvene Y ose */

    float orbit_angle;
    float spin_angle;

    int parent_index;     /* -1 za Sunce; manji index od trenutnog */
    vec3_t position;      /* svjetska pozicija, azurira se svakog frejma u update-u */
} celestial_body_t;

static celestial_body_t bodies[NUM_BODIES];

static GLuint planet_shader, sun_shader;

/* uniform lokacije, planet_shader */
static GLint p_uni_M, p_uni_VP, p_uni_albedo_tex, p_uni_night_tex, p_uni_has_night_tex;
static GLint p_uni_light_direction, p_uni_light_colour, p_uni_ambient, p_uni_camera_position, p_uni_atmosphere_colour;

/* uniform lokacije,sun_shader */
static GLint s_uni_M, s_uni_VP, s_uni_albedo_tex, s_uni_time;

static float sim_time = 0.0f;

/* Kamera - slobodan let (isti stil kontrola kao na vjezbama: LMB + mis
za rotaciju pogleda, WASD + SPACE/CTRL za kretanje) */

static vec3_t camera_position = { 0.0f, 6.0f, 22.0f };
static vec3_t camera_up = { 0.0f, 1.0f, 0.0f };
static float camera_yaw = -M_PIf * 0.5f;
static float camera_pitch = -0.2f;

static int reshow_cursor_flag = 0;
static int last_lmb = 0;

static mat4_t view, projection, view_projection;

// pomocne funkcije

/* GL_CLAMP_TO_EDGE (default u rafgl_texture_load_from_raster) pravi vidljiv sav na mjestu gdje se UV koordinate sfere spajaju (u = 0 / u = 1).
 Za sfericne teksture koje se "omotavaju" oko planete zelimo GL_REPEAT. */
static void set_texture_wrap_repeat(rafgl_texture_t *tex)
{
    glBindTexture(GL_TEXTURE_2D, tex->tex_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

static void init_body(celestial_body_t *b, int is_sun, int has_night,
                       float radius, float orbit_radius, float orbit_speed, float spin_speed,
                       int parent_index, rafgl_raster_t albedo_raster, rafgl_raster_t *night_raster_opt)
{
    rafgl_meshPUN_init(&b->mesh);
    sphere_gen_load(&b->mesh, 1.0f, 32, 24);

    rafgl_texture_init(&b->albedo_tex);
    rafgl_texture_load_from_raster(&b->albedo_tex, &albedo_raster);
    rafgl_raster_cleanup(&albedo_raster);
    set_texture_wrap_repeat(&b->albedo_tex);

    b->has_night_tex = has_night;
    if(has_night && night_raster_opt != NULL)
    {
        rafgl_texture_init(&b->night_tex);
        rafgl_texture_load_from_raster(&b->night_tex, night_raster_opt);
        rafgl_raster_cleanup(night_raster_opt);
        set_texture_wrap_repeat(&b->night_tex);
    }

    b->is_sun = is_sun;
    b->radius = radius;
    b->orbit_radius = orbit_radius;
    b->orbit_speed = orbit_speed;
    b->spin_speed = spin_speed;
    b->orbit_angle = randf() * 2.0f * M_PIf; /* nasumican pocetni polozaj na orbiti */
    b->spin_angle = 0.0f;
    b->parent_index = parent_index;
    b->position = RAFGL_VEC3_ZERO;
}

// INIT

void main_state_init(GLFWwindow *window, void *args, int width, int height)
{
    glClearColor(0.01f, 0.01f, 0.03f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    planet_shader = rafgl_program_create_from_name("planet_shader");
    sun_shader    = rafgl_program_create_from_name("sun_shader");

    p_uni_M                 = glGetUniformLocation(planet_shader, "uni_M");
    p_uni_VP                = glGetUniformLocation(planet_shader, "uni_VP");
    p_uni_albedo_tex        = glGetUniformLocation(planet_shader, "uni_albedo_tex");
    p_uni_night_tex         = glGetUniformLocation(planet_shader, "uni_night_tex");
    p_uni_has_night_tex     = glGetUniformLocation(planet_shader, "uni_has_night_tex");
    p_uni_light_direction   = glGetUniformLocation(planet_shader, "uni_light_direction");
    p_uni_light_colour      = glGetUniformLocation(planet_shader, "uni_light_colour");
    p_uni_ambient           = glGetUniformLocation(planet_shader, "uni_ambient");
    p_uni_camera_position   = glGetUniformLocation(planet_shader, "uni_camera_position");
    p_uni_atmosphere_colour = glGetUniformLocation(planet_shader, "uni_atmosphere_colour");

    s_uni_M          = glGetUniformLocation(sun_shader, "uni_M");
    s_uni_VP         = glGetUniformLocation(sun_shader, "uni_VP");
    s_uni_albedo_tex = glGetUniformLocation(sun_shader, "uni_albedo_tex");
    s_uni_time       = glGetUniformLocation(sun_shader, "uni_time");

    // Sunce - root hijerarhije, parent_index = -1
    rafgl_raster_t sun_tex_raster = generate_sun_texture(8);
    init_body(&bodies[BODY_SUN], 1, 0,
              3.0f, 0.0f, 0.0f, 0.05f,
              -1, sun_tex_raster, NULL);

    // Zemlja - dijete Sunca; ima dnevnu i nocnu teksturu
    rafgl_raster_t earth_albedo_raster = generate_terrestrial_texture(8, 0.55f);
    rafgl_raster_t earth_night_raster  = generate_night_lights_texture(8);
    init_body(&bodies[BODY_EARTH], 0, 1,
              1.0f, 10.0f, 0.35f, 1.2f,
              BODY_SUN, earth_albedo_raster, &earth_night_raster);

    // mjesec - dijete zemlje
    rafgl_raster_t moon_albedo_raster = generate_terrestrial_texture(6, 0.35f);
    init_body(&bodies[BODY_MOON], 0, 0,
              0.27f, 1.8f, 1.5f, 0.4f,
              BODY_EARTH, moon_albedo_raster, NULL);

    // pokusaj "Jupitera" -  dijete Sunca, proceduralna banded tekstura
    rafgl_raster_t jupiter_albedo_raster = generate_gas_giant_texture(8, 0.6f);
    init_body(&bodies[BODY_JUPITER], 0, 0,
              2.2f, 17.0f, 0.12f, 2.0f,
              BODY_SUN, jupiter_albedo_raster, NULL);
}

// APDEJT

void main_state_update(GLFWwindow *window, float delta_time, rafgl_game_data_t *game_data, void *args)
{
    sim_time += delta_time;

    // kamera
    if(game_data->is_lmb_down)
    {
        if(reshow_cursor_flag == 0) glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);

        float ydelta = game_data->mouse_pos_y - game_data->raster_height / 2;
        float xdelta = game_data->mouse_pos_x - game_data->raster_width / 2;
        if(!last_lmb) { xdelta = 0; ydelta = 0; }

        camera_yaw += xdelta / game_data->raster_width;
        camera_pitch -= ydelta / game_data->raster_height;
        if(camera_pitch > 1.4f) camera_pitch = 1.4f;
        if(camera_pitch < -1.4f) camera_pitch = -1.4f;

        glfwSetCursorPos(window, game_data->raster_width / 2, game_data->raster_height / 2);
        reshow_cursor_flag = 1;
    }
    else if(reshow_cursor_flag)
    {
        reshow_cursor_flag = 0;
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
    last_lmb = game_data->is_lmb_down;

    vec3_t forward = v3_norm(vec3(cosf(camera_yaw) * cosf(camera_pitch),
                                   sinf(camera_pitch),
                                   sinf(camera_yaw) * cosf(camera_pitch)));
    vec3_t right = v3_norm(v3_cross(forward, camera_up));

    float move_speed = game_data->keys_down[RAFGL_KEY_LEFT_SHIFT] ? 16.0f : 6.0f;

    if(game_data->keys_down['W']) camera_position = v3_add(camera_position, v3_muls(forward, move_speed * delta_time));
    if(game_data->keys_down['S']) camera_position = v3_add(camera_position, v3_muls(forward, -move_speed * delta_time));
    if(game_data->keys_down['D']) camera_position = v3_add(camera_position, v3_muls(right, move_speed * delta_time));
    if(game_data->keys_down['A']) camera_position = v3_add(camera_position, v3_muls(right, -move_speed * delta_time));
    if(game_data->keys_down[RAFGL_KEY_SPACE]) camera_position.y += move_speed * delta_time;
    if(game_data->keys_down[RAFGL_KEY_LEFT_CONTROL]) camera_position.y -= move_speed * delta_time;

    if(game_data->keys_down[RAFGL_KEY_ESCAPE]) glfwSetWindowShouldClose(window, GLFW_TRUE);

    float aspect = (float)game_data->raster_width / game_data->raster_height;
    projection = m4_perspective(60.0f, aspect, 0.1f, 500.0f);
    view = m4_look_at(camera_position, v3_add(camera_position, forward), camera_up);
    view_projection = m4_mul(projection, view);

    /* --- azuriranje uglova orbite/spina --- */
    int i;
    for(i = 0; i < NUM_BODIES; i++)
    {
        bodies[i].orbit_angle += bodies[i].orbit_speed * delta_time;
        bodies[i].spin_angle  += bodies[i].spin_speed  * delta_time;
    }

    // Racunanje svjetskih pozicija od Sunca ka djeci tj. niz bodies[]
    for(i = 0; i < NUM_BODIES; i++)
    {
        vec3_t parent_pos = (bodies[i].parent_index < 0)
                                ? RAFGL_VEC3_ZERO
                                : bodies[bodies[i].parent_index].position;

        vec3_t offset = vec3(cosf(bodies[i].orbit_angle) * bodies[i].orbit_radius,
                              0.0f,
                              sinf(bodies[i].orbit_angle) * bodies[i].orbit_radius);

        bodies[i].position = v3_add(parent_pos, offset);
    }
}


// RENDER


static void render_body(celestial_body_t *b)
{
    mat4_t model = m4_mul(m4_translation(b->position),
                   m4_mul(m4_rotation_y(b->spin_angle),
                          m4_scaling(vec3m(b->radius, b->radius, b->radius))));

    glBindVertexArray(b->mesh.vao_id);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);

    if(b->is_sun)
    {
        glUseProgram(sun_shader);
        glUniformMatrix4fv(s_uni_M, 1, GL_FALSE, (void*)model.m);
        glUniformMatrix4fv(s_uni_VP, 1, GL_FALSE, (void*)view_projection.m);
        glUniform1f(s_uni_time, sim_time);

        glUniform1i(s_uni_albedo_tex, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, b->albedo_tex.tex_id);
    }
    else
    {
        glUseProgram(planet_shader);
        glUniformMatrix4fv(p_uni_M, 1, GL_FALSE, (void*)model.m);
        glUniformMatrix4fv(p_uni_VP, 1, GL_FALSE, (void*)view_projection.m);

        /* Svjetlo uvijek dolazi od Sunca, pravac racunamo PO OBJEKTU
        (za razliku od konstantnog uniforma sa casa), sto je nasa
         modifikacija/prosirenje standardnog lambert shadera. */
        vec3_t to_sun = v3_norm(v3_sub(bodies[BODY_SUN].position, b->position));
        glUniform3f(p_uni_light_direction, to_sun.x, to_sun.y, to_sun.z);
        glUniform3f(p_uni_light_colour, 1.0f, 0.96f, 0.88f);
        glUniform3f(p_uni_ambient, 0.03f, 0.03f, 0.05f);
        glUniform3f(p_uni_camera_position, camera_position.x, camera_position.y, camera_position.z);
        glUniform3f(p_uni_atmosphere_colour, 0.3f, 0.5f, 1.0f);

        glUniform1i(p_uni_has_night_tex, b->has_night_tex);

        glUniform1i(p_uni_albedo_tex, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, b->albedo_tex.tex_id);

        if(b->has_night_tex)
        {
            glUniform1i(p_uni_night_tex, 1);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, b->night_tex.tex_id);
        }
    }

    glDrawArrays(GL_TRIANGLES, 0, b->mesh.vertex_count);

    glDisableVertexAttribArray(2);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(0);
    glBindVertexArray(0);
}

void main_state_render(GLFWwindow *window, void *args)
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    int i;
    for(i = 0; i < NUM_BODIES; i++)
    {
        render_body(&bodies[i]);
    }

    glUseProgram(0);
}


// CLEANUP


void main_state_cleanup(GLFWwindow *window, void *args)
{
    int i;
    for(i = 0; i < NUM_BODIES; i++)
    {
        glDeleteVertexArrays(1, &bodies[i].mesh.vao_id);
        rafgl_texture_cleanup(&bodies[i].albedo_tex);
        if(bodies[i].has_night_tex) rafgl_texture_cleanup(&bodies[i].night_tex);
    }
    glDeleteProgram(planet_shader);
    glDeleteProgram(sun_shader);
}
