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
