# Contexto de implementación — Examen Taller V (2.0)
## Electrónica Digital y Microcontroladores — 2026-S2

> **Alcance en este repositorio:** este documento se usa como referencia del
> comportamiento y la organización funcional. Para componentes y pines manda
> `Contexto examen TallerV.md`, que describe el hardware del estudiante. Si una
> tabla de hardware de este documento difiere, no cambiar el hardware del
> estudiante para ajustarlo a la tabla de referencia.

## 1. Objetivo del proyecto

Se requiere desarrollar el firmware correspondiente al examen práctico de Taller V de la Universidad Nacional de Colombia, utilizando una tarjeta NUCLEO-F411RE, el lenguaje C y un proyecto VS Code + CMake con HAL escrita a mano.

El proyecto debe desarrollarse tomando como referencia la estructura y el código previamente implementado en `Tarea_3`, reutilizando las funcionalidades existentes que sean compatibles con los requerimientos del examen.

No quiero que se desarrolle un proyecto genérico desde cero, ignorando los métodos de programación, las convenciones y la estructura utilizados anteriormente en la asignatura.

El objetivo no es únicamente obtener un código funcional, sino también comprender su funcionamiento y poder justificar cada decisión de hardware y software durante la sustentación oral.

## 2. Archivos y documentación de referencia

Antes de comenzar a modificar o implementar código, revisar:

- `Tarea_3/`: proyecto previamente desarrollado durante la asignatura.
- `Examen_TallerV_2026-S2.md`: enunciado oficial del examen.
- `Contexto_Implementacion_Examen_TallerV.md`: presente documento.
- Los archivos `.ioc`, `.c` y `.h` existentes en el proyecto de referencia.
- La documentación técnica disponible del STM32F411RE y sus periféricos.

Si están disponibles, consultar especialmente:

- `Breadboard_NucleoSTM_v2.pdf`
- `Project_main_info_v2.pdf`
- `STM32F411_Datasheet.pdf`
- `STM32F411_Reference_Manual.pdf` (RM0383)
- `Description-of-stm32f4-hal-drivers_STM32F411.pdf`
- `stm32f411xc_errata.pdf`
- `STM32-nucleo64-boards.pdf`
- `STM-Cortex-M4-ProgrammingManual.pdf`
- `ThePowerOf10_RulesForDeveloping_JPL.pdf`

### Prioridad de las fuentes

1. El enunciado oficial del examen establece los requerimientos obligatorios.
2. Este documento establece el hardware seleccionado y el comportamiento esperado del proyecto.
3. La Tarea_3 establece la referencia de implementación, organización y estilo de programación.
4. Los manuales técnicos establecen las restricciones reales del microcontrolador.

Si se encuentra alguna contradicción, informarla y justificar la solución propuesta. No modificar silenciosamente los pines o los requerimientos establecidos.

## 3. Instrucciones sobre la metodología de desarrollo

Antes de realizar modificaciones:

1. Analizar completamente la estructura de `Tarea_3` (El actual proyecto del Examen fue un copiar y pegar de la Tarea 3: @stm32-course-erobertos/my-work/Tareas/Examen_TallerV/)
2. Identificar cómo se implementaron la UART, DMA, interrupciones, temporizadores, callbacks y procesamiento de comandos.
3. Verificar si ya existe alguna implementación de debounce por software.
4. Identificar qué funcionalidades pueden reutilizarse directamente.
5. Revisar la configuración existente del archivo `.ioc`.
6. Comparar la implementación existente con todos los requerimientos del examen.
7. Presentar un plan de implementación organizado por etapas.

Conservar la Tarea_3 original como referencia. Desarrollar el examen en la copia proyecto independiente: @stm32-course-erobertos/my-work/Tareas/Examen_TallerV/ , evitando sobrescribir innecesariamente el trabajo previo pero con el permiso de eliminar lo que no es necesario.

La implementación debe realizarse progresivamente, permitiendo compilar y probar cada subsistema antes de integrar el siguiente.

## 4. Hardware definitivo

### 4.1. Microcontrolador y placa

- Tarjeta: STM32 NUCLEO-F411RE.
- Microcontrolador: STM32F411RET6.
- Arquitectura: ARM Cortex-M4.
- Frecuencia del procesador requerida: 100 MHz.
- Alimentación lógica: 3.3 V.
- Entorno de desarrollo: VS Code con la extensión STM32 y CMake (igual que la Tarea_3).
- Configuración de periféricos: escrita a mano con HAL. No existe archivo `.ioc`.
- Lenguaje: C.
- Arquitectura de software: Libreria HAL, sin usar bare-metal, sin RTOS, salvo que el proyecto de referencia o el enunciado establezcan algo diferente.

La placa adaptadora utilizada es la correspondiente al documento `Breadboard_NucleoSTM_v2.pdf`.

No utilizar como referencia principal la versión `Breadboard_NucleoSTM_v3_rev2.pdf`, ya que corresponde a otra distribución física.

### 4.2. Componentes externos

| Componente | Referencia | Función |
|---|---|---|
| Display OLED | SSD1306, GME12864-41 | Visualización |
| Joystick | JOY-ARD | Sensor analógico de dos ejes y pulsador |
| RTC | DS1307 | Fecha y hora |
| LED RGB | Cátodo común | Elemento de salida controlado |
| Generador de señales | Equipo externo de laboratorio | Pruebas del ADC |
| LED de estado | PH1 de la Breadboard_NucleoSTM_v2 | Blink independiente (TIM11, el mas simple)|
| Capacitores | 100 nF | Filtrado analógico del joystick (se retiran junto con él para las pruebas con generador) |
| Resistencias | 330 ohmios | Limitación de corriente del RGB |
| Resistencias | 1 kohmio | En serie con la señal del generador |
| Capacitores opcionales | 1 nF | Filtrado de alta frecuencia de la señal del generador |

El RTC seleccionado finalmente es el DS1307 mediante I2C. No implementar un driver para DS1302 ni DS1307.

Todos los módulos deben compartir GND.

## 5. Asignación definitiva de pines

La asignación se ha seleccionado teniendo en cuenta la distribución física de la Breadboard v2, buscando minimizar cruces y longitud de cables.

| GPIO | Señal | Periférico | Configuración |
|---|---|---|---|
| PA4 | Joystick eje vertical (pin VRX del módulo) / generador | ADC1_IN4 | Analog, No Pull |
| PA1 | Joystick eje horizontal (pin VRY del módulo) / generador | ADC1_IN1 | Analog, No Pull |
| PA0 | Joystick SW | EXTI0 | Falling Edge, Pull-up |
| PB8 | SCL OLED y RTC | I2C1_SCL | AF4, Open-Drain, No Pull |
| PB9 | SDA OLED y RTC | I2C1_SDA | AF4, Open-Drain, No Pull |
| PC6 | LED RGB rojo | TIM3_CH1 | AF2, PWM |
| PC8 | LED RGB verde | TIM3_CH3 | AF2, PWM |
| PC9 | LED RGB azul | TIM3_CH4 | AF2, PWM |
| PH1 | LED de estado (Breadboard v2) | GPIO Output | Push-Pull |
| PA8 | Salida de reloj | MCO1 | AF0 |
| PA2 | UART TX | USART2_TX | AF7 |
| PA3 | UART RX | USART2_RX | AF7 |
| PA13 | SWDIO | Debug | Reservado |
| PA14 | SWCLK | Debug | Reservado |

