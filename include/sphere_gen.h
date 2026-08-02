#ifndef SPHERE_GEN_H_INCLUDED
#define SPHERE_GEN_H_INCLUDED

#include <rafgl.h>
#include <math.h>
#include <stdlib.h>

/*
 * Proceduralno generise UV sferu (NIJE ucitana iz OBJ fajla - DZ2 zahtjev).
 *
 * radius = poluprecnik sfere
 * slices = broj podela po "longitude" (oko Y ose)
 * stacks = broj podela po "latitude" (od juznog do severnog pola)
 *
 * Mesh se generise u istom stilu kao rafgl_meshPUN_load_cube/load_plane
 * iz rafgl.h: svaki trougao dobija svoja 3 nezavisna vertexa (bez
 * indeksiranja), sa position + uv + normal poljima (rafgl_vertexPUN_t).
 */
static void sphere_gen_load(rafgl_meshPUN_t *m, float radius, int slices, int stacks)
{
    int num_triangles = slices * stacks * 2;
    int num_vertices = num_triangles * 3;

    rafgl_vertexPUN_t *data = malloc(num_vertices * sizeof(rafgl_vertexPUN_t));

    int vertex = 0;
    int i, j;

    for(i = 0; i < stacks; i++)
    {
        float lat0 = (float)M_PI * (-0.5f + (float)i / stacks);
        float lat1 = (float)M_PI * (-0.5f + (float)(i + 1) / stacks);

        float y0 = sinf(lat0), r0 = cosf(lat0);
        float y1 = sinf(lat1), r1 = cosf(lat1);

        for(j = 0; j < slices; j++)
        {
            float lon0 = 2.0f * (float)M_PI * (float)j / slices;
            float lon1 = 2.0f * (float)M_PI * (float)(j + 1) / slices;

            float x00 = cosf(lon0) * r0, z00 = sinf(lon0) * r0;
            float x01 = cosf(lon1) * r0, z01 = sinf(lon1) * r0;
            float x10 = cosf(lon0) * r1, z10 = sinf(lon0) * r1;
            float x11 = cosf(lon1) * r1, z11 = sinf(lon1) * r1;

            vec3_t p00 = vec3(x00, y0, z00);
            vec3_t p01 = vec3(x01, y0, z01);
            vec3_t p10 = vec3(x10, y1, z10);
            vec3_t p11 = vec3(x11, y1, z11);

            float u0 = (float)j / slices,       u1 = (float)(j + 1) / slices;
            float v0 = (float)i / stacks,       v1 = (float)(i + 1) / stacks;

            /* normala sfere u centru = normalizovana pozicija, pa je ovde
             * normala ista kao (nenormalizovana) tacka na jedinicnoj sferi */

            /* trougao 1: p00, p10, p11 */
            data[vertex].position = v3_muls(p00, radius); data[vertex].normal = p00; data[vertex].u = u0; data[vertex].v = v0; vertex++;
            data[vertex].position = v3_muls(p10, radius); data[vertex].normal = p10; data[vertex].u = u0; data[vertex].v = v1; vertex++;
            data[vertex].position = v3_muls(p11, radius); data[vertex].normal = p11; data[vertex].u = u1; data[vertex].v = v1; vertex++;

            /* trougao 2: p00, p11, p01 */
            data[vertex].position = v3_muls(p00, radius); data[vertex].normal = p00; data[vertex].u = u0; data[vertex].v = v0; vertex++;
            data[vertex].position = v3_muls(p11, radius); data[vertex].normal = p11; data[vertex].u = u1; data[vertex].v = v1; vertex++;
            data[vertex].position = v3_muls(p01, radius); data[vertex].normal = p01; data[vertex].u = u1; data[vertex].v = v0; vertex++;
        }
    }

    glGenVertexArrays(1, &m->vao_id);
    GLuint vbo;
    glGenBuffers(1, &vbo);

    glBindVertexArray(m->vao_id);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, num_vertices * sizeof(rafgl_vertexPUN_t), data, GL_STATIC_DRAW);

    free(data);

    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(rafgl_vertexPUN_t), (void*)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(rafgl_vertexPUN_t), (void*)(3 * sizeof(float)));
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(rafgl_vertexPUN_t), (void*)(5 * sizeof(float)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDeleteBuffers(1, &vbo);

    m->loaded = 1;
    sprintf(m->name, "proc_sphere_%dx%d", slices, stacks);
    m->triangle_count = num_triangles;
    m->vertex_count = num_vertices;
}

#endif // SPHERE_GEN_H_INCLUDED
