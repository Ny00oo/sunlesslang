#include "sun.h"

// Compile the same immutable module sources as ordinary dependencies.
// Host declarations are accepted only from embedded adapters.
const char *standard_source(const char *name){
    if(!strcmp(name,"std.view")) return
        "module std.view\n"
        "pub op Open in [offset:U64 count:U64] read [buffer:Bytes] edit [] fx [] out Option<ByteView> intrinsic end\n"
        "pub op Sub in [offset:U64 count:U64] read [buffer:ByteView] edit [] fx [] out Option<ByteView> intrinsic end\n"
        "pub op At in [offset:U64] read [buffer:ByteView] edit [] fx [] out Option<U64> intrinsic end\n"
        "pub op ReadU32LE in [offset:U64] read [buffer:ByteView] edit [] fx [] out Option<U64> intrinsic end\n"
        "pub op ReadU32BE in [offset:U64] read [buffer:ByteView] edit [] fx [] out Option<U64> intrinsic end\n";
    if(!strcmp(name,"std.bytes")) return
        "module std.bytes\n"
        "pub op At in [offset:U64] read [buffer:Bytes] edit [] fx [] out Option<U64> intrinsic end\n"
        "pub op Slice in [offset:U64 count:U64] read [buffer:Bytes] edit [] fx [] out Option<Bytes> intrinsic end\n"
        "pub op ReadU16LE in [offset:U64] read [buffer:Bytes] edit [] fx [] out Option<U64> intrinsic end\n"
        "pub op ReadU16BE in [offset:U64] read [buffer:Bytes] edit [] fx [] out Option<U64> intrinsic end\n"
        "pub op ReadU32LE in [offset:U64] read [buffer:Bytes] edit [] fx [] out Option<U64> intrinsic end\n"
        "pub op ReadU32BE in [offset:U64] read [buffer:Bytes] edit [] fx [] out Option<U64> intrinsic end\n"
        "pub op ReadU64LE in [offset:U64] read [buffer:Bytes] edit [] fx [] out Option<U64> intrinsic end\n"
        "pub op ReadU64BE in [offset:U64] read [buffer:Bytes] edit [] fx [] out Option<U64> intrinsic end\n";
    if(!strcmp(name,"std.file")) return
        "module std.file\n"
        "pub proc Open in [path:Text] read [] edit [] fx [fs.read] out Result<FileReader,IoError> host end\n"
        "pub proc Size in [] read [file:FileReader] edit [] fx [fs.read] out Result<U64,IoError> host end\n"
        "pub proc ReadAt in [offset:U64 count:U64] read [file:FileReader] edit [] fx [fs.read] out Result<Bytes,IoError> host end\n";
    if(!strcmp(name,"std.fs.scores")) return
        "module std.fs.scores\npub proc WriteAll in [path:Text data:Bytes] read [] edit [] fx [fs.write] out Result<Unit,IoError> host end\n";
    if(!strcmp(name,"std.fs")) return
        "module std.fs\n"
        "pub proc ReadAll in [path:Text limit:U64] read [] edit [] fx [fs.read]\n"
        "  out Result<Bytes,IoError> host end\n"
        "pub proc ReadRange in [path:Text offset:U64 count:U64] read [] edit [] fx [fs.read]\n"
        "  out Result<Bytes,IoError> host end\n"
        "pub proc WriteAll in [path:Text data:Bytes] read [] edit [] fx [fs.write] out Result<Unit,IoError> host end\n"
        "pub proc ListDir in [dir:Text] read [] edit [] fx [fs.read] out Result<List<Text>,IoError> host end\n"
        "pub proc NameAt in [index:U64] read [names:List<Text>] edit [] fx [fs.read] out Result<Text,IoError> host end\n";
    if(!strcmp(name,"std.console.input")) return
        "module std.console.input\npub proc Down in [code:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Pressed in [code:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Released in [code:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Bind in [action:I32 slot:I32 code:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Action in [action:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Started in [action:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Ended in [action:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Connected in [pad:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Axis in [pad:I32 axis:I32] read [] edit [] fx [console.write] out I32 host end\npub proc Wheel in [] read [] edit [] fx [console.write] out I32 host end\npub proc TextCount in [] read [] edit [] fx [console.write] out I32 host end\npub proc TextAt in [index:I32] read [] edit [] fx [console.write] out I32 host end\npub proc Overflow in [] read [] edit [] fx [console.write] out Bool host end\npub proc MouseX in [] read [] edit [] fx [console.write] out I32 host end\npub proc MouseY in [] read [] edit [] fx [console.write] out I32 host end\npub proc DeltaX in [] read [] edit [] fx [console.write] out I32 host end\npub proc DeltaY in [] read [] edit [] fx [console.write] out I32 host end\n";
    if(!strcmp(name,"std.console.resources")) return
        "module std.console.resources\npub proc Texture in [width:I32 height:I32] read [pixels:Bytes] edit [] fx [console.write] out I32 host end\npub proc Mesh in [faces:I32] read [vertices:Bytes] edit [] fx [console.write] out I32 host end\npub proc Sprite in [texture:I32 x:I32 y:I32 w:I32 h:I32] read [] edit [] fx [console.write] out Bool host end\npub proc DrawMesh in [model:I32 texture:I32 x:I32 y:I32 z:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Release in [handle:I32] read [] edit [] fx [console.write] out Bool host end\npub proc UsedBytes in [] read [] edit [] fx [console.write] out I32 host end\npub proc LimitBytes in [] read [] edit [] fx [console.write] out I32 host end\npub proc IndexedMesh in [vertices:I32 faces:I32] read [buffer:Bytes] edit [] fx [console.write] out I32 host end\npub proc DrawBatch in [count:I32] read [commands:List<I32>] edit [] fx [console.write] out Bool host end\n";
    if(!strcmp(name,"std.console.audio")) return
        "module std.console.audio\npub proc Load in [slot:I32] read [data:Bytes] edit [] fx [console.write] out Bool host end\npub proc Play in [slot:I32 volume:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Stop in [slot:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Unload in [slot:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Loop in [slot:I32] read [] edit [] fx [console.write] out Bool host end\npub proc StopMusic in [] read [] edit [] fx [console.write] out Bool host end\npub proc MusicVolume in [percent:I32] read [] edit [] fx [console.write] out Bool host end\npub proc SfxVolume in [percent:I32] read [] edit [] fx [console.write] out Bool host end\n";
    if(!strcmp(name,"std.console.media")) return
        "module std.console.media\npub proc MouseX in [] read [] edit [] fx [console.write] out I32 host end\npub proc MouseY in [] read [] edit [] fx [console.write] out I32 host end\npub proc Button in [button:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Tone in [hz:I32 ms:I32] read [] edit [] fx [console.write] out Bool host end\n";
    if(!strcmp(name,"std.console.draw")) return
        "module std.console.draw\npub proc SetMouseCapture in [enabled:Bool] read [] edit [] fx [console.write] out Bool host end\npub proc MouseDeltaX in [] read [] edit [] fx [console.write] out I32 host end\npub proc MouseDeltaY in [] read [] edit [] fx [console.write] out I32 host end\npub proc Camera in [x:I32 y:I32] read [] edit [] fx [console.write] out Unit host end\npub proc HudRect in [x:I32 y:I32 w:I32 h:I32 rgb:I32] read [] edit [] fx [console.write] out Unit host end\npub proc Region in [x:I32 y:I32 w:I32 h:I32 sx:I32 sy:I32 sw:I32 sh:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit host end\npub proc Tilemap in [x:I32 y:I32 cols:I32 rows:I32 tw:I32 th:I32 dw:I32 dh:I32 width:U64 height:U64] read [pixels:Bytes ids:Bytes] edit [] fx [console.write] out Unit host end\npub proc Sprite in [x:I32 y:I32 w:I32 h:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit host end\npub proc Glyph in [x:I32 y:I32 rgb:I32 cp:I32] read [] edit [] fx [console.write] out Unit host end\npub proc Label in [x:I32 y:I32 rgb:I32] read [message:Text] edit [] fx [console.write] out Unit host end\npub proc Begin3D in [width:I32 height:I32 fov_deg:I32 cam_x:I32 cam_y:I32 cam_z:I32 yaw:I32 pitch:I32] read [] edit [] fx [console.write] out Unit host end\npub proc TriUV in [x1:I32 y1:I32 z1:I32 u1:I32 v1:I32 x2:I32 y2:I32 z2:I32 u2:I32 v2:I32 x3:I32 y3:I32 z3:I32 u3:I32 v3:I32 tint:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit host end\npub proc QuadUV in [x1:I32 y1:I32 z1:I32 u1:I32 v1:I32 x2:I32 y2:I32 z2:I32 u2:I32 v2:I32 x3:I32 y3:I32 z3:I32 u3:I32 v3:I32 x4:I32 y4:I32 z4:I32 u4:I32 v4:I32 tint:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit host end\npub proc PointLight3D in [x:I32 y:I32 z:I32 radius:I32 rgb:I32 percent:I32] read [] edit [] fx [console.write] out Unit host end\npub proc BeginShadow3D in [centerX:I32 centerZ:I32 span:I32 dx:I32 dz:I32] read [] edit [] fx [console.write] out Unit host end\npub proc EndShadow3D in [] read [] edit [] fx [console.write] out Unit host end\npub proc Tri3D in [x1:I32 y1:I32 z1:I32 x2:I32 y2:I32 z2:I32 x3:I32 y3:I32 z3:I32 color:I32] read [] edit [] fx [console.write] out Unit host end\npub proc Quad3D in [x1:I32 y1:I32 z1:I32 x2:I32 y2:I32 z2:I32 x3:I32 y3:I32 z3:I32 x4:I32 y4:I32 z4:I32 color:I32] read [] edit [] fx [console.write] out Unit host end\npub proc Circle in [cx:I32 cy:I32 radius:I32 rgb:I32] read [] edit [] fx [console.write] out Unit host end\npub proc Line in [x1:I32 y1:I32 x2:I32 y2:I32 rgb:I32] read [] edit [] fx [console.write] out Unit host end\n";
    if(!strcmp(name,"std.console.ray")) return
        "module std.console.ray\npub proc Row in [y:I32] read [line:Text] edit [] fx [console.write] out I32 host end\npub proc Door in [id:I32 phase:I32] read [] edit [] fx [console.write] out I32 host end\npub proc Free in [x:I32 y:I32] read [] edit [] fx [console.write] out I32 host end\npub proc Cos in [angle:I32] read [] edit [] fx [console.write] out I32 host end\npub proc Clear in [x:I32 y:I32 tx:I32 ty:I32] read [] edit [] fx [console.write] out I32 host end\npub proc Aim in [x:I32 y:I32 angle:I32 tx:I32 ty:I32] read [] edit [] fx [console.write] out I32 host end\npub proc View in [x:I32 y:I32 angle:I32] read [] edit [] fx [console.write] out I32 host end\npub proc Scope in [x:I32 y:I32 angle:I32 zoom:I32 optic:I32] read [] edit [] fx [console.write] out I32 host end\npub proc Billboard in [x:I32 y:I32 size:I32 flash:I32] read [art:Text] edit [] fx [console.write] out I32 host end\npub proc Stamp in [x:I32 y:I32 scale:I32] read [art:Text] edit [] fx [console.write] out I32 host end\npub proc Present in [map:I32] read [] edit [] fx [console.write] out I32 host end\n";
    if(!strcmp(name,"std.console.gfx")) return
        "module std.console.gfx\npub proc ToggleFullscreen in [] read [] edit [] fx [console.write] out Bool host end\npub proc Frame in [] read [] edit [] fx [console.write] out I32 host end\npub proc Down in [key:I32] read [] edit [] fx [console.write] out Bool host end\npub proc Rect in [x:I32 y:I32 w:I32 h:I32 rgb:I32] read [] edit [] fx [console.write] out Unit host end\n";
    if(!strcmp(name,"std.console")) return
        "module std.console\n"
        "pub proc Write in [message:Text] read [] edit [] fx [console.write]\n"
        "  out Result<Unit,IoError> host end\n";
    if(!strcmp(name,"std.text")) return
        "module std.text\n"
        "pub op ByteLength in [] read [s:Text] edit [] fx [] out U64 give (byteLength s) end\n"
        "pub op IsEmpty in [] read [s:Text] edit [] fx [] out Bool give (eq s \"\") end\n"
        "pub op Equal in [] read [a:Text b:Text] edit [] fx [] out Bool give (eq a b) end\n";
    return NULL;
}
Type io_error_type(void){
    static Type t;
    if(t) return t;
    if(ntypes==MAXTYPE) return Bad;
    t=(Type)ntypes++;
    Data *d=data+t;
    d->record=d->copy=true;
    d->count=d->depth=1;
    strcpy(d->name,"IoError");
    Arm *a=d->arms;
    a->count=1;
    strcpy(a->field[0],"code");
    a->types[0]=Int;
    return t;
}

Type reader_type(void){
    static Type t;
    if(t) return t;
    if(ntypes==MAXTYPE) return Bad;
    t=(Type)ntypes++;
    data[t].reader=true;
    strcpy(data[t].name,"FileReader");
    return t;
}
Type view_type(void){
    static Type t;
    if(t) return t;
    if(ntypes==MAXTYPE) return Bad;
    t=(Type)ntypes++;
    data[t].view=true;
    strcpy(data[t].name,"ByteView");
    return t;
}
Type bytes_type(void){
    static Type t;
    if(t) return t;
    if(ntypes==MAXTYPE) return Bad;
    t=(Type)ntypes++;
    data[t].binary=true;
    strcpy(data[t].name,"Bytes");
    return t;
}
const char *effect_list(unsigned fx){
    static const char *names[]={
        "", "\"console.write\"", "\"fs.read\"", "\"console.write\",\"fs.read\"",
        "\"fs.write\"", "\"console.write\",\"fs.write\"", "\"fs.read\",\"fs.write\"",
        "\"console.write\",\"fs.read\",\"fs.write\""
    };
    return names[fx];
}
