#include "watchdog.h"
#include "vm_i32.h"
#include "resources.h"
#include "raster2d.h"
#include "cpu.h"
#include "api.h"
#include "window.h"
#include "storage/store.h"
#include "values.h"
#include "diagnostic.h"
#if defined(_WIN32) || defined(SUNLESS_X11)
#include "winhost.h"
#endif
#include <errno.h>
#include <signal.h>
#include <inttypes.h>
#include <limits.h>

typedef struct {
    Function *fn;
    int pc,sp;
    Value locals[LOCALS],stack[STACK];
} Frame;
#if defined(SUNLESS_X11) || (defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY))
static WindowState *input_window(void){return win_input_window();}
#else
static WindowState *input_window(void){return NULL;}
#endif
static InputState headless_input;

static int input_call(const HostApi *api,const Value *args){
    WindowState *w=input_window();
    InputState *in=w?&w->input:&headless_input;
    int x=api->count?(int)args[0].i:0;
    int y=api->count>1?(int)args[1].i:0;
    switch(api->id){
        case API_console_input_Down: return input_valid(x)&&in->held[x];
        case API_console_input_Pressed: return input_valid(x)&&in->pressed[x];
        case API_console_input_Released: return input_valid(x)&&in->released[x];
        case API_console_input_Bind: return input_bind(in,x,y,(int)args[2].i);
        case API_console_input_Action: return input_action(in,x);
        case API_console_input_Started: return (unsigned)x<INPUT_ACTIONS&&in->started[x];
        case API_console_input_Ended: return (unsigned)x<INPUT_ACTIONS&&in->ended[x];
        case API_console_input_Connected: return (unsigned)x<4&&in->connected[x];
        case API_console_input_Axis: return (unsigned)x<4&&(unsigned)y<6?in->axis[x][y]:0;
        case API_console_input_Wheel: return in->wheel;
        case API_console_input_TextCount: return in->count;
        case API_console_input_TextAt: return (unsigned)x<(unsigned)in->count?in->text[x]:-1;
        case API_console_input_Overflow: return in->overflow;
        case API_console_input_MouseX: return w?w->x:-1;
        case API_console_input_MouseY: return w?w->y:-1;
        case API_console_input_DeltaX: return w?w->dx:0;
        case API_console_input_DeltaY: return w?w->dy:0;
        default: return 0;
    }
}

static Frame initial_frames[FRAMES];
static Frame *frames=initial_frames;
static size_t capacity=FRAMES;
bool vm_expand_frames;

// Keep the default path allocation-free. Only live frames own values.
static bool grow_frames(void){
    if(capacity>SIZE_MAX/sizeof(Frame)/2) return false;
    bool first=frames==initial_frames;
    Frame *next=realloc(first?NULL:frames,2*capacity*sizeof(Frame));
    if(!next) return false;
    if(first){
        memcpy(next,initial_frames,sizeof initial_frames);
        memset(initial_frames,0,sizeof initial_frames);
    }
    frames=next;
    capacity*=2;
    return true;
}
#ifdef SUNLESS_CLI
bool cli_compiling;
#endif

uint64_t instruction_limit=STEPS;
unsigned vm_frame_limit=FRAMES;
uint64_t vm_timeout_ms,vm_native_limit,vm_io_limit;

static struct {
    bool active,app;
    int depth;
    unsigned frame_limit;
    uint64_t steps,limit;
} execution;

// Zero disables only the instruction limit. Profiling remains active.
typedef struct { uint64_t entries,instructions; } FunctionStats;
static struct {
    bool enabled,json,trapped,trace;
    int frame_count;
    const char *failure;
    struct { int fn,pc; } active[FRAMES];
    uint64_t instructions,calls;
    int max_depth;
    FunctionStats by_fn[OPS];
} profile;

