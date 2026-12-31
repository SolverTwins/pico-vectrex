#ifndef HC_UNZIP_H
#define HC_UNZIP_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* The biggest file inside a .zip, in alloc()ed memory; NULL if it cannot be
 * read (or it is not a zip) */
uint8_t *hc_unzip(void *(*alloc)(uint32_t), void (*release)(void *), const uint8_t *zip, uint32_t size, uint32_t *out);
#ifdef __cplusplus
}
#endif
#endif
