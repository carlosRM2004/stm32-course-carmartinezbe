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
    EXTI->IMR |= EXTI_IMR_MR13_Msk; //Ponemos un 1 en el pin (...)
    EXTI->FTSR &= ~EXTI_FTSR_TR13_Msk;
    EXTI->FTSR |= EXTI_FTSR_TR13_Msk;
    EXTI->PR &= ~EXTI_PR_PR13_Msk;
    EXTI->PR |= EXTI_PR_PR13_Msk;

    //Registramos y matriculamos la interrupción en IRQ_EXTI13
    NVIC_EnableIRQ(EXTI15_10_IRQHandler);
}

void init_TIMER(void) {

    
}