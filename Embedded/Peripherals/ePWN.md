# Enhanced Pulse Width Modulator (ePWM)
**See Application Note C2000 ePWM Developer's Guide - Texas Instruments**
---

Basics:
- Essentially a power DAC
- Used to generate complex pulse width waveforms with minimal CPU overhead

Contains the following submodules
* Time Base (TB)
* Counter Compare (CC)
* Action Qualifier (AQ)
* Dead-Band Generator (DB)
* PWM Chopper (PC)
* Trip Zone (TZ)
* Event Trigger (ET)
* Digital Compare (DC)

<figure>
    <img src="EPWM_Images/ePWM_BD.png" alt="ePWM Block Diagram", width="700px", height=auto>
    <figcaption>Fig.1 - ePWM Block Diagram</figcaption>
</figure>

## 1. Application Example

**<u>Use-Case</u>**
* Output frequency 400kHz for EPWM1/2/3
* Phase shift of 120 for EPWM2 with respect to EPWM1
* Phase shift of 240 for EPWM3 with respect to EPWM1
* Duty cycle of 45% for EPWM1/2/3
* 200 nsec rising/falling edge delay for EPWM1/2/3

## 2. SysConfig

Used within C2000 devices to auto-configure ePWM modules along with other required components. ePWM is seperated into it's own submodules, containing a global load and HRPWM grouping.

'Global Parameters' section is used to enable information/warnings/code generation effects.

**Note:** By default SysConfig only generates predefined code along with any setting not in the default state. This can be changed in the Global Parameters section.

## 3. Time-Base (TB) Submodule

### 3.1 Frequency Settings
Utilized to setup the ePWM modules' frequency. Each ePWM module has a time-base counter (TBCTR) that operates under three modes: UP, DOWN, and UP-DOWN. PWM frequency ($F_{PWM}$) is controled by the time-base period (TBPRD) register and the mode of the TBCTR.

For Up or Down Count Modes:
$$T_{PWM}=(TBPRD+1)T_{TBCLK}$$

For Up-Down Count Modes:
$$T_{PWM}=2*TBPRD*T_{TBCLK}$$

* $T_{PWM}$ is the period of PWM events
* $T_{TBCLK}$ is the period of the time-base clock
* TBCLK is prescaled version of the ePWM clock (EPWMCLK)
* EPWMCLK determines the rate at which the time-base counter increments and decrements (Maximum value defined in device-specific datasheet)
  * Usually same as SYSCLK but not always
* EPWMCLKDIV is clock devider (CLKDIV) which reduces frequency of EPWMCLK
* HSPCLKDIV is the high-speed clock divider

### 3.1A Application example

Select up-down count mode to provide more configurability options (due to symmetry of counte mode)

1. $T_{PWM}=\frac{1}{400k}=2.5\mu S$
2. $TBCLK=\frac{EPWMCLK}{HSPCLKDIV*CLKDIV}$
   1. How our use-case both HSPCLKDIV and CLKDIV = 1, and EPWMCLK is 100MHz
   2. $TBCLK=\frac{100M}{1*1}=100MHz$
   3. $T_{TBCLK}=\frac{1}{TBCLK}=\frac{1}{100M}=10nsec$
3. $TBPRD=\frac{T_{PWM}}{2*T_{TBCLK}}$
   1. $TBPRD=\frac{T_{PWM}}{2*T_{TBCLK}} \rarr \frac{2.5\mu sec}{2*10n sec}=125$

<figure>
    <img src="EPWM_Images/Fig3-1.png" alt="ePWM TB settings", width="700px", height=auto>
    <figcaption>Fig.3 - ePWM Time Base: Setting TBPRD and Count Mode</figcaption>
</figure>

This results int eh following code:
```c
// EPWM1 (the code is the same for EPWM2 and EPWM3, except for the base address)
EPWM_setClockPrescaler(myEPWM1_BASE, EPWM_CLOCK_DIVIDER_1, EPWM_HSCLOCK_DIVIDER_1);
EPWM_setTimeBasePeriod(myEPWM1_BASE, 125);
EPWM_setTimeBaseCounterMode(myEPWM1_BASE, EPWM_COUNTER_MODE_UP_DOWN);
```

### 3.2 Phase Shifting

This section describes applying a phase shift between EPWM1, EPWM2, and EPWM3. This is also handled through the TB submodule. The time-base phase shift (TBPHS) value determines the seperation in timing between the diffierent EPWM modules FROM EPWM1. It follows the relation:

$$TBPHS = \frac{TBPRD *\text{Desired Phase Degree}}{360^{\circ}}$$

EPWM1:
Sources are synced to EPWM1 so there is no phase shift value for EPWM1.

EPWM2: Need $120^\circ$ phase shift for L2 on a three phase system.
$$TBPHS = \frac{125*120^\circ}{360^\circ}=42$$