No cambiar estos pines sin una justificación técnica.

La comunicación USART2 se realizará preferiblemente mediante el Virtual COM Port (VCP) del ST-LINK de la NUCLEO. Verificar que esta conexión sea compatible con la configuración utilizada en la Tarea_3 y con la placa física.

PA2 y PA3 no están disponibles en las hileras auxiliares de la Breadboard v2, pero pueden utilizarse mediante la conexión interna del ST-LINK si se conserva su configuración correspondiente.

## 6. Distribución propuesta de temporizadores y periféricos

| Periférico | Función |
|---|---|
| ADC1 | Conversión de señales analógicas |
| TIM2 | Disparo por hardware de conversiones ADC mediante TRGO |
| TIM3 | PWM de los tres colores del LED RGB |
| TIM11 | Interrupción independiente para Blink del LED de estado cada 250 ms |
| TIM10 | Ventana de debounce del pulsador (one-pulse, 30 ms) |
| SysTick | Base temporal para debounce y tareas auxiliares |
| EXTI0 | Detección del pulsador del joystick |
| I2C1 | Comunicación con OLED y DS1307 |
| USART2 | Comunicación serial con el computador |
| DMA1 | Transferencias USART2 |
| DMA2 | Transferencias ADC1 |
| DMA1 (TIM3_UP) | Respiración RGB mediante DMA burst |
| RCC | Configuración del reloj y MCO1 |

TIM2 y TIM5 son temporizadores de 32 bits.

Verificar los streams, canales DMA, interrupciones NVIC y posibles conflictos mediante el Reference Manual y el archivo `.ioc`.

La asignación exacta de streams DMA debe decidirse después de analizar la Tarea_3 y las posibilidades del STM32F411RE.

## 7. Joystick JOY-ARD

### 7.1. Conexiones eléctricas

El joystick contiene dos potenciómetros para los ejes X e Y y un pulsador mecánico.

| Pin joystick | Conexión |
|---|---|
| +5V (VCC) | 3.3 V |
| GND | GND |
| VRX | PA4 |
| VRY | PA1 |
| SW | PA0 |

Por la orientación del montaje, los ejes del módulo quedan intercambiados: **el eje horizontal es el pin VRY (PA1)** y el vertical el pin VRX (PA4). El cableado es recto y el intercambio se hace por software (`JOY_SWAP_AXES` en `joystick.h`). En el resto de este documento, las menciones a VRX como eje horizontal y a VRY como vertical se refieren a los ejes en pantalla.

Lectura esperada: derecha lleva PA1 a 4095 e izquierda a 0; arriba lleva PA4 a 4095 y abajo a 0. En la pantalla la coordenada vertical crece hacia abajo, así que el eje Y se invierte por software.

Aunque el módulo tenga un terminal denominado +5V, se alimentará con 3.3 V para mantener las señales analógicas dentro del rango permitido por el ADC.

Se utilizarán dos capacitores cerámicos de 100 nF:

- Un capacitor entre VRX y GND.
- Un capacitor entre VRY y GND.

Los capacitores deben montarse de forma que **salgan del circuito junto con el joystick** cuando se conecte el generador (ver sección 12.2).

Estos capacitores, junto con la resistencia equivalente de Thévenin de los potenciómetros internos, forman filtros pasa bajos que reducen el ruido de las señales analógicas.

Suponiendo potenciómetros de 10 kohmios, en la posición central:

`R_Th = 5 kohmios || 5 kohmios = 2.5 kohmios`

`fc = 1 / (2 * pi * R_Th * C)`

Para C = 100 nF, la frecuencia de corte aproximada es 636.6 Hz.

La frecuencia de corte depende de la posición del joystick.

### 7.2. Adquisición de posición

Utilizar ADC1 con resolución de 12 bits.

- Valor mínimo: 0.
- Valor máximo: 4095.
- Valor central ideal: aproximadamente 2048.
- Voltaje central ideal: 1.65 V.

No asumir que el centro físico del joystick corresponde exactamente a 2048. Implementar una calibración sencilla o constantes configurables para los centros y extremos de cada eje.

La lectura del joystick debe permitir:

- Mostrar el valor numérico de VRX.
- Mostrar el valor numérico de VRY.
- Calcular la magnitud del desplazamiento respecto al centro.
- Transformar la posición analógica en coordenadas de píxeles.
- Implementar una pequeña zona muerta (dead zone) configurable para evitar movimientos indeseados del punto cuando el joystick está centrado.

La zona muerta debe afectar la representación gráfica, no necesariamente los valores ADC crudos mostrados.

La actualización visual puede realizarse aproximadamente entre 10 y 20 veces por segundo, ajustándose al rendimiento real del bus I2C.

### 7.3. Pulsador y debounce por software

El pulsador SW estará conectado directamente a PA0.

No se implementará el circuito antirrebote por hardware que utilizaba el profesor, compuesto por resistencias, diodo y capacitor.

Se utilizará:

- Pull-up interno del STM32.
- Interrupción EXTI0 por flanco descendente.
- Debounce por software no bloqueante(Puede ser similar a como se hizo en @stm32-course-erobertos/my-work/Tareas/Tarea_2/Src/main.c).
- Tiempo inicial de debounce: 30 ms, configurable.

Cuando el pulsador no está presionado, PA0 permanece en HIGH debido al pull-up interno.

Cuando se presiona, PA0 se conecta a GND y pasa a LOW.

La interrupción deberá registrar el evento y permitir que posteriormente se valide la pulsación.

Una pulsación válida debe generar un único cambio de pantalla.

No debe cambiar repetidamente de pantalla mientras se mantenga presionado el pulsador.

Validar también la liberación estable del botón antes de aceptar una nueva pulsación.

No utilizar `HAL_Delay()` dentro de una interrupción.

Preferir una máquina de estados sencilla o una validación temporal mediante `HAL_GetTick()`, respetando la metodología encontrada en la Tarea_3.

### 7.4. Justificación del debounce por software

El pulsador únicamente se utiliza para navegar entre las pantallas OLED, por lo que no requiere una respuesta de alta velocidad.

El debounce por software permite:

- Reducir componentes físicos.
- Simplificar el montaje.
- Configurar el tiempo de validación.
- Descartar eventos espurios producidos por rebotes mecánicos.
- Aprovechar las interrupciones y recursos temporales del microcontrolador.

Debe quedar claro que el debounce por software valida estados digitales, pero no elimina físicamente el ruido eléctrico de la línea.

## 8. Bus I2C compartido

La OLED SSD1306 y el RTC DS1307 compartirán el mismo bus I2C1.

### 8.1. Conexiones

| STM32 | OLED SSD1306 | RTC DS1307 |
|---|---|---|
| PB8 | SCL | SCL |
| PB9 | SDA | SDA |
| 3.3 V | VCC | VCC |
| GND | GND | GND |

Configuración inicial:

