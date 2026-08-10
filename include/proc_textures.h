#ifndef PROC_TEXTURES_H_INCLUDED
#define PROC_TEXTURES_H_INCLUDED

#include <rafgl.h>
#include <math.h>
#include <stdlib.h>

static float pt_cosine_interpolationf(float a, float b, float s)
{
    float f = (1.0f - cosf(s * (float)M_PI)) * 0.5f;
    return a + (b - a) * f;
}

static void pt_cosine_float_map_rescale(float *dst, int dst_width, int dst_height, float *src, int src_width, int src_height)
{
    int x, y;
    float xn, yn, fxs, fys;
    int ixs0, iys0, ixs1, iys1;
    float upper_middle, lower_middle, sample_left, sample_right, result;

    for(y = 0; y < dst_height; y++)
    {
        yn = 1.0f * y / dst_height;
        fys = yn * src_height;
        iys0 = (int)fys;
        iys1 = iys0 + 1;
        fys -= iys0;
        /* Vertikalno se NE omotava (ostaje clamp) - sjeverni i juzni pol
         nisu susjedni u stvarnosti, pa bi wrap ovde napravio pogresan
         "lazan" prelaz preko cijele sfere umjesto samo na jednom mjestu. */
        if(iys1 >= src_height) iys1 = src_height - 1;

        for(x = 0; x < dst_width; x++)
        {
            xn = 1.0f * x / dst_width;
            fxs = xn * src_width;
            ixs0 = (int)fxs;
            ixs1 = ixs0 + 1;
            /* WRAP tekstura ide oko sfere po longitude-u,
             pa desna i lijeva ivica MORAJU predstavljati isto mjesto.
             Vracamo se na kolonu 0 umjesto da ponavljamo poslednju
             kolonu - time se sum glatko "spaja" sam sa sobom. */
            if(ixs1 >= src_width) ixs1 = 0;
            fxs -= ixs0;

            sample_left  = src[iys0 * src_width + ixs0];
            sample_right = src[iys0 * src_width + ixs1];
            upper_middle = pt_cosine_interpolationf(sample_left, sample_right, fxs);

            sample_left  = src[iys1 * src_width + ixs0];
            sample_right = src[iys1 * src_width + ixs1];
            lower_middle = pt_cosine_interpolationf(sample_left, sample_right, fxs);

            result = pt_cosine_interpolationf(upper_middle, lower_middle, fys);
            dst[y * dst_width + x] = result;
        }
    }
}

static void pt_float_map_multiply_and_add(float *dst, float *src, int w, int h, float multiplier)
{
    int x, y;
    for(y = 0; y < h; y++)
        for(x = 0; x < w; x++)
            dst[y * w + x] += src[y * w + x] * multiplier;
}

// octaves -> tekstura je (2^octaves) x (2^octaves) piksela 
static rafgl_raster_t generate_perlin_noise(int octaves, float persistance)
{
    int octave_size = 2;
    float multiplier = 1.0f;

    rafgl_raster_t r;
    int width = (int)pow(2, octaves);
    int height = width;

    int octave, x, y;
    float *tmp_map = malloc(height * width * sizeof(float));
    float *final_map = calloc(height * width, sizeof(float));
    float *octave_map;
    rafgl_pixel_rgb_t pix;
    rafgl_raster_init(&r, width, height);

    for(octave = 0; octave < octaves; octave++)
    {
        octave_map = malloc(octave_size * octave_size * sizeof(float));
        for(y = 0; y < octave_size; y++)
            for(x = 0; x < octave_size; x++)
                octave_map[y * octave_size + x] = randf() * 2.0f - 1.0f;

        pt_cosine_float_map_rescale(tmp_map, width, height, octave_map, octave_size, octave_size);
        pt_float_map_multiply_and_add(final_map, tmp_map, width, height, multiplier);

        octave_size *= 2;
        multiplier *= persistance;
        free(octave_map);
    }

    float sample;
    for(y = 0; y < height; y++)
    {
        for(x = 0; x < width; x++)
        {
            sample = final_map[y * width + x];
            sample = (sample + 1.0f) / 2.0f;
            if(sample < 0.0f) sample = 0.0f;
            if(sample > 1.0f) sample = 1.0f;
            pix.r = (uint8_t)(sample * 255);
            pix.g = pix.r;
            pix.b = pix.r;
            pix.a = 255;
            pixel_at_m(r, x, y) = pix;
        }
    }

    free(final_map);
    free(tmp_map);
    return r;
}

/* Mapiranje visinske (perlin) mape u konkretne "planetarne" teksture.
 Ovo je nas proceduralni ALBEDO/emisivni generator - DZ2 zahtjev
 "koriscenje drugih tekstura pored albedo" se odnosi na night-lights
 teksturu ispod (emisivna, koristi se drugacije od albedo boje). */

