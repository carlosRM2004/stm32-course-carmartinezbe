// Punto de entrada común del firmware; llama a la aplicación seleccionada.
#include "stm32f4xx_hal.h"
#include "system.h"
#include "heartbeat.h"
#include "app.h"

int main(void)
{
    HAL_Init(); // Solicita a HAL la operación indicada para el periférico.
    SystemClock_Config();
    heartbeat_init(250U);   // Cambia el LED cada 250 ms; un ciclo completo dura 500 ms (2 Hz).
    app_init();             // Inicializa la aplicación seleccionada durante la compilación.

    while (1) {
        app_loop();         // Inicializa la aplicación seleccionada durante la compilación.
    }
}