- I2C1.
- Standard Mode: 100 kHz.
- Direccionamiento de 7 bits.
- GPIO Alternate Function Open-Drain.
- GPIO No Pull.

Direcciones esperadas:

- SSD1306: 0x3C, verificar si el módulo utiliza 0x3D.
- DS1307: 0x68.

Tener en cuenta que algunas funciones de STM32 HAL requieren pasar la dirección de 7 bits desplazada un bit a la izquierda.

No confundir la dirección del dispositivo de 7 bits con el argumento utilizado por HAL.

### 8.2. Resistencias pull-up

La OLED dispone de resistencias pull-up incorporadas en su PCB. El DS1307 también puede disponer de ellas dependiendo del módulo.

Inicialmente no se agregarán resistencias pull-up externas, siempre que las incorporadas sean suficientes para el correcto funcionamiento del bus.

Estas resistencias se encuentran físicamente conectadas a las líneas SDA y SCL, por lo que no requieren habilitación por software.

Ambos módulos tienen resistencias pull-up, estas quedan en paralelo.

Por ejemplo:

`4.7 kohmios || 4.7 kohmios = 2.35 kohmios`

Verificar que el valor equivalente permita cumplir los tiempos de subida y límites de corriente del bus.

Nota: En caso de que no existan pull-ups adecuadas, se podrán agregar dos resistencias externas de 4.7 kohmios hacia 3.3 V, una por cada línea.

No conectar pull-ups hacia 5 V.

El enunciado del examen indica que I2C no requiere obligatoriamente interrupciones ni DMA, aunque su uso sería preferible.

Se permite comenzar con HAL I2C en polling con timeouts acotados, si esto simplifica el proyecto y no perjudica los otros subsistemas.

No realizar transferencias I2C largas dentro de interrupciones.

## 9. RTC DS1307

El RTC externo debe proporcionar la fecha y hora real del sistema.

Implementar las funcionalidades necesarias para:

- Inicializar y verificar la comunicación con el DS1307.
- Leer horas, minutos y segundos.
- Leer día del mes, mes y año.
- Configurar la hora mediante UART.
- Configurar la fecha mediante UART.
- Consultar la hora mediante UART.
- Consultar la fecha mediante UART.

Utilizar formato de 24 horas.

El driver debe realizar correctamente las conversiones BCD a decimal y decimal a BCD.

Validar:

- Horas entre 0 y 23.
- Minutos y segundos entre 0 y 59.
- Meses entre 1 y 12.
- Días válidos según el mes y año.
- Años bisiestos.
- Bits de control presentes en los registros del DS1307.

Leer la fecha y hora de forma coherente mediante una transferencia consecutiva de los registros correspondientes.

No sobrescribir automáticamente la fecha y hora cada vez que se reinicie el microcontrolador.

Verificar el indicador Oscillator Stop Flag (OSF) para detectar si la información temporal del RTC puede ser inválida.

La hora debe seguir conservándose mediante la batería de respaldo cuando la alimentación principal se desconecte.

El RTC externo DS1307 no sustituye el oscilador LSE interno requerido para las pruebas de MCO1.

## 10. Display OLED SSD1306

### 10.1. Características

- Controlador: SSD1306.
- Referencia del módulo: GME12864-41.
- Tamaño: 0.96 pulgadas.
- Resolución: 128 x 64 píxeles.
- Interfaz: I2C.
- Display bicolor amarillo y azul.

El color amarillo y azul corresponde a regiones físicas de la pantalla. No son colores configurables mediante software.

La parte superior, normalmente las primeras 16 filas, corresponde a la zona amarilla. La parte inferior corresponde a la zona azul. Verificar esta distribución con el módulo físico.

Utilizar un framebuffer de 1024 bytes para representar los 128 x 64 píxeles monocromáticos.

Se puede utilizar un driver SSD1306 existente si es compatible con STM32 HAL, siempre que su funcionamiento sea comprensible y pueda justificarse durante la sustentación.

Evitar dependencias innecesarias y documentar la procedencia de cualquier librería externa.

### 10.2. Diseño general de las pantallas

El display debe mostrar cuatro pantallas diferentes:

1. JOYSTICK.
2. DATE.
3. CAPTURE.
4. RGB.

En todas las pantallas debe aparecer:

- Hora actual en formato HH:MM:SS, ubicada en la parte superior izquierda.
- Título de la pantalla en la parte superior derecha.
- Una línea horizontal separando el encabezado del contenido.

La información del encabezado debe aprovechar la región amarilla y el contenido principal la región azul.

Cada pulsación válida del joystick debe avanzar a la siguiente pantalla:

`JOYSTICK -> DATE -> CAPTURE -> RGB -> JOYSTICK`

La pantalla inicial debe ser JOYSTICK.

Las pantallas deben implementarse mediante una máquina de estados sencilla, preferiblemente utilizando un `enum`.

Cambiar de pantalla no debe detener el RTC, UART, LED RGB, Blink de estado ni una captura ADC en ejecución.

El estado de visualización y el estado de adquisición ADC deben ser independientes.

### 10.3. Pantalla 1 — JOYSTICK

Esta pantalla debe reproducir aproximadamente la interfaz presentada por el profesor durante la demostración.

Mostrar:

- Hora actual.
- Título JOYSTICK.
- Valor numérico X1.
- Valor numérico Y1.
- Barra dinámica Lvl X.
- Barra dinámica Lvl Y.
- Recuadro gráfico con un punto que representa la posición X-Y del joystick.

La distribución aproximada será:

```text
+--------------------------+
|12:34:56          JOYSTICK|
|--------------------------|
| X1: 2048      +--------+ |
| Y1: 2048      |        | |
| Lvl X: ====   |    .   | |
| Lvl Y: ==     |        | |
|               +--------+ |
+--------------------------+
```

El dibujo ASCII es conceptual. Ajustar las dimensiones, tipografía y posiciones al espacio real de 128 x 64 píxeles.

Comportamiento:

- En reposo, el punto debe estar aproximadamente en el centro del recuadro.
- Al mover el joystick, el punto debe desplazarse dentro del recuadro.
- Al soltarlo, el punto debe regresar al centro.
- La coordenada horizontal depende de VRX.
- La coordenada vertical depende de VRY.
- Invertir el eje que sea necesario según la orientación física del joystick.
- El punto nunca debe salir de los límites del recuadro.
- Las barras deben crecer según la magnitud del desplazamiento respecto al centro, independientemente del sentido positivo o negativo.
- Las barras deben estar aproximadamente vacías cuando el joystick está centrado.

Los valores X1 e Y1 deben mostrar las lecturas ADC reales de 12 bits.

Si durante una captura externa el ADC está ocupado, conservar temporalmente la última lectura válida del joystick e indicar que está pausada, evitando modificar el ADC mientras realiza conversiones.

### 10.4. Pantalla 2 — DATE

Mostrar la fecha obtenida del RTC DS1307.

```text
+--------------------------+
|12:34:56              DATE|
|--------------------------|
|                          |
| Day:     03              |
| Month:   12              |
| Year:    2026            |
|                          |
+--------------------------+
```

La fecha y hora deben actualizarse automáticamente a partir del RTC.

No utilizar una fecha fija escrita en el código como sustituto de las lecturas del RTC.

