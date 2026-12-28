// Windows CLI supervisor. No guest module or guest grants are opened in the parent.
#ifndef SUNLESS_ISOLATE_H
#define SUNLESS_ISOLATE_H

// Quote every string according to the Windows CRT rules, including trailing slashes.
static bool child_args(wchar_t *line,int argc,wchar_t **args){
    size_t n=0;
#define EMIT(ch) do { if(n>=32766) return false; line[n++]=(ch); } while(0)
    for(int i=0;i<argc;i++){
        if(i==1||i==2) continue;
        if(i) EMIT(L' ');
        EMIT(L'"');
        const wchar_t *s=i?args[i]:L"sunless";
        for(;;){
            size_t count=0;
            while(*s==L'\\'){count++;s++;}
            if(!*s||*s==L'"') count*=2;
            if(*s==L'"') count++;
            for(size_t j=0;j<count;j++) EMIT(L'\\');
            if(!*s) break;
            EMIT(*s++);
        }
        EMIT(L'"');
    }
#undef EMIT
    line[n]=0;
    return true;
}

static int isolated_run(int argc,wchar_t **args){
    int i=3;
    while(i<argc&&!wcsncmp(args[i],L"--",2)){
        if(!wcscmp(args[i],L"--isolate-ms")||!wcscmp(args[i],L"--compiler-budget")) break;
        i+=2;
    }
    if(i>=argc||(wcscmp(args[i],L"run")&&wcscmp(args[i],L"exec"))||
       !args[2][0]||args[2][wcsspn(args[2],L"0123456789")]) goto invalid;
    unsigned long ms=wcstoul(args[2],NULL,10);
    if(!ms||ms==INFINITE) goto invalid;

    int result=2;
    bool failed=true;
    wchar_t *path=calloc(32768,sizeof *path),*line=calloc(32768,sizeof *line);
    HANDLE job=CreateJobObjectW(NULL,NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits={0};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE|
        JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
    limits.BasicLimitInformation.ActiveProcessLimit=1;
    PROCESS_INFORMATION pi={0};
    STARTUPINFOEXW si={0};
    si.StartupInfo.cb=sizeof si;
    SIZE_T bytes=0;
    bool ready=false;
    HANDLE handles[3]={0};
    DWORD ids[]={STD_INPUT_HANDLE,STD_OUTPUT_HANDLE,STD_ERROR_HANDLE};
    DWORD len=path?GetModuleFileNameW(NULL,path,32768):0;
    if(!len||len>=32768||!line||!child_args(line,argc,args)||!job||
       !SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof limits)) goto done;

    // Pass only the three standard streams, even if the caller inherited other handles.
    HANDLE self=GetCurrentProcess();
    for(int k=0;k<3;k++){
        HANDLE src=GetStdHandle(ids[k]);
        if(!src||src==INVALID_HANDLE_VALUE){
            SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};
            handles[k]=CreateFileW(L"NUL",k?GENERIC_WRITE:GENERIC_READ,
                FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
            if(handles[k]==INVALID_HANDLE_VALUE) goto done;
        }else if(!DuplicateHandle(self,src,self,&handles[k],0,TRUE,DUPLICATE_SAME_ACCESS)) goto done;
    }
    si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput=handles[0];
    si.StartupInfo.hStdOutput=handles[1];
    si.StartupInfo.hStdError=handles[2];
    InitializeProcThreadAttributeList(NULL,1,0,&bytes);
    si.lpAttributeList=malloc(bytes);
    if(!si.lpAttributeList||!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes)) goto done;
    ready=true;
    if(!UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                 handles,sizeof handles,NULL,NULL)) goto done;
    if(!CreateProcessW(path,line,NULL,NULL,TRUE,CREATE_SUSPENDED|EXTENDED_STARTUPINFO_PRESENT,
                       NULL,NULL,&si.StartupInfo,&pi)) goto done;
    if(!AssignProcessToJobObject(job,pi.hProcess)||ResumeThread(pi.hThread)==(DWORD)-1){
        TerminateProcess(pi.hProcess,2);
        goto done;
    }
    DWORD wait=WaitForSingleObject(pi.hProcess,ms),code;
    if(wait==WAIT_TIMEOUT){
        if(!TerminateJobObject(job,4)||WaitForSingleObject(pi.hProcess,5000)!=WAIT_OBJECT_0) goto done;
        fputs("SL-R011 isolated process timeout\n",stderr);
        result=4;
    }else if(wait==WAIT_OBJECT_0&&GetExitCodeProcess(pi.hProcess,&code)) result=(int)code;
    else goto done;
    failed=false;
done:
    if(job) CloseHandle(job);
    if(pi.hThread) CloseHandle(pi.hThread);
    if(pi.hProcess) CloseHandle(pi.hProcess);
    if(ready) DeleteProcThreadAttributeList(si.lpAttributeList);
    free(si.lpAttributeList);
    for(int k=0;k<3;k++) if(handles[k]&&handles[k]!=INVALID_HANDLE_VALUE) CloseHandle(handles[k]);
    free(line);
    free(path);
    if(failed) fputs("SL-R012 isolated process unavailable\n",stderr);
    return result;
invalid:
    fputs("Expected --isolate-ms 1..4294967294 [options] run|exec ...\n",stderr);
    return 2;
}
#endif
