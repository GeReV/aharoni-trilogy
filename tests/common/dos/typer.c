/* typer: sends key bytes to the program that runs next, at exact times, and can be its mouse; the games' test_dos.py use
 * it.
 *
 * Reads KEYS.TXT and stays in memory. There, a number is a wait in ticks of 1/18.2 s (several add up), and xHH a byte in
 * hex that the keyboard controller then delivers as if a key had sent it. Unlike DOSBox-X's AUTOTYPE it can hold several
 * keys.
 * If the first word is "mouse", it also answers interrupt 33h in place of the mouse driver, which has no hand to move it
 * in a DOSBox-X without a window: mDX,DY moves the mouse by so many counts, l and r press its buttons, L and R let them
 * go. Words joined by "+" (l+L) happen in the same tick, others one tick after the other.
 * It counts the ticks at which the PC speaker sounds, for "testhost heard": DOSBox-X without sound records only
 * silence. The count is where the BIOS leaves room for programs, at 0040:00F0; at 00F2 are the calls of the mouse.
 * A 16-bit program: wcc -ms -s, system dos. */
#include <conio.h>
#include <dos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_STEPS = 600,
    MAX_WORD = 60,
    TICK_VECTOR = 0x1C,
    MOUSE_VECTOR = 0x33,
    BUTTONS = 2,

    /* A step is a wait, or one of these. */
    IS_MOUSE = 0x4000, /* with a mouse_step_t */
    JOINED = 0x100, /* the next step of the mouse is in the same tick */
    IS_BYTE = 0x8000
};

typedef enum mouse_step {
    STEP_MOVE, /* the next two steps are the counts */
    STEP_LEFT_DOWN,
    STEP_RIGHT_DOWN,
    STEP_LEFT_UP,
    STEP_RIGHT_UP
} mouse_step_t;

typedef struct axis {
    int place, low, high;
    int ratio; /* counts for 8 places */
    int rest; /* counts, times 8, that were too few for a place */
    int moved; /* counts since the last question */
} axis_t;

typedef struct counted {
    int count, x, y; /* since the last question, and where the last one was */
} counted_t;

static unsigned steps[MAX_STEPS];
static unsigned count, at, left;
static void(__interrupt __far *next_handler)(void);
static volatile unsigned __far *const heard = (volatile unsigned __far *)MK_FP(0x40, 0xF0);
static volatile unsigned __far *const mouse_calls = (volatile unsigned __far *)MK_FP(0x40, 0xF2);

/* ---- the mouse ---- */

static axis_t across, down;
static counted_t presses[BUTTONS], releases[BUTTONS];
static unsigned held; /* a bit for each button */

static void put(axis_t *a, int place)
{
    a->place = place < a->low ? a->low : place > a->high ? a->high : place;
}

static void set_range(axis_t *a, int low, int high)
{
    a->low = low;
    a->high = high;
    put(a, a->place);
}

static void reset_axis(axis_t *a, int last, int ratio)
{
    memset(a, 0, sizeof *a);
    a->ratio = ratio;
    set_range(a, 0, last);
    put(a, (last + 1) / 2);
}

static void reset_mouse(void)
{
    reset_axis(&across, 639, 8);
    reset_axis(&down, 199, 16);
    memset(presses, 0, sizeof presses);
    memset(releases, 0, sizeof releases);
}

static void move(axis_t *a, int counts)
{
    a->moved += counts;
    a->rest += counts * 8;
    put(a, a->place + a->rest / a->ratio);
    a->rest %= a->ratio;
}

static void change(counted_t *c)
{
    c->count++;
    c->x = across.place;
    c->y = down.place;
}

static void __interrupt __far on_mouse(union INTPACK r)
{
    counted_t *c = NULL;

    (*mouse_calls)++;

    switch (r.w.ax) {
    case 0x00:
        reset_mouse();
        r.w.ax = 0xFFFF;
        r.w.bx = BUTTONS;
        break;
    case 0x03:
        r.w.bx = held;
        r.w.cx = across.place;
        r.w.dx = down.place;
        break;
    case 0x04:
        put(&across, r.w.cx);
        put(&down, r.w.dx);
        break;
    case 0x05:
        c = &presses[r.w.bx & 1];
        break;
    case 0x06:
        c = &releases[r.w.bx & 1];
        break;
    case 0x07:
        set_range(&across, r.w.cx, r.w.dx);
        break;
    case 0x08:
        set_range(&down, r.w.cx, r.w.dx);
        break;
    case 0x0B:
        r.w.cx = across.moved;
        r.w.dx = down.moved;
        across.moved = down.moved = 0;
        break;
    case 0x0F:
        across.ratio = r.w.cx;
        down.ratio = r.w.dx;
        break;
    }

    if (c != NULL) {
        r.w.ax = held;
        r.w.bx = c->count;
        r.w.cx = c->x;
        r.w.dx = c->y;
        c->count = 0;
    }
}

