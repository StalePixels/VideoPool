/* On this computer the hardware is not there: a register takes a value and forgets it. */
#include <stdint.h>
#define ZXN_NEXTREG(r, v)   ((void)(v))
#define ZXN_NEXTREGA(r, v)  ((void)(v))
#define ZXN_WRITE_REG(r, v) ((void)(v))
#define ZXN_READ_REG(r)     0
