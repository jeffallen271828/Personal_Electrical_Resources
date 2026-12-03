/**
 * ePWM.c - Universal, struct-driven ePWM (Type-4) configuration layer
 * See ePWM.h for the overview and quick-start.
 */

#include "ePWM.h"
#include <string.h>

/* ========================================================================= */
/* Constants                                                                 */
/* ========================================================================= */

#define EPWMCFG_TBPRD_MAX           65535.0f
#define EPWMCFG_DB_COUNT_MAX        16383UL     /* 14-bit dead-band counters  */
#define EPWMCFG_SYNC_DELAY_EPWMCLKS 2.0f        /* SYNC in -> TBCTR load      */

#define EPWMCFG_PIE_ACK_PWM         INTERRUPT_ACK_GROUP3
#define EPWMCFG_PIE_ACK_TZ          INTERRUPT_ACK_GROUP2

/* ========================================================================= */
/* Hardware table + built-in ISRs                                            */
/* ========================================================================= */

typedef struct
{
    uint32_t                  base;
    SysCtl_PeripheralPCLOCKCR clk;
    uint32_t                  intPwm;
    uint32_t                  intTz;
    void                    (*isrPwm)(void);
    void                    (*isrTz)(void);
} EpwmHw_t;

static EpwmCfg_State_t s_state[EPWMCFG_MAX_INSTANCES];

static void handlePwmIsr(uint8_t idx);
static void handleTzIsr(uint8_t idx);

#define EPWMCFG_DEFINE_ISRS(n)                                              \
    static __interrupt void epwm##n##PwmIsr(void) { handlePwmIsr((n) - 1U); } \
    static __interrupt void epwm##n##TzIsr(void)  { handleTzIsr((n) - 1U); }