### 10.5. Pantalla 3 — CAPTURE

Mostrar información del subsistema de captura de las señales del generador.

```text
+--------------------------+
|12:34:56           CAPTURE|
|--------------------------|
| Fs: 20000 Hz   +-------+ |
| N: 512         | /\/\  | |
| CH: 4,1        |/    \ | |
| Status: READY  +-------+ |
+--------------------------+
```

Información principal:

- Frecuencia de muestreo configurada.
- Número de muestras por canal.
- Canales ADC utilizados.
- Estado de adquisición.

Estados sugeridos:

- IDLE.
- CAPTURING.
- READY.
- ERROR.

Opcionalmente mostrar una gráfica de la última señal capturada, reduciendo adecuadamente las 512 muestras a la cantidad de columnas disponibles.

Si se implementa una gráfica:

- No generar señales senoidales ficticias para representar una captura real, ya que sera comprobado con un osciloscopio.
- Utilizar exclusivamente datos adquiridos por el ADC.
- Mostrar una indicación cuando todavía no existan datos válidos.
- Evitar que la gráfica salga de los límites establecidos.
- La visualización no debe alterar los arreglos originales de adquisición.

La gráfica OLED es una funcionalidad adicional. El requisito obligatorio del examen es poder presentar los datos mediante UART.

Priorizar primero la captura correcta y la transmisión serial.

### 10.6. Pantalla 4 — RGB

Mostrar la configuración del LED RGB y su efecto de respiración.

```text
+--------------------------+
|12:34:56               RGB|
|--------------------------|
| R: 100%  ==============  |
| G:  40%  ======          |
| B:  75%  ===========     |
| Period: 2.0 s            |
| Mode: BREATH             |
+--------------------------+
```

Mostrar:

- Intensidad configurada del canal rojo.
- Intensidad configurada del canal verde.
- Intensidad configurada del canal azul.
- Barras gráficas correspondientes a cada color.
- Periodo de respiración.
- Estado o modo de funcionamiento.

Las barras pueden representar las intensidades máximas configuradas mediante UART. Si se decide representar el duty cycle instantáneo, debe documentarse claramente esa diferencia.

Las intrucciones del profesor sobre el RGB estan en: stm32-course-erobertos/my-work/Tareas/Artifact:DMA_Breathing_LED(Esteban_Copia).md

La pantalla no debe modificar el efecto de respiración al actualizarse. A no ser que sea mencionado en las instrucciones del profesor del RGB.

## 11. LED RGB de cátodo común

### 11.1. Conexiones

| Terminal LED | GPIO | Canal PWM | Resistencia |
|---|---|---|---|
| Rojo | PC6 | TIM3_CH1 | 330 ohmios |
| Verde | PC8 | TIM3_CH3 | 330 ohmios |
| Azul | PC9 | TIM3_CH4 | 330 ohmios |
| Cátodo común | GND | No aplica | No aplica |

Cada color tendrá una resistencia limitadora independiente.

El LED es de cátodo común, por lo que:

- Duty cycle de 0%: apagado.
- Duty cycle de 100%: intensidad máxima disponible.

Utilizar PWM con polaridad activa alta.

### 11.2. Efecto de respiración

El profesor solicitó implementar un LED cuyo brillo aumente y disminuya gradualmente, simulando una respiración.

La implementación original presentada por el profesor correspondía a un LED convencional. Para el examen debe adaptarse a un LED RGB, permitiendo seleccionar el color o combinación de colores y la velocidad de respiración mediante comandos UART.

Referencia del profesor:

https://claude.ai/artifact/Qi7xiquBpeMKd6AWFmueMh (stm32-course-erobertos/my-work/Tareas/Artifact:DMA_Breathing_LED(Esteban_Copia).md)

Si el contenido de esta referencia está disponible, revisarlo antes de elegir el algoritmo. No inventar el contenido de la guía si no es accesible.

Implementación propuesta:

- TIM3 genera tres señales PWM independientes.
- Frecuencia portadora PWM inicial: aproximadamente 1 kHz.
- El update de TIM3 solicita una transferencia DMA burst (DMA1 Stream2 Canal 5, circular) que actualiza CCR1..CCR4 desde una tabla. No se usa un segundo timer.
- La velocidad de respiración debe ser independiente de la frecuencia portadora PWM.
- El efecto debe funcionar sin `HAL_Delay()` y sin bucles bloqueantes.
- Los colores deben conservar su proporción durante el ciclo de respiración.

Conceptualmente:

```text
Duty_R = Intensidad_R * Factor_Respiracion
Duty_G = Intensidad_G * Factor_Respiracion
Duty_B = Intensidad_B * Factor_Respiracion
```

El factor de respiración debe variar progresivamente entre 0 y 1 y regresar a 0.

Puede utilizarse inicialmente una rampa triangular discreta, una tabla de consulta o una función suave, dependiendo del método utilizado en la guía del profesor.

Priorizar una implementación sencilla, determinista y fácil de justificar.

### 11.3. Control del RGB

La UART debe permitir como mínimo:

- Seleccionar el color o combinación de colores.
- Modificar la velocidad o periodo de respiración.

Preferiblemente utilizar intensidades individuales de 0 a 100 para rojo, verde y azul.

Funcionalidades adicionales opcionales:

- Encender y apagar el LED.
- Seleccionar modo fijo o respiración.
- Consultar la configuración actual.

Validar todos los parámetros recibidos mediante UART.

## 12. Sistema ADC y adquisición de señales

### 12.1. Arquitectura general

El STM32F411RE dispone de un solo periférico ADC de 12 bits con múltiples canales de entrada.

Se utilizan **únicamente dos entradas físicas, PA4 y PA1**, tanto para el joystick como para el generador de señales (instrucción del profesor, 2026-12-03). No se usan otros pines analógicos.

| Rank | Pin | Canal | Con joystick | En la prueba con generador |
|---|---|---|---|---|
| 1 | PA4 | ADC1_IN4 | Eje vertical | Señal 1 |
| 2 | PA1 | ADC1_IN1 | Eje horizontal | Señal 2 |

Para la prueba con generador se **retira físicamente el joystick** y la señal se inyecta en el pin donde estaba VRX o VRY, cerrando el circuito con GND.

La secuencia de canales es siempre la misma. Entre el modo joystick y el modo captura solo cambian la frecuencia de TIM2 y la configuración del DMA.

En cada captura se llenan los dos arreglos de 512 datos, uno por cada señal, sin importar en cuál entrada esté conectado el generador.

El firmware no puede detectar si hay joystick o generador: el modo se selecciona por comandos y es independiente de la pantalla OLED.

### 12.2. Conexión del generador de señales

Procedimiento:

1. Ajustar y verificar la señal en el osciloscopio antes de conectarla.
2. Retirar el joystick de VRX y VRY. Nunca conectar el generador mientras el potenciómetro siga en ese pin.
3. Retirar del pin el capacitor de 100 nF.
4. Conectar la señal a PA4 o PA1 a través de una resistencia de 1 kohmio en serie.
5. Conectar el GND del generador al GND del STM32.

