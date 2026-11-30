// SenTecCAN: parpadeo de LED + loopback CAN FD con el MCP251863.
// LED a 0.5 Hz como indicador de vida (FreeRTOS).
// La tarea CAN responde todo lo recibido con CAN ID 0:
//   bytes 0-3 = info de la PC (eco), bytes 4-7 = respuesta del Pico.
// Autor Enrique Garcia
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "FreeRTOS.h"
#include "task.h"
#include "can_loopback.h"

/* A 0.5 Hz cycle consists of 1000 ms on and 1000 ms off. */
#define LED_HALF_PERIOD_MS 1000  // Define una constante o macro para el medio periodo del LED en milisegundos
#define LED_TASK_STACK_SIZE 256

#define CAN_TASK_STACK_SIZE 1024
#define CAN_POLL_PERIOD_MS 1

static StaticTask_t led_task_buffer;
static StackType_t led_task_stack[LED_TASK_STACK_SIZE];

static StaticTask_t can_task_buffer;
static StackType_t can_task_stack[CAN_TASK_STACK_SIZE];

static void blink_led_task(void *parameters)
{
    (void)parameters;

    TickType_t last_wake_time = xTaskGetTickCount();
    bool led_on = false;

    while (true) {
        led_on = !led_on;
        gpio_put(PICO_DEFAULT_LED_PIN, led_on);
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(LED_HALF_PERIOD_MS));
    }
}

static void can_loopback_task(void *parameters)
{
    (void)parameters;

    /* Initialize with the scheduler running; the SDK services USB in background IRQs. */
    if (!stdio_usb_init()) {
        panic("Failed to initialize USB stdio");
    }

    while (!CANFD_Loopback_Init()) {
        printf("MCP251863: fallo de inicializacion, reintentando...\n");
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    printf("MCP251863 listo: CAN FD 500k/2M, loopback con ID 0\n");

    /* Reimprime el estado cada vez que se (re)conecta un terminal serie y
     * emite un heartbeat periodico; los printf sin terminal abierto se pierden. */
    bool terminal_connected = stdio_usb_connected();
    TickType_t last_heartbeat = xTaskGetTickCount();

    while (true) {
        bool connected = stdio_usb_connected();
        if (connected && !terminal_connected) {
            printf("MCP251863 listo: CAN FD 500k/2M, loopback con ID 0\n");
        }
        terminal_connected = connected;

        TickType_t now = xTaskGetTickCount();
        if ((now - last_heartbeat) >= pdMS_TO_TICKS(5000)) {
            last_heartbeat = now;
            CANFD_Loopback_StatusPrint();
        }

        CANFD_Loopback_Poll();
        vTaskDelay(pdMS_TO_TICKS(CAN_POLL_PERIOD_MS));
    }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
    (void)task;
    panic("FreeRTOS stack overflow: %s", task_name);
}

int main(void)
{
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    gpio_put(PICO_DEFAULT_LED_PIN, false);

    TaskHandle_t led_task = xTaskCreateStatic(
        blink_led_task, "LED", LED_TASK_STACK_SIZE, NULL,
        tskIDLE_PRIORITY + 1, led_task_stack, &led_task_buffer);
    if (led_task == NULL) {
        panic("Failed to create the LED task");
    }

    TaskHandle_t can_task = xTaskCreateStatic(
        can_loopback_task, "CAN", CAN_TASK_STACK_SIZE, NULL,
        tskIDLE_PRIORITY + 2, can_task_stack, &can_task_buffer);
    if (can_task == NULL) {
        panic("Failed to create the CAN task");
    }

    vTaskStartScheduler();
    panic("FreeRTOS scheduler returned unexpectedly");
}
