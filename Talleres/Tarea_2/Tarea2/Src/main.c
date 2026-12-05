/**
 ******************************************************************************
 main.c
 Control de un LED RGB y un DAC con un encoder rotatorio (STM32F411RE)
 Carlos Ronaldo Martínez Beltrán

 
  ========================= HERRAMIENTAS DE HARDWARE =========================
 
  - Tarjeta Nucleo con STM32F411RE, reloj HSI de 16 MHz (sin PLL): todos los
    timers reciben 16 MHz.
  - Encoder rotatorio con pulsador: CLK -> PA0, DT -> PA1, SW1 -> PC0.
  - LED RGB: verde -> PA6, azul -> PA7, rojo -> PB1, cada uno con una
    resistencia de 10 kOhm.
  - DAC simple: PB0 (PWM) -> filtro pasa-bajas doble (fc de 723 Hz aproximadamente) -> op-amp
    seguidor de voltaje (buffer). La salida del buffer es la salida del DAC.
  - LED de estado (blinky) en PH1.
  - Entrada de captura de frecuencia: PB10.
  - Protoboard, resistencias y cables.
 
  ======================= TIMERS UTILIZADOS (A a E) ===========================
 
    Timer_A  TIM11  Blinky: interrupción cada 100 ms que conmuta PH1.
    Timer_B  TIM3   PWM de 4 canales a 10 kHz (PSC = 0, ARR = 1599, 1600
                    niveles): CH1 -> PA6 (verde), CH2 -> PA7 (azul),
                    CH3 -> PB0 (DAC), CH4 -> PB1 (rojo).
    Timer_C  TIM2   Captura de frecuencia (32 bits) en PB10 (canal 3).
    Timer_D  TIM5   Encoder (32 bits) en PA0 y PA1, modo encoder 3.
    Timer_E  TIM4   Antirrebote de SW1: un pulso de 50 ms.
 
  ============================ FUNCIONAMIENTO =================================
 
  1) Modos: SW1 cambia de modo de forma cíclica:

    COLOR_ROJO -> COLOR_VERDE -> COLOR_AZUL -> COLOR_ALL -> OTHERS -> ...

    COLOR_ROJO / VERDE / AZUL: el encoder modifica solo el duty de ese color;
    los demás permanecen sin cambio.

    COLOR_ALL: el encoder modifica el duty de los tres colores a la vez.

    OTHERS:    el encoder modifica el duty del cuarto canal (PB0), que genera
               el voltaje del DAC.
 
  2) Encoder (TIM5). El timer cuenta los flancos de CLK y DT. Cada paso
     mecánico equivale a 4 cuentas, y el sentido de giro determina el signo:
     CW suma y CCW resta. Cada paso cambia el duty del modo activo en 16
     unidades (1 % de 1600), con saturación entre 0 y 1600. Los filtros de
     entrada del timer reducen el rebote del encoder.
 
  3) PWM y DAC (TIM3). Los cuatro canales comparten la frecuencia (10 kHz) y
     cada uno tiene su propio CCR, que fija su duty. En el DAC, el filtro
     pasa-bajas convierte el PWM en un voltaje continuo proporcional al duty
     (Vout = 3.3 V * CCR3 / 1600, de 0 V a 3.3 V), y el buffer evita que la
     carga altere ese voltaje.
 
  4) Antirrebote de SW1. El primer flanco de bajada en PC0 genera la
     interrupción EXTI0, que se enmascara y arranca TIM4 (50 ms). Al vencer,
     si el pulsador sigue presionado se registra la pulsación, se limpia el
     EXTI y se reactiva. Así cada pulsación cuenta una sola vez.
 
  5) Captura de frecuencia (TIM2). En cada flanco de subida en PB10 se
     guarda el valor del contador (ticks de 62.5 ns). El periodo es la
     diferencia entre dos capturas consecutivas, y la frecuencia es
     f = 16 000 000 / periodo (Hz). Al ser de 32 bits, el contador casi nunca
     se desborda.
 
  6) Máquina de estados (FSM). Las interrupciones solo levantan banderas;
     get_next_event() las convierte en un único evento por pasada, con esta
     prioridad: botón > encoder > captura > blinky. El ciclo while(1) nunca
     se bloquea.
 
     STATE_IDLE es el único estado que lee eventos y redirige:
        EV_BUTTON  -> STATE_NEXT_MODE    Avanza al siguiente modo.
        EV_ENCODER -> STATE_UPDATE_VALUE Aplica los pasos al duty del modo y
                                         actualiza los CCR de TIM3.
        EV_CAPTURE -> STATE_CAPTURE      Calcula la frecuencia medida.
        EV_BLINKY  -> STATE_BLINKY       Conmuta el LED de estado (PH1).
    Cada estado hace una sola tarea y vuelve a STATE_IDLE. STATE_ERROR
    recupera cualquier estado inválido hacia STATE_IDLE.
 
 */ 

#include <stdint.h>
#include "stm32f4xx.h"

//FSM

typedef enum {
    STATE_IDLE,
    STATE_NEXT_MODE,
    STATE_UPDATE_VALUE,
    STATE_CAPTURE,
    STATE_BLINKY,
    STATE_ERROR,
    NUM_STATES
} State_t;

//MODOS

typedef enum {
    MODE_RED,
    MODE_GREEN,
    MODE_BLUE,
    MODE_ALL,
    OTHERS,
    NUM_MODES
} Mode_t;

//EVENTOS

typedef enum {
    EV_NONE,
    EV_ENCODER,
    EV_BUTTON,
    EV_CAPTURE,
    EV_BLINKY
} Event_t;

//Variables

