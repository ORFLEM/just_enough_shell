/* x86_64 Linux synthetic fixture: no libc, runtime, devices, or filesystem. */
static long call(long n,long p,long q,long r) {
    long v;
    __asm__ volatile ("syscall":"=a"(v):"a"(n),"D"(p),"S"(q),"d"(r):"rcx","r11","memory");
    return v;
}
static int contains(const char *text, const char *pattern) {
    for (;*text;text++) {
        const char *p=pattern, *t=text;
        while (*p && *t==*p) { ++p; ++t; }
        if (!*p) return 1;
    }
    return 0;
}
static char input[8192];
void _start(void) {
    long n=0,r;
    while(n<sizeof input-1 && (r=call(0,0,(long)(input+n),sizeof input-1-n))>0) n+=r;
    input[n]=0;
    const char *out=0;
    if(contains(input,"\"action\":\"init\"")) out="{\"state\":{\"count\":1,\"history\":[\"one\"]}}";
    else if(contains(input,"\"action\":\"increment\"") && contains(input,"\"by\":1"))
        out="{\"state\":{\"count\":2,\"history\":[\"one\",\"two\"]}}";
    long size=0;
    if(out) {
        while(out[size]) ++size;
        call(1,1,(long)out,size);
    }
    call(60,out?0:3,0,0);
    __builtin_unreachable();
}
