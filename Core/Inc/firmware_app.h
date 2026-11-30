#ifndef FIRMWARE_APP_H
#define FIRMWARE_APP_H
#include <stdint.h>
uint8_t firmware_init(void); /* TIM2 stopped; start only after success. */
void firmware_dispatch(void);
#endif
