/* =====================================================================
   STREET DELIVERY - prototype PSP (PPSSPP)
   Josard, jeune livreur, doit apporter un sac de Paul a Vincent.
   Ville 3D, voitures, carjacking, dialogues, visages reels textures.
   ===================================================================== */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "assets_gen.h"

#define TEX_JOSARD 0
#define TEX_PAUL 1
#define TEX_VINCENT 2
#define TEX_FONT 3

PSP_MODULE_INFO("Street Delivery", 0, 1, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

#define SCR_W 480
#define SCR_H 272
#define BUF_W 512
#define PI 3.14159265f
#define MAX_CITY_VERTS 30000
#define MAX_COLLIDERS 512
#define MAX_CARS 6
#define MAX_RAGS 3
#define MAX_LINES 16

#define RGBA(r,g,b,a) (((unsigned int)(a) << 24) | ((unsigned int)(b) << 16) | ((unsigned int)(g) << 8) | (unsigned int)(r))
#define RGB(r,g,b) RGBA(r,g,b,255)

#define YELLOW RGB(245,197,24)
#define WHITE RGBA(255,255,255,255)
#define BLACK RGBA(0,0,0,255)

typedef struct { unsigned int color; float x, y, z; } VertexC;
typedef struct { float u, v; unsigned int color; float x, y, z; } VertexTC;
typedef struct { float minx, maxx, minz, maxz; } Collider;

static unsigned int gu_list[65536] __attribute__((aligned(64)));
static float unit_cube[36 * 3];
static VertexC city_verts[MAX_CITY_VERTS];
static int city_count = 0;
static Collider colliders[MAX_COLLIDERS];
static int collider_count = 0;

/* ---------------- Couleurs ---------------- */
static unsigned int shade(unsigned int c, float f) {
    int a = (int)((c >> 24) & 255);
    int r = (int)((c >> 0) & 255);
    int g = (int)((c >> 8) & 255);
    int b = (int)((c >> 16) & 255);
    r = (int)(r * f); g = (int)(g * f); b = (int)(b * f);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return RGBA(r, g, b, a);
}

/* ---------------- Ville statique ---------------- */
static void add_vert(float x, float y, float z, unsigned int color) {
    if (city_count >= MAX_CITY_VERTS) return;
    city_verts[city_count].color = color;
    city_verts[city_count].x = x;
    city_verts[city_count].y = y;
    city_verts[city_count].z = z;
    city_count++;
}

static void add_quad3(float ax, float ay, float az, float bx, float by, float bz,
                      float cx, float cy, float cz, float dx, float dy, float dz,
                      unsigned int color) {
    add_vert(ax, ay, az, color); add_vert(bx, by, bz, color); add_vert(cx, cy, cz, color);
    add_vert(ax, ay, az, color); add_vert(cx, cy, cz, color); add_vert(dx, dy, dz, color);
}

static void add_flat_rect(float cx, float cz, float w, float d, float y, unsigned int color) {
    float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f;
    float z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
    add_quad3(x0, y, z0, x0, y, z1, x1, y, z1, x1, y, z0, color);
}

static void add_building(float cx, float cz, float w, float d, float h, unsigned int base) {
    float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f;
    float z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
    float y0 = 0.18f, y1 = 0.18f + h;

    /* facade nord / sud / ouest / est / toit */
    add_quad3(x0, y0, z0, x1, y0, z0, x1, y1, z0, x0, y1, z0, shade(base, 0.74f));
    add_quad3(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1, shade(base, 0.90f));
    add_quad3(x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0, shade(base, 0.64f));
    add_quad3(x1, y0, z0, x1, y0, z1, x1, y1, z1, x1, y1, z0, shade(base, 0.84f));
    add_quad3(x0, y1, z0, x0, y1, z1, x1, y1, z1, x1, y1, z0, shade(base, 1.05f));

    /* bandes de fenetres */
    float bands[2] = { 0.30f, 0.62f };
    int b;
    for (b = 0; b < 2; b++) {
        float by = 0.18f + h * bands[b];
        unsigned int wc = shade(base, 0.42f);
        add_quad3(x0, by, z0 - 0.03f, x1, by, z0 - 0.03f, x1, by + 0.75f, z0 - 0.03f, x0, by + 0.75f, z0 - 0.03f, wc);
        add_quad3(x0, by, z1 + 0.03f, x1, by, z1 + 0.03f, x1, by + 0.75f, z1 + 0.03f, x0, by + 0.75f, z1 + 0.03f, wc);
        add_quad3(x0 - 0.03f, by, z0, x0 - 0.03f, by, z1, x0 - 0.03f, by + 0.75f, z1, x0 - 0.03f, by + 0.75f, z0, wc);
        add_quad3(x1 + 0.03f, by, z0, x1 + 0.03f, by, z1, x1 + 0.03f, by + 0.75f, z1, x1 + 0.03f, by + 0.75f, z0, wc);
    }

    /* toit technique */
    add_quad3(cx - w * 0.18f, y1, cz - d * 0.18f, cx + w * 0.18f, y1, cz - d * 0.18f,
              cx + w * 0.18f, y1, cz + d * 0.18f, cx - w * 0.18f, y1, cz + d * 0.18f, shade(base, 0.55f));

    colliders[collider_count].minx = x0;
    colliders[collider_count].maxx = x1;
    colliders[collider_count].minz = z0;
    colliders[collider_count].maxz = z1;
    collider_count++;
}

static void add_tree(float x, float z, float s) {
    add_quad3(x - 0.18f * s, 0.18f, z - 0.18f * s, x + 0.18f * s, 0.18f, z - 0.18f * s,
              x + 0.18f * s, 0.18f + 2.2f * s, z - 0.18f * s, x - 0.18f * s, 0.18f + 2.2f * s, z - 0.18f * s, RGB(90, 68, 45));
    add_quad3(x - 0.18f * s, 0.18f, z + 0.18f * s, x + 0.18f * s, 0.18f, z + 0.18f * s,
              x + 0.18f * s, 0.18f + 2.2f * s, z + 0.18f * s, x - 0.18f * s, 0.18f + 2.2f * s, z + 0.18f * s, RGB(80, 60, 40));
    add_quad3(x - 1.3f * s, 2.0f * s, z - 1.3f * s, x - 1.3f * s, 2.0f * s, z + 1.3f * s,
              x + 1.3f * s, 2.0f * s, z + 1.3f * s, x + 1.3f * s, 2.0f * s, z - 1.3f * s, RGB(58, 92, 48));
    add_quad3(x - 1.15f * s, 2.0f * s, z - 1.15f * s, x - 1.15f * s, 2.0f * s, z + 1.15f * s,
              x + 1.15f * s, 3.9f * s, z + 1.15f * s, x + 1.15f * s, 3.9f * s, z - 1.15f * s, RGB(70, 108, 58));
    colliders[collider_count].minx = x - 0.35f; colliders[collider_count].maxx = x + 0.35f;
    colliders[collider_count].minz = z - 0.35f; colliders[collider_count].maxz = z + 0.35f;
    collider_count++;
}

static void build_city(void) {
    int i, j, k;
    const float roads[5] = { -160.0f, -80.0f, 0.0f, 80.0f, 160.0f };
    const float blocks[4] = { -120.0f, -40.0f, 40.0f, 120.0f };
    const unsigned int palette[6] = {
        RGB(141, 134, 122), RGB(116, 111, 103), RGB(160, 150, 134),
        RGB(96, 101, 108), RGB(132, 115, 100), RGB(108, 106, 96)
    };

    city_count = 0;
    collider_count = 0;

    /* sol */
    add_flat_rect(0, 0, 440, 440, 0.0f, RGB(66, 72, 64));

    /* routes + lignes */
    for (i = 0; i < 5; i++) {
        float r = roads[i];
        add_flat_rect(r, 0, 10, 440, 0.02f, RGB(56, 58, 64));
        add_flat_rect(0, r, 440, 10, 0.021f, RGB(56, 58, 64));
        add_flat_rect(r, 0, 0.28f, 440, 0.04f, RGB(188, 156, 58));
        add_flat_rect(0, r, 440, 0.28f, 0.041f, RGB(188, 156, 58));
    }

    /* trottoirs */
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            float bx = blocks[i], bz = blocks[j];
            add_quad3(bx - 35, 0.18f, bz - 35, bx - 35, 0.18f, bz + 35,
                      bx + 35, 0.18f, bz + 35, bx + 35, 0.18f, bz - 35, RGB(147, 144, 132));
            add_quad3(bx - 35, 0.0f, bz - 35, bx + 35, 0.0f, bz - 35, bx + 35, 0.18f, bz - 35, bx - 35, 0.18f, bz - 35, RGB(112, 110, 102));
            add_quad3(bx - 35, 0.0f, bz + 35, bx + 35, 0.0f, bz + 35, bx + 35, 0.18f, bz + 35, bx - 35, 0.18f, bz + 35, RGB(120, 118, 108));
            add_quad3(bx - 35, 0.0f, bz - 35, bx - 35, 0.0f, bz + 35, bx - 35, 0.18f, bz + 35, bx - 35, 0.18f, bz - 35, RGB(104, 102, 94));
            add_quad3(bx + 35, 0.0f, bz - 35, bx + 35, 0.0f, bz + 35, bx + 35, 0.18f, bz + 35, bx + 35, 0.18f, bz - 35, RGB(118, 116, 106));
        }
    }

    /* immeubles */
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            float bx = blocks[i], bz = blocks[j];
            if (bx == 40.0f && bz == 40.0f) continue;      /* place */
            if (bx == -120.0f && bz == -120.0f) continue;  /* garage */
            for (k = 0; k < 3; k++) {
                float ox = (k == 0) ? -14.0f : 14.0f;
                float oz = (k == 1) ? 14.0f : -14.0f;
                float w = 19.0f + (float)((i * 3 + j * 5 + k * 7) % 6);
                float d = 19.0f + (float)((i * 5 + j * 3 + k * 11) % 6);
                float h = 9.0f + (float)((i * 7 + j * 11 + k * 13) % 5) * 7.0f;
                add_building(bx + ox, bz + oz, w, d, h, palette[(i + j + k) % 6]);
            }
        }
    }

    /* place centrale : fontaine + arbres */
    add_quad3(35, 0.18f, 35, 35, 0.18f, 45, 45, 0.18f, 45, 45, 0.18f, 35, RGB(150, 148, 138));
    add_quad3(36.8f, 0.2f, 36.8f, 36.8f, 0.2f, 43.2f, 43.2f, 1.0f, 43.2f, 43.2f, 1.0f, 36.8f, RGB(126, 124, 116));
    add_quad3(37.6f, 1.02f, 37.6f, 37.6f, 1.02f, 42.4f, 42.4f, 1.02f, 42.4f, 42.4f, 1.02f, 37.6f, RGB(62, 112, 132));
    add_tree(20, 20, 1.0f);
    add_tree(60, 20, 1.1f);
    add_tree(20, 60, 1.05f);
    add_tree(60, 60, 0.95f);
    colliders[collider_count].minx = 35; colliders[collider_count].maxx = 45;
    colliders[collider_count].minz = 35; colliders[collider_count].maxz = 45;
    collider_count++;

    /* garage de Vincent */
    add_building(-132, -132, 26, 20, 14, RGB(154, 147, 135));
    add_quad3(-118.9f, 0.18f, -138, -118.9f, 0.18f, -126, -118.9f, 8.0f, -126, -118.9f, 8.0f, -138, RGB(40, 44, 50)); /* porte */
    add_quad3(-118.7f, 8.6f, -139, -118.7f, 8.6f, -125, -118.7f, 10.4f, -125, -118.7f, 10.4f, -139, RGB(220, 180, 40)); /* enseigne */
    add_tree(-105, -92, 0.9f);
    /* caisses */
    add_quad3(-110, 0.18f, -121, -110, 0.18f, -118, -110, 1.8f, -118, -110, 1.8f, -121, RGB(124, 92, 55));
    add_quad3(-101, 0.18f, -116, -101, 0.18f, -113, -101, 1.8f, -113, -101, 1.8f, -116, RGB(110, 82, 50));

    /* arbres le long des trottoirs */
    add_tree(14, -14, 0.9f);
    add_tree(66, 34, 0.85f);
    add_tree(-26, 66, 0.9f);
    add_tree(106, 26, 0.95f);
}