EPWM3: Need $240^\circ$ phase shift for L2 on a three phase system.
$$TBPHS = \frac{125*240^\circ}{360^\circ}=83$$

### 3.3 Synchronization Scheme

After time-base phase shift values are known, you can set up synchronization between all three EPWM modules. ePWM type-4 modules have 2 different synch schemes but this will focus on the latest one. See the following figure.

<figure>
    <img src="EPWM_Images/Fig3-2.png" alt="ePWM Synchronization Scheme", width="700px", height=auto>
    <figcaption>Fig.3-2  - Synchronization Scheme across EPWM modules (latest type-4 version)</figcaption>
</figure>

Figure 3.2 Terms (Each ePWM module contains the following):
* SYNCHIN - Synchronization input
* SYNCO - Synchronization output
* SYNCPER - Peripheral synchronization output

SYNCO drives the sync chain, and since EPWM1 is the sync source we must disable sync-in and for it's pulse it can be defined as zero event as shown in the figure below.

<figure>
    <img src="EPWM_Images/Fig3-3.png" alt="ePWM Synchronization Scheme of EPWM1", width="700px", height=auto>
    <figcaption>Fig.3-3  - Synchronization Options for Source EPWM</figcaption>
</figure>

Representative code:
```c
EPWM_enableSyncOutPulseSource(myEPWM1_BASE, EPWM_SYNC_OUT_PULSE_ON_CNTR_ZERO);
```

For both recieving EPWM2 and EPWM3 the SYNCIN comes from the EPWM1's SYNCO. SYNCO occures whenever the TB counter is equal to zero so that both EPWM2 and 3 recieve the SYNCO signal from EPWM1. Hence the options "Counter zero event generates EPWM sync-out pulse."

<figure>
    <img src="EPWM_Images/Fig3-4.png" alt="ePWM Synchronization Scheme of EPWM2", width="700px", height=auto>
    <figcaption>Fig.3-3  - Synchronization Options for reciever EPWM2</figcaption>
</figure>

Representative code for recievers EPWM2 and 3:
```c
// EPWM 2
EPWM_enablePhaseShiftLoad(myEPWM2_BASE);
EPWM_setPhaseShift(myEPWM2_BASE, 42);
EPWM_setSyncInPulseSource(myEPWM2_BASE, EPWM_SYNC_IN_PULSE_SRC_SYNCOUT_EPWM1);
EPWM_enableSyncOutPulseSource(myEPWM2_BASE, EPWM_SYNC_OUT_PULSE_ON_CNTR_ZERO);
// EPWM 3
EPWM_enablePhaseShiftLoad(myEPWM3_BASE);
EPWM_setPhaseShift(myEPWM3_BASE, 83);
EPWM_setSyncInPulseSource(myEPWM3_BASE, EPWM_SYNC_IN_PULSE_SRC_SYNCOUT_EPWM1);
EPWM_enableSyncOutPulseSource(myEPWM3_BASE, EPWM_SYNC_OUT_PULSE_ON_CNTR_ZERO);
```

## 4. Counter-Compare (CC) and Action-Qualifier (AQ) Submodules

### 4.1 Duty Cycle

Duty cycle of each ePWM is based on counter-compare (CC) values, and the actions taken whenever there is a CC match. As TB constantly incriments or decrements it constantly checks for three things:
1. Zero
2. Counter Compare
3. Period Match

If there is a match then the ePWM outputs can be programmed to go low (clear) or high (set), toggle, or nothing. These settings of actions are known as the action qualifier event. Configuration settings are shown in Figure 4.1. For our application the following can be true:

For EPWMxA:
* CMPA UP -> Set
* CMPA DOWN -> Clear

For EPWMxA:
* CMPA UP -> Set
* CMPA DOWN -> Clear

<figure>
    <img src="EPWM_Images/Fig4-1.png" alt="ePWM action qualifier", width="700px", height=auto>
    <figcaption>Fig.4-1  - Configuration of Action-Qualifier Global Load and Output Events</figcaption>
</figure>

In order to get the initial desired duty cycle, you must determine what value to set for CMPA and CMPB (Counter Compare A/B). It is done through the following steps:
1. Determine TB total counter counts in one period: $(2*TBPRD) =(2*125)=250$
2. Determine time waveform is "ON": $2*(TBPRD-CMPA)$ for output A and $2*(TBPRD-CMPB)$ for output B
3. Set CMPA/B: $(2*TBPRD)*D=2*(TBPRD-CMPA)$
   1. $CMPA/B = TBPRD(1-D) = TBPRD*D'$

For our example $CMPA=125(1-0.45) \approx 69$


<figure>
    <img src="EPWM_Images/Fig4-2.png" alt="ePWM counter-compare", width="700px", height=auto>
    <figcaption>Fig.4-2  - Counter Compare Value Settings</figcaption>
</figure>

