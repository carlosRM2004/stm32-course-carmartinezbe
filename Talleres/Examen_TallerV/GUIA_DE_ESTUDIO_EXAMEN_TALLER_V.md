# Guía de estudio: Examen Taller V

## Propósito

Esta guía prepara a otro tutor para enseñarte el proyecto de esta carpeta. La meta es que puedas leer cada línea, explicar qué hace y reconstruir el funcionamiento por tu cuenta. El código fuente actual es la autoridad final: los archivos pueden cambiar, así que el tutor debe abrirlos y confirmar su contenido antes de explicar detalles o citar números de línea.

La carpeta Contexto examen TallerV incluye el contexto del proyecto. El documento del estudiante define sus pines. El contexto de implementación de un compañero sirve para entender requisitos y comportamiento, pero no para cambiar el mapa de pines del estudiante.

## Instrucciones para el tutor

Enseña en español y en fragmentos pequeños. Para explicar una función:

1. Confirma que estás viendo el archivo actual.
2. Elige aproximadamente 5–15 líneas.
3. Explica cada línea: sintaxis C, valor o efecto, relación con el hardware y por qué está en ese lugar.
4. Explica los identificadores desconocidos antes de usarlos: macros, tipos, variables, registros, funciones HAL y parámetros.
5. Usa diagramas ASCII para mostrar flujos, estados, bits, memoria y transferencias de datos.
6. Haz una pregunta de predicción o comprensión, una a la vez, y espera la respuesta.
7. Pide al estudiante que explique el fragmento con sus propias palabras antes de avanzar.

No vuelques cientos de líneas explicadas de una vez. Divide el código en sesiones. Si el estudiante pregunta por una línea específica, concéntrate en esa línea y en las dependencias que necesite. No entregues una implementación terminada cuando la meta sea que el estudiante aprenda a escribirla.

## Proyecto en una frase

Firmware C para una NUCLEO-F411RE: un bucle principal coordina consola UART con DMA, joystick por ADC, captura de muestras, reloj DS1307 y OLED por I2C, LED RGB por PWM/DMA, salida de reloj MCO1 y un LED de latido independiente.

## Mapa de pines del estudiante

| Función | Pin STM32 | Uso |
| --- | --- | --- |
| UART2 TX/RX | PA2 / PA3 | Consola serial por el puerto virtual ST-LINK |
| MCO1 | PA8 | Salida HSI, LSE o PLL con divisor |
| Joystick X / VRx | PA4 | ADC1 canal 4 |
| Joystick Y / VRy | PA1 | ADC1 canal 1 |
| Botón del joystick | PA0 | EXTI0, pull-up y flanco descendente |
| I2C SCL/SDA | PB8 / PB9 | I2C1 compartido por DS1307 y OLED SH1106 |
| RGB rojo/verde/azul | PA6 / PA7 / PB0 | TIM3 canales 1/2/3; LED de cátodo común |
| LED de latido | PH1 | Conmutado por TIM10 cada 250 ms inicialmente |

Verifica el cableado físico con los esquemas de la placa y módulos. El firmware no puede detectar si un módulo I2C eleva las líneas a 5 V.

## Cómo se ejecuta

    Reset / startup
        |
        v
    main() en Core/Src/main.c
      HAL_Init()
      SystemClock_Config()
      heartbeat_init(250 ms)
      app_init()
        |
        v
    while (1) -> app_loop()
        +-- procesa recepción UART y comandos
        +-- atiende botón y cambia página OLED
        +-- gestiona captura ADC y envío CSV
        +-- actualiza pantalla a intervalos
        +-- vacía cola UART de transmisión

    En paralelo:
      TIM10 -> latido PH1
      ADC + DMA2 -> lecturas del joystick/captura
      USART2 + DMA1 -> recepción y transmisión serial
      EXTI0 -> avisa que se pulsó el botón
      TIM3 + DMA1 -> actualiza RGB durante breath

