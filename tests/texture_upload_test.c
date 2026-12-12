#include "aoe2hd/graphics/texture_upload.h"
#include <EGL/egl.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t scratch[64], palette[1024];

static void check(unsigned id, unsigned w, unsigned h, const uint8_t *data,
                  size_t size, size_t pitch, const uint8_t *expected) {
    memset(scratch, 0x7d, sizeof scratch);
    assert(upload_d3d_surface(id,w,h,data,size,pitch,palette,sizeof palette,
                              scratch,sizeof scratch,glPixelStorei)==GL_NO_ERROR);
    assert(scratch[4*w*h]==0x7d);
    uint8_t result[64]={0};
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,result);
    assert(glGetError()==GL_NO_ERROR && !memcmp(result,expected,4*w*h));
}

int main(void) {
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(eglInitialize(d,NULL,NULL));
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,
                    EGL_OPENGL_ES3_BIT,EGL_NONE};
    EGLConfig cfg;
    EGLint count;
    assert(eglChooseConfig(d,attrs,&cfg,1,&count) && count==1);
    EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    EGLContext c=eglCreateContext(d,cfg,EGL_NO_CONTEXT,ctx);
    EGLint dims[]={EGL_WIDTH,4,EGL_HEIGHT,6,EGL_NONE};
    EGLSurface s=eglCreatePbufferSurface(d,cfg,dims);
    assert(eglMakeCurrent(d,s,s,c));
    printf("GLES renderer: %s\n",glGetString(GL_RENDERER));
    GLuint tex,fb,pbo;
    glGenTextures(1,&tex);
    glBindTexture(GL_TEXTURE_2D,tex);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,4,6);
    glGenFramebuffers(1,&fb);
    glBindFramebuffer(GL_FRAMEBUFFER,fb);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    glGenBuffers(1,&pbo);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER,pbo);
    glPixelStorei(GL_UNPACK_ALIGNMENT,8);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,11);
    glPixelStorei(GL_UNPACK_SKIP_ROWS,3);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS,1);
    const uint8_t bgra[]={3,2,1,4,99,99,7,6,5,8};
    check(21,1,2,bgra,sizeof bgra,6,(uint8_t[]){1,2,3,4,5,6,7,8});
    check(22,1,1,bgra,4,4,(uint8_t[]){1,2,3,255});
    check(23,1,1,(uint8_t[]){0xe0,7},2,2,(uint8_t[]){0,255,0,255});
    memcpy(palette+1020,(uint8_t[]){20,40,60,80},4);
    check(41,1,1,(uint8_t[]){255},1,1,(uint8_t[]){20,40,60,80});
    check(40,1,1,(uint8_t[]){255,90},2,2,(uint8_t[]){20,40,60,90});
    const uint8_t dxt[20]={[1]=248,[12]=31};
    check(0x31545844,1,5,dxt,sizeof dxt,12,(uint8_t[]){
        255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,0,0,255,255});
    assert(upload_d3d_surface(21,1,2,bgra,9,6,NULL,0,scratch,64,glPixelStorei)==GL_INVALID_VALUE);
    assert(upload_d3d_surface(41,1,1,bgra,4,4,palette,1023,scratch,64,glPixelStorei)==GL_INVALID_VALUE);
    assert(upload_d3d_surface(21,1,2,bgra,10,SIZE_MAX,NULL,0,scratch,64,glPixelStorei)==GL_INVALID_VALUE);
    assert(upload_d3d_surface(21,1,1,bgra,4,4,NULL,0,scratch,3,glPixelStorei)==GL_INVALID_VALUE);
    assert(upload_d3d_surface(99,1,1,bgra,4,4,NULL,0,scratch,64,glPixelStorei)==GL_INVALID_ENUM);
    uint8_t large[20]={0};
    assert(upload_d3d_surface(21,5,1,large,20,20,NULL,0,scratch,64,glPixelStorei)==GL_INVALID_VALUE);
    GLint v;
    glGetIntegerv(GL_UNPACK_ALIGNMENT,&v); assert(v==8);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH,&v); assert(v==11);
    glGetIntegerv(GL_UNPACK_SKIP_ROWS,&v); assert(v==3);
    glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&v); assert(v==1);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&v); assert((GLuint)v==pbo);
    glDeleteBuffers(1,&pbo);
    glDeleteFramebuffers(1,&fb);
    glDeleteTextures(1,&tex);
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroySurface(d,s);
    eglDestroyContext(d,c);
    eglTerminate(d);
    return 0;
}