#define PWM_ARR 1599 //16MHz / 1600 = 10kHz
#define DUTY_MAX (PWM_ARR + 1) //CCR = 1600 -> 100%
#define PASO_DUTY 16 //1% por paso del encoder

State_t current_state = STATE_IDLE;
Mode_t  mode = MODE_RED;

volatile uint8_t  sw_button = 0; //Variable para el SW del encoder
volatile uint8_t  blinky_flag = 0; //Variable para el blinky
volatile uint8_t  capture_flag = 0; //Avisa a la FSM que hay un nuevo periodo
volatile uint32_t periodo_ticks = 0; //Indica la diferencia entre los últimos dos flancos (flancos de subida del PB10)

uint32_t captura_previa = 0;
uint32_t frecuencia_hz = 0; //Guarda la información de la captura de señales
int32_t  duty_r = 0, duty_g = 0, duty_b = 0, duty_all = 0, duty_dac = 0; //Duty de cada señal del PWM

//funciones

Event_t get_next_event(void); //Lee y limpia las banderas de las ISR, lee el encoder y convierte eso en un evento
int32_t encoder_takesteps(void); //Devuelve los pasos acumulados y los descuenta del TIM5 (timer del encoder)
void    aplicar_pasos(int32_t steps); //Modifica la variable del modo activo (red, green, blue, etc.)
void    actualizar_pwm(void); //Recalcula los CCR del TIM3 (timer del pwm)
void    led_toggle(void); //Cambia el estado del blinky (PH1)

//Inicialización del hardware
void init_gpio(void);
void init_tim11(void); //BLINKY
void init_EXTI(void);/**
 ******************************************************************************
 main.c
 Control de un LED RGB y un DAC con un encoder rotatorio (STM32F411RE)
 Carlos Ronaldo Martínez Beltrán

 
  ========================= HERRAMIENTAS DE HARDWARE =========================
 
  - Tarjeta Nucleo con STM32F411RE, reloj HSI de 16 MHz (sin PLL): todos los
    timers reciben 16 MHz.
  - Encoder rotatorio con pulsador: CLK -> PA0, DT -> PA1, SW1 -> PC0.
  - LED RGB: verde -> PA6, azul -> PA7, rojo -> PB1, cada uno con una
    resistencia de 10 kOhm.
  - DAC simple: PB0 (PWM) -> filtro pasa-bajas doble (fc de 723 Hz aproximadamente) -> op-amp
    seguidor de voltaje (buffer). La salida del buffer es la salida del DAC.
  - LED de estado (blinky) en PH1.
  - Entrada de captura de frecuencia: PB10.
  - Protoboard, resistencias y cables.
 
  ======================= TIMERS UTILIZADOS (A a E) ===========================
 
    Timer_A  TIM11  Blinky: interrupción cada 1 s que conmuta PH1.
    Timer_B  TIM3   PWM de 4 canales a 10 kHz (PSC = 0, ARR = 1599, 1600
                    niveles): CH1 -> PA6 (verde), CH2 -> PA7 (azul),
                    CH3 -> PB0 (DAC), CH4 -> PB1 (rojo).
    Timer_C  TIM2   Captura de frecuencia (32 bits) en PB10 (canal 3).
    Timer_D  TIM5   Encoder (32 bits) en PA0 y PA1, modo encoder 3.
    Timer_E  TIM4   Antirrebote de SW1: un pulso de 50 ms.
 
  ============================ FUNCIONAMIENTO =================================
 
  1) Modos: SW1 cambia de modo de forma cíclica:

    COLOR_ROJO -> COLOR_VERDE -> COLOR_AZUL -> COLOR_ALL -> OTHERS -> ...

    COLOR_ROJO / VERDE / AZUL: el encoder modifica solo el duty de ese color;
    los demás permanecen sin cambio.

    COLOR_ALL: el encoder modifica el duty de los tres colores a la vez.

    OTHERS:    el encoder modifica el duty del cuarto canal (PB0), que genera
               el voltaje del DAC.
 
  2) Encoder (TIM5). El timer cuenta los flancos de CLK y DT. Cada paso
     mecánico equivale a 4 cuentas, y el sentido de giro determina el signo:
     CW suma y CCW resta. Cada paso cambia el duty del modo activo en 16
     unidades (1 % de 1600), con saturación entre 0 y 1600. Los filtros de
     entrada del timer reducen el rebote del encoder.
 
  3) PWM y DAC (TIM3). Los cuatro canales comparten la frecuencia (10 kHz) y
     cada uno tiene su propio CCR, que fija su duty. En el DAC, el filtro
     pasa-bajas convierte el PWM en un voltaje continuo proporcional al duty
     (Vout = 3.3 V * CCR3 / 1600, de 0 V a 3.3 V), y el buffer evita que la
     carga altere ese voltaje.
 
  4) Antirrebote de SW1. El primer flanco de bajada en PC0 genera la
     interrupción EXTI0, que se enmascara y arranca TIM4 (50 ms). Al vencer,
     si el pulsador sigue presionado se registra la pulsación, se limpia el
     EXTI y se reactiva. Así cada pulsación cuenta una sola vez.
 
  5) Captura de frecuencia (TIM2). En cada flanco de subida en PB10 se
     guarda el valor del contador (ticks de 62.5 ns). El periodo es la
     diferencia entre dos capturas consecutivas, y la frecuencia es
     f = 16 000 000 / periodo (Hz). Al ser de 32 bits, el contador casi nunca
     se desborda.
 
  6) Máquina de estados (FSM). Las interrupciones solo levantan banderas;
     get_next_event() las convierte en un único evento por pasada, con esta
     prioridad: botón > encoder > captura > blinky. El ciclo while(1) nunca
     se bloquea.
 
     STATE_IDLE es el único estado que lee eventos y redirige:
        EV_BUTTON  -> STATE_NEXT_MODE    Avanza al siguiente modo.
        EV_ENCODER -> STATE_UPDATE_VALUE Aplica los pasos al duty del modo y
                                         actualiza los CCR de TIM3.
        EV_CAPTURE -> STATE_CAPTURE      Calcula la frecuencia medida.
        EV_BLINKY  -> STATE_BLINKY       Conmuta el LED de estado (PH1).
    Cada estado hace una sola tarea y vuelve a STATE_IDLE. STATE_ERROR
    recupera cualquier estado inválido hacia STATE_IDLE.
 
 */ 

