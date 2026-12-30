/* QEMU/OVMF x64 only. No disk, network or firmware variable writes. */
#include "check.h"
#include "kernel.inc"

typedef struct {
    U64 pad[5];
    U64 (*allocate)(U32,U32,U64,U64 *);
    U64 free_pages;
    U64 (*map)(U64 *,void *,U64 *,U64 *,U32 *);
    U64 allocate_pool;
    U64 (*release)(void *);
    U64 rest[19];
    U64 (*exit_boot)(void *,U64);
    U64 after_exit[10];
    U64 (*locate)(const void *,void *,void **);
} Services;
typedef struct { U64 pad[12]; Services *boot; } System;
typedef struct { U32 type,pad; U64 base,virt,pages,attr; } Descriptor;
_Static_assert(offsetof(Services,exit_boot)==232 && offsetof(System,boot)==96,"UEFI x64");
static _Alignas(8) Byte raw[256*1024];
static Boot *const boot=(Boot *)INFO;
static U64 next_table=TABLES+PAGE;
static U64 cursor;
static unsigned phys_bits;

static void fail(void){
    logline("SUNLESS:ERROR");
    stop(3);
}
static U32 cpu(U32 leaf,unsigned reg){
    U32 v[4];
    __asm__ volatile("cpuid":"=a"(v[0]),"=b"(v[1]),"=c"(v[2]),"=d"(v[3]):"a"(leaf),"c"(0));
    return v[reg];
}
static void check_cpu(void){
    U64 cr4;
    __asm__ volatile("mov %%cr4,%0":"=r"(cr4));
    if((cr4&(1<<12)) || cpu(0x80000000,0)<0x80000008 ||
       !(cpu(0x80000001,3)&(1u<<20))) fail();
    phys_bits=cpu(0x80000008,0)&255;
    if(phys_bits<32 || phys_bits>52) fail();
}

#include "gop.h"

#define NX (1ULL<<63)
static void map_page(U64 addr,U64 bits){
    if(addr>=LIMIT || (addr&(PAGE-1))) fail();
    U64 *table=(U64 *)TABLES;
    for(int shift=39;shift>=21;shift-=9){
        U64 *p=&table[(addr>>shift)&511];
        if(!*p){
            if(next_table>=ROOT) fail();
            *p=next_table|3;
            next_table+=PAGE;
        }
        table=(U64 *)(*p&~4095ULL);
    }
    U64 *p=&table[(addr>>12)&511];
    if(*p) fail();
    *p=addr|bits|1;
}

static void record(U64 start,U64 end,U32 kind){
    if(start>=end || end>LIMIT || start<cursor || boot->count==MAX_ROWS) fail();
    Row *r=&boot->rows[boot->count++];
    r->base=start;
    r->length=end-start;
    r->type=kind;
    r->flags=0;
    cursor=end;
}
static void load_kernel(void){
    Segment s[2];
    if(!decode_segments(kernel_image,sizeof kernel_image,s)) fail();
    for(int i=0;i<2;i++){
        Segment p=s[i];
        U64 end=(p.va+p.mem+PAGE-1)&~4095ULL;
        for(U64 j=0;j<p.file;j++) ((Byte *)p.va)[j]=kernel_image[p.off+j];
        for(U64 a=p.va;a<end;a+=PAGE) map_page(a,i?NX:0);
        record(p.va,end,i?RODATA:CODE);
    }
}

/* One RX page remains mapped until the jump. No stack access after CR3. */
__attribute__((naked,aligned(4096),noreturn)) static void transfer(void){
    __asm__("mov %rdx,%cr3\nmov %rsi,%rsp\njmp *%rax");
}
/* Keep an absolute relocation so firmware can rebase this PE image. */
static void (*volatile jump_address)(void)=transfer;

static void prepare(void){
    for(U64 a=BASE;a<END;a+=8) *(volatile U64 *)a=0;
    load_kernel();
    record(INFO,STACK,INFO_MEM);
    record(STACK,TOP,STACK_MEM);
    record(TABLES,COPY,PAGES);
    record(COPY,END,DATA);
    if(video.bytes) record(video.base,video.base+display_span(video),DISPLAY);
    for(U64 a=INFO;a<END;a+=PAGE) map_page(a,NX|(a>=STACK?2:0));
    map_page((U64)jump_address,0);
    boot->magic=MAGIC;
    boot->version=video.bytes?2:1;
    boot->header=64;
    boot->stride=24;
    boot->base=INFO;
    boot->entry=BASE;
    boot->top=TOP;
}

