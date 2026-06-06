#include <stdio.h>
#include <string.h>

/* 测试声明 */
void test_rf_all(void);
void test_antenna_all(void);
void test_power_all(void);
void test_gps_all(void);
void test_sensor_all(void);

int total_tests = 0;
int passed_tests = 0;

#define ASSERT(cond, msg) do { \
    total_tests++; \
    if (!(cond)) { \
        printf("  [FAIL] %s\n", msg); \
    } else { \
        printf("  [PASS] %s\n", msg); \
        passed_tests++; \
    } \
} while(0)

int main(void)
{
    printf("========================================\n");
    printf(" 6G HAL 模块测试\n");
    printf("========================================\n\n");

    test_rf_all();
    test_antenna_all();
    test_power_all();
    test_gps_all();
    test_sensor_all();

    printf("\n========================================\n");
    printf(" 测试结果: %d/%d 通过\n", passed_tests, total_tests);
    printf("========================================\n");

    return (passed_tests == total_tests) ? 0 : 1;
}
