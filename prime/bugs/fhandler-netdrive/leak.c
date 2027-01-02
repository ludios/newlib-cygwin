/* A failed opendir() of a netdrive directory leaves a descriptor behind, whose
   fhandler is freed: the next file shares its memory. */
#include <stdio.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
int main(int argc,char**argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  /* Exists according to stat(), because the provider of Remote Desktop is always installed, but can't be listed without a Remote Desktop session. */
  const char *p = argc>1?argv[1]:"//tsclient";
  int lowest=dup(0); close(lowest);
  DIR*d=opendir(p); int e=errno;
  if(d){ printf("opendir(%s) worked, so this shows nothing\n",p); return 2; }
  printf("opendir(%s): %s\n",p,strerror(e));
  int fd=dup(0); close(fd);
  if(fd==lowest) { printf("ok: no descriptor leaked\n"); return 0; }
  printf("BUG: the failed opendir() left descriptor %d open\n",lowest);
  pid_t c=fork();
  if(!c){
    int v=open("/proc/version",O_RDONLY);
    char b[16]; int n=read(v,b,sizeof b);
    printf("read(%d) = %d\n",v,n);
    for(int i=lowest;i<v;i++) printf("close(%d) = %d\n",i,close(i));
    lseek(v,0,SEEK_SET);
    n=read(v,b,sizeof b);
    printf("read(%d) after that = %d (%s), expected 16\n",v,n,n<0?strerror(errno):"no error");
    _exit(n==16?0:1);
  }
  int s=-1; waitpid(c,&s,0);
  if(WIFSIGNALED(s)) printf("BUG: closing it and then using another file ends the process with signal %d\n",WTERMSIG(s));
  else printf("%s: exit status %d\n",WEXITSTATUS(s)?"BUG: closing it broke another file":"this didn't break another file",WEXITSTATUS(s));
  return 1;
}