/* ---------------- Collisions ---------------- */
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

static int resolve_circle(float *x, float *z, float r) {
    int i, hit = 0;
    for (i = 0; i < collider_count; i++) {
        Collider *c = &colliders[i];
        if (*x < c->minx - r || *x > c->maxx + r || *z < c->minz - r || *z > c->maxz + r) continue;
        float cx = clampf(*x, c->minx, c->maxx);
        float cz = clampf(*z, c->minz, c->maxz);
        float dx = *x - cx, dz = *z - cz;
        float d2 = dx * dx + dz * dz;
        if (d2 > r * r || d2 < 0.000001f) continue;
        float d = sqrtf(d2);
        *x = cx + (dx / d) * r;
        *z = cz + (dz / d) * r;
        hit = 1;
    }
    return hit;
}

static float ground_y(float x, float z) {
    float cx = floorf((x + 120.0f) / 80.0f) * 80.0f - 120.0f;
    float cz = floorf((z + 120.0f) / 80.0f) * 80.0f - 120.0f;
    if (fabsf(x - cx) <= 35.0f && fabsf(z - cz) <= 35.0f) return 0.18f;
    return 0.0f;
}

static float angle_diff(float a, float b) {
    float d = b - a;
    while (d > PI) d -= 2.0f * PI;
    while (d < -PI) d += 2.0f * PI;
    return d;
}

/* ---------------- Cube unitaire ---------------- */
static void build_cube(void) {
    const float p[8][3] = {
        {-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f},
        {-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}
    };
    const int f[6][4] = {
        {0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {3, 2, 6, 7}, {0, 3, 7, 4}, {1, 2, 6, 5}
    };
    int i, j, idx = 0;
    for (i = 0; i < 6; i++) {
        int a = f[i][0], b = f[i][1], c = f[i][2], d = f[i][3];
        int order[6] = { a, b, c, a, c, d };
        for (j = 0; j < 6; j++) {
            unit_cube[idx++] = p[order[j]][0];
            unit_cube[idx++] = p[order[j]][1];
            unit_cube[idx++] = p[order[j]][2];
        }
    }
}

/* ---------------- Textures ---------------- */
static void bind_texture(int id) {
    int w = 128, h = 128;
    const void *data = tex_josard;
    if (id == TEX_FONT) { w = FONT_TEX_W; h = FONT_TEX_H; data = tex_font; }
    else if (id == TEX_PAUL) { data = tex_paul; }
    else if (id == TEX_VINCENT) { data = tex_vincent; }
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, w, h, w, data);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
}