Representative code for SysConfig CC and AQ:
```c
// EPWM 1
EPWM_setCounterCompareValue(myEPWM1_BASE, EPWM_COUNTER_COMPARE_A, 69);
EPWM_enableGlobalLoadRegisters(myEPWM1_BASE, EPWM_GL_REGISTER_CMPA_CMPAHR);
EPWM_setCounterCompareValue(myEPWM1_BASE, EPWM_COUNTER_COMPARE_B, 69);
EPWM_enableGlobalLoadRegisters(myEPWM1_BASE, EPWM_GL_REGISTER_CMPB_CMPBHR);
// EPWM 2
EPWM_setCounterCompareValue(myEPWM2_BASE, EPWM_COUNTER_COMPARE_A, 69);
EPWM_enableGlobalLoadRegisters(myEPWM2_BASE, EPWM_GL_REGISTER_CMPA_CMPAHR);
EPWM_setupEPWMLinks(myEPWM2_BASE, EPWM_LINK_WITH_EPWM_1, EPWM_LINK_COMP_A);
EPWM_setCounterCompareValue(myEPWM2_BASE, EPWM_COUNTER_COMPARE_B, 69);
EPWM_enableGlobalLoadRegisters(myEPWM2_BASE, EPWM_GL_REGISTER_CMPB_CMPBHR);
EPWM_setupEPWMLinks(myEPWM2_BASE, EPWM_LINK_WITH_EPWM_1, EPWM_LINK_COMP_B);
// EPWM 3
EPWM_setCounterCompareValue(myEPWM3_BASE, EPWM_COUNTER_COMPARE_A, 69);
EPWM_enableGlobalLoadRegisters(myEPWM3_BASE, EPWM_GL_REGISTER_CMPA_CMPAHR);
EPWM_setupEPWMLinks(myEPWM3_BASE, EPWM_LINK_WITH_EPWM_1, EPWM_LINK_COMP_A);
EPWM_setCounterCompareValue(myEPWM3_BASE, EPWM_COUNTER_COMPARE_B, 69);
EPWM_enableGlobalLoadRegisters(myEPWM3_BASE, EPWM_GL_REGISTER_CMPB_CMPBHR);
EPWM_setupEPWMLinks(myEPWM3_BASE, EPWM_LINK_WITH_EPWM_1, EPWM_LINK_COMP_B);
```

## 5. Deadband (DB) Submodules

### 5.1 Setting up Signal Pairs

For most 3-phase systems all three ePWM modules need active high complemenatary signals. Meaning all ePWMxA containg a rising edge delay (RED) and ePWMB has the same source signal as A, but inverted into a falling edge delay (FED) instead of a RED as shown in figure 5-1. The application and deadband submodule allows the application of the scheme found in Figure 5-2 to operate.

<figure>
    <img src="EPWM_Images/Fig5-1.png" alt="Active High Signal Pairs", width="700px", height=auto>
    <figcaption>Fig.5-1  - Active High Complementary Signal Pairs</figcaption>
</figure>

Figure 5-2 gives a visual representation of the deadband submodule. It is essentially a set of switches grouped as following:
* S4 and S5 decide what source signal is for the submodule (ePWMA or B)
  * Our application wants same source signal so both switches go to ePWMA input
* S8 decides which of the outputs will have what kind of edge to them (RED, FED, both)
  * Only one channel can have both RED and FED

<figure>
    <img src="EPWM_Images/Fig5-2.png" alt="Active High Signal Pairs", width="700px", height=auto>
    <figcaption>Fig.5-2  - Configuration Options for Deadband Submodule</figcaption>
</figure>

Our 3-phase system ePWMA will have RED and ePWMB will have FED so the switch is set to zero condition. SinceePWMB is inverted S3 - in 1 position, S2 in 0 position. S0 and S1 set to 1 since deadband module is in use. We will not swap outputs for S7 and S6 are left as is. See Figure 5-3 for this configuration.

When you press the 'SETUP THE DEAD-BAND MODULE' the SysConfig tool automatically sets up the module in the correct way to achieve high complmentary pairs. However it is still required to calculate the dead-band rising edge delay (DBRED) and dead-band falling edge delay (DBFED) through the following formulas:

$$RED=DBRED*T_{TBCLK} \rarr DBRED=\frac{RED}{T_{TBCLK}}$$

For our application $DBRED=\frac{200nsec}{10nsec}=20$

<figure>
    <img src="EPWM_Images/Fig5-3.png" alt="Active High Signal Deadband example", width="700px", height=auto>
    <figcaption>Fig.5-3  - ePWM Deadband: Active High Complementary</figcaption>
</figure>

Representative code for SysConfig CC and AQ:
```c
// EPWM 1 (the code is the same for EPWM2 and EPWM3, except for the base address)
EPWM_setDeadBandDelayPolarity(myEPWM1_BASE, EPWM_DB_FED, EPWM_DB_POLARITY_ACTIVE_LOW);
EPWM_setDeadBandDelayMode(myEPWM1_BASE, EPWM_DB_RED, true);
EPWM_setRisingEdgeDelayCount(myEPWM1_BASE, 20);
EPWM_setDeadBandDelayMode(myEPWM1_BASE, EPWM_DB_FED, true);
EPWM_setFallingEdgeDelayCount(myEPWM1_BASE, 20);
```
## 6. Verifying the output

