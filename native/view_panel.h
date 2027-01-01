#pragma once
static const char *const view_types[]={"DATA","TXT","JSON","CSV","SLAS","WAV"};

static void view_panel(FrameSurface s,const Files *f){
    const Preview *p=&f->view;
    const Entry *e=&f->dir.files[f->row];
    U32 light=0xe6ecff,mint=0x82eed3,gold=0xffcf99;
    title(s,e->name,14,36,1,7,gold);
    title(s,view_types[p->type],288,36,1,6,mint);
    box(s,12,53,326,120,0x091126);
    if(p->type==DATA_IMAGE){
        for(int i=0;i<VIEW_W*VIEW_H;i++)
            dot(s,111+i%VIEW_W,63+i/VIEW_W,p->pixels[i]);
        file_number(s,p->width,162,149);
        title(s,"X",171,149,1,6,light);
        file_number(s,p->height,209,149);
    }else if(p->type==DATA_AUDIO){
        box(s,25,106,300,1,0x364b65);
        for(unsigned i=0;i<300;i++){
            int h=p->wave[i];
            box(s,25+i,h>0?106-h:106,1,1+(h<0?-h:h),mint);
        }
        file_number(s,p->rate,94,156);
        title(s,"HZ",99,156,1,6,light);
        file_number(s,p->bits,151,156);
        title(s,"BIT",157,156,1,6,light);
        title(s,p->channels==1?"MONO":"STEREO",211,156,1,6,light);
    }else{
        unsigned col=0,line=0;
        for(unsigned i=0;i<SECTOR && p->text[i] && line<10;i++){
            unsigned c=p->text[i];
            if(c=='\r' || (c&192)==128) continue;
            if(c=='\n'){col=0;line++;continue;}
            if(c>='a' && c<='z') c-=32;
            if(c=='\t') c=' ';
            int x=20+col*7,y=61+line*11;
            if(c==' ' || c=='.' || c=='-' || c=='_' || (c>='0' && c<='9') || (c>='A' && c<='Z'))
                title(s,(char[]){(char)c,0},x,y,1,6,light);
            else if(c==',' || c==':'){
                box(s,x+1,y+5,2,c==','?3:2,gold);
                if(c==':') box(s,x+1,y+1,2,2,gold);
            }else if(c=='"'){box(s,x,y,1,3,gold);box(s,x+3,y,1,3,gold);}
            else if(c=='{' || c=='}' || c=='[' || c==']'){
                box(s,x,y,4,1,mint);box(s,x,y+6,4,1,mint);
                box(s,x+(c=='{' || c=='['?0:3),y,1,7,mint);
            }else {box(s,x,y+1,5,5,gold);box(s,x+1,y+2,3,3,0x091126);}
            if(++col==44){col=0;line++;}
        }
    }
    file_number(s,e->size,66,195);
    title(s,"BYTES   READ ONLY",73,195,1,6,light);
    box(s,225,184,113,24,mint);
    title(s,"ENTER BACK",249,193,1,6,0x111931);
}