#include <stdint.h>
#include "stm32f4xx.h"

//FSM

typedef enum {
    STATE_IDLE,
    STATE_NEXT_MODE,
    STATE_UPDATE_VALUE,
    STATE_CAPTURE,
    STATE_BLINKY,
    STATE_ERROR,
    NUM_STATES
} State_t;

//MODOS

typedef enum {
    MODE_RED,
    MODE_BLUE,
    MODE_GREEN,
    MODE_ALL,
    OTHERS,
    NUM_MODES
} Mode_t;

//EVENTOS

typedef enum {
    EV_NONE,
    EV_ENCODER,
    EV_BUTTON,
    EV_CAPTURE,
    EV_BLINKY
} Event_t;

//Variables

#define PWM_ARR 1599 //16MHz / 1600 = 10kHz
#define DUTY_MAX (PWM_ARR + 1) //CCR = 1600 -> 100%
#define PASO_DUTY 16 //1% por paso del encoder

State_t current_state = STATE_IDLE;
Mode_t  mode = MODE_RED;

volatile uint8_t  sw_button = 0; //Variable para el SW del encoder
volatile uint8_t  blinky_flag = 0; //Variable para el blinky
volatile uint8_t  capture_flag = 0; //Avisa a la FSM que hay un nuevo periodo
volatile uint32_t periodo_ticks = 0; //Indica la diferencia entre los últimos dos flancos (flancos de subida del PB10)

uint32_t captura_previa = 0;
uint32_t frecuencia_hz = 0; //Guarda la información de la captura de señales
int32_t  duty_r = 0, duty_g = 0, duty_b = 0, duty_all = 0, duty_dac = 0; //Duty de cada señal del PWM

//funciones

Event_t get_next_event(void); //Lee y limpia las banderas de las ISR, lee el encoder y convierte eso en un evento
int32_t encoder_takesteps(void); //Devuelve los pasos acumulados y los descuenta del TIM5 (timer del encoder)
void    aplicar_pasos(int32_t steps); //Modifica la variable del modo activo (red, green, blue, etc.)
void    actualizar_pwm(void); //Recalcula los CCR del TIM3 (timer del pwm)
void    led_toggle(void); //Cambia el estado del blinky (PH1)

//Inicialización del hardware
void init_gpio(void);
void init_tim11(void); //BLINKY
void init_EXTI(void);
void init_tim3PWM(void);
void init_tim5_encoder(void);
void init_tim4_debounce(void);
void init_tim2_capture(void);

//Main

int main(void)
{
    Event_t current_event = EV_NONE;

    init_gpio();
    init_EXTI();
    init_tim3PWM();
    init_tim5_encoder();
    init_tim4_debounce();
    init_tim2_capture();
    init_tim11(); //EL blinky comienza cuando todo el hardware está listo
    
	while(1) {
        if(current_state >= NUM_STATES) {
            current_state = STATE_ERROR; //Portección en caso de estado inválido
        }

        switch (current_state) {
            case STATE_IDLE:
                current_event = get_next_event();

                if(current_event == EV_ENCODER) {
                    current_state = STATE_UPDATE_VALUE;
                }
                else if (current_event == EV_BUTTON) {
                    current_state = STATE_NEXT_MODE;
                }
                else if(current_event == EV_BLINKY) {
                    current_state = STATE_BLINKY;
                }
                else if(current_event == EV_CAPTURE) {
                    current_state = STATE_CAPTURE;
                }
                break;

            case STATE_NEXT_MODE:
                mode = (mode + 1) % NUM_MODES;
                TIM5->CNT = 0;
                current_state = STATE_IDLE;
                break;
    
            case STATE_UPDATE_VALUE:
                aplicar_pasos(encoder_takesteps());
                actualizar_pwm();
                current_state = STATE_IDLE;
                break;

            case STATE_CAPTURE:
                if(periodo_ticks > 0) {
                    frecuencia_hz = 16000000UL /periodo_ticks;
                }
                current_state = STATE_IDLE;
                break;

            case STATE_BLINKY:
                led_toggle();
                current_state = STATE_IDLE;
                break;

            case STATE_ERROR:
            default:
                current_state = STATE_IDLE;
                break;
        }   
        
    }
    return 0;
}

//Funciones

Event_t get_next_event(void) { //Prioridad: Botón sw > Encoder > blinky

    if(sw_button == 1) {
        sw_button = 0;
        return EV_BUTTON;
    }

    int32_t counts = (int32_t) TIM5->CNT; //Con signo, para saber cuando el sentido es CCW y cuando CW

    if(counts >= 4 || counts <= -4) { //4 cuentas = 1 paso mecánico (modo encoder 3) -> hay al menos un paso completo
        return EV_ENCODER;
    }

    if(capture_flag == 1) {
        capture_flag = 0;
        return EV_CAPTURE;
    }

    if(blinky_flag==1) {
        blinky_flag = 0;
        return EV_BLINKY;
    }
    
    return EV_NONE;
}

