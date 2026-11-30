#include "board_io.h"
#include "app_io.h"
#include <string.h>
volatile uint8_t board_raw_buttons, board_last_press, board_ready;
volatile uint8_t diag_request, diag_road, diag_bits;
volatile AppState board_lcd_view;
static BoardConfig cfg;
static uint8_t candidate[BUTTON_COUNT], stable[BUTTON_COUNT], armed[BUTTON_COUNT];
static uint32_t since[BUTTON_COUNT], last_sample;
static uint8_t sampled, pending;
static LightColor colors[2];
void board_io_init(const BoardConfig *config)
{
    unsigned i, r, c;
    cfg = *config;
    board_ready = cfg.confirmed == 1U;
    for (i=0; i<BUTTON_COUNT; ++i) {
        if (cfg.pressed[i]>1U) board_ready=0U;
        candidate[i]=stable[i]=BOARD_UNKNOWN;
        armed[i]=0U; since[i]=0U;
    }
    for (r=0;r<2U;++r) {
        for(c=0;c<COLOR_COUNT;++c) if(cfg.lamps[r][c]>3U) board_ready=0U;
        if(cfg.lamps[r][RED]==cfg.lamps[r][GREEN] ||
           cfg.lamps[r][RED]==cfg.lamps[r][AMBER] ||
           cfg.lamps[r][GREEN]==cfg.lamps[r][AMBER]) board_ready=0U;
        colors[r]=RED;
    }
    pending=sampled=board_last_press=diag_request=0U;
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
        if(cfg.pressed[i]>1U) continue;
        /* Missed observations restart the interval; catch-up is not sampling. */
        if(gap || level!=candidate[i]) {candidate[i]=level; since[i]=now;}
        if(now-since[i]<BOARD_DEBOUNCE_TICKS || stable[i]==level) continue;
        stable[i]=level;
        if(level!=cfg.pressed[i]) armed[i]=1U;
        else if(armed[i]) { pending|=(uint8_t)(1U<<i); armed[i]=0U; }
    }
}
uint8_t buttons_take_press(void)
{
    uint8_t result=pending; pending=0U; board_last_press=result; return result;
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
    /* Set road/bits first, request=1 last in debugger. Raw test, not colors.
     * Inspect one isolated lamp module at a time; never automated cycling. */
    if(diag_request) {
        uint8_t road=diag_road, bits=diag_bits;
        diag_request=0U;
        if(road<2U && bits<4U) board_write_lamp(road,bits);
    }
}