static void report_failure(void){
    if(!profile.trapped){
        fputs(",\"failure\":null",stderr);
        return;
    }
    // Error codes are VM constants. Only the code, never the diagnostic text.
    fprintf(stderr,",\"failure\":{\"code\":\"%.*s\",\"instructions\":%" PRIu64 ","
            "\"max_depth\":%d,\"frames\":[",(int)strcspn(profile.failure," "),
            profile.failure,profile.instructions,profile.max_depth);
    for(int j=profile.frame_count-1;j>=0;j--){
        int pc=profile.active[j].pc;
        Ins ins=code[pc];
        fprintf(stderr,"%s{\"function\":\"%s\",\"pc\":%d,\"line\":%d,\"column\":%d}",
                j==profile.frame_count-1?"":",",functions[profile.active[j].fn].name,
                pc,ins.line,ins.col);
    }
    fputs("]}",stderr);
}

static void report_profile(int status){
    if(!profile.enabled || !profile.max_depth) return;
    if(!profile.json){
        fprintf(stderr,"instructions=%" PRIu64 " calls=%" PRIu64 " max_depth=%d\n",
                profile.instructions,profile.calls,profile.max_depth);
        return;
    }
    // Function names follow the verified specialized-name grammar (no escapes).
    fprintf(stderr,"{\"schema\":\"sunless.vm.profile.v%d\",\"entry\":\"%s\","
            "\"status\":%d,\"trapped\":%s,\"instructions\":%" PRIu64 ",\"calls\":%" PRIu64 ","
            "\"max_depth\":%d,\"functions\":[",pf_enabled?3:profile.trace?2:1,frames[0].fn->name,status,
            profile.trapped?"true":"false",profile.instructions,profile.calls,profile.max_depth);
    bool comma=false;
    for(int i=0;i<nfn;i++){
        FunctionStats row=profile.by_fn[i];
        if(!row.entries) continue;
        fprintf(stderr,"%s{\"name\":\"%s\",\"entries\":%" PRIu64 ",\"instructions\":%" PRIu64 "}",
                comma?",":"",functions[i].name,row.entries,row.instructions);
        comma=true;
    }
    fputs("],",stderr);
    profile_resources_json();
    if(profile.trace) report_failure();
    if(pf_enabled) pf_report();
    fputs("}\n",stderr);
}

static void release_frame(Frame *f){
    while(f->sp) drop(f->stack[--f->sp]);
    for(int j=f->fn->count-1;j>=0;j--) clear(f->locals+j);
}
static void finish(int depth){
    motion_clear();
    navigation_clear();
    physics_clear();
    resource_clear();
    parallel_close();
    for(int j=depth;j>=0;j--) release_frame(frames+j);
#ifdef SUNLESS_CLI
    if(cli_compiling) return;
#endif
    if(!profile.json) audit();
}
static void vm_failure(const char *msg){
    char id[16];
    snprintf(id,sizeof id,"%.7s",msg);
    if(!strcmp(id,"SL-F002")){
        const char *hint=strstr(msg,"fs.read")?"Grant --allow-read DIR before the command.":
            strstr(msg,"fs.write")?"Grant --allow-write DIR before the command.":
            "Grant --allow console.write before the command.";
        diag_error("PERMISSION_ERROR",id,msg,hint);
    }else{
        const char *hint=!strcmp(id,"SL-R003")?"Check for a loop or increase --steps N. Use --steps 0 only for trusted programs.":
            !strcmp(id,"SL-R002")?"Check that the divisor is nonzero before div or rem.":
            !strcmp(id,"SL-R006")?"The host cancelled this invocation.":
            !strcmp(id,"SL-R007")?"Check --timeout-ms or reduce the workload.":
            !strcmp(id,"SL-R009")?"Reduce host calls or increase --native-calls N.":
            !strcmp(id,"SL-R010")?"Reduce file traffic or increase --io-bytes N.":
            !strcmp(id,"SL-R008")?"The host monotonic clock is unavailable.":
            !strcmp(id,"SL-R004")?"Check recursion depth and the terminating condition.":
            "Inspect the operands and the innermost stack frame.";
        diag_error("RUNTIME_ERROR",id,msg,hint);
    }
}

static void record_frame(Function *fn,int pc,bool top){
    Ins i=code[pc];
    diag_frame(fn->name,pc,i.line,i.col);
#ifdef SUNLESS_CLI
    if(top&&!cli_compiling) cli_trace_site(fn->name,i.line,i.col);
#else
    (void)top;
#endif
}

