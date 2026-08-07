#ifndef ASTEROID_BELT_H_INCLUDED
#define ASTEROID_BELT_H_INCLUDED

#include <rafgl.h>
#include <math.h>

#define NUM_ASTEROIDS 400

typedef struct
{
    float orbit_radius;
    float angle;
    float angle_speed;
    float y_offset;
    float size;
} asteroid_t;

typedef struct
{
    vec3_t position;
    float size;
} asteroid_vertex_t;

static asteroid_t ab_asteroids[NUM_ASTEROIDS];
static asteroid_vertex_t ab_vertex_buffer[NUM_ASTEROIDS];

static GLuint ab_vao, ab_vbo;
static GLuint ab_shader;
static GLint ab_uni_VP;

static void asteroid_belt_init(float inner_radius, float outer_radius)
{
    int i;
    for(i = 0; i < NUM_ASTEROIDS; i++)
    {
        ab_asteroids[i].orbit_radius = inner_radius + randf() * (outer_radius - inner_radius);
        ab_asteroids[i].angle        = randf() * 2.0f * M_PIf;
        ab_asteroids[i].angle_speed  = 0.05f + randf() * 0.12f;
        ab_asteroids[i].y_offset     = (randf() - 0.5f) * 0.5f;
        ab_asteroids[i].size         = 2.0f + randf() * 4.0f;
    }

    glGenVertexArrays(1, &ab_vao);
    glGenBuffers(1, &ab_vbo);

    glBindVertexArray(ab_vao);
    glBindBuffer(GL_ARRAY_BUFFER, ab_vbo);
    glBufferData(GL_ARRAY_BUFFER, NUM_ASTEROIDS * sizeof(asteroid_vertex_t), NULL, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(asteroid_vertex_t), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(asteroid_vertex_t), (void*)(3 * sizeof(float)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    ab_shader = rafgl_program_create_from_name("asteroid_shader");
    ab_uni_VP = glGetUniformLocation(ab_shader, "uni_VP");
}

static void asteroid_belt_update(float delta_time)
{
    int i;
    for(i = 0; i < NUM_ASTEROIDS; i++)
    {
        ab_asteroids[i].angle += ab_asteroids[i].angle_speed * delta_time;

        ab_vertex_buffer[i].position = vec3(
            cosf(ab_asteroids[i].angle) * ab_asteroids[i].orbit_radius,
            ab_asteroids[i].y_offset,
            sinf(ab_asteroids[i].angle) * ab_asteroids[i].orbit_radius
        );
        ab_vertex_buffer[i].size = ab_asteroids[i].size;
    }

    glBindBuffer(GL_ARRAY_BUFFER, ab_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, NUM_ASTEROIDS * sizeof(asteroid_vertex_t), ab_vertex_buffer);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

static void asteroid_belt_render(mat4_t view_projection)
{
    glEnable(GL_PROGRAM_POINT_SIZE);

    glUseProgram(ab_shader);
    glUniformMatrix4fv(ab_uni_VP, 1, GL_FALSE, (void*)view_projection.m);

    glBindVertexArray(ab_vao);
    glDrawArrays(GL_POINTS, 0, NUM_ASTEROIDS);
    glBindVertexArray(0);

    glDisable(GL_PROGRAM_POINT_SIZE);
}

static void asteroid_belt_cleanup(void)
{
    glDeleteVertexArrays(1, &ab_vao);
    glDeleteBuffers(1, &ab_vbo);
    glDeleteProgram(ab_shader);
}

#endif // ASTEROID_BELT_H_INCLUDED
