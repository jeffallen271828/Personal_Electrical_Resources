/**
 * ePWM.h - Universal, struct-driven ePWM (Type-4) configuration layer
 *
 * Based on TI SPRAD12A "C2000 ePWM Developer's Guide" (TMS320F28388D, any
 * device with a Type-4 ePWM). Uses the C2000Ware driverlib API.
 *
 * WHAT IT GIVES YOU
 *   - One typedef (EpwmCfg_t) that describes ONE ePWM instance completely:
 *     time-base / frequency / phase / sync, counter-compare + action-qualifier
 *     (duty & polarity), dead-band, trip-zone (cycle-by-cycle & one-shot via
 *     digital compare), event-trigger (interrupt + ADC SOC), global load /
 *     one-shot load, and CMPx/TBPRD/GLDCTL2 linking.
 *   - Configure ePWM1 alone, any subset (ePWM1+2, ePWM3+5, ...), or every
 *     instance on the device: pass an array of EpwmCfg_t to EpwmCfg_init(),
 *     or use EpwmCfg_initRange() to stamp one template over a range of
 *     instances with automatic phase interleaving.
 *   - You enter physical units (Hz, %, degrees, nanoseconds); the code does
 *     the TBPRD / CMPx / TBPHS / DBRED / DBFED math and (optionally) picks the
 *     clock dividers for you.
 *
 * QUICK START (the app-note use-case: 3 phases, 400 kHz, 45 %, 200 ns DB)
 *
 *     EpwmCfg_t cfg[3];
 *     uint8_t i;
 *     for (i = 0; i < 3; i++)
 *     {
 *         EpwmCfg_getDefaults(&cfg[i], i + 1);
 *         cfg[i].timeBase.freqHz      = 400000.0f;
 *         cfg[i].output.chA.dutyPct   = 45.0f;
 *         cfg[i].output.chB.dutyPct   = 45.0f;
 *         cfg[i].deadBand.mode        = EPWMCFG_DB_ACTIVE_HIGH_COMPLEMENTARY;
 *         cfg[i].deadBand.redNs       = 200.0f;
 *         cfg[i].deadBand.fedNs       = 200.0f;
 *     }
 *     cfg[0].timeBase.syncOut = EPWMCFG_SYNCOUT_ZERO;            // sync master
 *     cfg[1].timeBase.syncIn  = 1;  cfg[1].timeBase.phaseDeg = 120.0f;
 *     cfg[2].timeBase.syncIn  = 1;  cfg[2].timeBase.phaseDeg = 240.0f;
 *     EpwmCfg_init(cfg, 3);
 *
 *   Only ePWM1:    EpwmCfg_init(&cfg[0], 1);
 *   ePWM1 and 2:   EpwmCfg_init(cfg, 2);
 *   Whole device:  EpwmCfg_initRange(&tmpl, 1, EPWMCFG_MAX_INSTANCES, 360.0f / N);
 *
 * NOTES
 *   - Call after Device_init() / Interrupt_initModule() / Interrupt_initVectorTable()
 *     if you enable any ePWM interrupts.
 *   - Written against the driverlib API shown in SPRAD12A; verify function
 *     names against your C2000Ware version if the compiler complains.
 *   - Naming: everything here is prefixed EpwmCfg_ / EPWMCFG_ so it cannot
 *     clash with driverlib's EPWM_ names. (On a case-insensitive file system
 *     "ePWM.h" is the same name as driverlib's "epwm.h" - if you ever see
 *     include confusion, rename these two files, e.g. epwm_cfg.h/.c.)
 */

#ifndef EPWM_CONFIG_H_
#define EPWM_CONFIG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include "driverlib.h"
#include "device.h"

/* ========================================================================= */
/* Device / build-time settings                                              */
/* ========================================================================= */

/* Highest ePWM instance present on this device (auto-detected from the
 * EPWMx_BASE macros in hw_memmap.h). */