// A recoverable I/O result is not itself a CLI failure. Snapshot the call
// sites before try unwinds, and report only if that error escapes Main.
static struct {Function *fn;int pc;} io_sites[FRAMES];
static int io_depth;
static void capture_io(int depth,Value result){
    if(!result.obj->tag) return;
    // Bound diagnostic storage to the innermost calls even on a deep stack.
    int first=depth>=FRAMES?depth-FRAMES+1:0;
    io_depth=depth-first;
    for(int i=0;i<=io_depth;i++){
        io_sites[i].fn=frames[first+i].fn;
        io_sites[i].pc=frames[first+i].pc-1;
    }
}

static int trap(int depth,const char *msg){
    // A native adapter can return its ordinary error after a watchdog stop.
    // Unwind only here, after the adapter has closed handles and temporary files.
    const char *pending=watch_poll();
    if(pending) msg=pending;
    vm_failure(msg);
    profile.trapped=true;
    profile.failure=msg;
    int first=depth>=FRAMES?depth-FRAMES+1:0;
    profile.frame_count=depth-first+1;
    fprintf(stderr,"%s\n",msg);
    for(int j=depth;j>=first;j--){
        Frame *f=&frames[j];
        // The fetch loop advances pc before dispatch, including on budget exhaustion.
        if(profile.trace){
            profile.active[j-first].fn=(int)(f->fn-functions);
            profile.active[j-first].pc=f->pc-1;
        }
        record_frame(f->fn,f->pc-1,j==depth);
        Ins i=code[f->pc-1];
        fprintf(stderr,"  at %s %d:%d\n",f->fn->name,i.line,i.col);
    }
    finish(depth);return 4;
}
// The verifier establishes operand types and frame-local stack bounds.
static int prepare(int argc,char **argv,bool app){
    if(!argc) return 2;
    if(strpbrk(argv[0],".<")){
        diag_error("CLI_ERROR","SL-I006","Invalid qualified entry","Use a root entry point.");
        fputs("SL-I006 use a root entry point\n",stderr);
        return 2;
    }
    Function *entry=NULL;
    for(int i=0;i<nfn;i++) if(!strcmp(argv[0],functions[i].name)) entry=functions+i;
    if(!entry||argc!=entry->params+1){
        diag_error("CLI_ERROR","ENTRY","Unknown entry or wrong arity","Check the entry name and argument count.");
        fputs("Unknown entry or wrong arity\n",stderr);
        return 2;
    }
    if(app&&(entry->params||(entry->out!=Int&&!io_result(entry->out,WRITE_TEXT)))){
        diag_error("CHECK_ERROR","SL-J005","Invalid Main signature","Use Main() returning I32 or Result<Unit,IoError>.");
        fputs("SL-J005 expected Main() returning I32 or Result<Unit,IoError>\n",stderr);
        return 2;
    }
    bool write_denied=(entry->fx&FX_WRITE)&&!write_allowed()&&!store_active();
    bool read_denied=(entry->fx&FX_READ)&&!read_allowed()&&!store_active();
    bool console_denied=(entry->fx&FX_CONSOLE)&&!allow_console;
    if(write_denied||read_denied||console_denied){
        const char *msg=write_denied?"SL-F002 host denied fs.write":
            read_denied?"SL-F002 host denied fs.read":"SL-F002 host denied console.write";
        char hint[160];
        snprintf(hint,sizeof hint,"Missing options before the command:%s%s%s",
            write_denied?" --allow-write DIR":"",read_denied?" --allow-read DIR":"",
            console_denied?" --allow console.write":"");
        diag_error("PERMISSION_ERROR","SL-F002",msg,hint);
        diag_site(NULL,code[entry->start].line,code[entry->start].col);
        fprintf(stderr,"%s\n",msg);
        return 5;
    }
#ifndef _WIN32
    if((entry->fx&FX_CONSOLE)&&signal(SIGPIPE,SIG_IGN)==SIG_ERR) return 4;
#endif
    frames[0].fn=entry; frames[0].pc=entry->start;
    for(int i=0;i<entry->params;i++){
        if(!argument(argv[i+1],(Type)entry->types[i],&frames[0].locals[i])){
            char detail[512];
            snprintf(detail,sizeof detail,"Expected %s at argument %d",type_name(entry->types[i]),i+1);
            diag_error("CLI_ERROR","ARGUMENT",detail,"Check the entry parameter types.");
            fprintf(stderr,"Expected %s at argument %d\n",type_name(entry->types[i]),i+1); finish(0);return 2;
        }
    }
    if(profile.enabled){
        profile.max_depth=1;
        profile.by_fn[entry-functions].entries=1;
    }
    return VM_YIELDED;
}

