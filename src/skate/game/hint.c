#include "skate/game/hint.h"

#include <string.h>

#include "common/random.h"
#include "skate/game/keys.h"
#include "skate/game/scene.h"
#include "skate/game/text.h"
#include "skate/game/wait.h"

enum {
    PIECES = 21,
    HINT_LINES = 16,
    LINES_SHOWN = 4,
    FIRST_PIECE_SPRITE = 75, /* a piece's frame 0 to 4 is sprite 75 to 79 */
    PAPER_COLOR = 15
};

/* One of the 21 pieces of the hint's frame: where it is, where it goes, and its frame. */
typedef struct piece {
    int x, y, frame, tx, ty, tframe;
} piece_t;

/* game_HintStart: hint n is lines hint_start[n] to hint_start[n + 1] - 1. */
static const int hint_start[7] = {0, 1, 5, 9, 12, 15, 17};

/* game_HintLines, 1 to 16, in code page 862, the Hebrew in visual order. */
static const char *const hint_lines[HINT_LINES + 1] = {
    "",
    " \x92\x99\x98\x84 \x98\x85\x97\x8E",      /* logical 'מקור הרשע', the source of evil */
    "   \x98\x89\x92\x81",                     /* logical 'בעיר', in the city */
    " \x9A\x89\x81\x81 \x80\x96\x8E\x90",      /* logical 'נמצא בבית', is in the house */
    "\x81\x85\x87\x98\x84 \x93\x85\x91\x81",   /* logical 'בסוף הרחוב', at the end of the street */
    "  \x99\x8E\x9A\x99\x84",                  /* logical 'השתמש', use */
    "  \x99\x89\x88\x94\x81",                  /* logical 'בפטיש', the hammer */
    "\x91\x90\x8B\x84\x8C \x89\x83\x8B",       /* logical 'כדי להכנס', to get into */
    "\x8C\x94\x80\x84 \x9A\x89\x81\x8C",       /* logical 'לבית האפל', the dark house */
    "   \x9A\x80 \x80\x96\x8E",                /* logical 'מצא את', find the */
    "     \x8F\x89\x92\x84",                   /* logical 'העין', eye */
    "    \x84\x98\x91\x87\x84",                /* logical 'החסרה', that is missing */
    "     \x8F\x89\x92\x84",                   /* logical 'העין', the eye */
    "     \x87\x9A\x94\x9A",                   /* logical 'תפתח', will open */
    "  \x8A\x98\x83\x84 \x9A\x80",             /* logical 'את הדרך', the way */
    "\x99\x80\x81 \x99\x8E\x9A\x99\x84",       /* logical 'השתמש באש', use fire */
    "\x99\x80\x81 \x8D\x87\x8C\x84\x8C",       /* logical 'להלחם באש', to fight fire */
};

static void add_pieces(const game_t *g, picture_t *p, const piece_t pieces[PIECES + 1])
{
    for (int i = 1; i <= PIECES; i++) {
        scene_add_sprite(g, p, (uint32_t)(ID_HINT_PIECE + i), pieces[i].x, pieces[i].y,
                         pieces[i].frame + FIRST_PIECE_SPRITE);
    }
}

static void add_paper(picture_t *p, int x1, int y1, int x2, int y2)
{
    picture_item_t paper;

    memset(&paper, 0, sizeof paper);
    paper.id = ID_HINT_PAPER;
    paper.kind = ITEM_FILL;
    paper.color = PAPER_COLOR;
    paper.x = (int16_t)x1;
    paper.y = (int16_t)y1;
    paper.x2 = (int16_t)x2;
    paper.y2 = (int16_t)y2;
    picture_add(p, &paper);
}

/* The frame closed, its pieces on their way to where they go. */
static void place_pieces(piece_t pieces[PIECES + 1], int at_x, int at_y)
{
    for (int i = 1; i <= 3; i++) {
        piece_t *p = &pieces[i];
        p->x = at_x;
        p->y = at_y;
        p->tx = p->x - (i - 1) * 4;
        p->ty = p->y - (i - 1) * 4;
        p->frame = 4;
        p->tframe = 5 - i;
    }

    for (int i = 0; i <= 5; i++) {
        pieces[i + 4] = pieces[1];
        pieces[i + 4].tx = at_x - 12 * i - 16;
        pieces[i + 4].ty = at_y - 48 - 16;
        pieces[i + 4].tframe = 0;
        pieces[i + 4 + 6] = pieces[i + 4];
        pieces[i + 4 + 6].ty = at_y - 16;
    }

    for (int i = 0; i <= 2; i++) {
        pieces[i + 16] = pieces[4];
        pieces[i + 16].tx = at_x - 60 - 16;
        pieces[i + 16].ty = at_y - (i + 1) * 12 - 16;
        pieces[i + 16 + 3] = pieces[i + 16];
        pieces[i + 16 + 3].tx = at_x - 16;
    }
}

