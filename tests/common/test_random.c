/* test_random: Turbo Pascal 6's random numbers, which both games use. */
#include "common/random.h"
#include "tests/common/check.h"

/* Random(1) to Random(200) from seed 12345, printed by a Turbo Pascal 6 program. */
static void test_random(void)
{
    /* clang-format off */
    static const uint8_t expected[200] = {
        0, 1, 2, 1, 3, 1, 0, 5, 5, 7, 7, 0, 10, 3, 3, 5, 16, 15, 17, 2, 5, 15, 3, 5, 10, 17, 26, 21, 15,
        16, 12, 28, 0, 22, 9, 33, 35, 25, 7, 11, 13, 29, 36, 18, 14, 24, 36, 16, 24, 46, 23, 26, 29, 40,
        41, 3, 8, 43, 4, 37, 34, 51, 43, 44, 19, 27, 27, 43, 15, 62, 10, 64, 71, 34, 35, 18, 33, 56, 65,
        10, 25, 63, 5, 7, 67, 80, 5, 13, 51, 19, 29, 68, 21, 90, 23, 5, 43, 22, 5, 34, 90, 61, 23, 38, 46,
        31, 73, 74, 25, 41, 102, 41, 88, 1, 69, 102, 6, 106, 65, 84, 15, 53, 22, 3, 92, 105, 27, 1, 54, 85,
        72, 90, 35, 40, 99, 108, 68, 0, 98, 54, 38, 124, 61, 23, 103, 128, 94, 42, 142, 78, 3, 24, 35, 149,
        121, 105, 135, 71, 83, 119, 147, 47, 115, 147, 90, 105, 7, 50, 30, 17, 11, 56, 107, 61, 129, 11,
        148, 108, 12, 103, 149, 139, 51, 7, 119, 173, 157, 142, 3, 79, 21, 191, 162, 13, 63, 66, 186, 186,
        55, 185,
    };
    /* clang-format on */
    uint32_t seed = 12345;
    for (int i = 0; i < 200; i++) {
        CHECK(random_below(&seed, (uint16_t)(i + 1)) == expected[i]);
    }
    CHECK(seed == 1086947537u);
    CHECK(random_below(&seed, 0) == 0);
    CHECK(seed != 1086947537u);
}

int main(void)
{
    test_random();
    return check_result();
}
