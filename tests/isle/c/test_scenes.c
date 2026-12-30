/* The scenes in the improved game: ships and the title's dragon slide from picture to picture. */
#include "isle/game/scenes.h"

#include "isle/game/modes.h"
#include "isle/game/motion.h"
#include "tests/isle/c/small_island.h"

enum {
    MOST = 40000,
    PICTURE_SHIP = 0,
    PICTURE_TAIL = 92,
    SHIP_COLOR = 231, /* nothing else has these two */
    TAIL_COLOR = 232,
    TEXT_ROW = 63 /* through the lines that fade in */
};

typedef struct seen {
    uint32_t time;
    int left; /* of the ship or the tail, -1: not in the picture */
    bool page;
    int text; /* pixels in the row of the text that are not the sea's */
} seen_t;

static seen_t pictures[MOST];
static int seen_count, color, first_row, last_row;

static int left_of(const uint8_t *pixels)
{
    int left = SCREEN_W;

    for (int y = first_row; y <= last_row; y++) {
        for (int x = 0; x < left; x++) {
            if (pixels[y * SCREEN_W + x] == color) {
                left = x;
            }
        }
    }

    return left == SCREEN_W ? -1 : left;
}

static void note_picture(void)
{
    const uint8_t *pixels = headless_last_pixels();
    seen_t *p = &pictures[seen_count < MOST - 1 ? seen_count++ : seen_count];

    p->time = host_time_ms();
    p->left = left_of(pixels);
    p->page = memcmp(pixels, render_shown_pixels(&g.renderer), (size_t)SCREEN_W * SCREEN_H) == 0;
    p->text = 0;

    for (int x = 0; x < SCREEN_W; x++) {
        p->text += pixels[TEXT_ROW * SCREEN_W + x] != g.renderer.pages[PAGE_CLEAN][TEXT_ROW * SCREEN_W + x] ? 1 : 0;
    }
}

static void start(bool original, unsigned fps, unsigned display)
{
    headless_on_present(NULL);
    small_island_start();
    g.modes.original = original;
    g.modes.smooth = true;
    g.modes.fps = fps;
    g.images.extra[PICTURE_SHIP].view = small_square(SHIP_COLOR, 12, 8);
    g.images.extra[PICTURE_TAIL].view = small_square(TAIL_COLOR, 12, 8);

    for (int i = 80; i < EXTRA_COUNT; i++) {
        if (g.images.extra[i].view.pixels == NULL) {
            g.images.extra[i].view = small_square(230, 12, 8);
        }
    }

    headless_set_refresh_rate(display);
    motion_set_frame_rate(&g, fps);
    g.random_seed = 1;
    seen_count = 0;
    headless_on_present(note_picture);
}

static uint32_t sail(bool original, unsigned fps, unsigned display)
{
    start(original, fps, display);
    color = SHIP_COLOR;
    first_row = 110;
    last_row = 130;
    uint32_t before = host_time_ms();

    scene_sail(&g, 1, 0, false);
    return host_time_ms() - before;
}

static int biggest_step(void)
{
    int biggest = 0;

    for (int i = 1; i < seen_count; i++) {
        if (pictures[i].left > 0 && pictures[i - 1].left > 0) {
            int step = pictures[i].left - pictures[i - 1].left;

            CHECK(step >= 0);
            biggest = step > biggest ? step : biggest;
        }
    }

    return biggest;
}

static void test_a_ship(void)
{
    uint32_t original = sail(true, 60, 60);

    CHECK(biggest_step() == 2);

    for (int i = 0; i < seen_count; i++) {
        CHECK(pictures[i].page);
    }

    uint32_t improved = sail(false, 60, 60);

    CHECK(biggest_step() == 1);
    CHECK(improved + 100 > original && original + 100 > improved);

    improved = sail(false, 30, 0);
    CHECK(biggest_step() <= 2);
    CHECK(improved + 100 > original && original + 100 > improved);
}

/* The line stays until the game itself wipes it: it is there in every picture of the slides, or in none. */
static void test_the_text_stays(void)
{
    int with_text = 0;

    sail(false, 60, 60);

    for (int i = 1; i + 1 < seen_count; i++) {
        with_text += pictures[i].text > 0 ? 1 : 0;
        CHECK(pictures[i].text > 0 || pictures[i - 1].text == 0 || pictures[i + 1].text == 0);
    }

    CHECK(with_text > seen_count / 4);
}

static void test_the_dragon(void)
{
    start(false, 60, 60);
    color = TAIL_COLOR;
    first_row = 0;
    last_row = SCREEN_H - 1;
    scene_title(&g);

    int pages = 0, on_the_way = 0, biggest = 0;

    for (int i = 1; i < seen_count; i++) {
        if (pictures[i].left > 0 && pictures[i - 1].left > 0) {
            int step = pictures[i - 1].left - pictures[i].left;

            biggest = step > biggest ? step : biggest;
            on_the_way += pictures[i].page ? 0 : 1;
            pages += pictures[i].page ? 1 : 0;
        }
    }

    CHECK(on_the_way > pages);
    CHECK(biggest > 0 && biggest <= 7); /* 20 in the original; its body hides more or less of the tail */
}

/* The end of each slide is the page that the scene drew. */
static void test_the_end_is_the_page(void)
{
    moving_sprite_t sprite;

    start(false, 60, 0);
    memset(g.renderer.pages[0], 7, sizeof g.renderer.pages[0]);
    memset(g.renderer.pages[1], 7, sizeof g.renderer.pages[1]);
    memset(g.renderer.pages[PAGE_CLEAN], 7, sizeof g.renderer.pages[PAGE_CLEAN]);
    sprite.sprite = &g.images.extra[PICTURE_SHIP];
    sprite.y = 113;

    for (int i = 0; i < 5; i++) {
        render_set_draw_page(&g.renderer, (uint8_t)(1 - g.renderer.shown_page));
        render_copy_rect(&g.renderer, PAGE_CLEAN, g.renderer.draw_page, 0, 110, SCREEN_W, 30);
        sprite.x = (int16_t)(20 + i * 12);
        render_on_screen(&g.renderer, sprite.sprite, sprite.x, sprite.y);
        render_show_page(&g.renderer, g.renderer.draw_page);
        motion_scene(&g, 110, 30, &sprite, 1);
        color = SHIP_COLOR;
        first_row = 110;
        last_row = 130;
        seen_count = 0;
        wait_two_ticks(&g);

        if (i == 0) {
            CHECK(pictures[0].page); /* nothing to slide from */
        } else {
            CHECK(pictures[1].left < 20 + i * 12 && pictures[1].left >= 20 + (i - 1) * 12);
        }

        CHECK(20 + i * 12 - pictures[seen_count - 1].left <= 3);
    }

    motion_scene(&g, 110, 30, &sprite, 1); /* it stands: that is the page */
    seen_count = 0;
    wait_two_ticks(&g);
    CHECK(pictures[seen_count - 1].page);
}

static void test_a_key_ends_it(void)
{
    for (int original = 0; original < 2; original++) {
        start(original == 1, 60, 60);
        color = SHIP_COLOR;
        headless_push(HOST_EVENT_KEY_DOWN, SC_ESC, 5000);
        headless_push(HOST_EVENT_KEY_UP, SC_ESC, 5010);
        uint32_t before = host_time_ms();

        scene_sail(&g, 1, 0, false);
        CHECK(host_time_ms() - before >= 5000 && host_time_ms() - before < 5200);
    }
}

int main(void)
{
    test_a_ship();
    test_the_text_stays();
    test_the_dragon();
    test_the_end_is_the_page();
    test_a_key_ends_it();
    return check_result();
}