/* Insert free ranges into the sorted fixed reservations. All omitted pages
   stay unavailable, including the loader and firmware boot-service buffers. */
static void add_free(U64 a,U64 end){
    if(!a) a=PAGE;
    if(a>=end) return;
    if(boot->count==MAX_ROWS || end>LIMIT || (a<END && end>BASE)) fail();
    U32 i=boot->count;
    while(i && boot->rows[i-1].base>a){
        boot->rows[i]=boot->rows[i-1];
        i--;
    }
    boot->rows[i]=(Row){a,end-a,FREE,0};
    boot->count++;
}
static void normalize(U64 size,U64 stride){
    if(!size || size>sizeof raw || stride<sizeof(Descriptor) || stride%8 ||
       size%stride || size/stride>MAX_ROWS) fail();
    U64 owned=0;
    for(U64 i=0;i<size;i+=stride){
        const Descriptor *d=(const Descriptor *)(raw+i);
        U64 a=d->base,limit=1ULL<<phys_bits;
        if(!d->pages || a%PAGE || a>=limit || d->pages>(limit-a)/PAGE) fail();
        U64 end=a+d->pages*PAGE;
        for(U64 j=0;j<i;j+=stride){
            const Descriptor *p=(const Descriptor *)(raw+j);
            if(a<p->base+p->pages*PAGE && p->base<end) fail();
        }
        if(a<END && end>BASE){
            if(d->type!=2) fail();
            owned+=(end<END?end:END)-(a>BASE?a:BASE);
        }
        if(video.bytes && a<video.base+display_span(video) && end>video.base &&
           d->type!=0 && d->type!=11) fail();
        if(d->type==7 && !(d->attr&(1ULL<<63))) add_free(a,end);
    }
    if(owned!=END-BASE || boot->count<=6) fail();
    boot->size=64+boot->count*24;
    if(video.bytes){
#ifdef BAD_STRIDE
        video.stride=video.width-1;
#endif
        for(unsigned i=0;i<sizeof video;i++)
            ((Byte *)boot)[boot->size+i]=((const Byte *)&video)[i];
        boot->size+=sizeof video;
    }
}

void efi_main(void *handle,System *system){
    out8(0x3f9,0); out8(0x3fb,0x80); out8(0x3f8,1);
    out8(0x3f9,0); out8(0x3fb,3); out8(0x3fa,7); out8(0x3fc,3);
    logline("SUNLESS:LOADER");
    check_cpu();
    Services *bs=system->boot;
    select_video(bs);
    U64 base=BASE;
    if(bs->allocate(2,2,(END-BASE)/PAGE,&base) || base!=BASE) fail();
    prepare();
    for(unsigned attempt=0;;attempt++){
        U64 size=sizeof raw,key=0,stride=0;
        U32 version=0;
        if(bs->map(&size,raw,&key,&stride,&version) || version!=1) fail();
        /* Final map rebuild after exit, so retries never consume stale rows. */
#ifdef STALE_KEYS
        /* Negative fixture: send a deliberately invalid map key. */
        if(attempt<STALE_KEYS) key^=1;
#endif
        U64 status=bs->exit_boot(handle,key);
        if(!status){
            __asm__ volatile("cli; cld" ::: "memory");
            logline("SUNLESS:EXIT");
            normalize(size,stride);
            break;
        }
        if(status!=0x8000000000000002ULL || attempt==2) fail();
        logline("SUNLESS:RETRY");
    }
#ifdef BAD_RANGE
    boot->rows[0].length=~4095ULL;
#endif
#ifdef BAD_VERSION
    boot->version=99;
#endif
    /* Enable NX and supervisor write protection. Flush global firmware TLB
       entries before switching to the identity-mapped M17.1 address space. */
    __asm__ volatile(
        "mov $0xc0000080,%%ecx; rdmsr; or $0x800,%%eax; wrmsr\n"
        "mov %%cr0,%%rax; or $0x10000,%%rax; mov %%rax,%%cr0\n"
        "mov %%cr4,%%rax; and $-129,%%rax; mov %%rax,%%cr4\n"
        "mov %0,%%rdi; mov %1,%%rsi; mov %2,%%rdx; mov %3,%%rax; jmp *%4"
        :: "i"(INFO),"i"(TOP),"i"(TABLES),"i"(BASE),"r"(jump_address)
        : "rax","rcx","rdx","rdi","rsi","memory");
    __builtin_unreachable();
}
