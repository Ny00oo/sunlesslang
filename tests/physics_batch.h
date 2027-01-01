// Exercise the real physics adapter at the candidate-pair limit, without
// timing source compilation, list construction or individual VM instructions.
static int physics_batch_test(bool measure){
    enum { N=1024 };
    Object *input=calloc(1,sizeof(Object)+8*(N+1)*sizeof(Value));
    Object *walls=calloc(1,sizeof(Object)+4*N*sizeof(Value));
    assert(input&&walls);
    input->count=8*N;
    walls->count=4*N;
    Value args[]={{.obj=input},{.obj=walls}},at[2]={{.i=0},{.i=0}};
    for(int i=0;i<N;i++){
        Value *b=input->values+8*i,*w=walls->values+4*i;
        b[2].i=b[3].i=2;
        b[4].i=2047;
        b[6].i=1;
        w[0].i=2*(N-i)+1;
        w[2].i=w[3].i=1;
    }
    for(unsigned n=1;n<=4;n*=2){
        cpu_configure(cpu_plan((CpuTopology){4,4},n));
        assert(physics_call(API_console_physics_Step2D,args)==N);
        uint64_t start,end;
        assert(watch_now_ms(&start));
        int repeats=measure?100:1;
        for(int pass=0;pass<repeats;pass++) assert(physics_call(API_console_physics_Step2D,args)==N);
        assert(watch_now_ms(&end));
        for(int i=0;i<N;i++){
            at[0].i=i;
            assert(physics_call(API_console_physics_Target,at)==N-1);
            assert(physics_call(API_console_physics_Candidates,at)==N);
            assert(physics_call(API_console_physics_Position,at)==1);
            assert(physics_call(API_console_physics_Velocity,at)==0);
        }
        input->count+=8;
        assert(physics_call(API_console_physics_Step2D,args)==-1);
        input->count-=8;
        size_t old_limit=heap_limit;
        heap_limit=1024;
        assert(physics_call(API_console_physics_Step2D,args)==-1);
        heap_limit=old_limit;
        walls->values[2].i=0;
        assert(physics_call(API_console_physics_Step2D,args)==-1);
        walls->values[2].i=1;
        assert(physics_call(API_console_physics_Target,at)==N-1);
        physics_clear();
        assert(physics_call(API_console_physics_Target,at)==INT32_MIN);
        parallel_close();
        printf("threads=%u batches=%d pairs=1048576 ms=%llu limits OK\n",
               n,repeats,(unsigned long long)(end-start));
    }
    free(input);
    free(walls);
    return 0;
}
