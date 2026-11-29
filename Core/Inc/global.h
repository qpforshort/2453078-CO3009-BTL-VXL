#ifndef CO3009_GLOBAL_H
#define CO3009_GLOBAL_H
#include <stdint.h>

typedef enum { MODE_AUTO, MODE_MANUAL, MODE_TUNING, MODE_COUNT } AppMode;
typedef enum { RED, GREEN, AMBER, COLOR_COUNT } LightColor;
typedef enum { PH_RED_GREEN, PH_RED_AMBER, PH_GREEN_RED, PH_AMBER_RED,
               PH_ALL_RED, PHASE_COUNT = PH_ALL_RED } Phase;
typedef enum { ACT_NONE, ACT_MODE, ACT_NEXT, ACT_SELECT, ACT_INC,
               ACT_DEC, ACT_CONFIRM } Action;
typedef enum { BTN_1, BTN_2, BTN_3, BTN_4, BTN_USER, BUTTON_COUNT } Button;
typedef enum { NOTICE_NONE, NOTICE_EDIT, NOTICE_RANGE, NOTICE_BALANCE,
               NOTICE_SAVED, NOTICE_CANCELLED } Notice;
typedef enum { CONFIG_OK, CONFIG_RANGE, CONFIG_BALANCE } ConfigResult;
typedef struct { uint32_t ms[COLOR_COUNT]; } TimingConfig;
typedef struct {
    AppMode mode;
    Phase phase;
    TimingConfig active, draft;
    LightColor selected;
    Notice notice;
} AppState;

/* Shared application state, as required by the report template. Main only.
 * FSMs own writes; IO adapters/tests observe it without changing active config.
 */
extern AppState g_app;
uint8_t app_init(void); /* Call after SCH_Init + software_timer_init, before tasks. */
void app_run(void);    /* Scheduler task, period 1 tick; no ISR calls. */
ConfigResult app_validate(const TimingConfig *config);
void app_change_mode(AppMode mode);
void app_output_phase(Phase phase);
uint8_t app_output_pair(LightColor road1, LightColor road2);
uint32_t app_phase_ms(Phase phase);
#endif
