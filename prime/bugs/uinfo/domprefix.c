/* For names like DOMAIN+User(RID), only the first letters of the domain are
   compared, even if there are none. */
#include <stdio.h>
#include <unistd.h>
#include <pwd.h>
int main (void)
{
  char host[256], name[300];
  setvbuf (stdout, NULL, _IONBF, 0);
  gethostname (host, sizeof host);
  for (int n = 0; n < 3; n++)
    {
      snprintf (name, sizeof name, "%.*s+User(5)", n, host);
      struct passwd *pw = getpwnam (name);
      if (pw)
	printf ("BUG getpwnam (\"%s\") returned \"%s\", uid %u, %s, expected NULL\n", name, pw->pw_name, pw->pw_uid, pw->pw_gecos);
      else
	printf ("ok getpwnam (\"%s\")\n", name);
    }
  return 0;
}