// The next pc, live locals and operand stacks stay in frames across yields.
// trap() expects the faulting instruction to have already been fetched.
static int stop_before_fetch(const char *reason){
    frames[execution.depth].pc++;
    return trap(execution.depth,reason);
}

static int dispatch_slice(unsigned quantum){
    int depth=execution.depth;
    bool app=execution.app;
    Function *entry=frames[0].fn;
    uint64_t steps=execution.steps;
    const char *failure=watch_poll();
    if(failure) return stop_before_fetch(failure);
    for(unsigned i=0;i<quantum;i++,steps++){
        Frame *f=frames+depth;
        Ins ins=code[f->pc++];
        if(execution.limit&&steps>=execution.limit) return trap(depth,"SL-R003 instruction budget exceeded");
        if(profile.enabled){
            profile.instructions=steps+1;
            if(profile.json) profile.by_fn[f->fn-functions].instructions++;
        }
        int a=ins.arg;
        Value *s=f->stack;
        int32_t x,y,z;
        if(ins.code>=BYTE_AT&&ins.code<=VIEW_U32BE){
            if(!byte_operation(ins.code,(Type)a,s,&f->sp)) return trap(depth,"SL-R005 allocation failed");
            continue;
        }
        bool native=ins.code==WRITE_TEXT||ins.code==WRITE_ALL||ins.code==READ_ALL||
                    ins.code==READ_RANGE||ins.code==FILE_OPEN||ins.code==FILE_SIZE||
                    ins.code==FILE_READ_AT;
        if(native&&(failure=watch_native())) return trap(depth,failure);
        switch(ins.code){
            case ICON: case BCON: case UCON:
                s[f->sp++]=(Value){.type=ins.code==ICON?Int:ins.code==BCON?Bool:Unit,.i=a};
                break;
            case LOAD: s[f->sp++]=hold(f->locals[a]); break;
            case STORE: replace(f->locals+a,s[--f->sp]); break;
            case CLEAR: clear(f->locals+a); break;
            case MOVE: s[f->sp++]=f->locals[a];f->locals[a]=(Value){0};break;
            case FILE_OPEN: case FILE_SIZE: case FILE_READ_AT:{
                if(!read_allowed()) return trap(depth,"SL-F002 host denied fs.read");
                int count=ins.code==FILE_READ_AT?3:1;
                if(!reader_call(ins.code,s+f->sp-count,(Type)a)) return trap(depth,"SL-R005 allocation failed");
                f->sp-=count-1;
                if(app) capture_io(depth,s[f->sp-1]);
                break;
            }
            case READ_ALL: case READ_RANGE:{
                if(!read_allowed()&&(ins.code!=READ_ALL||!store_active())) return trap(depth,"SL-F002 host denied fs.read");
                bool range=ins.code==READ_RANGE;
                Type payload=data[a].arms[0].types[0];
                if(range&&(payload==Text||data[payload].element==Text)){
                    int n=payload==Text?2:1;
                    if(!directory_call(s+f->sp-n,(Type)a)) return trap(depth,"SL-R005 allocation failed");
                    f->sp-=n-1;
                    if(app) capture_io(depth,s[f->sp-1]);
                    break;
                }
                int count=range?3:2;
                if(!read_file(s+f->sp-count,(Type)a,range)) return trap(depth,"SL-R005 allocation failed");
                f->sp-=count-1;
                if(app) capture_io(depth,s[f->sp-1]);
                break;
            }
            case WRITE_ALL:
                if(!write_allowed()&&!store_active()) return trap(depth,"SL-F002 host denied fs.write");
                if(!write_file(s+f->sp-2,(Type)a,!strcmp(f->fn->name,"std.fs.scores.WriteAll"))) return trap(depth,"SL-R005 allocation failed");
                f->sp--;
                if(app) capture_io(depth,s[f->sp-1]);
                break;
            case WRITE_TEXT:
                if(!allow_console) return trap(depth,"SL-F002 host denied console.write");
                if(a>=Int&&a<=Unit){
                    const HostApi *api=api_find(f->fn->name);
                    if(!api||api->opcode!=WRITE_TEXT||api->count!=f->fn->params||a!=f->fn->out)
                        return trap(depth,"SL-B001 host API mismatch");
                    if(!strncmp(api->name,"std.console.motion.",sizeof "std.console.motion."-1)){
                        int n=api->count;
                        int result=motion_call(api->id,s+f->sp-n);
                        while(n--) drop(s[--f->sp]);
                        s[f->sp++]=(Value){.type=(Type)a,.i=result};
                        break;
                    }
                    if(!strncmp(api->name,"std.console.navigation.",sizeof "std.console.navigation."-1)){
                        int n=api->count;
                        int result=navigation_call(api->id,s+f->sp-n);
                        while(n--) drop(s[--f->sp]);
                        s[f->sp++]=(Value){.type=(Type)a,.i=result};
                        break;
                    }
                    if(!strncmp(api->name,"std.console.physics.",sizeof "std.console.physics."-1)){
                        int n=api->count;
                        int result=physics_call(api->id,s+f->sp-n);
                        while(n--) drop(s[--f->sp]);
                        s[f->sp++]=(Value){.type=(Type)a,.i=result};
                        break;
                    }
                    if(!strncmp(api->name,"std.console.parallel.",sizeof "std.console.parallel."-1)){
                        int n=api->count;
                        int result=parallel_call(api->id,s+f->sp-n,&steps,execution.limit);
                        while(n--) drop(s[--f->sp]);
                        s[f->sp++]=(Value){.type=(Type)a,.i=result};
                        break;
                    }
                    if(!strncmp(api->name,"std.console.input.",sizeof "std.console.input."-1)){
                        int n=api->count;
                        int result=input_call(api,s+f->sp-n);
                        while(n--) drop(s[--f->sp]);
                        s[f->sp++]=(Value){.type=(Type)a,.i=result};
                        break;
                    }
                    if(!strncmp(api->name,"std.console.resources.",sizeof "std.console.resources."-1)){
                        int n=api->count;
                        bool drawing=pf_enabled&&(api->id==API_console_resources_Sprite||
                            api->id==API_console_resources_DrawFrame||
                            api->id==API_console_resources_DrawMesh||api->id==API_console_resources_DrawBatch);
                        uint64_t start=drawing?pf_clock():0;
                        int result=resource_call(api->id,s+f->sp-n);
                        if(drawing) pf_render(false,start);
                        while(n--) drop(s[--f->sp]);
                        s[f->sp++]=(Value){.type=(Type)a,.i=result};
                        break;
                    }
#if defined(SUNLESS_X11) || (defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY))
                    if(a==Int){
                        int result;
                        if(!strncmp(api->name,"std.console.ray.",16)){
                            int n=api->count;
                            result=ray_call(api->name+16,s+f->sp-n,n);
                            while(n--) drop(s[--f->sp]);
                        }else if(api->id==API_console_media_MouseX) result=win_mouse_x();
                        else if(api->id==API_console_draw_MouseDeltaX) result=win_delta_x();
                        else if(api->id==API_console_draw_MouseDeltaY) result=win_delta_y();
                        else if(api->id==API_console_media_MouseY) result=win_mouse_y();
                        else if(api->id==API_console_gfx_Frame){
                            uint64_t start=pf_now();
                            result=win_frame();
                            pf_render(true,start);
                            if(result<0) return trap(depth,"SL-R005 frame failed");
                        }else return trap(depth,"SL-B001 unknown frame operation");
                        s[f->sp++]=(Value){.type=Int,.i=result};
                    }else if(a==Bool){
                        bool result;
                        int n=api->count;
                        Value *p=s+f->sp-n;
                        int first=n?(int)p[0].i:0;
                        if(api->id==API_console_draw_SetMouseCapture) result=win_mouse_capture(first!=0);
                        else if(api->id==API_console_gfx_ToggleFullscreen) result=win_toggle_fullscreen();
                        else if(api->id==API_console_audio_Load) result=audio_load(first,p[1]);
                        else if(api->id==API_console_audio_Play) result=win_play(first,(int)p[1].i);
                        else if(api->id==API_console_audio_Loop) result=win_loop(first);
                        else if(api->id==API_console_audio_StopMusic) result=win_stop_music();
                        else if(api->id==API_console_audio_MusicVolume) result=win_volume(true,first);
                        else if(api->id==API_console_audio_SfxVolume) result=win_volume(false,first);
                        else if(api->id==API_console_audio_Stop) result=win_stop(first,false);
                        else if(api->id==API_console_audio_Unload) result=win_stop(first,true);
                        else if(api->id==API_console_media_Tone) result=win_tone(first,(int)p[1].i);
                        else if(api->id==API_console_media_Button) result=win_button(first);
                        else if(api->id==API_console_gfx_Down) result=win_down(first);
                        else return trap(depth,"SL-B001 unknown input operation");
                        while(n--) drop(s[--f->sp]);
                        s[f->sp++]=(Value){.type=Bool,.i=result};
                    }else{
                        int n=api->count;
                        uint64_t start=pf_now();
                        bool drawn=draw_unit(api,s+f->sp-n);
                        pf_render(false,start);
                        if(!drawn)
                            return trap(depth,"SL-R005 invalid drawing arguments or GDI failure");
                        while(n--) drop(s[--f->sp]);
                        s[f->sp++]=(Value){.type=Unit};
                    }
                    break;
#else
                    return trap(depth,"SL-R005 Windows GDI unavailable");
#endif
                }
                if(!write_text(s+f->sp-1,(Type)a)) return trap(depth,"SL-R005 allocation failed");
                if(app) capture_io(depth,s[f->sp-1]);
                break;
            case VALUE:
                if(!evaluate(a,s,&f->sp)) return trap(depth,value_error);
                break;
            case ISTAG:{
                bool yes=s[f->sp-1].obj->tag==a;
                s[f->sp++]=(Value){.type=Bool,.i=yes};
                break;
            }
            case UNPACK:{
                Pattern b=patterns[a];
                if(s[f->sp-1].obj->tag!=b.index) return trap(depth,"SL-B001 tag mismatch");
                Value v=s[--f->sp];
                for(int j=0;j<b.count;j++) replace(f->locals+b.first+j,hold(v.obj->values[j]));
                drop(v);break;
            }
            case TRYERR:
                if(s[f->sp-1].obj->tag!=1) return trap(depth,"SL-B001 expected Err");
                s[f->sp-1].type=(Type)f->fn->out;break;
            case TRYOK:{
                if(s[f->sp-1].obj->tag!=0) return trap(depth,"SL-B001 expected Ok");
                Value v=s[f->sp-1];
                s[f->sp-1]=hold(v.obj->values[0]);drop(v);break;
            }
            case JMP: f->pc=a; break;
            case JZ: if(!s[--f->sp].i) f->pc=a; break;
            case CALL:{
                if((unsigned)(depth+1)>=execution.frame_limit) return trap(depth,"SL-R004 call depth exceeded");
                if((size_t)(depth+1)==capacity){
                    if(!grow_frames()) return trap(depth,"SL-R005 allocation failed");
                    // Reallocation may have moved both the caller and its operands.
                    f=frames+depth;
                    s=f->stack;
                }
                Frame *g=frames+(++depth);
                if(profile.enabled){
                    profile.calls++;
                    if(depth+1>profile.max_depth) profile.max_depth=depth+1;
                    if(profile.json) profile.by_fn[a].entries++;
                }
                // Only live locals own values. The verified operand stack starts
                // empty and every parameter is overwritten by the copy below.
                g->sp=0;
                memset(g->locals+functions[a].params,0,
                       (size_t)(functions[a].count-functions[a].params)*sizeof(Value));
                g->fn=functions+a; g->pc=g->fn->start;
                f->sp-=g->fn->params;
                memcpy(g->locals,s+f->sp,(size_t)g->fn->params*sizeof *s);
                break;
            }
            case RET:{
                if(!depth){
#ifdef SUNLESS_CLI
                    if(cli_compiling){
                        bool success=data[entry->out].result&&s[0].obj->tag==0;
                        if(!success){
                            diag_error("COMPILE_ERROR","SL-C002","Compile returned Err","Check source syntax, types and compiler limits.");
                            fputs("SL-C002 Compile returned Err\n",stderr);
                        }
                        finish(depth);
                        return success?0:1;
                    }
#endif
                    if(app){
                        int64_t status=entry->out==Int?s[0].i:(s[0].obj->tag==0?0:1);
                        if(status){
                            char detail[4352];
                            bool from_host=false;
                            if(entry->out!=Int){
                                int err=(int)s[0].obj->values[0].obj->values[0].i;
                                from_host=last_io_error==s[0].obj->values[0].obj;
                                if(from_host) snprintf(detail,sizeof detail,"I/O error %d (%s) for %s",err,
                                    err==ENOENT?"not found":err==EACCES?"access denied":err==EEXIST?"already exists":
                                    err==EFBIG?"size limit":"host operation failed",last_io_path);
                                else snprintf(detail,sizeof detail,"Main returned Err(IoError {code=%d})",err);
                                diag_error("IO_ERROR","IoError",detail,"Check the file path, granted roots and I/O error code.");
                            }else{
                                snprintf(detail,sizeof detail,"Main returned %" PRId64,status);
                                diag_error("RUNTIME_ERROR",status<0||status>255?"SL-J006":"EXIT_STATUS",detail,"Inspect the return value of Main (0 means success).");
                            }
                            if(from_host){
                                int user=io_depth;
                                while(user>0&&!strncmp(io_sites[user].fn->name,"std.",4)) user--;
                                for(int j=io_depth;j>=0;j--)
                                    record_frame(io_sites[j].fn,io_sites[j].pc,j==user);
                            }else record_frame(f->fn,f->pc-1,true);
                        }
                        finish(depth);
                        if(status>=0&&status<=255) return (int)status;
                        fputs("SL-J006 Main result outside 0..255\n",stderr);
                        return 1;
                    }
                    if(entry->params==entry->reads){if(entry->out==Unit) printf("unit");else display(s[0]);}
                    else{
                        printf("{\"result\":");
                        if(entry->out==Unit) printf("null"); else display(s[0]);
                        printf(",\"edit\":{");
                        for(int j=entry->reads;j<entry->params;j++){
                            printf("%s\"%s\":",j==entry->reads?"":",",entry->edits[j]);
                            if(entry->types[j]==Unit) printf("null"); else display(f->locals[j]);
                        }
                        printf("}}");
                    }
                    puts("");finish(depth);return 0;
                }
#ifdef SUNLESS_CLI
                if(cli_compiling&&depth==1&&f->fn->reads<f->fn->params){
                    Value state=f->locals[f->fn->reads];
                    if(state.type>=FirstUser&&data[state.type].record)
                        cli_phase(f->fn->name,state.obj,s[0]);
                }
#endif
                Frame *caller=frames+(--depth);
                caller->stack[caller->sp++]=hold(s[0]);
                for(int j=f->fn->reads;j<f->fn->params;j++) caller->stack[caller->sp++]=hold(f->locals[j]);
                release_frame(f);
                break;
            }
            case NOT: s[f->sp-1].i=!s[f->sp-1].i; break;
            default:
                y=s[--f->sp].i; x=ins.code==NEG?0:s[--f->sp].i;
                switch(vm_i32(ins.code,x,y,&z)){
                    case I32_ZERO:return trap(depth,"SL-R002 division by zero");
                    case I32_OVERFLOW:return trap(depth,"SL-R001 I32 overflow");
                    case I32_INVALID:return trap(depth,"SL-B001 Invalid opcode");
                }
                s[f->sp++]=(Value){.type=ins.code>=EQ?Bool:Int,.i=z};
        }
        if(native&&(failure=watch_poll())) return trap(depth,failure);
    }
    execution.depth=depth;
    execution.steps=steps;
    return VM_YIELDED;
}

