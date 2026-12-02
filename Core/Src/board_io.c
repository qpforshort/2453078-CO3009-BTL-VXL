#include "board_io.h"
#include "app_io.h"
#include <string.h>
volatile uint8_t board_raw_buttons, board_last_press, board_ready;
volatile uint8_t board_last_long;
volatile uint8_t diag_request, diag_road, diag_bits;
volatile AppState board_lcd_view;
static BoardConfig cfg;
static uint8_t candidate[BUTTON_COUNT], stable[BUTTON_COUNT], armed[BUTTON_COUNT];
static uint32_t since[BUTTON_COUNT], down_since[BUTTON_COUNT], last_sample;
static uint8_t tracking[BUTTON_COUNT], long_pending;
static uint8_t sampled, pending;
static LightColor colors[2];
uint8_t board_config_valid(const BoardConfig *config)
{
    if (config->confirmed != 1U) return 0U;
    for (unsigned i = 0U; i < BUTTON_COUNT; ++i)
        if (config->pressed[i] > 1U &&
            !(i == BTN_USER && config->pressed[i] == BOARD_PRESS_FROM_IDLE)) return 0U;
    for (unsigned r = 0U; r < 2U; ++r) {
        const uint8_t *lamp = config->lamps[r];
        if (lamp[RED] > 3U || lamp[GREEN] > 3U || lamp[AMBER] > 3U ||
            lamp[RED] == lamp[GREEN] || lamp[RED] == lamp[AMBER] ||
            lamp[GREEN] == lamp[AMBER]) return 0U;
    }
    return 1U;
}
void board_io_init(const BoardConfig *config)
{
    cfg = *config;
    board_ready = board_config_valid(config);
    for (unsigned i = 0U; i < BUTTON_COUNT; ++i) {
        candidate[i] = stable[i] = BOARD_UNKNOWN;
        armed[i] = 0U; since[i] = 0U;
        tracking[i] = 0U; down_since[i] = 0U;
    }
    colors[0] = colors[1] = RED;
    pending=sampled=board_last_press=board_last_long=long_pending=diag_request=0U;
    last_sample=0U;
    /* LOW startup remains unverified when the map is unknown. */
    if(board_ready) {
        board_write_lamp(0U,cfg.lamps[0][RED]);
        board_write_lamp(1U,cfg.lamps[1][RED]);
    }
}
void board_poll(uint32_t now)
{
    unsigned i;
    uint8_t gap=(uint8_t)(sampled && now-last_sample>1U);
    if(sampled && now==last_sample) return;
    sampled=1U; last_sample=now;
    board_raw_buttons=board_read_buttons();
    for(i=0;i<BUTTON_COUNT;++i) {
        uint8_t level=(uint8_t)((board_raw_buttons>>i)&1U);
        uint8_t learn_idle=(uint8_t)(i==BTN_USER && cfg.pressed[i]==BOARD_PRESS_FROM_IDLE);
        if(cfg.pressed[i]>1U && !learn_idle) continue;
        /* Missed observations restart the interval; catch-up is not sampling. */
        if(gap || level!=candidate[i]) {candidate[i]=level; since[i]=now;}
        if(gap) tracking[i]=0U; /* No long event from an unobserved interval. */
        if(now-since[i]<BOARD_DEBOUNCE_TICKS) continue;
        /* The first stable USER level is idle; setup itself emits no press. */
        if(learn_idle) cfg.pressed[i]=(uint8_t)(level^1U);
        if(stable[i]!=level) {
            stable[i]=level;
            if(level!=cfg.pressed[i]) {
                armed[i]=1U; tracking[i]=0U;
            } else if(armed[i]) {
                pending|=(uint8_t)(1U<<i); armed[i]=0U;
                tracking[i]=1U; down_since[i]=now;
            }
        }
        if(tracking[i] && level==cfg.pressed[i] && now-down_since[i]>=BOARD_LONG_PRESS_TICKS) {
            long_pending|=(uint8_t)(1U<<i);
            tracking[i]=0U;
        }
    }
}
uint8_t buttons_take_press(void)
{
    uint8_t result=pending; pending=0U; board_last_press=result; return result;
}
uint8_t board_take_long_press(void)
{
    uint8_t result=long_pending; long_pending=0U; return result;
}
void traffic_set(uint8_t road, LightColor color)
{
    if(!board_ready || road>1U || (unsigned)color>=COLOR_COUNT) return;
    if(color==GREEN && colors[1U-road]==GREEN) color=RED;
    board_write_lamp(road,cfg.lamps[road][color]);
    colors[road]=color;
}
void lcd_show(const AppState *view) { board_lcd_view=*view; }
void board_diagnostic(void)
{
    (void)buttons_take_press();
    uint8_t long_event = board_take_long_press();
    if (long_event) board_last_long = long_event;
    /* Set road/bits first, request=1 last in debugger. Raw test, not colors.
     * Inspect one isolated lamp module at a time; never automated cycling. */
    if(diag_request) {
        uint8_t road=diag_road, bits=diag_bits;
        diag_request=0U;
        if(road<2U && bits<4U) board_write_lamp(road,bits);
    }
}
