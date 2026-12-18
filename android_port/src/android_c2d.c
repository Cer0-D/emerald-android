/*
 * citro2d's drawing calls over GLES 3 (include/citro2d.h): what the 3DS
 * backend's own drawings need - the Pokédex device on the top screen
 * (3ds_dex_top.c) - with nothing of citro2d's text or sprite sheets.
 *
 * Vertices are batched in the top screen's picture coordinates, through the
 * view matrix (an affine 2D one, as citro2d's model-view is used), and drawn
 * into the target AndroidC2D_Begin named whenever the texture changes, the
 * batch fills, or C2D_Flush is called. The scissor is the Citro3D shim's
 * (C3D_SetScissor), given as the 3DS gives it for a screen target: the top
 * screen's framebuffer is turned, its x running up the screen and its y
 * across from the right.
 */
#include <GLES3/gl3.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "citro2d.h"
#include "3ds_platform.h"

#define C2D_MAX_VERTICES 6144

typedef struct
{
    float x, y, u, v;
    uint32_t colour;   /* 0xAABBGGRR, as C2D_Color32 packs it */
    float blend;       /* a tint's share of an image's colour */
} Vertex;

static Vertex sVertices[C2D_MAX_VERTICES];
static unsigned sCount;
static C3D_Tex *sTex;              /* the batch's texture, NULL for colour alone */
static C3D_Mtx sView;
static bool sViewSet;
static GLuint sProgram, sVao, sVbo;
static GLint sUSize, sUUseTex;
static int sW, sH;
static float sScale;
static bool sOn;
static int sSavedScissorMode;
static unsigned sSavedScissor[4];

void AndroidC3D_GetScissor(int *mode, unsigned rect[4]);   /* android_c3d.c */
unsigned AndroidC3D_GLTexture(C3D_Tex *tex);
void AndroidC3D_ResetState(void);

static const char *sVertexSource =
    "#version 300 es\n"
    "layout(location = 0) in vec2 aPos;\n"
    "layout(location = 1) in vec2 aUv;\n"
    "layout(location = 2) in vec4 aColour;\n"
    "layout(location = 3) in float aBlend;\n"
    "uniform vec2 uSize;\n"
    "out vec2 vUv;\n"
    "out vec4 vColour;\n"
    "out float vBlend;\n"
    "void main() {\n"
    /* Row 0 of the target is the picture's top, as the video's quads have it. */
    "  gl_Position = vec4(aPos / uSize * 2.0 - 1.0, 0.0, 1.0);\n"
    "  vUv = aUv;\n"
    "  vColour = aColour;\n"
    "  vBlend = aBlend;\n"
    "}\n";
static const char *sFragmentSource =
    "#version 300 es\n"
    "precision mediump float;\n"
    "uniform sampler2D uTex;\n"
    "uniform int uUseTex;\n"
    "in vec2 vUv;\n"
    "in vec4 vColour;\n"
    "in float vBlend;\n"
    "out vec4 oColour;\n"
    "void main() {\n"
    /* citro2d's tint: the alpha multiplied, the colour mixed towards it. */
    "  vec4 t = texture(uTex, vUv);\n"
    "  oColour = uUseTex != 0 ? vec4(mix(t.rgb, vColour.rgb, vBlend), t.a * vColour.a) : vColour;\n"
    "}\n";

static GLuint Compile(GLenum type, const char *source)
{
    GLuint shader = glCreateShader(type);
    GLint ok = 0;

    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[512];

        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        CtrLog_Write(CTR_LOG_ERROR, "c2d: shader: %s", log);
    }
    return shader;
}

static bool Ready(void)
{
    if (sProgram)
        return true;
    sProgram = glCreateProgram();
    glAttachShader(sProgram, Compile(GL_VERTEX_SHADER, sVertexSource));
    glAttachShader(sProgram, Compile(GL_FRAGMENT_SHADER, sFragmentSource));
    glLinkProgram(sProgram);
    sUSize = glGetUniformLocation(sProgram, "uSize");
    sUUseTex = glGetUniformLocation(sProgram, "uUseTex");
    glUseProgram(sProgram);
    glUniform1i(glGetUniformLocation(sProgram, "uTex"), 0);
    glGenVertexArrays(1, &sVao);
    glGenBuffers(1, &sVbo);
    glBindVertexArray(sVao);
    glBindBuffer(GL_ARRAY_BUFFER, sVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(sVertices), NULL, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void *)offsetof(Vertex, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void *)offsetof(Vertex, u));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (const void *)offsetof(Vertex, colour));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void *)offsetof(Vertex, blend));
    glBindVertexArray(0);
    return true;
}