#if   defined(EPWM18_BASE)
#define EPWMCFG_MAX_INSTANCES 18U
#elif defined(EPWM17_BASE)
#define EPWMCFG_MAX_INSTANCES 17U
#elif defined(EPWM16_BASE)
#define EPWMCFG_MAX_INSTANCES 16U
#elif defined(EPWM15_BASE)
#define EPWMCFG_MAX_INSTANCES 15U
#elif defined(EPWM14_BASE)
#define EPWMCFG_MAX_INSTANCES 14U
#elif defined(EPWM13_BASE)
#define EPWMCFG_MAX_INSTANCES 13U
#elif defined(EPWM12_BASE)
#define EPWMCFG_MAX_INSTANCES 12U
#elif defined(EPWM11_BASE)
#define EPWMCFG_MAX_INSTANCES 11U
#elif defined(EPWM10_BASE)
#define EPWMCFG_MAX_INSTANCES 10U
#elif defined(EPWM9_BASE)
#define EPWMCFG_MAX_INSTANCES 9U
#elif defined(EPWM8_BASE)
#define EPWMCFG_MAX_INSTANCES 8U
#elif defined(EPWM7_BASE)
#define EPWMCFG_MAX_INSTANCES 7U
#elif defined(EPWM6_BASE)
#define EPWMCFG_MAX_INSTANCES 6U
#elif defined(EPWM5_BASE)
#define EPWMCFG_MAX_INSTANCES 5U
#elif defined(EPWM4_BASE)
#define EPWMCFG_MAX_INSTANCES 4U
#elif defined(EPWM3_BASE)
#define EPWMCFG_MAX_INSTANCES 3U
#elif defined(EPWM2_BASE)
#define EPWMCFG_MAX_INSTANCES 2U
#else
#define EPWMCFG_MAX_INSTANCES 1U
#endif

/* EPWMCLK frequency in Hz. This is device/clock-tree specific (the app note
 * uses 100 MHz on F28388D: SYSCLK 200 MHz / EPWMCLKDIV 2). Override on the
 * compiler command line or per instance via timeBase.epwmClkHz. */
#ifndef EPWMCFG_EPWMCLK_HZ
#define EPWMCFG_EPWMCLK_HZ 100000000UL
#endif

/* Build the optional CMPSS / GPIO -> trip routing helpers (see bottom). Set to
 * 0 if your driverlib version has different CMPSS/XBAR signatures. */
#ifndef EPWMCFG_ENABLE_TRIP_ROUTING_HELPERS
#define EPWMCFG_ENABLE_TRIP_ROUTING_HELPERS 1
#endif

/* Placeholder meaning "the first instance of the range" in EpwmCfg_initRange()
 * (usable in timeBase.syncIn, link.master and globalLoad.linkMaster). */
#define EPWMCFG_USE_FIRST 0xFFU

/* ========================================================================= */
/* Enumerations                                                              */
/* ========================================================================= */

typedef enum
{
    EPWMCFG_OK = 0,
    EPWMCFG_ERR_PARAM,      /* bad pointer / instance / enum value            */
    EPWMCFG_ERR_FREQ,       /* frequency cannot be made with the dividers     */
    EPWMCFG_ERR_DEADBAND    /* dead-band delay > 14-bit counter range         */
} EpwmCfg_Status_t;

typedef enum
{
    EPWMCFG_COUNT_UP = 0,
    EPWMCFG_COUNT_DOWN,
    EPWMCFG_COUNT_UPDOWN        /* symmetric; app-note choice */
} EpwmCfg_CountMode_t;

/* Duty cycle is always the fraction of the period spent at the ACTIVE level. */
typedef enum
{
    EPWMCFG_ACTIVE_HIGH = 0,
    EPWMCFG_ACTIVE_LOW
} EpwmCfg_Polarity_t;

