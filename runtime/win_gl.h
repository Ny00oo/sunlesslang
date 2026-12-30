// Private WGL backend for winhost.c. A child owns the immutable pixel format:
// an unsuccessful probe can be discarded without changing the GDI window.
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/wglext.h>

#define GL_FUNCTIONS(X) \
 X(CREATEPROGRAM,CreateProgram) X(CREATESHADER,CreateShader) \
 X(SHADERSOURCE,ShaderSource) X(COMPILESHADER,CompileShader) \
 X(GETSHADERIV,GetShaderiv) X(ATTACHSHADER,AttachShader) \
 X(DELETESHADER,DeleteShader) X(LINKPROGRAM,LinkProgram) \
 X(GETPROGRAMIV,GetProgramiv) X(USEPROGRAM,UseProgram) \
 X(GENVERTEXARRAYS,GenVertexArrays) X(BINDVERTEXARRAY,BindVertexArray) \
 X(GETUNIFORMLOCATION,GetUniformLocation) X(UNIFORM3I,Uniform3i) \
 X(UNIFORM3F,Uniform3f) X(UNIFORM3FV,Uniform3fv) X(GENFRAMEBUFFERS,GenFramebuffers) \
 X(BINDFRAMEBUFFER,BindFramebuffer) X(FRAMEBUFFERTEXTURE2D,FramebufferTexture2D) \
 X(CHECKFRAMEBUFFERSTATUS,CheckFramebufferStatus) X(BLITFRAMEBUFFER,BlitFramebuffer)

static struct {
    HWND window;
    HDC dc;
    HGLRC context;
    GLuint texture,canvas,program;
    GLint disk,color,points;
    bool gpu_dirty,cpu_dirty;
#define FIELD(type,name) PFNGL##type##PROC name;
    GL_FUNCTIONS(FIELD)
#undef FIELD
} gpu;

static void gl_close(void){
    if(gpu.context){
        wglMakeCurrent(NULL,NULL);
        // All names are private to this unshared context.
        wglDeleteContext(gpu.context);
    }
    if(gpu.dc) ReleaseDC(gpu.window,gpu.dc);
    if(gpu.window&&IsWindow(gpu.window)) DestroyWindow(gpu.window);
    memset(&gpu,0,sizeof gpu);
}

static bool gl_entry(const char *name,void *out){
    PROC p=wglGetProcAddress(name);
    if((uintptr_t)p<=3||(uintptr_t)p==UINTPTR_MAX) return false;
    memcpy(out,&p,sizeof p);
    return true;
}

static bool gl_shader(GLenum kind,const char *source){
    GLuint shader=gpu.CreateShader(kind);
    GLint ok=0;
    gpu.ShaderSource(shader,1,&source,NULL);
    gpu.CompileShader(shader);
    gpu.GetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(ok) gpu.AttachShader(gpu.program,shader);
    gpu.DeleteShader(shader);
    return ok!=0;
}

