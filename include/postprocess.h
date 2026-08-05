#ifndef POSTPROCESS_H_INCLUDED
#define POSTPROCESS_H_INCLUDED

#include <rafgl.h>

/* =========================================================================
 * Fleksibilan post-processing pipeline.
 *
 * Faze (svaka faza = FBO + fullscreen-quad shader; lako se dodaje nova
 * faza ili menja redosled - to je "fleksibilnost" koju projekat trazi):
 *
 *   scene_fbo --[threshold]--> bright_fbo
 *                                  |--[blur H]-->[blur V]--> bloom (blur_v_fbo)
 *                                  |--[radijalni blur ka Suncu]--> godrays_fbo
 *
 *   [composite]: scene_fbo + blur_v_fbo (bloom) + godrays_fbo --> ekran
 *
 * Bright maska se racuna JEDNOM i ponovo koristi za DVA razlicita efekta
 * (bloom i god rays) - to je namerno, pokazuje da faze mogu da se
 * kombinuju/dele bez ponovnog pisanja koda.
 * ========================================================================= */

#define PP_BLUR_DOWNSCALE 4  /* bloom/godrays rade na 1/4 rezolucije radi brzine */

static rafgl_framebuffer_simple_t pp_scene_fbo;
static rafgl_framebuffer_simple_t pp_bright_fbo;
static rafgl_framebuffer_simple_t pp_blur_h_fbo, pp_blur_v_fbo;
static rafgl_framebuffer_simple_t pp_godrays_fbo;

static int pp_width = 0, pp_height = 0;

static GLuint pp_quad_vao, pp_quad_vbo;

static GLuint pp_threshold_shader, pp_blur_h_shader, pp_blur_v_shader, pp_godrays_shader, pp_composite_shader;

static GLint pt_uni_tex, pt_uni_thresh;
static GLint pbh_uni_tex, pbh_uni_target_width;
static GLint pbv_uni_tex, pbv_uni_target_height;
static GLint pg_uni_tex, pg_uni_light_pos, pg_uni_exposure, pg_uni_decay, pg_uni_density, pg_uni_weight, pg_uni_light_visible;
static GLint pc_uni_scene_tex, pc_uni_bloom_tex, pc_uni_godrays_tex;

static GLfloat pp_quad_vertices[] =
{
    /*  x,     y,    u,    v */
     1.0f,  1.0f, 1.0f, 1.0f,
    -1.0f,  1.0f, 0.0f, 1.0f,
    -1.0f, -1.0f, 0.0f, 0.0f,

     1.0f,  1.0f, 1.0f, 1.0f,
    -1.0f, -1.0f, 0.0f, 0.0f,
     1.0f, -1.0f, 1.0f, 0.0f,
};