/* ---------------- Primitives 3D ---------------- */
static void gum_translate(float x, float y, float z) {
    ScePspFVector3 v; v.x = x; v.y = y; v.z = z;
    sceGumTranslate(&v);
}
static void gum_scale(float x, float y, float z) {
    ScePspFVector3 v; v.x = x; v.y = y; v.z = z;
    sceGumScale(&v);
}

static void draw_box(float x, float y, float z, float w, float h, float d, unsigned int color) {
    sceGuDisable(GU_TEXTURE_2D);
    sceGuColor(color);
    sceGumPushMatrix();
    gum_translate(x, y, z);
    gum_scale(w, h, d);
    sceGumDrawArray(GU_TRIANGLES, GU_VERTEX_32BITF | GU_TRANSFORM_3D, 36, NULL, unit_cube);
    sceGumPopMatrix();
}

static void draw_quad3(float ax, float ay, float az, float bx, float by, float bz,
                       float cx, float cy, float cz, float dx, float dy, float dz,
                       unsigned int color) {
    static VertexC q[4] __attribute__((aligned(16)));
    sceGuDisable(GU_TEXTURE_2D);
    q[0].color = color; q[0].x = ax; q[0].y = ay; q[0].z = az;
    q[1].color = color; q[1].x = bx; q[1].y = by; q[1].z = bz;
    q[2].color = color; q[2].x = cx; q[2].y = cy; q[2].z = cz;
    q[3].color = color; q[3].x = dx; q[3].y = dy; q[3].z = dz;
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 4, NULL, q);
}

static void draw_face(float x, float y, float z, float w, float h, int tex) {
    static VertexTC q[4] __attribute__((aligned(16)));
    bind_texture(tex);
    q[0].u = 0.0f; q[0].v = 0.0f; q[0].color = WHITE; q[0].x = x - w * 0.5f; q[0].y = y + h * 0.5f; q[0].z = z;
    q[1].u = 1.0f; q[1].v = 0.0f; q[1].color = WHITE; q[1].x = x + w * 0.5f; q[1].y = y + h * 0.5f; q[1].z = z;
    q[2].u = 1.0f; q[2].v = 1.0f; q[2].color = WHITE; q[2].x = x + w * 0.5f; q[2].y = y - h * 0.5f; q[2].z = z;
    q[3].u = 0.0f; q[3].v = 1.0f; q[3].color = WHITE; q[3].x = x - w * 0.5f; q[3].y = y - h * 0.5f; q[3].z = z;
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 4, NULL, q);
    sceGuDisable(GU_TEXTURE_2D);
}

/* ---------------- Personnages ---------------- */
static float global_time = 0.0f;

static void draw_humanoid(int faceTex, unsigned int skin, unsigned int jacket,
                          unsigned int pants, unsigned int shoes, float phase, float walk) {
    float swing = sinf(phase) * 0.62f * walk;
    float bob = fabsf(sinf(phase)) * 0.03f * walk;
    int s;

    /* ombre */
    draw_quad3(-0.55f, 0.012f, -0.55f, 0.55f, 0.012f, -0.55f,
               0.55f, 0.012f, 0.55f, -0.55f, 0.012f, 0.55f, RGBA(0, 0, 0, 85));

    sceGumPushMatrix();
    gum_translate(0.0f, bob, 0.0f);

    /* jambes */
    for (s = -1; s <= 1; s += 2) {
        sceGumPushMatrix();
        gum_translate(s * 0.12f, 0.92f, 0.0f);
        sceGumRotateX(s * swing);
        draw_box(0.0f, -0.40f, 0.0f, 0.17f, 0.78f, 0.18f, pants);
        draw_box(0.0f, -0.82f, 0.045f, 0.19f, 0.12f, 0.30f, shoes);
        sceGumPopMatrix();
    }

    /* bassin, torse, chemise */
    draw_box(0.0f, 0.98f, 0.0f, 0.34f, 0.20f, 0.24f, pants);
    draw_box(0.0f, 1.30f, 0.0f, 0.46f, 0.62f, 0.28f, jacket);
    draw_box(0.0f, 1.31f, 0.146f, 0.12f, 0.46f, 0.015f, shade(jacket, 1.6f));
    draw_box(0.0f, 1.635f, 0.0f, 0.12f, 0.10f, 0.12f, skin);

    /* tete + visage texture */
    draw_box(0.0f, 1.76f, 0.0f, 0.27f, 0.31f, 0.27f, skin);
    draw_box(0.0f, 1.925f, -0.015f, 0.285f, 0.075f, 0.285f, RGB(24, 20, 18));
    draw_face(0.0f, 1.76f, 0.139f, 0.255f, 0.29f, faceTex);

    /* bras */
    for (s = -1; s <= 1; s += 2) {
        sceGumPushMatrix();
        gum_translate(s * 0.28f, 1.47f, 0.0f);
        sceGumRotateX(-s * swing);
        draw_box(0.0f, -0.30f, 0.0f, 0.14f, 0.62f, 0.16f, jacket);
        draw_box(0.0f, -0.63f, 0.0f, 0.12f, 0.10f, 0.12f, skin);
        sceGumPopMatrix();
    }

    sceGumPopMatrix();
}

static void draw_character(float x, float y, float z, float heading, int faceTex,
                           unsigned int skin, unsigned int jacket, unsigned int pants,
                           unsigned int shoes, float phase, float walk) {
    sceGumPushMatrix();
    gum_translate(x, y, z);
    sceGumRotateY(heading);
    draw_humanoid(faceTex, skin, jacket, pants, shoes, phase, walk);
    sceGumPopMatrix();
}

/* ---------------- Voitures ---------------- */
static void draw_car(float x, float z, float heading, unsigned int color, int brake) {
    int s;
    sceGumPushMatrix();
    gum_translate(x, 0.0f, z);
    sceGumRotateY(heading);

    draw_quad3(-1.35f, 0.055f, -2.5f, 1.35f, 0.055f, -2.5f,
               1.35f, 0.055f, 2.5f, -1.35f, 0.055f, 2.5f, RGBA(0, 0, 0, 95));

    draw_box(0.0f, 0.70f, 0.0f, 1.90f, 0.56f, 4.25f, color);
    draw_box(0.0f, 1.10f, -0.15f, 1.62f, 0.54f, 2.00f, RGBA(26, 36, 48, 255));
    draw_box(0.0f, 1.40f, -0.15f, 1.55f, 0.10f, 1.85f, shade(color, 0.90f));
    draw_box(0.0f, 0.48f, 2.14f, 1.92f, 0.22f, 0.16f, RGB(40, 42, 46));
    draw_box(0.0f, 0.48f, -2.14f, 1.92f, 0.22f, 0.16f, RGB(40, 42, 46));

    for (s = -1; s <= 1; s += 2) {
        draw_box(s * 0.96f, 0.34f, 1.38f, 0.26f, 0.64f, 0.66f, RGB(18, 18, 18));
        draw_box(s * 0.96f, 0.34f, -1.38f, 0.26f, 0.64f, 0.66f, RGB(18, 18, 18));
        draw_box(s * 0.62f, 0.82f, 2.13f, 0.40f, 0.14f, 0.06f, RGB(255, 242, 205));
        draw_box(s * 0.64f, 0.82f, -2.13f, 0.38f, 0.14f, 0.06f,
                 brake ? RGB(255, 40, 30) : RGB(140, 26, 24));
    }

    sceGumPopMatrix();
}

