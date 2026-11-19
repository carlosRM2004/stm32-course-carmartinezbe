/**
Carlos Ronaldo Martínez Beltrán - Tarea 1: contador de interrupciones usando dos foto-interruptores y un display LED de 7 segmentos y 4 dígitos

HARDWARE UTILIZADO:

- Tarjeta núcleo f411RE (STM32F411RE) montada en la board táctica
- Botón de RESET, viene en la tarjea y va conectado al NRST del microcontrolador
- Display LED KEM-5641-BB: 4 dígitos de 7 segmentos, color azul
- 2 foto-interruptores compuestos de un diodo LED infrarrojo y un fototransistor, el que incrementa tiene flanco de subida (EXTI2), y el que decrementa (EXTI0), de bajada
- LED de estado (blinky) usando el pin 1 de GPIOH
- 4 transistores 2N3906 (PNP)
- 15 resistencias de 220 Ohms
- 2 resistencias de 20 kOhms

FUNCIONAMIENTO

- El programa cuenta con 5 interrupciones relacionadas con el funcionamiento del equipo, todas con igualdad de prioridad, las interrupciones son:

EXTI2 (PC2, fotointerruptor de incremento, flanco de subida)
EXTI0 (PA0, fotointerruptor de decremento, flanco de bajada)
TIM11 (conmuta el LED de estado)
SysTick (se dispara cada milisegundo, aumenta el contador global de milisegundos usado en el antirrebote y cada 2 ms activa la bandera de refresco del display)
TIM2 (se utiliza como refresco del display, se desborda cada 2 ms, por lo que en 8 ms ya pasó por los 4 dígitos)

El main solo atiende esas banderas, actualiza el valor, dibuja el display y las baja.

- Timers: TIM11 se encarga del LED de estado y SysTick del refresco del display y de la medición de tiempo, cada uno con su propia rutina de interrupción, de modo que las dos tareas no se afectan entre sí.

- Efecto POV: los cuatro dígitos comparten los mismos pines de segmentos, por lo que solo puede estar encendido un dígito a la vez; el programa enciende cada dígito durante 2 ms, uno tras otro, y un ciclo completo dura 8 ms, es decir, un refresco de 125 Hz, de modo que por la persistencia de la visión el ojo (POV) percibe los cuatro dígitos encendidos al mismo tiempo.

- Máquina de estados: el dígito activo se controla con un enum de cuatro estados (Digito_1 a Digito_4); cada vez que SysTick activa la bandera de refresco, el main ejecuta un switch según el estado actual, apaga todo, dibuja el número que corresponde a ese dígito (millares, centenas, decenas o unidades, obtenidos con división entera y módulo), enciende solo el transistor PNP de ese dígito (nivel bajo en su base) y pasa al siguiente estado, volviendo al primero después del cuarto;los segmentos se encienden con nivel bajo en su cátodo.

- Incremento y decremento: cuando el main detecta la bandera de incremento o de decremento, suma o resta una unidad al valor mostrado, que pasa de 9999 a 0 al incrementar y de 0 a 9999 al decrementar.

- Antirrebote: como el fotointerruptor puede generar varios flancos seguidos mientras el objeto que causa la interrupción permanece en la ranura, cada rutina de interrupción compara el contador de milisegundos con el instante del último evento aceptado y solo activa la bandera si han pasado al menos 200 ms, de modo que cada paso se cuenta una sola vez.

- Fantasmas: un fantasma es un segmento tenue que aparece encendido en un dígito donde no corresponde; ocurre al cambiar de un dígito al siguiente si el dígito anterior sigue activo mientras cambian los segmentos, o si el nuevo dígito se enciende antes de actualizar los segmentos, de modo que durante un instante el patrón de un dígito aparece en el otro, y como el ciclo es muy rápido el ojo lo percibe como una imagen débil.

Para evitarlo, en cada refresco el programa sigue siempre el mismo orden: primero apaga los transistores de todos los dígitos, luego apaga todos los segmentos, después escribe el patrón del número nuevo y por último enciende el transistor del dígito correspondiente.
 */