Por qué se retira el capacitor de 100 nF: con 1 kohmio en serie y 50 ohmios del generador forma un filtro pasa bajos de `fc = 1 / (2 * pi * 1050 * 100 nF)`, aproximadamente 1.5 kHz. A 3000 Hz la amplitud bajaría a cerca del 45 % de la original (a 800 Hz, a cerca del 88 %).

Un capacitor de 1 nF (opcional) en su lugar da una frecuencia de corte aproximada de 159 kHz (151 kHz contando los 50 ohmios), que no afecta la banda de prueba.

La entrada que no recibe señal no debe quedar flotando en lo posible: conectarla a GND mediante 1 kohmio. Una entrada flotante puede mostrar ruido o un residuo de la señal del otro canal. Confirmar con el profesor si usará una o dos señales.

La señal debe mantenerse entre 0 y 3.3 V. La tolerancia a 5 V de los pines no aplica en modo analógico.

El circuito descrito no constituye una protección completa frente a sobretensiones.

Ejemplo de señal de prueba:

- Forma de onda: senoidal.
- Frecuencia: 2 kHz.
- Amplitud: 2 Vpp.
- Offset DC: +1.65 V.
- Voltaje mínimo: 0.65 V.
- Voltaje máximo: 2.65 V.

Al retirar el joystick completo también se pierde su pulsador. Si no es posible dejar SW conectado, el comando `adc capture` debe mostrar automáticamente la pantalla CAPTURE (implementar en la Etapa 5). El pull-up interno de PA0 evita pulsaciones falsas con el pin libre.

### 12.3. Requerimientos obligatorios del examen

- Resolución ADC de 12 bits.
- Adquisición de dos señales.
- Frecuencia de muestreo configurable mediante comandos UART.
- Disparo por hardware mediante un temporizador.
- Utilización de los bits EXTEN y EXTSEL de ADC_CR2.
- Uso de DMA para transferir los resultados a memoria.
- Dos arreglos de 512 muestras, uno por canal.
- Presentación de los datos capturados mediante UART.
- Correcto funcionamiento con señales de prueba entre 800 y 3000 Hz.

No utilizar la interrupción de un temporizador para llamar manualmente a una función que inicie cada conversión ADC.

### 12.4. Temporizador de muestreo

Utilizar TIM2 como fuente de disparo hardware.

Configuración propuesta:

- TIM2 Master Mode.
- Master Output Trigger: Update Event (TRGO).
- ADC External Trigger: TIM2_TRGO.
- External Trigger Edge: Rising.
- Scan Conversion Mode habilitado.
- Dos conversiones por secuencia.
- Continuous Conversion Mode deshabilitado para respetar el disparo periódico externo.
- DMA configurado adecuadamente según el modo de adquisición.

Cada evento TRGO debe iniciar una secuencia de dos conversiones ADC.

La frecuencia de muestreo por canal es:

`Fs = F_TIM2 / ((PSC + 1) * (ARR + 1))`

Frecuencia inicial propuesta: 20 kHz por canal.

Si el reloj efectivo de TIM2 es de 100 MHz:

- PSC = 0.
- ARR = 4999.

No asumir que TIM2 funciona a 100 MHz sin verificar el árbol de relojes, los prescalers APB y la configuración RCC.

Para una señal de 3000 Hz, la frecuencia de muestreo debe superar 6000 Hz según el criterio de Nyquist.

Validar también que el ADC pueda completar las dos conversiones antes del siguiente evento TRGO, considerando ADC clock, sampling time y resolution.

El filtro opcional de 159 kHz de la señal del generador no debe describirse como un filtro antialiasing adecuado para un muestreo a 20 kHz.

### 12.5. Almacenamiento mediante DMA

Para la captura de dos canales se propone un buffer intercalado de 1024 elementos:

```c
uint16_t adc_dma_buffer[1024];
uint16_t adc_channel_1[512];
uint16_t adc_channel_2[512];
```

La secuencia esperada será:

```text
CH1[0], CH2[0], CH1[1], CH2[1], ... CH1[511], CH2[511]
```

Al finalizar la captura, separar los datos:

```text
adc_channel_1[i] = adc_dma_buffer[2 * i]
adc_channel_2[i] = adc_dma_buffer[2 * i + 1]
```

Utilizar DMA en modo Normal para una captura finita de 512 muestras por canal.

Para el modo joystick puede utilizarse DMA circular u otra configuración compatible con el proyecto y con el enunciado, sin modificar el buffer de una captura externa válida.

Configurar adecuadamente:

- Peripheral-to-Memory.
- Peripheral Data Alignment: Half Word.
- Memory Data Alignment: Half Word.
- Memory Increment habilitado.
- Peripheral Increment deshabilitado.

Verificar la interfaz de tipos de datos de las funciones HAL, incluyendo cualquier cast necesario para iniciar ADC DMA.

La ISR o callback de finalización debe realizar únicamente las acciones necesarias y establecer una bandera de disponibilidad.

El procesamiento de datos, separación de canales, generación de texto y actualización de la OLED deben ejecutarse fuera de la interrupción.

Detener los disparos del temporizador oportunamente al completar la adquisición para evitar conversiones adicionales y condiciones de overrun.

### 12.6. Diferencia temporal entre canales

Los dos canales se convierten sucesivamente utilizando el mismo ADC.

Por consiguiente, no deben describirse como dos conversiones estrictamente simultáneas.

Cada evento TRGO inicia una secuencia que adquiere ambos canales con una pequeña separación temporal determinada por el tiempo de conversión.

### 12.7. Cambio entre modo joystick y modo captura

Los canales y ranks no cambian (siempre PA4 y PA1). Cambian la frecuencia de TIM2, la longitud y el modo del DMA y las solicitudes DMA continuas del ADC.

Implementar una transición controlada:

1. Detener los disparos de TIM2.
2. Detener ADC y DMA de forma segura.
3. Reconfigurar el modo del DMA (circular o normal) y el bit DDS de ADC_CR2.
4. Ajustar la frecuencia de TIM2.
5. Limpiar las condiciones pendientes que corresponda.
6. Iniciar nuevamente ADC y DMA.
7. Iniciar el temporizador cuando todo esté preparado.

No modificar la configuración mientras el ADC se encuentra convirtiendo.

Durante una captura externa, el joystick puede conservar su última posición válida.

Una vez completada y almacenada la captura, se puede reanudar la adquisición del joystick, siempre que los arreglos de resultados permanezcan protegidos contra sobrescritura.

Una nueva captura debe gestionar correctamente el estado de los datos anteriores y cualquier transmisión UART pendiente.

## 13. Comunicación UART

Reutilizar preferiblemente la estructura de procesamiento de comandos implementada en la Tarea_3.

El examen exige comunicación UART mediante DMA.

Revisar cómo se implementaron previamente:

- Recepción de datos.
- Transmisión de datos.
- Buffers.
- Detección de fin de comando.
- Callbacks.
- Procesamiento de comandos.
- Validación de parámetros.
- Manejo de errores.

No reemplazar una implementación funcional de la Tarea_3 sin una razón técnica.

Utilizar USART2 mediante ST-LINK Virtual COM Port si esta es la configuración compatible con el proyecto.

