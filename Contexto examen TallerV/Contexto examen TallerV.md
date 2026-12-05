# Contexto del Examen Taller V

Última actualización: 2026-12-05

Este documento reúne los requisitos del examen, las decisiones del proyecto, los conceptos ya revisados y el estado de los archivos. Sirve para retomar el trabajo sin repetir la exploración inicial.

## Cómo trabajar

- El estudiante quiere comprender cada línea y prefiere escribir el código por sí mismo.
- Avanzar en pasos pequeños: explicar el propósito, indicar qué archivo y qué parte editar, esperar el cambio y revisarlo antes de seguir.
- No entregar módulos completos para copiar sin explicar; usar fragmentos pequeños y relacionarlos con HAL y el hardware.
- El proyecto usa STM32F411RE, C y HAL, en VS Code/CMake.
- La app del examen debe seleccionarse en tiempo de compilación con CMake. No se cambia de app en tiempo de ejecución.

## Equipo y periféricos previstos

- Placa: NUCLEO-F411RE, MCU STM32F411RE.
- Joystick analógico: VRx propuesto en PA4, VRy en PA1 y botón SW en PA0; alimentación a 3.3 V y GND común.
- RTC: módulo marcado `RTC-I2C-TINY`; falta confirmar el circuito integrado exacto, su alimentación y si SDA/SCL tienen pull-ups a 5 V.
- LCD: 2004A con interfaz I2C de cuatro pines; falta confirmar la dirección y el voltaje del adaptador I2C.
- LED RGB: ánodo común; el común debe ir a 3.3 V y cada color requiere su propia resistencia limitadora. La salida será PWM y el nivel lógico activo queda invertido por el ánodo común.
- Pin MCO1: PA8. La rúbrica exige mantener activa esta salida; por eso PA8 no debe asignarse también a un canal PWM mientras MCO1 esté en uso.
- El mapa final de pines todavía no está cerrado. PA6/PA7 se propusieron antes para SDA/SCL, pero hay que verificar las funciones alternativas del STM32F411 antes de cablear. Para I2C1, PB8/PB9 o PB6/PB7 son candidatos habituales. También hay que elegir pines PWM compatibles con temporizadores y DMA.
- No conectar al STM32 señales I2C elevadas a 5 V. Medir SDA/SCL respecto de GND o verificar el esquema del módulo; usar conversión bidireccional de nivel si los pull-ups son a 5 V.

## Requisitos de la rúbrica

Fuente: [Examen_TallerV_2026-S2.pdf](../Artifacts/Examen_TallerV_2026-S2.pdf).

1. LED de estado visible, con parpadeo de 250 ms controlado independientemente por un temporizador.
2. Procesador a 100 MHz.
   - Mantener MCO1 activo para observar HSI, LSE y PLL.
   - Permitir por comandos UART seleccionar fuente MCO1 (HSI/LSE/PLL) y prescaler.
3. UART con DMA y al menos 10 comandos verificables. Los subrequisitos enumerados suman 11 acciones/comandos mínimos: `help`, dos para MCO1, cuatro para RTC, dos para sensor y dos para salida.
4. RTC verificable mediante comandos UART.
5. Si al estudiante le corresponde ADC: dos canales, 12 bits, muestreo configurable y disparado externamente por temporizador usando `EXTEN`/`EXTSEL`, dos arreglos de 512 muestras y un comando UART para presentar los datos.
6. Si le corresponde acelerómetro: MPU-6050 a 1 kHz mediante su interrupción, tres arreglos de 512 muestras y presentación por UART.
7. Elemento de salida controlable por comandos UART.
8. Display LCD u OLED que muestre información del RTC, sensor y elemento de salida, en pantallas/modos distintos si se desea.
9. Sustentación oral.

La elección del sensor asignado aún debe confirmarse con el profesor. El joystick puede aportar dos entradas analógicas para ADC, pero no asumir que eso sustituye el sensor asignado sin verificarlo.

La rúbrica contiene una discrepancia: en la descripción dice que la sustentación vale 50 puntos, mientras que el ítem 9 indica 40. Preguntar al profesor cuál valor aplica. La fecha de entrega indicada es lunes 7 de diciembre de 2026 antes del mediodía.