static void pp_draw_quad(void)
{
    glBindVertexArray(pp_quad_vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

static void pp_set_clamp(GLuint tex)
{
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

static void pp_create_fbos(int width, int height)
{
    int bw = width / PP_BLUR_DOWNSCALE;
    int bh = height / PP_BLUR_DOWNSCALE;
    if(bw < 1) bw = 1;
    if(bh < 1) bh = 1;

    pp_scene_fbo   = rafgl_framebuffer_simple_create(width, height);
    pp_bright_fbo  = rafgl_framebuffer_simple_create(bw, bh);
    pp_blur_h_fbo  = rafgl_framebuffer_simple_create(bw, bh);
    pp_blur_v_fbo  = rafgl_framebuffer_simple_create(bw, bh);
    pp_godrays_fbo = rafgl_framebuffer_simple_create(bw, bh);

    pp_set_clamp(pp_scene_fbo.tex_id);
    pp_set_clamp(pp_bright_fbo.tex_id);
    pp_set_clamp(pp_blur_h_fbo.tex_id);
    pp_set_clamp(pp_blur_v_fbo.tex_id);
    pp_set_clamp(pp_godrays_fbo.tex_id);

    pp_width = width;
    pp_height = height;
}

static void pp_delete_fbos(void)
{
    GLuint fbos[5] = { pp_scene_fbo.fbo_id, pp_bright_fbo.fbo_id, pp_blur_h_fbo.fbo_id, pp_blur_v_fbo.fbo_id, pp_godrays_fbo.fbo_id };
    GLuint texs[5] = { pp_scene_fbo.tex_id, pp_bright_fbo.tex_id, pp_blur_h_fbo.tex_id, pp_blur_v_fbo.tex_id, pp_godrays_fbo.tex_id };
    glDeleteFramebuffers(5, fbos);
    glDeleteTextures(5, texs);
}

/* Prozor je resizable (GLFW_RESIZABLE), pa FBO-ove treba osvjezavati
 * kad korisnik promeni velicinu prozora - ovo se poziva svaki frejm i
 * samo (re)kreira FBO-ove kad se stvarno promeni velicina. */
static void pp_ensure_size(int width, int height)
{
    if(width == pp_width && height == pp_height) return;
    if(pp_width != 0) pp_delete_fbos();
    pp_create_fbos(width, height);
}

static void pp_init(int width, int height)
{
    pp_create_fbos(width, height);

    glGenVertexArrays(1, &pp_quad_vao);
    glGenBuffers(1, &pp_quad_vbo);
    glBindVertexArray(pp_quad_vao);
    glBindBuffer(GL_ARRAY_BUFFER, pp_quad_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(pp_quad_vertices), pp_quad_vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void*)(2 * sizeof(GLfloat)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    pp_threshold_shader = rafgl_program_create_from_name("pp_threshold");
    pp_blur_h_shader    = rafgl_program_create_from_name("pp_blur_h");
    pp_blur_v_shader    = rafgl_program_create_from_name("pp_blur_v");
    pp_godrays_shader   = rafgl_program_create_from_name("pp_godrays");
    pp_composite_shader = rafgl_program_create_from_name("pp_composite");

    pt_uni_tex    = glGetUniformLocation(pp_threshold_shader, "uni_tex");
    pt_uni_thresh = glGetUniformLocation(pp_threshold_shader, "uni_threshold");

    pbh_uni_tex          = glGetUniformLocation(pp_blur_h_shader, "uni_tex");
    pbh_uni_target_width = glGetUniformLocation(pp_blur_h_shader, "uni_target_width");

    pbv_uni_tex           = glGetUniformLocation(pp_blur_v_shader, "uni_tex");
    pbv_uni_target_height = glGetUniformLocation(pp_blur_v_shader, "uni_target_height");

    pg_uni_tex           = glGetUniformLocation(pp_godrays_shader, "uni_tex");
    pg_uni_light_pos     = glGetUniformLocation(pp_godrays_shader, "uni_light_pos");
    pg_uni_exposure      = glGetUniformLocation(pp_godrays_shader, "uni_exposure");
    pg_uni_decay         = glGetUniformLocation(pp_godrays_shader, "uni_decay");
    pg_uni_density       = glGetUniformLocation(pp_godrays_shader, "uni_density");
    pg_uni_weight        = glGetUniformLocation(pp_godrays_shader, "uni_weight");
    pg_uni_light_visible = glGetUniformLocation(pp_godrays_shader, "uni_light_visible");

    pc_uni_scene_tex   = glGetUniformLocation(pp_composite_shader, "uni_scene_tex");
    pc_uni_bloom_tex   = glGetUniformLocation(pp_composite_shader, "uni_bloom_tex");
    pc_uni_godrays_tex = glGetUniformLocation(pp_composite_shader, "uni_godrays_tex");
}

/* Poziva se PRE crtanja 3D scene - sve sto se iscrta nakon ovoga ide u
 * teksturu, a ne direktno na ekran. */
static void pp_bind_scene_fbo(int width, int height)
{
    pp_ensure_size(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, pp_scene_fbo.fbo_id);
    glViewport(0, 0, pp_width, pp_height);
}

/* Poziva se POSLE crtanja 3D scene. sun_uv_x/y su ekranske (0..1)
 * koordinate projektovanog Sunca; sun_visibility je faktor 0..1. Efekat se postepeno gasi kada Sunce
 * ide iza kamere ili dovoljno daleko van ekrana. */
static void pp_process_and_present(float sun_uv_x, float sun_uv_y, float sun_visibility)
{
    int bw = pp_width / PP_BLUR_DOWNSCALE;
    int bh = pp_height / PP_BLUR_DOWNSCALE;
    if(bw < 1) bw = 1;
    if(bh < 1) bh = 1;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    /* ---- 1) Threshold: izvuci samo svetle piksele iz scene_fbo ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, pp_bright_fbo.fbo_id);
    glViewport(0, 0, bw, bh);
    glUseProgram(pp_threshold_shader);
    glUniform1i(pt_uni_tex, 0);
    /* 0.6 je uključivalo i osvijetljeni Jupiter u bright masku. */
    glUniform1f(pt_uni_thresh, 0.85f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pp_scene_fbo.tex_id);
    pp_draw_quad();

    /* ---- 2) Bloom: horizontalni pa vertikalni gauss blur ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, pp_blur_h_fbo.fbo_id);
    glViewport(0, 0, bw, bh);
    glUseProgram(pp_blur_h_shader);
    glUniform1i(pbh_uni_tex, 0);
    glUniform1f(pbh_uni_target_width, (float)bw);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pp_bright_fbo.tex_id);
    pp_draw_quad();

    glBindFramebuffer(GL_FRAMEBUFFER, pp_blur_v_fbo.fbo_id);
    glViewport(0, 0, bw, bh);
    glUseProgram(pp_blur_v_shader);
    glUniform1i(pbv_uni_tex, 0);
    glUniform1f(pbv_uni_target_height, (float)bh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pp_blur_h_fbo.tex_id);
    pp_draw_quad();

    /* ---- 3) God rays: radijalni blur bright teksture ka poziciji Sunca ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, pp_godrays_fbo.fbo_id);
    glViewport(0, 0, bw, bh);
    glUseProgram(pp_godrays_shader);
    glUniform1i(pg_uni_tex, 0);
    glUniform2f(pg_uni_light_pos, sun_uv_x, sun_uv_y);
    glUniform1f(pg_uni_exposure, 0.30f);
    glUniform1f(pg_uni_decay, 0.96f);
    glUniform1f(pg_uni_density, 0.90f);
    glUniform1f(pg_uni_weight, 0.45f);
    glUniform1f(pg_uni_light_visible, sun_visibility);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pp_bright_fbo.tex_id);
    pp_draw_quad();

    /* ---- 4) Kompozit: scena + bloom + god rays -> ekran ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, pp_width, pp_height);
    glUseProgram(pp_composite_shader);

    glUniform1i(pc_uni_scene_tex, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pp_scene_fbo.tex_id);

    glUniform1i(pc_uni_bloom_tex, 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, pp_blur_v_fbo.tex_id);

    glUniform1i(pc_uni_godrays_tex, 2);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, pp_godrays_fbo.tex_id);

    pp_draw_quad();

    glUseProgram(0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

static void pp_cleanup(void)
{
    pp_delete_fbos();
    glDeleteVertexArrays(1, &pp_quad_vao);
    glDeleteBuffers(1, &pp_quad_vbo);
    glDeleteProgram(pp_threshold_shader);
    glDeleteProgram(pp_blur_h_shader);
    glDeleteProgram(pp_blur_v_shader);
    glDeleteProgram(pp_godrays_shader);
    glDeleteProgram(pp_composite_shader);
}

#endif // POSTPROCESS_H_INCLUDED