Purpose of this section is verification of initial ePWM settings for duty cycle, dead-band time, and phase-shift.

### 6.1 Checking Duty Cycle and Dead-Time Insertion

$$\text{Time for one count of the TBCTR}=\frac{T_{PWM}}{TBPRD*2}$$
$$\text{Duty Cycle}=\frac{\text{ON Time}}{\text{ON Time} + \text{OFF Time}}$$
$$\text{Duty Cycle}=\frac{(TBPRD-(CMPA+DBRED))+(TBPRD-CMPA)}{TBPRD*2}$$

For our example:
* $T_{PWM}=2.5\mu sec$
* $F_{PWM}=400kHz$
* TPBRD = 125 (Counts from 0 up to 125 then back down to 0 - up-down mode)
* TPBRD_TOTAL = 250 (i.e 2* TPBRD since it counts UP and DOWN)

Therefore we can say a single count happens every $\frac{T_{PWM}}{TBPRD*2}=\frac{2.5\mu sec}{250}=10 nsec$.

* CMPA/B=69
* DBRED && DBFED are 20, i.e 200nsec.

There fore the output of ePWMA does not go high undetil 89 since there are 20 counts of dead-time insterted on rising edge. Therefore:$\text{Duty Cycle}=\frac{(125-(20+69))+(125-69)}{125*2}=\frac{92}{250}=36.8\%$

### 6.2 Checking the Phase Shift Applied

The additional delays should be mirrored across all phases, however there are some delays that need to be accounted for on account of synchronization timing. The delay from the internal synchronization source module to a synchronizaition recieve module is given by $2 x \text{ EPWMCLK}$ if TBCLK=EPWMCLK.

Every time EPWM1's TBCTR=0, a synchronization pulse is generated where TBCNR_A and TBCNR_B = TBPHS register +2 because of the delay in internal synchronization. So EPWM2's 42 (42\*10nsec=420nsec) delay is actually (420 + 2\*10nsec=440) 440ns.

## 7. Trip-Zone (TZ) and Digital Compare (DC) Submodules

### 7.1 Drive Output Low for an ePWM Cycle Upon Trip Condition Set Through CMPSS

Cycle-by-cucle (CBC) trip is used for current limity operations. When a CBC is detected, their trip-zone (TZ) submodule drived EPWMxA and EPWMxB to a prespecified state. Causing their outputs to go back to their pre-trip state at the next ZRO, PRD, or ZRO/PRD events.

The CBC trip on EPWM2 is generated by the tripping of the comparator subsystem (CMPSS). CMPSS contains analog comparators with inputs A and B.
* IF V(A) > V(B) THEN VOUT=Positive
* IF V(A) < V(B) THEN VOUT=Negative

V(A) represents the state that is measured against to determine what state the system is in. V(B) or the negative imput to the CMPSS comes from the reference DAC on the device. For this application 25000 will be written to the DACVALA (up to 4096) that drives the negative terminal.

Ideal output of reference for 12-bit DAC:
$$DACOUT=\frac{DACVALA*DACREF}{4096}$$

Assuming a reference of 3.3V for the DAC and 2500 for the value delievered to the negative terminal: $DACOUT=\frac{2500*3.3}{4096}=2.01V$. Meaning whatever voltage is applied to the positive input, if it exceeds 2V the trip signal is asserted. The configuration for this is shown in Figure 7.3.

**Note(s):**
- The comparator in this circuit is usually shared with other analog functionality. I.e. it will connected to a pin such as in some devices where CMPIN1P is shared with ADCINA2 as shown in Figure 7-2.
- External signal applied to positive input of comparator needs to be a minimum of 3*TBCLK for the signal to be properly detected and cause a trip condition.

<figure>
    <img src="EPWM_Images/Fig7-2.png" alt="Comparator Pins", width="700px", height=auto>
    <figcaption>Figure 7-2  - Comparator Pins Example</figcaption>
</figure>

<figure>
    <img src="EPWM_Images/Fig7-3.png" alt="CMPSS configurations", width="700px", height=auto>
    <figcaption>Figure 7-3  - CMPSS Configuration Example </figcaption>
</figure>

Here is the code generated from SysConfig for the CMPSS configuration:

```c
void CMPSS_init(){
    // myCMPSS1 initialization
    // Sets the configuration for the high comparator.
    CMPSS_configHighComparator(myCMPSS1_BASE,(CMPSS_INSRC_DAC));
    // Sets the configuration for the high comparator.
    CMPSS_configLowComparator(myCMPSS1_BASE,(CMPSS_INSRC_DAC));
    // Sets the configuration for the internal comparator DACs.
    CMPSS_configDAC(myCMPSS1_BASE,(CMPSS_DACVAL_SYSCLK | CMPSS_DACREF_VDDA | CMPSS_DACSRC_SHDW));
    // Sets the value of the internal DAC of the high comparator.
    CMPSS_setDACValueHigh(myCMPSS1_BASE,2500U);
    // Sets the value of the internal DAC of the low comparator.
    CMPSS_setDACValueLow(myCMPSS1_BASE,0U);
    // Configures the digital filter of the high comparator.
    CMPSS_configFilterHigh(myCMPSS1_BASE, 0U, 1U, 1U);
    // Configures the digital filter of the low comparator.
    CMPSS_configFilterLow(myCMPSS1_BASE, 0U, 1U, 1U);
    // Sets the output signal configuration for the high comparator.
    CMPSS_configOutputsHigh(myCMPSS1_BASE,(CMPSS_TRIPOUT_ASYNC_COMP | CMPSS_TRIP_ASYNC_COMP));
    // Sets the output signal configuration for the low comparator.
    CMPSS_configOutputsLow(myCMPSS1_BASE,(CMPSS_TRIPOUT_ASYNC_COMP | CMPSS_TRIP_ASYNC_COMP));
    // Sets the comparator hysteresis settings.
    CMPSS_setHysteresis(myCMPSS1_BASE,0U);
    // Configures the comparator subsystem's ramp generator.
    CMPSS_configRamp(myCMPSS1_BASE,0U,0U,0U,1U,true);
    // Disables reset of HIGH comparator digital filter output latch on PWMSYNC
    CMPSS_disableLatchResetOnPWMSYNCHigh(myCMPSS1_BASE);
    // Disables reset of LOW comparator digital filter output latch on PWMSYNC
    CMPSS_disableLatchResetOnPWMSYNCLow(myCMPSS1_BASE);
    // Sets the ePWM module blanking signal that holds trip in reset.
    CMPSS_configBlanking(myCMPSS1_BASE,1U);
    // Disables an ePWM blanking signal from holding trip in reset.
    CMPSS_disableBlanking(myCMPSS1_BASE);
    // Configures whether or not the digital filter latches are reset by PWMSYNC
    CMPSS_configLatchOnPWMSYNC(myCMPSS1_BASE,false,false);
    // Enables the CMPSS module.
    CMPSS_enableModule(myCMPSS1_BASE);
    // Delay for CMPSS DAC to power up.
    DEVICE_DELAY_US(500);
}
```

#### EPWM X-Bar

Since there is no direct path from the CMPSS to the TZ submodules, the digital compare (DC) submodule must be used to route the signal. The term X-bar describes the option selected from the table shown in Figure 7-4 and Figure 7-5, or how the mux is configured to route to any trip signal between 4 and 12. We will select trip 4.

| Mux | 0                    | 1                              | 2          | 3          |
|-----|----------------------|--------------------------------|------------|------------|
| 0   | CMPSS1.CTRIPH        | CMPSS1.CTRIPH_OR_CTRIPL        | ADCAEVT1   | ECAP1.OUT  |
| 1   | CMPSS1.CTRIPL        | INPUTXBAR1                     | CLB1_4     | ADCCEVT1   |
| 2   | CMPSS2.CTRIPH        | CMPSS2.CTRIPH_OR_CTRIPL        | ADCAEVT2   | ECAP2.OUT  |
| 3   | CMPSS2.CTRIPL        | INPUTXBAR2                     | CLB1_5     | ADCCEVT2   |
| 4   | CMPSS3.CTRIPH        | CMPSS3.CTRIPH_OR_CTRIPL        | ADCAEVT3   | ECAP3.OUT  |
| 5   | CMPSS3.CTRIPL        | INPUTXBAR3                     | CLB2_4     | ADCCEVT3   |
| 6   | CMPSS4.CTRIPH        | CMPSS4.CTRIPH_OR_CTRIPL        | ADCAEVT4   | ECAP4.OUT  |
| 7   | CMPSS4.CTRIPL        | INPUTXBAR4                     | CLB2_5     | ADCCEVT4   |
| 8   | CMPSS5.CTRIPH        | CMPSS5.CTRIPH_OR_CTRIPL        | ADCBEVT1   | ECAP5.OUT  |
| 9   | CMPSS5.CTRIPL        | INPUTXBAR5                     | CLB3_4     | ADCDEVT1   |
| 10  | CMPSS6.CTRIPH        | CMPSS6.CTRIPH_OR_CTRIPL        | ADCBEVT2   | ECAP6.OUT  |
| 11  | CMPSS6.CTRIPL        | INPUTXBAR6                     | CLB3_5     | ADCDEVT2   |

Figure 7-4  - EPWM X-Bar Mux COnfiguration Table