Conservar inicialmente los parámetros UART utilizados en la Tarea_3. Si no existe una configuración previa aplicable, proponer 115200 baud, 8 bits, sin paridad y un bit de parada.

### 13.1. Comandos requeridos

Aunque el examen menciona un mínimo general de 10 comandos, la suma de los mínimos de sus categorías corresponde a 11 comandos.

Por lo tanto, implementar al menos los 11 comandos correspondientes a las categorías obligatorias, además de los comandos auxiliares necesarios.

Los nombres de la siguiente tabla son propuestas funcionales. Adaptar la sintaxis final a la metodología utilizada en la Tarea_3 y a las instrucciones del profesor.

| Comando propuesto | Función | Categoría |
|---|---|---|
| `HELP` | Mostrar comandos disponibles | General |
| `MCO SOURCE HSI` | Seleccionar HSI, LSE o PLL | MCO |
| `MCO PRESCALER 2` | Configurar prescaler MCO1 | MCO |
| `RTC SETTIME 12:30:00` | Configurar hora | RTC |
| `RTC GETTIME` | Consultar hora | RTC |
| `RTC SETDATE 2026-12-03` | Configurar fecha | RTC |
| `RTC GETDATE` | Consultar fecha | RTC |
| `ADC FS 20000` | Configurar frecuencia de muestreo | ADC |
| `ADC CAPTURE` | Capturar las señales de PA4 y PA1 | ADC |
| `ADC READ` | Transmitir los datos capturados | ADC |
| `RGB COLOR 100 0 50` | Configurar intensidades RGB | RGB |
| `RGB PERIOD 2000` | Configurar periodo de respiración en ms | RGB |
| `ADC MODE JOYSTICK` | Seleccionar modo de adquisición | Auxiliar |
| `ADC STATUS` | Consultar estado de adquisición | Auxiliar |
| `RGB STATUS` | Consultar configuración RGB | Auxiliar |
| `RGB OFF` | Apagar el LED RGB | Opcional |
| `RGB ON` | Habilitar el LED RGB | Opcional |

Implementar las funcionalidades obligatorias aunque se decida utilizar nombres de comandos distintos.

El comando HELP debe reflejar exclusivamente los comandos realmente implementados.

Los comandos deben responder con mensajes claros de éxito o error.

Ejemplos conceptuales:

```text
> ADC FS 20000
OK: Sampling frequency = 20000 Hz

> ADC CAPTURE
OK: Capture started

> ADC STATUS
READY: 512 samples per channel

> RGB COLOR 100 0 50
OK: RGB = 100, 0, 50

> RGB PERIOD 2000
OK: Breathing period = 2000 ms
```

### 13.2. Transmisión de los datos ADC

Preferiblemente utilizar un formato CSV compatible con el procesamiento posterior en el computador.

Ejemplo:

```text
# Fs=20000 Hz
# Samples=512
Index,CH1,CH2
0,2048,1852
1,2357,2021
2,2635,2186
...
511,2015,1830
```

Los datos anteriores son solamente ilustrativos.

En la implementación real, utilizar los valores efectivamente capturados.

La transmisión debe realizarse mediante DMA y sin mantener bloqueado el programa durante el envío completo de las 512 filas.

Gestionar la duración y propiedad de los buffers TX:

- No sobrescribir un buffer mientras DMA lo está transmitiendo.
- No utilizar buffers locales que pierdan su validez antes de completar la transmisión.
- Evitar transmisiones superpuestas.
- Utilizar una cola sencilla o transmisión por bloques si resulta necesario.

Validar que la captura esté disponible antes de ejecutar el comando de lectura.

Documentar que la frecuencia de adquisición ADC es independiente de la velocidad de transmisión UART.

## 14. Configuración RCC y MCO1

El procesador debe funcionar a 100 MHz.

Reutilizar, si es correcta, la configuración de relojes de la Tarea_3.

Verificar:

- Fuente del PLL.
- PLLM.
- PLLN.
- PLLP.
- PLLQ, si resulta relevante.
- Voltage Scaling.
- Flash Latency.
- Prescaler AHB.
- Prescaler APB1.
- Prescaler APB2.
- Relojes efectivos de los temporizadores.
- Frecuencia del ADC.

No modificar arbitrariamente los valores de reloj existentes si cumplen los requerimientos.

### 14.1. MCO1

Reservar PA8 como salida MCO1.

Debe ser posible seleccionar mediante UART:

- HSI.
- LSE.
- PLL.

También deben poder seleccionarse los prescalers disponibles:

- División por 1.
- División por 2.
- División por 3.
- División por 4.
- División por 5.

El cambio de fuente de MCO1 no debe cambiar accidentalmente la fuente del reloj principal del procesador.

Mantener activo el pin MCO1 para verificar su frecuencia utilizando un osciloscopio.

Verificar la disponibilidad física del oscilador LSE de 32.768 kHz en la NUCLEO utilizada.

No sustituir silenciosamente LSE por LSI.

Si LSE no está disponible o no alcanza el estado Ready, informar el problema, evitar esperas infinitas y documentar qué se necesita para satisfacer el requerimiento.

El RTC DS1307 es independiente del LSE interno del STM32.

## 15. LED de estado

Utilizar el LED de la Breadboard_NucleoSTM_v2, asociado a PH1, verificando que sea visible durante la evaluación.

El enunciado exige un Blink de 250 ms controlado de forma independiente por un temporizador.

Utilizar TIM11:

- Timer en modo base.
- Interrupción de actualización cada 250 ms.
- Toggle del GPIO PH1 en cada evento.

Esto produce, bajo la interpretación de un cambio de estado cada 250 ms, un ciclo completo de 500 ms.

Confirmar esta interpretación con la implementación utilizada previamente en la asignatura.

El LED debe continuar funcionando independientemente de:

- Comunicación UART.
- Actualización OLED.
- Captura ADC.
- Configuración del RTC.
- Efecto de respiración RGB.
- Pulsaciones del joystick.

No implementar el Blink mediante `HAL_Delay()` dentro del bucle principal.

No utilizar el LED RGB como sustituto del LED de estado.

## 16. Arquitectura del firmware

Respetar prioritariamente la estructura encontrada en la Tarea_3.

Si resulta compatible, separar las responsabilidades en módulos:

```text
Core/
├── Inc/
│   ├── main.h
│   ├── app.h
│   ├── commands.h
│   ├── joystick.h
│   ├── adc_capture.h
│   ├── DS1307.h
│   ├── ssd1306.h
│   ├── display_ui.h
│   └── rgb_led.h
│
└── Src/
    ├── main.c
    ├── app.c
    ├── commands.c
    ├── joystick.c
    ├── adc_capture.c
    ├── DS1307.c
    ├── ssd1306.c
    ├── display_ui.c
    └── rgb_led.c
```

Esta estructura es una propuesta orientativa y no una obligación.

Si la Tarea_3 utiliza otra estructura modular que es adecuada, conservarla.

No crear abstracciones excesivas ni módulos innecesarios.

La aplicación debe poder comprenderse fácilmente durante la sustentación.

### 16.1. Estados independientes

Considerar al menos los siguientes estados:

```text
DisplayPage:
    JOYSTICK
    DATE
    CAPTURE
    RGB

AcquisitionMode:
    JOYSTICK
    EXTERNAL_CAPTURE

CaptureState:
    IDLE
    CAPTURING
    READY
    ERROR

RGBMode:
    OFF
    BREATHING
    STATIC (opcional)
```

La implementación concreta puede utilizar `enum`, estructuras y banderas según el estilo de la Tarea_3. Tambien se puede guiar de la Tarea_2 para ver el uso y estructura de la FSM (pero sin usar el bare-metal, debe ser HAL).

### 16.2. Interrupciones y callbacks

Mantener las ISR cortas.

Utilizar las interrupciones para:

- Detección del pulsador.
- Blink del LED de estado.
- Eventos de actualización del efecto RGB.
- Finalización de ADC DMA.
- Eventos de recepción y transmisión UART.
- Manejo de errores de periféricos, cuando corresponda.

Evitar dentro de las interrupciones:

- `HAL_Delay()`.
- Procesamiento extenso de comandos.
- Transferencias I2C bloqueantes.
- Generación de gráficos OLED.
- Envío de grandes cantidades de texto.
- Bucles de espera sin límite.

Utilizar banderas y estados para trasladar el procesamiento pesado al contexto principal.

Gestionar adecuadamente las variables compartidas entre ISR y programa principal. Utilizar `volatile` cuando corresponda, teniendo presente que por sí solo no garantiza atomicidad ni sincronización.

## 17. Convenciones y calidad del código

El código debe ser adecuado para un estudiante de Electrónica Digital y Microcontroladores que necesita comprenderlo y sustentarlo.

Requisitos:

- Utilizar lenguaje C.
- Mantener las convenciones de la Tarea_3.
- Utilizar tipos de tamaño fijo, como `uint8_t`, `uint16_t` y `uint32_t`.
- Evitar números mágicos.
- Definir constantes descriptivas.
- Utilizar nombres de funciones y variables claros.
- Mantener funciones cortas y responsabilidades específicas.
- Utilizar comentarios en español.
- Conservar los términos técnicos en inglés cuando resulte natural: Timer, Callback, DMA, Trigger, Rank, Duty Cycle, Debounce, etc.
- No comentar innecesariamente cada línea evidente.
- Explicar las configuraciones de registros y periféricos que puedan ser relevantes para la sustentación.
- Evitar asignación dinámica de memoria.
- Evitar recursión.
- Validar los parámetros recibidos.
- Comprobar valores de retorno relevantes de HAL.
- Utilizar buffers de tamaño acotado.
- Evitar desbordamientos.
- Utilizar `snprintf()` o mecanismos equivalentes seguros.
- Evitar esperas bloqueantes innecesarias.
- Considerar las recomendaciones de The Power of 10 de NASA/JPL en el código de aplicación.

No modificar innecesariamente los drivers HAL generados por ST.

### 17.1. Configuración de periféricos sin STM32CubeMX

El proyecto no tiene archivo `.ioc`: los periféricos se configuran a mano con HAL.

Mantener coherencia entre:

- Código de inicialización (GPIO, DMA, NVIC, RCC y periféricos).
- `stm32f4xx_hal_conf.h` (módulos habilitados).
- `CMakeLists.txt` (drivers HAL compilados).
- `stm32f4xx_it.c` (vectores de interrupción).

La equivalencia de la configuración en términos de STM32CubeMX está en `Examen_TallerV/Etapa0_Analisis.md`, sección 5.

## 18. Orden de implementación (vigente desde 2026-12-03)

La captura ADC pasó a ser la Etapa 2: es obligatoria y solo depende del reloj y la UART.

### Etapa 0 — Análisis (completada, 2026-12-03)

- Revisar Tarea_3 y el enunciado oficial.
- Identificar funcionalidades reutilizables.
- Verificar pines y conflictos de DMA, Timer y GPIO.
- Presentar una propuesta de implementación.

### Etapa 1 — Infraestructura básica

- Configurar procesador a 100 MHz.
- Organizar la aplicación como FSM dentro de `app_loop()`.
- Reutilizar la UART con DMA.
- Implementar HELP.
- Implementar LED de estado mediante TIM11 en PH1.
- Implementar comandos MCO1.

### Etapa 2 — Captura ADC con generador

- Configurar PA4 y PA1 como entradas analógicas (ADC1_IN4 y ADC1_IN1).
- Implementar TIM2_TRGO.
- Configurar secuencia de dos canales.
- Implementar DMA con 1024 conversiones.
- Separar en dos arreglos de 512 datos.
- Implementar frecuencia configurable mediante UART.
- Implementar transmisión de datos.

### Etapa 3 — Bus I2C y RTC

- Configurar I2C1.
- Verificar direcciones de dispositivos.
- Implementar driver DS1307.
- Implementar comandos de configuración y lectura del RTC.
- Verificar persistencia de la fecha y hora.

### Etapa 4 — LED RGB

- Configurar PWM de TIM3.
- Verificar individualmente rojo, verde y azul.
- Implementar efecto de respiración con DMA burst.
- Implementar comandos de color y periodo.

### Etapa 5 — OLED

- Inicializar SSD1306.
- Verificar escritura de texto y gráficos.
- Implementar encabezado común.
- Implementar las pantallas DATE, RGB y CAPTURE.
- Enviar el framebuffer por páginas.

### Etapa 6 — Joystick

- Reutilizar PA4, PA1 y la secuencia de la Etapa 2.
- Implementar la lectura continua mediante ADC y DMA, y la transición con el modo captura.
- Calibrar centros y extremos.
- Implementar la pantalla JOYSTICK (punto gráfico y barras dinámicas).
- Configurar PA0 como EXTI0.
- Implementar debounce por software con TIM10.
- Implementar navegación entre pantallas.

### Etapa 7 — Integración y validación

- Verificar funcionamiento conjunto.
- Comprobar que no existan conflictos de periféricos.
- Revisar errores y warnings.
- Probar comandos inválidos.
- Probar adquisición y transmisión simultáneas con las demás funcionalidades.
- Opcional: gráfica de la señal capturada en la OLED.
- Preparar documentación técnica para la sustentación.

## 19. Pruebas de aceptación

El proyecto deberá permitir verificar los siguientes resultados:

| Prueba | Resultado esperado |
|---|---|
| Reloj del MCU | 100 MHz |
| MCO1 | Selección HSI, LSE y PLL con prescalers |
| LED de estado | Toggle cada 250 ms de forma independiente |
| UART DMA | Recepción y transmisión funcional |
| HELP | Listado actualizado de comandos |
| RTC | Configuración y lectura correcta |
| RTC después de reinicio | Conservación de la fecha y hora |
| OLED | Visualización de las cuatro pantallas |
| Joystick centrado | Punto centrado y barras aproximadamente vacías |
| Joystick desplazado | Punto y barras responden correctamente |
| Pulsador | Un cambio de pantalla por pulsación |
| Pulsación prolongada | No genera cambios repetitivos |
| RGB rojo | Encendido independiente |
| RGB verde | Encendido independiente |
| RGB azul | Encendido independiente |
| Mezcla RGB | Combinación correcta de intensidades |
| Respiración | Aumento y disminución gradual del brillo |
| Comandos RGB | Modificación de color y periodo |
| ADC | Resolución de 12 bits |
| ADC Trigger | Disparo por hardware TIM2_TRGO |
| ADC DMA | 512 muestras por cada señal |
| ADC frecuencia | Configurable mediante UART |
| Generador | Con el joystick retirado, adquisición entre 800 y 3000 Hz en PA4 o PA1 |
| ADC READ | Transmisión de muestras reales |
| Concurrencia | Blink, RGB, RTC y UART siguen funcionando |
| Errores | Comandos incorrectos no bloquean el sistema |

