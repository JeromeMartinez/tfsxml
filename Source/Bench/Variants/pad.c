/* pad.c : decale le code suivant de 16 octets (PAD = 0) a 64 octets (PAD = 3) */
#include <intrin.h>
#define N4 __nop(); __nop(); __nop(); __nop();
#define N16 N4 N4 N4 N4
__declspec(noinline) void pad(void) {
#if PAD > 0
    N16
#endif
#if PAD > 1
    N16
#endif
#if PAD > 2
    N16
#endif
}
