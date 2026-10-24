#include "stm32f411xe.h"
#include "stm32f4xx.h"
#include <stdint.h>

//Definición de vbles
volatile uint8_t contador_interrupciones = 0;
volatile uint8_t cambio = 0; //vble que indica el cambio de estado
uint8_t parpadeos = 0;

void init_GPIO(void);
void init_EXTI13(void);
void init_TIMER(void);
void EXTI15_10_IRQHandler(void);
void TIM2_IRQHandler(void)

typedef enum {
    Rojo,
    VerdeE,
    VerdeP,
    Amarillo
} EstadoSemaforo;


int main (void) {

    void init_GPIO(void);
    void init_EXTI(void);
    void init_TIMER(void);

    while (1) {
        if(cambio == 1) {
            //Se verifica si la bandera de conteo está activa, indicando que ha transcurrido el tiempo configurado (1 s)
            cambio = 0; //Reiniciamos la bandera de conteo del SYSTICK para esperar el siguiente intervalo de tiempo

            switch(estado_actual) {
                case Rojo: //Estado 1: LED rojo encendido
                    GPIOB->ODR |= GPIO_ODR_OD6; //Enciende el LED rojo
                    GPIOB->ODR &= ~GPIO_ODR_OD8; //Apaga el LED verde
                    GPIO->ODR &= ~GPIO_ODR_OD9; //Apaga el LED amarillo
                    estado_actual = VerdeE; //Le sumamos 1 al estado actual para pasar al siguiente estado
                    break;
                
                case VerdeE: // Estado 2: LED verde encendido
                    GPIOB->ODR |= GPIO_ODR_OD8; //Enciende el LED verde
                    GPIOB->ODR &= ~GPIO_ODR_OD6; //Apaga el LED rojo
                    GPIOB->ODR &= ~GPIO_ODR_OD9; //Apaga el LED amarillo
                    estado_actual = VerdeP;
                    break;

                case VerdeP: //EStado 3: verde parpadeante
                    GPIOB->ODR ^= GPIO_ODR_OD8; //Se cambia el estado del LED para que parpadee
                    parpadeos ++;

                    if(parpadeos == 5*2) {
                        parpadeos = 0; //Reiniciamos el contador de parpadeos a 0 para volver a contar los 5 seg de parpadeo
                        estado_actual = Amarillo;
                    }
                    break;
                
                case Amarillo:
                    GPIOB->ODR |= GPIO_ODR_OD9;
                    GPIOB->ODR &= ~GPIO_ODR_OD8;
                    GPIOB->ODR &= ~GPIO_ODR_OD6;

                    estado_actual = Rojo; //Reiniciamos para volver al primer estado
                    break;

                default: //Estado 5: todos los LEDs apagados
                    estado_actual = Rojo;
                    break;
            }
        }
    }
}


void init_GPIO(void) {
    //Habilitamos el reloj para GPIOA (para el blinky(LED LD2 EN EL MICRO))
    RCC->AHB1ENR &= ~(RCC_AHB1ENR_GPIOAEN_Msk); //Limpiamos el registro
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN_Msk; //Activamos el reloj

    //Habilitamos el reloj para GPIOB, para los LED's
    RCC->AHB1ENR &= ~RCC_AHB1ENR_GPIOBEN_Msk;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN_Msk;

    //Habilitamos el reloj para GPIOC para el pulsador (botón)
    RCC->AHB1ENR &= ~RCC_AHB1ENR_GPIOCEN_Msk;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN_Msk;

    //Blinky. Está en el puerto 5 del GPIOA, lo configuramos como salida (output), lo que implica:
    GPIOA->MODER &= ~GPIO_MODER_MODER5_Msk; //Limpiar
    GPIOA->MODER |= (0b01 << GPIO_MODER_MODER5_Pos); //Ponemos 01 en el puerto 5 = modo salida
    GPIOA->OTYPER &= ~GPIO_OTYPER_OT5_Msk; //Limipar, lo dejamos en 0 ya que queda en modo push-pull
    GPIOA->OSPEEDR &= ~GPIO_OSPEEDR_OSPEEDR5_Msk; //Limpiamos y dejamos así, en 0, ya que deja la velocidad en bajo
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPDR5_Msk; //Limpiamos y dejamos así (sin pull-up ni pull-down)
    GPIOA->ODR &= ~GPIO_ODR_ODR5_Msk; //Dejamos en 0, no se requiere

    //Ahora, configuramos los registros para los pines 6, 8 y 9 del puerto GPIOB (los LED's)
    GPIOB->MODER &= ~(GPIO_MODER_MODER6_Msk | GPIO_MODER_MODER8_Msk | GPIO_MODER_MODER9_Msk); //Limpiamos los 3 pines
    GPIOB->MODER |= (0b01 << GPIO_MODER_MODER6_Pos) | (0b01 << GPIO_MODER_MODER8_Pos) | (0b01 << GPIO_MODER_MODER9_Pos); //Modo salida
    GPIOB->OTYPER &= ~(GPIO_OTYPER_OT6_Msk | GPIO_OTYPER_OT8_Msk | GPIO_OTYPER_OT9_Msk); //Modo push-pull
    GPIOB->OSPEEDR &= ~(GPIO_OSPEEDR_OSPEEDR6_Msk | GPIO_OSPEEDR_OSPEEDR8_Msk | GPIO_OSPEEDR_OSPEEDR9_Msk); //Vel baja
    GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPDR6_Msk | GPIO_PUPDR_PUPDR8_Msk | GPIO_PUPDR_PUPDR9_Msk); //Sin pull-up pull-down
    GPIOB->ODR &= ~(GPIO_ODR_ODR6_Msk | GPIO_ODR_ODR8_Msk | GPIO_ODR_ODR9_Msk); //Sin ODR

    //Configuramos el puerto C de GPIO para el EXTI13 (botón azul de interrupción)
    //Al ser una interrupción, es una entrada, y no requiere push-pull
    GPIOC->MODER &= ~(GPIO_MODER_MODER13_Msk); //Limpiamos y dejamos así (00 = modo entrada)
    GPIOB->PUPDR &= ~GPIO_PUPDR_PUPDR13_Msk; //Limpia y deja en 00 (= sin pull-up pull-down)
    
}