/* ---------------- Repère de livraison ---------------- */
static void draw_marker(float x, float z, int active) {
    int i;
    if (!active) return;
    for (i = 0; i < 12; i++) {
        float a0 = global_time * 1.15f + (float)i * (2.0f * PI / 12.0f);
        float a1 = a0 + (2.0f * PI / 24.0f);
        float r0 = 2.05f, r1 = 2.85f;
        float y = 0.32f + sinf(global_time * 2.0f) * 0.03f;
        draw_quad3(x + cosf(a0) * r0, y, z + sinf(a0) * r0,
                   x + cosf(a0) * r1, y, z + sinf(a0) * r1,
                   x + cosf(a1) * r1, y, z + sinf(a1) * r1,
                   x + cosf(a1) * r0, y, z + sinf(a1) * r0,
                   RGBA(245, 197, 24, 210));
    }
    sceGumPushMatrix();
    gum_translate(x, 2.6f + sinf(global_time * 2.4f) * 0.18f, z);
    sceGumRotateY(global_time * 1.6f);
    draw_box(0.0f, 0.0f, 0.0f, 0.55f, 0.55f, 0.55f, RGBA(245, 197, 24, 230));
    sceGumPopMatrix();
}

/* ---------------- Etat du jeu ---------------- */
enum { ST_TITLE, ST_INTRO, ST_PLAY, ST_TALK, ST_DONE };

typedef struct { int speaker; const char *text; } Line;

static const Line intro_lines[] = {
    { 1, "Josard ! Content de te voir. J'ai une course pour toi." },
    { 0, "Toujours partant, Paul. C'est quoi cette fois ?" },
    { 1, "Un sac de marchandise. Il faut le livrer a Vincent, au garage." },
    { 0, "Vincent ? C'est a l'autre bout de la ville..." },
    { 1, "Prends une caisse. Et evite de te faire remarquer." },
    { 0, "Compte sur moi. Je livre ca avant la nuit." }
};
static const int intro_count = (int)(sizeof(intro_lines) / sizeof(Line));

static const Line vincent_lines[] = {
    { 2, "Josard. Tu as mis du temps." },
    { 0, "La ville est grande, Vincent. Le sac est la, intact." },
    { 2, "Bien. Dis a Paul que le compte est bon." },
    { 0, "Sans probleme. A la prochaine." }
};
static const int vincent_count = (int)(sizeof(vincent_lines) / sizeof(Line));

typedef struct {
    float x, z, y, heading, speed, vy, phase;
    int grounded, inCar;
} PlayerState;

typedef struct {
    float x, z, heading, speed, steer;
    unsigned int color;
    int routeId, wp, drivenByPlayer, driver, stolen;
} CarState;

typedef struct {
    float x, y, z, vx, vy, vz, spin, rot, heading;
    int active, landed;
} RagdollState;

static int state = ST_TITLE;
static int line_index = 0;
static float mission_time = 0.0f;
static int carjack_count = 0;
static float toast_timer = 0.0f;
static char toast_text[96];
static const char *prompt_text = NULL;
static char objective_text[128];

static PlayerState pl;
static CarState cars[MAX_CARS];
static RagdollState rags[MAX_RAGS];

static float cam_x = 40.0f, cam_y = 10.0f, cam_z = 70.0f;
static float look_x = 40.0f, look_y = 1.0f, look_z = 40.0f;

static SceCtrlData pad;
static unsigned int prev_buttons = 0;

static void setup_callbacks(void);
static void init_gu(void);

/* ---------------- Rendu 2D / texte ---------------- */
static void begin_2d(void) {
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumOrtho(0.0f, (float)SCR_W, (float)SCR_H, 0.0f, -1.0f, 1.0f);
    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
}

static void draw_rect2d(float x, float y, float w, float h, unsigned int color) {
    static VertexC q[4] __attribute__((aligned(16)));
    sceGuDisable(GU_TEXTURE_2D);
    q[0].color = color; q[0].x = x;      q[0].y = y;      q[0].z = 0;
    q[1].color = color; q[1].x = x + w;  q[1].y = y;      q[1].z = 0;
    q[2].color = color; q[2].x = x + w;  q[2].y = y + h;  q[2].z = 0;
    q[3].color = color; q[3].x = x;      q[3].y = y + h;  q[3].z = 0;
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, NULL, q);
}

static void draw_tex2d(float x, float y, float w, float h, int tex) {
    static VertexTC q[4] __attribute__((aligned(16)));
    bind_texture(tex);
    q[0].u = 0; q[0].v = 0; q[0].color = WHITE; q[0].x = x;     q[0].y = y;     q[0].z = 0;
    q[1].u = 1; q[1].v = 0; q[1].color = WHITE; q[1].x = x + w; q[1].y = y;     q[1].z = 0;
    q[2].u = 1; q[2].v = 1; q[2].color = WHITE; q[2].x = x + w; q[2].y = y + h; q[2].z = 0;
    q[3].u = 0; q[3].v = 1; q[3].color = WHITE; q[3].x = x;     q[3].y = y + h; q[3].z = 0;
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, NULL, q);
    sceGuDisable(GU_TEXTURE_2D);
}

static float text_width(const char *s, float scale) {
    return (float)strlen(s) * 8.0f * scale;
}

static void draw_text_ex(float x, float y, float scale, unsigned int color, const char *s, int shadow) {
    static VertexTC q[4] __attribute__((aligned(16)));
    const float cw = 8.0f * scale, chh = 11.0f * scale;
    float px = x;
    unsigned char c;
    if (shadow) draw_text_ex(x + 1.0f, y + 1.0f, scale, RGBA(0, 0, 0, 190), s, 0);
    bind_texture(TEX_FONT);
    while ((c = (unsigned char)*s++) != 0) {
        if (c >= 32 && c <= 126) {
            int idx = c - 32;
            float u0 = (float)(idx % 16) * 32.0f / (float)FONT_TEX_W;
            float v0 = (float)(idx / 16) * 42.0f / (float)FONT_TEX_H;
            float u1 = u0 + 32.0f / (float)FONT_TEX_W;
            float v1 = v0 + 42.0f / (float)FONT_TEX_H;
            q[0].u = u0; q[0].v = v0; q[0].color = color; q[0].x = px;       q[0].y = y;        q[0].z = 0;
            q[1].u = u1; q[1].v = v0; q[1].color = color; q[1].x = px + cw;  q[1].y = y;        q[1].z = 0;
            q[2].u = u1; q[2].v = v1; q[2].color = color; q[2].x = px + cw;  q[2].y = y + chh;  q[2].z = 0;
            q[3].u = u0; q[3].v = v1; q[3].color = color; q[3].x = px;       q[3].y = y + chh;  q[3].z = 0;
            sceGumDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, NULL, q);
        }
        px += cw;
    }
    sceGuDisable(GU_TEXTURE_2D);
}

static void draw_text(float x, float y, unsigned int color, const char *s, int shadow) {
    draw_text_ex(x, y, 1.0f, color, s, shadow);
}

static void draw_text_center(float y, float scale, unsigned int color, const char *s, int shadow) {
    float w = text_width(s, scale);
    draw_text_ex((SCR_W - w) * 0.5f, y, scale, color, s, shadow);
}

static void draw_wrapped(float x, float y, int maxChars, unsigned int color, const char *s, int shadow) {
    char line[256];
    int li = 0;
    const char *p = s;
    while (*p) {
        const char *word = p;
        while (*p && *p != ' ') p++;
        int wl = (int)(p - word);
        if (li + wl + 1 > maxChars && li > 0) {
            line[li] = 0;
            draw_text(x, y, color, line, shadow);
            y += 14.0f;
            li = 0;
        }
        if (li > 0) line[li++] = ' ';
        while (word < p && li < 250) line[li++] = *word++;
        if (*p == ' ') p++;
    }
    if (li > 0) {
        line[li] = 0;
        draw_text(x, y, color, line, shadow);
    }
}

