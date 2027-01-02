/* An equivalence class matches all characters that decompose into the same first one. */
#include <fnmatch.h>
#include <locale.h>
#include <stdio.h>

int main ()
{
  static const char *const t[][3] = {
    { "ko_KR.UTF-8", "[[=가=]]", "각" }, { "ko_KR.UTF-8", "[[=가=]]", "기" }, { "en_US.UTF-8", "[[=f=]]", "\ufb01" }, { "en_US.UTF-8", "[[=1=]]", "\u00bd" },
  };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 4; i++)
    {
      setlocale (LC_ALL, t[i][0]);
      int r = fnmatch (t[i][1], t[i][2], 0);
      printf ("%s fnmatch (\"%s\", \"%s\") = %d, expected 1\n", r ? "ok" : "BUG", t[i][1], t[i][2], r);
    }
}
