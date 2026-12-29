/* Windows that unroll, their parts, and typing. */
#include "common/random.h"
#include "isle/game/text_input.h"
#include "isle/game/window.h"
#include "tests/isle/c/small_game.h"

static uint32_t seed_after(int numbers)
{
    uint32_t seed = 1;

    for (int i = 0; i < numbers; i++) {
        random_below(&seed, 3);
    }

    return seed;
}

static int pixel(int page, int x, int y)
{
    return g.renderer.pages[page][y * SCREEN_W + x];
}

static bool same_inside(int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        size_t at = (size_t)y * SCREEN_W + (size_t)x1;

        if (memcmp(&g.renderer.pages[0][at], &g.renderer.pages[1][at], (size_t)(x2 - x1) + 1) != 0) {
            return false;
        }
    }

    return true;
}

static void open_and_unroll(void)
{
    small_game_start(false);
    g.random_seed = 1;
    window_open(&g, 40, 40, 199, 169);
    CHECK(g.random_seed == seed_after(18) && g.renderer.draw_page == 1); /* 9 rows of the edge */
    g.random_seed = 1;
    window_open(&g, 40, 40, 199, 167);
    CHECK(g.random_seed == seed_after(16));
    CHECK(pixel(1, 40, 40) == 0x2D && pixel(1, 199, 167) == 0x2D && pixel(0, 100, 100) == 0);

    uint32_t before = host_time_ms();

    window_unroll(&g);
    CHECK(g.renderer.draw_page == 0 && same_inside(32, 40, 207, 165));
    CHECK(pixel(0, 100, 39) != 0 && pixel(0, 100, 169) != 0); /* the rolls */
    CHECK(host_time_ms() - before >= 11 * 30 && host_time_ms() - before < 11 * 30 + 60); /* 64 lines by 6 */

    small_game_start(false);
    g.fast_scrolls = 1;
    window_open(&g, 40, 40, 199, 167);
    before = host_time_ms();
    window_unroll(&g);
    CHECK(same_inside(32, 40, 207, 165) && host_time_ms() - before < 100);
}

static void reveal(void)
{
    small_game_start(false);
    g.random_seed = 1;
    memset(g.renderer.pages[1], 55, sizeof g.renderer.pages[1]);

    uint32_t before = host_time_ms(), seed = 1;

    for (int i = 0; i < 80; i++) {
        random_below(&seed, 6);
    }

    window_reveal_page(&g);
    CHECK(g.random_seed == seed && same_inside(0, 0, SCREEN_W - 1, SCREEN_H - 1));
    CHECK(host_time_ms() - before > 700 && host_time_ms() - before < 1300);
}

static void buttons(void)
{
    small_game_start(false);
    window_button(&g, 50, 50, 90, 60, BUTTON_ON, SC_A);
    CHECK(g.area_count == 1 && g.areas[0].x == 49 && g.areas[0].w == 43 && g.areas[0].h == 13 &&
          g.areas[0].key == SC_A);
    CHECK(pixel(0, 50, 50) == 0xE2 && pixel(0, 60, 55) == 0xB8 && pixel(0, 90, 60) == 0x8E);
    window_button(&g, 50, 50, 90, 60, BUTTON_OFF, SC_A);
    CHECK(g.area_count == 1 && pixel(0, 60, 55) == 0x64);
    window_button(&g, 150, 50, 190, 60, BUTTON_AREA, SC_B);
    CHECK(g.area_count == 2 && pixel(0, 160, 55) == 0);
    window_text_button(&g, 50, 100, BUTTON_ON, SC_G, "Exit");
    CHECK(g.areas[2].w == 4 * 8 + 5 + 3 && pixel(0, 53, 102) == 'E' && pixel(0, 77, 102) == 't');
    window_wide_button(&g, 50, 120, 100, BUTTON_ON, SC_G, "Ex");
    CHECK(g.areas[3].w == 108 && pixel(0, 95, 122) == 'E');
}

