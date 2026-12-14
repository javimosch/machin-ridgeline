// Drawing for ridgeline: sky with clouds, landscape, sea, meshes and glows. No game logic.
#ifndef SCENE_GL_H
#define SCENE_GL_H
#include "ocean_gl.h"      // machin-ocean's compute passes; only oc_init, oc_sea_state, oc_step and oc.detail are used
#include <string.h>
#include <math.h>
#include "pilot/pilot.h"

#define SC_MODELS 11
static struct {
    GLuint sky, land, sea, model, glow, noise, empty, land_vao;
    int land_count;
    GLuint low, blit, depth_tex, depth_fbo, low_tex, low_fbo; int low_w, low_h;
    GLuint model_vao[SC_MODELS]; int model_count[SC_MODELS];
    float eye[3], right[3], up[3], fwd[3], tanv, aspect, time;
} sc;

static char* sc_read(const char* dir, const char* name) {
    char path[1024]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE* f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "missing shader %s (run from the repo root or set RIDGELINE_DATA)\n", path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char* s = calloc(n + 1, 1); if (fread(s, 1, n, f) != (size_t)n) exit(1); fclose(f);
    return s;
}
// "//#common" in a shader is replaced by common.glsl
static GLuint sc_program(const char* dir, const char* vs, const char* fs) {
    char* common = sc_read(dir, "common.glsl"); char* src[2] = { sc_read(dir, vs), sc_read(dir, fs) };
    for (int i = 0; i < 2; i++) {
        char* at = strstr(src[i], "//#common");
        if (!at) continue;
        char* out = malloc(strlen(src[i]) + strlen(common) + 1);
        sprintf(out, "%.*s%s%s", (int)(at - src[i]), src[i], common, at + 9);
        free(src[i]); src[i] = out;
    }
    GLuint p = oc_program(src[0], src[1]);
    free(src[0]); free(src[1]); free(common);
    return p;
}
static inline void sc_init(const char* dir, void* noise, int size) {
    sc.sky = sc_program(dir, "sky.vs", "sky.fs"); sc.land = sc_program(dir, "land.vs", "land.fs");
    sc.sea = sc_program(dir, "sea.vs", "sea.fs"); sc.low = sc_program(dir, "low.vs", "low.fs"); sc.blit = sc_program(dir, "low.vs", "blit.fs"); sc.model = sc_program(dir, "model.vs", "model.fs");
    sc.glow = sc_program(dir, "glow.vs", "glow.fs");
    glGenTextures(1, &sc.noise); glBindTexture(GL_TEXTURE_3D, sc.noise);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, size, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, noise);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_3D); glBindTexture(GL_TEXTURE_3D, 0);
    glGenVertexArrays(1, &sc.empty);
}
static inline void sc_sea_init(const char* dir, void* foam, int foam_size) {
    const char* names[6] = { "fullscreen.vs", "evolve.fs", "fft.fs", "surface.fs", "water.vs", "water.fs" };
    char* s[6]; for (int i = 0; i < 6; i++) s[i] = sc_read(dir, names[i]);
    float v[9] = {0}; unsigned idx[3] = {0, 1, 2};
    oc_init(s[0], s[1], s[2], s[3], s[4], s[5], foam, foam_size, v, 3, idx, 3);
    for (int i = 0; i < 6; i++) free(s[i]);
}
static GLuint sc_vao(const float* data, int count, int attributes) {
    GLuint vao, vbo; glGenVertexArrays(1, &vao); glBindVertexArray(vao);
    glGenBuffers(1, &vbo); glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (size_t)count * attributes * 12, data, GL_STATIC_DRAW);
    for (int a = 0; a < attributes; a++) { glEnableVertexAttribArray(a); glVertexAttribPointer(a, 3, GL_FLOAT, GL_FALSE, attributes * 12, (void*)(size_t)(a * 12)); }
    glBindVertexArray(0);
    return vao;
}
// heights: n*n float32 on a square of the given size centred on the origin
static inline void sc_land(void* heights, int n, double size) {
    const float* h = heights; float cell = size / (n - 1);
    sc.land_count = (n - 1) * (n - 1) * 6;
    float* out = malloc((size_t)sc.land_count * 24); float* o = out;
    static const int corner[6][2] = {{0,0},{0,1},{1,0},{1,0},{0,1},{1,1}};
    for (int z = 0; z < n - 1; z++) for (int x = 0; x < n - 1; x++) for (int k = 0; k < 6; k++) {
        int i = x + corner[k][0], j = z + corner[k][1];
        float dx = h[j * n + (i < n - 1 ? i + 1 : i)] - h[j * n + (i > 0 ? i - 1 : i)];
        float dz = h[(j < n - 1 ? j + 1 : j) * n + i] - h[(j > 0 ? j - 1 : j) * n + i];
        float len = sqrtf(dx * dx + dz * dz + 4 * cell * cell);
        *o++ = i * cell - size / 2; *o++ = h[j * n + i]; *o++ = j * cell - size / 2;
        *o++ = -dx / len; *o++ = 2 * cell / len; *o++ = -dz / len;
    }
    sc.land_vao = sc_vao(out, sc.land_count, 2);
    free(out);
}
static inline int sc_model(const char* dir, const char* name, int slot) {
    char path[1024]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE* f = fopen(path, "rb"); unsigned count = 0;
    if (!f || fread(&count, 4, 1, f) != 1 || count > 3000000) { fprintf(stderr, "bad model %s\n", path); exit(1); }
    float* data = malloc((size_t)count * 36);
    if (fread(data, 36, count, f) != count) { fprintf(stderr, "short model %s\n", path); exit(1); }
    fclose(f);
    sc.model_vao[slot] = sc_vao(data, count, 3); sc.model_count[slot] = count;
    free(data);
    return count / 3;
}
static inline void sc_vec(int which, double x, double y, double z) {
    float* v = which == 0 ? sc.eye : which == 1 ? sc.right : which == 2 ? sc.up : sc.fwd;
    v[0] = x; v[1] = y; v[2] = z;
}
static void sc_use(GLuint p) {
    glUseProgram(p);
    glUniform3fv(LOC(p, "uEye"), 1, sc.eye); glUniform3fv(LOC(p, "uRight"), 1, sc.right);
    glUniform3fv(LOC(p, "uUp"), 1, sc.up); glUniform3fv(LOC(p, "uFwd"), 1, sc.fwd);
    glUniform1f(LOC(p, "uTan"), sc.tanv); glUniform1f(LOC(p, "uAspect"), sc.aspect); glUniform1f(LOC(p, "uTime"), sc.time);
}
// sky, clouds, sea and land
static inline void sc_world(int width, int height, double fov_y, double time) {
    sc.tanv = tan(fov_y / 2); sc.aspect = (float)width / height; sc.time = time;
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, width, height);
    glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    oc_bind(0, GL_TEXTURE_3D, sc.noise);
    sc_use(sc.sky); glUniform1i(LOC(sc.sky, "uNoise"), 0);
    glBindVertexArray(sc.empty); glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
    sc_use(sc.land); glUniform1i(LOC(sc.land, "uNoise"), 0);
    glBindVertexArray(sc.land_vao); glDrawArrays(GL_TRIANGLES, 0, sc.land_count);
    oc_bind(1, GL_TEXTURE_2D_ARRAY, oc.detail);
    sc_use(sc.sea); glUniform1i(LOC(sc.sea, "uDetail"), 1);
    glBindVertexArray(sc.empty); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static inline void sc_draw_model(int slot, double px, double py, double pz, double fx, double fy, double fz,
                                 double ux, double uy, double uz, double scale, int inside) {
    GLuint p = sc.model; sc_use(p);
    glUniform3f(LOC(p, "uPos"), px, py, pz); glUniform3f(LOC(p, "uX"), fx, fy, fz); glUniform3f(LOC(p, "uY"), ux, uy, uz);
    glUniform3f(LOC(p, "uZ"), fy * uz - fz * uy, fz * ux - fx * uz, fx * uy - fy * ux);
    glUniform1f(LOC(p, "uScale"), scale); glUniform1f(LOC(p, "uInside"), inside);
    glBindVertexArray(sc.model_vao[slot]); glDrawArrays(GL_TRIANGLES, 0, sc.model_count[slot]);
}
static inline void sc_glow(double ax, double ay, double az, double bx, double by, double bz, double radius,
                           double r, double g, double b, double a) {
    GLuint p = sc.glow; sc_use(p);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glDepthMask(GL_FALSE);
    glUniform3f(LOC(p, "uA"), ax, ay, az); glUniform3f(LOC(p, "uB"), bx, by, bz); glUniform1f(LOC(p, "uRadius"), radius);
    glUniform4f(LOC(p, "uColor"), r, g, b, a);
    glUniform1f(LOC(p, "uSmoke"), 0);
    glBindVertexArray(sc.empty); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}