void AndroidC2D_Begin(unsigned fbo, int w, int h, float scale)
{
    if (!Ready())
        return;
    sW = w;
    sH = h;
    sScale = scale;
    sCount = 0;
    sTex = NULL;
    C2D_ViewReset();
    /* The shim's scissor belongs to whoever drew last: kept aside, off. */
    AndroidC3D_GetScissor(&sSavedScissorMode, sSavedScissor);
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, (GLsizei)(w * scale + 0.5f), (GLsizei)(h * scale + 0.5f));
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    sOn = true;
}

void AndroidC2D_End(void)
{
    if (!sOn)
        return;
    C2D_Flush();
    sOn = false;
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    C3D_SetScissor((GPU_SCISSORMODE)sSavedScissorMode, sSavedScissor[0], sSavedScissor[1], sSavedScissor[2],
                   sSavedScissor[3]);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    /* The shim's own idea of what is bound is stale now. */
    AndroidC3D_ResetState();
}

/* The shim's scissor, a screen target's (turned), on the picture. */
static void ApplyScissor(void)
{
    int mode;
    unsigned r[4];

    AndroidC3D_GetScissor(&mode, r);
    if (mode != GPU_SCISSOR_NORMAL)
    {
        glDisable(GL_SCISSOR_TEST);
        return;
    }
    {
        /* left = H - y1, top = W - x1, right = H - y0, bottom = W - x0. */
        float x0 = (float)sW - r[3], x1 = (float)sW - r[1], y0 = (float)sH - r[2], y1 = (float)sH - r[0];
        GLint gx0 = (GLint)floorf(x0 * sScale), gy0 = (GLint)floorf(y0 * sScale);
        GLint gx1 = (GLint)ceilf(x1 * sScale), gy1 = (GLint)ceilf(y1 * sScale);

        glEnable(GL_SCISSOR_TEST);
        glScissor(gx0, gy0, gx1 > gx0 ? gx1 - gx0 : 0, gy1 > gy0 ? gy1 - gy0 : 0);
    }
}

void C2D_Flush(void)
{
    if (!sOn || sCount == 0)
        return;
    glUseProgram(sProgram);
    glUniform2f(sUSize, (float)sW, (float)sH);
    glUniform1i(sUUseTex, sTex != NULL);
    glActiveTexture(GL_TEXTURE0);
    if (sTex)
    {
        GLuint gl = AndroidC3D_GLTexture(sTex);   /* uploaded, its filter and wrap applied */

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gl);
        glBindSampler(0, 0);
    }
    ApplyScissor();
    glBindVertexArray(sVao);
    glBindBuffer(GL_ARRAY_BUFFER, sVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(sCount * sizeof(Vertex)), sVertices);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)sCount);
    sCount = 0;
}

void C2D_ViewReset(void)
{
    Mtx_Identity(&sView);
    sViewSet = false;
}

void C2D_ViewSave(C3D_Mtx *matrix)
{
    if (!sViewSet)
        Mtx_Identity(&sView);
    *matrix = sView;
}

void C2D_ViewRestore(const C3D_Mtx *matrix)
{
    sView = *matrix;
    sViewSet = true;
}

/* A vertex through the view: citro2d's model-view, here only its 2D part. */
static void PutBlended(float x, float y, float u, float v, u32 colour, float blend)
{
    Vertex *o = &sVertices[sCount++];

    if (sViewSet)
    {
        o->x = sView.r[0].x * x + sView.r[0].y * y + sView.r[0].w;
        o->y = sView.r[1].x * x + sView.r[1].y * y + sView.r[1].w;
    }
    else
    {
        o->x = x;
        o->y = y;
    }
    o->u = u;
    o->v = v;
    o->colour = colour;
    o->blend = blend;
}

static void Put(float x, float y, float u, float v, u32 colour)
{
    PutBlended(x, y, u, v, colour, 1.0f);
}

/* Room for `n` more vertices drawn with `tex`. */
static bool Room(C3D_Tex *tex, unsigned n)
{
    if (!sOn)
        return false;
    if (tex != sTex || sCount + n > C2D_MAX_VERTICES)
    {
        C2D_Flush();
        sTex = tex;
    }
    return true;
}

bool C2D_DrawRectangle(float x, float y, float depth, float w, float h, u32 clr0, u32 clr1, u32 clr2, u32 clr3)
{
    (void)depth;
    if (!Room(NULL, 6))
        return false;
    /* clr0 top left, clr1 top right, clr2 bottom left, clr3 bottom right. */
    Put(x, y, 0, 0, clr0);
    Put(x + w, y, 0, 0, clr1);
    Put(x, y + h, 0, 0, clr2);
    Put(x + w, y, 0, 0, clr1);
    Put(x + w, y + h, 0, 0, clr3);
    Put(x, y + h, 0, 0, clr2);
    return true;
}