#define EPWMCFG_HW_ENTRY(n)                                                 \
    { EPWM##n##_BASE, SYSCTL_PERIPH_CLK_EPWM##n, INT_EPWM##n,               \
      INT_EPWM##n##_TZ, &epwm##n##PwmIsr, &epwm##n##TzIsr },

#ifdef EPWM1_BASE
EPWMCFG_DEFINE_ISRS(1)
#endif
#ifdef EPWM2_BASE
EPWMCFG_DEFINE_ISRS(2)
#endif
#ifdef EPWM3_BASE
EPWMCFG_DEFINE_ISRS(3)
#endif
#ifdef EPWM4_BASE
EPWMCFG_DEFINE_ISRS(4)
#endif
#ifdef EPWM5_BASE
EPWMCFG_DEFINE_ISRS(5)
#endif
#ifdef EPWM6_BASE
EPWMCFG_DEFINE_ISRS(6)
#endif
#ifdef EPWM7_BASE
EPWMCFG_DEFINE_ISRS(7)
#endif
#ifdef EPWM8_BASE
EPWMCFG_DEFINE_ISRS(8)
#endif
#ifdef EPWM9_BASE
EPWMCFG_DEFINE_ISRS(9)
#endif
#ifdef EPWM10_BASE
EPWMCFG_DEFINE_ISRS(10)
#endif
#ifdef EPWM11_BASE
EPWMCFG_DEFINE_ISRS(11)
#endif
#ifdef EPWM12_BASE
EPWMCFG_DEFINE_ISRS(12)
#endif
#ifdef EPWM13_BASE
EPWMCFG_DEFINE_ISRS(13)
#endif
#ifdef EPWM14_BASE
EPWMCFG_DEFINE_ISRS(14)
#endif
#ifdef EPWM15_BASE
EPWMCFG_DEFINE_ISRS(15)
#endif
#ifdef EPWM16_BASE
EPWMCFG_DEFINE_ISRS(16)
#endif
#ifdef EPWM17_BASE
EPWMCFG_DEFINE_ISRS(17)
#endif
#ifdef EPWM18_BASE
EPWMCFG_DEFINE_ISRS(18)
#endif

static const EpwmHw_t s_hw[] =
{
#ifdef EPWM1_BASE
    EPWMCFG_HW_ENTRY(1)
#endif
#ifdef EPWM2_BASE
    EPWMCFG_HW_ENTRY(2)
#endif
#ifdef EPWM3_BASE
    EPWMCFG_HW_ENTRY(3)
#endif
#ifdef EPWM4_BASE
    EPWMCFG_HW_ENTRY(4)
#endif
#ifdef EPWM5_BASE
    EPWMCFG_HW_ENTRY(5)
#endif
#ifdef EPWM6_BASE
    EPWMCFG_HW_ENTRY(6)
#endif
#ifdef EPWM7_BASE
    EPWMCFG_HW_ENTRY(7)
#endif
#ifdef EPWM8_BASE
    EPWMCFG_HW_ENTRY(8)
#endif
#ifdef EPWM9_BASE
    EPWMCFG_HW_ENTRY(9)
#endif
#ifdef EPWM10_BASE
    EPWMCFG_HW_ENTRY(10)
#endif
#ifdef EPWM11_BASE
    EPWMCFG_HW_ENTRY(11)
#endif
#ifdef EPWM12_BASE
    EPWMCFG_HW_ENTRY(12)
#endif
#ifdef EPWM13_BASE
    EPWMCFG_HW_ENTRY(13)
#endif
#ifdef EPWM14_BASE
    EPWMCFG_HW_ENTRY(14)
#endif
#ifdef EPWM15_BASE
    EPWMCFG_HW_ENTRY(15)
#endif
#ifdef EPWM16_BASE
    EPWMCFG_HW_ENTRY(16)
#endif
#ifdef EPWM17_BASE
    EPWMCFG_HW_ENTRY(17)
#endif
#ifdef EPWM18_BASE
    EPWMCFG_HW_ENTRY(18)
#endif
};

static void handlePwmIsr(uint8_t idx)
{
    const EpwmHw_t  *hw = &s_hw[idx];
    EpwmCfg_State_t *st = &s_state[idx];

    EPWM_clearEventTriggerInterruptFlag(hw->base);
    if (st->callback != NULL)
    {
        st->callback((uint8_t)(idx + 1U), EPWMCFG_EVENT_PWM_INT, 0U);
    }
    Interrupt_clearACKGroup(EPWMCFG_PIE_ACK_PWM);
}

static void handleTzIsr(uint8_t idx)
{
    const EpwmHw_t  *hw = &s_hw[idx];
    EpwmCfg_State_t *st = &s_state[idx];
    uint16_t         clr = EPWM_TZ_INTERRUPT;

    if (st->callback != NULL)
    {
        st->callback((uint8_t)(idx + 1U), EPWMCFG_EVENT_TRIP,
                     EPWM_getTripZoneFlagStatus(hw->base));
    }
    if (st->tzAutoClearCbc) { clr |= EPWM_TZ_FLAG_CBC; }
    if (st->tzAutoClearOst) { clr |= EPWM_TZ_FLAG_OST; }

    EPWM_clearTripZoneFlag(hw->base, clr);
    Interrupt_clearACKGroup(EPWMCFG_PIE_ACK_TZ);
}

/* ========================================================================= */
/* Small helpers                                                             */
/* ========================================================================= */

#define EPWMCFG_NUM_HW (sizeof(s_hw) / sizeof(s_hw[0]))

static bool validInstance(uint8_t inst)
{
    return (inst >= 1U) && (inst <= EPWMCFG_MAX_INSTANCES) &&
           ((uint32_t)inst <= (uint32_t)EPWMCFG_NUM_HW);
}

static uint32_t roundToU32(float x)
{
    return (x <= 0.0f) ? 0UL : (uint32_t)(x + 0.5f);
}

static float clampPct(float p)
{
    if (p < 0.0f)   { return 0.0f; }
    if (p > 100.0f) { return 100.0f; }
    return p;
}

/* The sync-in / link enums are contiguous in driverlib: ..._EPWM1 + (n-1). */
static EPWM_SyncInPulseSource syncSourceFor(uint8_t inst)
{
    return (EPWM_SyncInPulseSource)((uint16_t)EPWM_SYNC_IN_PULSE_SRC_SYNCOUT_EPWM1 +
                                    (uint16_t)(inst - 1U));
}

static EPWM_CurrentLink linkFor(uint8_t inst)
{
    return (EPWM_CurrentLink)((uint16_t)EPWM_LINK_WITH_EPWM_1 + (uint16_t)(inst - 1U));
}

/* ========================================================================= */
/* Time-base math (app note sections 3.1 - 3.2)                              */
/* ========================================================================= */

typedef struct
{
    uint8_t  clkDiv;     /* driverlib enum index (log2)            */
    uint8_t  hsClkDiv;   /* driverlib enum index (1,2,4,6,...,14)  */
    uint32_t divider;    /* CLKDIV * HSPCLKDIV                     */
    uint32_t tbclkHz;
    uint16_t tbprd;
    float    actualHz;
} TbCalc_t;

static bool tryDividers(uint32_t epwmClk, float freq, EpwmCfg_CountMode_t mode,
                        uint8_t clk, uint8_t hs, TbCalc_t *out)
{
    uint32_t div   = (1UL << clk) * ((hs == 0U) ? 1UL : (2UL * (uint32_t)hs));
    float    tbclk = (float)epwmClk / (float)div;
    float    cnt   = (mode == EPWMCFG_COUNT_UPDOWN) ? (tbclk / (2.0f * freq))
                                                    : ((tbclk / freq) - 1.0f);
    uint32_t prd;

    if ((cnt < 1.0f) || (cnt > EPWMCFG_TBPRD_MAX))
    {
        return false;
    }
    prd = roundToU32(cnt);

    out->clkDiv   = clk;
    out->hsClkDiv = hs;
    out->divider  = div;
    out->tbclkHz  = epwmClk / div;
    out->tbprd    = (uint16_t)prd;
    out->actualHz = (mode == EPWMCFG_COUNT_UPDOWN)
                        ? (tbclk / (2.0f * (float)prd))
                        : (tbclk / ((float)prd + 1.0f));
    return true;
}

static EpwmCfg_Status_t calcTimebase(const EpwmCfg_TimeBase_t *tb, TbCalc_t *out)
{
    uint32_t epwmClk = (tb->epwmClkHz != 0UL) ? tb->epwmClkHz : EPWMCFG_EPWMCLK_HZ;
    uint8_t  c, h;
    TbCalc_t cand;
    bool     found = false;

    if (!(tb->freqHz > 0.0f) || (epwmClk == 0UL))
    {
        return EPWMCFG_ERR_FREQ;
    }

    if (tb->autoDivider)
    {
        for (c = 0U; c < 8U; c++)
        {
            for (h = 0U; h < 8U; h++)
            {
                if (tryDividers(epwmClk, tb->freqHz, tb->countMode, c, h, &cand) &&
                    (!found || (cand.divider < out->divider)))
                {
                    *out  = cand;
                    found = true;
                }
            }
        }
        return found ? EPWMCFG_OK : EPWMCFG_ERR_FREQ;
    }

    if ((tb->clkDiv > 7U) || (tb->hsClkDiv > 7U))
    {
        return EPWMCFG_ERR_PARAM;
    }
    return tryDividers(epwmClk, tb->freqHz, tb->countMode, tb->clkDiv,
                       tb->hsClkDiv, out) ? EPWMCFG_OK : EPWMCFG_ERR_FREQ;
}

/* Number of TBCLK counts in one PWM period. */
static uint32_t periodTicks(EpwmCfg_CountMode_t mode, uint16_t tbprd)
{
    return (mode == EPWMCFG_COUNT_UPDOWN) ? (2UL * (uint32_t)tbprd)
                                          : ((uint32_t)tbprd + 1UL);
}

/*
 * Phase.  `phaseDeg` is a LAG: this ePWM's TBCTR=0 point happens phaseDeg/360 of
 * a period AFTER the sync source's. The sync path itself adds 2 EPWMCLK cycles
 * (app note 6.2 note), which is subtracted here so the measured edge lands on
 * the requested angle.
 *
 *   up-down : lag <= PRD  -> TBPHS = lag,           count DOWN after sync
 *             lag  > PRD  -> TBPHS = period - lag,  count UP   after sync
 *   up      : TBPHS = period - lag (mod period)
 *   down    : TBPHS = lag
 */
static void calcPhase(const TbCalc_t *tb, EpwmCfg_CountMode_t mode, float deg,
                      uint16_t *tbphs, bool *countUpAfterSync)
{
    uint32_t period = periodTicks(mode, tb->tbprd);
    uint32_t lag, delay;

    while (deg >= 360.0f) { deg -= 360.0f; }
    while (deg < 0.0f)    { deg += 360.0f; }

    lag   = roundToU32(deg / 360.0f * (float)period) % period;
    delay = roundToU32(EPWMCFG_SYNC_DELAY_EPWMCLKS / (float)tb->divider);
    lag   = (lag + period - (delay % period)) % period;

    *countUpAfterSync = false;
    switch (mode)
    {
        case EPWMCFG_COUNT_UPDOWN:
            if (lag <= (uint32_t)tb->tbprd)
            {
                *tbphs = (uint16_t)lag;
            }
            else
            {
                *tbphs = (uint16_t)(period - lag);
                *countUpAfterSync = true;
            }
            break;
        case EPWMCFG_COUNT_UP:
            *tbphs = (uint16_t)((period - lag) % period);
            break;
        case EPWMCFG_COUNT_DOWN:
        default:
            *tbphs = (uint16_t)lag;
            break;
    }
}

/* ========================================================================= */
/* Duty -> CMPx (app note section 4.1)                                       */
/* ========================================================================= */
/*
 * Up-down (set on CMP-up, clear on CMP-down): ON = 2*(TBPRD-CMP) counts
 *      -> CMP = TBPRD * (1 - duty)                         (45 % @125 -> 69)
 * Up   (set at zero, clear on CMP-up):         ON = CMP counts of PRD+1
 *      -> CMP = duty * (TBPRD+1)
 * Down (set at period, clear on CMP-down):     ON = TBPRD - CMP counts
 *      -> CMP = TBPRD - duty * (TBPRD+1)
 * 0 % and 100 % are at the edge of what compare matches can do; use the
 * action-qualifier software force if you need a rock-solid constant level.
 */
static uint16_t calcCmp(EpwmCfg_CountMode_t mode, uint16_t tbprd, float dutyPct)
{
    float    d = clampPct(dutyPct) / 100.0f;
    float    prd = (float)tbprd;
    int32_t  c;

    switch (mode)
    {
        case EPWMCFG_COUNT_UPDOWN:
            c = (int32_t)tbprd - (int32_t)roundToU32(d * prd);
            break;
        case EPWMCFG_COUNT_UP:
            c = (int32_t)roundToU32(d * (prd + 1.0f));
            break;
        case EPWMCFG_COUNT_DOWN:
        default:
            c = (int32_t)tbprd - (int32_t)roundToU32(d * (prd + 1.0f));
            break;
    }
    if (c < 0)      { c = 0; }
    if (c > 65535L) { c = 65535L; }
    return (uint16_t)c;
}

/* ========================================================================= */
/* Action qualifier programming (app note section 4.1, figure 4-1)           */
/* ========================================================================= */

static const EPWM_ActionQualifierOutputEvent s_aqEvents[6] =
{
    EPWM_AQ_OUTPUT_ON_TIMEBASE_ZERO,
    EPWM_AQ_OUTPUT_ON_TIMEBASE_PERIOD,
    EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA,
    EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA,
    EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPB,
    EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPB
};

static void programAq(uint32_t base, bool isChannelA, EpwmCfg_CountMode_t mode,
                      EpwmCfg_Polarity_t pol)
{
    EPWM_ActionQualifierOutputModule ch =
        isChannelA ? EPWM_AQ_OUTPUT_A : EPWM_AQ_OUTPUT_B;
    EPWM_ActionQualifierOutputEvent cmpUp =
        isChannelA ? EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA : EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPB;
    EPWM_ActionQualifierOutputEvent cmpDn =
        isChannelA ? EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA : EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPB;
    EPWM_ActionQualifierOutput on  = (pol == EPWMCFG_ACTIVE_HIGH) ? EPWM_AQ_OUTPUT_HIGH
                                                                   : EPWM_AQ_OUTPUT_LOW;
    EPWM_ActionQualifierOutput off = (pol == EPWMCFG_ACTIVE_HIGH) ? EPWM_AQ_OUTPUT_LOW
                                                                   : EPWM_AQ_OUTPUT_HIGH;
    uint16_t i;

    for (i = 0U; i < 6U; i++)
    {
        EPWM_setActionQualifierAction(base, ch, EPWM_AQ_OUTPUT_NO_CHANGE, s_aqEvents[i]);
    }

    switch (mode)
    {
        case EPWMCFG_COUNT_UPDOWN:
            EPWM_setActionQualifierAction(base, ch, on,  cmpUp);
            EPWM_setActionQualifierAction(base, ch, off, cmpDn);
            break;
        case EPWMCFG_COUNT_UP:
            EPWM_setActionQualifierAction(base, ch, on,  EPWM_AQ_OUTPUT_ON_TIMEBASE_ZERO);
            EPWM_setActionQualifierAction(base, ch, off, cmpUp);
            break;
        case EPWMCFG_COUNT_DOWN:
        default:
            EPWM_setActionQualifierAction(base, ch, on,  EPWM_AQ_OUTPUT_ON_TIMEBASE_PERIOD);
            EPWM_setActionQualifierAction(base, ch, off, cmpDn);
            break;
    }
}

/* ========================================================================= */
/* Global load register table (section 9)                                    */
/* ========================================================================= */

typedef struct
{
    uint16_t flag;
    uint16_t reg;       /* EPWM_GL_REGISTER_* */
} GlMap_t;

static const GlMap_t s_glMap[] =
{
    { EPWMCFG_GL_TBPRD,   EPWM_GL_REGISTER_TBPRD_TBPRDHR },
    { EPWMCFG_GL_CMPA,    EPWM_GL_REGISTER_CMPA_CMPAHR   },
    { EPWMCFG_GL_CMPB,    EPWM_GL_REGISTER_CMPB_CMPBHR   },
    { EPWMCFG_GL_CMPC,    EPWM_GL_REGISTER_CMPC          },
    { EPWMCFG_GL_CMPD,    EPWM_GL_REGISTER_CMPD          },
    { EPWMCFG_GL_DBRED,   EPWM_GL_REGISTER_DBRED_DBREDHR },
    { EPWMCFG_GL_DBFED,   EPWM_GL_REGISTER_DBFED_DBFEDHR },
    { EPWMCFG_GL_DBCTL,   EPWM_GL_REGISTER_DBCTL         },
    { EPWMCFG_GL_AQCTLA,  EPWM_GL_REGISTER_AQCTLA_AQCTLA2 },
    { EPWMCFG_GL_AQCTLB,  EPWM_GL_REGISTER_AQCTLB_AQCTLB2 },
    { EPWMCFG_GL_AQCSFRC, EPWM_GL_REGISTER_AQCSFRC       }
};

/* ========================================================================= */
/* Defaults                                                                  */
/* ========================================================================= */

void EpwmCfg_getDefaults(EpwmCfg_t *cfg, uint8_t instance)
{
    if (cfg == NULL) { return; }
    memset(cfg, 0, sizeof(*cfg));

    cfg->instance = instance;
    cfg->enable   = true;

    cfg->timeBase.freqHz        = 10000.0f;
    cfg->timeBase.epwmClkHz     = 0UL;
    cfg->timeBase.autoDivider   = true;
    cfg->timeBase.clkDiv        = EPWM_CLOCK_DIVIDER_1;
    cfg->timeBase.hsClkDiv      = EPWM_HSCLOCK_DIVIDER_1;
    cfg->timeBase.countMode     = EPWMCFG_COUNT_UPDOWN;
    cfg->timeBase.emulationMode = EPWM_EMULATION_STOP_AFTER_NEXT_TB;
    cfg->timeBase.syncIn        = 0U;
    cfg->timeBase.phaseDeg      = 0.0f;
    cfg->timeBase.syncOut       = EPWMCFG_SYNCOUT_NONE;

    cfg->output.chA.enable   = true;
    cfg->output.chA.dutyPct  = 50.0f;
    cfg->output.chA.polarity = EPWMCFG_ACTIVE_HIGH;
    cfg->output.chB.enable   = true;
    cfg->output.chB.dutyPct  = 50.0f;
    cfg->output.chB.polarity = EPWMCFG_ACTIVE_HIGH;
    cfg->output.cmpLoadMode  = EPWM_COMP_LOAD_ON_CNTR_ZERO;
    cfg->output.aqLoadMode   = EPWM_AQ_LOAD_ON_CNTR_ZERO;

    cfg->deadBand.mode = EPWMCFG_DB_OFF;

    cfg->trip.enable            = false;
    cfg->trip.dcTripInput       = EPWM_DC_TRIP_TRIPIN4;
    cfg->trip.dcType            = EPWM_DC_TYPE_DCAH;
    cfg->trip.dcOutput          = EPWM_TZ_DC_OUTPUT_A2;
    cfg->trip.dcCondition       = EPWM_TZ_EVENT_DCXH_HIGH;
    cfg->trip.actionA           = EPWM_TZ_ACTION_LOW;
    cfg->trip.actionB           = EPWM_TZ_ACTION_LOW;
    cfg->trip.cbcClearEvent     = EPWM_TZ_CBC_PULSE_CLR_CNTR_ZERO;
    cfg->trip.autoClearCbcInIsr = true;
    cfg->trip.autoClearOstInIsr = false;

    cfg->eventTrig.intSource      = EPWM_INT_TBCTR_ZERO;
    cfg->eventTrig.intEventCount  = 1U;
    cfg->eventTrig.socASource     = EPWM_SOC_TBCTR_ZERO;
    cfg->eventTrig.socAEventCount = 1U;
    cfg->eventTrig.socBSource     = EPWM_SOC_TBCTR_ZERO;
    cfg->eventTrig.socBEventCount = 1U;

    cfg->link.master = 0U;
    cfg->link.mask   = 0U;

    cfg->globalLoad.enable       = false;
    cfg->globalLoad.registerMask = 0U;
    cfg->globalLoad.trigger      = EPWM_GL_LOAD_PULSE_CNTR_ZERO;
    cfg->globalLoad.oneShot      = false;
    cfg->globalLoad.linkMaster   = 0U;

    cfg->callback = NULL;
}

/* ========================================================================= */
/* Single-instance initialisation                                            */
/* ========================================================================= */

static EpwmCfg_Status_t initInstance(const EpwmCfg_t *cfg)
{
    const EpwmHw_t *hw;
    EpwmCfg_State_t *st;
    uint32_t base;
    TbCalc_t tb;
    EpwmCfg_Status_t status;
    uint32_t red = 0UL, fed = 0UL;
    uint16_t i;
    bool aqShadowA, aqShadowB;

    if (cfg == NULL)            { return EPWMCFG_ERR_PARAM; }
    if (!cfg->enable)           { return EPWMCFG_OK; }
    if (!validInstance(cfg->instance)) { return EPWMCFG_ERR_PARAM; }

    hw   = &s_hw[cfg->instance - 1U];
    st   = &s_state[cfg->instance - 1U];
    base = hw->base;

    /* ---- Pre-calculations (fail before touching hardware) ------------- */
    status = calcTimebase(&cfg->timeBase, &tb);
    if (status != EPWMCFG_OK) { return status; }

    if (cfg->deadBand.mode != EPWMCFG_DB_OFF)
    {
        /* Dead-band counters run at TBCLK (app note eq. 15-17). */
        red = roundToU32(cfg->deadBand.redNs * 1.0e-9f * (float)tb.tbclkHz);
        fed = roundToU32(cfg->deadBand.fedNs * 1.0e-9f * (float)tb.tbclkHz);
        if ((red > EPWMCFG_DB_COUNT_MAX) || (fed > EPWMCFG_DB_COUNT_MAX))
        {
            return EPWMCFG_ERR_DEADBAND;
        }
    }

    /* ---- Clock + pins -------------------------------------------------- */
    SysCtl_enablePeripheral(hw->clk);
    if (cfg->output.chA.pinConfig != 0UL) { GPIO_setPinConfig(cfg->output.chA.pinConfig); }
    if (cfg->output.chB.pinConfig != 0UL) { GPIO_setPinConfig(cfg->output.chB.pinConfig); }

    /* ---- Time base (section 3.1) -------------------------------------- */
    EPWM_setEmulationMode(base, cfg->timeBase.emulationMode);
    EPWM_setClockPrescaler(base, tb.clkDiv, tb.hsClkDiv);
    EPWM_setTimeBasePeriod(base, tb.tbprd);
    switch (cfg->timeBase.countMode)
    {
        case EPWMCFG_COUNT_UP:
            EPWM_setTimeBaseCounterMode(base, EPWM_COUNTER_MODE_UP);
            break;
        case EPWMCFG_COUNT_DOWN:
            EPWM_setTimeBaseCounterMode(base, EPWM_COUNTER_MODE_DOWN);
            break;
        case EPWMCFG_COUNT_UPDOWN:
        default:
            EPWM_setTimeBaseCounterMode(base, EPWM_COUNTER_MODE_UP_DOWN);
            break;
    }
    EPWM_setTimeBaseCounter(base, 0U);

    /* ---- Sync in / phase (sections 3.2, 3.3) -------------------------- */
    if (cfg->timeBase.syncIn != 0U)
    {
        uint16_t tbphs;
        bool     up;

        if (!validInstance(cfg->timeBase.syncIn) ||
            (cfg->timeBase.syncIn == cfg->instance))
        {
            return EPWMCFG_ERR_PARAM;
        }
        calcPhase(&tb, cfg->timeBase.countMode, cfg->timeBase.phaseDeg, &tbphs, &up);

        EPWM_setSyncInPulseSource(base, syncSourceFor(cfg->timeBase.syncIn));
        EPWM_setPhaseShift(base, tbphs);
        if (cfg->timeBase.countMode == EPWMCFG_COUNT_UPDOWN)
        {
            EPWM_setCountModeAfterSync(base, up ? EPWM_COUNT_MODE_UP_AFTER_SYNC
                                                : EPWM_COUNT_MODE_DOWN_AFTER_SYNC);
        }
        EPWM_enablePhaseShiftLoad(base);
    }
    else
    {
        EPWM_setSyncInPulseSource(base, EPWM_SYNC_IN_PULSE_SRC_DISABLE);
        EPWM_disablePhaseShiftLoad(base);
    }

    /* ---- Sync out ------------------------------------------------------ */
    switch (cfg->timeBase.syncOut)
    {
        case EPWMCFG_SYNCOUT_ZERO:
            EPWM_enableSyncOutPulseSource(base, EPWM_SYNC_OUT_PULSE_ON_CNTR_ZERO);
            break;
        case EPWMCFG_SYNCOUT_CMPB:
            EPWM_enableSyncOutPulseSource(base, EPWM_SYNC_OUT_PULSE_ON_COUNTER_COMPARE_B);
            break;
        case EPWMCFG_SYNCOUT_CMPC:
            EPWM_enableSyncOutPulseSource(base, EPWM_SYNC_OUT_PULSE_ON_COUNTER_COMPARE_C);
            break;
        case EPWMCFG_SYNCOUT_CMPD:
            EPWM_enableSyncOutPulseSource(base, EPWM_SYNC_OUT_PULSE_ON_COUNTER_COMPARE_D);
            break;
        case EPWMCFG_SYNCOUT_SOFTWARE:
            EPWM_enableSyncOutPulseSource(base, EPWM_SYNC_OUT_PULSE_ON_SOFTWARE);
            break;
        case EPWMCFG_SYNCOUT_NONE:
        default:
            break;
    }

    /* ---- Global load (section 9) - BEFORE AQ/CC, see C2000Ware<=4.01 note */
    aqShadowA = cfg->globalLoad.enable && ((cfg->globalLoad.registerMask & EPWMCFG_GL_AQCTLA) != 0U);
    aqShadowB = cfg->globalLoad.enable && ((cfg->globalLoad.registerMask & EPWMCFG_GL_AQCTLB) != 0U);

    if (cfg->globalLoad.enable)
    {
        EPWM_enableGlobalLoad(base);
        EPWM_setGlobalLoadTrigger(base, cfg->globalLoad.trigger);
        for (i = 0U; i < (sizeof(s_glMap) / sizeof(s_glMap[0])); i++)
        {
            if ((cfg->globalLoad.registerMask & s_glMap[i].flag) != 0U)
            {
                EPWM_enableGlobalLoadRegisters(base, s_glMap[i].reg);
            }
        }
        if (cfg->globalLoad.oneShot)
        {
            EPWM_enableGlobalLoadOneShotMode(base);
        }
        if (cfg->globalLoad.linkMaster != 0U)
        {
            if (!validInstance(cfg->globalLoad.linkMaster) ||
                (cfg->globalLoad.linkMaster == cfg->instance))
            {
                return EPWMCFG_ERR_PARAM;
            }
            EPWM_setupEPWMLinks(base, linkFor(cfg->globalLoad.linkMaster), EPWM_LINK_GLDCTL2);
        }
    }
    else
    {
        EPWM_disableGlobalLoad(base);
    }

    /* ---- Counter compare (section 4.1) --------------------------------- */
    EPWM_setCounterCompareShadowLoadMode(base, EPWM_COUNTER_COMPARE_A, cfg->output.cmpLoadMode);
    EPWM_setCounterCompareShadowLoadMode(base, EPWM_COUNTER_COMPARE_B, cfg->output.cmpLoadMode);
    EPWM_setCounterCompareValue(base, EPWM_COUNTER_COMPARE_A,
        calcCmp(cfg->timeBase.countMode, tb.tbprd, cfg->output.chA.dutyPct));
    EPWM_setCounterCompareValue(base, EPWM_COUNTER_COMPARE_B,
        calcCmp(cfg->timeBase.countMode, tb.tbprd, cfg->output.chB.dutyPct));

    /* ---- Action qualifier --------------------------------------------- */
    if (aqShadowA)
    {
        EPWM_enableActionQualifierShadowLoadMode(base, EPWM_ACTION_QUALIFIER_A);
        EPWM_setActionQualifierShadowLoadMode(base, EPWM_ACTION_QUALIFIER_A, cfg->output.aqLoadMode);
    }
    if (aqShadowB)
    {
        EPWM_enableActionQualifierShadowLoadMode(base, EPWM_ACTION_QUALIFIER_B);
        EPWM_setActionQualifierShadowLoadMode(base, EPWM_ACTION_QUALIFIER_B, cfg->output.aqLoadMode);
    }
    if (cfg->output.chA.enable)
    {
        programAq(base, true, cfg->timeBase.countMode, cfg->output.chA.polarity);
    }
    if (cfg->output.chB.enable)
    {
        programAq(base, false, cfg->timeBase.countMode, cfg->output.chB.polarity);
    }

    /* ---- Dead-band (section 5) ---------------------------------------- */
    if (cfg->deadBand.mode != EPWMCFG_DB_OFF)
    {
        uint16_t redPol, fedPol;

        switch (cfg->deadBand.mode)
        {
            case EPWMCFG_DB_ACTIVE_HIGH:
                redPol = EPWM_DB_POLARITY_ACTIVE_HIGH; fedPol = EPWM_DB_POLARITY_ACTIVE_HIGH; break;
            case EPWMCFG_DB_ACTIVE_LOW:
                redPol = EPWM_DB_POLARITY_ACTIVE_LOW;  fedPol = EPWM_DB_POLARITY_ACTIVE_LOW;  break;
            case EPWMCFG_DB_ACTIVE_LOW_COMPLEMENTARY:
                redPol = EPWM_DB_POLARITY_ACTIVE_LOW;  fedPol = EPWM_DB_POLARITY_ACTIVE_HIGH; break;
            case EPWMCFG_DB_ACTIVE_HIGH_COMPLEMENTARY:
            default:
                redPol = EPWM_DB_POLARITY_ACTIVE_HIGH; fedPol = EPWM_DB_POLARITY_ACTIVE_LOW;  break;
        }

        /* Both delay blocks take ePWMA as their source (S4 = S5 = ePWMA). */
        EPWM_setRisingEdgeDeadBandDelayInput(base, EPWM_DB_INPUT_EPWMA);
        EPWM_setFallingEdgeDeadBandDelayInput(base, EPWM_DB_INPUT_EPWMA);
        EPWM_setDeadBandDelayPolarity(base, EPWM_DB_RED, redPol);
        EPWM_setDeadBandDelayPolarity(base, EPWM_DB_FED, fedPol);
        EPWM_setDeadBandDelayMode(base, EPWM_DB_RED, true);
        EPWM_setRisingEdgeDelayCount(base, (uint16_t)red);
        EPWM_setDeadBandDelayMode(base, EPWM_DB_FED, true);
        EPWM_setFallingEdgeDelayCount(base, (uint16_t)fed);
        EPWM_setDeadBandOutputSwapMode(base, EPWM_DB_OUTPUT_A, cfg->deadBand.swapOutputs);
        EPWM_setDeadBandOutputSwapMode(base, EPWM_DB_OUTPUT_B, cfg->deadBand.swapOutputs);
    }
    else
    {
        EPWM_setDeadBandDelayMode(base, EPWM_DB_RED, false);
        EPWM_setDeadBandDelayMode(base, EPWM_DB_FED, false);
    }

    /* ---- Trip zone + digital compare (section 7) ----------------------- */
    st->tzAutoClearCbc = cfg->trip.autoClearCbcInIsr;
    st->tzAutoClearOst = cfg->trip.autoClearOstInIsr;

    if (cfg->trip.enable)
    {
        uint16_t tzInt = 0U;

        if (cfg->trip.dcEnable)
        {
            EPWM_selectDigitalCompareTripInput(base, cfg->trip.dcTripInput, cfg->trip.dcType);
            EPWM_setTripZoneDigitalCompareEventCondition(base, cfg->trip.dcOutput,
                                                         cfg->trip.dcCondition);
        }
        EPWM_setTripZoneAction(base, EPWM_TZ_ACTION_EVENT_TZA, cfg->trip.actionA);
        EPWM_setTripZoneAction(base, EPWM_TZ_ACTION_EVENT_TZB, cfg->trip.actionB);
        EPWM_selectCycleByCycleTripZoneClearEvent(base, cfg->trip.cbcClearEvent);

        if ((cfg->trip.cbcSignals | cfg->trip.oneShotSignals) != 0U)
        {
            EPWM_enableTripZoneSignals(base, cfg->trip.cbcSignals | cfg->trip.oneShotSignals);
        }
        if (cfg->trip.cbcInterrupt)     { tzInt |= EPWM_TZ_INTERRUPT_CBC; }
        if (cfg->trip.oneShotInterrupt) { tzInt |= EPWM_TZ_INTERRUPT_OST; }
        if (tzInt != 0U)
        {
            EPWM_enableTripZoneInterrupt(base, tzInt);
            if (cfg->trip.registerIsr)
            {
                Interrupt_register(hw->intTz, hw->isrTz);
                Interrupt_enable(hw->intTz);
            }
        }
    }

    /* ---- Event trigger (section 8) ------------------------------------- */
    if (cfg->eventTrig.intEnable)
    {
        EPWM_setInterruptSource(base, cfg->eventTrig.intSource);
        EPWM_setInterruptEventCount(base, cfg->eventTrig.intEventCount);
        EPWM_enableInterrupt(base);
        if (cfg->eventTrig.registerIsr)
        {
            Interrupt_register(hw->intPwm, hw->isrPwm);
            Interrupt_enable(hw->intPwm);
        }
    }
    if (cfg->eventTrig.socAEnable)
    {
        EPWM_setADCTriggerSource(base, EPWM_SOC_A, cfg->eventTrig.socASource);
        EPWM_setADCTriggerEventPrescale(base, EPWM_SOC_A, cfg->eventTrig.socAEventCount);
        EPWM_enableADCTrigger(base, EPWM_SOC_A);
    }
    if (cfg->eventTrig.socBEnable)
    {
        EPWM_setADCTriggerSource(base, EPWM_SOC_B, cfg->eventTrig.socBSource);
        EPWM_setADCTriggerEventPrescale(base, EPWM_SOC_B, cfg->eventTrig.socBEventCount);
        EPWM_enableADCTrigger(base, EPWM_SOC_B);
    }

    /* ---- Linking TBPRD / CMPx to a master (section 9.2) ---------------- */
    if (cfg->link.master != 0U)
    {
        EPWM_CurrentLink lnk;

        if (!validInstance(cfg->link.master) || (cfg->link.master == cfg->instance))
        {
            return EPWMCFG_ERR_PARAM;
        }
        lnk = linkFor(cfg->link.master);
        if ((cfg->link.mask & EPWMCFG_LINK_TBPRD) != 0U) { EPWM_setupEPWMLinks(base, lnk, EPWM_LINK_TBPRD); }
        if ((cfg->link.mask & EPWMCFG_LINK_CMPA)  != 0U) { EPWM_setupEPWMLinks(base, lnk, EPWM_LINK_COMP_A); }
        if ((cfg->link.mask & EPWMCFG_LINK_CMPB)  != 0U) { EPWM_setupEPWMLinks(base, lnk, EPWM_LINK_COMP_B); }
        if ((cfg->link.mask & EPWMCFG_LINK_CMPC)  != 0U) { EPWM_setupEPWMLinks(base, lnk, EPWM_LINK_COMP_C); }
        if ((cfg->link.mask & EPWMCFG_LINK_CMPD)  != 0U) { EPWM_setupEPWMLinks(base, lnk, EPWM_LINK_COMP_D); }
    }

    /* ---- Record runtime state ------------------------------------------ */
    st->configured   = true;
    st->base         = base;
    st->epwmClkHz    = (cfg->timeBase.epwmClkHz != 0UL) ? cfg->timeBase.epwmClkHz
                                                        : EPWMCFG_EPWMCLK_HZ;
    st->tbclkHz      = tb.tbclkHz;
    st->tbprd        = tb.tbprd;
    st->clkDiv       = tb.clkDiv;
    st->hsClkDiv     = tb.hsClkDiv;
    st->actualFreqHz = tb.actualHz;
    st->countMode    = cfg->timeBase.countMode;
    st->dutyAPct     = clampPct(cfg->output.chA.dutyPct);
    st->dutyBPct     = clampPct(cfg->output.chB.dutyPct);
    st->chAEnabled   = cfg->output.chA.enable;
    st->chBEnabled   = cfg->output.chB.enable;
    st->glMaster     = cfg->globalLoad.enable ? cfg->globalLoad.linkMaster : 0U;
    st->callback     = cfg->callback;
    /* Arm the first one-shot load only for latch owners, and only after every
     * instance (and therefore every GLDCTL2 link) has been configured. */
    st->armOneShot   = cfg->globalLoad.enable && cfg->globalLoad.oneShot &&
                       (cfg->globalLoad.linkMaster == 0U);
    return EPWMCFG_OK;
}

/* Second pass: push the initial shadow values into the active registers. */
static void armPendingOneShots(void)
{
    uint8_t i;
    for (i = 0U; i < (uint8_t)EPWMCFG_NUM_HW; i++)
    {
        if (s_state[i].armOneShot)
        {
            EPWM_setGlobalLoadOneShotLatch(s_hw[i].base);
            s_state[i].armOneShot = false;
        }
    }
}

/* ========================================================================= */
/* Multi-instance init                                                       */
/* ========================================================================= */

EpwmCfg_Status_t EpwmCfg_initNoGate(const EpwmCfg_t *cfgs, uint8_t count)
{
    uint8_t i;
    EpwmCfg_Status_t st = EPWMCFG_OK;

    if ((cfgs == NULL) && (count != 0U)) { return EPWMCFG_ERR_PARAM; }

    for (i = 0U; i < count; i++)
    {
        st = initInstance(&cfgs[i]);
        if (st != EPWMCFG_OK) { return st; }
    }
    armPendingOneShots();
    return EPWMCFG_OK;
}

EpwmCfg_Status_t EpwmCfg_init(const EpwmCfg_t *cfgs, uint8_t count)
{
    EpwmCfg_Status_t st;

    /* Stop all time-bases so every ePWM starts from a common point. */
    SysCtl_disablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);
    st = EpwmCfg_initNoGate(cfgs, count);
    SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);
    return st;
}