<figure>
    <img src="EPWM_Images/Fig7-5.png" alt="Input X-Bar Block Diagram", width="700px", height=auto>
    <figcaption>Figure 7-5  - Input X-Bar Block Diagram </figcaption>
</figure>

<figure>
    <img src="EPWM_Images/Fig7-6.png" alt="Input X-Bar SysConfig", width="700px", height=auto>
    <figcaption>Figure 7-6  - Input X-Bar SysConfig </figcaption>
</figure>

The following code is generated from SysConfig for the X-BAR Config:

```c
void EPWMXBAR_init(){
    //myEPWMXBAR4 initialization
    XBAR_setEPWMMuxConfig(XBAR_TRIP4, XBAR_EPWM_MUX00_CMPSS1_CTRIPH);
    XBAR_enableEPWMMux(XBAR_TRIP4, XBAR_MUX00);
}
```

#### Digital Compare (DC) Submodule

The DC module can generate up to 4 events: DCAEVT1, DCAEVT2, DCBEVT1, and DCBEVT2. *ONLY* event 2 can cause a CBC trip for for most use-cases DCAEVT2 is used. It can have two events: High (DCAH) and Low (DCAL) signals which can cause DCAEVT2.

In Figure 7-7 we route CMPSS1 output to either of the two signals, where DCAH was chosen so when the value applied to the comparator's positive input is above the voltage at the negative input.

<figure>
    <img src="EPWM_Images/Fig7-7.png" alt="ePWM Digital Compare: Setting up DCAEVT2", width="700px", height=auto>
    <figcaption>Figure 7-7  - ePWM Digital Compare: Setting up DCAEVT2 </figcaption>
</figure>

```c
EPWM_selectDigitalCompareTripInput(myEPWM2_BASE, EPWM_DC_TRIP_TRIPIN4, EPWM_DC_TYPE_DCAH);
EPWM_setTripZoneDigitalCompareEventCondition(myEPWM2_BASE, EPWM_TZ_DC_OUTPUT_A2,
EPWM_TZ_EVENT_DCXH_HIGH);
```

After this, you can set up the TZ settings to drive both A and B outputs to a low state through a CBC trip whenever there is a DCAEVT2. An interrupt also occurs so you can clear the flags.

<figure>
    <img src="EPWM_Images/Fig7-8.png" alt="ePWM Trip-Zone: Configuration for CBC Trip Based on DCAEVT2", width="700px", height=auto>
    <figcaption>Figure 7-8  - ePWM Trip-Zone: Configuration for CBC Trip Based on DCAEVT2 </figcaption>
</figure>

```c
EPWM_setTripZoneAction(myEPWM2_BASE, EPWM_TZ_ACTION_EVENT_TZA, EPWM_TZ_ACTION_LOW);
EPWM_setTripZoneAction(myEPWM2_BASE, EPWM_TZ_ACTION_EVENT_TZB, EPWM_TZ_ACTION_LOW);
EPWM_enableTripZoneSignals(myEPWM2_BASE, EPWM_TZ_SIGNAL_DCBEVT2);

// Note: To find the correct interrupt group, see the PIE Channel Mapping table within the device-specific TRM.

void epwm2TZISR(void){
    epwm2TZIntCount++;
    // Clear the flags
    EPWM_clearTripZoneFlag(myEPWM2_BASE, (EPWM_TZ_INTERRUPT | EPWM_TZ_FLAG_CBC));
    // Acknowledge this interrupt to receive more interrupts from group 2
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP2);
}
```

### 7.2 Drive Outputs Low Until Cleared Through Software Upon Trip Condition set Through GPIO

Another type of trip is known as the one-shot trip (OSHT) which is used for the major short circuit/over-current conditions. When OSHT is tripped, EPWMxA and xB are driven to a specific state. It will remain at this state until changed.

Usually you want a GPIO to indicate a trip condition. In this case it will be on EPWM3 and connected to it's pin by routing it through the Input X-BAR. The Input X-BAR can be used to map any GPIO to the ePWM X-BAR or the trip sources themselves.

In this case, we will have GPIO 12 and route it into the input 1 of the X-bar which feeds directly into TZ1.

<figure>
    <img src="EPWM_Images/Fig7-9.png" alt="GPIO Setup in SysConfig", width="700px", height=auto>
    <figcaption>Figure 7-9  -  GPIO Setup in SysConfig</figcaption>
</figure>

<figure>
    <img src="EPWM_Images/Fig7-10.png" alt="Input X-BAR in SysConfig", width="700px", height=auto>
    <figcaption>Figure 7-10  -  Input X-BAR in SysConfig</figcaption>
</figure>