int32_t encoder_takesteps() {
    int32_t steps = (int32_t) TIM5->CNT / 4; //4 cuentas = 1 paso
    TIM5->CNT = 0; //Se reinicia el CNT
    return steps;
}

void led_toggle() {
    GPIOH->ODR ^= GPIO_ODR_OD1; //Se hace un XOR al ODR (iniverte el bit sin tocar los otros)
}

static int32_t saturar(int32_t v) {
    if(v < 0) {
        return 0;
    }
    if(v > DUTY_MAX) {
        return DUTY_MAX;
    }
    return v;
}

void aplicar_pasos(int32_t steps) { //Modifica la variable del modo activo

    int32_t delta = steps * PASO_DUTY;

    switch (mode) {
        case MODE_RED:
            duty_r = saturar(duty_r + delta);
            break;
        case MODE_GREEN:
            duty_g = saturar(duty_g + delta);
            break;
        case MODE_BLUE:
            duty_b = saturar(duty_b + delta);
            break;
        case MODE_ALL:
            duty_all = saturar(duty_all + delta);
            duty_r = duty_g = duty_b = duty_all; //Todos iguales
            break;
        case OTHERS:
            duty_dac = saturar(duty_dac + delta);
            break;
        default:
            break;
    }
}

void actualizar_pwm(void) {
    TIM3->CCR1 = duty_g; //PA6 (VERDE)
    TIM3->CCR2 = duty_b; //PA7 (AZUL)
    TIM3->CCR3 = duty_dac; //PB0 -> FILTRO -> BUFFER (DAC)
    TIM3->CCR4 = duty_r; //PB1 (ROJO)
}

//Funciones de inicialización del hardware

void init_gpio(void) {

    //Se usarán los puertos A, B y H
    RCC->AHB1ENR |= (RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIOHEN);

    //Configura el pin PH1 como salida
    GPIOH->MODER |= (0x1 << GPIO_MODER_MODER1_Pos); //Configura el pin PH1 como salida
    GPIOH->OTYPER &= ~GPIO_OTYPER_OT1; //Configura el pin PH1 como push-pull
    GPIOH->OSPEEDR |= (0x2 << GPIO_OSPEEDR_OSPEED1_Pos); //Configura el pin PH1 velocidad rápida
    GPIOH->PUPDR &= ~GPIO_PUPDR_PUPD1; //Configura el pin PH1 sin pull-up ni pull-down
    GPIOH->ODR &= ~GPIO_ODR_OD1; //Inicializa el pin PH1 en bajo

    //ENCODER (CLK -> A0 (TIM5->CH1), DT -> A1 (TIM5->CH2))
    GPIOA->MODER &= ~(GPIO_MODER_MODER0 | GPIO_MODER_MODE1); //Limpia
    GPIOA->MODER |= (0x2 << GPIO_MODER_MODER0_Pos | 0x2 << GPIO_MODER_MODER1_Pos); //Función alternativa
    GPIOA->AFR[0] &= ~(GPIO_AFRL_AFSEL0 | GPIO_AFRL_AFSEL1);
    GPIOA->AFR[0] |= (0x2 << GPIO_AFRL_AFSEL0_Pos | 0x2 << GPIO_AFRL_AFSEL1_Pos); //Función alternativa AF1 (TIM5)

    //SW del encoder, función EXTI
    GPIOC->MODER &= ~GPIO_MODER_MODER0; //Configura el pin C0 como entrada
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPD0; //Configura el pin C0 sin pull-up ni pull-down

    //PWM (PB0, PB1, PA7, PA6)
    GPIOB->MODER &= ~(GPIO_MODER_MODER0 | GPIO_MODER_MODER1); //Limpia
    GPIOB->MODER |= (0x2 << GPIO_MODER_MODER0_Pos | 0x2 << GPIO_MODER_MODER1_Pos); //Función alternativa
    GPIOB->AFR[0] &= ~(GPIO_AFRL_AFSEL0 | GPIO_AFRL_AFSEL1);
    GPIOB->AFR[0] |= (0x2 << GPIO_AFRL_AFSEL0_Pos | 0x2 << GPIO_AFRL_AFSEL1_Pos); //Función alternativa AF2 (TIM3)

    GPIOA->MODER &= ~(GPIO_MODER_MODER6 | GPIO_MODER_MODER7); //Limpia
    GPIOA->MODER |= (0x2 << GPIO_MODER_MODER6_Pos | 0x2 << GPIO_MODER_MODER7_Pos); //Función alternativa
    GPIOA->AFR[0] &= ~(GPIO_AFRL_AFSEL6 | GPIO_AFRL_AFSEL7);
    GPIOA->AFR[0] |= (0x2 << GPIO_AFRL_AFSEL6_Pos | 0x2 << GPIO_AFRL_AFSEL7_Pos); //Función alternativa AF2 (TIM3)

    //CAPTURA DE SEÑAL (PB10)
    GPIOB->MODER &= ~GPIO_MODER_MODE10;
    GPIOB->MODER |= (0x2 << GPIO_MODER_MODE10_Pos); //Función alternativa
    GPIOB->AFR[1] &= ~GPIO_AFRH_AFSEL10;
    GPIOB->AFR[1] |= (0x1 << GPIO_AFRH_AFSEL10_Pos); //AF01 (TIM2)
}

