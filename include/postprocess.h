#ifndef POSTPROCESS_H_INCLUDED
#define POSTPROCESS_H_INCLUDED

#include <rafgl.h>

/* =========================================================================
 * Post-processing pipeline - FAZA 1: samo BLOOM.
 *
 *   scene_fbo --[threshold]--> bright_fbo --[blur H]-->[blur V]--> bloom
 *   [composite]: scene_fbo + bloom --> ekran
 *
 * (God rays faza se dodaje sledeci dan - ovo je namerno prva, testabilna
 * verzija pipeline-a, ne cela stvar odjednom.)
 * ========================================================================= */

#define PP_BLUR_DOWNSCALE 4

static rafgl_framebuffer_simple_t pp_scene_fbo;
static rafgl_framebuffer_simple_t pp_bright_fbo;
static rafgl_framebuffer_simple_t pp_blur_h_fbo, pp_blur_v_fbo;

static int pp_width = 0, pp_height = 0;

static GLuint pp_quad_vao, pp_quad_vbo;

static GLuint pp_threshold_shader, pp_blur_h_shader, pp_blur_v_shader, pp_composite_shader;

static GLint pt_uni_tex, pt_uni_thresh;
static GLint pbh_uni_tex, pbh_uni_target_width;
static GLint pbv_uni_tex, pbv_uni_target_height;
static GLint pc_uni_scene_tex, pc_uni_bloom_tex;

static GLfloat pp_quad_vertices[] =
{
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

    pp_scene_fbo  = rafgl_framebuffer_simple_create(width, height);
    pp_bright_fbo = rafgl_framebuffer_simple_create(bw, bh);
    pp_blur_h_fbo = rafgl_framebuffer_simple_create(bw, bh);
    pp_blur_v_fbo = rafgl_framebuffer_simple_create(bw, bh);

    pp_set_clamp(pp_scene_fbo.tex_id);
    pp_set_clamp(pp_bright_fbo.tex_id);
    pp_set_clamp(pp_blur_h_fbo.tex_id);
    pp_set_clamp(pp_blur_v_fbo.tex_id);

    pp_width = width;
    pp_height = height;
}

static void pp_delete_fbos(void)
{
    GLuint fbos[4] = { pp_scene_fbo.fbo_id, pp_bright_fbo.fbo_id, pp_blur_h_fbo.fbo_id, pp_blur_v_fbo.fbo_id };
    GLuint texs[4] = { pp_scene_fbo.tex_id, pp_bright_fbo.tex_id, pp_blur_h_fbo.tex_id, pp_blur_v_fbo.tex_id };
    glDeleteFramebuffers(4, fbos);
    glDeleteTextures(4, texs);
}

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
    pp_composite_shader = rafgl_program_create_from_name("pp_composite");

    pt_uni_tex    = glGetUniformLocation(pp_threshold_shader, "uni_tex");
    pt_uni_thresh = glGetUniformLocation(pp_threshold_shader, "uni_threshold");

    pbh_uni_tex          = glGetUniformLocation(pp_blur_h_shader, "uni_tex");
    pbh_uni_target_width = glGetUniformLocation(pp_blur_h_shader, "uni_target_width");

    pbv_uni_tex           = glGetUniformLocation(pp_blur_v_shader, "uni_tex");
    pbv_uni_target_height = glGetUniformLocation(pp_blur_v_shader, "uni_target_height");

    pc_uni_scene_tex = glGetUniformLocation(pp_composite_shader, "uni_scene_tex");
    pc_uni_bloom_tex = glGetUniformLocation(pp_composite_shader, "uni_bloom_tex");
}

static void pp_bind_scene_fbo(int width, int height)
{
    pp_ensure_size(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, pp_scene_fbo.fbo_id);
    glViewport(0, 0, pp_width, pp_height);
}

static void pp_process_and_present(void)
{
    int bw = pp_width / PP_BLUR_DOWNSCALE;
    int bh = pp_height / PP_BLUR_DOWNSCALE;
    if(bw < 1) bw = 1;
    if(bh < 1) bh = 1;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    /* ---- 1) Threshold ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, pp_bright_fbo.fbo_id);
    glViewport(0, 0, bw, bh);
    glUseProgram(pp_threshold_shader);
    glUniform1i(pt_uni_tex, 0);
    glUniform1f(pt_uni_thresh, 0.6f);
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

    /* ---- 3) Kompozit: scena + bloom -> ekran ---- */
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, pp_width, pp_height);
    glUseProgram(pp_composite_shader);

    glUniform1i(pc_uni_scene_tex, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pp_scene_fbo.tex_id);

    glUniform1i(pc_uni_bloom_tex, 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, pp_blur_v_fbo.tex_id);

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
    glDeleteProgram(pp_composite_shader);
}

#endif // POSTPROCESS_H_INCLUDED
