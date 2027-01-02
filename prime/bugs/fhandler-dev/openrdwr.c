#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
int main(){ const char *d[]={"/dev","/cygdrive","/proc","/proc/registry","/proc/net","/dev/disk","/","/proc/self/fd","//"}; for(int i=0;i<9;i++){errno=0;int f=open(d[i],O_RDWR);printf("%s %d %s\n",d[i],f,strerror(errno));}}