#include <stdint.h>
#include "stm32f411xe.h"
#include "stm32f4xx.h"

// Conexión el display:
// pin 1  -> G    -> PD2
// pin 2  -> E    -> PC10
// pin 3  -> Punto (no conectado)
// pin 4  -> C    -> PC11
// pin 5  -> D    -> PC12
// pin 6  -> DIG4 -> PB7 (unidades)
// pin 7  -> B    -> PB8
// pin 8  -> DIG3 -> PB9 (decenas)
// pin 9  -> DIG2 -> PC1 (centenas)
// pin 10 -> F    -> PC9
// pin 11 -> A    -> PC8
// pin 12 -> DIG1 -> PC6 (millares)

#define antirrrebote_ms 200 //Se define una variable que impida que el contador aumente sin cesar al recibir más flancos en poco tiempo

volatile uint32_t ms = 0;  //Sube 1 cada milisegundo (la actualiza SysTick)
volatile uint32_t t_inc = 0;  // instante del último incremento aceptado
volatile uint32_t t_dec = 0;  // instante del último decremento aceptado

#define PERIODO_REFRESCO_MS 2 //Establecido en 2 ms, nos da una tasa rápida de refresco en el SysTick

uint8_t cuenta_refresco = 0;

void init_gpio(void); //inicializa los GPIO necesarios
void init_tim11(void); //Blinky
void init_EXTI2 (void);
void timer_display(void);
void init_EXTI0(void);
void init_SysTick(void);
void apagar_display(void);
void apagar_digitos(void);
void numeros(uint8_t numero);
void init_tim2(void);
void init_tim3(void);

volatile uint8_t incremento = 0;
volatile uint8_t decremento = 0;
volatile uint8_t refresco_display = 0; //En 0 significa que no se la levantado la bandera, lo que indica que no se requiere refrescar el display

uint8_t digito_activo = 0;
uint16_t numero_display;
uint8_t numero;


typedef enum {
    Digito_1,
    Digito_2,
    Digito_3,
    Digito_4
} Estado_Digito;

Estado_Digito estado = Digito_1;

int main(void)
{
    init_gpio(); //Se llama a la función de configuración de los pines de GPIO
    init_tim11(); //Se llama a la función de configuración del timer 11 (blinky)
    init_SysTick();
    init_EXTI2(); 
    init_EXTI0();
    timer_display();

	while(1) {
        if(incremento != 0){
            if(numero_display == 9999){
                numero_display = 0;
                incremento = 0;
            }
            else {
                numero_display++;
                incremento = 0;
            }
            
        }
        if(decremento != 0){
            if(numero_display == 0){
                numero_display = 9999;
                decremento = 0;
            }
            else {
                numero_display--;
                decremento = 0;
            }
        }
        if (refresco_display !=0) {
            refresco_display = 0;
            apagar_digitos();
            apagar_display();

            switch (estado) {
                case Digito_1:
                    numeros(numero_display / 1000);
                    GPIOC->ODR &= ~GPIO_ODR_OD6; //Enciende el dígito 1
                    estado = Digito_2;
                    break;
                case Digito_2:
                    numeros((numero_display / 100) % 10);
                    GPIOC->ODR &= ~GPIO_ODR_OD1; //Digito 2
                    estado = Digito_3;
                    break;
                case Digito_3:
                    numeros((numero_display/10)%10);
                    GPIOB->ODR &= ~GPIO_ODR_OD9; //Digito 3
                    estado = Digito_4;
                    break;
                case Digito_4:
                    numeros(numero_display%10);
                    GPIOB->ODR &= ~GPIO_ODR_OD7; //Digito 4
                    estado = Digito_1;
                    break;
            }
        }
    }
}

