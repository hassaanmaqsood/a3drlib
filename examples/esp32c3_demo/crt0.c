#include <stddef.h>
extern void app_main(void);

/* -nostdlib means no libc at all; GCC still emits memcpy for struct
 * assignment/array-of-struct copies (eng_mat4_t, eng_vec3_t). A real
 * ESP-IDF build links newlib's memcpy; this is the freestanding
 * stand-in so the footprint build can link and be measured. */
void *memcpy(void *dst, const void *src, size_t n) {
  unsigned char *d = (unsigned char *)dst;
  const unsigned char *s = (const unsigned char *)src;
  while (n--) *d++ = *s++;
  return dst;
}

void _start(void) {
  app_main();
  for (;;) {}
}
