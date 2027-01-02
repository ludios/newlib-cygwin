/* A signal in the first 0.1 s of opendir ("//"): the next one hangs forever. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <sys/time.h>
#include <sys/wait.h>
static void handler(int s){}
int main(void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for(int ms=15;ms<=45;ms+=5){
    pid_t c=fork();
    if(!c){
      struct sigaction sa={.sa_handler=handler}; sigaction(SIGALRM,&sa,0);
      struct itimerval it={{0,0},{0,ms*1000}}; setitimer(ITIMER_REAL,&it,0);
      DIR*d=opendir("//"); if(d)closedir(d);
      d=opendir("//");
      _exit(0);
    }
    int s,i; for(i=0;i<250&&!waitpid(c,&s,WNOHANG);i++) usleep(100000);
    if(i==250){ printf("BUG: after a signal %d ms after the start of opendir(\"//\"), the next opendir(\"//\") didn't return within 25 s, expected about 3 s\n",ms); kill(c,SIGKILL); waitpid(c,&s,0); return 1; }
    printf("signal after %d ms: no hang\n",ms);
  }
  printf("ok: no hang\n");
}
