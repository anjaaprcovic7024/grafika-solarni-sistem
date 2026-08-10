#ifndef STARFIELD_H_INCLUDED
#define STARFIELD_H_INCLUDED

#include <rafgl.h>
#include <math.h>

/* =========================================================================
 * Proceduralna pozadina zvijezda.
 *
 * Crta se kao fullscreen quad, PRVI u sceni (pre planeta), sa iskljucenim
 * depth testom - tako da uvijek zavrsi "iza" svega ostalog.
 *
 * Pravac pogleda za svaki piksel se rekonstruise iz kamere (inverzna view
 * matrica + FOV), a taj pravac se koristi kao 2D koordinata (preko sfernih
 * koordinata) za klasican grid-based "zvjezdani" pattern u fragment
 * shaderu - bez ijedne ucitane teksture ili modela, sve proceduralno.
 * Pošto zvijezde zavise samo od PRAVCA (ne i pozicije kamere), ostaju
 * "u beskonacnosti" - rotiraju se sa kamerom, ali se ne pomjeraju kad
 * se krecemo kroz scenu (kao prave zvijezde).
 * ========================================================================= */

static GLuint sf_vao, sf_vbo;
static GLuint sf_shader;
static GLint sf_uni_inv_view, sf_uni_tan_half_fov, sf_uni_aspect;

static GLfloat sf_quad_vertices[] =
{
     1.0f,  1.0f, 1.0f, 1.0f,
    -1.0f,  1.0f, 0.0f, 1.0f,
    -1.0f, -1.0f, 0.0f, 0.0f,

     1.0f,  1.0f, 1.0f, 1.0f,
    -1.0f, -1.0f, 0.0f, 0.0f,
     1.0f, -1.0f, 1.0f, 0.0f,
};

static void starfield_init(void)
{
    glGenVertexArrays(1, &sf_vao);
    glGenBuffers(1, &sf_vbo);

    glBindVertexArray(sf_vao);
    glBindBuffer(GL_ARRAY_BUFFER, sf_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(sf_quad_vertices), sf_quad_vertices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void*)(2 * sizeof(GLfloat)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    sf_shader = rafgl_program_create_from_name("starfield_shader");
    sf_uni_inv_view     = glGetUniformLocation(sf_shader, "uni_inv_view");
    sf_uni_tan_half_fov = glGetUniformLocation(sf_shader, "uni_tan_half_fov");
    sf_uni_aspect       = glGetUniformLocation(sf_shader, "uni_aspect");
}

/* fov_deg = VERTIKALNI fov u stepenima - MORA biti isti broj koji se
 * koristi u m4_perspective() pozivu, inace ce zvijezde blago "kliziti"
 * u odnosu na planete kad se kamera rotira. */
static void starfield_render(mat4_t view, float fov_deg, float aspect)
{
    /* view matrica je cista rotacija+translacija (nema skaliranje/shear),
     * pa je m4_invert_affine ovde tacna inverzija */
    mat4_t inv_view = m4_invert_affine(view);
    float tan_half_fov = tanf(fov_deg * 0.5f * (float)M_PI / 180.0f);

    glDisable(GL_DEPTH_TEST);

    glUseProgram(sf_shader);
    glUniformMatrix4fv(sf_uni_inv_view, 1, GL_FALSE, (void*)inv_view.m);
    glUniform1f(sf_uni_tan_half_fov, tan_half_fov);
    glUniform1f(sf_uni_aspect, aspect);

    glBindVertexArray(sf_vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    glEnable(GL_DEPTH_TEST);
}

static void starfield_cleanup(void)
{
    glDeleteVertexArrays(1, &sf_vao);
    glDeleteBuffers(1, &sf_vbo);
    glDeleteProgram(sf_shader);
}

#endif // STARFIELD_H_INCLUDED