// the low clouds, over everything solid drawn so far. Marched at half size; the window's depth is resolved
// into a texture first (it is multisampled, so it cannot be sampled or copied directly).
static inline void sc_low_clouds(int width, int height) {
    if (sc.low_w != width || sc.low_h != height) {
        if (!sc.depth_fbo) { glGenFramebuffers(1, &sc.depth_fbo); glGenFramebuffers(1, &sc.low_fbo); glGenTextures(1, &sc.depth_tex); glGenTextures(1, &sc.low_tex); }
        GLint depth_bits = 24, stencil_bits = 0;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH, GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE, &depth_bits);
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_STENCIL, GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE, &stencil_bits);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, sc.depth_tex);
        if (stencil_bits) glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, width, height, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, 0);
        else glTexImage2D(GL_TEXTURE_2D, 0, depth_bits == 16 ? GL_DEPTH_COMPONENT16 : GL_DEPTH_COMPONENT24, width, height, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, sc.depth_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, stencil_bits ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sc.depth_tex, 0);
        glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
        glBindTexture(GL_TEXTURE_2D, sc.low_tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width / 2, height / 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, sc.low_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sc.low_tex, 0);
        sc.low_w = width; sc.low_h = height;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sc.depth_fbo);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, sc.low_fbo); glViewport(0, 0, width / 2, height / 2);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
    sc_use(sc.low);
    oc_bind(0, GL_TEXTURE_3D, sc.noise); oc_bind(2, GL_TEXTURE_2D, sc.depth_tex);
    glUniform1i(LOC(sc.low, "uNoise"), 0); glUniform1i(LOC(sc.low, "uDepth"), 2);
    glBindVertexArray(sc.empty); glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, width, height);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(sc.blit); oc_bind(2, GL_TEXTURE_2D, sc.low_tex); glUniform1i(LOC(sc.blit, "uImage"), 2);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glActiveTexture(GL_TEXTURE0);
}
// a dark, soft puff: smoke and flak cover what is behind them, they do not add light
static inline void sc_smoke(double x, double y, double z, double radius, double a) {
    GLuint p = sc.glow; sc_use(p);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glUniform3f(LOC(p, "uA"), x, y, z); glUniform3f(LOC(p, "uB"), x, y, z); glUniform1f(LOC(p, "uRadius"), radius);
    glUniform4f(LOC(p, "uColor"), 0.035, 0.032, 0.03, a); glUniform1f(LOC(p, "uSmoke"), 1);
    glBindVertexArray(sc.empty); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}