void init_tim11(void) { //BLINKY

    RCC->APB2ENR |= RCC_APB2ENR_TIM11EN; //Activa el reloj

    TIM11->CNT = 0;
    TIM11->PSC = 16000 - 1;
    TIM11->ARR = 100 - 1;
    TIM11->CR1 |= TIM_CR1_ARPE; //Activa la precarga del auto-reload
    TIM11->DIER |= TIM_DIER_UIE; //Activa la interrupción por actualización
    TIM11->SR &= ~TIM_SR_UIF; //Limpia la bandera de interrupción

    NVIC_EnableIRQ(TIM1_TRG_COM_TIM11_IRQn); //Activa la interrupción en el NVIC

    TIM11-> CR1 |= TIM_CR1_CEN; //Activa el contador
}

void TIM1_TRG_COM_TIM11_IRQHandler(void) { //HANDLER DEL BLINKY
    if(TIM11->SR & TIM_SR_UIF) {
        TIM11->SR &= ~TIM_SR_UIF; //Baja la bandera

        blinky_flag = 1; //Activa el evento del blinky
    }
}

void init_EXTI(void) { //Interrupción del botón SW del encoder

    //Para el SW del encoder
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN; //Activa el reloj del SYSCFG

    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI0; //Limpia la configuración del EXTI0
    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI0_PC; //Configura el EXTI0 para el pin C0
    EXTI->RTSR &= ~EXTI_RTSR_TR0; //Desactiva el flanco de subida
    EXTI->FTSR |= EXTI_FTSR_TR0; //Configura el EXTI0 para que se active con flanco de bajada
    EXTI->IMR |= EXTI_IMR_MR0; //Activa la interrupción del EXTI0
    NVIC_EnableIRQ(EXTI0_IRQn); //Activa la interrupción en el NVIC
}

void EXTI0_IRQHandler(void) { //Handler de la interrupción del sw del encoder
    if(EXTI->PR & EXTI_PR_PR0) {
        EXTI->PR |= EXTI_PR_PR0; //Baja la bandera
        EXTI->IMR &= ~EXTI_IMR_MR0; //Ignora el SW mientras se estabiliza
        TIM4->CR1 |= TIM_CR1_CEN; //arranca los 50 ms
    }
}

void init_tim3PWM(void) {

    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN; //Activa el reloj del TIM3

    TIM3->PSC = 0; //Prescaler
    TIM3->ARR = PWM_ARR; //Auto-reload
    TIM3->CCR1 = 0; //Duty cycle del canal 1
    TIM3->CR1 |= TIM_CR1_ARPE; //Activa la precarga del auto-reload

    //LED VERDE (PA6)
    TIM3->CCMR1 &= ~TIM_CCMR1_OC1M; //Limpia el modo del canal 1
    TIM3->CCMR1 |= (0x6 << TIM_CCMR1_OC1M_Pos); //Configura el canal 1 en modo PWM1
    TIM3->CCER |= TIM_CCER_CC1E; //Activa la salida del canal 1

    //LED AZUL (PA7)
    TIM3->CCMR1 |= (0x6 << TIM_CCMR1_OC2M_Pos); //Configura el canal 2 en modo PWM1
    TIM3->CCER |= TIM_CCER_CC2E; //Activa la salida

    //LED ROJO (PB1)
    TIM3->CCMR2 |= (0x6 << TIM_CCMR2_OC3M_Pos); //Configura el canal 3 en modo PWM1
    TIM3->CCER |= TIM_CCER_CC3E; //Activa la salida

    //Señal que pasa por filtro pasa-bajas (PB0)
    TIM3->CCMR2 |= (0x6 << TIM_CCMR2_OC4M_Pos); //Configura el canal 4 en modo PWM1
    TIM3->CCER |= TIM_CCER_CC4E; //Activa la salida

    TIM3->EGR |= TIM_EGR_UG; //Genera un evento de actualización para cargar los registros

    //Activa el contador
    TIM3->CR1 |= TIM_CR1_CEN;
}

void init_tim5_encoder(void) {
    
    RCC->APB1ENR |= RCC_APB1ENR_TIM5EN; //Activa el reloj del TIM5

    TIM5->ARR = 0xFFFFFFFF; //Auto-reload
    TIM5->CCMR1 |= (0x1 << TIM_CCMR1_CC1S_Pos | 0x1 << TIM_CCMR1_CC2S_Pos); //Configura los canales 1 y 2 como entradas
    TIM5->CCMR1 |= (TIM_CCMR1_IC1F | TIM_CCMR1_IC2F); //Configura los filtros de entrada
    TIM5->SMCR |= (0x3 << TIM_SMCR_SMS_Pos); //Configura el modo de encoder en modo esclavo
    TIM5->CR1 |= TIM_CR1_CEN; //Activa el contador
}

void init_tim4_debounce(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;

    TIM4->PSC = 16000 - 1; //1kHz
    TIM4->ARR = 50 - 1; //50 ms
    TIM4->CR1 |= TIM_CR1_OPM; //Modo de un solo pulso: se detiene solo al vencer
    TIM4->EGR |= TIM_EGR_UG; //Carga PSC y ARR
    TIM4->SR &= ~TIM_SR_UIF; //Baja la bandera que levanta UG
    TIM4->DIER |= TIM_DIER_UIE;

    NVIC_EnableIRQ(TIM4_IRQn); //Se matricula la interrupción en el NVIC, pero no se inica el contador aquí
}

void TIM4_IRQHandler(void) {
    if(TIM4->SR & TIM_SR_UIF) { //Revisa si se levantó la bandera
        TIM4->SR &= ~TIM_SR_UIF; //Baja la bandera
        if(!(GPIOC->IDR & GPIO_IDR_ID0)) { //Revisa si sigue presionado el botón
            sw_button = 1;
        }
        EXTI->PR = EXTI_PR_PR0; //Descarta flancos de rebote
        EXTI->IMR |= EXTI_IMR_MR0; //vuelve a "escuchar"
    }
}

