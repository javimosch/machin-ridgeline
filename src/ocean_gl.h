// GPU side of the ocean: the passes of upstream's webgl.js render(), water path only (no buoy, barge,
// island or spray). Maths lives in the upstream shaders; spectrum, foam and mesh come from MFL.
#ifndef OCEAN_GL_H
#define OCEAN_GL_H
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define OC_N 128
#define OC_BANDS 3
#define OC_STAGES 7
static struct {
    GLuint evolve, fft, surface, water;
    GLuint desired, modes[2], fftt[2], disp[2], detail, foam;
    GLuint evolve_fbo[2], fft_fbo[2], surface_fbo[2][OC_BANDS];
    GLuint empty_vao, mesh_vao; int mesh_count;
    int mode_idx, disp_idx;
} oc;
static const float oc_lengths[4] = { 384.0f, 72.0f, 13.5f, 0.0f };

static GLuint oc_program(const char* vs, const char* fs) {
    const char* src[2] = { vs, fs };
    const GLenum kind[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
    GLuint p = glCreateProgram();
    for (int i = 0; i < 2; i++) {
        GLuint s = glCreateShader(kind[i]); GLint ok = 0; char log[4096];
        glShaderSource(s, 1, &src[i], NULL); glCompileShader(s);
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { glGetShaderInfoLog(s, sizeof log, NULL, log); fprintf(stderr, "shader: %s\n", log); exit(1); }
        glAttachShader(p, s); glDeleteShader(s);
    }
    GLint ok = 0; glLinkProgram(p); glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[4096]; glGetProgramInfoLog(p, sizeof log, NULL, log); fprintf(stderr, "link: %s\n", log); exit(1); }
    return p;
}
static GLuint oc_tex2d(void) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, OC_N, OC_N * OC_BANDS, 0, GL_RGBA, GL_FLOAT, NULL);
    return t;
}
static float oc_aniso(void) {
    GLfloat m = 1; glGetFloatv(0x84FF /* MAX_TEXTURE_MAX_ANISOTROPY */, &m);
    return m > 8 ? 8 : m;
}
static GLuint oc_array(int mipmap) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D_ARRAY, t);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, mipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    if (mipmap) glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE /* MAX_ANISOTROPY */, oc_aniso());
    float* zero = calloc(OC_N * OC_N * OC_BANDS * 4, sizeof(float));
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA16F, OC_N, OC_N, OC_BANDS, 0, GL_RGBA, GL_FLOAT, zero);
    free(zero);
    return t;
}
static GLuint oc_fbo(GLuint a, GLuint b) {
    GLuint f; glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f);
    GLenum bufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glFramebufferTexture2D(GL_FRAMEBUFFER, bufs[0], GL_TEXTURE_2D, a, 0);
    if (b) glFramebufferTexture2D(GL_FRAMEBUFFER, bufs[1], GL_TEXTURE_2D, b, 0);
    glDrawBuffers(b ? 2 : 1, bufs);
    return f;
}
static inline void oc_init(const char* fullscreen, const char* evolve, const char* fft, const char* surface,
                           const char* water_vs, const char* water_fs, void* foam_rgba, int foam_size,
                           void* vertices, int vertex_count, void* indices, int index_count) {
    oc.evolve = oc_program(fullscreen, evolve); oc.fft = oc_program(fullscreen, fft);
    oc.surface = oc_program(fullscreen, surface); oc.water = oc_program(water_vs, water_fs);
    glGenTextures(1, &oc.foam); glBindTexture(GL_TEXTURE_2D, oc.foam);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, foam_size, foam_size, 0, GL_RGBA, GL_UNSIGNED_BYTE, foam_rgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameterf(GL_TEXTURE_2D, 0x84FE, oc_aniso());
    glGenerateMipmap(GL_TEXTURE_2D);
    oc.desired = oc_tex2d();
    for (int i = 0; i < 2; i++) { oc.modes[i] = oc_tex2d(); oc.fftt[i] = oc_tex2d(); oc.disp[i] = oc_array(0); }
    oc.detail = oc_array(1);
    oc.evolve_fbo[0] = oc_fbo(oc.modes[1], oc.fftt[0]); oc.evolve_fbo[1] = oc_fbo(oc.modes[0], oc.fftt[0]);
    for (int i = 0; i < 2; i++) oc.fft_fbo[i] = oc_fbo(oc.fftt[i], 0);
    for (int d = 0; d < 2; d++) for (int b = 0; b < OC_BANDS; b++) {
        GLenum bufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glGenFramebuffers(1, &oc.surface_fbo[d][b]); glBindFramebuffer(GL_FRAMEBUFFER, oc.surface_fbo[d][b]);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, bufs[0], oc.disp[d], 0, b);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, bufs[1], oc.detail, 0, b);
        glDrawBuffers(2, bufs);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glGenVertexArrays(1, &oc.empty_vao);
    GLuint vb, ib;
    glGenVertexArrays(1, &oc.mesh_vao); glBindVertexArray(oc.mesh_vao);
    glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb);
    glBufferData(GL_ARRAY_BUFFER, (size_t)vertex_count * 12, vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, 0);
    glGenBuffers(1, &ib); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (size_t)index_count * 4, indices, GL_STATIC_DRAW);
    oc.mesh_count = index_count;
    glBindVertexArray(0);
}
static inline void oc_sea_state(void* pairs, int initialize) {
    glBindTexture(GL_TEXTURE_2D, oc.desired);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, OC_N, OC_N * OC_BANDS, GL_RGBA, GL_FLOAT, pairs);
    if (initialize) { glBindTexture(GL_TEXTURE_2D, oc.modes[oc.mode_idx]); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, OC_N, OC_N * OC_BANDS, GL_RGBA, GL_FLOAT, pairs); }
}
#define LOC(p, n) glGetUniformLocation(p, n)
static void oc_bind(int unit, GLenum kind, GLuint t) { glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(kind, t); }

