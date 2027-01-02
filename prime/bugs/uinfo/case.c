/* A well-known account gets the name as the caller wrote it, and keeps it in
   this process and its children. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  getpwnam ("sysTEM");
  struct passwd *pw = getpwuid (18);
  if (pw && strcmp (pw->pw_name, "SYSTEM"))
    printf ("BUG after getpwnam (\"sysTEM\"), getpwuid (18) returned \"%s\", home %s, expected \"SYSTEM\", /home/SYSTEM\n", pw->pw_name, pw->pw_dir);
  else
    printf ("ok\n");
  return 0;
}
