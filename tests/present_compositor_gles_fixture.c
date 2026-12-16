/* Public synthetic GLES3 test for POSITIONT -> backbuffer -> Android Present.
 * It contains no game assets, shaders, lifted code, or private diagnostics. */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <stdio.h>
#include <stdlib.h>

static const GLfloat top_half[] = {
    -0.5f,-0.5f,  7.5f,-0.5f, -0.5f, 3.5f,
     7.5f,-0.5f,  7.5f, 3.5f, -0.5f, 3.5f
};

static GLuint compile(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048] = {0};
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "SHADER_FAIL %s\n", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static GLuint link(const char *vs_source, const char *fs_source) {
    GLuint vs = compile(GL_VERTEX_SHADER, vs_source);
    GLuint fs = vs ? compile(GL_FRAGMENT_SHADER, fs_source) : 0;
    GLuint program = vs && fs ? glCreateProgram() : 0;
    if (program) {
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
        GLint ok = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[2048] = {0};
            glGetProgramInfoLog(program, sizeof(log), NULL, log);
            fprintf(stderr, "LINK_FAIL %s\n", log);
            glDeleteProgram(program);
            program = 0;
        }
    }
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return program;
}

static int lit(const GLubyte pixel[4]) {
    return pixel[0] || pixel[1] || pixel[2];
}

static int check_gl(const char *where) {
    GLenum error = glGetError();
    if (error == GL_NO_ERROR) return 1;
    fprintf(stderr, "GLES_FAIL %s error=0x%04x\n", where, error);
    return 0;
}

