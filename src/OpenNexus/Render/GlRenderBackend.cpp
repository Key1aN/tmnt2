#include "Render/GlRenderBackend.hpp"

#include <SDL3/SDL.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <unordered_map>

namespace opennexus {

namespace {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLboolean = unsigned char;
using GLchar = char;
using GLbitfield = unsigned int;
using GLfloat = float;
using GLsizeiptr = std::ptrdiff_t;

#if defined(_WIN32)
#define ONX_GLAPI __stdcall
#else
#define ONX_GLAPI
#endif

constexpr GLenum kGL_DEPTH_BUFFER_BIT = 0x00000100;
constexpr GLenum kGL_COLOR_BUFFER_BIT = 0x00004000;
constexpr GLenum kGL_LINES = 0x0001;
constexpr GLenum kGL_LINE_STRIP = 0x0003;
constexpr GLenum kGL_TRIANGLES = 0x0004;
constexpr GLenum kGL_TRIANGLE_STRIP = 0x0005;
constexpr GLenum kGL_TRIANGLE_FAN = 0x0006;
constexpr GLenum kGL_UNSIGNED_SHORT = 0x1403;
constexpr GLenum kGL_UNSIGNED_INT = 0x1405;
constexpr GLenum kGL_UNSIGNED_BYTE = 0x1401;
constexpr GLenum kGL_FLOAT = 0x1406;
constexpr GLenum kGL_RGBA = 0x1908;
constexpr GLenum kGL_DEPTH_TEST = 0x0B71;
constexpr GLenum kGL_CULL_FACE = 0x0B44;
constexpr GLenum kGL_BACK = 0x0405;
constexpr GLenum kGL_BLEND = 0x0BE2;
constexpr GLenum kGL_SRC_ALPHA = 0x0302;
constexpr GLenum kGL_ONE_MINUS_SRC_ALPHA = 0x0303;
constexpr GLenum kGL_TEXTURE_2D = 0x0DE1;
constexpr GLenum kGL_TEXTURE_MIN_FILTER = 0x2801;
constexpr GLenum kGL_TEXTURE_MAG_FILTER = 0x2800;
constexpr GLenum kGL_TEXTURE_WRAP_S = 0x2802;
constexpr GLenum kGL_TEXTURE_WRAP_T = 0x2803;
constexpr GLenum kGL_LINEAR = 0x2601;
constexpr GLenum kGL_NEAREST = 0x2600;
constexpr GLenum kGL_REPEAT = 0x2901;
constexpr GLenum kGL_CLAMP_TO_EDGE = 0x812F;
constexpr GLenum kGL_TEXTURE0 = 0x84C0;
constexpr GLenum kGL_ARRAY_BUFFER = 0x8892;
constexpr GLenum kGL_ELEMENT_ARRAY_BUFFER = 0x8893;
constexpr GLenum kGL_STATIC_DRAW = 0x88E4;
constexpr GLenum kGL_DYNAMIC_DRAW = 0x88E8;
constexpr GLenum kGL_FRAGMENT_SHADER = 0x8B30;
constexpr GLenum kGL_VERTEX_SHADER = 0x8B31;
constexpr GLenum kGL_COMPILE_STATUS = 0x8B81;
constexpr GLenum kGL_LINK_STATUS = 0x8B82;
constexpr GLenum kGL_RENDERER = 0x1F01;
constexpr GLenum kGL_FRAMEBUFFER = 0x8D40;
constexpr GLenum kGL_RENDERBUFFER = 0x8D41;
constexpr GLenum kGL_COLOR_ATTACHMENT0 = 0x8CE0;
constexpr GLenum kGL_DEPTH_ATTACHMENT = 0x8D00;
constexpr GLenum kGL_DEPTH_COMPONENT24 = 0x81A6;
constexpr GLenum kGL_RGBA8 = 0x8058;

struct GlProcs {
    const unsigned char* (ONX_GLAPI* GetString)(GLenum) = nullptr;
    void (ONX_GLAPI* Viewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (ONX_GLAPI* ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
    void (ONX_GLAPI* Clear)(GLbitfield) = nullptr;
    void (ONX_GLAPI* Enable)(GLenum) = nullptr;
    void (ONX_GLAPI* Disable)(GLenum) = nullptr;
    void (ONX_GLAPI* DepthMask)(GLboolean) = nullptr;
    void (ONX_GLAPI* CullFace)(GLenum) = nullptr;
    void (ONX_GLAPI* BlendFunc)(GLenum, GLenum) = nullptr;
    void (ONX_GLAPI* ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) = nullptr;
    void (ONX_GLAPI* GenTextures)(GLsizei, GLuint*) = nullptr;
    void (ONX_GLAPI* DeleteTextures)(GLsizei, const GLuint*) = nullptr;
    void (ONX_GLAPI* BindTexture)(GLenum, GLuint) = nullptr;
    void (ONX_GLAPI* ActiveTexture)(GLenum) = nullptr;
    void (ONX_GLAPI* TexParameteri)(GLenum, GLenum, GLint) = nullptr;
    void (ONX_GLAPI* TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = nullptr;
    void (ONX_GLAPI* TexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*) = nullptr;
    void (ONX_GLAPI* GenBuffers)(GLsizei, GLuint*) = nullptr;
    void (ONX_GLAPI* DeleteBuffers)(GLsizei, const GLuint*) = nullptr;
    void (ONX_GLAPI* BindBuffer)(GLenum, GLuint) = nullptr;
    void (ONX_GLAPI* BufferData)(GLenum, GLsizeiptr, const void*, GLenum) = nullptr;
    void (ONX_GLAPI* BufferSubData)(GLenum, GLsizeiptr, GLsizeiptr, const void*) = nullptr;
    void (ONX_GLAPI* GenVertexArrays)(GLsizei, GLuint*) = nullptr;
    void (ONX_GLAPI* DeleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
    void (ONX_GLAPI* BindVertexArray)(GLuint) = nullptr;
    void (ONX_GLAPI* EnableVertexAttribArray)(GLuint) = nullptr;
    void (ONX_GLAPI* VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
    GLuint (ONX_GLAPI* CreateShader)(GLenum) = nullptr;
    void (ONX_GLAPI* ShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
    void (ONX_GLAPI* CompileShader)(GLuint) = nullptr;
    void (ONX_GLAPI* GetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
    void (ONX_GLAPI* GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
    void (ONX_GLAPI* DeleteShader)(GLuint) = nullptr;
    GLuint (ONX_GLAPI* CreateProgram)() = nullptr;
    void (ONX_GLAPI* AttachShader)(GLuint, GLuint) = nullptr;
    void (ONX_GLAPI* LinkProgram)(GLuint) = nullptr;
    void (ONX_GLAPI* GetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
    void (ONX_GLAPI* DeleteProgram)(GLuint) = nullptr;
    void (ONX_GLAPI* UseProgram)(GLuint) = nullptr;
    GLint (ONX_GLAPI* GetUniformLocation)(GLuint, const GLchar*) = nullptr;
    void (ONX_GLAPI* Uniform1i)(GLint, GLint) = nullptr;
    void (ONX_GLAPI* Uniform1f)(GLint, GLfloat) = nullptr;
    void (ONX_GLAPI* Uniform3f)(GLint, GLfloat, GLfloat, GLfloat) = nullptr;
    void (ONX_GLAPI* Uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
    void (ONX_GLAPI* UniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*) = nullptr;
    void (ONX_GLAPI* DrawArrays)(GLenum, GLint, GLsizei) = nullptr;
    void (ONX_GLAPI* DrawElements)(GLenum, GLsizei, GLenum, const void*) = nullptr;
    void (ONX_GLAPI* GenFramebuffers)(GLsizei, GLuint*) = nullptr;
    void (ONX_GLAPI* DeleteFramebuffers)(GLsizei, const GLuint*) = nullptr;
    void (ONX_GLAPI* BindFramebuffer)(GLenum, GLuint) = nullptr;
    void (ONX_GLAPI* FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;
    void (ONX_GLAPI* GenRenderbuffers)(GLsizei, GLuint*) = nullptr;
    void (ONX_GLAPI* DeleteRenderbuffers)(GLsizei, const GLuint*) = nullptr;
    void (ONX_GLAPI* BindRenderbuffer)(GLenum, GLuint) = nullptr;
    void (ONX_GLAPI* RenderbufferStorage)(GLenum, GLenum, GLsizei, GLsizei) = nullptr;
    void (ONX_GLAPI* FramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint) = nullptr;

    template<typename T>
    bool Load(T& fn, const char* name) {
        fn = reinterpret_cast<T>(SDL_GL_GetProcAddress(name));
        return fn != nullptr;
    }

    bool LoadAll() {
        return Load(GetString, "glGetString") &&
               Load(Viewport, "glViewport") &&
               Load(ClearColor, "glClearColor") &&
               Load(Clear, "glClear") &&
               Load(Enable, "glEnable") &&
               Load(Disable, "glDisable") &&
               Load(DepthMask, "glDepthMask") &&
               Load(CullFace, "glCullFace") &&
               Load(BlendFunc, "glBlendFunc") &&
               Load(ReadPixels, "glReadPixels") &&
               Load(GenTextures, "glGenTextures") &&
               Load(DeleteTextures, "glDeleteTextures") &&
               Load(BindTexture, "glBindTexture") &&
               Load(ActiveTexture, "glActiveTexture") &&
               Load(TexParameteri, "glTexParameteri") &&
               Load(TexImage2D, "glTexImage2D") &&
               Load(TexSubImage2D, "glTexSubImage2D") &&
               Load(GenBuffers, "glGenBuffers") &&
               Load(DeleteBuffers, "glDeleteBuffers") &&
               Load(BindBuffer, "glBindBuffer") &&
               Load(BufferData, "glBufferData") &&
               Load(BufferSubData, "glBufferSubData") &&
               Load(GenVertexArrays, "glGenVertexArrays") &&
               Load(DeleteVertexArrays, "glDeleteVertexArrays") &&
               Load(BindVertexArray, "glBindVertexArray") &&
               Load(EnableVertexAttribArray, "glEnableVertexAttribArray") &&
               Load(VertexAttribPointer, "glVertexAttribPointer") &&
               Load(CreateShader, "glCreateShader") &&
               Load(ShaderSource, "glShaderSource") &&
               Load(CompileShader, "glCompileShader") &&
               Load(GetShaderiv, "glGetShaderiv") &&
               Load(GetShaderInfoLog, "glGetShaderInfoLog") &&
               Load(DeleteShader, "glDeleteShader") &&
               Load(CreateProgram, "glCreateProgram") &&
               Load(AttachShader, "glAttachShader") &&
               Load(LinkProgram, "glLinkProgram") &&
               Load(GetProgramiv, "glGetProgramiv") &&
               Load(DeleteProgram, "glDeleteProgram") &&
               Load(UseProgram, "glUseProgram") &&
               Load(GetUniformLocation, "glGetUniformLocation") &&
               Load(Uniform1i, "glUniform1i") &&
               Load(Uniform1f, "glUniform1f") &&
               Load(Uniform3f, "glUniform3f") &&
               Load(Uniform4f, "glUniform4f") &&
               Load(UniformMatrix4fv, "glUniformMatrix4fv") &&
               Load(DrawArrays, "glDrawArrays") &&
               Load(DrawElements, "glDrawElements") &&
               Load(GenFramebuffers, "glGenFramebuffers") &&
               Load(DeleteFramebuffers, "glDeleteFramebuffers") &&
               Load(BindFramebuffer, "glBindFramebuffer") &&
               Load(FramebufferTexture2D, "glFramebufferTexture2D") &&
               Load(GenRenderbuffers, "glGenRenderbuffers") &&
               Load(DeleteRenderbuffers, "glDeleteRenderbuffers") &&
               Load(BindRenderbuffer, "glBindRenderbuffer") &&
               Load(RenderbufferStorage, "glRenderbufferStorage") &&
               Load(FramebufferRenderbuffer, "glFramebufferRenderbuffer");
    }
};

constexpr const char* kMeshVertSrc =
#if defined(__ANDROID__)
    "#version 300 es\nprecision highp float;\n"
#else
    "#version 330 core\n"
#endif
    "layout(location=0) in vec3 aPos;\n"
    "layout(location=1) in vec3 aNormal;\n"
    "layout(location=2) in vec2 aUV;\n"
    "layout(location=3) in vec4 aColor;\n"
    "uniform mat4 uViewProj;\n"
    "uniform mat4 uModel;\n"
    "out vec3 vWorldPos;\n"
    "out vec3 vNormal;\n"
    "out vec2 vUV;\n"
    "out vec4 vColor;\n"
    "void main() {\n"
    "  vec4 wp = uModel * vec4(aPos, 1.0);\n"
    "  vWorldPos = wp.xyz;\n"
    "  vNormal = normalize(mat3(uModel) * aNormal);\n"
    "  vUV = aUV;\n"
    "  vColor = aColor;\n"
    "  gl_Position = uViewProj * wp;\n"
    "}\n";

constexpr const char* kMeshFragSrc =
#if defined(__ANDROID__)
    "#version 300 es\nprecision highp float;\n"
#else
    "#version 330 core\n"
#endif
    "in vec3 vWorldPos;\n"
    "in vec3 vNormal;\n"
    "in vec2 vUV;\n"
    "in vec4 vColor;\n"
    "uniform sampler2D uTex;\n"
    "uniform vec4 uTint;\n"
    "uniform vec3 uEyePos;\n"
    "uniform vec3 uKeyDir;\n"
    "uniform vec3 uKeyColor;\n"
    "uniform vec3 uSkyColor;\n"
    "uniform vec3 uGroundColor;\n"
    "uniform vec3 uFogColor;\n"
    "uniform float uFogDensity;\n"
    "uniform float uToonBands;\n"
    "uniform int uHemisphereEnabled;\n"
    "uniform int uRimEnabled;\n"
    "uniform int uFogEnabled;\n"
    "uniform int uToneMapAces;\n"
    "uniform int uAlphaTest;\n"
    "uniform float uAlphaRef;\n"
    "uniform float uEmissive;\n"
    "out vec4 fragColor;\n"
    "vec3 aces(vec3 x) {\n"
    "  return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14), 0.0, 1.0);\n"
    "}\n"
    "void main() {\n"
    "  vec4 albedo = texture(uTex, vUV) * vColor * uTint;\n"
    "  if (uAlphaTest == 1 && albedo.a < uAlphaRef) discard;\n"
    "  vec3 N = normalize(vNormal);\n"
    "  vec3 L = normalize(uKeyDir);\n"
    "  vec3 V = normalize(uEyePos - vWorldPos);\n"
    "  float ndl = max(dot(N, L), 0.0);\n"
    "  float bands = max(uToonBands, 2.0);\n"
    "  float cel = floor(ndl * bands + 0.35) / bands;\n"
    "  vec3 ambient = vec3(0.32);\n"
    "  if (uHemisphereEnabled == 1) {\n"
    "    ambient = mix(uGroundColor, uSkyColor, N.y * 0.5 + 0.5);\n"
    "  }\n"
    "  vec3 lit = albedo.rgb * (ambient + uKeyColor * cel);\n"
    "  if (uRimEnabled == 1) {\n"
    "    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);\n"
    "    lit += rim * 0.35 * uKeyColor;\n"
    "  }\n"
    "  lit += albedo.rgb * uEmissive;\n"
    "  if (uFogEnabled == 1) {\n"
    "    float d = length(uEyePos - vWorldPos);\n"
    "    float f = 1.0 - exp(-d * uFogDensity);\n"
    "    lit = mix(lit, uFogColor, clamp(f, 0.0, 1.0));\n"
    "  }\n"
    "  if (uToneMapAces == 1) lit = aces(lit);\n"
    "  fragColor = vec4(lit, albedo.a);\n"
    "}\n";

constexpr const char* kImVertSrc =
#if defined(__ANDROID__)
    "#version 300 es\nprecision highp float;\n"
#else
    "#version 330 core\n"
#endif
    "layout(location=0) in vec3 aPos;\n"
    "layout(location=1) in vec2 aUV;\n"
    "layout(location=2) in vec4 aColor;\n"
    "uniform mat4 uTransform;\n"
    "out vec2 vUV;\n"
    "out vec4 vColor;\n"
    "void main() {\n"
    "  vUV = aUV;\n"
    "  vColor = aColor;\n"
    "  gl_Position = uTransform * vec4(aPos, 1.0);\n"
    "}\n";

constexpr const char* kImFragSrc =
#if defined(__ANDROID__)
    "#version 300 es\nprecision highp float;\n"
#else
    "#version 330 core\n"
#endif
    "in vec2 vUV;\n"
    "in vec4 vColor;\n"
    "uniform sampler2D uTex;\n"
    "uniform int uAlphaTest;\n"
    "uniform float uAlphaRef;\n"
    "out vec4 fragColor;\n"
    "void main() {\n"
    "  vec4 c = texture(uTex, vUV) * vColor;\n"
    "  if (uAlphaTest == 1 && c.a < uAlphaRef) discard;\n"
    "  fragColor = c;\n"
    "}\n";

GLenum ToGlPrim(PrimType p) {
    switch (p) {
    case PrimType::Triangles:     return kGL_TRIANGLES;
    case PrimType::TriangleStrip: return kGL_TRIANGLE_STRIP;
    case PrimType::TriangleFan:   return kGL_TRIANGLE_FAN;
    case PrimType::Lines:         return kGL_LINES;
    case PrimType::LineStrip:     return kGL_LINE_STRIP;
    }
    return kGL_TRIANGLES;
}

void MakeOrtho(float out[16], float left, float right, float bottom, float top, float zNear, float zFar) {
    std::memset(out, 0, sizeof(float) * 16);
    out[0]  = 2.0f / (right - left);
    out[5]  = 2.0f / (top - bottom);
    out[10] = -2.0f / (zFar - zNear);
    out[12] = -(right + left) / (right - left);
    out[13] = -(top + bottom) / (top - bottom);
    out[14] = -(zFar + zNear) / (zFar - zNear);
    out[15] = 1.0f;
}

void MulMat4(float out[16], const float a[16], const float b[16]) {
    float r[16]{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            r[col * 4 + row] =
                a[0 * 4 + row] * b[col * 4 + 0] +
                a[1 * 4 + row] * b[col * 4 + 1] +
                a[2 * 4 + row] * b[col * 4 + 2] +
                a[3 * 4 + row] * b[col * 4 + 3];
        }
    }
    std::memcpy(out, r, sizeof(r));
}

class GlRenderBackend final : public IRenderBackend {
public:
    bool Initialize(
        SDL_Window* window,
        int width,
        int height,
        const GraphicsOptions& opts,
        std::string& outError) override {
        m_opts = opts;
        m_width = width > 0 ? width : 640;
        m_height = height > 0 ? height : 480;

        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            outError = std::string("SDL_InitSubSystem(VIDEO) failed: ") + SDL_GetError();
            return false;
        }

#if defined(__ANDROID__)
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

        if (window) {
            m_window = window;
            m_ownsWindow = false;
        } else {
            m_window = SDL_CreateWindow("OpenNexus GL Offscreen", m_width, m_height,
                                        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
            if (!m_window) {
                outError = std::string("Failed creating hidden GL window: ") + SDL_GetError();
                return false;
            }
            m_ownsWindow = true;
            m_offscreen = true;
        }

        m_glCtx = SDL_GL_CreateContext(m_window);
        if (!m_glCtx) {
            outError = std::string("SDL_GL_CreateContext failed: ") + SDL_GetError();
            Shutdown();
            return false;
        }
        SDL_GL_MakeCurrent(m_window, m_glCtx);
        SDL_GL_SetSwapInterval(opts.vsync ? 1 : 0);

        if (!m_gl.LoadAll()) {
            outError = "Failed loading OpenGL 3.3 / ES 3.0 entry points via SDL_GL_GetProcAddress.";
            Shutdown();
            return false;
        }

        if (const unsigned char* ren = m_gl.GetString(kGL_RENDERER)) {
            m_deviceName = reinterpret_cast<const char*>(ren);
        } else {
            m_deviceName = "OpenGL 3.3 / ES 3.0";
        }

        if (!CompileProgram(kMeshVertSrc, kMeshFragSrc, m_program, outError)) {
            Shutdown();
            return false;
        }
        if (!CompileProgram(kImVertSrc, kImFragSrc, m_imProgram, outError)) {
            Shutdown();
            return false;
        }

        m_gl.GenVertexArrays(1, &m_imVao);
        m_gl.GenBuffers(1, &m_imVbo);
        m_gl.GenBuffers(1, &m_imEbo);
        m_gl.BindVertexArray(m_imVao);
        m_gl.BindBuffer(kGL_ARRAY_BUFFER, m_imVbo);
        m_gl.BindBuffer(kGL_ELEMENT_ARRAY_BUFFER, m_imEbo);
        const GLsizei imStride = static_cast<GLsizei>(sizeof(Im2DVertex));
        m_gl.EnableVertexAttribArray(0);
        m_gl.VertexAttribPointer(0, 3, kGL_FLOAT, 0, imStride, reinterpret_cast<const void*>(offsetof(Im2DVertex, x)));
        m_gl.EnableVertexAttribArray(1);
        m_gl.VertexAttribPointer(1, 2, kGL_FLOAT, 0, imStride, reinterpret_cast<const void*>(offsetof(Im2DVertex, u)));
        m_gl.EnableVertexAttribArray(2);
        m_gl.VertexAttribPointer(2, 4, kGL_FLOAT, 0, imStride, reinterpret_cast<const void*>(offsetof(Im2DVertex, r)));
        m_gl.BindVertexArray(0);

        // Default 1x1 white texture
        TextureDesc white;
        white.width = 1;
        white.height = 1;
        white.rgbaPixels = {255, 255, 255, 255};
        m_defaultWhiteTex = CreateTexture(white);

        SceneLightState defaultLights{};
        defaultLights.keyDir[0] = 0.45f; defaultLights.keyDir[1] = 0.85f; defaultLights.keyDir[2] = 0.50f;
        defaultLights.keyColor[0] = 0.85f; defaultLights.keyColor[1] = 0.82f; defaultLights.keyColor[2] = 0.78f;
        defaultLights.skyColor[0] = 0.35f; defaultLights.skyColor[1] = 0.40f; defaultLights.skyColor[2] = 0.48f;
        defaultLights.groundColor[0] = 0.18f; defaultLights.groundColor[1] = 0.17f; defaultLights.groundColor[2] = 0.16f;
        defaultLights.fogDensity = 0.0f;
        ApplyLightUniforms(defaultLights);

        if (m_offscreen && !CreateOffscreenFbo(m_width, m_height)) {
            outError = "Failed creating offscreen OpenGL FBO.";
            Shutdown();
            return false;
        }

        m_gl.Enable(kGL_DEPTH_TEST);
        m_gl.Enable(kGL_BLEND);
        m_gl.BlendFunc(kGL_SRC_ALPHA, kGL_ONE_MINUS_SRC_ALPHA);
        m_initialized = true;
        return true;
    }

    void Shutdown() override {
        if (m_initialized) {
            for (auto& [_, m] : m_meshes) {
                m_gl.DeleteVertexArrays(1, &m.vao);
                m_gl.DeleteBuffers(1, &m.vbo);
                m_gl.DeleteBuffers(1, &m.ebo);
            }
            m_meshes.clear();
            for (auto& [_, tex] : m_textures) {
                m_gl.DeleteTextures(1, &tex);
            }
            m_textures.clear();
            if (m_imVao) { m_gl.DeleteVertexArrays(1, &m_imVao); m_imVao = 0; }
            if (m_imVbo) { m_gl.DeleteBuffers(1, &m_imVbo); m_imVbo = 0; }
            if (m_imEbo) { m_gl.DeleteBuffers(1, &m_imEbo); m_imEbo = 0; }
            if (m_imProgram) { m_gl.DeleteProgram(m_imProgram); m_imProgram = 0; }
            if (m_program) {
                m_gl.DeleteProgram(m_program);
                m_program = 0;
            }
            DestroyOffscreenFbo();
            m_initialized = false;
        }
        if (m_glCtx) {
            SDL_GL_DestroyContext(m_glCtx);
            m_glCtx = nullptr;
        }
        if (m_ownsWindow && m_window) {
            SDL_DestroyWindow(m_window);
            m_window = nullptr;
            m_ownsWindow = false;
        }
    }

    void Resize(int width, int height) override {
        m_width = width > 0 ? width : 1;
        m_height = height > 0 ? height : 1;
        if (m_offscreen && m_initialized) {
            DestroyOffscreenFbo();
            CreateOffscreenFbo(m_width, m_height);
        }
    }

    void ApplyOptions(const GraphicsOptions& opts) override {
        m_opts = opts;
        if (m_glCtx) SDL_GL_SetSwapInterval(opts.vsync ? 1 : 0);
    }

    TextureHandle CreateTexture(const TextureDesc& desc) override {
        if (!m_gl.GenTextures) return 0;
        GLuint id = 0;
        m_gl.GenTextures(1, &id);
        m_gl.BindTexture(kGL_TEXTURE_2D, id);
        const GLint filter = desc.linearFilter ? static_cast<GLint>(kGL_LINEAR) : static_cast<GLint>(kGL_NEAREST);
        const GLint wrap = desc.clampToEdge ? static_cast<GLint>(kGL_CLAMP_TO_EDGE) : static_cast<GLint>(kGL_REPEAT);
        m_gl.TexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_MIN_FILTER, filter);
        m_gl.TexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_MAG_FILTER, filter);
        m_gl.TexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_WRAP_S, wrap);
        m_gl.TexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_WRAP_T, wrap);
        m_gl.TexImage2D(kGL_TEXTURE_2D, 0, static_cast<GLint>(kGL_RGBA8),
                        desc.width, desc.height, 0, kGL_RGBA, kGL_UNSIGNED_BYTE,
                        desc.rgbaPixels.empty() ? nullptr : desc.rgbaPixels.data());
        const TextureHandle h = m_nextHandle++;
        m_textures[h] = id;
        return h;
    }

    void UpdateTextureRGBA(TextureHandle handle, int width, int height, const uint8_t* rgbaPixels) override {
        if (!rgbaPixels || width <= 0 || height <= 0) return;
        auto it = m_textures.find(handle);
        if (it == m_textures.end()) return;
        m_gl.BindTexture(kGL_TEXTURE_2D, it->second);
        m_gl.TexImage2D(kGL_TEXTURE_2D, 0, static_cast<GLint>(kGL_RGBA8),
                        width, height, 0, kGL_RGBA, kGL_UNSIGNED_BYTE, rgbaPixels);
    }

    void DestroyTexture(TextureHandle handle) override {
        if (auto it = m_textures.find(handle); it != m_textures.end()) {
            m_gl.DeleteTextures(1, &it->second);
            m_textures.erase(it);
        }
    }

    MeshHandle CreateMesh(const MeshDesc& desc) override {
        if (desc.vertices.empty() || desc.indices.empty()) return 0;
        GpuMesh m{};
        m.vertexCount = static_cast<std::size_t>(desc.vertices.size());
        m.indexCount = static_cast<GLsizei>(desc.indices.size());
        m_gl.GenVertexArrays(1, &m.vao);
        m_gl.GenBuffers(1, &m.vbo);
        m_gl.GenBuffers(1, &m.ebo);

        m_gl.BindVertexArray(m.vao);
        m_gl.BindBuffer(kGL_ARRAY_BUFFER, m.vbo);
        m_gl.BufferData(kGL_ARRAY_BUFFER,
                        static_cast<GLsizeiptr>(desc.vertices.size() * sizeof(VertexPNUC)),
                        desc.vertices.data(), kGL_DYNAMIC_DRAW);
        m_gl.BindBuffer(kGL_ELEMENT_ARRAY_BUFFER, m.ebo);
        m_gl.BufferData(kGL_ELEMENT_ARRAY_BUFFER,
                        static_cast<GLsizeiptr>(desc.indices.size() * sizeof(uint32_t)),
                        desc.indices.data(), kGL_STATIC_DRAW);

        const GLsizei stride = static_cast<GLsizei>(sizeof(VertexPNUC));
        m_gl.EnableVertexAttribArray(0);
        m_gl.VertexAttribPointer(0, 3, kGL_FLOAT, 0, stride, reinterpret_cast<const void*>(offsetof(VertexPNUC, pos)));
        m_gl.EnableVertexAttribArray(1);
        m_gl.VertexAttribPointer(1, 3, kGL_FLOAT, 0, stride, reinterpret_cast<const void*>(offsetof(VertexPNUC, normal)));
        m_gl.EnableVertexAttribArray(2);
        m_gl.VertexAttribPointer(2, 2, kGL_FLOAT, 0, stride, reinterpret_cast<const void*>(offsetof(VertexPNUC, uv)));
        m_gl.EnableVertexAttribArray(3);
        m_gl.VertexAttribPointer(3, 4, kGL_FLOAT, 0, stride, reinterpret_cast<const void*>(offsetof(VertexPNUC, color)));

        m_gl.BindVertexArray(0);
        const MeshHandle h = m_nextHandle++;
        m_meshes[h] = m;
        return h;
    }

    void UpdateMeshVertices(MeshHandle handle, const std::vector<VertexPNUC>& vertices) override {
        auto it = m_meshes.find(handle);
        if (it == m_meshes.end() || vertices.empty()) return;
        m_gl.BindBuffer(kGL_ARRAY_BUFFER, it->second.vbo);
        if (vertices.size() == it->second.vertexCount) {
            m_gl.BufferSubData(kGL_ARRAY_BUFFER, 0,
                               static_cast<GLsizeiptr>(vertices.size() * sizeof(VertexPNUC)),
                               vertices.data());
        } else {
            m_gl.BufferData(kGL_ARRAY_BUFFER,
                            static_cast<GLsizeiptr>(vertices.size() * sizeof(VertexPNUC)),
                            vertices.data(), kGL_DYNAMIC_DRAW);
            it->second.vertexCount = vertices.size();
        }
    }

    void DestroyMesh(MeshHandle handle) override {
        if (auto it = m_meshes.find(handle); it != m_meshes.end()) {
            m_gl.DeleteVertexArrays(1, &it->second.vao);
            m_gl.DeleteBuffers(1, &it->second.vbo);
            m_gl.DeleteBuffers(1, &it->second.ebo);
            m_meshes.erase(it);
        }
    }

    void SetPipelineState(const RenderPipelineState& state) override {
        m_pipeState = state;
        if (state.depthTest) m_gl.Enable(kGL_DEPTH_TEST); else m_gl.Disable(kGL_DEPTH_TEST);
        m_gl.DepthMask(state.depthWrite ? 1 : 0);
        if (state.blend) {
            m_gl.Enable(kGL_BLEND);
            m_gl.BlendFunc(state.srcBlend, state.dstBlend);
        } else {
            m_gl.Disable(kGL_BLEND);
        }
        if (state.cullBack) {
            m_gl.Enable(kGL_CULL_FACE);
            m_gl.CullFace(kGL_BACK);
        } else {
            m_gl.Disable(kGL_CULL_FACE);
        }
    }

    void SetViewport(int x, int y, int width, int height) override {
        if (m_initialized) m_gl.Viewport(x, y, width, height);
    }

    void ClearBuffers(bool color, bool depth, const float rgba[4]) override {
        if (!m_initialized) return;
        if (m_offscreen) m_gl.BindFramebuffer(kGL_FRAMEBUFFER, m_fbo);
        GLbitfield mask = 0;
        if (color) {
            if (rgba) m_gl.ClearColor(rgba[0], rgba[1], rgba[2], rgba[3]);
            mask |= kGL_COLOR_BUFFER_BIT;
        }
        if (depth) {
            m_gl.DepthMask(1);
            mask |= kGL_DEPTH_BUFFER_BIT;
        }
        if (mask) m_gl.Clear(mask);
    }

    void SetCameraMatrices(const CameraState& camera) override {
        m_camera = camera;
        if (!m_initialized) return;
        m_gl.UseProgram(m_program);
        if (m_pipeState.depthTest) m_gl.Enable(kGL_DEPTH_TEST); else m_gl.Disable(kGL_DEPTH_TEST);
        m_gl.UniformMatrix4fv(m_gl.GetUniformLocation(m_program, "uViewProj"), 1, 0, camera.viewProj);
        m_gl.Uniform3f(m_gl.GetUniformLocation(m_program, "uEyePos"), camera.eyePos[0], camera.eyePos[1], camera.eyePos[2]);
    }

    void ApplyLightUniforms(const SceneLightState& lights) {
        m_gl.UseProgram(m_program);
        m_gl.Uniform3f(m_gl.GetUniformLocation(m_program, "uKeyDir"), lights.keyDir[0], lights.keyDir[1], lights.keyDir[2]);
        m_gl.Uniform3f(m_gl.GetUniformLocation(m_program, "uKeyColor"), lights.keyColor[0], lights.keyColor[1], lights.keyColor[2]);
        m_gl.Uniform3f(m_gl.GetUniformLocation(m_program, "uSkyColor"), lights.skyColor[0], lights.skyColor[1], lights.skyColor[2]);
        m_gl.Uniform3f(m_gl.GetUniformLocation(m_program, "uGroundColor"), lights.groundColor[0], lights.groundColor[1], lights.groundColor[2]);
        m_gl.Uniform3f(m_gl.GetUniformLocation(m_program, "uFogColor"), lights.fogColor[0], lights.fogColor[1], lights.fogColor[2]);
        m_gl.Uniform1f(m_gl.GetUniformLocation(m_program, "uFogDensity"), lights.fogDensity);
        m_gl.Uniform1f(m_gl.GetUniformLocation(m_program, "uToonBands"), static_cast<float>(m_opts.advanced.toonBands));
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_program, "uHemisphereEnabled"), m_opts.advanced.hemisphereBounceLighting ? 1 : 0);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_program, "uRimEnabled"), m_opts.advanced.fresnelRimLighting ? 1 : 0);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_program, "uFogEnabled"), m_opts.advanced.atmosphericHeightFog ? 1 : 0);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_program, "uToneMapAces"), m_opts.advanced.toneMap == ToneMapMode::ACES ? 1 : 0);
    }

