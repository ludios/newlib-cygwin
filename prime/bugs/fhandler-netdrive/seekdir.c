#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <errno.h>
int main(int argc,char**argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *p = argc>1?argv[1]:"//localhost";
  DIR*d=opendir(p); if(!d){perror(p);return 1;}
  long pos[100]; char name[101][256]; int n=0; struct dirent*e; int bad=0;
  for(;;){ pos[n]=telldir(d); e=readdir(d); strcpy(name[n],e?e->d_name:"(end)"); if(!e)break; n++; }
  for(int i=0;i<=n;i++){ seekdir(d,pos[i]); e=readdir(d); const char*g=e?e->d_name:"(end)";
    if(strcmp(g,name[i])){ printf("BUG: %s: after seekdir(telldir()) at position %ld, readdir() returns %s, expected %s\n",p,pos[i],g,name[i]); bad=1; } }
  if(!bad)printf("ok: %s\n",p);
  closedir(d);
}
