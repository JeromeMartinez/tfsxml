/* The .c files included in a file which includes the Windows headers after them */
#include "tfsxml/tfsxml.c"
#include "tfsjson/tfsjson.c"
#include <windows.h>
#include <intrin.h>
#include <stdio.h>
int main(void) {
    tfsxml_parser x;
    tfsjson_parser j;
    int info[4];
    __cpuid(info, 0);
    printf("%d %d %d\n", info[0], tfsxml_init(&x, "<a/>", 4, 0), tfsjson_init(&j, "{}", 2, 0));
    return 0;
}