/* zemljolika planeta: okean/nizije/planine na osnovu visine */
static rafgl_raster_t generate_terrestrial_texture(int octaves, float persistance)
{
    rafgl_raster_t height = generate_perlin_noise(octaves, persistance);
    rafgl_raster_t albedo;
    rafgl_raster_init(&albedo, height.width, height.height);

    int x, y;
    for(y = 0; y < height.height; y++)
    {
        for(x = 0; x < height.width; x++)
        {
            int h = pixel_at_m(height, x, y).r; /* 0..255 */
            rafgl_pixel_rgb_t out;
            out.a = 255;

            if(h < 110) // okean - tamnije za dublje 
            {
                out.r = 8;
                out.g = 40 + h / 4;
                out.b = 90 + h / 3;
            }
            else if(h < 165) // kopno - zelena/braon nizija 
            {
                out.r = 40 + h / 6;
                out.g = 90 + h / 4;
                out.b = 40;
            }
            else // planine - sve svjetlije ka snijegu na vrhu
            {
                int snow = (h - 165) * 3;
                if(snow > 255) snow = 255;
                out.r = (uint8_t)(90 + snow / 2);
                out.g = (uint8_t)(75 + snow / 2);
                out.b = (uint8_t)(65 + snow / 2);
            }
            pixel_at_m(albedo, x, y) = out;
        }
    }

    rafgl_raster_cleanup(&height);
    return albedo;
}

// povrsina Mjeseca - sivo-braon regolit 
static rafgl_raster_t generate_moon_texture(int octaves, float persistance)
{
    rafgl_raster_t height = generate_perlin_noise(octaves, persistance);
    rafgl_raster_t albedo;
    rafgl_raster_init(&albedo, height.width, height.height);

    int x, y;
    for(y = 0; y < height.height; y++)
    {
        for(x = 0; x < height.width; x++)
        {
            int h = pixel_at_m(height, x, y).r; /* 0..255 */
            rafgl_pixel_rgb_t out;
            out.a = 255;

            int gray;
            if(h < 120) /* tamna "mora" - bazaltne ravnice */
            {
                gray = 55 + h / 4;
            }
            else /* svjetlije visoravni i krateri */
            {
                gray = 110 + (h - 120) / 3;
            }
            if(gray > 220) gray = 220;

            out.r = (uint8_t)gray;
            out.g = (uint8_t)(gray * 0.97f);
            out.b = (uint8_t)(gray * 0.90f); /* blaga topla nijansa, ne cisto siva */

            pixel_at_m(albedo, x, y) = out;
        }
    }

    rafgl_raster_cleanup(&height);
    return albedo;
}

/* rijetke svijetle tacke ("gradovi") na crnoj podlozi, koristi se u
 shaderu SAMO na tamnoj strani planete, dakle nije albedo tekstura
 vec emisivna (drugaciji tip upotrebe teksture nego boja povrsine) */
static rafgl_raster_t generate_night_lights_texture(int octaves)
{
    rafgl_raster_t noise = generate_perlin_noise(octaves, 0.65f);
    rafgl_raster_t lights;
    rafgl_raster_init(&lights, noise.width, noise.height);

    int x, y;
    for(y = 0; y < noise.height; y++)
    {
        for(x = 0; x < noise.width; x++)
        {
            int v = pixel_at_m(noise, x, y).r;
            rafgl_pixel_rgb_t out = {0};
            out.a = 255;

            if(v > 200) /* samo najsvjetlije "vrhove" suma pretvaramo u gradove */
            {
                int brightness = (v - 200) * 4;
                if(brightness > 255) brightness = 255;
                out.r = (uint8_t)brightness;
                out.g = (uint8_t)(brightness * 0.85f);
                out.b = (uint8_t)(brightness * 0.5f);
            }
            pixel_at_m(lights, x, y) = out;
        }
    }

    rafgl_raster_cleanup(&noise);
    return lights;
}

// gasoviti div (Jupiter-like) trake po Y koordinati + perlin poremecaj 
static rafgl_raster_t generate_gas_giant_texture(int octaves, float persistance)
{
    rafgl_raster_t noise = generate_perlin_noise(octaves, persistance);
    rafgl_raster_t albedo;
    rafgl_raster_init(&albedo, noise.width, noise.height);

    int x, y;
    for(y = 0; y < noise.height; y++)
    {
        float band = sinf((float)y / noise.height * (float)M_PI * 10.0f);
        for(x = 0; x < noise.width; x++)
        {
            float n = pixel_at_m(noise, x, y).r / 255.0f;
            float mixed = band * 0.5f + 0.5f;
            mixed = mixed * 0.7f + n * 0.3f;

            rafgl_pixel_rgb_t out;
            out.r = (uint8_t)(180 + mixed * 60);
            out.g = (uint8_t)(130 + mixed * 70);
            out.b = (uint8_t)(90 + mixed * 60);
            out.a = 255;
            pixel_at_m(albedo, x, y) = out;
        }
    }

    rafgl_raster_cleanup(&noise);
    return albedo;
}

// povrsina Sunca - topli tonovi na osnovu perlin suma 
static rafgl_raster_t generate_sun_texture(int octaves)
{
    rafgl_raster_t noise = generate_perlin_noise(octaves, 0.6f);
    rafgl_raster_t albedo;
    rafgl_raster_init(&albedo, noise.width, noise.height);

    int x, y;
    for(y = 0; y < noise.height; y++)
    {
        for(x = 0; x < noise.width; x++)
        {
            int n = pixel_at_m(noise, x, y).r;
            rafgl_pixel_rgb_t out;
            out.r = 255;
            out.g = (uint8_t)(140 + n / 3);
            out.b = (uint8_t)(20 + n / 6);
            out.a = 255;
            pixel_at_m(albedo, x, y) = out;
        }
    }

    rafgl_raster_cleanup(&noise);
    return albedo;
}

#endif // PROC_TEXTURES_H_INCLUDED