La idea central: interrupciones y DMA realizan transferencias o notifican eventos; el bucle principal decide qué hacer con esos datos y cómo responder.

## Mapa de archivos

Las rutas son relativas a Talleres/Examen_TallerV.

| Archivo | Responsabilidad y conceptos para enseñar |
| --- | --- |
| Core/Src/main.c | Entrada del programa y orden de inicialización. |
| Core/common/system.c y system.h | PLL, reloj del sistema y buses APB. |
| Core/common/heartbeat.c y heartbeat.h | TIM10 controla el LED PH1; periodo y callback. |
| Core/app_examen/app.c y app.h | Integración de UART/DMA, parser, botón, captura y OLED. Es el archivo más grande; estudiarlo por subsistemas. |
| Core/common/cmd_parser.c y cmd_parser.h | Divide una línea en nombre y argumentos; define enum y estructura del comando. |
| Core/common/commands.c y commands.h | Valida argumentos, llama al módulo y prepara la respuesta; no controla UART. |
| Core/common/mco.c y mco.h | Fuente y divisor de MCO1 en PA8. |
| Core/common/i2c_bus.c y i2c_bus.h | Inicialización, transferencias y recuperación del bus I2C1. |
| Core/common/rtc_ds1307.c y rtc_ds1307.h | Lectura/ajuste del DS1307, BCD y validación de calendario. |
| Core/common/oled_sh1106.c y oled_sh1106.h | Driver SH1106, framebuffer 128×64, dibujo y fuente Font12. |
| Core/common/adc_capture.c y adc_capture.h | ADC1, TIM2 como disparador y DMA2; joystick y captura de 512 muestras por eje. |
| Core/common/pwm.c y pwm.h | PWM TIM3 y patrón DMA para respirar el RGB. |
| Core/Src/stm32f4xx_it.c | Archivo de interrupciones del proyecto base; cotejar nombres de ISR. |
| Core/Src/startup_stm32f411xx.S | Tabla de vectores y arranque provistos por el proyecto; estudiar solo lo que corresponda al curso. |
| Core/Inc/stm32f4xx_hal_conf.h | Selección/configuración de módulos HAL. |
| Drivers | CMSIS y HAL de ST, bibliotecas externas; comprender las llamadas usadas, no recorrer todo el código vendor. |
| README.md | Build, pines, comandos y notas eléctricas. |

Lee primero las cabeceras .h para entender la interfaz pública y luego el .c que la implementa.

## Orden recomendado de estudio

1. Vista general: README.md, main.c, system.h y system.c.
2. Temporizador: heartbeat.h/.c; fuente de reloj, PSC/ARR, IRQ y callback.
3. Tipos y parser: cmd_parser.h y luego cmd_parser.c. Traza cómo “rgb_set 20 30 40” se convierte en ID y argumentos.
4. Comandos: commands.h/.c; sigue un caso hasta el módulo que ejecuta la acción.
5. I2C: i2c_bus, luego rtc_ds1307 y oled_sh1106.
6. RGB: pwm.h/.c; empieza por valor estático, sigue con breath, DMA y errores.
7. ADC: adc_capture.h/.c; canales, timer disparador, DMA, memoria y CSV.
8. Integración: app.h y app.c por bloques: init, bucle, callbacks, UART, entrada de línea, captura, rueda cromática, tablero y botón.
9. Vuelve a main y narra el sistema completo de principio a fin.

No estudies todo HAL/CMSIS ni fuentes externas de una vez. Para una llamada externa (por ejemplo HAL_UART_ReceiveToIdle_DMA), explica su propósito, parámetros y cómo reporta resultado; consulta documentación si una pregunta depende del contrato exacto de HAL.

## Flujos que se deben poder explicar

### Una orden serial

    Terminal USB
      -> USART2 recibe bytes
      -> DMA llena un bloque RX
      -> callback marca bloque/tamaño
      -> app_loop recoge bytes hasta Enter
      -> cmd_parse separa comando y argumentos
      -> commands_execute valida y llama a pwm/rtc/adc/mco/heartbeat
      -> respuesta pasa a cola TX
      -> DMA transmite la respuesta