    void BeginFrame(const CameraState& camera, const SceneLightState& lights, const float clearRgba[4]) override {
        m_stats = FrameStats{};
        m_camera = camera;
        if (m_offscreen) m_gl.BindFramebuffer(kGL_FRAMEBUFFER, m_fbo);
        m_gl.Viewport(0, 0, m_width, m_height);
        m_gl.ClearColor(clearRgba[0], clearRgba[1], clearRgba[2], clearRgba[3]);
        m_gl.Clear(kGL_COLOR_BUFFER_BIT | kGL_DEPTH_BUFFER_BIT);
        m_gl.UseProgram(m_program);
        if (m_pipeState.depthTest) m_gl.Enable(kGL_DEPTH_TEST); else m_gl.Disable(kGL_DEPTH_TEST);

        m_gl.UniformMatrix4fv(m_gl.GetUniformLocation(m_program, "uViewProj"), 1, 0, camera.viewProj);
        m_gl.Uniform3f(m_gl.GetUniformLocation(m_program, "uEyePos"), camera.eyePos[0], camera.eyePos[1], camera.eyePos[2]);
        ApplyLightUniforms(lights);
    }

    void DrawMesh(const DrawMeshCmd& cmd) override {
        auto it = m_meshes.find(cmd.mesh);
        if (it == m_meshes.end()) return;

        m_gl.UseProgram(m_program);
        if (m_pipeState.depthTest) m_gl.Enable(kGL_DEPTH_TEST); else m_gl.Disable(kGL_DEPTH_TEST);
        GLuint texId = 0;
        if (auto tit = m_textures.find(cmd.texture ? cmd.texture : m_defaultWhiteTex); tit != m_textures.end()) {
            texId = tit->second;
        }
        m_gl.ActiveTexture(kGL_TEXTURE0);
        m_gl.BindTexture(kGL_TEXTURE_2D, texId);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_program, "uTex"), 0);
        m_gl.UniformMatrix4fv(m_gl.GetUniformLocation(m_program, "uModel"), 1, 0, cmd.modelMatrix);
        m_gl.Uniform4f(m_gl.GetUniformLocation(m_program, "uTint"),
                       cmd.tintRgba[0], cmd.tintRgba[1], cmd.tintRgba[2], cmd.tintRgba[3]);
        m_gl.Uniform1f(m_gl.GetUniformLocation(m_program, "uEmissive"),
                       m_opts.advanced.emissiveGlow ? cmd.emissive : 0.0f);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_program, "uAlphaTest"),
                       (cmd.alphaTest || m_pipeState.alphaTest) ? 1 : 0);
        m_gl.Uniform1f(m_gl.GetUniformLocation(m_program, "uAlphaRef"), m_pipeState.alphaRef);

        m_gl.BindVertexArray(it->second.vao);
        m_gl.DrawElements(kGL_TRIANGLES, it->second.indexCount, kGL_UNSIGNED_INT, nullptr);
        m_gl.BindVertexArray(0);

        ++m_stats.drawCalls3D;
        m_stats.triangles += static_cast<uint32_t>(it->second.indexCount / 3);
    }

    void DrawQuad2D(const DrawQuad2DCmd& cmd) override {
        if (!m_initialized) return;
        const float r = cmd.colorRgba[0], g = cmd.colorRgba[1], b = cmd.colorRgba[2], a = cmd.colorRgba[3];
        const Im2DVertex verts[4] = {
            { cmd.x,         cmd.y,         0.0f, cmd.u0, cmd.v0, r, g, b, a },
            { cmd.x + cmd.w, cmd.y,         0.0f, cmd.u1, cmd.v0, r, g, b, a },
            { cmd.x + cmd.w, cmd.y + cmd.h, 0.0f, cmd.u1, cmd.v1, r, g, b, a },
            { cmd.x,         cmd.y + cmd.h, 0.0f, cmd.u0, cmd.v1, r, g, b, a },
        };
        const uint16_t idx[6] = { 0, 1, 2, 0, 2, 3 };
        DrawIm2D(PrimType::Triangles, verts, 4, idx, 6, cmd.texture);
    }

    void DrawIm2D(
        PrimType prim,
        const Im2DVertex* verts,
        uint32_t vertCount,
        const uint16_t* indices,
        uint32_t indexCount,
        TextureHandle texture) override {
        if (!m_initialized || !verts || vertCount == 0) return;

        float ortho[16]{};
        MakeOrtho(ortho, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, -1.0f, 1.0f);

        m_gl.UseProgram(m_imProgram);
        m_gl.Disable(kGL_DEPTH_TEST);
        m_gl.Disable(kGL_CULL_FACE);
        m_gl.Enable(kGL_BLEND);
        m_gl.BlendFunc(kGL_SRC_ALPHA, kGL_ONE_MINUS_SRC_ALPHA);
        m_gl.UniformMatrix4fv(m_gl.GetUniformLocation(m_imProgram, "uTransform"), 1, 0, ortho);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_imProgram, "uAlphaTest"), 0);
        m_gl.Uniform1f(m_gl.GetUniformLocation(m_imProgram, "uAlphaRef"), 0.0f);

        GLuint texId = 0;
        if (auto tit = m_textures.find(texture ? texture : m_defaultWhiteTex); tit != m_textures.end()) {
            texId = tit->second;
        }
        m_gl.ActiveTexture(kGL_TEXTURE0);
        m_gl.BindTexture(kGL_TEXTURE_2D, texId);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_imProgram, "uTex"), 0);

        m_gl.BindVertexArray(m_imVao);
        m_gl.BindBuffer(kGL_ARRAY_BUFFER, m_imVbo);
        m_gl.BufferData(kGL_ARRAY_BUFFER,
                        static_cast<GLsizeiptr>(vertCount * sizeof(Im2DVertex)),
                        verts, kGL_DYNAMIC_DRAW);
        if (indices && indexCount > 0) {
            m_gl.BindBuffer(kGL_ELEMENT_ARRAY_BUFFER, m_imEbo);
            m_gl.BufferData(kGL_ELEMENT_ARRAY_BUFFER,
                            static_cast<GLsizeiptr>(indexCount * sizeof(uint16_t)),
                            indices, kGL_DYNAMIC_DRAW);
            m_gl.DrawElements(ToGlPrim(prim), static_cast<GLsizei>(indexCount), kGL_UNSIGNED_SHORT, nullptr);
            m_stats.triangles += indexCount / 3;
        } else {
            m_gl.DrawArrays(ToGlPrim(prim), 0, static_cast<GLsizei>(vertCount));
            m_stats.triangles += vertCount / 3;
        }
        m_gl.BindVertexArray(0);
        ++m_stats.drawCalls2D;
    }

    void DrawIm3D(
        PrimType prim,
        const Im3DVertex* verts,
        uint32_t vertCount,
        const uint16_t* indices,
        uint32_t indexCount,
        const float modelMatrix[16],
        TextureHandle texture) override {
        if (!m_initialized || !verts || vertCount == 0) return;

        float mvp[16]{};
        if (modelMatrix) {
            MulMat4(mvp, m_camera.viewProj, modelMatrix);
        } else {
            std::memcpy(mvp, m_camera.viewProj, sizeof(mvp));
        }

        m_gl.UseProgram(m_imProgram);
        m_gl.UniformMatrix4fv(m_gl.GetUniformLocation(m_imProgram, "uTransform"), 1, 0, mvp);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_imProgram, "uAlphaTest"), m_pipeState.alphaTest ? 1 : 0);
        m_gl.Uniform1f(m_gl.GetUniformLocation(m_imProgram, "uAlphaRef"), m_pipeState.alphaRef);

        GLuint texId = 0;
        if (auto tit = m_textures.find(texture ? texture : m_defaultWhiteTex); tit != m_textures.end()) {
            texId = tit->second;
        }
        m_gl.ActiveTexture(kGL_TEXTURE0);
        m_gl.BindTexture(kGL_TEXTURE_2D, texId);
        m_gl.Uniform1i(m_gl.GetUniformLocation(m_imProgram, "uTex"), 0);

        m_gl.BindVertexArray(m_imVao);
        m_gl.BindBuffer(kGL_ARRAY_BUFFER, m_imVbo);
        m_gl.BufferData(kGL_ARRAY_BUFFER,
                        static_cast<GLsizeiptr>(vertCount * sizeof(Im3DVertex)),
                        verts, kGL_DYNAMIC_DRAW);
        if (indices && indexCount > 0) {
            m_gl.BindBuffer(kGL_ELEMENT_ARRAY_BUFFER, m_imEbo);
            m_gl.BufferData(kGL_ELEMENT_ARRAY_BUFFER,
                            static_cast<GLsizeiptr>(indexCount * sizeof(uint16_t)),
                            indices, kGL_DYNAMIC_DRAW);
            m_gl.DrawElements(ToGlPrim(prim), static_cast<GLsizei>(indexCount), kGL_UNSIGNED_SHORT, nullptr);
            m_stats.triangles += indexCount / 3;
        } else {
            m_gl.DrawArrays(ToGlPrim(prim), 0, static_cast<GLsizei>(vertCount));
            m_stats.triangles += vertCount / 3;
        }
        m_gl.BindVertexArray(0);
        ++m_stats.drawCalls3D;
    }

    int Width() const override { return m_width; }
    int Height() const override { return m_height; }
    TextureHandle DefaultWhiteTexture() const override { return m_defaultWhiteTex; }

    void EndFrame() override {
        if (!m_offscreen && m_window) {
            SDL_GL_SwapWindow(m_window);
        }
    }

    bool ReadbackFramebufferRGBA(std::vector<uint8_t>& outRgba, int& outW, int& outH) override {
        if (!m_initialized) return false;
        outW = m_width;
        outH = m_height;
        outRgba.resize(static_cast<std::size_t>(m_width * m_height * 4));
        if (m_offscreen) m_gl.BindFramebuffer(kGL_FRAMEBUFFER, m_fbo);
        m_gl.ReadPixels(0, 0, m_width, m_height, kGL_RGBA, kGL_UNSIGNED_BYTE, outRgba.data());
        return true;
    }

    BackendKind Kind() const override { return BackendKind::OpenGL; }
    std::string DeviceName() const override { return m_deviceName; }
    FrameStats LastStats() const override { return m_stats; }

