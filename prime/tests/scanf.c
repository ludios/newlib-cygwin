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