static uint8_t resolveFirst(uint8_t v, uint8_t inst, uint8_t first)
{
    if (v == EPWMCFG_USE_FIRST) { return (inst == first) ? 0U : first; }
    return v;
}

EpwmCfg_Status_t EpwmCfg_initRange(const EpwmCfg_t *tmpl, uint8_t first,
                                   uint8_t last, float phaseStepDeg)
{
    uint8_t n;
    EpwmCfg_Status_t st = EPWMCFG_OK;

    if ((tmpl == NULL) || !validInstance(first) || !validInstance(last) || (first > last))
    {
        return EPWMCFG_ERR_PARAM;
    }

    SysCtl_disablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);
    for (n = first; n <= last; n++)
    {
        EpwmCfg_t c = *tmpl;

        c.instance = n;
        c.enable   = true;
        c.timeBase.syncIn          = resolveFirst(tmpl->timeBase.syncIn, n, first);
        c.link.master              = resolveFirst(tmpl->link.master, n, first);
        c.globalLoad.linkMaster    = resolveFirst(tmpl->globalLoad.linkMaster, n, first);
        c.timeBase.phaseDeg        = (float)(n - first) * phaseStepDeg;
        c.output.chA.pinConfig     = 0UL;
        c.output.chB.pinConfig     = 0UL;

        st = initInstance(&c);
        if (st != EPWMCFG_OK) { break; }
    }
    if (st == EPWMCFG_OK) { armPendingOneShots(); }
    SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);
    return st;
}