void init_gpio() {

    //Se inician los relojes correspondientes a cada periférico GPIO
    RCC->AHB1ENR &= ~RCC_AHB1ENR_GPIOAEN_Msk; //Se limpia el pin del bus del reloj del GPIOA
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN_Msk; //Se activa el reloj del GPIOA

    RCC->AHB1ENR &= ~RCC_AHB1ENR_GPIOBEN_Msk; //Se limpia el pin del bus del reloj del GPIOB
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN_Msk; //Se activa el reloj del GPIOB

    RCC->AHB1ENR &= ~RCC_AHB1ENR_GPIOCEN_Msk; //Se limpia el pin del bus del reloj del GPIOC
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN_Msk; //Se activa el reloj del GPIOC

    RCC->AHB1ENR &= ~RCC_AHB1ENR_GPIODEN_Msk; //Se limpia el pin del bus del reloj del GPIOD
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN_Msk; //Se activa el reloj del GPIOD

    RCC->AHB1ENR &= ~RCC_AHB1ENR_GPIOHEN_Msk; //Se limpia el pin del bus del reloj del GPIOH (Para el LED parpadeante)
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOHEN_Msk; //Se activa el reloj del GPIOH

    //Configuración del pin 0 del GPIOA, conectado al fotointerruptor que resta

    GPIOA->MODER &= ~GPIO_MODER_MODE0_Msk; //Se limpia el pin de MODER del pin 0 de GPIOA y se configura como entrada
    GPIOA->PUPDR &= ~(GPIO_PUPDR_PUPD0_Msk); //Sin pull-up ni pull-down

    //GPIOA6 para señal PWM
    /*
    GPIOA->MODER |= (0b01 << GPIO_MODER_MODER6_Pos);
    GPIOA->OTYPER &= ~GPIO_OTYPER_OT6;
    GPIOA->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED6;
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPD6;
    GPIOA->ODR |= GPIO_ODR_OD6;
    */

    //Configuración del pin 7 del GPIOB, conectado a un ánodo común (pin 6, dígito 4)

    GPIOB->MODER &= ~GPIO_MODER_MODE7_Msk; //Se limpia el pin de MODER del pin 7 de GPIOB
    GPIOB->MODER |= (0x1 << GPIO_MODER_MODE7_Pos); //Se configura el pin 7 de GPIOB como salida
    GPIOB->OTYPER &= ~GPIO_OTYPER_OT7_Msk; //Se configura el tipo de salida como push-pull
    GPIOB->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED7_Msk; //Se configura una velocidad baja
    GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPD7_Msk); //Sin pull-up ni pull-down
    GPIOB->ODR |= GPIO_ODR_OD7_Msk; //Nivel de pin lógico alto

    //Configuración del pin 8 del GPIOB, conectado al segmento 7 (b)

    GPIOB->MODER &= ~GPIO_MODER_MODE8_Msk; //Se limpia el pin de MODER del pin 8 de GPIOB
    GPIOB->MODER |= (0x1 << GPIO_MODER_MODE8_Pos); //Se configura el pin 8 de GPIOB como salida
    GPIOB->OTYPER &= ~GPIO_OTYPER_OT8_Msk; //Se configura el tipo de salida como push-pull
    GPIOB->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED8_Msk; //Se configura una velocidad baja
    GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPD8_Msk); //Sin pull-up ni pull-down
    GPIOB->ODR &= ~GPIO_ODR_OD8_Msk; //Nivel de pin lógico bajo

    //Configuración del pin 9 del GPIOB, conectado al dígito 3 (pin 8, ánodo común)

    GPIOB->MODER &= ~GPIO_MODER_MODE9_Msk; //Se limpia el pin de MODER del pin 9 de GPIOB
    GPIOB->MODER |= (0x1 << GPIO_MODER_MODE9_Pos); //Se configura el pin 9 de GPIOB como salida
    GPIOB->OTYPER &= ~GPIO_OTYPER_OT9_Msk; //Se configura el tipo de salida como push-pull
    GPIOB->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED9_Msk; //Se configura una velocidad baja
    GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPD9_Msk); //Sin pull-up ni pull-down
    GPIOB->ODR |= GPIO_ODR_OD9_Msk; //Nivel de pin lógico alto

    //Configuración del pin 2 del GPIOC, conectado al fotointerruptor que suma

    GPIOC->MODER &= ~GPIO_MODER_MODE2_Msk; //Se limpia el pin de MODER del pin 2 de GPIOC y se configura como entrada
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD2_Msk); //Sin pull-up ni pull-down

    //Configuración del pin 1 del GPIOC, conectado al dígito 2 (pin 9, ánodo común)

    GPIOC->MODER &= ~GPIO_MODER_MODE1_Msk; //Se limpia el pin de MODER
    GPIOC->MODER |= (0x1 << GPIO_MODER_MODE1_Pos); //Se configura el pin 1 de GPIOC como salida
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT1_Msk; //Se configura el tipo de salida como push-pull
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED1_Msk; //Se configura una velocidad baja
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD1_Msk); //Sin pull-up ni pull-down
    GPIOC->ODR |= GPIO_ODR_OD1_Msk; //Nivel de pin lógico alto

    //Configuración del pin 6 del GPIOC, conectado al dígito 1 (pin 12, ánodo común)

    GPIOC->MODER &= ~GPIO_MODER_MODE6_Msk; //Se limpia el pin de MODER
    GPIOC->MODER |= (0x1 << GPIO_MODER_MODE6_Pos); //Se configura el pin 6 de GPIOC como salida
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT6_Msk; //Se configura el tipo de salida como push-pull
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED6_Msk; //Se configura una velocidad baja
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD6_Msk); //Sin pull-up ni pull-down
    GPIOC->ODR |= GPIO_ODR_OD6_Msk; //Nivel de pin lógico alto

    //Configuración del pin 8 del GPIOC, conectado al segmento 11 (a)

    GPIOC->MODER &= ~GPIO_MODER_MODE8_Msk; //Se limpia el pin de MODER
    GPIOC->MODER |= (0x1 << GPIO_MODER_MODE8_Pos); //Se configura el pin 8 de GPIOC como salida
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT8_Msk; //Se configura el tipo de salida como push-pull
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED8_Msk; //Se configura una velocidad baja
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD8_Msk); //Sin pull-up ni pull-down
    GPIOC->ODR &= ~GPIO_ODR_OD8_Msk; //Nivel de pin lógico bajo

    //Configuración del pin 9 del GPIOC, conectado al segmento 10 (f)

    GPIOC->MODER &= ~GPIO_MODER_MODE9_Msk; //Se limpia el pin de MODER
    GPIOC->MODER |= (0x1 << GPIO_MODER_MODE9_Pos); //Se configura el pin 9 de GPIOC como salida
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT9_Msk; //Se configura el tipo de salida como push-pull
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED9_Msk; //Se configura una velocidad baja
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD9_Msk); //Sin pull-up ni pull-down
    GPIOC->ODR &= ~GPIO_ODR_OD9_Msk; //Nivel de pin lógico bajo

    //Configuración del pin 10 del GPIOC, conectado al segmento 1 (e)

    GPIOC->MODER &= ~GPIO_MODER_MODE10_Msk; //Se limpia el pin de MODER
    GPIOC->MODER |= (0x1 << GPIO_MODER_MODE10_Pos); //Se configura el pin 10 de GPIOC como salida
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT10_Msk; //Se configura el tipo de salida como push-pull
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED10_Msk; //Se configura una velocidad baja
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD10_Msk); //Sin pull-up ni pull-down
    GPIOC->ODR &= ~GPIO_ODR_OD10_Msk; //Nivel de pin lógico bajo

    //Configuración del pin 11 del GPIOC, conectado al segmento 4 (c)

    GPIOC->MODER &= ~GPIO_MODER_MODE11_Msk; //Se limpia el pin de MODER
    GPIOC->MODER |= (0x1 << GPIO_MODER_MODE11_Pos); //Se configura el pin 11 de GPIOC como salida
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT11_Msk; //Se configura el tipo de salida como push-pull
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED11_Msk; //Se configura una velocidad baja
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD11_Msk); //Sin pull-up ni pull-down
    GPIOC->ODR &= ~GPIO_ODR_OD11_Msk; //Nivel de pin lógico bajo

    //Configuración del pin 12 del GPIOC, conectado al segmento 2 (d)

    GPIOC->MODER &= ~GPIO_MODER_MODE12_Msk; //Se limpia el pin de MODER
    GPIOC->MODER |= (0x1 << GPIO_MODER_MODE12_Pos); //Se configura el pin 12 de GPIOC como salida
    GPIOC->OTYPER &= ~GPIO_OTYPER_OT12_Msk; //Se configura el tipo de salida como push-pull
    GPIOC->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED12_Msk; //Se configura una velocidad baja
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD12_Msk); //Sin pull-up ni pull-down
    GPIOC->ODR &= ~GPIO_ODR_OD12_Msk; //Nivel de pin lógico bajo

    //Configuración del pin 2 del GPIOD, conectado al segmento 5 (g)

    GPIOD->MODER &= ~GPIO_MODER_MODE2_Msk; //Se limpia el pin de MODER
    GPIOD->MODER |= (0x1 << GPIO_MODER_MODE2_Pos); //Se configura el pin 2 de GPIOD como salida
    GPIOD->OTYPER &= ~GPIO_OTYPER_OT2_Msk; //Se configura el tipo de salida como push-pull
    GPIOD->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED2_Msk; //Se configura una velocidad baja
    GPIOD->PUPDR &= ~(GPIO_PUPDR_PUPD2_Msk); //Sin pull-up ni pull-down
    GPIOD->ODR &= ~GPIO_ODR_OD2_Msk; //Nivel de pin lógico bajo

    //Configuración del pin 1 del GPIOH, conectado al LED2 de la breadboard (led parpadeante)

    GPIOH->MODER &= ~GPIO_MODER_MODE1_Msk; //Se limpia el pin de MODER
    GPIOH->MODER |= (0x1 << GPIO_MODER_MODE1_Pos); //Se configura el pin 1 de GPIOH como salida
    GPIOH->OTYPER &= ~GPIO_OTYPER_OT1_Msk; //Se configura el tipo de salida como push-pull
    GPIOH->OSPEEDR &= ~GPIO_OSPEEDR_OSPEED1_Msk; //Se configura una velocidad baja
    GPIOH->PUPDR &= ~(GPIO_PUPDR_PUPD1_Msk); //Sin pull-up ni pull-down
    GPIOH->ODR &= ~GPIO_ODR_OD1_Msk; //Nivel de pin lógico bajo
}

