/* getpwuid() and getgrgid() return an entry with another id for some ids. */
#include <stdio.h>
#include <unistd.h>
#include <pwd.h>
#include <grp.h>
int main (void)
{
  unsigned ids[] = { 4096, 4098, 0x10512, 0x20220, 0x70001 };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 5; i++)
    {
      struct passwd *pw = getpwuid (ids[i]);
      if (pw && pw->pw_uid != ids[i])
	printf ("BUG getpwuid (%u) returned \"%s\" with pw_uid %u, expected NULL\n", ids[i], pw->pw_name, pw->pw_uid);
      else
	printf ("ok getpwuid (%u)\n", ids[i]);
      struct group *gr = getgrgid (ids[i]);
      if (gr && gr->gr_gid != ids[i])
	printf ("BUG getgrgid (%u) returned \"%s\" with gr_gid %u, expected NULL\n", ids[i], gr->gr_name, gr->gr_gid);
      else
	printf ("ok getgrgid (%u)\n", ids[i]);
    }
  return 0;
}