static int complete(int status){
    if(status!=VM_YIELDED){
        motion_clear();
        navigation_clear();
        physics_clear();
        resource_clear();
        parallel_close();
        watch_end();
        execution.active=false;
        pf_lane_end();
        report_profile(status);
        pf_enabled=false;
        if(frames!=initial_frames){
            free(frames);
            frames=initial_frames;
            capacity=FRAMES;
        }
    }
    return status;
}

int vm_begin(int argc,char **argv,bool app){
    if(execution.active||!vm_frame_limit||vm_frame_limit>FRAMES) return VM_INVALID;
    raster3_executor(cpu_current()->threads>1?vm_tiles:NULL);
    raster_executor(cpu_current()->threads>1?vm_tiles:NULL);
    memset(&execution,0,sizeof execution);
    WindowState *window=input_window();
    InputState *inputs=window?&window->input:&headless_input;
    memset(inputs,0,sizeof *inputs);
    execution.app=app;
    execution.limit=instruction_limit;
    execution.frame_limit=vm_expand_frames?INT_MAX:vm_frame_limit;
    uint64_t timeout=vm_timeout_ms,calls=vm_native_limit,bytes=vm_io_limit;
#ifdef SUNLESS_CLI
    if(cli_compiling){
        execution.frame_limit=FRAMES;
        timeout=calls=bytes=0;
    }
#endif
    const char *mode=getenv("SUNLESS_PROFILE");
#ifdef SUNLESS_CLI
    if(cli_compiling) mode=NULL;
#endif
    pf_begin(mode&&!strcmp(mode,"json-v3"));
    if(mode){
        memset(&profile,0,sizeof profile);
        profile.enabled=true;
        profile.trace=pf_enabled||!strcmp(mode,"json-v2");
        profile.json=profile.trace||!strcmp(mode,"json");
    }else profile.enabled=profile.json=profile.trace=false;
    int status=prepare(argc,argv,app);
    if(status!=VM_YIELDED) return complete(status);
    execution.active=true;
    if(!watch_start(timeout,calls,bytes))
        return complete(stop_before_fetch("SL-R008 clock unavailable"));
    return VM_YIELDED;
}