/* ---------------- Interface ---------------- */
static int tex_for_speaker(int speaker) {
    if (speaker == 1) return TEX_PAUL;
    if (speaker == 2) return TEX_VINCENT;
    return TEX_JOSARD;
}

static const char *name_for_speaker(int speaker) {
    if (speaker == 1) return "PAUL";
    if (speaker == 2) return "VINCENT";
    return "JOSARD";
}

static void ui_dialogue(void) {
    const Line *l;
    int speaker;
    if (state == ST_INTRO) l = &intro_lines[line_index];
    else if (state == ST_TALK) l = &vincent_lines[line_index];
    else return;
    speaker = l->speaker;

    draw_rect2d(10, 146, 460, 116, RGBA(8, 12, 18, 232));
    draw_rect2d(10, 146, 460, 3, YELLOW);
    draw_tex2d(20, 156, 96, 96, tex_for_speaker(speaker));
    draw_text(128, 158, YELLOW, name_for_speaker(speaker), 1);
    draw_wrapped(128, 180, 43, WHITE, l->text, 1);
    draw_text(128, 240, RGBA(150, 165, 180, 255), "CROIX - CONTINUER", 0);
}

static void ui_title(void) {
    static unsigned int dbg8888[16 * 16] __attribute__((aligned(16)));
    static unsigned short dbg4444[16 * 16] __attribute__((aligned(16)));
    static VertexTC dq[4] __attribute__((aligned(16)));
    int i;
    draw_rect2d(0, 0, SCR_W, SCR_H, RGBA(4, 7, 10, 170));
    for (i = 0; i < 256; i++) dbg8888[i] = 0xFFFF00FF; /* magenta ABGR */
    for (i = 0; i < 256; i++) dbg4444[i] = 0xF0F0;     /* vert 4444 */

    /* TEST 1 : texture 8888 generee en RAM */
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, 16, 16, 16, dbg8888);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    dq[0].u = 0; dq[0].v = 0; dq[0].color = WHITE; dq[0].x = 10;  dq[0].y = 90;  dq[0].z = 0;
    dq[1].u = 1; dq[1].v = 0; dq[1].color = WHITE; dq[1].x = 74;  dq[1].y = 90;  dq[1].z = 0;
    dq[2].u = 1; dq[2].v = 1; dq[2].color = WHITE; dq[2].x = 74;  dq[2].y = 154; dq[2].z = 0;
    dq[3].u = 0; dq[3].v = 1; dq[3].color = WHITE; dq[3].x = 10;  dq[3].y = 154; dq[3].z = 0;
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, NULL, dq);
    sceGuDisable(GU_TEXTURE_2D);

    /* TEST 2 : texture 4444 generee en RAM */
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_4444, 0, 0, 0);
    sceGuTexImage(0, 16, 16, 16, dbg4444);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    dq[0].u = 0; dq[0].v = 0; dq[0].color = WHITE; dq[0].x = 90;  dq[0].y = 90;  dq[0].z = 0;
    dq[1].u = 1; dq[1].v = 0; dq[1].color = WHITE; dq[1].x = 154; dq[1].y = 90;  dq[1].z = 0;
    dq[2].u = 1; dq[2].v = 1; dq[2].color = WHITE; dq[2].x = 154; dq[2].y = 154; dq[2].z = 0;
    dq[3].u = 0; dq[3].v = 1; dq[3].color = WHITE; dq[3].x = 90;  dq[3].y = 154; dq[3].z = 0;
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, NULL, dq);
    sceGuDisable(GU_TEXTURE_2D);

    /* TEST 3 : atlas de police, sans blending */
    sceGuDisable(GU_BLEND);
    bind_texture(TEX_FONT);
    sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
    dq[0].u = 0; dq[0].v = 0; dq[0].color = WHITE; dq[0].x = 170; dq[0].y = 90;  dq[0].z = 0;
    dq[1].u = 1; dq[1].v = 0; dq[1].color = WHITE; dq[1].x = 370; dq[1].y = 90;  dq[1].z = 0;
    dq[2].u = 1; dq[2].v = 1; dq[2].color = WHITE; dq[2].x = 370; dq[2].y = 190; dq[2].z = 0;
    dq[3].u = 0; dq[3].v = 1; dq[3].color = WHITE; dq[3].x = 170; dq[3].y = 190; dq[3].z = 0;
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 4, NULL, dq);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);

    draw_text_center(46, 3.4f, WHITE, "STREET", 1);
    draw_text_center(88, 3.4f, YELLOW, "DELIVERY", 1);
    draw_text_center(136, 1.0f, RGBA(220, 230, 240, 255), "LIVRAISON RISQUEE - JOSARD", 1);

    draw_text(52, 164, YELLOW, "COMMANDES", 0);
    draw_text(52, 180, WHITE, "STICK / CROIX : se deplacer et interagir", 0);
    draw_text(52, 194, WHITE, "R : courir    CARRE : sauter / frein a main", 0);
    draw_text(52, 208, WHITE, "CROIX en voiture : descendre    SELECT : recommencer", 0);

    for (i = 0; i < 3; i++) {
        int tex = (i == 0) ? TEX_JOSARD : (i == 1 ? TEX_PAUL : TEX_VINCENT);
        draw_tex2d(330 + i * 50, 160, 46, 46, tex);
    }

    if (((int)(global_time * 2.0f)) % 2 == 0)
        draw_text_center(240, 1.4f, YELLOW, "APPUIE SUR CROIX POUR JOUER", 1);
    draw_text_center(258, 0.8f, RGBA(130, 145, 160, 255), "START : quitter", 0);
}

static void ui_end(void) {
    char buf[96];
    draw_rect2d(0, 0, SCR_W, SCR_H, RGBA(4, 7, 10, 180));
    draw_rect2d(70, 52, 340, 176, RGBA(8, 12, 18, 235));
    draw_rect2d(70, 52, 340, 3, YELLOW);
    draw_text_center(72, 1.6f, YELLOW, "LIVRAISON REUSSIE", 1);
    draw_text_center(104, 1.0f, WHITE, "Le compte est bon. Paul sera content.", 1);

    sprintf(buf, "TEMPS : %d:%02d", (int)mission_time / 60, (int)mission_time % 60);
    draw_text_center(136, 1.2f, WHITE, buf, 1);
    sprintf(buf, "VEHICULES VOLES : %d", carjack_count);
    draw_text_center(158, 1.0f, WHITE, buf, 1);
    sprintf(buf, "DISTANCE FINALE : %d m", (int)sqrtf(
        (pl.x - (-108.0f)) * (pl.x - (-108.0f)) + (pl.z - (-106.0f)) * (pl.z - (-106.0f))));
    draw_text_center(178, 1.0f, RGBA(160, 175, 190, 255), buf, 1);
    draw_text_center(196, 1.0f, RGBA(160, 175, 190, 255), "Mission 01 - Le sac de Paul", 1);

    if (((int)(global_time * 2.0f)) % 2 == 0)
        draw_text_center(214, 1.3f, YELLOW, "CROIX - REJOUER", 1);
}