Traza esto para rgb_set 25 0 50 y para adc_capture.

### Captura ADC

    TIM2 TRGO a Fs
           |
           v
    ADC1 convierte PA4/CH4 y después PA1/CH1
           |
           v
    DMA2 guarda conversiones intercaladas en RAM
           |
           v
    Callback marca fin; el código separa 512 lecturas X y 512 lecturas Y
           |
           v
    adc_dump_service envía filas CSV por UART

Cada pareja ocupa dos uint16_t: primero VRx y después VRy. 512 parejas equivalen a 1024 conversiones. A 10 kHz, la adquisición dura 512 / 10000 = 0.0512 s (51.2 ms aproximadamente), sin contar la transmisión del CSV.

### RGB estático y respiración

    rgb_set R G B -> guarda intensidades 0..100
          |                       |
      modo static             modo breath
          v                       v
    actualiza CCR1/2/3       TIM3 update -> DMA -> CCR1/2/3
    PWM en PA6/PA7/PB0       patrón cambia gradualmente

Es un LED de cátodo común, por lo que PWM activo alto aumenta el brillo con el duty. rgb_set conserva el modo seleccionado; la rueda cromática usa explícitamente pwm_set_rgb_static.

## Conceptos de hardware y algoritmos

### Reloj de sistema y MCO

SystemClock_Config configura el reloj que alimenta CPU y buses. La configuración actual parte de HSI, con parámetros PLL que dan 100 MHz de reloj del sistema, APB1 a 50 MHz y APB2 a 100 MHz. El estudiante debe derivar esto desde los factores PLL. Algunos timers de APB reciben un reloj duplicado cuando el prescaler del bus no es 1; heartbeat calcula el reloj efectivo.

MCO1 expone por PA8 una fuente de reloj elegida. mco_source permite HSI/LSE/PLL; mco_prescaler configura divisor. Es una señal de reloj, no una salida de LED.

### Temporizador y latido

Para el contador, f_tick = f_timer / (PSC + 1); el evento de actualización ocurre tras ARR + 1 ticks. El latido configura un tick de 10 kHz y expresa el intervalo de conmutación del LED. Distingue intervalo entre toggles del periodo completo encendido-apagado.

Mantén las ISR breves. Relaciona bandera y volatile con el conocimiento previo; no pongas impresión UART ni dibujo completo dentro de una ISR.

### ADC, frecuencia y captura

ADC de 12 bits produce valores de 0 a 4095. TIM2 determina el momento de cada secuencia y DMA copia conversiones sin lectura repetida del registro por el CPU. El joystick normalmente se muestrea a 100 Hz. La captura usa tasa configurable de 7 a 20 kHz y un buffer fijo de 512 lecturas por coordenada.

Como los dos canales se convierten en secuencia, la captura es intercalada. La función de separación copia índices pares a vrx_samples e impares a vry_samples. El CSV lleva index,vrx,vry. adc_rate cambia la tasa de captura; no la tasa del modo joystick normal.

Explica qué estado modifica una ISR/callback, quién lo consume, por qué puede requerir volatile y cómo se evita leer una captura incompleta.

### PWM y DMA RGB

PWM mantiene una señal digital con duty variable. Con periodo fijo, 0% está inactivo, 100% activo, y valores intermedios modifican la intensidad promedio. percent_to_compare transforma porcentaje al valor de comparación del timer.

En breath, las actualizaciones de TIM3 disparan DMA, que transfiere un patrón de los tres comparadores CCR1–CCR3. Así, el CPU no tiene que escribir cada cambio del efecto. Estudia en código cómo se detiene la transferencia y cómo se conserva/aplica el modo estático.

Distingue canal/color, intensidad guardada, salida habilitada y modo. rgb_off puede apagar sin borrar color o modo.