bool C2D_DrawTriangle(float x0, float y0, u32 clr0, float x1, float y1, u32 clr1, float x2, float y2, u32 clr2,
                      float depth)
{
    (void)depth;
    if (!Room(NULL, 3))
        return false;
    Put(x0, y0, 0, 0, clr0);
    Put(x1, y1, 0, 0, clr1);
    Put(x2, y2, 0, 0, clr2);
    return true;
}

/* An image's quad from its four corners (top left, top right, bottom left,
 * bottom right), its tint's corners in the same order. */
static bool ImageQuad(C2D_Image img, const float xy[4][2], const C2D_ImageTint *tint)
{
    const Tex3DS_SubTexture *s = img.subtex;
    const float uv[4][2] = {{s->left, s->top}, {s->right, s->top}, {s->left, s->bottom}, {s->right, s->bottom}};
    static const unsigned order[6] = {0, 1, 2, 1, 3, 2};

    if (img.tex == NULL || !Room(img.tex, 6))
        return false;
    for (unsigned i = 0; i < 6; ++i)
    {
        unsigned c = order[i];

        PutBlended(xy[c][0], xy[c][1], uv[c][0], uv[c][1], tint ? tint->corners[c].color : 0xFFFFFFFFu,
                   tint ? tint->corners[c].blend : 0.0f);
    }
    return true;
}

bool C2D_DrawImageAt(C2D_Image img, float x, float y, float depth, const C2D_ImageTint *tint, float scaleX,
                     float scaleY)
{
    const Tex3DS_SubTexture *s = img.subtex;
    float w, h;

    (void)depth;
    if (s == NULL)
        return false;
    w = s->width * scaleX;
    h = s->height * scaleY;
    {
        const float xy[4][2] = {{x, y}, {x + w, y}, {x, y + h}, {x + w, y + h}};

        return ImageQuad(img, xy, tint);
    }
}

bool C2D_DrawImageAtRotated(C2D_Image img, float x, float y, float depth, float angle, const C2D_ImageTint *tint,
                            float scaleX, float scaleY)
{
    const Tex3DS_SubTexture *s = img.subtex;
    float hw, hh, c = cosf(angle), n = sinf(angle);

    (void)depth;
    if (s == NULL)
        return false;
    /* A negative scale mirrors the image about its centre. */
    hw = s->width * scaleX * 0.5f;
    hh = s->height * scaleY * 0.5f;
    {
        const float corner[4][2] = {{-hw, -hh}, {hw, -hh}, {-hw, hh}, {hw, hh}};
        float xy[4][2];

        for (unsigned i = 0; i < 4; ++i)
        {
            xy[i][0] = x + corner[i][0] * c - corner[i][1] * n;
            xy[i][1] = y + corner[i][0] * n + corner[i][1] * c;
        }
        return ImageQuad(img, xy, tint);
    }
}

bool C2D_DrawLine(float x0, float y0, u32 clr0, float x1, float y1, u32 clr1, float thickness, float depth)
{
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy), nx, ny;

    (void)depth;
    if (len <= 0.0f || !Room(NULL, 6))
        return false;
    /* Half the thickness either side of the line. */
    nx = -dy / len * thickness * 0.5f;
    ny = dx / len * thickness * 0.5f;
    Put(x0 + nx, y0 + ny, 0, 0, clr0);
    Put(x1 + nx, y1 + ny, 0, 0, clr1);
    Put(x0 - nx, y0 - ny, 0, 0, clr0);
    Put(x1 + nx, y1 + ny, 0, 0, clr1);
    Put(x1 - nx, y1 - ny, 0, 0, clr1);
    Put(x0 - nx, y0 - ny, 0, 0, clr0);
    return true;
}

#define C2D_CIRCLE_STEPS 32u
bool C2D_DrawCircleSolid(float x, float y, float depth, float radius, u32 clr)
{
    (void)depth;
    if (!Room(NULL, 3 * C2D_CIRCLE_STEPS))
        return false;
    for (unsigned i = 0; i < C2D_CIRCLE_STEPS; ++i)
    {
        float a0 = (float)i * (6.2831853f / C2D_CIRCLE_STEPS), a1 = (float)(i + 1) * (6.2831853f / C2D_CIRCLE_STEPS);

        Put(x, y, 0, 0, clr);
        Put(x + cosf(a0) * radius, y + sinf(a0) * radius, 0, 0, clr);
        Put(x + cosf(a1) * radius, y + sinf(a1) * radius, 0, 0, clr);
    }
    return true;
}