/* ========================================================================= */
/* Runtime updates                                                           */
/* ========================================================================= */

EpwmCfg_Status_t EpwmCfg_setDuty(uint8_t instance, float dutyAPct, float dutyBPct)
{
    EpwmCfg_State_t *st;

    if (!validInstance(instance) || !s_state[instance - 1U].configured)
    {
        return EPWMCFG_ERR_PARAM;
    }
    st = &s_state[instance - 1U];

    st->dutyAPct = clampPct(dutyAPct);
    st->dutyBPct = clampPct(dutyBPct);
    EPWM_setCounterCompareValue(st->base, EPWM_COUNTER_COMPARE_A,
                                calcCmp(st->countMode, st->tbprd, st->dutyAPct));
    EPWM_setCounterCompareValue(st->base, EPWM_COUNTER_COMPARE_B,
                                calcCmp(st->countMode, st->tbprd, st->dutyBPct));
    return EPWMCFG_OK;
}

EpwmCfg_Status_t EpwmCfg_setFrequency(uint8_t instance, float freqHz)
{
    EpwmCfg_State_t *st;
    TbCalc_t tb;

    if (!validInstance(instance) || !s_state[instance - 1U].configured || !(freqHz > 0.0f))
    {
        return EPWMCFG_ERR_PARAM;
    }
    st = &s_state[instance - 1U];

    if (!tryDividers(st->epwmClkHz, freqHz, st->countMode, st->clkDiv, st->hsClkDiv, &tb))
    {
        return EPWMCFG_ERR_FREQ;
    }
    st->tbprd        = tb.tbprd;
    st->actualFreqHz = tb.actualHz;
    EPWM_setTimeBasePeriod(st->base, tb.tbprd);
    return EpwmCfg_setDuty(instance, st->dutyAPct, st->dutyBPct);
}