static bool gl_pipeline(void){
#define LOAD(type,name) if(!gl_entry("gl" #name,&gpu.name)) return false;
    GL_FUNCTIONS(LOAD)
#undef LOAD
    GLuint vao;
    gpu.GenVertexArrays(1,&vao);
    gpu.BindVertexArray(vao);
    gpu.program=gpu.CreateProgram();
    if(!gl_shader(GL_VERTEX_SHADER,
        "#version 330 core\n"
        "uniform ivec3 disk; uniform vec3 points[3]; out float invZ;"
        "void main(){ invZ=0.; if(disk.z==-2){vec3 a=points[gl_VertexID]; invZ=a.z;"
        "gl_Position=vec4(a.xy/vec2(300.,200.)-1.,0.,1.);return;} vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);"
        "gl_Position=vec4(p*2.-1.,0.,1.); }")||
       !gl_shader(GL_FRAGMENT_SHADER,
        "#version 330 core\n"
        "in float invZ; uniform ivec3 disk; uniform vec3 color; out vec4 pixel;"
        "void main(){ ivec2 d=ivec2(gl_FragCoord.xy)-disk.xy;"
        "if(disk.z>=0 && d.x*d.x+d.y*d.y>disk.z*disk.z) discard;"
        "gl_FragDepth=invZ*10.; vec3 c=color;"
        "if(disk.z==-2) c=mix(c,vec3(177.,223.,232.)/255.,clamp((1./invZ-750.)/3900.,0.,0.94));"
        "pixel=vec4(c,1.); }")) return false;
    gpu.LinkProgram(gpu.program);
    GLint ok=0;
    gpu.GetProgramiv(gpu.program,GL_LINK_STATUS,&ok);
    if(!ok) return false;
    gpu.UseProgram(gpu.program);
    gpu.disk=gpu.GetUniformLocation(gpu.program,"disk");
    gpu.color=gpu.GetUniformLocation(gpu.program,"color");
    gpu.points=gpu.GetUniformLocation(gpu.program,"points[0]");
    if(gpu.disk<0||gpu.color<0||gpu.points<0) return false;
    glDisable(GL_DITHER);
    glGenTextures(1,&gpu.texture);
    glBindTexture(GL_TEXTURE_2D,gpu.texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,R3_WIDTH,R3_HEIGHT,0,GL_BGRA,GL_UNSIGNED_BYTE,NULL);
    gpu.GenFramebuffers(1,&gpu.canvas);
    gpu.BindFramebuffer(GL_FRAMEBUFFER,gpu.canvas);
    gpu.FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,gpu.texture,0);
    GLuint depth;
    glGenTextures(1,&depth);
    glBindTexture(GL_TEXTURE_2D,depth);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT32F,R3_WIDTH,R3_HEIGHT,0,GL_DEPTH_COMPONENT,GL_FLOAT,NULL);
    gpu.FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depth,0);
    glBindTexture(GL_TEXTURE_2D,gpu.texture);
    glDepthFunc(GL_GREATER);
    glClearDepth(0);
    glViewport(0,0,R3_WIDTH,R3_HEIGHT);
    gpu.cpu_dirty=true;
    return gpu.CheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE&&glGetError()==GL_NO_ERROR;
}
#undef GL_FUNCTIONS

static bool gl_open(HWND parent){
    WNDCLASSW wc={0};
    wc.style=CS_OWNDC;
    wc.hInstance=GetModuleHandleW(NULL);
    wc.lpfnWndProc=DefWindowProcW;
    wc.lpszClassName=L"SunlessGLCanvas";
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return false;
    gpu.window=CreateWindowExW(WS_EX_NOACTIVATE,wc.lpszClassName,NULL,
        WS_CHILD|WS_DISABLED,0,0,1,1,parent,NULL,wc.hInstance,NULL);
    if(!gpu.window||!(gpu.dc=GetDC(gpu.window))) return false;
    PIXELFORMATDESCRIPTOR fmt={0};
    fmt.nSize=sizeof fmt;
    fmt.nVersion=1;
    fmt.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    fmt.iPixelType=PFD_TYPE_RGBA;
    fmt.cColorBits=24;
    int index=ChoosePixelFormat(gpu.dc,&fmt);
    if(!index||!SetPixelFormat(gpu.dc,index,&fmt)) return false;
    gpu.context=wglCreateContext(gpu.dc);
    if(!gpu.context||!wglMakeCurrent(gpu.dc,gpu.context)) return false;
    PFNWGLCREATECONTEXTATTRIBSARBPROC create;
    if(!gl_entry("wglCreateContextAttribsARB",&create)) return false;
    int major_request=3;
#ifdef SUNLESS_ENGINE_TEST
    if(getenv("SUNLESS_TEST_GL_REJECT")) major_request=99;
#endif
    const int attributes[]={WGL_CONTEXT_MAJOR_VERSION_ARB,major_request,WGL_CONTEXT_MINOR_VERSION_ARB,3,
        WGL_CONTEXT_PROFILE_MASK_ARB,WGL_CONTEXT_CORE_PROFILE_BIT_ARB,0};
    HGLRC core=create(gpu.dc,NULL,attributes);
    if(!core) return false;
    wglMakeCurrent(NULL,NULL);
    wglDeleteContext(gpu.context);
    gpu.context=core;
    if(!wglMakeCurrent(gpu.dc,core)) return false;
    GLint major=0,minor=0,mask=0;
    glGetIntegerv(GL_MAJOR_VERSION,&major);
    glGetIntegerv(GL_MINOR_VERSION,&minor);
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK,&mask);
    if(major<3||(major==3&&minor<3)||!(mask&GL_CONTEXT_CORE_PROFILE_BIT)||!gl_pipeline()) return false;
    fprintf(stderr,"Sunless renderer: opengl %d.%d core (%s)\n",major,minor,glGetString(GL_RENDERER));
    return true;
}

