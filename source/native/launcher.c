/* Earthmire's Linux x86-64 bootstrap. It needs only the kernel ABI, so the
   system C library is never involved in starting the bundled runtime. */
#if !defined(__linux__) || !defined(__x86_64__)
#error This launcher targets x86-64 Linux.
#endif

typedef unsigned long usize;
enum { sys_write=1, sys_execve=59, sys_exit=60, sys_readlink=89, path_size=4096 };

static long system_call(long number, long a, long b, long c) {
    __asm__ volatile("syscall" : "+a"(number) : "D"(a), "S"(b), "d"(c) : "rcx","r11","memory");
    return number;
}
static usize length(const char *s) {
    usize n=0;
    while(s[n])++n;
    return n;
}
__attribute__((noreturn)) static void stop(const char *message) {
    system_call(sys_write,2,(long)message,(long)length(message));
    system_call(sys_exit,126,0,0);
    __builtin_unreachable();
}
static void join(char dest[path_size],const char *directory,usize directory_length,const char *suffix) {
    usize n=length(suffix);
    if(directory_length+n>=path_size)stop("Earthmire: installation path is too long.\n");
    for(usize i=0;i<directory_length;++i)dest[i]=directory[i];
    for(usize i=0;i<=n;++i)dest[directory_length+i]=suffix[i];
}
__attribute__((used,noreturn)) static void boot(const usize *stack) {
    const usize argc=*stack;
    char *const *argv=(char *const *)(stack+1);
    char *const *envp=argv+argc+1;
    char self[path_size],loader[path_size],game[path_size];
    long n=system_call(sys_readlink,(long)"/proc/self/exe",(long)self,sizeof(self));
    if(n<=0||n>=(long)sizeof(self))stop("Earthmire: cannot locate the installation through /proc/self/exe.\n");
    while(n>0&&self[n-1]!='/')--n;
    join(loader,self,(usize)n,"lib/ld-linux-x86-64.so.2");
    join(game,self,(usize)n,"bin/earthmire");

    /* ld.so expands ORIGIN relative to the game file after splitting its
       search path. Even a colon in the installation directory is safe. */
    char *next[argc+6];
    usize i=0;
    next[i++]=loader;
    next[i++]="--library-path";
    next[i++]="$ORIGIN/../lib";
    next[i++]=game;
    for(usize j=1;j<argc;++j)next[i++]=argv[j];
    next[i]=0;
    system_call(sys_execve,(long)loader,(long)next,(long)envp);
    stop("Earthmire: cannot execute lib/ld-linux-x86-64.so.2. Extract the complete Linux package and keep executable permissions.\n");
}
/* The kernel enters with argc, argv, envp on the process stack. */
__asm__(".text\n.globl _start\n.type _start,@function\n_start:\n"
        "mov %rsp,%rdi\nand $-16,%rsp\ncall boot\nud2\n.size _start,.-_start");