EpwmCfg_Status_t EpwmCfg_setPolarity(uint8_t instance, EpwmCfg_Polarity_t polA,
                                     EpwmCfg_Polarity_t polB)
{
    EpwmCfg_State_t *st;

    if (!validInstance(instance) || !s_state[instance - 1U].configured)
    {
        return EPWMCFG_ERR_PARAM;
    }
    st = &s_state[instance - 1U];

    if (st->chAEnabled) { programAq(st->base, true,  st->countMode, polA); }
    if (st->chBEnabled) { programAq(st->base, false, st->countMode, polB); }
    return EPWMCFG_OK;
}

void EpwmCfg_requestOneShotLoad(uint8_t instance)
{
    uint8_t owner;

    if (!validInstance(instance)) { return; }
    owner = (s_state[instance - 1U].glMaster != 0U) ? s_state[instance - 1U].glMaster
                                                     : instance;
    EPWM_setGlobalLoadOneShotLatch(s_hw[owner - 1U].base);
}

void EpwmCfg_clearTrip(uint8_t instance, bool clearCbc, bool clearOst)
{
    uint16_t flags = EPWM_TZ_INTERRUPT;

    if (!validInstance(instance)) { return; }
    if (clearCbc) { flags |= EPWM_TZ_FLAG_CBC; }
    if (clearOst) { flags |= EPWM_TZ_FLAG_OST; }
    EPWM_clearTripZoneFlag(s_hw[instance - 1U].base, flags);
}