void init_tim11() {

    RCC->APB2ENR &= ~RCC_APB2ENR_TIM11EN_Msk;
    RCC->APB2ENR |= RCC_APB2ENR_TIM11EN_Msk;

    TIM11->CNT = 0; //el contador inicia en 0
    TIM11->PSC = 16000 - 1; //Se configura una frecuencia de 1 KHz, es decir, hay un cambio cada 1 ms
    TIM11->ARR = 100 - 1; //Se divide el valor de frecuencia entre 100 para obtener un periodo de 100 ms, entonces, cuando
    //el contador llegue a 1s, se levanta la bandera de interrupción y se reinicia el contador (desbordamiento)

    TIM11->CR1 |= TIM_CR1_ARPE; //Habilita la precarga del ARR
    TIM11->DIER |= TIM_DIER_UIE; //Se habilita una interrupción en cada update
    TIM11->SR &= ~TIM_SR_UIF; //Baja la bandera

    NVIC_EnableIRQ(TIM1_TRG_COM_TIM11_IRQn);

    TIM11->CR1 |= TIM_CR1_CEN; //Se inicia el timer
}
/*
//TIMER 2 CN2 (PA1): CAPTURA DE SEÑAL (32 bits)
void init_tim2 (void) {

    RCC->APB1ENR &= ~RCC_APB1ENR_TIM2EN_Msk;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN_Msk;

    TIM2->CNT = 0;
    TIM2->PSC = 16000 - 1;
    TIM2->ARR = 10 - 1;

    TIM2->CR1 |= TIM_CR1_ARPE;
    TIM2->DIER |= TIM_DIER_UIE;
    TIM2->SR &= ~TIM_SR_UIF;

    NVIC_EnableIRQ(TIM2_IRQHandler);

    TIM2->CR1 |= TIM_CR1_CEN;

}

//TIMER 3 CN 1 (PA6): PWM (16 bits)

void init_tim3 (void) {
    RCC->APB1ENR &= ~RCC_APB1ENR_TIM3EN_Msk;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN_Msk;

    TIM3->CNT = 0;
    TIM3->PSC = 0;
    TIM3->ARR = 533 - 1; // 16MHz/533 = 30 kHz

    TIM3->CR1 |= TIM_CR1_ARPE;
    TIM3->DIER &= ~TIM_DIER_UIE; //Contador ascendente
    TIM3->SR &= ~TIM_SR_UIF;

    TIM3->CCR1 = 266;
    TIM3->CCMR1 &= ~TIM_CCMR1_OC1CE;
    TIM3->CCMR1 |= TIM_CCMR1_OC1CE;
    TIM3->CCMR1 |= TIM_CCMR1_OC1PE;
    TIM3->CCMR1 &= ~TIM_CCMR1_OC1M;
    TIM3->CCMR1 |= (0b110 << TIM_CCRM1_OC1M_Pos);
    TIM3->CCER |= TIM_CCER_CC1E_Msk;

    NVIC_EnableIRQ(TIM3_IRQHandler);

    TIM3->CR1 |= TIM_CR1_CEN;
}
*/