// advance the sea by dt seconds
static inline void oc_step(double time, double dt, double wind_x, double wind_z) {
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glBindVertexArray(oc.empty_vao);
    glViewport(0, 0, OC_N, OC_N * OC_BANDS);
    glBindFramebuffer(GL_FRAMEBUFFER, oc.evolve_fbo[oc.mode_idx]); glUseProgram(oc.evolve);
    oc_bind(0, GL_TEXTURE_2D, oc.desired); oc_bind(1, GL_TEXTURE_2D, oc.modes[oc.mode_idx]);
    glUniform1i(LOC(oc.evolve, "uDesired"), 0); glUniform1i(LOC(oc.evolve, "uModes"), 1);
    glUniform1f(LOC(oc.evolve, "uTime"), time); glUniform1f(LOC(oc.evolve, "uDt"), dt);
    glUniform4fv(LOC(oc.evolve, "uLengths"), 1, oc_lengths);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    oc.mode_idx ^= 1;
    glUseProgram(oc.fft); glUniform1i(LOC(oc.fft, "uSource"), 0);
    int src = 0;
    for (int vertical = 0; vertical < 2; vertical++) {
        glUniform1i(LOC(oc.fft, "uVertical"), vertical);
        for (int s = 0; s < OC_STAGES; s++) {
            glBindFramebuffer(GL_FRAMEBUFFER, oc.fft_fbo[src ^ 1]);
            oc_bind(0, GL_TEXTURE_2D, oc.fftt[src]);
            glUniform1i(LOC(oc.fft, "uSpan"), 1 << s);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            src ^= 1;
        }
    }
    int next = oc.disp_idx ^ 1;
    glViewport(0, 0, OC_N, OC_N); glUseProgram(oc.surface);
    oc_bind(0, GL_TEXTURE_2D, oc.fftt[src]); oc_bind(1, GL_TEXTURE_2D_ARRAY, oc.disp[oc.disp_idx]);
    glUniform1i(LOC(oc.surface, "uSpatial"), 0); glUniform1i(LOC(oc.surface, "uPrevFoam"), 1);
    glUniform2f(LOC(oc.surface, "uWind"), wind_x, wind_z); glUniform1f(LOC(oc.surface, "uDt"), dt);
    for (int b = 0; b < OC_BANDS; b++) {
        glBindFramebuffer(GL_FRAMEBUFFER, oc.surface_fbo[next][b]);
        glUniform1i(LOC(oc.surface, "uBand"), b); glUniform1f(LOC(oc.surface, "uLength"), oc_lengths[b]);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    oc.disp_idx = next;
    oc_bind(0, GL_TEXTURE_2D_ARRAY, oc.detail); glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glBindVertexArray(0); glUseProgram(0); glActiveTexture(GL_TEXTURE0);
}
static inline void oc_draw(int width, int height, double time, double wind_x, double wind_z, double scale,
                           double bearing, double tilt, int foam) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LEQUAL); glDisable(GL_CULL_FACE);
    glClearColor(12 / 255.0f, 39 / 255.0f, 47 / 255.0f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    GLuint p = oc.water; glUseProgram(p);
    oc_bind(0, GL_TEXTURE_2D_ARRAY, oc.disp[oc.disp_idx]); oc_bind(1, GL_TEXTURE_2D_ARRAY, oc.detail); oc_bind(2, GL_TEXTURE_2D, oc.foam);
    glUniform1i(LOC(p, "uDisp"), 0); glUniform1i(LOC(p, "uDetail"), 1); glUniform1i(LOC(p, "uFoamTex"), 2);
    glUniform4fv(LOC(p, "uLengths"), 1, oc_lengths); glUniform2f(LOC(p, "uWind"), wind_x, wind_z);
    glUniform1f(LOC(p, "uTime"), time); glUniform1f(LOC(p, "uFoam"), foam);
    glUniform1f(LOC(p, "uIsland"), 0); glUniform1f(LOC(p, "uBarge"), 0);
    glUniform1f(LOC(p, "uAspect"), (double)width / height); glUniform1f(LOC(p, "uCameraScale"), scale);
    glUniform1f(LOC(p, "uBearing"), bearing); glUniform1f(LOC(p, "uTilt"), tilt);
    glBindVertexArray(oc.mesh_vao); glDrawElements(GL_TRIANGLES, oc.mesh_count, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0); glUseProgram(0); glDisable(GL_DEPTH_TEST);
    for (int u = 2; u >= 0; u--) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(GL_TEXTURE_2D, 0); }
}
static inline int oc_error(void) { return glGetError(); }
static inline const char* oc_renderer(void) { return (const char*)glGetString(GL_RENDERER); }
#endif