/* Takes the steps up to one that is not joined with the next. */
static void play_mouse(void)
{
    unsigned step;

    do {
        step = steps[at++];

        switch ((mouse_step_t)(step & 0xFF)) {
        case STEP_MOVE:
            move(&across, (int)steps[at++]);
            move(&down, (int)steps[at++]);
            break;
        case STEP_LEFT_DOWN:
        case STEP_RIGHT_DOWN:
            held |= 1 << ((step & 0xFF) - STEP_LEFT_DOWN);
            change(&presses[(step & 0xFF) - STEP_LEFT_DOWN]);
            break;
        case STEP_LEFT_UP:
        case STEP_RIGHT_UP:
            held &= ~(1 << ((step & 0xFF) - STEP_LEFT_UP));
            change(&releases[(step & 0xFF) - STEP_LEFT_UP]);
            break;
        }
    } while (step & JOINED);
}

/* ---- both ---- */

static void __interrupt __far on_tick(void)
{
    if ((inp(0x61) & 3) == 3) {
        (*heard)++;
    }

    if (left > 0) {
        left--;
    } else if (at < count &&
               ((steps[at] & IS_MOUSE) || (inp(0x64) & 3) == 0)) { /* a byte when the last one was taken */
        if (steps[at] & IS_MOUSE) {
            play_mouse();
        } else {
            outp(0x64, 0xD2);

            while (inp(0x64) & 2) {
            }

            outp(0x60, steps[at++] & 0xFF);
        }

        if (at < count && !(steps[at] & (IS_BYTE | IS_MOUSE))) {
            left = steps[at++];
        }
    }

    _chain_intr(next_handler);
}

static void add(unsigned step)
{
    if (count < MAX_STEPS) {
        steps[count++] = step;
    }
}

/* One or more, joined by "+". */
static void add_mouse(char *word)
{
    static const char letters[] = "mlrLR"; /* as mouse_step_t */

    while (word != NULL) {
        char *next = strchr(word, '+');
        const char *letter = strchr(letters, word[0]);

        add(IS_MOUSE | (next != NULL ? JOINED : 0) | (unsigned)(letter - letters));

        if (word[0] == 'm') {
            const char *comma = strchr(word, ',');

            add((unsigned)atoi(word + 1));
            add(comma != NULL ? (unsigned)atoi(comma + 1) : 0);
        }

        word = next != NULL ? next + 1 : NULL;
    }
}

int main(void)
{
    char word[MAX_WORD];
    int has_mouse = 0, after_wait = 0;
    FILE *file = fopen("KEYS.TXT", "r");

    if (file == NULL) {
        return 1;
    }

    while (fscanf(file, "%59s", word) == 1) {
        if (strcmp(word, "mouse") == 0) {
            has_mouse = 1;
        } else if (word[0] == 'x') {
            add(IS_BYTE | (unsigned)strtoul(word + 1, NULL, 16));
        } else if (strchr("mlrLR", word[0]) != NULL) {
            add_mouse(word);
        } else if (after_wait) {
            steps[count - 1] += atoi(word);
        } else {
            add(atoi(word));
        }

        after_wait = word[0] >= '0' && word[0] <= '9';
    }

    fclose(file);

    if (count == MAX_STEPS) {
        printf("typer: KEYS.TXT is too long\n");
        return 1;
    }

    if (count > 0 && !(steps[0] & (IS_BYTE | IS_MOUSE))) {
        left = steps[0];
        at = 1;
    }

    *heard = 0;
    *mouse_calls = 0;

    if (has_mouse) {
        reset_mouse();
        _dos_setvect(MOUSE_VECTOR, (void(__interrupt __far *)(void))on_mouse);
    }

    next_handler = _dos_getvect(TICK_VECTOR);
    _dos_setvect(TICK_VECTOR, on_tick);
    _dos_keep(0, FP_SEG((void __far *)steps) - _psp + 0x1000); /* the code, and all that data and stack may take */
    return 0;
}
