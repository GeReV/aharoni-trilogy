/* What is taken for a file of songs. */
#include "isle/game/songs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tests/common/check.h"

enum {
    GOOD_SIZE = 1 + 2 + 10 + 2 + 5
};

static const uint8_t good[GOOD_SIZE] = {2,                               /* tracks */
                                        10, 0, 0, 0, 0x20, 7, 0, 3, 0, 0x30, 0, 0, /* two events */
                                        5,  0, 0, 0, 0x30, 0, 0};

static songs_t songs;

/* On a copy of the right size, so that the sanitizers see a read outside it. */
static bool parses(const uint8_t *bytes, long size)
{
    uint8_t *copy = malloc((size_t)size + (size == 0));

    if (copy == NULL) {
        return false;
    }

    memcpy(copy, bytes, (size_t)size);

    bool fine = songs_parse(&songs, copy, size);

    free(copy);
    return fine;
}

static bool parses_with(int at, uint8_t value)
{
    uint8_t bytes[GOOD_SIZE];

    memcpy(bytes, good, sizeof bytes);
    bytes[at] = value;
    return parses(bytes, sizeof bytes);
}

static void test_good(void)
{
    CHECK(songs_parse(&songs, good, sizeof good));
    CHECK(songs.count == 2 && songs.tracks[0].event_count == 2 && songs.tracks[1].event_count == 1);
    CHECK(songs.tracks[0].events == good + 3 && songs.tracks[1].events == good + 15);
}

static void test_damaged(void)
{
    static const uint8_t none[1] = {0};
    static uint8_t many[1 + 17 * 7];

    CHECK(parses(good, sizeof good));

    for (long size = 0; size < GOOD_SIZE; size++) {
        CHECK(!parses(good, size));
        CHECK(songs.count == 0);
    }

    CHECK(!parses(none, 1));
    CHECK(!parses_with(0, 3)); /* a track that is not there */
    CHECK(!parses_with(0, 200));
    CHECK(!parses_with(1, 9)); /* no whole number of events */
    CHECK(!parses_with(2, 0xFF)); /* beyond the end */
    CHECK(!parses_with(10, 0x10)); /* no end */
    CHECK(!parses_with(13, 0)); /* no events */

    many[0] = 17;

    for (int i = 0; i < 17; i++) {
        many[1 + i * 7] = 5;
        many[1 + i * 7 + 4] = 0x30;
    }

    CHECK(!parses(many, sizeof many));
    many[0] = 16;
    CHECK(parses(many, 1 + 16 * 7));
}

static void test_no_file(void)
{
    char error[200] = "";

    CHECK(!songs_load(&songs, "no such folder", error, sizeof error));
    CHECK(strstr(error, "music.mbk") != NULL);
    songs_free(&songs);
}

static bool loads(const uint8_t *bytes, size_t size, size_t zeros, char *error)
{
    FILE *file = fopen("music.mbk", "wb");

    if (file == NULL) {
        return false;
    }

    fwrite(bytes, 1, size, file);

    while (zeros-- > 0) {
        putc(0, file);
    }

    fclose(file);

    bool fine = songs_load(&songs, ".", error, 200);

    remove("music.mbk");
    return fine;
}

static void test_files(void)
{
    char error[200] = "";

    CHECK(loads(good, sizeof good, 0, error) && songs.count == 2);
    songs_free(&songs);
    CHECK(!loads(good, sizeof good - 1, 0, error) && strstr(error, "damaged") != NULL);
    CHECK(!loads(good, 0, 0, error) && strstr(error, "damaged") != NULL);
    CHECK(!loads(good, sizeof good, 1000000, error) && strstr(error, "damaged") != NULL);
}

int main(void)
{
    test_good();
    test_damaged();
    test_no_file();
    test_files();
    return check_result();
}