## Documentos de apoyo disponibles

Todos están en `Artifacts/` y no se duplicaron en el directorio del examen.

- [Examen_TallerV_2026-S2.pdf](../Artifacts/Examen_TallerV_2026-S2.pdf): rúbrica y requisitos.
- [ADC on the NUCLEO-F411RE — Polling, Interrupts and DMA, Step by Step (Copy).pdf](../Artifacts/ADC%20on%20the%20NUCLEO-F411RE%20%E2%80%94%20Polling%2C%20Interrupts%20and%20DMA%2C%20Step%20by%20Step%20(Copy).pdf): fundamentos y ejemplos ADC, interrupción y DMA; adaptar canales, frecuencia y buffers a la rúbrica.
- [STM32F4 DMA Reference (Copy).pdf](../Artifacts/STM32F4%20DMA%20Reference%20(Copy).pdf): modelo conceptual de DMA, streams, canales y transferencias.
- [DMA Breathing LED (Copy).pdf](../Artifacts/DMA%20Breathing%20LED%20(Copy).pdf): ejemplo de PWM y DMA para un canal; la salida RGB de tres canales requiere adaptar el ejemplo.
- [I2C on the NUCLEO-F411RE — Reading the MPU-6050 Accelerometer, Step by Step (Copy).pdf](../Artifacts/I2C%20on%20the%20NUCLEO-F411RE%20%E2%80%94%20Reading%20the%20MPU-6050%20Accelerometer%2C%20Step%20by%20Step%20(Copy).pdf): ejemplo de I2C con MPU-6050, no es una guía directa del RTC ni del LCD.

## Conceptos ya trabajados

### Firmware y compilación

- Firmware: programa compilado que se carga en Flash y ejecuta el STM32.
- CMake selecciona archivos y dirige compilación/enlace; el STM32 ejecuta las instrucciones compiladas, no `CMakeLists.txt`.
- `APP` selecciona qué `app.c` se compila. `app_init()` se llama una vez; `app_loop()` se repite dentro de `while (1)`.
- En la app `blinky` copiada, `app_init()` y `app_loop()` están vacías. El heartbeat corre independientemente mediante TIM2.

### Interrupción y callback

El temporizador genera el evento; NVIC conduce a `TIM2_IRQHandler()`, que llama a `HAL_TIM_IRQHandler()`. HAL procesa el evento y llama a `HAL_TIM_PeriodElapsedCallback()`. La callback del proyecto comprueba que el evento sea de TIM2 y conmuta el LED. La callback no genera la interrupción.

### UART, DMA y comandos

- USART2 es el periférico físico; en el modo asíncrono usado se comporta como UART. En la NUCLEO, ST-LINK expone USART2 por USB como puerto serial virtual para CoolTerm.
- `115200 8N1`: velocidad 115200 baudios; 8 bits de datos por carácter; N = sin paridad; 1 bit de parada al final de cada carácter. CoolTerm y el micro deben coincidir.
- El bit de parada termina un carácter UART, no toda la línea de comando.
- DMA copia bytes del periférico a RAM sin que la CPU copie cada byte. No interpreta el contenido.
- El código detecta `\r` y/o `\n` para cerrar la línea. `\r` es retorno de carro; `\n` es avance de línea. En C, `\0` termina una cadena en memoria y no es el terminador de línea UART.
- El parser divide texto como `blink 500` en nombre (`blink`) y argumento (`500`), y lo identifica como comando conocido. `commands_execute()` realiza una acción preprogramada; CoolTerm no modifica el código fuente ni ejecuta C arbitrario.
- En la app `pingpong` de Tarea 3, la callback UART marca el bloque DMA listo y el `app_loop()` procesa los bytes fuera de la interrupción.

### Árbol de reloj

