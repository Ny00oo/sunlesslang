// Same labyrinth for all thread budgets. Compare every route cell.
static int navigation_test(bool measure){
    enum { N=128, WIDTH=32, SIZE=1024 };
    static int reference_path[N][SIZE],lengths[N];
    Object *map=calloc(1,sizeof(Object)+SIZE);
    Object *list=calloc(1,sizeof(Object)+4*N*sizeof(Value));
    assert(map&&list);
    map->bytes=sizeof(Object)+SIZE;
    list->count=4*N;
    unsigned char *tiles=(unsigned char *)(map+1);
    for(int x=3;x<WIDTH-1;x+=4) for(int y=0;y<WIDTH;y++)
        if(y!=((x/4)%2?0:31)) tiles[y*WIDTH+x]=1;
    for(int i=0;i<N;i++){
        list->values[i*4].i=(i%32)*32+i%3;
        list->values[i*4+1].i=1023-i%31*32;
        list->values[i*4+2].i=64;
        list->values[i*4+3].i=-1;
    }
    for(unsigned n=1;n<=4;n*=2){
        cpu_configure(cpu_plan((CpuTopology){4,4},n));
        Value args[]={{.i=32},{.i=32},{.i=1},{.obj=map}};
        int world=navigation_call(API_console_navigation_Snapshot,args);
        assert(world>0);
        Value plan[]={{.i=world},{.obj=list}};
        uint64_t start=0,end;
        int runs=measure?400:1;
        for(int pass=0;pass<=runs;pass++){
            if(pass==1) assert(watch_now_ms(&start));
            int id=navigation_call(API_console_navigation_Plan,plan);
            assert(id>0);
            Value v[]={{.i=id},{.i=0},{.i=0}};
            for(int i=0;i<N;i++){
                v[1].i=i;
                assert(navigation_call(API_console_navigation_Await,v)==1);
                int len=navigation_call(API_console_navigation_Length,v);
                assert(len>0&&len<=SIZE);
                if(!pass||!measure){
                    if(n==1&&!pass) lengths[i]=len;
                    assert(lengths[i]==len);
                    for(int j=0;j<len;j++){
                        v[2].i=j;
                        int cell=navigation_call(API_console_navigation_At,v);
                        assert(cell>=0&&cell<SIZE&&!tiles[cell]);
                        if(n==1&&!pass) reference_path[i][j]=cell;
                        assert(reference_path[i][j]==cell);
                    }
                }
            }
            assert(navigation_call(API_console_navigation_Release,v));
        }
        assert(watch_now_ms(&end));
        assert(navigation_call(API_console_navigation_Release,plan));
        navigation_clear();
        parallel_close();
        printf("threads=%u routes=%d elapsed=%llu ms path parity OK\n",n,N*runs,(unsigned long long)(end-start));
    }
    free(map);
    free(list);
    return 0;
}
