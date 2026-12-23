#include "skate/game/scene.h"

#include <string.h>

#include "skate/game/player.h"
#include "skate/game/text.h"
#include "skate/game/wait.h"

enum {
    LAST_PUFF_FRAME = 0x42
};

static void add(picture_t *p, picture_item_t *item, uint32_t id, int x, int y, const sprite_t *sprite)
{
    item->id = id;
    item->x = (int16_t)x;
    item->y = (int16_t)y;
    item->sprite = sprite;

    if (sprite != NULL) {
        picture_add(p, item);
    }
}

void scene_add_sprite(const game_t *g, picture_t *p, uint32_t id, int x, int y, int sprite)
{
    picture_item_t item;

    memset(&item, 0, sizeof item);
    item.kind = ITEM_SPRITE;
    add(p, &item, id, x, y, game_sprite(g, sprite));
}

void scene_add_behind(const game_t *g,
                      picture_t *p,
                      uint32_t id,
                      int x,
                      int y,
                      int sprite,
                      int divisor_x,
                      int divisor_y)
{
    picture_item_t item;

    memset(&item, 0, sizeof item);
    item.kind = ITEM_BEHIND;
    item.x2 = (int16_t)divisor_x;
    item.y2 = (int16_t)divisor_y;
    add(p, &item, id, x, y, game_sprite(g, sprite));
}

static void add_actor_facing(const game_t *g, picture_t *p, const actor_t *a)
{
    picture_item_t item;

    memset(&item, 0, sizeof item);
    item.kind = ITEM_SPRITE;
    item.direction = a->direction;
    add(p, &item, a->serial, a->x, a->y, game_sprite(g, a->sprite + a->frame));
}

/* The skater or the arm, whose place on the skater, dx and dy, changes with the pose at once. */
static void add_player_part(const game_t *g, picture_t *p, uint32_t id, int dx, int dy, int sprite)
{
    picture_item_t item;

    memset(&item, 0, sizeof item);
    item.kind = ITEM_SPRITE;
    item.origin_x = (int16_t)(g->origin_x + dx);
    item.origin_y = (int16_t)(g->origin_y + dy);
    add(p, &item, id, g->player.x + dx, g->player.y + dy, game_sprite(g, sprite));
}

/* The arm, by the aim, while a shot is coming. */
static int16_t arm_sprite(const game_t *g, int16_t overlay)
{
    const player_t *p = &g->player;
    int aim = g->aim;
    bool aiming = (aim > 0 && p->pose <= 0x10) || (aim < 0 && p->pose >= 0x11 && p->pose <= 0x21);

    if (g->weapon_cooldown <= 0 || overlay < 0 || !aiming) {
        return overlay;
    }
    if (g->weapon_cooldown == 1) {
        if (aim == 1) {
            return 0x38;
        }
        if (aim >= 2 && aim <= 4) {
            return (int16_t)(aim + 0x33 - 1);
        }
        if (aim == -1) {
            return 0x3F;
        }
        if (aim >= -4 && aim <= -2) {
            return (int16_t)(0x3A - aim - 1);
        }
        return overlay;
    }
    if (aim == 1) {
        return 0x37;
    }
    if (aim == -1) {
        return 0x3E;
    }
    if (aim >= 2 && aim <= 4) {
        return 0x33;
    }
    if (aim >= -4 && aim <= -2) {
        return 0x3A;
    }
    return overlay;
}

/* scr_DrawPlayer, SKATE 1000:0321 */
static void add_player(game_t *g, picture_t *picture)
{
    player_t *p = &g->player;
    int arm_dx = 0;

    add_player_part(g, picture, ID_PLAYER, 0, 0, p->pose);
    if (p->pose <= 0x10) {
        p->overlay_sprite = 0x32;
    } else if (p->pose <= 0x21) {
        p->overlay_sprite = 0x39;
    } else {
        p->overlay_sprite = -1;
    }
    if (p->pose == 0x10 || p->pose == 0x0F) {
        arm_dx--;
    } else if (p->pose == 0x21 || p->pose == 0x20 || (p->pose >= 0 && p->pose <= 4)) {
        arm_dx++;
    }
    p->overlay_sprite = arm_sprite(g, p->overlay_sprite);
    if (p->overlay_sprite >= 0) {
        add_player_part(g, picture, ID_ARM, arm_dx, player_pose_y[p->pose], p->overlay_sprite);
    }
}

static void add_puffs(game_t *g, picture_t *p)
{
    for (int i = g->puff_count - 1; i >= 0; i--) {
        puff_t *puff = &g->puffs[i];
        g->last_slot = 2;
        scene_add_sprite(g, p, puff->serial, puff->x, puff->y, puff->frame);
        if (puff->frame == LAST_PUFF_FRAME) {
            g->puff_count--;
            *puff = g->puffs[g->puff_count];
        } else {
            puff->frame++;
        }
    }
}

picture_t *scene_record(game_t *g)
{
    game_flip_page(g);
    picture_t *p = picture_begin(&g->pictures, g->tile_set, &g->map, game_camera(g));

    for (int i = 1; i <= g->actor_top; i++) {
        const actor_t *a = &g->actors[i];

        if (a->layer == 1) {
            g->last_slot = 0;
            scene_add_behind(g, p, a->serial, a->x, a->y, a->sprite + a->frame, a->aux1, a->aux2);
        }
    }

    for (int i = g->actor_top; i >= 1; i--) {
        if (g->actors[i].layer == 2) {
            g->last_slot = 1;
            add_actor_facing(g, p, &g->actors[i]);
        }
    }

    add_puffs(g, p);
    add_player(g, p);

    for (int i = 1; i <= g->actor_top; i++) {
        if (g->actors[i].layer == 3) {
            g->last_slot = g->actor_top;
            add_actor_facing(g, p, &g->actors[i]);
        }
    }

    if (g->message_timer != 0) {
        if (g->message_timer > 0) {
            g->message_timer--;
        }

        text_record(g, p, 160 - g->message[0] * 4, g->message_y, g->message);
    }

    return p;
}

void scene_finish(game_t *g)
{
    picture_end(&g->pictures);

    if (!g->ahead) {
        picture_draw(picture_finished(&g->pictures, 0), &g->renderer);
    }
}

void scene_render_and_show(game_t *g)
{
    (void)scene_record(g);
    scene_finish(g);
    wait_show_page(g);
}

void scene_show_message(game_t *g, const uint8_t *text, int y)
{
    size_t length = text[0] < MESSAGE_SIZE - 1 ? text[0] : MESSAGE_SIZE - 1;

    g->message[0] = (uint8_t)length;
    memcpy(&g->message[1], &text[1], length);
    g->message_timer = 20;
    g->message_y = (int16_t)y;
}
