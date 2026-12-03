/**
 * main.c - Test for ePWM.h / ePWM.c on LAUNCHXL-F280049C (TMS320F280049C)
 *
 * What it does
 *   - ePWM1/2/3: 400 kHz, up-down, active-high complementary with 200 ns dead-band
 *   - ePWM2 lags ePWM1 by 120 deg, ePWM3 by 240 deg
 *   - ePWM1 duty sweeps 20..80 % so you can see it move on a scope
 *   - Blinks the on-board LED (GPIO23) so you know the loop is alive
 *
 * Scope probes (GPIO numbers; check your LaunchPad pinout for header pins):
 *   ePWM1A = GPIO0   ePWM1B = GPIO1
 *   ePWM2A = GPIO2   ePWM2B = GPIO3
 *   ePWM3A = GPIO4   ePWM3B = GPIO5
 *
 * Project setup (CCS, C2000Ware):
 *   - Add ePWM.c, ePWM.h, main.c
 *   - Include driverlib (driverlib.lib) and device support (device.c / device.h)
 *   - F280049C: SYSCLK = 100 MHz and EPWMCLK = SYSCLK, so the default
 *     EPWMCFG_EPWMCLK_HZ (100 MHz) in ePWM.h is correct as-is.
 */

#include "driverlib.h"
#include "device.h"
#include "ePWM_config.h"

#define LED_GPIO        23U      /* LAUNCHXL-F280049C LED4 */

static void ledInit(void)
{
    GPIO_setPadConfig(LED_GPIO, GPIO_PIN_TYPE_STD);
    GPIO_setDirectionMode(LED_GPIO, GPIO_DIR_MODE_OUT);
    GPIO_writePin(LED_GPIO, 1);
}

void main(void)
{
    EpwmCfg_t cfg[3];
    uint8_t   i;
    float     duty = 20.0f;
    float     step = 1.0f;

    /* ---- Standard device bring-up ------------------------------------ */
    Device_init();
    Device_initGPIO();
    Interrupt_initModule();
    Interrupt_initVectorTable();

    ledInit();

    /* ---- Build the three configs ------------------------------------- */
    for (i = 0U; i < 3U; i++)
    {
        EpwmCfg_getDefaults(&cfg[i], (uint8_t)(i + 1U));

        cfg[i].timeBase.freqHz     = 400000.0f;
        cfg[i].output.chA.dutyPct  = 45.0f;
        cfg[i].output.chB.dutyPct  = 45.0f;
        cfg[i].deadBand.mode       = EPWMCFG_DB_ACTIVE_HIGH_COMPLEMENTARY;
        cfg[i].deadBand.redNs      = 200.0f;
        cfg[i].deadBand.fedNs      = 200.0f;
    }

    /* ePWM1 = sync master, 2 and 3 follow it with a phase lag */
    cfg[0].timeBase.syncOut = EPWMCFG_SYNCOUT_ZERO;
    cfg[1].timeBase.syncIn  = 1U;
    cfg[1].timeBase.phaseDeg = 120.0f;
    cfg[2].timeBase.syncIn  = 1U;
    cfg[2].timeBase.phaseDeg = 240.0f;

    /* Route pins (F28004x pin-mux macros) */
    cfg[0].output.chA.pinConfig = GPIO_0_EPWM1_A;
    cfg[0].output.chB.pinConfig = GPIO_1_EPWM1_B;
    cfg[1].output.chA.pinConfig = GPIO_2_EPWM2_A;
    cfg[1].output.chB.pinConfig = GPIO_3_EPWM2_B;
    cfg[2].output.chA.pinConfig = GPIO_4_EPWM3_A;
    cfg[2].output.chB.pinConfig = GPIO_5_EPWM3_B;

    /* ---- Start PWM (use &cfg[0], 1 for ePWM1 only; cfg, 2 for ePWM1+2) - */
    if (EpwmCfg_init(cfg, 3U) != EPWMCFG_OK)
    {
        /* Bad config (e.g. frequency unreachable). Park here in the debugger. */
        ESTOP0;
        for (;;) { }
    }

    Interrupt_enableGlobal();   /* EINT + ERTM */

    /* ---- Main loop: sweep ePWM1 duty, blink LED ----------------------- */
    for (;;)
    {
        duty += step;
        if (duty >= 80.0f) { step = -1.0f; }
        if (duty <= 20.0f) { step =  1.0f; }

        EpwmCfg_setDuty(1U, duty, duty);

        GPIO_togglePin(LED_GPIO);
        DEVICE_DELAY_US(20000);     /* 20 ms per step */
    }
}