void TIM1_TRG_COM_TIM11_IRQHandler(void) { //Blinky

    if(TIM11->SR & TIM_SR_UIF) {
        TIM11->SR &= ~TIM_SR_UIF; //Se baja la bandera

        GPIOH->ODR ^= GPIO_ODR_OD1; //Se conmuta el ODR del pin 1 de GPIOH
    }
}

//Configuración del EXTI del interruptor que incrementa

void init_EXTI2(void) {
    RCC->APB2ENR &= ~RCC_APB2ENR_SYSCFGEN_Msk; //Limpio el pin
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN_Msk; //Habilito el SYSCFG

    //En SYSCFG, busco el registro que contenga el pin 2 del EXTI del puerto C
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI2_Msk;
    SYSCFG->EXTICR[0] |= (0b0010 << SYSCFG_EXTICR1_EXTI2_Pos); //Habilitamos el puerto C del EXTI
    
    EXTI->IMR &= ~EXTI_IMR_MR2_Msk; //Limpia el pin 2 del Interrupt Mask Register
    EXTI->IMR |= EXTI_IMR_MR2_Msk; //Se configura en modo no enmascarado para poder recibir la solicitud de interrupción y enviarla al NVIC
    EXTI->FTSR &= ~EXTI_FTSR_TR2_Msk; //Limpia el pin 2 del registro de selección del flanco descendente
    EXTI->RTSR |= EXTI_RTSR_TR2; //Se habilita el flanco de subida
    EXTI->SWIER &= ~EXTI_SWIER_SWIER2_Msk; //Se desactiva el registro de interrupción de eventos por software
    EXTI->PR &= ~EXTI_PR_PR2_Msk; //Limpiar 
    EXTI->PR = EXTI_PR_PR2_Msk; //Habilita el registro de eventos pendientes

    NVIC_EnableIRQ(EXTI2_IRQn); //Se matricula la interrupción del EXTI2
}

