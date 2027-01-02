/* A signal during opendir ("//"): it must either go on, or fail with EINTR. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <sys/time.h>
static void handler(int s){}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa={.sa_handler=handler,.sa_flags=SA_RESTART}; sigaction(SIGALRM,&sa,0);
  alarm(1);
  double t=now(); errno=0;
  DIR*d=opendir("//"); int e=errno; t=now()-t;
  printf("opendir(\"//\") returned %s after %.1f s, errno is \"%s\"\n",d?"a directory":"NULL",t,strerror(e));
  if(d){ struct dirent*de; while((de=readdir(d))) printf("  %s\n",de->d_name); }
  /* The search for computers takes at least 3 s. */
  if(d&&t<2.9) printf("BUG: opendir(\"//\") gave up searching for computers after %.1f s, but reports success\n",t);
  else printf("ok\n");
}