void init_EXTI13 (void) {

    //EL EXTI está conectado al APB2, entonces activamos su reloj y el pin SYSCFG
    RCC->APB2ENR &= ~(RCC_APB2ENR_SYSCFGEN_Msk); //Limpiamos
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN_Msk; //Activamos SYSCFG

    //En SYSCFG buscamos el registro que contenga al pin 13 de EXTI, y lo activamos en el puerto C (PC = 0010)
    SYSCFG->EXTICR[3] &= ~SYSCFG_EXTICR4_EXTI13_Msk;
    SYSCFG->EXTICR[3] |= (0b0010 << SYSCFG_EXTICR4_EXTI13_Pos); //Configuramos para el puerto C

    EXTI->IMR &= ~EXTI_IMR_MR13_Msk; //Limpiar
    EXTI->IMR |= EXTI_IMR_MR13_Msk; //Ponemos un 1 en el pin = no enmascarado, lo que significa que puede recibir la solicitud de interrupción del botón y enviarla al NVIC
    EXTI->FTSR &= ~EXTI_FTSR_TR13_Msk;
    EXTI->FTSR |= EXTI_FTSR_TR13_Msk; //Activamos el flanco descendente, es decir, se genera un evento cuando el bit pasa de 1 a 0.
    EXTI->PR &= ~EXTI_PR_PR13_Msk; //Limpio el Pending Register, aquel que registra los eventos pendientes
    EXTI->PR |= EXTI_PR_PR13_Msk;

    //Registramos y matriculamos la interrupción en IRQ_EXTI13
    NVIC_EnableIRQ(EXTI15_10_IRQHandler); //Permite que el NVIC atienda las interrupciones asociadas a las líneas EXTI 10 a 15
}

void init_TIMER(void) {

    RCC->APB1ENR &= ~(RCC_APB1ENR_TIM2EN_Msk);
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN_Msk;

    TIM2->CR1 &= ~(TIM_CR1_DIR_Msk); //contador ascendente

    TIM2->CR1 |= TIM_CR1_ARPE_Msk; //El contador se reinicia automáticamente cuando llega al valor de ARR

    TIM2->CNT = 0; //EL contador inicia en 0

    TIM2->PSC = 16000 - 1; //Prescaler, 16000 - 1 son 16000 cuentas o Hz (empieza a contar desde 0), ese valor es el dividendo de 16 MHz, para obtener una frecuencia de 1 kHz o un tiempo de 1 ms

    TIM2->ARR = 1000 - 1; //Auto-reload register, para obtener un periodo de 1 s (1 kHz/1000 ms = 1 Hz), cuando el contador llegue a 1 s, se levanta la bandera de interrupción y se reincia el contador a 0
    //es decir, se crea una desbordamiento

    TIM2->DIER |= TIM_DIER_UIE_Msk; //Se habilita la interrupción por desbordamiento del temporizador TIM2

    TIM2->SR &= ~TIM_SR_UIF_Msk;
    TIM2->SR |= TIM_SR_UIF_Msk;

    NVIC_EnableIRQ(TIM2_IRQn); //Se habilita la interrupción del temporizador en el NVIC

    TIM2->CR1 |= TIM_CR1_CEN_Msk; //Iniciamos el temporizador
}

void EXTI15_10_IRQHandler(void) {

    //EN los Handler debe existir la mínima cantidad de código posible

    if(EXTI->PR & EXTI_PR_PR13) //SE VERIFICA QUE LA INTERRUPCIÓN FUE GENERADA POR EL EXTI13 (BOTÓN AZUL)
    {
        //Esto es lo que se hace en caso afirmativo: se limpia el registro (en este caso, con un 1)
        EXTI->PR |= EXTI_PR_PR13;

        cambio = 1;
    }
}

void TIM2_IRQHandler(void) {

    if(TIM2->SR & TIM_SR_UIF) //Verifica si la bandera está subida, i.e., si la interrupción fue generada por el desbordamiento del TIM2
    {
        TIM2->SR &= ~TIM_SR_UIF_Msk; //Baja la bandera

        GPIOA->ODR ^= GPIO_ODR_OD5; //Cambia el estado del pin PA5, ^= es un XOR, 0 XOR 0 es 0, 0 XOR 1 es 1, y 1 XOR 1 es 0
        //En este caso, el OD5 está en 0, y se aplicó una máscara con un 1 en su posición, por lo que queda en 1
        //Esto se actualiza en intervalo de tiempo, por lo que se verá como un parpadeo en el LED.
    }
}