/* Three measured with Turbo Pascal 6, the others follow from the same arithmetic. */
static void gauges(void)
{
    CHECK(window_gauge_length(21, 40, 100) == 52 && window_gauge_length(1, 40, 100) == 3);
    CHECK(window_gauge_length(126, 240, 100) == 52 && window_gauge_length(61, 200, 100) == 30);
    CHECK(window_gauge_length(6, 240, 100) == 3 && window_gauge_length(1, 200, 100) == 1);
    CHECK(window_gauge_length(0, 40, 100) == 0 && window_gauge_length(40, 40, 100) == 100);
    CHECK(window_gauge_length(50, 40, 100) == 100 && window_gauge_length(5, 0, 100) == 0);
    CHECK(window_gauge_length(-5, 40, 100) == 0 && window_gauge_length(1, 3, 100) == 33);

    small_game_start(false);
    window_gauge(&g, 20, 40, 100, 100, 100);
    CHECK(pixel(0, 149, 100) == 0x7C && pixel(0, 149, 101) == 0xA0 && pixel(0, 149, 102) == 0xC4);
    CHECK(pixel(0, 150, 100) == 0x10 && pixel(0, 199, 107) == 0x10 && pixel(0, 200, 107) == 0);
}

static void aligned_text(void)
{
    small_game_start(false);
    g.line_width = 80;
    window_text_aligned(&g, 100, 0, "ab", ALIGN_START);
    window_text_aligned(&g, 100, 10, "ab", ALIGN_MIDDLE);
    window_text_aligned(&g, 100, 20, "ab", ALIGN_END);
    CHECK(pixel(0, 100, 0) == 'a' && pixel(0, 92, 10) == 'a' && pixel(0, 164, 20) == 'a');
    g.language = HEBREW;
    window_text_aligned(&g, 100, 30, "ab", ALIGN_START);
    window_text_aligned(&g, 100, 40, "ab", ALIGN_MIDDLE);
    CHECK(pixel(0, 164, 30) == 'a' && pixel(0, 92, 40) == 'a');
}

/* ---- typing ---- */

static uint8_t text[20];

static bool typed(language_t language, const char *before, const char *keys, const char *after)
{
    small_game_start(false);
    g.language = (int8_t)language;
    memset(text, '#', sizeof text);
    text[0] = (uint8_t)strlen(before);
    memcpy(text + 1, before, strlen(before));

    for (; *keys != '\0'; keys++) {
        headless_push(HOST_EVENT_KEY_DOWN, (uint8_t)*keys, 20);
    }

    text_input(&g, 100, 100, 12, text);
    return text[0] == strlen(after) && memcmp(text + 1, after, strlen(after)) == 0;
}

/* Keys by their scan codes: A 36, B 60, C 56 (octal); Enter 34, Esc 1, Backspace 16, Delete 123, left 113, right 115. */
static void typing_english(void)
{
    CHECK(typed(ENGLISH, "", "\036\060\056\034", "abc"));
    CHECK(text[4] == ' ' && text[12] == ' ' && text[13] == '#'); /* the rest of the field stays behind the name */
    CHECK(typed(ENGLISH, "abc", "\016\036\034", "aba"));
    CHECK(typed(ENGLISH, "", "\016\016\036\034", "a"));
    CHECK(typed(ENGLISH, "abc", "\113\113\123\034", "ac"));
    CHECK(typed(ENGLISH, "abc", "\123\123\034", "abc"));
    CHECK(typed(ENGLISH, "abc", "\113\113\113\113\113\113\060\034", "bbc"));
    CHECK(typed(ENGLISH, "", "\115\115\115\115\115\115\115\115\115\115\115\115\115\115\036\034", "           a"));
    CHECK(typed(ENGLISH, "", "\036\036\036\036\036\036\036\036\036\036\036\036\060\034", "aaaaaaaaaaab"));
    CHECK(typed(ENGLISH, "abc", "\036\001", ""));
    CHECK(typed(ENGLISH, "", "\034", " "));
}

static void typing_hebrew(void)
{
    CHECK(typed(HEBREW, "", "\036\060\034", "\220\231")); /* the first letter is at the right */
    CHECK(typed(HEBREW, "", "\036\060\016\034", "\231"));
    CHECK(typed(HEBREW, "", "\016\036\034", "\231"));
    CHECK(typed(HEBREW, "", "\036\001", ""));
    CHECK(typed(HEBREW, "\220\231", "\036\034", "\231\220\231"));
}

int main(void)
{
    open_and_unroll();
    reveal();
    buttons();
    gauges();
    aligned_text();
    typing_english();
    typing_hebrew();
    return check_result();
}
