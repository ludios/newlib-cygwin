/* wscanf.c: swscanf() and fwscanf() */

#include "test.h"
#include <wchar.h>

/*** What the format has besides conversions ***/

FIX (literal, 5, "a character that differs from the format isn't the end")
{
  int i;
  CHECK (swscanf (L"b=5", L"a=%d", &i) == 0);
  CHECK (swscanf (L"1,2", L"%d;%d", &i, &i) == 1);
  CHECK (swscanf (L"", L"a=%d", &i) == EOF);
  CHECK (swscanf (L"a=5", L"a=%d", &i) == 1 && i == 5);
}

FIX (skipped_space, 5, "%n counts the white space that a space in the format skips")
{
  int i, j, n;
  CHECK (swscanf (L"1 \n 2 ", L"%d %n%d %n", &i, &n, &j, &j) == 2);
  CHECK (i == 1 && n == 4 && j == 6);
}

FIX (percent, 5, "%% skips white space in the input")
{
  int i, j, n;
  CHECK (swscanf (L"5 \n%7", L"%d%%%n%d", &i, &n, &j) == 2);
  CHECK (i == 5 && n == 4 && j == 7);
  CHECK (swscanf (L"5% 7", L"%d%%%d", &i, &j) == 2 && j == 7);
  CHECK (swscanf (L" ", L"%%%d", &i) == EOF);
  CHECK (swscanf (L" 5", L"%%%d", &i) == 0);
}