- HSI es el oscilador interno de 16 MHz.
- PLL combina división y multiplicación para obtener otras frecuencias.
- HCLK es el reloj tras el divisor AHB; PCLK1/PCLK2 son relojes de APB1/APB2.
- Dividir entre 1 conserva la frecuencia.
- Para la configuración diseñada: HSI 16 MHz / PLLM 8 = 2 MHz de entrada VCO; × PLLN 200 = 400 MHz VCO; / PLLP 4 = PLL de 100 MHz. Luego AHB /1 = HCLK 100 MHz, APB1 /2 = PCLK1 50 MHz y APB2 /1 = PCLK2 100 MHz.
- F411 requiere escala de voltaje adecuada para 100 MHz y tres wait states de Flash con la alimentación normal de la NUCLEO. Consultar [RM0383](https://www.st.com/resource/en/reference_manual/rm0383-stm32f411xce-advanced-armbased-32bit-mcus-stmicroelectronics.pdf) y [datasheet STM32F411](https://www.st.com/resource/en/datasheet/stm32f411cc.pdf).

## Estado del proyecto en el repositorio

Proyecto de trabajo: `Talleres/Examen_TallerV/`. Es una copia de `Talleres/Tarea_3/Tarea_3/`; se excluyó `build/` para evitar reutilizar archivos generados. Los PDFs permanecen en `Artifacts/`.

Hecho:

- Se cambió `project(Tarea_3)` y `set(PROJECT_NAME Tarea_3)` a `Examen_TallerV` en CMake.
- Se creó `Core/app_examen/app.c` con `#include "app.h"` y funciones vacías `app_init()`/`app_loop()`.
- Se configuró `APP` con valor `examen` y se agregó `APP_DIR_examen`.
- En `Core/common/system.c` se agregó `stm32f4xx_hal_pwr_ex.h`, habilitación de reloj PWR, selección `PWR_REGULATOR_VOLTAGE_SCALE1` y parámetros PLL: HSI, M=8, N=200, P=4 y Q=4. Se corrigió el nombre de la macro de escala de voltaje.

Pendiente / revisar antes de compilar:

- En `CMakeLists.txt` quedaron dos llamadas `set_property(CACHE APP PROPERTY STRINGS ...)`; la segunda conserva la lista antigua sin `examen` y puede ocultar la opción en el selector del IDE. Consolidarlas en una sola lista que incluya `examen`.
- En `system.c`, `SYSCLKSource` todavía selecciona HSI; AHB/APB1/APB2 todavía están en `/1`; la latencia sigue en `FLASH_LATENCY_0`. Falta cambiar a PLL, AHB `/1`, APB1 `/2`, APB2 `/1` y `FLASH_LATENCY_3`.
- Actualizar comentarios que todavía describen 16 MHz/HSI.
- Comprobar retornos de `HAL_RCC_OscConfig()` y `HAL_RCC_ClockConfig()` y manejar errores.
- `PLLQ=4` no configura la frecuencia del procesador; es otra salida del PLL y no se usa actualmente. No asumir que produce un reloj válido de 48 MHz para USB.
- Aún no se ha confirmado compilación/carga en placa después de estos cambios.
- La copia conserva varios archivos y apps de Tarea 3; todavía no se han eliminado, para poder estudiarlos antes de decidir qué reutilizar.

El árbol de trabajo del repositorio ya tenía otros cambios y archivos ajenos a esta carpeta antes de continuar. No revertirlos ni modificarlos al trabajar en el examen.

## Próximos pasos sugeridos

1. Corregir la propiedad duplicada de `APP` en CMake.
2. Completar el reloj a 100 MHz y entender cada campo antes de compilar/cargar.
3. Verificar heartbeat independiente de 250 ms y después preparar MCO1 en PA8.
4. Diseñar y aprender UART/DMA/parser con comandos pequeños antes de agregar los diez o más comandos requeridos.
5. Confirmar con el profesor si corresponde ADC o acelerómetro.
6. Cerrar mapa de pines y voltajes de RTC/LCD antes de cablear; implementar I2C y validar cada módulo por separado.
7. Implementar ADC/DMA o acelerómetro según asignación; buffers de 512 muestras.
8. Implementar PWM/DMA para RGB común ánodo con comandos de colores, secuencia y velocidad.
9. Integrar pantallas del LCD para RTC, sensor y salida; preparar pruebas y sustentación explicando cada cable y cada sentencia.
