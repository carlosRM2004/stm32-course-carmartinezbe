// Interfaz para configurar la salida de reloj MCO1 en PA8.
#ifndef MCO_H
#define MCO_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MCO_SOURCE_HSI = 0,
    MCO_SOURCE_LSE, // Nombra una opción de este enum.
    MCO_SOURCE_PLL // Nombra una opción de este enum.
} mco_source_t;

bool mco_set_source(mco_source_t source);
bool mco_set_prescaler(uint32_t divisor);
uint32_t mco_get_prescaler(void);
mco_source_t mco_get_source(void);
void mco_init(void);

#endif