typedef enum
{
    EPWMCFG_DB_OFF = 0,
    EPWMCFG_DB_ACTIVE_HIGH,                 /* RED on A, FED on B, no inversion */
    EPWMCFG_DB_ACTIVE_LOW,                  /* both inverted                    */
    EPWMCFG_DB_ACTIVE_HIGH_COMPLEMENTARY,   /* A = RED, B = inverted + FED      */
    EPWMCFG_DB_ACTIVE_LOW_COMPLEMENTARY
} EpwmCfg_DbMode_t;

typedef enum
{
    EPWMCFG_SYNCOUT_NONE = 0,
    EPWMCFG_SYNCOUT_ZERO,       /* TBCTR = 0 */
    EPWMCFG_SYNCOUT_CMPB,
    EPWMCFG_SYNCOUT_CMPC,
    EPWMCFG_SYNCOUT_CMPD,
    EPWMCFG_SYNCOUT_SOFTWARE
} EpwmCfg_SyncOut_t;

/* Bit masks for link.mask */
#define EPWMCFG_LINK_TBPRD   0x01U
#define EPWMCFG_LINK_CMPA    0x02U
#define EPWMCFG_LINK_CMPB    0x04U
#define EPWMCFG_LINK_CMPC    0x08U
#define EPWMCFG_LINK_CMPD    0x10U

/* Bit masks for globalLoad.registerMask (which shadow registers are loaded by
 * the global-load strobe instead of their own load event). */
#define EPWMCFG_GL_TBPRD     0x0001U
#define EPWMCFG_GL_CMPA      0x0002U
#define EPWMCFG_GL_CMPB      0x0004U
#define EPWMCFG_GL_CMPC      0x0008U
#define EPWMCFG_GL_CMPD      0x0010U
#define EPWMCFG_GL_DBRED     0x0020U
#define EPWMCFG_GL_DBFED     0x0040U
#define EPWMCFG_GL_DBCTL     0x0080U
#define EPWMCFG_GL_AQCTLA    0x0100U
#define EPWMCFG_GL_AQCTLB    0x0200U
#define EPWMCFG_GL_AQCSFRC   0x0400U

typedef enum
{
    EPWMCFG_EVENT_PWM_INT = 0,  /* event-trigger interrupt (e.g. TBCTR = 0) */
    EPWMCFG_EVENT_TRIP          /* trip-zone interrupt; flags = TZFLG value */
} EpwmCfg_Event_t;

/* Optional user hook called from the built-in ISRs (instance is 1-based).
 * For EPWMCFG_EVENT_TRIP, `flags` is EPWM_getTripZoneFlagStatus() before the
 * flags are cleared; for EPWMCFG_EVENT_PWM_INT it is 0. Keep it short. */
typedef void (*EpwmCfg_Callback_t)(uint8_t instance, EpwmCfg_Event_t event, uint16_t flags);

/* ========================================================================= */
/* Configuration structures                                                  */
/* ========================================================================= */

/* ---- Time base (frequency, phase, sync) -------------------------------- */
typedef struct
{
    float    freqHz;        /* desired PWM output frequency                    */
    uint32_t epwmClkHz;     /* 0 = use EPWMCFG_EPWMCLK_HZ                      */
    bool     autoDivider;   /* true: pick smallest CLKDIV*HSPCLKDIV that fits  */
    uint8_t  clkDiv;        /* manual: EPWM_CLOCK_DIVIDER_x   (autoDivider=0)  */
    uint8_t  hsClkDiv;      /* manual: EPWM_HSCLOCK_DIVIDER_x (autoDivider=0)  */
    EpwmCfg_CountMode_t countMode;
    uint16_t emulationMode; /* EPWM_EMULATION_STOP_AFTER_NEXT_TB / _FULL_CYCLE / _FREE_RUN */

    uint8_t  syncIn;        /* 0 = no sync-in (this ePWM is free-running/master),
                               n = receive SYNC from ePWMn (1-based)           */
    float    phaseDeg;      /* phase LAG vs. sync source, 0..360 deg. Used only
                               if syncIn != 0                                  */
    EpwmCfg_SyncOut_t syncOut;  /* when this ePWM emits its own sync pulse     */
} EpwmCfg_TimeBase_t;