int vm_resume(unsigned quantum){
    if(!execution.active||!quantum||quantum>VM_QUANTUM) return VM_INVALID;
    return complete(dispatch_slice(quantum));
}

int vm_cancel(void){
    if(!execution.active) return VM_INVALID;
    return complete(stop_before_fetch("SL-R006 execution cancelled"));
}

static int run_vm(int argc,char **argv,bool app){
    int status=vm_begin(argc,argv,app);
    while(status==VM_YIELDED) status=vm_resume(VM_QUANTUM);
    return status;
}
int execute(int argc,char **argv){return run_vm(argc,argv,false);}
int execute_main(void){
    char *args[]={"Main"};
    return run_vm(1,args,true);
}

int execute_managed(void){
    char *args[]={"Main"};
    int status=vm_begin(1,args,true);
    bool paused=false;
    if(status==VM_YIELDED){fputs("SUNAPP running\n",stderr);fflush(stderr);}
    while(status==VM_YIELDED){
        int command=watch_command(paused);
        if(command=='X'){
            finish(execution.depth);
            return complete(0);
        }
        if(command=='P'||command=='R'){
            paused=command=='P';
#if defined(SUNLESS_X11) || (defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY))
            win_audio_suspend(paused);
            if(paused) win_mouse_capture(false);
#endif
            fputs(paused?"SUNAPP suspended\n":"SUNAPP running\n",stderr);
            fflush(stderr);
        }
        if(paused){
            const char *failure=watch_poll();
            if(failure) return complete(stop_before_fetch(failure));
#if defined(SUNLESS_X11) || (defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY))
            WindowState *s=win_input_window();
            if(s->opened&&!window_poll(s)) return vm_cancel();
#endif
        }else status=vm_resume(VM_QUANTUM);
    }
    return status;
}