void init_tim2_capture(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    TIM2->PSC = 0;                                  // tick de 62.5 ns (16 MHz)
    TIM2->ARR = 0xFFFFFFFF;
    TIM2->CCMR2 &= ~TIM_CCMR2_CC3S;
    TIM2->CCMR2 |= (0x1 << TIM_CCMR2_CC3S_Pos);     // CC3 = entrada en TI3 (PB10)
    TIM2->CCER &= ~(TIM_CCER_CC3P | TIM_CCER_CC3NP); // flanco de subida
    TIM2->CCER |= TIM_CCER_CC3E;                    // habilita la captura
    TIM2->EGR |= TIM_EGR_UG;
    TIM2->SR &= ~(TIM_SR_UIF | TIM_SR_CC3IF);
    TIM2->DIER |= TIM_DIER_CC3IE;
    NVIC_EnableIRQ(TIM2_IRQn);
    TIM2->CR1 |= TIM_CR1_CEN;
}

void TIM2_IRQHandler(void) {
    if (TIM2->SR & TIM_SR_CC3IF) {                  // se baja al leer CCR3
        uint32_t actual = TIM2->CCR3;
        periodo_ticks = actual - captura_previa;    // la resta soporta el desborde
        captura_previa = actual;
        capture_flag = 1;
    }
}
void init_tim3PWM(void);
void init_tim5_encoder(void);
void init_tim4_debounce(void);
void init_tim2_capture(void);

//Main

int main(void)
{
    Event_t current_event = EV_NONE;

    init_gpio();
    init_EXTI();
    init_tim3PWM();
    init_tim5_encoder();
    init_tim4_debounce();
    init_tim2_capture();
    init_tim11(); //EL blinky comienza cuando todo el hardware está listo
    
	while(1) {
        if(current_state >= NUM_STATES) {
            current_state = STATE_ERROR; //Portección en caso de estado inválido
        }

        switch (current_state) {
            case STATE_IDLE:
                current_event = get_next_event();

                if(current_event == EV_ENCODER) {
                    current_state = STATE_UPDATE_VALUE;
                }
                else if (current_event == EV_BUTTON) {
                    current_state = STATE_NEXT_MODE;
                }
                else if(current_event == EV_BLINKY) {
                    current_state = STATE_BLINKY;
                }
                else if(current_event == EV_CAPTURE) {
                    current_state = STATE_CAPTURE;
                }
                break;

            case STATE_NEXT_MODE:
                mode = (mode + 1) % NUM_MODES;
                TIM5->CNT = 0;
                current_state = STATE_IDLE;
                break;
    
            case STATE_UPDATE_VALUE:
                aplicar_pasos(encoder_takesteps());
                actualizar_pwm();
                current_state = STATE_IDLE;
                break;

            case STATE_CAPTURE:
                if(periodo_ticks > 0) {
                    frecuencia_hz = 16000000UL /periodo_ticks;
                }
                current_state = STATE_IDLE;
                break;

            case STATE_BLINKY:
                led_toggle();
                current_state = STATE_IDLE;
                break;

            case STATE_ERROR:
            default:
                current_state = STATE_IDLE;
                break;
        }   
        
    }
    return 0;
}

//Funciones

Event_t get_next_event(void) { //Prioridad: Botón sw > Encoder > blinky

    if(sw_button == 1) {
        sw_button = 0;
        return EV_BUTTON;
    }

    int32_t counts = (int32_t) TIM5->CNT; //Con signo, para saber cuando el sentido es CCW y cuando CW

    if(counts >= 4 || counts <= -4) { //4 cuentas = 1 paso mecánico (modo encoder 3) -> hay al menos un paso completo
        return EV_ENCODER;
    }

    if(capture_flag == 1) {
        capture_flag = 0;
        return EV_CAPTURE;
    }

    if(blinky_flag==1) {
        blinky_flag = 0;
        return EV_BLINKY;
    }
    
    return EV_NONE;
}

int32_t encoder_takesteps() {
    int32_t steps = (int32_t) TIM5->CNT / 4; //4 cuentas = 1 paso
    TIM5->CNT = 0; //Se reinicia el CNT
    return steps;
}

void led_toggle() {
    GPIOH->ODR ^= GPIO_ODR_OD1; //Se hace un XOR al ODR (iniverte el bit sin tocar los otros)
}

static int32_t saturar(int32_t v) {
    if(v < 0) {
        return 0;
    }
    if(v > DUTY_MAX) {
        return DUTY_MAX;
    }
    return v;
}

void aplicar_pasos(int32_t steps) { //Modifica la variable del modo activo

    int32_t delta = steps * PASO_DUTY;

    switch (mode) {
        case MODE_RED:
            duty_r = saturar(duty_r + delta);
            break;
        case MODE_GREEN:
            duty_g = saturar(duty_g + delta);
            break;
        case MODE_BLUE:
            duty_b = saturar(duty_b + delta);
            break;
        case MODE_ALL:
            duty_all = saturar(duty_all + delta);
            duty_r = duty_g = duty_b = duty_all; //Todos iguales
            break;
        case OTHERS:
            duty_dac = saturar(duty_dac + delta);
            break;
        default:
            break;
    }
}

void actualizar_pwm(void) {
    TIM3->CCR1 = duty_g; //PA6 (VERDE)
    TIM3->CCR2 = duty_b; //PA7 (AZUL)
    TIM3->CCR3 = duty_dac; //PB0 -> FILTRO -> BUFFER (DAC)
    TIM3->CCR4 = duty_r; //PB1 (ROJO)
}