Realizar las pruebas de hardware que sean posibles y distinguirlas de las verificaciones realizadas únicamente mediante compilación o análisis del código.

No declarar como probado físicamente algo que no se haya ejecutado sobre la tarjeta.

## 20. Documentación para la sustentación

Además del firmware, generar o mantener una documentación técnica que explique:

- Asignación definitiva de pines.
- Configuración de periféricos (equivalencia en STM32CubeMX).
- Árbol de relojes.
- Frecuencias de los temporizadores.
- Cálculo de PSC y ARR.
- Funcionamiento de PWM.
- Efecto de respiración RGB.
- Funcionamiento del debounce por software.
- Justificación de los filtros RC del joystick y de retirarlos al usar el generador.
- Funcionamiento del bus I2C Open-Drain.
- Resistencias pull-up incorporadas en los módulos.
- Protocolo del DS1307.
- Conversiones BCD.
- Funcionamiento del ADC.
- Selección de canales y ranks.
- Disparo por hardware mediante TRGO.
- Bits EXTEN y EXTSEL de ADC_CR2.
- Transferencias mediante DMA.
- Diferencia entre frecuencia de muestreo y frecuencia de conversión.
- Diferencia entre captura y transmisión UART.
- Manejo de interrupciones.
- Arquitectura del firmware.
- Máquina de estados.
- Comandos disponibles.
- Procedimiento de pruebas.
- Problemas pendientes o limitaciones identificadas.

Cuando sea relevante, indicar qué registros del STM32 modifica la configuración realizada mediante HAL.

No es necesario reimplementar manualmente todos los drivers mediante registros si HAL cumple los requerimientos, pero sí comprender qué hace HAL y qué recursos de hardware utiliza.

## 21. Instrucción final para comenzar

Comienza analizando el contenido de Tarea_3 y del enunciado oficial del examen.

No generes inmediatamente todo el proyecto desde cero, en @stm32-course-erobertos/my-work/Tareas/Examen_TallerV/ ya se encuentrea la copia de Taller_3 que se puede modificar.

Primero entrega:

1. Un resumen de la estructura encontrada en Tarea_3.
2. Las funcionalidades que podemos reutilizar.
3. Una matriz de cumplimiento de los requerimientos del examen.
4. La configuración de periféricos necesaria.
5. La verificación de la asignación de pines.
6. Los posibles conflictos de Timer, ADC, DMA e interrupciones.
7. Los archivos que deben crearse o modificarse.
8. Un plan de implementación por etapas.
9. Las decisiones técnicas que todavía requieren confirmación o pruebas físicas.

Después de presentar el análisis, proceder con el desarrollo incremental del firmware, manteniendo la estructura de la Tarea_3 siempre que sea técnicamente adecuada.

La prioridad es obtener un proyecto funcional, verificable, sencillo de comprender y que pueda defenderse adecuadamente durante la sustentación oral.

## 22. Registro de cambios (trazabilidad)

| Fecha | Secciones | Cambio | Motivo |
|---|---|---|---|
| 2026-12-03 | 5, 6 | LED de estado: PH1 con TIM11 (antes PA5 en la tabla de pines y TIM4 en la de timers) | Se contradecía con las secciones 4.2 y 15 |
| 2026-12-03 | 6, 11.2 | Respiración RGB con DMA burst desde TIM3_UP (antes TIM5) | Sigue la guía del profesor y no usa CPU |
| 2026-12-03 | 6 | TIM10 asignado al debounce | Una tarea por timer, como en la Tarea_2 |
| 2026-12-03 | 1, 4.1, 17.1, 20, 21 | VS Code + CMake sin STM32CubeMX | La Tarea_3 no tiene `.ioc` |
| 2026-12-03 | 18 | Nuevo orden: ADC, I2C/RTC, RGB, OLED, Joystick | La captura ADC es obligatoria y solo depende de reloj y UART |
| 2026-12-03 | Etapa 1 | Implementada y compilada (ver `Examen_TallerV/Etapa1_Infraestructura.md`); pendiente de prueba en la tarjeta | Trazabilidad |
| 2026-12-03 | 4.2, 5, 7.1, 10.5, 12.1, 12.2, 12.7, 13.1, 18, 19, 20 | La captura usa PA4 y PA1 con el joystick retirado; se eliminan PC0 y PC1 | Aclaración del profesor; corrige un malentendido anterior sobre entradas externas separadas |
| 2026-12-03 | Etapa 2 | Captura ADC implementada y compilada; TX UART corregida (ver `Examen_TallerV/Etapa2_Captura_ADC.md`); pendiente de prueba en la tarjeta | Trazabilidad |
| 2026-12-03 | Etapa 2 | Probada en la tarjeta con joystick (centro y un extremo); faltan los demás extremos y el generador | Trazabilidad |
| 2026-12-03 | 5, 7.1, 12.1 | Cables del joystick cruzados: pin VRY del módulo a PA4 (horizontal) y VRX a PA1 (vertical) | Orientación del montaje; pendiente de recablear y verificar |
| 2026-12-04 | Etapa 3 | I2C1 y driver DS1307 implementados y compilados (ver `Examen_TallerV/Etapa3_I2C_RTC.md`); pendiente de prueba en la tarjeta | Trazabilidad |
| 2026-12-04 | 8.1, 9 | Observación sin cambiar el texto: el DS1307 exige VCC de 4.5 a 5.5 V y no tiene bit OSF (se revisa CH) | Contradicción con la hoja de datos; pendiente de decisión sobre la alimentación |
| 2026-12-04 | Etapa 4 | LED RGB con ráfaga DMA desde TIM3_UP implementado y compilado (ver `Examen_TallerV/Etapa4_LED_RGB.md`); pendiente de prueba en la tarjeta | Trazabilidad |
| 2026-12-04 | Etapa 5 | OLED SSD1306 con las cuatro pantallas, implementada y compilada (ver `Examen_TallerV/Etapa5_OLED.md`); bus a 100 kHz porque el DS1307 no admite 400 kHz; pendiente de prueba en la tarjeta | Trazabilidad |
| 2026-12-04 | Etapa 6 | Joystick (DMA circular a 100 Hz), comandos `adc mode` y `joy`, pulsador con EXTI0 y TIM10, implementados y compilados (ver `Examen_TallerV/Etapa6_Joystick.md`); pendiente de prueba en la tarjeta | Trazabilidad |
| 2026-12-04 | 5, 7.1, 12.1 | Cableado recto (VRX a PA4, VRY a PA1) e intercambio de ejes por software | Solicitud del estudiante: evitar cables cruzados |