/* ---- Counter-compare / action-qualifier (duty & polarity) -------------- */
typedef struct
{
    bool     enable;        /* program CMPx + AQ for this channel              */
    float    dutyPct;       /* 0..100, % of period at the active level
                               (BEFORE dead-band is applied)                   */
    EpwmCfg_Polarity_t polarity;
    uint32_t pinConfig;     /* optional GPIO_x_EPWMy_A/B macro; 0 = leave pin */
} EpwmCfg_Channel_t;

typedef struct
{
    EpwmCfg_Channel_t chA;
    EpwmCfg_Channel_t chB;
    uint16_t cmpLoadMode;   /* EPWM_COMP_LOAD_ON_CNTR_ZERO / _PERIOD / _ZERO_PERIOD */
    uint16_t aqLoadMode;    /* EPWM_AQ_LOAD_ON_CNTR_ZERO / ... (used when AQ is
                               in globalLoad.registerMask)                     */
} EpwmCfg_Output_t;

/* ---- Dead-band ----------------------------------------------------------- */
typedef struct
{
    EpwmCfg_DbMode_t mode;
    float redNs;            /* rising-edge delay,  nanoseconds                 */
    float fedNs;            /* falling-edge delay, nanoseconds                 */
    bool  swapOutputs;      /* swap A/B at the dead-band output stage          */
} EpwmCfg_DeadBand_t;

/* ---- Trip-zone + digital compare ---------------------------------------- */
typedef struct
{
    bool     enable;

    /* Optional digital-compare routing: lets a TRIPx / X-BAR signal (e.g. a
     * CMPSS output) create DCxEVTy. Only needed for DC-based trips. */
    bool     dcEnable;
    uint16_t dcTripInput;   /* EPWM_DC_TRIP_TRIPIN1..15 (e.g. TRIPIN4)         */
    uint16_t dcType;        /* EPWM_DC_TYPE_DCAH / DCAL / DCBH / DCBL          */
    uint16_t dcOutput;      /* EPWM_TZ_DC_OUTPUT_A1/A2/B1/B2                   */
    uint16_t dcCondition;   /* EPWM_TZ_EVENT_DCXH_HIGH, ...                    */

    /* OR-ed EPWM_TZ_SIGNAL_* masks. CBC-capable: CBC1..6, DCAEVT2, DCBEVT2.
     * One-shot-capable: OSHT1..6, DCAEVT1, DCBEVT1. */
    uint16_t cbcSignals;
    uint16_t oneShotSignals;

    uint16_t actionA;       /* EPWM_TZ_ACTION_LOW / HIGH / HIGH_Z / DISABLE    */
    uint16_t actionB;
    uint16_t cbcClearEvent; /* EPWM_TZ_CBC_PULSE_CLR_CNTR_ZERO / _PERIOD / _ZERO_PERIOD */

    bool     cbcInterrupt;
    bool     oneShotInterrupt;
    bool     registerIsr;       /* register built-in TZ ISR with the PIE       */
    bool     autoClearCbcInIsr; /* ISR clears CBC flag (normal)                */
    bool     autoClearOstInIsr; /* ISR clears OST latch (usually FALSE: keep
                                   outputs tripped until you call
                                   EpwmCfg_clearTrip())                        */
} EpwmCfg_Trip_t;

/* ---- Event trigger (interrupt / ADC SOC) -------------------------------- */
typedef struct
{
    bool     intEnable;
    uint16_t intSource;     /* EPWM_INT_TBCTR_ZERO / _PERIOD / ...             */
    uint16_t intEventCount; /* generate interrupt every N events (1..15)       */
    bool     registerIsr;   /* register built-in PWM ISR with the PIE          */

    bool     socAEnable;
    uint16_t socASource;    /* EPWM_SOC_TBCTR_ZERO / _PERIOD / _U_CMPA / ...   */
    uint16_t socAEventCount;
    bool     socBEnable;
    uint16_t socBSource;
    uint16_t socBEventCount;
} EpwmCfg_EventTrig_t;