//Funciones de inicialización del hardware

void init_gpio(void) {

    //Se usarán los puertos A, B y H
    RCC->AHB1ENR |= (RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIOHEN);

    //Configura el pin PH1 como salida
    GPIOH->MODER |= (0x1 << GPIO_MODER_MODER1_Pos); //Configura el pin PH1 como salida
    GPIOH->OTYPER &= ~GPIO_OTYPER_OT1; //Configura el pin PH1 como push-pull
    GPIOH->OSPEEDR |= (0x2 << GPIO_OSPEEDR_OSPEED1_Pos); //Configura el pin PH1 velocidad rápida
    GPIOH->PUPDR &= ~GPIO_PUPDR_PUPD1; //Configura el pin PH1 sin pull-up ni pull-down
    GPIOH->ODR &= ~GPIO_ODR_OD1; //Inicializa el pin PH1 en bajo

    //ENCODER (CLK -> A0 (TIM5->CH1), DT -> A1 (TIM5->CH2))
    GPIOA->MODER &= ~(GPIO_MODER_MODER0 | GPIO_MODER_MODE1); //Limpia
    GPIOA->MODER |= (0x2 << GPIO_MODER_MODER0_Pos | 0x2 << GPIO_MODER_MODER1_Pos); //Función alternativa
    GPIOA->AFR[0] &= ~(GPIO_AFRL_AFSEL0 | GPIO_AFRL_AFSEL1);
    GPIOA->AFR[0] |= (0x2 << GPIO_AFRL_AFSEL0_Pos | 0x2 << GPIO_AFRL_AFSEL1_Pos); //Función alternativa AF1 (TIM5)

    //SW del encoder, función EXTI
    GPIOC->MODER &= ~GPIO_MODER_MODER0; //Configura el pin C0 como entrada
    GPIOC->PUPDR &= ~GPIO_PUPDR_PUPD0; //Configura el pin C0 sin pull-up ni pull-down

    //PWM (PB0, PB1, PA7, PA6)
    GPIOB->MODER &= ~(GPIO_MODER_MODER0 | GPIO_MODER_MODER1); //Limpia
    GPIOB->MODER |= (0x2 << GPIO_MODER_MODER0_Pos | 0x2 << GPIO_MODER_MODER1_Pos); //Función alternativa
    GPIOB->AFR[0] &= ~(GPIO_AFRL_AFSEL0 | GPIO_AFRL_AFSEL1);
    GPIOB->AFR[0] |= (0x2 << GPIO_AFRL_AFSEL0_Pos | 0x2 << GPIO_AFRL_AFSEL1_Pos); //Función alternativa AF2 (TIM3)

    GPIOA->MODER &= ~(GPIO_MODER_MODER6 | GPIO_MODER_MODER7); //Limpia
    GPIOA->MODER |= (0x2 << GPIO_MODER_MODER6_Pos | 0x2 << GPIO_MODER_MODER7_Pos); //Función alternativa
    GPIOA->AFR[0] &= ~(GPIO_AFRL_AFSEL6 | GPIO_AFRL_AFSEL7);
    GPIOA->AFR[0] |= (0x2 << GPIO_AFRL_AFSEL6_Pos | 0x2 << GPIO_AFRL_AFSEL7_Pos); //Función alternativa AF2 (TIM3)

    //CAPTURA DE SEÑAL (PB10)
    GPIOB->MODER &= ~GPIO_MODER_MODE10;
    GPIOB->MODER |= (0x2 << GPIO_MODER_MODE10_Pos); //Función alternativa
    GPIOB->AFR[1] &= ~GPIO_AFRH_AFSEL10;
    GPIOB->AFR[1] |= (0x1 << GPIO_AFRH_AFSEL10_Pos); //AF01 (TIM2)
}

void init_tim11(void) { //BLINKY

    RCC->APB2ENR |= RCC_APB2ENR_TIM11EN; //Activa el reloj

    TIM11->CNT = 0;
    TIM11->PSC = 16000 - 1;
    TIM11->ARR = 100 - 1;
    TIM11->CR1 |= TIM_CR1_ARPE; //Activa la precarga del auto-reload
    TIM11->DIER |= TIM_DIER_UIE; //Activa la interrupción por actualización
    TIM11->SR &= ~TIM_SR_UIF; //Limpia la bandera de interrupción

    NVIC_EnableIRQ(TIM1_TRG_COM_TIM11_IRQn); //Activa la interrupción en el NVIC

    TIM11-> CR1 |= TIM_CR1_CEN; //Activa el contador
}

void TIM1_TRG_COM_TIM11_IRQHandler(void) { //HANDLER DEL BLINKY
    if(TIM11->SR & TIM_SR_UIF) {
        TIM11->SR &= ~TIM_SR_UIF; //Baja la bandera

        blinky_flag = 1; //Activa el evento del blinky
    }
}

void init_EXTI(void) { //Interrupción del botón SW del encoder

    //Para el SW del encoder
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN; //Activa el reloj del SYSCFG

    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI0; //Limpia la configuración del EXTI0
    SYSCFG->EXTICR[0] |= SYSCFG_EXTICR1_EXTI0_PC; //Configura el EXTI0 para el pin C0
    EXTI->RTSR &= ~EXTI_RTSR_TR0; //Desactiva el flanco de subida
    EXTI->FTSR |= EXTI_FTSR_TR0; //Configura el EXTI0 para que se active con flanco de bajada
    EXTI->IMR |= EXTI_IMR_MR0; //Activa la interrupción del EXTI0
    NVIC_EnableIRQ(EXTI0_IRQn); //Activa la interrupción en el NVIC
}