static void ui_hud(void) {
    char buf[128];
    if (state == ST_PLAY || state == ST_TALK || state == ST_DONE) {
        draw_rect2d(10, 8, 330, 44, RGBA(8, 12, 18, 190));
        draw_rect2d(10, 8, 3, 44, YELLOW);
        draw_text(20, 13, YELLOW, "OBJECTIF", 0);
        draw_text(20, 29, WHITE, objective_text, 1);

        sprintf(buf, "%d:%02d", (int)mission_time / 60, (int)mission_time % 60);
        draw_rect2d(392, 8, 78, 26, RGBA(8, 12, 18, 190));
        draw_text(408, 14, WHITE, buf, 0);

        if (state == ST_PLAY && prompt_text) {
            float w = text_width(prompt_text, 1.0f);
            draw_rect2d((SCR_W - w) * 0.5f - 10, 244, w + 20, 22, RGBA(8, 12, 18, 210));
            draw_text((SCR_W - w) * 0.5f, 250, YELLOW, prompt_text, 0);
        }

        if (pl.inCar >= 0 && state == ST_PLAY) {
            sprintf(buf, "%d KM/H", (int)(fabsf(cars[pl.inCar].speed) * 3.6f));
            draw_rect2d(372, 226, 98, 26, RGBA(8, 12, 18, 200));
            draw_text(390, 232, WHITE, buf, 0);
        }

        if (toast_timer > 0.0f) {
            float w = text_width(toast_text, 1.0f);
            draw_rect2d((SCR_W - w) * 0.5f - 12, 64, w + 24, 24, RGBA(8, 12, 18, 225));
            draw_rect2d((SCR_W - w) * 0.5f - 12, 64, 3, 24, YELLOW);
            draw_text((SCR_W - w) * 0.5f, 70, WHITE, toast_text, 0);
        }
    }
}

/* ---------------- Initialisation ---------------- */
static void clear_rags(void) {
    int i;
    for (i = 0; i < MAX_RAGS; i++) rags[i].active = 0;
}

static void init_game(void) {
    int i;
    pl.x = 10.0f; pl.z = 32.0f; pl.y = 0.18f; pl.heading = PI * 0.5f;
    pl.speed = 0.0f; pl.vy = 0.0f; pl.phase = 0.0f; pl.grounded = 1; pl.inCar = -1;

    for (i = 0; i < MAX_CARS; i++) {
        cars[i].speed = 0.0f; cars[i].steer = 0.0f;
        cars[i].drivenByPlayer = 0; cars[i].driver = 0; cars[i].stolen = 0;
        cars[i].routeId = -1; cars[i].wp = 0;
    }

    cars[0].x = 3.2f;  cars[0].z = 30.0f;  cars[0].heading = 0.0f;          cars[0].color = RGB(178, 58, 52);
    cars[1].x = -3.2f; cars[1].z = 54.0f;  cars[1].heading = PI;            cars[1].color = RGB(47, 93, 138);
    cars[2].x = -3.2f; cars[2].z = -88.0f; cars[2].heading = PI;            cars[2].color = RGB(51, 81, 58);
    cars[3].x = 76.8f; cars[3].z = 58.0f;  cars[3].heading = PI;            cars[3].color = RGB(154, 160, 166);

    cars[4].x = 2.5f;  cars[4].z = 2.5f;   cars[4].heading = 0.0f;
    cars[4].color = RGB(217, 183, 60); cars[4].routeId = 0; cars[4].wp = 1;
    cars[4].driver = 1; cars[4].speed = 6.0f;

    cars[5].x = 2.5f;  cars[5].z = -77.5f; cars[5].heading = PI * 0.5f;
    cars[5].color = RGB(216, 216, 210); cars[5].routeId = 1; cars[5].wp = 1;
    cars[5].driver = 1; cars[5].speed = 6.0f;

    clear_rags();
    mission_time = 0.0f;
    carjack_count = 0;
    toast_timer = 0.0f;
    prompt_text = NULL;
    strcpy(objective_text, "Discussion avec Paul");
}

static void spawn_ragdoll(float x, float y, float z, float heading, float vx, float vy, float vz) {
    int i;
    for (i = 0; i < MAX_RAGS; i++) {
        if (!rags[i].active) {
            rags[i].active = 1;
            rags[i].landed = 0;
            rags[i].x = x; rags[i].y = y; rags[i].z = z;
            rags[i].vx = vx; rags[i].vy = vy; rags[i].vz = vz;
            rags[i].heading = heading;
            rags[i].spin = 0.0f;
            rags[i].rot = 0.0f;
            return;
        }
    }
}

/* ---------------- Voitures : entrer / sortir ---------------- */
static void toast(const char *text) {
    strncpy(toast_text, text, 95);
    toast_text[95] = 0;
    toast_timer = 2.6f;
}

static void enter_car(int idx) {
    CarState *c = &cars[idx];
    if (c->driver) {
        float h = c->heading;
        float sx = cosf(h), sz = -sinf(h);
        spawn_ragdoll(c->x + sx * 1.8f, 1.0f, c->z + sz * 1.8f, h,
                      sx * 3.6f, 4.4f, sz * 3.6f);
        carjack_count++;
        toast("VEHICULE VOLE ! Le chauffeur est au sol.");
    }
    c->driver = 0;
    c->stolen = 1;
    c->routeId = -1;
    c->drivenByPlayer = 1;
    c->speed = 0.0f;
    pl.inCar = idx;
    pl.x = c->x; pl.z = c->z; pl.heading = c->heading;
}

static void exit_car(void) {
    CarState *c;
    float h, sx, sz, nx, nz;
    if (pl.inCar < 0) return;
    c = &cars[pl.inCar];
    h = c->heading;
    sx = cosf(h); sz = -sinf(h);
    nx = c->x + sx * 2.7f;
    nz = c->z + sz * 2.7f;
    resolve_circle(&nx, &nz, 0.45f);
    pl.x = nx; pl.z = nz;
    pl.y = ground_y(nx, nz);
    pl.heading = h;
    pl.speed = 0.0f;
    pl.vy = 0.0f;
    pl.grounded = 1;
    pl.inCar = -1;
    c->drivenByPlayer = 0;
    c->speed = 0.0f;
}

/* ---------------- Mise a jour ---------------- */
static const float route0[4][2] = { {2.5f, 2.5f}, {2.5f, 77.5f}, {77.5f, 77.5f}, {77.5f, 2.5f} };
static const float route1[4][2] = { {2.5f, -77.5f}, {77.5f, -77.5f}, {77.5f, -2.5f}, {2.5f, -2.5f} };

static void update_traffic(float dt) {
    int i;
    for (i = 0; i < MAX_CARS; i++) {
        CarState *c = &cars[i];
        const float (*rt)[2];
        float tx, tz, dx, dz, d, desired, diff, target;
        if (c->routeId < 0 || c->drivenByPlayer) continue;
        rt = (c->routeId == 0) ? route0 : route1;
        tx = rt[c->wp % 4][0];
        tz = rt[c->wp % 4][1];
        dx = tx - c->x; dz = tz - c->z;
        d = sqrtf(dx * dx + dz * dz);
        if (d < 3.0f) {
            c->wp = (c->wp + 1) % 4;
            tx = rt[c->wp % 4][0];
            tz = rt[c->wp % 4][1];
            dx = tx - c->x; dz = tz - c->z;
            d = sqrtf(dx * dx + dz * dz);
        }
        desired = atan2f(dx, dz);
        diff = angle_diff(c->heading, desired);
        diff = clampf(diff, -1.5f * dt, 1.5f * dt);
        c->heading += diff;

        target = 7.5f;
        if (pl.inCar < 0) {
            float pd = sqrtf((pl.x - c->x) * (pl.x - c->x) + (pl.z - c->z) * (pl.z - c->z));
            if (pd < 9.0f) target = 2.3f;
        }
        c->speed += (target - c->speed) * (1.0f - expf(-2.2f * dt));
        c->x += sinf(c->heading) * c->speed * dt;
        c->z += cosf(c->heading) * c->speed * dt;
    }
}

