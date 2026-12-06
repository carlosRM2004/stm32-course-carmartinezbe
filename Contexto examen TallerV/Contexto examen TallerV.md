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
- Sensor asignado: ADC con joystick analógico. Se usarán VRx y VRy como los dos canales analógicos de adquisición requeridos.
- Joystick: VRx en PA4 (ADC1_IN4), VRy en PA1 (ADC1_IN1) y botón SW en PA0 (entrada digital); alimentación a 3.3 V y GND común.
- RTC: el módulo `RTC-I2C-TINY` usa el integrado DS1307. El DS1307 requiere VCC de 4.5–5.5 V y su SDA es open-drain, por lo que se debe verificar a qué tensión elevan SDA/SCL las resistencias pull-up del módulo antes de conectarlo a la NUCLEO. Si están elevadas a 5 V, usar un traductor bidireccional de nivel o una configuración documentada que mantenga las líneas a 3.3 V. Fuente: [datasheet DS1307 de Analog Devices](https://www.analog.com/media/en/technical-documentation/data-sheets/ds1307.pdf).
- Display: OLED blanco de 1.3 pulgadas, resolución 128×64, controlador SH1106 e interfaz I2C de cuatro pines. La ficha del proveedor indica alimentación de 3.3–5 V; falta confirmar dirección I2C y que las pull-ups del módulo queden a un nivel seguro para el STM32. Fuente: [ficha OLED-1.3BL1106](https://www.didacticaselectronicas.com/shop/oled-1-3bl1106-display-oled-1-3-pulgadas-blanco-sh1106-24064).
- LED RGB: cátodo común; el común debe ir a GND y cada color requiere su propia resistencia limitadora. La salida PWM es activa en nivel alto.
- Pin MCO1: PA8. La rúbrica exige mantener activa esta salida; por eso PA8 no debe asignarse también a un canal PWM mientras MCO1 esté en uso.
- Pines elegidos por el estudiante: joystick VRx=PA4, VRy=PA1, SW=PA0; bus I2C compartido por RTC y OLED con SDA=PB9 y SCL=PB8; LED RGB de cátodo común con rojo=PA6, verde=PA7 y azul=PB0.
- El mapa I2C coincide con I2C1 del STM32F411: PB8=SCL y PB9=SDA ([datasheet STM32F411, tabla de pines](https://www.st.com/resource/en/datasheet/stm32f411vc.pdf#page=47); [manual de NUCLEO-64](https://www.st.com/resource/en/user_manual/dm00105823-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf)). RTC y OLED comparten las dos líneas y cada dispositivo se selecciona por su dirección I2C.
- Los pines RGB PA6, PA7 y PB0 ofrecen TIM3_CH1, TIM3_CH2 y TIM3_CH3, respectivamente; son una asignación coherente para generar los tres PWM desde TIM3. Confirmar la configuración de canales y las solicitudes/streams DMA al implementar. PA8 queda reservado para MCO1.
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

El estudiante confirmó que le corresponde ADC y que usará los dos ejes del joystick como entradas analógicas.

La rúbrica contiene una discrepancia: en la descripción dice que la sustentación vale 50 puntos, mientras que el ítem 9 indica 40. Preguntar al profesor cuál valor aplica. La fecha de entrega indicada es lunes 7 de diciembre de 2026 antes del mediodía.

## Documentos de apoyo disponibles

Todos están en `Artifacts/` y no se duplicaron en el directorio del examen.

- [Examen_TallerV_2026-S2.pdf](../Artifacts/Examen_TallerV_2026-S2.pdf): rúbrica y requisitos.
- [ADC on the NUCLEO-F411RE — Polling, Interrupts and DMA, Step by Step (Copy).pdf](../Artifacts/ADC%20on%20the%20NUCLEO-F411RE%20%E2%80%94%20Polling%2C%20Interrupts%20and%20DMA%2C%20Step%20by%20Step%20(Copy).pdf): fundamentos y ejemplos ADC, interrupción y DMA; adaptar canales, frecuencia y buffers a la rúbrica.
- [STM32F4 DMA Reference (Copy).pdf](../Artifacts/STM32F4%20DMA%20Reference%20(Copy).pdf): modelo conceptual de DMA, streams, canales y transferencias.
- [DMA Breathing LED (Copy).pdf](../Artifacts/DMA%20Breathing%20LED%20(Copy).pdf): ejemplo de PWM y DMA para un canal; la salida RGB de tres canales requiere adaptar el ejemplo.
- [I2C on the NUCLEO-F411RE — Reading the MPU-6050 Accelerometer, Step by Step (Copy).pdf](../Artifacts/I2C%20on%20the%20NUCLEO-F411RE%20%E2%80%94%20Reading%20the%20MPU-6050%20Accelerometer%2C%20Step%20by%20Step%20(Copy).pdf): ejemplo de I2C con MPU-6050, no es una guía directa del RTC ni del OLED.
- [Ficha OLED-1.3BL1106](https://www.didacticaselectronicas.com/shop/oled-1-3bl1106-display-oled-1-3-pulgadas-blanco-sh1106-24064): datos del OLED SH1106 elegido.

## Conceptos ya trabajados

### Firmware y compilación

- Firmware: programa compilado que se carga en Flash y ejecuta el STM32.
- CMake selecciona archivos y dirige compilación/enlace; el STM32 ejecuta las instrucciones compiladas, no `CMakeLists.txt`.
- `APP` selecciona qué `app.c` se compila. `app_init()` se llama una vez; `app_loop()` se repite dentro de `while (1)`.
- En la app `blinky` copiada, `app_init()` y `app_loop()` están vacías. El heartbeat corre independientemente mediante TIM2.

### Interrupción y callback

El heartbeat de 250 ms corre en TIM10. NVIC conduce a `TIM1_UP_TIM10_IRQHandler()`, que llama a `HAL_TIM_IRQHandler()`; HAL procesa el evento y llama a `HAL_TIM_PeriodElapsedCallback()`. El callback conmuta el LED externo PH1, como en los talleres previos. TIM2 queda reservado para generar el TRGO que dispara la adquisición ADC sin interrupción del temporizador.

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

Proyecto de trabajo: `Talleres/Examen_TallerV/`. Es una copia de `Talleres/Tarea_3/Tarea_3/`; se excluyó `build/` inicialmente para evitar reutilizar archivos generados. Los PDFs permanecen en `Artifacts/`.

Implementado en la rama local `prueba-examen-taller-v`:

- CMake selecciona `APP=examen` por defecto, mantiene los stages de referencia, elimina la propiedad duplicada, usa `CUBE_F4_ROOT` configurable y agrega los drivers HAL de ADC e I2C.
- El reloj del STM32F411 queda configurado a 100 MHz desde HSI por PLL (M=8, N=200, P=4), con APB1 a 50 MHz, APB2 a 100 MHz, escala 1 y latencia Flash 3; se comprueban los retornos HAL.
- El preset CMake y la configuración de VS Code seleccionan `APP=examen`; se eliminó un argumento local de VS Code que seleccionaba `APP=pingpong` y hacía ejecutar la app docente en vez del examen.
- MCO1 queda activo en PA8 y permite seleccionar HSI/LSE/PLL y divisores /1 a /5 por UART.
- El heartbeat de 250 ms usa TIM10 sobre PH1, independiente de TIM2 y TIM3. La secuencia RGB DMA empieza al iniciar la aplicación; el LED es de cátodo común y usa PA6/PA7/PB0.
- USART2 recibe por DMA con recepción hasta IDLE, parser y transmisión DMA. Se implementaron `help`, información/heartbeat, dos comandos MCO, cuatro comandos DS1307, tres comandos ADC y tres comandos RGB.
- ADC1 escanea PA4/PA1 a 12 bits. El modo joystick usa TIM2 TRGO a 100 Hz con DMA circular; el modo de captura usa la frecuencia configurable de 7–20 kHz, 512 muestras por canal y DMA normal. Las capturas se separan en dos arreglos `uint16_t[512]` y se envían como CSV mediante `adc_dump`.
- El DS1307 opera por I2C1; el OLED SH1106 se detecta en 0x3C/0x3D y presenta cinco vistas (JOYSTICK, DATE, CAPTURE, RGB informativa y COLOR WHEEL de control). Ambos comparten PB8/PB9. PA0 navega las vistas mediante EXTI0 y validación de debounce no bloqueante. Si el OLED no se detecta o falla una actualización, el bucle reintenta la inicialización; el arranque informa estados por UART.
- TIM3 genera RGB PWM activo alto para el LED de cátodo común en PA6/PA7/PB0, con control de intensidad y periodo de respiración, patrón sincronizado por DMA1 Stream 2.
- Los comandos RGB incluyen `rgb_set`, `rgb_period`, `rgb_status`, `rgb_mode <breath|static>`, `rgb_on` y `rgb_off`; `rgb_fade` queda como alias de `rgb_mode breath`.
- `README.md` documenta mapa de pines, comandos, compilación y precauciones eléctricas.

Verificación local: `cmake --preset Debug -DAPP=examen` y `cmake --build --preset Debug -j4` completaron correctamente sin warnings; se comprobó que el ELF contiene el banner de `app_examen` y no el de `pingpong`. El ELF usa aproximadamente 72.3 KB de RAM y 78.7 KB de Flash. No se ha probado en la placa ni con los módulos físicos.

Pendiente en hardware:

- Verificar pull-ups del DS1307 y OLED antes de conectarlos al STM32. El DS1307 requiere 4.5–5.5 V; si SDA/SCL del módulo suben a 5 V, instalar un traductor de nivel bidireccional o una configuración 3.3 V documentada.
- Confirmar dirección OLED y probar el framebuffer/contraste en la pantalla concreta; el firmware busca 0x3C y 0x3D.
- Verificar MCO1 con analizador/oscopio, heartbeat, frecuencia ADC y transferencia DMA con el generador de señales en 800–3000 Hz, y PWM/RGB con resistencias limitadoras.
- Preparar sustentación oral y confirmar la discrepancia de puntaje (50 frente a 40) con el profesor.

La rama de partida `week-06` no recibió commits ni push; los cambios de implementación permanecen sin publicar en `prueba-examen-taller-v`.