void EXTI0_IRQHandler(void) { //Handler de la interrupción del sw del encoder
    if(EXTI->PR & EXTI_PR_PR0) {
        EXTI->PR |= EXTI_PR_PR0; //Baja la bandera
        EXTI->IMR &= ~EXTI_IMR_MR0; //Ignora el SW mientras se estabiliza
        TIM4->CR1 |= TIM_CR1_CEN; //arranca los 50 ms
    }
}

void init_tim3PWM(void) {

    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN; //Activa el reloj del TIM3

    TIM3->PSC = 0; //Prescaler
    TIM3->ARR = PWM_ARR; //Auto-reload
    TIM3->CCR1 = 0; //Duty cycle del canal 1
    TIM3->CR1 |= TIM_CR1_ARPE; //Activa la precarga del auto-reload

    //LED VERDE (PA6)
    TIM3->CCMR1 &= ~TIM_CCMR1_OC1M; //Limpia el modo del canal 1
    TIM3->CCMR1 |= (0x6 << TIM_CCMR1_OC1M_Pos); //Configura el canal 1 en modo PWM1
    TIM3->CCER |= TIM_CCER_CC1E; //Activa la salida del canal 1

    //LED AZUL (PA7)
    TIM3->CCMR1 |= (0x6 << TIM_CCMR1_OC2M_Pos); //Configura el canal 2 en modo PWM1
    TIM3->CCER |= TIM_CCER_CC2E; //Activa la salida

    //LED ROJO (PB1)
    TIM3->CCMR2 |= (0x6 << TIM_CCMR2_OC3M_Pos); //Configura el canal 4 en modo PWM1
    TIM3->CCER |= TIM_CCER_CC3E; //Activa la salida

    //Señal que pasa por filtro pasa-bajas (PB0)
    TIM3->CCMR2 |= (0x6 << TIM_CCMR2_OC4M_Pos); //Configura el canal 3 en modo PWM1
    TIM3->CCER |= TIM_CCER_CC4E; //Activa la salida

    TIM3->EGR |= TIM_EGR_UG; //Genera un evento de actualización para cargar los registros

    //Activa el contador
    TIM3->CR1 |= TIM_CR1_CEN;
}

void init_tim5_encoder(void) {
    
    RCC->APB1ENR |= RCC_APB1ENR_TIM5EN; //Activa el reloj del TIM5

    TIM5->ARR = 0xFFFFFFFF; //Auto-reload
    TIM5->CCMR1 |= (0x1 << TIM_CCMR1_CC1S_Pos | 0x1 << TIM_CCMR1_CC2S_Pos); //Configura los canales 1 y 2 como entradas
    TIM5->CCMR1 |= (TIM_CCMR1_IC1F | TIM_CCMR1_IC2F); //Configura los filtros de entrada
    TIM5->SMCR |= (0x3 << TIM_SMCR_SMS_Pos); //Configura el modo de encoder en modo esclavo
    TIM5->CR1 |= TIM_CR1_CEN; //Activa el contador
}

void init_tim4_debounce(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;

    TIM4->PSC = 16000 - 1; //1kHz
    TIM4->ARR = 50 - 1; //50 ms
    TIM4->CR1 |= TIM_CR1_OPM; //Modo de un solo pulso: se detiene solo al vencer
    TIM4->EGR |= TIM_EGR_UG; //Carga PSC y ARR
    TIM4->SR &= ~TIM_SR_UIF; //Baja la bandera que levanta UG
    TIM4->DIER |= TIM_DIER_UIE;

    NVIC_EnableIRQ(TIM4_IRQn); //Se matricula la interrupción en el NVIC, pero no se inica el contador aquí
}

void TIM4_IRQHandler(void) {
    if(TIM4->SR & TIM_SR_UIF) { //Revisa si se levantó la bandera
        TIM4->SR &= ~TIM_SR_UIF; //Baja la bandera
        if(!(GPIOC->IDR & GPIO_IDR_ID0)) { //Revisa si sigue presionado el botón
            sw_button = 1;
        }
        EXTI->PR = EXTI_PR_PR0; //Descarta flancos de rebote
        EXTI->IMR |= EXTI_IMR_MR0; //vuelve a "escuchar"
    }
}

void init_tim2_capture(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    TIM2->PSC = 0;                                  // tick de 62.5 ns (16 MHz)
    TIM2->ARR = 0xFFFFFFFF;
    TIM2->CCMR2 &= ~TIM_CCMR2_CC3S;
    TIM2->CCMR2 |= (0x1 << TIM_CCMR2_CC3S_Pos);     // CC3 = entrada en TI3 (PB10)
    TIM2->CCER &= ~(TIM_CCER_CC3P | TIM_CCER_CC3NP); // flanco de subida
    TIM2->CCER |= TIM_CCER_CC3E;                    // habilita la captura
    TIM2->EGR |= TIM_EGR_UG;
    TIM2->SR &= ~(TIM_SR_UIF | TIM_SR_CC3IF);
    TIM2->DIER |= TIM_DIER_CC3IE;
    NVIC_EnableIRQ(TIM2_IRQn);
    TIM2->CR1 |= TIM_CR1_CEN;
}

void TIM2_IRQHandler(void) {
    if (TIM2->SR & TIM_SR_CC3IF) {                  // se baja al leer CCR3
        uint32_t actual = TIM2->CCR3;
        periodo_ticks = actual - captura_previa;    // la resta soporta el desborde
        captura_previa = actual;
        capture_flag = 1;
    }
}