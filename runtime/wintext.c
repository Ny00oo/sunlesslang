#include "wintext.h"
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY)
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <dwrite.h>
#include "raster3d.h"

// Single window thread. Keep the factory and buffers, never a guest string.
static IDWriteFactory *factory;
static IDWriteTextFormat *format;
static BYTE coverage[R3_WIDTH*R3_HEIGHT];
static BYTE samples[3*R3_WIDTH*R3_HEIGHT];
typedef struct { int width,height,right,bottom; } Bounds;

// The stateless renderer has static lifetime.
static ULONG WINAPI retain(IDWriteTextRenderer *self){(void)self;return 2;}
static ULONG WINAPI release(IDWriteTextRenderer *self){(void)self;return 1;}
static HRESULT WINAPI query(IDWriteTextRenderer *self,REFIID id,void **out){
    if(!out) return E_POINTER;
    *out=NULL;
    if(!IsEqualIID(id,&IID_IUnknown)&&!IsEqualIID(id,&IID_IDWriteTextRenderer)&&
       !IsEqualIID(id,&IID_IDWritePixelSnapping)) return E_NOINTERFACE;
    *out=self;
    retain(self);
    return S_OK;
}
static HRESULT WINAPI snapping(IDWriteTextRenderer *self,void *ctx,BOOL *disabled){
    (void)self;(void)ctx;*disabled=FALSE;return S_OK;
}
static HRESULT WINAPI transform(IDWriteTextRenderer *self,void *ctx,DWRITE_MATRIX *m){
    (void)self;(void)ctx;*m=(DWRITE_MATRIX){1,0,0,1,0,0};return S_OK;
}
static HRESULT WINAPI scale(IDWriteTextRenderer *self,void *ctx,FLOAT *v){
    (void)self;(void)ctx;*v=1;return S_OK;
}
static HRESULT WINAPI glyphs(IDWriteTextRenderer *self,void *ctx,FLOAT x,FLOAT y,
        DWRITE_MEASURING_MODE mode,const DWRITE_GLYPH_RUN *run,
        const DWRITE_GLYPH_RUN_DESCRIPTION *desc,IUnknown *effect){
    (void)self;(void)desc;(void)effect;
    Bounds *b=ctx;
    IDWriteGlyphRunAnalysis *analysis=NULL;
    HRESULT hr=IDWriteFactory_CreateGlyphRunAnalysis(factory,run,1,NULL,
        DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,mode,x,y,&analysis);
    if(FAILED(hr)) return hr;
    RECT rect;
    hr=IDWriteGlyphRunAnalysis_GetAlphaTextureBounds(analysis,DWRITE_TEXTURE_CLEARTYPE_3x1,&rect);
    if(SUCCEEDED(hr)){
        if(rect.left<0) rect.left=0;
        if(rect.top<0) rect.top=0;
        if(rect.right>b->width) rect.right=b->width;
        if(rect.bottom>b->height) rect.bottom=b->height;
        if(rect.left<rect.right&&rect.top<rect.bottom){
            UINT32 bytes=3*(rect.right-rect.left)*(rect.bottom-rect.top);
            hr=IDWriteGlyphRunAnalysis_CreateAlphaTexture(analysis,DWRITE_TEXTURE_CLEARTYPE_3x1,
                                                         &rect,samples,bytes);
            if(SUCCEEDED(hr)){
                if(rect.right>b->right) b->right=rect.right;
                if(rect.bottom>b->bottom) b->bottom=rect.bottom;
                const BYTE *p=samples;
                for(int j=rect.top;j<rect.bottom;j++){
                    for(int i=rect.left;i<rect.right;i++,p+=3){
                        // Scalar coverage avoids colored edges on transparent backgrounds.
                        unsigned a=(p[0]+p[1]+p[2]+1)/3;
                        BYTE *dst=&coverage[j*R3_WIDTH+i];
                        *dst=(BYTE)(a+(*dst*(255-a)+127)/255);
                    }
                }
            }
        }
    }
    IDWriteGlyphRunAnalysis_Release(analysis);
    return hr;
}

// Plain labels never request decorations or inline objects.
#define UNUSED_DRAW (void)self;(void)ctx;(void)x;(void)y;(void)item;(void)effect
static HRESULT WINAPI underline(IDWriteTextRenderer *self,void *ctx,FLOAT x,FLOAT y,
        const DWRITE_UNDERLINE *item,IUnknown *effect){
    UNUSED_DRAW;return E_NOTIMPL;
}
static HRESULT WINAPI strike(IDWriteTextRenderer *self,void *ctx,FLOAT x,FLOAT y,
        const DWRITE_STRIKETHROUGH *item,IUnknown *effect){
    UNUSED_DRAW;return E_NOTIMPL;
}
static HRESULT WINAPI object_draw(IDWriteTextRenderer *self,void *ctx,FLOAT x,FLOAT y,
        IDWriteInlineObject *item,BOOL sideways,BOOL rtl,IUnknown *effect){
    UNUSED_DRAW;(void)sideways;(void)rtl;return E_NOTIMPL;
}
#undef UNUSED_DRAW
static IDWriteTextRendererVtbl methods={
    query,retain,release,snapping,transform,scale,glyphs,underline,strike,object_draw
};
static IDWriteTextRenderer renderer={&methods};

void win_text_close(void){
    if(format) IDWriteTextFormat_Release(format);
    if(factory) IDWriteFactory_Release(factory);
    format=NULL;
    factory=NULL;
}

bool win_text_mask(const char *text,int width,int height,TextMask *mask){
    if(width<1||width>R3_WIDTH||height<1||height>R3_HEIGHT) return false;
    WCHAR label[8193];
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,label,8193);
    if(!n) return false;
    if(!factory){
        IUnknown *base=NULL;
        if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,&IID_IDWriteFactory,&base)))
            return false;
        factory=(IDWriteFactory *)base;
        if(FAILED(IDWriteFactory_CreateTextFormat(factory,L"Segoe UI",NULL,DWRITE_FONT_WEIGHT_SEMI_BOLD,
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,14,L"",&format))||
           FAILED(IDWriteTextFormat_SetWordWrapping(format,DWRITE_WORD_WRAPPING_NO_WRAP))){
            win_text_close();
            return false;
        }
    }
    IDWriteTextLayout *layout=NULL;
    if(FAILED(IDWriteFactory_CreateTextLayout(factory,label,n-1,format,(FLOAT)width,
                                              (FLOAT)height,&layout))) return false;
    Bounds b={width,height,0,0};
    static int dirty_rows;
    memset(coverage,0,(size_t)dirty_rows*R3_WIDTH);
    HRESULT hr=IDWriteTextLayout_Draw(layout,&b,&renderer,0,0);
    dirty_rows=b.bottom;
    IDWriteTextLayout_Release(layout);
    if(FAILED(hr)) return false;
    *mask=(TextMask){coverage,b.right,b.bottom,R3_WIDTH};
    return true;
}
#endif
