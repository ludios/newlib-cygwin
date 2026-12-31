/* scanf.c: sscanf() and fscanf().  See wscanf.c for wide characters. */

#include "test.h"
#include <wchar.h>

/*** What the format has besides conversions ***/

TEST (literal, 5, "a character that differs from the format isn't the end")
{
  int i;
  CHECK (sscanf ("b=5", "a=%d", &i) == 0);
  CHECK (sscanf ("1,2", "%d;%d", &i, &i) == 1);
  CHECK (sscanf ("", "a=%d", &i) == EOF);
  CHECK (sscanf ("a=5", "a=%d", &i) == 1 && i == 5);
}

FIX (percent, 5, "%% skips white space in the input")
{
  int i, j, n;
  CHECK (sscanf ("5 \n%7", "%d%%%n%d", &i, &n, &j) == 2);
  CHECK (i == 5 && n == 4 && j == 7);
  CHECK (sscanf ("5% 7", "%d%%%d", &i, &j) == 2 && j == 7);
  CHECK (sscanf (" ", "%%%d", &i) == EOF);
  CHECK (sscanf (" 5", "%%%d", &i) == 0);
}

/*** %[ ***/

TEST (set_no_match, 5, "%[ fails if no character matches")
{
  char s[10] = "old";
  int i = 0;
  CHECK (sscanf ("123", "%[abc]%d", s, &i) == 0);
  CHECK (sscanf ("123", "%*[abc]%d", &i) == 0);
  CHECK (sscanf ("1 2", "%d%[abc]", &i, s) == 1);
  CHECK (sscanf ("", "%[abc]", s) == EOF);
  CHECK (strcmp (s, "old") == 0 && i == 1);
}

FIX (wide_set_no_match, 5, "%l[ fails if no character matches")
{
  wchar_t w[10];
  int i = 0;
  CHECK (sscanf ("123", "%l[abc]%d", w, &i) == 0);
  CHECK (sscanf ("1 2", "%d%l[abc]", &i, w) == 1 && i == 1);
  CHECK (sscanf ("", "%l[abc]", w) == EOF);
  CHECK (sscanf ("ab123", "%l[abc]%d", w, &i) == 2);
  CHECK (wcscmp (w, L"ab") == 0 && i == 123);
}

/*** %m ***/

FIX (m_failed, 5, "%m stores NULL if the conversion fails")
{
  char *s = invalid, *t = invalid;
  wchar_t *w = invalid;
  CHECK (sscanf ("123", "%m[abc]", &s) == 0 && s == NULL);
  CHECK (sscanf ("123", "%ml[abc]", &w) == 0 && w == NULL);
  CHECK (sscanf ("ab 12", "%ms %m[ab]", &s, &t) == 1 && t == NULL);
  CHECK (strcmp (s, "ab") == 0);
  free (s);
}

TEST (m_mixed, 5, "%m keeps what it has read if another conversion fails")
{
  char *s, *t;
  wchar_t *w;
  int i;
  CHECK (sscanf ("a bc 12 x", "%ms %mls %m[12] %d", &s, &w, &t, &i) == 3);
  CHECK (strcmp (s, "a") == 0 && wcscmp (w, L"bc") == 0);
  CHECK (strcmp (t, "12") == 0);
  free (s);
  free (t);
  free (w);
}
