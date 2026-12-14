#ifndef TOUR_LWIP_CC_H
#define TOUR_LWIP_CC_H
#include <stdint.h>
#include <stddef.h>
// Apparently size_t wasn't signed enoug, fucking hell step 1 to losijg your sanity port some shitty fucking network stack to some os i barely know
typedef int ssize_t;
#include <inttypes.h>
#define BYTE_ORDER LITTLE_ENDIAN
#define LWIP_PLATFORM_DIAG(x) do { printf x; } while (0)
#define LWIP_PLATFORM_ASSERT(x) do { printf("lwIP assertion: %s\n", x); abort(); } while (0)
#define LWIP_RAND() tour_net_rand()
unsigned int tour_net_rand(void);
int printf(const char *, ...);
void abort(void) __attribute__((noreturn));
#define PACK_STRUCT_BEGIN
#define PACK_STRUCT_END
#define PACK_STRUCT_STRUCT __attribute__((packed))
#define PACK_STRUCT_FIELD(x) x
#endif