private:
    struct GpuMesh {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        std::size_t vertexCount = 0;
        GLsizei indexCount = 0;
    };

    bool CompileProgram(const char* vsSrc, const char* fsSrc, GLuint& outProg, std::string& outError) {
        auto compile = [&](GLenum type, const char* src, GLuint& outShader) -> bool {
            outShader = m_gl.CreateShader(type);
            m_gl.ShaderSource(outShader, 1, &src, nullptr);
            m_gl.CompileShader(outShader);
            GLint ok = 0;
            m_gl.GetShaderiv(outShader, kGL_COMPILE_STATUS, &ok);
            if (!ok) {
                char log[1024]{};
                m_gl.GetShaderInfoLog(outShader, sizeof(log) - 1, nullptr, log);
                outError = std::string("GLSL compile error: ") + log;
                m_gl.DeleteShader(outShader);
                outShader = 0;
                return false;
            }
            return true;
        };

        GLuint vs = 0, fs = 0;
        if (!compile(kGL_VERTEX_SHADER, vsSrc, vs)) return false;
        if (!compile(kGL_FRAGMENT_SHADER, fsSrc, fs)) {
            m_gl.DeleteShader(vs);
            return false;
        }
        outProg = m_gl.CreateProgram();
        m_gl.AttachShader(outProg, vs);
        m_gl.AttachShader(outProg, fs);
        m_gl.LinkProgram(outProg);
        m_gl.DeleteShader(vs);
        m_gl.DeleteShader(fs);
        GLint ok = 0;
        m_gl.GetProgramiv(outProg, kGL_LINK_STATUS, &ok);
        if (!ok) {
            outError = "GLSL program link failed.";
            m_gl.DeleteProgram(outProg);
            outProg = 0;
            return false;
        }
        return true;
    }

    bool CreateOffscreenFbo(int w, int h) {
        m_gl.GenFramebuffers(1, &m_fbo);
        m_gl.BindFramebuffer(kGL_FRAMEBUFFER, m_fbo);

        m_gl.GenTextures(1, &m_fboColor);
        m_gl.BindTexture(kGL_TEXTURE_2D, m_fboColor);
        m_gl.TexImage2D(kGL_TEXTURE_2D, 0, static_cast<GLint>(kGL_RGBA8), w, h, 0, kGL_RGBA, kGL_UNSIGNED_BYTE, nullptr);
        m_gl.TexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_MIN_FILTER, static_cast<GLint>(kGL_LINEAR));
        m_gl.TexParameteri(kGL_TEXTURE_2D, kGL_TEXTURE_MAG_FILTER, static_cast<GLint>(kGL_LINEAR));
        m_gl.FramebufferTexture2D(kGL_FRAMEBUFFER, kGL_COLOR_ATTACHMENT0, kGL_TEXTURE_2D, m_fboColor, 0);

        m_gl.GenRenderbuffers(1, &m_fboDepth);
        m_gl.BindRenderbuffer(kGL_RENDERBUFFER, m_fboDepth);
        m_gl.RenderbufferStorage(kGL_RENDERBUFFER, kGL_DEPTH_COMPONENT24, w, h);
        m_gl.FramebufferRenderbuffer(kGL_FRAMEBUFFER, kGL_DEPTH_ATTACHMENT, kGL_RENDERBUFFER, m_fboDepth);
        return true;
    }

    void DestroyOffscreenFbo() {
        if (m_fboDepth) { m_gl.DeleteRenderbuffers(1, &m_fboDepth); m_fboDepth = 0; }
        if (m_fboColor) { m_gl.DeleteTextures(1, &m_fboColor); m_fboColor = 0; }
        if (m_fbo) { m_gl.DeleteFramebuffers(1, &m_fbo); m_fbo = 0; }
    }

    GlProcs m_gl{};
    SDL_Window* m_window = nullptr;
    SDL_GLContext m_glCtx = nullptr;
    bool m_ownsWindow = false;
    bool m_offscreen = false;
    bool m_initialized = false;
    int m_width = 640;
    int m_height = 480;
    GraphicsOptions m_opts{};
    std::string m_deviceName;
    GLuint m_program = 0;
    GLuint m_imProgram = 0;
    GLuint m_imVao = 0;
    GLuint m_imVbo = 0;
    GLuint m_imEbo = 0;
    GLuint m_fbo = 0;
    GLuint m_fboColor = 0;
    GLuint m_fboDepth = 0;
    RenderPipelineState m_pipeState{};
    CameraState m_camera{};
    TextureHandle m_defaultWhiteTex = 0;
    TextureHandle m_nextHandle = 1;
    std::unordered_map<TextureHandle, GLuint> m_textures;
    std::unordered_map<MeshHandle, GpuMesh> m_meshes;
    FrameStats m_stats{};
};

} // namespace

std::unique_ptr<IRenderBackend> CreateGlRenderBackend() {
    return std::make_unique<GlRenderBackend>();
}

} // namespace opennexus