void EXTI2_IRQHandler(void) {
    if(EXTI->PR & EXTI_PR_PR2) {
        //Se verifica que la interrupción fue generada en el EXTI2 (Fotointerruptor de incremento)
        EXTI->PR |= EXTI_PR_PR2; //Se limpia el bit colocando un 1
        if((ms - t_inc) >= antirrrebote_ms) { //pregunta si pasó suficiente tiempo entre flancos
            incremento = 1;
            t_inc = ms;
        }
    }
}

void timer_display(void) {

    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN_Msk; //Habilitamos el timer 2

    TIM2->CR1 &= ~TIM_CR1_DIR_Msk; //Limpio el pin de DIR y lo configuro como contador ascendente

    TIM2->CR1 |= TIM_CR1_ARPE; //El nuevo valor de ARR solo cambia después de que termine un periodo

    TIM2->CNT = 0; //inicia contador en 0

    TIM2->PSC = 16000 - 1; //Frecuencia de 1KHz, tiempo de 1 ms
    TIM2->ARR = 2 - 1; //Periodo de 2 ms para levantar la bandera y reiniciar el contador
    TIM2->CR1 |= (0b00 << TIM_CR1_CKD_Pos); //Sin división de reloj, es decir, el tiempo de conteo es igual al tiempo del reloj
    TIM2->DIER |= TIM_DIER_UIE; //Se habilita la interrupción por desbordamiento

    TIM2->SR &= ~TIM_SR_UIF_Msk; //Limpia el registro
    TIM2->SR |= TIM_SR_UIF_Msk; //indica que se ha generado una interrupción y debe atenderse

    NVIC_EnableIRQ(TIM2_IRQn); //Se matricula y registra la interrupción en el NVIC

    TIM2->CR1 |= TIM_CR1_CEN_Msk; //Inicializa el temporizador
}

