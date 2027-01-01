// Compare every exported result, including groups straddling a wave boundary.
static int motion_test(bool measure){
    enum { N=1025, M=512 };
    static int reference[N*5+M*(3+32*6)];
    Object *t=calloc(1,sizeof(Object)+7*N*sizeof(Value));
    Object *s=calloc(1,sizeof(Object)+7*M*sizeof(Value));
    assert(t&&s);
    t->count=7*N;s->count=7*M;
    for(int i=0;i<N;i++){
        int row[]={100,i%3,i%100,i%2,16,-500,900};
        for(int j=0;j<7;j++) t->values[7*i+j].i=row[j];
    }
    for(int i=0;i<M;i++){
        int row[]={-i,i,i%3,i-1000,32,240,i%200};
        for(int j=0;j<7;j++) s->values[7*i+j].i=row[j];
    }
    Value args[]={{.i=13},{.obj=t},{.obj=s}};
    for(unsigned n=1;n<=4;n*=2){
        cpu_configure(cpu_plan((CpuTopology){4,4},n));
        uint64_t start=0,end;
        int runs=measure?1000:1;
        for(int pass=0;pass<=runs;pass++){
            if(pass==1) assert(watch_now_ms(&start));
            assert(motion_call(API_console_motion_Step,args)==N+M);
            if(pass&&measure) continue;
            int k=0;
            for(int i=0;i<N+M;i++){
                for(int j=0;j<(i<N?5:3+32*6);j++){
                    Value a[]={{.i=i<N?i:i-N},{.i=j},{.i=0}};
                    ApiId op=i<N?API_console_motion_Track:API_console_motion_Burst;
                    if(i>=N&&j>=3){
                        op=API_console_motion_Spark;
                        a[1].i=(j-3)/6;
                        a[2].i=(j-3)%6;
                    }
                    int v=motion_call(op,a);
                    assert(v!=INT32_MIN);
                    if(n==1&&!pass) reference[k]=v;
                    assert(reference[k]==v);
                    k++;
                }
            }
        }
        assert(watch_now_ms(&end));
        motion_clear();
        parallel_close();
        printf("threads=%u batches=%d elapsed=%llu ms motion parity OK\n",n,runs,(unsigned long long)(end-start));
    }
    free(t);free(s);
    return 0;
}