### Rueda cromática

joystick_to_rgb centra la lectura ADC alrededor de la mitad de escala, usa la dirección del vector para obtener el tono y la distancia al centro para controlar intensidad. Convierte el tono por sectores usando aritmética entera. La orientación de Y se ajustó para que mover la palanca hacia abajo mueva el puntero hacia abajo.

La zona muerta evita cambios por ruido cerca del centro; allí se conserva la última selección. Explica primero centro, X, Y, radio y sectores; luego sigue las condiciones y la traducción a RGB.

### RTC DS1307, BCD y CH

El DS1307 almacena dígitos en BCD: cada nibble representa un dígito decimal. to_bcd convierte decimal a BCD y from_bcd valida y convierte de vuelta. El bit CH del registro de segundos (Clock Halt) informa/detiene el oscilador; rtc_start lo limpia. Distingue que el chip responda por I2C de que el reloj avance. rtc_set comprueba fechas y años bisiestos antes de escribir.

### I2C y OLED

El bus comparte SCL/SDA; cada dispositivo responde a su dirección. El firmware usa DS1307 en 0x68 y prueba la OLED en 0x3C/0x3D. La recuperación intenta liberar las líneas si un dispositivo deja el bus atascado. El programa no puede confirmar el voltaje de pull-up.

El controlador OLED guarda píxeles en un framebuffer de 128×64. Las funciones de dibujo modifican RAM; oled_sh1106_refresh envía el contenido al display. El SH1106 organiza la imagen en páginas. Font12 es fuente externa del Cube: explica cómo el proyecto usa sus glifos, no la tabla completa.

## Comandos seriales

Terminal: 115200 baudios, 8 bits, sin paridad, 1 bit de parada. Las órdenes terminan con Enter.

| Comando | Ejemplo | Acción |
| --- | --- | --- |
| help | help | Lista de comandos |
| info | info | Tick de uptime y periodo de blink |
| blink <ms> | blink 500 | Intervalo de conmutación PH1, 50–5000 ms |
| echo <texto> | echo hola mundo | Repite argumentos |
| mco_source <hsi/lse/pll> | mco_source hsi | Fuente MCO1 |
| mco_prescaler <1..5> | mco_prescaler 4 | Divisor MCO1 |
| rtc_status | rtc_status | Presencia y estado del oscilador |
| rtc_start | rtc_start | Arranca oscilador |
| rtc_set Y M D h m s | rtc_set 2026 12 6 14 30 0 | Ajusta fecha/hora |
| rtc_get | rtc_get | Lee fecha/hora |
| adc_rate <7000..20000> | adc_rate 10000 | Tasa de captura |
| adc_mode joystick | adc_mode joystick | Vuelve al muestreo continuo |
| adc_capture | adc_capture | Captura 512 pares |
| adc_dump | adc_dump | Emite CSV |
| rgb_set R G B | rgb_set 100 0 0 | Niveles 0–100%, preserva modo |
| rgb_period <500..5000> | rgb_period 2000 | Periodo breath |
| rgb_status | rgb_status | Niveles, modo y estado |
| rgb_mode <breath/static> | rgb_mode static | Selecciona modo |
| rgb_on / rgb_off | rgb_off | Habilita/deshabilita salida sin perder ajustes |
| rgb_fade | rgb_fade | Alias de breath |

Ejemplo de captura: adc_rate 10000, adc_capture, esperar aproximadamente 51 ms de adquisición y después adc_dump. Enviar el CSV tarda bastante más que adquirirlo. Para regresar al joystick, adc_mode joystick.

## Elementos de C que aparecerán

