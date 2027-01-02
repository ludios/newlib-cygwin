/* In Czech, Hungarian etc., [Cc] doesn't match the first letter of "ch". */
#include <fcntl.h>
#include <fnmatch.h>
#include <glob.h>
#include <locale.h>
#include <stdio.h>
#include <unistd.h>

int main ()
{
  static const char *const t[][3] = {
    { "cs_CZ.UTF-8", "[Cc]hangelog", "Changelog" }, { "cs_CZ.UTF-8", "[a-z]*.c", "check.c" },
    { "hu_HU.UTF-8", "[a-z]zoveg", "szoveg" }, { "da_DK.UTF-8", "[Aa]arhus", "Aarhus" },
  };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 4; i++)
    {
      const char *l = setlocale (LC_ALL, t[i][0]);
      int r = fnmatch (t[i][1], t[i][2], 0);
      printf ("%s %s: fnmatch (\"%s\", \"%s\") = %d, expected 0\n", r ? "BUG" : "ok", l ? l : "(no locale)", t[i][1], t[i][2], r);
    }
  glob_t g;
  setlocale (LC_ALL, "cs_CZ.UTF-8");
  close (open ("/tmp/check.c", O_CREAT | O_WRONLY, 0600));
  int r = glob ("/tmp/[Cc]heck.c", 0, NULL, &g);
  unlink ("/tmp/check.c");
  printf ("%s cs_CZ.UTF-8: glob (\"/tmp/[Cc]heck.c\") = %d, expected 0\n", r ? "BUG" : "ok", r);
}
