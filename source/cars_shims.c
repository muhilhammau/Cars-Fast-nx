/* cars_shims.c -- bionic string shims that android32 v2 does not define,
 * but Cars: Fast as Lightning's import table (source/imports.c) needs. */
#include <ctype.h>
#include <stddef.h>
#include <stdint.h>

int b_strncasecmp(const char *s1, const char *s2, size_t n) {
  while (n--) {
    int c1 = tolower((unsigned char)*s1++);
    int c2 = tolower((unsigned char)*s2++);
    if (c1 != c2)
      return c1 - c2;
    if (c1 == 0)
      return 0;
  }
  return 0;
}

int b_wcscmp(const uint32_t *s1, const uint32_t *s2) {
  while (*s1 && (*s1 == *s2)) {
    s1++;
    s2++;
  }
  return (int)(*s1 - *s2);
}

uint32_t *b_wcscpy(uint32_t *dest, const uint32_t *src) {
  uint32_t *d = dest;
  while ((*d++ = *src++) != 0)
    ;
  return dest;
}