// the ejected pilot, his canopy and risers: rebuilt each frame by src/pilot
static void sc_stream(const float* data, int count, int primitive) {
    static GLuint vao, vbo;
    if (!vao) {
        glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int a = 0; a < 3; a++) { glEnableVertexAttribArray(a); glVertexAttribPointer(a, 3, GL_FLOAT, GL_FALSE, 36, (void*)(size_t)(a * 12)); }
    }
    glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (size_t)count * 36, data, GL_STREAM_DRAW);
    glDrawArrays(primitive, 0, count);
}
static inline void sc_draw_pilot(void) {
    int n = 0, lines = 0; const float* mesh = pl_mesh(&n); const float* l = pl_lines(&lines);
    if (!n) return;
    GLuint p = sc.model; sc_use(p);
    glUniform3f(LOC(p, "uPos"), pl_ox(), 0, pl_oz()); glUniform3f(LOC(p, "uX"), 1, 0, 0); glUniform3f(LOC(p, "uY"), 0, 1, 0);
    glUniform3f(LOC(p, "uZ"), 0, 0, 1); glUniform1f(LOC(p, "uScale"), 1); glUniform1f(LOC(p, "uInside"), 0);
    sc_stream(mesh, n, GL_TRIANGLES);
    static float wire[64 * 18];
    if (lines > 64) lines = 64;
    for (int i = 0; i < lines * 2; i++) {
        float* v = wire + i * 9;
        memcpy(v, l + i * 3, 12); v[3] = 0; v[4] = 1; v[5] = 0; v[6] = v[7] = v[8] = 0.015f;
    }
    if (lines) sc_stream(wire, lines * 2, GL_LINES);
    glBindVertexArray(0);
}
// the cockpit is drawn over everything
static inline void sc_near(void) { glDepthMask(GL_TRUE); glClear(GL_DEPTH_BUFFER_BIT); }
// raylib batches 2D drawing until EndDrawing; a screenshot needs it on the framebuffer first
extern void rlDrawRenderBatchActive(void);
static inline void sc_flush(void) { rlDrawRenderBatchActive(); }
// hand GL back to raylib for the 2D HUD
static inline void sc_end(void) {
    glBindVertexArray(0); glUseProgram(0); glDisable(GL_DEPTH_TEST);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_3D, 0);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
#endif