static void update_ragdolls(float dt) {
    int i;
    for (i = 0; i < MAX_RAGS; i++) {
        RagdollState *r = &rags[i];
        float gy;
        if (!r->active) continue;
        if (r->landed) continue;
        r->vy -= 12.0f * dt;
        r->x += r->vx * dt;
        r->y += r->vy * dt;
        r->z += r->vz * dt;
        r->spin += 5.0f * dt;
        r->rot += 3.5f * dt;
        gy = ground_y(r->x, r->z) + 0.22f;
        if (r->y <= gy && r->vy < 0.0f) {
            r->y = gy;
            r->vy *= -0.25f;
            r->vx *= 0.6f;
            r->vz *= 0.6f;
            if (fabsf(r->vy) < 1.2f) {
                r->landed = 1;
                r->rot = -PI * 0.5f;
                r->spin = 0.0f;
            }
        }
    }
}

static void update_camera(float dt) {
    float tx, ty, tz, lx, ly, lz, k;
    if (state == ST_TITLE) {
        float a = global_time * 0.08f;
        tx = 40.0f + cosf(a) * 58.0f; tz = 40.0f + sinf(a) * 58.0f; ty = 26.0f;
        lx = 40.0f; ly = 4.0f; lz = 40.0f;
    } else if (state == ST_INTRO) {
        float mx = 12.0f, mz = 32.0f;
        float a = global_time * 0.20f + 0.6f;
        tx = mx + cosf(a) * 4.2f; tz = mz + sinf(a) * 4.2f; ty = 2.6f;
        lx = mx; ly = 1.2f; lz = mz;
    } else if (state == ST_TALK) {
        float mx = (pl.x + (-108.0f)) * 0.5f;
        float mz = (pl.z + (-106.0f)) * 0.5f;
        float a = global_time * 0.18f + 0.8f;
        tx = mx + cosf(a) * 5.2f; tz = mz + sinf(a) * 5.2f; ty = 2.7f;
        lx = mx; ly = 1.2f; lz = mz;
    } else {
        float ex, ez, eh, ey, dist, height;
        if (pl.inCar >= 0) {
            CarState *c = &cars[pl.inCar];
            ex = c->x; ez = c->z; eh = c->heading;
            dist = 9.0f; height = 4.0f;
        } else {
            ex = pl.x; ez = pl.z; eh = pl.heading;
            dist = 5.4f; height = 3.0f;
        }
        ey = ground_y(ex, ez);
        tx = ex - sinf(eh) * dist;
        tz = ez - cosf(eh) * dist;
        ty = ey + height;
        lx = ex; ly = ey + 1.2f; lz = ez;
    }
    k = 1.0f - expf(-5.0f * dt);
    cam_x += (tx - cam_x) * k;
    cam_y += (ty - cam_y) * k;
    cam_z += (tz - cam_z) * k;
    k = 1.0f - expf(-9.0f * dt);
    look_x += (lx - look_x) * k;
    look_y += (ly - look_y) * k;
    look_z += (lz - look_z) * k;
}

static void update_player(float dt) {
    float ax = 0.0f, ay = 0.0f;
    if (pad.Buttons & PSP_CTRL_LEFT) ax = -1.0f;
    if (pad.Buttons & PSP_CTRL_RIGHT) ax = 1.0f;
    if (pad.Buttons & PSP_CTRL_UP) ay = -1.0f;
    if (pad.Buttons & PSP_CTRL_DOWN) ay = 1.0f;
    if (fabsf((float)pad.Lx - 128.0f) > 25.0f) ax = ((float)pad.Lx - 128.0f) / 127.0f;
    if (fabsf((float)pad.Ly - 128.0f) > 25.0f) ay = ((float)pad.Ly - 128.0f) / 127.0f;
    ax = clampf(ax, -1.0f, 1.0f);
    ay = clampf(ay, -1.0f, 1.0f);

    if (pl.inCar >= 0) {
        CarState *c = &cars[pl.inCar];
        float throttle = -ay;
        float steer = ax;
        if (throttle > 0.12f) {
            c->speed += 10.0f * dt * throttle;
        } else if (throttle < -0.12f) {
            if (c->speed > 0.4f) c->speed -= 19.0f * dt * (-throttle);
            else c->speed -= 5.0f * dt * (-throttle);
        } else {
            float f = 4.2f * dt;
            if (c->speed > f) c->speed -= f;
            else if (c->speed < -f) c->speed += f;
            else c->speed = 0.0f;
        }
        if (pad.Buttons & PSP_CTRL_LTRIGGER) {
            if (c->speed > 0.0f) c->speed = fmaxf(0.0f, c->speed - 16.0f * dt);
            else if (c->speed < 0.0f) c->speed = fminf(0.0f, c->speed + 16.0f * dt);
        }
        c->speed = clampf(c->speed, -7.0f, 23.0f);
        c->heading += steer * 1.35f * clampf(c->speed / 6.0f, -1.0f, 1.0f) * dt;

        c->x += sinf(c->heading) * c->speed * dt;
        c->z += cosf(c->heading) * c->speed * dt;
        c->x = clampf(c->x, -205.0f, 205.0f);
        c->z = clampf(c->z, -205.0f, 205.0f);
        if (resolve_circle(&c->x, &c->z, 1.45f)) {
            c->speed *= -0.15f;
        }
        pl.x = c->x; pl.z = c->z; pl.heading = c->heading;
        return;
    }

    /* a pied */
    if (fabsf(ax) > 0.16f) pl.heading += ax * 2.5f * dt;
    {
        float forward = -ay;
        float target = 0.0f;
        int run = (pad.Buttons & PSP_CTRL_RTRIGGER) != 0;
        if (forward > 0.15f) target = run ? 6.4f : 3.3f;
        else if (forward < -0.15f) target = -1.8f;
        pl.speed += (target - pl.speed) * (1.0f - expf(-9.0f * dt));
    }
    pl.x += sinf(pl.heading) * pl.speed * dt;
    pl.z += cosf(pl.heading) * pl.speed * dt;
    pl.x = clampf(pl.x, -205.0f, 205.0f);
    pl.z = clampf(pl.z, -205.0f, 205.0f);
    resolve_circle(&pl.x, &pl.z, 0.45f);

    {
        float gy = ground_y(pl.x, pl.z);
        if ((pad.Buttons & PSP_CTRL_SQUARE) && pl.grounded) {
            pl.vy = 4.8f;
            pl.grounded = 0;
        }
        pl.vy -= 13.0f * dt;
        pl.y += pl.vy * dt;
        if (pl.y <= gy) {
            pl.y = gy;
            pl.vy = 0.0f;
            pl.grounded = 1;
        }
        if (pl.grounded) pl.y = gy;
    }
    pl.phase += fabsf(pl.speed) * dt * 2.3f;
}

static void update_interactions(unsigned int pressed) {
    int i, best = -1;
    float bestd = 4.6f * 4.6f;
    if (pl.inCar >= 0) {
        CarState *c = &cars[pl.inCar];
        float d = sqrtf((pl.x + 108.0f) * (pl.x + 108.0f) + (pl.z + 106.0f) * (pl.z + 106.0f));
        prompt_text = (d < 11.0f) ? "CROIX - Descendre et livrer le sac" : "CROIX - Descendre";
        if (pressed & PSP_CTRL_CROSS) exit_car();
        return;
    }
    for (i = 0; i < MAX_CARS; i++) {
        float dx, dz, d2;
        if (cars[i].drivenByPlayer) continue;
        dx = cars[i].x - pl.x;
        dz = cars[i].z - pl.z;
        d2 = dx * dx + dz * dz;
        if (d2 < bestd) { bestd = d2; best = i; }
    }
    if (best >= 0) {
        prompt_text = cars[best].driver ? "CROIX - Sortir le chauffeur" : "CROIX - Conduire";
        if (pressed & PSP_CTRL_CROSS) enter_car(best);
    } else {
        prompt_text = NULL;
    }
}

