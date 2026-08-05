#include <main_state.h>
#include <glad/glad.h>
#include <math.h>
#include <stdlib.h>

#include <rafgl.h>
#include <game_constants.h>

#include "sphere_gen.h"
#include "proc_textures.h"
#include "postprocess.h"

/* =======================================================================
 *  SOLARNI SISTEM - definicija hijerarhije nebeskih tijela
 *
 *  Hijerarhija: Sunce (root)
 *               |- Zemlja  (orbitira oko Sunca, rotira oko sopstvene ose)
 *               |    |- Mjesec (orbitira oko Zemlje)
 *               |- "Jupiter" (orbitira oko Sunca)
 *
 *  VAZNO za odbranu: svako tijelo cuva samo svoju SVJETSKU POZICIJU
 *  (position), a ne punu matricu roditelja - da smo koristili punu
 *  matricu roditelja (sa njegovom rotacijom/skaliranjem), Mjesec bi
 *  "nasledio" spin i velicinu Zemlje sto bi bilo pogresno. Zbog ovoga
 *  se pozicije MORAJU racunati u topoloskom redu: prvo Sunce, pa
 *  redom djeca - vidi update funkciju.
 * ======================================================================= */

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

    float radius;
    float orbit_radius;
    float orbit_speed;
    float spin_speed;

    float orbit_angle;
    float spin_angle;

    int parent_index;
    vec3_t position;
} celestial_body_t;

static celestial_body_t bodies[NUM_BODIES];

static GLuint planet_shader, sun_shader;

static GLint p_uni_M, p_uni_VP, p_uni_albedo_tex, p_uni_night_tex, p_uni_has_night_tex;
static GLint p_uni_light_direction, p_uni_light_colour, p_uni_ambient, p_uni_camera_position, p_uni_atmosphere_colour;

static GLint s_uni_M, s_uni_VP, s_uni_albedo_tex, s_uni_time;

static float sim_time = 0.0f;

static vec3_t camera_position = { 0.0f, 6.0f, 22.0f };
static vec3_t camera_up = { 0.0f, 1.0f, 0.0f };
static float camera_yaw = -M_PIf * 0.5f;
static float camera_pitch = -0.2f;

static int reshow_cursor_flag = 0;
static int last_lmb = 0;

static mat4_t view, projection, view_projection;

static int cur_width = RASTER_WIDTH;
static int cur_height = RASTER_HEIGHT;

static void set_texture_wrap_repeat(rafgl_texture_t *tex)
{
    glBindTexture(GL_TEXTURE_2D, tex->tex_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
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
    b->orbit_angle = randf() * 2.0f * M_PIf;
    b->spin_angle = 0.0f;
    b->parent_index = parent_index;
    b->position = RAFGL_VEC3_ZERO;
}

void main_state_init(GLFWwindow *window, void *args, int width, int height)
{
    cur_width = width;
    cur_height = height;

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

    rafgl_raster_t sun_tex_raster = generate_sun_texture(8);
    init_body(&bodies[BODY_SUN], 1, 0,
              3.0f, 0.0f, 0.0f, 0.05f,
              -1, sun_tex_raster, NULL);

    rafgl_raster_t earth_albedo_raster = generate_terrestrial_texture(8, 0.55f);
    rafgl_raster_t earth_night_raster  = generate_night_lights_texture(8);
    init_body(&bodies[BODY_EARTH], 0, 1,
              1.0f, 10.0f, 0.35f, 1.2f,
              BODY_SUN, earth_albedo_raster, &earth_night_raster);

    rafgl_raster_t moon_albedo_raster = generate_terrestrial_texture(6, 0.35f);
    init_body(&bodies[BODY_MOON], 0, 0,
              0.27f, 1.8f, 1.5f, 0.4f,
              BODY_EARTH, moon_albedo_raster, NULL);

    rafgl_raster_t jupiter_albedo_raster = generate_gas_giant_texture(8, 0.6f);
    init_body(&bodies[BODY_JUPITER], 0, 0,
              2.2f, 17.0f, 0.12f, 2.0f,
              BODY_SUN, jupiter_albedo_raster, NULL);

    /* ---- Post-processing pipeline (za sada samo bloom) ---- */
    pp_init(width, height);
}

void main_state_update(GLFWwindow *window, float delta_time, rafgl_game_data_t *game_data, void *args)
{
    sim_time += delta_time;
    cur_width = game_data->raster_width;
    cur_height = game_data->raster_height;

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

    int i;
    for(i = 0; i < NUM_BODIES; i++)
    {
        bodies[i].orbit_angle += bodies[i].orbit_speed * delta_time;
        bodies[i].spin_angle  += bodies[i].spin_speed  * delta_time;
    }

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

static float smoothstep_f(float edge0, float edge1, float x)
{
    float t = (x - edge0) / (edge1 - edge0);
    if(t < 0.0f) t = 0.0f;
    if(t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

static void compute_sun_screen_pos(float *out_u, float *out_v, float *out_fade)
{
    vec3_t sun_pos = bodies[BODY_SUN].position;

    float clip_w = view_projection.m03 * sun_pos.x + view_projection.m13 * sun_pos.y
                 + view_projection.m23 * sun_pos.z + view_projection.m33;

    /* Sunce je iza kamere: nema screen-space god rays efekta. */
    if(clip_w <= 0.01f)
    {
        *out_u = 0.5f;
        *out_v = 0.5f;
        *out_fade = 0.0f;
        return;
    }

    vec3_t ndc = m4_mul_pos(view_projection, sun_pos);
    *out_u = ndc.x * 0.5f + 0.5f;
    *out_v = ndc.y * 0.5f + 0.5f;

    /*
     * Efekat se ne gasi naglo kada centar Sunca pređe ivicu ekrana.
     * edge_distance je pozitivan unutar ekrana, a negativan van njega.
     * Zato god rays postepeno nestaju tek kada je Sunce dovoljno daleko
     * van kadra. Vrijednost 0.20 odgovara približnoj veličini oreola.
     */
    float edge_distance = fminf(fminf(*out_u, 1.0f - *out_u),
                                fminf(*out_v, 1.0f - *out_v));

    float front_fade = smoothstep_f(0.01f, 0.30f, clip_w);
    float edge_fade  = smoothstep_f(-0.20f, 0.04f, edge_distance);
    *out_fade = front_fade * edge_fade;
}

void main_state_render(GLFWwindow *window, void *args)
{
    /* Cela scena se iscrtava u FBO teksturu, ne direktno na ekran */
    pp_bind_scene_fbo(cur_width, cur_height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    int i;
    for(i = 0; i < NUM_BODIES; i++)
    {
        render_body(&bodies[i]);
    }

    /* Post-processing: threshold -> bloom + god rays -> kompozit na ekran */
    float sun_u, sun_v, sun_fade;
    compute_sun_screen_pos(&sun_u, &sun_v, &sun_fade);
    pp_process_and_present(sun_u, sun_v, sun_fade);

    glUseProgram(0);
}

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

    pp_cleanup();
}
