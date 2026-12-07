// Interfaz de configuración del reloj y manejo de errores.
#ifndef SYSTEM_H
#define SYSTEM_H

void SystemClock_Config(void);
void Error_Handler(void);   // Deshabilita interrupciones y permanece en un bucle infinito.

#endif
