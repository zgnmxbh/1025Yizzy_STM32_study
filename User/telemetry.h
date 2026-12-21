#ifndef __TELEMETRY_H
#define __TELEMETRY_H

#include "stm32f10x.h"

/* Reset the adaptive uploader when MQTT (re)connects. */
void Telemetry_Reset(void);

/* Call frequently (around 100 ms). Returns 1 when a telemetry JSON string
 * should be published, and writes the null-terminated JSON into out. */
uint8_t Telemetry_Step(uint32_t now_ms, uint8_t valid, uint8_t temp, uint8_t humi,
                       uint32_t steps, char *out, uint16_t out_size);

#endif /* __TELEMETRY_H */
