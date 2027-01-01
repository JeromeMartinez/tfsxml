#include <stdio.h>
int test_api(void);
int test_json_api(void);
int main(void) {
    const int a = test_api(), b = test_json_api();
    printf("test_api: %d, test_json_api: %d\n", a, b);
    return a || b;
}