- #include incluye declaraciones de interfaces.
- #define crea nombres simbólicos y constantes de preprocesador; U/UL expresan constantes unsigned.
- static a nivel de archivo limita visibilidad al módulo.
- const expresa que el objeto no se modifica por esa referencia.
- volatile indica que el valor puede cambiar fuera del flujo visible al compilador, por ejemplo ISR/DMA. No hace atómica una operación ni resuelve automáticamente carreras.
- enum nombra estados u opciones.
- struct agrupa campos relacionados; estudiar cmd_t y rtc_datetime_t campo por campo.
- Punteros * y operador -> aparecen en HAL; explicar qué objeto se lee/modifica y quién posee su memoria.
- & puede ser dirección de variable o AND bit a bit; distinguir según operandos.
- |, &, ~, << sirven para manipular bits y máscaras.
- snprintf crea texto limitado por tamaño de buffer; revisar truncamiento y terminador nulo.
- bool informa estados; HAL_StatusTypeDef informa resultado de llamadas HAL. Verificar retornos antes de asumir éxito.

## Índice de funciones para preparar la clase

Los números de línea cambian. Buscar con rg -n "nombre" Core o usar el índice del editor.

| Archivo | Funciones importantes |
| --- | --- |
| Core/Src/main.c | main |
| Core/common/system.c | SystemClock_Config, Error_Handler |
| Core/common/heartbeat.c | hb_timer_clock_hz, heartbeat_init, heartbeat_set_period, TIM1_UP_TIM10_IRQHandler, HAL_TIM_PeriodElapsedCallback |
| Core/common/cmd_parser.c | cmd_id_from_name, cmd_parse |
| Core/common/commands.c | commands_execute, parse_uint32; estudiar un case cada vez |
| Core/common/mco.c | source_to_hal, prescaler_to_hal, mco_init, mco_set_source, mco_set_prescaler |
| Core/common/i2c_bus.c | HAL_I2C_MspInit, i2c_bus_init, i2c_bus_recover, probe, read/write |
| Core/common/rtc_ds1307.c | to_bcd, from_bcd, leap_year, datetime_valid, rtc_ds1307_read/set/start/is_running |
| Core/common/oled_sh1106.c | dibujo de pixel/formas/texto, init, clear, refresh |
| Core/common/pwm.c | percent_to_compare, patrón DMA, pwm_init, funciones pwm_set, callbacks e IRQ DMA |
| Core/common/adc_capture.c | reloj/tasa, init, captura, callback DMA, separar canales, volcado |
| Core/app_examen/app.c | app_init, app_loop, callbacks, uart2_*, line_add_byte, line_execute, adc_dump_service, joystick_to_rgb, dashboard_service, joystick_button_service |

## Guion para tutoría línea por línea

1. Orientación: “¿Qué crees que intenta lograr esta función?”
2. Lee 5–15 líneas y define cada identificador nuevo.
3. Traza los valores antes/después, o dibuja periférico → evento → callback → bandera → bucle.
4. Pregunta qué ocurrirá con una entrada concreta antes de revelar el resultado.
5. Pide al estudiante que explique el bloque sin leer la explicación.
6. Localiza quién llama la función y quién consume su salida.
7. Haz pausa y pregunta si está listo para el próximo fragmento.

Primera sesión sugerida: main y principio de app_init. Segunda: un comando simple como blink. Deja UART DMA y joystick_to_rgb hasta comprender interfaces, estados y flujo principal.

## Construcción y validación

README.md documenta la compilación CMake y la ubicación esperada de STM32CubeF4. En este entorno se compiló el preset Debug con APP=examen y pasó git diff --check después de los cambios recientes de firmware. Compilar demuestra compatibilidad con ese toolchain, pero no prueba en placa todas las conexiones, señales o temporizaciones.

## Referencias del proyecto

- README.md: construcción, mapa de pines, comandos y precauciones eléctricas.
- Contexto examen TallerV/Contexto examen TallerV.md: requisitos y pines personales.
- Contexto examen TallerV/Contexto_Implementacion_Examen_TallerV.md: referencia de comportamiento; no copiar su mapa de pines.
- Artifacts/Examen_TallerV_2026-S2.pdf: rúbrica, si está presente en este checkout.