/* ---- Linking (Type-4): slave follows writes made to the master ---------- */
typedef struct
{
    uint8_t master;         /* 0 = not linked; else ePWMn (1-based)            */
    uint8_t mask;           /* EPWMCFG_LINK_* components to link               */
} EpwmCfg_Link_t;

/* ---- Global load / one-shot load ---------------------------------------- */
typedef struct
{
    bool     enable;
    uint16_t registerMask;  /* EPWMCFG_GL_* shadow registers under global load */
    uint16_t trigger;       /* EPWM_GL_LOAD_PULSE_CNTR_ZERO / _PERIOD / ...    */
    bool     oneShot;       /* load only when EpwmCfg_requestOneShotLoad()     */
    uint8_t  linkMaster;    /* 0 = this ePWM owns the latch; n = link GLDCTL2
                               to ePWMn so one latch updates all               */
} EpwmCfg_GlobalLoad_t;

/* ---- One complete ePWM instance ----------------------------------------- */
typedef struct
{
    uint8_t              instance;  /* 1..EPWMCFG_MAX_INSTANCES (ePWM number)  */
    bool                 enable;    /* false = skip this entry                 */
    EpwmCfg_TimeBase_t   timeBase;
    EpwmCfg_Output_t     output;
    EpwmCfg_DeadBand_t   deadBand;
    EpwmCfg_Trip_t       trip;
    EpwmCfg_EventTrig_t  eventTrig;
    EpwmCfg_Link_t       link;
    EpwmCfg_GlobalLoad_t globalLoad;
    EpwmCfg_Callback_t   callback;  /* optional, may be NULL                   */
} EpwmCfg_t;

/* ---- Read-only runtime info (what was actually programmed) -------------- */
typedef struct
{
    bool     configured;
    uint32_t base;
    uint32_t epwmClkHz;
    uint32_t tbclkHz;
    uint16_t tbprd;
    uint8_t  clkDiv;
    uint8_t  hsClkDiv;
    float    actualFreqHz;
    EpwmCfg_CountMode_t countMode;
    float    dutyAPct;
    float    dutyBPct;
    bool     chAEnabled;
    bool     chBEnabled;
    uint8_t  glMaster;      /* 0 = self                                        */
    /* internal */
    bool     armOneShot;
    bool     tzAutoClearCbc;
    bool     tzAutoClearOst;
    EpwmCfg_Callback_t callback;
} EpwmCfg_State_t;

/* ========================================================================= */
/* API                                                                       */
/* ========================================================================= */

/* Fill `cfg` with safe defaults: 10 kHz, up-down, 50 %/50 % active-high,
 * no dead-band, no sync, no trips, no interrupts, no global load. */
void EpwmCfg_getDefaults(EpwmCfg_t *cfg, uint8_t instance);

/* Configure `count` instances from an array. Gates TBCLKSYNC around the whole
 * set so all time-bases start aligned (phase shifts are then exact). Call once
 * at start-up. */
EpwmCfg_Status_t EpwmCfg_init(const EpwmCfg_t *cfgs, uint8_t count);

/* Same as EpwmCfg_init() but does NOT stop/restart TBCLKSYNC. Use this to
 * add/reconfigure instances while other ePWMs are running (they will not be
 * re-aligned with the running ones). */
EpwmCfg_Status_t EpwmCfg_initNoGate(const EpwmCfg_t *cfgs, uint8_t count);

/* Stamp one template over instances first..last (1-based, inclusive).
 *  - `first` becomes the sync master (give the template syncOut = ZERO).
 *  - Others get syncIn = first and phaseDeg = (n - first) * phaseStepDeg
 *    (e.g. 360/N for N-phase interleaving; 0 = all in phase).
 *  - EPWMCFG_USE_FIRST in syncIn / link.master / globalLoad.linkMaster is
 *    replaced by `first` (and by 0 for `first` itself).
 *  - Pin muxing (pinConfig) is not applied in range mode.                  */