void TIM2_IRQHandler(void) {
    if(TIM2->SR & TIM_SR_UIF) { //Verifica si la bandera está activa
        TIM2->SR &= ~TIM_SR_UIF_Msk; //Baja la bandera

        refresco_display = 1; //Se indica que el display debe refrescarse
    }
}

void init_SysTick(void) {
    SysTick->LOAD = 16000 - 1; //tiempo de LOAD = 1 ms (16 MHz / 16000)
    SysTick-> VAL = 0; //Se pone en 0 para que arranque desde LOAD
    SysTick-> CTRL = SysTick_CTRL_CLKSOURCE_Msk |   // reloj del procesador
                    SysTick_CTRL_TICKINT_Msk   |   // activa la interrupción
                    SysTick_CTRL_ENABLE_Msk;       // inicia el conteo
}

void SysTick_Handler(void) {
    ms++;
    cuenta_refresco++;
    if (cuenta_refresco >= PERIODO_REFRESCO_MS) {
        cuenta_refresco = 0;
        refresco_display = 1;
    }
}

//Configuración del EXTI del interruptor que decrementa
void init_EXTI0(void) {

    RCC->APB2ENR &= ~RCC_APB2ENR_SYSCFGEN_Msk; //Limpio el pin
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN_Msk; //Habilito el SYSCFG

    //En SYSCFG, busco el registro que contenga el pin 0 del EXTI del puerto A
    SYSCFG->EXTICR[0] &= ~SYSCFG_EXTICR1_EXTI0_Msk;
    SYSCFG->EXTICR[0] |= (0b0000 << SYSCFG_EXTICR1_EXTI0_Pos); //Habilitamos el puerto A del EXTI0
    
    EXTI->IMR &= ~EXTI_IMR_MR0_Msk; //Limipia el bit 0 del Interrupt Mask Register
    EXTI->IMR |= EXTI_IMR_MR0_Msk; //Se configura en modo no enmascarado para poder recibir la solicitud de interrupción y enviarla al NVIC
    EXTI->FTSR &= ~EXTI_FTSR_TR0_Msk; //Limpia el pin 0 del registro de selección del flanco descendente
    EXTI->FTSR |= EXTI_FTSR_TR0_Msk; //Activamos el flanco descendente del bit 0
    EXTI->SWIER &= ~EXTI_SWIER_SWIER0_Msk; //Se desactiva el registro de interrupción de eventos por software
    EXTI->PR &= ~EXTI_PR_PR0_Msk; //Limpiar 
    EXTI->PR = EXTI_PR_PR0_Msk; //Habilita el registro de eventos pendientes

    NVIC_EnableIRQ(EXTI0_IRQn); //Se matricula la interrupción del EXTI0
}

