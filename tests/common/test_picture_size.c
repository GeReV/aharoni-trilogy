/* host_set_picture_size, on the headless host. */
#include <stdint.h>
#include <string.h>

#include "host/headless/host_headless.h"
#include "tests/common/check.h"

enum {
    WIDTH = 320
};

static uint8_t picture[WIDTH * 240];
static const uint8_t rgb[256][3] = {{0}};

static void shows(int height)
{
    size_t size = (size_t)WIDTH * (size_t)height;

    memset(picture, height, size);
    picture[0] = 1;
    picture[size - 1] = 2;
    host_present(picture, rgb);
    CHECK(headless_last_pixels() != NULL && memcmp(headless_last_pixels(), picture, size) == 0);
}

int main(void)
{
    char error[100];

    shows(200); /* unless a program asks for another size */

    host_set_picture_size(WIDTH, 240);
    CHECK(host_init("test", error, sizeof error));
    shows(240);
    return check_result();
}