// The color attachment uses logical top-down coordinates. Only presentation
// reverses Y. Synchronize at transitions, not after every primitive.
static bool gl_upload(void){
    gpu.BindFramebuffer(GL_FRAMEBUFFER,gpu.canvas);
    if(!gpu.cpu_dirty) return true;
    if(!GdiFlush()) return false;
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,R3_WIDTH,R3_HEIGHT,GL_BGRA,GL_UNSIGNED_BYTE,gfx_bits);
    if(glGetError()!=GL_NO_ERROR) return false;
    gpu.cpu_dirty=false;
    return true;
}

static bool gl_cpu(void){
    if(!gpu.context) return true;
    if(gpu.gpu_dirty){
        gpu.BindFramebuffer(GL_FRAMEBUFFER,gpu.canvas);
        glReadPixels(0,0,R3_WIDTH,R3_HEIGHT,GL_BGRA,GL_UNSIGNED_BYTE,gfx_bits);
        if(glGetError()!=GL_NO_ERROR) return false;
        gpu.gpu_dirty=false;
    }
    gpu.cpu_dirty=true;
    return true;
}

static bool gl_shape(int64_t x,int64_t y,int w,int h,int radius,int rgb){
    if(w<1||h<1||rgb<0||rgb>0xffffff) return false;
    if(x>=R3_WIDTH||y>=R3_HEIGHT||x+w<=0||y+h<=0) return true;
    int l=x<0?0:(int)x,t=y<0?0:(int)y;
    int r=x+w>R3_WIDTH?R3_WIDTH:(int)(x+w),b=y+h>R3_HEIGHT?R3_HEIGHT:(int)(y+h);
    if(!gl_upload()) return false;
    glEnable(GL_SCISSOR_TEST);
    glScissor(l,t,r-l,b-t);
    gpu.Uniform3i(gpu.disk,radius<0?0:(int)x+radius,radius<0?0:(int)y+radius,radius);
    gpu.Uniform3f(gpu.color,(rgb>>16)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f);
    glDrawArrays(GL_TRIANGLES,0,3);
    glDisable(GL_SCISSOR_TEST);
    gpu.gpu_dirty=true;
    return glGetError()==GL_NO_ERROR;
}

static bool gl_solid(const double *xyz,uint32_t rgb,double sun){
    if(!xyz){
        if(!gl_cpu()) return false;
        float *depth=malloc(sizeof(float)*R3_WIDTH*R3_HEIGHT);
        if(!depth) return false;
        gpu.BindFramebuffer(GL_FRAMEBUFFER,gpu.canvas);
        glReadPixels(0,0,terrain.width,terrain.height,GL_DEPTH_COMPONENT,GL_FLOAT,depth);
        bool ok=glGetError()==GL_NO_ERROR;
        if(ok) for(int y=0;y<terrain.height;y++) for(int x=0;x<terrain.width;x++)
            terrain.depth[y][x]=depth[y*terrain.width+x]/10.0;
        free(depth);
        return ok;
    }
    if(!gl_upload()) return false;
    GLfloat points[9];
    for(int i=0;i<9;i++) points[i]=(GLfloat)xyz[i];
    gpu.Uniform3fv(gpu.points,3,points);
    gpu.Uniform3i(gpu.disk,0,0,-2);
    float gain=(float)((0.53+0.47*sun)/255.);
    gpu.Uniform3f(gpu.color,((rgb>>16)&255)*gain,((rgb>>8)&255)*gain,(rgb&255)*gain);
    glEnable(GL_SCISSOR_TEST);
    glScissor(0,0,terrain.width,terrain.height);
    glEnable(GL_DEPTH_TEST);
    glDrawArrays(GL_TRIANGLES,0,3);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    gpu.gpu_dirty=true;
    return glGetError()==GL_NO_ERROR;
}

static bool gl_present(HWND hwnd,WindowView v){
    RECT area,old;
    if(!GetClientRect(hwnd,&area)||!GetClientRect(gpu.window,&old)) return false;
    if(!area.right||!area.bottom) return true;
    if((old.right!=area.right||old.bottom!=area.bottom||!IsWindowVisible(gpu.window))&&
       !SetWindowPos(gpu.window,NULL,0,0,area.right,area.bottom,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOZORDER))
        return false;
    if(!gl_upload()) return false;
    gpu.BindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT);
    gpu.BlitFramebuffer(0,0,R3_WIDTH,R3_HEIGHT,v.left,area.bottom-v.top,
        v.left+v.width,area.bottom-v.top-v.height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    return glGetError()==GL_NO_ERROR&&SwapBuffers(gpu.dc);
}