uint32_t EpwmCfg_getBase(uint8_t instance)
{
    return validInstance(instance) ? s_hw[instance - 1U].base : 0UL;
}

const EpwmCfg_State_t *EpwmCfg_getState(uint8_t instance)
{
    return validInstance(instance) ? &s_state[instance - 1U] : (const EpwmCfg_State_t *)0;
}

/* ========================================================================= */
/* Optional trip-source routing helpers (section 7.1 / 7.2)                  */
/* ========================================================================= */
#if EPWMCFG_ENABLE_TRIP_ROUTING_HELPERS

void EpwmCfg_configCmpssHighTrip(uint32_t cmpssBase, uint16_t dacValue,
                                 XBAR_TripNum trip, XBAR_EPWMMuxConfig muxCfg,
                                 XBAR_Muxes mux)
{
    /* Negative input = internal DAC; DACOUT = dacValue * VDDA / 4096 (eq. 22) */
    CMPSS_configHighComparator(cmpssBase, CMPSS_INSRC_DAC);
    CMPSS_configDAC(cmpssBase, CMPSS_DACVAL_SYSCLK | CMPSS_DACREF_VDDA | CMPSS_DACSRC_SHDW);
    CMPSS_setDACValueHigh(cmpssBase, dacValue);
    CMPSS_configFilterHigh(cmpssBase, 0U, 1U, 1U);
    CMPSS_configOutputsHigh(cmpssBase, CMPSS_TRIPOUT_ASYNC_COMP | CMPSS_TRIP_ASYNC_COMP);
    CMPSS_setHysteresis(cmpssBase, 0U);
    CMPSS_enableModule(cmpssBase);
    DEVICE_DELAY_US(500);                       /* DAC power-up */

    /* CMPSS has no direct path to the TZ submodule: go via ePWM X-BAR + DC. */
    XBAR_setEPWMMuxConfig(trip, muxCfg);
    XBAR_enableEPWMMux(trip, mux);
}

void EpwmCfg_configGpioTripInput(uint32_t gpio, XBAR_InputNum input)
{
    GPIO_setDirectionMode(gpio, GPIO_DIR_MODE_IN);
    GPIO_setPadConfig(gpio, GPIO_PIN_TYPE_STD);
    GPIO_setQualificationMode(gpio, GPIO_QUAL_SYNC);
    XBAR_setInputPin(INPUTXBAR_BASE, input, (uint16_t)gpio);
    XBAR_lockInput(INPUTXBAR_BASE, input);
}

#endif /* EPWMCFG_ENABLE_TRIP_ROUTING_HELPERS */
