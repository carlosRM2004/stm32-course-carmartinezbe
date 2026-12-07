// Interfaz común de inicialización y ejecución de la aplicación.
#ifndef APP_H
#define APP_H

void app_init(void);   // Se llama una vez después de configurar el reloj y el LED de latido.
void app_loop(void);   // Se llama repetidamente desde el bucle infinito de main.

#endif