EpwmCfg_Status_t EpwmCfg_initRange(const EpwmCfg_t *tmpl, uint8_t first,
                                   uint8_t last, float phaseStepDeg);

/* ---- Runtime updates (instance is 1-based) ---------------------------- */
/* Update duty (%, pre-dead-band). Writes CMPA/CMPB (shadowed). If the instance
 * is a link slave, call this on the master. With one-shot load enabled, call
 * EpwmCfg_requestOneShotLoad() afterwards. */
EpwmCfg_Status_t EpwmCfg_setDuty(uint8_t instance, float dutyAPct, float dutyBPct);

/* Change frequency keeping the clock dividers (TBPRD must still fit 16 bit)
 * and the stored duty. */
EpwmCfg_Status_t EpwmCfg_setFrequency(uint8_t instance, float freqHz);

/* Re-program the action qualifier polarity (app-note section 9.3 flips the
 * AQ events through global/one-shot load). */
EpwmCfg_Status_t EpwmCfg_setPolarity(uint8_t instance, EpwmCfg_Polarity_t polA,
                                     EpwmCfg_Polarity_t polB);

/* Fire the one-shot global-load latch (on the instance that owns it). */
void EpwmCfg_requestOneShotLoad(uint8_t instance);

/* Clear trip-zone flags (INT flag always; CBC/OST optionally). */
void EpwmCfg_clearTrip(uint8_t instance, bool clearCbc, bool clearOst);

/* Info helpers */
uint32_t               EpwmCfg_getBase(uint8_t instance);   /* 0 if invalid */
const EpwmCfg_State_t *EpwmCfg_getState(uint8_t instance);  /* NULL if invalid */

/* ========================================================================= */
/* Optional trip-source routing helpers (app-note section 7)                 */
/* ========================================================================= */
#if EPWMCFG_ENABLE_TRIP_ROUTING_HELPERS

/* Configure a CMPSS high comparator against its internal DAC and route
 * CTRIPH to an ePWM X-BAR trip line, e.g.:
 *   EpwmCfg_configCmpssHighTrip(CMPSS1_BASE, 2500U, XBAR_TRIP4,
 *                               XBAR_EPWM_MUX00_CMPSS1_CTRIPH, XBAR_MUX00);
 * Trip when CMPINxP > DACVALH * VDDA / 4096. Then set in the ePWM config:
 *   trip.dcEnable = true; trip.dcTripInput = EPWM_DC_TRIP_TRIPIN4;
 *   trip.dcType = EPWM_DC_TYPE_DCAH; trip.dcOutput = EPWM_TZ_DC_OUTPUT_A2;
 *   trip.dcCondition = EPWM_TZ_EVENT_DCXH_HIGH;
 *   trip.cbcSignals = EPWM_TZ_SIGNAL_DCAEVT2;                              */
void EpwmCfg_configCmpssHighTrip(uint32_t cmpssBase, uint16_t dacValue,
                                 XBAR_TripNum trip, XBAR_EPWMMuxConfig muxCfg,
                                 XBAR_Muxes mux);

/* Configure a GPIO as a synchronised input and route it through Input X-BAR
 * input N (INPUT1 feeds TZ1, INPUT2 -> TZ2, INPUT3 -> TZ3), e.g.:
 *   EpwmCfg_configGpioTripInput(12, XBAR_INPUT1);
 *   trip.oneShotSignals = EPWM_TZ_SIGNAL_OSHT1;                            */
void EpwmCfg_configGpioTripInput(uint32_t gpio, XBAR_InputNum input);

#endif /* EPWMCFG_ENABLE_TRIP_ROUTING_HELPERS */

#ifdef __cplusplus
}
#endif

#endif /* EPWM_CONFIG_H_ */