```c
Void GPIO_init(){
//myGPIO12 initialization
GPIO_setDirectionMode(myGPIO12, GPIO_DIR_MODE_IN);
GPIO_setPadConfig(myGPIO12, GPIO_PIN_TYPE_STD);
GPIO_setMasterCore(myGPIO12, GPIO_CORE_CPU1);
GPIO_setQualificationMode(myGPIO12, GPIO_QUAL_SYNC);
GPIO_writePin(myGPIO12, 1);
}
void INPUTXBAR_init(){
    //myINPUTXBAR1 initialization
    XBAR_setInputPin(INPUTXBAR_BASE, XBAR_INPUT1, 12);
    XBAR_lockInput(INPUTXBAR_BASE, XBAR_INPUT1);
}
```

With this done the event needs to be configured. Based on our previous configurations, we will choose Trip 1 to be our OSHT. Such that every time there is a trip condition on GPIO 12 (High to Low) the ePWM outputs go low. The action is specified through TZA for ePWMxA and TZB for ePWMxB bits in the TZCTL register (Trip-zone control register).

<figure>
    <img src="EPWM_Images/Fig7-11.png" alt="Trip Zone Configuration Including One-Shot Configuration", width="700px", height=auto>
    <figcaption>Figure 7-11  -  Trip Zone Configuration Including One-Shot Configuration</figcaption>
</figure>

```c
EPWM_setTripZoneAction(myEPWM3_BASE, EPWM_TZ_ACTION_EVENT_TZA, EPWM_TZ_ACTION_LOW);
EPWM_setTripZoneAction(myEPWM3_BASE, EPWM_TZ_ACTION_EVENT_TZB, EPWM_TZ_ACTION_LOW);
EPWM_enableTripZoneSignals(myEPWM3_BASE, EPWM_TZ_SIGNAL_OSHT1);
EPWM_enableTripZoneInterrupt(myEPWM3_BASE, EPWM_TZ_INTERRUPT_OST);
/*Similar to the cycle-by-cycle trip case, the one-shot trip configuration is also set up to generate an interrupt
whenever the trip occurs so that the interrupt flag can be cleared.*/
void epwm3TZISR(void){
    epwm3TZIntCount++
    //
    // Re-enable the OST Interrupt
    //
    EPWM_clearTripZoneFlag(myEPWM3_BASE, (EPWM_TZ_INTERRUPT | EPWM_TZ_FLAG_OST));
    //
    // Acknowledge this interrupt to receive more interrupts from group 2
    //
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP2);
}
```


## 8. Event-Trigger (ET) Submodule

### 8.1 Setting Up Time-Base Interrupts

This submodule manages the events generated from the TB, CC, and DC submodules to generate an interrupt to the CPU or start a conversation with the ADC when an event occurs.

The example below shows an interrupt generated whenever the TB counter reaches zero for EPWM1.

<figure>
    <img src="EPWM_Images/Fig8-1.png" alt="ePWM Event-Trigger: Setting up an Interrupt for When TBCTR=ZRO", width="700px", height=auto>
    <figcaption>Figure 8-1  -  ePWM Event-Trigger: Setting up an Interrupt for When TBCTR=ZRO</figcaption>
</figure>

```c
// EPWM1
EPWM_enableInterrupt(myEPWM1_BASE);
EPWM_setInterruptSource(myEPWM1_BASE, EPWM_INT_TBCTR_ZERO);
EPWM_setInterruptEventCount(myEPWM1_BASE, 1);
```

## 9. Global Load

### 9.1 Applying Global Loading and One-Shot Load Feature

Global loading allows a single event to update multiple key parameters such as TBPRD, CMPA, CMPB, CMPC, CMPD, DBRED, DBFED, DBCTL, AQCTLA, AQCTLB, and AQCSFRC which are all shadow registers. I.e. they allow contents written to that register to be held in a 'shadow' register until an event (interrupts like TBCTR=ZRO, PRD, or ZRO|PRD). Then the content in the shadow register is put into the active register.

The one-shot load feature works alongside the global load feature. Sometimes the values needed to update key ePWM parameters are not ready by next event generating the global load signal. THat's when the one-shot features updates active registers one-time only (whenever all of the content is ready to be updated). Used mostly when a control loop is happening in an asynchronous ISR in a timer or ADC ISR..

<figure>
    <img src="EPWM_Images/Fig9-1.png" alt="Global Loading SysConfig Setup", width="700px", height=auto>
    <figcaption>Figure 9-1  -  Global Loading SysConfig Setup</figcaption>
</figure>

```c
// EPWM1
EPWM_enableGlobalLoad(myEPWM1_BASE); EPWM_enableGlobalLoadOneShotMode(myEPWM1_BASE);
EPWM_setGlobalLoadOneShotLatch(myEPWM1_BASE);
// EPWM2 (the code is the same for EPWM3, except for the base address)
EPWM_enableGlobalLoad(myEPWM2_BASE); EPWM_enableGlobalLoadOneShotMode(myEPWM2_BASE);
EPWM_setGlobalLoadOneShotEvent(myEPWM2_BASE);
EPWM_setupEPWMLinks(myEPWM2_BASE, EPWM_LINK_WITH_EPWM_1, EPWM_LINK_GLDCTL2);
```

