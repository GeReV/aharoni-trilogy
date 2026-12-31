/* test_known_files: only the files that we know are read, and only as far as they go. */
#include "common/known_files.h"

#include <stdio.h>
#include <string.h>

#include "host/files.h"
#include "tests/common/check.h"

#define ROOT "t_known_files"

static char error[1024];

static const known_file_t known[] = {
    {"ABC.DAT", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},   /* abc */
    {"EMPTY.DAT", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"}, /* nothing */
};

static void write_file(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");

    CHECK(file != NULL);

    if (file != NULL) {
        fputs(text, file);
        fclose(file);
    }
}

static bool loads(data_file_t *files, int count)
{
    return known_files_load(files, known, count, ROOT, error, sizeof error);
}

static void test_load(void)
{
    data_file_t files[2];

    files_remove_tree(ROOT);
    CHECK(files_make_directory(ROOT));
    CHECK(!loads(files, 1) && strcmp(error, "cannot read ABC.DAT in " ROOT) == 0);

    write_file(ROOT "/abc.dat", "abc"); /* as some copies have it */
    CHECK(loads(files, 1) && files[0].size == 3 && memcmp(files[0].bytes, "abc", 3) == 0);
    known_files_free(files, 1);
    CHECK(files[0].bytes == NULL);
    known_files_free(files, 1);

    CHECK(!loads(files, 2) && strcmp(error, "cannot read EMPTY.DAT in " ROOT) == 0);
    CHECK(files[0].bytes == NULL && files[1].bytes == NULL);

    CHECK(files_remove_tree(ROOT) && files_make_directory(ROOT));
    write_file(ROOT "/ABC.DAT", "abd");
    CHECK(!loads(files, 1));
    CHECK(strstr(error, ROOT "/ABC.DAT is not the ABC.DAT this game knows: sha256 a52d159f") == error);
    CHECK(strstr(error, "expected ba7816bf") != NULL && files[0].bytes == NULL);
    files_remove_tree(ROOT);
}

static void test_a_folder_name_that_is_too_long(void)
{
    static char folder[600];
    data_file_t files[1];

    memset(folder, 'x', sizeof folder - 1);
    CHECK(!known_files_load(files, known, 1, folder, error, sizeof error));
    CHECK(strstr(error, "the path is too long") != NULL);
}

static void test_blocks(void)
{
    static uint8_t bytes[] = {1, 2, 3, 0xFE, 0xFF, 6, 7, 8};
    data_file_t file = {bytes, sizeof bytes};
    file_block_t block;

    CHECK(file_block_open(&block, "A.DAT", &file, 2, 6, error, sizeof error));
    CHECK(file_block_take(&block, 1) == bytes + 2 && file_block_take(&block, 3) == bytes + 3);
    CHECK(file_block_end(&block));
    CHECK(file_block_take(&block, 1) == NULL && strcmp(error, "A.DAT: a block is longer than its place at 00006") == 0);

    CHECK(file_block_open(&block, "A.DAT", &file, 2, 6, error, sizeof error));
    CHECK(file_block_take(&block, 3) != NULL);
    CHECK(!file_block_end(&block) && strcmp(error, "A.DAT: a block ends too early at 00005") == 0);
    CHECK(file_block_take(&block, 2) == NULL);

    CHECK(!file_block_open(&block, "A.DAT", &file, 2, 9, error, sizeof error));
    CHECK(strcmp(error, "A.DAT is too short: 8 bytes") == 0);
}

int main(void)
{
    test_load();
    test_a_folder_name_that_is_too_long();
    test_blocks();
    return check_result();
}