void EXTI0_IRQHandler(void) {
    if(EXTI->PR & EXTI_PR_PR0) {
        //Se verifica que la interrupción fue generada en el EXTI0 (Fotointerruptor de decremento)
        EXTI->PR |= EXTI_PR_PR0; //Se limpia el bit colocando un 1
        if((ms - t_dec) >= antirrrebote_ms) { //pregunta si pasó suficiente tiempo entre flancos
            decremento = 1;
            t_dec = ms;
        }
    }
}

void apagar_display(void) {
    GPIOC->ODR |= (GPIO_ODR_OD8 | GPIO_ODR_OD9 | GPIO_ODR_OD10 | GPIO_ODR_OD11 | GPIO_ODR_OD12);
    GPIOB->ODR |= GPIO_ODR_OD8;
    GPIOD->ODR |= GPIO_ODR_OD2;
}

void apagar_digitos(void) {
    GPIOB->ODR |= (GPIO_ODR_OD7 | GPIO_ODR_OD9);
    GPIOC->ODR |= (GPIO_ODR_OD1 | GPIO_ODR_OD6);
}

void numeros(uint8_t numero) {
    switch (numero) {
        case 0:
            GPIOC->ODR &= ~(GPIO_ODR_OD8 | GPIO_ODR_OD9 | GPIO_ODR_OD10 | GPIO_ODR_OD11 | GPIO_ODR_OD12);
            GPIOB->ODR &= ~GPIO_ODR_OD8;
            break;
        case 1:
            GPIOB->ODR &= ~GPIO_ODR_OD8;
            GPIOC->ODR &= ~GPIO_ODR_OD11;
            break;
        case 2:
            GPIOC->ODR &= ~(GPIO_ODR_OD8 | GPIO_ODR_OD10 | GPIO_ODR_OD12);
            GPIOB->ODR &= ~GPIO_ODR_OD8;
            GPIOD->ODR &= ~GPIO_ODR_OD2;
            break;
        case 3:
            GPIOC->ODR &= ~(GPIO_ODR_OD8 | GPIO_ODR_OD11 | GPIO_ODR_OD12);
            GPIOB->ODR &= ~GPIO_ODR_OD8;
            GPIOD->ODR &= ~GPIO_ODR_OD2;
            break;
        case 4:
            GPIOC->ODR &= ~(GPIO_ODR_OD9 | GPIO_ODR_OD11);
            GPIOB->ODR &= ~GPIO_ODR_OD8;
            GPIOD->ODR &= ~GPIO_ODR_OD2;
            break;
        case 5:
            GPIOC->ODR &= ~(GPIO_ODR_OD8 | GPIO_ODR_OD9 | GPIO_ODR_OD11 | GPIO_ODR_OD12);
            GPIOD->ODR &= ~GPIO_ODR_OD2;
            break;
        case 6:
            GPIOC->ODR &= ~(GPIO_ODR_OD8 | GPIO_ODR_OD9 | GPIO_ODR_OD10 | GPIO_ODR_OD11 | GPIO_ODR_OD12);
            GPIOD->ODR &= ~GPIO_ODR_OD2;
            break;
        case 7:
            GPIOC->ODR &= ~(GPIO_ODR_OD8 | GPIO_ODR_OD11);
            GPIOB->ODR &= ~GPIO_ODR_OD8;
            break;
        case 8:
            GPIOC->ODR &= ~(GPIO_ODR_OD8 | GPIO_ODR_OD9 | GPIO_ODR_OD10 | GPIO_ODR_OD11 | GPIO_ODR_OD12);
            GPIOB->ODR &= ~GPIO_ODR_OD8;
            GPIOD->ODR &= ~GPIO_ODR_OD2;
            break;
        case 9:
            GPIOC->ODR &= ~(GPIO_ODR_OD8 | GPIO_ODR_OD9 | GPIO_ODR_OD11 | GPIO_ODR_OD12);
            GPIOB->ODR &= ~GPIO_ODR_OD8;
            GPIOD->ODR &= ~GPIO_ODR_OD2;
            break;
    }
}