### 9.2 Linking the ePWM Modules

Multiple ePWM modules can be linked together in order to update TBPRD, CMPA, CMPB, CMPC, CMPD, and GLDCTL@ (Global load control 2) registers simultaneously. For example if you link CMPA and CMPB of ePWM2 and ePWM3 to ePWM1, than any change in CMPA or CMPB for ePWM1 will have the same value updated for CMPA/B for ePWM2/3.

Linking for this is shown in Figure 4-2 and Figure 9-1.

Unfortunately action qualifier settings do not have a linking feature, so all action qualifier settings need to be updated independently. Except for the OSHT loads because that is linked across all three modules

### 9.3 Updating Action Qualifier Settings and Counter Compare Values Through Global Loading

The las step is setting the application code to modify the action qualifier settings and counter compare values. Say the CC values are 100 and the AQ settings are reversed from what we origionally said. Now for ePWMxA the settings are cleared on CMPA up and set on CMPA down. This code shows these settings as well as the global load one-shot latch being set after the settings are updated. This isusally integrated into a control loop asynchronous to the ePWM cycle. With this code all you need to do is set the variable "perform_one_shot_load" to 1.

```c
if(perform_one_shot_load==1)
 {
 //
 // EPWM1, EPWM2, EPWM3 are linked so only EPWM1 needs to be updated
 //
 EPWM_setCounterCompareValue(myEPWM1_BASE, EPWM_COUNTER_COMPARE_A, 100);
 EPWM_setCounterCompareValue(myEPWM1_BASE, EPWM_COUNTER_COMPARE_B, 100);
 //
 // Change the Action Qualifier Settings for EPWM1, EPWM2, and EPWM3
 //
 EPWM_setActionQualifierAction(myEPWM1_BASE,EPWM_AQ_OUTPUT_A,EPWM_AQ_OUTPUT_LOW,
 EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
 EPWM_setActionQualifierAction(myEPWM1_BASE,EPWM_AQ_OUTPUT_A,EPWM_AQ_OUTPUT_HIGH,
 EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA);
 EPWM_setActionQualifierAction(myEPWM2_BASE,EPWM_AQ_OUTPUT_A,EPWM_AQ_OUTPUT_LOW,
 EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
 EPWM_setActionQualifierAction(myEPWM2_BASE,EPWM_AQ_OUTPUT_A,EPWM_AQ_OUTPUT_HIGH,
 EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA);
 EPWM_setActionQualifierAction(myEPWM3_BASE,EPWM_AQ_OUTPUT_A,EPWM_AQ_OUTPUT_LOW,
 EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
 EPWM_setActionQualifierAction(myEPWM3_BASE,EPWM_AQ_OUTPUT_A,EPWM_AQ_OUTPUT_HIGH,
 EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA);
 //
 // EPWM1, EPWM2, EPWM3 are linked
 //
 EPWM_setGlobalLoadOneShotLatch(myEPWM1_BASE);
 //
 // Clear the setting
 //
 perform_one_shot_load = 0;
}
/*
Note
Remember to declare 'perform_one_shot_load' as part of the global variables of the program.
*/
/*
Note
For projects utilizing C2000Ware version 4.01 or below, the following workaround is required to ensure
the action qualifier settings are not cleared after enabling the global loading feature within SysConfig.
Insert the code below within the main function after the 'board_init()' function call.
*/
EPWM_setActionQualifierAction(myEPWM1_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_HIGH,
EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
EPWM_setActionQualifierAction(myEPWM1_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_LOW,
EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA);
EPWM_setActionQualifierAction(myEPWM1_BASE, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_LOW,
EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPB);
EPWM_setActionQualifierAction(myEPWM1_BASE, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_HIGH,
EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPB);
EPWM_setActionQualifierAction(myEPWM2_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_HIGH,
EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
EPWM_setActionQualifierAction(myEPWM2_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_LOW,
EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA);
EPWM_setActionQualifierAction(myEPWM2_BASE, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_LOW,
EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPB);
EPWM_setActionQualifierAction(myEPWM2_BASE, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_HIGH,
EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPB);
EPWM_setActionQualifierAction(myEPWM3_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_HIGH,
EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
EPWM_setActionQualifierAction(myEPWM3_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_LOW,
EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA);
EPWM_setActionQualifierAction(myEPWM3_BASE, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_LOW,
EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPB);
EPWM_setActionQualifierAction(myEPWM3_BASE, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_HIGH,
EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPB);

// EPWM1, EPWM2, EPWM3 are linked so this will upda
```

Redoing the calculations we can see the new duty cycle.

$$\text{Duty Cycle}=\frac{CMPA+(CMPA-DBRED)}{TBPRD*2}=\frac{100+80}{250}=72\%$$

in terms of time 180*10nsec is 1.8$\mu$sec so the positive pulse should be 1.8$\mu$.
