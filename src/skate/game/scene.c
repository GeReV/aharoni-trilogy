#include "skate/game/scene.h"

#include <string.h>

#include "skate/game/player.h"
#include "skate/game/text.h"
#include "skate/game/wait.h"

enum {
    LAST_PUFF_FRAME = 0x42
};

static void draw(game_t *g, int x, int y, int sprite)
{
    const sprite_t *s = game_sprite(g, sprite);
    if (s != NULL) {
        render_sprite(&g->renderer, s, x, y, game_camera(g));
    }
}

static void draw_actor_facing(game_t *g, const actor_t *a)
{
    const sprite_t *s = game_sprite(g, a->sprite + a->frame);
    if (s != NULL) {
        render_sprite_facing(&g->renderer, s, a->x, a->y, a->direction, game_camera(g));
    }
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
static void draw_player(game_t *g)
{
    player_t *p = &g->player;
    int arm_x = p->x;

    draw(g, p->x, p->y, p->pose);
    if (p->pose <= 0x10) {
        p->overlay_sprite = 0x32;
    } else if (p->pose <= 0x21) {
        p->overlay_sprite = 0x39;
    } else {
        p->overlay_sprite = -1;
    }
    if (p->pose == 0x10 || p->pose == 0x0F) {
        arm_x--;
    } else if (p->pose == 0x21 || p->pose == 0x20 || (p->pose >= 0 && p->pose <= 4)) {
        arm_x++;
    }
    p->overlay_sprite = arm_sprite(g, p->overlay_sprite);
    if (p->overlay_sprite >= 0) {
        draw(g, arm_x, player_pose_y[p->pose] + p->y, p->overlay_sprite);
    }
}

static void draw_puffs(game_t *g)
{
    for (int i = g->puff_count - 1; i >= 0; i--) {
        puff_t *puff = &g->puffs[i];
        g->last_slot = 2;
        draw(g, puff->x, puff->y, puff->frame);
        if (puff->frame == LAST_PUFF_FRAME) {
            g->puff_count--;
            *puff = g->puffs[g->puff_count];
        } else {
            puff->frame++;
        }
    }
}

void scene_render(game_t *g)
{
    camera_t camera = game_camera(g);

    game_flip_page(g);
    render_tile_map(&g->renderer, g->tile_set, &g->map, camera);
    for (int i = 1; i <= g->actor_top; i++) {
        const actor_t *a = &g->actors[i];
        if (a->layer == 1) {
            const sprite_t *s = game_sprite(g, a->sprite + a->frame);
            g->last_slot = 0;
            if (s != NULL) {
                render_sprite_behind(&g->renderer, s, a->x, a->y, a->aux1, a->aux2, camera);
            }
        }
    }
    for (int i = g->actor_top; i >= 1; i--) {
        if (g->actors[i].layer == 2) {
            g->last_slot = 1;
            draw_actor_facing(g, &g->actors[i]);
        }
    }
    draw_puffs(g);
    draw_player(g);
    for (int i = 1; i <= g->actor_top; i++) {
        if (g->actors[i].layer == 3) {
            g->last_slot = g->actor_top;
            draw_actor_facing(g, &g->actors[i]);
        }
    }
    if (g->message_timer != 0) {
        if (g->message_timer > 0) {
            g->message_timer--;
        }
        text_draw(g, 160 - g->message[0] * 4, g->message_y, g->message);
    }
}

void scene_render_and_show(game_t *g)
{
    scene_render(g);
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
