#include "tfsxml/tfsxml.c"
#include "tfsjson/tfsjson.c"
#include <stdio.h>
int main(void) { tfsjson_detect(); printf("%d %d\n", tfsxml_has_avx2(), tfsjson_has_avx2()); return 0; }