int main(void) {
    int result = 1;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    GLuint image = 0, framebuffer = 0, buffer = 0;
    GLuint position_program = 0, compositor_program = 0, vao = 0;

    PFNEGLGETPLATFORMDISPLAYEXTPROC get_platform_display =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    display = get_platform_display
        ? get_platform_display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL)
        : eglGetDisplay(EGL_DEFAULT_DISPLAY);
    EGLint major = 0, minor = 0;
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, &major, &minor) ||
        !eglBindAPI(EGL_OPENGL_ES_API)) {
        fprintf(stderr, "EGL_FAIL initialize\n");
        goto cleanup;
    }

    const EGLint config_attributes[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig config = NULL;
    EGLint count = 0;
    if (!eglChooseConfig(display, config_attributes, &config, 1, &count) || count != 1) {
        fprintf(stderr, "EGL_FAIL config\n");
        goto cleanup;
    }
    const EGLint context_attributes[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    const EGLint surface_attributes[] = { EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE };
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, context_attributes);
    surface = eglCreatePbufferSurface(display, config, surface_attributes);
    if (context == EGL_NO_CONTEXT || surface == EGL_NO_SURFACE ||
        !eglMakeCurrent(display, surface, surface, context)) {
        fprintf(stderr, "EGL_FAIL context_or_pbuffer\n");
        goto cleanup;
    }

    static const char position_vs[] =
        "#version 300 es\n"
        "layout(location=0) in vec2 position; uniform vec2 viewport_size;\n"
        "void main(){vec2 p=position+vec2(0.5);"
        "gl_Position=vec4(2.0*p.x/viewport_size.x-1.0,"
        "2.0*p.y/viewport_size.y-1.0,0.0,1.0);}\n";
    static const char white_fs[] =
        "#version 300 es\nprecision mediump float;\n"
        "out vec4 color; void main(){color=vec4(1.0);}\n";
    static const char compositor_vs[] =
        "#version 300 es\n"
        "void main(){vec2 p=vec2(gl_VertexID==1?3.0:-1.0,"
        "gl_VertexID==2?3.0:-1.0);gl_Position=vec4(p,0.0,1.0);}\n";
    /* Mirrors the pinned compositor's top-left pixel coordinates: scene row
       zero is stored at GL row zero and height-gl_FragCoord.y flips it once. */
    static const char compositor_fs[] =
        "#version 300 es\nprecision highp float;\n"
        "uniform sampler2D scene; uniform float height; uniform vec4 destination;\n"
        "out vec4 color; void main(){"
        "vec2 p=vec2(gl_FragCoord.x,height-gl_FragCoord.y);"
        "vec2 t=(p-destination.xy)/destination.zw;"
        "color=vec4(0.0,0.0,0.0,1.0);"
        "if(all(greaterThanEqual(t,vec2(0.0)))&&all(lessThan(t,vec2(1.0))))"
        "color=texture(scene,t);}\n";
    position_program = link(position_vs, white_fs);
    compositor_program = link(compositor_vs, compositor_fs);
    if (!position_program || !compositor_program) goto cleanup;

    glGenTextures(1, &image);
    glBindTexture(GL_TEXTURE_2D, image);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 8, 8, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, image, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "GLES_FAIL source_fbo_incomplete\n");
        goto cleanup;
    }
    glViewport(0, 0, 8, 8);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(position_program);
    glUniform2f(glGetUniformLocation(position_program, "viewport_size"), 8, 8);
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(top_half), top_half, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * (GLsizei)sizeof(GLfloat), NULL);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    GLubyte source_top[4], source_bottom[4];
    glReadPixels(4, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, source_top);
    glReadPixels(4, 6, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, source_bottom);
    if (!lit(source_top) || lit(source_bottom)) {
        fprintf(stderr, "PIXEL_FAIL positiont row convention top=%d bottom=%d\n",
                lit(source_top), lit(source_bottom));
        goto cleanup;
    }

    /* Exercise the ordinary D3D9 Present blit: flip the guest target into
       Android's top-left surface coordinates, then read the actual pbuffer. */
    glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, 16, 16);
    glClear(GL_COLOR_BUFFER_BIT);
    glBlitFramebuffer(0, 0, 8, 8, 0, 16, 8, 8,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    GLubyte blit_top[4], blit_bottom[4];
    glReadPixels(4, 14, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, blit_top);
    glReadPixels(4, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, blit_bottom);
    if (!lit(blit_top) || lit(blit_bottom)) {
        fprintf(stderr, "PIXEL_FAIL present_blit top=%d bottom=%d\n",
                lit(blit_top), lit(blit_bottom));
        goto cleanup;
    }
    if (!eglSwapBuffers(display, surface)) {
        fprintf(stderr, "EGL_FAIL swap_after_blit error=0x%04x\n", eglGetError());
        goto cleanup;
    }

    /* Exercise the shader compositor path used when gamma or its HUD is on. */
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(compositor_program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, image);
    glUniform1i(glGetUniformLocation(compositor_program, "scene"), 0);
    glUniform1f(glGetUniformLocation(compositor_program, "height"), 16.0f);
    glUniform4f(glGetUniformLocation(compositor_program, "destination"), 0, 0, 8, 8);
    glViewport(0, 0, 16, 16);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    GLubyte composite_top[4], composite_bottom[4];
    glReadPixels(4, 14, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, composite_top);
    glReadPixels(4, 4, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, composite_bottom);
    if (!lit(composite_top) || lit(composite_bottom) || !check_gl("compositor_readback")) {
        fprintf(stderr, "PIXEL_FAIL compositor top=%d bottom=%d\n",
                lit(composite_top), lit(composite_bottom));
        goto cleanup;
    }
    if (!eglSwapBuffers(display, surface)) {
        fprintf(stderr, "EGL_FAIL swap_after_compositor error=0x%04x\n", eglGetError());
        goto cleanup;
    }
    puts("PASS present_gles positiont=nonblack blit=top-left compositor=top-left egl_swaps=2");
    result = 0;

cleanup:
    if (buffer) glDeleteBuffers(1, &buffer);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (framebuffer) glDeleteFramebuffers(1, &framebuffer);
    if (image) glDeleteTextures(1, &image);
    if (position_program) glDeleteProgram(position_program);
    if (compositor_program) glDeleteProgram(compositor_program);
    if (display != EGL_NO_DISPLAY) {
        eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
        if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
        eglTerminate(display);
    }
    return result;
}
