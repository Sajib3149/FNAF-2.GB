#include <gb/gb.h>
#include <gbdk/console.h>
#include <stdio.h>
#include <stdint.h>

typedef enum {
    STATE_TITLE = 0,
    STATE_INTRO,
    STATE_PLAY,
    STATE_JUMPSCARE,
    STATE_GAMEOVER,
    STATE_WIN
} GameState;

static GameState state = STATE_TITLE;
static uint8_t night = 1;
static uint8_t hour = 0;
static uint16_t ticks = 0;
static uint16_t state_ticks = 0;

static uint8_t battery = 100;
static uint8_t music_box = 100;
static uint8_t mask_on = 0;
static uint8_t monitor_on = 0;
static uint8_t flashlight_on = 0;
static uint8_t bb_disabled_light = 0;
static uint8_t selected_cam = 5;
static uint8_t puppet_escaped = 0;
static uint16_t puppet_timer = 450;

static void sfx_click(void) {
    NR10_REG = 0x00; NR11_REG = 0x80; NR12_REG = 0x71; NR13_REG = 0x40; NR14_REG = 0xC7;
}

static void sfx_alert(void) {
    NR41_REG = 0x10; NR42_REG = 0xB2; NR43_REG = 0x42; NR44_REG = 0xC0;
}

static void reset_night(uint8_t n) {
    night = n; hour = 0; ticks = 0; battery = 100; music_box = 100;
    mask_on = 0; monitor_on = 0; flashlight_on = 0; bb_disabled_light = 0;
    selected_cam = 5; puppet_escaped = 0; puppet_timer = 450;
}

static void draw_hud(void) {
    cls();
    if (state == STATE_TITLE) {
        printf("FNAF 2 GB EDITION\n\nPRESS START OR A\nTO BEGIN NIGHT 1");
    } else if (state == STATE_INTRO) {
        printf("NIGHT %d\n12:00 AM\nGET READY...", night);
    } else if (state == STATE_PLAY) {
        printf("N:%d  %d:00 AM\nBAT:%3d  MB:%3d\n", night, hour == 0 ? 12 : hour, battery, music_box);
        printf("CAM:%02d %s\n", selected_cam + 1, monitor_on ? "ON " : "OFF");
        printf("MASK:%s LIT:%s\n", mask_on ? "ON " : "OFF", flashlight_on ? "ON " : "OFF");
        if (puppet_escaped) printf("\nPUPPET ESCAPED!\n%d", puppet_timer / 60);
    } else if (state == STATE_JUMPSCARE) {
        printf("\n\n   JUMPSCARE!");
    } else if (state == STATE_GAMEOVER) {
        printf("GAME OVER\n\nSTART: RETRY N%d", night);
    } else if (state == STATE_WIN) {
        printf("6:00 AM\nNIGHT %d CLEAR!\n\nSTART: NEXT", night);
    }
}

static void update_play(uint8_t joy, uint8_t prev) {
    uint8_t pressed = joy & (uint8_t)(~prev);

    if ((pressed & J_B) && !mask_on) {
        monitor_on = !monitor_on;
        if (monitor_on) flashlight_on = 0;
        sfx_click();
    }
    if ((pressed & J_A) && !monitor_on) {
        mask_on = !mask_on;
        if (mask_on) flashlight_on = 0;
        sfx_click();
    }

    if (monitor_on) {
        if (pressed & J_LEFT)  { selected_cam = (selected_cam == 0) ? 5 : (uint8_t)(selected_cam - 1); sfx_click(); }
        if (pressed & J_RIGHT) { selected_cam = (selected_cam == 5) ? 0 : (uint8_t)(selected_cam + 1); sfx_click(); }
        if (selected_cam == 5 && (joy & J_A) && !puppet_escaped && music_box < 100) {
            music_box++;
        }
    }

    flashlight_on = (!monitor_on && !mask_on && !bb_disabled_light && battery > 0 && (joy & J_SELECT)) ? 1 : 0;

    ticks++;
    if ((ticks % 30) == 0) {
        if (flashlight_on && battery > 0) battery--;
        if (!(monitor_on && selected_cam == 5 && (joy & J_A))) {
            uint8_t drain = (uint8_t)(1 + (night >> 1));
            music_box = (music_box > drain) ? (uint8_t)(music_box - drain) : 0;
        }
    }

    if (music_box == 0 && !puppet_escaped) {
        puppet_escaped = 1;
        sfx_alert();
    }
    if (puppet_escaped) {
        if (puppet_timer > 0) puppet_timer--;
        else { state = STATE_JUMPSCARE; state_ticks = 70; sfx_alert(); }
    }

    if (ticks >= 2280) {
        ticks = 0;
        hour++;
        if (hour >= 6) state = STATE_WIN;
    }
}

void main(void) {
    uint8_t prev_joy = 0;
    NR52_REG = 0x80; NR50_REG = 0x77; NR51_REG = 0xFF;
    DISPLAY_ON; SHOW_BKG;

    while (1) {
        uint8_t joy = joypad();
        uint8_t pressed = joy & (uint8_t)(~prev_joy);

        switch (state) {
            case STATE_TITLE:
                if (pressed & (J_START | J_A)) { reset_night(1); state = STATE_INTRO; state_ticks = 120; sfx_click(); }
                break;
            case STATE_INTRO:
                if (state_ticks > 0) state_ticks--; else state = STATE_PLAY;
                break;
            case STATE_PLAY:
                update_play(joy, prev_joy);
                break;
            case STATE_JUMPSCARE:
                if (state_ticks > 0) state_ticks--; else state = STATE_GAMEOVER;
                break;
            case STATE_GAMEOVER:
                if (pressed & (J_START | J_A)) { reset_night(night); state = STATE_INTRO; state_ticks = 120; }
                break;
            case STATE_WIN:
                if (pressed & (J_START | J_A)) { reset_night(night < 5 ? (uint8_t)(night + 1) : 1); state = STATE_INTRO; state_ticks = 120; }
                break;
        }

        if ((ticks % 6) == 0 || pressed) draw_hud();
        prev_joy = joy;
        wait_vbl_done();
    }
}