/* The pieces where they are, the paper between pieces 9 and 10. */
static void show_frame(game_t *g, const piece_t pieces[PIECES + 1])
{
    picture_t *p = scene_record(g);

    add_pieces(g, p, pieces);
    add_paper(p, pieces[9].x, pieces[9].y, pieces[10].x, pieces[10].y);
    scene_finish(g);
    wait_show_page(g);
}

/* Five frames: the pieces go halfway to where they go, each frame, and open. */
static void open_frame(game_t *g, piece_t pieces[PIECES + 1])
{
    for (int n = 5; n > 0; n--) {
        show_frame(g, pieces);

        for (int i = 1; i <= PIECES; i++) {
            piece_t *p = &pieces[i];
            p->x = (p->x + p->tx) / 2;
            p->y = (p->y + p->ty) / 2;

            if (p->frame > p->tframe) {
                p->frame--;
            }
        }
    }
}

/* The text, four lines a page, until a key on the last page; the pieces shake. */
static void read_text(game_t *g, piece_t pieces[PIECES + 1], int at_x, int at_y, int hint)
{
    const int end = hint_start[hint + 1];
    int first = hint_start[hint];
    bool done = false;

    do {
        picture_t *picture = scene_record(g);

        add_pieces(g, picture, pieces);
        /* the paper where the pieces go, not where they shake */
        add_paper(picture, pieces[9].tx, pieces[9].ty, pieces[10].tx, pieces[10].ty);
        int i = 0;
        do {
            if (first + i < end) {
                text_record_c(g, picture, at_x - g->scr_x * 8 - 84, at_y - g->scr_y - 62 + 10 * i,
                              hint_lines[first + i]);
            }

            i++;
        } while (!(i > 3 || first + i >= end));

        if (first + LINES_SHOWN < end) {
            text_record_c(g, picture, at_x - g->scr_x * 8 - 84, at_y - g->scr_y - 22, "...");
        }

        scene_finish(g);
        wait_show_page(g);

        if (keys_pending(&g->keys)) {
            (void)wait_key(g);
            if (first + LINES_SHOWN >= end) {
                done = true;
            } else {
                first += LINES_SHOWN;
            }
        }

        for (i = 1; i <= PIECES; i++) {
            piece_t *p = &pieces[i];
            p->x = random_below(&g->random_seed, 5) + p->tx - 2;
            p->y = random_below(&g->random_seed, 5) + p->ty - 2;
        }
    } while (!done);
}

/* Seven frames: the pieces go halfway back to (at_x, at_y), each frame, and close. */
static void close_frame(game_t *g, piece_t pieces[PIECES + 1], int at_x, int at_y)
{
    for (int n = 7; n > 0; n--) {
        show_frame(g, pieces);

        for (int i = 1; i <= PIECES; i++) {
            piece_t *p = &pieces[i];
            p->x = (at_x + p->x) / 2;
            p->y = (at_y + p->y) / 2;

            if (p->frame < 4) {
                p->frame++;
            }
        }
    }
}

/* msg_ShowHint, SKATE 1000:64dc */
void hint_show(game_t *g, int x, int y, int hint)
{
    piece_t pieces[PIECES + 1] = {{0}}; /* from 1, as in the original */
    const camera_t before = game_camera(g);

    if (y - 80 < g->scr_y) {
        g->scr_y = (int16_t)(y - 80);
    }

    if (x - 76 - 8 < g->scr_x * 8) {
        g->scr_x = (int16_t)((x - 76 - 8) / 8);
    }

    if (game_camera(g).x != before.x || game_camera(g).y != before.y) {
        picture_reset(&g->pictures); /* the view jumps */
    }

    place_pieces(pieces, x, y);
    open_frame(g, pieces);
    read_text(g, pieces, x, y, hint);
    close_frame(g, pieces, x, y);
}