static void update_objective(void) {
    float dx = pl.x + 108.0f;
    float dz = pl.z + 106.0f;
    int d = (int)sqrtf(dx * dx + dz * dz);
    sprintf(objective_text, "Livre le sac a Vincent - %d m", d);
}

static void advance_dialogue(void) {
    if (state == ST_INTRO) {
        line_index++;
        if (line_index >= intro_count) {
            state = ST_PLAY;
            toast("Trouve un vehicule et livre le sac a Vincent.");
            update_objective();
        }
    } else if (state == ST_TALK) {
        line_index++;
        if (line_index >= vincent_count) {
            state = ST_DONE;
            prompt_text = NULL;
            strcpy(objective_text, "Mission accomplie.");
        }
    }
}

static void check_delivery(void) {
    float dx, dz, d;
    if (pl.inCar >= 0) return;
    dx = pl.x + 108.0f;
    dz = pl.z + 106.0f;
    d = sqrtf(dx * dx + dz * dz);
    if (d < 6.5f) {
        state = ST_TALK;
        line_index = 0;
        prompt_text = NULL;
    }
}

/* ---------------- Rendu ---------------- */
static void setup_3d(void) {
    ScePspFVector3 eye, center, up;
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(70.0f, (float)SCR_W / (float)SCR_H, 0.5f, 400.0f);
    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();
    eye.x = cam_x; eye.y = cam_y; eye.z = cam_z;
    center.x = look_x; center.y = look_y; center.z = look_z;
    up.x = 0.0f; up.y = 1.0f; up.z = 0.0f;
    sceGumLookAt(&eye, &center, &up);
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
}

static void draw_ragdoll(RagdollState *r) {
    sceGumPushMatrix();
    gum_translate(r->x, r->y, r->z);
    sceGumRotateY(r->heading);
    sceGumRotateZ(r->spin);
    sceGumRotateX(r->rot);
    draw_humanoid(TEX_PAUL, RGB(110, 75, 52), RGB(70, 62, 50), RGB(35, 35, 40), RGB(60, 50, 40), 0.0f, 0.0f);
    sceGumPopMatrix();
}

static void render(void) {
    int i;
    sceGuStart(GU_DIRECT, gu_list);
    sceGuClearColor(RGB(172, 205, 235));
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

    setup_3d();
    sceGuColor(WHITE);
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                    city_count, NULL, city_verts);

    for (i = 0; i < MAX_CARS; i++) {
        float bx = cars[i].x, bz = cars[i].z;
        (void)bx; (void)bz;
        draw_car(cars[i].x, cars[i].z, cars[i].heading, cars[i].color,
                 cars[i].speed < -0.2f || (pad.Buttons & PSP_CTRL_LTRIGGER) != 0);
    }

    if (pl.inCar < 0) {
        float walk = clampf(fabsf(pl.speed) / 6.0f, 0.0f, 1.0f);
        draw_character(pl.x, pl.y, pl.z, pl.heading, TEX_JOSARD,
                       RGB(122, 82, 58), RGB(72, 42, 58), RGB(52, 68, 100),
                       RGB(180, 140, 90), pl.phase, walk);
    }

    draw_character(14.0f, 0.18f, 32.0f, -PI * 0.5f, TEX_PAUL,
                   RGB(110, 75, 52), RGB(28, 28, 32), RGB(32, 32, 38),
                   RGB(145, 145, 145), 0.0f, 0.0f);
    draw_character(-108.0f, 0.18f, -106.0f, PI * 0.75f, TEX_VINCENT,
                   RGB(105, 70, 48), RGB(198, 192, 180), RGB(45, 45, 52),
                   RGB(60, 50, 40), 0.0f, 0.0f);

    draw_marker(-108.0f, -106.0f, state == ST_PLAY);

    for (i = 0; i < MAX_RAGS; i++) {
        if (rags[i].active) draw_ragdoll(&rags[i]);
    }

    begin_2d();
    if (state == ST_TITLE) ui_title();
    else {
        ui_hud();
        ui_dialogue();
        if (state == ST_DONE) ui_end();
    }

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

/* ---------------- Entrees / boucle ---------------- */
static void update(float dt, unsigned int pressed) {
    if (pressed & PSP_CTRL_START) { sceKernelExitGame(); return; }
    if (pressed & PSP_CTRL_SELECT) {
        init_game();
        state = ST_TITLE;
        return;
    }
    if (toast_timer > 0.0f) toast_timer -= dt;
    if (toast_timer < 0.0f) toast_timer = 0.0f;

    if (state == ST_TITLE) {
        if (pressed & PSP_CTRL_CROSS) {
            init_game();
            state = ST_INTRO;
            line_index = 0;
        }
    } else if (state == ST_INTRO) {
        update_traffic(dt);
        update_ragdolls(dt);
        if (pressed & PSP_CTRL_CROSS) advance_dialogue();
    } else if (state == ST_PLAY) {
        mission_time += dt;
        update_player(dt);
        update_traffic(dt);
        update_ragdolls(dt);
        update_interactions(pressed);
        check_delivery();
        update_objective();
    } else if (state == ST_TALK) {
        update_ragdolls(dt);
        if (pressed & PSP_CTRL_CROSS) advance_dialogue();
    } else {
        update_traffic(dt);
        update_ragdolls(dt);
        if (pressed & PSP_CTRL_CROSS) {
            init_game();
            state = ST_TITLE;
        }
    }
    update_camera(dt);
}

int main(void) {
    unsigned int last_time;
    setup_callbacks();
    init_gu();
    build_cube();
    build_city();
    init_game();
    state = ST_TITLE;
    cam_x = 40.0f; cam_y = 13.0f; cam_z = 74.0f;
    look_x = 40.0f; look_y = 2.0f; look_z = 40.0f;

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    last_time = sceKernelGetSystemTimeLow();
    while (1) {
        unsigned int now, delta;
        float dt;
        unsigned int pressed;
        sceCtrlReadBufferPositive(&pad, 1);
        pressed = pad.Buttons & ~prev_buttons;
        prev_buttons = pad.Buttons;

        now = sceKernelGetSystemTimeLow();
        delta = now - last_time;
        last_time = now;
        dt = (float)delta / 1000000.0f;
        if (dt > 0.1f) dt = 0.1f;

        global_time += dt;
        update(dt, pressed);
        render();
    }
    return 0;
}

/* ---------------- Demarrage PSP ---------------- */
static int exit_callback(int arg1, int arg2, void *common) {
    (void)arg1; (void)arg2; (void)common;
    sceKernelExitGame();
    return 0;
}

static int callback_thread(SceSize args, void *argp) {
    int cbid;
    (void)args; (void)argp;
    cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static void setup_callbacks(void) {
    int thid = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);
}

static void init_gu(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, gu_list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, (void *)(BUF_W * SCR_H * 4), BUF_W);
    sceGuDepthBuffer((void *)(BUF_W * SCR_H * 8), BUF_W);
    sceGuOffset(2048 - SCR_W / 2, 2048 - SCR_H / 2);
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuDepthRange(0xc350, 0xffff);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}
