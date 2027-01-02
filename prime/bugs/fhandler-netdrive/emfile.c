#include <stdio.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/resource.h>
int main(int argc,char**argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t c=fork();
  if(!c){
    struct rlimit r={64,64}; printf("setrlimit %d\n", setrlimit(RLIMIT_NOFILE,&r));
    while(open("/dev/null",O_RDONLY)>=0);
    printf("open: errno %d\n",errno);
    DIR *d=opendir("/"); printf("opendir(/)=%p errno %d\n",d,errno);
    d=opendir("//"); int e=errno; printf("opendir(//)=%p errno %d\n",d,e);
    _exit(d==NULL&&e==EMFILE?0:1);
  }
  int s; waitpid(c,&s,0);
  if (WIFSIGNALED(s)) printf("BUG: with a full descriptor table, opendir(\"//\") ends the process with signal %d, expected NULL with EMFILE\n",WTERMSIG(s));
  else printf("%s: exit status %d\n",WEXITSTATUS(s)?"BUG":"ok",WEXITSTATUS(s));
}
